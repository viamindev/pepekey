#!/usr/bin/env bash
# Run only on the release machine with the five tested packages in dist/.
set -euo pipefail
cd "$(dirname "$0")/.."
version=$(awk -F'"' '/^version/{print $2; exit}' Cargo.toml)
openssl=${OPENSSL:-openssl}
key=${PEPEKEY_UPDATE_KEY:-"$HOME/.config/pepekey/updates.pem"}
public=$("$openssl" pkey -in "$key" -pubout -outform DER | tail -c 32 | od -An -v -tx1 | tr -d ' \n')
[[ "$public" == "$(cat src/updates.pub)" ]] || { echo "Wrong signing key." >&2; exit 1; }
tmp=$(mktemp -d)
trap 'rm -rf -- "$tmp"' EXIT
printf 'PepeKey v%s\n' "$version" > "$tmp/body"
for suffix in arm64.zip windows-x64-setup.exe windows-x64.zip linux-x86_64.deb linux-x86_64.tar.gz; do
    file="PepeKey-$version-$suffix"
    sum=$(cd dist && shasum -a 256 "$file")
    [[ "$sum" == "$(cat "dist/$file.sha256")" ]] || { echo "Bad hash for $file" >&2; exit 1; }
    printf '%s\n' "$sum" >> "$tmp/body"
done
"$openssl" pkeyutl -sign -inkey "$key" -rawin -in "$tmp/body" -out "$tmp/sig"
"$openssl" pkey -in "$key" -pubout -out "$tmp/pub"
"$openssl" pkeyutl -verify -pubin -inkey "$tmp/pub" -sigfile "$tmp/sig" -rawin -in "$tmp/body"
{ od -An -v -tx1 "$tmp/sig" | tr -d ' \n'; printf '\n'; cat "$tmp/body"; } > dist/updates.txt
