# E4 — Enigma 1.2.2 against an emulated Ozonic (SL rig, 2026-12-15)

Tool: `openaudio-riddle/tools/ozemu/` (OzonicEmu, a CoreMIDI driver plug-in: device "Ozonic" / M-Audio, one entity, "Keyboard" +
"External" as M-Audio's FireWire MIDI plug-in creates them, A3-M2; answers the protocol of E1; memory in a file; logs every byte).
Installed in `fw1814-sl:~/Library/Audio/MIDI Drivers` (`install-sl.sh`). Captures in `captures/`, screens `screens/k*.png`.

## 1. Discovery and the device bank (k01, k02)
* MIDIServer loads the driver from the user's folder; Enigma sends the identity request within ~0.9 s of start and accepts the reply
  `F0 7E 7F 06 02 00 20 08 63 0E 16 02 30 31 30 30 F7` (E1 §3 confirmed; version digits are still the emulator's guess).
* A new bank **"Ozonic Memory"** appears first in the bank list with the device icon (`Bank_Device_Active`); its 20 presets are
  "untitled" on pink-striped rows until a transfer. The toolbar's third arrow (**Update**) becomes enabled.
* Toolbar, left to right: **Download** (keyboard → Enigma) · **Upload** (Enigma → keyboard) · **Update**.

## 2. Update (clicked by the user; captures/ozemu-update-upload.log, enigma-upload-factory.syx)
* Enigma sent the factory bank to the keyboard: 360 frames (20 presets × IDs 2-19, preset-major, ID-minor), each ACKed, in 3.6 s;
  the Ozonic Memory bank then shows the factory names.
* **Frame sizes (Correction to E1 §5d):** IDs 2-5 carry **33** elements, IDs 6-10 **17**, and the variables (ID 11) and every zone
  ID (12-19) **33** elements too, padded with the defaults (note low 48, note high 84). So Enigma's split is 33 (the hypothesis
  "split = 0" is refuted) and non-key frames are all 33 long, not the "4 bytes" / "8 nibbles" of the definition's comments.
* **Nibble IDs** are exactly 3, 7, 11, 18, 19 (Enigma's table @0x67020): ID 15 (zone program) is sent as bytes although the
  definition's `sysex list` marks it nibble.
* Riddle now builds the same frames: the Factory bank's 360 frames equal Enigma's upload byte for byte (17,220 bytes; host test).

## 3. Download (captures/ozemu-download-crash.log, enigma-crash-2026-12-15.txt, ozemu-download-ok.log)
* Request `F0 00 20 08 11 7F 00 01 F7`; Enigma ACKs each frame (`… 7F <preset> F7`).
* **Enigma crashes** when a zone frame carries more elements than a preset has zones: the emulator first sent back Enigma's own
  33-element zone frame; Enigma ACKed IDs 2-11 and died on ID 12 (EXC_BAD_ACCESS at 0xc, MIDI-in thread, `0x3cd3d` in the key lookup
  `FUN_0003cbd4` ← path resolver `FUN_0003e08a` ← receive handler `FUN_00009ac8 @0xa08b`). The receive loop takes `array[i]` (NULL past
  the end) and removes / sets the field without a NULL check. Variables (ID 11) with 33 elements did not crash.
* Consequence: a real Ozonic must send at most 3 zone elements (else every Enigma download would crash). The emulator now serves zones
  as 3 and variables as 8 (assumption, logged as "trimmed"); with that the download completes (360 frames in 18 ms, no crash) and
  Enigma shows the content (CC badges = the factory GM preset). Preset names are not transmitted: the bank stays "untitled".
* Riddle: sends as Enigma (33), receives any count and stores only the elements a preset has; its built-in simulator answers as the
  emulator (3 / 8).

## 4. Not verified
The real keyboard's element counts in its dump, its identity digits and timing; what "Activate device" does.
