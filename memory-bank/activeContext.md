# Active Context

## Текущий фокус
- Этап 2 завершён: WinAPI-адаптеры в `src/infrastructure/` (`WinProcessMonitor`,
  `WinInputMonitor`, `WinSessionProvider`), цель `infrastructure` в CMake, Debug/Release
  собираются без предупреждений, live-проверка Debug пройдена.
- Следующий этап — `JsonlStorage : IStorage` (`nlohmann/json` v3.12.0, атомарная запись).

## Недавние изменения
- Добавлены `src/infrastructure/WinProcessMonitor.{h,cpp}` (foreground window → PID →
  `QueryFullProcessImageNameW` + `GetWindowTextW`, wide → UTF-8),
  `WinInputMonitor.{h,cpp}` (`GetLastInputInfo` + `GetTickCount`, 0 при ошибке),
  `WinSessionProvider.{h,cpp}` (чтение `System` журнала через `OpenEventLogW`/`ReadEventLogW`:
  `Kernel-General` 12/13, `Kernel-Power` 42/107, `Power-Troubleshooter` 1; сортировка + дедуп).
- `CMakeLists.txt`: STATIC-цель `infrastructure` (линкуется с `domain` и `advapi32`,
  `WIN32_LEAN_AND_MEAN`/`NOMINMAX`, `/W4 /permissive-`), exe линкуется с `infrastructure`.
- `src/main.cpp`: Debug-only smoke-вывод (активный процесс, простой, события сессий);
  live-проверка: VSCode активен, простой 0 с, 508 событий, последний Boot совпал с журналом.
- `src/infrastructure/.gitkeep` удалён.
- Этап 1 завершён: каркас CMake + слой `domain` (структуры и интерфейсы), сборка Debug/Release проверена.
- Создан `CMakeLists.txt` (C++20, x64, `domain` INTERFACE-цель, sub-system Release=WINDOWS/Debug=CONSOLE,
  `/ENTRY:mainCRTStartup` для Release).
- Добавлены `src/domain/ProcessInfo.h`, `ActivityInterval.h`, `Session.h`, `IProcessMonitor.h`,
  `IInputMonitor.h`, `ISessionProvider.h`, `IStorage.h` и заглушка `src/main.cpp`.
- Проверена сборка: `cmake -S . -B build -A x64`, Debug и Release собираются;
  Debug — CONSOLE с выводом в консоль, Release — WINDOWS (без окна).
- В документации закреплено обоснование слоёв: `domain/` — контракт (иначе application
  и infrastructure сцепятся, логику не протестировать без WinAPI/Telegram),
  `application/` — ядро (логику нельзя размазывать по infrastructure), `infrastructure/` —
  изолированные адаптеры для подмены на моки.
- Решение по режиму работы: Release — фоновый процесс без окна, Debug/разработка —
  консоль с выводом отладочной информации. Зафиксировано в `.clinerules/architecture.md`
  (раздел Run mode), README и memory bank.
- Архитектура из трёх слоёв: `domain` — структуры (`ProcessInfo`, `ActivityInterval`,
  `Session`) и интерфейсы, `application` — вся логика (цикл мониторинга, агрегация,
  разбор команд), `infrastructure` — WinAPI, JSONL, Telegram (подменяемо на моки).
- Решение: БД (SQLite) не используется — данные хранятся в JSONL-файлах
  (`nlohmann/json`, `JsonlStorage : IStorage`). Обновлены `.clinerules/architecture.md`
  и файлы memory bank.
- `README.md` наполнен: цель, возможности, стек, структура, открытые вопросы.
- Создан каталог `memory-bank/` с 6 базовыми файлами.
- Последние коммиты: `docs: initialize memory bank and add clinerules`,
  `docs: add empty TODO list`, `Initial commit`.

## Следующие шаги
1. `JsonlStorage : IStorage` (`nlohmann/json` v3.12.0 через FetchContent с пином на тег, атомарная запись).
2. `src/application/`: цикл мониторинга, агрегация статистики, разбор команд; тесты с моками.
3. Telegram-бот (tgbot-cpp v1.14, пин на тег; требует системных Boost/libcurl/OpenSSL —
   см. `techContext.md`, не чистый FetchContent), reports.
4. Composition root в `src/main.cpp` и реальный фоновый цикл.

## Активные решения / ограничения
- Строго следовать `.clinerules/architecture.md`: `domain/` не зависит от
  WinAPI и Telegram; сигнатуры ключевых интерфейсов не менять без согласования.
- Целевая платформа — только Windows x64.
- Режим работы: Release — без окна (фон); Debug/разработка — консоль с выводом отладки.
- Зависимости через FetchContent пиннятся на теги релизов, не на `main`/`master`:
  `nlohmann/json` v3.12.0, `tgbot-cpp` v1.14 (см. `memory-bank/techContext.md`).

## Заметки
- Текущее окружение — Windows (x64). VS 18 Insiders (MSVC 19.52), CMake 4.3.1 встроен в VS
  (в PATH отсутствует), генератор `Visual Studio 18 2026`, `-A x64`.
- Каталоги исходников — в `src/`: `src/domain/`, `src/application/`, `src/infrastructure/`, `src/main.cpp`.
