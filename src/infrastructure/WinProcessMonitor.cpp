#include "WinProcessMonitor.h"

#include <windows.h>

#include <string>
#include <string_view>

namespace childmonitor::infrastructure {
namespace {

std::string toUtf8(std::wstring_view text) {
    if (text.empty()) {
        return {};
    }
    const int size = WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                                         nullptr, 0, nullptr, nullptr);
    if (size <= 0) {
        return {};
    }
    std::string result(static_cast<std::size_t>(size), '\0');
    WideCharToMultiByte(CP_UTF8, 0, text.data(), static_cast<int>(text.size()),
                        result.data(), size, nullptr, nullptr);
    return result;
}

std::string windowTitle(HWND hwnd) {
    const int length = GetWindowTextLengthW(hwnd);
    if (length <= 0) {
        return {};
    }
    std::wstring title(static_cast<std::size_t>(length) + 1, L'\0');
    const int copied = GetWindowTextW(hwnd, title.data(), length + 1);
    if (copied <= 0) {
        return {};
    }
    title.resize(static_cast<std::size_t>(copied));
    return toUtf8(title);
}

std::string executableName(DWORD pid) {
    const HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (process == nullptr) {
        return {};
    }

    std::wstring path(MAX_PATH, L'\0');
    DWORD size = static_cast<DWORD>(path.size());
    bool ok = false;
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (QueryFullProcessImageNameW(process, 0, path.data(), &size)) {
            ok = true;
            break;
        }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || size <= path.size()) {
            break;
        }
        path.resize(static_cast<std::size_t>(size));
    }
    CloseHandle(process);

    if (!ok || size == 0 || size > path.size()) {
        return {};
    }
    const std::wstring_view fullPath(path.data(), static_cast<std::size_t>(size));
    const std::size_t slash = fullPath.find_last_of(L"\\/");
    const std::wstring_view fileName =
        (slash == std::wstring_view::npos) ? fullPath : fullPath.substr(slash + 1);
    return toUtf8(fileName);
}

} // namespace

std::optional<domain::ProcessInfo> WinProcessMonitor::activeProcess() const {
    const HWND hwnd = GetForegroundWindow();
    if (hwnd == nullptr) {
        return std::nullopt;
    }

    DWORD pid = 0;
    GetWindowThreadProcessId(hwnd, &pid);
    if (pid == 0) {
        return std::nullopt;
    }

    domain::ProcessInfo info;
    info.pid = static_cast<std::uint32_t>(pid);
    info.exeName = executableName(pid);
    info.windowTitle = windowTitle(hwnd);
    return info;
}

} // namespace childmonitor::infrastructure