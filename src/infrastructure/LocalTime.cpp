#include "LocalTime.h"

#include <cstdio>
#include <ctime>

namespace childmonitor::infrastructure {
namespace {

std::chrono::system_clock::time_point localMidnightUtc(std::chrono::year_month_day date) {
    std::tm local{};
    local.tm_year = static_cast<int>(date.year()) - 1900;
    local.tm_mon = static_cast<int>(static_cast<unsigned>(date.month())) - 1;
    local.tm_mday = static_cast<int>(static_cast<unsigned>(date.day()));
    local.tm_isdst = -1;
    const std::time_t seconds = std::mktime(&local);
    if (seconds == static_cast<std::time_t>(-1)) {
        return {};
    }
    return std::chrono::system_clock::from_time_t(seconds);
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

LocalDayRange localDayRange(std::chrono::year_month_day localDate) {
    const std::chrono::sys_days day{localDate};
    const std::chrono::year_month_day next{day + std::chrono::days{1}};
    return LocalDayRange{localMidnightUtc(localDate), localMidnightUtc(next)};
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

} // namespace childmonitor::infrastructure