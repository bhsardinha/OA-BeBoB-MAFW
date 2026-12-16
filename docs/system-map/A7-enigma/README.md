# A7 — Enigma (M-Audio keyboard librarian/editor), reference for the Ozonic keyboard side

Opened 2026-12-14 (Ozonic phase 0, branch `ozonic`). Enigma is not part of the M-Audio FireWire driver bundle; it is the separate application the Ozonic manual names for "organize and store your presets and any programmed memories" (man p.19). The user wants a **modern Enigma** in the Ozonic plan (2026-12-14), so this section is the spec for it.

## Bundle
* **Enigma 1.2.2**, `co.uk.evolution.enigma`, "© 2006 Avid Technology", principal class `LibrarianApp`, signature `EvLb`. Executable universal **ppc750 + i386**, 958,420 bytes, sha256 `0bd665d46caae875a1202265d0d3985bcc50966e483d094cbfb16d20a4dcfaf9`. Copied byte-for-byte from the SL rig (`/Applications/Enigma.app`, 611 files, hashes equal) to `_vendor/Enigma-1.2.2/` (**private**; `sync-to-public.sh` removes `_vendor/`).
* Cocoa/Objective-C UI over a C core (an `XNode` tree that mirrors the plist definitions). 32-bit: runs on 10.6-10.14 Intel, **not** on macOS 10.15+ (no 32-bit) — hence the modern rewrite for the Modern edition.

## Ghidra
* Project `ghidra-project/enigma-1.2.2` (program `Enigma.i386.bin` = the i386 slice extracted with `lipo -thin i386`; auto-analysed headless 2026-12-14, `ghidra-project/import.log`). Private (the public sync removes `ghidra-project/`).
* `scripts/EnigmaMidiFuncs.java`: decompiles every function that references a string matching a regex or calls a matching external symbol. Run 2026-12-14 with strings `Evolution device|manufacturer %08x|sysex|SysEx|device id|deviceID|groupID|PID|VID` and symbols `MIDI(Send|…|EntityGet.*)` → `ghidra-exports/enigma-midi-2026-12-14.txt` (19 functions).
* `ghidra-exports/enigma-sysex-builder-2026-12-14.txt`: the SysEx builder `FUN_0003bb9a` → `FUN_0003b906`, and the MIDI message-length helper `FUN_0003bbc0` (A1 `scripts/DecompList.java`).
* Modern `nm` refuses the slice (obsolete load command 16); use `otool` (`otool -ov` for the ObjC classes, `otool -Iv` for the import pointers).

## Data files (the definitions are plists, readable without RE)
| Path in `Contents/Resources/` | What it is |
|---|---|
| `Definitions/Ozonic.eld/definition.xml` | the Ozonic: identity (VID 1891, PID 278, Group ID 17, software 1.0), artwork coordinates, keyboard 37 keys / 3 octaves (base note 60), keyboard firmware min/current 100, 20 presets / 3 groups, MIDI (2 in, SysEx on input 0, 1 out), limits (3 zones, 8 variables, 50 controls), SysEx ID ranges (request 0-1, data 2-19, control 125-127), supported CC 0-127/128-154/255, default values (MIDICC 255, msb 127, zone notes 48-84), the **`sysex list`** (data ID → array + field + nibble/offset flags), controls, controller types, field descriptions |
| `Definitions/Ozonic.eld/rom.xml` | "Ozonic Defaults": the 20 factory presets (read-only ROM bank, `unique id` 7), each `zones` ×3, `variables` ×8, `controls` ×50; preset 1 "GM Preset" (= manual A1) |
| `Definitions/Ozonic.eld/midicc.xml` | "Ozonic Controllers": the 28 extended assignments (128 = pitch-bend sensitivity …) with their editors |
| `Definitions/Ozonic.eld/graphics/` | the device picture and control sprites |
| `Definitions/Globals.xml` | editors and value types shared by every definition and library |
| `Definitions/Mac.xml` | Mac UI defaults (control data field columns) |
| `Definitions/*.eld` | 16 other keyboards: Axiom 25/49/61, KSP88, MK-425c/449c/461c, O2, Oxygen 49/61, Oxygen 8 v2, Trigger Finger, UC-33, X-Session |
| `Library/*.ell` | parameter libraries: 42 top-level folders, **98 usable libraries / 3,857 entries** (E2; correction 2026-12-14: "42" counted the top level) |

## Notes in this section
* `E1-midi-protocol.md` — device discovery, identity handshake, SysEx envelope, checksum, ACK/NAK, download/upload, the builder encoding. **Decoded 2026-12-14 (R147).**

## Open
1. ~~Download sequence~~, ~~timeouts~~, ~~file location~~: E1 §5b-5c (R149).
2. Byte layout inside the zone and variable arrays; request ID 1.
3. Preset filename fields (`%03d-%04d-%08x-%08x.xml`) from the writer.

## Notes
* `E1-midi-protocol.md` — SysEx protocol, transfers, frame layout.
* `E2-library.md` — `.ell` libraries, the drop, `origin` / `origin cache` (R153).
* `E3-ui-tour.md` — the window, menus and views on the SL rig, screens in `screens/` (R153).
* `E4-emulated-keyboard.md` — Enigma against the emulated Ozonic (tools/ozemu): device bank, Update / Download, frame sizes, the receive crash (R154).
