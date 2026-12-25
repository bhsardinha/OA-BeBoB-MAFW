# OpenAudio BeBoB MAFW: technical guide

Everything behind the [project page](../README.md): each feature in detail, latency, usage notes, building from source and the repository map.

## What is in the package

- **Kernel extension** (`com.openaudio.OpenAudioBeBoBMAFW`): finds the interfaces on the FireWire bus, brings them up and publishes a CoreAudio device per unit, with the hardware mixer, peak meters and MIDI ports.
- **Helper daemon** (LaunchDaemon): starts the interface firmware after power-up and remembers your settings per unit, replaying them when the driver attaches. It never writes the interface's flash.
- **Control panel** (`OA BeBoB MAFW.app`): mixer, output, hardware and meter views for each model, presets, a device menu for several units, a menu bar mode, a big meter, a read-only firmware check, and for the FireWire 1814 the Advanced and Dual windows.
- **MIDI:** the original M-Audio CoreMIDI plug-in, unmodified.
- **Installer:** `Install OA BeBoB MAFW.pkg`, an **Uninstall OA BeBoB MAFW** app, and a `.dmg` holding both. It updates any earlier version in place (settings kept) and asks for a restart.

## Features

### Audio and MIDI

- **Every rate and channel mode** of each interface (see [Interfaces](../README.md#interfaces)), including the FireWire 1814's ADAT and S/PDIF modes and 176.4 / 192 kHz.
- **Low latency:** about 9 ms round trip at 48 kHz with a 64-frame buffer ([table](#latency-and-buffer-size)); the latency reported to CoreAudio matches the measured one.
- **MIDI** in and out on every interface, through M-Audio's own CoreMIDI plug-in.
- **Plug and play:** the interface comes up by itself after power-up and after a restart, with its saved settings.
- **Several units at once** on one FireWire bus; the panel switches between them.
- **Factory reset** gives the official driver's factory state.

### Latency and buffer size

Round trip through the DAW at 48 kHz (256 measured on an Ozonic; the rest computed as 2 × buffer + 319 samples):

| Buffer (samples) | Buffer (time) | Round trip (samples) | Round trip (time) |
|---|---|---|---|
| 32 | 0.7 ms | 383 | 8.0 ms |
| 64 | 1.3 ms | 447 | 9.3 ms |
| 128 | 2.7 ms | 575 | 12.0 ms |
| 256 | 5.3 ms | 831 | 17.3 ms |
| 512 | 10.7 ms | 1343 | 28.0 ms |
| 1024 | 21.3 ms | 2367 | 49.3 ms |
| 2048 | 42.7 ms | 4415 | 92.0 ms |

### Stereo pairs as separate CoreAudio devices

Besides the multichannel device, each stereo pair of the interface can also appear as its own 2-channel CoreAudio device — for applications that use only the first two channels of a device, or to send different programs to different outputs. Turn on **Show stereo pairs as separate devices** on the Hardware page (card *CoreAudio Devices*). The names and device IDs are the official driver's, so applications see the same devices (FireWire 410: *Analog 1/2*, *S/PDIF 1/2*, *Analog 3/4 Out*, *5/6 Out*, *7/8 Out*).

### Follow the external clock rate

With the sync source on **External – digital** (S/PDIF), the panel sets the interface to the source's sample rate by itself, whenever nothing is playing through the interface. Setting: **Follow external clock rate** on the Hardware page (and in the status menu), on by default; it also works with the panel hidden or launched at login.

### Mixer and front panel

- **Mixer:** software returns and inputs routed to one or several outputs, levels, pan, mute, solo, aux sends and aux bus, output levels, phones source and level, with each model's own layout.
- **Front panel:** the Level Controller follows its assignment in the panel; phones knobs and A/B switches work as on the official driver.
- **Trackpad and scroll wheel** move the fader or knob under the pointer (up or right = more, in the direction your scrolling is set), in every window.
- **Phones level law** (this project's choice): phones faders dB-linear over 72 dB; phones knob 1.5 dB per click by default, 3 dB or the official law selectable per unit. Outputs, aux out and the mixer use the official console law.

### Status menu

- The panel can live in the **menu bar**, the **Dock** or both, and **launch at login**.
- The icon shows the selected interface: **online**, **muted** or **not locked**, dimmed when nothing is connected.
- Click opens the panel; right-click opens the menu: volume sliders, mute, dim, presets, the big meter, Audio MIDI Setup, the firmware check, sync source, sample rate and follow-external-rate.

### Big meter

- A horizontal peak meter about 80 % of the screen wide, segmented like an old stereo deck: 80 LED blocks over −60 … 0 dBFS, green / amber / red, peak hold and large peak readouts.
- Source: SW 1/2, Out 1/2, Phones or In 1/2 of the selected unit.
- Always on top, pinned to the top or bottom of the screen or free, transparent, click-through. *View › Big Meter* (⌘B).

### Light on the CPU

Meters are GPU-composited and redrawn only when they change: about 2 % of a core on a 2010 iMac for the standard panel. The Advanced and Dual windows draw each meter row as one GPU image filled from the driver's peak snapshot, the panel only writing the bars that changed: the Dual DAW view, 60-odd tall meters at full HD, costs about 6 % of a core plus 8 % in WindowServer on the same iMac.

## Advanced window (FireWire 1814)

A second window for the FireWire 1814 at 44.1 and 48 kHz (status menu › *Advanced Panel…*, or *View › Advanced*, ⌥⌘A), organised by what you are doing rather than by the mixer's layout. Each **mode** keeps its own interface scene for each unit; switching saves the mode you leave and applies the next one, and asks first when an output would get louder.

- **DAW** — monitoring in the DAW: big input and output meters, the monitor level on the front knob, speakers A / B, the two phones.
- **Monitor** — direct monitoring, mono first. Mix 1/2 and Mix 3/4 are each a stereo mix or **two independent mono lines** (Out 1 / 2, Out 3 / 4): the panel pans each source to the lines it is IN on. The **Aux** is a third mix, a stereo pair with no pan (odd channels on Aux L, even channels on Aux R); M and S there act in the Aux only. Solo, stereo link per input pair, mono or joined DAW returns, one output card per mono line, the front A/B switch.
- **Console** — the 1814 as a converter for an analog console: every interface level at unity (with a warning), linear meters with a selectable 0 VU (−20 / −18 / −14 / −12 dBFS), your console's labels, and **CUE** (PFL on Phones 1 through the Aux, the outputs untouched; an odd channel is heard on the left, an even one on the right).
- **Hybrid** — outboard and reamp loops (DAW out → device → DAW in) with send and return meters and their difference, for gain matching.
- **Your own modes** (＋ in the header), listed in the status menu; **hidden channels** per mode; the **front knob's** target and level in the header.

The interface's own rules are shown instead of hidden: inputs and DAW returns reach Mix 1/2 and Mix 3/4 in pairs with one level for both, and neither the DAW returns nor the Aux have a pan (DAW 1 / 3 land on the left, DAW 2 / 4 on the right). Screenshots are in the [gallery](../README.md#screenshots).

### Dual window (two FireWire 1814s)

Two FireWire 1814s used as one macOS aggregate device (32 in / 24 out with ADAT, at 44.1 or 48 kHz): a DAW view with both units' meters, monitor knobs, speakers and phones, a Console view for both, and a setup sheet that checks the rates, the word-clock link from A to B and the aggregate (and creates it). Status menu › *Advanced Dual (A + B)…* with two units connected.

## OpenAudio Glue (FireWire 1814)

An optional spin-off. Glue gives the FireWire 1814 a second Core Audio **input** device ("FireWire 1814 Glue") with the same inputs, already processed by an analog-style chain, so the colour is recorded:

```
Transformer → Tube → Vari-mu → HP/LP + EQ (4 bands) → Compressor → Desk colour → Tape → Output
```

- **Global:** transformer, tube, vari-mu and tape at 15 or 30 ips (Off / Soft / Medium / High / Full), desk colour (Neve, API or SSL flavour, Medium or High), a Drive of 0 to +18 dB into the colour stages and an Output of 0 to −18 dB. Quality is Live or Studio (oversampled). Calibrated like analog gear: 0 VU = −18 dBFS, maximum colour at 0 dBFS.
- **Per channel:** ON (off is a bit-exact pass-through), HP / LP filters, a 4-band EQ on an XY graph, a one-knob compressor with a Source voicing after classic units (General, Kick & Toms, Snare, Overheads, Rooms, Bass, Dst Guitars, Vocals), stereo link per pair, and three FX sends.
- **FX buses:** Plate, Echo (lo-fi by default) and Room, four knobs each; their stereo returns are six more channels of the Glue device.
- **Stereo mix:** two more channels, Mix L and Mix R. A SUMMING screen (faders, pan, mute, solo) and a MASTER screen (EQ, desk, bus compressor, vari-mu, tape, limiter, loudness meters). The recorded inputs are not touched by it.
- **Drum phase align** (channels 1–10): snare and kick hits line up the drum mics in time and polarity.
- **The OpenAudio Glue app** sets it, in the style of the control panel; the panel has a menu item that opens it. Glue 2.0 is for one FireWire 1814, up to 16 inputs with ADAT.
- **How it works:** an AudioServerPlugIn reads the interface's inputs from the driver through a read-only tap and runs on the interface's own clock. The plain interface device is unchanged.

<p align="center"><img src="../openaudio-glue/docs/images/glue-app-2.0-channels.png" width="820" alt="OpenAudio Glue 2.0, CHANNELS screen (demo mode)"></p>
<p align="center"><img src="../openaudio-glue/docs/images/glue-app-2.0-summing.png" width="820" alt="OpenAudio Glue 2.0, SUMMING screen (demo mode)"></p>
<p align="center"><img src="../openaudio-glue/docs/images/glue-app-2.0-master.png" width="820" alt="OpenAudio Glue 2.0, MASTER screen (demo mode)"></p>

**Install:** first the main package 0.6.0 or later and a restart, then `OpenAudio-Glue-2.0.0.dmg` from the same release. The installer also makes "FireWire 1814 + Glue", an aggregate device with Glue's inputs, the plain inputs and the interface's outputs; the uninstaller removes every aggregate Glue made. The colour stages build on [Airwindows](https://github.com/airwindows/airwindows) plug-ins by Chris Johnson (MIT). Everything else is in [`openaudio-glue/README.md`](../openaudio-glue/README.md).

## Ozonic

Built from the official 1.11.2 driver and panel, with every table checked byte for byte against the official kext.

- **Audio:** 4 inputs and 4 outputs at 44.1, 48, 88.2 and 96 kHz. The interface carries its channels on the wire in the order 1, 3, 2, 4; the driver reorders them as the official driver does, so CoreAudio sees 1, 2, 3, 4.
- **MIDI:** two ports, **Keyboard** (the keys, knobs, faders and buttons of the Ozonic) and **External** (the MIDI In / Out jacks). OpenAudio Riddle uses the Keyboard port.
- **Mixer (panel):** four stereo strips — software returns 1/2 and 3/4 (what applications play) and inputs 1/2 and 3/4 — each with level, mute, solo, link and an output pair (1/2 or 3/4); the inputs also have pan. What you hear of the inputs depends on these strips **and** on the analog **Direct Monitor Level** knob on the Ozonic.
- **Direct monitoring (hidden setting):** the official driver has a "direct monitoring" switch that only ever turns on: it **unmutes every input strip** and sends their levels again (on Windows it serves ASIO Direct Monitoring). It has no "off": muting is done strip by strip in the mixer. The panel does not show it; a DAW that uses CoreAudio's "Thru" controls reaches the same function.
- **Factory reset** (About page) restores the manual's defaults.
- **Start-up:** the driver handles a unit that starts straight from flash and one that starts in its bootloader (it then starts the firmware, as for the FireWire 1814), as the official one did.

## OpenAudio Riddle (Ozonic keyboard editor)

A modern replacement for M-Audio's **Enigma** (2006), the editor for the Ozonic's 20 keyboard presets — what each knob, fader, button, wheel and pedal sends, the three keyboard zones (splits and layers), program changes. A separate download: a drag-and-drop disk image, no installer, macOS 10.13 and later on Intel. It speaks Enigma's own protocol (its upload is byte-for-byte Enigma's) and reads Enigma's files and libraries.

- **Info bar** at the bottom: what is under the mouse.
- **Banks:** Factory and Starter (read only), Keyboard (what Receive brought in), your own banks; undo / redo; Enigma's drag and drop (a plain drag swaps, ⌥-drag copies).
- **Library:** Enigma's original parameter libraries, plus libraries for modern instruments (Arturia, Spectrasonics, Native Instruments, u-he, Spitfire, Orchestral Tools, VSL, Cinematic Studio, Korg, Roland and more), each value marked as from the vendor's manual, from forum reports, or to be MIDI-learned. Drag a parameter onto a control, an instrument onto a row of controls.
- **Presets:** a Starter bank of 20 multi-instrument presets and one ready-made preset per instrument, laid out by function: faders for levels, envelopes and drawbars (C9 = master volume), knobs for tone, the joystick only for real XY controls, buttons for switches, wheels and pedals for performance, transport as MMC.
- **Learn Sheet and MIDI output:** Riddle's own MIDI port sends a control's message, so a plug-in can MIDI-learn it without the keyboard; a Commands library holds previous / next preset and page for the buttons; the preset's layout prints as a card or PDF.

Riddle contains M-Audio's Ozonic definition, factory presets, artwork and Enigma's libraries inside the app (not in this repository); see [`NOTICE.md`](../NOTICE.md).

## Usage notes

1. **Do not change the rate or the digital mode while audio is playing.** Stop playback first; the panel's own rate change waits for that, other applications' changes do not.
2. **Front-panel knobs can lose clicks on fast turns:** the interface reports only a direction per read (about every 50 ms), as with the official driver.
3. **FireWire 1814: an S/PDIF ↔ ADAT switch interrupts audio for about 4 s**, and the Audio MIDI Setup sidebar label can stay stale (the real channel counts are correct).
4. **After a sleep in which the interface lost power**, some routing (the phones source on the 1814, the S/PDIF input pans) may need to be set again in the panel.
5. **Switching an interface on or off while another is in use** interrupts the audio of the one in use for a few seconds (the FireWire bus resets and the driver re-makes its connections); it then continues by itself. Before 0.6.0 this could panic the Mac with two FireWire 1814s.
6. **Rough edges:** diagnostic logging is still compiled in; English only.
7. **The recording offset is not exactly the same at every start:** at 48 kHz it differs by up to 8 samples (0.17 ms) from one start to the next, and can move by 8 samples while running (measured on a FireWire 1814). Two interfaces used as one aggregate device can therefore be apart by about that much.

## Limitations

- **macOS 26 Tahoe and later:** no FireWire stack to attach to.
- **Apple Silicon:** not developed (it would also need a new MIDI plug-in).
- **SIP enabled, or a signed or notarised driver:** the driver is unsigned and will stay unsigned.
- **A Mac with no FireWire port and no adapter:** the interfaces are FireWire only. Newer Macs need Apple's Thunderbolt-to-FireWire adapter (and a Thunderbolt-3-to-2 adapter on the newest ones).
- **FireWire 1814 at 176.4 / 192 kHz:** the hardware switches the digital ports and the DSP mixer off; 2 in / 4 out analog only.
- **FireWire 410: its power LED lights or blinks while the unit is switched off** but cabled to a running Mac. That is the interface's low-power mode, in which it keeps passing FireWire through to its second port; no driver can change it.
- **ASIO and a driver-side buffer size:** Windows-only features of the official driver; on macOS the buffer size belongs to the application.
- **Firmware update:** the panel's firmware check only reads. Nothing writes the interface's flash.
- **Word clock:** the rate of a word-clock source is not followed; set it yourself.
- **OS X 10.9 to macOS 10.12:** not done (the installer starts at 10.13). On Mac OS X 10.6.8 to 10.8.5 the official M-Audio drivers work.
- **Other M-Audio BeBoB interfaces and other makers' interfaces:** not implemented.

## Roadmap

- **Other M-Audio BeBoB interfaces.** Each is a model module (tables, mixer map, status decode) on the shared base — [`docs/ARCHITECTURE_MAFW_v1.md`](ARCHITECTURE_MAFW_v1.md) has the checklist, and the FireWire 410 ([`docs/BUILD_FW410_PLAN_v2.md`](BUILD_FW410_PLAN_v2.md)) is the latest worked example. It needs people who own the hardware: captures, issues and pull requests are welcome.
- **A guide for building the panel on other systems.**

## Build from source

You need **macOS 10.13.6 with Xcode 9.4.1** (the last Xcode with the 10.13 SDK), for every system the driver runs on.

```sh
cd openaudio-mafw-bebob
make -C kext                 # kext/build/OpenAudioBeBoBMAFW.kext
make -C firmware-helper      # firmware-helper/build/oa-fwhelper
make -C control-panel app    # control-panel/build/OA BeBoB MAFW.app   (make -C control-panel test: logic tests)
scripts/stage-kext.sh        # copy to /tmp and run kextutil -t -n (static check; loads nothing)
tests/host/run.sh            # host tests of the kernel-free parts (frames, tables, mixer maps, converters)
```

- **Never copy an untested kext into `/Library/Extensions`** (a panicking kext there boot-loops).
- **Always build the kext there:** one built with a newer SDK does not load on 10.13. The 10.13 build loads up to macOS 15.
- **Installer:** it also needs M-Audio's `MAudioFireWireMIDI.plugin` from your own copy of the official 1.11.2 installer, placed in `openaudio-mafw-bebob/installer/assets/` (see the README there); `installer/make-dmg.sh` builds the package and the disk image.
- **Version numbers:** the package has its own number (`VERSION`), the driver and the panel keep theirs (see the top of [`CHANGELOG.md`](../openaudio-mafw-bebob/CHANGELOG.md)).
- **Bench tools:** described in [`openaudio-mafw-bebob/tools/README.md`](../openaudio-mafw-bebob/tools/README.md).
- **OpenAudio Riddle:** `make -C openaudio-riddle/app test` (logic tests, any recent macOS) and `make -C openaudio-riddle/app app` (on 10.13.6 / Xcode 9.4.1); the app needs M-Audio's Ozonic definition and Enigma's libraries from your own copy of Enigma 1.2.2 (`ENIGMA=` and `ENIGMALIB=`; see [`openaudio-riddle/README.md`](../openaudio-riddle/README.md)). `openaudio-riddle/installer/make-dmg.sh` builds the disk image; `openaudio-riddle/tools/ozemu/` is an emulated Ozonic (a CoreMIDI driver) for testing without the keyboard.
- **Ozonic volunteer kit:** `openaudio-mafw-bebob/volunteer/ozonic/make-kit.sh`.

## Repository map

| Path | What |
|---|---|
| [`openaudio-mafw-bebob/`](../openaudio-mafw-bebob/) | **Current code:** `kext/` (`src/base/` + `src/models/FW1814`, `FWAudiophile`, `FW410`, `Ozonic`), `firmware-helper/`, `control-panel/` (`Sources/Models/<Model>/`), `installer/`, `tools/`, `tests/`, `scripts/`, `CHANGELOG.md`, `VERSION` |
| [`openaudio-riddle/`](../openaudio-riddle/README.md) | **OpenAudio Riddle** (the Ozonic keyboard editor): `app/` (sources, tests, `Library/` with Riddle's libraries and the researched catalog), `installer/`, `tools/` (`ozemu` emulated keyboard, the library generators and the research files), `docs/` |
| [`openaudio-glue/`](../openaudio-glue/) | **OpenAudio Glue:** `dsp/` (the chain), `driver/` (the AudioServerPlugIn), `panel/` (the app), `installer/`, `tools/`, `docs/` |
| [`docs/system-map/`](system-map/README.md) | Reverse-engineering notes: class chain, DCL rings, clocking, AV/C and HSCI commands, mixer model, panel, MIDI plug-in, helper, captures |
| [`docs/system-map/PROVENANCE-RESOLUTIONS.md`](system-map/PROVENANCE-RESOLUTIONS.md) | Dated log of every finding, correction and fix  |
| [`docs/ARCHITECTURE_MAFW_v1.md`](ARCHITECTURE_MAFW_v1.md) | Driver layers and how a model plugs in |
| [`docs/BUILD_AUDIOPHILE_PLAN_v9.md`](BUILD_AUDIOPHILE_PLAN_v9.md), [`docs/BUILD_FW410_PLAN_v2.md`](BUILD_FW410_PLAN_v2.md), [`docs/BUILD_OZONIC_PLAN_v3.md`](BUILD_OZONIC_PLAN_v3.md) | The plans for the Audiophile, the FireWire 410 and the Ozonic |
| [`docs/ozonic-manual-reference.md`](ozonic-manual-reference.md), [`docs/fw410-manual-reference.md`](fw410-manual-reference.md), [`docs/audiophile-manual-reference.md`](audiophile-manual-reference.md), [`docs/manual-reference.md`](manual-reference.md) | Developer notes on each interface's manual, against the driver |
| `PROVENANCE-MATRIX*.xlsx` | Project trackers (tasks, per-claim evidence, dashboards; in Portuguese) |

## How it was made

Everything the driver does is traced to evidence: the official 2014 driver (kext, panel, MIDI plug-in, helper, firmware loader) analysed with **Ghidra** and `otool`, plus live **DTrace**, `ioreg` and FCP captures from a Snow Leopard Mac running the official driver against all three interfaces. The wire protocol was cross-checked with [FFADO](https://github.com/ojsl1/libffado), the Linux [snd-bebob](https://github.com/torvalds/linux/tree/master/sound/firewire/bebob) driver, [snd-firewire-ctl-services](https://github.com/alsa-project/snd-firewire-ctl-services) and [macfw](https://github.com/mbprado/macfw). Where the original and the current macOS kernel disagree, the original is mirrored and the difference is commented in the code with what forced it.

**Executed by Claude, Imagined and Supervised by Bernardo Sardinha.**
