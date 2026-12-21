#pragma once

#include <chrono>
#include <cstddef>
#include <optional>

#include "ISessionProvider.h"
#include "IStorage.h"

namespace childmonitor::application {

/// Copies session events from ISessionProvider into IStorage, skipping events
/// that are already stored (same timestamp and event kind) and events older
/// than an optional cutoff (retention window).
class SessionSynchronizer final {
public:
    using TimePoint = std::chrono::system_clock::time_point;

    SessionSynchronizer(domain::ISessionProvider& provider, domain::IStorage& storage);

    /// Appends missing events and returns how many were appended. Events with
    /// timestamp < `cutoffUtc` are ignored when a cutoff is given.
    std::size_t synchronize(std::optional<TimePoint> cutoffUtc = std::nullopt);

private:
    domain::ISessionProvider& provider_;
    domain::IStorage& storage_;
};

} // namespace childmonitor::application
