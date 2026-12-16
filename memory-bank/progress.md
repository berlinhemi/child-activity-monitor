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
- [ ] JSONL-реализация `IStorage` (`JsonlStorage`, `nlohmann/json`).
- [ ] Telegram-бот (tgbot-cpp) для отчётов.
- [ ] Оркестрация в `application/` (сбор, персистентность, отчётность).
- [ ] Composition root в `main()`: связывание реализаций.
- [ ] Тесты.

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
