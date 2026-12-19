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
                               Sleeper sleeper)
    : config_(config),
      tracker_(processMonitor, inputMonitor, storage, config.idleThreshold),
      synchronizer_(sessionProvider, storage),
      clock_(clock ? std::move(clock) : Clock{[] { return std::chrono::system_clock::now(); }}),
      sleeper_(sleeper ? std::move(sleeper)
                       : Sleeper{[](std::chrono::seconds duration) {
                             std::this_thread::sleep_for(duration);
                         }}) {}

void MonitorService::tick() {
    const TimePoint now = clock_();
    if (!lastSessionSync_ || now - *lastSessionSync_ >= config_.sessionSyncInterval) {
        synchronizer_.synchronize();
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