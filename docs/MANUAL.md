# LeMaster user manual

**LeMaster** is an analog-modeled tube stereo master compressor. It is a stereo-in, stereo-out effect: place it on a stereo track, bus or master output and it processes the left and right channels through two matching compressor channels with an optional Stereo Link. The interface is laid out like the two-channel hardware it is modelled on, with the left channel on the left of the panel and the right channel on the right.

## Signal flow

Each channel is processed in this order:

1. **Peak detector.** The input is rectified and tracked by a peak follower with a very short (1.5 ms) decay, so fast transients are seen accurately.
2. **Soft-knee gain computer.** The detected level is compared with **Threshold**, and the gain reduction needed to satisfy **Ratio** is computed on a 6 dB-wide soft knee. Below the knee the signal is untouched; inside the knee gain reduction eases in; above it, the slope is `1 − 1/Ratio`.
3. **Attack / Release smoothing.** The gain-reduction request is smoothed with separate attack and release time constants. Attack is used while the request is increasing, release while it is falling.
4. **Stereo Link.** When Stereo Link is engaged and both channels are active, the larger of the two channels' smoothed gain-reduction values is applied to both channels. Each channel still has its own detector, threshold, ratio and timing controls driving its request; link simply shares the stronger reduction. When Stereo Link is off, or when either channel is bypassed, each channel uses its own gain reduction.
5. **Gain reduction, Makeup and Mix.** The gain reduction is applied, then **Makeup** gain, then **Mix** blends the dry input with the compressed, makeup-amplified signal (`Mix = 0 %` is dry, `Mix = 100 %` is fully compressed).
6. **Tube stage.** The blended signal enters an asymmetric soft-saturation stage (normalised `tanh` waveshaper with a small bias for even harmonics) running at **4× oversampling** to keep aliasing low. A 10 Hz DC blocker removes the offset created by the asymmetry.
7. **Output trim.** **Output** sets the final level after the tube stage.
8. **Bypass crossfade.** When the channel is bypassed, the output crossfades over 15 ms to the untouched input, which is passed through an identical oversampling path so that it stays time- and phase-aligned with the wet path. The bypassed channel reports zero gain reduction.

Gain parameters, Mix, Output and the bypass crossfade are smoothed over 15 ms so that automation and fast clicks do not produce zipper noise.

Because the tube stage runs at 4× oversampling, LeMaster adds a small processing latency. This is reported to the host automatically so that plug-in delay compensation keeps the track aligned with the rest of the session. The dry path used for the bypass crossfade passes through its own identical oversampler, so the clean signal is aligned as well.

### Stereo Link in detail

- **Linked (default):** both channels compress together using the stronger gain-reduction request. This keeps the stereo image stable when one side is louder than the other.
- **Unlinked:** each channel compresses purely on its own detector and controls, like two mono compressors in one box.
- **Bypass interaction:** if either channel is bypassed while Stereo Link is engaged, linking is suspended; the active channel compresses using its own detector and the bypassed channel passes clean audio.

## Front-panel controls

There are seven rotary knobs per channel. The left channel occupies the left group and the right channel mirrors it on the right.

| Control | Range | Default | Step | Behaviour |
| --- | --- | --- | --- | --- |
| **Threshold** | −28 dB … +4 dB | −12 dB | 0.1 dB | Level at which compression begins; the 6 dB knee straddles this value |
| **Ratio** | 1.5:1 … 10:1 | 3:1 | 0.05 | How strongly signal above the knee is compressed. Skewed so 3:1 sits at 12 o'clock |
| **Attack** | 0.1 ms … 500 ms | 10 ms | 0.01 ms | Time constant for gain reduction to build. Skewed around 10 ms |
| **Release** | 5 ms … 500 ms | 100 ms | 0.1 ms | Time constant for gain reduction to recover. Skewed around 100 ms |
| **Makeup** | −18 dB … +18 dB | 0 dB | 0.1 dB | Gain applied after compression and before the tube stage and Mix |
| **Mix** | 0 % … 100 % | 100 % | 0.1 % | Dry/wet blend. Below 100 % gives parallel compression |
| **Output** | −24 dB … +6 dB | 0 dB | 0.1 dB | Final output trim after the tube stage |

All fourteen knob parameters are exposed to the host as `Threshold L`, `Ratio L`, `Attack L`, `Release L`, `Makeup L`, `Mix L`, `Output L`, and the matching `… R` parameters.

### Working with the knobs

