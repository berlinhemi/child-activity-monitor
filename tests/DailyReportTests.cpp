#include <gtest/gtest.h>

#include <chrono>
#include <vector>

#include "DailyReport.h"
#include "DomainMocks.h"
#include "TestSupport.h"

namespace {

using namespace childmonitor::application;
using namespace childmonitor::domain;
using namespace childmonitor::testing;
using ::testing::NiceMock;
using ::testing::Return;

const ProcessInfo kNotepad{42, "notepad.exe", "Untitled - Notepad"};
const ProcessInfo kBrowser{77, "chrome.exe", "Example - Chrome"};
const ProcessInfo kFirefox{91, "firefox.exe", "Mozilla Firefox"};

const std::chrono::year_month_day kLocalDate =
    std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{19};
const std::chrono::year_month_day kUtcDay18 =
    std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{18};

class DailyReportTest : public ::testing::Test {
protected:
    NiceMock<MockStorage> storage_;
};

TEST_F(DailyReportTest, ClipsActivityToLocalDayLoadedFromAdjacentUtcFiles) {
    // Local day 2026-12-19 in UTC+3 is [2026-12-18T21:00Z, 2026-12-19T21:00Z).
    const auto from = utcTime(2026, 12, 18, 21, 0);
    const auto to = utcTime(2026, 12, 19, 21, 0);

    EXPECT_CALL(storage_, loadActivityIntervals(kUtcDay18))
        .WillOnce(Return(std::vector<ActivityInterval>{
            {utcTime(2026, 12, 18, 20, 0), utcTime(2026, 12, 18, 22, 0), kNotepad}}));
    EXPECT_CALL(storage_, loadActivityIntervals(kLocalDate))
        .WillOnce(Return(std::vector<ActivityInterval>{
            {utcTime(2026, 12, 19, 10, 0), utcTime(2026, 12, 19, 11, 0), kBrowser}}));
    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{}));

    const DailyReport report = buildDailyReport(storage_, kLocalDate, from, to, to);

    EXPECT_EQ(report.date, kLocalDate);
    EXPECT_EQ(report.activity.totalActive, std::chrono::hours{2});
    EXPECT_EQ(report.activity.processes, (std::vector<ProcessUsage>{
                                             {"chrome.exe", std::chrono::hours{1}},
                                             {"notepad.exe", std::chrono::hours{1}},
                                         }));
}

TEST_F(DailyReportTest, ComputesOnTimeAndClosesOpenPeriodAtNow) {
    const auto from = utcTime(2026, 12, 18, 21, 0);
    const auto to = utcTime(2026, 12, 19, 21, 0);
    const auto now = utcTime(2026, 12, 19, 12, 0);

    EXPECT_CALL(storage_, loadActivityIntervals(::testing::_))
        .WillRepeatedly(Return(std::vector<ActivityInterval>{}));
    // Unsorted input on purpose: the builder must sort by timestamp.
    EXPECT_CALL(storage_, loadSessions())
        .WillOnce(Return(std::vector<Session>{
            {utcTime(2026, 12, 19, 9, 0), SessionEvent::Sleep},
            {utcTime(2026, 12, 19, 5, 0), SessionEvent::Boot},
            {utcTime(2026, 12, 19, 9, 30), SessionEvent::Resume},
        }));

    const DailyReport report = buildDailyReport(storage_, kLocalDate, from, to, now);

    // Boot 05:00 .. Sleep 09:00 = 4h, Resume 09:30 .. now 12:00 = 2h30m.
    EXPECT_EQ(report.totalOn, std::chrono::minutes{390});
    EXPECT_EQ(report.sessions,
              (std::vector<Session>{
                  {utcTime(2026, 12, 19, 5, 0), SessionEvent::Boot},
                  {utcTime(2026, 12, 19, 9, 0), SessionEvent::Sleep},
                  {utcTime(2026, 12, 19, 9, 30), SessionEvent::Resume},
              }));
}

