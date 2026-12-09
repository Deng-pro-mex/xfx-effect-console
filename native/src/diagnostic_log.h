#pragma once

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>

namespace xfx {

// No AE/Win32 dependency. Construction performs no IO and starts no thread:
// a DLL static may own this object, but only enqueue lazily starts the worker.
// Call shutdown from the explicit plugin-unload lifecycle BEFORE DLL unloading,
// never from DllMain or a panel-close handler. Destructor is a final safety net.
class AsyncDiagnosticLog {
public:
    struct Options {
        std::size_t capacity = 256;                 // pending entries, plus one in flight
        std::size_t max_file_bytes = 1024 * 1024;   // active AND single .1 backup, each
        std::size_t max_record_bytes = 16 * 1024;   // queue payload cap, includes truncation marker
    };
    struct Record {
        std::filesystem::path primary_path;
        std::filesystem::path fallback_path;
        std::string text; // raw bounded UTF-8 bytes, without timestamp/CRLF
        bool important = false;
        std::chrono::system_clock::time_point timestamp;
    };
    // Called serially, on the worker, NEVER with the queue mutex held.
    // true = delivered; false/exception = failed. Default sink tries primary then
    // fallback. An injected sink owns delivery/flush itself and must not call
    // shutdown/flush_for on this same logger. enqueue from a sink is permitted.
    using Sink = std::function<bool(const Record&)>;

    AsyncDiagnosticLog() : AsyncDiagnosticLog(Options{}) {}
    explicit AsyncDiagnosticLog(Options options, Sink sink = {})
        : options_(normalize(options)), sink_(std::move(sink)) {}
    AsyncDiagnosticLog(const AsyncDiagnosticLog&) = delete;
    AsyncDiagnosticLog& operator=(const AsyncDiagnosticLog&) = delete;
    ~AsyncDiagnosticLog() noexcept { shutdown(); }

    // Always enabled. Does only bounded memory/queue work (and first-use thread
    // creation), no filesystem access and no waiting for sink completion.
    // FIFO for survivors: at capacity, normal entries are rejected; important
    // entries evict the oldest queued normal entry, never an older important.
    // false = rejected (overflow, closed logger, invalid path size/allocation).
    bool enqueue(const std::filesystem::path& primaryPath,
                 const std::filesystem::path& fallbackPath,
                 const std::string& text, bool important = false) noexcept {
        try {
            // Prevent unbounded path payloads as well as unbounded message text.
            if (primaryPath.native().size() > 32768 || fallbackPath.native().size() > 32768) {
                count_drop();
                return false;
            }
            Record record{primaryPath, fallbackPath, bounded_text(text), important,
                          std::chrono::system_clock::now()};
            std::lock_guard<std::mutex> lock(mutex_);
            if (stopping_) return false;
            if (queue_.size() == options_.capacity) {
                auto victim = queue_.end();
                if (important) victim = std::find_if(queue_.begin(), queue_.end(),
                                                    [](const Record& item) { return !item.important; });
                if (victim == queue_.end()) {
                    count_drop_locked();
                    return false;
                }
                queue_.erase(victim);
                count_drop_locked();
            }
            queue_.push_back(std::move(record));
            if (!worker_.joinable()) {
                try { worker_ = std::thread([this] { worker_main(); }); }
                catch (...) {
                    queue_.pop_back();
                    count_drop_locked();
                    return false;
                }
            }
            changed_.notify_one();
            return true;
        } catch (...) {
            count_drop();
            return false;
        }
    }

    // Explicit export/test barrier, NOT for panel interactions. Waits for a
    // quiescent queue, completed sink flushes, and overflow-summary delivery.
    // Concurrent producers may prolong this barrier; timeout does not cancel IO.
    // It cannot interrupt a blocked OS write or user-supplied sink.
    bool flush_for(std::chrono::milliseconds timeout) noexcept {
        try {
            std::unique_lock<std::mutex> lock(mutex_);
            return drained_.wait_for(lock, timeout, [this] {
                return queue_.empty() && !busy_ && pending_drops_ == 0;
            });
        } catch (...) { return false; }
    }

