# OpenAudio Glue 1.1 — User Manual

For OpenAudio Glue **1.1.0** with the M-Audio FireWire 1814. Written 2026-12-22.

The screenshots come from the app's demo mode (two simulated FW1814s, band names from the Names menu). Every figure marked *measured* was
measured on the 1.1.0 processing code with `tools/glue-manual` (see [Appendix A](#appendix-a--how-the-figures-were-measured)). The voicings are
design values: they match their targets in the measurements but have not yet been tuned by ear on the interface.

---

## Contents

1. [Introduction](#1-introduction)
2. [Requirements, installation and removal](#2-requirements-installation-and-removal)
3. [Setting up the DAW](#3-setting-up-the-daw)
4. [Signal flow and levels](#4-signal-flow-and-levels)
5. [The window at a glance](#5-the-window-at-a-glance)
6. [The header](#6-the-header)
   - 6.1 [Unit tabs](#61-unit-tabs) · 6.2 [Status line](#62-status-line) · 6.3 [ALIGN and …](#63-align-and-) · 6.4 [BYPASS](#64-bypass) · 6.5 [Create / Remove Dual Glue](#65-create--remove-dual-glue)
7. [Global Colour](#7-global-colour)
   - 7.1 [How to read the THD tables](#71-how-to-read-the-thd-tables) · 7.2 [Transformer](#72-transformer) · 7.3 [Tube](#73-tube) · 7.4 [Desk](#74-desk) · 7.5 [Tape](#75-tape) · 7.6 [Drive](#76-drive) · 7.7 [Output](#77-output) · 7.8 [Stacking the stages](#78-stacking-the-stages)
8. [The FX buses](#8-the-fx-buses)
   - 8.1 [What is common to the three](#81-what-is-common-to-the-three) · 8.2 [Plate](#82-plate) · 8.3 [Echo](#83-echo) · 8.4 [Room](#84-room)
9. [The channel card](#9-the-channel-card)
   - 9.1 [Number, name and routing](#91-number-name-and-routing) · 9.2 [ON](#92-on) · 9.3 [Ø polarity](#93-ø-polarity) · 9.4 [LINK](#94-link) · 9.5 [Source](#95-source) · 9.6 [HP and LP](#96-hp-and-lp) · 9.7 [Threshold](#97-threshold) · 9.8 [Meters](#98-meters) · 9.9 [EQ graph](#99-eq-graph) · 9.10 [FX sends](#910-fx-sends)
10. [The compressor sources in detail](#10-the-compressor-sources-in-detail)
11. [Drum Phase Align](#11-drum-phase-align)
12. [Menus](#12-menus)
13. [Mouse and keyboard reference](#13-mouse-and-keyboard-reference)
14. [Specifications](#14-specifications)
15. [Messages and known limits](#15-messages-and-known-limits)
- [Appendix A — How the figures were measured](#appendix-a--how-the-figures-were-measured)
- [Appendix B — Credits](#appendix-b--credits)

---

## 1. Introduction

Glue adds a second Core Audio input device for each FireWire 1814, called **"FireWire 1814 Glue"**. It carries the same inputs as the interface,
each one already through an analog-style channel strip: transformer, tube, filters and EQ, compressor, console colour and tape. The DAW records
the result, so the colour is printed while you track, as it would be with a console in front of the converters.

Each Glue device also carries **three stereo FX returns** (Plate, Echo, Room), fed by per-channel sends, as six extra input channels.

Glue does not touch the interface's own device. "FireWire 1814" is still there, unchanged, and you can record raw and processed inputs
together.

The **OpenAudio Glue** app is where every setting is made. It is a standalone application. The main OpenAudio control panel (2.2 or later) has
a menu item that opens it.

---

## 2. Requirements, installation and removal

| | |
|---|---|
| Interface | M-Audio FireWire 1814 (one or two units). Other models get no Glue device. |
| Driver | the OpenAudio BeBoB MAFW package with driver 0.4.0 or later (package 0.6.0 or later), the version that has the Glue tap |

**Install.** Open the disk image and run **Install OpenAudio Glue.pkg**. The package:
- checks that the OpenAudio driver with the Glue tap is installed, and stops with a message if it is not;
- removes an earlier Glue (an update in place), then checks that nothing of it is left, copies of the app under other names included; if
  something is left it stops before writing anything;
- installs the plug-in (`/Library/Audio/Plug-Ins/HAL/OpenAudioGlue.driver`), the app in `/Applications` (it appears in Launchpad) and an
  uninstaller in `/Library/Application Support/OpenAudio Glue/`;
- restarts Core Audio, so audio stops for a moment. Close the DAW first.

It never touches the main OpenAudio package's files.

**Remove.** Run the **Uninstall** app from the disk image. It removes the aggregate devices Glue made, the plug-in, the app and the uninstaller, then
restarts Core Audio. Aggregates you made yourself stay.

---

## 3. Setting up the DAW

The Glue device has inputs only. To record through it and play back through the interface, choose the aggregate device **"FireWire 1814 + Glue"** in the DAW:
- first the inputs of **FireWire 1814 Glue**, then the raw inputs of **FireWire 1814**;
- the outputs of **FireWire 1814**;
- **FireWire 1814** as the clock source.

With one unit the installer creates it. If the unit is off during the install, the app creates it a few seconds after the unit appears.

Glue runs on the interface's own clock and timestamps, so the two stay sample-locked. Glue reports its latency to Core Audio, the interface's
own latency included (the header shows it; see [6.2](#62-status-line)), so the DAW places Glue's inputs correctly against its own playback.

**Input channels of one Glue device (ADAT mode, 16 inputs):**

| Glue inputs | Carry |
|---|---|
| 1–8 | the unit's analog inputs 1–8, processed |
| 9–16 | the ADAT inputs 1–8, processed |
| 17–18 | Plate return, left and right |
| 19–20 | Echo return, left and right |
| 21–22 | Room return, left and right |

The returns always follow the unit's own inputs. When the unit runs in another digital mode or rate it has fewer inputs, and the returns move
up. Each FX card shows where its return is (see [8](#8-the-fx-buses)).

**Two FW1814s.** With two units, **Create Dual Glue** in the header creates one aggregate, **"Dual FireWire 1814 Glue"**:

| Dual Glue inputs | Carry |
|---|---|
| 1–22 | unit A's Glue device (16 processed inputs, then its 6 FX returns) |
| 23–44 | unit B's Glue device |
| 45–76 | the raw inputs of both units, untouched: a safety copy |
| outputs 1–24 | unit A's outputs, then unit B's |

A and B follow the order of the main panel's Dual window. Since 1.1.0, unit B starts at input 23 (it was 17 in 1.0) and the raw copies at 45 (it
was 33). Sessions made with 1.0 need their inputs mapped again.

---

## 4. Signal flow and levels

Per input channel, in this order:

```
input ─► Phase align ─► Ø ─► Transformer ─► Tube ─► HP/LP ─► EQ ─► Compressor ─► Desk ─► Tape ─► Output ─► Glue input n
                                                                                              │
                                                                                              └─► sends ─► Plate / Echo / Room ─► Output ─► returns
```

- **Phase align** (delay per channel) and **Ø** come first, so everything after hears aligned drums.
- **Drive** raises the level into the four colour stages, and the result stays that much louder. The EQ and the compressor work at the
  recorded level, so they do not see it.
- The **sends** are taken after Tape and before Output, so the effects hear the same analog level the colour stages work at. Output then
  applies to the returns too, so the dry/wet balance does not change when you move Output.

**Operating level: 0 VU = −18 dBFS** (a sine with its peak at −18 dBFS). It is calibrated like analog gear:
- every colour preset leaves a 0 VU signal at the same level (level-matched to within ±0.5 dB, tested at every rate);
- saturation and compression start around 0 VU and reach their maximum at 0 dBFS.

So for a clean, glued sound, record with peaks around −18 to −12 dBFS. To smash a source, record it hotter (peaks around −10 dBFS) and/or raise
**Drive**, then bring the result down with **Output**.

**Latency.** Glue keeps every channel at the same delay, whatever it has switched on, so nothing moves in phase against anything else:
- the colour stages add a fixed delay: 1 sample at 44.1/48 kHz, 3 at 88.2/96 kHz, 4 at 176.4/192 kHz (*measured*). Every channel waits that long, processed or not;
- the drum phase align adds a common wait of up to 10 ms, for every channel of the unit, whether ALIGN is on or off ([11](#11-drum-phase-align));
- the compressor, the filters, the EQ and the FX buses add none (no look-ahead, no oversampling).

---

## 5. The window at a glance

![The OpenAudio Glue window, unit A](images/manual/01-window.png)

*Figure 1 — The window. Top to bottom: the header, the Global Colour card, the three FX buses, the channel cards (six per row; eight in the Full
HD layout).*

| Area | What it holds | Section |
|---|---|---|
| Header | title, unit tabs, status, ALIGN, …, BYPASS, Create/Remove Dual Glue | [6](#6-the-header) |
| Global Colour | Transformer, Tube, Desk, Tape, Drive, Output: for every channel of the selected unit | [7](#7-global-colour) |
| FX buses | Plate, Echo, Room: four knobs and a return meter each | [8](#8-the-fx-buses) |
| Channel cards | one per input: ON, Ø, LINK, compressor, filters, EQ, three sends | [9](#9-the-channel-card) |

The app writes settings to the Glue device as you move a control (at most every 33 ms while dragging). The device keeps them in Core Audio's
storage per unit, so they come back after a restart, with or without the app open. Channel names are kept by the app, per unit.

---

## 6. The header

![The header](images/manual/02-header.png)

*Figure 2 — The header with two units: tabs A and B, the status line, ALIGN, …, BYPASS, Create Dual Glue.*

### 6.1 Unit tabs
Shown only when there are two Glue devices. Each tab is named **A** or **B** and the last four digits of the unit's GUID. Click a tab to show
that unit's settings. Global Colour, FX buses, cards, ALIGN and BYPASS all apply to the unit shown.

### 6.2 Status line
`FireWire 1814 Glue · running · 48 kHz · 16 inputs · latency 114`
- **running / idle:** whether a client is streaming from the Glue device;
- the **rate** and the number of **inputs** of the unit (they follow the unit's rate and digital mode);
- **latency:** the input latency the Glue device reports to Core Audio, in samples. It includes the interface's own latency, Glue's fixed
  delay and the phase align's wait.

### 6.3 ALIGN and …
**ALIGN** switches the drum phase align on (green) and off. Before the first measurement there is nothing to switch, so ALIGN opens the
measuring window instead. **…** always opens it, to measure again or to change the parts. Details in [11](#11-drum-phase-align).

### 6.4 BYPASS
The unit's bypass (lit when on). Every channel passes through untouched: no colour stage, no filter, EQ or compressor, no Ø, no phase align.
- The common delay is kept, so the timing in the DAW does not jump when you switch BYPASS.
- Output still applies; at 0 dB a bypassed channel is bit-identical to the interface's own input.
- The FX sends stop, and the tails already in the buses ring out.

Use it to compare the processed sound with the raw one at the same position in time.

### 6.5 Create / Remove Aggregate, Create / Remove Dual Glue
With one unit: creates or removes "FireWire 1814 + Glue" (see [3](#3-setting-up-the-daw)). Once removed, it comes back only with this button
or a new install.

With two units it creates (or removes) the "Dual FireWire 1814 Glue" aggregate described in [3](#3-setting-up-the-daw). Once it
exists, every card's routing line also shows the channel's number in the aggregate.

![The header with the Dual Glue aggregate](images/manual/02b-header-dual.png)

*Figure 3 — With the Dual Glue aggregate the button reads "Remove Dual Glue".*

---

## 7. Global Colour

![The Global Colour card](images/manual/03-global.png)

*Figure 4 — Global Colour: four stage selectors, Drive and Output.*

These controls apply to **every channel of the selected unit**. Each colour stage is a row of buttons. **Off** removes the stage completely:
it is not run at all.

| Control | Options | What it is |
|---|---|---|
| Transformer | Off · Soft · Medium · High · Full | an input/output transformer core: low-frequency saturation |
| Tube | Off · Soft · Medium · High · Full | a triode stage: soft, mostly odd-order saturation that compresses |
| Desk | Off · Neve M · Neve H · API M · API H · SSL M · SSL H | the console channel and bus: Neve, API or SSL character at Medium or High |
| Tape | Off · Soft · Medium · High · Full | a tape machine at 30 ips: head bump, gentle top lift, flutter, odd-order saturation |
| Drive | 0 … +18 dB | more level into the four stages |
| Output | −12 … 0 dB | the level after the last stage, for every channel |

### 7.1 How to read the THD tables
Each stage's table below gives, for a sine at the input level shown (dBFS peak; −18 = 0 VU):
- **THD:** harmonics 2 to 10 against the fundamental, in %;
- **H2 / H3:** the second and third harmonics alone, in dB under the fundamental. H2 (even) sounds thick and warm, H3 (odd) sounds denser,
  more forward and edgy;
- **compression at 0 dBFS:** how much quieter the fundamental comes out than it went in, at the top of the scale. This is the "glue" the
  stage adds on peaks.

The ladder all four stages are calibrated to, THD at 0 dBFS: **Soft 3 %, Medium 8 %, High 15 %, Full 20–25 %**. At 0 VU each preset is
level-matched, so switching presets changes the colour, not the loudness.

All values *measured*, 48 kHz, Drive 0 dB, the stage alone, compressor off, EQ flat.

### 7.2 Transformer
**What it does.** It models how a transformer core behaves, not a particular unit. The core's magnetic flux follows the *integral* of the
voltage, so for the same level a low note drives the core much harder than a high one. When the flux nears saturation, the core flattens it
(a smooth `tanh` curve, slightly off centre for a little even harmonic, the core's remanence); the output is the change of that flux. The
results:
- **lows saturate first.** At the same level, a 50 Hz tone gets about twice the distortion of a 1 kHz tone. Highs stay clean, except that
  they are modulated by a low note that is already saturating the core;
- small signals pass **exactly flat** (0.0 dB from 20 Hz to 20 kHz, *measured*), with no delay;
- each level raises the drive and the core's corner frequency (Soft 150 Hz, Medium 200, High 250, Full 300 Hz), so the higher levels let
  more of the low mids reach the saturation.

**Character:** thicker, rounder lows that stop growing on loud kicks and bass notes; a mix of H2 and H3, with H2 leading at moderate levels.

*THD at 50 Hz (where a core saturates):*

| Preset | −24 | −18 | −12 | −6 | −3 | 0 dBFS | H2 / H3 at 0 dBFS | compression at 0 dBFS |
|---|---|---|---|---|---|---|---|---|
| Soft | 0.17 % | 0.34 % | 0.67 % | 1.4 % | 2.0 % | 3.0 % | −32 / −35 dB | −0.3 dB |
| Medium | 0.37 % | 0.74 % | 1.5 % | 3.3 % | 5.1 % | 8.0 % | −28 / −23 dB | −1.6 dB |
| High | 0.64 % | 1.3 % | 2.8 % | 6.6 % | 10 % | 15 % | −28 / −17 dB | −3.7 dB |
| Full | 0.94 % | 2.0 % | 4.4 % | 10 % | 15 % | 20 % | −30 / −15 dB | −5.7 dB |

*THD at 1 kHz:*

| Preset | −18 | −6 | 0 dBFS | H2 / H3 at 0 dBFS |
|---|---|---|---|---|
| Soft | 0.09 % | 0.36 % | 0.73 % | −43 / −60 dB |
| Medium | 0.27 % | 1.1 % | 2.3 % | −34 / −41 dB |
| High | 0.58 % | 2.5 % | 5.7 % | −28 / −28 dB |
| Full | 1.0 % | 4.8 % | 12 % | −24 / −19 dB |

### 7.3 Tube
**What it does.** A port of Airwindows **Tube2** (Input 1.0, Tube 0.85 at every level; the level sets the gain into it). Tube2 is an
asymmetric tube-style curve with a slew-dependent part, so loud, fast peaks are rounded more than slow ones.

**Character:** the most "compressing" of the four at low levels. Mostly odd-order (H3 leads by 15–20 dB), with some H2. It already compresses
by 1–2 dB at −6 dBFS on the higher settings, so it tames peaks and brings the body forward; at Full and 0 dBFS it is clearly driven.
Frequency response: flat (within 0.01 dB, 30 Hz–20 kHz, *measured*).

| Preset | −24 | −18 | −12 | −6 | −3 | 0 dBFS | H2 / H3 at 0 dBFS | compression at 0 dBFS |
|---|---|---|---|---|---|---|---|---|
| Soft | 0.15 % | 0.31 % | 0.64 % | 1.4 % | 2.0 % | 3.0 % | −43 / −31 dB | −1.0 dB |
| Medium | 0.36 % | 0.74 % | 1.6 % | 3.5 % | 5.2 % | 8.0 % | −34 / −22 dB | −2.5 dB |
| High | 0.47 % | 0.98 % | 2.1 % | 4.7 % | 7.2 % | 15 % | −37 / −17 dB | −3.9 dB |
| Full | 0.70 % | 1.5 % | 3.3 % | 7.5 % | 16 % | 25 % | −41 / −12 dB | −6.6 dB |

### 7.4 Desk
**What it does.** A port of Airwindows **Channel9**, the console-channel model, with its three console types:

| Option | Type | Knee (Channel9 Drive) | What differs |
|---|---|---|---|
| Neve M / Neve H | Neve | 1.0: starts earliest and softest | the strongest low-end roll-off; the softest transient clamp |
| API M / API H | API | 0.8 | in between |
| SSL M / SSL H | SSL | 0.6: stays clean longest, then hits harder | the hardest transient clamp; a slight lift at the very top (+0.25 dB at 20 kHz at 48 kHz) |

**M** (Medium) and **H** (High) of each type reach 8 % and 15 % THD at 0 dBFS. What separates the three types is *how* they get there:
- **Neve** starts early and soft, with the most H2: warm and thick from the middle levels up;
- **API** starts a little later;
- **SSL** stays nearly clean up to −6 dBFS and then rises steeply: punchy and clean until pushed.

Each type also has the original's transient clamp: a limit on how fast the signal may change, softest on Neve (0.334), then API (0.600), then
SSL (0.849). It acts on sharp transients, not on a steady tone. The original's ultrasonic low-pass acts only at 88.2 kHz and above.

*THD at 1 kHz:*

| Preset | −24 | −18 | −12 | −6 | −3 | 0 dBFS | H2 / H3 at 0 dBFS | compression at 0 dBFS |
|---|---|---|---|---|---|---|---|---|
| Neve M | 0.03 % | 0.10 % | 0.40 % | 1.7 % | 3.6 % | 8.0 % | −28 / −23 dB | −1.7 dB |
| Neve H | 0.04 % | 0.17 % | 0.68 % | 2.9 % | 6.4 % | 15 % | −21 / −18 dB | −3.0 dB |
| API M | 0.02 % | 0.07 % | 0.28 % | 1.2 % | 2.9 % | 7.9 % | −28 / −24 dB | −1.5 dB |
| API H | 0.03 % | 0.10 % | 0.43 % | 2.0 % | 5.2 % | 15 % | −21 / −19 dB | −2.6 dB |
| SSL M | 0.01 % | 0.03 % | 0.12 % | 0.69 % | 2.1 % | 7.8 % | −27 / −24 dB | −1.2 dB |
| SSL H | 0.01 % | 0.04 % | 0.18 % | 1.2 % | 3.9 % | 15 % | −21 / −19 dB | −2.2 dB |

*Small-signal response (−30 dBFS), relative to 1 kHz:*

| Type | 30 Hz | 50 Hz | 100 Hz | 200 Hz | 10 kHz | 20 kHz |
|---|---|---|---|---|---|---|
| Neve | −1.7 dB | −0.7 | −0.2 | 0.0 | 0.0 | 0.0 |
| API | −0.9 dB | −0.4 | −0.1 | 0.0 | 0.0 | 0.0 |
| SSL | −1.2 dB | −0.5 | −0.1 | 0.0 | 0.0 | +0.25 |

Desk is the only stage that adds **even harmonics comparable to the odd ones** when pushed (H2 within 3–5 dB of H3 at 0 dBFS).

### 7.5 Tape
**What it does.** A port of Airwindows **ToTape9** with its nine controls set per level:

| | Soft | Medium | High | Full |
|---|---|---|---|---|
| Tilt (B) | 0.70 | 0.72 | 0.74 | 0.76 |
| Flutter depth (D) | 0.15 | 0.20 | 0.25 | 0.30 |
| Head bump amount (G) | 0.30 | 0.35 | 0.40 | 0.45 |
| Gain into the stage | −3.2 dB | +1.2 dB | +3.0 dB | +4.5 dB |

At every level: head-bump frequency (H) 0.63, which sets ToTape9's bump filter to 94.5 Hz; the response it gives peaks lower, at 57–63 Hz
(*measured*, table below). Shape, flutter speed and bias at their neutral 0.5; output at unity.

**Character:**
- **odd harmonics only:** ToTape9's saturation is symmetric, so H2 is more than 90 dB down. It sounds clean and dense rather than warm;
- a **head bump** peaking at 57–63 Hz (+2.8 dB on Soft to +5.2 dB on Full) and a dip around 140 Hz (−1.3 to −2.9 dB);
- a **gentle top lift**: Tilt is set so that 10 kHz sits about +0.5 dB over 1 kHz;
- a little **flutter**, more at the higher levels;
- the softest compression of the four until about −6 dBFS, then it closes in.

*THD at 1 kHz:*

| Preset | −24 | −18 | −12 | −6 | −3 | 0 dBFS | H3 at 0 dBFS | compression at 0 dBFS |
|---|---|---|---|---|---|---|---|---|
| Soft | 0.16 % | 0.24 % | 0.53 % | 1.2 % | 1.8 % | 3.0 % | −30 dB | −0.3 dB |
| Medium | 0.21 % | 0.48 % | 1.0 % | 2.4 % | 4.0 % | 8.1 % | −22 dB | −1.2 dB |
| High | 0.30 % | 0.64 % | 1.4 % | 3.4 % | 5.7 % | 15 % | −17 dB | −2.5 dB |
| Full | 0.40 % | 0.82 % | 1.8 % | 4.6 % | 9.9 % | 20 % | −14 dB | −3.8 dB |

*Small-signal response (−30 dBFS), relative to 1 kHz:*

| Preset | 30 Hz | 50 Hz | 100 Hz | 200 Hz | 5 kHz | 10 kHz | 15 kHz | 20 kHz |
|---|---|---|---|---|---|---|---|---|
| Soft | +1.7 | +2.8 | −0.1 | −0.7 | +0.3 | +0.4 | +0.3 | +0.2 |
| Medium | +1.4 | +3.6 | +0.1 | −0.9 | +0.5 | +0.5 | +0.3 | +0.2 |
| High | +1.3 | +4.3 | +0.5 | −1.2 | +0.6 | +0.6 | +0.3 | −0.1 |
| Full | +1.1 | +4.7 | +1.2 | −1.6 | +0.7 | +0.6 | 0.0 | −0.7 |

At 176.4 and 192 kHz the tape saturates a little more than at the other rates (Soft about 5 % instead of 3 % at 0 dBFS): that is ToTape9's
own behaviour.

### 7.6 Drive
A slider, **0 to +18 dB** in 0.5 dB steps. Double-click: back to 0 dB.

Drive is like turning up the console's gain: it adds level in front of the four colour stages and **does not take it back** afterwards. So
the stages saturate earlier, and the result is louder. At +12 dB, a signal at 0 VU gets what a −6 dBFS signal gets without Drive, both the
distortion and the level. The saturation ceiling stays where it is.

- The EQ and the compressor's threshold do not see Drive: a threshold you set keeps acting on the same input level.
- With every stage Off, Drive does nothing.

*Measured: Tube Medium, 1 kHz at 0 VU:*

| Drive | THD | Level out |
|---|---|---|
| 0 dB | 0.74 % | 0.0 dB |
| +6 dB | 1.6 % | +5.7 dB |
| +12 dB | 3.5 % | +11.0 dB |
| +18 dB | 8.0 % | +15.5 dB |

The level rises by less than the Drive because the tube is compressing. Bring it back down with **Output**.

### 7.7 Output
A slider, **−12 to 0 dB** in 0.5 dB steps, 0 dB to start with. Double-click: back to 0 dB.

One gain after the last stage, on **every** channel of the unit: processed, switched-off and bypassed channels, and the FX returns. It sets
how loud the result lands in the DAW. At 0 dB it is exactly unity, so a switched-off or bypassed channel stays bit-identical to the
interface's input.

Example (*measured* by the host test `TestSmashedSnare`): a snare recorded at −10 dBFS peak, Tube High, Tape Full, Drive +12 dB comes out
with peaks at −5.7 dBFS and a body at −12.2 dBFS (crest factor 10.7 → 6.5 dB); at Output −6 dB, −11.7 and −18.2 dBFS.

### 7.8 Stacking the stages
The stages run in series (Transformer → Tube → … → Desk → Tape), each level-matched at 0 VU. Stacked, their distortion adds up and the
earlier ones compress what reaches the later ones. A light start is Soft or Medium on two or three stages. Full on all four is meant for
effect.

---

## 8. The FX buses

![The three FX buses](images/manual/04-fx.png)

*Figure 5 — The FX buses. Each card: its name, the Glue inputs its return comes back on, a return meter and four knobs.*

### 8.1 What is common to the three
- Each bus is a **stereo send effect, 100 % wet**. Its return is a pair of input channels of the Glue device ([3](#3-setting-up-the-daw)),
  so the DAW can record it or route it like any input.
- Channels feed it with their **send knobs** ([9.10](#910-fx-sends)). A single channel sends to the centre (−3 dB to each side); a linked
  pair sends left and right.
- **Return meter** (green bar, top right): the return's peak, −60 to 0 dBFS.
- **Knobs:** drag up or down (150 points cover the whole range), or scroll. Double-click: the default. The value shows under each knob.
- **No added latency:** the buses run in the same Core Audio cycle as the channels.
- **The sends are filtered on the way in**, 24 dB/octave:
  - Plate and Room: always cut below **120 Hz**, so the lows never build up in a reverb;
  - Echo: always cut below **80 Hz**; and each channel's Echo send is **lo-fi by default**, through a 4 kHz low-pass. Right-click (or
    control-click) its Echo knob for full range ([9.10](#910-fx-sends)).
- **Each unit has its own three buses.** BYPASS stops a unit's sends and lets its tails ring out.
- A bus that has been silent for 2 s (in and out, under −120 dBFS) sleeps and costs no CPU. It wakes on the next sound.
- The two reverbs run their networks at 22.05 or 24 kHz, whatever the device's rate, as the original plug-ins do at 44.1/48 kHz. They sound and
  cost the same at every rate, and their returns hold nothing above about 11–12 kHz. The resampling filters keep images and aliases under
  −50 dB, and add 1.3 ms inside the reverb's onset.
- *Measured:* steady noise comes back as loud as it was sent (±1 dB) at the default settings. A mono send comes back with a left/right
  correlation of 0.1 (wide). All three buses running take 3.1 % of one core on the dev MacBook Air and 4.3 % on the 2010 iMac at 48 kHz.

### 8.2 Plate
Built on the network of Airwindows **kPlate140**. Of 18 open-source reverbs measured, it had the best mix of early density and low ringing.

| Knob | Range | Default | What it does |
|---|---|---|---|
| **Decay** | 0.8–6 s | 2.00 s | the time the tail takes to fall 60 dB; sets the network's feedback (*measured* at 500 Hz: 0.8 → 0.81 s, 2 → 2.07 s, 6 → 5.9 s) |
| **Pre-delay** | 0–200 ms | 10 ms | a gap before the plate starts: keeps the dry attack clear of the reverb. Changes crossfade over 20 ms, no clicks |
| **Low Cut** | 120–600 Hz | 120 Hz | a 24 dB/octave high-pass in front of the plate. 120 Hz is the fixed minimum; higher values thin the plate (useful on vocals and snare) |
| **Tone** | 0–100 % | 60 % | darker to brighter: the damping inside the plate and a low-pass on the return, 1.5 kHz (0 %) to 11 kHz (100 %) |

Unlike the original, the deep lows come back 30 ms after the highs, as on a real plate. The original took 0.7 s at 48 kHz, which sounded
like a second hit after a kick.

### 8.3 Echo
Glue's own tape loop, after the Maestro **Echoplex**. Each pass goes through a tape-saturation curve (Airwindows TapeHack), a low-pass and a
gentle 80 Hz high-pass, so each repeat is a little darker and thinner than the one before.

| Knob | Range | Default | What it does |
|---|---|---|---|
| **Time** | 80–800 ms | 350 ms | the delay. Moving it slides the playback head, so the repeats bend in pitch while it moves, as on the real unit |
| **Repeats** | 0–100 % | 35 % | the feedback, up to a loop gain of 1.25. From about 80 % it **self-oscillates**; the tape saturation holds it, so it does not run away |
| **Tone** | 0–100 % | 55 % | the low-pass on each pass, 1.5 kHz (dark) to 9 kHz |
| **Wobble** | 0–100 % | 25 % | the transport's wow and flutter. At 70 % it matches a measured Echoplex: 2.5 Hz and 5 Hz (pinch wheel) and 26 Hz (capstan) plus a slow drift. The wheels' speeds wander a little, so the pattern never repeats |

- The tape is nearly clean at 0 VU and compresses by about 3 dB at 0 dBFS.
- The Wobble figures come second-hand, from R. Russo's Faust model, which read them from the graphs of Arnardottir, Abel and Smith, "A
  Digital Model of the Echoplex Tape Delay" (AES 125, 2008).

### 8.4 Room
Built on the network of Airwindows **kWoodRoom** (36 delay paths), with its own early reflections.

| Knob | Range | Default | What it does |
|---|---|---|---|
| **Size** | 40–100 % | 80 % | scales the room's delays: a smaller or larger space. Changes glide |
| **Decay** | 0.2–2.5 s | 0.60 s | the time the tail takes to fall 60 dB (*measured* at 500 Hz: 0.2 → 0.19 s, 0.6 → 0.58 s, 2.5 → 2.43 s) |
| **Tone** | 0–100 % | 60 % | the damping inside the room and a low-pass on the return, 1.5–11 kHz |
| **Distance** | 0–100 % | 35 % | where the listener stands. Close (0 %): the early reflections lead. Far (100 %): the tail leads and the reflections drop by 80 %. It also picks the set of early reflections |

The Room's low cut is fixed at 120 Hz. One slip of the original is fixed (in its right channel one of the 36 paths was silent and another had no
delay).

---

## 9. The channel card

![A channel card](images/manual/05-card.png)

*Figure 6 — A channel card. Top to bottom: number, name and ON; routing, Ø and LINK; Source, HP and LP; Threshold with its value and the
reduction; the meter bar; the EQ graph; the three sends.*

### 9.1 Number, name and routing
- **Number:** the channel's input on the unit and in the Glue device.
- **Name:** the device's channel name (for example "Input Analog 1") until you rename it. **Double-click** the name to rename it in place, and
  press Return to finish. **Right-click** the card for **Rename…** and **Use the Device's Name**. An empty name also goes back to the device's
  name. Names are kept per unit. A name containing "snare" plus "bottom" (or "bot", "btm", "under", "down") switches the channel's Ø on, once
  ([9.3](#93-ø-polarity)). The Names menu sets all the names at once ([12](#12-menus)).
- **Routing line**, under the name: `IN 1`, or with the Dual Glue aggregate `DUAL 1 · RAW 45` (the processed channel's and its raw copy's
  number in the aggregate). On the second channel of a linked pair it adds `LINKED TO n` in blue.

![Routing with the Dual Glue aggregate](images/manual/07-dual-routing.png)

*Figure 7 — Routing with the Dual Glue aggregate: Kick In is Dual input 1, its raw copy 45.*

### 9.2 ON
Green **ON**: the channel goes through its strip. Click for **OFF**: the channel skips every stage, the global ones included. It costs no
processing.
- An OFF channel still waits the common delay, so it stays aligned with the others, and Output still applies. At Output 0 dB it is
  bit-identical to the interface's input.
- An OFF channel **still sends** to the FX buses (its unprocessed signal).
- The Ø button and the phase align still act on it.
- Its compressor, filters and EQ are greyed out; the sends are not.

### 9.3 Ø (polarity)
Inverts the channel's polarity (lit when on). Each microphone keeps its own, also inside a linked pair. A channel named as a snare bottom has
it switched on automatically, once, when it gets that name; after that the button decides. The drum phase align sets it from its
measurement ([11](#11-drum-phase-align)). BYPASS ignores it.

### 9.4 LINK
On odd channels (1, 3, 5 …): **LINK** makes the next channel follow this one as a stereo pair.
- The second channel takes the first one's settings: ON, Source, Threshold, HP/LP, EQ, sends. Its controls are locked, and its routing line says
  `LINKED TO n`; a blue mark at its left edge shows the link.
- Ø and the phase-align delay stay per microphone.
- **The compressors are linked:** one side-chain, driven by the louder side, so both sides get the same gain at every instant and the stereo
  image does not shift. The second card shows the same reduction.
- The pair sends left and right to the FX buses, instead of the centre.

![A linked pair](images/manual/06-linked-pair.png)

*Figure 8 — Snare Top linked with Snare Bottom: the second card follows, its Ø is its own.*

### 9.5 Source
A menu (click the button) that tells the compressor what the channel carries, and so which of eight settings of five classic compressors it
uses. In the menu the kit comes first:

| Source | Follows |
|---|---|
| General | SSL G bus compressor |
| Kick & Toms | SSL E channel compressor, with an expander |
| Snare | SSL E channel compressor, with an expander and a transient clipper |
| Overheads | Fairchild 670 |
| Rooms | Distressor, "Nuke" |
| Bass | Urei 1176, with a small hit lift |
| Dst Guitars | SSL G bus compressor, slower attack (for distorted guitars) |
| Vocals | Urei 1176 into Teletronix LA-2A |

The Source does nothing while the Threshold is Off. Every setting is described in [10](#10-the-compressor-sources-in-detail).

### 9.6 HP and LP
Two small knobs with four positions each: a **high-pass** and a **low-pass**, in front of the EQ bands.

| Knob | Positions |
|---|---|
| HP | Off · 60 Hz · 120 Hz · 240 Hz |
| LP | Off · 12 kHz · 8 kHz · 5 kHz |

- **Click** for the next position (after the last, Off). **Drag** up or down, or **scroll**, one position at a time. While you touch a knob, the
  EQ graph shows its corner in its top-right corner, and the curve shows the filter.
- Both are **24 dB/octave** (4th-order Butterworth): −3 dB at the corner, −24 dB an octave past it, no bump, flat elsewhere.
- A change crossfades over 30 ms, so there is no click. Off is not run at all.

### 9.7 Threshold
A slider, **−40 dB to 0 dB** in 0.5 dB steps. **0 dB = Off** (the compressor is not run). Drag across; double-click for Off. The value shows
at its right ("Off", or e.g. "−18.0 dB").

The threshold is the compressor's only amount control: lower means more compression. Ratio, knee, attack, release, expander and makeup come
from the Source. The makeup is automatic, so the level stays about the same as you lower the threshold ([10](#10-the-compressor-sources-in-detail)).

### 9.8 Meters
Under the Threshold slider:
- **Yellow bar from the right:** the gain reduction, 0 to 20 dB across the card. The figure above the slider, in yellow, gives it in dB.
- **Green bar from the left:** the expander lifting a hit (Kick & Toms, Snare, Bass), up to 6 dB.

Both stay empty while the Threshold is Off or the channel is OFF.

### 9.9 EQ graph
Four bands on an XY graph: frequency across (20 Hz–20 kHz, logarithmic), gain up (±12 dB). The curve is the channel's whole response, the
HP/LP filters included. Each band is a coloured dot:

| Dot | Band | Type | Frequency range | Default | Q |
|---|---|---|---|---|---|
| orange | LO | low shelf | 30–600 Hz | 100 Hz | fixed slope (S = 1) |
| yellow | LO-MID | peaking | 60 Hz–2 kHz | 400 Hz | 0.5 + 0.1 × \|gain\| |
| green | HI-MID | peaking | 500 Hz–12 kHz | 2.5 kHz | 0.5 + 0.1 × \|gain\| |
| blue | HI | high shelf | 1.5–16 kHz | 8 kHz | fixed slope (S = 1) |

- **Drag** a dot: left and right is frequency, up and down is gain (0.5 dB steps). Each band stays in its own range. While you drag, the
  graph's top-right corner shows the band, frequency and gain.
- **Double-click** a dot: back to 0 dB.
- A dot at 0 dB is dimmed, and that band is not run.
- The mid bands use **proportional Q**: the more gain, the narrower the band (Q 0.5 at small gains, 1.7 at ±12 dB). Gentle moves stay broad and
  musical; big moves become surgical.
- The filters are RBJ Audio-EQ-Cookbook biquads. Changes glide (recomputed once per audio block from smoothed targets), so a dragged band
  does not click.

### 9.10 FX sends
Three knobs at the bottom of the card: **PLATE**, **ECHO**, **ROOM**.
- **Off to start with.** **Double-click** a knob: on at **−12 dB** the first time, then at its last level each time after. Double-click again
  for off.
- **Drag** up or down, or **scroll**: −47.5 to **+6 dB** in 0.5 dB steps. All the way down is off. When it is on, a green arc shows the level.
- The value shows under the name ("Off" or e.g. "−9.0").
- **Echo only: right-click** (or control-click) the knob switches its lo-fi filter. Lo-fi (the default) sends through a 24 dB/octave
  low-pass at 4 kHz, for the dark, classic repeat. Full range shows as **ECHO HI-FI**, for sources that need bright repeats.
- Sends are taken after the channel's strip and before Output ([4](#4-signal-flow-and-levels)). An OFF channel still sends; BYPASS stops all of a
  unit's sends.

---

## 10. The compressor sources in detail

**What they have in common:**
- **No latency:** no look-ahead and no oversampling. A sample goes in and the same sample comes out. Aliasing is low anyway (*measured*: a
  7.1 kHz tone at −10 dBFS, threshold −30 dB: aliases −63 dB on Rooms, −69 dB on Overheads, under −75 dB on the rest).
- A **peak** side-chain with a hold, so low notes do not distort it, followed by the gain cell's attack and release.
- **Two memories in the release:** a fast one and a slow one. After a short hit the slow memory holds little, so the compressor lets go fast;
  after a long, loud passage it holds more and lets go slowly. This is the "auto" release of the SSL and 1176. The LA-2A uses an "opto"
  release instead: half fast, half slow, and the slow half gets slower the longer it has worked.
- **Makeup:** automatic, giving back what a 0 VU signal loses, half of it on the two SSL E sources (their hits pass).
- **Ceiling:** makeup and expander never take a peak above −0.5 dBFS, so the compressor cannot make the recording clip.
- **Expander** (Kick & Toms, Snare, Bass): it lifts each hit in proportion to how hard that hit is compressed (fully from 8 dB of reduction), so
  quiet notes are left alone. On the two SSL E sources it also **lowers the gaps** between hits: 2:1, from 10 dB under the threshold, opening in
  1 ms, holding 60 ms and closing slowly. Its range grows as the threshold goes down (all of it from −20 dB), because it is the compression that
  brings the gaps up.
- **Grit:** a little harmonic content from the gain cell on some sources, which follows the level over the threshold. Quiet parts stay clean;
  smashed ones get denser.
- They follow how the original units behave, after their published times, ratios and release characters. They are not circuit models.

**The settings of each source** (from `dsp/GlueComp.cpp`):

| Source | Model | Ratio | Knee | Attack | Release (fast) | Slow memory: share / attack / release | Peak hold | Expander: lift / hit / gaps | Clipper | Grit | Makeup |
|---|---|---|---|---|---|---|---|---|---|---|---|
| General | SSL G bus | 2:1 | 6 dB | 10 ms | 120 ms | 55 % / 400 ms / 1.5 s | 25 ms | – | – | – | full |
| Kick & Toms | SSL E channel | 4:1 | 8 dB | 10 ms, at most 20 dB per 30 ms | 150 ms | – | 25 ms | 3 dB / 25 ms / −8 dB | – | – | half |
| Snare | SSL E channel | 4:1 | 8 dB | 9 ms, at most 20 dB per 14 ms | 100 ms | – | 15 ms | 5 dB / 12 ms / −4 dB | 1.2 × the lift | – | half |
| Overheads | Fairchild 670, position 1 | vari-mu | 8 dB | 0.08 ms | 180 ms | 40 % / 500 ms / 1.2 s | 12 ms | – | – | 0.20 | full |
| Rooms | Distressor "Nuke" | 20:1 | 4 dB | 0.05 ms | 60 ms | 20 % / 150 ms / 0.5 s | 8 ms | – | – | 0.50 | full |
| Bass | 1176 | 4:1 | 4 dB | 0.8 ms | 250 ms | 50 % / 300 ms / 0.7 s | 45 ms | 2 dB / 15 ms / – | – | 0.20 | full |
| Dst Guitars | SSL G bus | 2:1 | 6 dB | 30 ms | 120 ms | 55 % / 400 ms / 1.5 s | 25 ms | – | – | – | full |
| Vocals | 1176 → LA-2A | 4:1, then 3:1 | 4 dB, then 10 dB | 0.3 ms, then 10 ms | 60 ms, then 70 ms | 30 % / 200 ms / 0.4 s; LA-2A: opto, 250 ms growing to 1.8 s | 12 ms, then 15 ms | – | – | 0.15 | full |

"Vari-mu" (Overheads): no fixed ratio. It gets firmer the harder it is pushed, and what passes approaches 8 dB over the threshold.

**How they behave** (*measured* on simulated sources, threshold −24 dB, DSP notes "Compressor v2"):

| Source | Attack (63 % of the reduction) | Half back after a hit | 90 % back after a long note | Expander |
|---|---|---|---|---|
| General | 10 ms | 110 ms | 2.6 s | – |
| Kick & Toms | 13 ms | 131 ms | 0.37 s | lifts 3 dB, lowers the gaps 8 dB |
| Snare | 9 ms | 86 ms | 0.25 s | lifts 5 dB into the clipper, lowers the gaps 4 dB |
| Overheads | < 0.3 ms | 134 ms | 1.6 s | – |
| Rooms | 0.1 ms | 50 ms | 0.35 s | – |
| Bass | 0.9 ms | 221 ms | 1.2 s | lifts 2 dB |
| Dst Guitars | 30 ms | 115 ms | 2.6 s | – |
| Vocals | 1 ms | 62 ms | 0.56 s | – |

**Static reduction** (*measured*, threshold −20 dB, steady signal; makeup not included):

| Source | at −18 dBFS (0 VU) | at −12 dBFS | at −6 dBFS | Makeup |
|---|---|---|---|---|
| General | −1.0 dB | −4.0 | −7.0 | +1.0 dB |
| Kick & Toms | −1.7 dB | −6.0 | −10.5 | +0.8 dB |
| Snare | −1.7 dB | −6.0 | −10.5 | +0.8 dB |
| Overheads | −0.2 dB | −2.9 | −7.4 | +0.2 dB |
| Rooms | −1.9 dB | −7.6 | −13.3 | +1.9 dB |
| Bass | −1.5 dB | −6.0 | −10.5 | +1.5 dB |
| Dst Guitars | −1.0 dB | −4.0 | −7.0 | +1.0 dB |
| Vocals | −1.6 dB | −5.8 | −11.3 | +1.6 dB |

At a threshold of −30 dB the makeups are: General and Dst Guitars +6.0, Kick & Toms and Snare +4.5, Overheads +5.8, Rooms +11.4, Bass +9.0,
Vocals +9.5 dB.

**Each source, in short:**
- **General — SSL G bus.** 2:1, a 10 ms attack that lets the start of every note through, auto release. The bus "glue": it holds things
  together without being heard. For anything without its own source (keys, synths, acoustic guitars).
- **Dst Guitars — SSL G bus, 30 ms attack.** The same, with a slower attack that keeps the pick attack of dense, distorted guitars, which
  are already compressed by the amp. Gentle (2:1) and slow to recover, so it does not pump.
- **Kick & Toms — SSL E channel with an expander.** 4:1, attack limited to the E channel's 20 dB per 30 ms, so the beater's click passes
  before it closes. The expander lifts each hit by up to 3 dB and lowers the gaps by up to 8 dB, which cleans the toms' ringing and bleed
  between hits. Fast, single-stage release (0.37 s), ready for the next hit.
- **Snare — SSL E channel with an expander and a clipper.** Faster (20 dB per 14 ms). The expander lifts each hit by up to 5 dB. While a hit
  is lifted, the top of its waveform is clipped by 1.2 times the lift, so the crack gets denser, not taller (*measured*: at −28 dB the first
  10 ms come out 1.2 dB louder at the same peak). The gaps go down by up to 4 dB.
- **Overheads — Fairchild 670, time constant 1.** Vari-mu: nearly instant attack (90 % of the reduction within 0.2 ms), gentle at first and
  firmer the harder it is pushed, with a little grit. It holds the cymbals down and lets the kit breathe.
- **Rooms — Distressor "Nuke".** 20:1, 0.05 ms attack, fast release: brick-wall. It crushes the room mics so the decay of the kit swells up
  between hits. The most grit of all the sources.
- **Bass — 1176, 4:1.** Fast attack (0.8 ms), program-dependent release (fast after a note, 1.2 s after a long passage), a 45 ms peak hold
  so the low notes do not distort, and a 2 dB lift that keeps each note's attack in front.
- **Vocals — 1176 into LA-2A.** The 1176 sits 6 dB above the threshold and only catches the peaks, fast (0.3 ms). The LA-2A does the levelling
  at the threshold: 3:1, soft knee, 10 ms attack, opto release (half the reduction back within about 60 ms, the rest slower the longer it has
  worked, up to 1.8 s). Smooth and even.

---

## 11. Drum Phase Align

![Drum Phase Align, listening](images/manual/08-align-listening.png)

*Figure 9 — Listening for snare hits: one dot per hit, the input meter, each channel's part.*

![Drum Phase Align, result](images/manual/09-align-done.png)

*Figure 10 — The result: how much later each microphone hears its drum, the polarity it needs, and how well it matches.*

**What it does.** A drum kit's microphones hear each hit at different times (distance) and sometimes in opposite polarity (snare top and
bottom, kick in and out). Summed, that thins the sound. The phase align measures each microphone against its group's reference, then delays
each channel to the sample and sets its polarity, so the kit sums in phase. It works on channels **1–10** of the unit.

It aligns **in groups**, so the snare sounds as big as possible and the close mics keep the timing of the performance:

| Group | Parts | How |
|---|---|---|
| Snare | Snare top (the reference), Snare bottom, Overhead / hat | from snare hits, in time and polarity |
| Kick | Kick (one or more, e.g. Kick In and Kick Out) | from kick hits, with each other: the time from the beater's click (1.5–8 kHz), the polarity from the low end (40–250 Hz). The first kick channel is the reference |
| Rooms | Room | polarity from the snare; lined up only with each other, not pulled to the kit |
| Not touched | toms and anything else | they only wait with the kit |

**Timing.** The sound cannot be moved earlier, so the whole unit waits:
- every channel of the unit waits the same time, the largest spread inside any group (at most 10 ms);
- in each group, the microphone that hears its drum first (Snare top, the first kick, the nearer room) keeps exactly that wait, and the later
  ones are read sooner to meet it. So the close mics keep the performance's timing, only later as a whole, and the distant ones move toward
  them;
- the wait is part of the latency the DAW is told, whether ALIGN is on or off, so switching ALIGN changes nothing else and comparing is
  instant. Applying a new measurement changes the latency, which makes Core Audio restart the device's audio for a moment;
- delays are whole samples (within about 0.01 ms at 48 kHz).

**Using it:**
1. Click **ALIGN** (the first time) or **…** to open the window.
2. Check each channel's **Part** (click it for the menu: Snare top, Snare bottom, Overhead / hat, Kick, Room, Not touched). Glue suggests them
   from the channel names and Sources. There is one Snare top and one Snare bottom; choosing one moves the old one to Not touched. Without a
   Snare top you cannot measure ("Choose the snare top").
3. Click **Measure** and play **single snare hits** with a short pause between them. The dots count eight good hits. A hit counts when it is
   over −42 dBFS, at least 250 ms after the last one and within 12 dB of the loudest. If a channel is a Kick, it then asks for **single kick
   hits**, eight more. **Stop** ends the run.
4. The result: the header says how long the kit waits. For each channel:
   - **LATE BY:** how much later it hears the drum than the reference ("reference" and "kick reference" mark them);
   - **Ø:** it needs inverting;
   - **MATCH:** how alike it is to the reference once aligned (0–1).
   A channel that hardly hears its drum, or is too far (over 10 ms), is "left as it is": it only waits.
5. Click **Apply**. ALIGN switches on (green). **Measure Again** redoes it.

**After that:** ALIGN switches the alignment on and off. The measurement is kept per unit. The Snare bottom is inverted whatever was heard. A
measured channel's Ø button shows the polarity the measurement set, and you can still change it. BYPASS switches the alignment off but keeps the
wait.

**How it measures** (for the curious). The raw inputs are read straight from the driver, before any processing. For each hit and channel it
computes the normalised correlation with the reference against the lag, from −4 to +35 ms, in two bands. 700 Hz–7 kHz gives the time: the first
peak within 75 % of the highest. 120 Hz–3 kHz at that time gives the polarity and the match. On simulated kits at 44.1, 48 and 96 kHz,
every microphone came out within a sample or two and every polarity right (*measured*, `align_tests`).

---

## 12. Menus

**OpenAudio Glue**

| Item | |
|---|---|
| About OpenAudio Glue | version and credits (the Airwindows MIT notice) |
| Quit OpenAudio Glue (⌘Q) | quits the app; the settings stay in the device and keep working |

**Edit:** Cut, Copy, Paste, Select All (⌘X, ⌘C, ⌘V, ⌘A), for renaming a card.

**Names**

| Item | |
|---|---|
| Band — 16 Inputs (This Unit) | names the shown unit's 16 inputs for a band (table below) |
| Band — 32 Inputs (Dual: A + B) | names both units' inputs; only with two units |
| Also Set Sources, On/Off and Stereo Links | ticked (the default): the two templates above also set each channel's Source, ON and LINK. Thresholds and EQ are never changed |
| Use the Device's Names (This Unit) | the device's own names back, for the shown unit |

Any template name that marks a snare bottom also switches its Ø on.

*Band — 16 inputs:*

| In | Name | Source | | In | Name | Source |
|---|---|---|---|---|---|---|
| 1 | Kick | Kick & Toms | | 9 | Bass DI | Bass, linked with 10 |
| 2 | Snare Top | Snare | | 10 | Bass Amp | Bass |
| 3 | Snare Bottom | Snare | | 11 | Guitar L | Dst Guitars, linked with 12 |
| 4 | Hi-Hat | Overheads | | 12 | Guitar R | Dst Guitars |
| 5 | Tom 1 | Kick & Toms | | 13 | Guitar Lead | Dst Guitars |
| 6 | Floor Tom | Kick & Toms | | 14 | Lead Vocal | Vocals |
| 7 | OH L | Overheads, linked with 8 | | 15 | Backing Vocal 1 | Vocals, linked with 16 |
| 8 | OH R | Overheads | | 16 | Backing Vocal 2 | Vocals |

*Band — 32 inputs (Dual).* The 16 most important sources are on the 16 analog inputs (A 1–8: the kit's close mics; B 1–8: overheads, bass,
guitars, lead and first backing vocal). The rest are on the ADAT inputs.

| A | Name | Source | | B | Name | Source |
|---|---|---|---|---|---|---|
| 1 | Kick In | Kick & Toms, linked with 2 | | 1 | OH L | Overheads, linked with 2 |
| 2 | Kick Out | Kick & Toms | | 2 | OH R | Overheads |
| 3 | Snare Top | Snare, linked with 4 | | 3 | Bass DI | Bass, linked with 4 |
| 4 | Snare Bottom | Snare | | 4 | Bass Amp | Bass |
| 5 | Hi-Hat | Overheads | | 5 | Guitar 1 | Dst Guitars, linked with 6 |
| 6 | Tom 1 | Kick & Toms | | 6 | Guitar 2 | Dst Guitars |
| 7 | Tom 2 | Kick & Toms | | 7 | Lead Vocal | Vocals |
| 8 | Floor Tom | Kick & Toms | | 8 | Backing Vocal 1 | Vocals |
| 9 | Room L | Rooms, linked with 10 | | 9 | Keys L | General, linked with 10 |
| 10 | Room R | Rooms | | 10 | Keys R | General |
| 11 | Ride | Overheads | | 11 | Synth L | General, linked with 12 |
| 12 | Guitar 3 | Dst Guitars | | 12 | Synth R | General |
| 13 | Acoustic L | General, linked with 14 | | 13 | Percussion | Snare |
| 14 | Acoustic R | General | | 14 | Lead Vocal Double | Vocals |
| 15 | Backing Vocal 2 | Vocals, linked with 16 | | 15 | Click | General, OFF |
| 16 | Backing Vocal 3 | Vocals | | 16 | Talkback | General, OFF |

**View**

| Item | |
|---|---|
| 6 Channels per Row (⌘1) | the standard window |
| Full HD — 8 Channels per Row (⌘2) | the window fills the screen with eight wider cards per row; available on screens at least 1700 points wide. On a 1920 × 1080 screen all 16 channels, the colour and the FX fit without scrolling. The app remembers the choice |

Resizing the window by hand to 1700 points or wider also switches to eight per row.

---

## 13. Mouse and keyboard reference

| Control | Click | Double-click | Drag / scroll | Right-click |
|---|---|---|---|---|
| Stage buttons (Global Colour) | select | – | – | – |
| Drive, Output, Threshold sliders | jump there | Drive 0 dB · Output 0 dB · Threshold Off | drag across, 0.5 dB steps | – |
| FX bus knobs | – | default | up/down (150 pt = full range) or scroll | – |
| Send knobs | – | on (−12 dB first, then last level) / off | up/down or scroll, 0.5 dB steps; bottom = off | Echo: lo-fi / hi-fi (also control-click) |
| HP, LP knobs | next position | – | up/down or scroll, one position at a time | – |
| EQ dot | grab | gain to 0 dB | frequency and gain | – |
| Channel name | – | rename | – | card: Rename…, Use the Device's Name |
| ON, Ø, LINK, BYPASS, ALIGN | toggle | – | – | – |
| Source | menu | – | – | – |
| Unit tabs | show the unit | – | – | – |

| Keys | |
|---|---|
| ⌘1 / ⌘2 | 6 per row / Full HD |
| ⌘Q | quit |
| Return (while renaming) | finish the name |

---

## 14. Specifications

| | |
|---|---|
| Devices | one "FireWire 1814 Glue" per FW1814: the unit's inputs processed, then 6 FX return channels (22 in ADAT mode) |
| Rates | 44.1, 48, 88.2, 96, 176.4, 192 kHz (the unit's) |
| Processing | 64-bit floating point inside each channel's strip |
| Fixed delay | 1 sample (44.1/48 kHz), 3 (88.2/96), 4 (176.4/192), the same on every channel (*measured*) |
| Phase-align wait | 0–10 ms, per unit |
| Added latency of compressor, filters, EQ, FX | none |
| Bypass, channel OFF at Output 0 dB | bit-identical to the interface's input (delayed by the fixed delay and the wait) |
| Colour stages | Transformer, Tube, Tape: 4 levels + Off; Desk: 6 options + Off; level-matched at 0 VU = −18 dBFS (±0.5 dB, every rate) |
| THD ladder at 0 dBFS | Soft 3 %, Medium 8 %, High 15 %, Full 20–25 % |
| Drive / Output | 0 … +18 dB / −12 … 0 dB, 0.5 dB steps |
| Compressor | threshold −40 … 0 dB (0 = off), 8 sources, ceiling −0.5 dBFS |
| Filters | HP 60/120/240 Hz, LP 12/8/5 kHz, 24 dB/octave Butterworth |
| EQ | 4 bands, ±12 dB; shelves 30–600 Hz and 1.5–16 kHz; mids 60 Hz–2 kHz and 500 Hz–12 kHz with proportional Q |
| Sends | 3 per channel, −47.5 … +6 dB and off; Echo lo-fi 4 kHz by default |
| FX | Plate 0.8–6 s, Echo 80–800 ms, Room 0.2–2.5 s |
| CPU, three FX buses | 3.1 % of one core (MacBook Air 2015, macOS 14), 4.3 % (iMac 2010, macOS 10.13), 48 kHz |

---

## 15. Messages and known limits

| What you see | Meaning |
|---|---|
| "No Glue device. Glue needs the OpenAudio driver with the Glue tap and the Glue plug-in." | No FW1814 Glue device is present: the interface is off or not connected, the driver is older than 0.4.0, or the plug-in is not installed |
| No FX cards | the device has no FX channels: the Glue plug-in Core Audio has loaded is older than 1.1.0 |
| "Could not create the aggregate", "Could not create the Dual Glue aggregate" | Core Audio refused the aggregate; the error number follows |
| "No input from the unit" (align window) | the measuring run could not read the unit |
| "Choose the snare top" (align window) | no channel has the Snare top part |
| "hardly hears the snare / kick, left as it is" | that channel only waits; its polarity is not changed (except a Snare bottom's) |
| "too far, left as it is" | that channel hears the drum more than 10 ms late; it only waits |

**Known limits:**
- FireWire 1814 only.
- The phase align covers channels 1–10 of one unit. Aligning across two units (Dual) is not done yet.
- Installing, updating or removing Glue restarts Core Audio.

---

## Appendix A — How the figures were measured

- `tools/glue-manual/glue_manual.cpp` (this manual's figures) runs the 1.1.0 processing library (`dsp/`) offline at 48 kHz:
  - THD: a sine over 1000 whole cycles (100 at 50 Hz) after 0.5 s of settling, harmonics 2–10 by DFT, no window;
  - level change: the fundamental out over the sine in;
  - response: the fundamental's level at −30 dBFS against 1 kHz;
  - the compressor's static reduction and makeup from `CompStaticGainReductionDb` / `CompMakeupDb`;
  - the fixed delay from `Presets::maxLatency()`.
  ```
  make -C dsp
  clang++ -std=c++17 -O2 -mmacosx-version-min=10.13 -Idsp tools/glue-manual/glue_manual.cpp dsp/build/libgluedsp.a -o tools/glue-manual/glue-manual
  tools/glue-manual/glue-manual [rate]
  ```
- Compressor timing, FX decay, CPU, alias and align figures: the host tests and tools in `dsp/tests/` and `tools/`, recorded in
  [`DSP_v1.md`](DSP_v1.md) with their dates.
- Design notes, provenance and the history of each choice: [`DSP_v1.md`](DSP_v1.md), [`PROVENANCE_v1.md`](PROVENANCE_v1.md),
  [`GLUE_FX_PLAN_v1.md`](GLUE_FX_PLAN_v1.md), [`GLUE_ALIGN_PLAN_v1.md`](GLUE_ALIGN_PLAN_v1.md).

## Appendix B — Credits

- Tube2, Channel9, ToTape9, TapeHack and the kPlate140 and kWoodRoom networks: **Airwindows** (Chris Johnson), MIT licence. The notice is in
  [`../NOTICE.md`](../NOTICE.md) and in the app's About window.
- The transformer, the compressor, the filters and EQ, the Echo loop and the phase align are this project's own code.
- Echoplex transport figures: S. Arnardottir, J. Abel, J. O. Smith, "A Digital Model of the Echoplex Tape Delay", AES 125th Convention, 2008,
  via R. Russo, "Faust Model of the Echoplex Tape Delay".
- The compressor sources follow the published behaviour of the SSL G-series bus compressor, the SSL E-series channel dynamics, the Fairchild
  670, the Empirical Labs Distressor, the Urei 1176 and the Teletronix LA-2A. These are trademarks of their owners; Glue is not affiliated with
  them and does not model their circuits.
- Neve, API and SSL are trademarks of their owners; the Desk names refer to Channel9's console types.
