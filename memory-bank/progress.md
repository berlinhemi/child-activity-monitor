# Progress

## Что работает
- Этап 7 (настраиваемое расписание отправки + ретеншн 7 дней):
  - `telegram.json`: блок `schedule { times: ["HH:MM", ...], topAppsPerHour }` — несколько
    отправок в день (сортировка/дедуп), `topAppsPerHour` 1..10 (дефолт 3); legacy
    `dailyReportTime` поддерживается (= `times` из одного времени), по умолчанию `["21:00"]`;
    `pollTimeoutSeconds`/`pollPauseSeconds` остались хардкодом;
  - `ReportSchedule`/`DueReport`/`ReportScheduler` (слоты сегодня/вчера, «самый свежий слот ≤ now
    позже последней отправки», догон пропущенного вечернего слота утром до первого слота дня);
  - `domain::ScheduledReportMark {reportDate, slotTime}`; `IBotStateStore::lastScheduledReport/
    setLastScheduledReport`; `JsonBotStateStore` пишет `{"lastScheduledReport":{...}}`, читает
    старый `{"lastScheduledReportDate":"YYYY-MM-DD"}` как «отправлено в конце дня»;
  - `formatHourlyReport`/`appendHourlySection` с параметром `topApps` (дефолт 3);
  - ретеншн: `domain::IStorageRetention::pruneBefore(cutoffUtc)`; `JsonlStorage` удаляет
    `activity-YYYY-MM-DD.jsonl` старше UTC-даты cutoff и атомарно переписывает `sessions.jsonl`
    (temp + `MoveFileEx`, события `timestamp >= cutoffUtc`); `MonitorService` (опциональный
    `IStorageRetention*`, дефолт 7 дней) вызывает prune на первом `tick` и раз в UTC-день,
    cutoff = начало UTC-дня `today − 6`; `SessionSynchronizer::synchronize(cutoff)` не импортирует
    старые события журнала Windows; `main.cpp` передаёт `JsonlStorage` как `IStorageRetention`;
  - тесты: новые `ReportSchedulerTests` (много времён, догон, дедуп, TZ), `BotServiceTests`
    (+слоты, +topApps), `TelegramConfigTests` (+schedule/валидация), `SessionSynchronizerTests`
    (+cutoff), `MonitorServiceTests` (+ретеншн), `JsonlStorageTests` (+prune), новая цель
    `bot_state_tests` (`JsonBotStateStoreTests`), `DailyReportTests` (+topN); итого 108 тестов
    (Debug/Release — 108/108 passed), сборка Debug/Release — ок.
- Этап 1 (каркас + домен):
  - `CMakeLists.txt`: C++20, x64, Windows-only, цель `child-activity-monitor`, INTERFACE-цель `domain`;
  - исходники: `src/main.cpp` и `src/domain/*` (структуры `ProcessInfo.h`,
    `ActivityInterval.h`, `Session.h`; интерфейсы `IProcessMonitor.h`, `IInputMonitor.h`,
    `ISessionProvider.h`, `IStorage.h`); `src/application/` и `src/infrastructure/` пока с `.gitkeep`;
  - `src/main.cpp` (заглушка): в Debug печатает строку в консоль, в Release ничего не делает;
  - подсистема: Debug — CONSOLE, Release — WINDOWS (без окна); проверено чтением PE-заголовка;
  - сборка Debug и Release проходит без ошибок.
- Этап 2 (WinAPI-адаптеры в `src/infrastructure/`):
  - цель CMake `infrastructure` (STATIC, линкуется с `domain` + `advapi32`), exe линкуется с ней;
  - `WinProcessMonitor` — активный процесс/окно (foreground window → PID → exe + title, UTF-8);
  - `WinInputMonitor` — простой ввода (`GetLastInputInfo`, 0 при ошибке);
  - `WinSessionProvider` — boot/shutdown/sleep/resume из системного журнала событий
    (`Kernel-General` 12/13, `Kernel-Power` 42/107, `Power-Troubleshooter` 1), сортировка + дедуп;
  - Debug-сборка дополнена smoke-выводом `main.cpp`; проверено live: активный процесс VSCode,
    простой 0 с, 508 событий сессий, последний Boot совпал с журналом (Kernel-General 12);
  - сборка Debug и Release проходит без предупреждений.
