# Glue — DSP notes (v1)

> **Correction (2026-12-17, 1.1.0):** the compressor below was replaced by "Compressor v2", near the end. The colour stages were re-calibrated and the transformer replaced: "Colour v3" at the end holds the
> current values and supersedes the preset tables, the THD tables, "Colour v2" and the Drive described below. The dry/wet blends are gone.
> The FX buses are described after it.

Per channel, in this order: **Transformer → Tube → EQ → Compressor → Desk colour → Tape.** The design values below are starting
points to be tuned by ear with the user; each tuning pass is logged at the end with its date.

## Colour stages (global)

Transformer, Tube and Tape: Off / Soft / Medium / High / Full. **Desk (user, 2026-10-28): Off, Neve Medium, Neve High, API
Medium, API High, SSL Medium, SSL High** (six presets: Medium and High for each console type).

| Stage | Source (Airwindows, MIT) | What the preset sets |
|---|---|---|
| Transformer | Interstage (no parameters) | drive into the stage, dry/wet, output trim |
| Tube | Tube2 (Input, Tube) | Input, Tube, output trim |
| Desk colour | Channel9 (Console Type Neve/API/SSL, Drive, Output) | type and Drive (own option list, below) |
| Tape | ToTape9 (Input, Tilt, Shape, Flutter, FlutSpd, Bias, HeadBmp, HeadFrq, Output) | all nine, with head-bump frequency aimed at 15 ips character |

- Off is an exact bypass: the stage isn't run.
- Each preset has an output trim so that switching presets keeps a −18 dBFS sine at the same level (± 0.5 dB, checked by the
  host test).
- Mono ports (`dsp/AirwindowsMono.*`, from commit `dfa54018`): each Airwindows plug-in is stereo; the port keeps the left
  channel's state and logic. The only place L reads R state is ToTape9's flutter (it steers its random speed by the R sweep);
  that R state never depends on the audio, so the port carries a shadow of it (`sweepR`, `nextmaxR`, `fpdR`) and stays
  identical to the original's L.
  > **Correction (2026-10-28):** the first port used L's own sweep there; `tools/port-diff` showed it drifting from the original
  > at 96 kHz (flutter on), so the shadow state replaced it.
- Verified (G7): all four ports equal the originals' L output (fed L = R, same dither seed) to float rounding, worst residual
  −146.9 dB over 100 cases (every preset, flutter on/off, 44.1/48/96/192 kHz), on the dev Mac and on the High Sierra build PC.

## Compressor (per channel: threshold + source)

> **Correction (user, 2026-10-28):** the compressor gets a per-channel **Source** setting (General, Drums, Vocals, Heavy
> guitar, Bass, Synth) that picks a voicing; Drums keeps the transients ("an expander on the hit and a comp on the sustain").
> The threshold stays the only amount control. The list below is the General voicing (v1); the table after it gives every
> voicing (`dsp/GlueComp.cpp`, design values).
- feed-forward, RMS detector (10 ms);
- ratio 3:1, 6 dB soft knee;
- program-dependent attack/release: two envelopes follow the reduction, fast (attack 10 ms, release 80 ms) and slow (attack
  150 ms, release 600 ms), and the deeper one wins. So a short burst recovers in about 80 ms, while sustained compression
  releases slowly (tested: `TestCompDynamic`);
- threshold −40…0 dB, where 0 dB means off;
- makeup = half the static gain reduction a −18 dBFS signal gets at this threshold;
- gain reduction is published for the panel's meter.

| Source | Detector | Ratio / knee | Attack fast / slow | Release fast / slow | Extra |
|---|---|---|---|---|---|
| General | RMS 10 ms | 3:1 / 6 dB | 10 / 150 ms | 80 / 600 ms | |
| Drums | peak | 4:1 / 6 dB | 30 / 200 ms | 120 / 400 ms | hit lift: a peak detector feeds a 0.5 ms and a 20 ms follower (shared 60 ms release); 0.7 × their gap in dB, up to +6 dB, scaled by threshold depth (full at −20 dB) |
| Vocals | RMS 5 ms | 3:1 / 10 dB | 5 / 120 ms | 60 / 800 ms | smooth, opto-like two-stage release |
| Heavy guitar | RMS 20 ms | 2:1 / 10 dB | 20 / 300 ms | 200 / 900 ms | gentle on dense material |
| Bass | RMS 30 ms | 4:1 / 6 dB | 15 / 200 ms | 120 / 500 ms | the detector window spans a 30 Hz cycle |
| Synth | RMS 10 ms | 2.5:1 / 6 dB | 8 / 150 ms | 100 / 600 ms | |

