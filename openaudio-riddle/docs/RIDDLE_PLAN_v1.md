# RIDDLE_PLAN v1 — OpenAudio Riddle 0.1.0

Detail of `docs/BUILD_OZONIC_PLAN_v3.md` §5 (approved 2026-12-14). Decisions: standalone app, folder `openaudio-riddle/` on branch `ozonic`;
Ozonic only; OA MAFW panel look; drag-and-drop `.dmg` per edition, no `.pkg`; Enigma material inside the built `.app` only; imports Enigma 1.2.2
files and `.syx`; Classic + Modern built together; no explanatory text on screen (explanations in this README / the manual).

## Layers (app/Sources)
| File | Content | Status |
|---|---|---|
| `RiddleSysex.swift` | identity, data / short frames, checksum, nibbles, stream split (E1 §3-5) | done, tested |
| `RiddleDefinition.swift` | `.eld` definition, ROM bank, frame layout per ID (E1 §5d, split 33) | done, tested |
| `RiddleTransfer.swift` | identify / download / upload state machine, timing (E1 §5b) | done, tested |
| `RiddleKeyboardSim.swift` | simulated keyboard (tests, demo) | done |
| `RiddleFiles.swift` | Enigma banks, `.syx` | done, tested |
| `RiddleMIDI.swift` | CoreMIDI: devices, entity 0 source/destination 0 (as Enigma), send / receive, virtual demo keyboard | next (R-3) |
| UI | device picture with the controls (definition coordinates), bank and preset lists, control / zone editor (OA MAFW style) | next (R-5) |
| build | Makefile `app` (Classic on the build PC, Modern), bundles `Ozonic.eld` from the private `_vendor/` | next (R-1 / R-8) |
