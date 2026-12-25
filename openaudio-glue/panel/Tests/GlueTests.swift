// OpenAudio Glue app - host tests of the pure logic (make -C panel test). Same check() style as the main panel's Tests/LayoutTests.swift.
import Foundation

var failures = 0
func check(_ cond: Bool, _ msg: String) { if !cond { failures += 1; print("FAIL: \(msg)") } }

// EQ maths against dsp/GlueEQ.cpp (EQBandMagnitudeDb at 48 kHz, values printed by the C++ on 2026-10-28)
let vectors: [(Int, Double, Double, Double, Double)] = [
    (0, 100, 6, 40, 5.839022323),
    (0, 100, -5, 100, -2.500000000),
    (0, 30, 12, 1000, 0.000013046),
    (1, 400, 6, 400, 6.000000000),
    (1, 400, -12, 800, -1.906284339),
    (1, 2000, 3, 5000, 0.742480369),
    (2, 2500, -4, 2500, -4.000000000),
    (2, 12000, 9, 8000, 2.624517104),
    (3, 8000, 6, 20000, 5.996286241),
    (3, 1500, -6, 500, -0.078008780),
    (1, 5, 30, 60, 12.000000000),
    (3, 16000, 12, 23000, 11.997310405),
]
for v in vectors {
    let got = GlueEQMath.bandMagnitudeDb(band: v.0, freq: v.1, gain: v.2, rate: 48000, at: v.3)
    check(abs(got - v.4) < 1e-6, "eq: band \(v.0) \(v.1) Hz \(v.2) dB at \(v.3) Hz = \(got), C++ says \(v.4)")
}

// The HP and LP filters against dsp/GlueEQ.cpp (EQFilterMagnitudeDb at 48 kHz, printed by the C++ on 2026-12-17)
let filterVectors: [(Int, Int, Double, Double)] = [
    (0, 1, 40, -14.253628782),
    (0, 2, 120, -3.010299957),
    (0, 2, 60, -24.099864948),
    (0, 3, 100, -30.423202435),
    (1, 1, 15000, -14.177807259),
    (1, 2, 8000, -3.010299957),
    (1, 3, 10000, -28.342302997),
    (1, 3, 3000, -0.059955261),
]
for v in filterVectors {
    let got = GlueEQMath.filterMagnitudeDb(filter: v.0, position: v.1, rate: 48000, at: v.2)
    check(abs(got - v.3) < 1e-6, "filter: \(v.0 == 0 ? "HP" : "LP") position \(v.1) at \(v.2) Hz = \(got), C++ says \(v.3)")
}
check(GlueEQMath.filterText(0, 0) == "Off" && GlueEQMath.filterText(0, 2) == "120" && GlueEQMath.filterText(1, 1) == "12k", "filter: positions read as the knob says")

// Settings plist: round trip, and the driver's merge rules
var s = GlueSettings()
s.bypass = true
s.stages = [4, 2, 6, 3]
s.channels[0].on = false
s.channels[1].threshold = -22
s.channels[1].source = 1
s.channels[2].bands[1] = GlueBand(freq: 350, gain: -4)
let back = GlueSettings(plist: s.plist(channels: 16))
check(back.bypass && back.stages == [4, 2, 6, 3], "plist: global settings round trip")
check(!back.channels[0].on && back.channels[1].threshold == -22 && back.channels[1].source == 1, "plist: channel settings round trip")
check(back.channels[2].bands[1] == GlueBand(freq: 350, gain: -4), "plist: EQ band round trip")
check(back.channels[20] == GlueChannel(), "plist: channels beyond the sent count keep their defaults")
let bad = GlueSettings(plist: ["stages": [9, -1, 7, 2], "channels": [["thr": 5, "src": 42]]])
check(bad.stages == [0, 0, 0, 2], "plist: out-of-range options fall back to Off")
check(bad.channels[0].threshold == 0 && bad.channels[0].source == 0, "plist: a positive threshold and an unknown source are refused")

