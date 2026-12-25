**One download for macOS 10.13 to 15 on Intel Macs**, for the M-Audio FireWire 1814, FireWire Audiophile, FireWire 410 and Ozonic.

| File | What |
|---|---|
| `OA-BeBoB-MAFW-0.8.0.dmg` | the driver (0.5.1), the control panel (2.4) and the uninstaller |
| `OpenAudio-Glue-2.0.0.dmg` | optional, FireWire 1814 only: the analog-style input device |
| `OpenAudio-Riddle-0.3.1.dmg` | optional, Ozonic: the keyboard editor |

**New**
- **The installer removes M-Audio's official FireWire drivers**, which crash on these systems. OpenAudio's ProFire (DICE) driver stays, and both run together.
- **Fixed:** the panel's sample-rate arrows did nothing when Glue was installed.
- **Glue 2.0, for one FireWire 1814:** vari-mu, tape at 15 or 30 ips, oversampling, and a stereo mix (Mix L/R) with SUMMING and MASTER screens. The installer makes the "FireWire 1814 + Glue" aggregate device. Dual Glue is not in this version, and the update removes its aggregate; the panel's Dual window stays.

**Install:** disable System Integrity Protection, run the installer, on macOS 11 and later press **Allow** in System Settings › Privacy & Security, and restart. An earlier version is replaced and your settings are kept.

**Tested:** the driver on macOS 10.13.6 and 14.8.9. This exact package has not been installed on either yet. **Glue 2.0.0 passes its tests on a simulated interface and has not been run on a real one yet**; its 1.2 test versions were. The Ozonic was tried on 15.8.2 with an earlier build of the driver. No reports yet from 10.14, 10.15, 11, 12 or 13. Known issues are in the [README](https://github.com/bhsardinha/OA-BeBoB-MAFW#known-issues).

Unsigned homebrew, for owners of M-Audio FireWire hardware. The package contains M-Audio's CoreMIDI plug-in unmodified.

Executed by Claude, Imagined and Supervised by Bernardo Sardinha.
