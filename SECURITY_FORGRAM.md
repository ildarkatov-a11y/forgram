# Отчёт о безопасности Forgram (аудит исходного кода)

Этот документ создан для того, чтобы любой человек мог за пару минут убедиться, что **Forgram** — это чистый открытый форк официального [telegramdesktop/tdesktop](https://github.com/telegramdesktop/tdesktop) без вредоносного кода, скрытой телеметрии, троянов или «раток».

## Кратко
- **База:** официальный репозиторий `telegramdesktop/tdesktop` (ветка `fork/main`).
- **Сторонние бинарники / закрытые DLL / обфускация:** **отсутствуют**.
- **Дополнительные сетевые запросы / телеметрия / скрытые серверы:** **отсутствуют**.
- **Запуск внешних программ / команд (`QProcess`, `CreateProcess`, `ShellExecute`) / изменение реестра / автозагрузка:** **отсутствуют**.
- **Изменение шифрования MTProto 2.0, авторизации, 2FA или чтения `tdata`:** **отсутствует**.
- **Ключи `api_id` / `api_hash`:** в репозитории не хранятся и передаются локально при сборке.

---

## Полный список изменённых файлов

### 1. Изменения в существующем коде
| Файл | Назначение правок |
|---|---|
| `Telegram/CMakeLists.txt`, `Telegram/cmake/td_ui.cmake` | Подключение модулей `fork_settings.*`, `settings_forgram.*`, `forgram.style` к сборке |
| `Telegram/SourceFiles/data/data_histories.cpp` | Ghost Mode: пропуск отправки `ReadHistory` при включённой опции |
| `Telegram/SourceFiles/api/api_send_progress.cpp` | Ghost Mode: пропуск отправки `SetTyping` при включённой опции |
| `Telegram/SourceFiles/api/api_updates.cpp` | Ghost Mode: принудительный `offline=true` в `MTPaccount_UpdateStatus` при включённой опции |
| `Telegram/SourceFiles/data/data_peer.cpp`, `data_user.cpp`, `data_channel.h` | Проверка официального/локального списка галочек Forgram в `isVerified()` |
| `Telegram/SourceFiles/settings/sections/settings_main.cpp` | Кнопка раздела «Forgram» вверху Настроек |
| `Telegram/SourceFiles/window/window_main_menu.cpp` | Кнопка «Forgram» в главном меню `☰` |
| `Telegram/SourceFiles/window/window_peer_menu.cpp` | Пункты ПКМ: «Forgram: Добавить/убрать галочку» и «Forgram: Скопировать ID» |
| `Telegram/SourceFiles/window/window_session_controller.cpp` | Применение выбранной иконки, авто-темы по умолчанию и показ мастера настройки при первом входе |
| `Telegram/SourceFiles/window/main_window.cpp`, `dialogs/ui/dialogs_layout.cpp` | Визуальная доработка интерфейса и брендинга |
| `Telegram/SourceFiles/intro/intro_start.cpp`, `intro_step.cpp` | Стартовый экран Forgram с фоном «Северное сияние» и логотипом |
| `Telegram/lib_ui/ui/platform/win/ui_window_title_win.cpp` | Отрисовка иконки и заголовка `Forgram` в верхней панели окна Windows |
| `Telegram/build/prepare/prepare.py` | Замена недоступных зеркал `master.qt.io` → `ftp.fau.de` (`jom`) и `downloads.xiph.org` → `sources.buildroot.net` (`opus`) с проверкой оригинальных SHA-256 |
| `.gitignore` | Запрет на коммит `fork_settings.json`, `tdata/`, `*.env`, `*.pem`, `*.key` |

### 2. Новые файлы исходного кода
- `Telegram/SourceFiles/fork/fork_settings.h` и `fork_settings.cpp` — локальный JSON-конфиг `tdata/fork_settings.json`, списки тем/иконок, официальные и локальные ID галочек.
- `Telegram/SourceFiles/settings/sections/settings_forgram.h`, `settings_forgram.cpp`, `forgram.style` — UI раздела «Настройки → Forgram» и стартовый мастер настройки.

### 3. Графические ресурсы и темы (без исполняемого кода)
- `Telegram/Resources/art/icon*.png`, `icon256.ico`, `logo_256*.png`, `forgram_icon.svg` — основная иконка Forgram.
- `Telegram/Resources/art/forgram_icons/` — 6 вариантов иконки (`forest`, `midnight`, `crimson`, `amethyst`, `amber`, `frost`).
- `Telegram/Resources/art/forgram_wallpapers/` — 4 лесных фона (`misty_pines`, `night_aurora`, `golden_dusk`, `moonlit_ridge`).
- `Telegram/Resources/art/forgram_themes/` и `Telegram/Resources/night*.tdesktop-theme` — 4 встроенные цветовые темы `.tdesktop-theme`.

---

## Дополнительное усиление безопасности (Hardening)
В `fork_settings.cpp` добавлены защитные ограничения от подмены и порчи конфигурации:
- **Строгий allowlist** на `icon_style` и `theme_style` — исключён path traversal (`../../...`).
- **Проверка `custom_background_path`** — принимаются только локальные обычные файлы (запрещены симлинки, папки и сетевые UNC-пути `\\server\share`, что защищает от утечки NTLM-хешей на Windows) с расширениями `.png`, `.jpg`, `.jpeg`, `.webp`.
- **Лимиты памяти** — конфиг больше `256 КБ` отклоняется; список `custom_verified_ids` ограничен `5000` записями.
- **Атомарная запись (`QSaveFile`)** — защита `fork_settings.json` от повреждения при сбое питания.

---

## Как проверить самостоятельно
1. Посмотреть весь diff относительно официального `tdesktop`:
   ```bash
   git status
   git diff -- Telegram/SourceFiles Telegram/CMakeLists.txt Telegram/build/prepare/prepare.py
   git -C Telegram/lib_ui diff
   ```
2. Убедиться, что в новых файлах нет сетевых вызовов, запуска процессов и утечек путей/ключей:
   ```bash
   grep -rnE "QProcess|ShellExecute|WinExec|CreateProcess|QNetworkAccessManager|QTcpSocket|QUdpSocket|http://|https://" Telegram/SourceFiles/fork Telegram/SourceFiles/settings/sections/settings_forgram.*
   ```
   *(Команда ничего не найдёт.)*
3. Собрать бинарник самостоятельно из исходников по [README.md](README.md) и сверить SHA-256:
   ```powershell
   Get-FileHash .\Forgram.exe -Algorithm SHA256
   ```

## Примечание про SmartScreen / антивирусы
Неофициальные сборки без платного EV-сертификата подписи кода могут вызывать предупреждение Windows SmartScreen или единичные ложные срабатывания (False Positive) на VirusTotal. Это нормально для любого нового неподписанного `.exe` — проверяйте исходный код выше или собирайте клиент из исходников самостоятельно.