// One unit's aggregate: the installer's helper uses the same UID, name and key; the UID must not pass for the unit or a Glue device
check(GlueIDs.singleUID("0xD6C040012337F") == "com.openaudio.glue.single.0xD6C040012337F.io" && GlueIDs.singleName == "FireWire 1814 + Glue", "single: UID and name")
check(!GlueIDs.singleUID("0xD6C040012337F").hasSuffix("0xD6C040012337F") && !GlueIDs.singleUID("0x1").hasPrefix(GlueIDs.gluePrefix), "single: not taken for the unit or for Glue")

// Output, sends and FX: defaults (the driver's), round trip, limits
let fresh = GlueSettings(plist: [:])
check(fresh.channels[0].echoLofi && fresh.output == 0 && !fresh.channels[0].sends.contains { $0.on } && fresh.channels[0].sends[2].level == -12, "plist: settings saved before 1.1 get Output 0 dB and no sends")
var fs = GlueSettings()
fs.output = -9; fs.channels[5].sends[0] = GlueSend(level: 3, on: true); fs.channels[5].sends[1].level = -30; fs.channels[5].sends[2].on = true; fs.fx[2][1] = 1.25; fs.channels[4].highpass = 2; fs.channels[4].lowpass = 3; fs.channels[5].echoLofi = false
let fb = GlueSettings(plist: fs.plist(channels: 16))
check(fb.output == -9 && fb.channels[5].sends == fs.channels[5].sends && !fb.channels[5].echoLofi && fb.channels[4].echoLofi && fb.fx[2][1] == 1.25 && fb.channels[4].highpass == 2 && fb.channels[4].lowpass == 3, "plist: Output, filters, sends and FX round-trip")
let fbad = GlueSettings(plist: ["out": 5, "fx": [[99, -3], [10000]], "channels": [["send": [-200, 50], "to": 9]]])
check(fbad.output == 0 && fbad.fx[0][0] == 6 && fbad.fx[0][1] == 0 && fbad.fx[1][0] == 800 && fbad.channels[0].sends[0].level == -12 && fbad.channels[0].sends[1].level == 6 && !fbad.channels[0].sends.contains { $0.on }, "plist: out-of-range values are limited")
check(GlueFx.defaults == [[2, 10, 120, 60], [350, 35, 55, 25], [80, 0.6, 60, 35]], "fx: the defaults are dsp/GlueFX.cpp's")
for list in GlueFx.params { for p in list {
    check(abs(p.value(p.position(p.def)) - p.def) < 1e-9 && p.value(0) == p.min && p.value(1) == p.max, "fx: \(p.name) knob reaches its default and both ends")
} }
// Drum phase align: the parts by name, the result as settings, the snare bottom always inverted, links keep each mic's own
let kit: [GlueTemplateEntry] = [                                                      // two kick microphones and rooms, which band16 has not
    GlueTemplateEntry("Kick In", 1, link: true), GlueTemplateEntry("Kick Out", 1), GlueTemplateEntry("Snare Top", 5, link: true), GlueTemplateEntry("Snare Bottom", 5),
    GlueTemplateEntry("Hi-Hat", 6), GlueTemplateEntry("Tom 1", 1), GlueTemplateEntry("Tom 2", 1), GlueTemplateEntry("Floor Tom", 1),
    GlueTemplateEntry("Room L", 7, link: true), GlueTemplateEntry("Room R", 7),
]
let kitNames = kit.map { $0.name }, kitSources = kit.map { $0.source }
let kitRoles = GlueAlign.suggest(names: kitNames, sources: kitSources)
check(kitRoles == [.kick, .kick, .snareTop, .snareBottom, .bleed, .out, .out, .out, .room, .room], "align: the band's channels 1-10 get their parts; the toms are not touched")
let bandRoles = GlueAlign.suggest(names: GlueTemplates.band16.map { $0.name }, sources: GlueTemplates.band16.map { $0.source })
check(bandRoles.prefix(8) == [.kick, .snareTop, .snareBottom, .bleed, .out, .out, .bleed, .bleed] && bandRoles[8] == .out && bandRoles[9] == .out, "align: the bass on 9 and 10 stays out")
check(GlueAlign.suggest(names: ["Input 1", "Input 2", "Input 3", "Input 4"], sources: [1, 5, 5, 6]) == [.out, .snareTop, .out, .bleed], "align: without names, the first Snare source is the top, Overheads sources are bleed")
var al = GlueSettings(); _ = GlueTemplates.apply(kit, to: &al, channels: 16, settings: true)
check(al.channels[3].invert && !al.channels[2].invert, "align: the template inverts the snare bottom, not the top it is linked to")
var named = GlueSettings(); _ = GlueTemplates.apply(GlueTemplates.band16, to: &named, channels: 16, settings: false)
check(named.channels[2].invert && named.channels[2].source == 0, "align: also when only the names are set")
let found = GlueAlignStatus(plist: ["state": 2, "hits": 8, "of": 8, "wait": 3.4, "channels": [
    ["late": 2.3, "inv": 1, "match": 0.9, "verdict": 1, "delay": 1.1], ["late": 0, "inv": 1, "match": 0.1, "verdict": 2, "delay": 3.4],
    ["late": 0, "inv": 0, "match": 1, "verdict": 1, "delay": 3.4], ["late": 0.2, "inv": 1, "match": 0.1, "verdict": 2, "delay": 3.4]]])
