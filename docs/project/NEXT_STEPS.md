# NEXT_STEPS — resume anchor (rewritten 2026-10-15)

> **Removal notice (2026-10-14):** all pre-pivot code and docs (`_legacy_pre_ghidra/`, `openaudio-fw1814/firmware-helper/`, `openaudio-fw1814/legacy-mod/`) were deleted from the working tree at the user's request. They are recoverable from git: `git show d1-approved-2026-10-14:<old path>` (tag `d1-approved-2026-10-14`, commit `a9cb63c`). References to those paths in this file or in `docs/system-map/` are historical. `openaudio-fw1814/` is intentionally empty; new code is built from scratch per `docs/BUILD-PLAN.md` once the user approves it.

Read this first after a context clear, then `docs/project/NEW_PLAN.md` → `docs/STATE.md` → `docs/BUILD-MANUAL.md` §0 → `docs/system-map/README.md`.

## 2026-12-21 - published: Glue 1.1.0, Riddle 0.3.0 (R165)
Next, on the user's word: install Glue 1.1.0 on the iMac and listen (voicing and FX defaults are design values; the 22-channel device in a DAW); open Riddle 0.3.0. Later: Riddle for the other 14 Enigma keyboards (plan draft 2026-12-20). The volunteer may report more on issue #1.

## 2026-12-18 - Ozonic volunteer run works (R164)
Done: the report read (capture 110); the Ozonic counts as working (user). Replied on issue #1 (2026-12-18, comment 7848329435): the Microphone explanation; asked about playing and recording in and outside the DAW, bugs, and suggestions for the panel and Riddle. Second report (Terminal allowed): 17.3 ms at 256 frames; answered on issue #1 (comment 7893096250: why 17 ms, 64 / 32 samples for live monitoring; the tool bug fixed). Next: the volunteer's further testing. Rebuild the kit with the fixed `looplat` when the build PC is back. The kit's README has the Microphone step (the v0.7.1 release asset still has the old README).

## 2026-12-17 - Glue 1.1.0 in source (Glue G14, G15)
Packages built 2026-12-21 (iMac, tests pass); merged into `main`. Next, on the user's word: install and listen (voicing and FX defaults are design values), check the 22-channel device in the DAW, then the release (`openaudio-glue/docs/STATE.md`).

## 2026-12-15 (later still) - Riddle 0.2.0 built (R163)
Next: publish it when the user says (replace the Riddle asset of release v0.7.1, or a new release); a DAW check of MIDI Learn and Mackie Control from the virtual port.

## 2026-12-15 (late night) - v0.7.1 published, v0.7.0 withdrawn (R162)
Next: the volunteer's report (issue #1; links now point at v0.7.1) → F7 / V-3; the Modern 0.7.1 package on the dev Mac when the user wants it; Riddle 0.2.0.

## Older entries
Everything before the 0.7.1 release: [`docs/archive/NEXT_STEPS-until-0.7.1.md`](../archive/NEXT_STEPS-until-0.7.1.md).
