#!/usr/bin/env bash
set -euo pipefail
source "$(dirname "${BASH_SOURCE[0]}")/common.sh"

if [[ "${1:-}" != "--accept-license" ]] || [[ $# -ne 1 ]]; then
  echo "Review https://visualstudio.microsoft.com/license-terms/ and the Microsoft .NET Framework installer license terms, then run:" >&2
  echo "  bash .wine/setup.sh --accept-license" >&2
  exit 1
fi
lock_build
export HOME="$state/home"
mkdir -p "$HOME" "$TMPDIR" "$state/archives" "$state/tools" "$state/msvc-downloads"

case "$platform" in
  osx-arm64) mamba_hash=488515013ecdeb3756bb81439a58d612866abecd0b3f3bbbc69de5e31a04efff ;;
  osx-64) mamba_hash=0d6a447ffb45a422089b10da0ee284a975e3c511e8445d561ce527626c542324 ;;
  linux-64) mamba_hash=73ffc9f5294c552c6abf3c647a014e3076a19e6dccd01286302e923a1cba9d1d ;;
esac
download "https://github.com/mamba-org/micromamba-releases/releases/download/2.10.0-1/micromamba-$platform" \
  "$state/archives/micromamba" "$mamba_hash"
chmod +x "$state/archives/micromamba"
if [[ ! -f "$state/conda/.ffnx-ready" ]]; then
  if [[ -e "$state/conda" ]]; then
    echo "Incomplete bootstrap environment: $state/conda. Remove it before retrying." >&2
    exit 1
  fi
  MAMBA_ROOT_PREFIX="$state/mamba" "$state/archives/micromamba" create --yes \
    --prefix "$state/conda" --channel conda-forge 'python=3.12' 'msitools=0.106'
  touch "$state/conda/.ffnx-ready"
fi
export PATH="$state/conda/bin:$PATH"

if [[ "$platform" == osx-* ]]; then
  wine_platform=macos
  wine_hash=959b922645439c522b62e0aed2ae3adaefe5e7650c5c76b79f7c766d8e10ae15
else
  wine_platform=linux
  wine_hash=948d46796c5362e590d4c935148e54312f1760658d3271e6cf7a39948ba369cc
fi
wine_dir="${wine_bin%/bin}"
if [[ ! -f "$wine_dir/.ffnx-ready" ]]; then
  if [[ -e "$wine_dir" ]]; then
    echo "Incomplete Wine runtime: $wine_dir. Remove it before retrying." >&2
    exit 1
  fi
  download "https://github.com/julianxhokaxhiu/FFNx-wine/releases/download/$wine_release/wine-${wine_release%-*}-ffnx-$wine_platform-x86_64.tar.xz" \
    "$state/archives/wine-$wine_release-$wine_platform.tar.xz" "$wine_hash"
  mkdir "$wine_dir"
  tar -xJf "$state/archives/wine-$wine_release-$wine_platform.tar.xz" -C "$wine_dir" --strip-components=1
  touch "$wine_dir/.ffnx-ready"
fi

download 'https://codeload.github.com/mstorsjo/msvc-wine/tar.gz/38ecd7f1e1d8a0d247e68e1c35499ae089b4fe02' \
  "$state/archives/msvc-wine.tar.gz" 690cd381b72d0d87dcce4472f2f570b171d16a1b5c40b2c69555dc2cf1fc034b
if [[ ! -f "$state/msvc-wine/.ffnx-ready" ]]; then
  if [[ -e "$state/msvc-wine" ]]; then
    echo "Incomplete MSVC bootstrap: $state/msvc-wine. Remove it before retrying." >&2
    exit 1
  fi
  mkdir "$state/msvc-wine"
  tar -xzf "$state/archives/msvc-wine.tar.gz" --strip-components=1 -C "$state/msvc-wine"
  touch "$state/msvc-wine/.ffnx-ready"
fi
if [[ ! -f "$state/msvc/.ffnx-ready" ]]; then
  if [[ -e "$state/msvc" ]]; then
    echo "Incomplete MSVC installation: $state/msvc. Remove it before retrying." >&2
    exit 1
  fi
  if [[ -e "$state/msvc-manifest" ]]; then
    echo "Incomplete MSVC manifest: $state/msvc-manifest. Remove it before retrying." >&2
    exit 1
  fi
  msvc_component="$(python -c '
