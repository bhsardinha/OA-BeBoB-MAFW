# PRESETS_RESEARCH v1 — modern MIDI maps for Ozonic presets (2026-12-14)

Request (user, 2026-12-14): research widely used modern virtual instruments and their controller mappings, to give Riddle useful modern
presets beyond Enigma 1.2.2's 2004-2006 set (GM, Reason, NI B4 / Pro-53, PPG Wave, Halion, Oddity, Lounge Lizard, ReBirth).
Status: **implemented and superseded (2026-12-15).** The user chose the parameter-library approach (`RIDDLE_LIBRARY_PLAN_v1/v2.md`); this
research became Riddle's 25 libraries and the Starter bank (R155), then a 100-product catalog researched product by product
(`tools/libraries/research/batch*.json`, R156). Kept as written; the values below are superseded where the catalog has a better source.

## 1. What the research found
* **Most modern synths have no fixed CC map; they use MIDI Learn.** Serum: no default assignments other than CC1 (Xfer staff), user maps saved
  as MIDI maps (Serum 2: optionally loaded with presets). Vital: learn per control (forum). u-he Diva: CC1 is the mod wheel; other assignments
  through MIDI Learn / the MIDI table; u-he synths ignore CC7 (the host handles volume). → For these, the useful preset is a **clean bank on
  unused CCs** that MIDI Learn picks up without colliding with anything.
* **General MIDI 2 sound controllers** are the one cross-vendor standard: CC70 sound variation, CC71 timbre / resonance, CC72 release,
  CC73 attack, CC74 brightness / cutoff (CC75-79 have no fixed default in the sources found; CC91 reverb, CC93 chorus, CC7 volume, CC10 pan,
  CC11 expression, CC64 sustain). Many hardware-style plug-ins follow CC74 = cutoff.
* **Orchestral libraries share a convention:**
  * Spitfire (BBC Symphony Orchestra and the other Spitfire libraries): **CC1 dynamics, CC11 expression, CC21 vibrato** (Spitfire support).
  * Cinematic Studio (Strings / Solo Strings): **CC1 dynamics**, **CC2 vibrato** (to 0 = non-vibrato), **legato on/off via CC5** (manuals,
    Sound On Sound). CC11 / CC64 not confirmed for CSS.
* **Arturia:** Analog Lab macros **CC74 brightness, CC71 timbre, CC76 time, CC77 movement** (forum, "most likely default"); generic
  9 knobs + 9 faders layout fader CCs **73, 75, 79, 72, …, 85** (AstroLab forum post); **CC28 / CC29 = previous / next preset** for generic
  controllers (forum). Pigments: **CC1 mod wheel, CC11 expression, macros CC16-19** (forum). Frans Absil publishes a full V Collection
  default table (PDF, not read).
* **Transport:** the Ozonic's transport buttons send MMC. Modern DAWs mostly use their own integrations (Mackie / HUI, NI's Komplete Kontrol);
  Logic's transport is reachable through control-surface / MMC settings; no current source confirmed MMC receive in Ableton Live. → A CC
  transport preset (buttons as CC on/off, learned in the DAW) is the portable option.

## 2. Ozonic controls a preset can use (definition / manual)
9 faders (C1-C9) and 9 buttons under them (C32-C40), 8 knobs (B10-B17), joystick 4 directions (B18-B21), 5 transport buttons (A27-A31),
pitch bend / modulation / aftertouch / expression / sustain per zone, 3 zones, 20 memories (A1-A10, B1-B10). Assignments 0-127 = CC,
128-154 = RPN/NRPN, GM / GM2 SysEx, MMC, program/bank, notes, toggles, increment/decrement, 255 = off (manual Appendix B).