- Этап 3 (JSONL-хранилище + тесты):
  - `src/infrastructure/JsonlStorage.{h,cpp}` — `JsonlStorage : IStorage` на `nlohmann/json` v3.12.0:
    файлы `activity-YYYY-MM-DD.jsonl` (UTC-дата начала интервала) и `sessions.jsonl`;
    timestamp — ISO-8601 UTC строка `YYYY-MM-DDTHH:MM:SS.mmmZ`; запись — append (одна строка =
    один полный JSON-объект + `\n`); чтение устойчиво к пустым/битым/неполным строкам
    (пропуск), к невалидному UTF-8 в `dump` применяется replace; каталог данных создаётся
    в конструкторе;
  - тесты: GoogleTest v1.18.0 через FetchContent (пин на тег, `gtest_force_shared_crt ON`),
    `tests/CMakeLists.txt` (`gtest_discover_tests`) + `tests/JsonlStorageTests.cpp` — 7 кейсов
    (round-trip интервалов и сессий, дневной файл по UTC-дате старта, UTF-8 title, битые строки,
    отсутствующие файлы, дозапись в существующий файл); Debug и Release — 7/7 passed, без предупреждений;
  - `CMakeLists.txt`: `include(FetchContent)` + `nlohmann_json` (GIT_TAG v3.12.0) → линк
    `nlohmann_json::nlohmann_json` в `infrastructure`; `include(CTest)` + `BUILD_TESTING` + googletest.
- Этап 4 (логика в `src/application/`, зависит только от `domain`):
  - цель CMake `application` (STATIC, линк `domain`); `.gitkeep` удалён;
  - `MonitorConfig.h` — `sampleInterval` (5 с), `idleThreshold` (60 с), `sessionSyncInterval` (300 с);
  - `ActivityTracker` — сэмплы `IProcessMonitor`/`IInputMonitor` → `ActivityInterval`: продление
    при том же процессе/окне, новый интервал при смене процесса или заголовка окна (граница
    в момент сэмпла), закрытие при простое ≥ порога (конец = момент последнего ввода, не
    раньше старта), при отсутствии foreground-окна и по `flush()`; нулевые интервалы не пишутся;
  - `SessionSynchronizer` — копирует сессии `ISessionProvider → IStorage`, пропуская уже
    сохранённые (ключ `(timestamp, event)`), возвращает число добавленных;
  - `ActivityStatistics` — `summarizeActivity(intervals)` и клип к `[from, to)`:
    `totalActive` + `processes` по `exeName` (сортировка по времени desc, затем имя asc);
  - `MonitorService` — `tick()` (синк сессий по расписанию + сэмпл), `run(stop)` (цикл с
    `sampleInterval`, `flush()` при остановке), инъекция `Clock`/`Sleeper` для тестов без сна;
  - тесты `application_tests` (gmock): моки `tests/DomainMocks.h`, `tests/TestSupport.h`,
    `ActivityTrackerTests.cpp` (9), `SessionSynchronizerTests.cpp` (5),
    `ActivityStatisticsTests.cpp` (7), `MonitorServiceTests.cpp` (3); Debug и Release — 31/31 passed
    (7 JsonlStorage + 24 application), без предупреждений;
  - разбор команд отложен до этапа Telegram-бота: формат отчётов/команды — открытый вопрос.
- Этап 5 (composition root + текстовый отчёт, без Telegram):
  - `src/application/DailyReport.{h,cpp}`: `buildDailyReport(storage, localDate, fromUtc, toUtc, now)`
    — грузит `activity-YYYY-MM-DD.jsonl` за все UTC-даты, покрывающие локальный день
    (включая предыдущую дату для интервалов через полночь), клип к `[fromUtc, toUtc)`,
    сессии дня (отсортированы), `totalOn` из Boot/Resume→Shutdown/Sleep (открытый период
    закрывается `now`); `formatDuration` («2 ч 15 мин»/«45 мин»/«30 сек») и
    `formatDailyReport` (русский текст, колонка «HH:MM  Событие»);
  - `src/infrastructure/LocalTime.{h,cpp}`: `localDateOf`, `localDayRange` (локальная
    полночь→UTC через `mktime`, DST-осознанно), `formatLocalClock` (`localtime_s`);
  - `src/main.cpp`: CLI `[--data-dir <путь>] [--report [ГГГГ-ММ-ДД]] [--help]`; без аргументов —
    фоновый цикл `MonitorService::run(stop)` (WinAPI-адаптеры + `JsonlStorage`, каталог по
    умолчанию `%APPDATA%\child-activity-monitor`), `SetConsoleCtrlHandler` → `stop` + `flush`;
    для Release (GUI-подсистема) `--report`/`--help` из консоли: `AttachConsole(ATTACH_PARENT_PROCESS)`
    + `freopen("CONOUT$")` (только если stdout не перенаправлен) + `SetConsoleOutputCP(UTF8)`;
    exe линкуется с `application` + `infrastructure`;
  - CMake: `/utf-8` для MSVC (русские строки), цели `application`/`infrastructure` дополнены,
    `local_time_tests`; тесты `DailyReportTests.cpp` (8) и `LocalTimeTests.cpp` (3) — итого 42 теста
    (Debug/Release — 42/42 passed, сборка без предупреждений);
  - live-проверка: `--help` и `--report 2026-12-19` на тестовых JSONL (Debug и Release) —
    отчёт корректен (UTC+3, клип интервалов, сессии, «Компьютер включён: 5 ч»).
