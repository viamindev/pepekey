# Build PepeKey on Apple Silicon

Use macOS 14 or newer with Xcode Command Line Tools, Rust stable (edition 2024 support), and Cargo. From a clean checkout run

    ./build.sh

The first build fetches Cargo.lock dependencies and three pinned files from the TinyASR repository. scripts/models.sh checks their SHA-256 digests before packaging. The app does not fetch models at runtime. The build outputs a locally signed app under target/ and a ZIP and SHA-256 checksum under dist/. Run the app from a writable Applications directory. The app uses ad hoc signing. After updates, macOS may require removing the old Accessibility entry and adding the new app again.

The macOS build renders the icon set from the indicator artwork. After changing the drawing, run `python3 scripts/icons.py` after `./build.sh` to refresh the checked-in Windows and Linux icons.

## Verification

The indicator test simulates voice and silence, checks key timing and repeats the start and stop cycle. It does not open the microphone.

    clang -O2 -fobjc-arc macos/PepeTest.m -framework Cocoa -o target/PepeTest
    target/PepeTest

    cargo test --workspace --release --locked
    clang -fobjc-arc macos/FieldTest.m -framework WebKit -framework Cocoa -framework Carbon -framework ApplicationServices -framework AVFoundation -o target/FieldTest
    target/FieldTest
    WEB_TEST=1 target/FieldTest

FieldTest uses an isolated local test window and requires Accessibility permission for the launching environment. It never uses the microphone. To run the optional speech regression, supply synthetic mono PCM16 16 kHz test-ru.wav and test-en.wav containing “Это проверка распознавания речи на моём компьютере.” and “Hello, this is a test of speech recognition on my computer.” Set WAV_DIR to their directory and run

    app=$(cat target/latest-app)
    "$app/Contents/MacOS/PepeKey" --test "$WAV_DIR"
    python3 noise-test.py "$WAV_DIR"
    for folder in "$PWD"/target/noise-*; do "$app/Contents/MacOS/PepeKey" --test "$folder"; done

Set TINY_RAW=1 to compare the unfiltered signal. The optional noise generator uses only the Python standard library. The microphone is never opened in test mode.

## Privacy and limitations

During dictation, PepeKey checks the focused field and may read its contents to verify edits. An unsupported field may leave a partial edit in place. The complete result is then copied to the local clipboard, replacing previous contents. Clipboard managers may retain it. Focus on Voice reduces background noise but cannot identify a particular speaker.

## Сборка

На Mac с Apple Silicon установите Xcode Command Line Tools и стабильный Rust с Cargo. Запустите ./build.sh. Скрипт загрузит зависимости и модели, проверит их контрольные суммы и поместит архив в dist/. Для диктовки интернет не нужен. Проверка обновлений обращается к GitHub. Управление вводом требует разрешения macOS. После обновления локальной сборки может понадобиться повторное добавление приложения в настройки доступа.

Для проверки правок PepeKey может читать содержимое активного поля. Если прямой ввод прервался, часть текста может остаться в поле, а полный результат заменит содержимое буфера обмена. Менеджеры буфера могут сохранить копию. «Фокус на голосе» снижает фоновый шум, но не распознаёт конкретного человека.

FieldTest must stay in the foreground. Switching apps during the test deliberately stops input. The speech fixtures are regression checks, not an accuracy benchmark. At 0 dB the noise and speech have equal RMS levels and recognition can fail, especially with different synthetic voices.

## Windows x64

Cross-build from macOS with Rust, LLVM-MinGW (UCRT) and NSIS 3 (makensis) on PATH, curl, shasum and zip. The build reuses the same pinned models and offline Rust engine.

    rustup target add x86_64-pc-windows-gnu
    ./build-windows.sh

The script packages a portable ZIP and a per-user NSIS installer in dist/, each with a SHA-256 file. Setup installs into `%LOCALAPPDATA%\Programs\PepeKey` and creates a Start menu shortcut. Exit PepeKey before updating or uninstalling. Setup and Uninstall both accept `/S` for unattended testing. The uninstaller preserves settings and unrecognized files.

Extract the complete portable archive or run Setup. Run `PepeKey.exe --preview` for a Pepe animation driven by synthetic audio levels or `PepeKey.exe --test C:\fixtures` for the two mono WAVs described above. Neither mode opens the microphone. Exit 0 indicates success. Check physical capture separately on Windows. The app stores preferences in HKCU\Software\PepeKey. Native Edit and RichEdit controls verify the caret and text before revising a draft. UI Automation editors that expose a caret can receive checked range corrections. Other supported editors receive confirmed phrases. For whole results in custom editors, PepeKey can send Ctrl+V after checking the field, modifiers and clipboard ownership. Pasting or falling back to copying replaces clipboard contents. Clipboard history and sync may retain that text.

On an isolated Windows Actions desktop the [Windows workflow](.github/workflows/windows.yml) launches its own Notepad and a clean Chrome profile. The [session test](windows/session-test.c) drives the registered hotkeys, simulates transient focus failures and checks what actually landed in each field. The long test runs synthetic PCM through the release recognizer, checks for live input and compares the entire field with the final transcript. No personal recordings or physical microphone are used.

To test transcript splitting, including updates deferred by held modifiers, build the standalone test and run it on Windows or with Wine.

    x86_64-w64-mingw32-gcc -std=c11 -O2 -static windows/field-test.c -loleaut32 -lole32 -o target/field-test.exe
    wine target/field-test.exe

