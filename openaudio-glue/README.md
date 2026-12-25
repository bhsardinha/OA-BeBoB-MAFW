# OpenAudio Glue

A spin-off of OpenAudio BeBoB MAFW. Glue gives the M-Audio FireWire 1814 a second Core Audio **input** device ("FireWire
1814 Glue"). That device carries the same inputs as the interface, already processed by an analog-style chain, so the colour is
printed while you record. It is aimed at the control panel's Console mode: analog console → FW1814 at unity → DAW.

**Status: 2.0.0**, published with OpenAudio BeBoB MAFW 0.8.0. It passes its tests on a simulated interface and has not been run on a real one yet; its 1.2 test versions ran on real FireWire 1814s. For **one FireWire 1814**, up to 16 inputs with ADAT.

**Download:** `OpenAudio-Glue-2.0.0.dmg` from the project's [releases](https://github.com/bhsardinha/OA-BeBoB-MAFW/releases) (macOS 10.13 to 15, Intel). Install the main package first and restart;
the Glue installer stops if the driver (0.4.0 or later) is missing.

## The chain (per input channel)

```
Transformer → Tube → Vari-mu → HP/LP + EQ (4 bands) → Compressor → Desk colour → Tape → Output
                                                                          └→ send → Plate / Echo / Room → six extra channels
```

**Level:** 0 VU = −18 dBFS. The colour stages start to saturate and compress around there and reach their maximum at 0 dBFS. To smash a
source, record it with peaks around −10 dBFS and turn up **Drive**; **Output** then sets how loud it lands in the DAW.

| Stage | Control | Scope |
|---|---|---|
| Transformer, Tube, Vari-mu, Tape | Off / Soft / Medium / High / Full; Tape at 15 or 30 ips | global (all channels) |
| Desk colour | Off / Neve Medium / Neve High / API Medium / API High / SSL Medium / SSL High | global |
| Drive | 0…+18 dB more into the colour stages, like hotter console gain; the Vari-mu, the EQ and the compressor do not see it | global |
| Quality | Live, or Studio: the saturating stages run oversampled (0.8 ms more at 48 kHz) | global |
| Output | −18…0 dB after the last stage (0 dB to start with), on every channel | global |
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

**Manual:** [`docs/MANUAL_v1.md`](docs/MANUAL_v1.md) (written for 1.1): every control, what it does, the THD and response of each colour preset and the settings of each
compressor source.

## The stereo mix

A finished rough mix when the take is done, on two more inputs of the Glue device: Mix L and Mix R (23–24 in ADAT mode). The recorded channels are not touched by it.
- **SUMMING:** fader (off…+6 dB), pan, mute and solo per channel; fader, balance and mute for the three FX returns.
- **MASTER:** input, 4-band EQ with HP and LP, desk, bus compressor (SSL or API), Vari-mu, tape, width, mono, output and a limiter (ceiling up to −0.1 dBFS); K-12, true peak, RMS, LUFS, crest and
  correlation meters.

## The FX buses

Three stereo effects, fully wet. Their returns are six more channels of the Glue device (17–22 in ADAT mode: Plate, Echo, Room; left and
right), so the DAW can record them or send them to any output.

| Bus | Knobs | Built on |
|---|---|---|
| Plate | Decay 0.8–6 s, Pre-delay 0–200 ms, Low Cut 120–600 Hz, Tone | the network of Airwindows kPlate140 (MIT) |
| Echo | Time 80–800 ms, Repeats (self-oscillates from about 80 %), Tone, Wobble | own tape loop, after published measurements of an Echoplex |
| Room | Size, Decay 0.2–2.5 s, Tone, Distance | the network of Airwindows kWoodRoom (MIT) |

The reverbs' sends are always cut below 120 Hz and the Echo's below 80 Hz (24 dB/octave). The Echo send is lo-fi by default, through 4 kHz; right-click a channel's Echo knob for full range. The unit's BYPASS stops the sends and lets the tails ring out.

## How it fits

- The Glue device is an AudioServerPlugIn (`/Library/Audio/Plug-Ins/HAL/OpenAudioGlue.driver`) that runs inside Core Audio.
- It reads the interface's input samples straight from the OpenAudio kext through a read-only shared-memory tap, and runs on the
  interface's own clock and timestamps. It needs an OpenAudio driver with the tap (driver 0.4.0 or later); the installer checks.
- The plain interface device is unchanged.
- In the DAW, use the aggregate device "FireWire 1814 + Glue": Glue for inputs, the interface for outputs, with the interface as clock
  source. The installer creates it (or the app, when the interface appears).

## The app

`OpenAudio Glue.app` is its own application, in the style of the OpenAudio control panel. It has three screens
(CHANNELS, SUMMING, MASTER), a bypass, the global stage card, the three FX buses and a matrix of channel cards, six per row or, in the Full HD layout (View menu), eight wider ones. Cards rename with a double-click or right-click; the
**Names** menu applies a band template (16 inputs), which can also set each channel's Source, ON and stereo links.

## Install and remove

The disk image holds **Install OpenAudio Glue.pkg** and an **Uninstall** app. The package installs the plug-in, the app in
`/Applications` and an uninstaller in `/Library/Application Support/OpenAudio Glue/`, then restarts Core Audio (audio drops for a
moment). It never touches the main OpenAudio package's files. The Uninstall app also removes the aggregate devices Glue made.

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

**Executed by Claude, Imagined and Supervised by Bernardo Sardinha.**
