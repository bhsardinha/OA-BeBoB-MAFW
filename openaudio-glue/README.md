# OpenAudio Glue

A spin-off of OpenAudio BeBoB MAFW. Glue gives each M-Audio FireWire interface a second Core Audio **input** device ("FireWire
1814 Glue"). That device carries the same inputs as the interface, already processed by an analog-style chain, so the colour is
printed while you record. It is aimed at the control panel's Console mode: analog console → FW1814 at unity → DAW.

**Status: 1.1.0 (analog calibration, Output, FX buses) is built and passes its host tests on both Macs; not yet run on the interface, not published. The published version is 1.0.2 (the new app icon, installer checks), published 2026-12-15 with OpenAudio BeBoB MAFW 0.7.1; 1.0.0 was published 2026-11-09 with 0.6.0.** For the **FireWire 1814 only**. It runs with two FW1814s: both Glue devices are live; with every stage off the output is bit-identical to
the interface's own inputs; the app's settings reach the device (the user's report of 2026-11-02, and use since). Details: [`docs/STATE.md`](docs/STATE.md).

**Download:** `OpenAudio-Glue-1.0.2-classic.dmg` (macOS 10.13 to 10.15) or `OpenAudio-Glue-1.0.2-modern.dmg` (macOS 11 to 15,
Intel) from the project's [release v0.6.0](https://github.com/bhsardinha/OA-BeBoB-MAFW/releases/tag/v0.6.0). Install the main
package 0.6.0 first and restart; the Glue installer stops if the driver (0.4.0 or later) is missing.

## The chain (per input channel)

```
Transformer → Tube → HP/LP + EQ (4 bands) → Compressor → Desk colour → Tape → Output
                                                                          └→ send → Plate / Echo / Room → six extra channels
```

**Level:** 0 VU = −18 dBFS. The colour stages start to saturate and compress around there and reach their maximum at 0 dBFS. To smash a
source, record it with peaks around −10 dBFS and turn up **Drive**; **Output** then sets how loud it lands in the DAW.

| Stage | Control | Scope |
|---|---|---|
| Transformer, Tube, Tape | Off / Soft / Medium / High / Full | global (all channels of a unit) |
| Desk colour | Off / Neve Medium / Neve High / API Medium / API High / SSL Medium / SSL High | global |
| Drive | 0…+18 dB more into the colour stages, like hotter console gain; the compressor's threshold does not move | global |
| Output | −12…0 dB after the last stage (0 dB to start with), on every channel | global |
| Compressor | threshold (−40…0 dB, 0 = off) and a Source that picks one of five classic compressors and its setting: General, Dst Guitars (SSL G bus), Kick & Toms, Snare (SSL E channel with an expander), Overheads (Fairchild 670), Rooms (Distressor), Bass (1176), Vocals (1176 into LA-2A); no added latency | per channel |
| EQ | low shelf, low-mid, high-mid, high shelf; each band is a dot on an XY graph (frequency, gain); shelves have a fixed slope, the mids proportional Q | per channel |
| HP, LP filters | 24 dB/octave in front of the EQ bands: HP Off / 60 / 120 / 240 Hz, LP Off / 12k / 8k / 5k | per channel |
| Ø | polarity; on by default for a channel named Snare Bottom | per channel |
| ALIGN | drum phase align for channels 1–10, to the sample: snare hits line up the snare mics with the hi-hat and overheads, kick hits line up Kick In with Kick Out; rooms only with each other; toms not touched. Every channel waits for the overheads (up to 10 ms) | per unit |
| ON | off = pass-through, delay-compensated like the processed channels (bit-exact at Output 0 dB) | per channel |
| FX sends | three knobs, Plate, Echo, Room: off to start with, −47.5…+6 dB; double-click switches a send on (−12 dB the first time, then its last level) and off; also from a channel that is off | per channel |
| Stereo link | the even channel follows the odd one; the compressors are linked | per pair |

The tube, desk and tape stages are ports of [Airwindows](https://github.com/airwindows/airwindows) plug-ins (MIT): Tube2, Channel9 and
ToTape9. The transformer, compressor and EQ are this project's own code. Credits are in [`NOTICE.md`](NOTICE.md). Measured
values (presets, THD, delay) are in [`docs/DSP_v1.md`](docs/DSP_v1.md).

## The FX buses

Three stereo effects, fully wet. Their returns are the Glue device's last six channels (17–22 in ADAT mode: Plate, Echo, Room; left and
right), so the DAW can record them or send them to any output.

| Bus | Knobs | Built on |
|---|---|---|
| Plate | Decay 0.8–6 s, Pre-delay 0–200 ms, Low Cut 120–600 Hz, Tone | the network of Airwindows kPlate140 (MIT) |
| Echo | Time 80–800 ms, Repeats (self-oscillates from about 80 %), Tone, Wobble | own tape loop, after published measurements of an Echoplex |
| Room | Size, Decay 0.2–2.5 s, Tone, Distance | the network of Airwindows kWoodRoom (MIT) |

The reverbs' sends are always cut below 120 Hz and the Echo's below 80 Hz (24 dB/octave). The Echo send is lo-fi by default, through 4 kHz; right-click a channel's Echo knob for full range. Each unit has its own three buses. The unit's BYPASS stops the sends and lets the tails ring out.

## How it fits

- The Glue device is an AudioServerPlugIn (`/Library/Audio/Plug-Ins/HAL/OpenAudioGlue.driver`) that runs inside Core Audio.
- It reads the interface's input samples straight from the OpenAudio kext through a read-only shared-memory tap, and runs on the
  interface's own clock and timestamps. It needs an OpenAudio driver with the tap (driver 0.4.0 or later); the installer checks.
- The plain interface device is unchanged.
- In the DAW, use an aggregate device: Glue for inputs, the interface for outputs, with the interface as clock source.
- **Two FW1814s (Dual):** the app creates "Dual FireWire 1814 Glue" = Glue A, Glue B, FW1814 A, FW1814 B. Inputs 1–22 are
  A's processed inputs and FX returns, 23–44 B's, 45–76 the raw inputs (a safety copy), outputs 1–24 A then B.

## The app

`OpenAudio Glue.app` is its own application, in the style of the OpenAudio control panel. It has a tab per Glue device, a
bypass, the global stage card, the three FX buses and a matrix of channel cards, six per row or, in the Full HD layout (View menu), eight wider ones. Cards rename with a double-click or right-click; the
**Names** menu applies band templates (16 inputs, or 32 for Dual), which can also set each channel's Source, ON and stereo links.

## Install and remove

The disk image holds **Install OpenAudio Glue.pkg** and an **Uninstall** app. The package installs the plug-in, the app in
`/Applications` and an uninstaller in `/Library/Application Support/OpenAudio Glue/`, then restarts Core Audio (audio drops for a
moment). It never touches the main OpenAudio package's files.

## Layout

| Folder | Contents |
|---|---|
| `dsp/` | the processing chain (plain C++, no dependencies) and its host tests |
| `driver/` | the AudioServerPlugIn and its host tests (against a simulated tap) |
| `panel/` | the OpenAudio Glue app (Swift 4.1) and its tests |
| `tools/` | bench, port comparison, THD, voicing, FX, listening and hardware-probe tools (recipes in `tools/README.md`) |
| `installer/` | its own `.pkg` and uninstaller |
| `docs/` | plan, architecture, DSP notes, provenance (G-numbers), state |

The only hook outside this folder is the kext tap in `openaudio-mafw-bebob/kext/` (main R-log R143). The main control panel (2.2) has a menu item that
opens the app. See [`docs/ARCHITECTURE_v1.md`](docs/ARCHITECTURE_v1.md).
