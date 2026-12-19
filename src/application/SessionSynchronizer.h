#pragma once

#include <cstddef>

#include "ISessionProvider.h"
#include "IStorage.h"

namespace childmonitor::application {

/// Copies session events from ISessionProvider into IStorage, skipping events
/// that are already stored (same timestamp and event kind).
class SessionSynchronizer final {
public:
    SessionSynchronizer(domain::ISessionProvider& provider, domain::IStorage& storage);

    /// Appends missing events and returns how many were appended.
    std::size_t synchronize();

private:
    domain::ISessionProvider& provider_;
    domain::IStorage& storage_;
};

} // namespace childmonitor::application