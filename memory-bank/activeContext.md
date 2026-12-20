# Active Context

## Текущий фокус
- Этап 6 завершён: Telegram-бот через WinHTTP (`ITelegramApi`/`WinHttpTelegramApi`, `BotService`,
  `BotCommandParser`, `ReportScheduler`, `MessageSplitter`, `TelegramConfig`, `JsonBotStateStore`,
  `ILocalTime`/`LocalTimeAdapter`); команды `/report [дата]`, `/help`, ежедневный отчёт по
  расписанию с досылкой пропущенного; отчёты в Telegram — только почасовая статистика
  (`formatHourlyReport`, «ЧЧ-ЧЧ  app — время; …»); 84 теста проходят в Debug и Release;
  live-проверка пройдена (с VPN): тестовое сообщение и плановый отчёт доставлены в чат.
- Этап 6.2: релей через Cloudflare Worker (Telegram без VPN) — `relay { url, secret }` в
  `telegram.json`, `WinHttpTelegramApi` шлёт `POST <url>/telegram/<method>` с `X-Relay-Secret`,
  токен бота в секретах воркера; `relay/telegram-relay.worker.js` в репо; 89 тестов;
  live при выключенном VPN: `--telegram-test` и плановый отчёт (в оба чата) доставлены.
- Следующие шаги — durability открытого интервала (checkpoint/скрытое окно на shutdown),
  ретеншн/компакция JSONL, при желании — расширение отчёта (периоды включения, диапазон дат).

## Недавние изменения
- Telegram-бот (транспорт WinHTTP + nlohmann/json, tgbot-cpp отклонён — нет Boost/libcurl/OpenSSL):
  - domain: `ITelegramApi` (`sendMessage`→bool, `pollUpdates(offset, timeout)`→`vector<BotUpdate>`),
    `BotUpdate`, `IBotStateStore`, `ILocalTime` (+`UtcRange`);
  - application: `BotCommandParser`, `MessageSplitter` (4096 байт, UTF-8-safe), `ReportScheduler`
    (dailyReportTime локально, catch-up вчерашнего, `markSent`), `BotService` (`tick`/`run`,
    whitelist, ретраи, offset=update_id+1);
  - infrastructure: `TelegramConfig` (скаляр или массив `allowedChatIds`, дефолт 21:00),
    `WinHttpTelegramApi` (POST form, HTTPS/Schannel, AUTOMATIC_PROXY, `winhttp.lib`),
    `JsonBotStateStore` (атомарная перезапись `bot-state.json`), `LocalTime::localTimeOfDay` +
    `LocalTimeAdapter`;
  - main: `--telegram-test`, поток бота при валидном `telegram.json`;
  - тесты: +32 (итого 82/82 Debug/Release); live: VPN → `--telegram-test` ok, плановый отчёт
    отправлен, `bot-state.json` = `{"lastScheduledReportDate":"2026-12-20"}`.
- Формат отчёта в Telegram — только почасовой: `DailyReport::formatHourlyReport` (заголовок
  «Отчёт за дату» + секция «По часам:», пусто → «(нет активности)»; общая `appendHourlySection`
  с `formatDailyReport`), `BotService` использует его для `/report` и планового отчёта;
  консольный `--report` без изменений; тесты 84/84; live-отчёт в новом формате отправлен.
- Защита от второго экземпляра: `infrastructure::SingleInstanceGuard` (именованный мьютекс
  `Local\child-activity-monitor-<FNV-1a хэш data-dir>`, имя — `instanceMutexName(dataDir)`,
  ключ по каталогу данных → разные `--data-dir` не конфликтуют; при падении процесса мьютекс
  освобождает ОС); `main()` создаёт гард только в режиме мониторинга: при занятом мьютексе
  сообщение «уже запущен» в stderr и выход с кодом 1; `--report`/`--help` работают при
  запущенном мониторе; тесты `SingleInstanceTests.cpp` (цель `single_instance_tests`) —
  50/50 в Debug/Release; live: второй экземпляр (Debug и Release) завершается с кодом 1,
  `--report` во время работы монитора — код 0.
