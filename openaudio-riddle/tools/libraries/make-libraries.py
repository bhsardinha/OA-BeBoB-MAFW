#!/usr/bin/env python3
"""OpenAudio Riddle's own parameter libraries and the Starter bank recipe (plan RIDDLE_LIBRARY_PLAN_v2 §5, L3).

One place for the content, with its provenance (docs/PRESETS_RESEARCH_v1.md and the sources below); writes
openaudio-riddle/app/Library/<Vendor>.ell/<Product>.ell/ (definition.xml in Enigma's exact schema + riddle.xml, ell.py) and
Library/Starter.plist.

    python3 tools/libraries/make-libraries.py

Messages (Ozonic manual Appendix B; definition `control` strings, A7 E2):
  CC n on a fader / knob / joystick: "midicc=n msb=127 lsb=0" (max / min)
  CC n momentary on a button: "midicc=146 program=n lsb=127 msb=0" (146 = MIDI CC on/off: data 1 = CC, data 2 = press value, data 3 =
    release value, manual B2 table); on the sustain pedal input the factory presets use lsb 0 / msb 127 (ROM GM Preset) and so do we.
  Note n on a button: "midicc=147 program=n msb=127 lsb=0" (data 2 = velocity off, data 3 = velocity on); pitch bend: "midicc=144".
  MMC: "midicc=149 channel=127 lsb=<command>" (MMC commands.ell). An explicit channel= stays (Mackie channels, GM drums on 10).
kind: fixed (the instrument's own default CCs) or learn (no fixed map: Riddle gives free CCs, the plug-in learns them).
provenance per library: manual (vendor documentation / spec), community (forum reports), learn.
preset=False: the library gives no ready-made preset (user, 2026-12-20: generic tables and tables that drive a host app rather than an
instrument; their commands are in the Commands library, the library stays in the drawer for single controls).
"""
import os, plistlib, shutil, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from ell import write_ell

HERE = os.path.dirname(os.path.abspath(__file__))
OUT = os.path.join(HERE, "..", "..", "app", "Library")

def cc(n): return "midicc=%d msb=127 lsb=0" % n
def btn(n): return "midicc=146 program=%d lsb=127 msb=0" % n          # momentary CC on a button
def pedal(n): return "midicc=146 program=%d" % n                       # as the factory sustain pedal
def note(n, ch=None): return "midicc=147 program=%d msb=127 lsb=0" % n + (" channel=%d" % ch if ch else "")
def pb(ch): return "midicc=144 channel=%d" % ch
def mmc(c): return "midicc=149 channel=127 lsb=%d" % c

def P(name, control=None, role=None, group="", learn=False, desc=""):
    d = {"name": name, "role": role or name.lower(), "group": group, "desc": desc}
    if learn: d["learn"] = True
    if control: d["control"] = control
    return d

LIBS = []
def lib(uid, name, short, vendor, category, provenance, controls, layout, sources, preset=True):
    LIBS.append({"unique id": uid, "name": name, "short name": short, "vendor": vendor, "category": category,
                 "priority": 400, "provenance": provenance, "sources": sources, "controls": controls, "layout": layout, "preset": preset})

# ---------------------------------------------------------------- generic / DAW
lib(20001, "GM2 Sound Controllers", "GM2", "MIDI Association", "Generic", "manual", [
    P("Brightness", cc(74), "cutoff", "Filter"), P("Timbre / Resonance", cc(71), "resonance", "Filter"),
    P("Attack", cc(73), "attack", "Envelope"), P("Decay", cc(75), "decay", "Envelope"), P("Release", cc(72), "release", "Envelope"),
    P("Vibrato Rate", cc(76), "lfo-rate", "Vibrato"), P("Vibrato Depth", cc(77), "lfo-amount", "Vibrato"), P("Vibrato Delay", cc(78), "vibrato-delay", "Vibrato"),
    P("Sound Variation", cc(70), "variation"), P("Reverb Send", cc(91), "reverb", "Effects"), P("Chorus Send", cc(93), "chorus", "Effects"),
    P("Volume", cc(7), "volume"), P("Pan", cc(10), "pan"), P("Expression", cc(11), "expression"), P("Modulation", cc(1), "modulation"),
    P("Portamento Time", cc(5), "glide")],
    {"knobs": ["cutoff", "resonance", "attack", "decay", "release", "lfo-rate", "reverb", "chorus"],
     "faders": ["volume", "expression", "cutoff", "resonance", "attack", "decay", "release", "reverb", "chorus"]},
    ["MIDI Association, General MIDI 2 (RP-021 sound controller names: 70-79, CC74 brightness, CC71 timbre, CC72 release, CC73 attack, CC75 decay, CC76-78 vibrato)"])

