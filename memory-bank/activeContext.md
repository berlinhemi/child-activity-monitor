# Active Context

## Текущий фокус
- Инициализация memory bank для пустого репозитория (код ещё отсутствует).

## Недавние изменения
- Создан каталог `memory-bank/` с 6 базовыми файлами.
- В репозитории на момент инициализации: `README.md` (`#TODO`), `.gitignore`,
  `.clinerules/architecture.md`, `.clinerules/memory-bank.md`.
- Последние коммиты: `docs: add empty TODO list`, `Initial commit`.

## Следующие шаги
1. Спроектировать структуру каталогов (`src/domain`, `src/application`,
   `src/infrastructure`, `src/providers`) и `CMakeLists.txt` (CMake >= 3.16, C++20).
2. Определить доменные типы `ProcessInfo`, `Session` и интерфейсы
   `IProcessMonitor`, `IInputMonitor`, `ISessionProvider`, `IStorage`.
3. Реализовать инфраструктурные адаптеры: WinAPI (`GetLastInputInfo`, активное
   окно/процесс), SQLite-хранилище, Telegram-бот (tgbot-cpp).
4. Настроить сборку под Windows x64 и базовые тесты.

## Активные решения / ограничения
- Строго следовать `.clinerules/architecture.md`: `domain/` не зависит от
  WinAPI и Telegram; сигнатуры ключевых интерфейсов не менять без согласования.
- Целевая платформа — только Windows x64.

## Заметки
- Сборка и запуск в текущем окружении (Linux) невозможны — проект Windows-only.
