# BUILD_OZONIC_PLAN v3 — M-Audio Ozonic in OpenAudio BeBoB MAFW + OpenAudio Riddle

Progress (2026-12-15, R150-R156): **K-1…K-6** (kext module) done; **P-1…P-6** (panel 2.3) done, plus the no-aux-gap layout and trackpad /
scroll-wheel control; **Riddle 0.1.0** done (protocol byte for byte with Enigma against an emulated Ozonic, layouts, banks, library, 100-product
catalog, presets); **IN-1…IN-5** done (versions, CHANGELOGs, installers, README / NOTICE, public audit, release notes); **V-1, V-2** done
(volunteer kit). Waiting: the release on the user's go-ahead, then **F7 / V-3** (the volunteer run with a real Ozonic and its corrections).

**2026-12-18 (R164): F7 / V-3 done.** The volunteer's run on macOS 15.8.2 (Modern 0.7.1) works: starts from flash, 4/4 at every rate, loopback
clicks back on inputs 3/4, MIDI ports, panel, Riddle Receive; no corrections needed. The kit's loopback read zeros because Terminal had no
Microphone permission (user: that was the issue). Capture 110.

Status: **v3, 2026-12-14, APPROVED by the user ("approved", 2026-12-14); the release `.dmg` carries the Riddle `.app` with the bundled Enigma material (user: "exactly what i want").** v1 and v2 kept. Since v2: the M-Audio material lives **inside the built `.app` only** — not in the public GitHub source (user, 2026-12-14, DEC-15 revised). Branch `ozonic` (phase 0 committed as `08eb05b`). Evidence: R146-R149; notes `docs/system-map/A1-ghidra/Q-OZ-0-reference-map.md` (kext), `A2-panel/PNOZ-control-key-map.md` (panel), `A7-enigma/` (Enigma), capture 109 (official panel against a simulated Ozonic), `docs/ozonic-manual-reference.md`. Tracker: `PROVENANCE-MATRIX-OZONIC.xlsx` (Itens = findings, Build = the tasks below, Flags = audit). **No product code is written before this plan is approved** (memory `audiophile-map-first-no-code`).

## 0. Decisions in force (user, 2026-12-14)
| | |
|---|---|
| Spec | The **latest official driver** (`_extracted/` v1.11.2 kext 1.11.3, panel 1.5.2) and, for the keyboard side, the latest official Enigma we have (1.2.2). FFADO / snd-bebob / Rust ctl-services only decode bytes and need not agree. |
| Shape | Driver + panel = an **expansion** of `openaudio-mafw-bebob` (model module, like the FW410). Keyboard editor = **OpenAudio Riddle**, a standalone app in `openaudio-riddle/` on branch `ozonic`. |
| Editions | **Classic** (10.13, build PC) and **Modern** (11-15 Intel, dev Mac) for every app, **built and checked together** (a task closes only when both pass). |
| Versions | package **0.7.0**, driver **0.5.0**, panel **2.3**, Riddle **0.1.0**. |
| Panel | Own Ozonic layout in the style of our panel; **standard view only** (no Advanced / Dual window); **every hidden setting exposed**, each explained against the unit's knobs/buttons through the manual (§6). |
| Riddle | Ozonic only in 0.1.0; OA MAFW panel look; parity with Enigma 1.2.2 for the Ozonic + **import Enigma 1.2.2 files** + **.syx import/export**; shipped as its own drag-and-drop `.dmg` (the `.app` + an Applications alias, no `.pkg`, no install). |
| Hardware | No Ozonic on any of our machines. First real run = **a volunteer on macOS 15** running a script that installs **only our Modern package + Riddle** (§9). |

