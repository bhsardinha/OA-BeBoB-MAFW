# OpenAudio BeBoB MAFW

**Your M-Audio FireWire interface, back on your Mac. One download, macOS 10.13 to 15.**

<p align="center"><a href="https://www.youtube.com/watch?v=4kA1oz5M6MU"><img src="docs/images/video-thumbnail.png" width="720" alt="Watch the video: M-Audio FireWire on modern macOS"></a><br><sub><a href="https://www.youtube.com/watch?v=4kA1oz5M6MU">▶ Watch the 95-second overview on YouTube</a></sub></p>

M-Audio left these interfaces behind in 2014. The converters, the preamps and the I/O are as good as ever, so we gave them a new driver, a new control panel and features the original never had.

<p align="center"><img src="docs/images/panel-mixer.png" width="820" alt="The control panel with a FireWire 1814"></p>

<p align="center"><a href="https://github.com/bhsardinha/OA-BeBoB-MAFW/releases/latest"><b>⬇ Download the latest version</b></a> · free, for Intel Macs</p>

## Why you will like it

- **Everything your interface can do.** Every sample rate, every channel mode, ADAT, S/PDIF and MIDI.
- **Fast.** About 9 ms round trip at 48 kHz with a 64-frame buffer.
- **A control panel made for today.** Mixer, outputs, phones, presets, meters, a menu bar status and a big meter for your screen.
- **Four interfaces, alone or together,** on one FireWire bus.
- **Simple to install.** One package. It clears out the old M-Audio drivers, and updates keep your settings.

## Interfaces

| | **FireWire 1814** | **FireWire Audiophile** | **FireWire 410** | **Ozonic** |
|---|---|---|---|---|
| Channels | 18 in / 14 out | 4 in / 6 out | 4 in / 10 out | 4 in / 4 out |
| Sample rates | up to 192 kHz | up to 96 kHz | up to 192 kHz | up to 96 kHz |
| Digital | ADAT, S/PDIF, word clock | S/PDIF | S/PDIF | — |
| MIDI | ✓ | ✓ | ✓ | ✓, plus the keyboard |

## Beyond the original

### Advanced window · FireWire 1814

A panel built around how you work: in the DAW, with monitor mixes, with an analog console, or with outboard gear. Each mode remembers its own mixer. Got two 1814s? The **Dual window** runs them as one 32-in / 24-out device.

<p align="center"><img src="docs/images/advanced-monitor.png" width="820" alt="Advanced window, monitor mixes"></p>

### OpenAudio Glue 2.0 · FireWire 1814

Analog colour, printed while you record. Transformer, tube, vari-mu, EQ, compressor, desk and tape on every input, up to 16 channels. Plus plate, echo and room, drum phase align, and a complete stereo mix and master.

<p align="center"><img src="openaudio-glue/docs/images/glue-app-2.0-channels.png" width="820" alt="OpenAudio Glue 2.0"></p>

### OpenAudio Riddle · Ozonic

A new editor for the keyboard: every knob, fader, button and zone, with ready-made presets and libraries for the instruments you play today. It opens your old Enigma files too.

<p align="center"><img src="docs/images/riddle-improved.png" width="820" alt="OpenAudio Riddle"></p>

## Install