lib(20002, "Mackie Control", "MCU", "Mackie", "DAW", "manual",
    [P("Fader %d" % i, pb(i), "fader%d" % i, "Faders") for i in range(1, 9)] + [P("Master Fader", pb(9), "master", "Faders")] +
    [P("Rewind", note(91, 1), "rewind", "Transport"), P("Fast Forward", note(92, 1), "ffwd", "Transport"), P("Stop", note(93, 1), "stop", "Transport"),
     P("Play", note(94, 1), "play", "Transport"), P("Record", note(95, 1), "record", "Transport")] +
    [P("Rec %d" % i, note(i - 1, 1), "rec%d" % i, "Record arm") for i in range(1, 9)] +
    [P("Solo %d" % i, note(7 + i, 1), "solo%d" % i, "Solo") for i in range(1, 9)] +
    [P("Mute %d" % i, note(15 + i, 1), "mute%d" % i, "Mute") for i in range(1, 9)] +
    [P("Select %d" % i, note(23 + i, 1), "select%d" % i, "Select") for i in range(1, 9)] +
    [P("Bank Left", note(46, 1), "bank-left", "Banks"), P("Bank Right", note(47, 1), "bank-right", "Banks"),
     P("Channel Left", note(48, 1), "channel-left", "Banks"), P("Channel Right", note(49, 1), "channel-right", "Banks")],
    {"faders": ["fader%d" % i for i in range(1, 9)] + ["master"], "transport": ["rewind", "ffwd", "stop", "play", "record"],
     "buttons": ["mute%d" % i for i in range(1, 9)] + ["bank-right"]},
    ["Mackie Control MIDI map (rncbc.org): faders = pitch bend on channels 1-8, master 9; touch 104-112; rec 0-7, solo 8-15, mute 16-23, select 24-31; bank 46/47, channel 48/49; rewind 91, ffwd 92, stop 93, play 94, record 95; press 127 / release 0",
     "Use: set the Ozonic's Keyboard port as a Mackie Control surface in the DAW; a DAW may also want the MCU handshake (not verified)"])

lib(20003, "MMC Transport", "MMC", "MIDI Association", "DAW", "manual", [
    P("Rewind", mmc(5), "rewind"), P("Fast Forward", mmc(4), "ffwd"), P("Stop", mmc(1), "stop"), P("Play", mmc(2), "play"),
    P("Record", mmc(6), "record"), P("Pause", mmc(9), "pause")],
    {"transport": ["rewind", "ffwd", "stop", "play", "record"]},
    ["MIDI Machine Control commands (Enigma MMC commands.ell; the Ozonic's factory transport buttons)"])

lib(20004, "MIDI Learn Controller", "Learn", "OpenAudio", "DAW", "learn",
    [P("Fader %d" % i, None, "fader%d" % i, "Faders", True) for i in range(1, 10)] +
    [P("Knob %d" % i, None, "knob%d" % i, "Knobs", True) for i in range(1, 9)] +
    [P("Joystick %s" % d, None, "joy-%s" % d.lower(), "Joystick", True) for d in ("Right", "Left", "Up", "Down")] +
    [P("Button %d" % i, None, "button%d" % i, "Buttons", True) for i in range(1, 10)],
    {"faders": ["fader%d" % i for i in range(1, 10)], "knobs": ["knob%d" % i for i in range(1, 9)],
     "joystick": ["joy-right", "joy-left", "joy-up", "joy-down"], "buttons": ["button%d" % i for i in range(1, 10)]},
    ["Every control on its own CC that no instrument uses by default (14-15, 20-31, 85-90, 102-119): MIDI-learn anything in the DAW or a plug-in"])

lib(20005, "Commands", "Commands", "OpenAudio", "DAW", "learn",
    [P("Previous Preset", None, "preset-prev", "Presets", True), P("Next Preset", None, "preset-next", "Presets", True),
     P("Previous Page", None, "page-prev", "Pages", True), P("Next Page", None, "page-next", "Pages", True)],
    {"buttons": ["preset-prev", "preset-next", "page-prev", "page-next"]},
    ["Host and plug-in commands for the buttons (user, 2026-12-20): previous / next preset and parameter page, learned in the host or plug-in",
     "(Komplete Kontrol pages and presets, Pianoteq Next preset, Kontakt, ...); Arturia Analog Lab's own CC28 / CC29 stay in its library"])

