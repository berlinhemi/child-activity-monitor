#pragma once

#include <optional>

#include "IProcessMonitor.h"

namespace childmonitor::infrastructure {

/// WinAPI adapter: foreground window -> owning process (pid, exe name, window title).
class WinProcessMonitor final : public domain::IProcessMonitor {
public:
    std::optional<domain::ProcessInfo> activeProcess() const override;
};

} // namespace childmonitor::infrastructure