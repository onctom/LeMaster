# Building LeMaster

## Common requirements

- A C++20 compiler.
- CMake **3.22 or newer**.
- Git, if CMake needs to fetch JUCE.
- JUCE **9.0.7**. CMake uses `JUCE_DIR` when set, then a local `~/JUCE` (or `%USERPROFILE%\JUCE` on Windows) checkout, and otherwise downloads JUCE automatically.

The default build enables VST3, Standalone, and the tests. macOS also builds AU; Linux can optionally add LV2. Plug-ins are **not** copied into system folders automatically; this keeps builds reproducible and avoids administrator permissions.

To use a local JUCE checkout in any of the commands below, add:

```sh
-DJUCE_DIR=/absolute/path/to/JUCE
```

LeMaster's VST3 build is a normal `Fx` plug-in with stereo audio input and output and the `Fx|Dynamics` category. The macOS AU build is an effect (`aufx`) with manufacturer code `Onct` and plug-in code `Lmst`. The plug-in reports only stereo-to-stereo bus layouts.

---

## macOS

### 1. Install tools

Install **Xcode** and its command-line tools. CMake and Ninja are available from Homebrew:

```sh
xcode-select --install
brew install cmake ninja
```

The project targets macOS 11 or newer. The `macos-universal` preset builds `arm64;x86_64` with the Xcode generator; the CMake default architecture list is also `arm64;x86_64`. For a faster local build, select only your machine's architecture as shown below.

### 2A. Native build with Ninja

Apple Silicon:

```sh
./Scripts/build-macos.sh macos-ninja
```

Or manually:

```sh
cmake --preset macos-ninja
cmake --build --preset macos-ninja --parallel
ctest --preset macos-ninja --output-on-failure
```

For an Intel-only build, configure directly:

```sh
cmake -S . -B build-intel -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_OSX_ARCHITECTURES=x86_64
cmake --build build-intel --parallel
ctest --test-dir build-intel --output-on-failure
```

### 2B. Universal build with Xcode

```sh
./Scripts/build-macos.sh
```

Or manually:

```sh
cmake --preset macos-universal
cmake --build --preset macos-universal --config Release --parallel
ctest --preset macos-universal --output-on-failure
```

You can also open `build/macos-universal/LeMaster.xcodeproj` in Xcode, select the **LeMaster_VST3**, **LeMaster_AU**, or **LeMaster_Standalone** scheme, and build with **Product → Build**.

### 3. Built products

JUCE writes products below `build/<preset>/LeMaster_artefacts/`:

```text
VST3/LeMaster.vst3
AU/LeMaster.component
Standalone/LeMaster.app
```

For Ninja presets with `CMAKE_BUILD_TYPE=Release`, the bundles are under the `Release/` subfolder, for example `build/macos/LeMaster_artefacts/Release/VST3/LeMaster.vst3`. Xcode builds likewise place them under `Release/`.

Copy the desired bundles to your per-user plug-in folders:

```sh
cp -R build/macos-universal/LeMaster_artefacts/Release/VST3/LeMaster.vst3 ~/Library/Audio/Plug-Ins/VST3/
cp -R build/macos-universal/LeMaster_artefacts/Release/AU/LeMaster.component ~/Library/Audio/Plug-Ins/Components/
```

Restart or rescan plug-ins in the DAW afterwards.

The AU target has effect type `aufx`, manufacturer code `Onct`, and plug-in code `Lmst`. It can be inspected with:

```sh
auval -a
auval -v aufx Lmst Onct
```

### 4. Distribution signing

A local, unsigned development build can normally be used on the machine that built it. Public distribution should use a valid Developer ID signature and an appropriately signed/notarized delivery package. Do not use ad-hoc signatures as a substitute for a distribution signature.

---

## Windows

LeMaster builds as a 64-bit VST3 plug-in, a Standalone application, and the test suite using MSVC (Visual Studio 2022 / Build Tools) and CMake. The recommended default workflow is **Ninja + MSVC** from a Visual Studio Developer PowerShell; a Visual Studio 17 2022 solution preset is also available for IDE debugging.

### 1. Install tools

| Tool | Notes |
| --- | --- |
| Visual Studio 2022 or Build Tools 2022 | Install the **Desktop development with C++** workload (MSVC v143 and a Windows 10/11 SDK). |
| CMake 3.22+ | The Visual Studio CMake component or a standalone install is fine. |
| Ninja | Required for the `windows-ninja` and `windows-ninja-dev` presets. Visual Studio's bundled Ninja also works. |
| Git for Windows | Needed only when CMake fetches JUCE. |

Install standalone tools with one of:

```powershell
winget install Kitware.CMake
winget install Ninja-build.Ninja
winget install Git.Git
```

or:

```powershell
choco install cmake ninja git -y
```

Open a new **Developer PowerShell for VS 2022** after installing. Verify the toolchain:

