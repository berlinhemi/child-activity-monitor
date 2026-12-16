#pragma once

#include <chrono>

namespace childmonitor::domain {

/// Kind of a session event.
enum class SessionEvent {
    Boot,
    Shutdown,
    Sleep,
    Resume,
};

/// Point-in-time session event (boot/shutdown/sleep/resume).
struct Session {
    std::chrono::system_clock::time_point timestamp;
    SessionEvent event = SessionEvent::Boot;

    bool operator==(const Session&) const = default;
};

} // namespace childmonitor::domain
