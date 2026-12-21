// OpenAudio Glue app - the settings model: the same plist the driver reads and writes as the Glue device's 'glst' property
// (openaudio-glue/driver/src/GlueSettings.h). Option names and counts mirror dsp/Glue.h and dsp/GlueComp.h. Pure logic (host-tested).
import Foundation

enum GlueOptions {
    static let stageNames = ["Transformer", "Tube", "Desk", "Tape"]
    static let levelNames = ["Off", "Soft", "Medium", "High", "Full"]                          // glue::Level
    static let deskNames = ["Off", "Neve M", "Neve H", "API M", "API H", "SSL M", "SSL H"]     // glue::DeskOption
    static let deskLongNames = ["Off", "Neve Medium", "Neve High", "API Medium", "API High", "SSL Medium", "SSL High"]
    static let sourceNames = ["General", "Kick & Toms", "Vocals", "Dst Guitars", "Bass", "Snare", "Overheads", "Rooms"]      // glue::CompSource
    static let sourceOrder = [0, 1, 5, 6, 7, 4, 3, 2]                                           // in the menu: the kit together
    static let deskStage = 2
    static func options(_ stage: Int) -> [String] { return stage == deskStage ? deskNames : levelNames }
    static let maxChannels = 32                                                                  // kGlueTapMaxChannels
    static let thresholdRange: ClosedRange<Double> = -40...0                                    // CompDesign::kMinThresholdDb .. off
    static let outputRange: ClosedRange<Double> = -12...0                                       // kOutputMinDb
    static let outputDefault = 0.0                                                               // kOutputDefaultDb
    static let sendRange: ClosedRange<Double> = -48...6                                         // kSendOffDb (off) .. kSendMaxDb
    static let sendFirst = -12.0                                                                 // kSendFirstDb
}

/// One FX send (user, 2026-12-17): off to start with; switched on it comes up at -12 dB the first time and at its last level after that.
/// All the way down is off too. `level` keeps the last level while the send is off.
struct GlueSend: Equatable {
    var level = GlueOptions.sendFirst
    var on = false
    /// What the knob shows: the bottom while off.
    var shown: Double { return on ? level : GlueOptions.sendRange.lowerBound }
    mutating func toggle() { on = !on }
    /// A turn of the knob to `db`. `start` is the level when the hand took the knob: what a turn to the bottom leaves to come back to.
    mutating func turn(to db: Double, from start: Double) {
        let v = (Swift.min(db, GlueOptions.sendRange.upperBound) * 2).rounded() / 2          // 0.5 dB steps
        on = v > GlueOptions.sendRange.lowerBound
        level = on ? v : start
    }
    var text: String { return on ? String(format: "%.1f", level) : "Off" }
}

/// One parameter of an FX bus, as dsp/GlueFX.cpp's table has it. Knobs turn 0...1; `log` ones in equal ratios.
struct GlueFxParam {
    let name: String, unit: String
    let min: Double, max: Double, def: Double
    let log: Bool
    init(_ name: String, _ unit: String, _ min: Double, _ max: Double, _ def: Double, log: Bool = false) {
        self.name = name; self.unit = unit; self.min = min; self.max = max; self.def = def; self.log = log
    }
    func position(_ v: Double) -> Double {
        let c = Swift.min(Swift.max(v, min), max)
        return log ? Foundation.log(c / min) / Foundation.log(max / min) : (c - min) / (max - min)
    }
    func value(_ position: Double) -> Double {
        let t = Swift.min(Swift.max(position, 0), 1)
        let v = log ? min * pow(max / min, t) : min + (max - min) * t
        let steps = unit == "s" ? 20.0 : 1.0                      // per unit: values a hand can set again
        return Swift.min(Swift.max((v * steps).rounded() / steps, min), max)
    }
    func text(_ v: Double) -> String {
        return unit == "s" ? String(format: "%.2f s", v) : String(format: "%.0f ", v) + unit
    }
}

