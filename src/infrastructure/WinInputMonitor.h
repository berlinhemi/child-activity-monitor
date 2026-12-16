#pragma once

#include <chrono>

#include "IInputMonitor.h"

namespace childmonitor::infrastructure {

/// WinAPI adapter: seconds since the last user input (GetLastInputInfo).
class WinInputMonitor final : public domain::IInputMonitor {
public:
    std::chrono::seconds secondsSinceLastInput() const override;
};

} // namespace childmonitor::infrastructure