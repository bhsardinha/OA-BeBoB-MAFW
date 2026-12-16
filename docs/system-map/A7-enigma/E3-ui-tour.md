# E3 — Enigma 1.2.2 window tour on the SL rig (2026-12-14)

Enigma 1.2.2 running on `fw1814-sl` (10.6.8, no keyboard attached), driven with `openaudio-mafw-bebob/tools/slpanel.py`
(`SLOWNER=Enigma SLBUNDLE=co.uk.evolution.enigma`; new commands `screen`, `key`, `drag`). Screens in `screens/`. Enigma was left as found
(graphic overview on, CC badges off, editor closed, library drawer open). Nothing was created, saved or sent.

## Window (e01-start.png)
* **Toolbar:** Download (receive) · Upload (send) · Update (firmware) · ⓘ (Show Editor) · library button (Show Library Drawer; the
  mixer-icon button at the bottom right also toggles it).
* **Bank list** (top left): one row per bank, icon by kind (`Bank_ROM`, `Bank_User`, `Bank_Device`, `Bank_Device_Active` in Resources).
  With *Display All Devices Defaults* on it lists the ROM banks of every supported keyboard (Oxygen 61, Oxygen 8 v2, Ozonic, Trigger
  Finger, UC-33, X-Session, …). Bottom: **+** (New Ozonic Preset Bank) and **refresh** (Refresh Device List).
* **Preset list:** 1-20 with names.
* **Picture** (horizontal scroll unless *Scale Device Picture to Fit*) and the **zone keyboard** below it: one row per zone (Zone 1-3),
  the zone's range coloured.
* **Library drawer** (right): *Libraries* (first **"Ozonic Controllers"** = the definition's own `midicc.xml`, then GM, GM2 and Sysex,
  MIDI Notes, MMC messages, the vendors …) over *Controls* (the selected library's entries); caption "Drag & Drop controls to the device".

## Menus (menus.png, menu-File-crop.png)
* **File:** New Ozonic Preset Bank ⌘N · Import Preset Bank… · Export Preset Bank…
* **Edit:** Undo / Redo · Cut / Copy "<bank>" / Paste / Clear · **Duplicate "<bank>"** ⌘D · Select All.
* **Device:** Update ⌘U · Upload · Download · Activate device · Abort Current Transfer ⌘. · **Refresh Device List** ⌘R.
* **Window:** Display All Devices Defaults · **Show Graphic Overview** ⌘B · **Show CC/Channel on Graphic** ⌘T · Scale Device Picture to
  Fit · **Show Library Drawer** ⌘L · **Show Editor** ⌘I · Zoom / Minimize.

## Views
* **CC/Channel on Graphic** (e04): a small boxed number on every control of the picture (its CC: 11 on the expression pedal, 146 on the
  sustain, 144 on the pitch wheel, 1 on modulation, 60/61/80/81 on knobs …).
* **Graphic overview off = list** (e06): columns *control* · **C** (CC) · **Parameter** (name from the libraries: "GM General Purpose
  Controller 4", "Pitch Bend", "GM Modulation", "Channel Pressure", "GM Expression", "MIDI CC Toggle", "OFF"; E2 §2 `origin cache`) ·
  **Ch.** · **MS** · **LS** · **Pg** · **Comment**.
* **Editor** (⌘I, floating panel, editor.png region of e06): tabs Zone 1-3 (Zone 4 disabled); *Control Parameters* (MIDI CC, Parameter,
  Channel, data 3/Max, data 2/Min, data 1/Program, Comment); *Zone Information* (Channel, Lower / Upper Limit as **note names** C2-C5,
  Program, Bank MSB / LSB, Octave Shift, Transpose); *Preset Extra Variables* (Drawbar, Global Channel, Octave, Transpose, Active Zones
  1 / 2 / 3 checkboxes).

## Not explored (would change Enigma's state on the rig)
New / duplicate / import / export a bank, drag a library entry onto a control, Refresh Device List with a keyboard attached.

## 5. Drag and drop (decoded 2026-12-15; `ghidra-exports/enigma-dragdrop-2026-12-15.txt`)
* **Sources** (`FUN_00012fd4`, the table's pasteboard writer): the bank list → `copy.source.bank` (bank unique ids); the preset list →
  `copy.source.presets` (several rows); the list view's controls → `copy.source.controls` (several rows); the library's Controls list →
  `edit.one.origin` + `library drag` (an edit, E2 §2). Pasteboard type `ApplicationDD`, placeholder string; the payload stays in Enigma's
  own "current drag" state.
* **Destinations** (`FUN_000128a6`, validate): a bank row → `copy.destination.bank` (and selects that bank); a preset row →
  `copy.destination.presets`; a control row → `copy.destination.controls` ("drop rows": a block). `copy.swap` = 1 unless Option is held
  (`modifierFlags & 0x80000`): **a plain drop swaps, Option copies**. The copy itself: `FUN_00029186` / `FUN_00025948`.
* Riddle (plan v2 §4b): the same sources and destinations and the swap / Option-copy rule; between banks always a copy; read-only
  (Factory) destinations refused; a control is only copied onto a control whose type supports its message; plus controls dragged on
  the picture, presets dragged to and from the library, instruments dropped on a row of controls or on a setup chip.
