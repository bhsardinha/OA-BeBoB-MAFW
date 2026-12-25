# Glue 1.2: quality, tube split, tape speed — plan v1

> **2026-12-25 (user): released as 2.0, for one unit. What this plan says about Dual, one combined mix and Max waits for a later version.**

> Written 2026-12-22. **Approved by the user the same day: "go, studio default, linear-phase".** Quality starts at **Studio**; the half-bands are
> **linear-phase**. Comes from the measurements of the 1.1.0 code (manual Appendix A; the scratch benches are
> to be moved to `tools/` in step 1). The user accepted all four fixes on 2026-12-22, and asked for: the tube split into saturation and
> vari-mu compression with even harmonics, a 15 / 30 ips toggle beside Tape, oversampling that runs 16 channels on the iMac, and "a versatile
> glue that can be pushed hard on better hardware, but can run in simpler non avx also".

**What you get**
- A **Quality** setting per unit: **Live** · **Studio** · **Max**. It sets how much the saturating stages are oversampled. Better hardware
  can run Max; the iMac runs Studio. The app shows the DSP load, so you can see how far you can push.
- **Tube** becomes two stages:
  - **Tube:** saturation, with even harmonics first;
  - **Vari-mu:** tube compression.
- **Tape** gets a **15 / 30 ips** toggle. The head bump depends on the speed, no longer on the level.
- The **EQ** is accurate up to 20 kHz at 44.1 and 48 kHz.

## 1. Quality: Live / Studio / Max

| | Live | Studio | Max |
|---|---|---|---|
| Tube and Desk run at | the device rate | ≥ 88.2 kHz (2× at 44.1/48) | ≥ 176.4 kHz (4× at 44.1/48, 2× at 88.2/96) |
| Added delay | 0 | about 0.8 ms at 48 kHz, 1.4 ms at 44.1 kHz | about 0.1 ms more than Studio |
| Use | monitoring through the DAW at very small buffers | tracking with the FW1814's direct monitoring; **the default** (user) | better hardware |

- **Oversampled:** Tube (saturation) and Desk. Measured at 10 kHz and 0 VU:
  - Desk: aliases −56 dB → **−130 dB** at 2×;
  - Tube2 (the current tube): −37 → −65 dB at 2×, −79 dB at 4×.
- **Not oversampled:**
  - Transformer (aliases already −98 dB);
  - Tape (its inharmonic content is flutter sidebands; at higher rates ToTape9 sounds different and gains little);
  - Vari-mu, EQ and compressor (their gains move slowly).
- **Filters:** linear-phase half-bands (48 kHz: 79 taps, flat to 20 kHz, −90 dB; 44.1 kHz: about 127 taps, −70 dB). Step 1 also measures
  equiripple and minimum-phase designs before one is chosen.
  - Fixed rule: every Glue channel (processed, switched off, bypassed) keeps the same delay and phase, as now.
  - The delay is part of the latency the DAW is told. Changing Quality changes it, so Core Audio restarts the device for a moment.
- **Hardware:**
  - the build stays plain x86-64 (no AVX), so it runs on the iMac's Core i3;
  - the worker threads adapt to the Mac (section 1b);
  - AVX code paths only if a measurement shows they pay off.
- **DSP load:** the device measures the time each cycle takes against the cycle's length and publishes it; the app shows it in the status
  line.

**CPU on the iMac** (Core i3-540, 2 cores / 4 threads, SSE4.2; 48 kHz, 32-sample blocks; % of one core; every stage on, compressor and EQ in
use):

| | per channel | 16 channels | on the 4 threads |
|---|---|---|---|
| 1.1.0 today | 2.9 % (*measured*) | 46 % | about 20 % of the machine |
| Studio | about 4.7–5.5 % (*estimate*: measured stage costs, the new tube and vari-mu not written yet) | 75–90 % | about 35–40 % |
| Max | about 7 % (*estimate*) | about 110 % | about 50 % |
| Dual (32 channels) at Studio | | 150–175 % | 65–75 %: too tight; Dual on the iMac would run Live, or Studio with fewer stages |

