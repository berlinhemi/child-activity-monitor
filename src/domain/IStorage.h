#pragma once

#include <chrono>
#include <vector>

#include "ActivityInterval.h"
#include "Session.h"

namespace childmonitor::domain {

/// Persistence abstraction (JSONL files in infrastructure).
class IStorage {
public:
    virtual ~IStorage() = default;

    /// Appends one activity interval to the day file `activity-YYYY-MM-DD.jsonl`.
    virtual void appendActivityInterval(const ActivityInterval& interval) = 0;

    /// Loads all activity intervals recorded for the given day.
    virtual std::vector<ActivityInterval> loadActivityIntervals(
        std::chrono::year_month_day date) const = 0;

    /// Appends one session event to `sessions.jsonl`.
    virtual void appendSession(const Session& session) = 0;

    /// Loads all stored session events.
    virtual std::vector<Session> loadSessions() const = 0;
};

} // namespace childmonitor::domain
