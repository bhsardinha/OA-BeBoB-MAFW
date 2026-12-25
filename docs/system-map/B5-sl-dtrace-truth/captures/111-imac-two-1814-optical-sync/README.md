# Two FW1814s on the iMac, B on "external - digital" by optical ADAT: the lock bit says 1, the clocks are apart (2026-12-22)

Read-only, driver 0.5.1 (package 0.7.1, kext UUID 94EE5C1E-…), 10.13.6. Chain (from the self-IDs `807fc894 817f88b0 827f88d2` and the ports each unit
used alone): iMac -> 12337F -> 74B9FB. Saved clock words: 12337F `0x4000001B` (internal, digital inputs muted, optical in and out ADAT), 74B9FB
`0x40000019` (external digital, optical in and out ADAT). User: optical cable into 74B9FB's input.

* **Bus:** generation 8 from the boot on, no reset in the 7 minutes watched; both units streaming at once for 40 s, no break in the sample time.
* **Lock:** 74B9FB hunted after the clock changes (LOCK-DIAG `00ff0000`, `01ff0000`, mode 0x40000019), then `01020000`: `MARateLocked` 1,
  `MAExternalSyncRate` 48000, steady from 19:09:18 to 19:12:45.
* **Clocks (`openaudio-mafw-bebob/tools/clockcmp.c`, 40 s, 19:12:05):** 12337F 48000.8903 Hz, 74B9FB 47767.6602 Hz: 4859 ppm apart, 233 frames a second,
  constant. **So with optical ADAT, lock 1 + rate 48000 in status word 20 does not prove that the unit follows the source.**
* **Not known yet:** whether light reaches 74B9FB's input, and what the lock does with the optical cable out.
* Panel: the Dual window accepts only word clock for B (`AdvancedDual.swift` check, `AdvancedDualWindow.swift` bOK / header).

## The other way round works (19:15-19:16, same evening)
The user turned the cable round and swapped the roles: 74B9FB `0x40000018` (internal, digital inputs unmuted) is the master, its optical out feeds
12337F `0x40000019` (external digital). Before that, 74B9FB had been unlocked without a break from 19:13:10 (first reading of the watch) to 19:15:20.
* **Light and data** (`openaudio-mafw-bebob/tools/adatpath.c`, 19:15:38, a -60 dBFS tone per unit on its own ADAT outs): 74B9FB's 19 kHz arrives on all
  8 ADAT inputs of 12337F at -60.0 dBFS; nothing (all zeros) at 74B9FB's own ADAT inputs, where no cable was reported.
* **Clocks** (`clockcmp`, 36 s, 19:16:08): 48000.8807 and 48000.8747 Hz; the distance stays between -0.49 and 0.00 frames over 24 s, no trend. **In sync.**
  No break in either stream, FireWire generation still 8.
* **Good:** 74B9FB's optical out, 12337F's optical in, the cable. **Not known:** which part failed the first way: 74B9FB's optical in, 12337F's
  optical out, or how the cable was plugged. Check: the cable from 74B9FB's out to its own in, then `adatpath`.

**Correction (same evening):** LOCK-DIAG lines that alternate between two units' modes are not a unit losing its lock: `sLastW20` / `sLastPub` in
`FW1814Device::ReadHSCIData` are function statics shared by all units, so while the two units' words differ every status read logs a line. Only
the words of one mode, compared with each other, say something about that unit.

## Which part failed the first way (19:18-19:19)
* **74B9FB's optical in is good:** cable from its own out to its own in, `adatpath` 19:18:50: its 19 kHz arrives on all 8 ADAT inputs at -60.0 dBFS.
* **An FW1814 on "external - digital" with nothing at its input runs at about 47767.6 Hz:** 12337F, no cable in, `clockcmp` 19:19:14: 47767.5945 Hz
  (74B9FB, internal: 48000.9179). That is the number 74B9FB had at 19:12 (47767.6602), so **74B9FB was getting no usable signal then**, although its lock
  bit was 1. (Seen on one unit each; the lock bit was 0 on 12337F this time.)
* **Left:** 12337F's optical out, or how the cable was plugged. Check: the cable from 12337F's out to 74B9FB's in, then `adatpath`.
* When 12337F lost the signal the panel's "Follow external clock rate" (on) took it to 96 kHz (19:18:19) and back to 48 (19:18:29): its one try of the
  other speed range, as designed (`RateFollower.swift`).

## Both directions work; what stopped the first one is open (19:21-19:24)
* **12337F on external digital, nothing at its input:** its optical out gives nothing (`adatpath` 19:21:18: zeros at 74B9FB's input, cable 12337F out ->
  74B9FB in). User: no light at that port in this mode.
* **12337F on internal, inputs unmuted (`0x40000018`), 74B9FB on external digital (`0x40000019`), same cable:** 17 kHz of 12337F on the ADAT inputs of
  74B9FB at -60.0 dBFS (19:24:09); `clockcmp` 24 s (19:23:19): 48000.8205 and 48000.8066 Hz, between -0.63 and 0.00 frames, no trend. **In sync.** So all four
  optical ports are good.
* 74B9FB went to external at about 19:22:38 and locked 3 s later (watch every 0.5 s), with no rate change: the panel's follow did not act there.
* **Difference from the failing state (19:08-19:12):** 12337F was on internal, inputs *muted* (`0x4000001B`), as replayed from its saved settings. Two
  explanations, **both unverified:** (a) the muted mode also silences the optical out; (b) the mode had not reached the unit and the later changes
  sent it again (the driver ignores the result of the clock command, as the reference does: `FW1814Device.cpp` SetClockSourceInternal).
  Check: 12337F to muted now, then `adatpath`. The user tried both modes by hand; what the muted one did is not recorded here.