- Почасовой отчёт (доработка этапа 5):
  - `DailyReport`: `HourSlot` (UTC-границы локального часа), `HourActivity` (час + `ActivitySummary`),
    поле `DailyReport::hours` — только часы с `totalActive > 0`, по порядку; в
    `buildDailyReport(..., now, hourSlots = {})` для каждого слота `summarizeActivity(intervals,
    slot.startUtc, slot.endUtc)` (интервал через границу часа делится между часами);
  - `formatDailyReport`: секция «По часам:» между списком приложений и «Сессии:» —
    `ЧЧ-ЧЧ  app — время; app — время; app — время` (подпись — диапазон локальных часов
    `hourStartUtc..hourEndUtc`, топ-3 на час; если `hours` пуст — секции нет);
  - `LocalTime::localDayHours(date)` — границы локальных часов дня через `mktime`
    (24 слота; 23/25 на днях DST, схлопнутые часы объединяются), `main.cpp` передаёт слоты в отчёт;
  - тесты: `BuildsHourlyBreakdownSkippingEmptyHours`, `RendersHourlyTopThreeOnly`,
    `LocalTimeTest.DayHoursCoverTheDayContiguously` — итого 45 тестов (Debug/Release — 45/45);
  - live: демо-каталог (пустой час пропущен, 4 приложения в часе → топ-3, интервал через
    границу часа) и реальный отчёт за 2026-12-19 из `%APPDATA%` — ок.
- Защита от второго экземпляра монитора:
  - `src/infrastructure/SingleInstanceGuard.{h,cpp}`: именованный мьютекс
    `Local\child-activity-monitor-<FNV-1a 64 хэш нормализованного (weakly_canonical) пути
    data-dir в нижнем регистре>` (`CreateMutexW` + `ERROR_ALREADY_EXISTS`); `alreadyRunning()`,
    RAII-закрытие handle; при падении процесса ОС освобождает мьютекс сама (нет «залипших»
    блокировок); разные `--data-dir` не конфликтуют;
  - `main.cpp`: гард только в режиме мониторинга (после `--report`/`--help`), при занятом
    мьютексе — сообщение «уже запущен» в stderr и выход с кодом 1; `--report` при работающем
    мониторе разрешён;
  - тесты `tests/SingleInstanceTests.cpp` (цель `single_instance_tests`): имя мьютекса
    детерминировано/регистронезависимо, разные каталоги → разные имена, второй гард видит
    `alreadyRunning`, освобождение при разрушении, нет конфликта между разными каталогами —
    итого 50 тестов (Debug/Release — 50/50);
  - live (Debug и Release): первый экземпляр работает, второй выходит с кодом 1 и сообщением,
    `--report` во время работы монитора — код 0.