TEST_F(DailyReportTest, FiltersSessionsToDayRangeAndClipsOnTime) {
    const auto from = utcTime(2026, 12, 18, 21, 0);
    const auto to = utcTime(2026, 12, 19, 21, 0);

    EXPECT_CALL(storage_, loadActivityIntervals(::testing::_))
        .WillRepeatedly(Return(std::vector<ActivityInterval>{}));
    EXPECT_CALL(storage_, loadSessions())
        .WillOnce(Return(std::vector<Session>{
            {utcTime(2026, 12, 18, 20, 0), SessionEvent::Shutdown}, // before the day
            {utcTime(2026, 12, 19, 5, 0), SessionEvent::Boot},
            {utcTime(2026, 12, 19, 21, 30), SessionEvent::Shutdown}, // after the day
        }));

    const DailyReport report = buildDailyReport(storage_, kLocalDate, from, to, to);

    EXPECT_EQ(report.totalOn, std::chrono::hours{16}); // 05:00 .. clipped at 21:00
    EXPECT_EQ(report.sessions,
              (std::vector<Session>{{utcTime(2026, 12, 19, 5, 0), SessionEvent::Boot}}));
}

TEST_F(DailyReportTest, ExactUtcMidnightDayLoadsPreviousDayFileForSpanningInterval) {
    // Local day equal to the UTC day: [2026-12-19T00:00Z, 2026-12-20T00:00Z).
    const auto from = utcTime(2026, 12, 19, 0, 0);
    const auto to = utcTime(2026, 12, 20, 0, 0);

    EXPECT_CALL(storage_, loadActivityIntervals(kUtcDay18))
        .WillOnce(Return(std::vector<ActivityInterval>{
            {utcTime(2026, 12, 18, 23, 0), utcTime(2026, 12, 19, 0, 30), kNotepad}}));
    EXPECT_CALL(storage_, loadActivityIntervals(kLocalDate))
        .WillOnce(Return(std::vector<ActivityInterval>{
            {utcTime(2026, 12, 19, 23, 30), utcTime(2026, 12, 20, 0, 15), kBrowser}}));
    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{}));

    const DailyReport report = buildDailyReport(storage_, kLocalDate, from, to, to);

    EXPECT_EQ(report.activity.totalActive, std::chrono::hours{1});
    EXPECT_EQ(report.activity.processes, (std::vector<ProcessUsage>{
                                             {"chrome.exe", std::chrono::minutes{30}},
                                             {"notepad.exe", std::chrono::minutes{30}},
                                         }));
}

TEST_F(DailyReportTest, EmptyStorageGivesZeroReport) {
    const auto from = utcTime(2026, 12, 18, 21, 0);
    const auto to = utcTime(2026, 12, 19, 21, 0);

    EXPECT_CALL(storage_, loadActivityIntervals(::testing::_))
        .WillRepeatedly(Return(std::vector<ActivityInterval>{}));
    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{}));

    const DailyReport report = buildDailyReport(storage_, kLocalDate, from, to, to);

    EXPECT_EQ(report.totalOn, std::chrono::seconds::zero());
    EXPECT_EQ(report.activity.totalActive, std::chrono::seconds::zero());
    EXPECT_TRUE(report.activity.processes.empty());
    EXPECT_TRUE(report.sessions.empty());
}

TEST_F(DailyReportTest, BuildsHourlyBreakdownSkippingEmptyHours) {
    const auto from = utcTime(2026, 12, 18, 21, 0);
    const auto to = utcTime(2026, 12, 19, 21, 0);
    const std::vector<HourSlot> slots = {
        {utcTime(2026, 12, 19, 9, 0), utcTime(2026, 12, 19, 10, 0)},
        {utcTime(2026, 12, 19, 10, 0), utcTime(2026, 12, 19, 11, 0)},
        {utcTime(2026, 12, 19, 11, 0), utcTime(2026, 12, 19, 12, 0)},
        {utcTime(2026, 12, 19, 12, 0), utcTime(2026, 12, 19, 13, 0)},
    };

    EXPECT_CALL(storage_, loadActivityIntervals(kUtcDay18))
        .WillOnce(Return(std::vector<ActivityInterval>{}));
    EXPECT_CALL(storage_, loadActivityIntervals(kLocalDate))
        .WillOnce(Return(std::vector<ActivityInterval>{
            {utcTime(2026, 12, 19, 9, 40), utcTime(2026, 12, 19, 10, 20), kNotepad},
            {utcTime(2026, 12, 19, 9, 50), utcTime(2026, 12, 19, 10, 0), kBrowser},
            {utcTime(2026, 12, 19, 10, 30), utcTime(2026, 12, 19, 10, 50), kFirefox},
            {utcTime(2026, 12, 19, 12, 0), utcTime(2026, 12, 19, 12, 10), kFirefox},
        }));
    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{}));

    const DailyReport report = buildDailyReport(storage_, kLocalDate, from, to, to, slots);

    // Hour 11:00 has no activity and is omitted; the 09:40-10:20 interval is split at 10:00.
    ASSERT_EQ(report.hours.size(), 3u);
    EXPECT_EQ(report.hours[0],
              (HourActivity{utcTime(2026, 12, 19, 9, 0), utcTime(2026, 12, 19, 10, 0),
                            ActivitySummary{std::chrono::minutes{30},
                                            {{"notepad.exe", std::chrono::minutes{20}},
                                             {"chrome.exe", std::chrono::minutes{10}}}}}));
    EXPECT_EQ(report.hours[1],
              (HourActivity{utcTime(2026, 12, 19, 10, 0), utcTime(2026, 12, 19, 11, 0),
                            ActivitySummary{std::chrono::minutes{40},
                                            {{"firefox.exe", std::chrono::minutes{20}},
                                             {"notepad.exe", std::chrono::minutes{20}}}}}));
    EXPECT_EQ(report.hours[2],
              (HourActivity{utcTime(2026, 12, 19, 12, 0), utcTime(2026, 12, 19, 13, 0),
                            ActivitySummary{std::chrono::minutes{10},
                                            {{"firefox.exe", std::chrono::minutes{10}}}}}));
}