The FX buses add 4.3 % of one core per unit.

## 1b. Hardware: from the iMac to the Mac Pro 2008 and newer (user, 2026-12-22)

The user wants Glue to run on a **Mac Pro Early 2008** (MacPro3,1: two quad-core Xeon E5462 "Harpertown", Penryn, 2.8 GHz, 8 cores, no
Hyper-Threading, each pair of cores sharing 6 MB of L2, **SSE4.1**) and on newer Macs.

- **Instruction set: Penryn is the floor.**
  - Both toolchains already target it by default ("penryn", 2026-12-22: Xcode 9.4.1 on the iMac and CLT 15.2 here), and no Makefile sets
    `-march` or `-mavx`.
  - A scan of the 92 x86-64 binaries in the 0.7.1 packages (Classic and Modern), Glue 1.1.0 (both) and Riddle 0.3.0 found **no SSE4.2,
    POPCNT, BMI or AVX instruction** (2026-12-22).
  - New: `scripts/check-isa.sh`, run by every package build like the self-contained check. It fails on any instruction newer than SSE4.1.
  - An AVX path, if one ever pays off, runs only behind a CPU check, in functions the script lists.
- **Workers that adapt:**
  - the pool follows the Mac: one worker per physical core, minus the IO thread (cap 15). Hyper-Threaded siblings are used only if a
    measurement shows they help;
  - each cycle wakes only as many workers as the measured work needs, so small jobs don't pay the wake-up cost;
  - each channel stays on the same worker from cycle to cycle, so its state stays in that core's cache. Channels are spread by their
    measured cost, and macOS affinity tags spread the workers over the Mac Pro's L2 pairs and sockets.