- Measured (host test `TestTransientKeep`, 48 kHz): 1 kHz hits with a 150 ms decay at −6 dBFS, threshold −24 dB. Punch =
  peak of the first 5 ms over the RMS 100–150 ms after the onset: **dry 10.2 dB, General 15.0 dB, Drums 21.6 dB.** General's
  10 ms attack already lets the start of a hit through; Drums adds the slow attack and the lift.
- Every voicing's steady-state reduction follows its own curve (± 0.6 dB, `TestCompSources`). Drums adds no lift on a steady
  tone (< 0.3 dB).

## EQ (per channel, 4 bands, RBJ Audio-EQ-Cookbook biquads)

| Band | Type | Frequency range | Gain | Q |
|---|---|---|---|---|
| LO | low shelf | 30–600 Hz | ±12 dB | fixed slope S = 1 |
| LO-MID | peaking | 60 Hz–2 kHz | ±12 dB | 0.5 + 0.1·\|gain dB\| |
| HI-MID | peaking | 500 Hz–12 kHz | ±12 dB | 0.5 + 0.1·\|gain dB\| |
| HI | high shelf | 1.5–16 kHz | ±12 dB | fixed slope S = 1 |

- A band at 0 dB is skipped.
- **In front of the bands (user, 2026-12-17): a high-pass and a low-pass, 24 dB/octave,** each a 4-position knob: HP Off / 60 / 120 / 240 Hz, LP Off / 12 / 8 / 5 kHz.
  4th-order Butterworth (two RBJ biquads, Q 0.541 and 1.307): −3.0 dB at the corner, −24.1 dB an octave past it, flat elsewhere, no bump. A change crossfades over 30 ms;
  Off is skipped, bit-exact. Tests: `TestEQFilters`.
- Coefficients are recomputed once per IO block from smoothed targets, never per sample.

## Preset table v1 (starting points, `dsp/GluePresets.cpp`)

| Stage | Soft | Medium | High | Full |
|---|---|---|---|---|
| Transformer (Interstage) | drive 0 dB, wet 50 % | +3 dB, 75 % | +6 dB, 100 % | +9 dB, 100 % |
| Tube (Tube2) | A 0.35 B 0.25, wet 50 % | A 0.50 B 0.45, 75 % | A 0.70 B 0.65, 100 % | A 0.90 B 0.85, 100 % |
| Desk (Channel9) | see below | | | |
| Tape (ToTape9) v2 | A 0.56 (+1.9 dB), B 0.72, D 0.15, G 0.30 | A 0.63 (+4.0 dB), B 0.74, D 0.20, G 0.35 | A 0.71 (+6.0 dB), B 0.77, D 0.25, G 0.40 | A 0.80 (+8.2 dB), B 0.79, D 0.30, G 0.45 |

- Desk options: Neve / API / SSL type, each at Medium = Drive 0.4 and High = Drive 0.6. Type constants from Channel9's
  `setParameter` (Neve iir 0.005832, slew threshold 0.334, low-pass 28.8 kHz; API 0.004096, 0.600, 27.2 kHz; SSL 0.004913,
  0.849, 23.0 kHz).
  > **Correction (2026-10-28, user):** the first table was Neve only, at Drive 0.2 / 0.4 / 0.6 / 0.8 for Soft…Full.
- Tape, all levels: C (Shape) 0.5, E (flutter speed) 0.5, F (bias) 0.5 = neutral, I (output) 0.5 = unity; H 0.63 = head
  bump at about 94 Hz (30 ips character).
  > **Correction (2026-10-28, user: "a little more bright, maybe 30 ips but with more saturation"):** v1 was A 0.50/0.56/0.63/0.71,
  > B 0.5, D 0.2–0.5, G 0.3–0.6, H 0.414 (bump 55 Hz, 15 ips).