```powershell
cl
cmake --version
ninja --version
```

The helper script can also detect a Visual Studio or Build Tools installation through `vswhere` and enter its x64 developer shell automatically when `cl`, CMake, or Ninja are not already on `PATH`.

### 2. Build with the helper script

From the repository root:

```powershell
# Release build with Ninja + MSVC (VST3 + Standalone + tests) - default
.\Scripts\build-windows.ps1

# Debug build with the preview tool and tests
.\Scripts\build-windows.ps1 -Preset windows-ninja-dev

# Visual Studio 17 2022 solution, Release configuration
.\Scripts\build-windows.ps1 -Preset windows-vs2022

# Point at a JUCE checkout in a custom location
.\Scripts\build-windows.ps1 -Preset windows-ninja -JuceDir C:\JUCE
```

If script execution is disabled on your machine, either run `Set-ExecutionPolicy -Scope Process Bypass` in the current PowerShell session or invoke CMake directly as shown below.

### 3. Build with CMake presets directly

From a **Developer PowerShell for VS 2022**:

```powershell
# Release with Ninja + MSVC (VST3 + Standalone + tests)
cmake --preset windows-ninja
cmake --build --preset windows-ninja --parallel
ctest --preset windows-ninja --output-on-failure

# Debug with preview tool and tests
cmake --preset windows-ninja-dev
cmake --build --preset windows-ninja-dev --parallel
ctest --preset windows-ninja-dev --output-on-failure

# Visual Studio 17 2022 solution
cmake --preset windows-vs2022
cmake --build --preset windows-vs2022 --config Release --parallel
ctest --preset windows-vs2022 --output-on-failure
```

After configuring the `windows-vs2022` preset, open `build\windows\LeMaster.sln` to build and debug in Visual Studio. Choose **Release / x64** and build `LeMaster_VST3`, `LeMaster_Standalone`, or `ALL_BUILD`.

An ARM64 generator can be selected with `-A ARM64` on an ARM64 Windows development machine with the corresponding Visual Studio tools installed. Separate build directories are recommended when switching architectures.

### 4. Built products

Ninja and Visual Studio write products below the preset's build directory:

```text
build\windows-ninja\LeMaster_artefacts\Release\VST3\LeMaster.vst3
build\windows-ninja\LeMaster_artefacts\Release\Standalone\LeMaster.exe
```

For `windows-vs2022`, the paths are below `build\windows\LeMaster_artefacts\Release\...`.

Install VST3 for the current user by copying the whole `LeMaster.vst3` **folder** to:

```text
%LOCALAPPDATA%\Programs\Common\VST3
```

The system-wide location is `C:\Program Files\Common Files\VST3`, but copying there requires suitable administrator permissions. Keep the bundle directory intact; do not copy only its inner DLL. Restart or rescan plug-ins in the DAW.

For public releases, sign the VST3 DLL and Standalone executable with a trusted code-signing certificate. Windows SmartScreen treatment depends on signing and distribution reputation.

### Windows troubleshooting

**`Generator Visual Studio 17 2022 could not find any instance of Visual Studio.`**
The Visual Studio solution generator requires a Visual Studio/MSBuild installation. You do not need that generator to build LeMaster: use the default Ninja workflow (`.\Scripts\build-windows.ps1` or `cmake --preset windows-ninja`). Make sure the **Desktop development with C++** workload is installed in Visual Studio 2022 or Build Tools 2022. The helper script locates Build Tools through `vswhere` and loads its developer environment automatically.

**`cl` is not recognized.**
Open a **Developer PowerShell for VS 2022** (or *x64 Native Tools Command Prompt for VS 2022*) and run the command again. If you only installed Build Tools, use the Developer PowerShell installed with them. Reinstalling with the **Desktop development with C++** workload also provides `cl.exe`.

**`Ninja` was not found.**
Install Ninja (`winget install Ninja-build.Ninja`) and reopen the terminal, or use `.\Scripts\build-windows.ps1 -Preset windows-vs2022`. Visual Studio's bundled Ninja is automatically added to `PATH` by the helper script when present.

**`CMake` was not found.**
Install CMake 3.22 or newer and reopen the terminal, or use the CMake component bundled with Visual Studio.

**CMake fails while downloading JUCE (FetchContent).**
Configure behind a proxy, or clone JUCE locally. The build automatically detects `%USERPROFILE%\JUCE`; alternatively pass `-JuceDir C:\JUCE` to the script or `-DJUCE_DIR=C:\JUCE` to CMake:

```powershell
git clone --branch 9.0.7 --depth 1 https://github.com/juce-framework/JUCE.git "$HOME\JUCE"
```

**`LeMasterTests.exe` fails to start with a missing DLL.**
Run it from a Developer PowerShell so the MSVC runtime is on `PATH`, or run `ctest --preset <preset> --output-on-failure`, which sets the working directory and environment correctly.

