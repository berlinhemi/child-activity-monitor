# Architecture Rules

## Layering
- src/domain/ : pure data structures (ProcessInfo, ActivityInterval, Session) and 4-5 interfaces. NO WinAPI, NO Telegram
  Domain is not a layer for its own sake: it is the contract between application and infrastructure.
  Without it application and infrastructure would couple directly and application logic could not be tested without real WinAPI/Telegram.
- src/application/ : the core. ALL business logic lives here: monitoring loop, statistics aggregation, command parsing.
  Depends only on domain interfaces. Logic must not be spread across infrastructure.
- src/infrastructure/ : WinAPI wrappers, JSONL storage, Telegram bot; implements domain interfaces.
  Isolated so every dependency can be swapped for a mock during debugging.
- No separate providers/ layer: implementations are wired into application in main() (composition root)
- All source code (main.cpp and the three layers) lives under src/.

## Persistence
- No database. Persistence is via JSONL files (JSON Lines: one JSON object per line) behind IStorage (e.g. JsonlStorage : IStorage).
- JSON library: nlohmann/json, header-only, pulled in via CMake FetchContent pinned to a release tag (v3.12.0, see memory-bank/techContext.md), never to main/master.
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

## Run mode
- Release build: windowless background process (no console, no UI).
- Development/Debug build: console subsystem, debug output goes to console.

## C++ Standard
- C++20 (required by tgbot-cpp)
- CMake >= 3.16
- Windows only (WinAPI), x64