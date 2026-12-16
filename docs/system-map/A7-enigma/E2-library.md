# E2 — Enigma 1.2.2 parameter libraries (`.ell`) and the control's origin (2026-12-14)

Bundle: `_vendor/Enigma-1.2.2/Enigma.app` (sha256 0bd665d4…). Decompile: `ghidra-exports/enigma-library-2026-12-14.txt`
(`scripts/EnigmaMidiFuncs.java` on the strings `origin`, `origin cache`, `edit.one.origin`, `library drag`, …). Used by Riddle's library
(`openaudio-riddle/docs/RIDDLE_LIBRARY_PLAN_v1.md`, R153).

## 1. Files (read with plistlib / plutil, all 100 folders)
* `Resources/Library/**.ell`: a folder per library with `definition.xml` (`{"library": {…}}`); vendor folders nest them
  (`Reason.ell/Subtractor.ell`). 100 folders: **98 usable libraries, 3,857 entries**. `Novation.ell/V-Station.ell` (109 entries) has stray text after a closing tag
  (line 96: `</string> mikemorework`): Python's plistlib accepts it, Foundation (`plutil -lint`, NSDictionary) refuses it — Riddle drops the
  stray text and reads it; `Spin Audio.ell/3D Chorus.ell` is an unfinished template (`<integer>CC#</integer>`, `control` =
  `midicc=CC# channel=Channel # …`), unusable; `MIDI CC toggle.ell` is empty. (A7 README's "42" counted the top level only.)
* Library keys: `name`, `short name` (93), `description`, `unique id`, `priority` (200 GM, 205 GM2, 310 MIDI Notes, 320 MMC, 450-456
  Gmedia/Wizoo/WoW, 500 the rest), `editors` (button toggle editor: `Toggle Value 1` = `msb`, `Toggle Value 2` = `lsb`), `controls`.
* Entry keys: `name`, `desc`, **`control`** (all 3,857: `midicc=74 msb=127 lsb=0`; fields `midicc`, `msb`, `lsb`, `program` (205),
  `channel` (140); `-` = not set, e.g. MMC `midicc=149 channel=127 msb=- lsb=1`), `MIDICC` / `MIDIcc` (spelling varies; same number),
  `Button` (editor name), `labels` (229: field captions, e.g. `program=Program:msb=Bank MSB:lsb=Bank LSB`), `ctrl_type` (141, all
  `!Encoder` = not for faders/knobs). Message numbers used: CC 0-127 (3,564), 128-130, 134/135 (NRPN), 138-145, 147 (notes, 153),
  149 (MMC, 13), 150-152 (GM2 SysEx).
* `Definitions/Globals.xml`: shared editors (`edit lsb`, `edit msb+lsb`, `edit program+msb+lsb`, `edit (un)signed14`) and value types.
* The user's libraries: `~/Library/Application Support/Enigma/Library` (string `mkdir -p "%s/Library"` after `/Library/Application Support/`).

## 2. Drop = "sets control to %s" (`FUN_00021f1e`, `FUN_00012fd4`)
* Dragging a library row puts `edit.one.origin` = the entry's runtime **unique id** and `library drag` = 1 on the pasteboard state
  (`FUN_00012fd4`, `@0x13490-0x134f0`).
* Applying it (`FUN_00021f1e`): the drop is valid only if the entry's message number is in the target control type's
  `MIDI.supported cc` (Ozonic definition: Slider / Knob / Wheel / stick / AT_strip / Volume `0-127, 128-144, 255`; Button / Pedal
  `0-127, 128-154, 255`); then the entry's `control` fields are written into the control and `origin` is stored. No conversion between
  fader and button: on a button the same `msb` / `lsb` are the two toggle values (the library's "default toggle" editor).
* **`origin`** (an integer in the control's dictionary) = `(library unique id << 16) | entry index`: `FUN_0000fc6a` selects the
  library with `origin >> 16` (`FUN_0001e0f2`, then its `visible list index`) and the parameter row with `origin & 0xffff`.
* **`origin cache`** is runtime only: cleared for every control of every preset on load (`FUN_0001c07a`) and rebuilt for display
  (`FUN_000239ce`): with an origin, `library short name + " " + entry name`; without one, the first visible library by `priority` with an
  entry whose `midicc` matches the control (`FUN_0001c16c`), **only among libraries with priority <= 299** (`if (299 < priority)` in
  `FUN_000239ce`: the device list, GM 200, GM2 205; vendors never name an unlinked control). This is the definition's "Parameter"
  column (`origin cache.name`). Riddle's implementation reproduces Enigma's list view of ROM preset 20 on the SL rig (E3, tests).

## 3. Not verified
* Whether Enigma writes `origin` into saved preset files (the ROM has none) — open a Riddle bank with `origin` in Enigma on the SL rig.
* That the runtime unique id is exactly the file's `unique id` (the code shifts and looks the library up by it; the error strings
  "File does not have a valid unique ID" / "Unique id conflicts with Library" point that way) and the index is the `controls` order.
