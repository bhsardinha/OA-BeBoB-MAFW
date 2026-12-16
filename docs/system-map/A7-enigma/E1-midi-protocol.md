# E1 — Enigma's MIDI protocol (device discovery, identity, SysEx envelope) — 2026-12-14

Bundle: Enigma 1.2.2 i386 slice (`_vendor/Enigma-1.2.2`, A7 README). Evidence: `ghidra-exports/enigma-midi-2026-12-14.txt` (function names below are Ghidra's `FUN_<addr>`), `ghidra-exports/enigma-sysex-builder-2026-12-14.txt`, `otool -Iv` of the slice, `Definitions/Ozonic.eld/definition.xml`. Everything here is static; **no exchange with a keyboard has been observed** (the simulated keyboard on the SL rig is the next check, §7).

## 1. CoreMIDI setup — `FUN_00009130` (`-[MIDIDeviceList init]`)
`MIDIClientCreate(bundleIdentifier, notifyProc FUN_000092ba)`; `MIDIOutputPortCreate(client, "output")`; `MIDIInputPortCreate(client, "input", readProc = FUN_00009ac8, refCon = self)`; then `reloadMIDI`. Up to 32 device slots (`MIDIDevice` ivar array `[32]`, ObjC ivars).

## 2. Device discovery — `FUN_00009352` (`setDeviceStatus:opperation:`)
* Iterates **`MIDIGetNumberOfDevices` / `MIDIGetDevice(i)`** — devices, not endpoints. Per device: `kMIDIPropertyOffline` (int) and `kMIDIPropertyName` (string) on the device (import pointers `0x6c1ef`, `0x6c1df`, `otool -Iv`).
* Uses **entity 0 only** (`MIDIDeviceGetEntity(dev, 0)`), and only if it has ≥1 source and ≥1 destination; takes **source 0** and **destination 0**; reads `kMIDIPropertyUniqueID` (`0x6c1db`) of destination 0 and matches it against the `prefs.known devices` list (`ID`, `pid`, `vid`, `revision`) to remember devices between runs.
* Online devices: `MIDIPortConnectSource(inputPort, source0, device)` (refCon = the device, used by the read proc to find its slot). At most 15 new devices per scan (`< 0xf`).
* **No name matching.** Consequence for the Ozonic: with the M-Audio MIDI plug-in (one entity per device, endpoints in the kext's port order, A3-M7 §1-3) and the kext's `kPortNames = {"Keyboard", "External"}` (Q-OZ-0 §2), Enigma talks to **"Keyboard"** — the port the manual says carries the controller (man p.20). Our kext must keep "Keyboard" as port 0.

## 3. Identity handshake
* **Request** (`FUN_0000a782` `reloadMIDI`, state 0 → 2): builder args `0xf07e7f, 0x601f7` → **`F0 7E 7F 06 01 F7`** (universal non-real-time identity request, device ID 7F = all), sent with `MIDISend(outputPort, destination0, …)` to every online device.
* **Reply** accepted by the read proc `FUN_00009ac8` in state 2 (buffer at device `+0x50`):

| Offset | Byte(s) | Check / use |
|---|---|---|
| 0 | `F0` | required; last byte `F7`; length ≥ 6 |
| 1 | `7E` | (universal non-real-time) |
| 2 | device ID | stored `+0x1b` (the "sysex %02x" of the log line) — used as `<dev>` in every later message |
| 3-4 | `06 02` | required (identity reply) |
| 5-7 | **`00 20 08`** | manufacturer, compared as `0x002008`; anything else → state 4 + log "manufacturer %08x is unknown" |
| 8-9 | family LSB, MSB (7-bit each) | → `VID` (`+0x24`) = b9<<7 \| b8 |
| 10-11 | member LSB, MSB | → `PID` (`+0x20`) = b11<<7 \| b10 |
| 12-15 | 4 ASCII digits | `atoi` → software revision (`+0x28`, "version %03d") |
| last | `F7` | |

* The pair (PID, VID) selects `definition.xml` (`loadDefinition`; "There is no definition.xml file matching device PID: %d VID:%d"); `device.group id` from the definition → `+0x1d` (default **0x10** when absent). Then state 5, log "%@ version %03d is an Evolution device (pid %d vid %d) sysex %02x id %02x".
* **Expected Ozonic reply** (from `definition.xml`, not observed): `F0 7E <dev> 06 02 00 20 08 63 0E 16 02 <'0' '1' '0' '0'?> F7` — VID 1891 = `0x0E`·128 + `0x63`, PID 278 = `0x02`·128 + `0x16`; version digits **unknown** (definition says firmware min/current 100 → "0100" is a guess).
* `00 20 08` is the manufacturer ID Enigma accepts for every Evolution/M-Audio keyboard it supports (the check is global, not per definition).

## 4. SysEx envelope (data, request, control)
```
F0 00 20 08 <group> <dev> <id> <arg> [<count> <data…> <checksum>] F7
```
* `<group>` = definition `Group ID` (Ozonic 17 = `0x11`); `<dev>` = the device ID from the identity reply; `<id>` = SysEx ID (definition: request 0-1, data 2-19, control 125-127); `<arg>` = preset number, 1-based, for data; 1 for the request/abort seen.
* **Checksum** (builder flag `0x10000000`; verified again on receive in `FUN_00009ac8`): `(-(sum of bytes from <id> through the last data byte)) & 0x7F`, i.e. the 7-bit two's complement of the sum starting at the 7th byte of the message.
* **Data block** (builder): `0x20000000|n` + pointer = n source bytes sent as **2n nibbles, high nibble first**; `0x40000000|n` = n raw bytes. Nibble use per ID comes from the definition's `sysex list` (`nibble = true` for IDs 3, 7, 11, 15, 18, 19). `<count>` = number of **transmitted** bytes (2n for nibbles), emitted as a plain number (one byte when < 256 — values ≥ 128 would break MIDI; none expected with ≤ 50 controls ×2 = 100).
* Messages built by Enigma (all through `FUN_0003bb9a`):

| When | Bytes | Source |
|---|---|---|
| identity request | `F0 7E 7F 06 01 F7` | `FUN_0000a782` (two sites) |
| start download (device → host) | `F0 00 20 08 <group> <dev> 00 01 F7` (no checksum) | `FUN_0000a782`, state → 8, `deviceDownloadStart:` |
| ACK / NAK of a received data packet | `F0 00 20 08 <group> <dev> 7F\|7E\|7D <arg> F7` | `FUN_00009ac8`: `7F` checksum OK, `7E` resend (up to 4 times), `7D` abort ("Transfer aborted … repeated problems communicating with …") |
| abort | `F0 00 20 08 <group> <+0x1c> 7D 01 F7` | `FUN_0000a782` case `0x11`; note: uses field `+0x1c` (set from identity-reply byte 4 = `02`), not `+0x1b` — **observed, possibly an Enigma bug**; to see on the simulated keyboard |
| upload one array of one preset (host → device) | `F0 00 20 08 <group> <dev> <id 2-19> <preset 1-20> <count> <data> <checksum> F7` | `FUN_0000a782` (two sites), state → `0xd` (waits for the ACK) |

* Receive side: a data packet from the device (`F0 00 20 08 …`, `<id>` < 0x14) is checksum-verified, ACKed, and stored into `preset.presets[<arg>−1]` under the array/field of `sysex list[<id>]`. In upload state `0xd` the device's reply byte at offset 6 is read as `7E` → resend (state `0xf`), `7F` → next (state `0xe`), `7D` → aborted (state `0x12`).

## 5. Builder encoding — `FUN_0003b906` (varargs of 32-bit words, `0xFFFFFFFF` ends)
* plain word → its non-zero big-endian bytes of bits 23-0 (at least one byte; `0` → `00`);
* bit 31 set → a 7-bit variable-length number (continuation bit 0x80) of bits 27-0 (not used by the calls above);
* `0x10000000` → first the checksum of the bytes since `F0`+6, then the word's own bytes (`0x100000f7` → `<cs> F7`);
* `0x20000000` / `0x40000000` → data block, next word = pointer (§4).
`FUN_0003bbc0` = length of one MIDI message (status-byte table `0x5bac0` / `0x5ba80`; SysEx up to `F7`).

## 5b. Sequence and timing (`FUN_0000a782` state machine; decoded 2026-12-14, R149)
* States: 0/1 send identity → 2 wait (identity **re-sent once after 1 s**, "not Evolution" after **5 s**) → 5 identified (definition loaded) → 3 ready; 4 = not Evolution / no definition.
* **Download** (keyboard → host): 6 builds the wanted set (presets 1..`device.preset.count` × the definition's data IDs), sends `F0 00 20 08 <group> <dev> 00 01 F7`, state 8; each received data packet is checksum-checked, ACKed (§4) and stored; done (9 → `deviceDownloadDone:`) when the last ID of the last preset has arrived.
* **Upload** (host → keyboard): 10/11 build the set; for each selected preset (ascending), for each data ID in the set (ascending): one frame (§4), state `0xd` waits for the ACK; `7F` → next, `7E` → resend, `7D` → aborted; no ACK within **5 s** → abort frame + `deviceTimeout:`; end → `deviceUploadDone:`.
* Clock = `Microseconds()/100` (`FUN_0004120c`): constants `@0x5b860` = 10000 (1 s), `@0x5b868` = 50000 (5 s).

## 5c. Files Enigma writes
* `~/Library/Application Support/Enigma/` with `Definitions/`, `Library/`, `Presets/`, `prefs.xml` (known devices: `ID`, `pid`, `vid`, `revision`; seen on the SL rig, empty folders). Preset files `Presets/%03d-%04d-%08x-%08x.xml` and `%@.xml` (format strings in the binary) — XML plists with the same `preset` structure as `rom.xml` (`VID`, `PID`, `Group ID`, `presets[]` of `zones`/`variables`/`controls`). **To confirm** the four filename fields from the writer before the importer is written (no saved bank exists on the rig).


> **Correction (2026-12-15, E4, emulated keyboard on the SL rig):** Enigma 1.2.2 uploads with **split 33** (IDs 2-5: 33 elements,
> 6-10: 17) and sends **33 elements in the variables and zone frames** too; the "split = 0" reading below is refuted. Nibble IDs are 3, 7,
> 11, 18, 19 (ID 15 is bytes, unlike the definition). On receive Enigma crashes on a zone frame longer than the preset's 3 zones.

## 5d. Frame layout per SysEx ID (decoded 2026-12-14, R152)
* Hard-coded table `@0x67020` (16 bytes per ID 0-19): byte 0 = **offset** flag, byte 1 = **nibble** flag, `+4` array name, `+8` field name — identical to the definition's `sysex list` (IDs 2-5 controls channel / MIDICC (nibble) / msb / lsb; 6-10 controls with offset channel / MIDICC (nibble) / program / msb / lsb; 11 variables value (nibble); 12-17 zones channel / note low / note high / program / msb / lsb; 18-19 zones octave / transpose (nibble)).
* **Range per ID** (raw asm `0xaa71-0xab33`, `0xb623`, `0xbc0e`): non-offset IDs send elements `[0, split)`, offset IDs `[split, count)`; one byte per element (field value, or the definition's `MIDI.default values` entry, else 0); nibble IDs send each byte as two nibbles, high first. Receive (`FUN_00009ac8`): element `start + i` for `i < packet count`, start = split for offset IDs; a value equal to the default removes the field; nibble IDs 11 and 19 are read as signed bytes.
* `split` = `device.MIDI.sysex button index` (`loadDefinition` `FUN_00015ca8`); **no definition in Enigma 1.2.2 has that key → split = 0**. Taken literally, Enigma 1.2.2 on the Mac would upload **empty** frames for IDs 2-5, 11 and 12-19 and all 50 controls in IDs 6-10, and on receive would overwrite the knob values with the key-ID data. **Hypothesis:** a latent bug of the Mac build (the definition itself says the array "is not used" yet); not verifiable without a keyboard.
* Control order in `Ozonic.eld` (50): indices 0-20 continuous (9 sliders, 8 knobs, 4 joystick), 21-35 the per-zone group A (pitch bend, modulation, aftertouch, expression, sustain x3), 36-49 the 14 buttons.
* **Split from the manual (user's pointer, 2026-12-14):** Appendix B1 "The Fader and rotary Controllers" (data LSB / MSB) vs B2 "The Buttons and Pedal" (Program, data LSB / MSB) (printed p.31-32), and p.18: the **sustain** pedal is programmed like the 14 buttons, the **expression** pedal like the faders / rotaries. The "knob" IDs 2-5 (channel, CC, msb, lsb) = B1; the "key" IDs 6-10 (+ program) = B2. In the definition order the sustain pedals are 33-35 and the buttons 36-49 → **split = 33** (33 knob elements, 17 key elements). Zone frames: the definition says "as 4 bytes" / "as 8 nibbles" → 4 elements (3 zones + 1); variables: `limits.variables` = 8.
* **Riddle rule:** send with this layout; on receive, place by the keyboard's own element counts (they win if they differ, and the difference is logged). Confirm with the volunteer's first download.

## 6. What this means for the modern Enigma
* Discovery, identity, envelope, checksum, ACK/NAK and the data model (definition plists) are now known; the modern app can read M-Audio's own `.eld` / `.ell` files (all plists) and drive the same SysEx — for the Ozonic and, with no extra protocol work, the other 16 keyboards.
* Still open: the byte layout inside the zone and variable arrays ("as 4 bytes" / "as 8 nibbles", from the definition), request ID 1 (not seen in the decoded paths), the preset filename fields.

## 7. Verification plan (no keyboard needed for the host side)
A simulated "Ozonic" CoreMIDI **device** (entity 0 with one source and one destination) on the SL rig that answers the identity request with the §3 reply and ACKs data, while logging everything Enigma sends: confirms §2-§4 and records the upload frames for all 20 presets. The keyboard's own dump frames (device → host) can only be predicted from the definition, not observed, until a unit is available.
