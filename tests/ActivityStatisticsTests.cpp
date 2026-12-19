#include <gtest/gtest.h>

#include <chrono>
#include <vector>

#include "ActivityStatistics.h"
#include "TestSupport.h"

namespace {

using namespace childmonitor::application;
using namespace childmonitor::domain;
using namespace childmonitor::testing;

const ProcessInfo kNotepad{1, "notepad.exe", "Untitled - Notepad"};
const ProcessInfo kBrowser{2, "chrome.exe", "Example - Chrome"};

ActivityInterval interval(int startHour, int startMinute, int endHour, int endMinute,
                          const ProcessInfo& process) {
    return ActivityInterval{utcAt(startHour, startMinute), utcAt(endHour, endMinute), process};
}

TEST(ActivityStatisticsTest, SumsActiveTimePerExecutable) {
    const std::vector<ActivityInterval> intervals{
        interval(10, 0, 10, 10, kNotepad),
        interval(10, 10, 10, 15, kBrowser),
        interval(10, 15, 10, 18, kNotepad),
    };

    const ActivitySummary summary = summarizeActivity(intervals);

    EXPECT_EQ(summary.totalActive, std::chrono::minutes{18});
    EXPECT_EQ(summary.processes, (std::vector<ProcessUsage>{
                                     {"notepad.exe", std::chrono::minutes{13}},
                                     {"chrome.exe", std::chrono::minutes{5}},
                                 }));
}

TEST(ActivityStatisticsTest, ClipsIntervalsToRequestedRange) {
    const std::vector<ActivityInterval> intervals{interval(10, 0, 11, 0, kNotepad)};

    const ActivitySummary summary =
        summarizeActivity(intervals, utcAt(10, 30), utcAt(10, 45));

    EXPECT_EQ(summary.totalActive, std::chrono::minutes{15});
    EXPECT_EQ(summary.processes, (std::vector<ProcessUsage>{{"notepad.exe", std::chrono::minutes{15}}}));
}

TEST(ActivityStatisticsTest, IgnoresIntervalsOutsideTheRange) {
    const std::vector<ActivityInterval> intervals{interval(10, 0, 11, 0, kNotepad)};

    const ActivitySummary summary = summarizeActivity(intervals, utcAt(12, 0), utcAt(13, 0));

    EXPECT_EQ(summary.totalActive, std::chrono::seconds::zero());
    EXPECT_TRUE(summary.processes.empty());
}

TEST(ActivityStatisticsTest, SortsByTotalDescendingThenByNameAscending) {
    const std::vector<ActivityInterval> intervals{
        interval(10, 0, 10, 5, ProcessInfo{3, "b.exe", "B"}),
        interval(10, 5, 10, 10, ProcessInfo{4, "a.exe", "A"}),
        interval(10, 10, 10, 17, ProcessInfo{5, "c.exe", "C"}),
    };

    const ActivitySummary summary = summarizeActivity(intervals);

    EXPECT_EQ(summary.totalActive, std::chrono::minutes{17});
    EXPECT_EQ(summary.processes, (std::vector<ProcessUsage>{
                                     {"c.exe", std::chrono::minutes{7}},
                                     {"a.exe", std::chrono::minutes{5}},
                                     {"b.exe", std::chrono::minutes{5}},
                                 }));
}

TEST(ActivityStatisticsTest, EmptyInputProducesZeroSummary) {
    const ActivitySummary summary = summarizeActivity({});

    EXPECT_EQ(summary.totalActive, std::chrono::seconds::zero());
    EXPECT_TRUE(summary.processes.empty());
}

TEST(ActivityStatisticsTest, SkipsZeroLengthIntervals) {
    const std::vector<ActivityInterval> intervals{
        ActivityInterval{utcAt(10, 0), utcAt(10, 0), kNotepad},
    };

    const ActivitySummary summary = summarizeActivity(intervals);

    EXPECT_EQ(summary.totalActive, std::chrono::seconds::zero());
    EXPECT_TRUE(summary.processes.empty());
}

TEST(ActivityStatisticsTest, InvertedRangeReturnsEmptySummary) {
    const std::vector<ActivityInterval> intervals{interval(10, 0, 11, 0, kNotepad)};

    const ActivitySummary summary = summarizeActivity(intervals, utcAt(11, 0), utcAt(10, 0));

    EXPECT_EQ(summary.totalActive, std::chrono::seconds::zero());
    EXPECT_TRUE(summary.processes.empty());
}

} // namespace