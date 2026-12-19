# Active Context

## Текущий фокус
- Этап 3 завершён: `JsonlStorage : IStorage` (`nlohmann/json` v3.12.0, append, ISO-8601 UTC),
  подключён GoogleTest v1.18.0 через FetchContent, 7 тестов проходят в Debug и Release.
- Следующий этап — `src/application/`: цикл мониторинга (сбор активного процесса и простоя в
  `ActivityInterval`), синхронизация сессий в `IStorage`, агрегация статистики; тесты с моками
  интерфейсов domain (gmock уже доступен через googletest).

## Недавние изменения
- Добавлены `src/infrastructure/JsonlStorage.{h,cpp}` (`JsonlStorage final : domain::IStorage`):
  конструктор принимает каталог данных (создаёт его), `appendActivityInterval` пишет в
  `activity-YYYY-MM-DD.jsonl` по UTC-дате `start`, `appendSession` — в `sessions.jsonl`;
  формат времени — ISO-8601 UTC строка `YYYY-MM-DDTHH:MM:SS.mmmZ` (миллисекунды);
  запись — append одной полной строкой; чтение пропускает пустые/битые/неполные строки и
  строки с неизвестными полями/датами; время форматируется/парсится вручную (без `sscanf`).
- Решение по записи: для JSONL выбран **append** (по решению пользователя), устойчивость к
  оборванной последней строке обеспечивается читателем; закреплено в `.clinerules/architecture.md`
  (Append-only writes / Atomic full rewrite): атомарная замена temp+replace — для полной
  перезаписи (ретеншн/компакция, TBD). В `.clinerules` также добавлены формат времени ISO-8601 UTC
  и правило тестов (GoogleTest v1.18.0, BUILD_TESTING, CTest).
- Тесты: `tests/CMakeLists.txt` + `tests/JsonlStorageTests.cpp` (GoogleTest v1.18.0 через
  FetchContent с `GIT_TAG`, `gtest_force_shared_crt ON`, `gtest_discover_tests`, запуск через
  `ctest --test-dir build -C Debug`); 7 тестов, все проходят в Debug и Release.
- `CMakeLists.txt`: `include(FetchContent)` + `nlohmann_json` (`GIT_TAG v3.12.0`, `GIT_SHALLOW TRUE`),
  `infrastructure` линкуется с `nlohmann_json::nlohmann_json` (PRIVATE); добавлен `include(CTest)`
  и блок `if(BUILD_TESTING)` с googletest (`GIT_TAG v1.18.0`) и `add_subdirectory(tests)`.
- Решение по зависимостям для тестов: GoogleTest подключается через FetchContent (пин на тег),
  а не git submodule — единообразно с правилом проекта про FetchContent и теги релизов.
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
1. `src/application/`: цикл мониторинга (активный процесс + простой → `ActivityInterval`,
   игнор простоя дольше порога), синхронизация сессий (`ISessionProvider` → `IStorage`, дедуп),
   агрегация статистики по дням/интервалам; тесты с моками интерфейсов domain на gmock.
2. Telegram-бот (tgbot-cpp v1.14, пин на тег; требует системных Boost/libcurl/OpenSSL —
   см. `techContext.md`, не чистый FetchContent), reports.
3. Composition root в `src/main.cpp` (каталог данных `%APPDATA%\child-activity-monitor\`)
   и реальный фоновый цикл.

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
