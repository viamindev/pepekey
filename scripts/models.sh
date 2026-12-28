#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
commit=39021c5372df3d311c9968583c60331e03ab097b
mkdir -p models
while read -r hash file; do
 if [[ ! -f "models/$file" ]]; then
  temp=$(mktemp models/download.XXXXXX)
  curl --proto '=https' --proto-redir '=https' -fLsS --retry 3 "https://raw.githubusercontent.com/dkaraush/tinyasr/$commit/models/$file" -o "$temp"
  echo "$hash  $temp" | shasum -a 256 -c -
  mv "$temp" "models/$file"
 fi
done < models.sha256
(cd models && shasum -a 256 -c ../models.sha256)
