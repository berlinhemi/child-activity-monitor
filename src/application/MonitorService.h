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
#include "IStorageRetention.h"
#include "MonitorConfig.h"
#include "SessionSynchronizer.h"

namespace childmonitor::application {

/// Drives the monitoring loop: samples the monitors every sampleInterval,
/// syncs session events every sessionSyncInterval, prunes data older than
/// `retentionDays` once per day (when retention is provided) and flushes the
/// open interval when the loop stops.
class MonitorService final {
public:
    using TimePoint = std::chrono::system_clock::time_point;
    using Clock = std::function<TimePoint()>;
    using Sleeper = std::function<void(std::chrono::seconds)>;

    /// Empty `clock` / `sleeper` fall back to system_clock::now and
    /// std::this_thread::sleep_for; tests inject fakes to avoid real waiting.
    /// With a non-null `retention`, data older than `retentionDays` UTC days
    /// (counting today) is pruned on the first tick and once per UTC day;
    /// provider session events older than the same cutoff are not synced.
    MonitorService(domain::IProcessMonitor& processMonitor,
                   domain::IInputMonitor& inputMonitor,
                   domain::ISessionProvider& sessionProvider,
                   domain::IStorage& storage,
                   MonitorConfig config = {},
                   Clock clock = {},
                   Sleeper sleeper = {},
                   domain::IStorageRetention* retention = nullptr,
                   std::chrono::days retentionDays = std::chrono::days{7});

    /// One iteration: prunes old data when due, syncs sessions when due and
    /// samples the monitors.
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
    domain::IStorageRetention* retention_;
    std::chrono::days retentionDays_;
    std::optional<TimePoint> lastSessionSync_;
    std::optional<std::chrono::year_month_day> lastRetentionDate_;
};

} // namespace childmonitor::application
