# Changelog — OpenAudio Glue

One disk image for macOS 10.13 to 15 (Intel) since 2.0.0.

## 2.0.0 — 2026-12-25 (published with OpenAudio BeBoB MAFW v0.8.0)
For **one FireWire 1814**, up to 16 inputs with ADAT. Developed as 1.2 (test packages 1.2.0b1 to b3).
- **Stereo mix:** Mix L and Mix R, two more inputs of the Glue device after the FX returns (24 in ADAT mode, was 22). SUMMING (faders to +6 dB, pan, mute, solo) and MASTER (EQ, desk, bus compressor, Vari-mu, tape, limiter to -0.1 dBFS, K-12 and loudness meters) screens. The recorded inputs are not touched by the mix.
- **Vari-mu** as a global colour stage; tape at **15 or 30 ips**; a new tube with even harmonics first; colour stages keep the level of what goes in; Drive only for the colour stages; Output down to -18 dB.
- **Quality, Live or Studio:** Studio (to start with) oversamples the saturating stages; Live does not, and costs less.
- **Bus compressor: SSL or API,** a switch on the MASTER screen; each keeps its own settings. API: ratio 1.5:1 to infinite, attack 0.03 to 30 ms, knee, side-chain tilt, New (feed-forward) or Old (feedback), link, and Drive, its own output saturation.
- **Everything leaves at the same moment:** a pulse that enters all channels together comes out of all channels together, within 2 µs, whatever is on or off on each. Every channel comes 52 samples later at 48 kHz in Studio (12 in Live), and the DAW is told; the mix 131 samples after the channels.
- **The aggregate "FireWire 1814 + Glue"** (Glue's inputs, then the raw inputs, and the interface's outputs; the interface is the clock) is made by the installer, or by the app when the interface appears. The app's header has Create / Remove Aggregate.
- **Fixed:** uninstalling left Glue's aggregate devices behind.
- Changes glide without clicks. Meters are empty when nothing plays; Integrated and True peak stay until Reset.
- **Dual Glue is not in this version.** The update removes the "Dual FireWire 1814 Glue" aggregate. The control panel's Dual window is not affected. With two FireWire 1814s each has its own Glue device, settings and mix, chosen in the app's header.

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


## 1.0.0 — 2026-11-09 (published with OpenAudio BeBoB MAFW v0.6.0)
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
- 2026-11-09: published. The main driver's bus-reset fix (main R144) is in package 0.6.0; Glue itself is unchanged since 2026-11-06. New tool `tools/glue-probe/glue_settings.c` (prints a Glue device's settings, sets only its bypass).
