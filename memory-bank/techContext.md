# Tech Context

## Стек
- Язык: C++20.
- Система сборки: CMake >= 3.16.
- Платформа: Windows только, x64 (WinAPI).
- Персистентность: JSONL-файлы (JSON Lines), библиотека `nlohmann/json` v3.12.0
  (header-only, через CMake FetchContent с пином на тег).
- Telegram-бот: **WinHTTP + `nlohmann/json`** (без внешних зависимостей — `winhttp.lib` из Windows SDK,
  TLS через Schannel). `tgbot-cpp` v1.14 **отклонён**: требует Boost headers, libcurl, TLS-бэкенд и
  Conan 2 ради двух вызовов Bot API (`getUpdates`, `sendMessage`) — см. историческую справку ниже.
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
    (header-only; подключён через `FetchContent` в `CMakeLists.txt`, линкуется в
    `infrastructure` как `nlohmann_json::nlohmann_json`).
  - `tgbot-cpp` — тег `v1.14` **не используется** (отклонён в пользу WinHTTP, см. выше);
    историческая справка о его системных зависимостях сохранена ниже.
  - `googletest` — тег **`v1.18.0`**, репозиторий `https://github.com/google/googletest`
    (только при `BUILD_TESTING`, FetchContent с `GIT_SHALLOW TRUE`,
    `gtest_force_shared_crt ON` для MSVC; подключён, используется в `tests/`).
- Правило: в `CMakeLists.txt` для `FetchContent_Declare` всегда указывается `GIT_TAG <тег>`
  (никаких плавающих ссылок); при обновлении версии тег меняется синхронно в `CMakeLists.txt`
  и в этом файле.

## Системные зависимости tgbot-cpp (историческая справка; tgbot-cpp не используется)
- `tgbot-cpp` **нельзя собрать «чистым» FetchContent**: его `CMakeLists.txt` делает
  `find_package(Boost 1.65.1 REQUIRED)`, `find_package(CURL 7.58.0 REQUIRED)`,
  `find_package(nlohmann_json 3.7.3 REQUIRED)`, `find_package(Threads REQUIRED)`
  и линкуется с `Boost::headers`, `CURL::libcurl`, `nlohmann_json::nlohmann_json`,
  `Threads::Threads` (+ `Ws2_32` на Windows). Значит, нужны предустановленные системные
  библиотеки, а не только исходники tgbot-cpp.
- Проверено по `CMakeLists.txt` и `conanfile.py` тега **v1.14**:
  - **Boost** — header-only (`Boost::headers`; заголовки Asio и др.), по conan
    `boost/[>=1.83.0 <1.90.0]`;
  - **libcurl** — обязателен (`CURL::libcurl`, по conan `libcurl/[>=7.78 <9]`);
  - **nlohmann/json** — обязателен (в v1.14 закреплён 3.12.0, совпадает с нашим пином;
    цель `nlohmann_json::nlohmann_json` можно взять из нашего FetchContent);
  - **Threads**; на Windows дополнительно `Ws2_32`;
  - **OpenSSL**: отдельным `find_package(OpenSSL)` в v1.14 уже не запрашивается, но HTTPS
    к Telegram API идёт через libcurl, которому нужен TLS-бэкенд (OpenSSL или Schannel), —
    то есть OpenSSL остаётся транзитивной системной зависимостью (в более старых версиях
    tgbot-cpp подключался напрямую).
  - Для сборки штатно требуется **Conan 2** (см. README: `conan install` +
    CMakeToolchain/CMakeDeps) и Make/Git Bash на Windows.
