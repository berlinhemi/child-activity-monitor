#pragma once

#include <chrono>

namespace childmonitor::domain {

/// Reports how long the user has been idle (no mouse/keyboard input).
class IInputMonitor {
public:
    virtual ~IInputMonitor() = default;

    /// Seconds since the last user input (GetLastInputInfo).
    virtual std::chrono::seconds secondsSinceLastInput() const = 0;
};

} // namespace childmonitor::domain