enum GlueFx {
    static let names = ["Plate", "Echo", "Room"]                                                // glue::FxKind
    static let params: [[GlueFxParam]] = [
        [GlueFxParam("Decay", "s", 0.8, 6, 2, log: true), GlueFxParam("Pre-delay", "ms", 0, 200, 10),
         GlueFxParam("Low Cut", "Hz", 120, 600, 120, log: true), GlueFxParam("Tone", "%", 0, 100, 60)],
        [GlueFxParam("Time", "ms", 80, 800, 350, log: true), GlueFxParam("Repeats", "%", 0, 100, 35),
         GlueFxParam("Tone", "%", 0, 100, 55), GlueFxParam("Wobble", "%", 0, 100, 25)],
        [GlueFxParam("Size", "%", 40, 100, 80), GlueFxParam("Decay", "s", 0.2, 2.5, 0.6, log: true),
         GlueFxParam("Tone", "%", 0, 100, 60), GlueFxParam("Distance", "%", 0, 100, 35)],
    ]
    static let defaults: [[Double]] = params.map { $0.map { $0.def } }
}

struct GlueBand: Equatable {
    var freq: Double
    var gain: Double
}

struct GlueChannel: Equatable {
    var on = true
    var threshold = 0.0                        // dB, 0 = compressor off
    var source = 0
    var bands: [GlueBand] = GlueEQMath.ranges.map { GlueBand(freq: $0.defaultHz, gain: 0) }
    var link = false                           // on channel 1, 3, 5 ...: the next channel follows this one (stereo link)
    var invert = false                         // polarity; the snare bottom's is on by default (GlueAlign.isSnareBottom)
    var alignMs = -1.0                         // this channel's delay while the phase align is on; -1: it waits with the rest
    var highpass = 0, lowpass = 0              // the EQ's filters: positions of GlueEQMath.filterHz, 0 = Off
    var sends = Array(repeating: GlueSend(), count: 3)      // to each FX bus (GlueFx.names)
    var echoLofi = true                        // the Echo send through 4 kHz (right-click its knob for full range)
}

struct GlueSettings: Equatable {
    var bypass = false
    var stages = [0, 0, 0, 0]
    var drive = 0.0                            // dB, 0...18: the global Drive (more into every colour stage, level-compensated)
    var alignOn = false                        // the drum phase align (GlueAlignModel.swift)
    var waitMs = 0.0                           // what every channel waits for it, on or off
    var output = GlueOptions.outputDefault     // dB, -12...0: how loud the result lands in the DAW (every channel, after the last stage)
    var fx = GlueFx.defaults                   // per bus, its four parameters in their own units
    var channels: [GlueChannel] = Array(repeating: GlueChannel(), count: GlueOptions.maxChannels)

    init() {}

    /// Merge a plist from the driver (missing keys keep the defaults), as SettingsFromPlist does.
    init(plist: [String: Any]) {
        if let b = plist["bypass"] as? NSNumber { bypass = b.doubleValue != 0 }
        if let d = plist["drive"] as? NSNumber { drive = min(max(d.doubleValue, 0), 18) }
        if let v = plist["align"] as? NSNumber { alignOn = v.doubleValue != 0 }
        if let v = plist["wait"] as? NSNumber { waitMs = min(max(v.doubleValue, 0), 10) }
        if let v = plist["out"] as? NSNumber { output = min(max(v.doubleValue, GlueOptions.outputRange.lowerBound), GlueOptions.outputRange.upperBound) }
        if let list = plist["fx"] as? [[NSNumber]] {
            for (k, values) in list.enumerated() where k < fx.count {
                for (i, v) in values.enumerated() where i < fx[k].count {
                    let p = GlueFx.params[k][i]
                    fx[k][i] = min(max(v.doubleValue, p.min), p.max)
                }
            }
        }
        if let st = plist["stages"] as? [NSNumber] {
            for (k, n) in st.enumerated() where k < 4 {
                let o = n.intValue
                stages[k] = (o >= 0 && o < GlueOptions.options(k).count) ? o : 0
            }
        }
        let version = (plist["version"] as? NSNumber)?.intValue ?? 2                     // 1: before the eight sources; its 5 was Synth, now General
        if let ch = plist["channels"] as? [[String: Any]] {
            for (c, e) in ch.enumerated() where c < GlueOptions.maxChannels {
                var g = channels[c]
                if let v = e["on"] as? NSNumber { g.on = v.doubleValue != 0 }
                if let v = e["link"] as? NSNumber { g.link = v.doubleValue != 0 && c % 2 == 0 }
                if let v = e["thr"] as? NSNumber { g.threshold = min(0, v.doubleValue) }
                if let v = e["src"] as? NSNumber { let s = v.intValue; g.source = (s >= 0 && s < (version < 2 ? 5 : GlueOptions.sourceNames.count)) ? s : 0 }
                if let v = e["inv"] as? NSNumber { g.invert = v.doubleValue != 0 }
                if let v = e["al"] as? NSNumber { g.alignMs = v.doubleValue >= 0 ? min(v.doubleValue, 45) : -1 }
                if let v = e["hp"] as? NSNumber { g.highpass = (0..<GlueEQMath.filterPositions).contains(v.intValue) ? v.intValue : 0 }
                if let v = e["lp"] as? NSNumber { g.lowpass = (0..<GlueEQMath.filterPositions).contains(v.intValue) ? v.intValue : 0 }
                if let list = e["send"] as? [NSNumber] {
                    for (k, v) in list.enumerated() where k < g.sends.count {
                        let db = min(v.doubleValue, GlueOptions.sendRange.upperBound)
                        g.sends[k].level = db > GlueOptions.sendRange.lowerBound ? db : GlueOptions.sendFirst
                    }
                }
                if let v = e["lofi"] as? NSNumber { g.echoLofi = v.doubleValue != 0 }
                if let v = e["to"] as? NSNumber { for k in 0..<g.sends.count { g.sends[k].on = (0...7).contains(v.intValue) && v.intValue & (1 << k) != 0 } }
                if let eq = e["eq"] as? [NSNumber] {
                    for b in 0..<4 {
                        if 2 * b < eq.count { g.bands[b].freq = eq[2 * b].doubleValue }
                        if 2 * b + 1 < eq.count { g.bands[b].gain = eq[2 * b + 1].doubleValue }
                    }
                }
                channels[c] = g
            }
        }
    }

