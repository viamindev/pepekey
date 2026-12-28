#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export MACOSX_DEPLOYMENT_TARGET=14.0
test "$(uname -m)" = arm64
export CARGO_ENCODED_RUSTFLAGS="--remap-path-prefix=$HOME=/build"$'\x1f'"--remap-path-prefix=$PWD=/build/pepekey"
bash scripts/models.sh
mkdir -p target/PepeKey.iconset dist
app="$(mktemp -d "$PWD/target/package.XXXXXX")/PepeKey.app"
res="$app/Contents/Resources"
mkdir -p "$app/Contents/MacOS" "$res/models"
plutil -lint macos/Info.plist
cp macos/Info.plist "$app/Contents/"
cp -R macos/en.lproj macos/ru.lproj "$res/"
cp LICENSE LICENSE-nnnoiseless NOTICE.md THIRD-PARTY.txt "$res/"
for name in en-ru-uk.tzf.gz silero_vad.onnx.gz tinypar.tpar.gz; do
 cp "models/$name" "$res/models/"
done
(cd "$res/models"; shasum -a 256 -c "$OLDPWD/models.sha256")
xcrun clang -O2 -fobjc-arc scripts/icon.m -framework Cocoa -o target/icon
target/icon target/PepeKey.iconset
iconutil -c icns target/PepeKey.iconset -o "$res/PepeKey.icns"
cargo build --locked --release
xcrun clang -O2 -fobjc-arc macos/Menu.m target/release/libpepekey.a -framework Cocoa -framework AVFoundation -framework Carbon -framework AudioToolbox -framework ApplicationServices -o "$app/Contents/MacOS/PepeKey"
# Remove the linker's absolute object paths before signing the bundle.
xcrun strip -S -x "$app/Contents/MacOS/PepeKey"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
zip="PepeKey-$(plutil -extract CFBundleShortVersionString raw macos/Info.plist)-arm64.zip"
ditto -c -k --keepParent "$app" "dist/$zip"
(cd dist && shasum -a 256 "$zip" > "$zip.sha256")
echo "$app" > target/latest-app
