#include <gtest/gtest.h>

#include <chrono>
#include <optional>
#include <utility>
#include <vector>

#include "FakeLocalTime.h"
#include "ReportScheduler.h"
#include "TestSupport.h"

namespace {

using namespace childmonitor::application;
using namespace childmonitor::domain;
using namespace childmonitor::testing;
using std::chrono::hours;
using std::chrono::seconds;
using std::chrono::year_month_day;

const year_month_day kToday = std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{19};
const year_month_day kYesterday =
    std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{18};
const year_month_day kTomorrow =
    std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{20};

ReportSchedule scheduleOf(std::vector<seconds> times) {
    return ReportSchedule{std::move(times)};
}

ScheduledReportMark markOf(year_month_day date, seconds slot) {
    return ScheduledReportMark{date, slot};
}

TEST(ReportSchedulerTest, NotDueBeforeDailyTimeWhenYesterdayWasSent) {
    const FakeLocalTime localTime;
    const ReportScheduler scheduler(localTime, scheduleOf({hours{21}}),
                                    markOf(kYesterday, hours{21}));

    EXPECT_FALSE(scheduler.dueReport(utcAt(10, 0)).has_value());
    EXPECT_FALSE(scheduler.dueReport(utcAt(20, 59)).has_value());
}

TEST(ReportSchedulerTest, DueAtDailyTimeWhenNotSentToday) {
    const FakeLocalTime localTime;
    const ReportScheduler scheduler(localTime, scheduleOf({hours{21}}),
                                    markOf(kYesterday, hours{21}));

    EXPECT_EQ(scheduler.dueReport(utcAt(21, 0)), (DueReport{kToday, hours{21}}));
    EXPECT_EQ(scheduler.dueReport(utcAt(23, 59)), (DueReport{kToday, hours{21}}));
}

TEST(ReportSchedulerTest, CatchesUpYesterdayWhenNothingWasSent) {
    const FakeLocalTime localTime;
    const ReportScheduler neverSent(localTime, scheduleOf({hours{21}}), std::nullopt);
    EXPECT_EQ(neverSent.dueReport(utcAt(10, 0)), (DueReport{kYesterday, hours{21}}));

    const ReportScheduler sentTwoDaysAgo(
        localTime, scheduleOf({hours{21}}),
        markOf(std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{17},
               hours{21}));
    EXPECT_EQ(sentTwoDaysAgo.dueReport(utcAt(10, 0)), (DueReport{kYesterday, hours{21}}));
}

TEST(ReportSchedulerTest, MarkSentPreventsSecondDelivery) {
    const FakeLocalTime localTime;
    ReportScheduler scheduler(localTime, scheduleOf({hours{21}}), markOf(kYesterday, hours{21}));

    const auto due = scheduler.dueReport(utcAt(21, 0));
    ASSERT_EQ(due, (DueReport{kToday, hours{21}}));
    scheduler.markSent(markOf(due->reportDate, due->slotTime));

    EXPECT_FALSE(scheduler.dueReport(utcAt(21, 0)).has_value());
    EXPECT_FALSE(scheduler.dueReport(utcAt(23, 0)).has_value());
    EXPECT_EQ(scheduler.lastSent(), (markOf(kToday, hours{21})));
}

TEST(ReportSchedulerTest, FutureMarkedDateSuppressesDelivery) {
    const FakeLocalTime localTime;
    const ReportScheduler scheduler(localTime, scheduleOf({hours{21}}),
                                    markOf(kTomorrow, hours{21}));

    EXPECT_FALSE(scheduler.dueReport(utcAt(21, 0)).has_value());
}

TEST(ReportSchedulerTest, UsesLocalTimeZoneOffset) {
    // UTC+3: local 21:00 == 18:00 UTC.
    const FakeLocalTime localTime(std::chrono::minutes{180});
    const ReportScheduler scheduler(localTime, scheduleOf({hours{21}}),
                                    markOf(kYesterday, hours{21}));

    EXPECT_FALSE(scheduler.dueReport(utcTime(2026, 12, 19, 17, 59)).has_value());
    EXPECT_EQ(scheduler.dueReport(utcTime(2026, 12, 19, 18, 0)), (DueReport{kToday, hours{21}}));
}

TEST(ReportSchedulerTest, EmptyScheduleIsNeverDue) {
    const FakeLocalTime localTime;
    const ReportScheduler scheduler(localTime, scheduleOf({}), std::nullopt);

    EXPECT_FALSE(scheduler.dueReport(utcAt(10, 0)).has_value());
    EXPECT_FALSE(scheduler.dueReport(utcAt(21, 0)).has_value());
}

TEST(ReportSchedulerTest, NormalizesUnsortedAndDuplicateTimes) {
    const FakeLocalTime localTime;
    const ReportScheduler scheduler(localTime, scheduleOf({hours{21}, hours{9}, hours{9}}),
                                    markOf(kYesterday, hours{21}));

    EXPECT_FALSE(scheduler.dueReport(utcAt(8, 59)).has_value());
    EXPECT_EQ(scheduler.dueReport(utcAt(9, 0)), (DueReport{kToday, hours{9}}));
}

TEST(ReportSchedulerTest, TriggerEachSlotOfTheDay) {
    const FakeLocalTime localTime;
    ReportScheduler scheduler(localTime, scheduleOf({hours{9}, hours{13}, hours{18}, hours{21}}),
                              markOf(kYesterday, hours{21}));

    EXPECT_FALSE(scheduler.dueReport(utcAt(8, 0)).has_value());

    auto due = scheduler.dueReport(utcAt(9, 0));
    ASSERT_EQ(due, (DueReport{kToday, hours{9}}));
    scheduler.markSent(markOf(due->reportDate, due->slotTime));
    EXPECT_FALSE(scheduler.dueReport(utcAt(10, 0)).has_value());
    EXPECT_FALSE(scheduler.dueReport(utcAt(12, 59)).has_value());

    due = scheduler.dueReport(utcAt(13, 0));
    ASSERT_EQ(due, (DueReport{kToday, hours{13}}));
    scheduler.markSent(markOf(due->reportDate, due->slotTime));
    EXPECT_FALSE(scheduler.dueReport(utcAt(14, 0)).has_value());

    due = scheduler.dueReport(utcAt(18, 0));
    ASSERT_EQ(due, (DueReport{kToday, hours{18}}));
    scheduler.markSent(markOf(due->reportDate, due->slotTime));

    due = scheduler.dueReport(utcAt(21, 0));
    ASSERT_EQ(due, (DueReport{kToday, hours{21}}));
    scheduler.markSent(markOf(due->reportDate, due->slotTime));
    EXPECT_FALSE(scheduler.dueReport(utcAt(23, 0)).has_value());
}

TEST(ReportSchedulerTest, NextDayStartsAgainAfterLastSlotSent) {
    const FakeLocalTime localTime;
    ReportScheduler scheduler(localTime, scheduleOf({hours{9}, hours{21}}),
                              markOf(kToday, hours{21}));

    EXPECT_FALSE(scheduler.dueReport(utcTime(2026, 12, 20, 8, 0)).has_value());
    EXPECT_EQ(scheduler.dueReport(utcTime(2026, 12, 20, 9, 0)), (DueReport{kTomorrow, hours{9}}));
}

TEST(ReportSchedulerTest, CatchUpMissedEveningSlotBeforeFirstSlotToday) {
    const FakeLocalTime localTime;
    // Last sent: kToday at 13:00; the 21:00 slot was missed (PC off in the evening).
    ReportScheduler scheduler(localTime, scheduleOf({hours{9}, hours{21}}),
                              markOf(kToday, hours{13}));

    // Tomorrow 08:00: the 21:00 slot of kToday was missed -> catch-up for kToday.
    EXPECT_EQ(scheduler.dueReport(utcTime(2026, 12, 20, 8, 0)), (DueReport{kToday, hours{21}}));
}

TEST(ReportSchedulerTest, ElapsedSlotTodayTakesPrecedenceOverMissedYesterdaySlot) {
    const FakeLocalTime localTime;
    ReportScheduler scheduler(localTime, scheduleOf({hours{9}, hours{21}}),
                              markOf(kToday, hours{13}));

    // Tomorrow 10:00: today's 09:00 slot is already elapsed -> send today's report,
    // the missed kToday 21:00 slot is not re-sent.
    EXPECT_EQ(scheduler.dueReport(utcTime(2026, 12, 20, 10, 0)), (DueReport{kTomorrow, hours{9}}));
}

} // namespace
