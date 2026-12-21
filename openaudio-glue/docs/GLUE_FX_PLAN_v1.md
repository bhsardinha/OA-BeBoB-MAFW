# Glue FX buses: Plate, Echo, Room (Glue 1.1.0) — plan v1

> Written and approved 2026-12-17 ("plan and go"). Steps 1–4 done the same day (G15). Built as planned, with one addition the user asked for while it was under way: the colour
> calibration and the Output (G14). Later the same day: HP/LP filters, a fixed 120 Hz cut in front of the reverbs, three send knobs instead of one fader
> with buttons, and a Full HD layout. Open: packages, hardware and listening (`STATE.md`).

**What you get**
- Three stereo FX buses inside each Glue device. They show up as six extra input channels after the unit's own: Plate L/R, Echo L/R, Room L/R (17–22 in ADAT mode).
- Returns are 100 % wet, so the DAW can record them or send them to any output.
- One send fader per channel, with PLATE / ECHO / ROOM buttons. Any combination can be on.

**Algorithms (GitHub, all MIT)**
- Plate: Airwindows kPlate140. Of the 18 candidates measured, it had the best mix of early density and low ringing.
- Room: Airwindows kWoodRoom, with its own early reflections.
- Echo: our own Echoplex-style tape loop. TapeDelay2 was measured and rejected as too dirty; no usable Echoplex project has a compatible licence.
- GPL projects (Dragonfly, Plateau, ChowTape) are out: they can't be combined with our licence.

**Controls, four per bus**
- Plate: Decay, Pre-delay, Low Cut, Tone
- Echo: Time (80–800 ms), Repeats (up to self-oscillation), Tone, Wobble
- Room: Size, Decay, Tone, Distance

**How it works**
- Sends are taken after the channel's chain. A linked pair feeds left and right; a single channel feeds the centre.
- No added latency: the buses run in the same Core Audio cycle. An unused bus costs no CPU.
- Unit BYPASS mutes the sends, and the tails ring out.

**Steps**
1. DSP: port both reverbs, check them against the originals, write the echo, add tests and a CPU bench.
2. Driver: sends, buses, six channels, channel names, saved settings, tests.
3. App: send row on each card, FX card with the knobs, demo snapshots.
4. Build and test on the High Sierra iMac, make the Classic and Modern packages, update the docs.

**To know**
- In the Dual Glue aggregate, input numbers move: unit B starts at 23 instead of 17, and the raw copies start at 45 instead of 33. Existing DAW sessions need re-mapping.
- Each unit has its own three buses.
- I won't install anything, commit, or publish without your word.
