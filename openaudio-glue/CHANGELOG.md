# Changelog — OpenAudio Glue

## 1.1.0 — 2026-12-17 (published 2026-12-21, release v0.7.1)
**Colour calibrated like analog gear (user, 2026-12-17).** 0 VU = −18 dBFS: every colour stage starts to saturate and compress around there
and reaches its maximum at 0 dBFS.
- Every preset re-voiced to the same ladder (Soft 3 %, Medium 8 %, High 15 %, Full 20–25 % THD at 0 dBFS). Neve, API and SSL now differ in how early and how softly they start.
- New transformer, own code: the core saturates on the lows first, as a real one does. The old one did nothing below about 500 Hz.
- **Drive** is now like hotter console gain: its level is no longer taken back, so the saturation ceiling stays put.
- New **Output**, 0 to −12 dB (0 dB to start with), after the last stage on every channel, also switched-off and bypassed ones: how loud the result lands in the DAW. Off and bypass are bit-exact at 0 dB.

**Three FX buses (user, 2026-12-17): Plate, Echo, Room.** Four knobs each; their stereo returns are six more channels of the Glue device, after the inputs.
- Each channel has three send knobs, one per bus, off to start with. Double-click: on at −12 dB the first time, at the last level after that, and off again; all the way down is off. A linked pair sends left and right.
- No added latency; an unused bus costs nothing.
- The Echo send: 24 dB/octave under 80 Hz, and lo-fi by default, through a 24 dB/octave low-pass at 4 kHz; right-click a channel's Echo knob for full range ("ECHO HI-FI").
- Nothing under 120 Hz gets into the reverbs: a 24 dB/octave cut on their sends, always on (the plate's Low Cut raises it to as much as 600 Hz).

**HP and LP filters on every channel's EQ (user, 2026-12-17),** 24 dB/octave, a small 4-position knob each: HP Off / 60 / 120 / 240 Hz, LP Off / 12k / 8k / 5k. The EQ graph shows them.

**The compressor is now five classic ones behind eight sources (user, 2026-12-17),** for recording live: no added latency.
- General and Dst Guitars (distorted guitars; was Heavy guitar): SSL G bus. Kick & Toms and Snare: SSL E channel with an expander. Overheads: Fairchild 670. Rooms: Distressor "Nuke". Bass: 1176. Vocals: 1176 into LA-2A.
- New sources: Snare, Overheads, Rooms. Drums is now Kick & Toms; Synth is now General. The name templates use them.
- The Snare's crack is pushed up and clipped, so it gets denser, not taller. Makeup and expander never take a peak over −0.5 dBFS.

**Drum phase align (user, 2026-12-17/18):** ALIGN in the top row, for channels 1–10, in groups. Eight snare hits line up Snare Top, Snare Bottom, hi-hat and overheads in time and polarity; eight kick hits line up Kick In and Kick Out with each other (time from the click, polarity from the low end). Rooms get their polarity and are lined up with each other; toms are not touched. Every channel waits the same time; in each group the closest mic keeps it and the farther ones are pulled forward, so the close mics keep the timing of the performance. Every channel gets a Ø button; the snare bottom is inverted by default.

**Full HD layout (user, 2026-12-17):** View menu, 8 wider channel cards per row; on a 1920 × 1080 screen all 16 channels, the colour and the FX fit without scrolling. The app remembers the choice.

**Changes to existing setups:**
- The Glue device has 22 channels instead of 16 (ADAT mode). In the Dual Glue aggregate, unit B starts at input 23 (was 17) and the raw copies at 45 (was 33).
- Drive makes the sound louder than it did in 1.0, because its level is no longer taken back.

## 1.0.2 — 2026-12-15 (published with OpenAudio BeBoB MAFW v0.7.1)
The new app icon (the user's `glue.png`), also on the Uninstall app and the disk image. Installer: the app always appears in Launchpad; before installing, it checks that no earlier Glue (or a copy of the app under another name) is left and stops if one is; the package carries its own copy of the uninstall list (main R160). Same driver, plug-in and app code as 1.0.0. Disk images `OpenAudio-Glue-1.0.2-classic.dmg` and `-modern.dmg`.

## 1.0.0 — 2026-11-09 (published with OpenAudio BeBoB MAFW v0.6.0)
Disk images `OpenAudio-Glue-1.0.0-classic.dmg` (macOS 10.13 to 10.15) and `-modern.dmg` (macOS 11 to 15, Intel). FireWire 1814 only. Needs the main package 0.6.0 (driver 0.4.0). History of the development:
- 2026-10-28: project started on branch `glue`; plan v1 approved (`docs/GLUE_PLAN_v1.md`).
- 2026-10-28: phase 0 (G1–G6); phase 1: DSP chain in `dsp/` (Airwindows Interstage/Tube2/Channel9/ToTape9 mono ports, verified equal to the originals; RBJ 4-band EQ with proportional Q; threshold-only compressor; Off/Soft/Medium/High/Full presets with level matching), host tests, `tools/glue-bench`, `tools/port-diff`.
- 2026-10-28: Desk options are now Off + Neve/API/SSL × Medium/High (user); `glue-listen` (plays a file through the chain, live keys; threshold `,` `.`, volume `'` `¡` for a Spanish keyboard).
- 2026-10-28: tape presets v2 (user): brighter (+0.5 dB at 10 kHz), 30 ips head bump (~94 Hz), one step more drive per level, less flutter.
- 2026-10-28: glue-listen EQ curves v2 (user): smile/low-mid cut/presence about twice as strong; new low-end cut (−5 dB at 100 Hz shelf and 250 Hz), scoop, punch, air.
- 2026-10-28: compressor Source per channel (user): General, Drums (transient-keeping: slow attack + hit lift), Vocals, Heavy guitar, Bass, Synth voicings; `glue-listen` key `s`.
- 2026-10-28: per-channel on/off (user): off = bit-exact pass-through with no DSP cost, even with the colour stages on.
- 2026-10-28: phase 2 kext tap (R143) and phase 3 driver (AudioServerPlugIn); delay compensation (user): one fixed latency per rate for every channel; THD table of the strongest presets (`tools/glue-thd`).
- 2026-10-28: phase 4, the OpenAudio Glue app (standalone, OA MAFW panel style; matrix of 6 channel cards per row; demo + snapshots).
- 2026-10-28: Names menu (band 16 / Dual 32 templates, also sources, on/off and links), right-click rename; stereo link per pair, linked compression in the DSP and driver (user).
- 2026-10-28: rename fixed (selectText alone; makeFirstResponder first started an edit that selectText ended at once); the name lets clicks through to the card.
- 2026-10-28: phase 5, Glue's own package (`installer/`); main test package 0.6.0-glue1 with driver 0.4.0 (user's number).
- 2026-10-28: first hardware run (G11): fixed a coreaudiod crash (the ring was remapped and the live mapping unmapped); kext `ringGeneration`; bypass bit-identical on both units; tools glue-tapread, glue-bypasscheck.
- 2026-10-28: Colour v2 (user): the stages re-voiced to be heard at tracking level (glue-voice); global Drive 0…+18 dB (DSP, driver, app); colour-path driver test.
- 2026-10-28: app icon from docs/images/glue_logo.jpg (transparent background, panel/Resources/make-icon.py).
- 2026-11-02: the user reports the tests on the High Sierra iMac pass, everything works as it should (G12); README, STATE and ARCHITECTURE updated (the app is standalone; the main panel only gets a menu item).
- 2026-11-06: release candidate: FireWire 1814 only (the plug-in matched every model); every bundle stamped with the version; the Airwindows MIT notice in the app and the plug-in; Classic and Modern packages with their macOS ranges; a disk image with an Uninstall app; the main panel (2.2) has a menu item that opens the app.
- 2026-11-09: published. The main driver's bus-reset fix (main R144) is in package 0.6.0; Glue itself is unchanged since 2026-11-06. New tool `tools/glue-probe/glue_settings.c` (prints a Glue device's settings, sets only its bypass).