al.channels[3].invert = false
al.apply(found, roles: kitRoles)
check(al.alignOn && al.isAligned && al.waitMs == 3.4 && al.channels[0].alignMs == 1.1 && al.channels[0].invert, "align: a good channel gets its delay and polarity")
check(al.channels[1].alignMs == -1 && !al.channels[1].invert, "align: one that hardly hears the snare only waits")
check(al.channels[3].invert, "align: the snare bottom is inverted whatever was heard")
check(al.channels[12].alignMs == -1, "align: channels outside the align wait with the rest")
let ab = GlueSettings(plist: al.plist(channels: 16))
check(ab.alignOn && ab.waitMs == 3.4 && ab.channels[0].alignMs == 1.1 && ab.channels[3].invert && ab.channels[1].alignMs == -1, "plist: the align round-trips")
al.channels[2].threshold = -20; al.propagateLink(from: 2)
check(al.channels[3].threshold == -20 && al.channels[3].invert && !al.channels[2].invert, "link: polarity and delay stay each microphone's own")

// A send's knob (user, 2026-12-17): off to start; double-click on = -12 dB the first time, the last level after that; the bottom is off
var snd = GlueSend()
check(!snd.on && snd.text == "Off" && snd.shown == -48, "send: off by default")
snd.toggle()
check(snd.on && snd.level == -12 && snd.text == "-12.0", "send: the first time on is -12 dB")
snd.turn(to: -5.3, from: snd.level)
check(snd.on && snd.level == -5.5, "send: turned in 0.5 dB steps")
snd.toggle()
check(!snd.on && snd.shown == -48, "send: double-click switches it off")
snd.toggle()
check(snd.on && snd.level == -5.5, "send: and back on at its last level")
for db in stride(from: -6.0, through: -60, by: -3) { snd.turn(to: db, from: -5.5) }
check(!snd.on, "send: all the way down is off")
snd.toggle()
check(snd.on && snd.level == -5.5, "send: after a turn to the bottom it comes back at the level before the turn")
snd.toggle(); snd.turn(to: -40, from: snd.level)
check(snd.on && snd.level == -40, "send: an off knob turned up is on")
snd.turn(to: 20, from: snd.level)
check(snd.level == 6, "send: +6 dB at the top")
check(GlueFx.params[0][0].text(2) == "2.00 s" && GlueFx.params[1][0].text(350) == "350 ms", "fx: values read in their units")

