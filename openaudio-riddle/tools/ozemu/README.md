# OzonicEmu — an emulated Ozonic on the MIDI level

A CoreMIDI driver plug-in that makes MIDIServer show an **"Ozonic"** (M-Audio) with the ports "Keyboard" and "External", as M-Audio's
FireWire MIDI plug-in does for a real unit. On "Keyboard" it answers Enigma's protocol (identity, download with ACK / resend / abort,
upload with ACK); its 20 memories are `~/Library/Application Support/OzonicEmu/memory.syx`; every byte is logged to
`~/Library/Logs/OzonicEmu.log`. Lets Enigma 1.2.2 (SL rig) and OpenAudio Riddle run with "a keyboard present". Findings: A7 `E4`.

* `make` (build PC): `build/OzonicEmu.plugin`, universal i386 + x86_64, 10.6+.
* `install-sl.sh [memory.syx]`: build, install in `fw1814-sl:~/Library/Audio/MIDI Drivers`, restart MIDIServer, reopen Enigma.
  The first install puts the Factory bank (`openaudio-riddle/app/build/ozonic-factory.syx`, written by `make test`) in memory; later
  installs keep the memory. `install-sl.sh --remove` takes the driver away.
* Assumptions (not known from a real unit): identity version digits "0100", immediate replies, dump of zones as 3 and variables as
  8 elements (Enigma crashes on more, E4).
