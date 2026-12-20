#include <gtest/gtest.h>

#include <chrono>
#include <optional>

#include "FakeLocalTime.h"
#include "ReportScheduler.h"
#include "TestSupport.h"

namespace {

using namespace childmonitor::application;
using namespace childmonitor::testing;
using std::chrono::year_month_day;

const year_month_day kToday = std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{19};
const year_month_day kYesterday =
    std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{18};
const year_month_day kTomorrow =
    std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{20};

TEST(ReportSchedulerTest, NotDueBeforeDailyTimeWhenYesterdayWasSent) {
    const FakeLocalTime localTime;
    const ReportScheduler scheduler(localTime, std::chrono::hours{21}, kYesterday);

    EXPECT_FALSE(scheduler.dueReportDate(utcAt(10, 0)).has_value());
    EXPECT_FALSE(scheduler.dueReportDate(utcAt(20, 59)).has_value());
}

TEST(ReportSchedulerTest, DueAtDailyTimeWhenNotSentToday) {
    const FakeLocalTime localTime;
    const ReportScheduler scheduler(localTime, std::chrono::hours{21}, kYesterday);

    EXPECT_EQ(scheduler.dueReportDate(utcAt(21, 0)), kToday);
    EXPECT_EQ(scheduler.dueReportDate(utcAt(23, 59)), kToday);
}

TEST(ReportSchedulerTest, CatchesUpYesterdayWhenNothingWasSent) {
    const FakeLocalTime localTime;
    const ReportScheduler neverSent(localTime, std::chrono::hours{21}, std::nullopt);
    EXPECT_EQ(neverSent.dueReportDate(utcAt(10, 0)), kYesterday);

    const ReportScheduler sentTwoDaysAgo(localTime, std::chrono::hours{21},
                                         std::chrono::year{2026} / std::chrono::month{12} /
                                             std::chrono::day{17});
    EXPECT_EQ(sentTwoDaysAgo.dueReportDate(utcAt(10, 0)), kYesterday);
}

TEST(ReportSchedulerTest, MarkSentPreventsSecondDelivery) {
    const FakeLocalTime localTime;
    ReportScheduler scheduler(localTime, std::chrono::hours{21}, kYesterday);

    const auto due = scheduler.dueReportDate(utcAt(21, 0));
    ASSERT_EQ(due, kToday);
    scheduler.markSent(*due);

    EXPECT_FALSE(scheduler.dueReportDate(utcAt(21, 0)).has_value());
    EXPECT_FALSE(scheduler.dueReportDate(utcAt(23, 0)).has_value());
    EXPECT_EQ(scheduler.lastSentDate(), kToday);
}

TEST(ReportSchedulerTest, FutureMarkedDateSuppressesDelivery) {
    const FakeLocalTime localTime;
    const ReportScheduler scheduler(localTime, std::chrono::hours{21}, kTomorrow);

    EXPECT_FALSE(scheduler.dueReportDate(utcAt(21, 0)).has_value());
}

TEST(ReportSchedulerTest, UsesLocalTimeZoneOffset) {
    // UTC+3: local 21:00 == 18:00 UTC.
    const FakeLocalTime localTime(std::chrono::minutes{180});
    const ReportScheduler scheduler(localTime, std::chrono::hours{21}, kYesterday);

    EXPECT_FALSE(scheduler.dueReportDate(utcTime(2026, 12, 19, 17, 59)).has_value());
    EXPECT_EQ(scheduler.dueReportDate(utcTime(2026, 12, 19, 18, 0)), kToday);
}

} // namespace