# ---------------------------------------------------------------- keys
lib(20010, "Piano Pedals", "Pedals", "MIDI Association", "Keys", "manual", [
    P("Sustain", pedal(64), "sustain-pedal", "Pedals"), P("Sostenuto", btn(66), "sostenuto", "Pedals"), P("Soft (una corda)", btn(67), "soft", "Pedals"),
    P("Sustain (button)", btn(64), "sustain-button", "Pedals"), P("Expression", cc(11), "expression")],
    {"buttons": ["sostenuto", "soft", "sustain-button"]},
    ["MIDI 1.0: CC64 damper, CC66 sostenuto, CC67 soft; Dorico pedal-line playback uses CC66 / CC67"])

lib(20011, "Spectrasonics Keyscape", "Keyscape", "Spectrasonics", "Keys", "manual", [
    P("Mod Wheel", cc(1), "modulation"), P("Expression", cc(11), "expression"), P("Sustain", pedal(64), "sustain-pedal", "Pedals")],
    {"faders": ["expression", "modulation"]},
    ["Spectrasonics Keyscape manual, MIDI: the mod wheel is CC1 by default (patch-specific use, e.g. Clavinet wah); Expression CC11 on by default"])

lib(20012, "Modartt Pianoteq", "Pianoteq", "Modartt", "Keys", "community", [
    P("Sustain", pedal(64), "sustain-pedal", "Pedals"), P("Sostenuto", btn(66), "sostenuto", "Pedals"), P("Soft", btn(67), "soft", "Pedals"),
    P("Lid Position", None, "lid", "Piano", True), P("Hammer Hardness", None, "hammer", "Piano", True), P("Condition", None, "condition", "Piano", True),
    P("Dynamics", None, "dynamics", "Piano", True), P("Reverb Mix", None, "reverb", "Effects", True), P("Delay Mix", None, "delay", "Effects", True),
    P("Volume", None, "volume", "Output", True)],
    {"knobs": ["lid", "hammer", "condition", "dynamics", "reverb", "delay", "volume"], "buttons": ["sostenuto", "soft"]},
    ["Modartt forum: CC64 is the default damper; CC66 sostenuto respected; CC67 soft reported working when mapped. Other parameters: Pianoteq MIDI mapping (learn)"])

lib(20013, "Electric Piano (learn)", "E.Piano", "Generic", "Keys", "learn", [
    P(n, None, r, g, True) for n, r, g in [("Tremolo Rate", "lfo-rate", "Tremolo"), ("Tremolo Depth", "lfo-amount", "Tremolo"), ("Drive", "drive", "Amp"),
        ("Tone", "cutoff", "Amp"), ("Chorus", "chorus", "Effects"), ("Phaser", "phaser", "Effects"), ("Delay", "delay", "Effects"),
        ("Reverb", "reverb", "Effects"), ("Volume", "volume", "Output")]] + [P("Sustain", pedal(64), "sustain-pedal", "Pedals")],
    {"knobs": ["lfo-rate", "lfo-amount", "drive", "cutoff", "chorus", "phaser", "delay", "reverb"], "faders": ["volume"]},
    ["Rhodes / Wurlitzer style instruments (Arturia Stage-73 / Wurli V, NI Scarbee, Keyscape EP patches, …): learn"], preset=False)

# ---------------------------------------------------------------- orchestral
lib(20020, "Spitfire Audio", "Spitfire", "Spitfire Audio", "Orchestral", "manual", [
    P("Dynamics", cc(1), "dynamics"), P("Expression", cc(11), "expression"), P("Vibrato", cc(21), "vibrato"), P("Release", None, "release", "", True),
    P("Reverb", None, "reverb", "", True)],
    {"faders": ["dynamics", "expression", "vibrato", "release", "reverb"]},
    ["Spitfire Audio support: 'by default: Dynamics CC1, Vibrato CC21, Expression CC11' (BBC Symphony Orchestra and the Spitfire player libraries)"])

