#pragma once

#include <vector>

#include "Session.h"

namespace childmonitor::domain {

/// Provides session events (boot/shutdown/sleep/resume).
class ISessionProvider {
public:
    virtual ~ISessionProvider() = default;

    /// Session events known so far.
    virtual std::vector<Session> sessions() const = 0;
};

} // namespace childmonitor::domain