    /// The plist for the first `count` channels, as SettingsToPlist writes it.
    func plist(channels count: Int) -> [String: Any] {
        var list: [[String: Any]] = []
        for c in 0..<min(count, channels.count) {
            let g = channels[c]
            var eq: [Double] = []
            for b in g.bands { eq.append(b.freq); eq.append(b.gain) }
            list.append(["on": g.on ? 1 : 0, "thr": g.threshold, "src": g.source, "eq": eq, "link": g.link ? 1 : 0,
                         "inv": g.invert ? 1 : 0, "al": g.alignMs, "hp": g.highpass, "lp": g.lowpass, "send": g.sends.map { $0.level },
                         "to": g.sends.enumerated().reduce(0) { $0 + ($1.element.on ? 1 << $1.offset : 0) }, "lofi": g.echoLofi ? 1 : 0])
        }
        return ["version": 2, "bypass": bypass ? 1 : 0, "stages": stages, "drive": drive, "out": output, "align": alignOn ? 1 : 0, "wait": waitMs, "fx": fx, "channels": list]
    }
}

/// Routing shown on a card: the channel's number in its Glue device and, with the Dual Glue aggregate, its number there. Each Glue device is
/// its inputs and then its six FX returns, so unit B's channels follow all of unit A's, and the plain inputs follow every Glue channel.
enum GlueRouting {
    static func dualInput(unitIndex: Int, channel: Int, channelsA: Int) -> Int {
        return (unitIndex == 0 ? 0 : channelsA) + channel + 1
    }
    static func rawCopyInput(unitIndex: Int, channel: Int, channelsA: Int, channelsB: Int, inputsA: Int) -> Int {
        return channelsA + channelsB + (unitIndex == 0 ? 0 : inputsA) + channel + 1
    }
}

// MARK: - stereo link

extension GlueSettings {
    /// Channel c follows c - 1 (c odd, 0-based) when c - 1 is linked.
    func isFollower(_ c: Int) -> Bool { return c % 2 == 1 && c > 0 && channels[c - 1].link }

    /// After a change to channel c: a linked leader's settings are copied to its follower (the driver does the same).
    mutating func propagateLink(from c: Int) {
        guard c % 2 == 0, c + 1 < channels.count, channels[c].link else { return }
        var f = channels[c]
        f.link = false
        f.invert = channels[c + 1].invert; f.alignMs = channels[c + 1].alignMs          // each microphone's own
        channels[c + 1] = f
    }
}

// MARK: - name templates (user, 2026-10-28)