lib(20021, "Cinematic Studio Series", "CSS", "Cinematic Studio", "Orchestral", "community", [
    P("Dynamics", cc(1), "dynamics"), P("Vibrato", cc(2), "vibrato"), P("Articulation", cc(58), "articulation"), P("Expression", None, "expression", "", True)],
    {"faders": ["dynamics", "vibrato", "expression"], "knobs": ["articulation"]},
    ["Sound On Sound (CSS): mod wheel = dynamics of long notes; Cinematic Studio Solo Strings manual: vibrato CC2 by default (to 0 = non-vibrato), same design in CSS (SOS);",
     "Cinematic Studio Series manual: articulation key switch CC58 by default; CC11 not confirmed (learn)"])

lib(20022, "Orchestral Tools SINE", "SINE", "Orchestral Tools", "Orchestral", "manual", [
    P("Dynamics", cc(1), "dynamics"), P("Expression", cc(11), "expression"), P("Vibrato", cc(3), "vibrato")],
    {"faders": ["dynamics", "expression", "vibrato"]},
    ["Orchestral Tools help (Controller Table / Common MIDI CCs): Dynamic XFade CC1, Expression CC11, vibrato mode CC3 (patches with vibrato styles)"])

lib(20023, "VSL Synchron Player", "Synchron", "Vienna Symphonic Library", "Orchestral", "community", [
    P("Velocity XFade", cc(1), "dynamics"), P("Expression", cc(11), "expression"), P("Vibrato", None, "vibrato", "", True), P("Reverb", None, "reverb", "", True)],
    {"faders": ["dynamics", "expression", "vibrato", "reverb"]},
    ["VSL Synchron Player manual: Expression CC11; VSL forum: VelXF CC1 by default (some presets use CC2 or velocity)"])

lib(20024, "EastWest Opus (learn)", "Opus", "EastWest", "Orchestral", "learn", [
    P("Dynamics", None, "dynamics", "", True), P("Expression", None, "expression", "", True), P("Vibrato", None, "vibrato", "", True),
    P("Legato Time", None, "glide", "", True)],
    {"faders": ["dynamics", "expression", "vibrato", "glide"]},
    ["Hollywood Orchestra Opus: defaults vary per patch (not confirmed): learn"])

# ---------------------------------------------------------------- synths and pads
lib(20030, "Arturia Analog Lab", "Analog Lab", "Arturia", "Synth", "community", [
    P("Brightness", cc(74), "cutoff", "Macros"), P("Timbre", cc(71), "resonance", "Macros"), P("Time", cc(76), "attack", "Macros"),
    P("Movement", cc(77), "lfo-amount", "Macros"), P("Previous Preset", btn(28), "preset-prev", "Browse"), P("Next Preset", btn(29), "preset-next", "Browse"),
    P("Mod Wheel", cc(1), "modulation")],
    {"knobs": ["cutoff", "resonance", "attack", "lfo-amount"], "buttons": ["preset-prev", "preset-next"]},
    ["Arturia forum: Analog Lab macros CC74 Brightness, CC71 Timbre, CC76 Time, CC77 Movement (generic controller); CC28 / CC29 = previous / next preset"],
    preset=False)

lib(20031, "Arturia Pigments", "Pigments", "Arturia", "Synth", "community", [
    P("Macro 1", cc(16), "macro1", "Macros"), P("Macro 2", cc(17), "macro2", "Macros"), P("Macro 3", cc(18), "macro3", "Macros"), P("Macro 4", cc(19), "macro4", "Macros"),
    P("Mod Wheel", cc(1), "modulation"), P("Expression", cc(11), "expression")],
    {"knobs": ["macro1", "macro2", "macro3", "macro4"]},
    ["Arturia forum: Pigments reserves CC1 (mod wheel) and CC11 (expression); macros on CC16-19 in its default MIDI config"])

SYNTH = [("Cutoff", "cutoff", "Filter"), ("Resonance", "resonance", "Filter"), ("Filter Env Amount", "env-amount", "Filter"), ("Drive", "drive", "Filter"),
         ("Attack", "attack", "Amp Envelope"), ("Decay", "decay", "Amp Envelope"), ("Sustain", "sustain", "Amp Envelope"), ("Release", "release", "Amp Envelope"),
         ("LFO Rate", "lfo-rate", "LFO"), ("LFO Amount", "lfo-amount", "LFO"), ("Glide", "glide", "Voice"), ("FX Mix", "fx-mix", "Effects"),
         ("Macro 1", "macro1", "Macros"), ("Macro 2", "macro2", "Macros"), ("Macro 3", "macro3", "Macros"), ("Macro 4", "macro4", "Macros"), ("Volume", "volume", "Output")]