## Benchmark

Measured with the release library on Apple M2 using the two synthetic 16 kHz WAVs above (RU 3.879 s, EN 3.793 s) mixed by noise-test.py at 6 dB SNR. Run after ./build.sh and noise-test.py.

    clang -O2 -fobjc-arc scripts/bench.m target/release/libpepekey.a -framework AVFoundation -framework Foundation -framework AudioToolbox -o target/bench
    target/bench target/noise-6
    PEPEKEY_REALTIME=1 target/bench target/noise-6

Each row reports language, audio duration, wall time and process CPU time in seconds. Each mode discards one warm-up per language. Voice focus is enabled. The batch run feeds 640-sample blocks as fast as possible. Median wall times across seven runs were 0.254 s RU and 0.257 s EN. Divide audio duration by wall time for throughput. Peak RSS (148.4 MB, decimal) includes model loading in the batch process.

The paced run delivers a block every 40 ms, with a shorter final block. Across three runs per language the median wall times were 4.018 s RU and 3.902 s EN, and median CPU times were 0.963 s and 0.917 s. Divide CPU time by wall time for single-core utilization. Subtract audio duration from wall time for finalization delay. Neither mode includes microphone capture, the animation, or typing. Results reflect two short clips, not general accuracy or performance on Windows.

## Mac shortcut picker

After building the app, run the following isolated UI test. It briefly registers Control–Command–Space and Control–Option–Shift–V and requires both shortcuts to be available. It uses its own preferences and never opens the microphone.

    clang -fobjc-arc macos/ShortcutTest.m target/release/libpepekey.a -framework Cocoa -framework AVFoundation -framework Carbon -framework AudioToolbox -framework ApplicationServices -o target/ShortcutTest
    target/ShortcutTest

## Linux x86-64

The experimental GTK 3 client records through PulseAudio or the PulseAudio compatibility layer of PipeWire. It copies the full result to the clipboard when you stop. Automatic typing and live field switching are not implemented on Linux. Use the record button on Wayland or when the desktop reserves Ctrl + Alt + Space. You can also bind a desktop shortcut to `/opt/pepekey/pepekey --toggle` for the DEB installation.

On Ubuntu 22.04 or newer, use the DEB with `sudo apt install ./PepeKey-1.5.5-linux-x86_64.deb`. For the TAR.GZ, install `libgtk-3-0 libkeybinder-3.0-0 pulseaudio-utils`, extract the archive and run `./pepekey/pepekey`. Keep the models directory next to the executable.

For a native build, use Rust stable and Cargo, curl, a C compiler, pkg-config, dpkg-dev, libgtk-3-dev and libkeybinder-3.0-dev. Run `./build-linux.sh`. The Linux workflow compares the installed package against the extracted tarball and uses a synthetic voice on a PulseAudio monitor in Xvfb.

## Session switching on Mac

Run after ./build.sh. This test feeds partial and final results to the real delivery code and uses two isolated fields and a private pasteboard. Keep the fixture in front.

    clang -O2 -Wall -fobjc-arc macos/SessionSwitch.m target/release/libpepekey.a -framework Cocoa -framework WebKit -framework AVFoundation -framework Carbon -framework AudioToolbox -framework ApplicationServices -o target/SessionSwitch
    target/SessionSwitch
    WEB_TEST=1 target/SessionSwitch


## Source install

Review the [Bash](install.sh) or [PowerShell](install.ps1) script first. Both retrieve the numbered Git tag for local builds. Quit PepeKey before installing. The fast commands in the README use prebuilt packages and check SHA-256. Local builds require Git, Rust with Cargo and the platform tools above. Internet access is needed for dependencies and models.

Для сборки у себя установите Git, Rust и инструменты сборки для своей платформы. На Mac нужны Xcode Command Line Tools. Для Linux установите зависимости из раздела Linux, включая инструменты упаковки DEB. На Windows нужен rustup. Скрипт проверяет контрольную сумму LLVM-MinGW перед распаковкой, если подходящий компилятор отсутствует.

**macOS and Linux**

```bash
curl -fsSL https://raw.githubusercontent.com/viamindev/pepekey/main/install.sh | bash -s -- --source
```

**Windows PowerShell**

```powershell
& ([scriptblock]::Create((irm https://raw.githubusercontent.com/viamindev/pepekey/main/install.ps1))) -Source
```

The Windows source command installs to `%LOCALAPPDATA%\Programs\PepeKey-Source`. Build from a checkout with `./install.ps1 -BuildOnly`. Add `-DesktopTest` on an isolated desktop to test the shortcut dialog, persisted preferences, focus changes and native controls. The optional Windows test executable takes a models directory and a WAV fixture directory for offline recognition into an Edit control.

### Signed updates

Keep the Ed25519 signing key outside the checkout. The client pins the public key in `src/updates.pub`. Only the release machine needs the private key. With OpenSSL 3, set `OPENSSL` to its executable and `PEPEKEY_UPDATE_KEY` to the private key file. Place all five verified packages and their SHA-256 files in `dist/`, run `scripts/sign-updates.sh` and then `cargo test --release update::tests::check_distribution -- --ignored`. Attach `dist/updates.txt` alongside the packages before marking the release Latest. Run `cargo test --release update::tests::published_catalogue -- --ignored` after publication. This signature protects in-app updates and is independent of Authenticode and Apple Developer ID.