**The host does not list the plug-in after copying.**
Make sure the host is 64-bit, the complete `LeMaster.vst3` folder (not just `LeMaster.vst3\Contents\x86_64-win\LeMaster.vst3`) is in the VST3 folder, and the host is rescanning the correct per-user or system-wide VST3 location.

**Builds are slow or antivirus scans every object file.**
Add the `build` folder (and your JUCE checkout) to Windows Defender exclusions for faster iteration.

---

## Linux

### 1. Install tools

Debian/Ubuntu package names:

```sh
sudo apt update
sudo apt install build-essential cmake ninja-build git pkg-config \
  libasound2-dev libfreetype6-dev libfontconfig1-dev \
  libx11-dev libxext-dev libxrandr-dev libxinerama-dev libxcursor-dev \
  libgl1-mesa-dev
```

Package names differ on other distributions. JACK development packages are optional and only needed for JACK support in the Standalone application. The test suite renders the editor (including the full panel, meters and branding) and therefore needs a display; on a headless machine or CI runner install `xvfb` and run tests through `xvfb-run`.

### 2. Build and test

Using the helper script:

```sh
./Scripts/build-linux.sh
```

Or manually with presets or direct CMake commands:

```sh
cmake --preset linux-ninja
cmake --build --preset linux-ninja --parallel
ctest --preset linux-ninja --output-on-failure
# headless: xvfb-run -a ctest --preset linux-ninja --output-on-failure
```

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Add LV2 if desired, either with the `linux-lv2` preset or directly:

```sh
cmake --preset linux-lv2
cmake --build --preset linux-lv2 --parallel
ctest --test-dir build/linux-lv2 --output-on-failure
```

```sh
cmake -S . -B build-lv2 -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DLEMASTER_ENABLE_LV2=ON
cmake --build build-lv2 --parallel
```

### 3. Install

Typical per-user locations are:

```text
~/.vst3/LeMaster.vst3
~/.lv2/LeMaster.lv2
```

Copy the complete bundle directories from `build/linux/LeMaster_artefacts/Release/` when using the `linux-ninja` preset (or `build/LeMaster_artefacts/` for a plain single-config build). The Standalone executable can be run directly from its build directory.

---

## Tests and interface preview

Enable or disable tests at configure time:

```sh
-DLEMASTER_BUILD_TESTS=ON
```

Build the off-screen renderer with:

```sh
-DLEMASTER_BUILD_PREVIEW=ON
```

The `dev` preset already turns the preview renderer and tests on:

```sh
cmake --preset dev
cmake --build --preset dev --target LeMasterPreview --parallel
./build/dev/LeMasterPreview_artefacts/Debug/LeMasterPreview docs/screenshot.png
```

Or configure a standalone release build with the renderer:

```sh
cmake -S . -B build-preview -G Ninja -DCMAKE_BUILD_TYPE=Release -DLEMASTER_BUILD_PREVIEW=ON
cmake --build build-preview --target LeMasterPreview
./build-preview/LeMasterPreview_artefacts/Release/LeMasterPreview docs/screenshot.png
```

For Visual Studio or Xcode, add `--config Release` and look under `build/LeMasterPreview_artefacts/Release/`. The renderer does not open a window.

### Renderer options

```text
LeMasterPreview [output.png] [scale] [--silence] [--bypass-left] [--bypass-right]
                [--unlinked] [--hover "<Control> <L|R>"]
```

- `output.png` — output path (relative to the current directory); defaults to `lemaster-preview.png`.
- `scale` — 0.5 to 2.0; the editor is rendered at 1493 × 640 design pixels multiplied by this factor.
- `--silence` — do not run the demonstration tone (meters rest at their zero positions).
- `--bypass-left`, `--bypass-right` — start with that channel bypassed.
- `--unlinked` — start with Stereo Link disengaged.
- `--hover "Output L"` — force a knob's hover ring and value readout for the shot. Valid names are `Threshold`, `Ratio`, `Attack`, `Release`, `Makeup`, `Mix`, `Output`, each followed by `L` or `R` (matching is case-insensitive).

By default the renderer runs a −9 dBFS, 1 kHz tone through the plug-in at the documentation settings (Threshold −16 dB, Ratio 4:1, Attack 15 ms, Release 150 ms, Makeup +3 dB) so both meters show realistic needle positions. The command needs a working display/OpenGL environment for JUCE's GUI initialisation even though no window is shown.

### Continuous integration

`.github/workflows/build.yml` builds and tests the project on Ubuntu (Ninja, tests under `xvfb-run`), Windows (Ninja + MSVC) and macOS (`macos-universal` / Xcode), caching the fetched JUCE source between runs and uploading the built VST3/AU/Standalone artefacts.

## Reproducible clean builds

Use a new build directory or remove only the generated build tree:

```sh
cmake -S . -B build-clean -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-clean --parallel
```

Build directories are ignored by Git. Source assets, documentation, and tests should always be committed.
