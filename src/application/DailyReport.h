#pragma once

#include <chrono>
#include <functional>
#include <string>
#include <vector>

#include "ActivityStatistics.h"
#include "IStorage.h"
#include "Session.h"

namespace childmonitor::application {

/// Plain-data snapshot of one local day used to render the text report.
struct DailyReport {
    std::chrono::year_month_day date{};
    /// Time the computer was on (Boot/Resume .. Shutdown/Sleep), clipped to the day.
    std::chrono::seconds totalOn{0};
    /// Active time clipped to the day.
    ActivitySummary activity;
    /// Session events inside the day, sorted by timestamp.
    std::vector<domain::Session> sessions;

    bool operator==(const DailyReport&) const = default;
};

/// Builds the report for a local calendar day whose UTC boundaries are
/// [fromUtc, toUtc). Activity intervals are loaded from every UTC day file
/// that may contain intervals overlapping the range and clipped to it.
/// An on-period without a closing Shutdown/Sleep is closed at `now`.
DailyReport buildDailyReport(domain::IStorage& storage,
                             std::chrono::year_month_day localDate,
                             std::chrono::system_clock::time_point fromUtc,
                             std::chrono::system_clock::time_point toUtc,
                             std::chrono::system_clock::time_point now);

/// Formats a duration as "2 ч 15 мин" / "45 мин" / "30 сек" (never negative).
std::string formatDuration(std::chrono::seconds duration);

/// Renders the report as plain text. `formatClock` maps a UTC time point to
/// the local "HH:MM" label used in the session list.
std::string formatDailyReport(
    const DailyReport& report,
    const std::function<std::string(std::chrono::system_clock::time_point)>& formatClock);

} // namespace childmonitor::application