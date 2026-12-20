#pragma once

#include <chrono>
#include <cstdio>
#include <string>
#include <vector>

#include "ILocalTime.h"

namespace childmonitor::testing {

/// Deterministic ILocalTime with a fixed UTC offset (no DST).
class FakeLocalTime final : public domain::ILocalTime {
public:
    explicit FakeLocalTime(std::chrono::minutes offset = std::chrono::minutes{0})
        : offset_(offset) {}

    std::chrono::year_month_day localDateOf(
        std::chrono::system_clock::time_point utc) const override {
        return std::chrono::year_month_day{std::chrono::floor<std::chrono::days>(utc + offset_)};
    }

    std::chrono::seconds localTimeOfDay(
        std::chrono::system_clock::time_point utc) const override {
        const auto local = utc + offset_;
        const auto dayStart = std::chrono::floor<std::chrono::days>(local);
        return std::chrono::duration_cast<std::chrono::seconds>(local - dayStart);
    }

    domain::UtcRange localDayRange(std::chrono::year_month_day localDate) const override {
        const std::chrono::sys_days day{localDate};
        const auto start = std::chrono::system_clock::time_point{day} - offset_;
        return domain::UtcRange{start, start + std::chrono::hours{24}};
    }

    std::vector<domain::UtcRange> localDayHours(
        std::chrono::year_month_day localDate) const override {
        const domain::UtcRange day = localDayRange(localDate);
        std::vector<domain::UtcRange> slots;
        slots.reserve(24);
        for (int hour = 0; hour < 24; ++hour) {
            const auto start = day.startUtc + std::chrono::hours{hour};
            slots.push_back(domain::UtcRange{start, start + std::chrono::hours{1}});
        }
        return slots;
    }

    std::string formatClock(std::chrono::system_clock::time_point utc) const override {
        const long long seconds = localTimeOfDay(utc).count();
        char buffer[16];
        std::snprintf(buffer, sizeof(buffer), "%02lld:%02lld", seconds / 3600,
                      (seconds % 3600) / 60);
        return buffer;
    }

private:
    std::chrono::minutes offset_;
};

} // namespace childmonitor::testing