# System Patterns

## Архитектура (слои)
- `domain/` — чистые данные и интерфейсы. Запрещены WinAPI и Telegram.
- `application/` — оркестрация и бизнес-логика; зависит только от интерфейсов domain.
- `infrastructure/` — реализации: WinAPI-обёртки, SQLite, Telegram-бот; реализуют
  интерфейсы domain.
- `providers/` — мосты/адаптеры между domain и infrastructure.

Направление зависимостей:
`application -> domain`, `infrastructure -> domain`, `providers` связывают
интерфейсы domain с реализациями infrastructure. Зависимостей domain от
верхних слоёв быть не должно.

## Ключевые интерфейсы (сигнатуры менять нельзя без согласования)
- `IProcessMonitor` — активный `ProcessInfo` (pid, exeName, windowTitle).
- `IInputMonitor` — секунды с последнего ввода (`GetLastInputInfo`).
- `ISessionProvider` — список `Session` (boot/shutdown/sleep/resume).
- `IStorage` — абстракция персистентности.

## Соглашения об именовании
- Файлы: `PascalCase.h` / `PascalCase.cpp`.
- Классы: `PascalCase`.
- Интерфейсы: префикс `I` (`IProcessMonitor`).
- Пространства имён: `childmonitor::domain`, `childmonitor::application`,
  `childmonitor::infrastructure` и т.п.

## Технические решения
- C++20 (требуется tgbot-cpp), CMake >= 3.16, Windows x64 (WinAPI).
- Персистентность — SQLite через `IStorage`.
- Доставка отчётов — Telegram-бот на tgbot-cpp в слое infrastructure.
- Мониторинг ввода — WinAPI `GetLastInputInfo` в инфраструктурном адаптере.

## Принципы
- Инверсия зависимостей: application знает только интерфейсы, не реализации.
- Инфраструктурные детали (WinAPI/SQLite/Telegram) изолированы от бизнес-логики.
