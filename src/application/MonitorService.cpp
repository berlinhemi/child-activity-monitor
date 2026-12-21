#include "MonitorService.h"

#include <thread>
#include <utility>

namespace childmonitor::application {

MonitorService::MonitorService(domain::IProcessMonitor& processMonitor,
                               domain::IInputMonitor& inputMonitor,
                               domain::ISessionProvider& sessionProvider,
                               domain::IStorage& storage,
                               MonitorConfig config,
                               Clock clock,
                               Sleeper sleeper,
                               domain::IStorageRetention* retention,
                               std::chrono::days retentionDays)
    : config_(config),
      tracker_(processMonitor, inputMonitor, storage, config.idleThreshold),
      synchronizer_(sessionProvider, storage),
      clock_(clock ? std::move(clock) : Clock{[] { return std::chrono::system_clock::now(); }}),
      sleeper_(sleeper ? std::move(sleeper)
                       : Sleeper{[](std::chrono::seconds duration) {
                             std::this_thread::sleep_for(duration);
                         }}),
      retention_(retention),
      retentionDays_(retentionDays) {}

void MonitorService::tick() {
    const TimePoint now = clock_();
    std::optional<TimePoint> cutoff;
    if (retention_ != nullptr && retentionDays_.count() > 0) {
        const TimePoint oldestKeptDay =
            std::chrono::floor<std::chrono::days>(now) - (retentionDays_ - std::chrono::days{1});
        cutoff = oldestKeptDay;
        const std::chrono::year_month_day cutoffDate{
            std::chrono::floor<std::chrono::days>(oldestKeptDay)};
        if (!lastRetentionDate_ || *lastRetentionDate_ != cutoffDate) {
            retention_->pruneBefore(oldestKeptDay);
            lastRetentionDate_ = cutoffDate;
        }
    }
    if (!lastSessionSync_ || now - *lastSessionSync_ >= config_.sessionSyncInterval) {
        synchronizer_.synchronize(cutoff);
        lastSessionSync_ = now;
    }
    tracker_.sample(now);
}

std::size_t MonitorService::syncSessions() {
    return synchronizer_.synchronize();
}

void MonitorService::run(const std::atomic<bool>& stop) {
    while (!stop.load()) {
        tick();
        sleeper_(config_.sampleInterval);
    }
    tracker_.flush(clock_());
}

} // namespace childmonitor::application