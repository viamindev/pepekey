# VoxKey

[Русский](#русский) · [English](#english) · [Releases](https://github.com/viamindev/voxkey/releases) · [Build](BUILD.md)

## Русский

Локальная диктовка на русском и английском для macOS и Windows. VoxKey работает из трея, анимированная лента реагирует на голос. Модели [TinyASR](https://github.com/dkaraush/tinyasr) включены в архив. Интернет для диктовки не нужен.

| Платформа | Установка | Первое использование |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | Распакуйте ZIP и перенесите VoxKey в «Программы». Разрешите микрофон и «Универсальный доступ». | Удерживайте **⌃⌥Пробел** во время речи. |
| Windows 10/11 · x64 · экспериментальная | Распакуйте всю папку, оставьте `models` рядом с `VoxKey.exe` и запустите EXE. Разрешите микрофон. | Нажмите **Ctrl + Alt + Space** для начала и ещё раз для остановки. |

На Mac откройте «Изменить сочетание», нажмите нужные клавиши или выберите их мышью и нажмите «Сохранить».

В меню выберите язык диктовки, режим записи, шумоподавление и способ ввода. Язык интерфейса меняется отдельно. Лимит записи — 5 минут. Если автоматический ввод прервался, проверьте поле перед вставкой. Полный текст заменяет содержимое буфера обмена, а часть фразы может остаться в поле.

**Тестовые сборки без подписи издателя.** Gatekeeper или SmartScreen могут предупредить о запуске. Windows-версия проверена через Wine на WAV-файлах. Для ввода во время речи в режиме удержания на Windows выберите F8 или F9. При зажатых модификаторах ввод откладывается.

### Производительность на Apple M2

| Показатель | VoxKey · CPU | whisper.cpp Tiny · справочно |
| --- | ---: | ---: |
| Модели на диске | 34,4 МиБ в gzip | [75 МиБ](https://github.com/ggml-org/whisper.cpp#memory-usage) |
| Память | 148 МБ пиковый RSS | [около 273 МБ по оценке проекта](https://github.com/ggml-org/whisper.cpp#memory-usage) |
| Скорость обработки файла | 14,8–15,3× реального времени | [около 50× с Metal GPU](https://getspeakup.app/blog/whisper-cpp-benchmark-mac/) |
| Нагрузка при потоковой подаче | около 24% одного ядра | нет сопоставимого замера |

Архивы VoxKey с моделями весят **38,3 МБ для Mac** и **37,6 МБ для Windows**. В потоковом тесте финальный текст был готов через **108–139 мс** после конца аудио. Замеры движка исключают интерфейс и ввод. Данные Whisper взяты из публикаций, условия и форматы моделей различаются. Это ориентир, точность не сравнивалась. [Методика](BUILD.md#benchmark)

## English

Offline Russian and English dictation for macOS and Windows. VoxKey lives in the menu bar or system tray. A small ribbon responds to your voice. The archive includes the [TinyASR](https://github.com/dkaraush/tinyasr) models.

| Platform | Setup | Default shortcut |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | Unzip, move VoxKey to Applications and allow microphone and Accessibility access. | Hold **⌃⌥Space** while speaking. |
| Windows 10/11 · x64 · experimental | Extract the whole folder, keep `models` beside `VoxKey.exe`, run the EXE and allow microphone access. | Press **Ctrl + Alt + Space** to start and again to stop. |

On Mac, open Change shortcut, press the new keys or select them with the mouse, then click Save.

Choose the dictation language, recording mode, voice focus and output from the menu. Interface language is independent. Recordings stop after five minutes. If typing stops, the full transcript replaces the clipboard. Check the field before pasting to avoid duplicating a partial edit.

**Unsigned previews.** Gatekeeper or SmartScreen may warn on launch. The Windows build was tested with WAV files under Wine. For live typing in hold mode on Windows, choose F8 or F9. Typing is deferred while modifiers are held.

### Performance on Apple M2

| Metric | VoxKey · CPU | whisper.cpp Tiny · published reference |
| --- | ---: | ---: |
| Model files | 34.4 MiB gzipped | [75 MiB](https://github.com/ggml-org/whisper.cpp#memory-usage) |
| Memory | 148 MB peak RSS | [~273 MB project estimate](https://github.com/ggml-org/whisper.cpp#memory-usage) |
| File throughput | 14.8–15.3× real time | [~50× using Metal GPU](https://getspeakup.app/blog/whisper-cpp-benchmark-mac/) |
| Streaming CPU load | ~24% of one core | no comparable measurement |

VoxKey ZIPs including models are **38.3 MB for Mac** and **37.6 MB for Windows**. In the streaming test, final text arrived **108–139 ms** after the audio ended. Engine measurements exclude UI and typing. Whisper figures come from separate publications with different methods and model formats. Accuracy was not compared. [Methodology](BUILD.md#benchmark)

[GPL-3.0-or-later](LICENSE)
