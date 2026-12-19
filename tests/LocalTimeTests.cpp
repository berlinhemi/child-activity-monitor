#include <gtest/gtest.h>

#include <chrono>
#include <string>

#include "LocalTime.h"

namespace {

using namespace childmonitor::infrastructure;
using namespace std::chrono;

const year_month_day kDate = year{2026} / month{12} / day{19};

TEST(LocalTimeTest, DayRangeStartsAndEndsAtLocalMidnight) {
    const LocalDayRange range = localDayRange(kDate);

    EXPECT_LT(range.startUtc, range.endUtc);
    EXPECT_EQ(formatLocalClock(range.startUtc), "00:00");
    EXPECT_EQ(formatLocalClock(range.endUtc), "00:00");
    EXPECT_EQ(localDateOf(range.startUtc), kDate);
    EXPECT_EQ(localDateOf(range.endUtc - seconds{1}), kDate);

    // 23h / 24h / 25h depending on a DST transition on that date.
    const auto lengthHours = duration_cast<hours>(range.endUtc - range.startUtc).count();
    EXPECT_TRUE(lengthHours == 23 || lengthHours == 24 || lengthHours == 25);
}

TEST(LocalTimeTest, AdjacentDaysShareTheBoundary) {
    const LocalDayRange first = localDayRange(kDate);
    const LocalDayRange second = localDayRange(year{2026} / month{12} / day{20});

    EXPECT_EQ(first.endUtc, second.startUtc);
    EXPECT_EQ(localDateOf(second.startUtc), year{2026} / month{12} / day{20});
}

TEST(LocalTimeTest, FormatsClockWithLeadingZeros) {
    const LocalDayRange range = localDayRange(kDate);

    EXPECT_EQ(formatLocalClock(range.startUtc + hours{7} + minutes{5}), "07:05");
    EXPECT_EQ(formatLocalClock(range.startUtc + hours{23} + minutes{59}), "23:59");
}

TEST(LocalTimeTest, DayHoursCoverTheDayContiguously) {
    const LocalDayRange day = localDayRange(kDate);
    const auto hours = localDayHours(kDate);

    ASSERT_GE(hours.size(), 23u);
    ASSERT_LE(hours.size(), 25u);
    EXPECT_EQ(hours.front().startUtc, day.startUtc);
    EXPECT_EQ(hours.back().endUtc, day.endUtc);
    for (std::size_t i = 0; i < hours.size(); ++i) {
        EXPECT_LT(hours[i].startUtc, hours[i].endUtc);
        if (i + 1 < hours.size()) {
            EXPECT_EQ(hours[i].endUtc, hours[i + 1].startUtc);
        }
        const std::string label = formatLocalClock(hours[i].startUtc);
        ASSERT_EQ(label.size(), 5u);
        EXPECT_EQ(label.substr(3), "00");
    }
}

} // namespace