    // Stops acceptance, drains accepted survivors and joins. Idempotent and safe
    // for concurrent lifecycle callers. Deliberately has no timeout: unloading
    // DLL code while its worker still executes would be unsafe. A permanently
    // blocked sink therefore blocks shutdown (only flush_for is time-bounded).
    void shutdown() noexcept {
        try {
            std::lock_guard<std::mutex> join_lock(join_mutex_);
            {
                std::lock_guard<std::mutex> lock(mutex_);
                stopping_ = true;
                changed_.notify_all();
            }
            if (worker_.joinable()) worker_.join();
        } catch (...) { /* no exception crosses the plugin boundary */ }
    }

    // Cumulative queue overflow/eviction/allocation rejection count (not IO errors).
    std::uint64_t dropped_count() const noexcept { return dropped_.load(std::memory_order_relaxed); }

private:
    struct FileState {
        std::filesystem::path path;
        std::ofstream stream;
        std::uintmax_t bytes = 0;
    };
    static Options normalize(Options options) noexcept {
        options.capacity = (std::max)(std::size_t{1}, (std::min)(options.capacity, std::size_t{256}));
        options.max_file_bytes = (std::max)(std::size_t{128}, (std::min)(options.max_file_bytes, std::size_t{1024 * 1024}));
        options.max_record_bytes = (std::max)(std::size_t{32}, (std::min)(options.max_record_bytes, std::size_t{16 * 1024}));
        return options;
    }
    std::string bounded_text(const std::string& text) const {
        if (text.size() <= options_.max_record_bytes) return text;
        constexpr char marker[] = "...[truncated]";
        return text.substr(0, options_.max_record_bytes - (sizeof(marker) - 1)) + marker;
    }
    void count_drop_locked(std::uint64_t count = 1) noexcept {
        pending_drops_ += count;
        dropped_.fetch_add(count, std::memory_order_relaxed);
    }
    void count_drop() noexcept {
        try {
            std::lock_guard<std::mutex> lock(mutex_);
            count_drop_locked();
        } catch (...) { dropped_.fetch_add(1, std::memory_order_relaxed); }
    }

    static std::string timestamped(const Record& record, std::size_t max_bytes) {
        const std::time_t time = std::chrono::system_clock::to_time_t(record.timestamp);
        std::tm local{};
#ifdef _WIN32
        localtime_s(&local, &time);
#else
        localtime_r(&time, &local);
#endif
        char stamp[40]{};
        std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H:%M:%S ", &local);
        std::string line(stamp);
        const auto room = max_bytes - line.size() - 2;
        if (record.text.size() <= room) line += record.text;
        else {
            constexpr char marker[] = "...[truncated]";
            line.append(record.text, 0, room - (sizeof(marker) - 1));
            line += marker;
        }
        line += "\r\n";
        return line;
    }

