# Notice — M-Audio ownership, intended use, third-party material

## What this project is for
OpenAudio BeBoB MAFW (formerly OpenAudio FW1814) is an independent, non-commercial project. Its only purpose is to let **people who already own M-Audio FireWire hardware** keep using it on current macOS versions, after the manufacturer stopped supporting these interfaces more than a decade ago. The software does nothing without that hardware: it only drives an M-Audio FireWire 1814, FireWire Audiophile, FireWire 410 or Ozonic (the only interfaces it supports). It is not for sale, earns nothing for anyone, and is not meant for anyone who does not own the interface.

## M-Audio's ownership
The original M-Audio FireWire driver software for these interfaces — the kernel extension, control panel, preference pane, CoreMIDI plug-in, helper/firmware loader and the firmware itself (the interface firmware is by BridgeCo), the Enigma keyboard editor and its definitions and libraries, together with the device icons, product photographs and manuals — **is the property of M-Audio / inMusic Brands, Inc. and their licensors**. This project claims no rights in any of it and is grateful for the free software M-Audio published for these products.

Material of that kind that does appear in this project:
- the **device icons** (`openaudio-*/installer/assets/DeviceIcons/`) and **product photographs** of the FireWire 1814, FireWire Audiophile, FireWire 410 and Ozonic used in the panel's About page (cut-outs of the front panel);
- inside the **OpenAudio Riddle** app only (`Contents/Resources/Definitions` and `Library/Enigma`), **unmodified**: M-Audio's Ozonic definition from Enigma 1.2.2 (controls, SysEx layout, factory presets, controller names, the keyboard artwork) and Enigma's parameter libraries — so that Riddle can edit the keyboard as Enigma did. They are not in the source repository, except the keyboard drawing as it appears in the README's screenshots of Riddle (`docs/images/riddle-*.png`); screenshots and captures of Enigma itself are kept out of it;
- the **CoreMIDI plug-in** (`MAudioFireWireMIDI.plugin`, version 1.11.2), **unmodified**, inside the released installer package and disk image — it is not in the source repository;
- **disassembly, decompiled text and notes** about the original software under `docs/`, published to document how the hardware and the original driver work so that the interfaces stay usable. The original binaries, firmware images and installers themselves are not in the repository;
- the **build dates and SHA-256 hashes** of the official 1.11.2 firmware images, which the panel's firmware check compares against a unit (it contains no firmware and writes nothing).

These items stay under their owners' terms; the project license does **not** apply to them.

## What the project license covers
The **PolyForm Noncommercial License 1.0.0** (see [`LICENSE`](LICENSE)) covers the original work of this project — the new driver, helper, control panel, installer, tools and the author's own notes. It allows personal and non-profit use, changes and sharing, and does not allow commercial use. It does not cover M-Audio's material listed above, nor the third-party references below.

## Third-party references
The wire protocol and register meanings were cross-checked with [FFADO](https://github.com/ojsl1/libffado), the Linux [snd-bebob](https://github.com/torvalds/linux/tree/master/sound/firewire/bebob) driver, [snd-firewire-ctl-services](https://github.com/alsa-project/snd-firewire-ctl-services) and [macfw](https://github.com/mbprado/macfw), and the analysis used [Ghidra](https://ghidra-sre.org). Those projects have their own licenses; their sources are not included here.

## Airwindows (OpenAudio Glue)
The tube, desk-colour and tape stages of OpenAudio Glue (`openaudio-glue/dsp/`) are ports of the [Airwindows](https://github.com/airwindows/airwindows) plug-ins Tube2, Channel9 and ToTape9 by Chris Johnson; its Plate and Room buses use the networks of kPlate140 and kWoodRoom, and its Echo bus TapeHack's saturation curve; all under the MIT license. The notice and the license text are in [`openaudio-glue/NOTICE.md`](openaudio-glue/NOTICE.md) and ship inside the Glue app and plug-in.

## Not affiliated
Independent and unofficial: not made, endorsed or supported by M-Audio, inMusic, Avid, Apple or BridgeCo. *M-Audio*, *FireWire*, *macOS* and other names are trademarks of their owners.
