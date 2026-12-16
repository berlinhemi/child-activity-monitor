#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>

#include "ActivityInterval.h"
#include "ProcessInfo.h"
#include "Session.h"
#include "WinInputMonitor.h"
#include "WinProcessMonitor.h"
#include "WinSessionProvider.h"

namespace {

const char* sessionEventName(childmonitor::domain::SessionEvent event) {
    using childmonitor::domain::SessionEvent;
    switch (event) {
    case SessionEvent::Boot:
        return "Boot";
    case SessionEvent::Shutdown:
        return "Shutdown";
    case SessionEvent::Sleep:
        return "Sleep";
    case SessionEvent::Resume:
        return "Resume";
    }
    return "Unknown";
}

} // namespace

int main() {
#ifdef _DEBUG
    using namespace childmonitor;
    std::cout << "child-activity-monitor: debug build, console output enabled\n";

    infrastructure::WinProcessMonitor processMonitor;
    if (const auto active = processMonitor.activeProcess()) {
        std::cout << "active process: pid=" << active->pid << " exe=\"" << active->exeName
                  << "\" title=\"" << active->windowTitle << "\"\n";
    } else {
        std::cout << "active process: none\n";
    }

    infrastructure::WinInputMonitor inputMonitor;
    std::cout << "idle seconds: " << inputMonitor.secondsSinceLastInput().count() << '\n';

    infrastructure::WinSessionProvider sessionProvider;
    const auto sessions = sessionProvider.sessions();
    std::cout << "session events: " << sessions.size() << '\n';
    if (!sessions.empty()) {
        const auto& last = sessions.back();
        const std::time_t time = std::chrono::system_clock::to_time_t(last.timestamp);
        std::tm local{};
        localtime_s(&local, &time);
        std::cout << "latest session event: " << sessionEventName(last.event) << " at "
                  << std::put_time(&local, "%Y-%m-%d %H:%M:%S") << '\n';
    }
#endif
    return 0;
}
