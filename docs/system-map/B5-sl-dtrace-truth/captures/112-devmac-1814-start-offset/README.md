# 112 - recording offset over ten stream starts, before and after R166 (2026-12-25)
Dev Mac (macOS 14.8.9), one FireWire 1814, 48 kHz, cable Out 3 -> In 3, `tools/startoffset.sh 3 10` (each start is one run of `looplat`, one click a second).
- **Driver 0.5.1** (`before-0.5.1.txt`): 1348 or 1356 frames, 8 apart. In starts 4, 7 and 8 the first click gives 1348 and the later ones 1356, so the value also moves inside a run. Cause of that move: not known.
- **Driver 0.5.2** (R166, `after-0.5.2.txt`): 1337 to 1347 frames; start values 1337, 1339, 1341, 1343, 1345. In start 9 the value moves by +8 inside the run.
- **Driver 0.5.2, by Core Audio time stamps** (`after-0.5.2-stamps.txt`, `tools/startstamp.c`): 217 to 227 frames, always 1120 less than the counted value; no jumps in the input or output time stamps. So the variation is in the samples, not in the measuring. Starts 4 and 11 move by +8 inside the run.
- **Not measured:** 0.5.1 by time stamps; the official driver; other rates; how the inputs sound with 0.5.2.
