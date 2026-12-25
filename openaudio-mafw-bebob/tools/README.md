# Bench tools (not shipped)

All run on the build PC (10.13.6) unless stated; build on the build PC (`scripts/sync-to-buildpc.sh` copies `tools/`, and **rsync --delete removes any
binary built inside `~/Programming/OpenAudio/oa-build/tools`, so rebuild after each sync**):

    cc -o <name> <name>.c -framework CoreAudio -framework CoreFoundation -framework IOKit -framework CoreMIDI

Elsewhere: the **Ozonic volunteer kit** (`../volunteer/ozonic/`: `ozonic-volunteer.sh` check / install / collect / uninstall, `make-kit.sh` builds
`halinfo`, `ratecycle`, `aduplex`, `looplat`, `midiprobe` and `maprop` for macOS 11+ Intel into `dist/ozonic-volunteer-kit.zip`) and the **emulated
Ozonic** for Riddle and Enigma (`openaudio-riddle/tools/ozemu/`).

| tool | what it does |
|---|---|
| `ozsim/` | **Ozonic panel simulator** (2026-12-14, R148): `ozsim.dylib` (i386 IOKit interposer for the official panel, `DYLD_INSERT_LIBRARIES`; `OZSIM_MODE=sim` shows the device in `OZSIM_PLIST` and hides every other M-Audio class, `trace` passes through and logs; `OZSIM_LOG`, `OZSIM_METER_FILE`), `make-ozonic-plist.py` (the simulated Ozonic, sourced), `ozsim-decode.py` (slpanel `seq` log + `ozsim.log` → action → setProperties), `sl-ozsim-*.seq`. Build on the build PC: `clang -arch i386 -mmacosx-version-min=10.6 -dynamiclib -O2 -Wno-deprecated-declarations -o ozsim.dylib ozsim.c -framework IOKit -framework CoreFoundation`. Recipe and results: capture 109 README |
| `maprop` | read/write `MA*` properties through the same IOKit calls as the panel; `MA_CLASS=com_m_audio_FW1814Device` selects the official driver on the SL rig; `maprop allxml` prints `MAMetaAllProperties` as an XML plist; `maprop setxml FILE` writes such a dump back with one `setProperties` (as the helper's replay; rate/lock/bandwidth/engine-option and `MAMeta*` keys left out); with two units, `MA_CLASS=com_openaudio_FWAudiophileDevice` (or `…FW1814Device`) picks one |
| `factory-diff.py` | compares a `maprop allxml` dump taken after `MAMetaResetToFactorySettings` with the official driver's settings file after its factory reset (capture 92 for the Audiophile); acceptance of AP-3.6 in the hardware run |
| `halwatch` | log CoreAudio HAL notifications of the FW1814 (what Audio MIDI Setup reacts to) |
| `aduplex` | duplex CoreAudio client that outputs silence and reports callbacks/peaks (streaming smoke test) |
| `halinfo` | latency numbers CoreAudio reports (device latency, safety offset), buffer range, available rates |
| `looplat` | **real** round-trip latency with an analog Out n -> In n loopback (`looplat [RATE [BUFFER [SECONDS]]]`) |
| `ratecycle` | walks the interface through a list of rates with CoreAudio and prints status + in/out channel counts after each; **the same tool runs on the SL rig** |
| `midiprobe` | CoreMIDI list/send/listen/loop, shows the device image path, `removedev` drops a stale device from the MIDI setup |
| `mafw-start.c` | firmware start helper from the early bring-up |
| `chtone` | a quiet 1 kHz sine on one output channel of the default device, or of one named in DEVICE (capture 105); `tonech` is the one that picks our unit by `OA_DEV` |
| `fwmixwrite` | writes zeros to the FW1814 mixer window from user space (R134): tells a device that refuses mixer writes from a kext object that fails |
| `slwakewatch.d` | DTrace on the SL rig: the official driver's log lines across sleep, wake and power loss (R134) |
| `startoffset.sh`, `startstamp.c` | recording offset at each start of a stream, Out n to In n (R166, capture 112) |

## Two units attached
`halinfo`, `ratecycle`, `loopcheck`, `looplat` and `aduplex` take the first CoreAudio device whose UID contains `FWEngine2`; with both units attached set
**`OA_DEV=<part of the UID>`** — the UID is `com_m_audio_FWEngine2:0x<GUID>`, so the GUID picks a unit (`OA_DEV=d6c0300211d54` = the Audiophile,
`OA_DEV=d6c040012337f` = the bench FW1814; case-insensitive). The phase-7 session script `tests/hw-smoke/phase7.sh` (with `tests/hw-smoke/p7util.py`)
builds these tools into `tools/build/` on the build PC and sets `OA_DEV` / `MA_CLASS` from `UNIT=`.

## Panel CPU bench (`panel-cpubench.sh`, R119)
`panel-cpubench.sh "<label>" [panel args]` runs a demo panel for ~25 s and prints the panel's and WindowServer's average CPU (`top`, 5 s samples). Panel bench options (demo mode only): `--big-meter` opens the big meter, `--no-panel` hides the panel windows. Examples: `panel-cpubench.sh "mixer"`, `panel-cpubench.sh "big meter" --big-meter --no-panel`. Keep the screen awake and unlocked (`caffeinate -d -t 1800`): hidden or covered windows stop drawing by design.
Advanced windows (2026-10-28): `--open-advanced daw|monitor|console|hybrid` opens the first unit's Advanced window in that mode; with
`--devices 2 --dual`, `--open-dual daw|console` opens the Dual window in that mode (always name the mode: the window reopens in the last mode
it was in, and a snapshot run leaves it in Console). The demo peaks are shaped like real material (drum hits falling ~180 dB/s, sustained
channels, one-tick transients near 0 dBFS, silent channels); `--fixed-meters` freezes them (the 0 % reference).
Other Advanced bench aids (panel, not shipped behaviour): `OA_LOG_WRITES=1` prints every `setProperties` batch the panel sends (time, unit, keys
and the driver's result) to stderr; `--snapshot DIR --advanced` without `--demo` runs the snapshot pass on the real first unit and prints each mode's scene as
read back from the driver after the switch (`printScene`), the check used in capture 108; Advanced and Dual snapshots are WindowServer window
captures, so the screen must be awake and unlocked (a locked screen leaves the run waiting).

## Running on the MacBook Air (`192.168.100.22`, 10.13.6)
The Air has no Xcode and `sudo` there needs a password. Build the tools on the build PC (`cc -w -mmacosx-version-min=10.13 -o <name> <name>.c -framework CoreAudio -framework CoreFoundation -framework IOKit -framework CoreMIDI`), copy the binaries to `~/fw1814-captures/tools/` on the Air (persistent, not `/tmp`) and run them over SSH. They need no root; loading kexts and installing packages does (the user does that locally).

## Running on the Snow Leopard rig (`ssh fw1814-sl`, official driver v1.9, 10.6.8, no compiler)
Build on the build PC (Xcode 9.4.1 still targets 10.6 for x86_64; i386 is gone):

    cc -w -arch x86_64 -mmacosx-version-min=10.6 -o ratecycle-sl ratecycle.c -framework CoreAudio -framework CoreFoundation

then `scp` it to the SL into the persistent folder **`~/fw1814-captures/tools/`** (never `/tmp`). Run only while nothing streams (a rate change while a client streams
panics v1.9). The SL HAL applies a rate request only while the client's run loop spins (`ratecycle` already does that). Put the SL back to the rate it had (48 kHz).
Example: `~/fw1814-captures/tools/ratecycle 48000 192000 48000` -> capture 85.

`slfwread` (read-only status-packet reads, nothing written): `status [N [ms]]` = the Audiophile's 60-byte packet (capture 93); `block1814 [N [ms]]`
= the FW1814's 88-byte packet, word 20 decoded as the kext does (rate field byte 0x52, lock byte 0x53; capture 98, R131); `quad HI LO`. Built on the
dev Mac (15.2 SDK) it needs `clang -arch x86_64 -mmacosx-version-min=10.6 -fno-stack-protector -D_FORTIFY_SOURCE=0 -Wl,-no_pie slfwread.c -framework
IOKit -framework CoreFoundation` (without those flags it segfaults at start on 10.6.8); on the rig as `~/fw1814-captures/tools/slfwread-b1814`.

## Reading the clone's kernel diagnostics
The build PC's `dmesg` ring and unified log lose this kext's `IOLog` lines under the IOAudio debug flood. The kext therefore keeps a ring of format-change events in the
registry property **`MADebugTrace`**: `ioreg -r -c com_openaudio_FWAVCAudioDevice -l | grep -A20 MADebugTrace`.
