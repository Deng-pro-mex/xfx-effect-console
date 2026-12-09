#pragma once
#include <filesystem>
#include <memory>
#include <string>

namespace xfx {
struct UpdateInfo {
    enum State { Idle, Checking, Current, Available, Downloading, Ready, Failed };
    State state = Idle;
    std::string version, notes, message;
    std::filesystem::path installer;
    enum Failure { NoFailure, CheckFailure, DownloadFailure } failure = NoFailure;
};

// Network and disk work run on one owned worker. UI callers only enqueue/read snapshots.
// No installer launch is performed. Destruction joins the bounded worker; destroy off
// the AE UI thread during normal operation if shutdown latency matters.
class UpdateClient {
public:
    UpdateClient(std::string current_version, std::filesystem::path cache_dir);
    ~UpdateClient();
    UpdateClient(const UpdateClient&) = delete;
    UpdateClient& operator=(const UpdateClient&) = delete;
    // Return true only when an owned worker starts. A busy request is not replayed.
    bool check();
    bool download(); // Also retries the same candidate after a download/verification failure.
    UpdateInfo status() const;
    // At installer handoff, bind to the path the caller selected, rehash and deny
    // write/delete through process creation. A failed validation revokes Ready.
    std::shared_ptr<void> lock_ready_installer(const std::filesystem::path& selected);
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace xfx
