# VoxKey

[macOS ZIP](https://github.com/viamindev/voxkey/releases/download/v1.5.2/VoxKey-1.5.2-arm64.zip) · [Windows EXE](https://github.com/viamindev/voxkey/releases/download/v1.5.2/VoxKey-1.5.2-windows-x64-setup.exe) · [Windows ZIP](https://github.com/viamindev/voxkey/releases/download/v1.5.2/VoxKey-1.5.2-windows-x64.zip) · [Linux DEB](https://github.com/viamindev/voxkey/releases/download/v1.5.2/VoxKey-1.5.2-linux-x86_64.deb) · [Linux TAR.GZ](https://github.com/viamindev/voxkey/releases/download/v1.5.2/VoxKey-1.5.2-linux-x86_64.tar.gz)

[Русский](#русский) · [English](#english) · [Releases](https://github.com/viamindev/voxkey/releases) · [Build](BUILD.md)

## Русский

Локальная диктовка на русском и английском для macOS, Windows и Linux. VoxKey работает из трея, анимированная лента реагирует на голос. Модели [TinyASR](https://github.com/dkaraush/tinyasr) включены в архив. Интернет для диктовки не нужен.

| Платформа | Установка | Первое использование |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | Распакуйте ZIP и перенесите VoxKey в «Программы». Разрешите микрофон и «Универсальный доступ». | Удерживайте **⌃⌥Пробел** во время речи. |
| Windows 10/11 · x64 · экспериментальная | Запустите установщик и откройте VoxKey из меню «Пуск». Разрешите микрофон. | Нажмите **Ctrl + Alt + Space** для начала и ещё раз для остановки. |
| Linux x86-64 · экспериментальная | Установите DEB на Ubuntu 22.04+ или распакуйте TAR.GZ с зависимостями из [BUILD.md](BUILD.md#linux-x86-64). | Кнопка записи или **Ctrl + Alt + Space** в X11. Результат копируется в буфер. |

На Mac и Windows в режиме «Во время речи» можно перейти в другое поле в том же окне, не выключая микрофон. Перед переходом дождитесь текста в первом поле. Следующие слова появятся во втором. Если поле или границу фразы проверить нельзя, полный текст останется в буфере.

На Mac откройте «Изменить сочетание», нажмите нужные клавиши или выберите их мышью и нажмите «Сохранить».

В меню выберите язык диктовки, режим записи, шумоподавление и способ ввода. Язык интерфейса меняется отдельно. Лимит записи — 5 минут. Если автоматический ввод прервался, проверьте поле перед вставкой. Полный текст заменяет содержимое буфера обмена, а часть фразы может остаться в поле.

**Тестовые сборки без подписи издателя.** Gatekeeper или SmartScreen могут предупредить о запуске. Windows-версия проверена через Wine на WAV-файлах. Для ввода во время речи в режиме удержания на Windows выберите F8 или F9. При зажатых модификаторах ввод откладывается.

На Windows установщик работает без прав администратора. Для запуска без установки распакуйте портативный ZIP целиком и запустите `VoxKey.exe` рядом с папкой `models`. На Mac достаточно перенести VoxKey.app в «Программы». Настройки хранятся в профиле пользователя на каждом компьютере. На новом Mac заново выдайте разрешения.

## English

Offline Russian and English dictation for macOS, Windows and Linux. VoxKey lives in the menu bar or system tray. A small ribbon responds to your voice. The archive includes the [TinyASR](https://github.com/dkaraush/tinyasr) models.

| Platform | Setup | Default shortcut |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | Unzip, move VoxKey to Applications and allow microphone and Accessibility access. | Hold **⌃⌥Space** while speaking. |
| Windows 10/11 · x64 · experimental | Run Setup, launch VoxKey from Start and allow microphone access. | Press **Ctrl + Alt + Space** to start and again to stop. |
| Linux x86-64 · experimental | Install the DEB on Ubuntu 22.04+ or extract the TAR.GZ and install the [dependencies](BUILD.md#linux-x86-64). | Use the record button or **Ctrl + Alt + Space** under X11. Output goes to the clipboard. |

On Mac and Windows, As you speak can follow focus between fields in the same window. Wait for the first words to appear before switching. New words go to the next field. If the target or text boundary cannot be verified, the whole result goes to the clipboard.

On Mac, open Change shortcut, press the new keys or select them with the mouse, then click Save.

Choose the dictation language, recording mode, voice focus and output from the menu. Interface language is independent. Recordings stop after five minutes. If typing stops, the full transcript replaces the clipboard. Check the field before pasting to avoid duplicating a partial edit.

**Unsigned previews.** Gatekeeper or SmartScreen may warn on launch. The Windows build was tested with WAV files under Wine. For live typing in hold mode on Windows, choose F8 or F9. Typing is deferred while modifiers are held.

Windows Setup runs without administrator access. For portable use, extract the ZIP and run `VoxKey.exe` beside the `models` folder. On Mac, move VoxKey.app to Applications. Preferences stay in the local user profile. Grant permissions again on a new Mac.

[GPL-3.0-or-later](LICENSE)
