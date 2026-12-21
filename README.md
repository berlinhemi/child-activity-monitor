# child-activity-monitor

Windows-приложение (x64), которое в фоне отслеживает активность ребёнка за компьютером
и присылает родителю сводки в Telegram.

## Зачем это нужно

Родителям нужен прозрачный контроль компьютерного времени ребёнка: какие программы
и окна были активны, сколько времени ребёнок реально сидел за компьютером (а не просто
«компьютер включён»), когда компьютер включался, выключался, уходил в сон и просыпался.

## Что умеет

- **Мониторинг активности** — периодически фиксирует активный процесс (PID, имя .exe,
  заголовок окна).
- **Реальное время работы** — определяет простой по вводу мыши/клавиатуры
  (`GetLastInputInfo`).
- **Учёт сессий** — фиксирует события загрузки, выключения, сна и пробуждения.
- **Локальное хранение** — история активности и сессий в JSONL-файлах (JSON Lines), без базы данных.
- **Отчёты в Telegram** — бот (WinHTTP, Bot API) отправляет сводки родителю по запросу
  (`/report`) и по настраиваемому расписанию (несколько раз в день).

## Статус проекта

В разработке. Реализованы этап 1 (каркас сборки и слой `domain`), этап 2 — WinAPI-адаптеры
в `src/infrastructure/` (`WinProcessMonitor`, `WinInputMonitor`, `WinSessionProvider`), этап 3 —
JSONL-хранилище `JsonlStorage : IStorage` (`nlohmann/json` v3.12.0, ISO-8601 UTC, append),
этап 4 — логика в `src/application/` (цикл мониторинга `MonitorService`/`ActivityTracker`,
синхронизация сессий `SessionSynchronizer`, агрегация `ActivityStatistics`) и этап 5 —
composition root в `main.cpp` (фоновый мониторинг + Ctrl+C) и консольный текстовый отчёт
за день (`--report`), защита от второго экземпляра монитора (`SingleInstanceGuard`) и
Telegram-бот (`WinHttpTelegramApi` + `BotService`: команды, отчёты по настраиваемому
расписанию `schedule.times`), хранение данных за 7 дней (ретеншн JSONL).

## Сборка

Требования: Windows x64, Visual Studio (MSVC), CMake >= 3.16.

```powershell
cmake -S . -B build -A x64
cmake --build build --config Debug
cmake --build build --config Release
```

Сборка `Debug` — консольное приложение, `Release` — без окна (подсистема Windows).

## Использование

```powershell
# фоновый мониторинг активности (остановка: Ctrl+C, открытый интервал сохраняется)
child-activity-monitor.exe

# текстовый отчёт за сегодняшний локальный день
child-activity-monitor.exe --report

# отчёт за конкретный локальный день
child-activity-monitor.exe --report 2026-12-19

# свой каталог данных (по умолчанию %APPDATA%\child-activity-monitor)
child-activity-monitor.exe --data-dir D:\cam-data --report 2026-12-19
```

Одновременно может работать только один монитор на каталог данных: повторный запуск без
`--report` завершается сразу с кодом 1 (в Debug — с сообщением «уже запущен»). Защита —
именованный мьютекс `Local\child-activity-monitor-<хэш пути data-dir>`; при аварийном
завершении процесса ОС освобождает мьютекс сама. `--report` и `--help` разрешены при
работающем мониторе.

### Telegram-бот

1. Создайте бота в @BotFather (`/newbot`) и получите токен; напишите боту `/start`.
2. Узнайте `chat_id` родителя (например, через `getUpdates` или @userinfobot).
3. Положите в каталог данных `%APPDATA%\child-activity-monitor\telegram.json`:
   ```json
   {
     "token": "123456:ABC-DEF...",
     "allowedChatIds": [178380679],
     "schedule": { "times": ["09:00", "18:00", "21:00"], "topAppsPerHour": 3 }
   }
   ```
   `allowedChatIds` — массив или одно число; сообщения от других чатов игнорируются.
   `schedule.times` — локальные времена отправки отчёта (несколько раз в день; сортируются,
   дубли отбрасываются). `schedule.topAppsPerHour` — сколько приложений показывать в каждом
   часе (1..10, по умолчанию 3). Прежний вариант `dailyReportTime: "21:00"` продолжает
   поддерживаться (эквивалентен `times` из одного времени); по умолчанию — `21:00`.
4. Проверьте токен: `child-activity-monitor.exe --telegram-test` (отправит тестовое сообщение).
5. Запустите монитор: `child-activity-monitor.exe` — бот работает в отдельном потоке
   (long polling, не блокирует мониторинг).

Команды бота: `/report` — отчёт за сегодня; `/report ГГГГ-ММ-ДД` — за указанный день;
`/help` — справка. Отчёты в Telegram содержат только статистику по часам
(`ЧЧ-ЧЧ  app — время; …`, до `topAppsPerHour` приложений на час; пустые часы не выводятся;
если активности нет — `(нет активности)`). Плановый отчёт отправляется в каждый момент из
`schedule.times`; если ПК был выключен — пропущенный слот досылается при следующем запуске
(например, пропущенный вечерний отчёт утром до первого слота дня; `bot-state.json` хранит
дату и слот последней отправки). Сетевые ошибки не роняют процесс: отправка повторяется на
следующем цикле. Без `telegram.json` бот выключен.

