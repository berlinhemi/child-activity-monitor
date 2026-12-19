#pragma once

#include <chrono>
#include <optional>

#include "ActivityInterval.h"
#include "IInputMonitor.h"
#include "IProcessMonitor.h"
#include "IStorage.h"

namespace childmonitor::application {

/// Turns periodic samples of the active process and user idle time into
/// ActivityInterval records persisted through IStorage.
///
/// The open interval is extended while the same process/window stays active.
/// It is closed:
///  - when the active process/window changes (a new interval starts at the same
///    moment, so time is not lost between samples);
///  - when the user is idle for at least the idle threshold (the interval ends at
///    the moment of the last input, never before the interval start);
///  - when there is no foreground window;
///  - on an explicit flush() (e.g. on shutdown).
/// Zero-length intervals are not persisted.
class ActivityTracker final {
public:
    using TimePoint = std::chrono::system_clock::time_point;

    ActivityTracker(domain::IProcessMonitor& processMonitor,
                    domain::IInputMonitor& inputMonitor,
                    domain::IStorage& storage,
                    std::chrono::seconds idleThreshold);

    /// Samples the monitors at `now`: extends, switches or closes the open interval.
    void sample(TimePoint now);

    /// Closes the open interval at `now`. No-op when nothing is open.
    void flush(TimePoint now);

private:
    void closeOpenInterval(TimePoint end);

    domain::IProcessMonitor& processMonitor_;
    domain::IInputMonitor& inputMonitor_;
    domain::IStorage& storage_;
    std::chrono::seconds idleThreshold_;
    std::optional<domain::ActivityInterval> open_;
};

} // namespace childmonitor::application