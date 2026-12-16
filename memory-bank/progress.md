# Progress

## Что работает
- Пока ничего из функциональности не реализовано — проект на стадии инициализации.
- Настроен репозиторий: README, `.gitignore` под CMake, `.clinerules/`.
- Создан memory bank (`memory-bank/`, 6 файлов).
- README наполнен описанием приложения (цель, возможности, стек, структура).

## Что осталось
- [ ] `CMakeLists.txt` (CMake >= 3.16, C++20, x64, Windows).
- [ ] Структура каталогов: `domain/`, `application/`, `infrastructure/`.
- [ ] Доменные типы `ProcessInfo`, `ActivityInterval`, `Session`.
- [ ] Интерфейсы `IProcessMonitor`, `IInputMonitor`, `ISessionProvider`, `IStorage`.
- [ ] WinAPI-адаптеры (активный процесс/окно, `GetLastInputInfo`, события сессий).
- [ ] JSONL-реализация `IStorage` (`JsonlStorage`, `nlohmann/json`).
- [ ] Telegram-бот (tgbot-cpp) для отчётов.
- [ ] Оркестрация в `application/` (сбор, персистентность, отчётность).
- [ ] Точка входа и подсистема: Release — без окна, Debug — консоль с выводом отладки.
- [ ] Тесты.

## Известные проблемы / заметки
- Windows-only проект: в Linux-окружении сборка и запуск невозможны.
- Отсутствуют исходники и система сборки.
- Решение: БД не используется, хранение — JSONL-файлы (`JsonlStorage`, `nlohmann/json`).
- Решение: режим работы — Release без окна (фон), Debug/разработка — консоль с выводом отладки.

## Открытые вопросы
- Формат и расписание отчётов Telegram.
- Политика хранения и ретеншн данных.
