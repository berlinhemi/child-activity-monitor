# Progress

## Что работает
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
- [ ] Telegram-бот (tgbot-cpp) для отчётов.
- [x] Логика в `application/`: цикл мониторинга (`MonitorService`, `ActivityTracker`), синхронизация
  сессий (`SessionSynchronizer`), агрегация статистики (`ActivityStatistics`).
- [ ] Разбор команд и форматирование отчётов (вместе с Telegram-ботом; формат — открытый вопрос).
- [ ] Composition root в `main()`: связывание реализаций и фоновый цикл `MonitorService::run`.
- [x] Инфраструктура тестов: GoogleTest v1.18.0 (FetchContent), CTest; покрыты `JsonlStorage` и `application`.
- [x] Тесты для `application/` (моки интерфейсов domain на gmock, `tests/DomainMocks.h`).

## Известные проблемы / заметки
- Windows-only проект: в Linux-окружении сборка и запуск невозможны.
- Окружение: `cmake`/`cl` не в PATH; используется встроенный в VS 18 Insiders CMake 4.3.1
  (`C:\Program Files\Microsoft Visual Studio\18\Insiders\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe`),
  компилятор MSVC 19.52, Windows SDK 10.0.26100.0. Генератор: `Visual Studio 18 2026` (по умолчанию), `-A x64`.
- Решение: БД не используется, хранение — JSONL-файлы (`JsonlStorage`, `nlohmann/json`).
- Решение: режим работы — Release без окна (фон), Debug/разработка — консоль с выводом отладки.

## Открытые вопросы
- Формат и расписание отчётов Telegram.
- Политика хранения и ретеншн данных.
