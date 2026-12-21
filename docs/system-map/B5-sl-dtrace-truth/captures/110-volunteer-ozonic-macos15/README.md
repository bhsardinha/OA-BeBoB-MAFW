# Capture 110 — first run with a real Ozonic (volunteer, macOS 15.8.2, Modern 0.7.1) — 2026-12-18

Source: the report zip `ozonic-report-20261218-1603.zip` and a screen video `loopback.mov`, posted by the volunteer (GitHub `doczelig`) on issue #1 of
`bhsardinha/OA-BeBoB-MAFW` on 2026-12-18 with: "It seems all right, even if loopback.txt doesn't measure any latencies nor loopbacks. Anyway in my DAW it's ok."
Made by `volunteer/ozonic/ozonic-volunteer.sh collect --loopback` (kit of release v0.7.1). Kept here: the kit's files, trimmed to the Ozonic (the
volunteer's other devices and the full system log left out; `log-extract.txt` = the driver's, the helper's errors and the permission lines). The
video is not kept (it shows the volunteer's user and computer name); `video-sound-per-channel.txt` is its sound measured per channel. Riddle's
part (identity, the 20 presets received) is in `docs/system-map/A7-enigma/captures/volunteer-2026-12-18/` (preset data: private, not synced).

| What | Result | File |
|---|---|---|
| Machine | Intel "iMac11,1" (OpenCore), macOS 15.8.2 (24H232), kext signing off; PCI FireWire 400 | `system.txt`, `firewire.txt` |
| Driver | 0.5.1 loaded (`com.openaudio.OpenAudioBeBoBMAFW`, UUID 49438061-…), helper running | `system.txt` |
| Start | from flash: `metanub … bootloader:0`, "M-FW: Firmware active: registering metanub." (no firmware start needed) | `log-extract.txt` |
| Attach | `com_openaudio_FWOzonicDevice initHardware: up`; Rev2 `0x2F` stream format in/out answered `0c` (accepted); CMP plug 0 | `log-extract.txt`, `ioreg-ozonic.txt` |
| CoreAudio | "Ozonic Multichannel", 4 in / 4 out, rates 44.1 / 48 / 88.2 / 96 kHz all set (status 0, 4/4 each), latency 104 + safety 48 frames each way | `coreaudio-tests.txt`, `coreaudio-ozonic.txt` |
| Streaming | `aduplex` 10 s: 93-95 I/O calls per second at 512 frames (48000 / 512 = 93.75) | `coreaudio-tests.txt` |
| Loopback | OUT 3/4 → LINE IN 3/4: `looplat` and `aduplex` read **exact zeros** on every input; **the video's sound has the clicks** (below) | `loopback.txt`, `video-sound-per-channel.txt` |
| MIDI | device "Ozonic" (the original M-Audio plug-in), ports Keyboard and External both ways | `coremidi-ozonic.txt` |
| Panel 2.3 | every page drawn against the real unit; 48 kHz locked, Internal sync | `panel/*.png`, `panel/panel.log` |
| Riddle 0.1.0 | identity `F0 7E 7F 06 02 00 20 08 63 0E 16 02 20 31 30 30 F7` (VID 1891, PID 278, version "100"); 20 presets received, 360 messages | `A7-enigma/captures/volunteer-2026-12-18/probe.txt` |
| Panics | none in the report; sleep/wake transitions logged (`performPowerStateChange`) without errors | `log-extract.txt` |

## The loopback: inputs work; the kit's tools were refused the microphone
- **The video's sound** (4 channels, 48 kHz: the recorder took the Ozonic's inputs) has a click at **−10 dBFS on channels 3 and 4 only**, at 10.737,
  11.737 and 12.737 s: once per second, `looplat`'s rate; channels 1/2 carry only the analog noise floor (−88 / −81 dBFS). So the clicks went out on
  OUT 3/4, came back on LINE IN 3/4 and reached an application through the driver, in the right channel order.
- **The kit's tools got zeros:** `aduplex` prints `peak 0.00000` (a −81 dBFS floor would print 0.00009) and `looplat` 0.0000 on every input. On
  macOS 10.14 and later, a process without **Microphone** permission is given zero-filled input buffers. The tools are unsigned command-line
  programs run from Terminal; the log shows TCC attributing their requests to Terminal (`AUTHREQ_ATTRIBUTION … responsible … Terminal …
  accessing … ozonic-volunteer-kit/bin/halinfo|ratecycle|looplat`); it does not show the answer. **Conclusion (user, 2026-12-18): the
  microphone permission was the issue; the Ozonic works.** Not re-run with Terminal allowed, so no latency figure.
- The panel and Riddle make no permission request for audio: neither has audio stream code (no IOProc, AudioUnit, AVFoundation capture;
  Riddle imports Foundation, AppKit, CoreMIDI); the panel's links to the driver and helper are unchanged from 0.6.0. Riddle's one `TCCAccessRequest`
  came during the kit's `--probe`, which writes into a folder on the Desktop (most likely the Desktop-folder permission; the log does not name it).
- The panel's meters are not the audio path: the driver reads them from the unit (`FWHsci`, `0xFFC7:0x00600000`, every 50 ms), so the Line 3/4
  meters in the video show the click reaching the Ozonic, not the Mac.

## Second run, Terminal allowed the microphone (report `ozonic-report-20261218-2311.zip`, issue #1, 2026-12-18 22:23 UTC)
Volunteer: "I gave microphone access to the Terminal and now we can read sth more in loopback.txt. Is 17 ms any good?"
- `second-run-loopback.txt`: **831 frames = 17.3 ms** round trip at 48 kHz / 256 frames, OUT 3/4 → LINE IN 3/4, on all 16 readings
  (8 clicks × 2 channels); the clicks return at 0.90 (−0.9 dBFS). `second-run-coreaudio-tests.txt`: `aduplex` now shows the noise floor
  (peak 0.00007-0.00009) instead of zeros. **This confirms the microphone permission as the cause of the first run's zeros.**
- Fixed part = 831 − 2 × 256 = **319 frames (6.6 ms)**; CoreAudio's own figures give (104 + 48 + 256) × 2 = 816, so a DAW compensates all but
  15 frames (0.3 ms). Other buffers, computed as 2 × buffer + 319 (README "Latency and buffer size"): 32 → 8.0 ms, 64 → 9.3 ms, 128 → 12.0 ms.
- The closing "no click came back" in the same file is a bug of `looplat` (`openaudio-fw1814/tools/looplat.c`): its end check read `gSeen`,
  which is cleared each time a click is sent, and the click sent just before the stop never returns in time. Fixed 2026-12-18 (counts every
  returned click); the kit's binary still has the old check until the kit is rebuilt.
- Rest of the report as in the first run (rates, MIDI, panel, Riddle 20 presets); no panic.

## Not covered by this run
MIDI from the keys (ports listed, no events captured), the mixer by ear, Riddle sending presets (read only), 88.2 / 96 kHz streaming (rates set,
not streamed). The latency figure came with the second run (above).
