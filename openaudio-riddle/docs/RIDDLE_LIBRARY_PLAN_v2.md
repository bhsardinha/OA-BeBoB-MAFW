# RIDDLE_LIBRARY_PLAN v2 — parameter library, multi-instrument presets (2026-12-14)

Progress (2026-12-15): **L1, L2, L3 done** (R153, R155, R156): reader and multi-instrument model; Classic / Improved layouts, info bar, banks,
Enigma's drag and drop, the list view, the library drawer; 25 libraries, the 100-product catalog, Starter and the instrument presets.
**2026-12-20 (user):** no ready-made preset from generic tables or tables that drive a host app (riddle.xml `preset` false: Electric
Piano / Synth / Pad (learn), Analog Lab, KORG Collection, KONTAKT Factory Library, KOMPLETE, REAKTOR 6, SampleTank 4); a **Commands** library
(20005: previous / next preset and page, learn) holds those commands; 26 libraries. The Starter bank is unchanged.
**L4 moved to Riddle 0.2.0** (user's release order): the learn sheet with a virtual MIDI port, print / PDF. Shipped as Riddle 0.1.0. **L4 done (2026-12-15, main R163):** the virtual source "OpenAudio Riddle" (checked end to end on macOS 14: another CoreMIDI client receives the Send bytes, unique ID fixed), the Learn Sheet, Show Names on Picture, Print Card / Export Card as PDF; Riddle 0.2.0.

Status: v1 **APPROVED by the user 2026-12-14**; v2 (same day) adds §4b, the Enigma 1.2.2 functions Riddle 0.1.0 left out (user: "you
omitted some important stuff in the 0.1.0"), from the SL tour (A7 `E3-ui-tour.md`). Follows `PRESETS_RESEARCH_v1.md` (sources) and the A7 decode of Enigma's `.ell`
libraries. User direction (2026-12-14): the parameter level matters more than whole presets, because the keyboard controls several
instruments at once — that is Enigma's main idea (one custom control surface over many things). Presets stay, as the layer above.

## 1. What Enigma 1.2.2 does (A7)
* `Resources/Library/**/*.ell`: 99 parameter libraries (folders, `definition.xml` plist each), nested by vendor (Reason has 21 devices,
  Spectrasonics 3, …). Entry = `name`, `desc`, `MIDICC`, `control` (`midicc=74 msb=127 lsb=0`, `midicc=149 channel=127 lsb=1`), button editor
  (toggle values). Library header: `name`, `short name`, `unique id`, `priority`.
* The Library drawer: drag one parameter onto one control; Enigma writes the control's fields. Nothing records **which** instrument a control
  was meant for: after the drop it is only "CC74 on channel n".

> **Correction (2026-12-14, A7 `E2-library.md`, R153):** Enigma does record it. Each control keeps `origin` =
> `(library unique id << 16) | entry index`; the display name (`origin cache`) is rebuilt from it at load. The drop is valid only for
> message numbers in the control type's `supported cc`, and it writes the entry's `control` fields unchanged. Riddle therefore stores
> the link in Enigma's own `origin` field (same encoding; Riddle libraries use unique ids 20000-29999, the user's 30000-32767, so they
> never collide with Enigma's 1-2890) and adds only the slot (`riddle slot`) and the setup's instrument list (`riddle slots`).

## 2. What the hardware allows (manual Appendix B, definition)
* **One message per control.** Each control sends one assignment (CC, pitch bend, note, MMC, RPN/NRPN, program/bank, GM/GM2 SysEx) on
  its own channel: 0 = Global, 1-16, 17-19 = the channel of zone 1-3.
* **Several instruments at once = MIDI channels.** Each instrument in the DAW listens on its own channel; a control reaches an
  instrument by sending on that channel. 3 zones (split / layer) play up to 3 instruments from the keys; the wheels, aftertouch and
  pedals exist per zone (group A), so each zone's wheels go to its own instrument.
* **One control → two instruments** only if both listen to the same channel + message (two instruments on one channel, or both learned
  to the same CC). Riddle can do it on purpose ("linked"), never by accident.

## 3. The model
* **Instrument library** (`.riddlelib`, plist): instrument = name, vendor, category (Synth, Pad, Keys, Orchestral, Drums, FX, DAW, Generic),
  **kind** `fixed` (its CCs are known) or `learn` (it has no fixed map: Riddle picks the CCs), parameters (name, group, message, range,
  button behaviour: momentary / toggle / step), a suggested layout (which parameters go on faders / knobs / joystick / buttons), and
  provenance per entry (`manual`, `community`, `learn`).
  Sources, all shown in one tree: Enigma's 99 `.ell` (read from inside the app only, never in the public source), Riddle's modern
  libraries (our own data, public), the user's libraries (Application Support; new instrument = name + parameters; import / export).
* **Preset = a setup:** up to 16 **instrument slots** (instrument + channel + colour) and, per control, a link
  (`origin` as Enigma + `riddle slot`) beside the Enigma fields (extra keys; the keyboard frames carry only the resolved message). Zones link to slots
  (the zone's channel follows the slot). Change a slot's channel → every linked control follows. Swap the instrument in a slot → the
  links remap by parameter group (cutoff → cutoff).
* **CC allocation for `learn` instruments:** a free CC from a pool of undefined numbers (14-15, 20-31, 85-90, 102-119), unique per
  channel; conflicts (same channel + message for two different parameters) are flagged on the control.
* Files: Riddle banks stay Enigma-compatible (Enigma 1.2.2 opens them; it ignores the link keys — **hypothesis**, check with the SL rig's
  Enigma). `.syx` unchanged.

## 4. The window
* **Library drawer** (header button, right side, as Enigma's): search, category filter, tree vendor ▸ instrument ▸ group ▸ parameter;
  tabs **Instruments** and **Presets**.
* Drag a **parameter** onto a control (picture or list row) → link + message + channel of the instrument's slot (the slot is created if
  the instrument is new in this preset). Drag an **instrument** onto a row of controls (faders, knobs, buttons) → its suggested layout fills
  that row. Drag a **preset** onto a slot A1-B10 → replaces it; drag a slot into the drawer → saved as a user preset; slot to slot → copy.
* **Picture labels:** every assigned control shows the parameter's short name in its instrument's colour; a strip of instrument chips
  (name, channel, colour) above the picture; select a chip → only its controls are lit.
* **Learn sheet** (for `learn` instruments): rows control → instrument → parameter → CC, each with a send button that emits that CC from a
  Riddle virtual MIDI source ("OpenAudio Riddle"), so the plug-in's MIDI Learn can be done without touching the keyboard — and without an
  Ozonic at all (the same port lets the volunteer's DAW be tested from Riddle).
* **Print / PDF:** the keyboard picture with every control's label and the instrument chips (an overlay card for the desk).
* No explanatory text on screen (user rule); explanations in the manual (README section).

## 4b. Enigma parity (A7 E3; missing in Riddle 0.1.0)
| Enigma 1.2.2 | Riddle |
|---|---|
| Library drawer (Libraries over Controls, "Ozonic Controllers" = `midicc.xml` first) | the drawer of §4 (L2); the device's own list first |
| Bank list (ROM, user, device banks) · **+** New Preset Bank ⌘N · Duplicate ⌘D · Import / Export · Copy / Paste presets | **bank list** above the presets: Factory (ROM, read only), Keyboard (last received), user banks in Application Support (new, duplicate, rename, delete, import / export Enigma XML and `.syx`); presets copied / dragged between banks (L2) |
| Show CC/Channel on Graphic ⌘T | picture badges: CC (and channel when it differs from the global) on every control; with links, the parameter name in the instrument's colour (L2) |
| Graphic overview off = list: control · C · **Parameter** · Ch. · MS · LS · Pg · **Comment** | the List layout gets the Parameter column (library name by `origin`, else Enigma's guess by CC and priority, E2 §2) and Comment (`desc`) (L2) |
| Editor ⌘I: note names for zone limits, Active Zones as checkboxes | zone limits as note names (C2-C5), Active Zones as three toggles (L2) |
| Refresh Device List ⌘R | Riddle is Ozonic-only: the existing **Find Keyboard** (rescan CoreMIDI, identity request); also run on MIDI setup changes. No device list |
| Scale Device Picture to Fit | Riddle always fits (no scrolling) |
| Display All Devices Defaults | not applicable (Ozonic only) |

> **Status (2026-12-15):** L1 done (R153); L2 built: Classic layout (Enigma's arrangement: bank list, numbered presets with + / refresh,
> picture or list ⌘B, three zone rows, library drawer, floating Editor ⌘I, CC badges ⌘T) and Improved layout (bank menu, A1-B10, name,
> instrument chips, Picture / List, editor tabs, library panel with search, category and Presets tab), the info bar (user request,
> 2026-12-15: hover and selection), Enigma's drag and drop (E3 §5) plus the library drags, undo / redo, read-only Factory bank, banks
> on disk. **L3 built (2026-12-15):** 25 Riddle libraries (`tools/libraries/make-libraries.py` → `app/Library/*.riddlelib`, sources per
> library: GM2, Mackie Control, MMC, MIDI Learn Controller, Piano Pedals, Keyscape, Pianoteq, Electric Piano, Spitfire, Cinematic Studio,
> OT SINE, VSL Synchron, EastWest Opus, Analog Lab, Pigments, Serum 2, Vital, Diva, Omnisphere, Massive X, Phase Plant, Hive, Synth, Pad,
> GM Drums) and the read-only **Starter** bank (20 presets built from `Starter.plist`; new banks start from it). Next: L4 (learn sheet with a
> virtual MIDI port, print / PDF) and the close-out.

## 5. Content (v1)
| Group | Libraries | Kind / provenance |
|---|---|---|
| Generic | GM, GM2 (sound controllers 70-79, 91/93), MIDI notes, MMC, piano pedals (64/66/67) | fixed / spec |
| DAW | **Mackie Control**: faders = pitch bend ch 1-8 + master ch 9 (the Ozonic's 9 faders), transport notes 91-95, rec / solo / mute / select 0-31, bank 46/47, channel 48/49 (rncbc map); MMC; generic learn | fixed / map; DAW acceptance without the MCU handshake is a **hypothesis** to check per DAW through the virtual port |
| Orchestral | Spitfire (CC1 dynamics, CC11 expression, CC21 vibrato), Orchestral Tools SINE (CC1 dynamics, CC11 expression, CC3 vibrato mode), VSL Synchron (CC1 VelXF, CC11 expression), Cinematic Studio (CC1 dynamics, CC58 articulation), Kontakt generic | fixed / manual + community; EastWest Opus = learn (defaults not confirmed) |
| Keys | pianos (pedals 64/66/67, CC11 expression), Keyscape (CC1, CC11), Pianoteq (pedals; rest learn), electric pianos (learn: tremolo, drive, chorus) | fixed + learn |
| Synths / pads | Arturia Analog Lab (74/71/76/77 macros, 28/29 preset, community), Pigments (macros 16-19, CC1, CC11), Serum 2, Vital, Diva, Omnisphere, Massive X, Phase Plant, Hive, Kontakt synths (learn, named parameters: cutoff, resonance, envelopes, LFO, macros, FX mix) | fixed (Arturia) / learn |
| Enigma 1.2.2 | the 99 original libraries (Reason, Spectrasonics, NI, Steinberg, Arturia, …) | as shipped |

**Starter bank (A1-B10), multi-instrument setups:** e.g. *Producer* (synth on knobs + drums on buttons + Mackie transport),
*Live keys* (piano zone 1 + pad zone 2 layer; pad filter on the joystick; DAW volumes on faders), *Orchestral sketch* (strings / brass
split, dynamics + expression + vibrato per zone on faders), *Synth lead* (Serum/Vital learn layout), *Pads* (two pads layered, macros on
knobs, morph on the joystick), *Mixer* (Mackie faders + mute/solo), plus single-instrument presets for the most used libraries.
The Ozonic factory ROM stays available in the Presets tab ("Factory").

## 6. Phases
1. **L1 model:** `.ell` + `.riddlelib` readers, slots / links / allocation / conflicts in the preset, Enigma-compatible files; host tests.
2. **L2 drawer and parity:** library tree + search, drag parameter / instrument / preset, picture labels and instrument chips, and §4b
   (bank list, CC badges, Parameter / Comment columns, note names, Active Zones toggles) (Classic + Modern).
3. **L3 content:** the modern libraries of §5 with provenance per entry; starter bank as the default start (no autosave yet).
4. **L4 tools:** virtual MIDI source + learn sheet, print / PDF.
5. Close-out: README / manual section, CHANGELOG (Riddle 0.2.0), provenance rows, rebuilt `.dmg`.

## 7. Open points
* Mackie Control without the handshake (Logic, Ableton Live, Cubase, Studio One, Reaper, Bitwig): test from the virtual port.
* Arturia generic table (Frans Absil PDF), Cinematic Studio CC2/CC64, Pianoteq soft pedal: confirm before marking them `manual`.
* Enigma reading a Riddle bank with link keys (SL rig).