## 1. What the Ozonic is (summary of the evidence)
37-key keyboard controller + BeBoB audio interface on one FireWire node. Model ID `0x0000000a`; product "Ozonic" / bootloader "Ozonic Bootloader". Class `com_m_audio_FWOzonicDevice : FWRev2AudioDevice` (24 methods, the smallest model). **Audio:** 4 in (mic, inst, line 3/4) / 4 out, one channel table for 44.1, 48, 88.2, 96 kHz, wire order 1, 3, 2, 4 both ways (`kInputChannelMap {0,2,1,3}`), internal clock only, no AC-3, no digital I/O. **Mixer** (AV/C function blocks, the Audiophile path): SW-return levels → feature FB 1/2, input level + pan → feature FB 3/4, routing → mixer FB 1 (out 1/2) / 2 (out 3/4) with plugs 0-3; settings = `FWSettingsLevels(swReturn 4, input 4)` only — **outputs, phones level and phones source are hardware** (sliders, knobs). **Factory reset** = the manual's defaults table. **MIDI:** 2 in / 2 out, "Keyboard" (data block 0) and "External" (DIN, data block 1). **Status packet** 48 bytes = 12 peaks (0-3 in, 4-7 SW returns as received, 8-11 out). **Panel:** type `FWOz`, tabs mixer / hardware / about; mixer panes 1/2 sw rtn, 3/4 sw rtn, 1/2 in, 3/4 in; hardware = rate + "show Ozonic's stereo pairs as devices" (capture 109). **Enigma:** identity `00 20 08`, VID 1891 / PID 278 / group 0x11, SysEx `F0 00 20 08 <group> <dev> <id> <preset> [<count> <data> <cs>] F7` with ACK/resend/abort, 20 presets × data IDs 2-19, definition plists (E1).

## 2. Reuse (no work) — already in the base
Nub + `kDeviceSpecs` row "Ozonic" (`FWMetaNub.cpp:50`); Rev2 device (stream format, control-packet poll, `UpdatePeakMeters`); AV/C feature / mixer-connect builders and `FWSettingsLevels` with its AV/C setters and generic reset (Audiophile); `MapRoutingParameters` / `FetchRoutingEntry`; mapped converters `ConvertSampleFramesFromInput` / `RemapSampleFramesForOutput` and the channel-map fields `[+0x320/+0x328/+0x330]` (FW410 192 kHz work); multi-port MIDI (ports by data block); stereo-pair engines; user client, meter page, CoreAudio 'pass' controls; helper persistence per GUID (generic, no model list); firmware check; the unmodified MIDI plug-in (already matches `com_m_audio_FWOzonicDevice`).

## 3. Kext — model module `models/Ozonic/` (driver 0.5.0)
| Task | Content | Acceptance (no hardware) |
|---|---|---|
| K-1 | `OzonicDevice.{h,cpp}`: class `com_openaudio_FWOzonicDevice : FWRev2AudioDevice` + alias class `com_m_audio_FWOzonicDevice` (MIDI plug-in / panel matching, as the other models); `GetDescriptionString` "Ozonic", icon name, control packet 0x30, first SW-return peak 4, `SetBlankSlateClockSource` 0, `SetHeadphoneSource` unsupported, `SupportsAC3` 0, latency by FDF (0xd0 / 0x156 / 0x172 / 0xc2) | builds Classic + Modern; conformance rows |
| K-2 | `OzonicTables.h`: `sDeviceChannels` (4/4/4/4/1, maps `{0,2,1,3}` at +0x18/+0x20, copy list 0, groups), rates 44.1-96 kHz, `kPortNames {"Keyboard","External"}`, route table (8 × {kind, pair, mixer, fb, plug}) — bytes from the slice, each with its address | host test: tables equal the slice bytes (`tests/`) |
| K-3 | `SetupAudioEngine`: 2 MIDI in / 2 out with names, in/out 4, MIDI 1, stream 4/4, maps; `InitializeUserSettableProperties`: base + `FWSettingsLevels::Init(swReturn, 0, input, 0, 0)`; `initHardware`: base + `SendLevelsToDevice(swReturn)` | conformance: key list = Q-OZ-0 §4 |
| K-4 | `MapChannelAndFunctionBlock` (kinds 3 and 6 only), `MapRoutingParameters` (route table, then pair/mixer = 1), `ReadHSCIData` (12 peaks), `ResendCurrentMixerSettings`, `ResetToFactorySettings` (generic + Ozonic override) | host test: reset state = manual p.14 table; AV/C frames for each key = Q-AP0 §1 format with the Ozonic FB/plug numbers |
| K-5 | `Info.plist`: personality `com_m_audio_FWOzonicDevice` (provider `com_m_audio_FWMetaNub`, `FireWire Product Name` "Ozonic", user client) | `kextutil -t -n` on the build PC (Classic) and `kextlibs`/load check on the dev Mac (Modern; not loaded) |
| K-6 | MIDI: confirm the "External" port's data block on output and input in the existing scheduler (no code expected) | desk + conformance note |
Deviations from the reference: none planned.

