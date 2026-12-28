# Build VoxKey on Apple Silicon

Use macOS 14 or newer with Xcode Command Line Tools, Rust stable (edition 2024 support), and Cargo. From a clean checkout run

    ./build.sh

The first build fetches Cargo.lock dependencies and three pinned files from the TinyASR repository. scripts/models.sh checks their SHA-256 digests before packaging. The app does not fetch models at runtime. The build outputs a locally signed app under target/ and a ZIP and SHA-256 checksum under dist/. Run the app from a writable Applications directory. This preview uses ad hoc signing. After updates, macOS may require removing the old Accessibility entry and adding the new app again.

## Verification

    cargo test --release --locked
    clang -fobjc-arc FieldTest.m -framework WebKit -framework Cocoa -framework Carbon -framework ApplicationServices -framework AVFoundation -o target/FieldTest
    target/FieldTest
    WEB_TEST=1 target/FieldTest

FieldTest uses an isolated local test window and requires Accessibility permission for the launching environment. It never uses the microphone. To run the optional speech regression, supply synthetic mono PCM16 16 kHz test-ru.wav and test-en.wav containing “Это проверка распознавания речи на моём компьютере.” and “Hello, this is a test of speech recognition on my computer.” Set WAV_DIR to their directory and run

    app=$(cat target/latest-app)
    "$app/Contents/MacOS/VoxKey" --test "$WAV_DIR"
    python3 noise-test.py "$WAV_DIR"
    for folder in "$PWD"/target/noise-*; do "$app/Contents/MacOS/VoxKey" --test "$folder"; done

Set TINY_RAW=1 to compare the unfiltered signal. The optional noise generator uses only the Python standard library. The microphone is never opened in test mode.

## Privacy and limitations

During dictation, VoxKey checks the focused field and may read its contents to verify edits. An unsupported field may leave a partial edit in place. The complete result is then copied to the local clipboard, replacing previous contents. Clipboard managers may retain it. Focus on Voice reduces background noise but cannot identify a particular speaker.

## Сборка

На Mac с Apple Silicon установите Xcode Command Line Tools и стабильный Rust с Cargo. Запустите ./build.sh. Скрипт загрузит зависимости и модели, проверит их контрольные суммы и поместит архив в dist/. При работе приложения интернет не нужен. Управление вводом требует разрешения macOS. После обновления локальной сборки может понадобиться повторное добавление приложения в настройки доступа.

Для проверки правок VoxKey может читать содержимое активного поля. Если прямой ввод прервался, часть текста может остаться в поле, а полный результат заменит содержимое буфера обмена. Менеджеры буфера могут сохранить копию. «Фокус на голосе» снижает фоновый шум, но не распознаёт конкретного человека.
