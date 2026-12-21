#pragma once

#include <chrono>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "ActivityStatistics.h"
#include "IStorage.h"
#include "Session.h"

namespace childmonitor::application {

/// UTC boundaries of one local hour inside the day.
struct HourSlot {
    std::chrono::system_clock::time_point startUtc;
    std::chrono::system_clock::time_point endUtc;
};

/// Activity summary of a single hour that had non-zero active time.
struct HourActivity {
    std::chrono::system_clock::time_point hourStartUtc;
    std::chrono::system_clock::time_point hourEndUtc;
    ActivitySummary activity;

    bool operator==(const HourActivity&) const = default;
};

/// Plain-data snapshot of one local day used to render the text report.
struct DailyReport {
    std::chrono::year_month_day date{};
    /// Time the computer was on (Boot/Resume .. Shutdown/Sleep), clipped to the day.
    std::chrono::seconds totalOn{0};
    /// Active time clipped to the day.
    ActivitySummary activity;
    /// Hours with non-zero active time, in chronological order.
    std::vector<HourActivity> hours;
    /// Session events inside the day, sorted by timestamp.
    std::vector<domain::Session> sessions;

    bool operator==(const DailyReport&) const = default;
};

/// Builds the report for a local calendar day whose UTC boundaries are
/// [fromUtc, toUtc). Activity intervals are loaded from every UTC day file
/// that may contain intervals overlapping the range and clipped to it.
/// An on-period without a closing Shutdown/Sleep is closed at `now`.
/// When `hourSlots` is non-empty, intervals are also summarized per slot
/// (slots without active time are omitted from `hours`).
DailyReport buildDailyReport(domain::IStorage& storage,
                             std::chrono::year_month_day localDate,
                             std::chrono::system_clock::time_point fromUtc,
                             std::chrono::system_clock::time_point toUtc,
                             std::chrono::system_clock::time_point now,
                             const std::vector<HourSlot>& hourSlots = {});

/// Formats a duration as "2 ч 15 мин" / "45 мин" / "30 сек" (never negative).
std::string formatDuration(std::chrono::seconds duration);

/// Renders the report as plain text. `formatClock` maps a UTC time point to
/// the local "HH:MM" label used in the session list.
std::string formatDailyReport(
    const DailyReport& report,
    const std::function<std::string(std::chrono::system_clock::time_point)>& formatClock);

/// Renders a compact report with only the per-hour statistics (date header plus
/// the "По часам:" section, up to `topApps` applications per hour). Used for
/// Telegram delivery.
std::string formatHourlyReport(
    const DailyReport& report,
    const std::function<std::string(std::chrono::system_clock::time_point)>& formatClock,
    std::size_t topApps = 3);

} // namespace childmonitor::application