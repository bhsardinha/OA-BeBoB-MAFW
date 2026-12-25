// OpenAudio Glue app - the stereo mix: the SUMMING and MASTER screens' settings (dsp/GlueMix.h MixSettings). One mix per
// unit: its 16 inputs and three FX returns. Pure logic (host-tested).
import Foundation

struct GlueMixStrip: Equatable {
    var level = 0                              // half-dB steps, +12 (+6 dB) ... -129 (the bottom is off), FaderLaw.mix
    var pan = 0                                // -100 (left) ... 100 (right); an FX return's balance
    var mute = false, solo = false
    var levelText: String { return level <= -129 ? "-\u{221E}" : String(format: level > 0 ? "+%.1f" : "%.1f", Double(level) / 2) }
    var panText: String { return pan == 0 ? "C" : (pan < 0 ? "L\(-pan)" : "R\(pan)") }
}

/// The master section's values by name; every control reads and writes one of them.
enum GlueMasterKey: String {
    case input, width, output, mono
    case desk, variMu, tape, ips
    case threshold, ratio, attack, release, keyFilter, blend
    case compMode, apiThreshold, apiRatio, apiAttack, apiRelease, apiKnee, apiTilt, apiType, apiLink, apiDrive     // the compressor's API mode: its own settings
    case limiter, limitThreshold, ceiling, limitRelease
}

struct GlueMix: Equatable {
    static let tracks = 16, returns = 3
    var track = Array(repeating: GlueMixStrip(), count: GlueMix.tracks)
    var fx = Array(repeating: GlueMixStrip(), count: GlueMix.returns)
    var bands = GlueChannel().bands
    var highpass = 0, lowpass = 0
    private var values: [String: Double] = [:]

    subscript(_ k: GlueMasterKey) -> Double {
        get { return values[k.rawValue] ?? GlueMix.rest(k) }
        set { if newValue == GlueMix.rest(k) { values[k.rawValue] = nil } else { values[k.rawValue] = newValue } }
    }
    static func rest(_ k: GlueMasterKey) -> Double {
        switch k {
        case .width, .blend: return 100
        case .ips: return 30
        case .attack, .release: return 4       // 10 ms, Auto
        case .apiRatio, .apiAttack: return 3   // 4:1, 1 ms
        case .apiKnee: return 1                // Med
        case .apiRelease, .apiLink, .apiDrive: return 6        // 0.5 s, 100 %, 6 dB
        case .ceiling: return -0.1
        default: return 0
        }
    }

    // the SSL G's steps (kMixComp... in GlueMix.h)
    static let ratios = ["2:1", "4:1", "10:1"], attacks = ["0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms"]
    static let releases = ["0.1 s", "0.3 s", "0.6 s", "1.2 s", "Auto"], keyFilters = ["Off", "60 Hz", "90 Hz", "120 Hz", "150 Hz"]
    // the API mode's (kApi... in GlueBusComp.h)
    static let modes = ["SSL", "API"], apiRatios = ["1.5:1", "2:1", "3:1", "4:1", "6:1", "10:1", "\u{221E}:1"], apiAttacks = ["0.03 ms", "0.1 ms", "0.3 ms", "1 ms", "3 ms", "10 ms", "30 ms"]
    static let apiReleases = ["0.05 s", "0.1 s", "0.15 s", "0.2 s", "0.3 s", "0.4 s", "0.5 s", "0.7 s", "1 s", "1.5 s", "2 s", "3 s"]
    static let apiLinks = ["Off", "50 %", "60 %", "70 %", "80 %", "90 %", "100 %"], apiKnees = ["Hard", "Med", "Soft"], apiTilts = ["Off", "Med", "Loud"], apiTypes = ["New", "Old"]
    static let limitReleases: [Double] = [0, 10, 20, 50, 100, 200, 500, 1000]               // ms; 0: Auto

    var soloed: Bool { return track.contains { $0.solo } }
    /// Heard in the mix: a solo silences the other tracks, not the FX returns.
    func isHeard(track i: Int) -> Bool { return !track[i].mute && (!soloed || track[i].solo) }

