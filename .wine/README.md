# macOS and Linux build requirements

The Wine build environment produces Windows binaries. It requires:

- Git, Bash, curl, tar, gzip, unzip, and standard shell utilities, including `sed`, `readlink`, and either `shasum` or `sha256sum`.
- An internet connection and sufficient disk space for the toolchain, downloads, dependencies, and build output.
- An executable filesystem for the checkout and `.build` directory.

The setup script downloads Wine, Windows build tools, CMake, Python, and vcpkg, and installs Microsoft .NET Framework 4.8 inside the Wine prefix using a pinned Winetricks script. It also replaces Wine's Direct3D shader compiler with the one from the Windows SDK. They do not need to be installed separately on the host.

Wine comes from the pinned [FFNx-wine release](https://github.com/julianxhokaxhiu/FFNx-wine/releases/tag/12.0-rc3-4), with SHA-256 verification. To update it, change `wine_release` in [common.sh](common.sh) and both checksums in [setup.sh](setup.sh), then rerun setup.

Setup updates existing Wine prefixes without reinstalling the toolchain or rebuilding dependencies.

Running setup accepts the license terms of the Visual Studio and Microsoft .NET Framework installers.

The build tree uses `.build`, matching Windows: generated projects, dependencies, and formatter tools are kept there, with output in `.build/bin`. Only the Wine runtime, prefix, and bootstrapped toolchain are kept in `.build/wine`. The build formats the checkout.

Set `VCPKG_MAX_CONCURRENCY` and `CMAKE_BUILD_PARALLEL_LEVEL` to limit parallel compilation.

vcpkg uses its standard Windows binary cache inside the Wine prefix (`%LOCALAPPDATA%\vcpkg\archives`). No custom binary-cache location is configured.

## macOS

- Apple Silicon requires [Rosetta](https://support.apple.com/en-us/102527). Install it if needed:
  ```sh
  softwareupdate --install-rosetta
  ```
- Xcode Command Line Tools are required. They provide Git:
  ```sh
  xcode-select --install
  ```

When SummonKit's 7th Heaven or Junction VIII has a configured game executable, CMake also deploys the build to that game's directory, preserving its `FFNx.toml`. Reconfigure after changing the game location.

## Linux

- An x86-64 Linux system compatible with Ubuntu 24.04 is required. The Linux build environment is experimental.
- Install the host tools using your distribution's package manager:

  **Debian and Ubuntu:**
  ```sh
  sudo apt install bash ca-certificates coreutils curl git gzip sed tar unzip xz-utils libfreetype6 libgnutls30t64 libx11-6 libxcomposite1 libxcursor1 libxext6 libxfixes3 libxi6 libxinerama1 libxrandr2 libxrender1
  ```

  **Fedora, RHEL, Rocky Linux, and AlmaLinux:**
  ```sh
  sudo dnf install bash ca-certificates coreutils curl git gzip sed tar unzip xz freetype gnutls libX11 libXcomposite libXcursor libXext libXfixes libXi libXinerama libXrandr libXrender
  ```

  **Arch Linux and Manjaro:**
  ```sh
  sudo pacman -S --needed bash ca-certificates coreutils curl git gzip sed tar unzip xz freetype2 gnutls libx11 libxcomposite libxcursor libxext libxfixes libxi libxinerama libxrandr libxrender
  ```

  **openSUSE:**
  ```sh
  sudo zypper install bash ca-certificates coreutils curl git gzip sed tar unzip xz libfreetype6 libgnutls30 libX11-6 libXcomposite1 libXcursor1 libXext6 libXfixes3 libXi6 libXinerama1 libXrandr2 libXrender1
  ```
