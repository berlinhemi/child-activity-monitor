#pragma once

#include <filesystem>

#include "IStorage.h"

namespace childmonitor::infrastructure {

/// JSONL adapter: one JSON object per line, appended to a day file
/// (`activity-YYYY-MM-DD.jsonl`, UTC date of the interval start) and to
/// `sessions.jsonl`.
class JsonlStorage final : public domain::IStorage {
public:
    /// All files live in `dataDir`; the directory is created when missing.
    explicit JsonlStorage(std::filesystem::path dataDir);

    void appendActivityInterval(const domain::ActivityInterval& interval) override;
    std::vector<domain::ActivityInterval> loadActivityIntervals(
        std::chrono::year_month_day date) const override;
    void appendSession(const domain::Session& session) override;
    std::vector<domain::Session> loadSessions() const override;

private:
    std::filesystem::path dataDir_;
};

} // namespace childmonitor::infrastructure