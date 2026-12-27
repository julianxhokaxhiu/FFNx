prepare_build() {
if [[ ! -f "$workspace/vcpkg/scripts/buildsystems/vcpkg.cmake" ]]; then
  echo "Initialize submodules: git submodule update --init --recursive" >&2
  exit 1
fi
if [[ ! -f "$workspace/vcpkg/vcpkg.exe" ]]; then
  echo "Run bash .wine/setup.sh --accept-license to prepare vcpkg." >&2
  exit 1
fi
if [[ "$(readlink "$WINEPREFIX/dosdevices/r:")" != "$state" ]]; then
  echo "The Wine drive mapping does not point to this checkout. Reinitialize the Wine prefix." >&2
  exit 1
fi
if [[ -L "$WINEPREFIX/dosdevices/s:" ]]; then
  if [[ "$(readlink "$WINEPREFIX/dosdevices/s:")" != "$workspace" ]]; then
    echo "The Wine source drive does not point to this checkout." >&2
    exit 1
  fi
elif [[ -e "$WINEPREFIX/dosdevices/s:" ]]; then
  echo "The Wine source drive is already in use." >&2
  exit 1
else
  ln -s "$workspace" "$WINEPREFIX/dosdevices/s:"
fi

source "$state/msvc/bin/x86/msvcenv.sh"
prefix="Z:${state//\//\\}"
export INCLUDE="${INCLUDE//$prefix/R:}" LIB="${LIB//$prefix/R:}" LIBPATH="${LIBPATH//$prefix/R:}"
export VCPKG_VISUAL_STUDIO_PATH='R:\msvc' VS180COMNTOOLS='R:\msvc\Common7\Tools\'
export FFNX_VS_INSTANCE="R:/msvc,version=$(< "$state/msvc/.vs-build-version")"
export VCPKG_KEEP_ENV_VARS="${VCPKG_KEEP_ENV_VARS:+$VCPKG_KEEP_ENV_VARS;}PATH;WINEPREFIX;WINEARCH;WINEDEBUG;WINEPATH;WINEDLLOVERRIDES;TMPDIR;VS180COMNTOOLS"
export WINEPATH="R:\\msvc\\VC\\Tools\\MSVC\\$MSVCVER\\bin\\Hostx64\\x86;R:\\msvc\\Windows Kits\\10\\bin\\$SDKVER\\x64;R:\\msvc\\VC\\Tools\\MSVC\\$MSVCVER\\bin\\Hostx64\\x64;R:\\tools\\powershell;R:\\tools\\git\\cmd;R:\\tools\\cmake\\cmake-4.4.3-windows-x86_64\\bin;R:\\tools\\ninja;R:\\msvc\\VC\\Tools\\Llvm\\x64\\bin"
}
