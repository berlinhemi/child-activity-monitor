# Architecture Rules

## Layering
- domain/ : pure data structures (ProcessInfo, ActivityInterval, Session) and 4-5 interfaces. NO WinAPI, NO Telegram
- application/ : all business logic: monitoring loop, statistics aggregation, command parsing. Depends only on domain interfaces
- infrastructure/ : WinAPI wrappers, JSONL storage, Telegram bot; implements domain interfaces. Isolated so every dependency can be swapped for a mock during debugging
- No separate providers/ layer: implementations are wired into application in main() (composition root)

## Persistence
- No database. Persistence is via JSONL files (JSON Lines: one JSON object per line) behind IStorage (e.g. JsonlStorage : IStorage).
- JSON library: nlohmann/json, header-only, pulled in via CMake FetchContent.
- Atomic writes: write to a temp file, then replace the target with MoveFileEx(..., MOVEFILE_REPLACE_EXISTING).

## Key Interfaces (do not change signatures without asking)
- IProcessMonitor : returns active ProcessInfo (pid, exeName, windowTitle)
- IInputMonitor : returns seconds since last input (GetLastInputInfo)
- ISessionProvider : returns list of Session (boot/shutdown/sleep/resume)
- IStorage : persistence abstraction

## Naming
- Files: PascalCase.h/.cpp
- Classes: PascalCase
- Interfaces: I prefix (IProcessMonitor)
- Namespaces: childmonitor::domain, childmonitor::application, etc.

## C++ Standard
- C++20 (required by tgbot-cpp)
- CMake >= 3.16
- Windows only (WinAPI), x64