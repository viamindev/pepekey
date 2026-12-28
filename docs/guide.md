# PepeKey · 1.5.3

## Русский

Локальная диктовка на русском и английском для macOS, Windows и Linux. PepeKey работает из трея, Пепе печатает в ритме голоса. Модели [TinyASR](https://github.com/dkaraush/tinyasr) включены в архив. Интернет для диктовки не нужен.

| Платформа | Установка | Первое использование |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | Распакуйте ZIP и перенесите PepeKey в «Программы». Разрешите микрофон и «Универсальный доступ». | Удерживайте **⌃⌥Пробел** во время речи. |
| Windows 10/11 · x64 · экспериментальная | Запустите установщик и откройте PepeKey из меню «Пуск». Разрешите микрофон. | Нажмите **Ctrl + Alt + Space** для начала и ещё раз для остановки. |
| Linux x86-64 · экспериментальная | Установите DEB на Ubuntu 22.04+ или распакуйте TAR.GZ с зависимостями из [BUILD.md](../BUILD.md#linux-x86-64). | Кнопка записи или **Ctrl + Alt + Space** в X11. Результат копируется в буфер. |

На Mac и Windows в режиме «Во время речи» можно перейти в другое поле в том же окне, не выключая микрофон. Перед переходом дождитесь текста в первом поле. Следующие слова появятся во втором. Если поле или границу фразы проверить нельзя, полный текст останется в буфере.

Чтобы сменить горячую клавишу на Mac, откройте «Изменить сочетание», нажмите нужные клавиши или выберите их мышью и нажмите «Сохранить».

В меню выберите язык диктовки, режим записи, шумоподавление и способ ввода. Язык интерфейса меняется отдельно. Лимит записи — 5 минут. Если автоматический ввод прервался, проверьте поле перед вставкой. Полный текст заменяет содержимое буфера обмена, а часть фразы может остаться в поле.

**Тестовые сборки без подписи издателя.** Gatekeeper или SmartScreen могут предупредить о запуске. Windows-версия проверена через Wine на WAV-файлах. Для ввода во время речи в режиме удержания на Windows выберите F8 или F9. При зажатых модификаторах ввод откладывается.

Если вы пользовались версией 1.5.2 или более ранней, закройте её и удалите старое приложение перед установкой PepeKey, чтобы избежать конфликта горячих клавиш. На Windows и Linux версия 1.5.3 устанавливается отдельно и использует новые настройки.

На Windows установщик работает без прав администратора. Для запуска без установки распакуйте портативный ZIP целиком и запустите `PepeKey.exe` рядом с папкой `models`. На Mac достаточно перенести PepeKey.app в «Программы». Настройки хранятся в профиле пользователя на каждом компьютере. На новом Mac заново выдайте разрешения.

## English

Offline Russian and English dictation for macOS, Windows and Linux. PepeKey lives in the menu bar or system tray. Pepe types as you speak. The archive includes the [TinyASR](https://github.com/dkaraush/tinyasr) models.

| Platform | Setup | Default shortcut |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | Unzip, move PepeKey to Applications and allow microphone and Accessibility access. | Hold **⌃⌥Space** while speaking. |
| Windows 10/11 · x64 · experimental | Run Setup, launch PepeKey from Start and allow microphone access. | Press **Ctrl + Alt + Space** to start and again to stop. |
| Linux x86-64 · experimental | Install the DEB on Ubuntu 22.04+ or extract the TAR.GZ and install the [dependencies](../BUILD.md#linux-x86-64). | Use the record button or **Ctrl + Alt + Space** under X11. Output goes to the clipboard. |

On Mac and Windows, As you speak can follow focus between fields in the same window. Wait for the first words to appear before switching. New words go to the next field. If the target or text boundary cannot be verified, the whole result goes to the clipboard.

To change the hotkey on Mac, open Change shortcut, press the new keys or select them with the mouse, then click Save.

Choose the dictation language, recording mode, voice focus and output from the menu. Interface language is independent. Recordings stop after five minutes. If typing stops, the full transcript replaces the clipboard. Check the field before pasting to avoid duplicating a partial edit.

**Unsigned previews.** Gatekeeper or SmartScreen may warn on launch. The Windows build was tested with WAV files under Wine. For live typing in hold mode on Windows, choose F8 or F9. Typing is deferred while modifiers are held.

Quit and remove versions up to 1.5.2 before installing PepeKey to avoid shortcut conflicts. On Windows and Linux, 1.5.3 installs separately with fresh preferences.

Windows Setup runs without administrator access. For portable use, extract the ZIP and run `PepeKey.exe` beside the `models` folder. On Mac, move PepeKey.app to Applications. Preferences stay in the local user profile. Grant permissions again on a new Mac.

[GPL-3.0-or-later](../LICENSE)
