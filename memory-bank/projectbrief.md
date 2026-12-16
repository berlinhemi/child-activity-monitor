# Project Brief: child-activity-monitor

## Цель
Windows-приложение (x64) для мониторинга активности ребёнка за компьютером:
отслеживание активных процессов/окон, времени простоя ввода, сессий
(загрузка/выключение/сон/пробуждение), хранение истории и отправка отчётов
через Telegram-бота.

## Ключевые требования (из .clinerules/architecture.md)
- Слоистая архитектура с чёткими границами:
  - `domain/` — чистые структуры данных и интерфейсы, без WinAPI и Telegram;
  - `application/` — оркестрация и бизнес-логика, зависит только от интерфейсов domain;
  - `infrastructure/` — реализации: WinAPI-обёртки, JSON-хранилище, Telegram-бот;
  - `providers/` — мосты между domain и infrastructure.
- Ключевые интерфейсы (сигнатуры не менять без согласования):
  - `IProcessMonitor` — возвращает активный `ProcessInfo` (pid, exeName, windowTitle);
  - `IInputMonitor` — секунды с последнего ввода (`GetLastInputInfo`);
  - `ISessionProvider` — список `Session` (boot/shutdown/sleep/resume);
  - `IStorage` — абстракция персистентности.
- Соглашения об именовании: файлы и классы PascalCase, интерфейсы с префиксом `I`,
  пространства имён `childmonitor::domain`, `childmonitor::application` и т.д.
- Стек: C++20, CMake >= 3.16, только Windows (WinAPI), x64.
- Персистентность: БД не используется — данные хранятся в JSON-файлах
  (`nlohmann/json` через CMake FetchContent), доступ через `IStorage`.

## Вне рамок (предположительно, уточнить)
- Кроссплатформенность (macOS/Linux) — не требуется.
- GUI-приложение — не заявлено; вероятно консольный/фоновый сервис (уточнить).

## Основание
- `.clinerules/architecture.md` — единственный источник архитектурных требований.
- `README.md` — краткое описание приложения (цель, возможности, стек, структура).
