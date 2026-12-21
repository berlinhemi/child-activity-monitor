#include <gtest/gtest.h>

#include <chrono>
#include <vector>

#include "DomainMocks.h"
#include "SessionSynchronizer.h"
#include "TestSupport.h"

namespace {

using namespace childmonitor::application;
using namespace childmonitor::domain;
using namespace childmonitor::testing;
using ::testing::NiceMock;
using ::testing::Return;
using ::testing::StrictMock;

class SessionSynchronizerTest : public ::testing::Test {
protected:
    NiceMock<MockSessionProvider> provider_;
    StrictMock<MockStorage> storage_;
    SessionSynchronizer synchronizer_{provider_, storage_};
};

TEST_F(SessionSynchronizerTest, AppendsOnlyMissingSessions) {
    const Session boot{utcAt(8, 0), SessionEvent::Boot};
    const Session sleep{utcAt(9, 0), SessionEvent::Sleep};
    const Session resume{utcAt(9, 30), SessionEvent::Resume};

    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{boot, sleep}));
    EXPECT_CALL(provider_, sessions()).WillOnce(Return(std::vector<Session>{boot, sleep, resume}));
    EXPECT_CALL(storage_, appendSession(resume)).Times(1);

    EXPECT_EQ(synchronizer_.synchronize(), 1u);
}

TEST_F(SessionSynchronizerTest, AppendsAllSessionsWhenStorageIsEmpty) {
    const Session boot{utcAt(8, 0), SessionEvent::Boot};
    const Session shutdown{utcAt(20, 0), SessionEvent::Shutdown};

    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{}));
    EXPECT_CALL(provider_, sessions()).WillOnce(Return(std::vector<Session>{boot, shutdown}));
    EXPECT_CALL(storage_, appendSession(boot)).Times(1);
    EXPECT_CALL(storage_, appendSession(shutdown)).Times(1);

    EXPECT_EQ(synchronizer_.synchronize(), 2u);
}

TEST_F(SessionSynchronizerTest, ReturnsZeroWhenEverythingIsAlreadyStored) {
    const Session boot{utcAt(8, 0), SessionEvent::Boot};

    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{boot}));
    EXPECT_CALL(provider_, sessions()).WillOnce(Return(std::vector<Session>{boot}));

    EXPECT_EQ(synchronizer_.synchronize(), 0u);
}

TEST_F(SessionSynchronizerTest, DeduplicatesRepeatedProviderEvents) {
    const Session boot{utcAt(8, 0), SessionEvent::Boot};

    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{}));
    EXPECT_CALL(provider_, sessions()).WillOnce(Return(std::vector<Session>{boot, boot}));
    EXPECT_CALL(storage_, appendSession(boot)).Times(1);

    EXPECT_EQ(synchronizer_.synchronize(), 1u);
}

TEST_F(SessionSynchronizerTest, SameTimestampWithDifferentEventKindIsNotADuplicate) {
    const Session sleep{utcAt(9, 0), SessionEvent::Sleep};
    const Session resume{utcAt(9, 0), SessionEvent::Resume};

    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{sleep}));
    EXPECT_CALL(provider_, sessions()).WillOnce(Return(std::vector<Session>{sleep, resume}));
    EXPECT_CALL(storage_, appendSession(resume)).Times(1);

    EXPECT_EQ(synchronizer_.synchronize(), 1u);
}

TEST_F(SessionSynchronizerTest, CutoffSkipsOlderProviderEvents) {
    const Session old{utcAt(8, 0), SessionEvent::Boot};
    const Session fresh{utcAt(9, 0), SessionEvent::Sleep};

    EXPECT_CALL(storage_, loadSessions()).WillOnce(Return(std::vector<Session>{}));
    EXPECT_CALL(provider_, sessions()).WillOnce(Return(std::vector<Session>{old, fresh}));
    EXPECT_CALL(storage_, appendSession(fresh)).Times(1);

    EXPECT_EQ(synchronizer_.synchronize(utcAt(9, 0)), 1u);
}

} // namespace