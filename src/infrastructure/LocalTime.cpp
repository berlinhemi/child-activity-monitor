#include "LocalTime.h"

#include <algorithm>
#include <cstdio>
#include <ctime>

namespace childmonitor::infrastructure {
namespace {

std::chrono::system_clock::time_point localTimeUtc(std::chrono::year_month_day date, int hour) {
    std::tm local{};
    local.tm_year = static_cast<int>(date.year()) - 1900;
    local.tm_mon = static_cast<int>(static_cast<unsigned>(date.month())) - 1;
    local.tm_mday = static_cast<int>(static_cast<unsigned>(date.day()));
    local.tm_hour = hour;
    local.tm_isdst = -1;
    const std::time_t seconds = std::mktime(&local);
    if (seconds == static_cast<std::time_t>(-1)) {
        return {};
    }
    return std::chrono::system_clock::from_time_t(seconds);
}

std::chrono::system_clock::time_point localMidnightUtc(std::chrono::year_month_day date) {
    return localTimeUtc(date, 0);
}

} // namespace

std::chrono::year_month_day localDateOf(std::chrono::system_clock::time_point utc) {
    const std::time_t time = std::chrono::system_clock::to_time_t(utc);
    std::tm local{};
    localtime_s(&local, &time);
    return std::chrono::year_month_day{
        std::chrono::year{local.tm_year + 1900} /
        std::chrono::month{static_cast<unsigned>(local.tm_mon + 1)} /
        std::chrono::day{static_cast<unsigned>(local.tm_mday)}};
}

std::chrono::seconds localTimeOfDay(std::chrono::system_clock::time_point utc) {
    const std::time_t time = std::chrono::system_clock::to_time_t(utc);
    std::tm local{};
    localtime_s(&local, &time);
    return std::chrono::hours{local.tm_hour} + std::chrono::minutes{local.tm_min} +
           std::chrono::seconds{local.tm_sec};
}

LocalDayRange localDayRange(std::chrono::year_month_day localDate) {
    const std::chrono::sys_days day{localDate};
    const std::chrono::year_month_day next{day + std::chrono::days{1}};
    return LocalDayRange{localMidnightUtc(localDate), localMidnightUtc(next)};
}

std::vector<LocalDayRange> localDayHours(std::chrono::year_month_day localDate) {
    std::vector<std::chrono::system_clock::time_point> boundaries;
    boundaries.reserve(26);
    for (int hour = 0; hour < 24; ++hour) {
        boundaries.push_back(localTimeUtc(localDate, hour));
    }
    boundaries.push_back(localDayRange(localDate).endUtc);
    std::sort(boundaries.begin(), boundaries.end());
    boundaries.erase(std::unique(boundaries.begin(), boundaries.end()), boundaries.end());

    std::vector<LocalDayRange> slots;
    slots.reserve(boundaries.size());
    for (std::size_t i = 0; i + 1 < boundaries.size(); ++i) {
        if (boundaries[i + 1] > boundaries[i]) {
            slots.push_back(LocalDayRange{boundaries[i], boundaries[i + 1]});
        }
    }
    return slots;
}

std::string formatLocalClock(std::chrono::system_clock::time_point utc) {
    const std::time_t time = std::chrono::system_clock::to_time_t(utc);
    std::tm local{};
    localtime_s(&local, &time);
    char buffer[16];
    const int written =
        std::snprintf(buffer, sizeof(buffer), "%02d:%02d", local.tm_hour, local.tm_min);
    if (written <= 0 || written >= static_cast<int>(sizeof(buffer))) {
        return {};
    }
    return std::string(buffer, static_cast<std::size_t>(written));
}

std::chrono::year_month_day LocalTimeAdapter::localDateOf(
    std::chrono::system_clock::time_point utc) const {
    return ::childmonitor::infrastructure::localDateOf(utc);
}

std::chrono::seconds LocalTimeAdapter::localTimeOfDay(
    std::chrono::system_clock::time_point utc) const {
    return ::childmonitor::infrastructure::localTimeOfDay(utc);
}

domain::UtcRange LocalTimeAdapter::localDayRange(std::chrono::year_month_day localDate) const {
    const LocalDayRange range = ::childmonitor::infrastructure::localDayRange(localDate);
    return domain::UtcRange{range.startUtc, range.endUtc};
}

std::vector<domain::UtcRange> LocalTimeAdapter::localDayHours(
    std::chrono::year_month_day localDate) const {
    const std::vector<LocalDayRange> hours = ::childmonitor::infrastructure::localDayHours(localDate);
    std::vector<domain::UtcRange> result;
    result.reserve(hours.size());
    for (const auto& hour : hours) {
        result.push_back(domain::UtcRange{hour.startUtc, hour.endUtc});
    }
    return result;
}

std::string LocalTimeAdapter::formatClock(std::chrono::system_clock::time_point utc) const {
    return ::childmonitor::infrastructure::formatLocalClock(utc);
}

} // namespace childmonitor::infrastructure