#include "SessionSynchronizer.h"

#include <set>
#include <utility>

namespace childmonitor::application {
namespace {

using SessionKey = std::pair<std::chrono::system_clock::time_point, domain::SessionEvent>;

} // namespace

SessionSynchronizer::SessionSynchronizer(domain::ISessionProvider& provider,
                                         domain::IStorage& storage)
    : provider_(provider), storage_(storage) {}

std::size_t SessionSynchronizer::synchronize(std::optional<TimePoint> cutoffUtc) {
    std::set<SessionKey> known;
    for (const auto& session : storage_.loadSessions()) {
        known.emplace(session.timestamp, session.event);
    }

    std::size_t appended = 0;
    for (const auto& session : provider_.sessions()) {
        if (cutoffUtc && session.timestamp < *cutoffUtc) {
            continue;
        }
        if (known.emplace(session.timestamp, session.event).second) {
            storage_.appendSession(session);
            ++appended;
        }
    }
    return appended;
}

} // namespace childmonitor::application