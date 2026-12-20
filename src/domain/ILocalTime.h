#pragma once

#include <chrono>
#include <string>
#include <vector>

namespace childmonitor::domain {

/// Half-open UTC interval [startUtc, endUtc).
struct UtcRange {
    std::chrono::system_clock::time_point startUtc;
    std::chrono::system_clock::time_point endUtc;
};

/// Local-time (time zone) abstraction so application logic can work with local
/// days/hours without platform APIs.
class ILocalTime {
public:
    virtual ~ILocalTime() = default;

    /// Local calendar date of the given UTC moment.
    virtual std::chrono::year_month_day localDateOf(
        std::chrono::system_clock::time_point utc) const = 0;

    /// Seconds since local midnight for the given UTC moment.
    virtual std::chrono::seconds localTimeOfDay(
        std::chrono::system_clock::time_point utc) const = 0;

    /// UTC boundaries of a local calendar day (DST-aware).
    virtual UtcRange localDayRange(std::chrono::year_month_day localDate) const = 0;

    /// Hour slots covering the same range as localDayRange(localDate).
    virtual std::vector<UtcRange> localDayHours(std::chrono::year_month_day localDate) const = 0;

    /// Local "HH:MM" label for a UTC time point.
    virtual std::string formatClock(std::chrono::system_clock::time_point utc) const = 0;
};

} // namespace childmonitor::domain