## 3. Proposed modern bank (one Riddle bank file, sent to the keyboard's memories; Enigma's factory ROM stays untouched)
| Slot | Preset | Mapping (sources §1) |
|---|---|---|
| A1 | GM2 Synth | knobs 74 cutoff, 71 resonance, 73 attack, 72 release, 70 variation, 75, 91 reverb, 93 chorus; faders CC7 on channels 1-9 (multitimbral mix); mod CC1, expression CC11, sustain CC64 |
| A2 | Orchestral · Spitfire | C1 CC1 dynamics, C2 CC11 expression, C3 CC21 vibrato, C4 CC7; mod wheel CC1; expression pedal CC11; sustain CC64 |
| A3 | Orchestral · Cinematic Studio | C1 CC1 dynamics, C2 CC2 vibrato, C3 CC11; button C32 = CC5 toggle (legato on / off); mod wheel CC1; sustain CC64 |
| A4 | Arturia Analog Lab / V Collection | knobs 74, 71, 76, 77 (+ 4 free); faders the generic set (73, 75, 79, 72 … 85, to confirm from the Absil table); buttons C39 / C40 = CC28 / CC29 preset down / up |
| A5 | Arturia Pigments | knobs CC16-19 macros (+ 4 free), mod CC1, expression CC11 |
| A6 | MIDI Learn · Synth (Serum, Vital, Diva, Omnisphere …) | every knob, fader, joystick direction and button on its own undefined CC (102-119 and 20-31), so Learn never collides; mod CC1 |
| A7 | DAW mixer (MIDI Learn) | faders and buttons on undefined CCs for track volumes / mutes; transport A27-A31 as CC on/off (portable transport) |
| A8 | Drums / pads | buttons C32-C40 as notes on / off (GM drum notes 36, 38, 42, 46, 49, 51, 45, 48, 50); knobs on undefined CCs |
| A9 | Split · bass + keys | zone 1 48-59 channel 2 octave −1, zone 2 60-84 channel 1 |
| A10 | Layer · pad + piano | zones 1 and 2 over the whole keyboard on channels 1 and 2 |
| B1-B10 | free (user) | — |

## 4. Gaps before building (to check, then build)
1. Arturia generic default table (Absil PDF / Analog Lab `controllers-common.prefmidi`) — confirms A4's knob and fader CCs.
2. GM2 specification (midi.org) for CC75-79 defaults — A1 uses CC75 only as a free sound controller.
3. Cinematic Studio CC11 / CC64 defaults (CSS manual Config section) — A3.
4. Ableton Live MMC support — A7 uses CC transport either way.

## Sources
* Spitfire Audio — [What is the difference between Dynamics, Vibrato and Expression](https://support.spitfireaudio.com/en/articles/11816091-what-is-the-difference-between-dynamics-vibrato-and-expression); [MIDI CC chart for Spitfire Audio libraries](https://support.spitfireaudio.com/en/articles/11816113-midi-cc-chart-for-spitfire-audio-libraries); [Sound On Sound: BBC Symphony Orchestra](https://www.soundonsound.com/reviews/spitfire-audio-bbc-symphony-orchestra)
* Cinematic Studio — [Sound On Sound: Cinematic Studio Strings](https://www.soundonsound.com/reviews/cinematic-studio-strings); [Sound On Sound: Cinematic Studio Solo Strings](https://www.soundonsound.com/reviews/cinematic-studio-solo-strings)
* Arturia — [MIDI CCs used by KeyLab with V Collection and Analog Lab](https://forum.arturia.com/t/midi-ccs-used-by-keylab-with-v-collection-and-analog-lab/5901); [Analog Lab preset up/down on CC28 / CC29](https://forum.arturia.com/t/bug-report-alv-changes-preset-previous-next-in-my-playlist-when-receiving-midi-cc-28-and-29/5693); [Adding knobs to the AstroLab](https://forum.arturia.com/t/adding-knobs-midi-controller-to-the-astrolab/5570); [Pigments: complete list of MIDI CC values](https://forum.arturia.com/t/pigments-complete-list-of-midi-cc-values/3176); [Frans Absil: V Collection default configuration](https://fransabsil.nl/htm/midi_arturia_v_collection_default_configuration.htm)
* Serum / Vital / u-he — [Xfer forum: CC for Serum](https://www.xferrecords.com/forums/posts/83116); [Serum 2 manual: knobs and sliders](https://xferrecords.com/web-manual/serum-2/using-knobs-and-sliders); [Vital forum: Vital and Oxygen Pro](https://forum.vital.audio/t/vital-and-m-audio-oxygen-pro-49/12729); [KVR: u-he Diva MIDI mapping](https://www.kvraudio.com/forum/viewtopic.php?p=5399020)
* GM2 — [MIDI Association: General MIDI 2](https://midi.org/general-midi-2); [Wikipedia: General MIDI Level 2](https://wikipedia.com/wiki/General_MIDI_Level_2)
* Transport — [Logic Pro: MIDI Machine Control](https://support.apple.com/en-am/guide/logicpro/midi-machine-control-lgcpfff7af21/10.7/mac/11.0); [NI Kontrol S MK3: DAW control](https://www.native-instruments.com/ni-tech-manuals/kontrol-s-mk3-manual/en/daw-control)
