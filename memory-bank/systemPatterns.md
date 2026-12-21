# System Patterns

## Архитектура (слои)
- `src/domain/` — чистые данные и интерфейсы: структуры `ProcessInfo`, `ActivityInterval`,
  `Session` и 4–5 интерфейсов. Запрещены WinAPI и Telegram.
- `src/application/` — ядро: вся логика — цикл мониторинга, агрегация статистики, разбор команд;
  зависит только от интерфейсов domain.
- `src/infrastructure/` — WinAPI, JSONL-хранилище, Telegram-бот; реализуют интерфейсы domain,
  изолированы, чтобы при отладке подменяться на моки.

Весь исходный код (включая `main.cpp`) — под `src/`.

Направление зависимостей: `application -> domain`, `infrastructure -> domain`;
связывание реализаций с интерфейсами происходит в `main()` (composition root).
Зависимостей domain от верхних слоёв быть не должно.

## Зачем именно так (обоснование границ)
- `domain/` — не «слой ради слоя», а контракт между application и infrastructure:
  без него application и infrastructure сцепятся напрямую, а логику нельзя будет
  тестировать без реального WinAPI/Telegram.
- `application/` — ядро; логику нельзя размазывать по infrastructure.
- `infrastructure/` — изолированные адаптеры: при отладке подменяются на моки.

## Слой application (состав)
- `ActivityTracker` — автомат `ActivityInterval`: сэмплы `IProcessMonitor` + `IInputMonitor`;
  интервал продлевается при том же `ProcessInfo`, закрывается при смене процесса/заголовка
  (новый начинается в тот же момент), при простое ≥ `idleThreshold` (конец — момент последнего
  ввода, с клампом к старту), при отсутствии foreground-окна и по `flush()`; нулевые не пишутся.
- `SessionSynchronizer` — идемпотентный перенос `ISessionProvider → IStorage` по ключу
  `(timestamp, event)`; `synchronize(cutoffUtc = nullopt)` пропускает события провайдера
  старше cutoff (ретеншн-окно), чтобы очищенные сессии не импортировались заново.
- `ActivityStatistics` — `summarizeActivity(intervals[, from, to))` → `ActivitySummary`
  (`totalActive`, `processes` по `exeName`: время desc, имя asc; клип к диапазону).
- `MonitorService` — цикл: `tick()` (ретеншн: при переданном `IStorageRetention` prune на первом
  тике и раз в UTC-день, cutoff = начало UTC-дня `today − (retentionDays−1)`, дефолт 7 дней;
  синк сессий, когда `sessionSyncInterval` истёк, с тем же cutoff; затем сэмпл),
  `run(stop)` (цикл + `flush()` при остановке), `syncSessions()`. `Clock`/`Sleeper` — `std::function`
  с дефолтами (`system_clock::now` / `sleep_for`), инъекция для тестов без реального сна.
- `MonitorConfig` — `sampleInterval` (5 с), `idleThreshold` (60 с), `sessionSyncInterval` (300 с);
  compile-time (файла конфигурации мониторинга нет).
- `DailyReport` — `buildDailyReport(storage, localDate, fromUtc, toUtc, now, hourSlots = {})` →
  `DailyReport` (`date`, `totalOn` из сессий Boot/Resume→Shutdown/Sleep с обрезкой по дню,
  `activity` с клипом, `hours` — по `HourSlot` с `totalActive > 0`, `sessions` дня);
  `formatDuration`, `formatDailyReport` — русский текстовый отчёт с секцией «По часам:»
  (подпись `ЧЧ-ЧЧ` из `hourStartUtc`/`hourEndUtc`, топ-3 приложений);
  `formatHourlyReport(report, formatClock, topApps = 3)` — компактный вариант для Telegram:
  заголовок «Отчёт за дату» + только секция «По часам:» (общая `appendHourlySection` с
  параметром `topApps`; пусто → «(нет активности)»).
  Локальные границы дня/часов считает `LocalTime` (`infrastructure`) и передаёт в application.
- Telegram-бот: `BotCommandParser` (`/report [ГГГГ-ММ-ДД]`, `/today`, `/help`, `@bot`-суффикс),
  `MessageSplitter` (≤4096 байт, по строкам, UTF-8-safe), `ReportScheduler` (расписание
  `ReportSchedule` — локальные времена суток; `dueReport(now)` → самый свежий слот ≤ now среди
  сегодня/вчера, не покрытый последней отправкой; догон пропущенного слота вчера; `markSent`
  по `ScheduledReportMark {reportDate, slotTime}`), `BotService` (`tick` = poll → команды →
  плановый отчёт; `run(stop)`; whitelist чатов; ретраи без `markSent` при ошибке;
  `offset = update_id + 1`; `topAppsPerHour` для отчёта). Bot работает в отдельном потоке из `main`.
- Ретеншн (7 дней): `domain::IStorageRetention::pruneBefore(cutoffUtc)` реализован в
  `JsonlStorage` (удаление `activity-YYYY-MM-DD.jsonl` с UTC-датой < даты cutoff; атомарная
  перезапись `sessions.jsonl` temp + `MoveFileEx(MOVEFILE_REPLACE_EXISTING)` с событиями
  `timestamp >= cutoffUtc`, битые строки отбрасываются; при занятом файле — best-effort,
  повтор на следующем дне). Вызывает `MonitorService`.
- Тесты — `tests/ApplicationTests`-набор (`application_tests`, gmock): моки интерфейсов domain
  в `tests/DomainMocks.h` (без `final`, т.к. `NiceMock`/`StrictMock` наследуются от мока),
  `tests/FakeLocalTime.h` — детерминированный `ILocalTime`.

