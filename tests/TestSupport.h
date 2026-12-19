#pragma once

#include <chrono>

namespace childmonitor::testing {

/// UTC time point on 2026-12-19 at hour:minute:second.
inline std::chrono::system_clock::time_point utcAt(int hour, int minute, int second = 0) {
    using namespace std::chrono;
    return sys_days{year{2026} / month{12} / day{19}} + hours{hour} + minutes{minute} +
           seconds{second};
}

} // namespace childmonitor::testing