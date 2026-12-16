# Architecture Rules

## Layering
- domain/ : pure data structures & interfaces, NO WinAPI, NO Telegram
- application/ : orchestration & business logic, depends on domain interfaces
- infrastructure/ : WinAPI wrappers, JSON storage, Telegram bot, implements interfaces
- providers/ : interface bridges between domain and infrastructure

## Persistence
- No database. Persistence is via JSON files behind IStorage (e.g. JsonStorage : IStorage).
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