1. **Download** the disk image from the [latest release](https://github.com/bhsardinha/OA-BeBoB-MAFW/releases/latest).
2. **Disable System Integrity Protection:** start in Recovery mode and run `csrutil disable` in Terminal. The driver is an unsigned kernel extension, and macOS loads it only this way.
3. **Run the installer:** Control-click it and choose Open; on macOS 15, double-click it, then System Settings › Privacy & Security › Open Anyway. On macOS 11 and later, press **Allow** in System Settings › Privacy & Security.
4. **Restart**, and play.

Glue and Riddle are separate, optional downloads on the same page. To remove everything, run the Uninstall app from the disk image.

> **Connect the FireWire cable only with the Mac and the interface switched off.** Plugging it live can damage the ports, as M-Audio's manuals warn.

**You need** an Intel Mac with macOS 10.13 to 15, and FireWire or Apple's Thunderbolt-to-FireWire adapter.

## Screenshots

<table>
<tr>
<td align="center"><img src="docs/images/panel-output.png" width="400" alt="FW1814 output page"><br><sub>FireWire 1814: outputs</sub></td>
<td align="center"><img src="docs/images/panel-hardware-0.3.1.png" width="400" alt="FW1814 hardware page"><br><sub>FireWire 1814: hardware page</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/images/panel-fw410-mixer.png" width="400" alt="FW410 mixer page"><br><sub>FireWire 410: mixer</sub></td>
<td align="center"><img src="docs/images/panel-fw410-output.png" width="400" alt="FW410 output page"><br><sub>FireWire 410: outputs and phones</sub></td>
</tr>
<tr>
<td align="center" colspan="2"><img src="docs/images/panel-fw410-hardware.png" width="400" alt="FW410 hardware page"><br><sub>FireWire 410: hardware page (S/PDIF input, CoreAudio devices)</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/images/panel-audiophile-mixer.png" width="400" alt="Audiophile mixer page"><br><sub>FireWire Audiophile: mixer</sub></td>
<td align="center"><img src="docs/images/panel-audiophile-output.png" width="400" alt="Audiophile output page"><br><sub>FireWire Audiophile: outputs</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/images/panel-ozonic-mixer.png" width="400" alt="Ozonic mixer page"><br><sub>Ozonic: mixer (software returns and inputs, each to outputs 1/2 or 3/4)</sub></td>
<td align="center"><img src="docs/images/panel-ozonic-hardware.png" width="400" alt="Ozonic hardware page"><br><sub>Ozonic: hardware page</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/images/riddle-improved.png" width="400" alt="OpenAudio Riddle, Improved layout"><br><sub>OpenAudio Riddle: Improved layout (preset, instruments, keyboard, editor, library)</sub></td>
<td align="center"><img src="docs/images/riddle-classic.png" width="400" alt="OpenAudio Riddle, Classic layout"><br><sub>OpenAudio Riddle: Classic layout (Enigma's arrangement, zone rows)</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/images/riddle-list.png" width="400" alt="OpenAudio Riddle, list view"><br><sub>OpenAudio Riddle: list view of every control</sub></td>
<td></td>
</tr>
<tr>
<td align="center"><img src="docs/images/status-menu-0.3.1.png" width="220" alt="Status menu of OA BeBoB MAFW"><br><sub>Status menu</sub></td>
<td align="center"><img src="docs/images/big-meter.png" width="400" alt="Big meter"><br><sub>Big meter</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/images/advanced-monitor.png" width="400" alt="Advanced window, Monitor mode"><br><sub>FireWire 1814, Advanced: Monitor (direct monitoring, mono lines)</sub></td>
<td align="center"><img src="docs/images/advanced-monitor-aux.png" width="400" alt="Advanced window, Monitor mode, the Aux"><br><sub>FireWire 1814, Advanced: Monitor, the Aux (stereo pair; M on In 3 cuts its Aux send only)</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/images/advanced-daw.png" width="400" alt="Advanced window, DAW mode"><br><sub>FireWire 1814, Advanced: DAW</sub></td>
<td align="center"><img src="docs/images/advanced-console.png" width="400" alt="Advanced window, Console mode"><br><sub>FireWire 1814, Advanced: Console (with CUE)</sub></td>
</tr>
<tr>
<td align="center"><img src="docs/images/advanced-hybrid.png" width="400" alt="Advanced window, Hybrid mode"><br><sub>FireWire 1814, Advanced: Hybrid (outboard loops)</sub></td>
<td align="center"><img src="docs/images/dual-daw.png" width="400" alt="Dual window, DAW view"><br><sub>Two FireWire 1814s, Dual window: DAW (32 in / 24 out)</sub></td>
</tr>
</table>

## More

- **[Technical guide](docs/TECHNICAL.md):** every feature in detail, latency table, usage notes, building from source
- **[Changelog](openaudio-mafw-bebob/CHANGELOG.md)** · **[Glue](openaudio-glue/README.md)** · **[Riddle](openaudio-riddle/README.md)** · **[Reverse-engineering notes](docs/system-map/README.md)**
- **Questions or a problem?** [Open an issue](https://github.com/bhsardinha/OA-BeBoB-MAFW/issues).

**Executed by Claude, Imagined and Supervised by Bernardo Sardinha.**

## License and ownership

Free for personal and non-profit use, under [PolyForm Noncommercial 1.0.0](LICENSE), without warranty. An independent project for owners of M-Audio FireWire hardware, not affiliated with or endorsed by M-Audio, inMusic, Avid, Apple or BridgeCo. The original M-Audio software, firmware, icons and product images belong to M-Audio / inMusic Brands and their licensors; see [`NOTICE.md`](NOTICE.md).
