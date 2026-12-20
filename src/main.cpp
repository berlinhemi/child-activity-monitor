#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

#include "DailyReport.h"
#include "JsonlStorage.h"
#include "LocalTime.h"
#include "MonitorService.h"
#include "SingleInstanceGuard.h"
#include "WinInputMonitor.h"
#include "WinProcessMonitor.h"
#include "WinSessionProvider.h"

namespace {

std::atomic<bool> gStop{false};

BOOL WINAPI onConsoleCtrl(DWORD event) {
    switch (event) {
    case CTRL_C_EVENT:
    case CTRL_BREAK_EVENT:
    case CTRL_CLOSE_EVENT:
    case CTRL_LOGOFF_EVENT:
    case CTRL_SHUTDOWN_EVENT:
        gStop.store(true);
        return TRUE;
    default:
        return FALSE;
    }
}

const char* kUsage =
    "Использование: child-activity-monitor [--data-dir <путь>] [--report [ГГГГ-ММ-ДД]]\n"
    "  без аргументов    — фоновый мониторинг активности (остановка: Ctrl+C)\n"
    "  --report [дата]   — текстовый отчёт за локальный день (по умолчанию сегодня)\n"
    "  --data-dir <путь> — каталог данных (по умолчанию %APPDATA%\\child-activity-monitor)\n";

bool parseIsoDate(const std::string& text, std::chrono::year_month_day& out) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') {
        return false;
    }
    int parts[3] = {0, 0, 0};
    const std::size_t start[3] = {0, 5, 8};
    const std::size_t count[3] = {4, 2, 2};
    for (std::size_t i = 0; i < 3; ++i) {
        for (std::size_t j = 0; j < count[i]; ++j) {
            const char ch = text[start[i] + j];
            if (ch < '0' || ch > '9') {
                return false;
            }
            parts[i] = parts[i] * 10 + (ch - '0');
        }
    }
    const std::chrono::year_month_day date{
        std::chrono::year{parts[0]} /
        std::chrono::month{static_cast<unsigned>(parts[1])} /
        std::chrono::day{static_cast<unsigned>(parts[2])}};
    if (!date.ok()) {
        return false;
    }
    out = date;
    return true;
}

struct CommandLine {
    std::optional<std::filesystem::path> dataDir;
    bool report = false;
    bool help = false;
    bool valid = true;
    std::optional<std::chrono::year_month_day> reportDate;
};

CommandLine parseCommandLine(int argc, char* argv[]) {
    CommandLine cmd;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--help" || arg == "-h" || arg == "/?") {
            cmd.help = true;
        } else if (arg == "--report") {
            cmd.report = true;
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                std::chrono::year_month_day date{};
                if (!parseIsoDate(argv[i + 1], date)) {
                    cmd.valid = false;
                    return cmd;
                }
                cmd.reportDate = date;
                ++i;
            }
        } else if (arg == "--data-dir") {
            if (i + 1 >= argc) {
                cmd.valid = false;
                return cmd;
            }
            cmd.dataDir = std::filesystem::path(argv[++i]);
        } else {
            cmd.valid = false;
            return cmd;
        }
    }
    return cmd;
}

std::filesystem::path defaultDataDirectory() {
    wchar_t buffer[MAX_PATH];
    const DWORD length = ::GetEnvironmentVariableW(L"APPDATA", buffer, MAX_PATH);
    if (length > 0 && length < MAX_PATH) {
        return std::filesystem::path(buffer) / L"child-activity-monitor";
    }
    return std::filesystem::temp_directory_path() / "child-activity-monitor";
}

/// The Release build is a windowless (GUI subsystem) exe: when started from a
/// console with --report/--help, attach to that console so std::cout is visible.
/// Redirected handles (`> file.txt`, pipes) are left untouched.
void prepareConsoleOutput() {
    if (::GetStdHandle(STD_OUTPUT_HANDLE) == nullptr && ::AttachConsole(ATTACH_PARENT_PROCESS)) {
        FILE* stream = nullptr;
        freopen_s(&stream, "CONOUT$", "w", stdout);
    }
    ::SetConsoleOutputCP(CP_UTF8);
}

int runReport(childmonitor::domain::IStorage& storage,
              const std::optional<std::chrono::year_month_day>& requestedDate) {
    using namespace childmonitor;
    const auto now = std::chrono::system_clock::now();
    const auto localDate = requestedDate ? *requestedDate : infrastructure::localDateOf(now);
    const auto range = infrastructure::localDayRange(localDate);
    std::vector<application::HourSlot> hourSlots;
    for (const auto& hour : infrastructure::localDayHours(localDate)) {
        hourSlots.push_back(application::HourSlot{hour.startUtc, hour.endUtc});
    }
    const auto report = application::buildDailyReport(storage, localDate, range.startUtc,
                                                      range.endUtc, now, hourSlots);
    std::cout << application::formatDailyReport(report, infrastructure::formatLocalClock);
    return 0;
}

int runMonitor(childmonitor::domain::IStorage& storage,
               [[maybe_unused]] const std::filesystem::path& dataDir) {
    using namespace childmonitor;
    infrastructure::WinProcessMonitor processMonitor;
    infrastructure::WinInputMonitor inputMonitor;
    infrastructure::WinSessionProvider sessionProvider;
    application::MonitorService service(processMonitor, inputMonitor, sessionProvider, storage);
#ifdef _DEBUG
    std::cout << "child-activity-monitor: monitoring started\n"
              << "data dir: " << dataDir.string() << "\n"
              << "press Ctrl+C to stop\n";
#endif
    ::SetConsoleCtrlHandler(onConsoleCtrl, TRUE);
    service.run(gStop);
#ifdef _DEBUG
    std::cout << "child-activity-monitor: stopped\n";
#endif
    return 0;
}

} // namespace

int main(int argc, char* argv[]) {
    using namespace childmonitor;
    const CommandLine cmd = parseCommandLine(argc, argv);
    if (!cmd.valid) {
        prepareConsoleOutput();
        std::cerr << kUsage;
        return 2;
    }
    if (cmd.help) {
        prepareConsoleOutput();
        std::cout << kUsage;
        return 0;
    }

    const std::filesystem::path dataDir = cmd.dataDir ? *cmd.dataDir : defaultDataDirectory();
    infrastructure::JsonlStorage storage(dataDir);
    if (cmd.report) {
        prepareConsoleOutput();
        return runReport(storage, cmd.reportDate);
    }
    // Only one monitor per data directory: a second instance would duplicate
    // activity intervals and race on sessions.jsonl. Reports stay allowed.
    infrastructure::SingleInstanceGuard instanceGuard(dataDir);
    if (instanceGuard.alreadyRunning()) {
        prepareConsoleOutput();
        std::cerr << "child-activity-monitor: уже запущен (data dir: " << dataDir.string()
                  << ")\n";
        return 1;
    }
    return runMonitor(storage, dataDir);
}

