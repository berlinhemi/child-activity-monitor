#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "BotCommandParser.h"
#include "BotService.h"
#include "DomainMocks.h"
#include "FakeLocalTime.h"
#include "TestSupport.h"

namespace {

using namespace childmonitor::application;
using namespace childmonitor::domain;
using namespace childmonitor::testing;
using ::testing::_;
using ::testing::NiceMock;
using ::testing::Return;

const std::string kChat = "178380679";
const std::chrono::year_month_day kToday =
    std::chrono::year{2026} / std::chrono::month{12} / std::chrono::day{19};
const std::string kEmptyReportFor19 =
    "Отчёт за 2026-12-19\n"
    "Компьютер включён: 0 мин\n"
    "Активное время: 0 мин\n"
    "  (нет данных)\n"
    "Сессии:\n"
    "  (нет событий)\n";

class BotServiceTest : public ::testing::Test {
protected:
    void SetUp() override {
        ON_CALL(storage_, loadActivityIntervals(_))
            .WillByDefault(Return(std::vector<ActivityInterval>{}));
        ON_CALL(storage_, loadSessions()).WillByDefault(Return(std::vector<Session>{}));
        ON_CALL(state_, lastScheduledReportDate()).WillByDefault(Return(kToday));
        ON_CALL(api_, pollUpdates(_, _)).WillByDefault(Return(std::vector<BotUpdate>{}));
        ON_CALL(api_, sendMessage(_, _)).WillByDefault(Return(true));
    }

    BotService makeService(std::vector<std::string> chats = {kChat},
                           std::chrono::seconds dailyTime = std::chrono::hours{21},
                           BotService::Sleeper sleeper = BotService::Sleeper{}) {
        return BotService(api_, storage_, state_, localTime_, std::move(chats), dailyTime,
                          [this] { return now_; }, std::move(sleeper));
    }

    NiceMock<MockTelegramApi> api_;
    NiceMock<MockStorage> storage_;
    NiceMock<MockBotStateStore> state_;
    FakeLocalTime localTime_;
    std::chrono::system_clock::time_point now_ = utcAt(10, 0);
};

TEST_F(BotServiceTest, RepliesWithReportForRequestedDate) {
    ON_CALL(api_, pollUpdates(0, _))
        .WillByDefault(Return(std::vector<BotUpdate>{{7, kChat, "/report 2026-12-19"}}));
    EXPECT_CALL(api_, sendMessage(kChat, kEmptyReportFor19)).Times(1);

    auto service = makeService();
    service.tick();
}

TEST_F(BotServiceTest, RepliesWithTodayReportForReportCommand) {
    ON_CALL(api_, pollUpdates(0, _))
        .WillByDefault(Return(std::vector<BotUpdate>{{1, kChat, "/report"}}));
    EXPECT_CALL(api_, sendMessage(kChat, kEmptyReportFor19)).Times(1);

    auto service = makeService();
    service.tick();
}

TEST_F(BotServiceTest, IgnoresMessagesFromUnknownChats) {
    ON_CALL(api_, pollUpdates(0, _))
        .WillByDefault(Return(std::vector<BotUpdate>{{1, "99999", "/report"}}));
    EXPECT_CALL(api_, sendMessage(_, _)).Times(0);

    auto service = makeService();
    service.tick();
}

TEST_F(BotServiceTest, RepliesHelpForHelpAndUnknownCommands) {
    ON_CALL(api_, pollUpdates(0, _))
        .WillByDefault(Return(std::vector<BotUpdate>{{1, kChat, "/help"}, {2, kChat, "/nope"}}));
    EXPECT_CALL(api_, sendMessage(kChat, botHelpText())).Times(2);

    auto service = makeService();
    service.tick();
}

TEST_F(BotServiceTest, IgnoresPlainTextAndAdvancesOffset) {
    EXPECT_CALL(api_, pollUpdates(0, _))
        .WillOnce(Return(std::vector<BotUpdate>{{5, kChat, "привет"}}));
    EXPECT_CALL(api_, pollUpdates(6, _)).WillOnce(Return(std::vector<BotUpdate>{}));
    EXPECT_CALL(api_, sendMessage(_, _)).Times(0);

    auto service = makeService();
    service.tick();
    service.tick();
}

TEST_F(BotServiceTest, SendsScheduledReportToAllChatsOnce) {
    ON_CALL(state_, lastScheduledReportDate()).WillByDefault(Return(std::nullopt));
    now_ = utcAt(21, 0);

    EXPECT_CALL(api_, sendMessage("111", kEmptyReportFor19)).Times(1);
    EXPECT_CALL(api_, sendMessage("222", kEmptyReportFor19)).Times(1);
    EXPECT_CALL(state_, setLastScheduledReportDate(kToday)).Times(1);

    auto service = makeService({"111", "222"});
    service.tick();
    service.tick(); // already marked sent: no second delivery
}

TEST_F(BotServiceTest, FailedScheduledDeliveryIsRetriedAndNotMarked) {
    ON_CALL(state_, lastScheduledReportDate()).WillByDefault(Return(std::nullopt));
    now_ = utcAt(21, 0);

    EXPECT_CALL(api_, sendMessage(kChat, kEmptyReportFor19))
        .WillOnce(Return(false))
        .WillOnce(Return(true));
    EXPECT_CALL(state_, setLastScheduledReportDate(kToday)).Times(1);

    auto service = makeService();
    service.tick();
    service.tick();
}

TEST_F(BotServiceTest, SplitsLongReportIntoTelegramSizedChunks) {
    std::vector<ActivityInterval> intervals;
    intervals.reserve(400);
    for (int i = 0; i < 400; ++i) {
        intervals.push_back(ActivityInterval{
            utcAt(10, 0), utcAt(10, 1),
            ProcessInfo{static_cast<std::uint32_t>(i), "app" + std::to_string(i) + ".exe", "w"}});
    }
    ON_CALL(storage_, loadActivityIntervals(_)).WillByDefault(Return(intervals));
    ON_CALL(api_, pollUpdates(0, _))
        .WillByDefault(Return(std::vector<BotUpdate>{{1, kChat, "/report"}}));

    std::vector<std::string> sent;
    EXPECT_CALL(api_, sendMessage(kChat, _))
        .WillRepeatedly([&sent](const std::string&, const std::string& text) {
            sent.push_back(text);
            return true;
        });

    auto service = makeService();
    service.tick();

    ASSERT_GE(sent.size(), 2u);
    std::string joined;
    for (const auto& chunk : sent) {
        EXPECT_LE(chunk.size(), 4096u);
        EXPECT_FALSE(chunk.empty());
        joined += chunk;
    }
    EXPECT_EQ(joined.rfind("Отчёт за 2026-12-19", 0), 0u);
    EXPECT_NE(joined.find("app0.exe"), std::string::npos);
    EXPECT_NE(joined.find("app399.exe"), std::string::npos);
    EXPECT_NE(joined.find("(нет событий)"), std::string::npos);
}

TEST_F(BotServiceTest, RunLoopsUntilStopFlag) {
    std::atomic<bool> stop{false};
    int sleeps = 0;
    auto service = makeService(
        {kChat}, std::chrono::hours{21}, [&stop, &sleeps](std::chrono::seconds) {
            if (++sleeps == 2) {
                stop.store(true);
            }
        });

    EXPECT_CALL(api_, pollUpdates(_, _)).Times(2);
    service.run(stop);
    EXPECT_EQ(sleeps, 2);
}

} // namespace
