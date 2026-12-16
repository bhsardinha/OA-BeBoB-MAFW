Driver and control panel for four M-Audio FireWire interfaces — the **FireWire 1814**, the **FireWire Audiophile**, the **FireWire 410** and, new, the **Ozonic** — in two editions: **Classic** for macOS 10.13 to 10.15 and **Modern** for macOS 11 to 15 on Intel Macs. This release also brings **OpenAudio Riddle 0.1.0**, the editor for the Ozonic's keyboard presets.

> **Homebrew and experimental.** The kernel extension is unsigned and stays unsigned. Only for owners of M-Audio FireWire hardware. Nothing is promised or supported.

> **The Ozonic has not been tested on a real unit yet.** Everything was built from the official driver, panel and Enigma and checked against simulators. If you own one, the volunteer kit (`ozonic-volunteer-kit.zip`) runs the first test and collects a report; please open an issue.

## What is new in 0.7.1

**Driver 0.5.1**

- **M-Audio Ozonic:** 4 inputs and 4 outputs at 44.1 to 96 kHz, MIDI ports "Keyboard" and "External", its mixer, meters and factory reset. Every table is taken from the official 1.11.2 driver and checked against it byte for byte.
- **Fixed: a crash at startup.** Settings sent to the driver while it was still applying earlier ones (as at every start, when your saved settings are restored) could corrupt memory and panic the Mac. The flaw dates back to M-Audio's own driver; the driver now keeps the two apart. Switching an interface off or unplugging it while settings are being sent is also safer.

**Panel 2.3**

- The Ozonic's mixer (software returns 1/2 and 3/4, inputs 1/2 and 3/4, each to outputs 1/2 or 3/4), hardware card and About page.
- The **trackpad and scroll wheel move faders and knobs** (all models); the page no longer bounces.
- Explanations moved out of the window into the README.

**Installer**

- The panel always appears in **Launchpad**; an update keeps its place there.
- Before installing, it checks that nothing of an earlier install is left (in Applications, Application Support and the other install places, copies of the panel under another name included) and stops with the leftover's name if something is.

## New: OpenAudio Riddle 0.1.0 (Ozonic)

A modern replacement for M-Audio's Enigma: the Ozonic's 20 presets — what every knob, fader, button, wheel and pedal sends, the three zones, program changes.

- **Two layouts:** Classic (Enigma's) and Improved; an info bar; banks with undo; Enigma's drag and drop.
- **Library:** Enigma's parameter libraries plus **100 modern instruments** (Arturia, Spectrasonics, Native Instruments, u-he, Spitfire, Orchestral Tools, VSL, EastWest, Cinematic Studio, Korg, Roland, GForce and more), each value marked as from the vendor's manual, from forum reports, or to MIDI-learn.
- **Presets:** a Starter bank of 20 multi-instrument setups and a ready-made preset for each instrument, laid out by function (faders for levels, envelopes and drawbars; knobs for tone; joystick only for real XY controls; wheels and pedals for performance).
- Speaks Enigma's protocol (its upload is byte-for-byte Enigma's) and reads Enigma's files. Tested against an emulated Ozonic only.

**Driver 0.5.1**, **panel 2.3**, M-Audio MIDI plug-in 1.11.2 (unmodified), OpenAudio Riddle 0.1.0; OpenAudio Glue 1.0.2 (new app icon, the same installer checks).

## Pick your edition

| | **Classic** | **Modern** |
|---|---|---|
| macOS | **10.13 High Sierra to 10.15 Catalina** | **11 Big Sur to 15 Sequoia, Intel only** |
| Driver and panel | `OA-BeBoB-MAFW-0.7.1-classic.dmg` | `OA-BeBoB-MAFW-0.7.1-modern.dmg` |
| Glue (optional, FireWire 1814) | `OpenAudio-Glue-1.0.2-classic.dmg` | `OpenAudio-Glue-1.0.2-modern.dmg` |
| Riddle (Ozonic keyboard editor) | `OpenAudio-Riddle-0.1.0.dmg` (one disk image for every macOS from 10.13, Intel) | the same |
| Security | SIP disabled | SIP set so unsigned kexts load, **then Allow in System Settings › Privacy & Security**, then restart |