- Level matching: `Presets::calibrate` normalises each stage's wet path and then the blend, so a −18 dBFS 1 kHz sine leaves
  every preset at −18 dBFS (± 0.5 dB, tested at 6 rates). It takes 111–138 ms per rate.

## Delay compensation (user, 2026-10-28: "delay compensation in bypassed channels to avoid phase issues")
- `Presets::calibrate` measures each stage's phase delay at 1 kHz, −18 dBFS, per option.
- A chain's latency is the rounded sum over its active stages; it can be negative where a stage leads in phase (the tape at
  176.4/192 kHz).
- Every channel is padded with a plain delay up to the largest latency of any combination:

  | Rate | Fixed latency | Worst deviation (`TestDelayCompensation`) |
  |---|---|---|
  | 44.1 / 48 kHz | 1 sample | 0.49 sample |
  | 88.2 / 96 kHz | 3 samples | 0.50 |
  | 176.4 / 192 kHz | 4 samples | 0.50 |

- **Every channel arrives with the same delay:** processed channels with any stages, switched-off channels, and the unit's
  bypass. Off and bypass stay bit-exact in value, just delayed.
- The device reports the unit's latency plus the fixed one, a constant per rate, so stage changes need no Core Audio
  reconfiguration and the DAW also aligns Glue with the unit's own inputs.
- **What delay can't remove:** each filter's frequency-dependent phase, and up to half a sample of rounding.
- Per-stage delays measured at 192 kHz (samples, 1 kHz):

  | Stage | Delay |
  |---|---|
  | Tube | +0.75 to +1.50 |
  | Desk | +1.6 (Neve), +1.9 (API), +2.3 (SSL) |
  | Tape | −0.5 to −2.1 |
  | Transformer | 0 |

  At 44.1/48 kHz the tape is the only one that counts (+0.9).

## THD of the strongest presets (`tools/glue-thd`, 48 kHz, 1 kHz sine, compressor off, EQ flat, 2026-10-28)
THD = harmonics 2–10 over the fundamental, over 1000 whole cycles.

| Preset | −18 dBFS | −12 dBFS | −6 dBFS | 0 dBFS | Character |
|---|---|---|---|---|---|
| dry (all Off) | 0.000 % | 0.000 % | 0.000 % | 0.000 % | — |
| Transformer Full | 0.000 % | 0.000 % | **9.4 %** | 9.0 % | clean, then a hard slew-limit edge (+9 dB drive into a 0.38 slew threshold) |
| Tube Full | 1.38 % | 3.02 % | 6.87 % | 23.3 % | mostly odd (H3 −37.5 dB at −18), some H2 (−51.5) |
| Desk Neve / API / SSL High | 0.044 % | 0.197 % | 1.37 % | 16.8 % | odd, with H2 rising when hot (−19.5 dB at 0 dBFS) |
| Tape Full | 1.41 % | 3.31 % | 13.0 % | 24.8 % | odd only (H2 below −90 dB) |
| All Full (any desk type) | 2.95 % | 6.59 % | 4.24 % | 21.6 % | the transformer's slew limit at the front lowers what reaches the rest at −6 dBFS |

- The three desk types measure the same on a steady 1 kHz tone at 48 kHz. Channel9's types differ in their transient clamp
  (Neve 0.334, API 0.600, SSL 0.849) and in a high-frequency filter that only acts at 88.2 kHz and above, not in the saturation
  curve.

## Colour v2 (user, 2026-10-28: "the colour buttons need to be in the path of every channel")
- **Finding.** The stages were in every channel's path: each one alone changed all 16 channels through the driver code (driver
  test "colour: … changes every channel"). But Transformer and Tube were voiced for near full scale. On the user's drum loop at
  −12 dBFS peaks:
  - Transformer Full changed the signal by −31.7 dB and Tube Full by −28.9 dB (energy of the difference over the dry signal),
    almost inaudible;
  - Tube Soft by −54.9 dB, inaudible.