import json, re, sys
with open(sys.argv[1], encoding="utf-8-sig") as file:
    components = json.load(file)["components"]
matches = [component for component in components if re.fullmatch(
    r"Microsoft\.VisualStudio\.Component\.VC\.(?:Tools|[0-9.]+(?:\.Tools)?)\.x86\.x64",
    component, re.IGNORECASE)]
if len(matches) != 1 or matches[0].lower() != "microsoft.visualstudio.component.vc.tools.x86.x64":
    sys.exit("Wine setup requires the versionless x86/x64 MSVC component in .vsconfig")
print(matches[0])
' "$workspace/.vsconfig")"
  mkdir "$state/msvc-manifest"
  (
    cd "$state/msvc-manifest"
    python "$state/msvc-wine/vsdownload.py" --accept-license --cache "$state/msvc-downloads" \
      --dest "$state/msvc" --architecture x86 x64 --host-arch x64 --save-manifest \
      --with-default --with-msbuild --with-llvm yes "$msvc_component"
  )
  manifests=("$state/msvc-manifest/"*.manifest)
  if [[ ${#manifests[@]} -ne 1 || ! -f "${manifests[0]}" ]]; then
    echo "Expected exactly one Visual Studio installer manifest in $state/msvc-manifest." >&2
    exit 1
  fi
  vs_build_version="$(python -c '
import json, re, sys
with open(sys.argv[1], encoding="utf-8-sig") as file:
    version = json.load(file)["info"]["buildVersion"]
if not re.fullmatch(r"[0-9]+(?:\.[0-9]+){3}", version):
    sys.exit("Invalid Visual Studio build version in installer manifest")
print(version)
' "${manifests[0]}")"
  bash "$state/msvc-wine/install.sh" "$state/msvc"
  printf '%s\n' "$vs_build_version" > "$state/msvc/.vs-build-version"
  touch "$state/msvc/.ffnx-ready"
fi

install_zip() {
  local name="$1" url="$2" hash="$3"
  if [[ ! -f "$state/tools/$name/.ffnx-ready" ]]; then
    if [[ -e "$state/tools/$name" ]]; then
      echo "Incomplete tool installation: $state/tools/$name. Remove it before retrying." >&2
      exit 1
    fi
    download "$url" "$state/archives/$name.zip" "$hash"
    mkdir "$state/tools/$name"
    unzip -q "$state/archives/$name.zip" -d "$state/tools/$name"
    touch "$state/tools/$name/.ffnx-ready"
  fi
}
install_zip cmake 'https://github.com/Kitware/CMake/releases/download/v4.4.3/cmake-4.4.3-windows-x86_64.zip' \
  4d52ebab7193a698651639ed80d8d04fd903358843572cf44c7fd234cb7c26ab
install_zip ninja 'https://github.com/ninja-build/ninja/releases/download/v1.13.2/ninja-win.zip' \
  07fc8261b42b20e71d1720b39068c2e14ffcee6396b76fb7a795fb460b78dc65
install_zip powershell 'https://github.com/PowerShell/PowerShell/releases/download/v7.6.6/PowerShell-7.6.6-win-x64.zip' \
  02fe458be20493fbdf43f61ea20610b811ee6c738ab1676c61b9cfcd1a33c860
install_zip git 'https://github.com/git-for-windows/git/releases/download/v2.52.0.windows.1/MinGit-2.52.0-64-bit.zip' \
  f42a561840627747ad48e6ece05a14093292d31f3393a401a7f7c780ee7695c2

if [[ ! -f "$state/prefix/.ffnx-ready" ]]; then
  if [[ -e "$state/prefix" ]]; then
    echo "Incomplete Wine prefix: $state/prefix. Remove it before retrying." >&2
    exit 1
  fi
  WINEDLLOVERRIDES=mscoree,mshtml=d "$wine" wineboot -u
  ln -s "$state" "$WINEPREFIX/dosdevices/r:"
  "$wine" reg add 'HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots' /v KitsRoot10 /t REG_SZ /d 'R:\msvc\Windows Kits\10\' /f
  "$wine" reg add 'HKLM\SOFTWARE\Microsoft\Microsoft SDKs\Windows\v10.0' /v InstallationFolder /t REG_SZ /d 'R:\msvc\Windows Kits\10\' /f
  source "$state/msvc/bin/x86/msvcenv.sh"
  redist_version="$(tr -d '\r\n' < "$state/msvc/VC/Auxiliary/Build/Microsoft.VCRedistVersion.default.txt")"
  redist="$state/msvc/VC/Redist/MSVC/$redist_version"
  for arch in x64 x86; do
    if [[ "$arch" == x64 ]]; then target="$WINEPREFIX/drive_c/windows/system32"; else target="$WINEPREFIX/drive_c/windows/syswow64"; fi
    cp "$redist/$arch/Microsoft.VC145.CRT/"*.dll "$target/"
    cp "$redist/debug_nonredist/$arch/Microsoft.VC145.DebugCRT/"*.dll "$target/"
    cp "$state/msvc/Windows Kits/10/bin/$SDKVER/$arch/ucrt/ucrtbased.dll" "$target/"
  done
  touch "$state/prefix/.ffnx-ready"
  printf '%s\n' "$wine_release" > "$WINEPREFIX/.ffnx-wine-release"
fi

if [[ ! -f "$WINEPREFIX/.ffnx-wine-release" ]] || [[ "$(< "$WINEPREFIX/.ffnx-wine-release")" != "$wine_release" ]]; then
  # Prefix updates register Wine DLLs; native .NET can display a blocking dialog.
  WINEDLLOVERRIDES=mscoree,mshtml=d "$wine" wineboot -u
  printf '%s\n' "$wine_release" > "$WINEPREFIX/.ffnx-wine-release"
fi

if [[ ! -f "$WINEPREFIX/.ffnx-dotnet-ready" ]]; then
  download 'https://raw.githubusercontent.com/Winetricks/winetricks/cee3f9a8dccb085f0a432dfa27fc5a20064f2700/src/winetricks' \
    "$state/tools/winetricks" 508fa60f5b6be2e93d7567920d10a2ac9cc3660d3f9950370f5ff15713c030a1
  PATH="$wine_bin:$PATH" WINE="$wine_bin/wine" WINESERVER="$wine_bin/wineserver" \
    bash "$state/tools/winetricks" --unattended dotnet48 win10
  for arch in Framework Framework64; do
    if [[ ! -f "$WINEPREFIX/drive_c/windows/Microsoft.NET/$arch/v4.0.30319/clr.dll" ]]; then
      echo "Microsoft .NET Framework installation is incomplete ($arch). Rerun setup." >&2
      exit 1
    fi
  done
  touch "$WINEPREFIX/.ffnx-dotnet-ready"
fi

# Wine's built-in HLSL compiler lacks intrinsics that the shaders use.
d3d="$state/msvc/Windows Kits/10/Redist/D3D"
cp "$d3d/x64/d3dcompiler_47.dll" "$WINEPREFIX/drive_c/windows/system32/"
cp "$d3d/x86/d3dcompiler_47.dll" "$WINEPREFIX/drive_c/windows/syswow64/"
"$wine" reg add 'HKCU\Software\Wine\DllOverrides' /v d3dcompiler_47 /d native /f

if [[ ! -f "$workspace/vcpkg/scripts/buildsystems/vcpkg.cmake" ]]; then
  echo "Initialize submodules: git submodule update --init --recursive" >&2
  exit 1
fi
if [[ ! -f "$workspace/vcpkg/vcpkg.exe" ]]; then
  tag="$(sed -n 's/^VCPKG_TOOL_RELEASE_TAG=//p' "$workspace/vcpkg/scripts/vcpkg-tool-metadata.txt")"
  if [[ -z "$tag" ]]; then echo "Missing vcpkg tool release tag." >&2; exit 1; fi
  curl --fail --location --retry 3 "https://github.com/microsoft/vcpkg-tool/releases/download/$tag/vcpkg.exe" -o "$state/vcpkg.exe.part"
  mv "$state/vcpkg.exe.part" "$workspace/vcpkg/vcpkg.exe"
fi
echo "Wine build environment ready."
