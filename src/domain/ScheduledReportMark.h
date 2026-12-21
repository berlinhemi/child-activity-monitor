#pragma once

#include <chrono>

namespace childmonitor::domain {

/// Local date and local time-of-day of the scheduled report that was delivered.
/// `slotTime` is the scheduled slot as seconds since local midnight.
struct ScheduledReportMark {
    std::chrono::year_month_day reportDate{};
    std::chrono::seconds slotTime{0};

    bool operator==(const ScheduledReportMark&) const = default;
};

} // namespace childmonitor::domain
