# Glue — state

**2026-12-17. Glue 1.1.0 is in source and tested, not packaged, installed or published:** the colour calibrated to 0 VU = −18 dBFS with its maximum at 0 dBFS, a new transformer, Drive as hotter
gain, an Output (0 dB to start with), HP and LP filters on every channel, a new compressor (five classic units, eight sources), a drum phase align, and three FX buses (Plate, Echo, Room) whose returns are six more channels of the Glue device. Host tests pass on both Macs (G14–G17).
Plan: `GLUE_FX_PLAN_v1.md`.

Next, on the user's word:
0. the user is looking at the app's layout (demo mode on the iMac); the packages come after that;
1. install the 1.1.0 package (it restarts Core Audio) and listen: the voicing and the FX defaults are design values, nobody has heard them yet;
2. check the 22-channel device in the DAW. DAW sessions that use the Dual Glue aggregate need their inputs mapped again (B from 23, raw from 45);
3. at release: the main `README.md` Glue section (chain, Output, FX, Dual numbering, download names) and a new app image.

**2026-11-09. Glue 1.0.0 is published** with OpenAudio BeBoB MAFW 0.6.0 (GitHub release v0.6.0): disk images
`OpenAudio-Glue-1.0.0-classic.dmg` (macOS 10.13 to 10.15) and `-modern.dmg` (macOS 11 to 15, Intel). FireWire 1814 only. Branch
`glue` is merged into `main`. Quality over CPU (user). GUI: OA MAFW panel style, plug-in-simple (user).

**User, 2026-11-02 (G12): "the tests in the real high sierra iMac ran fine. everything works as should."** This is the user's
report on the build PC (10.13.6, two FW1814s). No capture of it is recorded.

| Phase | Status |
|---|---|
| 0 — checks | **done** (G1–G6) |
| 1 — DSP library + tests + bench | **done** (G7, G8); Colour v2 and the global Drive |
| 2 — kext glue tap | **released** in driver 0.4.0 (R143), with `ringGeneration` (G11) |
| 3 — AudioServerPlugIn | **released**; runs on hardware (G11, G12); FireWire 1814 only |
| 4 — Glue app | **released**; the main panel 2.2 has a menu item that opens it |
| 5 — installer + docs | **released**: Classic and Modern packages, a disk image with an Uninstall app (G13) |

## Open
1. **Core Audio SIGILL at restarts** (G11): unverified whether Glue adds to it (Apple code, also seen without Glue). On demand.
2. **A unit switched on or off while Glue is in use:** the main driver's bus-reset fix (main R144) was tried by the user with the
   Glue setup on 2026-11-09 (audio pauses and comes back, no panic); no capture of the Glue device across it is recorded.

## Dual (G9, G10)
The target setup is two FW1814s in the panel's Dual mode. The "Dual FireWire 1814 Glue" aggregate (Glue A, Glue B, FW1814 A,
FW1814 B) gives processed inputs 1–32, raw inputs 33–64 and outputs 1–24. The app creates it. The two units can sync over word
clock or ADAT (G10).
