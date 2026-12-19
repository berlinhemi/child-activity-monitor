#pragma once

#include <chrono>
#include <string>
#include <vector>

namespace childmonitor::infrastructure {

/// Half-open local calendar day [startUtc, endUtc).
struct LocalDayRange {
    std::chrono::system_clock::time_point startUtc;
    std::chrono::system_clock::time_point endUtc;
};

/// Local calendar date of the given UTC moment.
std::chrono::year_month_day localDateOf(std::chrono::system_clock::time_point utc);

/// UTC boundaries of a local calendar day (local midnight to next local midnight,
/// DST-aware through mktime).
LocalDayRange localDayRange(std::chrono::year_month_day localDate);

/// Hour slots covering the same range as localDayRange(localDate), one per
/// existing local hour (23-25 per day; hours swallowed by a DST transition are
/// merged into a neighbouring slot).
std::vector<LocalDayRange> localDayHours(std::chrono::year_month_day localDate);

/// Local "HH:MM" label for a UTC time point.
std::string formatLocalClock(std::chrono::system_clock::time_point utc);

} // namespace childmonitor::infrastructure