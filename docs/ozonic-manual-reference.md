# Ozonic — Manual Reference (developer-oriented, Mac only)

Companion to `docs/manual-reference.md` (FW1814), `docs/audiophile-manual-reference.md` and `docs/fw410-manual-reference.md`. **Scope (user, 2026-12-14):** the manual is read only as far as it explains the hardware behind the three things we build — the **driver**, the **control panel** and **Enigma** (the keyboard librarian/editor). MIDI tutorial chapters and the general-MIDI appendices are not summarised. Sources:

* **Manual**: `docs/ozonic_manual.pdf` (43 pp., a ManualsLib download; printed pages 3-31 = PDF pages 6-34; Windows XP / OS X 10.2.8-10.3.4 era). Transcribed in `docs/ozonic-manual.md` (private). Cited as `man p.N` (printed page number).
* **Driver**: v1.11.2 kext + panel 1.5.2 (`_extracted/`). Kext: `A1-ghidra/ghidra-exports/decomp/FWOzonicDevice__*.c` (24 functions, 2026-12-14) and the tables read from the x86_64 slice the same day (addresses below). Panel: `A2-panel/ghidra-exports/decomp/cfwoz-2026-12-14.txt` (88 functions of `CXOzonicDevice` / `CFWOz*`).
* **Enigma**: Enigma 1.2.2 (2006, `co.uk.evolution.enigma`, ppc + i386), copied byte-for-byte from the SL rig to `_vendor/Enigma-1.2.2/` (private). Device description `Contents/Resources/Definitions/Ozonic.eld/definition.xml` (+ `rom.xml`, `midicc.xml`, artwork).
* **Third-party (decode only)**: snd-bebob `bebob_maudio.c` (Ozonic spec, model `0x0000000a`), FFADO `maudio/normal_avdevice.cpp`, snd-firewire-ctl-services `protocols/bebob/src/maudio/normal.rs`.
* **Live**: none — no Ozonic on any rig. Everything here is desk work.

Rule (as for the other models): the manual describes what the user sees; the driver (`_extracted/`) is the spec; where they disagree the driver wins and the disagreement goes to §8. **Nothing here is verified on hardware.**

