# OpenAudio Riddle

The editor for the **M-Audio Ozonic**'s keyboard: its 20 presets, what every knob, fader, button, wheel, pedal and the joystick sends, the three keyboard zones, program changes. A modern replacement for M-Audio's **Enigma 1.2.2** (2006), which no longer runs on current macOS. Part of [OpenAudio BeBoB MAFW](../README.md); this page is its manual (the app itself shows no explanations, only an info bar).

Status: **0.3.0** — tested against Enigma's own protocol and an emulated Ozonic; a volunteer's real Ozonic was identified and its 20 presets received, **sending to a real keyboard is not yet confirmed**. Intel Macs, macOS 10.13 to 15 (one app for all).

<p align="center"><img src="../docs/images/riddle-improved.png" width="820" alt="OpenAudio Riddle, Improved layout"></p>

## Install

Open `OpenAudio-Riddle-<version>.dmg` and drag **OpenAudio Riddle** into Applications. No installer, nothing else to remove: to uninstall, drag it to the Trash (your banks stay in `~/Library/Application Support/OpenAudio Riddle/`).

Riddle talks to the Ozonic through its **Keyboard** MIDI port, which the OpenAudio driver provides — install the [driver package](../README.md#install) first and connect the Ozonic as described there (with everything switched off; never plug FireWire while the Mac or the Ozonic is on).

## The keyboard, presets and banks

- **The Ozonic holds 20 presets**, A1–A10 and B1–B10 (the Bank A/B button and the 10 preset buttons). A preset is the complete assignment of every control plus the zone and global settings.
- **A bank** is a set of 20 presets, one for each memory. Riddle keeps any number of banks:

| Bank | What it is | Editable |
|---|---|---|
| **Factory** (grey) | The 20 presets the Ozonic ships with (from M-Audio's definition) | no — duplicate it (⌘D) to edit a copy |
| **Starter** (grey) | 20 modern multi-instrument setups made by Riddle (pianos, synths, pads, orchestral, splits, layers, drums, a Mackie Control mixer, MIDI Learn) | no — duplicate it |
| **Keyboard** (green) | What the Ozonic sent the last time you pressed **Receive** | yes; the next Receive replaces it |
| **Your banks** (blue) | Your own; *My Bank* is made from Starter the first time | yes, saved as you edit |

- **Receive** (⇧⌘R) reads all 20 presets from the keyboard into the Keyboard bank. **Send** (⌘U) writes the selected preset to its memory on the keyboard; **Send All** (⇧⌘U) writes all 20. **Abort** (⌘.) stops a transfer. **Find Keyboard** (⌘R) looks for the Ozonic again (Riddle also does this by itself whenever the MIDI setup changes).
- **Preset names live only on the Mac**: the Ozonic's memory has no room for them, so a received bank comes back with numbered presets.
- Banks are files in Enigma's format (`~/Library/Application Support/OpenAudio Riddle/Banks/`). **File > Import / Export Bank** reads and writes Enigma `.xml` banks; **Export SysEx** writes a `.syx` that any SysEx tool can send.

## Two layouts

Switch with the buttons at the top right or **⌘1 / ⌘2**; Riddle remembers your choice.

- **Improved** (default): the bank menu and presets A1–B10 on the left; the preset's name and its **instruments** (coloured chips) above the keyboard; the keyboard picture or the list (⌘B); below it the **Control**, **Zones** and **Global** tabs; the library on the right (⌘L).
- **Classic**: Enigma's arrangement — bank list over a numbered preset list, the keyboard picture with the three zone rows under it, the library drawer on the right, and a floating **Editor** (⌘I) for the selected control.

**The info bar** at the bottom shows what is under the mouse (or, when the mouse is elsewhere, the selection): a control's name, message, channel, the parameter and instrument it is linked to; a library entry's message and where its value comes from; a hint and the shortcut for what you can do with it.

## Editing a control

Click a control on the picture (or a row in the list). The editor shows:

- **Message**: what the control sends — a MIDI CC (0–127), pitch bend, aftertouch, program / bank change, a CC switched on and off, a note, a note toggle, an MMC transport command, and the Ozonic's own functions (CC increment / decrement, …).
- **Channel**: 1–16, *Global* (the preset's global channel), or a **zone** channel (the control follows the zone's channel).
- **Data / Min / Max**: the range (for a button: the values sent on press and release; for a note: note number and velocities).
- **Comment**: your note, shown in the info bar.

**⌘T** shows each control's CC number on the picture. A red ring marks two controls that collide (the same message to the same instrument); the info bar says with what.

## Zones and global settings

- **Zones** (tab, or the three rows in Classic): each of the three zones has a key range, a MIDI channel, an octave and transpose, a program and bank sent when the preset is chosen, and on/off. Overlapping ranges make a **layer**, adjacent ranges a **split**. The coloured bars under the keyboard show the ranges.
- **Global**: the preset's global channel, which zones are active, the drawbar mode of the faders, and the other settings of the preset.

## The library — parameters of real instruments

The library (right side) lists **instruments** and their **parameters**: *Filter Cutoff of Serum*, *Dynamics of Spitfire BBC Symphony Orchestra*, *Drawbar 8' of VB3-II*. Drag one onto a control, and the control sends what that instrument listens to — and remembers the link (the info bar and the list show *Instrument · Parameter*). The links are what let one preset play several instruments at once: a fader row for one synth, the knobs for another, the wheels for a third.

Sources of the library:

- **Enigma's 98 original libraries** (General MIDI, GM2, MMC, Reason, and the instruments of 2004–2006), bundled inside the app.
- **Riddle's own 26** (GM2 sound controllers, Mackie Control, MMC transport, Commands — previous / next preset and page —, piano pedals, orchestral controllers, the main modern synths).
- **A researched catalog of 100 modern products** — Arturia, Spectrasonics, Native Instruments, u-he, Xfer, Vital, Spitfire, Orchestral Tools, VSL, EastWest, Cinematic Studio, Garritan, Pianoteq, Korg, Roland, GForce, IK, organs and Mellotrons, and more — one vendor at a time, from the vendors' manuals first and then forums and reviews.

**How sure a value is** — every entry carries its evidence, shown in the info bar:

| Grade | Meaning |
|---|---|
| **manual** | The CC is in the vendor's own manual or support page. |
| **community** | Reported by users or reviewers (forums, reviews); usually right, not official. |
| **learn** | The product has no fixed CC for it: use the instrument's **MIDI Learn**. Riddle gives the control a free CC (from 14–15, 20–31, 85–90, 102–119) so you can teach it once in the plug-in. |

Unconfirmed hints are kept as *learn* with the hint in the description, never as a fixed value. **Your own parameter libraries**: put `.ell` folders (Enigma's format; Riddle's are in `app/Library/` as examples) in `~/Library/Application Support/OpenAudio Riddle/Library/` and they appear in the list.

## MIDI Learn without the keyboard — the Learn Sheet

Instruments graded **learn** need their plug-in to learn each control once. **Keyboard › Learn Sheet** (⌘K) lists the selected preset's controls: control, instrument (in its colour), channel, parameter and the message it sends. **Learn** shows only the controls whose parameter must be learned; **All** shows every control that sends something.

Riddle has its own MIDI output, **OpenAudio Riddle**, visible to every app as a MIDI input. To teach a plug-in a control:

1. In your DAW, let the track with the plug-in receive MIDI from **OpenAudio Riddle** (or from all inputs).
2. In the plug-in, start MIDI Learn on the parameter (usually right-click › *MIDI Learn*).
3. In the Learn Sheet, select the control's row and press **Send** (or Return, or double-click). Riddle sends the control's message — a small movement for a CC, ending where it started — and the plug-in maps it.

Repeat for each row. Nothing needs the keyboard: the same messages come from the Ozonic once the preset is sent to it, so the mapping holds. The output also lets you check a DAW's MIDI setup with no keyboard attached. Channel-mode messages (all notes off, reset) are never sent; MMC rows send their MMC command.

<p align="center"><img src="../docs/images/riddle-learn-sheet.png" width="560" alt="The Learn Sheet"></p>

## Labels on the picture and the overlay card

**View › Show Names on Picture** (⌥⌘T) labels every assigned control with its parameter's short name in its instrument's colour (*Cut*, *Res*, *Fdr 3*, *Joy Up*); **Show CC on Picture** (⌘T) shows the message numbers instead. Choosing the mode that is on turns the labels off.

**File › Print Card** (⌘P) prints a card of the selected preset for the desk or the keyboard: the picture with the labels, the instruments with their channels, the three zones, and a legend per instrument (control, parameter, message). The print dialog's *PDF* menu saves it as a file; **Export Card as PDF** (⌥⌘P) does that directly. A4 landscape; a very full preset's legend continues on a second page.

## Ready-made presets

The library's **Presets** tab holds the Factory and Starter presets and a **ready-made preset for every instrument** (by category; none for generic tables or tables that drive a host app, such as Analog Lab, KOMPLETE or Kontakt), plus *My Presets* (File > *Save Preset to Library*, ⌘S, stores the selected preset there; `~/Library/Application Support/OpenAudio Riddle/Presets/`). Drag one onto a slot A1–B10, or double-click it to load it into the selected slot.

Riddle places an instrument's parameters by what each control is good at:

| Ozonic control | Used for |
|---|---|
| Faders C1–C8 | levels and envelopes (orchestral: dynamics, expression, vibrato); **organs: drawbars C1–C9** |
| Fader C9 | the instrument's **master volume** (organs: the ninth drawbar, volume on the last knob) |
| Knobs | tone: cutoff, resonance, drive, LFO, glide, effects; a full set of 8 macros goes on the 8 knobs in order |
| Joystick | only a real XY control of the instrument (an XY pad, Omnisphere's Orb), never bend or modulation |
| Buttons | switches: articulations, legato, rotary, percussion, sostenuto / soft pedal, preset up / down |
| Wheels, strip, pedals | pitch bend, modulation, aftertouch, expression / breath, sustain — as the instrument defines them |
| Transport buttons | MMC (or Mackie Control in the mixer preset) |

## Drag and drop (as in Enigma)

| Drag | Onto | Result |
|---|---|---|
| a preset | another preset | **swap**; hold **⌥** to **copy** |
| presets | a bank in the bank list | copied into that bank at the same places |
| a bank | another bank | replaces its contents |
| a control (picture or list) | another control | swap; ⌥ copies |
| a library parameter | a control | the control sends it, linked |
| a library instrument | a row of controls | its suggested layout onto that row |
| a library preset | a slot | the preset replaces the slot |

Read-only banks (Factory, Starter) refuse drops; the info bar says why. Everything can be undone (⌘Z) and redone (⇧⌘Z).

## Menus

**File**: New Bank ⌘N, Duplicate Bank ⌘D, Rename, Delete, Import Bank ⌘O, Export Bank ⇧⌘E, Export SysEx ⌘E, Print Card ⌘P, Export Card as PDF ⌥⌘P, Save Preset to Library ⌘S. **Edit**: Undo ⌘Z, Redo ⇧⌘Z, Copy Preset ⌥⌘C, Paste Preset ⌥⌘V, Clear Control ⌘⌫. **Keyboard**: Receive All ⇧⌘R, Send Preset ⌘U, Send All ⇧⌘U, Abort Current Transfer ⌘., Learn Sheet ⌘K, Find Keyboard ⌘R. **View**: Classic ⌘1, Improved ⌘2, Picture / List ⌘B, Show CC on Picture ⌘T, Show Names on Picture ⌥⌘T, Show Library ⌘L, Show Editor ⌘I.

## Building

- `make -C app test` — the logic tests (protocol, definitions, banks, library, layouts, presets); any recent macOS with the Command Line Tools.
- `make -C app app` — the app, on macOS 10.13.6 with Xcode 9.4.1 (one build runs on 10.13 to 15). It needs, from your own copy of Enigma 1.2.2, the Ozonic definition (`ENIGMA=<Enigma.app>/Contents/Resources/Definitions`) and Enigma's libraries (`ENIGMALIB=<Enigma.app>/Contents/Resources/Library`); they go inside the app and are not in this repository.
- `installer/make-dmg.sh` — the disk image (builds the app on the build Mac).
- `tools/libraries/` — the generators of Riddle's libraries and of the catalog (`research/batch*.json`, one entry per product with its sources).
- `tools/ozemu/` — **OzonicEmu**, a CoreMIDI driver that behaves like an Ozonic (identity, memories, transfers, a byte log): Riddle and Enigma were tested against it.

Design notes: `docs/RIDDLE_PLAN_v1.md`, `docs/RIDDLE_LIBRARY_PLAN_v2.md`, `docs/PRESETS_RESEARCH_v1.md`; the reverse-engineering of Enigma is in [`docs/system-map/A7-enigma/`](../docs/system-map/A7-enigma/README.md).

## Ownership

M-Audio's Ozonic definition, factory presets, controller names, the keyboard drawing and Enigma's libraries are M-Audio's / Avid's and ship unmodified inside the app only, so that Riddle can edit the keyboard as Enigma did — see [`NOTICE.md`](../NOTICE.md). Product names in the library belong to their makers; the library only lists which MIDI messages their products respond to.
