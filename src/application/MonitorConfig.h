#pragma once

#include <chrono>

namespace childmonitor::application {

/// Tunables for the monitoring loop.
struct MonitorConfig {
    /// How often the active process and idle time are sampled.
    std::chrono::seconds sampleInterval{5};
    /// Idle time at or above this value counts as "not actively using the PC".
    std::chrono::seconds idleThreshold{60};
    /// How often session events are copied from ISessionProvider into IStorage.
    std::chrono::seconds sessionSyncInterval{300};

    bool operator==(const MonitorConfig&) const = default;
};

} // namespace childmonitor::application