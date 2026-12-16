# Active Context

## Текущий фокус
- Актуализация документации: три слоя, JSONL-хранилище.

## Недавние изменения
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
1. Спроектировать структуру каталогов (`src/domain`, `src/application`,
   `src/infrastructure`) и `CMakeLists.txt` (CMake >= 3.16, C++20).
2. Определить доменные типы `ProcessInfo`, `ActivityInterval`, `Session` и интерфейсы
   `IProcessMonitor`, `IInputMonitor`, `ISessionProvider`, `IStorage`.
3. Реализовать инфраструктурные адаптеры: WinAPI (`GetLastInputInfo`, активное
   окно/процесс), JSONL-хранилище (`JsonlStorage`, `nlohmann/json`), Telegram-бот (tgbot-cpp).
4. Настроить сборку под Windows x64 и базовые тесты.

## Активные решения / ограничения
- Строго следовать `.clinerules/architecture.md`: `domain/` не зависит от
  WinAPI и Telegram; сигнатуры ключевых интерфейсов не менять без согласования.
- Целевая платформа — только Windows x64.
- Режим работы: Release — без окна (фон); Debug/разработка — консоль с выводом отладки.

## Заметки
- Текущее окружение — Windows (x64), сборка возможна после создания `CMakeLists.txt`.
