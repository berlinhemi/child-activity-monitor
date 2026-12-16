#include "WinInputMonitor.h"

#include <windows.h>

namespace childmonitor::infrastructure {

std::chrono::seconds WinInputMonitor::secondsSinceLastInput() const {
    LASTINPUTINFO info{};
    info.cbSize = sizeof(info);
    if (!GetLastInputInfo(&info)) {
        return std::chrono::seconds{0};
    }

    // GetLastInputInfo reports a 32-bit tick count; unsigned subtraction stays
    // correct across the ~49-day tick wrap-around.
    const DWORD now = GetTickCount();
    const DWORD idleMs = now - info.dwTime;
    return std::chrono::seconds{static_cast<std::chrono::seconds::rep>(idleMs / 1000u)};
}

} // namespace childmonitor::infrastructure