Each installer accepts only its own macOS range. Not supported: Apple Silicon, macOS 26 Tahoe, macOS 10.12 and earlier.

## Install

1. Quit audio and MIDI applications. Remove the official M-Audio (and Avid/DICE) FireWire drivers; they conflict. An earlier OpenAudio version does not need to be removed: the installer updates it in place and keeps your settings.
2. Set your security level: **Classic** needs SIP disabled (Recovery, `csrutil disable`). **Modern** needs SIP set so unsigned kexts load.
3. Open the `.dmg` of your edition and run **Install OA BeBoB MAFW.pkg**.
4. **Modern only:** when the installer says so, open System Settings › Privacy & Security and press **Allow** (the developer shows as *unidentified*, because the driver is unsigned).
5. Restart, power on the interface, and open **OA BeBoB MAFW** from `/Applications`.
6. **Optional, FireWire 1814:** open the Glue `.dmg` and run **Install OpenAudio Glue.pkg**.
7. **Ozonic:** open the Riddle `.dmg` and drag **OpenAudio Riddle** into Applications.

To remove everything, run **Uninstall OA BeBoB MAFW** from the disk image and restart. The package contains M-Audio's CoreMIDI plug-in unmodified (see [`NOTICE.md`](https://github.com/bhsardinha/OA-BeBoB-MAFW/blob/main/NOTICE.md)).

## Known issues

- Do not change the rate or the digital mode while audio is playing.
- Switching an interface on or off interrupts the audio of another one in use for a few seconds.
- Front-panel knobs can lose clicks on fast turns (as with the official driver).
- FireWire 1814: an S/PDIF ↔ ADAT switch interrupts audio for about 4 s.
- After a sleep in which the interface lost power, some routing may need to be set again in the panel.
- Advanced window: some interactions checked only in the panel's demo mode.
- **Ozonic: not tested on a real unit.** The driver, panel and Riddle were checked against the official software, simulators and an emulated keyboard only.

The full list is in the [README](https://github.com/bhsardinha/OA-BeBoB-MAFW#known-issues).

## Downloads

| File | SHA-256 |
|---|---|
| `OA-BeBoB-MAFW-0.7.1-classic.dmg` | `267f8178fd9047002f69d3c9756f0d13847784bca144dcbef25a02591fd2635e` |
| `OA-BeBoB-MAFW-0.7.1-modern.dmg` | `3a7d575881d77060228437d862825fb7469c1b58519aef971ce9fe5470b486be` |
| `OpenAudio-Riddle-0.1.0.dmg` | `1466a82352dcc270269914ce03f19f6ad67afc0779402535f45ea8c3d908f6f2` |
| `ozonic-volunteer-kit.zip` | `5d299a3efd57767d7d0c5139d51b52b715edc4d62d0c2277507c6fd0a8c77af9` |
| `OpenAudio-Glue-1.0.2-classic.dmg` | `e3013d7302bc4dcd8d2d49bd4867d31ee6c9fc68ff9a9b43567676619847e6d0` |
| `OpenAudio-Glue-1.0.2-modern.dmg` | `c15cbabb19557fa8e617559ddde98d20874dcefbaec5443058d8bee1f909d1e5` |

Glue 1.0.2 differs from 1.0.0 (0.6.0) by its new app icon and the installer checks above; it works with driver 0.5.1. The volunteer kit is only for the Ozonic test run described in its README.

License: PolyForm Noncommercial 1.0.0. M-Audio's software, firmware, icons and Enigma's definition files belong to M-Audio / inMusic; this project is independent and not affiliated with them. The Airwindows ports in OpenAudio Glue are under the MIT license.
