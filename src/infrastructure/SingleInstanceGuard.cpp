#include "SingleInstanceGuard.h"

#include <windows.h>

#include <cstdint>
#include <cwchar>
#include <system_error>

namespace childmonitor::infrastructure {
namespace {

constexpr std::uint64_t kFnvOffset = 14695981039346656037ull;
constexpr std::uint64_t kFnvPrime = 1099511628211ull;

} // namespace

std::wstring instanceMutexName(const std::filesystem::path& dataDir) {
    std::error_code error;
    std::filesystem::path normalized = std::filesystem::weakly_canonical(dataDir, error);
    if (error || normalized.empty()) {
        normalized = dataDir.lexically_normal();
    }
    std::wstring key = normalized.generic_wstring();

    std::uint64_t hash = kFnvOffset;
    for (wchar_t& ch : key) {
        if (ch >= L'A' && ch <= L'Z') {
            ch = static_cast<wchar_t>(ch - L'A' + L'a');
        }
        const auto unit = static_cast<std::uint16_t>(ch);
        for (int byte = 0; byte < 2; ++byte) {
            hash ^= (unit >> (byte * 8)) & 0xFFu;
            hash *= kFnvPrime;
        }
    }

    wchar_t suffix[17];
    std::swprintf(suffix, sizeof(suffix) / sizeof(suffix[0]), L"%016llx",
                  static_cast<unsigned long long>(hash));
    return L"Local\\child-activity-monitor-" + std::wstring(suffix);
}

SingleInstanceGuard::SingleInstanceGuard(const std::filesystem::path& dataDir) {
    const std::wstring name = instanceMutexName(dataDir);
    HANDLE handle = ::CreateMutexW(nullptr, FALSE, name.c_str());
    if (handle == nullptr) {
        // Could not create the mutex: do not block monitoring.
        return;
    }
    alreadyRunning_ = (::GetLastError() == ERROR_ALREADY_EXISTS);
    if (alreadyRunning_) {
        // The other instance keeps the mutex alive; nothing for us to hold.
        ::CloseHandle(handle);
        return;
    }
    handle_ = handle;
}

SingleInstanceGuard::~SingleInstanceGuard() {
    if (handle_ != nullptr) {
        ::CloseHandle(static_cast<HANDLE>(handle_));
    }
}

} // namespace childmonitor::infrastructure
