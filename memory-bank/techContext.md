# Tech Context

## Стек
- Язык: C++20.
- Система сборки: CMake >= 3.16.
- Платформа: Windows только, x64 (WinAPI).
- Персистентность: JSONL-файлы (JSON Lines), библиотека `nlohmann/json` v3.12.0
  (header-only, через CMake FetchContent с пином на тег).
- Telegram-бот: tgbot-cpp v1.14 (обуславливает требование C++20).
- IDE: VS Code (в `.gitignore` также шаблоны CLion/JetBrains).

## Ограничения
- Windows-only: WinAPI-зависимости (`GetLastInputInfo` и др.) несовместимы
  со сборкой/запуском на Linux/macOS.
- В `.clinerules/architecture.md` слои `domain/` и `application/` не должны
  тянуть WinAPI/Telegram.

## Зависимости
- Управляются через CMake; `CMakeLists.txt` создан (этап 1: только `domain` INTERFACE-цель).
- Подключаются через `FetchContent` с жёстким пином на тег релиза (`GIT_TAG`), а не на
  ветку `main`/`master`: без пина сборка может сломаться при обновлении зависимостей.
- Запланированные зависимости (закреплённые версии):
  - `nlohmann/json` — тег **`v3.12.0`**, репозиторий `https://github.com/nlohmann/json`
    (header-only; этап 3, `JsonlStorage`). `GIT_TAG v3.12.0`.
  - `tgbot-cpp` — тег **`v1.14`**, репозиторий `https://github.com/reo7sp/tgbot-cpp`
    (этап 5, Telegram-бот). `GIT_TAG v1.14`.
- Правило: в `CMakeLists.txt` для `FetchContent_Declare` всегда указывается `GIT_TAG <тег>`
  (никаких плавающих ссылок); при обновлении версии тег меняется синхронно в `CMakeLists.txt`
  и в этом файле.
- `.gitignore` настроен под артефакты CMake (`CMakeCache.txt`, `CMakeFiles`,
  `_deps`, `compile_commands.json`, `build/` и т.д.).

## Режим работы
- Release: фоновый процесс без окна — подсистема Windows, без консоли и UI.
- Debug/разработка: консольная подсистема, отладочная информация выводится в консоль.
- Реализовано в `CMakeLists.txt`: `WIN32_EXECUTABLE "$<NOT:$<CONFIG:Debug>>"`;
  в Release дополнительно `/ENTRY:mainCRTStartup` (MSVC), чтобы точкой входа оставался `main()`.

## Сборка и запуск
- Тулчейн: VS 18 Insiders (MSVC 19.52), встроенный CMake 4.3.1, Windows SDK 10.0.26100.0.
  `cmake` и `cl` не в PATH: использовался путь
  `C:\Program Files\Microsoft Visual Studio\18\Insiders\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`.
- Генератор: `Visual Studio 18 2026` (по умолчанию), платформа `-A x64`.
- Команды:
  - `cmake -S . -B build -A x64`
  - `cmake --build build --config Debug` → `build\Debug\child-activity-monitor.exe` (консоль)
  - `cmake --build build --config Release` → `build\Release\child-activity-monitor.exe` (без окна)

## Текущее состояние репозитория
- Файлы: `README.md`, `.gitignore`, `CMakeLists.txt`, `src/main.cpp`, `.clinerules/*`,
  `memory-bank/*`, `src/domain/*` (3 структуры + 4 интерфейса), `src/application/.gitkeep`,
  `src/infrastructure/.gitkeep`. Весь исходный код — под `src/`.
