#pragma once

#include <gmock/gmock.h>

#include <chrono>
#include <optional>
#include <vector>

#include "IBotStateStore.h"
#include "IInputMonitor.h"
#include "IProcessMonitor.h"
#include "ISessionProvider.h"
#include "IStorage.h"
#include "IStorageRetention.h"
#include "ITelegramApi.h"

namespace childmonitor::testing {

// Not marked final: NiceMock<T> / StrictMock<T> derive from the mock class.
class MockProcessMonitor : public domain::IProcessMonitor {
public:
    MOCK_METHOD(std::optional<domain::ProcessInfo>, activeProcess, (), (const, override));
};

class MockInputMonitor : public domain::IInputMonitor {
public:
    MOCK_METHOD(std::chrono::seconds, secondsSinceLastInput, (), (const, override));
};

class MockSessionProvider : public domain::ISessionProvider {
public:
    MOCK_METHOD(std::vector<domain::Session>, sessions, (), (const, override));
};

class MockStorage : public domain::IStorage {
public:
    MOCK_METHOD(void, appendActivityInterval, (const domain::ActivityInterval&), (override));
    MOCK_METHOD(std::vector<domain::ActivityInterval>, loadActivityIntervals,
                (std::chrono::year_month_day), (const, override));
    MOCK_METHOD(void, appendSession, (const domain::Session&), (override));
    MOCK_METHOD(std::vector<domain::Session>, loadSessions, (), (const, override));
};

class MockTelegramApi : public domain::ITelegramApi {
public:
    MOCK_METHOD(bool, sendMessage, (const std::string&, const std::string&), (override));
    MOCK_METHOD(std::vector<domain::BotUpdate>, pollUpdates, (long long, int), (override));
};

class MockBotStateStore : public domain::IBotStateStore {
public:
    MOCK_METHOD(std::optional<domain::ScheduledReportMark>, lastScheduledReport, (),
                (const, override));
    MOCK_METHOD(void, setLastScheduledReport, (const domain::ScheduledReportMark&), (override));
};

class MockStorageRetention : public domain::IStorageRetention {
public:
    MOCK_METHOD(void, pruneBefore, (std::chrono::system_clock::time_point), (override));
};

} // namespace childmonitor::testing