TEST(DailyReportFormatTest, FormatsDurations) {
    using std::chrono::seconds;
    EXPECT_EQ(formatDuration(seconds{0}), "0 мин");
    EXPECT_EQ(formatDuration(seconds{-5}), "0 мин");
    EXPECT_EQ(formatDuration(seconds{45}), "45 сек");
    EXPECT_EQ(formatDuration(seconds{60}), "1 мин");
    EXPECT_EQ(formatDuration(seconds{3600}), "1 ч");
    EXPECT_EQ(formatDuration(seconds{5400}), "1 ч 30 мин");
    EXPECT_EQ(formatDuration(seconds{3661}), "1 ч 1 мин");
}

TEST(DailyReportFormatTest, RendersFullReportText) {
    DailyReport report;
    report.date = kLocalDate;
    report.totalOn = std::chrono::minutes{312};
    report.activity.totalActive = std::chrono::minutes{135};
    report.activity.processes = {{"notepad.exe", std::chrono::minutes{90}},
                                 {"chrome.exe", std::chrono::minutes{45}}};
    report.sessions = {{utcAt(8, 0), SessionEvent::Boot}, {utcAt(20, 5), SessionEvent::Shutdown}};

    const auto formatClock = [](std::chrono::system_clock::time_point tp) {
        return tp == utcAt(8, 0) ? std::string{"08:00"} : std::string{"20:05"};
    };

    EXPECT_EQ(formatDailyReport(report, formatClock),
              "Отчёт за 2026-12-19\n"
              "Компьютер включён: 5 ч 12 мин\n"
              "Активное время: 2 ч 15 мин\n"
              "  notepad.exe — 1 ч 30 мин\n"
              "  chrome.exe — 45 мин\n"
              "Сессии:\n"
              "  08:00  Загрузка\n"
              "  20:05  Выключение\n");
}

TEST(DailyReportFormatTest, RendersEmptyReportWithPlaceholders) {
    DailyReport report;
    report.date = kLocalDate;

    const auto formatClock = [](std::chrono::system_clock::time_point) { return std::string{}; };

    EXPECT_EQ(formatDailyReport(report, formatClock),
              "Отчёт за 2026-12-19\n"
              "Компьютер включён: 0 мин\n"
              "Активное время: 0 мин\n"
              "  (нет данных)\n"
              "Сессии:\n"
              "  (нет событий)\n");
}