- Этап 6 (Telegram-бот, транспорт — WinHTTP вместо tgbot-cpp):
  - решение: tgbot-cpp (Boost/libcurl/OpenSSL/Conan) отклонён в пользу WinHTTP + nlohmann/json —
    для двух вызовов Bot API (`getUpdates`, `sendMessage`) не нужны тяжёлые зависимости;
  - domain: `BotUpdate`, `ITelegramApi` (`sendMessage`, `pollUpdates`), `IBotStateStore`,
    `ILocalTime` (+ `UtcRange`); существующие интерфейсы не менялись;
  - application: `BotCommandParser` (`/report [ГГГГ-ММ-ДД]`, `/today`, `/help`, суффикс `@bot`,
    регистронезависимо), `MessageSplitter` (≤4096 байт, по строкам, hard-split по границе UTF-8),
    `ReportScheduler` (ежедневно в `dailyReportTime` локально, досылка вчерашнего при пропуске,
    `markSent`), `BotService` (`tick` — poll → команды → плановый отчёт; `run(stop)`; whitelist
    чатов; ошибки доставки → повтор, дата не отмечается; offset обновляется по update_id+1);
  - infrastructure: `TelegramConfig` (`telegram.json`: `token`, `allowedChatIds` — число или
    массив, `dailyReportTime` «HH:MM», дефолт 21:00; нет/битый файл → бот выключен),
    `WinHttpTelegramApi` (`WinHttpOpen` + AUTOMATIC_PROXY, HTTPS/Schannel, POST form-urlencoded,
    `winhttp.lib`), `JsonBotStateStore` (`bot-state.json`, атомарная перезапись temp +
    `MoveFileEx(REPLACE_EXISTING)`), `LocalTime::localTimeOfDay` + `LocalTimeAdapter : ILocalTime`;
  - `main.cpp`: `--telegram-test`; при валидном `telegram.json` `BotService::run(gStop)` в
    отдельном `std::thread` (long polling не блокирует мониторинг), join после остановки монитора;
  - тесты (gtest/gmock, без сети): `BotCommandParserTests`, `MessageSplitterTests`,
    `ReportSchedulerTests`, `BotServiceTests` (offset, whitelist, справка, плановый отчёт,
    ретрай, разбиение длинного отчёта, `run`), `TelegramConfigTests`;
    `tests/FakeLocalTime.h`; итого 82 теста (Debug/Release — 82/82, без предупреждений);
  - live: `--telegram-test` → тестовое сообщение доставлено в чат; запуск монитора с ботом →
    плановый отчёт за 2026-12-20 отправлен, `bot-state.json` записан. Замечание: в этом окружении
    `api.telegram.org` недоступен по TCP без VPN (провайдер режет Telegram) — с включённым VPN работает.
- Этап 6.1 (формат отчёта в Telegram — только почасовой):
  - `DailyReport`: выделена общая `appendHourlySection` и новый `formatHourlyReport(report,
    formatClock)` — «Отчёт за дату» + секция «По часам:» (топ-3 на час, пустые часы не
    выводятся, при отсутствии активности — «(нет активности)»); `formatDailyReport` (консольный
    `--report`) не изменился;
  - `BotService::buildReportText` переключён на `formatHourlyReport` (и `/report`, и плановый отчёт);
  - тесты: `DailyReportTests` (+2: почасовой отчёт с активностью и без), `BotServiceTests`
    обновлены (пустой отчёт = «(нет активности)»; длинный отчёт — 24 часа × 3 длинных имени
    приложений, проверка отсутствия «Компьютер включён»/«Сессии:»); итого 84 теста (84/84 Debug/Release);
  - live: плановый отчёт за 2026-12-20 отправлен в новом формате (с VPN), `bot-state.json` записан.
- Этап 6.2 (релей через Cloudflare Worker — Telegram без VPN):
  - мотивация: провайдер режет `api.telegram.org` по TCP; Cloudflare Worker (бесплатный план)
    пересылает запросы в Telegram, держит токен бота в секретах (`BOT_TOKEN`, `RELAY_SECRET`),
    локально VPN не нужен;
  - `TelegramConfig`: опциональный `relay { url, secret }`; `parseRelayUrl` (https://host[:port][/prefix],
    отклоняет не-https/userinfo/query/плохие порты); конфиг валиден с `token` или `relay`
    (relay имеет приоритет; токен в режиме relay не обязателен);
  - `WinHttpTelegramApi`: конструктор от `TelegramRelay`; в relay-режиме POST на
    `<url>/telegram/<method>` с заголовком `X-Relay-Secret` (токен не участвует), прямой режим
    без изменений; в Debug-баннере монитора `telegram bot: enabled (relay|direct)`;
  - `relay/telegram-relay.worker.js` — код воркера в репозитории (готов к вставке в Dashboard);
  - тесты: `TelegramConfigTests` (+3: relay без токена, relay+token, невалидные relay-конфиги) и
    `RelayUrlTest` (+2: разбор host/port/prefix, отклонение невалидных URL); итого 89 тестов
    (89/89 Debug/Release);
  - live (VPN выключен, `api.telegram.org:443` недоступен): `--telegram-test` → отправлено через
    релей; монитор с ботом → плановый отчёт за 2026-12-20 доставлен в оба чата
    (`allowedChatIds` = [581647926, 178380679]), `bot-state.json` записан;
  - попутно исправлен `telegram.json` пользователя (лишняя `}` в конце делала JSON невалидным).
- Настроен репозиторий: README, `.gitignore` под CMake (+ `build/`), `.clinerules/`.
- Создан memory bank (`memory-bank/`, 6 файлов).
- README наполнен описанием приложения (цель, возможности, стек, структура).

