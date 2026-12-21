// OpenAudio Glue app - the drum phase align's logic: which channel plays which part, what a run reports (the device's 'glal' property,
// driver/src/GlueAlignRun.h), and how it becomes settings. Pure (host-tested).
import Foundation

enum GlueAlignRole: Int {                        // glue::AlignMeter::Part
    case out = 0, bleed, snareTop, snareBottom, room, kick
    static let all: [GlueAlignRole] = [.snareTop, .snareBottom, .bleed, .kick, .room, .out]
    var title: String {
        switch self {
        case .out: return "Not touched"
        case .bleed: return "Overhead / hat"
        case .snareTop: return "Snare top"
        case .snareBottom: return "Snare bottom"
        case .room: return "Room"
        case .kick: return "Kick"
        }
    }
}

enum GlueAlign {
    static let channels = 10                     // user, 2026-12-17: "all drum channels (1 to 10)"

    static func isSnareBottom(_ name: String) -> Bool {
        let n = name.lowercased()
        return n.contains("snare") && (n.contains("bot") || n.contains("btm") || n.contains("under") || n.contains("down"))
    }

    /// The parts the names and sources suggest, for channels 1-10. Sources: GlueOptions.sourceNames.
    static func suggest(names: [String], sources: [Int]) -> [GlueAlignRole] {
        var roles: [GlueAlignRole] = []
        for c in 0..<min(channels, names.count, sources.count) {
            let n = names[c].lowercased()
            if isSnareBottom(n) { roles.append(.snareBottom) }
            else if n.contains("snare") && !roles.contains(.snareTop) { roles.append(.snareTop) }
            else if n.contains("kick") || n.contains("bd") { roles.append(.kick) }
            else if n.contains("room") || sources[c] == 7 { roles.append(.room) }
            else if n.contains("hat") || n.contains("hh") || n.hasPrefix("oh") || n.contains("overhead") || sources[c] == 6 { roles.append(.bleed) }
            else { roles.append(.out) }                                                             // toms and the rest: not touched (user, 2026-12-18)
        }
        if !roles.contains(.snareTop), let s = (0..<roles.count).first(where: { sources[$0] == 5 && roles[$0] == .out }) { roles[s] = .snareTop }
        return roles
    }
}

struct GlueAlignResult: Equatable {
    var lateMs = 0.0, invert = false, match = 0.0, delayMs = 0.0
    var verdict = 0                              // glue::AlignMeter::Verdict: 0 not used, 1 good, 2 weak, 3 too far
}

struct GlueAlignStatus {
    enum State: Int { case idle = 0, listening, done, failed }
    var state = State.idle
    var kickPass = false                         // the second pass: kick hits
    var hits = 0, of = 8
    var level = 0.0, waitMs = 0.0
    var results: [GlueAlignResult] = []

    init() {}
    init(plist p: [String: Any]) {
        func num(_ d: [String: Any], _ k: String) -> Double { return (d[k] as? NSNumber)?.doubleValue ?? 0 }
        state = State(rawValue: Int(num(p, "state"))) ?? .idle
        kickPass = num(p, "pass") == 1
        hits = Int(num(p, "hits")); of = max(1, Int(num(p, "of")))
        level = num(p, "level"); waitMs = num(p, "wait")
        for e in p["channels"] as? [[String: Any]] ?? [] {
            results.append(GlueAlignResult(lateMs: num(e, "late"), invert: num(e, "inv") != 0, match: num(e, "match"), delayMs: num(e, "delay"), verdict: Int(num(e, "verdict"))))
        }
    }
}

extension GlueSettings {
    var isAligned: Bool { return channels.contains { $0.alignMs >= 0 } }                          // something was measured and applied

    /// What a finished run found (the driver combines the passes), switched on. A channel that took no part, or that hardly hears its drum, waits with
    /// the rest and keeps its polarity; the snare bottom is inverted whatever was heard.
    mutating func apply(_ s: GlueAlignStatus, roles: [GlueAlignRole]) {
        waitMs = s.waitMs
        for c in 0..<channels.count {
            channels[c].alignMs = -1
            guard c < roles.count, c < s.results.count, roles[c] != .out else { continue }
            let r = s.results[c]
            if roles[c] == .snareBottom { channels[c].invert = true }
            guard r.verdict == 1 else { continue }
            channels[c].alignMs = r.delayMs
            channels[c].invert = r.invert
        }
        alignOn = true
    }
}
