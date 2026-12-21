#include "ReportScheduler.h"

#include <algorithm>
#include <utility>

namespace childmonitor::application {
namespace {

bool isLater(const domain::ScheduledReportMark& left, const domain::ScheduledReportMark& right) {
    if (left.reportDate != right.reportDate) {
        return left.reportDate > right.reportDate;
    }
    return left.slotTime > right.slotTime;
}

} // namespace

void ReportSchedule::normalize() {
    std::sort(timesOfDay.begin(), timesOfDay.end());
    timesOfDay.erase(std::unique(timesOfDay.begin(), timesOfDay.end()), timesOfDay.end());
}

ReportScheduler::ReportScheduler(const domain::ILocalTime& localTime, ReportSchedule schedule,
                                 std::optional<domain::ScheduledReportMark> lastSent)
    : localTime_(localTime), schedule_(std::move(schedule)), lastSent_(lastSent) {
    schedule_.normalize();
}

std::optional<DueReport> ReportScheduler::dueReport(TimePoint now) const {
    if (schedule_.timesOfDay.empty()) {
        return std::nullopt;
    }
    const std::chrono::year_month_day today = localTime_.localDateOf(now);
    const std::chrono::seconds nowTod = localTime_.localTimeOfDay(now);
    const std::chrono::year_month_day yesterday{std::chrono::sys_days{today} -
                                                std::chrono::days{1}};

    const auto isSent = [this](std::chrono::year_month_day date, std::chrono::seconds slot) {
        if (!lastSent_) {
            return false;
        }
        if (date != lastSent_->reportDate) {
            return date < lastSent_->reportDate;
        }
        return slot <= lastSent_->slotTime;
    };

    // Latest slot of today that has elapsed and is not sent yet.
    for (auto it = schedule_.timesOfDay.rbegin(); it != schedule_.timesOfDay.rend(); ++it) {
        if (*it <= nowTod) {
            if (!isSent(today, *it)) {
                return DueReport{today, *it};
            }
            break; // the latest elapsed slot today is sent -> nothing else due today
        }
    }
    // Catch-up: latest slot of yesterday that is not sent yet.
    for (auto it = schedule_.timesOfDay.rbegin(); it != schedule_.timesOfDay.rend(); ++it) {
        if (!isSent(yesterday, *it)) {
            return DueReport{yesterday, *it};
        }
    }
    return std::nullopt;
}

void ReportScheduler::markSent(const domain::ScheduledReportMark& mark) {
    if (!lastSent_ || isLater(mark, *lastSent_)) {
        lastSent_ = mark;
    }
}

} // namespace childmonitor::application

