<p align="center">
  <picture>
    <source media="(prefers-reduced-motion: reduce)" srcset="docs/pepe-still.svg">
    <img src="docs/pepe.svg" width="112" alt="Pepe typing">
  </picture>
</p>
<h1 align="center">PepeKey</h1>
<p align="center">
  <strong>Offline dictation in English and Russian</strong><br>
  <strong>Under 38 MB</strong> including speech models · CPU only · Open source
</p>
<p align="center">
  <a href="#english">English</a> · <a href="#русский">Русский</a> ·
  <a href="#downloads">Downloads</a> · <a href="docs/guide.md">Guide</a>
</p>

## English

**Minimalist voice typing.** One shortcut puts your words right at the cursor on macOS and Windows. On Linux, the text goes to your clipboard.

**Why choose PepeKey over cloud dictation?** Your voice stays on your computer. Dictate offline with no account, subscription or time limit.

## Русский

**Минимум интерфейса, одна горячая клавиша.** На Mac и Windows текст появляется у курсора, пока вы говорите. На Linux он попадает в буфер обмена.

**Чем удобнее облачной диктовки?** Меньше 38 МБ с моделями для русского и английского. Речь обрабатывается на компьютере без интернета. Без регистрации, подписки и лимита минут.

## Downloads

| Platform | [v1.5.5](https://github.com/viamindev/pepekey/releases/tag/v1.5.5) · Download size | Start recording |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | [ZIP · 37.5 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-arm64.zip) | Hold / Удерживайте ⌃⌥Space |
| Windows 10/11 · x64 β | [Setup · 37.7 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-windows-x64-setup.exe) · [Portable · 37.4 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-windows-x64.zip) | Toggle / Старт и стоп · Ctrl+Alt+Space |
| Linux · x86-64 β | [DEB · 37.4 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-linux-x86_64.deb) · [TAR.GZ · 37.4 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-linux-x86_64.tar.gz) | Record / Запись · Ctrl+Alt+Space (X11) |

<details>
<summary>Install from the terminal · Установка через терминал</summary>

**macOS · Linux**

```bash
curl -fsSL https://raw.githubusercontent.com/viamindev/pepekey/main/install.sh | bash
```

**Windows · PowerShell**

```powershell
irm https://raw.githubusercontent.com/viamindev/pepekey/main/install.ps1 | iex
```

[install.sh](install.sh) · [install.ps1](install.ps1) · [Build from source / Сборка из исходников](BUILD.md#source-install)

</details>

<sub>Unsigned builds · Сборки без подписи издателя · <a href="docs/guide.md">Gatekeeper &amp; SmartScreen</a></sub>

<sub>GitHub update checks send no audio or transcripts. · При проверке обновлений на GitHub аудио и текст не передаются.</sub>

[Setup & clipboard](docs/guide.md#english) · [Настройка и буфер обмена](docs/guide.md#русский) · [Latest release](https://github.com/viamindev/pepekey/releases/latest) · [TinyASR](https://github.com/dkaraush/tinyasr) · [Credits](NOTICE.md) · [GPL-3.0-or-later](LICENSE)