- **Re-voiced.** `tools/glue-voice` finds the drive into each preset that reaches a target at −12 dBFS peaks; the wet path stays
  normalised, so the level is still matched.
  - **Transformer** (on the drum loop): Soft +11.0, Medium +12.3, High +14.1, Full +17.4 dB, for a change of
    −36 / −30 / −24 / −18 dB.
  - **Tube:** +6.7 / +7.3 / +8.4 / +7.0 dB, for THD of 0.3 / 1 / 3 / 8 %.
  - **Desk** (every type): Medium +6.5, High +8.0 dB, for THD of 1 / 3 %.
  - **Tape** unchanged: its v2 presets already exceed the targets.
- **Global Drive** (user, 2026-10-28): 0…+18 dB more into every colour stage, taken back after it, so the level stays about the
  same (`TestDrive`: +12 dB on Tube Medium more than doubles the THD, level within 3 dB). Plist key `"drive"`; the app's slider
  is in the global card.
- **THD after v2** (1 kHz, 48 kHz, `tools/glue-thd`):

  | Preset | −18 dBFS | −12 dBFS | −6 dBFS | 0 dBFS |
  |---|---|---|---|---|
  | Transformer Full | 3.2 % | 10.0 % | 7.5 % | 4.3 % |
  | Tube Full | 3.5 % | 8.0 % | 25.8 % | 36.4 % |
  | Desk High (any type) | 0.35 % | 3.0 % | 24.5 % | 42.7 % |
  | Tape Full | 1.4 % | 3.3 % | 13.0 % | 24.8 % |
  | All Full | 3.5 % | 4.4 % | 22.7 % | 40.0 % |

## Tuning log
- **2026-10-28, tape v2** (user, after listening to `bateria.mp3` through `glue-listen`). Measured at 48 kHz, flutter off,
  response at −18 dBFS relative to 1 kHz, harmonics of a −6 dBFS 1 kHz sine:

  | Level | 10 kHz v1 → v2 | 5 kHz v2 | 80 Hz v1 → v2 | THD (H3 dominant) v1 → v2 |
  |---|---|---|---|---|
  | Soft | −1.3 → +0.5 dB | +0.9 | −1.1 → +1.9 | −38.8 → −31.2 dB |
  | Medium | −1.8 → +0.5 | +1.0 | −0.4 → +2.4 | −35.3 → −27.9 |
  | High | −2.7 → +0.5 | +1.3 | +0.6 → +2.7 | −31.6 → −24.2 |
  | Full | −4.0 → +0.5 | +1.5 | +1.4 → +2.8 | −27.8 → −17.7 |

  The Tilt per level came from a search for +0.5 dB at 10 kHz. ToTape9's saturation is symmetric, so the harmonics are odd
  (2nd below −90 dB).

## Colour v3 (user, 2026-12-17: "calibrate it as analog things. 0 is around -18 dBFS and saturation and compression start occurring around here with maximum values in 0 dBFS")
- **What v2 did** (measured 2026-12-17, 1 kHz, 48 kHz): the transformer did nothing at 100 Hz, switched on abruptly and peaked at −12 to −6 dBFS,
  then fell; the tube hard-clipped from −9 dBFS (Full 36 % at 0 dBFS); the desk was clean to −15 and then a wall (High 43 %); only the tape climbed.
- **Operating level:** 0 VU = −18 dBFS (sine peak). Presets are level-matched there. One ladder for every stage, THD of a 0 dBFS sine: Soft 3 %,
  Medium 8 %, High 15 %, Full 25 % (transformer and tape Full 20 %: they flatten beyond that). `tools/glue-voice` finds the drives.
- **THD by input level** (%), at 1 kHz; the transformer at 50 Hz:

  | Preset | −24 | −18 | −12 | −6 | −3 | 0 dBFS | compression at 0 dBFS |
  |---|---|---|---|---|---|---|---|
  | Transformer Soft / Full | 0.17 / 0.94 | 0.33 / 2.0 | 0.67 / 4.4 | 1.4 / 10 | 2.0 / 15 | 3 / 20 | −0.3 / −5.6 dB |
  | Tube Soft / Full | 0.15 / 0.71 | 0.31 / 1.5 | 0.65 / 3.3 | 1.4 / 7.5 | 2.0 / 16 | 3 / 25 | −1.0 / −6.6 dB |
  | Desk Neve / API / SSL High | 0.04 / 0.03 / 0.01 | 0.17 / 0.10 / 0.04 | 0.68 / 0.43 / 0.17 | 2.9 / 2.1 / 1.2 | 6.5 / 5.2 / 3.9 | 15 | −3.0 / −2.6 / −2.2 dB |
  | Tape Soft / Full | 0.15 / 0.39 | 0.23 / 0.81 | 0.52 / 1.8 | 1.2 / 4.5 | 1.8 / 9.9 | 3 / 20 | −0.3 / −3.8 dB |