SYNTH_LAYOUT = {"knobs": ["cutoff", "resonance", "env-amount", "drive", "lfo-rate", "lfo-amount", "glide", "fx-mix"],
                "faders": ["attack", "decay", "sustain", "release", "macro1", "macro2", "macro3", "macro4", "volume"]}
for uid, name, short, vendor, note_ in [
        (20040, "Xfer Serum 2", "Serum", "Xfer Records", "Xfer: no default CC assignments other than CC1; MIDI Learn, maps can load with presets (Serum 2 manual)"),
        (20041, "Vital", "Vital", "Vital Audio", "Vital forum: learn per control"),
        (20042, "u-he Diva", "Diva", "u-he", "KVR (u-he): mod wheel CC1; other assignments by MIDI Learn / the MIDI table; CC7 is left to the host"),
        (20043, "Spectrasonics Omnisphere", "Omnisphere", "Spectrasonics", "Omnisphere: hardware profiles per controller; generic: MIDI Learn"),
        (20044, "NI Massive X", "Massive X", "Native Instruments", "learn"),
        (20045, "Kilohearts Phase Plant", "Phase Plant", "Kilohearts", "learn"),
        (20046, "u-he Hive", "Hive", "u-he", "KVR (u-he): CC1 per voice; learn"),
        (20047, "Synth (learn)", "Synth", "Generic", "Any synth with MIDI Learn")]:
    lib(uid, name, short, vendor, "Synth", "learn", [P(n, None, r, g, True) for n, r, g in SYNTH] + [P("Mod Wheel", cc(1), "modulation")],
        SYNTH_LAYOUT, [note_], preset=uid != 20047)

lib(20050, "Pad (learn)", "Pad", "Generic", "Pad", "learn", [
    P(n, None, r, g, True) for n, r, g in [("Filter", "cutoff", "Tone"), ("Resonance", "resonance", "Tone"), ("Movement", "lfo-amount", "Motion"),
        ("Motion Rate", "lfo-rate", "Motion"), ("Texture", "macro1", "Layers"), ("Shimmer", "macro2", "Layers"), ("Evolve", "macro3", "Layers"),
        ("Width", "macro4", "Space"), ("Attack", "attack", "Envelope"), ("Release", "release", "Envelope"), ("Reverb", "reverb", "Space"),
        ("Delay", "delay", "Space"), ("Volume", "volume", "Output")]] + [P("Mod Wheel", cc(1), "modulation")],
    {"knobs": ["cutoff", "resonance", "lfo-amount", "lfo-rate", "macro1", "macro2", "macro3", "macro4"],
     "faders": ["attack", "release", "reverb", "delay", "volume"]},
    ["Pads in Omnisphere, Pigments, Serum, Kontakt: macro-style controls, learn"], preset=False)

lib(20060, "GM Drums", "Drums", "MIDI Association", "Drums", "manual", [
    P(n, note(k, 10), r, "Pads") for n, k, r in [("Kick", 36, "kick"), ("Snare", 38, "snare"), ("Closed Hat", 42, "hat-closed"), ("Open Hat", 46, "hat-open"),
        ("Crash", 49, "crash"), ("Ride", 51, "ride"), ("Low Tom", 45, "tom-low"), ("Mid Tom", 48, "tom-mid"), ("High Tom", 50, "tom-high"), ("Clap", 39, "clap")]],
    {"buttons": ["kick", "snare", "hat-closed", "hat-open", "crash", "ride", "tom-low", "tom-mid", "tom-high"]},
    ["General MIDI percussion map, channel 10"])

