#pragma once

#include <chrono>
#include <optional>

#include "ILocalTime.h"

namespace childmonitor::application {

/// Decides when the daily report is due. Rules:
///  - today's report becomes due at dailyReportTime (local);
///  - if today's report is not due yet and yesterday's was not sent, yesterday's is due;
///  - a report for a date already marked sent is not due again.
class ReportScheduler final {
public:
    using TimePoint = std::chrono::system_clock::time_point;

    ReportScheduler(const domain::ILocalTime& localTime, std::chrono::seconds dailyReportTime,
                    std::optional<std::chrono::year_month_day> lastSentDate = std::nullopt);

    /// Local date of the report that should be sent now, or std::nullopt.
    std::optional<std::chrono::year_month_day> dueReportDate(TimePoint now) const;

    /// Records that the report for `date` was sent (keeps the latest date).
    void markSent(std::chrono::year_month_day date);

    std::optional<std::chrono::year_month_day> lastSentDate() const { return lastSent_; }

private:
    const domain::ILocalTime& localTime_;
    std::chrono::seconds dailyReportTime_;
    std::optional<std::chrono::year_month_day> lastSent_;
};

} // namespace childmonitor::application
