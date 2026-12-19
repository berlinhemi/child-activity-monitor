#include <gtest/gtest.h>

#include <atomic>
#include <chrono>
#include <optional>
#include <vector>

#include "DomainMocks.h"
#include "MonitorService.h"
#include "TestSupport.h"

namespace {

using namespace childmonitor::application;
using namespace childmonitor::domain;
using namespace childmonitor::testing;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

const ProcessInfo kNotepad{42, "notepad.exe", "Untitled - Notepad"};

class MonitorServiceTest : public ::testing::Test {
protected:
    MonitorServiceTest()
        : clock_([this] { return now_; }),
          service_(process_, input_, provider_, storage_, config_, clock_,
                   MonitorService::Sleeper{}) {}

    NiceMock<MockProcessMonitor> process_;
    NiceMock<MockInputMonitor> input_;
    NiceMock<MockSessionProvider> provider_;
    StrictMock<MockStorage> storage_;
    MonitorConfig config_;
    std::chrono::system_clock::time_point now_ = utcAt(10, 0);
    MonitorService::Clock clock_;
    MonitorService service_;
};

TEST_F(MonitorServiceTest, TickSyncsSessionsOnStartAndEverySyncInterval) {
    config_.sessionSyncInterval = std::chrono::seconds{60};
    MonitorService service(process_, input_, provider_, storage_, config_, clock_,
                           MonitorService::Sleeper{});

    EXPECT_CALL(process_, activeProcess()).WillRepeatedly(Return(std::optional<ProcessInfo>{kNotepad}));
    EXPECT_CALL(input_, secondsSinceLastInput()).WillRepeatedly(Return(std::chrono::seconds{0}));
    EXPECT_CALL(provider_, sessions()).Times(3).WillRepeatedly(Return(std::vector<Session>{}));
    EXPECT_CALL(storage_, loadSessions()).Times(3).WillRepeatedly(Return(std::vector<Session>{}));

    now_ = utcAt(10, 0, 0);
    service.tick(); // first tick syncs
    now_ = utcAt(10, 0, 5);
    service.tick(); // not due
    now_ = utcAt(10, 1, 0);
    service.tick(); // 60s elapsed -> sync
    now_ = utcAt(10, 1, 5);
    service.tick(); // not due
    now_ = utcAt(10, 2, 0);
    service.tick(); // 60s elapsed -> sync
}

TEST_F(MonitorServiceTest, RunSamplesEveryIntervalAndFlushesOnStop) {
    config_.sampleInterval = std::chrono::seconds{5};
    config_.sessionSyncInterval = std::chrono::hours{1};

    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{}));
    EXPECT_CALL(process_, activeProcess()).Times(3).WillRepeatedly(Return(std::optional<ProcessInfo>{kNotepad}));
    EXPECT_CALL(input_, secondsSinceLastInput()).WillRepeatedly(Return(std::chrono::seconds{0}));
    EXPECT_CALL(storage_,
                appendActivityInterval(ActivityInterval{utcAt(10, 0, 0), utcAt(10, 0, 15), kNotepad}))
        .Times(1);

    // The injected sleeper advances the fake clock and stops the loop after 3 sleeps.
    std::atomic<bool> stop{false};
    int sleeps = 0;
    MonitorService::Sleeper sleeper = [this, &stop, &sleeps](std::chrono::seconds duration) {
        now_ += duration;
        if (++sleeps == 3) {
            stop.store(true);
        }
    };
    MonitorService service(process_, input_, provider_, storage_, config_, clock_, sleeper);

    service.run(stop);

    EXPECT_EQ(sleeps, 3);
}

TEST_F(MonitorServiceTest, RunDoesNothingWhenStopIsAlreadySet) {
    std::atomic<bool> stop{true};
    EXPECT_CALL(process_, activeProcess()).Times(0);
    EXPECT_CALL(input_, secondsSinceLastInput()).Times(0);

    service_.run(stop);
}

} // namespace