    // All helpers below run only on the single worker; no queue lock is held.
    bool rotate(FileState& state) {
        state.stream.close();
        state.stream.clear();
        std::error_code error;
        auto old = state.path;
        old += L".1";
        std::filesystem::remove(old, error);
        if (error) return false;
        // Do not retain an oversized file left by an older logger as .1.
        if (state.bytes > options_.max_file_bytes) {
            std::filesystem::remove(state.path, error);
        } else {
            std::filesystem::rename(state.path, old, error);
        }
        if (error) return false;
        state.bytes = 0;
        return true;
    }
    bool open(FileState& state, const std::filesystem::path& path) {
        if (path.empty()) return false;
        if (state.path != path) {
            state.stream.close();
            state.stream.clear();
            state.path = path;
            state.bytes = 0;
        }
        if (state.stream.is_open() && state.stream.good()) return true;
        if (state.stream.is_open()) state.stream.close();
        state.stream.clear();
        std::error_code error;
        if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path(), error);
        if (error) return false;
        const bool exists = std::filesystem::exists(path, error);
        if (error) return false;
        state.bytes = exists ? std::filesystem::file_size(path, error) : 0;
        if (error) return false;
        if (state.bytes > options_.max_file_bytes && !rotate(state)) return false;
        state.stream.open(path, std::ios::binary | std::ios::app);
        return state.stream.good();
    }
    bool write(FileState& state, const std::filesystem::path& path, const std::string& line) {
        if (!open(state, path)) return false;
        if (state.bytes + line.size() > options_.max_file_bytes) {
            if (!rotate(state) || !open(state, path)) return false;
        }
        state.stream.write(line.data(), static_cast<std::streamsize>(line.size()));
        state.stream.flush();
        if (!state.stream.good()) {
            state.stream.close();
            state.stream.clear();
            return false;
        }
        state.bytes += line.size();
        return true;
    }
    bool deliver(const Record& record) noexcept {
        try {
            if (sink_) return sink_(record);
            const auto line = timestamped(record, options_.max_file_bytes);
            try { if (write(primary_, record.primary_path, line)) return true; }
            catch (...) { /* primary exception must still permit fallback */ }
            return write(fallback_, record.fallback_path, line);
        } catch (...) { return false; }
    }
    void overflow_summary(const Record& delivered) noexcept {
        std::uint64_t count = 0;
        try {
            {
                std::lock_guard<std::mutex> lock(mutex_);
                count = std::exchange(pending_drops_, 0);
            }
            if (!count) return;
            Record summary{delivered.primary_path, delivered.fallback_path,
                           "diagnostic-overflow dropped=" + std::to_string(count), true,
                           std::chrono::system_clock::now()};
            if (deliver(summary)) return;
        } catch (...) { /* restore undelivered summary below */ }
        if (count) {
            try {
                std::lock_guard<std::mutex> lock(mutex_);
                pending_drops_ += count; // total already counted; do not double-count
            } catch (...) {} // even mutex/system errors must not escape the worker
        }
    }
    void worker_main() noexcept {
        try {
            for (;;) {
                Record record;
                {
                    std::unique_lock<std::mutex> lock(mutex_);
                    changed_.wait(lock, [this] { return stopping_ || !queue_.empty(); });
                    if (queue_.empty()) break;
                    record = std::move(queue_.front());
                    queue_.pop_front();
                    busy_ = true;
                }
                if (deliver(record)) overflow_summary(record);
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    busy_ = false;
                    if (queue_.empty()) drained_.notify_all();
                }
            }
        } catch (...) {
            // Includes unexpected allocation/system errors in the worker loop.
            // Sink exceptions are normally contained at deliver, so one bad
            // record never kills the worker or crosses a std::thread boundary.
            try {
                std::lock_guard<std::mutex> lock(mutex_);
                stopping_ = true;
                count_drop_locked(static_cast<std::uint64_t>(queue_.size()));
                queue_.clear();
                busy_ = false;
            } catch (...) {}
        }
        // Stream close is IO too: do it on the worker even on its exceptional
        // exit, outside every queue lock, never in a later UI-thread destructor.
        try { if (primary_.stream.is_open()) primary_.stream.close(); } catch (...) {}
        try { if (fallback_.stream.is_open()) fallback_.stream.close(); } catch (...) {}
        drained_.notify_all();
    }

    const Options options_;
    Sink sink_;
    std::mutex mutex_;
    std::mutex join_mutex_;
    std::condition_variable changed_;
    std::condition_variable drained_;
    std::deque<Record> queue_;
    std::thread worker_;
    bool stopping_ = false;
    bool busy_ = false;
    std::uint64_t pending_drops_ = 0;
    std::atomic<std::uint64_t> dropped_{0};
    FileState primary_;
    FileState fallback_;
};

} // namespace xfx