- **Desk types** now differ: Channel9's Drive sets the knee (Neve 1.0, API 0.8, SSL 0.6), the gain into it sets the maximum.
- **Transformer:** own code (`dsp/GlueTransformer.*`), from how a core works: flux = the integral of the voltage (one-pole, corner 150–300 Hz), the flux
  saturates (tanh, slightly off centre for some second harmonic), the output is its derivative. Small signals come out flat (0.0 dB from 20 Hz to 20 kHz)
  with no delay. Airwindows Coils2 was tried first: right saturation, but a −5 dB (High) to −10 dB (Full) notch at 2.5 kHz.
- **Drive** (0…+18 dB) is no longer taken back after the stages: −18 dBFS with +12 dB of Drive gives what −6 dBFS gives, distortion and level
  (`TestDrive`). Taking it back, as v2 did, pulls the ceiling down with every dB. The compressor's threshold and the EQ don't see it. It has no effect while
  every stage is Off.
- **Output** (−12…0 dB, 0 dB to start with; plist key `"out"`): one gain after the last stage, on every channel, ramped over a block; exactly 1 at 0 dB.
- **A snare recorded at −10 dBFS peak, tube High, tape Full, Drive +12 dB** (`TestSmashedSnare`): peak −5.7, body −12.2 dBFS at Output 0 dB, the default; −11.7 and −18.2
  at −6 dB. Crest 10.7 → 6.5 dB.
- **Sample rates:** the ladder holds at all six, except the tape at 176.4/192 kHz, which saturates a little more (Soft 5 % instead of 3 %): ToTape9's own behaviour.

## Compressor v2 (user, 2026-12-17: "SSL, Distressor, Fairchild, LA-2a, 1176 and the most suitable settings"; "i need it to work on low latency")
- **What v1 did** (measured on simulated sources, threshold −24 dB): one algorithm with six sets of numbers; 7–30 ms to 63 % of the reduction; 0.8–1.15 s to recover after a hit; no voicing
  lowered the crest of any source; the Drums lift reached its 6 dB limit on all six sources; Synth and General within 0.3 dB of each other.
- **v2** (`dsp/GlueComp.*`): a gain cell with a held peak detector and two memories. "Auto": the slow memory keeps a share of the reduction, so it lets go fast after a hit and slowly after a long
  note. "Opto": half fast, half slow, slower the longer it has worked. Vari-mu: what gets through approaches a fixed amount over the threshold. Behaviour after the units' published figures; not
  circuit models. Design values, to tune by ear.

  | Source | After | Attack (63 %) | Half back after a hit | 90 % back after a long note | Expander |
  |---|---|---|---|---|---|
  | General | SSL G bus, 2:1, auto | 10 ms | 110 ms | 2.6 s | – |
  | Dst Guitars | SSL G bus, 2:1, auto | 30 ms | 115 ms | 2.6 s | – |
  | Kick & Toms | SSL E channel, 4:1 | 13 ms | 131 ms | 0.37 s | lifts 3 dB, lowers the gaps 8 dB |
  | Snare | SSL E channel, 4:1 | 9 ms | 86 ms | 0.25 s | lifts 5 dB into the clipper, lowers the gaps 4 dB |
  | Overheads | Fairchild 670, position 1 | < 0.3 ms | 134 ms | 1.6 s | – |
  | Rooms | Distressor "Nuke", 20:1 | 0.1 ms | 50 ms | 0.35 s | – |
  | Bass | 1176, 4:1 | 0.9 ms | 221 ms | 1.2 s | lifts 2 dB |
  | Vocals | 1176 (6 dB above the threshold) into LA-2A | 1 ms | 62 ms | 0.56 s | – |

