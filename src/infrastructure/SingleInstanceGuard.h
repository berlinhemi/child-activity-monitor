#pragma once

#include <filesystem>
#include <string>

namespace childmonitor::infrastructure {

/// Kernel object name of the single-instance mutex for a data directory:
/// "Local\\child-activity-monitor-" + 64-bit FNV-1a hash of the lowercased
/// generic path, so different data directories run independent monitors.
std::wstring instanceMutexName(const std::filesystem::path& dataDir);

/// Holds a named mutex for the lifetime of the object so that only one monitor
/// runs per data directory. If the process dies, the OS releases the mutex,
/// so no stale lock can remain.
class SingleInstanceGuard final {
public:
    explicit SingleInstanceGuard(const std::filesystem::path& dataDir);
    ~SingleInstanceGuard();

    SingleInstanceGuard(const SingleInstanceGuard&) = delete;
    SingleInstanceGuard& operator=(const SingleInstanceGuard&) = delete;

    /// True when another guard already holds the mutex for the same data dir.
    bool alreadyRunning() const { return alreadyRunning_; }

private:
    void* handle_ = nullptr;
    bool alreadyRunning_ = false;
};

} // namespace childmonitor::infrastructure
