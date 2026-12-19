#pragma once

#include <chrono>
#include <string>
#include <vector>

#include "ActivityInterval.h"

namespace childmonitor::application {

/// Total active time of one executable.
struct ProcessUsage {
    std::string exeName;
    std::chrono::seconds total{0};

    bool operator==(const ProcessUsage&) const = default;
};

/// Active time summary. `processes` is sorted by total time descending,
/// ties broken by executable name ascending.
struct ActivitySummary {
    std::chrono::seconds totalActive{0};
    std::vector<ProcessUsage> processes;

    bool operator==(const ActivitySummary&) const = default;
};

/// Aggregates the intervals as recorded (no clipping).
ActivitySummary summarizeActivity(const std::vector<domain::ActivityInterval>& intervals);

/// Aggregates the part of each interval that lies inside [from, to);
/// returns an empty summary when `to <= from`.
ActivitySummary summarizeActivity(const std::vector<domain::ActivityInterval>& intervals,
                                  std::chrono::system_clock::time_point from,
                                  std::chrono::system_clock::time_point to);

} // namespace childmonitor::application