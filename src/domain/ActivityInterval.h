#pragma once

#include <chrono>

#include "ProcessInfo.h"

namespace childmonitor::domain {

/// Continuous period during which the same process/window was active.
struct ActivityInterval {
    std::chrono::system_clock::time_point start;
    std::chrono::system_clock::time_point end;
    ProcessInfo process;

    bool operator==(const ActivityInterval&) const = default;
};

} // namespace childmonitor::domain