- **Expected load** (*estimate*: Penryn at 2.8 GHz taken as about 1.1× the iMac's cost per channel; to measure on the machine):

  | | Studio | Max |
  |---|---|---|
  | one unit, 16 channels | about 1 core of 8 (12 %) | about 1.3 cores (16 %) |
  | Dual, 32 channels | about 2 cores (25 %) | about 2.6 cores (33 %) |

  So the Mac Pro can run Dual at Max. The iMac runs one unit at Studio or Max, and Dual at Live.

## 1c. Gain structure: every setting gain-matched (user, 2026-12-22)

> "every setting must be made-up-gain-matched. the gain structure must be very clever so we can have every link on the chain acting accordingly
> with the dbfs value of the input. and outputing (pre out trim fader) the same level wit hall things apllied"

**Rule:**
- Every link of the chain passes on the level it received, so each next link reacts to the input's real dBFS.
- Before Output, the result is as loud as the input with everything applied, plus Drive. **Drive** and **Output** are the only controls that
  change the level.

| Link | How it keeps the level |
|---|---|
| Transformer, Tube, Desk, Tape | **matched at every input level**, not only at 0 VU. Calibration measures each option's gain for a 1 kHz sine from −42 to +24 dBFS, and a slow follower of the stage's input level applies the inverse after the stage. They add harmonics but no level change, so the next stage sees the input's dBFS. Today they are matched at 0 VU only, and at 0 dBFS they come out up to 6.6 dB quieter (Tube Full) |
| Vari-mu, Compressor | matched **at 0 VU**: the makeup gives back what a 0 VU signal loses; above that they compress, which is their job. The two SSL E sources change from half makeup to full; the −0.5 dBFS ceiling stays |
| EQ and HP/LP | **loudness-matched**: a fixed gain after the EQ keeps the loudness of pink noise, K-weighted (ITU-R BS.1770), the same, so the EQ changes tone, not loudness. Recomputed when the EQ changes; no dynamics |
| Drive | an **input boost for the four colour stages only**, 0…+18 dB, for sources that are too cold or to test the extremes. The EQ, the Vari-mu and the compressor stay at the recorded level (they are set per channel, at the source). Put back once after the chain, so +6 dB of Drive is +6 dB louder. With every stage Off it does nothing, as in 1.1 |
| Ø, phase align, filters inside the oversampler | no level change |
| Output | the level control after everything: use it to bring a driven signal back down |
| FX sends and returns | sends after the strip at the matched level; returns as loud as sent (±1 dB, as now) |

- **Correction (user, 2026-12-22):** the first version of this rule took Drive back after the stages. The user: Drive "is meant to make the input
  hotter to see how the chain reacts"; "if input boost, remove the same output level". So the 2026-12-17 decision (Drive makes it louder) stands.
  Colour stages only (user, the same day: "it must be just the color stages. vari mu and compressor are channel dependent"). What changes
  from 1.1: the colour stages no longer hold the level down, so its dB come out in full. `TestSmashedSnare` and the manual change with it.
- **Output goes down to −18 dB** (user, 2026-12-22; −12 in 1.1), the same span as Drive. Done in the library, the settings and the app.
- **Measured (48 kHz, Studio):** Tube Medium with Drive +6 and +18 comes out +6.0 and +18.0 dB (1 kHz sine). At the extremes the level matching
  adds up to about 4 dB more (every stage Full, Drive +12, a full-level input). Accepted: Drive is for cold sources (user: "not a problem the level").
- **Check:** with the compressor off and Drive at 0 dB, a 1 kHz sine and pink noise from −30 to 0 dBFS come out within ±0.5 dB of their input level, for every
  option and for all of them stacked.

## 1d. The mix: multitrack tape summing (user, 2026-12-22)

> "can the glue create a summing processing and output a stereo glued mix with pan and levels? (can be in another tab)"; "it needs a summing
> algorithm that really introduces all the tape physics for multitrack recording and glue the thing together"; decided the same day: "shared
> transport everywhere, one combined mix, include in 1.2".

**Why this glues:** glue comes from what acts on the sum. When the sources share one saturation, one compressor and one tape motion, they
intermodulate and push each other. Per-track processing adds character only.

**The chain:**
1. **The multitrack machine (the channels' Tape stage, 1–16 or 1–32):**
   - **One shared transport, on every channel and on both units in Dual:** wow and flutter common to all tracks, so the kit stays phase-locked
     across mics and units (the Dual template puts the close mics on A and the overheads on B).
     - ToTape9's own random flutter, separate per channel, is replaced by one transport model.
     - Each channel reads a fractional delay that follows the transport.
     - The transport is computed from the host time, so both units follow the same curve without talking to each other.
   - **HF self-erasure:** at high levels the highs saturate before the lows, more at 15 ips.
   - **Optional hiss and modulation noise,** off to start with.
2. **The mix (a new Mix tab):**
   - a level, pan (constant power) and mute per channel, taken after the strip;
   - the FX returns with their own levels;
   - **adjacent-track crosstalk in the mix only** (mostly lows, from fringing), so the recorded tracks stay isolated. This was Claude's
     recommendation; the user did not object.
3. **Summing** (user, 2026-12-22: "must be subtle, like some sort of limiter"): a clean sum of all tracks into **one soft limiting curve shared by
   the whole mix**. *Proposed curve:* `y = x / sqrt(1 + (0.5·x)²)`. A loud 60 Hz sine turns a quiet 1 kHz tone on another track down by 0.1 dB at
   −12 dBFS, 0.4 dB at −6 and 1.4 dB at 0 (computed). It replaces the Airwindows Console encode/decode, which does the opposite: +1.6 dB at −12,
   +3.8 dB at −6 (`MIX_SOURCES_v1.md`).
4. **The bus:**
   - Desk (bus);
   - the bus compressor (the SSL G-bus voicing);
   - Vari-mu (optional);
   - **the mixdown tape:** a ½-inch 2-track at 15/30 ips with its own saturation, contour and transport;
   - Output.

   Gain-matched like the channels (section 1c).
5. **Returns:** **Mix L/R** as two more channels of unit A's Glue device, after its FX returns: 24 channels in ADAT mode. In Dual, one combined
   mix of both units (32 tracks and both units' FX):
   - unit B's processed tracks reach A's mix through the plug-in's own memory, at the same sample time;
   - the units must be clock-locked, as Dual already requires;
   - if B's cycle runs after A's, the mix may wait one buffer (only the mix, not the tracks): to be worked out in the driver step.
6. **Dual aggregate:** A 1–24 (16 inputs, 6 FX, Mix L/R), B 25–46, raw copies from 47.

**To source before code** (done 2026-12-22, results and gaps in [`MIX_SOURCES_v1.md`](MIX_SOURCES_v1.md); Console summing expands
loud mixes instead of gluing them, so the summing is now a shared soft limiter):
- adjacent-track crosstalk of 2-inch multitrack machines against frequency;
- weighted wow and flutter at 15 and 30 ips (e.g. Studer A80/A800, Otari MTR-90);
- HF maximum output level at 15 against 30 ips;
- hiss level;
- the Console summing's source and licence.

**Cost:**
- **CPU:** a fractional delay per channel; levels, pans and crosstalk; the bus is about two channels' worth.
- **Latency:** none in Live; in Studio, the oversampling delay on the bus Desk.

## 1e. Corrections and the SUMMING and MASTER screens (user, 2026-12-22, later the same day)

This section wins where 1c, 1d, 2 or the steps say otherwise.

- **Vari-mu** belongs to Global Colour: Off / Soft / Medium / High / Full. It keeps the level as the other colour stages do, by a makeup that
  follows its average reduction (1.5 s; held in silence; peaks after it limited near -0.5 dBFS). It stays outside Drive.
- **EQ, HP and LP** are not level-compensated.
- **Summing** is one shared soft curve on the clean sum, not the Airwindows Console encode/decode (which expands).
- **The mix** is one for both units: 32 tracks and 6 FX returns, each with fader (0 dB to off), pan, mute and solo (returns: no solo, and
  a track's solo does not silence them). The recorded channels are not touched by any of it.
- **Two screens of their own**, beside the units in the header, so the channel screen stays as it was ("i dont want this fader pan mute solo to
  be in the same main screen of the other controls"): **SUMMING** (the strips, the mix's K-12 meter) and **MASTER** (Input, 4-band EQ, HP/LP,
  Desk, bus compressor, Vari-mu, Tape and speed, Width, Mono, Output, limiter with threshold, ceiling up to -0.1 dBFS and release; peak, true
  peak, RMS, K-12, LUFS momentary / short-term / integrated, crest, correlation). Shown only when the driver has the mix.
- MASTER's layout (user, same day: "more refined ... segmented ... the eq over it ... values on the right side, 1/3 of the screen"): the EQ over a
  horizontal segmented K-12 meter on two thirds, the numbers in blocks on the other, the controls below. Zones: under 0 Normal (green), 0 to +4
  Loud (amber), above Hot (red); full colour = RMS, half light = peak, one bright block = the peak's hold. Pictures: `tools/demo-shots.sh`.
- A names template that also sets the settings pans "... L" and "... R" names to the sides.
- **Purpose and latency:** a finished rough mix when the performance is done, heard in the control room if at all; the players monitor through
  the analog console. So quality before latency: no low-latency switch (user). At 48 kHz Studio: channels 48 samples, mix 127 more, 175 in all (3.65 ms).
- **State:** DSP (`dsp/GlueMix`, `GlueMaster`, `GlueTransport`) with host tests; the screens in demo mode with invented meters
  (`docs/images/draft-1.2/`). Not yet: the driver, the plist of the mix, CPU figures of the mix.


**Status, 2026-12-22: the driver has the 1.2 channels and the mix (built and host-tested; not installed, never run under coreaudiod).**
- Channels: `dsp/GlueStrip` around `ProtoChain`: bit-exact when off, bypassed or empty; changes glide; settings changes of all 16 channels cost 6 us (nothing changed) to 106 us (one band each) on the dev Mac.
- Device: inputs + 6 FX returns + **Mix L, Mix R**. Mix settings `glmx` (`driver/src/GlueMixPlist.h`), its meters `glmm`. The mix arrives 127 samples after the channels at 48 kHz Studio (tests measure 127). The app uses it when every Glue device has `glmx`.
- Two units: each device mixes **its own half** today. One combined mix is the next step.
- SUMMING faders go to +6 dB (`FaderLaw.mix`).

Cost on the iMac (i3, 2 cores / 4 threads, 48 kHz, simulated tap, paced, 3 s per case; `make -C driver timing`), share of the cycle at the 99th percentile, 32 / 64 / 128 samples:

| Case | 32 | 64 | 128 | Late cycles |
|---|---|---|---|---|
| 1 unit, Live, everything on | 52 % | 51 % | 45 % | 0 |
| 1 unit, Studio, nothing on | 29 % | 16 % | 10 % | 0 |
| 1 unit, Studio, everything on | 72 % | 71 % | 64 % | 0 |
| 2 units, Studio, everything on (two mixes) | 124 % | 117 % | 117 % | all |

One thread, 32 samples (`make -C dsp cost`), Studio, us: EQ 4.1, Transformer 4.8, Tube 5.5, Vari-mu 12.2, Desk 9.2, Compressor 7.9, Tape 13.4; a full channel 37.5; the whole mix 67.7. One mix instead of two saves about 68 us of the 825 us (32 samples), so two full units need the channels made cheaper too. Not tried: two channels per SSE2 register (hypothesis: the largest gain).

32-channel budget (iMac, Studio, everything on, one thread, 128-sample blocks, `dsp/tests/strip_cost.cpp`, averaged over the eight sources; each part = what it adds with the rest on): Tape 20.0 %, Compressor 19.6, Vari-mu 18.2, Desk 12.8, two mixes 8.6, Tube 5.4, oversampling and shared 4.9, EQ and filters 4.3, FX 3.6, Transformer 2.6; 6303 us of work per 2667 us block.
Two units, share of the cycle at 99 % (`driver-timing 2 dual`): Studio 117 / 115 / 114 / 112 % at 128 / 256 / 512 / 1024 samples, so the buffer is not the limit; no Tape 99 / 96 % (128 / 512); no Vari-mu 101 / 103; neither 94 / 83; no FX sends 109 / 107. Live 82 / 75 %, no late cycle.

**1.2.0b2 on the iMac with both FireWire 1814 (2026-12-22, evening).** Clean build there, every test passes. Installed from the package; first run of 1.2 under coreaudiod.
- **Cost, two units, simulated tap** (`driver-timing 2 dual`, share of the cycle at 99 %, 32 / 64 / 128 / 512 samples; load average about 2 from other programs):
  Studio, 8 channels each, everything on 68 / 67 / 56 / 50 %; **Studio, 16 channels each, everything on 89 / 84 / 77 / 71 %** (was over 100); Live 67 / 62 / 53 / 47 %. No late cycle.
- **Real units, the Dual aggregate, 128 samples** (`tools/glue-probe/glue_dualcheck.c`, 7F the clock, FB locked to it by optical ADAT): 16 s without a break, 1 overload; unit B,
  every stage Off, bit-identical to its raw copy. Of four short openings one had 2 breaks (cause not known).
  Ten minutes at 128 samples (226078 blocks, 80 channels): **0 breaks, 0 overloads**; coreaudiod about 150 % of one core of the four; the offsets A +4, B +2 at the end.
- **Open: the aggregate does not keep the units together.** Glue against the same unit's raw copy, five openings: A -4, +1, +1, +6, +2 to +3 samples; B +2, +2, -4, +1, +1. (A's figures come
  from noise through coloured stages, so they are less sure than B's, which are bit-exact.) The offset is new at every opening and stays while it is open: macOS places
  each sub-device by its own time stamps. Inside one unit's Glue device all channels stay together. Units A and B against each other were not measured: that
  needs one signal into both. A fix would be one Glue device that reads both taps itself (it would also give the one combined mix).
- **1.2.0b3 installed there** (20:07, from the package): the Dual aggregate at 128 samples, 0 breaks in three runs (15, 25 and 25 s); 4 overloads in the first, seconds after the install, none after. At the
  install the coreaudiod being replaced crashed in Apple's own code (`AHS_DeviceSettingsManager`), as it had at 19:31 without Glue loaded.
- **Meters froze when the audio stopped** (user, b3: "is stopping after a while"): they are measured in the audio cycle, so with no program reading Glue the last reading stood there. Watched on the iMac: they
  move for the whole 40 s of a stream and stand still from the moment it ends. Fixed in source, for the channels' meters too: idle, the bars are empty; Integrated and True peak stay until Reset, which now
  works when idle.
- "30 ips" touched the QUALITY caption in Global Colour (fixed for b3). `open -a` starts the build copy of the app when there is one: open it by its path.

## 1f. The bus compressor's API mode (user, 2026-12-22: a switch between SSL and API on the MASTER screen's bus compressor)

One switch, **SSL | API**. Each mode keeps its own settings, so switching compares two finished settings. Mix (parallel) is shared. SSL stays as it is.

**From the maker's manual** (figures and graphs; the sources by name are in the private notes):
- Ratio 1.5, 2, 3, 4, 6, 10, infinite. Attack 0.03, 0.1, 0.3, 1, 3, 10, 30 ms. Release 0.05, 0.1, 0.2, 0.5, 1, 2 s or variable from 0.05 to 3 s (here one knob, 12 steps).
- An RMS detector per side, before threshold, ratio, attack and release.
- Side-chain tilt, before the detector only: *Loud* a straight line, -15 dB at 20 Hz to +15 dB at 20 kHz; *Med* the same ends, flat from about 200 Hz to 2.4 kHz (read off the graph).
- Knee Hard, Med, Soft: drawn, without figures.
- Type: *New* measures the input (feed-forward, the exact ratio), *Old* the output (feedback). The block diagram moves only the detector's tap.
- Link: independent, 50 ... 100 %: each side keeps its own detector, the two control voltages are mixed. At 100 % both sides get the same reduction.
- Automatic makeup: what a 0 VU signal loses. In *Old* the makeup is inside the loop.
- The starting point it recommends: 4:1, 1 ms, 0.5 s, knee Med, no tilt, New. Link rests at 100 % here, not at its 50 %: the image of a mix stays put.

**What follows from the diagram, not measured on a unit:** with the same circuit fed from the output, the ratio of *Old* is 2 - 1/R: 4:1 becomes 1.75:1, infinite 2:1.

**Design values, ours:** RMS averaging 5 ms, and with an Attack of 1 ms or less the detector follows the start of a hit at that speed (with the average alone the four fastest positions were alike: 5.0 to 6.3 ms); knee 5 and 10 dB wide; the link mixes the reductions in dB; the saturation.

**Drive (the saturation layer), Off or 1 ... 18 dB:** the output amplifier, clean until it nears its limit, then its transformer, where the lows saturate first. Drive is how far the signal is pushed
towards that limit; the level at 0 VU stays. The detector lets fast peaks through and this stage rounds them, so it also works as a soft limiter. It has its own curve, not matched at every level like the
colour stages: rounding the peaks is its job. No figures for it in any manual: **to be tuned by ear, or against a measurement**. With Drive off, the makeup never takes a peak over -0.5 dBFS, as in SSL.

Left out: the link's frequency shape (the maker's two manuals describe it differently) and manual makeup (Output does it).

## 2. Tube split

- **Tube (saturation):** own code, like the transformer: a single-ended triode curve.
  - Second harmonic first, the third joining when it is pushed.
  - Flat at small levels.
  - The same ladder as the other stages: Soft 3 %, Medium 8 %, High 15 %, Full 25 % THD at 0 dBFS, level-matched at 0 VU.
  - Tube2 can't do this: it leads with H3 by 12–17 dB at every setting of its own control (measured 2026-12-22).
- **Vari-mu (tube compression):** a new global stage, Off / Soft / Medium / High / Full, right after Tube.
  - Each channel has its own side-chain; linked pairs share one.
  - The knee is soft and firms up as it is pushed: the vari-mu curve already used by the compressor's Overheads source.
  - Program-dependent release.
  - It adds second harmonic as it compresses (the moving bias; the even harmonics the user asked for).
  - Like every colour stage, it starts around 0 VU. Gain reduction at 0 dBFS: Soft 2, Medium 4, High 6, Full 9 dB (*design values*). Its
    attack and release will follow the published figures of the Fairchild 670 and Manley Variable Mu (to look up in step 1).
  - Each card's reduction meter also shows it, in its own colour.
- **Chain:** Transformer → Tube → Vari-mu → HP/LP + EQ → Compressor → Desk → Tape → Output.

## 3. Tape: 15 / 30 ips, a toggle beside Tape

- **The speed sets the head bump** (frequency and size) and the top end. The level (Soft…Full) only sets saturation and flutter.
- **The values** will come from a real machine's published response curves at both speeds (step 1; source cited).
- **Expected direction** (*to confirm*): 15 ips has a lower, larger bump and a top that saturates earlier; 30 ips has a higher, smaller bump and a
  flatter, cleaner top.
- **Today's bump is wrong:** it peaks at 57–63 Hz, at +2.8 to +5.2 dB, with a dip near 140 Hz; the docs say 94 Hz. That is corrected in
  `DSP_v1.md` and in the `GluePresets.cpp` comment.

## 4. EQ to 20 kHz

- **Coefficients:** matched-response second-order coefficients (Vicanek, "Matched Second Order Digital Filters", 2016) replace the cookbook
  ones for the four bands. No latency, no CPU.
- **Tolerance:** within 0.1 dB of the analog response to 20 kHz.
- **The app's graph** uses the same maths.

## Settings and compatibility
- **Settings:** plist version 3, with the new keys Quality, Vari-mu and ips.
- **A 1.1 setup:**
  - its Tube level goes to the new Tube at the same level, so the sound changes;
  - Vari-mu starts Off and ips at 30;
  - Quality starts at the default.
- **Build:** C++14 library, Xcode 9.4.1, as now.

## Steps
1. **Prototypes and numbers, no app changes.** Also the mix (section 1d): the sources listed there first, then the transport, the Console
   summing port and the bus in the prototype chain.
   - The triode and vari-mu curves.
   - The half-band choice per rate.
   - The tape speeds from published curves.
   - The matched EQ.
   - The benches move to `tools/`, and `glue-listen` gets keys for the new options, to listen on the iMac.

   Show the tables.
2. **DSP:**
   - the oversampler, Tube, Vari-mu, the tape speeds and the EQ;
   - `glue-voice` calibration;
   - host tests: aliases, flatness to 20 kHz, the same phase on every channel, the latency, the ladder.
3. **Driver:**
   - Quality and its latency;
   - the adaptive workers (section 1b);
   - `scripts/check-isa.sh`;
   - the DSP-load figure;
   - plist v3;
   - a timing test with the simulated tap on the iMac: 16 channels at Studio, every stage on, 32- and 64-sample cycles, the longest cycle
     against its deadline. No install.
4. **App:**
   - the Vari-mu row, the 15/30 toggle beside Tape, the Quality selector, the DSP load;
   - the Mix tab: levels, pans, mutes, the bus stages, the mixdown tape;
   - demo snapshots, shown to you before any package.
5. **Docs:** DSP notes, manual, README (also its old status lines), CHANGELOG.
6. **On your word:**
   - install on the iMac (it restarts Core Audio);
   - the 16-channel run on the interface;
   - the same benches on the Mac Pro, when it is on the network;
   - then listening.

Branch `glue-1.2`, version 1.2.0. I won't install, commit or publish without your word.