// Name templates: 16 entries each; every stereo pair starts on an odd channel and its partner is the matching R side
for (name, t) in [("band16", GlueTemplates.band16)] {
    check(t.count == 16, "templates: \(name) has 16 entries")
    for (i, e) in t.enumerated() where e.link {
        check(i % 2 == 0, "templates: \(name) \(e.name) links from an odd channel")
        check(i + 1 < t.count, "templates: \(name) \(e.name) has a partner")
    }
    for (i, e) in t.enumerated() where e.name.hasSuffix(" L") {
        check(i % 2 == 0 && t[i].link && t[i + 1].name == String(e.name.dropLast(2)) + " R", "templates: \(name) \(e.name) is a linked L/R pair")
    }
}

// The eight sources: every one in the menu once; version 1 settings keep theirs except Synth, which is General now
check(GlueOptions.sourceOrder.sorted() == Array(0..<GlueOptions.sourceNames.count), "sources: the menu has each one once")
let v1 = GlueSettings(plist: ["version": 1, "channels": [["src": 1], ["src": 5], ["src": 4]]])
check(v1.channels[0].source == 1 && v1.channels[1].source == 0 && v1.channels[2].source == 4, "sources: version 1's Synth reads as General")
for t in GlueTemplates.band16 {
    let want = t.name.hasPrefix("OH") ? 6 : (t.name.hasPrefix("Room") ? 7 : (t.name.hasPrefix("Snare") ? 5 : t.source))
    check(t.source == want, "templates: \(t.name) gets \(GlueOptions.sourceNames[want])")
}

// Stereo link: the follower takes the leader's settings
var ls = GlueSettings()
ls.channels[6].threshold = -20; ls.channels[6].bands[2].gain = 4; ls.channels[6].link = true
ls.propagateLink(from: 6)
check(ls.isFollower(7) && ls.channels[7].threshold == -20 && ls.channels[7].bands[2].gain == 4 && !ls.channels[7].link, "link: the follower mirrors its leader")
var applied = GlueSettings()
let names = GlueTemplates.apply(GlueTemplates.band16, to: &applied, channels: 16, settings: true)
check(names[0] == "Kick" && applied.channels[6].link && applied.isFollower(7) && applied.channels[13].source == 2, "templates: apply sets names, sources and links")
var plain = GlueSettings()
_ = GlueTemplates.apply(Array(GlueTemplates.band16.suffix(8)), to: &plain, channels: 16, settings: false)
check(plain == GlueSettings(), "templates: names only leaves the settings alone")
check(GlueSettings(plist: ls.plist(channels: 16)).channels[6].link, "plist: the link round-trips")

var dv = GlueSettings(); dv.drive = 7.5
check(GlueSettings(plist: dv.plist(channels: 4)).drive == 7.5, "plist: the Drive round-trips")
check(GlueSettings(plist: ["drive": 40]).drive == 18, "plist: the Drive is limited to +18 dB")