- **No latency:** no look-ahead and no oversampling (`TestCompNoLatency`). Aliases of a 7.1 kHz tone at −10 dBFS, threshold −30 dB: −63 dB (Rooms), −69 dB (Overheads), under −75 dB elsewhere.
- **Expander:** the lift follows how hard that hit is compressed; the gaps start 10 dB under the threshold, 2:1.
- **Snare clipper** (user: "some ultra fast modern clipping waves in the snare transients"): while a hit is lifted, the top of its wave is cut by 1.2 times the lift. Threshold −28 dB: the first 10 ms
  come out 1.2 dB louder at the same peak.
- **Makeup** gives back what a 0 VU signal loses; half of it for the two SSL E sources, whose hits pass. Makeup and lift never take a peak over −0.5 dBFS (`TestCompCeiling`).
- **Stereo link:** one side-chain driven by the louder side.

## Phase align (user, 2026-12-17: "compensate the samples to align all drum channels"; "room only polarity and alignment between themselves"; 2026-12-18: below)
> **Correction (2026-12-18, user):** "kick must align kick in and kick out transient and body phase between them. the toms no need to be touched ... the snare sound must be huge. no need to
> time snare and other mics, but need to align phase with Overheads and hi-hat bleed for sure." The kit is aligned in groups: the snare mics with the hi-hat and overheads (to the latest of them);
> Kick In with Kick Out from a second pass of kick hits (1.5–8 kHz for the time, 40–250 Hz for the polarity), the later one at the wait; rooms with each other; toms and the rest only wait
> (`AlignMeter::Combine`, `RolesFor`). The first version moved every kit mic to the latest one; the text below describes it where it differs.
- `dsp/GlueAlign.*` listens to eight single snare hits (over −42 dBFS, at least 250 ms apart, within 12 dB of the loudest). Per hit and channel: the normalised correlation with Snare Top against the
  lag, −4 to +35 ms, in two bands. 700 Hz–7 kHz gives the time (the first peak within 75 % of the highest); 120 Hz–3 kHz at that time gives the polarity and the match. The snare bottom is inverted by definition.
- The kit waits for its latest microphone, at most 10 ms. Rooms: the same wait, plus what lines them up with each other. A channel that hardly hears the snare, or is too far, only waits.
- The driver reads each channel that much further back in the kext's ring: whole samples, no extra memory. The wait is part of the latency the DAW is told, also while ALIGN is off, so switching it
  changes nothing else. The measuring run has its own thread, user client and isoch reference (`driver/src/GlueAlignRun.*`).
- Simulated kit (`align_tests`, 44.1, 48 and 96 kHz): every microphone within a sample or two, every polarity right.
> **Correction (2026-12-18, user):** "every piece need to be compensated to the original distance ... the zero reference is the first one ... anything untouched, move 3ms.
> that way we have the performance almost untouched but with the relative phases aligned". Every channel waits the largest spread inside a group; in each group the microphone that
> hears its drum first keeps exactly that wait (Snare Top, Kick In, the nearer room) and the later ones are read sooner to meet it. So the close mics keep the performance's timing,
> 3 ms later as a whole, and the distant ones move toward them. Before, the latest of a group kept still and the closer ones were delayed past it.
- Simulated kick (`align_tests` "groups"): Kick Out 1.35 ms after Kick In and inverted; found 1.33 ms and inverted, at 48 and 96 kHz.

## FX buses (user, 2026-12-17: "three FX buses ... up to four parameters each and one send fader in each channel")

### Choice of algorithms
18 open-source candidates measured on the dev Mac (2026-12-17; impulse and noise at 48 kHz, defaults). Echo density = share of samples outside one standard
deviation in a 20 ms window, 1 = fully dense; ringing = the highest tail partial over its neighbourhood.

| Candidate (licence) | Echo density at 20 ms | Ringing | CPU |
|---|---|---|---|
| **Airwindows kPlate140** (MIT) | 0.89 | 13.7 dB | 3.4 % |
| Airwindows kPlateA–D (MIT) | 0.93–0.98 | 21–26 dB | 5.6–6.2 % |
| **Airwindows kWoodRoom** (MIT) | 1.04 | 15.9 dB | 1.8 % |
| dattorro-verb by el-visio (MIT) | 0.62 | 15.3 dB | 0.9 % |
| Airwindows VerbTiny / ClearCoat / CreamCoat (MIT) | 0.20 / 0.40 / 0.51 | 12 / 26 / 18 dB | 1–3 % |

