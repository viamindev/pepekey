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

**Minimalist voice typing.** On Mac and Windows, press one shortcut and speak directly into the active field. On Linux, PepeKey copies the text to your clipboard.

**Why choose PepeKey over cloud dictation?** Your voice stays on your computer. Dictate offline with no account, subscription or time limit.

## Русский

**Минимум интерфейса, одна горячая клавиша.** На Mac и Windows просто нажмите сочетание и говорите — текст появится у курсора. На Linux результат попадёт в буфер обмена.

**Чем удобнее облачной диктовки?** **Меньше 38 МБ** вместе с моделями. PepeKey распознаёт русскую и английскую речь на вашем компьютере, даже без интернета. Без регистрации, подписки и лимита минут.

## Downloads

| Platform | [v1.5.5](https://github.com/viamindev/pepekey/releases/tag/v1.5.5) · Download size | First shortcut |
| --- | --- | --- |
| macOS 14+ · Apple Silicon | [ZIP · 37.5 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-arm64.zip) | Hold ⌃⌥Space |
| Windows 10/11 · x64 β | [Setup · 37.7 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-windows-x64-setup.exe) · [Portable · 37.4 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-windows-x64.zip) | Ctrl+Alt+Space |
| Linux · x86-64 β | [DEB · 37.4 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-linux-x86_64.deb) · [TAR.GZ · 37.4 MB](https://github.com/viamindev/pepekey/releases/download/v1.5.5/PepeKey-1.5.5-linux-x86_64.tar.gz) | Ctrl+Alt+Space (X11) |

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

<sub>Unsigned builds. Gatekeeper or SmartScreen may show a warning. · Сборки без подписи издателя. Возможны предупреждения при запуске.</sub>

[Guide](docs/guide.md#english) · [Инструкция](docs/guide.md#русский) · [Latest release](https://github.com/viamindev/pepekey/releases/latest) · [TinyASR](https://github.com/dkaraush/tinyasr) · [Credits](NOTICE.md) · [GPL-3.0-or-later](LICENSE)
