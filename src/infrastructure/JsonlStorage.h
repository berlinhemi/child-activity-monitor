#pragma once

#include <chrono>
#include <filesystem>

#include "IStorage.h"
#include "IStorageRetention.h"

namespace childmonitor::infrastructure {

/// JSONL adapter: one JSON object per line, appended to a day file
/// (`activity-YYYY-MM-DD.jsonl`, UTC date of the interval start) and to
/// `sessions.jsonl`. Also prunes old data for retention.
class JsonlStorage final : public domain::IStorage, public domain::IStorageRetention {
public:
    /// All files live in `dataDir`; the directory is created when missing.
    explicit JsonlStorage(std::filesystem::path dataDir);

    void appendActivityInterval(const domain::ActivityInterval& interval) override;
    std::vector<domain::ActivityInterval> loadActivityIntervals(
        std::chrono::year_month_day date) const override;
    void appendSession(const domain::Session& session) override;
    std::vector<domain::Session> loadSessions() const override;

    /// Deletes `activity-YYYY-MM-DD.jsonl` files whose UTC date is before the UTC
    /// date of `cutoffUtc` and atomically rewrites `sessions.jsonl` keeping only
    /// sessions with timestamp >= cutoffUtc. Malformed lines are dropped.
    void pruneBefore(std::chrono::system_clock::time_point cutoffUtc) override;

private:
    std::filesystem::path dataDir_;
};

} // namespace childmonitor::infrastructure
