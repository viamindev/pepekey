## PepeKey 1.5.3

### Русский

Пепе печатает в ритме голоса на всех трёх платформах. Анимация учитывает системную настройку «Уменьшение движения».

- **macOS 14+ · Apple Silicon** — распакуйте ZIP и перенесите PepeKey в «Программы».
- **Windows x64 · экспериментальная** — запустите установщик EXE или распакуйте портативный ZIP целиком и откройте `PepeKey.exe`. Установка и распознавание проверены через Wine. Микрофон и ввод на реальной Windows ещё не проверены.
- **Linux x86-64 · экспериментальная** — установите DEB на Ubuntu 22.04+ или распакуйте TAR.GZ и установите [зависимости](https://github.com/viamindev/pepekey/blob/v1.5.3/BUILD.md#linux-x86-64). Текст копируется в буфер обмена. В X11 используйте Ctrl + Alt + Space, в Wayland назначьте сочетание для `/opt/pepekey/pepekey --toggle` после установки DEB.

Перед установкой закройте и удалите предыдущую версию, чтобы избежать конфликта горячих клавиш. На Mac настройки сохранятся. Может понадобиться заново добавить PepeKey в «Универсальный доступ». На Windows и Linux приложение устанавливается отдельно с новыми настройками. Сборки без подписи издателя. Gatekeeper и SmartScreen могут показать предупреждение.

### English

Pepe types as you speak on all three platforms. The animation respects reduced motion settings.

- **macOS 14+ · Apple Silicon** — unzip and move PepeKey to Applications.
- **Windows x64 · experimental** — run the EXE installer or extract the entire portable ZIP and launch `PepeKey.exe`. Installation and recognition were tested under Wine. Microphone and typing still need testing on native Windows.
- **Linux x86-64 · experimental** — install the DEB on Ubuntu 22.04+ or extract the TAR.GZ and install the [dependencies](https://github.com/viamindev/pepekey/blob/v1.5.3/BUILD.md#linux-x86-64). Output goes to the clipboard. Use Ctrl + Alt + Space under X11. On Wayland, bind a desktop shortcut to `/opt/pepekey/pepekey --toggle` for the DEB installation.

Quit and remove the previous app before installing PepeKey to avoid shortcut conflicts. Mac preferences carry over. You may need to remove and re-add PepeKey in Accessibility. Windows and Linux use a separate installation and fresh preferences. These builds have no publisher signature. Gatekeeper and SmartScreen may show a warning.
