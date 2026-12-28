#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
[[ $(uname -sm) == 'Linux x86_64' ]]
export CARGO_ENCODED_RUSTFLAGS="--remap-path-prefix=$HOME=/build"$'\x1f'"--remap-path-prefix=$PWD=/build/pepekey"
bash scripts/models.sh
cargo build --locked --release
version=$(awk -F'"' '/^version/{print $2; exit}' Cargo.toml)
mkdir -p dist
tmp=$(mktemp -d "$PWD/target/linux.XXXXXX")
pkg="$tmp/pkg"
app="$pkg/opt/pepekey"
mkdir -p "$pkg/DEBIAN" "$pkg/usr/share/applications" "$pkg/usr/share/icons/hicolor/128x128/apps" "$app/models"
cc -O2 -Wall -Wno-deprecated-declarations linux/main.c target/release/libpepekey.a \
 $(pkg-config --cflags --libs gtk+-3.0 keybinder-3.0) -ldl -lpthread -lm -o "$app/pepekey"
strip "$app/pepekey"
cp linux/pepekey.png LICENSE LICENSE-nnnoiseless NOTICE.md THIRD-PARTY.txt "$app/"
while read -r hash file; do install -m 0644 "models/$file" "$app/models/"; done < models.sha256
cp linux/pepekey.desktop "$pkg/usr/share/applications/"
cp linux/pepekey.png "$pkg/usr/share/icons/hicolor/128x128/apps/"
cat >"$pkg/DEBIAN/control" <<CONTROL
Package: pepekey
Version: $version
Architecture: amd64
Maintainer: viamindev <viamindev@users.noreply.github.com>
Depends: libc6 (>= 2.35), libgtk-3-0, libkeybinder-3.0-0, pulseaudio-utils, curl, pkexec | policykit-1
Description: Offline English and Russian dictation to the clipboard
CONTROL
out="PepeKey-$version-linux-x86_64"
dpkg-deb --root-owner-group -Zgzip --build "$pkg" "dist/$out.deb"
tar --owner=0 --group=0 --numeric-owner -czf "dist/$out.tar.gz" -C "$pkg/opt" pepekey
(cd dist; for file in "$out.deb" "$out.tar.gz"; do sha256sum "$file" > "$file.sha256"; done)
