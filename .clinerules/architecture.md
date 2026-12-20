# Architecture Rules

## Layering
- src/domain/ : pure data structures (ProcessInfo, ActivityInterval, Session, BotUpdate) and domain interfaces. NO WinAPI, NO Telegram
  Domain is not a layer for its own sake: it is the contract between application and infrastructure.
  Without it application and infrastructure would couple directly and application logic could not be tested without real WinAPI/Telegram.
- src/application/ : the core. ALL business logic lives here: monitoring loop, statistics aggregation, report building, bot command parsing, scheduling.
  Depends only on domain interfaces. Logic must not be spread across infrastructure.
- src/infrastructure/ : WinAPI wrappers, JSONL storage, local time, single-instance guard, Telegram bot (WinHTTP); implements domain interfaces.
  Isolated so every dependency can be swapped for a mock during debugging.
- No separate providers/ layer: implementations are wired into application in main() (composition root)
- All source code (main.cpp and the three layers) lives under src/.

## Persistence
- No database. Persistence is via JSONL files (JSON Lines: one JSON object per line) behind IStorage (e.g. JsonlStorage : IStorage).
- JSON library: nlohmann/json, header-only, pulled in via CMake FetchContent pinned to a release tag (v3.12.0, see memory-bank/techContext.md), never to main/master.
- Timestamps in JSONL: ISO-8601 UTC strings (YYYY-MM-DDTHH:MM:SS.mmmZ).
- Append-only writes (activity and session logs): open the file in append mode and write the whole JSON line in a single write. Readers must tolerate empty, malformed and truncated lines (a crash may leave a torn last line) by skipping them.
- Atomic full rewrite (compaction, retention, any read-modify-write of a whole file): write to a temp file, then replace the target with MoveFileEx(..., MOVEFILE_REPLACE_EXISTING).
- Tests: GoogleTest via CMake FetchContent pinned to a release tag (v1.18.0, see memory-bank/techContext.md), enabled under BUILD_TESTING, run with CTest.

## Key Interfaces (do not change signatures without asking)
- IProcessMonitor : returns active ProcessInfo (pid, exeName, windowTitle)
- IInputMonitor : returns seconds since last input (GetLastInputInfo)
- ISessionProvider : returns list of Session (boot/shutdown/sleep/resume)
- IStorage : persistence abstraction
- ITelegramApi : sendMessage / pollUpdates (Telegram Bot API transport; WinHTTP in infrastructure)
- IBotStateStore : last scheduled report date persistence
- ILocalTime : local date/time-of-day, local day/hour UTC ranges, HH:MM formatting

## Naming
- Files: PascalCase.h/.cpp
- Classes: PascalCase
- Interfaces: I prefix (IProcessMonitor)
- Namespaces: childmonitor::domain, childmonitor::application, etc.

## Run mode
- Release build: windowless background process (no console, no UI).
- Development/Debug build: console subsystem, debug output goes to console.

## C++ Standard
- C++20 (MSVC /utf-8 for Russian user-facing strings)
- CMake >= 3.16
- Windows only (WinAPI), x64