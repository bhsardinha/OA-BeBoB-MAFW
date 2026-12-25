# Glue 1.2, the mix: sources

> 2026-12-22. The figures asked for in `GLUE_QUALITY_PLAN_v1.md` section 1d, "To source before code". Manufacturers' own documents unless
> marked otherwise. Nothing here is implemented yet.

## Sources
| Tag | Document |
|---|---|
| A800 | Studer A800 service documentation, technical data page (archive.org `Studer_A800_service_notes`; the same page in `studer_A800_Serv`) |
| A80 | Studer A80 RC service manual, 1981, capstan servo adjustment (archive.org `Studer_A80_RC_Service_Manual_1981`) |
| SM468 | EMTEC/BASF Studio Master 468 data sheet, 05/99 (`sepeaaudio.com/content/EMTEC_BASF_Studio_Master_468.pdf`), recommended bias, levels re 320 nWb/m |
| AW | `github.com/airwindows/airwindows`, MIT (Copyright 2018 Chris Johnson), Console6 last changed in `ca7a8d2` |

The Studer texts were read from archive.org's scanned text (OCR). The A800 crosstalk figures agree in two scans; the A820 table is garbled in places.

## Figures
| What | 30 ips | 15 ips | Source |
|---|---|---|---|
| Wow and flutter, peak, weighted DIN 45507 | 0.04 % max. | 0.04 % max. | A800 (7.5 ips: 0.06 %) |
| Crosstalk, adjacent tracks, 24-track, reproduce | – | at least 40 dB down, 100 Hz–12 kHz | A800, A820 |
| Crosstalk, adjacent tracks, 24-track, sync | – | at least 18 dB (A800) / 20 dB (A820) down at 1 kHz | A800, A820 |
| Signal to noise, 24-track, 6 dB over 510 nWb/m, unweighted (NAB) | 70 dB | 66 dB | A800 |
| Same, A-weighted | 67 dB | 65 dB | A820 |
| MOL 1 kHz, 3 % THD | +12.0 dB | +12.0 dB | SM468 |
| SOL 10 kHz | +12.5 dB | +12.0 dB | SM468 |
| SOL 16 kHz | +10.5 dB | +8.5 dB | SM468 |
| Twin-tone limit 10 / 16 kHz | +7.0 / +5.5 dB | +7.5 / +4.0 dB | SM468 |
| DC noise, weighted, re 320 nWb/m | −60 dB | −57 dB | SM468 |

- **HF self-erasure is small at studio speeds.** Against 1 kHz MOL, 16 kHz saturates 1.5 dB earlier at 30 ips and 3.5 dB earlier at 15 ips; 10 kHz
  is level with it. At 15 ips and 16 kHz more input gives *less* output beyond about +14 dB in (SM468 page 4, read off the graph).
- **1 kHz saturation is the same at both speeds,** so 15/30 ips must change the top and the bump, not the amount of saturation.

## Not found
- **Crosstalk against frequency below 100 Hz.** The makers specify a floor from 100 Hz up, not a curve. The rise towards the lows (fringing) is
  known in kind (McKnight, "The Fringing Response of Magnetic Reproducers at Long Wavelengths"; only the abstract was seen). Any
  curve we choose is a *design value*, to be labelled so.
- **The spectrum of the flutter.** Only the weighted total is specified. A80 names capstan components at 6 2/3 and 13 1/3 Hz. The mix of slow wow,
  capstan and scrape flutter is a *design value*, scaled to 0.04 % weighted.

## Console summing: what it does to the level (computed 2026-12-22)
Console6 encodes each track with `x(2 − |x|)` and decodes the sum with the exact inverse. One track alone comes out unchanged (error < 1e-13).
With more than one it **expands**: while one track is loud, the others come up.

| Peak of a loud 60 Hz sine on one track | Gain of a quiet 1 kHz tone on another |
|---|---|
| −18 dBFS | +0.7 dB |
| −12 dBFS | +1.6 dB |
| −6 dBFS | +3.8 dB |
| −3 dBFS | +6.5 dB |

- PurestConsole3 is the same idea with sine / arcsine approximations.
- The bus clips when the encoded sum passes 1.0: two in-phase tracks at −6 dBFS already do. It needs headroom gain around it.
- **So the summing opens the mix up; it does not glue it.** The glue (loud parts pushing the rest down) has to come from the bus: Desk, the bus
  compressor, Vari-mu and the mixdown tape. This corrects the reasoning given for the summing when section 1d was proposed.