#### Хранение данных

Данные хранятся **7 дней** (сегодня + 6 предыдущих календарных UTC-дней): старые
`activity-YYYY-MM-DD.jsonl` удаляются, `sessions.jsonl` периодически переписывается
атомарно (temp + `MoveFileEx`) без устаревших событий; старые события из журнала Windows
повторно не импортируются. Отчёт `/report` за дату старше 7 дней вернёт `(нет активности)`.

#### Режим релея (без VPN)

Если `api.telegram.org` недоступен у провайдера, можно ходить через бесплатный
Cloudflare Worker — локальный VPN не нужен, токен бота хранится в секретах воркера,
а не в `telegram.json`:

1. Создайте воркер (Cloudflare Dashboard → Workers & Pages → Create Worker), вставьте код
   из [`relay/telegram-relay.worker.js`](relay/telegram-relay.worker.js).
2. В настройках воркера (Settings → Variables and Secrets) добавьте секреты
   `BOT_TOKEN` (токен от @BotFather) и `RELAY_SECRET` (длинная случайная строка).
3. В `telegram.json` вместо `token` укажите блок `relay`:
   ```json
   {
     "relay": { "url": "https://<имя>.<сабдомен>.workers.dev", "secret": "<RELAY_SECRET>" },
     "allowedChatIds": [178380679],
     "schedule": { "times": ["09:00", "18:00", "21:00"] }
   }
   ```
   Воркер принимает `POST <url>/telegram/<method>` с заголовком `X-Relay-Secret` и
   пересылает запрос в `api.telegram.org/bot<BOT_TOKEN>/<method>`. При наличии `relay`
   он имеет приоритет над `token`; без блока `relay` работает прямой режим.
4. Проверьте: `child-activity-monitor.exe --telegram-test` (должно пройти без VPN).
   В Debug-выводе монитора строка `telegram bot: enabled (relay)`.

Бесплатный план Workers — 100 000 запросов/день (long polling 5 с ≈ 14 000/день).

Пример отчёта:

```
Отчёт за 2026-12-19
Компьютер включён: 5 ч
Активное время: 1 ч 15 мин
  game.exe — 45 мин
  notepad.exe — 30 мин
По часам:
  10-11  notepad.exe — 30 мин; game.exe — 10 мин
  11-12  game.exe — 35 мин; notepad.exe — 5 мин
Сессии:
  08:00  Загрузка
  13:00  Сон
```

«Компьютер включён» считается по событиям сессий (Boot/Resume → Shutdown/Sleep, открытый
период — до текущего момента), время — локальное. Активное время — сумма интервалов
активности (без простоя ввода) по `exeName`. «По часам» — только часы с активностью
(подпись `ЧЧ-ЧЧ` — локальный час от начала до конца, например `22-23` или `23-00`; топ-3
приложения по активному времени на этот час; пустые часы не выводятся). В Telegram
(по `/report` и по расписанию) отправляется только почасовая часть — заголовок «Отчёт за
дату» и строки `ЧЧ-ЧЧ` (если активности нет — «(нет активности)»); итоги, дневной список
приложений и сессии остаются только в консольном `--report`.

Зависимости (`nlohmann/json` v3.12.0, `googletest` v1.18.0) скачиваются CMake FetchContent
при конфигурации (пин на теги релизов). Тесты (GoogleTest, CTest):

```powershell
ctest --test-dir build -C Debug --output-on-failure
```

Отключить сборку тестов можно ключом `-DBUILD_TESTING=OFF`.

## Режим работы

- **Release** — приложение работает без окна: фоновый процесс без консоли и пользовательского интерфейса.
- **Development/Debug** — консольное приложение с выводом отладочной информации в консоль.

## Технологии

- C++20, CMake >= 3.16
- Windows x64 (WinAPI)
- Хранение — JSONL-файлы (`nlohmann/json` v3.12.0 через CMake FetchContent, пин на тег)
- Telegram-бот — Telegram Bot API напрямую через WinHTTP (TLS Schannel, `winhttp.lib` из Windows SDK)
  + `nlohmann/json`; без tgbot-cpp/Boost/libcurl/OpenSSL (tgbot-cpp отклонён: тяжёлые системные
  зависимости ради двух вызовов — `getUpdates` и `sendMessage`). Опционально — релей через
  Cloudflare Worker (`relay/telegram-relay.worker.js`), чтобы работать без VPN

## Структура

- `src/main.cpp` — точка входа (composition root)
- `src/domain/` — структуры (`ProcessInfo`, `ActivityInterval`, `Session`) и интерфейсы
  (`IProcessMonitor`, `IInputMonitor`, `ISessionProvider`, `IStorage`)
- `src/application/` — вся логика: цикл мониторинга, агрегация статистики, отчёты, разбор команд бота
- `src/infrastructure/` — WinAPI-адаптеры, JSONL-хранилище, `SingleInstanceGuard`,
  Telegram-бот; изолированы, чтобы при отладке подменяться на моки

Логика (цикл мониторинга, агрегация, разбор команд) живёт только в `application/`;
`domain/` — контракт между слоями, чтобы application и infrastructure не сцеплялись
напрямую и логику можно было тестировать без реального WinAPI/Telegram.

## Открытые вопросы

- Расширение отчёта (периоды включения, диапазон дат и т.п.).