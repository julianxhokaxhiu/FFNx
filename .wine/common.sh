#!/usr/bin/env bash

workspace="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
state="$workspace/.build/wine"
export TMPDIR="$state/tmp/" WINEPREFIX="$state/prefix"
export WINEARCH=win64 WINEDEBUG=-all MVK_CONFIG_LOG_LEVEL=0

case "$(uname -s):$(uname -m)" in
  Darwin:arm64) platform=osx-arm64 ;;
  Darwin:x86_64) platform=osx-64 ;;
  Linux:x86_64) platform=linux-64 ;;
  *) echo "Unsupported host: $(uname -s) $(uname -m)" >&2; exit 1 ;;
esac

wine_release=12.0-rc3-4
wine_bin="$state/wine-$wine_release/bin"
wine="$wine_bin/wine"

lock_build() {
  mkdir -p "$state"
  if ! mkdir "$state/lock" 2>/dev/null; then
    echo "Another Wine setup or build is running, or $state/lock was left after an interrupted run." >&2
    echo "If no such process is running, remove that lock directory and retry." >&2
    exit 1
  fi
  trap 'rmdir "$state/lock"' EXIT
}

download() {
  local url="$1" file="$2" expected="$3" actual
  if [[ ! -f "$file" ]]; then
    curl --fail --location --retry 3 "$url" -o "$file.part"
    mv "$file.part" "$file"
  fi
  if command -v shasum >/dev/null 2>&1; then
    actual="$(shasum -a 256 "$file" | cut -d ' ' -f 1)"
  else
    actual="$(sha256sum "$file" | cut -d ' ' -f 1)"
  fi
  if [[ "$actual" != "$expected" ]]; then
    echo "SHA-256 mismatch for $file. Remove the file and retry." >&2
    exit 1
  fi
}
