# LeMaster

**LeMaster** is an analog-modeled tube stereo master compressor presented as a vintage two-channel hardware unit. Each channel has its own Threshold, Ratio, Attack, Release, Makeup, Mix and Output controls, plus a true-bypass switch; Stereo Link locks the compression action of both channels together for cohesive mixes. A warm, asymmetric tube stage runs at 4× oversampling so that even gentle gain reduction adds thickness and harmonics.

![LeMaster panel](docs/screenshot.png)

## Highlights

- **Two fully independent channels**: seven rotary controls per channel — Threshold, Ratio, Attack, Release, Makeup, Mix and Output (14 knobs in total).
- **Per-channel true bypass**: click the big illuminated lamp button or flip the matching metal toggle in the centre. Bypass crossfades to a time-aligned clean path, so it is completely transparent and click-free.
- **Stereo Link**: the stronger of the two channels' gain-reduction requests is shared by both active channels. Switch it off for dual-mono operation.
- **Warm tube colour**: a feed-forward soft-knee compressor feeds an asymmetric tube saturation stage oversampled 4×, followed by a 10 Hz DC blocker and an output trim.
- **Parallel Mix**: blend the compressed, makeup-amplified signal with the dry input for parallel (New York) compression.
- **Two illuminated analog meters**: Gain Reduction (0 to 10 dB) and Output Level (−30 to +6 dBFS), each with separate black (left) and red (right) needles and smoothed ballistics.
- **Tactile interface**: hand-finished 3D knobs, bat-handle toggles, glowing lamp buttons and pilot LEDs over the photographic panel, with hover readouts and live tooltips.
- **Resizable, fixed-aspect editor** that scales the complete panel artwork and controls as one piece.
- **Automatable parameters and full DAW session recall** for all 14 continuous controls and 3 switches.

## Quick start

1. Load **LeMaster** on a stereo master, bus or instrument track (VST3, AU on macOS, or the Standalone application).
2. Set **Threshold** below the peaks you want to control and choose a **Ratio**. Watch the left **GR** meter: the needles move left as gain reduction increases.
3. Adjust **Attack** and **Release** to taste. **Attack** sets how quickly the compressor clamps down; **Release** sets how quickly it lets go.
4. Use **Makeup** to restore level lost to compression, then set **Output** to trim the final level. Watch the **Output** meter and keep peaks below the red overload arc (0 dBFS and above).
5. For stereo programme material, leave **Stereo Link** engaged (the lamp is lit and the small link LED glows). Disengage it to set each channel independently.
6. Click either **Bypass** lamp button (or its toggle) to compare a channel with the untouched input. Use **Mix** below 100 % to blend parallel compression.

The full control reference, signal flow and meter details are in the **[user manual](docs/MANUAL.md)**.

## Controls at a glance

| Control | Range | Default | Notes |
| --- | --- | --- | --- |
| Threshold | −28 … +4 dB | −12 dB | Soft knee, 6 dB wide |
| Ratio | 1.5:1 … 10:1 | 3:1 | Skewed so 3:1 sits at 12 o'clock |
| Attack | 0.1 … 500 ms | 10 ms | Skewed around 10 ms |
| Release | 5 … 500 ms | 100 ms | Skewed around 100 ms |
| Makeup | −18 … +18 dB | 0 dB | Applied before the tube stage and Mix |
| Mix | 0 … 100 % | 100 % | Dry/wet blend (parallel compression) |
| Output | −24 … +6 dB | 0 dB | Final level trim after the tube stage |
| Bypass L / R | Active / Bypassed | Active | Per channel; lamp button and outer toggle act in parallel |
| Stereo Link | Linked / Unlinked | Linked | Lamp button in the centre |

