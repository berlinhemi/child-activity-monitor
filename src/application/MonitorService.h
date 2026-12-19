#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <functional>
#include <optional>

#include "ActivityTracker.h"
#include "IInputMonitor.h"
#include "IProcessMonitor.h"
#include "ISessionProvider.h"
#include "IStorage.h"
#include "MonitorConfig.h"
#include "SessionSynchronizer.h"

namespace childmonitor::application {

/// Drives the monitoring loop: samples the monitors every sampleInterval,
/// syncs session events every sessionSyncInterval and flushes the open
/// interval when the loop stops.
class MonitorService final {
public:
    using TimePoint = std::chrono::system_clock::time_point;
    using Clock = std::function<TimePoint()>;
    using Sleeper = std::function<void(std::chrono::seconds)>;

    /// Empty `clock` / `sleeper` fall back to system_clock::now and
    /// std::this_thread::sleep_for; tests inject fakes to avoid real waiting.
    MonitorService(domain::IProcessMonitor& processMonitor,
                   domain::IInputMonitor& inputMonitor,
                   domain::ISessionProvider& sessionProvider,
                   domain::IStorage& storage,
                   MonitorConfig config = {},
                   Clock clock = {},
                   Sleeper sleeper = {});

    /// One iteration: syncs sessions when due and samples the monitors.
    void tick();

    /// Runs tick() every config.sampleInterval until `stop` becomes true,
    /// then flushes the open interval.
    void run(const std::atomic<bool>& stop);

    /// Copies missing session events to storage; returns how many were appended.
    std::size_t syncSessions();

private:
    MonitorConfig config_;
    ActivityTracker tracker_;
    SessionSynchronizer synchronizer_;
    Clock clock_;
    Sleeper sleeper_;
    std::optional<TimePoint> lastSessionSync_;
};

} // namespace childmonitor::application