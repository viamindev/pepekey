#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
export MACOSX_DEPLOYMENT_TARGET=14.0
test "$(uname -m)" = arm64
export RUSTFLAGS="--remap-path-prefix=$HOME=/build"
bash scripts/models.sh
mkdir -p target/VoxKey.iconset dist
app="$(mktemp -d "$PWD/target/package.XXXXXX")/VoxKey.app"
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
swift scripts/icon.swift target/VoxKey.iconset
iconutil -c icns target/VoxKey.iconset -o "$res/VoxKey.icns"
cargo build --locked --release
clang -O2 -fobjc-arc macos/Menu.m target/release/libvoxkey.a -framework Cocoa -framework AVFoundation -framework Carbon -framework AudioToolbox -framework ApplicationServices -o "$app/Contents/MacOS/VoxKey"
codesign --force --sign - "$app"
codesign --verify --strict "$app"
zip="VoxKey-$(plutil -extract CFBundleShortVersionString raw macos/Info.plist)-arm64.zip"
ditto -c -k --keepParent "$app" "dist/$zip"
(cd dist && shasum -a 256 "$zip" > "$zip.sha256")
echo "$app" > target/latest-app