- Способ подключения на этапе 5 (выбрать один, не FetchContent-в-одиночку):
  1. Conan 2 (штатный путь tgbot-cpp: Boost, libcurl, nlohmann_json ставятся Conan'ом);
  2. предустановленные Boost (headers), libcurl, OpenSSL (например, через vcpkg или
     вручную) + `find_package(TgBot CONFIG REQUIRED)` по установленному tgbot-cpp
     либо `add_subdirectory` по закреплённому тегу v1.14.
- Вывод: на этапе бота сначала ставятся/подключаются системные Boost, libcurl и TLS-бэкенд
  (OpenSSL), и только потом собирается/линкуется tgbot-cpp.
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
  - тесты: `ctest --test-dir build -C Debug --output-on-failure` (и `-C Release`);
    путь к `ctest.exe` — рядом с `cmake.exe` в VS 18 Insiders.

## Текущее состояние репозитория
- Файлы: `README.md`, `.gitignore`, `CMakeLists.txt`, `relay/telegram-relay.worker.js`, `tests/` (`CMakeLists.txt`,
  `JsonlStorageTests.cpp`, `LocalTimeTests.cpp`, `SingleInstanceTests.cpp`, `TelegramConfigTests.cpp`,
  `JsonBotStateStoreTests.cpp`, `DomainMocks.h`, `FakeLocalTime.h`, `TestSupport.h`, `ActivityTrackerTests.cpp`,
  `SessionSynchronizerTests.cpp`, `ActivityStatisticsTests.cpp`, `MonitorServiceTests.cpp`,
  `DailyReportTests.cpp`, `BotCommandParserTests.cpp`, `MessageSplitterTests.cpp`,
  `ReportSchedulerTests.cpp`, `BotServiceTests.cpp`), `src/main.cpp` (composition root + CLI),
  `.clinerules/*`, `memory-bank/*`, `src/domain/*` (структуры + интерфейсы, включая
  `IStorageRetention`, `ScheduledReportMark`), `src/application/*` (`ActivityTracker`,
  `SessionSynchronizer`, `ActivityStatistics`, `MonitorService`, `MonitorConfig`, `DailyReport`,
  `BotCommandParser`, `MessageSplitter`, `ReportScheduler`, `BotService`),
  `src/infrastructure/*` (WinAPI-адаптеры, `JsonlStorage` (+`IStorageRetention`),
  `LocalTime` + `LocalTimeAdapter`, `SingleInstanceGuard`, `TelegramConfig`, `JsonBotStateStore`,
  `WinHttpTelegramApi`). Весь исходный код — под `src/`.
- MSVC: `/utf-8` (русские строки отчёта/CLI); Release — без консоли, `--report`/`--help`/
  `--telegram-test` работают через `AttachConsole` + перенаправление или `CONOUT$`.
- Сборка линкует `winhttp` в `infrastructure`; все тесты — 108 (Debug/Release).

## Telegram-бот (этап 6)
- Конфиг: `%APPDATA%\child-activity-monitor\telegram.json` (`token`, `allowedChatIds` — число
  или массив, `schedule { times: ["HH:MM", ...], topAppsPerHour }` — локальные времена отправки
  (сортировка/дедуп) и число приложений на час 1..10; legacy `dailyReportTime` «HH:MM» локально
  поддерживается, дефолт 21:00; опционально `relay {url, secret}`); состояние — `bot-state.json`
  (`{"lastScheduledReport":{"reportDate":"YYYY-MM-DD","slotTime":"HH:MM"}}`, атомарная
  перезапись; старый формат `{"lastScheduledReportDate":"YYYY-MM-DD"}` читается как «отправлено
  в конце дня»).
- `WinHttpTelegramApi` — POST form-urlencoded: прямой режим
  `https://api.telegram.org/bot<token>/<method>`; relay-режим `<relay.url>/telegram/<method>`
  + заголовок `X-Relay-Secret` (Cloudflare Worker `relay/telegram-relay.worker.js` подставляет
  `BOT_TOKEN` из секретов и пересылает в Telegram). `WinHttpOpen` с
  `WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY`, `WINHTTP_FLAG_SECURE`, таймауты сессии; receive
  timeout getUpdates = timeout + 15 с; токен и секрет не логируются.
- В окружении разработчика `api.telegram.org` недоступен по TCP без VPN — live-проверка
  прямого режима выполнялась с VPN; relay-режим проверен при выключенном VPN (работает).
- URL релея разбирает `parseRelayUrl` (https://host[:port][/prefix]); конфиг валиден с
  `token` или `relay`, при наличии `relay` он приоритетен.
- Ретеншн (этап 7): данные хранятся 7 календарных UTC-дней (сегодня + 6 предыдущих).
  `JsonlStorage : IStorageRetention` (`pruneBefore(cutoffUtc)`) удаляет `activity-YYYY-MM-DD.jsonl`
  с UTC-датой < даты cutoff и атомарно переписывает `sessions.jsonl` (temp + `MoveFileEx`) с
  событиями `timestamp >= cutoffUtc`; `MonitorService` (параметр `IStorageRetention*`, дефолт
  7 дней) запускает prune на первом `tick` и раз в UTC-день; `SessionSynchronizer::synchronize(cutoff)`
  пропускает старые события журнала Windows, чтобы очищенные сессии не импортировались заново.

## Инфраструктурные адаптеры (этап 2)
- Цель CMake `infrastructure` (STATIC, `/W4 /permissive-`, `WIN32_LEAN_AND_MEAN`, `NOMINMAX`),
  линкуется с `domain` и `advapi32`; исполняемый файл линкуется с `infrastructure`.
  Заголовки адаптеров не включают `<windows.h>` — WinAPI только в `.cpp`.
- `WinProcessMonitor : IProcessMonitor` — `GetForegroundWindow` →
  `GetWindowThreadProcessId` → `OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION)` +
  `QueryFullProcessImageNameW` (имя .exe из пути) + `GetWindowTextW` (заголовок окна);
  строки конвертируются wide → UTF-8; при недоступности процесса (`OpenProcess` не удался)
  возвращается `ProcessInfo` с пустым `exeName`.
- `WinInputMonitor : IInputMonitor` — `GetLastInputInfo` + `GetTickCount`;
  беззнаковая разность тиков (`DWORD`) корректна при переполнении счётчика (~49 дней);
  при ошибке API — 0 секунд.
- `WinSessionProvider : ISessionProvider` — читает системный журнал событий Windows
  (`OpenEventLogW`/`ReadEventLogW`, sequential + forwards). Маппинг:
  - `Microsoft-Windows-Kernel-General` 12 → Boot, 13 → Shutdown;
  - `Microsoft-Windows-Kernel-Power` 42 → Sleep, 107 → Resume;
  - `Power-Troubleshooter` 1 → Resume.
  Результат сортируется по времени и дедуплицируется; при ошибке открытия/чтения журнала
  возвращается пустой список.
- `src/main.cpp`: в Debug выводит smoke-строки (активный процесс, простой, число событий
  сессий и последнее событие); в Release — ничего не делает (до этапа 6 — composition root).