GPL projects (Dragonfly Reverb, ChowTape, RoomReverb, aelapse ...) can't be combined with PolyForm NC. The Echoplex projects found have no licence. Airwindows
TapeDelay2 was rejected: it reads its buffer at the nearest sample, which leaves a residue 14 to 37 dB under a 5 kHz tone.

### Plate and Room
- The networks are ports (`dsp/AirwindowsVerbs.*`), identical to the originals when the originals' resampling is put around them (G15). One slip of kWoodRoom is fixed
  (its right channel advances the wrong counter, so one of 36 paths is silent and another has no delay).
- **Resampling:** the networks run at 22.05 or 24 kHz, as the originals do at 44.1 and 48 kHz, but at every device rate, so they sound and cost the same. The originals'
  averaging leaves mirror images above 12 kHz only 8 dB down; Glue uses 32-tap polyphase FIRs (images and aliases under −50 dB in the test).
- **The sends are always cut below 120 Hz** (user, 2026-12-17): 24 dB/octave, in front of the network, so the lows never enter its feedback. The plate's Low Cut knob starts there
  (120–600 Hz); the room's is fixed. Measured returns against 500 Hz: 60 Hz −23 dB (Plate) and −22 dB (Room), 40 Hz −39 and −33 dB. The Echo is not a reverb and keeps a gentle 80 Hz high-pass in its loop, and its send is cut under 80 Hz (below).
- **Plate:** the original re-launches the deep lows 16000 network samples later (0.7 s at 48 kHz, 0.1 s at 192 kHz), a second hit after a kick; here 30 ms. Decay sets the
  feedback from one pass = 2130 ticks (measured), Tone the in-loop averaging and the return's low-pass (1.5–11 kHz).
- **Room:** Size scales the 36 late delays, Distance picks the early-reflection set and the early/late balance; the in-loop damping is Glue's own.
- Measured decay (500 Hz): Plate 0.8 → 0.81 s, 2 → 2.07, 6 → 5.9; Room 0.2 → 0.19, 0.6 → 0.58, 2.5 → 2.43. A mono send comes back with a left/right correlation of 0.1.

### Echo
- Own tape loop (`dsp/GlueEcho.*`): 6-point Lagrange read at a moving position; in the loop, TapeHack's curve (Airwindows, MIT) on the way in, a low-pass (1.5–9 kHz, Tone)
  and a 110 Hz high-pass on the way out.
- **Wobble** follows the measured unit in S. Arnardottir, J. Abel, J. O. Smith, "A Digital Model of the Echoplex Tape Delay" (AES 125, 2008): 2.5 and 5 Hz (pinch wheel) and
  26 Hz (capstan) plus a drift; amplitudes 0.75, 0.15 and 0.15 ms as read from its graphs by R. Russo, "Faust Model of the Echoplex Tape Delay". The AES paper itself was
  not read (paywalled): **second-hand figures**. 70 % is that unit; the default 25 % is an eighth of it (design value).
- Repeats at 100 % is a loop gain of 1.25: self-oscillation from about 80 %, held by the saturation (peak under 1.2 in the test). Moving Time slides the head, so the pitch bends.
- **The send** (user, 2026-12-18): 24 dB/octave under 80 Hz on every Echo send; lo-fi by default (24 dB/octave low-pass at 4 kHz), switched off per channel with a right-click on the Echo knob. The driver sums lo-fi and full-range sends apart and filters each sum once (`GlueDevice::echoSends`). The loop's own high-pass moved from 110 to 80 Hz.

### Sends and returns
- A send is taken after the channel's chain and before the Output, so the effects hear the analog level; the Output then applies to the returns.
- Each channel has one level per bus and an on/off for each; the level is kept while a send is off.
- Single channel: −3 dB to each side; linked pair: left and right. Steady noise comes back as loud as it was sent (± 1 dB) at the default settings.
- A bus runs in the same cycle as the channels (no added latency; the resampling adds 1.3 ms inside the reverbs' onset) and sleeps after 2 s of silence under −120 dBFS.
- **CPU, all three running:** 3.1 % of one core on the dev Mac, 4.3 % on the High Sierra iMac (48 kHz).