## Что осталось
- [x] `CMakeLists.txt` (CMake >= 3.16, C++20, x64, Windows).
- [x] Структура каталогов: `src/domain/`, `src/application/`, `src/infrastructure/` (`application/` пока с `.gitkeep`, в `infrastructure/` — WinAPI-адаптеры).
- [x] Доменные типы `ProcessInfo`, `ActivityInterval`, `Session`.
- [x] Интерфейсы `IProcessMonitor`, `IInputMonitor`, `ISessionProvider`, `IStorage`.
- [x] Подсистема: Release — без окна (Windows subsystem), Debug — консоль с выводом отладки.
- [x] WinAPI-адаптеры (активный процесс/окно, `GetLastInputInfo`, события сессий).
- [x] JSONL-реализация `IStorage` (`JsonlStorage`, `nlohmann/json`).
- [x] Текстовый отчёт за день в консоли (`--report [дата]`, `DailyReport`, `LocalTime`),
  включая почасовую разбивку (топ-3 приложений на час, пустые часы пропускаются).
- [x] Telegram-бот (`WinHttpTelegramApi` + `BotService`): команды `/report [дата]`, `/help`,
  ежедневный отчёт по расписанию, досылка пропущенного, whitelist чатов, `--telegram-test`.
- [x] Логика в `application/`: цикл мониторинга (`MonitorService`, `ActivityTracker`), синхронизация
  сессий (`SessionSynchronizer`), агрегация статистики (`ActivityStatistics`).
- [x] Composition root в `main()`: `--data-dir`/`--report`/`--help`/`--telegram-test`, фоновый цикл
  `MonitorService::run`, поток бота, Ctrl+C → `stop` + `flush`; `%APPDATA%\child-activity-monitor`.
- [x] Защита от второго экземпляра монитора (`SingleInstanceGuard`, именованный мьютекс на
  каталог данных; `--report` разрешён при работающем мониторе).
- [x] Инфраструктура тестов: GoogleTest/gmock v1.18.0 (FetchContent), CTest; 89 тестов
  (`JsonlStorage`, `application`, `LocalTime`, `SingleInstance`, `TelegramConfig`, бот, релей).
- [x] Тесты для `application/` (моки интерфейсов domain на gmock, `tests/DomainMocks.h`).
- [x] Ретеншн JSONL: хранение 7 дней (`IStorageRetention::pruneBefore`, атомарная перезапись
  `sessions.jsonl`, фильтр старых событий при синхронизации).

## Известные проблемы / заметки
- Windows-only проект: в Linux-окружении сборка и запуск невозможны.
- Решение: БД не используется, хранение — JSONL-файлы (`JsonlStorage`, `nlohmann/json`).
- Решение: режим работы — Release без окна (фон), Debug/разработка — консоль с выводом отладки.
- Ограничение durability: `ActivityTracker` пишет интервал только при закрытии (смена окна,
  простой, `flush`). При жёстком завершении процесса / выключении ПК открытый интервал
  (до последней смены окна) теряется. Release — GUI-подсистема без консоли, поэтому
  `SetConsoleCtrlHandler` не получает события logoff/shutdown. Возможное улучшение —
  периодический checkpoint открытого интервала (например, раз в N минут закрывать и
  открывать новый) либо скрытое окно с обработкой `WM_QUERYENDSESSION`/`WM_ENDSESSION`.
- В `--report` для текущего дня «Компьютер включён» для незакрытого периода считается до `now`;
  события сессий синхронизируются из журнала Windows при старте монитора (первый `tick`)
  и далее раз в `sessionSyncInterval` (300 с).
- Окружение: `cmake`/`cl` не в PATH; используется встроенный в VS 18 Insiders CMake 4.3.1
  (`C:\Program Files\Microsoft Visual Studio\18\Insiders\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`),
  компилятор MSVC 19.52, Windows SDK 10.0.26100.0. Генератор: `Visual Studio 18 2026` (по умолчанию), `-A x64`.
- Решение: БД не используется, хранение — JSONL-файлы (`JsonlStorage`, `nlohmann/json`).
- Решение: режим работы — Release без окна (фон), Debug/разработка — консоль с выводом отладки.

- В этом окружении `api.telegram.org` недоступен по TCP без VPN (провайдер режет Telegram);
  бот работает, когда включён VPN (TUN или системный прокси). Ошибки сети не роняют процесс,
  отправка планового отчёта повторяется на следующем цикле (дата не отмечается до успеха).
- Токен бота и `allowedChatIds` лежат в `%APPDATA%\child-activity-monitor\telegram.json`
  (вне git); токен не логируется.

## Открытые вопросы
- Политика хранения и ретеншн данных.
