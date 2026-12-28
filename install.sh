#!/usr/bin/env bash
# Download this script to inspect it, or pipe it to bash. Run with --source to build locally.
set -euo pipefail
install_pepekey() {
version=1.5.4
repo=https://github.com/viamindev/pepekey
base="$repo/releases/download/v$version"
source_build=0
case "${1:-}" in
  --source) source_build=1 ;;
  '') ;;
  *) echo "Usage: bash install.sh [--source]" >&2; exit 2 ;;
esac
green='' dim='' reset='' bold=''
if [[ -t 1 && -z ${NO_COLOR:-} && ${TERM:-} != dumb ]]; then
  green=$'\033[38;5;155m'; dim=$'\033[2m'; reset=$'\033[0m'; bold=$'\033[1m'
fi
step(){ printf '  %s%s/4%s   %s\n' "$green" "$1" "$reset" "$2"; }
fail(){ printf '\n  %s×%s   %s\n\n' "$bold" "$reset" "$*" >&2; exit 1; }
case "$(uname -sm)" in
  'Darwin arm64') platform='macOS · Apple Silicon'; suffix=arm64.zip; keys='⌃ ⌥ Space  ·  hold to speak' ;;
  'Linux x86_64') platform='Linux · x86_64'; suffix=linux-x86_64.tar.gz; keys='Ctrl + Alt + Space  ·  X11  /  Start dictation  ·  Wayland' ;;
  *) fail "Requires an Apple Silicon Mac or x86_64 Linux." ;;
esac
printf '\n  %s(•ᴗ•)%s  %sPepeKey%s   %sv%s  /  %s%s\n\n' "$green" "$reset" "$bold" "$reset" "$dim" "$version" "$platform" "$reset"
tmp=$(mktemp -d)
stage=''
trap 'rm -rf -- "$tmp"; if [[ -n "$stage" ]]; then rmdir "$stage" 2>/dev/null || true; fi' EXIT
file="PepeKey-$version-$suffix"
step 1 "Checking your system"
command -v curl >/dev/null || fail "Install curl first."
if [[ $suffix = arm64.zip ]]; then
  [[ $(sw_vers -productVersion | cut -d. -f1) -ge 14 ]] || fail 'macOS 14 or newer is required.'
  if [[ -d /Applications/PepeKey.app || ( -w /Applications && ! -d "$HOME/Applications/PepeKey.app" ) ]]; then
    parent=/Applications
  else parent="$HOME/Applications"; fi
  name=PepeKey.app
  pgrep -x PepeKey >/dev/null && fail 'Quit PepeKey from its menu, then run this command again.'
else
  PATH="$PATH:/usr/sbin:/sbin"
  if ((!source_build)); then
    libc=$(getconf GNU_LIBC_VERSION 2>/dev/null || true)
    [[ $libc =~ ^glibc[[:space:]]+([0-9]+)\.([0-9]+) ]] && (( BASH_REMATCH[1] > 2 || (BASH_REMATCH[1] == 2 && BASH_REMATCH[2] >= 34) )) ||
      fail 'The packaged build requires glibc 2.34+. Use --source to build locally.'
  fi
  parent="$HOME/.local/opt"; name=pepekey
  [[ ! -x /opt/pepekey/pepekey ]] || fail 'PepeKey is already installed via DEB. Use its built-in updater.'
  pgrep -u "$(id -u)" -x pepekey >/dev/null && fail 'Quit PepeKey first.'
  if ! command -v parec >/dev/null || ! ldconfig -p 2>/dev/null | grep 'libkeybinder-3.0.so' >/dev/null; then
    fail 'On Ubuntu run sudo apt install libgtk-3-0 libkeybinder-3.0-0 pulseaudio-utils and retry.'
  fi
fi
mkdir -p "$parent"
[[ -w "$parent" ]] || fail "Cannot write to $parent"
dest="$parent/$name"
[[ ! -L "$dest" ]] || fail "Refusing to overwrite a symbolic link at $dest"
if ((source_build)); then
  for tool in git cargo; do command -v "$tool" >/dev/null || fail "Install $tool first."; done
  step 2 "Fetching source  ·  v$version"
  git clone --quiet --depth 1 --branch "v$version" "$repo.git" "$tmp/source"
  step 3 "Compiling locally  ·  Rust + native UI"
  if [[ $suffix = arm64.zip ]]; then build=build.sh; else build=build-linux.sh; fi
  (cd "$tmp/source" && bash "$build")
  package="$tmp/source/dist/$file"
else
  step 2 "Downloading  ·  $file"
  package="$tmp/$file"
  curl -q --proto '=https' -fL --retry 2 --progress-bar "$base/$file" -o "$package"
  step 3 "Verifying SHA-256"
  hash=$(curl -q --proto '=https' -fsSL --retry 2 "$base/$file.sha256" | awk 'NR==1 {print $1}')
  [[ $hash =~ ^[0-9a-f]{64}$ ]] || fail "Invalid checksum."
  if [[ $suffix = arm64.zip ]]; then actual=$(shasum -a 256 "$package"); else actual=$(sha256sum "$package"); fi
  [[ ${actual%% *} == "$hash" ]] || fail "Checksum mismatch. Nothing installed."
fi
step 4 "Installing  ·  $dest"
stage=$(mktemp -d "$parent/.pepekey.XXXXXXXX")
if [[ $suffix = arm64.zip ]]; then
  ditto -x -k "$package" "$stage"
  codesign --verify --strict "$stage/$name"
  [[ -x "$stage/$name/Contents/MacOS/PepeKey" ]] || fail 'Incomplete app bundle.'
else
  tar -xzf "$package" -C "$stage"
  [[ -x "$stage/$name/pepekey" ]] || fail 'Incomplete package.'
fi
if [[ -e "$dest" ]]; then
  [[ -x "$dest/Contents/MacOS/PepeKey" || -x "$dest/pepekey" ]] || fail "Unrelated directory at $dest"
  backup="$stage/previous"
  mv "$dest" "$backup"
  if ! mv "$stage/$name" "$dest"; then mv "$backup" "$dest"; fail "Installation failed."; fi
  if [[ $suffix = arm64.zip ]]; then rm -rf -- "$backup"; else printf '  Previous files kept in %s\n' "$backup"; fi
else mv "$stage/$name" "$dest"; fi
if [[ $suffix != arm64.zip ]]; then
  mkdir -p "$HOME/.local/bin" "$HOME/.local/share/applications"
  ln -sfn "$dest/pepekey" "$HOME/.local/bin/pepekey"
  printf '[Desktop Entry]\nType=Application\nName=PepeKey\nExec="%s/pepekey"\nIcon=%s/pepekey.png\nCategories=AudioVideo;Utility;\n' "$dest" "$dest" > "$HOME/.local/share/applications/pepekey.desktop"
fi
printf '\n  %s✓   %sPepeKey installed%s\n  %s    %s%s\n\n' "$green" "$bold" "$reset" "$dim" "$keys" "$reset"
if [[ ${PEPEKEY_NO_LAUNCH:-0} != 1 ]]; then
  if [[ $suffix = arm64.zip ]]; then open "$dest"; else nohup "$dest/pepekey" </dev/null >/dev/null 2>&1 & fi
fi
}
install_pepekey "$@"