    /// Where a name says a source sits: "... L" and "... R" are the sides of a pair, everything else the middle.
    static func pan(forName n: String) -> Int {
        let last = n.split(separator: " ").last.map(String.init)?.uppercased()
        return last == "L" ? -100 : (last == "R" ? 100 : 0)
    }
}

// MARK: - the driver's format (driver/src/GlueMixPlist.h)

extension GlueMix {
    static let keys: [GlueMasterKey] = [.input, .width, .output, .mono, .desk, .variMu, .tape, .ips, .threshold, .ratio, .attack, .release, .keyFilter, .blend,
                                        .compMode, .apiThreshold, .apiRatio, .apiAttack, .apiRelease, .apiKnee, .apiTilt, .apiType, .apiLink, .apiDrive,
                                        .limiter, .limitThreshold, .ceiling, .limitRelease]

    /// The format has room for two units ("units": their GUIDs, A first); this one goes in alone, as A. Every value is sent, resting ones too: the driver keeps what is missing.
    func plist(unit: String) -> [String: Any] {
        func strips(_ l: [GlueMixStrip]) -> [[Double]] { return l.map { [Double($0.level) / 2, Double($0.pan), $0.mute ? 1 : 0, $0.solo ? 1 : 0] } }
        var m: [String: Double] = [:]
        for k in GlueMix.keys { m[k.rawValue] = self[k] }
        var eq: [Double] = []
        for b in bands { eq += [b.freq, b.gain] }
        return ["version": 1, "units": [unit], "track": strips(track), "fx": strips(fx), "eq": eq, "hp": highpass, "lp": lowpass, "master": m]
    }

    /// From what the unit has stored; a 1.2 test version may have stored it as the second of two.
    init(stored: [String: Any]?, unit: String) {
        self.init()
        func strips(_ v: Any?) -> [GlueMixStrip] {
            return (v as? [[NSNumber]] ?? []).map { r in
                var s = GlueMixStrip()
                guard r.count >= 4 else { return s }
                s.level = max(-129, min(FaderLaw.mixTop, Int((r[0].doubleValue * 2).rounded()))); s.pan = max(-100, min(100, r[1].intValue))
                s.mute = r[2].boolValue; s.solo = r[3].boolValue
                return s
            }
        }
        guard let p = stored else { return }
        let was = min(1, (p["units"] as? [String])?.index(of: unit) ?? 0), t = strips(p["track"]), x = strips(p["fx"])
        for i in 0..<GlueMix.tracks where was * GlueMix.tracks + i < t.count { track[i] = t[was * GlueMix.tracks + i] }
        for i in 0..<GlueMix.returns where was * GlueMix.returns + i < x.count { fx[i] = x[was * GlueMix.returns + i] }
        if let eq = p["eq"] as? [NSNumber], eq.count >= 2 * bands.count { for b in 0..<bands.count { bands[b] = GlueBand(freq: eq[2 * b].doubleValue, gain: eq[2 * b + 1].doubleValue) } }
        highpass = max(0, min(3, (p["hp"] as? NSNumber)?.intValue ?? 0)); lowpass = max(0, min(3, (p["lp"] as? NSNumber)?.intValue ?? 0))
        if let m = p["master"] as? [String: NSNumber] { for k in GlueMix.keys { if let v = m[k.rawValue] { self[k] = v.doubleValue } } }
    }
}

extension GlueMixMeters {
    init(plist p: [String: Any]?) {
        self.init()
        func f(_ p: [String: Any]?, _ k: String, _ n: Int) -> [Float]? { guard let a = p?[k] as? [NSNumber], a.count >= n else { return nil }; return a.map { $0.floatValue } }
        if let t = f(p, "track", GlueMix.tracks) { track = Array(t.prefix(GlueMix.tracks)) }
        if let x = f(p, "fx", GlueMix.returns) { fx = Array(x.prefix(GlueMix.returns)) }
        peak = f(p, "peak", 2) ?? peak; truePeak = f(p, "tp", 2) ?? truePeak; rms = f(p, "rms", 2) ?? rms; k12 = f(p, "k12", 2) ?? k12
        if let l = f(p, "lufs", 3) { momentary = l[0]; shortTerm = l[1]; integrated = l[2] }
        if let s = f(p, "stereo", 2) { correlation = s[0]; crest = s[1] }
        if let g = f(p, "gr", 3) { compGr = g[0]; variMuGr = g[1]; limiterGr = g[2] }
    }
}

