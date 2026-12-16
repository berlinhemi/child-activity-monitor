# Tech Context

## Стек
- Язык: C++20.
- Система сборки: CMake >= 3.16.
- Платформа: Windows только, x64 (WinAPI).
- Персистентность: JSONL-файлы (JSON Lines), библиотека `nlohmann/json` (header-only, через CMake FetchContent).
- Telegram-бот: tgbot-cpp (обуславливает требование C++20).
- IDE: VS Code (в `.gitignore` также шаблоны CLion/JetBrains).

## Ограничения
- Windows-only: WinAPI-зависимости (`GetLastInputInfo` и др.) несовместимы
  со сборкой/запуском на Linux/macOS.
- В `.clinerules/architecture.md` слои `domain/` и `application/` не должны
  тянуть WinAPI/Telegram.

## Зависимости
- Управляются через CMake; файл `CMakeLists.txt` на момент инициализации
  memory bank ещё не создан.
- Планируемые зависимости: `nlohmann/json` (FetchContent), `tgbot-cpp` (FetchContent).
- `.gitignore` настроен под артефакты CMake (`CMakeCache.txt`, `CMakeFiles`,
  `_deps`, `compile_commands.json` и т.д.).

## Режим работы
- Release: фоновый процесс без окна — подсистема Windows, без консоли и UI.
- Debug/разработка: консольная подсистема, отладочная информация выводится в консоль.
- Механизм выбора подсистемы (CMake `WIN32_EXECUTABLE` / generator expression
  `$<CONFIG:...>` или отдельная опция) — уточнить при создании `CMakeLists.txt`.

## Сборка и запуск
- Пока не настроены (нет `CMakeLists.txt`, нет исходников).
- Ожидаемые шаги (после создания CMake-проекта):
  - `cmake -S . -B build -A x64`
  - `cmake --build build --config Release`

## Текущее состояние репозитория
- Файлы: `README.md`, `.gitignore`, `.clinerules/architecture.md`,
  `.clinerules/memory-bank.md`, `memory-bank/*`.
- Исходный код отсутствует.