TEST(DailyReportFormatTest, RendersHourlyTopThreeOnly) {
    DailyReport report;
    report.date = kLocalDate;
    report.hours = {
        {utcAt(9, 0), utcAt(10, 0),
         ActivitySummary{std::chrono::minutes{60},
                         {{"alpha.exe", std::chrono::minutes{30}},
                          {"beta.exe", std::chrono::minutes{15}},
                          {"gamma.exe", std::chrono::minutes{10}},
                          {"delta.exe", std::chrono::minutes{5}}}}},
        {utcAt(11, 0), utcAt(12, 0),
         ActivitySummary{std::chrono::minutes{10}, {{"firefox.exe", std::chrono::minutes{10}}}}},
    };

    const auto formatClock = [](std::chrono::system_clock::time_point tp) {
        if (tp == utcAt(9, 0)) {
            return std::string{"09:00"};
        }
        if (tp == utcAt(10, 0)) {
            return std::string{"10:00"};
        }
        if (tp == utcAt(11, 0)) {
            return std::string{"11:00"};
        }
        return std::string{"12:00"};
    };

    EXPECT_EQ(formatDailyReport(report, formatClock),
              "Отчёт за 2026-12-19\n"
              "Компьютер включён: 0 мин\n"
              "Активное время: 0 мин\n"
              "  (нет данных)\n"
              "По часам:\n"
              "  09-10  alpha.exe — 30 мин; beta.exe — 15 мин; gamma.exe — 10 мин\n"
              "  11-12  firefox.exe — 10 мин\n"
              "Сессии:\n"
              "  (нет событий)\n");
}

TEST(DailyReportFormatTest, RendersHourlyOnlyReportForTelegram) {
    DailyReport report;
    report.date = kLocalDate;
    report.totalOn = std::chrono::minutes{312};
    report.activity.totalActive = std::chrono::minutes{70};
    report.activity.processes = {{"notepad.exe", std::chrono::minutes{90}}};
    report.sessions = {{utcAt(8, 0), SessionEvent::Boot}};
    report.hours = {
        {utcAt(9, 0), utcAt(10, 0),
         ActivitySummary{std::chrono::minutes{60},
                         {{"alpha.exe", std::chrono::minutes{30}},
                          {"beta.exe", std::chrono::minutes{15}},
                          {"gamma.exe", std::chrono::minutes{10}},
                          {"delta.exe", std::chrono::minutes{5}}}}},
        {utcAt(22, 0), utcAt(23, 0),
         ActivitySummary{std::chrono::minutes{10}, {{"firefox.exe", std::chrono::minutes{10}}}}},
    };

    const auto formatClock = [](std::chrono::system_clock::time_point tp) {
        if (tp == utcAt(9, 0)) {
            return std::string{"09:00"};
        }
        if (tp == utcAt(10, 0)) {
            return std::string{"10:00"};
        }
        if (tp == utcAt(22, 0)) {
            return std::string{"22:00"};
        }
        return std::string{"23:00"};
    };

    EXPECT_EQ(formatHourlyReport(report, formatClock),
              "Отчёт за 2026-12-19\n"
              "По часам:\n"
              "  09-10  alpha.exe — 30 мин; beta.exe — 15 мин; gamma.exe — 10 мин\n"
              "  22-23  firefox.exe — 10 мин\n");
}

TEST(DailyReportFormatTest, RendersHourlyOnlyReportWithoutActivity) {
    DailyReport report;
    report.date = kLocalDate;
    report.totalOn = std::chrono::minutes{30};
    report.sessions = {{utcAt(8, 0), SessionEvent::Boot}};

    const auto formatClock = [](std::chrono::system_clock::time_point) { return std::string{}; };

    EXPECT_EQ(formatHourlyReport(report, formatClock),
              "Отчёт за 2026-12-19\n"
              "По часам:\n"
              "  (нет активности)\n");
}

TEST(DailyReportFormatTest, RendersConfigurableTopAppsPerHour) {
    DailyReport report;
    report.date = kLocalDate;
    report.hours = {
        {utcAt(9, 0), utcAt(10, 0),
         ActivitySummary{std::chrono::minutes{60},
                         {{"alpha.exe", std::chrono::minutes{30}},
                          {"beta.exe", std::chrono::minutes{15}},
                          {"gamma.exe", std::chrono::minutes{10}}}}},
    };

    const auto formatClock = [](std::chrono::system_clock::time_point tp) {
        return tp == utcAt(9, 0) ? std::string{"09:00"} : std::string{"10:00"};
    };

    EXPECT_EQ(formatHourlyReport(report, formatClock, 2),
              "Отчёт за 2026-12-19\n"
              "По часам:\n"
              "  09-10  alpha.exe — 30 мин; beta.exe — 15 мин\n");
    EXPECT_EQ(formatHourlyReport(report, formatClock, 5),
              "Отчёт за 2026-12-19\n"
              "По часам:\n"
              "  09-10  alpha.exe — 30 мин; beta.exe — 15 мин; gamma.exe — 10 мин\n");
}

} // namespace