# Provenance — OpenAudio Riddle (RD1, RD2, ...)

The spec is M-Audio's Enigma 1.2.2 (`_vendor/Enigma-1.2.2`, private) and its Ozonic definition; decode notes in
`docs/system-map/A7-enigma/` (E1) and the main log (R147, R149, R152).

## RD1. Protocol and layout implemented from the decode - 2026-12-14
* `RiddleSysex` = E1 §3-5 (identity request / reply, manufacturer 00 20 08, envelope, checksum, nibbles, short frames); `RiddleDefinition` = E1 §5d
  (table @0x67020 = the definition's sysex list; ranges; defaults; receive drops default values); `RiddleSession` = E1 §5b (download request
  00 01, ACK per frame, upload preset-major / ID-minor, resend up to 4, abort; 1 s / 5 s / 5 s).

## RD2. Deviations from Enigma 1.2.2 (each a fix of an apparent Enigma defect; to confirm on hardware)
1. **Knob/key split = 33** (Enigma: `sysex button index` absent → 0, which would send empty frames for IDs 2-5, 11-19). Source: the manual's
   Appendix B1 / B2 and p.18 (R152 addendum). Zone frames: 4 elements ("as 4 bytes"), variables: 8.
2. **Octave (ID 18) read as signed** like transpose (19) and variables (11): the definition's octave range is -10..10.
3. **Abort frame uses the device ID** from the identity reply (Enigma uses its field `+0x1c` = reply byte 4, E1 §4 note).

## RD3. Tests - 2026-12-14
`app/Tests/RiddleTests.swift` (`make test`): 33 checks — bytes, Ozonic definition, all 20 ROM presets through frames and back, download with
a corrupted frame, upload, timing, Enigma bank and `.syx` round trips. Pass on Swift 6 (dev Mac) and Swift 4.1.2 (build PC). Swift 4.1 note:
its SILGen crashes on an autoclosure that captures a top-level `guard let` binding in a script file — avoided in the test file.

## Riddle 0.2.0 (2026-12-15): L4 tools
Virtual MIDI source, Learn Sheet, names on the picture, overlay card. Evidence and what was checked: main `docs/system-map/PROVENANCE-RESOLUTIONS.md` R163.
