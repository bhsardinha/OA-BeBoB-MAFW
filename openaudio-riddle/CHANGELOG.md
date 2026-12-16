# Changelog — OpenAudio Riddle

## 0.1.0 (first release; with OpenAudio BeBoB MAFW 0.7.1)
The editor for the M-Audio Ozonic's keyboard, a modern replacement for M-Audio's Enigma 1.2.2 (Ozonic only).

* **Talks to the keyboard as Enigma does** (decoded from Enigma 1.2.2, A7 E1-E4): identity, Receive / Send / Send All of the 20 memories with ACK / resend / abort, Abort Current Transfer. The upload of the factory bank is byte-for-byte Enigma's (checked against Enigma's own upload to an emulated Ozonic on Mac OS X 10.6).
* **Two layouts:** Classic (Enigma's arrangement: bank list, numbered presets, picture or list, zone rows, library drawer, floating Editor) and Improved (default: bank menu, A1-B10, the setup's instruments, Picture / List, editor tabs, library panel with search and presets).
* **Info bar:** what is under the mouse, else the selection.
* **Banks:** Factory and Starter (read only), Keyboard (what Receive brought in), your own (new, duplicate, rename, delete, import / export Enigma XML and SysEx), saved as you edit; undo / redo.
* **Drag and drop as Enigma:** presets, banks and controls (plain = swap, Option = copy), library parameters onto controls, instruments onto rows, presets to and from the library.
* **Parameter library:** Enigma's 98 libraries (inside the app), Riddle's 25 and a researched catalog of modern instruments (vendor manuals and forums, each entry graded manual / community / learn, sources kept), all in Enigma's `.ell` layout. Learn instruments get free CCs for MIDI Learn.
* **Presets:** a Starter bank of 20 modern multi-instrument presets and one ready-made preset per instrument, placed by function on the Ozonic (faders = levels / envelopes / drawbars, C9 = master volume, knobs = tone, joystick = XY only, buttons = switches, wheels / strip / pedals = performance).
* **Catalog:** 100 modern products researched one by one (vendor manuals first, then forums; 572 values from manuals, 347 community, 103 unverified hints, 871 learn), plus Riddle's 25 libraries; 121 ready-made instrument presets. Organs keep all nine faders for drawbars (volume on the last knob).
* `--probe DIR`: read-only identity + Receive for the volunteer run (probe.txt, received.xml, received.syx).
* Two editions in one app (macOS 10.13 and later, Intel); drag-and-drop disk image.
