# MOTU 828 driver: latency study, v1 (idea, not started)

2026-12-17. User: "is possible to read the MOTU 828 official mac driver to understand how it achieve such low numbers in latency, using
firewire protocol?", then "leave the MOTU study for later. it really belongs to the BeBoB firewire project."

## Goal
Find what MOTU does that our BeBoB driver could do too, and decide item by item. Study only: no MOTU code is copied, nothing is installed.

## Starting points
* Driver: MOTU's own download page for the original 828 (`motu.com/en-us/download/product/27/?details=true`; a 2017 installer was listed on
  2026-12-17). Record size and SHA-256. Later FireWire models (828mk3) share the product line; check which installer carries the kext.
* One figure to compare with: 4.4 ms round trip for an 828mk3 on FireWire 400 at 48 kHz / 64 samples, from one forum user
  (`forum.rme-audio.de/viewtopic.php?id=37104`). Not a measurement of ours.
* Protocol: the Linux driver (`sound/firewire/motu`, GPL: evidence only) says each data block carries a source packet header with its own
  presentation time, where most FireWire audio units get one time stamp per packet.

## Questions
1. Safety offset and reported latencies per rate (the constants given to `IOAudioEngine`).
2. Isochronous programs: cycles per interrupt, how far ahead of the bus output is written, how late input is read.
3. Is the per-block presentation time used to lower the margin, and how is it computed?
4. What runs in the kernel's real-time path, and does it touch samples at erase/clip time or copy through a ring?
5. Which of these does the BeBoB protocol allow? (Per-packet time stamps only: question 3 may not carry over.)

## First step in our own driver
Write down the same numbers for OA BeBoB MAFW (safety offset, latencies, cycles per interrupt) so the two can be compared side by side.

The unit has delays of its own: the Audiophile firmware lists `Recorder PacketDelay 1000, SytOffset 375` and `Playback PacketDelay 825` (units not
stated), see `docs/audiophile-manual-reference.md`, `AppSettings`.

## Method
The `re-project` skill (facts with evidence, notes), as in `~/Documents/FastTrackSeries`.