## 4. Panel 2.3 — `control-panel/Sources/Models/Ozonic/`
| Task | Content | Acceptance |
|---|---|---|
| P-1 | `OzonicProfile.swift`: model profile (class names, counts 4 out / 8 mixer / 4 in, rates, meter slots 0-11, no outputs page, no level controller, no phones source) | builds Classic + Modern |
| P-2 | Mixer layout: 1/2 sw rtn, 3/4 sw rtn (faders, link, solo, mute, out 1/2 · 3/4), 1/2 in, 3/4 in (same + pan L/R); output-bus meters 1/2, 3/4; keys exactly as capture 109 `decoded.txt` | `--demo --snapshot` PNGs reviewed; key/value table equals capture 109 |
| P-3 | Hardware card: sample rate (through CoreAudio, as every model, PN.8), "show Ozonic's stereo pairs as devices" | snapshot |
| P-4 | Hidden settings (§6) with their explanation in the UI | snapshot + text reviewed by you |
| P-5 | About: firmware info, unit picture (Ozonic icon from `_extracted/icons/Ozonic.tif` → our art), reset with confirmation (`MAMetaResetToFactorySettings`) | snapshot |
| P-6 | Status menu / device list entries for the Ozonic (generic code paths) | snapshot |

## 5. OpenAudio Riddle 0.1.0 — `openaudio-riddle/`
| Task | Content | Acceptance |
|---|---|---|
| R-1 | Project skeleton: own README, CHANGELOG, VERSION, `docs/RIDDLE_PLAN_v1.md` (detailed design), provenance numbering `RD1…` in `openaudio-riddle/docs/PROVENANCE_v1.md`; Swift/AppKit app, 64-bit, Classic (10.13 SDK, bundled Swift runtime) + Modern builds | both build; `check-self-contained.sh` passes |
| R-2 | Definition engine: reads M-Audio's `.eld` plists (definition / rom / midicc / graphics). **Bundled, not committed publicly:** Riddle's build script copies `Ozonic.eld` (+ `Globals.xml`, `Mac.xml` and the libraries it needs) unmodified from the private `_vendor/Enigma-1.2.2/` into `OpenAudio Riddle.app/Contents/Resources/Definitions/`; the app reads them read-only from the bundle (no first-run extraction). Built from the public tree alone (no `_vendor/`), the app starts and asks for an Enigma `Definitions` folder or an installed Enigma. User data (saved banks, imports, prefs) in `~/Library/Application Support/OpenAudio Riddle/` | unit tests: parse `Ozonic.eld`, 20 ROM presets, 50 controls, 3 zones, 8 variables; build from a tree without `_vendor/` succeeds and shows the folder prompt |
| R-3 | MIDI layer: CoreMIDI device scan (entity 0 / source 0 / destination 0, as Enigma), identity request/reply, group/device ID, SysEx builder and parser (envelope, checksum, nibble arrays, counts), ACK/NAK, retries and timeouts (1 s / 5 s / 5 s), download and upload state machines | unit tests against the byte formats of E1; a **built-in simulated keyboard** (virtual CoreMIDI device answering identity, sending/accepting packets from the ROM presets) for end-to-end tests without hardware |
| R-4 | Model: banks, presets, controls, zones, variables; edit operations (assign CC/channel/data per control, zone ranges/channels/octave/transpose, program/bank); undo | unit tests |
| R-5 | UI (OA MAFW panel style): device picture with clickable controls (definition coordinates), bank list, preset list, control editor, zone view, keyboard view; the Enigma 1.2.2 functions for the Ozonic | snapshots reviewed |
| R-6 | Import Enigma 1.2.2 files (`~/Library/Application Support/Enigma/Presets/*.xml`, plist `preset` structure; filename fields decoded first) | test: ROM file and a saved bank round-trip |
| R-7 | `.syx` import/export (the keyboard's own MEM DUMP and Riddle's upload frames) | round-trip test |
| R-8 | Distribution: `make-dmg.sh` per edition → `OpenAudio Riddle-0.1.0-<edition>.dmg` with the `.app` and an Applications alias (dmgbuild, as Glue's art), no `.pkg` | dmg opens, drag-install works on 10.13 and 14.8.9 |

## 6. Hidden settings (DEC-13) — what the panel adds beyond the official one
1. **`MADirectMonitoringActive`** — in the driver a write always sets it to 1, **unmutes every input** and resends their levels (the ASIO-Direct-Monitoring hook on Windows); it also backs the CoreAudio 'pass' (Thru) master mute. Hardware context (manual p.5, p.15-16): the input pairs in the mixer (faders, mute, routing) decide what goes to the outputs and the **analog Direct Monitor Level knob** sets how much of it you hear. Panel: a "Direct monitoring: unmute all inputs" action on the mixer, with that explanation (not an on/off switch — the driver has no "off").
2. **CoreAudio Thru controls** (per-input 'pass' volumes + master mute, generic): already published by the driver; the panel shows them in the hardware card's help text (where a DAW finds them). No new control.
3. Nothing else: output / phones levels and phones source are hardware-only (no keys); `MAEnableAggregateEngine` is unsupported in the reference.
The UI text for 1-2 is drafted in P-4 and approved by you.

## 7. Installer, docs, versions
| Task | Content |
|---|---|
| IN-1 | `VERSION` 0.7.0; driver 0.5.0, panel 2.3 in their own version files; CHANGELOG entries |
| IN-2 | Package (both editions): the kext with the Ozonic personality; uninstall script and conformance check extended to the Ozonic class; the Ozonic icon in `installer/assets/DeviceIcons` |
| IN-3 | README / NOTICE: Ozonic listed as **supported, not yet verified on hardware** until the volunteer run; Riddle section (link to its dmg); known issues |
| IN-4 | Public sync: `openaudio-riddle/` source only — no Enigma material (it stays in the private `_vendor/`, which the sync already removes); the sync audit gets a check that no `.eld`/Enigma file reaches the public tree. The release `.dmg` carries the `.app` with the bundled material (as it carries the MIDI plug-in); NOTICE.md credits M-Audio/Avid for it |
| IN-5 | Release notes 0.7.0 (+ Riddle 0.1.0); GitHub release with the main dmgs and the two Riddle dmgs — only when you ask |

## 8. Verification without hardware (what "done" means before the volunteer)
Static: every table and key checked against the slice and capture 109; `kextutil -t -n` (Classic); Modern kext link check; conformance script extended. Host tests: tables, reset state, AV/C frames, Riddle protocol. Panel and Riddle snapshots. Riddle end-to-end against its simulated keyboard. **Not provable without a unit:** attach / firmware state (flash or bootloader), audio on the wire, mixer effect by ear, MIDI from the keys, Riddle with the real keyboard.

## 9. Volunteer run (DEC-12) — macOS 15, Modern edition
| Task | Content |
|---|---|
| V-1 | `ozonic-volunteer.sh` (no Xcode needed): preflight (macOS 15 Intel, SIP state required by our package, FireWire present, the Ozonic on the bus via `system_profiler SPFireWireDataType`), install our Modern `.pkg` (asks for the password), reboot prompt; after reboot: registry dump of the Ozonic device, CoreAudio device/stream list at 44.1-96 kHz (`halinfo`), CoreMIDI endpoints (`midiprobe`), a short playback + loopback check if cables allow, the panel's snapshots, Riddle identity + download of the 20 presets (no upload unless the volunteer agrees), logs zipped for return; uninstall path back to a clean system |
| V-2 | Instructions (one page) + what to send back; nothing private collected (no user names, serials beyond the unit's GUID) |
| V-3 | Read the returned logs → corrections, R-entry, README status |

## 10. Risks and open items
1. **Flash vs bootloader** at power-on (hardware only): the nub/helper already handle both paths for the other models; the volunteer log shows which.
2. ~~M-Audio material in Riddle~~ **decided (user, 2026-12-14, DEC-15, revised): inside the built `.app` only, not in the public source.** Same logic as the rest of the project: hardware abandoned by its maker for more than a decade, software useless without the original unit; The `.app` carries the Ozonic definition plists, ROM presets, controller list and artwork unmodified in `Contents/Resources/Definitions/`, credited in NOTICE.md, as the main package carries the MIDI plug-in; the GitHub source does not contain them.
3. **Zone / variable byte layouts** inside the SysEx arrays ("as 4 bytes" / "as 8 nibbles") and request ID 1: finish from the Enigma binary during R-3 (desk).
4. **Preset filename fields** (`%03d-%04d-%08x-%08x.xml`) from Enigma's writer: during R-6 (desk).
5. **Meters under the simulator** stayed frozen (capture 109) — irrelevant to our panel (it reads the meter page we define), noted only.
6. Classic Riddle on 10.13 needs the bundled Swift runtime (as the panel); CoreMIDI APIs used must exist on 10.13.

## 11. Effort (estimate)
Kext K-1…K-6: 1 session. Panel P-1…P-6: 1-2 sessions. Riddle R-1…R-8: 4-6 sessions (the largest part: UI and protocol). Installer/docs: 0.5-1. Volunteer script: 0.5. Total ≈ 7-10 sessions, before the volunteer run.

## 12. Approval
Reply with: approve / changes.