struct GlueTemplateEntry {
    let name: String
    let source: Int                // GlueOptions.sourceNames: 0 General, 1 Kick & Toms, 2 Vocals, 3 Dst Guitars, 4 Bass, 5 Snare, 6 Overheads, 7 Rooms
    let on: Bool
    let link: Bool                 // on the first of a stereo pair (channel 1, 3, 5 ...)
    init(_ name: String, _ source: Int, link: Bool = false, on: Bool = true) { self.name = name; self.source = source; self.on = on; self.link = link }
}

enum GlueTemplates {
    // One unit, 16 inputs (user): the kit on the 8 analog inputs, then 2 bass, 3 guitars and 3 vocals.
    static let band16: [GlueTemplateEntry] = [
        GlueTemplateEntry("Kick", 1), GlueTemplateEntry("Snare Top", 5), GlueTemplateEntry("Snare Bottom", 5), GlueTemplateEntry("Hi-Hat", 6),
        GlueTemplateEntry("Tom 1", 1), GlueTemplateEntry("Floor Tom", 1), GlueTemplateEntry("OH L", 6, link: true), GlueTemplateEntry("OH R", 6),
        GlueTemplateEntry("Bass DI", 4, link: true), GlueTemplateEntry("Bass Amp", 4),
        GlueTemplateEntry("Guitar L", 3, link: true), GlueTemplateEntry("Guitar R", 3), GlueTemplateEntry("Guitar Lead", 3),
        GlueTemplateEntry("Lead Vocal", 2), GlueTemplateEntry("Backing Vocal 1", 2, link: true), GlueTemplateEntry("Backing Vocal 2", 2),
    ]
    // Dual, 32 inputs: the 16 most important sources on the 16 analog inputs (A 1-8: the kit close mics; B 1-8: overheads, bass,
    // guitars, lead and first backing vocal), the rest on the ADAT inputs (A 9-16, B 9-16).
    static let dualA: [GlueTemplateEntry] = [
        GlueTemplateEntry("Kick In", 1, link: true), GlueTemplateEntry("Kick Out", 1), GlueTemplateEntry("Snare Top", 5, link: true), GlueTemplateEntry("Snare Bottom", 5),
        GlueTemplateEntry("Hi-Hat", 6), GlueTemplateEntry("Tom 1", 1), GlueTemplateEntry("Tom 2", 1), GlueTemplateEntry("Floor Tom", 1),
        GlueTemplateEntry("Room L", 7, link: true), GlueTemplateEntry("Room R", 7), GlueTemplateEntry("Ride", 6), GlueTemplateEntry("Guitar 3", 3),
        GlueTemplateEntry("Acoustic L", 0, link: true), GlueTemplateEntry("Acoustic R", 0),
        GlueTemplateEntry("Backing Vocal 2", 2, link: true), GlueTemplateEntry("Backing Vocal 3", 2),
    ]
    static let dualB: [GlueTemplateEntry] = [
        GlueTemplateEntry("OH L", 6, link: true), GlueTemplateEntry("OH R", 6), GlueTemplateEntry("Bass DI", 4, link: true), GlueTemplateEntry("Bass Amp", 4),
        GlueTemplateEntry("Guitar 1", 3, link: true), GlueTemplateEntry("Guitar 2", 3), GlueTemplateEntry("Lead Vocal", 2), GlueTemplateEntry("Backing Vocal 1", 2),
        GlueTemplateEntry("Keys L", 0, link: true), GlueTemplateEntry("Keys R", 0), GlueTemplateEntry("Synth L", 0, link: true), GlueTemplateEntry("Synth R", 0),
        GlueTemplateEntry("Percussion", 5), GlueTemplateEntry("Lead Vocal Double", 2),
        GlueTemplateEntry("Click", 0, on: false), GlueTemplateEntry("Talkback", 0, on: false),
    ]

    /// Applies names (returned) and, with `settings`, the sources, on/off and stereo links to `s` (thresholds and EQ are kept).
    static func apply(_ t: [GlueTemplateEntry], to s: inout GlueSettings, channels: Int, settings: Bool) -> [String] {
        var names: [String] = []
        for c in 0..<min(channels, t.count) {
            names.append(t[c].name)
            if settings {
                s.channels[c].source = t[c].source
                s.channels[c].on = t[c].on
                s.channels[c].link = c % 2 == 0 && t[c].link
            }
            if GlueAlign.isSnareBottom(t[c].name) { s.channels[c].invert = true }       // always, also when only the names are set
        }
        if settings { for c in stride(from: 0, to: channels, by: 2) { s.propagateLink(from: c) } }
        return names
    }
}
