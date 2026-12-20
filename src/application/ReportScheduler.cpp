#include "ReportScheduler.h"

namespace childmonitor::application {

ReportScheduler::ReportScheduler(const domain::ILocalTime& localTime,
                                 std::chrono::seconds dailyReportTime,
                                 std::optional<std::chrono::year_month_day> lastSentDate)
    : localTime_(localTime), dailyReportTime_(dailyReportTime), lastSent_(lastSentDate) {}

std::optional<std::chrono::year_month_day> ReportScheduler::dueReportDate(TimePoint now) const {
    const std::chrono::year_month_day today = localTime_.localDateOf(now);
    if (lastSent_ && *lastSent_ >= today) {
        return std::nullopt;
    }
    if (localTime_.localTimeOfDay(now) >= dailyReportTime_) {
        return today;
    }
    const std::chrono::year_month_day yesterday{std::chrono::sys_days{today} -
                                                std::chrono::days{1}};
    if (!lastSent_ || *lastSent_ < yesterday) {
        return yesterday;
    }
    return std::nullopt;
}

void ReportScheduler::markSent(std::chrono::year_month_day date) {
    if (!lastSent_ || date > *lastSent_) {
        lastSent_ = date;
    }
}

} // namespace childmonitor::application