## Composition root и CLI (`src/main.cpp`)
- `main.cpp` — единственное место, где связываются реализации: `JsonlStorage`, WinAPI-адаптеры,
  `MonitorService`; `LocalTime` (`infrastructure`) даёт локальные границы дня и `HH:MM`.
- CLI: `--data-dir <путь>` (по умолчанию `%APPDATA%\child-activity-monitor`),
  `--report [ГГГГ-ММ-ДД]`, `--telegram-test`, `--help`; без аргументов — фоновый цикл до Ctrl+C
  (`flush` в конце), плюс поток `BotService` при валидном `telegram.json`.
- Release — GUI-подсистема: для `--report`/`--help` из консоли `AttachConsole` + `freopen(CONOUT$)`,
  только если stdout не перенаправлен; `SetConsoleOutputCP(CP_UTF8)`; `/utf-8` для MSVC.

## Ключевые интерфейсы (сигнатуры менять нельзя без согласования)
- `IProcessMonitor` — активный `ProcessInfo` (pid, exeName, windowTitle).
- `IInputMonitor` — секунды с последнего ввода (`GetLastInputInfo`).
- `ISessionProvider` — список `Session` (boot/shutdown/sleep/resume).
- `IStorage` — абстракция персистентности.
- `IStorageRetention` — ретеншн-очистка хранилища (`pruneBefore(cutoffUtc)`).
- `ITelegramApi` — `sendMessage` / `pollUpdates` (транспорт Bot API; в infrastructure — WinHTTP).
- `IBotStateStore` — `ScheduledReportMark {reportDate, slotTime}` последнего отправленного
  планового отчёта (`bot-state.json`; старый формат с датой читается).
- `ILocalTime` — локальная дата/время суток, UTC-границы дня и часов, формат `HH:MM`
  (реализация — `LocalTimeAdapter` поверх `LocalTime`).

## Соглашения об именовании
- Файлы: `PascalCase.h` / `PascalCase.cpp`.
- Классы: `PascalCase`.
- Интерфейсы: префикс `I` (`IProcessMonitor`).
- Пространства имён: `childmonitor::domain`, `childmonitor::application`,
  `childmonitor::infrastructure` и т.п.

## Технические решения
- C++20 (требуется tgbot-cpp), CMake >= 3.16, Windows x64 (WinAPI).
- Персистентность — JSONL-файлы через `IStorage` (`JsonlStorage` в infrastructure),
  библиотека `nlohmann/json` v3.12.0 (header-only, подключается через CMake FetchContent с пином на тег).
- Доставка отчётов — Telegram-бот на tgbot-cpp в слое infrastructure.
- Зависимости через CMake FetchContent пиннятся на теги релизов (не на ветки): `nlohmann/json`
  — `v3.12.0`, `tgbot-cpp` — `v1.14` (актуальные пины — в `memory-bank/techContext.md` и `CMakeLists.txt`).
- `tgbot-cpp` дополнительно требует системных библиотек (Boost headers, libcurl, TLS-бэкенд
  OpenSSL/Schannel) и штатно собирается через Conan 2; через один FetchContent не собирается
  (детали и варианты — в `memory-bank/techContext.md`).
- Мониторинг ввода — WinAPI `GetLastInputInfo` в инфраструктурном адаптере.
- Режим работы: Release — фоновый процесс без окна (без консоли и UI); Debug/разработка —
  консольная подсистема с отладочным выводом в консоль.

## Принципы
- Инверсия зависимостей: application знает только интерфейсы, не реализации.
- Инфраструктурные детали (WinAPI/JSONL/Telegram) изолированы от бизнес-логики и
  подменяются на моки при отладке.

## Хранение данных (JSONL)
- БД не используется; всё хранение — JSONL-файлы (JSON Lines, один JSON-объект
  в строке) за интерфейсом `IStorage`.
- Каталог данных: `%APPDATA%\child-activity-monitor\` (уточняемо); в `JsonlStorage`
  передаётся конструктором (создаётся при отсутствии).
- Файлы:
  - `activity-YYYY-MM-DD.jsonl` — интервалы активности за день (UTC-дата `start`);
  - `sessions.jsonl` — события сессий (boot/shutdown/sleep/resume).
- Формат строк (`JsonlStorage`):
  - интервал: `{"start":"2026-12-19T10:00:00.000Z","end":"...","pid":1234,"exeName":"...","windowTitle":"..."}`;
  - сессия: `{"timestamp":"2026-12-19T08:00:00.125Z","event":"Boot"}` (`Boot|Shutdown|Sleep|Resume`).
- Время — ISO-8601 UTC строка `YYYY-MM-DDTHH:MM:SS.mmmZ`.
- Запись — **append** целой строкой (решение пользователя); читатель пропускает пустые,
  битые и неполные строки (оборванный хвост при аварии), невалидный UTF-8 в `dump`
  заменяется. Атомарная замена (temp + `MoveFileEx(..., MOVEFILE_REPLACE_EXISTING)`)
  остаётся правилом для полной перезаписи файлов (ретеншн/компакция — TBD).
- Ретеншн: 7 календарных UTC-дней (сегодня + 6 предыдущих) — `IStorageRetention::pruneBefore`
  в `JsonlStorage`, вызывается `MonitorService` на первом тике и раз в UTC-день; `SessionSynchronizer`
  не импортирует события старше cutoff. Отчёт за дату старше 7 дней — пустой.
- Реализация: `JsonlStorage : IStorage` в слое infrastructure; тесты — `tests/JsonlStorageTests.cpp`
  (GoogleTest, `BUILD_TESTING`, CTest).