// 1.2: Vari-mu, the tape speed and the stereo mix
var vm = GlueSettings(); vm.variMu = 3; vm.ips = 15
let vmBack = GlueSettings(plist: vm.plist(channels: 4))
check(vmBack.variMu == 3 && vmBack.ips == 15, "plist: Vari-mu and the tape speed round-trip")
check(GlueSettings(plist: ["vari": 9, "ips": 7]).variMu == 0 && GlueSettings(plist: ["ips": 7]).ips == 30, "plist: unknown Vari-mu and speed values fall back")
var live = GlueSettings(); live.quality = 0
check(GlueSettings().quality == 1 && GlueSettings(plist: live.plist(channels: 4)).quality == 0 && GlueSettings(plist: ["quality": 7]).quality == 1, "plist: Live round-trips, Studio is the rest")
var mx = GlueMix()
check(mx[.ceiling] == -0.1 && mx[.ips] == 30 && mx[.limiter] == 0, "mix: the resting values")
mx[.input] = 3; mx[.input] = 0
check(mx == GlueMix(), "mix: back at rest is equal to untouched")
mx.track[2].solo = true; mx.track[3].mute = true
check(mx.isHeard(track: 2) && !mx.isHeard(track: 1) && !mx.isHeard(track: 3), "mix: solo silences the others")
check(GlueMix.pan(forName: "OH L") == -100 && GlueMix.pan(forName: "OH R") == 100 && GlueMix.pan(forName: "Vocal") == 0, "mix: pan from the name")
for k in [GlueMasterKnob.input, .width, .output] + GlueMasterKnob.comp + GlueMasterKnob.api + GlueMasterKnob.limiter {
    check(!(0...k.steps).contains { k.step(k.value($0)) != $0 }, "mix: every step of \(k.key.rawValue) comes back")
    check(k.step(GlueMix.rest(k.key)) >= 0 && k.step(GlueMix.rest(k.key)) <= k.steps, "mix: \(k.key.rawValue) rests inside its range")
}
check(GlueMasterKnob.limiter[1].value(GlueMasterKnob.limiter[1].steps) == -0.1, "mix: the ceiling goes up to -0.1 dBFS")

// 1.2: the mix in the driver's format
var pm = GlueMix(); pm.track[0].level = 12; pm.track[1].mute = true; pm.track[14].solo = true; pm.track[15].pan = -100; pm.track[3].level = -129; pm.fx[2].level = -9; pm.fx[0].pan = 40
pm.bands[1] = GlueBand(freq: 320, gain: -1.5); pm.highpass = 2; pm.lowpass = 1; pm[.input] = 3; pm[.ips] = 15; pm[.limiter] = 1; pm[.ceiling] = -0.3; pm[.blend] = 60
pm[.compMode] = 1; pm[.apiThreshold] = -22.5; pm[.apiRatio] = 6; pm[.apiAttack] = 0; pm[.apiRelease] = 11; pm[.apiKnee] = 2; pm[.apiTilt] = 2; pm[.apiType] = 1; pm[.apiLink] = 0; pm[.apiDrive] = 0
let pp = pm.plist(unit: "A")
check(GlueMix(stored: pp, unit: "A") == pm, "mix plist: everything round-trips")
var asB = pp; asB["units"] = ["OTHER", "A"]
asB["track"] = Array(repeating: [-20.0, 0, 1, 0], count: 16) + (pp["track"] as! [[Double]]); asB["fx"] = Array(repeating: [-20.0, 0, 1, 0], count: 3) + (pp["fx"] as! [[Double]])
check(GlueMix(stored: asB, unit: "A") == pm, "mix plist: stored as the second of two units (1.2 test versions), it keeps its own strips")
check(GlueMix(stored: nil, unit: "A") == GlueMix() && GlueMix(stored: ["track": "junk"], unit: "A") == GlueMix(), "mix plist: nothing stored, or junk, is the resting mix")
let mm = GlueMixMeters(plist: ["track": Array(repeating: -10.0, count: 16), "peak": [-3.0, -4.0], "lufs": [-14.0, -15.0, -16.0], "gr": [-2.0, 0.0, -1.0]])
check(mm.track[15] == -10 && mm.peak[1] == -4 && mm.integrated == -16 && mm.limiterGr == -1 && mm.fx[0] == -120, "mix meters: the strips and the master")

check((-129...12).filter { FaderLaw.mix.value(forFraction: FaderLaw.mix.fraction(forValue: $0)) != $0 }.isEmpty, "fader: every step of the mix law comes back")
check(FaderLaw.mix.value(forFraction: 0) == 12 && FaderLaw.mix.value(forFraction: 1) == -129 && FaderLaw.mix.fraction(forValue: 0) == FaderLaw.mixUnity, "fader: +6 dB at the top, off at the bottom")

if failures > 0 { print("\(failures) FAILURE(S)"); exit(1) }
print("ALL PASS")
