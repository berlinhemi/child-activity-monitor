#pragma once

#include <optional>

#include "ProcessInfo.h"

namespace childmonitor::domain {

/// Returns the process that owns the current foreground window.
class IProcessMonitor {
public:
    virtual ~IProcessMonitor() = default;

    /// Active process, or std::nullopt when there is no foreground window.
    virtual std::optional<ProcessInfo> activeProcess() const = 0;
};

} // namespace childmonitor::domain
