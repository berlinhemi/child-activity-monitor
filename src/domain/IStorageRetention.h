#pragma once

#include <chrono>

namespace childmonitor::domain {

/// Storage maintenance: removes data older than a cutoff (retention policy).
class IStorageRetention {
public:
    virtual ~IStorageRetention() = default;

    /// Deletes activity day files whose UTC date is before the UTC date of
    /// `cutoffUtc` and rewrites `sessions.jsonl` keeping only sessions with
    /// timestamp >= cutoffUtc (atomic replace, best effort).
    virtual void pruneBefore(std::chrono::system_clock::time_point cutoffUtc) = 0;
};

} // namespace childmonitor::domain
