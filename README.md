<p align="center">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="docs/pepe-still.svg">
    <img src="docs/pepe.svg" width="148" alt="Pepe typing">
  </picture>
</p>
<h1 align="center">PepeKey</h1>
<p align="center">
  <strong>Offline dictation in English and Russian</strong><br>
  Локальная диктовка на русском и английском<br>
  <sub>~38 MB · CPU · Open source · Без подписки и регистрации</sub>
</p>

<p align="center">
  <a href="https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-arm64.zip"><strong>macOS</strong></a> ·
  <a href="https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-windows-x64-setup.exe"><strong>Windows Setup</strong></a> ·
  <a href="https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-windows-x64.zip">Portable ZIP</a> ·
  <a href="https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-linux-x86_64.deb"><strong>Linux DEB</strong></a> ·
  <a href="https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-linux-x86_64.tar.gz">TAR.GZ</a><br>
  <sub>Windows &amp; Linux β · Linux outputs to the clipboard / На Linux текст попадает в буфер</sub>
</p>

<p align="center">
  <a href="#русский">Русский</a> · <a href="#english">English</a> ·
  <a href="docs/guide.md">Инструкция / Guide</a> · <a href="https://github.com/viamindev/pepekey/releases/latest">Latest release</a>
</p>

### Quick install · Быстрая установка

**macOS · Linux**

```bash
curl -fsSL https://raw.githubusercontent.com/viamindev/pepekey/main/install.sh | bash
```

**Windows · PowerShell**

```powershell
irm https://raw.githubusercontent.com/viamindev/pepekey/main/install.ps1 | iex
```

[Проверить скрипты / Inspect Bash](install.sh) · [PowerShell](install.ps1) · [Собрать у себя / Build locally](BUILD.md#source-install)

| Платформа / Platform | Как начать / First shortcut |
| --- | --- |
| macOS 14+ · Apple Silicon | Удерживайте / Hold <kbd>⌃</kbd> <kbd>⌥</kbd> <kbd>Space</kbd> |
| Windows 10/11 · x64 | Старт и стоп / Toggle <kbd>Ctrl</kbd> <kbd>Alt</kbd> <kbd>Space</kbd> |
| Linux · x86-64 | Кнопка записи / Record button · X11 <kbd>Ctrl</kbd> <kbd>Alt</kbd> <kbd>Space</kbd> |

## Русский

Поставьте курсор в черновик письма, нажмите горячую клавишу и говорите. На Mac и Windows PepeKey работает из трея или строки меню и вводит текст в активное поле. Пепе внизу экрана реагирует на голос, а курсор остаётся в редакторе. Отправляете сообщение вы сами.

### Когда PepeKey — лучший выбор

Для ежедневной диктовки на русском и английском PepeKey сочетает три вещи, которые особенно ценны вместе. Речь обрабатывается на вашем компьютере, работать можно без интернета, а за минуты диктовки платить не нужно. Скачайте приложение один раз и пользуйтесь им дома, в офисе или в поезде.

- **Работает без сети.** Модели уже внутри пакета размером около 38 МБ. Распознавание выполняется на процессоре. Отдельная видеокарта, аккаунт, API-ключ и подписка не нужны.
- **Подстраивается под задачу.** На Mac и Windows удерживайте свою комбинацию для быстрого ответа или включите запись одним нажатием для длинной заметки. Таймера на пять минут больше нет.
- **Три способа ввода на Mac и Windows.** Следите за текстом во время речи, вставляйте готовую фразу после остановки или просто копируйте её. В поддерживаемых полях одного окна можно продолжить диктовку после перехода к следующему полю.
- **Помогает в шумной комнате.** «Фокус на голосе» ослабляет фоновый гул и шорохи. Язык диктовки и язык меню на Mac и Windows выбираются отдельно.
- **Установка на выбор.** В Windows можно запустить портативную версию из ZIP или установить PepeKey без прав администратора. Для всех трёх платформ есть команда сборки из исходников.
- **Открытый код и обновления из приложения.** Перед установкой обновления PepeKey проверяет подпись списка версий и контрольную сумму пакета. Исходный код можно изучать и изменять по лицензии GPL.

**Как мы проверяем длинную диктовку.** В [тесте для Windows](.github/workflows/windows.yml) движок получает больше 12 минут синтезированной речи с паузами. После 20 секунд тишины звучит отдельная контрольная фраза. Тест сверяет весь текст в Блокноте и Chrome с результатом распознавания, включая последние слова.

**Если редактор пропускает слова**, выберите «Ввод → После записи». В Windows для вставки целой фразы в веб-редактор PepeKey может использовать Ctrl+V. При этом результат заменит буфер обмена. Если фокус изменился, проверьте поле перед ручной вставкой. На Windows последнюю расшифровку можно повторно скопировать из трея до начала новой записи.

[Настройки и разрешения](docs/guide.md#русский) · [Сборка из исходников](BUILD.md#source-install)

## English

Place the cursor in an email draft, press your shortcut and speak. On Mac and Windows, PepeKey runs from the menu bar or system tray and types into the active field. Pepe reacts to your voice at the bottom of the screen while the editor keeps focus. You decide when to send the message.

### When PepeKey is the best fit

For everyday English and Russian dictation, PepeKey keeps speech processing on your computer, works without an internet connection and never bills by the minute. Download it once and use it at home, at the office or on a train.

- **Works offline.** The roughly 38 MB package includes the models. Recognition runs on the CPU. No dedicated GPU, account, API key or subscription is required.
- **Short replies and long notes.** On Mac and Windows, hold a custom shortcut for a quick reply or tap to toggle recording for a longer draft. There is no five-minute timer.
- **Three output modes on Mac and Windows.** See words as you speak, insert a complete phrase when you stop or copy the text. In supported editors, dictation can follow the cursor between fields in the same window.
- **Less background noise.** Voice focus reduces steady hum and rustling. On Mac and Windows you can choose the dictation and interface languages separately.
- **Flexible installation.** On Windows, run the portable ZIP or install without administrator rights. A single build command is available for each of the three platforms.
- **Open source with in-app updates.** PepeKey verifies the signed update list and the package checksum before installing an update. You can inspect and modify the code under the GPL.

**How we test long dictation.** The [Windows test](.github/workflows/windows.yml) feeds the engine over 12 minutes of synthesized speech and pauses. A distinct final phrase follows 20 seconds of silence. The test compares the full text in Notepad and Chrome with the transcript, down to the last words.

**If an editor misses words**, choose Output → After recording. Windows may use Ctrl+V for a whole phrase in a web editor, replacing the clipboard contents. If focus changed, check the field before pasting manually. On Windows, Copy last transcript stays available in the tray until the next recording.

[Setup and permissions](docs/guide.md#english) · [Build and test](BUILD.md)

---

PepeKey проверяет обновления на GitHub. Аудио и текст диктовки для этого не передаются. Сборки без подписи издателя. Gatekeeper и SmartScreen могут показать предупреждение.<br>
PepeKey checks GitHub for updates without sending audio or transcripts. The builds have no publisher signature. Gatekeeper and SmartScreen may show a warning.

[TinyASR](https://github.com/dkaraush/tinyasr) · [Credits](NOTICE.md) · [GPL-3.0-or-later](LICENSE)
