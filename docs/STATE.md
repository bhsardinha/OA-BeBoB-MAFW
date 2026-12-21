# STATE — M-Audio FireWire 1814 driver, current project state

> **Removal notice (2026-10-14):** all pre-pivot code and docs (`_legacy_pre_ghidra/`, `openaudio-fw1814/firmware-helper/`, `openaudio-fw1814/legacy-mod/`) were deleted from the working tree at the user's request. They are recoverable from git: `git show d1-approved-2026-10-14:<old path>` (tag `d1-approved-2026-10-14`, commit `a9cb63c`). References to those paths in this file or in `docs/system-map/` are historical. `openaudio-fw1814/` is intentionally empty; new code is built from scratch per `docs/BUILD-PLAN.md` once the user approves it.

Snapshot as of **2026-12-21**. Updated with each Part A/B/C/D commit and each build milestone.

Resume anchor: `docs/project/NEW_PLAN.md` → this file → `system-map/README.md` → the in-progress Part N.

## 2026-12-21 - Glue 1.1.0 and Riddle 0.3.0 published on release v0.7.1; project reorganized (R165)
`glue-1.1` merged; plans and trackers in `docs/project/`, the macOS-range plan in `docs/compatibility/`, older log entries in `docs/archive/`. Glue 1.1.0 (both editions) and Riddle 0.3.0 built on the iMac and uploaded to release v0.7.1 (kit, Glue 1.0.2, Riddle 0.1.0 removed); public `38ea3c6`. Glue 1.1.0 not yet installed or heard; Riddle 0.3.0 not yet opened.

## 2026-12-18 - Ozonic: the volunteer's run works (R164)
First run with a real Ozonic (volunteer on issue #1, macOS 15.8.2, Modern 0.7.1): starts from flash, 4 in / 4 out at 44.1-96 kHz, loopback clicks back on inputs 3/4 (the video's sound), MIDI ports Keyboard / External, panel 2.3 on every page, Riddle received the 20 presets, no panic. The kit's `looplat` / `aduplex` read zeros: Terminal had no Microphone permission (user: that was the issue; the products never need it). Capture 110; README, kit README, plan v3 and the Ozonic tracker updated. Not confirmed: MIDI from the keys, the mixer by ear, Riddle sending. Second run with Terminal allowed: 17.3 ms round trip at 256 frames (README latency table; `looplat`'s false "no click came back" fixed).

## 2026-12-17 - Glue 1.1.0 in source (Glue G14-G17)
Colour calibrated to 0 VU = -18 dBFS with its maximum at 0 dBFS, an Output control (0 dB to start with), HP/LP filters per channel, a new compressor (eight sources after five classic units), a drum phase align, and three FX buses (Plate, Echo, Room) as six more channels of the Glue device. Host tests pass; not packaged, not installed, not heard, not published. The driver and the panel are unchanged. Details: `openaudio-glue/docs/STATE.md`. 2026-12-21: both packages (Classic, Modern) built on the build iMac; every Glue test passes there; merged into `main`.

## 2026-12-15 (later still) - Riddle 0.2.0 built (R163)
Phase L4 of the library plan: the "OpenAudio Riddle" MIDI output, the Learn Sheet, names on the picture, the overlay card (print / PDF). Disk image built and checked; not published.

## 2026-12-15 (late night) - 0.7.1 published, 0.7.0 withdrawn (R162)
Package 0.7.1 (driver 0.5.1 with the startup-panic fix R161, panel 2.3, installers R160) with Glue 1.0.2, Riddle 0.1.0 and the kit is GitHub release v0.7.1; release v0.7.0, its tag and its public commits are gone (public `main` = 0.6.0, `a09d59d`, 0.7.1 `e7637c4`). The build iMac runs 0.7.1 Classic.

## Older entries
Everything before the 0.7.1 release: [`docs/archive/STATE-until-0.7.1.md`](archive/STATE-until-0.7.1.md).
