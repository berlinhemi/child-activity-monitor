#include "ActivityStatistics.h"

#include <algorithm>
#include <map>

namespace childmonitor::application {
namespace {

using TimePoint = std::chrono::system_clock::time_point;

ActivitySummary summarizeImpl(const std::vector<domain::ActivityInterval>& intervals,
                              TimePoint from, TimePoint to) {
    std::map<std::string, std::chrono::milliseconds> perProcess;
    std::chrono::milliseconds total{0};

    for (const auto& interval : intervals) {
        const TimePoint start = std::max(interval.start, from);
        const TimePoint end = std::min(interval.end, to);
        if (end <= start) {
            continue;
        }
        const auto duration =
            std::chrono::duration_cast<std::chrono::milliseconds>(end - start);
        perProcess[interval.process.exeName] += duration;
        total += duration;
    }

    ActivitySummary summary;
    summary.totalActive = std::chrono::duration_cast<std::chrono::seconds>(total);
    summary.processes.reserve(perProcess.size());
    for (const auto& [exeName, duration] : perProcess) {
        summary.processes.push_back(
            ProcessUsage{exeName, std::chrono::duration_cast<std::chrono::seconds>(duration)});
    }
    std::sort(summary.processes.begin(), summary.processes.end(),
              [](const ProcessUsage& left, const ProcessUsage& right) {
                  if (left.total != right.total) {
                      return left.total > right.total;
                  }
                  return left.exeName < right.exeName;
              });
    return summary;
}

} // namespace

ActivitySummary summarizeActivity(const std::vector<domain::ActivityInterval>& intervals) {
    return summarizeImpl(intervals, TimePoint::min(), TimePoint::max());
}

ActivitySummary summarizeActivity(const std::vector<domain::ActivityInterval>& intervals,
                                  TimePoint from, TimePoint to) {
    if (to <= from) {
        return {};
    }
    return summarizeImpl(intervals, from, to);
}

} // namespace childmonitor::application