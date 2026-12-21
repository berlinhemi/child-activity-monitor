#pragma once

#include <chrono>
#include <optional>
#include <vector>

#include "ILocalTime.h"
#include "ScheduledReportMark.h"

namespace childmonitor::application {

/// Local-time-of-day schedule for scheduled reports (seconds since local midnight).
struct ReportSchedule {
    std::vector<std::chrono::seconds> timesOfDay;

    /// Sorts the times and removes duplicates.
    void normalize();
};

/// A scheduled report that is due now.
struct DueReport {
    std::chrono::year_month_day reportDate{};
    std::chrono::seconds slotTime{0};

    bool operator==(const DueReport&) const = default;
};

/// Decides when scheduled reports are due. Rules:
///  - the latest schedule slot of today (local) that is <= now becomes due;
///  - if today has nothing due, the latest unsent slot of yesterday is due
///    (catch-up after the PC was off);
///  - slots already covered by the last sent mark are not due again.
class ReportScheduler final {
public:
    using TimePoint = std::chrono::system_clock::time_point;

    ReportScheduler(const domain::ILocalTime& localTime, ReportSchedule schedule,
                    std::optional<domain::ScheduledReportMark> lastSent = std::nullopt);

    /// Report that should be sent now, or std::nullopt.
    std::optional<DueReport> dueReport(TimePoint now) const;

    /// Records that the report for the given slot was sent (keeps the latest mark).
    void markSent(const domain::ScheduledReportMark& mark);

    std::optional<domain::ScheduledReportMark> lastSent() const { return lastSent_; }

private:
    const domain::ILocalTime& localTime_;
    ReportSchedule schedule_;
    std::optional<domain::ScheduledReportMark> lastSent_;
};

} // namespace childmonitor::application