# ---------------------------------------------------------------- the Starter bank (built in the app from these libraries: RiddleStarter)
# instruments: [uid, ...] (slot order; channels 1, 2, ... in order); rows: row -> slot; controls: control name -> [slot, role];
# zones: [[slot, low, high, octave], ...] (zone 1..3; others inactive); MMC / Mackie / GM Drums carry their own channel.
ALL = ["faders", "knobs", "buttons", "joystick", "wheels"]
CFX, PIANOTEQ, STAGE73, WURLI, MINIV, PROPHET, SYLENTH, SERUM, OMNI, JUP8 = 21008, 21007, 21018, 21017, 21021, 21024, 21044, 21041, 21046, 21025
SPITFIRE, CSS, SINE, SYNCHRON, DRUMS, MACKIE, MMC, LEARN = 20020, 20021, 20022, 20023, 20060, 20002, 20003, 20004
def solo(name, uid): return {"name": name, "instruments": [uid, MMC], "auto": [[0, ALL, 0]], "rows": {"transport": 1}}
# The Starter bank (user, 2026-12-15: "rethink the starter 20 presets with the current list; more complete and useful"): instruments with
# documented default CCs first (they work without MIDI Learn), the most used learn synths, real splits / layers. Built by the layout engine
# (RiddleAutoLayout): "auto" = [slot, parts, zone]; a split / layer gives each instrument its own rows and its own zone's wheels and pedals.
STARTER = [
    solo("Grand Piano · CFX", CFX), solo("Stage Piano · Pianoteq", PIANOTEQ), solo("Rhodes · Stage-73", STAGE73), solo("Wurlitzer · Wurli V", WURLI),
    solo("Mono Lead · Mini V", MINIV), solo("Poly Synth · Prophet V", PROPHET), solo("VA Synth · Sylenth1", SYLENTH), solo("Wavetable · Serum", SERUM),
    solo("Pads · Omnisphere", OMNI), solo("Analog Poly · Jupiter-8 V", JUP8),
    solo("Strings · Spitfire", SPITFIRE), solo("Strings · Cinematic Studio", CSS), solo("Orchestra · SINE", SINE), solo("Orchestra · Synchron", SYNCHRON),
    {"name": "Split · Bass + Piano", "instruments": [MINIV, CFX, MMC], "zones": [[0, 48, 59, -1], [1, 60, 84, 0]],
     "auto": [[0, ["knobs", "wheels"], 0], [1, ["faders", "buttons", "wheels"], 1]], "rows": {"transport": 2}},
    {"name": "Layer · Piano + Pad", "instruments": [CFX, OMNI, MMC], "zones": [[0, 48, 84, 0], [1, 48, 84, 0]],
     "auto": [[0, ["faders", "buttons", "wheels"], 0], [1, ["knobs", "joystick", "wheels"], 1]], "rows": {"transport": 2}},
    {"name": "Layer · Strings + Piano", "instruments": [SPITFIRE, PIANOTEQ, MMC], "zones": [[0, 48, 84, 0], [1, 48, 84, 0]],
     "auto": [[0, ["faders", "wheels"], 0], [1, ["knobs", "buttons", "wheels"], 1]], "rows": {"transport": 2}},
    {"name": "Beat · Drums + Bass", "instruments": [DRUMS, MINIV, MMC], "zones": [[1, 48, 84, -1]],
     "auto": [[1, ["knobs", "faders", "wheels"], 0]], "rows": {"buttons": 0, "transport": 2}},
    {"name": "DAW Mixer · Mackie", "instruments": [MACKIE], "rows": {"faders": 0, "buttons": 0, "transport": 0}},
    {"name": "MIDI Learn", "instruments": [LEARN, MMC], "rows": {"faders": 0, "knobs": 0, "joystick": 0, "buttons": 0, "transport": 1}},
]

def main():
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):                                     # this script's output only (Catalog/ is import-catalog.py's)
        p = os.path.join(OUT, f)
        if f.endswith(".riddlelib"): os.remove(p)
        elif f.endswith(".ell") and os.path.isdir(p): shutil.rmtree(p)
    for L in LIBS:
        controls = []
        for c in L["controls"]:
            learn = c.get("learn", False)
            controls.append({"name": c["name"], "desc": c.get("desc") or ("learn" if learn else L["provenance"]), "control": None if learn else c["control"],
                             "role": c["role"], "group": c.get("group", ""), "learn": True if learn else None,
                             "evidence": "learn" if learn else L["provenance"]})
        write_ell(OUT, vendor=L["vendor"], name=L["name"], short=L["short name"], description="%s %s" % (L["vendor"], L["category"]),
                  uid=L["unique id"], priority=L["priority"], controls=controls,
                  extra=dict({"vendor": L["vendor"], "category": L["category"], "provenance": L["provenance"], "sources": L["sources"], "layout": L["layout"]},
                             **({} if L["preset"] else {"preset": False})))
    with open(os.path.join(OUT, "Starter.plist"), "wb") as f: plistlib.dump({"name": "Starter", "presets": STARTER}, f)
    assert len(STARTER) == 20
    print(len(LIBS), "libraries,", len(STARTER), "starter presets ->", os.path.normpath(OUT))

if __name__ == "__main__":
    main()
