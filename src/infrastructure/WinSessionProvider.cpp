#include "WinSessionProvider.h"

#include <windows.h>

#include <algorithm>
#include <ctime>
#include <optional>
#include <string_view>
#include <vector>

namespace childmonitor::infrastructure {
namespace {

struct EventRule {
    std::wstring_view source;
    DWORD eventId;
    domain::SessionEvent event;
};

// Sources and IDs are the ones Windows writes into the "System" channel:
// Kernel-General 12 = OS started, 13 = OS shut down;
// Kernel-Power 42 = entering sleep, 107 = resume from sleep;
// Power-Troubleshooter 1 = resume from sleep (modern standby path).
constexpr EventRule kRules[] = {
    {L"Microsoft-Windows-Kernel-General", 12, domain::SessionEvent::Boot},
    {L"Microsoft-Windows-Kernel-General", 13, domain::SessionEvent::Shutdown},
    {L"Microsoft-Windows-Kernel-Power", 42, domain::SessionEvent::Sleep},
    {L"Microsoft-Windows-Kernel-Power", 107, domain::SessionEvent::Resume},
    {L"Power-Troubleshooter", 1, domain::SessionEvent::Resume},
};

std::optional<domain::SessionEvent> mapEvent(std::wstring_view source, DWORD eventId) {
    for (const auto& rule : kRules) {
        if (rule.eventId == eventId && rule.source == source) {
            return rule.event;
        }
    }
    return std::nullopt;
}

class EventLogHandle {
public:
    explicit EventLogHandle(HANDLE handle) : handle_(handle) {}
    ~EventLogHandle() {
        if (handle_ != nullptr) {
            CloseEventLog(handle_);
        }
    }
    EventLogHandle(const EventLogHandle&) = delete;
    EventLogHandle& operator=(const EventLogHandle&) = delete;

    HANDLE get() const { return handle_; }

private:
    HANDLE handle_ = nullptr;
};

} // namespace

std::vector<domain::Session> WinSessionProvider::sessions() const {
    std::vector<domain::Session> result;

    EventLogHandle log(OpenEventLogW(nullptr, L"System"));
    if (log.get() == nullptr) {
        return result;
    }

    std::vector<BYTE> buffer(64 * 1024);
    for (;;) {
        DWORD bytesRead = 0;
        DWORD minBytesNeeded = 0;
        const BOOL ok = ReadEventLogW(log.get(),
                                      EVENTLOG_SEQUENTIAL_READ | EVENTLOG_FORWARDS_READ,
                                      0, buffer.data(), static_cast<DWORD>(buffer.size()),
                                      &bytesRead, &minBytesNeeded);
        if (!ok) {
            const DWORD error = GetLastError();
            if (error == ERROR_HANDLE_EOF) {
                break;
            }
            if (error == ERROR_INSUFFICIENT_BUFFER && minBytesNeeded > buffer.size()) {
                buffer.resize(minBytesNeeded);
                continue;
            }
            break;
        }

        DWORD offset = 0;
        while (offset + sizeof(EVENTLOGRECORD) <= bytesRead) {
            const auto* record =
                reinterpret_cast<const EVENTLOGRECORD*>(buffer.data() + offset);
            if (record->Length < sizeof(EVENTLOGRECORD) || offset + record->Length > bytesRead) {
                break;
            }

            const auto* sourcePtr = reinterpret_cast<const wchar_t*>(record + 1);
            const std::wstring_view source(sourcePtr);
            const DWORD eventId = record->EventID & 0xFFFFu;
            if (const auto event = mapEvent(source, eventId)) {
                domain::Session session;
                session.timestamp = std::chrono::system_clock::from_time_t(
                    static_cast<std::time_t>(record->TimeGenerated));
                session.event = *event;
                result.push_back(session);
            }

            offset += record->Length;
        }
    }

    std::sort(result.begin(), result.end(), [](const domain::Session& a, const domain::Session& b) {
        if (a.timestamp != b.timestamp) {
            return a.timestamp < b.timestamp;
        }
        return static_cast<int>(a.event) < static_cast<int>(b.event);
    });
    result.erase(std::unique(result.begin(), result.end()), result.end());
    return result;
}

} // namespace childmonitor::infrastructure