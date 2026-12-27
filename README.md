<div align="center">
  <img src="Telegram/Resources/art/forgram_icons/forest_256.png" alt="Forgram Logo" width="128" height="128" />
  <h1>Forgram Desktop</h1>
  <p><b>Атмосферный, приватный и открытый форк Telegram Desktop</b></p>

  <p>
    <img src="https://img.shields.io/badge/Platform-Windows%20x64%20%7C%20Linux%20x64%20%7C%20Android%20arm64-10b981?style=flat-square" alt="Platforms" />
    <img src="https://img.shields.io/badge/Base-tdesktop%207.5.4-0ea5e9?style=flat-square" alt="tdesktop 7.5.4" />
    <img src="https://img.shields.io/badge/License-GPLv3-34d399?style=flat-square" alt="GPLv3" />
    <img src="https://img.shields.io/badge/Telemetry-None-22c55e?style=flat-square" alt="No Telemetry" />
  </p>

  <p>
    <a href="#возможности">Возможности</a> •
    <a href="#галерея">Галерея</a> •
    <a href="https://github.com/ildarkatov-a11y/forgram-android">Android исходники (GPLv2+)</a> •
    <a href="SECURITY_FORGRAM.md">Безопасность и аудит</a> •
    <a href="#сборка-из-исходников">Сборка из исходников</a>
  </p>
</div>

---

## Возможности

- **Ghost Mode (Приватность)**
  - Не отправлять статус **«прочитано»** (блокирует `ReadHistory` на сервер, локально счётчик сбрасывается).
  - Скрыть статус **«печатает / записывает голосовое»** (блокирует `SetTyping`).
  - Скрыть статус **«в сети» (всегда оффлайн)** (перехватывает `account.updateStatus`).
- **Атмосферное лесное оформление**
  - **4 встроенные лесные темы** (применяются в один клик прямо из интерфейса): **Северное сияние (Aurora)** *(по умолчанию)*, **Хвойный туман**, **Закатный лес**, **Лунный хребет**.
  - Поддержка выбора **любого своего фона** (`PNG`, `JPG`, `WEBP`).
  - Фирменный стартовый экран, заголовок окна `Forgram` и встроенный **мастер настройки при первом входе**.
- **6 вариантов иконки в стиле exteraGram**
  - `Forest`, `Midnight`, `Crimson`, `Amethyst`, `Amber`, `Frost` — переключение на лету в настройках **Forgram**.
- **Галочки и утилиты**
  - Локальные галочки верификации для любого канала, чата или пользователя (ПКМ → *Forgram: Добавить / убрать галочку*) + встроенный список официальных галочек Forgram.
  - Быстрое **копирование ID** любого чата/канала/пользователя из контекстного меню.
- **Forgram Whisper STT (v0.2)**
  - Бесплатная **локальная расшифровка голосовых и кружочков** без Telegram Premium.
  - Декодирование через встроенный FFmpeg (`libavformat`/`libavcodec`/`libswresample`) + локальный `whisper.cpp` (`ggml-base.bin`, скачивается по желанию одной кнопкой в **Forgram Studio → Плагины**).
- **Плагины Forgram (v0.2)**
  - Вкладка **«Плагины»** в **Forgram Studio**: вкл/выкл, установка из файла (`.fgplugin.json`, `.plugin`, `.py`), быстрый доступ к папке плагинов.
  - В комплекте уже идёт плагин **Forgram Macros** (`.shrug`, `.lenny`, `.forgram`) и базовый парсер метаданных для совместимости с дескрипторами `.plugin`.
- **Прозрачное локальное хранение**
  - Все настройки форка хранятся отдельно в `tdata/fork_settings.json`, плагины — в `tdata/forgram_plugins/`, модели Whisper — в `tdata/forgram_whisper/`, без модификации родной зашифрованной базы `tdata`, без телеметрии и без сторонних серверов.

---

## Галерея

