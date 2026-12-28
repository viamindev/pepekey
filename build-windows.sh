#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
triple=x86_64-pc-windows-gnu
cc=x86_64-w64-mingw32-gcc
command -v "$cc" >/dev/null || { echo "Add LLVM-MinGW to PATH" >&2; exit 1; }
export CARGO_ENCODED_RUSTFLAGS="--remap-path-prefix=$HOME=/build"$'\x1f'"--remap-path-prefix=$PWD=/build/pepekey"
bash scripts/models.sh
cargo build --locked --release --target "$triple"
mkdir -p dist
tmp=$(mktemp -d "$PWD/target/windows.XXXXXX")
app="$tmp/PepeKey"
mkdir -p "$app/models"
(cd windows; x86_64-w64-mingw32-windres app.rc -O coff -o "$tmp/icon.o")
"$cc" -std=c11 -O2 -Wall -Wextra -municode -mwindows -static -s windows/main.c "$tmp/icon.o" \
 "target/$triple/release/libpepekey.a" -lwinmm -lshell32 -loleaut32 -lgdi32 -lgdiplus -lole32 -ladvapi32 \
 -lkernel32 -lntdll -luserenv -lws2_32 -ldbghelp -lsynchronization -o "$app/PepeKey.exe"
while read -r hash file; do cp "models/$file" "$app/models/"; done < models.sha256
cp LICENSE LICENSE-nnnoiseless NOTICE.md THIRD-PARTY.txt "$app/"
# Ship the offline guide. The repository landing page relies on GitHub assets.
sed -e 's|(\.\./BUILD.md|(https://github.com/viamindev/pepekey/blob/main/BUILD.md|g' \
    -e 's|(\.\./LICENSE)|(LICENSE)|g' docs/guide.md > "$app/README.md"
version=$(awk -F'"' '/^version/{print $2; exit}' Cargo.toml)
archive="PepeKey-$version-windows-x64.zip"
(cd "$tmp"; zip -qr "$archive" PepeKey)
mv "$tmp/$archive" dist/
(cd dist; shasum -a 256 "$archive" > "$archive.sha256")
echo "$app" > target/latest-windows
setup="PepeKey-$version-windows-x64-setup.exe"
command -v makensis >/dev/null || { echo "NSIS 3 is required for the Windows installer" >&2; exit 1; }
makensis -V2 -DVERSION="$version" -DPAYLOAD="$app" -DSETUP="$tmp/$setup" \
  -DSIZE_KB="$(du -sk "$app" | awk '{print $1}')" windows/setup.nsi
mv "$tmp/$setup" dist/
(cd dist; shasum -a 256 "$setup" > "$setup.sha256")