## 1. What the Ozonic is (for the driver)
* "37-key Audio/MIDI interface and controller": a BeBoB audio interface **and** a MIDI keyboard controller in one box, behind one FireWire node (man p.3-4).
* Identity: kext `kDeviceSpecs` row 5 = product `Ozonic` / bootloader `Ozonic Bootloader`, class `com_m_audio_FWOzonicDevice : FWRev2AudioDevice` (Q-AP0 §1, Q16). Model ID **`0x0000000a`** (snd-bebob `bebob.c:454`, FFADO, ctl-services; the bundled `Ozonic.bcd` header carries the same ID and the date 2005-09-05 that ctl-services' unit reported).
* Two-stage enumeration: on Windows "the New Hardware Wizard … will locate and install the **Ozonic Bootloader** files", then runs again for the driver (man p.8) — the same bootloader → runtime sequence as the 1814/410/Audiophile. *Hypothesis (to settle on hardware):* whether the unit boots from flash or waits for a firmware upload; snd-bebob's comment lists the 410/Audiophile/1814/ProjectMix as waiting for the blob and does not list the Ozonic.
* **Bus powered** from a 6-pin port; 12 V DC adapter otherwise (man p.3-4, p.6). One FireWire port only (no daisy chain through it, man p.6).
* Never hot-plug (man p.3, p.11) — the project rule already.
* Description strings in the kext: `GetDescriptionString` "Ozonic", icon `Ozonic-top-1t.tif`; CoreAudio input names in the manual "Ozonic Analog Input 1-4" (man p.16).

## 2. I/O inventory (man p.3-6)
| Port | Count | Software-visible | Hardware-only control |
|---|---|---|---|
| Mic in (XLR, phantom switch on the back) | 1 | analog in 1 | gain (inner concentric knob), signal/clip LEDs, phantom LED |
| Instrument in (1/4") | 1 | analog in 2 | gain (outer concentric knob) |
| Line in (TS) | 2 | analog in 3/4 | none (set the level at the source, man p.15) |
| Line out 1/2 (TRS balanced), 3/4 (TS) | 4 | outputs 1-4 | **two output-level sliders** (1/2 and 3/4) |
| Headphones | 1 | — (not a separate stream) | **level knob** + **"stream select/merge" knob** that picks the output pair it monitors |
| Direct-monitor level knob | 1 | — | analog amount of input sent to the outputs (man p.5, p.16) |
| MIDI in / out (DIN) | 1 / 1 | the "External" port (§5) | — |
| Keyboard controls (keys, 8 knobs, 9 faders, 14 buttons, wheels, joystick, aftertouch, 2 pedal inputs, LCD) | — | the "Keyboard" MIDI port (§5) | programmed on the unit or by Enigma (§6) |

Consequences for the driver and panel — all three agree with the reference driver:
* **No output levels in software.** The kext gives `FWSettingsLevels::Init` no output, headphone or aux group (`InitializeUserSettableProperties`, raw asm `0x16c36-0x16c5a`: swReturn `+0xdf8`, input `+0xd30`, output/headphone/auxOut = 0), so there are no `MAOutput*`, `MAGlobalMute`/`MAGlobalDim`. ctl-services: "outputs are not configurable, connected to hardware dial directly".
* **No phones source in software.** Kext `SetHeadphoneSource` returns `kIOReturnUnsupported` (`0xe00002bc`); panel `CXOzonicDevice::ReceiveHeadphoneSourceValueChange` is empty.
* **No clock choice.** No digital input, no word clock: kext `SetBlankSlateClockSource` = 0; the panel's sync-source button handlers are empty stubs (`CFWOzHardwareView::LoadSyncSourceBtns` etc., 5 bytes each); FFADO "internal only".

## 3. Streams and rates
* Manual: "24-bit/96 kHz", 4 inputs, 4 analog outputs (man p.3; "4 x 6 analog I/O" on p.4 counts the phones as outputs 5/6 — there is no 6-channel stream).
* Driver v1.11.2: `sDeviceChannels @0x4af00` = in 4 / inStream 4 / out 4 / outStream 4 / MIDI 1, **one table for every rate** (`GetDeviceChannelsForSampleRate` ignores the rate); groups `{1,1,2,0}` (input pairs 1-2 analog), `{0,1,2,0}` (output pairs 1-2 analog), `{0,0,0,3}` end. Rates `@0x2faa0`: **44.1, 48, 88.2, 96 kHz** (zero-terminated; no 176.4/192, no 32 kHz).
* Input channel map `kInputChannelMap @0x2fa90` = `{0, 2, 1, 3}` (installed at engine `+0x320` and `+0x328`, and as the `+0x18/+0x20` pointers of the channel table). **Hypothesis:** the wire order of the four inputs differs from the host order (e.g. mic/inst on wire slots 0/2); settle by decoding how `+0x320` is consumed (`FWBaseEngine` input conversion) before writing the model.
* Round-trip latency by FDF (`GetRoundTripLatencyForFDF`): FDF 2 → 0xd0, 3 → 0x156, 4 → 0x172, else 0xc2 frames.
* No AC-3 (`SupportsAC3` = 0). Status/control packet 0x30 = 48 bytes (`GetControlPacketSize`; snd-bebob `METER_SIZE_OZONIC 48`, "no clock info"); `ReadHSCIData` only feeds peak meters (no encoder or sync bits, unlike the 410). First SW-return peak index 4.
* snd-bebob: "For streaming, both of output and input streams are needed for Firewire 410 and Ozonic" — the base already runs duplex.

## 4. Control panel (man p.11-14 vs the 1.5.2 panel)
* **Where it lives:** in the 2004 manual, System Preferences > M-Audio FireWire (the prefpane, man p.11); in the 1.11.2 bundle it is the same `M-Audio FireWire.app` as every model. Panel device type **`'FWOz'`** (`CXOzonicDevice::GetDeviceType` = `0x46574f7a`) → `CFWOzDeviceSettings`.
* **Three tabs** (`GetTabInfo` = 3, base resource `0x7d2`): **mixer**, **hardware**, **about** (man p.12-14). There is no output page and no global level-controller section.
* **Mixer** (man p.12-13): 4 stereo pairs = 8 mixer channels (`GetNumberOfMixerChannels` 8; `MapMixerChannelPairToChannelIDs` pairs 1-4 → ids 1-8): software returns 1/2, 3/4 and hardware inputs "1/2 in", "3/4 in". Per pair: two faders, **link**, **mute**, **solo** (several solos allowed), output routing buttons **1/2** and **3/4** — any or both, summed at the output (clipping warning). Inputs also have **pan**. No aux sends (`HasChannelAuxControls` 0), no pair-assign control (`HasAssignPairControl` 0).
  * Panel cookies used (`CFWOzDeviceSettings::ReadSettingsFromHardware`), through the shared translator (P7-fup, P13): `0x5eb` input pans 1-4 → `MAInputPan2`; `0x5ec` levels 1-8 → `MAInputLevels` / `MASWReturnLevels`; `0x5ee` / `0x5ef` / `0x5f0` link / solo / mute per pair; `0x5f1` (2 bytes per pair) → `MAInputRoutingV2` / `MASWReturnRoutingV2` (bit 0 = out 1/2, bit 1 = out 3/4); `0x5e9` / `0x5f3` peak meters (mixer / outputs); `0x5fe` status flag; `0x601` rate; `0x602` (read, 2 bytes; meaning not decoded here); `0x613` / `0x614` (ASIO-DM, stereo-pair engines).
  * Kext keys behind them (from `FWSettingsLevels::Init` with groups swReturn + input): `MASWReturn{Levels,Mute,Solo,Link}`, `MASWReturnRoutingV2`, `MAInput{Levels,Mute,Solo,Link}`, `MAInputPan2`, `MAInputRoutingV2`, `MADirectMonitoringActive`. To be confirmed live by the simulator run (§9).
* **Hardware** (man p.13-14): "sample rate detected" (set by the host); the ASIO/WDM buffer field is Windows-only (out of scope, as for every model). The panel's buffer-size, bit-depth, ASIO-DM and sync-source loaders for the Ozonic are empty stubs.
* **About** (man p.14): firmware version (from `MAFirmwareInfo`, as for the other models).
* **Global** (man p.12): settings reset / load / save / delete — the common panel feature.

## 5. MIDI ports (man p.4, p.20) — driver and Enigma both depend on this
* The kext publishes **2 MIDI inputs and 2 MIDI outputs**, named **`Keyboard`** and **`External`** (`SetupAudioEngine` → `SetMIDIInputPorts` / `SetMIDIOutputPorts`, 2 ports each, `kPortNames @0x4afe0`), all on the single MIDI quadlet of the stream (`[+0x2e8]` = 1).
* Manual: "2 x FireWire MIDI Out (one to MIDI Out, one to keyboard), 2 x FireWire MIDI In" (p.4); "the first [input] is used to receive the Ozonic controller data, the second … data from the other device connected to the Ozonic's MIDI In" (p.20). So **Keyboard** = the controller surface (keys, knobs, SysEx to and from the keyboard), **External** = the DIN jacks.
* The unit is **not MIDI thru**: DIN in never reaches DIN out directly; **"MIDI Out from Host" mode** (EDIT + MIDI OUT, an LCD symbol) merges the host stream into the DIN out together with the controller data (p.20-21). Host-side nothing changes; it explains why the "External" output can carry keyboard data.
* The reference MIDI plug-in already matches `com_m_audio_FWOzonicDevice` (A3-M1) and names ports from `MAMIDIInputPorts` / `MAMIDIOutputPorts`.

## 6. The keyboard controller — what Enigma edits (man p.4, p.17-26)
* **Controls**: 40 assignable controllers — 8 knobs (group B), 9 faders + 9 buttons below them (group C), pitch-bend and mod wheels, aftertouch strip, joystick (4 directions, controllers B18-B21 per man p.20), 5 transport buttons, sustain and expression pedals (group A). Enigma's definition: `limits` = 50 controls, 8 variables, 3 zones.
* **Assignments** go beyond 7-bit CC: numbers **128-154** select RPN/NRPN, GM/GM2 SysEx, MMC, program/bank, note on/off, toggle, increment/decrement, **255 = off** (man p.22-25, Appendix B). Each control has a channel (0 = global, 1-16, **17-19 = zone 1-3 channel**), data 1/2/3 (min/max, LSB/MSB, toggle values) (p.23-25). Enigma: `supported cc` "0-127, 128-154, 255", default `MIDICC` 255 — and the CC field travels **nibble-encoded** in SysEx because it exceeds 7 bits (`sysex list` IDs 3 and 7).
* **Zones**: 3 zones with channel, low/high note, program, bank LSB/MSB, octave, transpose (p.21) = Enigma SysEx IDs 12-19.
* **Presets**: 20 memories in banks A/B, non-volatile; store/recall per **group A/B/C** (group A includes the zones) (p.18-19, p.24). Enigma: `preset count` 20, `groups` 3. Factory presets live in ROM and are restored by holding OCTAVE UP+DOWN at power-on (p.19, p.26) — Enigma's `rom.xml` (121 KB) is very likely that factory set (*to verify by parsing it*).
* **SysEx on the unit**: global **Device ID** 0-127, default 127 (= all) (p.26); **Memory Dump** (EDIT + MEM DUMP) sends the 20 memories as SysEx; replaying a dump into the "Keyboard" port reloads them, ignored if the Device ID differs (p.26). Snap Shot sends the current controller values (p.19). Enigma's per-device data: identity `VID` 1891 (0x763), `PID` 278, `Group ID` 17, software version 1 / revision 0, keyboard firmware min/current 100; SysEx IDs **0-1 requests, 2-19 data, 125-127 control**. The SysEx envelope is not in the XML; decoded from the binary (R147, `A7-enigma/E1-midi-protocol.md`): identity request `F0 7E 7F 06 01 F7`, reply manufacturer **`00 20 08`** + VID/PID (14-bit, LSB first) + 4 ASCII version digits; data/request/control `F0 00 20 08 <group 0x11> <dev> <id> <preset> [<count> <data> <checksum>] F7`, ACK `7F` / resend `7E` / abort `7D`.
* Enigma itself: "organize and store your presets and any programmed memories on your computer using the Enigma software … free download" (p.19); 2006 build has 17 device definitions (Axiom, Oxygen, Keystation Pro 88, MK-4xx, O2, Ozonic, Trigger Finger, UC-33, X-Session) — the same data-driven engine serves all of them.
* Keyboard-only settings Enigma does not need to model (edited on the unit): velocity curve (9 + 3 fixed), global channel, octave/transpose live, null mode, controller mute (p.17-19).

## 7. Factory defaults (man p.14) — to check against `ResetToFactorySettings`
| Item | sw rtn 1/2 | sw rtn 3/4 | in 1/2 | in 3/4 |
|---|---|---|---|---|
| faders | 0 dB | 0 dB | 0 dB | 0 dB |
| link | on | on | **off** | on |
| pan | — (returns: 1 L / 2 R, 3 L / 4 R) | — | **centre / centre** | L / R |
| solo, mute | off | off | off | off |
| routing | out 1/2 | out 3/4 | out 1/2 | **out 1/2** |
Driver side so far: kext `ResetToFactorySettings` sets two entries of the inputs group (`+0xd30`, field `+0x18`) to 0, two entries of the array at `+0x2e0` to 0 and two of `+0xc60` to 1 — not yet mapped to keys (needs `FWSettingsLevels` field offsets; §8 item 4). Panel fallbacks when a read fails (`ReadSettingsFromHardware`): pans in 1/2 centre, in 3 −64, in 4 +64 (= manual); link off for mixer pair 1 only (= manual if pair 1 is "in 1/2"); routing odd pairs → 1/2, even pairs → 3/4 (differs from the manual for "in 3/4").

## 8. Where the sources disagree or are open (driver wins)
1. **"4 x 6 analog I/O"** (man p.4) vs 4/4 streams: the extra two are the phones; no 6-channel stream exists. No action.
2. **Mixer pair order** — **settled (capture 109, R148):** 1/2 sw rtn, 3/4 sw rtn, 1/2 in, 3/4 in, as in the manual's screenshot order (p.12-13).
3. **Routing default of "in 3/4"**: manual out 1/2, panel read-failure fallback out 3/4. The kext factory value decides.
4. **Kext factory reset** not yet decoded into keys (§7).
5. **Input channel map** `{0,2,1,3}`: meaning open (§3).
6. **Flash vs bootloader** start (§1): only hardware settles it; the helper must handle both, as it does for the other models.
7. **Enigma's MIDI output count is 1** while the kext offers 2 outputs: Enigma talks only to the keyboard port. **Resolved (R147):** it uses entity 0 / source 0 / destination 0 of each CoreMIDI device, no name match — so "Keyboard" must stay port 0 (`kPortNames[0]`), which the reference kext and MIDI plug-in already do.

## 9. What the manual cannot tell (desk work → simulator)
* The exact panel screens for the Ozonic and the key/value each control sends: **done** with the official panel 1.4 driven against a simulated Ozonic on the SL rig (`tools/ozsim`, capture 109, R148).
* Enigma's exchange with a keyboard: the protocol is decoded statically (R147); a simulated keyboard (CoreMIDI device) on the SL rig confirms it and records the upload frames.
* Anything electrical (levels, latency on the wire, MIDI timing): only with a unit.