- **Drag** a knob up or down to change its value (the drag is relative: a vertical drag over roughly 220 pixels covers the whole range).
- Use the **mouse wheel** over a knob, or focus it with **Tab** and use the **arrow keys** (each press moves by the knob's step size).
- **Double-click** a knob to return it to its default value.
- While hovering, dragging or focused, the knob shows a brass ring and a small read-out pill below it with the current value (for example `-12.0 dB`, `3.0:1`, `15.0 ms`, `100 %`). The tooltip shows the control name and value, such as `Threshold L: -12.0 dB`.
- A thin amber arc runs from the minimum position to the current value, and the ivory pointer marks the current setting.

### Switches and indicators

The centre of the panel carries the bypass and link controls, matching the two-channel hardware layout:

| Control | What it does | Visual feedback |
| --- | --- | --- |
| **Bypass L** toggle (far left) and **Bypass L** lamp button (left of centre) | Toggle left-channel true bypass | The left lamp button glows warm ivory while the channel is active and goes dark when bypassed. The outer toggle lever points up when active and down when bypassed. The small amber LED above the left toggle lights when the left channel is bypassed |
| **Stereo Link** lamp button (centre, with a small LED to its right) | Engages or disengages stereo linking | The lamp button glows while linked and is dark when unlinked. The small link LED beside it glows while linked |
| **Bypass R** toggle (far right) and **Bypass R** lamp button (right of centre) | Toggle right-channel true bypass | The right lamp button glows while the channel is active and goes dark when bypassed. The outer toggle lever points up when active and down when bypassed. The small red LED above the right toggle lights when the right channel is bypassed |

The toggle and the lamp button for the same channel control the **same** bypass parameter, so flipping either one updates the other. They are also exposed to the host as `Bypass L`, `Bypass R` and `Stereo Link` (0 = off/active, 1 = on/bypassed or linked).

![LeMaster with the left channel bypassed and Stereo Link disengaged](screenshot-bypass.png)

*Left channel bypassed and Stereo Link disengaged: the left toggle lever points down and its amber LED is lit, the left and Stereo Link lamps are dark, the link LED is off, and the left channel's black GR needle rests at 0 dB while the right channel keeps compressing.*

## Meters

Two illuminated analog panel meters sit at the top centre of the panel between the wordmark and the control sections. Both meters show **two needles**: the **black needle** tracks the left channel and the **red needle** tracks the right channel.

### Gain Reduction meter (left)

- Scale: **0 dB** at the right end of the arc to **10 dB** at the left end, with a tick every 0.5 dB, major ticks and labels at each whole dB, and the 7–10 dB labels printed in red.
- Reading: the gain reduction is shown as a positive number of dB; when no compression is happening the needles rest at 0 dB on the right.
- A **red arc** covers 6.5 dB to 10 dB to flag heavy gain reduction.
- The reading is the peak gain reduction applied in the most recent audio block, clamped at 10 dB on the display (even if the internal reduction is larger). A bypassed channel reads 0 dB.

### Output Level meter (right)

- Scale: **−30 dBFS** at the left end to **+6 dBFS** at the right end, with a tick every 1 dB and labelled marks at −30, −24, −18, −12, −6, −3, 0, +3 and +6 dBFS (major ticks every 3 dB).
- Reading: the **peak** output level in the most recent audio block, after Makeup, Mix, the tube stage and Output trim, and after the bypass crossfade.
- A **red arc** covers 0 dBFS to +6 dBFS; labels at +3 and +6 are printed in red. Peaks approaching or above 0 dBFS are a warning that the next stage may clip.

### Ballistics

Both meters are updated at 30 Hz and smoothed independently of the audio detector so they move like a real moving-coil movement.

| Aspect | Value |
| --- | --- |
| Needle rise time constant | 0.045 s (45 ms) |
| Needle fall time constant | 0.33 s (330 ms) |
| Update rate | 30 Hz |
| Angle range | ±46° around vertical |
| Display clamps | GR: 0 … 10 dB; Output: −30 … +6 dBFS |

The smoothing means needle excursions are quick to rise and slow to fall, which makes short transients readable. The audio itself is not affected by the meter ballistics.

## Practical tips

- **Gentle mastering glue:** Threshold around −12 to −10 dB, Ratio around 2:1 to 3:1, Attack 10–30 ms, Release 100–300 ms, Stereo Link on, and 1–3 dB of Makeup. Aim for 1–3 dB of gain reduction on the loudest passages.
- **Parallel / New York compression:** set Ratio 4:1 or higher, Threshold low enough for 6–12 dB of gain reduction, Makeup to taste, and lower **Mix** to 30–60 % to keep transients and dynamics from the dry signal. Note that the blended signal still passes through the tube stage and Output trim, so the dry portion keeps a touch of warmth even at low Mix settings.
- **Linked stereo:** the left and right GR needles move together to the stronger channel's request. This is the normal setting for mixes, drum buses and stereo instruments.
- **Dual mono:** unlink the channels to use different settings for two mono sources or to let one channel sit still while the other compresses (for example, bass on the left, vocal on the right).
- **A/B comparison:** flip a channel's bypass toggle or click its lamp button. The crossfade is 15 ms, so it is safe to click while audio is playing. The bypassed channel's GR needle returns to 0 and the small channel LED lights.
- **Resizing:** drag the bottom-right corner of the editor. The panel opens at 1120 × 480 and scales between 896 × 384 (60 %) and 2240 × 960 (150 %) with a fixed aspect ratio, so everything on the panel, including the meters and branding, scales together.

## Host integration

- LeMaster is a stereo-only effect (stereo in, stereo out). Other bus layouts are rejected by `isBusesLayoutSupported`.
- No MIDI input or output is used.
- All 17 parameters (14 continuous controls, Bypass L, Bypass R, Stereo Link) are automatable. Parameter values are rounded to the steps listed above by the host automation system.
- The complete parameter state is stored in the host project via standard plug-in state. LeMaster has a single program, `Default`, whose settings are the defaults listed in the tables above.
- The editor can be closed and reopened without affecting audio; the engine continues to run headless when the editor is closed.
- The plug-in reports a 0.05 s tail length in addition to its oversampling latency.

## Formats and requirements

| Platform | Formats |
| --- | --- |
| Linux | VST3, Standalone, optional LV2 (`LEMASTER_ENABLE_LV2=ON`) |
| macOS | VST3, AU effect, Standalone (macOS 11 or newer) |
| Windows | VST3, Standalone (x64) |

Plug-ins are built into the project's build folder and are not installed into system folders automatically. Copy the VST3/AU/LV2 bundle to your plug-in folder, or run the Standalone application directly. See [BUILDING.md](BUILDING.md) for build and installation paths on each platform.
