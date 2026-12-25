# Capture 107 — stereo-pair devices without channels: pair streams have no current format (dev Mac,  0.4.0, FW1814, 2026-10-27)


| File | Content |
|---|---|
| `ioreg-pair-engines.txt` | the 8 `com_openaudio_FWPairEngine` (Analog 1/2, 3/4, 5/6 In, 7/8 In, ADAT 1/2 … 7/8) and their 14 `com_openaudio_FWPairStream` |
| `ioreg-main-streams.txt` | the two `com_openaudio_FWStream` of the multichannel engine (available-format arrays dropped) |
| `hal-system-profiler.txt` | `system_profiler SPAudioDataType` |

## Observations
* Every pair engine has `IOAudioSampleRate` = 48000 and every pair stream lists one available format with minimum = maximum = 48000. So `ResetIOFormat(48000)` ran: it is the only code that clears and re-adds those formats.
* **None of the 14 pair streams has `IOAudioStreamFormat`** (`grep -c '"IOAudioStreamFormat"' ioreg-pair-engines.txt` = 0). Both main streams have it (12 out, 16 in).
* CoreAudio lists the eight pair devices with **no input or output channels and "Current SampleRate: 0"**. The multichannel device shows 16 / 12 at 48000 (`hal-system-profiler.txt`).

## Cause (source reading, Apple IOAudioFamily 540.3 = the loaded version; `_refs/IOAudioFamily-src/`)
* `IOAudioStream::setFormat(fmt, callDriver)` → `setFormat(fmt, NULL, callDriver)` → `validateFormat(fmt, NULL, &desc)` = `validateFormat(…, audioEngine->getSampleRate())` (IOAudioStream.cpp:624-627). Then the 4-argument `setFormat` validates again against `audioEngine->getSampleRate()` when the format dictionary has no rate (:362-368). `validateFormat` refuses a format whose min/max rate range does not contain that rate (:262-268). On refusal it logs "IOAudioStream::setFormat - invalid format." and returns `kIOReturnBadArgument` (:526-530), and `IOAudioStreamFormat` is never set.
* The clone's `ResetIOFormat` mirrored the reference order (ref @0x1ab42: vt[0xa68]/[0xa58]/[0xa38] = clear/add/setFormat on each stream, **then** vt[0xb58] `setSampleRate`). The pair engine is still at the 44.1 kHz that `initHardware` set (ref @0x1aff8: `0xac44` → vt[0xb58]). So `setFormat` is refused whenever the master rate is not 44.1 kHz, and at every later rate change.
* The same rate check is in IOAudioFamily 206.5 (10.13, IOAudioStream.cpp:261), 183.4.11 (:149) and 170.4.16 (1.7.0, :149). The reference had the same refusal. On the SL rig the 10.6 HAL still gave the pair devices 2 in / 2 out at 96 kHz (capture 103). The macOS 14 HAL gives 0 channels.

