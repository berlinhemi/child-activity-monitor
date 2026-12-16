#pragma once

#include <vector>

#include "ISessionProvider.h"

namespace childmonitor::infrastructure {

/// WinAPI adapter: reads boot/shutdown/sleep/resume events from the Windows
/// System event log.
class WinSessionProvider final : public domain::ISessionProvider {
public:
    std::vector<domain::Session> sessions() const override;
};

} // namespace childmonitor::infrastructure