### Целевой концепт интерфейса (Native Aurora Glass)
![Forgram UI Preview](docs/forgram/preview_v5.png)

### Набор из 8 переработанных тем v2 (с уникальными обоями 1920×1080)
![Forgram Themes v2 Showcase](docs/forgram/themes_v2_showcase.png)

### Новые темы v3 (светлая Morning Mist + Tokyo Night, Catppuccin Mocha, Dracula)
![Forgram Themes v3 Showcase](docs/forgram/themes_v3_showcase.png)

### Набор из 6 иконок
![Forgram Icons Pack](docs/forgram/icons_pack.png)

### Набор из 4 лесных обоев
![Forgram Wallpapers Pack](docs/forgram/wallpapers_pack.png)

---

## Безопасность и открытый аудит

Forgram — полностью открытый форк официального [telegramdesktop/tdesktop](https://github.com/telegramdesktop/tdesktop).

- Полный список изменённых файлов, меры усиления безопасности (защита от path traversal, блокировка UNC/симлинков, атомарная запись через `QSaveFile`, лимиты конфига) и команды для самостоятельной проверки кода описаны в **[SECURITY_FORGRAM.md](SECURITY_FORGRAM.md)**.
- `api_id` и `api_hash` **не хранятся в репозитории** и передаются при сборке.
- Криптография **MTProto 2.0**, шифрование `tdata` и **OpenSSL 3.5** оставлены без изменений от оригинального Telegram Desktop.

---

## Сборка из исходников (Windows x64)

1. Подготовьте окружение по [официальной инструкции tdesktop](docs/building-win.md):
   - Visual Studio 2022 Build Tools / Community (MSVC `14.44`, Windows SDK `10.0.26100.0`, CMake, Ninja)
   - Python 3.12 и Git
2. Соберите зависимости:
   ```cmd
   cd /d D:\TBuild
   tdesktop\Telegram\build\prepare\win.bat
   ```
3. Получите свои `api_id` и `api_hash` на [my.telegram.org](https://my.telegram.org) и сконфигурируйте проект:
   ```cmd
   cd /d D:\TBuild\tdesktop\Telegram
   configure.bat x64 -D TDESKTOP_API_ID=YOUR_API_ID -D TDESKTOP_API_HASH=YOUR_API_HASH
   ```
4. Соберите релизный бинарник:
   ```cmd
   cd /d D:\TBuild\tdesktop
   cmake --build out --config Release --target Telegram -- /m:4 /p:CL_MPCount=4
   ```
5. Рядом с собранным `Telegram.exe` (или `Forgram.exe`) положите папки `forgram_icons/`, `forgram_wallpapers/` и `forgram_themes/` из `Telegram/Resources/art/`.

## Сборка для Linux (x86_64)

1. Установите Docker и получите свои `api_id` / `api_hash` на [my.telegram.org](https://my.telegram.org).
2. Запустите готовый кроссплатформенный скрипт сборки и упаковки:
   ```bash
   chmod +x docs/forgram/build_linux.sh
   TDESKTOP_API_ID=YOUR_API_ID TDESKTOP_API_HASH=YOUR_API_HASH ./docs/forgram/build_linux.sh
   ```
3. Готовый архив `out/Forgram-v0.2.0-linux-x64.tar.gz` содержит бинарник `Forgram`, ассеты и `forgram.desktop`.
   - Иконка в системном трее Linux (`platform/linux/tray_linux.cpp`) автоматически подхватывает активный стиль иконки Forgram.
   - Для локальной расшифровки голосовых на Linux установите `whisper-cli` в `PATH` или положите его в `tdata/forgram_whisper/`.

---

## Лицензия и благодарности

Forgram основан на исходном коде [Telegram Desktop](https://github.com/telegramdesktop/tdesktop) и распространяется под лицензией **GNU General Public License v3 (GPLv3)** — подробности в файлах [LICENSE](LICENSE) и [LEGAL](LEGAL).
