#include <gtest/gtest.h>

#include <chrono>
#include <optional>

#include "ActivityTracker.h"
#include "DomainMocks.h"
#include "TestSupport.h"

namespace {

using namespace childmonitor::application;
using namespace childmonitor::domain;
using namespace childmonitor::testing;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

const ProcessInfo kNotepad{42, "notepad.exe", "Untitled - Notepad"};
const ProcessInfo kNotepadOtherTitle{42, "notepad.exe", "notes.txt - Notepad"};
const ProcessInfo kBrowser{77, "chrome.exe", "Example - Chrome"};

class ActivityTrackerTest : public ::testing::Test {
protected:
    void expectIdle(std::chrono::seconds idle) {
        EXPECT_CALL(input_, secondsSinceLastInput()).WillRepeatedly(Return(idle));
    }

    NiceMock<MockProcessMonitor> process_;
    NiceMock<MockInputMonitor> input_;
    StrictMock<MockStorage> storage_;
    ActivityTracker tracker_{process_, input_, storage_, std::chrono::seconds{60}};
};

TEST_F(ActivityTrackerTest, MergesRepeatedSamplesOfSameProcessIntoOneInterval) {
    EXPECT_CALL(process_, activeProcess()).WillRepeatedly(Return(std::optional<ProcessInfo>{kNotepad}));
    expectIdle(std::chrono::seconds{5});
    EXPECT_CALL(storage_, appendActivityInterval(ActivityInterval{utcAt(10, 0), utcAt(10, 2), kNotepad}))
        .Times(1);

    tracker_.sample(utcAt(10, 0));
    tracker_.sample(utcAt(10, 0, 30));
    tracker_.sample(utcAt(10, 1));
    tracker_.flush(utcAt(10,2));
}

TEST_F(ActivityTrackerTest, SwitchingProcessClosesPreviousIntervalAtTheSameMoment) {
    EXPECT_CALL(process_, activeProcess())
        .WillOnce(Return(std::optional<ProcessInfo>{kNotepad}))
        .WillOnce(Return(std::optional<ProcessInfo>{kBrowser}))
        .WillOnce(Return(std::optional<ProcessInfo>{kNotepad}));
    expectIdle(std::chrono::seconds{0});

    EXPECT_CALL(storage_, appendActivityInterval(ActivityInterval{utcAt(10, 0), utcAt(10, 5), kNotepad}))
        .Times(1);
    EXPECT_CALL(storage_, appendActivityInterval(ActivityInterval{utcAt(10, 5), utcAt(10, 10), kBrowser}))
        .Times(1);
    EXPECT_CALL(storage_, appendActivityInterval(ActivityInterval{utcAt(10, 10), utcAt(10, 15), kNotepad}))
        .Times(1);

    tracker_.sample(utcAt(10, 0));
    tracker_.sample(utcAt(10, 5));
    tracker_.sample(utcAt(10, 10));
    tracker_.flush(utcAt(10, 15));
}

TEST_F(ActivityTrackerTest, WindowTitleChangeStartsNewInterval) {
    EXPECT_CALL(process_, activeProcess())
        .WillOnce(Return(std::optional<ProcessInfo>{kNotepad}))
        .WillOnce(Return(std::optional<ProcessInfo>{kNotepadOtherTitle}));
    expectIdle(std::chrono::seconds{0});

    EXPECT_CALL(storage_,
                appendActivityInterval(ActivityInterval{utcAt(10, 0), utcAt(10, 3), kNotepad}))
        .Times(1);
    EXPECT_CALL(storage_,
                appendActivityInterval(ActivityInterval{utcAt(10, 3), utcAt(10, 7), kNotepadOtherTitle}))
        .Times(1);

    tracker_.sample(utcAt(10, 0));
    tracker_.sample(utcAt(10, 3));
    tracker_.flush(utcAt(10, 7));
}

TEST_F(ActivityTrackerTest, IdleClosesIntervalAtTheMomentOfLastInput) {
    EXPECT_CALL(process_, activeProcess()).WillRepeatedly(Return(std::optional<ProcessInfo>{kNotepad}));
    EXPECT_CALL(input_, secondsSinceLastInput())
        .WillOnce(Return(std::chrono::seconds{0}))
        .WillOnce(Return(std::chrono::seconds{90})); // idle >= 60s at 10:02:00

    EXPECT_CALL(storage_,
                appendActivityInterval(ActivityInterval{utcAt(10, 0), utcAt(10, 0, 30), kNotepad}))
        .Times(1);

    tracker_.sample(utcAt(10, 0));
    tracker_.sample(utcAt(10, 2));
    tracker_.flush(utcAt(10, 5)); // nothing open anymore
}

TEST_F(ActivityTrackerTest, IdleEndTimeIsClampedToIntervalStart) {
    EXPECT_CALL(process_, activeProcess()).WillRepeatedly(Return(std::optional<ProcessInfo>{kNotepad}));
    EXPECT_CALL(input_, secondsSinceLastInput())
        .WillOnce(Return(std::chrono::seconds{0}))
        .WillOnce(Return(std::chrono::seconds{120})); // would end before the interval start

    // Interval [10:00:00, 10:00:00] has zero length: StrictMock storage expects no write.
    tracker_.sample(utcAt(10, 0));
    tracker_.sample(utcAt(10, 0, 20));
    tracker_.flush(utcAt(10, 1));
}

TEST_F(ActivityTrackerTest, IdleDoesNotOpenInterval) {
    EXPECT_CALL(process_, activeProcess()).WillRepeatedly(Return(std::optional<ProcessInfo>{kNotepad}));
    expectIdle(std::chrono::seconds{60});

    tracker_.sample(utcAt(10, 0));
    tracker_.flush(utcAt(10, 1));
}

TEST_F(ActivityTrackerTest, MissingForegroundWindowClosesInterval) {
    EXPECT_CALL(process_, activeProcess())
        .WillOnce(Return(std::optional<ProcessInfo>{kNotepad}))
        .WillOnce(Return(std::nullopt));
    expectIdle(std::chrono::seconds{0});

    EXPECT_CALL(storage_, appendActivityInterval(ActivityInterval{utcAt(10, 0), utcAt(10, 2), kNotepad}))
        .Times(1);

    tracker_.sample(utcAt(10, 0));
    tracker_.sample(utcAt(10, 2));
    tracker_.flush(utcAt(10, 5));
}

TEST_F(ActivityTrackerTest, FlushWithoutOpenIntervalDoesNothing) {
    tracker_.flush(utcAt(10, 0));
}

TEST_F(ActivityTrackerTest, ZeroLengthIntervalIsNotPersisted) {
    EXPECT_CALL(process_, activeProcess()).WillRepeatedly(Return(std::optional<ProcessInfo>{kNotepad}));
    expectIdle(std::chrono::seconds{0});

    tracker_.sample(utcAt(10, 0));
    tracker_.flush(utcAt(10, 0));
}

} // namespace