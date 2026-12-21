# Drum phase align for Glue (part of 1.1.0) — plan v1

> Written and approved 2026-12-17; built the same day (G17). Changed 2026-12-18 by the user: aligned in groups (snare with hi-hat and overheads;
> Kick In with Kick Out from kick hits; rooms with each other; toms not touched), see DSP_v1.md "Phase align". Open: a real kit, and Dual.

**What you do**
1. Click **ALIGN** in the top row, beside BYPASS. The first time, it opens the tool.
2. It asks for single snare hits with a short pause between them, and counts 8 good ones.
3. It shows each channel's delay (ms and samples), polarity and match, then you click Apply.
4. After that, ALIGN switches the alignment on and off. "Measure again" stays in its panel.

**How it aligns**
- Snare Top is the reference. Channels 1–10 take part by default; you can take any channel out.
- The sound can't be moved earlier, so every mic waits for the farthest one.
- Delays are whole samples, within about 0.01 ms at 48 kHz.
- Polarity is corrected per channel. A channel that barely hears the snare is left alone and marked.
- **Snare Bottom is inverted by default, always**, even with ALIGN off. Each channel gets a Ø button to change it.
- Delay and polarity stay per channel, also inside linked pairs.

**How it's built**
- The plug-in measures the raw inputs straight from the driver, before any processing.
- Alignment comes first in the chain, so compressors, colour and FX sends hear aligned drums.
- Results are saved per unit. Tests use simulated mics with known distances and flipped polarity.

**Decided by the user (2026-12-17)**
- **Rooms:** "only polarity and alignment between themselves for fuller sound". They are not moved to the kit, so they add no latency.
- **Dual setup:** "for later". One unit, channels 1-10.

**To know**
- Every channel of the unit gets the same added wait, so nothing drifts apart. ALIGN off keeps that wait, so comparing is instant and fair.
- Glue reports the new latency to the DAW. Applying a measurement restarts the audio for a moment.
- This makes the **snare** line up in every mic. Kick and toms sit elsewhere, so their own hits get closer but can't be perfect too.

**Order of work**
1. The eight compressor presets are finished and pass their tests on this Mac; this comes next.
2. Measuring and delay code with tests, then the plug-in, then the screen.
3. Show you the screen on the iMac before any package is built.