/// One knob of the master section: its range in steps, and its value as text.
struct GlueMasterKnob {
    let key: GlueMasterKey, name: String
    let steps: Int, bipolar: Bool
    let value: (Int) -> Double, step: (Double) -> Int, text: (Double) -> String

    static func linear(_ key: GlueMasterKey, _ name: String, _ lo: Double, _ hi: Double, _ by: Double, bipolar: Bool = false, _ text: @escaping (Double) -> String) -> GlueMasterKnob {
        return GlueMasterKnob(key: key, name: name, steps: Int(((hi - lo) / by).rounded()), bipolar: bipolar,
                              value: { ((lo + Double($0) * by) * 1000).rounded() / 1000 }, step: { Int((($0 - lo) / by).rounded()) }, text: text)
    }
    static func list(_ key: GlueMasterKey, _ name: String, _ items: [String]) -> GlueMasterKnob {
        return GlueMasterKnob(key: key, name: name, steps: items.count - 1, bipolar: false, value: { Double($0) }, step: { Int($0) },
                              text: { items[Swift.min(Swift.max(Int($0), 0), items.count - 1)] })
    }
    static func db(_ v: Double) -> String { return v == 0 ? "0 dB" : String(format: "%+.1f dB", v) }

    static let input = linear(.input, "Input", -12, 12, 0.5, bipolar: true, db)
    static let width = linear(.width, "Width", 0, 150, 1) { String(format: "%.0f %%", $0) }
    static let output = linear(.output, "Output", -18, 6, 0.5, db)
    static let comp = [
        linear(.threshold, "Threshold", -40, 0, 0.5) { $0 == 0 ? "Off" : db($0) },
        list(.ratio, "Ratio", GlueMix.ratios), list(.attack, "Attack", GlueMix.attacks), list(.release, "Release", GlueMix.releases),
        list(.keyFilter, "SC filter", GlueMix.keyFilters), linear(.blend, "Mix", 0, 100, 1) { String(format: "%.0f %%", $0) },
    ]
    static let api = [
        linear(.apiThreshold, "Threshold", -40, 0, 0.5) { $0 == 0 ? "Off" : db($0) },
        list(.apiRatio, "Ratio", GlueMix.apiRatios), list(.apiAttack, "Attack", GlueMix.apiAttacks), list(.apiRelease, "Release", GlueMix.apiReleases),
        list(.apiLink, "Link", GlueMix.apiLinks), linear(.apiDrive, "Drive", 0, 18, 1) { $0 == 0 ? "Off" : String(format: "%.0f dB", $0) },
        linear(.blend, "Mix", 0, 100, 1) { String(format: "%.0f %%", $0) },
    ]
    static let limiter = [
        linear(.limitThreshold, "Threshold", -20, 0, 0.1, db),
        linear(.ceiling, "Ceiling", -3, -0.1, 0.1) { String(format: "%.1f dB", $0) },
        GlueMasterKnob(key: .limitRelease, name: "Release", steps: GlueMix.limitReleases.count - 1, bipolar: false, value: { GlueMix.limitReleases[$0] },
                       step: { v in GlueMix.limitReleases.index(of: v) ?? 0 }, text: { $0 == 0 ? "Auto" : String(format: "%.0f ms", $0) }),
    ]
}

/// What the master's meters show (dsp/GlueMaster.h MeterReading); -120 = silence.
struct GlueMixMeters {
    var track = [Float](repeating: -120, count: GlueMix.tracks), fx = [Float](repeating: -120, count: GlueMix.returns)       // peaks after the fader, dBFS
    var peak: [Float] = [-120, -120], truePeak: [Float] = [-120, -120], rms: [Float] = [-120, -120], k12: [Float] = [-120, -120]
    var momentary: Float = -120, shortTerm: Float = -120, integrated: Float = -120
    var correlation: Float = 0, crest: Float = 0
    var compGr: Float = 0, variMuGr: Float = 0, limiterGr: Float = 0
}
