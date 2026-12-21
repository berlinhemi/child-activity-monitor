#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <functional>
#include <string>
#include <vector>

#include "DailyReport.h"
#include "IBotStateStore.h"
#include "ILocalTime.h"
#include "IStorage.h"
#include "ITelegramApi.h"
#include "ReportScheduler.h"

namespace childmonitor::application {

/// Handles incoming bot commands and the scheduled report delivery.
/// Chat ids not present in `allowedChatIds` are ignored completely.
class BotService final {
public:
    using TimePoint = std::chrono::system_clock::time_point;
    using Clock = std::function<TimePoint()>;
    using Sleeper = std::function<void(std::chrono::seconds)>;

    /// `schedule` holds local times of day (seconds since midnight) of scheduled
    /// reports; `topAppsPerHour` limits applications shown per hour.
    /// Empty `clock` / `sleeper` fall back to system_clock::now / sleep_for.
    BotService(domain::ITelegramApi& api, domain::IStorage& storage,
               domain::IBotStateStore& stateStore, const domain::ILocalTime& localTime,
               std::vector<std::string> allowedChatIds, ReportSchedule schedule,
               std::size_t topAppsPerHour = 3, Clock clock = {}, Sleeper sleeper = {},
               int pollTimeoutSeconds = 5,
               std::chrono::seconds pollPause = std::chrono::seconds{1});

    /// One cycle: polls updates, answers commands, then sends the scheduled report if due.
    void tick();

    /// Runs tick() every pollPause until `stop` becomes true.
    void run(const std::atomic<bool>& stop);

private:
    void handleUpdate(const domain::BotUpdate& update, TimePoint now);
    bool sendChunks(const std::string& chatId, const std::string& text);
    std::string buildReportText(std::chrono::year_month_day localDate, TimePoint now) const;
    bool isAllowed(const std::string& chatId) const;

    domain::ITelegramApi& api_;
    domain::IStorage& storage_;
    domain::IBotStateStore& stateStore_;
    const domain::ILocalTime& localTime_;
    std::vector<std::string> allowedChatIds_;
    std::size_t topAppsPerHour_;
    ReportScheduler scheduler_;
    Clock clock_;
    Sleeper sleeper_;
    int pollTimeoutSeconds_;
    std::chrono::seconds pollPause_;
    long long nextOffset_ = 0;
};

} // namespace childmonitor::application