- Почасовой отчёт: `HourSlot`/`HourActivity` (`hourStartUtc`, `hourEndUtc`)/`DailyReport::hours`;
  `buildDailyReport(..., hourSlots = {})` суммирует интервалы по слотам часов (клип, деление
  интервала на границе часа); `formatDailyReport` выводит секцию «По часам:» с подписью-диапазоном
  `ЧЧ-ЧЧ` (например `22-23`, `23-00`), топ-3 приложений через `; `;
  `LocalTime::localDayHours(date)` даёт 24 локальных часа (23/25 в дни DST); `main.cpp` передаёт
  слоты в `buildDailyReport`; тесты 45/45 (Debug/Release); live-проверка на демо и реальных данных.
- Этап 5:
  - `DailyReport.{h,cpp}` (application): `buildDailyReport(storage, localDate, fromUtc, toUtc, now)`
    — интервалы из UTC-файлов, покрывающих локальный день (в т.ч. предыдущая дата для
    пересечений через полночь), клип к `[fromUtc, toUtc)`; `totalOn` из сессий
    Boot/Resume→Shutdown/Sleep с обрезкой по дню (открытый период закрывается `now`);
    `formatDuration`, `formatDailyReport` (русский текст);
  - `LocalTime.{h,cpp}` (infrastructure): `localDateOf`, `localDayRange` (`mktime`), `formatLocalClock`;
  - `main.cpp`: CLI-разбор (`--data-dir`, `--report [ГГГГ-ММ-ДД]`, `--help`), `prepareConsoleOutput`
    (Release: `AttachConsole` + `freopen(CONOUT$)` + CP UTF-8, если stdout не перенаправлен),
    `SetConsoleCtrlHandler` → `gStop` → `run()` завершает цикл и делает `flush()`;
  - CMake: `/utf-8` для MSVC; exe линкуется с `application` + `infrastructure`; тесты
    `DailyReportTests.cpp` (8) + `LocalTimeTests.cpp` (3, цель `local_time_tests`);
  - live: `--help` и `--report 2026-12-19` на тестовом каталоге (Debug/Release) — ок.
- Этап 4 — `src/application/`:
  - `ActivityTracker`: конечный автомат интервалов (продление/смена процесса и заголовка окна,
    простой ≥ `idleThreshold` закрывает интервал в момент последнего ввода с клампом к старту,
    нет foreground-окна → закрытие, `flush()`; нулевые интервалы не сохраняются);
  - `SessionSynchronizer`: дедуп-синк `ISessionProvider → IStorage` по `(timestamp, event)`;
  - `ActivityStatistics`: `summarizeActivity(intervals[, from, to))` — `totalActive` и
    `processes` по `exeName` (desc по времени, tie → имя asc), клип к диапазону;
  - `MonitorService`: `tick()` / `run(const std::atomic<bool>& stop)` / `syncSessions()`,
    инъекция `Clock` и `Sleeper` (по умолчанию `system_clock::now` / `sleep_for`) для тестов;
  - тесты: `tests/DomainMocks.h` (gmock-моки без `final`, т.к. `NiceMock`/`StrictMock` наследуются),
    `tests/TestSupport.h` (`utcAt`), `ActivityTrackerTests`, `SessionSynchronizerTests`,
    `ActivityStatisticsTests`, `MonitorServiceTests`; цель `application_tests` (`GTest::gmock_main`);
  - `CMakeLists.txt`: цель `application` (STATIC, `/W4 /permissive-`, линк `domain`);
    `src/application/.gitkeep` удалён; Debug/Release — 31/31 тестов, без предупреждений.
- Разбор команд отложен до этапа Telegram-бота (команды/формат отчётов — открытый вопрос).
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
1. Durability: периодический checkpoint открытого интервала или обработка завершения сеанса
   Windows (скрытое окно `WM_QUERYENDSESSION`/`WM_ENDSESSION`) — чтобы не терять активность при
   выключении/жёстком завершении; событие Shutdown/Sleep из журнала приходит только после
   следующей загрузки.
2. Ретеншн/компакция JSONL (атомарная перезапись temp+replace) — политика TBD.
3. Расширение отчёта (по желанию): список периодов включения, отчёт за диапазон дат,
   дополнительные команды бота.
4. Если понадобится доставка без VPN/при блокировке Telegram — прокси-настройки или
   вынесение бота на сервер (long polling из монитора работает через VPN/системный прокси).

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