Meters: **GR** reads 0 dB of gain reduction at the right of the scale to 10 dB at the left (red from 6.5 dB); **Output** reads −30 dBFS to +6 dBFS (red from 0 dBFS). The black needle shows the left channel, the red needle the right channel. See the [manual](docs/MANUAL.md#meters) for ballistic details.

## Plug-in formats

| Platform | Formats |
| --- | --- |
| Linux | VST3, Standalone, optional LV2 |
| macOS | VST3, AU effect, Standalone |
| Windows | VST3, Standalone |

LeMaster is a stereo-in, stereo-out `Fx` effect. All parameters are exposed to the host for automation, and the full state (all controls and switches) is saved with the session. The small processing latency introduced by the 4× oversampler is reported to the host, so plug-in delay compensation keeps the channels phase aligned.

## Building

CMake uses a local JUCE 9.0.7 checkout from `JUCE_DIR`, `~/JUCE` (or `%USERPROFILE%\JUCE` on Windows) when present; otherwise it fetches JUCE 9.0.7 automatically.

```sh
cmake --preset linux-ninja
cmake --build --preset linux-ninja --parallel
ctest --preset linux-ninja --output-on-failure
```

Or, without presets:

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

Detailed, platform-specific instructions are in **[docs/BUILDING.md](docs/BUILDING.md)**, including macOS universal builds, Windows Ninja/MSVC and Visual Studio builds, and Linux notes. Helper scripts are in `Scripts/`:

```sh
./Scripts/build-linux.sh
./Scripts/build-macos.sh                 # macOS
.\Scripts\build-windows.ps1              # Windows PowerShell
```

Named configure/build/test presets are provided in `CMakePresets.json`: `dev` (Debug with preview renderer and tests), `linux-ninja`, `linux-lv2`, `macos-ninja`, `macos-universal`, `windows-ninja`, `windows-ninja-dev` and `windows-vs2022`.

Useful CMake options:

| Option | Default | Purpose |
| --- | --- | --- |
| `LEMASTER_BUILD_TESTS` | `ON` | Build the DSP, processor and editor test suite |
| `LEMASTER_BUILD_PREVIEW` | `OFF` | Build the off-screen interface renderer |
| `LEMASTER_ENABLE_LV2` | `OFF` | Add LV2 on Linux |
| `JUCE_DIR` | empty | Use a local JUCE source tree instead of downloading it |

## Development layout

```text
Assets/                 Panel photograph, oncTom artwork, and open-licensed typefaces
Source/                 Processor, parameters, version header and editor
Source/dsp/             Real-time compressor and tube-stage engine
Source/ui/              Theme, knobs, switches, lamp buttons, LEDs, meters, main panel
Tests/                  DSP, processor, state and editor rendering tests
Tools/                  Off-screen interface renderer (PreviewRender)
Scripts/                Platform build helper scripts
docs/                   User manual, build guide, and screenshots
.github/workflows/      Linux, macOS and Windows CI (build, test, upload artefacts)
```

The real-time engine is independent of the editor. Audio-thread parameter reads use cached atomic pointers into the `AudioProcessorValueTreeState`, gain changes are smoothed, and meter values reach the GUI through relaxed atomics. The editor is authored on a fixed 1493 × 640 design canvas; the whole panel is scaled as one piece, so artwork, controls, meters and branding stay locked together at any window size.

To render the panel without opening a window (for screenshots or visual checks):

```sh
cmake --preset dev
cmake --build --preset dev --target LeMasterPreview --parallel
./build/dev/LeMasterPreview_artefacts/Debug/LeMasterPreview docs/screenshot.png
```

The renderer accepts `LeMasterPreview [output.png] [scale] [options]`, where scale is 0.5–2.0 and the options are `--silence`, `--bypass-left`, `--bypass-right`, `--unlinked`, and `--hover "<Control> <L|R>"` to force a knob's value readout for the shot. With a multi-configuration generator, pass `--config Release` and look under `LeMasterPreview_artefacts/Release/`.

### Tests

`LeMasterTests` (run through `ctest`) exercises:

- bus layout, metadata and editor placement;
- every parameter's range, default, formatting, monotonicity and automation round-trip;
- the soft-knee static curve;
- compression, metering and makeup gain;
- attack and release timing;
- per-channel true bypass (including level and phase-aligned clean path);
- stereo link and bypass interaction;
- parallel mix and output trim;
- processor audio flow and full state round-trip;
- extreme-signal stability (very hot noise bursts, silence in/silence out, worst-case gain-reduction clamping);
- editor layout, pixel-rendered panel and branding, meter ballistics and indicator LEDs.

On a headless Linux machine, run the tests under a virtual display (for example `xvfb-run -a ctest --preset linux-ninja --output-on-failure`).

## Licence and dependencies

Project source is available under the [MIT licence](LICENSE). The included typefaces are distributed under the [SIL Open Font Licence](Assets/fonts/OFL-Barlow.txt) (Barlow Condensed) and the [SIL Open Font Licence](Assets/fonts/OFL-CormorantGaramond.txt) (Cormorant Garamond). JUCE is fetched as a build dependency and remains subject to its own licensing terms; it is not copied into this repository. The panel artwork and oncTom marks are part of this project and are not from, or endorsed by, any hardware manufacturer.
