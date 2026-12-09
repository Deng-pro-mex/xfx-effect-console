// Isolated console tests only: no AE SDK, windows, hotkeys, or product binaries.
#include "diagnostic_log.h"
#include <algorithm>
#include <condition_variable>
#include <fstream>
#include <future>
#include <iostream>
#include <mutex>
#include <stdexcept>
#include <thread>
#include <vector>

namespace fs = std::filesystem;
using namespace std::chrono_literals;
using Log = xfx::AsyncDiagnosticLog;

void require(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

// Blocking only the injected IO proves the real queue never holds its mutex
// while calling the sink. A watchdog prevents a regression hanging the suite.
struct SlowSink {
    std::mutex mutex;
    std::condition_variable changed;
    bool entered = false;
    bool released = false;
    std::vector<Log::Record> records;
    bool write(const Log::Record& record) {
        std::unique_lock<std::mutex> lock(mutex);
        entered = true;
        changed.notify_all();
        changed.wait(lock, [&] { return released; });
        records.push_back(record);
        return true;
    }
    void wait_entered() {
        std::unique_lock<std::mutex> lock(mutex);
        require(changed.wait_for(lock, 3s, [&] { return entered; }), "worker did not enter sink");
    }
    void release() {
        std::lock_guard<std::mutex> lock(mutex);
        released = true;
        changed.notify_all();
    }
    ~SlowSink() { release(); }
};

void test_slow_sink_bounded_priority_and_timeout() {
    SlowSink sink;
    Log::Options options;
    options.capacity = 3;
    Log log(options, [&](const auto& record) { return sink.write(record); });
    require(log.enqueue(L"primary-a", L"fallback-a", "inflight"), "first enqueue rejected");
    sink.wait_entered();
    auto producer = std::async(std::launch::async, [&] {
        require(log.enqueue(L"primary-a", L"fallback-a", "normal-1"), "queue rejected normal-1");
        require(log.enqueue(L"primary-b", L"fallback-b", "important-1", true), "queue rejected important-1");
        require(log.enqueue(L"primary-a", L"fallback-a", "normal-2"), "queue rejected normal-2");
        require(!log.enqueue(L"primary-a", L"fallback-a", "discard-normal"), "overflow normal accepted");
        require(log.enqueue(L"primary-b", L"fallback-b", "important-2", true), "important did not evict normal");
        require(log.enqueue(L"primary-b", L"fallback-b", "important-3", true), "important did not evict last normal");
        require(!log.enqueue(L"primary-b", L"fallback-b", "discard-important", true), "important FIFO overwritten");
        return true;
    });
    const bool did_not_wait = producer.wait_for(500ms) == std::future_status::ready;
    // Always release before assertions/destruction, even if implementation regresses.
    const bool flush_timed_out = did_not_wait && !log.flush_for(10ms);
    sink.release();
    require(producer.get(), "producer failed");
    require(did_not_wait, "enqueue waited for the slow sink / IO mutex");
    require(flush_timed_out, "flush_for ignored blocked sink timeout");
    log.shutdown();
    require(log.dropped_count() == 4, "overflow accounting mismatch");
    require(!log.enqueue(L"primary", L"fallback", "after shutdown"), "shutdown accepted a record");
    std::vector<std::string> ordinary;
    bool summary = false;
    for (const auto& record : sink.records) {
        if (record.text.find("diagnostic-overflow dropped=4") != std::string::npos) summary = true;
        else {
            ordinary.push_back(record.text);
            if (record.text == "important-1") {
                require(record.primary_path == fs::path(L"primary-b"), "primary path changed in queue");
                require(record.fallback_path == fs::path(L"fallback-b"), "fallback path changed in queue");
                require(record.important, "priority lost");
            }
        }
    }
    require(ordinary == std::vector<std::string>({"inflight", "important-1", "important-2", "important-3"}),
            "FIFO survivors / important priority mismatch");
    require(summary, "missing overflow recovery summary");
    std::cout << "PASS slow sink nonblocking enqueue, bounded priority FIFO, timeout, drain, overflow summary\n";
}

void test_default_capacity_and_concurrent_shutdown() {
    SlowSink sink;
    Log log(Log::Options{}, [&](const auto& record) { return sink.write(record); });
    require(log.enqueue({}, {}, "inflight"), "initial enqueue rejected");
    sink.wait_entered();
    std::size_t accepted = 0;
    for (int i = 0; i < 300; ++i) accepted += log.enqueue({}, {}, std::to_string(i)) ? 1 : 0;
    auto shutdown1 = std::async(std::launch::async, [&] { log.shutdown(); });
    auto shutdown2 = std::async(std::launch::async, [&] { log.shutdown(); });
    sink.release();
    shutdown1.get();
    shutdown2.get();
    require(accepted == 256, "default queue is not bounded to 256 pending records");
    require(log.dropped_count() == 44, "default queue overflow total incorrect");
    require(log.flush_for(0ms), "drained shutdown did not satisfy flush");
    std::cout << "PASS default 256 capacity and concurrent idempotent shutdown\n";
}

void test_exception_containment_and_truncation() {
    std::mutex mutex;
    std::vector<std::string> delivered;
    Log::Options options;
    options.max_record_bytes = 128;
    Log log(options, [&](const Log::Record& record) {
        if (record.text == "throw") throw std::runtime_error("injected IO failure");
        std::lock_guard<std::mutex> lock(mutex);
        delivered.push_back(record.text);
        return true;
    });
    require(log.enqueue({}, {}, "throw"), "throw record rejected");
    require(log.enqueue({}, {}, std::string(1000000, 'x')), "large record rejected");
    require(log.enqueue({}, {}, "after exception"), "later record rejected");
    require(log.flush_for(3s), "worker failed to continue after sink exception");
    log.shutdown();
    require(delivered.size() == 2 && delivered.back() == "after exception", "worker exception escaped or lost next record");
    require(delivered.front().size() <= 128 && delivered.front().find("truncated") != std::string::npos,
            "queued payload was not bounded / truncation marker missing");
    std::cout << "PASS worker exception containment and bounded record payload\n";
}

void test_summary_waits_for_sink_recovery() {
    SlowSink gate;
    std::vector<std::string> attempted;
    bool first = true;
    Log::Options options;
    options.capacity = 1;
    Log log(options, [&](const Log::Record& record) {
        if (first) {
            first = false;
            gate.write(record);
            attempted.push_back(record.text);
            return false; // failed IO must not consume pending overflow evidence
        }
        attempted.push_back(record.text);
        return true;
    });
    require(log.enqueue({}, {}, "failed-inflight"), "recovery first enqueue rejected");
    gate.wait_entered();
    const bool kept = log.enqueue({}, {}, "recovered");
    const bool rejected = !log.enqueue({}, {}, "lost");
    gate.release();
    log.shutdown();
    require(kept && rejected, "recovery overflow setup failed");
    require(attempted == std::vector<std::string>({"failed-inflight", "recovered", "diagnostic-overflow dropped=1"}),
            "overflow summary was lost/emitted before sink recovery");
    std::cout << "PASS overflow evidence survives IO failure and appears after recovery\n";
}

void test_multiple_producers_keep_per_producer_fifo() {
    SlowSink sink;
    Log log(Log::Options{}, [&](const auto& record) { return sink.write(record); });
    require(log.enqueue({}, {}, "inflight"), "multi-producer first enqueue rejected");
    sink.wait_entered();
    std::vector<std::future<bool>> producers;
    for (int p = 0; p < 4; ++p) {
        producers.push_back(std::async(std::launch::async, [&, p] {
            for (int i = 0; i < 64; ++i) {
                if (!log.enqueue({}, {}, std::to_string(p) + ":" + std::to_string(i))) return false;
            }
            return true;
        }));
    }
    bool nonblocking = true;
    for (auto& producer : producers) nonblocking &= producer.wait_for(1s) == std::future_status::ready;
    sink.release();
    bool accepted = true;
    for (auto& producer : producers) accepted &= producer.get();
    log.shutdown();
    require(nonblocking && accepted, "parallel producers waited on sink or lost records below capacity");
    require(sink.records.size() == 257 && log.dropped_count() == 0, "concurrent records lost/duplicated");
    for (int p = 0; p < 4; ++p) {
        int next = 0;
        const auto prefix = std::to_string(p) + ":";
        for (const auto& record : sink.records) {
            if (record.text.rfind(prefix, 0) == 0) {
                require(record.text == prefix + std::to_string(next), "per-producer FIFO violated");
                ++next;
            }
        }
        require(next == 64, "producer records missing");
    }
    std::cout << "PASS four concurrent producers retain every record and producer FIFO\n";
}

struct TempDirectory {
    fs::path path;
    TempDirectory() {
        path = fs::temp_directory_path() / ("xfx-diagnostic-core-" + std::to_string(
            std::chrono::steady_clock::now().time_since_epoch().count()));
        fs::create_directories(path);
    }
    ~TempDirectory() {
        // Only remove the exact unique directory created by this fixture.
        std::error_code error;
        fs::remove_all(path, error);
    }
};
std::string contents(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
fs::path backup(const fs::path& path) { auto result = path; result += L".1"; return result; }

void test_real_files_paths_timestamps_rotation_and_fallback() {
    TempDirectory temporary;
    const auto primary = temporary.path / L"primary" / L"diagnostic.log";
    const auto changed = temporary.path / L"changed" / L"diagnostic.log";
    const auto fallback = temporary.path / L"fallback" / L"diagnostic.log";
    const auto invalid_primary = temporary.path / L"not-a-directory" / L"diagnostic.log";
    { std::ofstream blocker(temporary.path / L"not-a-directory"); blocker << "file blocks parent directory"; }
    Log::Options options;
    options.max_file_bytes = 512;
    options.max_record_bytes = 256;
    Log log(options);
    require(log.enqueue(primary, fallback, "first-marker"), "file enqueue rejected");
    require(log.flush_for(3s), "first file flush timed out");
    auto first = contents(primary);
    require(first.size() > 32 && first[4] == '-' && first[7] == '-' && first[10] == ' ' &&
            first.find("first-marker\r\n") != std::string::npos, "timestamp / CRLF / text missing");
    require(log.enqueue(changed, fallback, "changed-marker"), "path change enqueue rejected");
    require(log.flush_for(3s), "changed path flush timed out");
    require(contents(changed).find("changed-marker") != std::string::npos, "path change reused wrong stream");
    require(contents(primary) == first, "path change appended to previous primary");
    for (int i = 0; i < 25; ++i) {
        const auto text = std::string(200, 'a') + "-" + std::to_string(i);
        require(log.enqueue(primary, fallback, text), "rotation enqueue rejected");
        require(log.flush_for(3s), "rotation flush timed out");
    }
    for (int i = 0; i < 25; ++i) {
        require(log.enqueue(invalid_primary, fallback, std::string(200, 'b') + "-" + std::to_string(i)),
                "fallback enqueue rejected");
        require(log.flush_for(3s), "fallback flush timed out");
    }
    // Huge entries cannot defeat the on-disk cap.
    require(log.enqueue(primary, fallback, std::string(1000000, 'c')), "huge file enqueue rejected");
    log.shutdown();
    for (const auto& path : {primary, fallback}) {
        require(fs::exists(path) && fs::exists(backup(path)), "primary/fallback did not rotate");
        require(fs::file_size(path) <= 512 && fs::file_size(backup(path)) <= 512,
                "primary/fallback active or backup exceeded cap");
    }
    require(contents(fallback).find("b-24") != std::string::npos, "fallback did not preserve final record");
    const auto oversized_primary = temporary.path / L"oversized-primary.log";
    const auto oversized_fallback = temporary.path / L"oversized-fallback.log";
    { std::ofstream file(oversized_primary); file << std::string(2000, 'p'); }
    { std::ofstream file(oversized_fallback); file << std::string(2000, 'f'); }
    Log oversized_log(options);
    require(oversized_log.enqueue(oversized_primary, fallback, "oversized-primary-recovered"), "oversized primary rejected");
    require(oversized_log.enqueue(invalid_primary, oversized_fallback, "oversized-fallback-recovered"), "oversized fallback rejected");
    oversized_log.shutdown();
    for (const auto& path : {oversized_primary, oversized_fallback}) {
        require(fs::file_size(path) <= 512, "pre-existing oversized file was not bounded");
        require(!fs::exists(backup(path)) || fs::file_size(backup(path)) <= 512,
                "old oversized file retained as unbounded backup");
        require(contents(path).find("recovered") != std::string::npos, "oversized file recovery lost entry");
    }
    std::cout << "PASS actual temporary files: timestamp, stream path change, primary+fallback rotation and caps\n";
}

void test_never_started_shutdown() {
    int calls = 0;
    Log log(Log::Options{}, [&](const auto&) { ++calls; return true; });
    require(log.flush_for(0ms), "empty unstarted flush failed");
    log.shutdown();
    require(calls == 0, "constructor/empty shutdown called sink");
    require(!log.enqueue({}, {}, "late"), "unstarted shutdown allowed restart");
    std::cout << "PASS lazy start and shutdown before first enqueue\n";
}

int main() {
    try {
        test_never_started_shutdown();
        test_slow_sink_bounded_priority_and_timeout();
        test_default_capacity_and_concurrent_shutdown();
        test_exception_containment_and_truncation();
        test_summary_waits_for_sink_recovery();
        test_multiple_producers_keep_per_producer_fifo();
        test_real_files_paths_timestamps_rotation_and_fallback();
        std::cout << "All diagnostic log pure-core tests passed (no AE / UI / hotkeys).\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL " << error.what() << '\n';
        return 1;
    }
}
