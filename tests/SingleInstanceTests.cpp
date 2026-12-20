#include <gtest/gtest.h>

#include <filesystem>
#include <string>

#include "SingleInstanceGuard.h"

namespace {

using namespace childmonitor::infrastructure;

TEST(SingleInstanceTest, MutexNameIsDeterministicAndCaseInsensitive) {
    const std::filesystem::path lower = L"C:\\data\\child-activity-monitor";
    const std::filesystem::path upper = L"C:\\DATA\\Child-Activity-Monitor";

    EXPECT_EQ(instanceMutexName(lower), instanceMutexName(lower));
    EXPECT_EQ(instanceMutexName(lower), instanceMutexName(upper));
    EXPECT_EQ(instanceMutexName(lower).rfind(L"Local\\child-activity-monitor-", 0), 0u);
}

TEST(SingleInstanceTest, DifferentDataDirectoriesGetDifferentMutexNames) {
    EXPECT_NE(instanceMutexName(L"C:\\data\\a"), instanceMutexName(L"C:\\data\\b"));
}

TEST(SingleInstanceTest, SecondGuardForSameDirectorySeesAlreadyRunning) {
    const std::filesystem::path dir = L"C:\\data\\child-activity-monitor-test-guard-1";
    SingleInstanceGuard first(dir);
    ASSERT_FALSE(first.alreadyRunning());

    {
        SingleInstanceGuard second(dir);
        EXPECT_TRUE(second.alreadyRunning());
    }

    // The rejected second guard must not release the first one's mutex.
    SingleInstanceGuard third(dir);
    EXPECT_TRUE(third.alreadyRunning());
}

TEST(SingleInstanceTest, GuardReleasesMutexOnDestruction) {
    const std::filesystem::path dir = L"C:\\data\\child-activity-monitor-test-guard-2";
    {
        SingleInstanceGuard first(dir);
        ASSERT_FALSE(first.alreadyRunning());
    }

    SingleInstanceGuard second(dir);
    EXPECT_FALSE(second.alreadyRunning());
}

TEST(SingleInstanceTest, GuardsForDifferentDirectoriesDoNotConflict) {
    const std::filesystem::path firstDir = L"C:\\data\\child-activity-monitor-test-guard-3";
    const std::filesystem::path secondDir = L"C:\\data\\child-activity-monitor-test-guard-4";
    SingleInstanceGuard first(firstDir);
    SingleInstanceGuard second(secondDir);

    EXPECT_FALSE(first.alreadyRunning());
    EXPECT_FALSE(second.alreadyRunning());
}

} // namespace
