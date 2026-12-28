# PepeKey · 1.5.5

## Русский

Локальная диктовка на русском и английском для macOS, Windows и Linux. PepeKey работает из трея, Пепе печатает в ритме голоса. Модели [TinyASR](https://github.com/dkaraush/tinyasr) включены в архив. Интернет для диктовки не нужен.

| Платформа | Установка | Первое использование |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | Распакуйте ZIP и перенесите PepeKey в «Программы». Разрешите микрофон и «Универсальный доступ». | Удерживайте **⌃⌥Пробел** во время речи. |
| Windows 10/11 · x64 · экспериментальная | Запустите установщик и откройте PepeKey из меню «Пуск». Разрешите микрофон. | Нажмите **Ctrl + Alt + Space** для начала и ещё раз для остановки. |
| Linux x86-64 · экспериментальная | Установите DEB на Ubuntu 22.04+ или распакуйте TAR.GZ с зависимостями из [BUILD.md](../BUILD.md#linux-x86-64). | Кнопка записи или **Ctrl + Alt + Space** в X11. Результат копируется в буфер. |

На Mac и Windows в режиме «Во время речи» можно перейти в другое поле в том же окне, не выключая микрофон. Перед переходом дождитесь текста в первом поле. Следующие слова появятся во втором. Если поле или границу фразы проверить нельзя, полный текст останется в буфере.

На Windows откройте «Клавиши → Изменить сочетание…», нажмите свои клавиши и выберите «Сохранить». Подойдут Ctrl, Alt или Win с основной клавишей либо F1–F24, кроме F12. Если Windows отклонит сочетание, останется прежнее. При проблемах с вводом проверьте язык в «Диктовке», режим в «Вводе» и пункт «Скопировать последний текст». Он доступен до начала следующей записи или выхода из приложения. В поля паролей и окна с повышенными правами автоматический ввод может быть недоступен.

Если редактор пропускает отдельные слова, выберите **«Ввод → После записи»** и оставьте курсор в нужном поле. В стандартных полях Windows PepeKey вставляет текст напрямую. В веб-редакторах для вставки целой фразы используется **Ctrl+V**. При этом результат заменяет содержимое буфера. В режиме «Во время речи» поля без доступного курсора получают подтверждённые фразы с небольшой задержкой. Причину перехода к копированию можно увидеть в меню PepeKey.

Чтобы сменить горячую клавишу на Mac, откройте «Изменить сочетание», нажмите нужные клавиши или выберите их мышью и нажмите «Сохранить».

В меню выберите язык диктовки, режим записи, шумоподавление и способ ввода. Язык интерфейса меняется отдельно. Автоматической остановки через пять минут больше нет. В режиме «Переключатель» нажмите сочетание повторно, в режиме «Удержание» отпустите его. На Linux ещё раз нажмите кнопку записи или сочетание клавиш. Если автоматический ввод прервался, проверьте поле перед вставкой. Полный текст заменяет содержимое буфера обмена, а часть фразы может остаться в поле.

**Тестовые сборки без подписи издателя.** Gatekeeper или SmartScreen могут предупредить о запуске. Для ввода во время речи в режиме удержания на Windows выберите F8 или F9. В веб-редакторах ввод может откладываться до отпускания модификаторов.

Если вы пользовались версией 1.5.2 или более ранней, закройте её и удалите старое приложение перед установкой PepeKey, чтобы избежать конфликта горячих клавиш. На Windows и Linux версия 1.5.3 устанавливается отдельно и использует новые настройки.

На Windows установщик работает без прав администратора. Для запуска без установки распакуйте портативный ZIP целиком и запустите `PepeKey.exe` рядом с папкой `models`. На Mac достаточно перенести PepeKey.app в «Программы». Настройки хранятся в профиле пользователя на каждом компьютере. На новом Mac заново выдайте разрешения.

### Обновления

Начиная с 1.5.4 при запуске и затем раз в сутки PepeKey проверяет на GitHub подписанный список версий. Диктовка работает без сети. Записи, текст и настройки не отправляются. Выберите «Обновить до … и перезапустить» в меню или окне приложения. PepeKey проверит подпись списка и SHA-256 пакета. Для DEB понадобится системное подтверждение прав. На Mac может понадобиться повторное разрешение «Универсальный доступ». Установленные из исходников копии по этой кнопке переходят на готовую сборку. Чтобы пересобрать локально, снова используйте команду для исходников.

## English

Offline Russian and English dictation for macOS, Windows and Linux. PepeKey lives in the menu bar or system tray. Pepe types as you speak. The archive includes the [TinyASR](https://github.com/dkaraush/tinyasr) models.

| Platform | Setup | Default shortcut |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | Unzip, move PepeKey to Applications and allow microphone and Accessibility access. | Hold **⌃⌥Space** while speaking. |
| Windows 10/11 · x64 · experimental | Run Setup, launch PepeKey from Start and allow microphone access. | Press **Ctrl + Alt + Space** to start and again to stop. |
| Linux x86-64 · experimental | Install the DEB on Ubuntu 22.04+ or extract the TAR.GZ and install the [dependencies](../BUILD.md#linux-x86-64). | Use the record button or **Ctrl + Alt + Space** under X11. Output goes to the clipboard. |

On Mac and Windows, As you speak can follow focus between fields in the same window. Wait for the first words to appear before switching. New words go to the next field. If the target or text boundary cannot be verified, the whole result goes to the clipboard.

On Windows, open Shortcut → Change shortcut, press your keys and select Save. Use Ctrl, Alt or Win with a key, or F1–F24 except F12. If Windows rejects the combination, the previous shortcut stays active. If typing fails, check Dictation and Output, then use Copy last transcript before starting another recording or quitting. Password fields and elevated apps may block typing.

If an editor misses words, select **Output → After recording** and keep the cursor in the destination field. PepeKey writes directly to native Windows controls. In web editors a complete phrase can be pasted with **Ctrl+V**, replacing the clipboard contents. In As you speak mode, editors without an accessible caret receive confirmed phrases. The tray menu shows why PepeKey fell back to copying.

To change the hotkey on Mac, open Change shortcut, press the new keys or select them with the mouse, then click Save.

Choose the dictation language, recording mode, voice focus and output from the menu. Interface language is independent. There is no recording timer. Press the shortcut again in Toggle mode or release it in Hold mode. On Linux, press the record button or the shortcut again. If typing stops, the full transcript replaces the clipboard. Check the field before pasting to avoid duplicating a partial edit.

**Unsigned previews.** Gatekeeper or SmartScreen may warn on launch. For live typing in hold mode on Windows, choose F8 or F9. In web editors, typing may be deferred until modifiers are released.

Quit and remove versions up to 1.5.2 before installing PepeKey to avoid shortcut conflicts. On Windows and Linux, 1.5.3 installs separately with fresh preferences.

Windows Setup runs without administrator access. For portable use, extract the ZIP and run `PepeKey.exe` beside the `models` folder. On Mac, move PepeKey.app to Applications. Preferences stay in the local user profile. Grant permissions again on a new Mac.

### Updates

Starting with 1.5.4, PepeKey checks GitHub for a signed release list at startup and once a day. Dictation works offline. Audio, text and preferences stay local. Select Update and restart in the menu or app window. PepeKey checks the signature and the package SHA-256. A DEB upgrade needs system authorization. macOS may ask for Accessibility again. Using this button on a source build switches to the packaged release. Rerun the source command to compile locally again.

[GPL-3.0-or-later](../LICENSE)
