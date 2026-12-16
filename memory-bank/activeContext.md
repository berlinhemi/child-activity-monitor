# Active Context

## Текущий фокус
- Актуализация документации под отказ от БД в пользу JSON-хранилища; наполнение README.

## Недавние изменения
- Решение: БД (SQLite) не используется — данные хранятся в JSON-файлах
  (`nlohmann/json`, `JsonStorage : IStorage`). Обновлены `.clinerules/architecture.md`
  и файлы memory bank.
- `README.md` наполнен: цель, возможности, стек, структура, открытые вопросы.
- Создан каталог `memory-bank/` с 6 базовыми файлами.
- Последние коммиты: `docs: initialize memory bank and add clinerules`,
  `docs: add empty TODO list`, `Initial commit`.

## Следующие шаги
1. Спроектировать структуру каталогов (`src/domain`, `src/application`,
   `src/infrastructure`, `src/providers`) и `CMakeLists.txt` (CMake >= 3.16, C++20).
2. Определить доменные типы `ProcessInfo`, `Session` и интерфейсы
   `IProcessMonitor`, `IInputMonitor`, `ISessionProvider`, `IStorage`.
3. Реализовать инфраструктурные адаптеры: WinAPI (`GetLastInputInfo`, активное
   окно/процесс), JSON-хранилище (`JsonStorage`, `nlohmann/json`), Telegram-бот (tgbot-cpp).
4. Настроить сборку под Windows x64 и базовые тесты.

## Активные решения / ограничения
- Строго следовать `.clinerules/architecture.md`: `domain/` не зависит от
  WinAPI и Telegram; сигнатуры ключевых интерфейсов не менять без согласования.
- Целевая платформа — только Windows x64.

## Заметки
- Текущее окружение — Windows (x64), сборка возможна после создания `CMakeLists.txt`.
