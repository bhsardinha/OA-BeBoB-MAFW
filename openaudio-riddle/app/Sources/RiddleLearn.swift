// OpenAudio Riddle -- the learn sheet and the test messages (plan RIDDLE_LIBRARY_PLAN_v2 §4, phase L4). No AppKit; tested.
// A row per control of the preset that sends something: control, instrument (the setup's slot), channel, parameter, message, whether the
// parameter is `learn` (the plug-in must MIDI-learn it), and the bytes "Send" emits from Riddle's virtual source ("OpenAudio Riddle"), so the
// plug-in's MIDI Learn can be done without touching the keyboard, or without one at all.
// Messages: manual Appendix B (as RiddleDescribe); channel resolution as the keyboard does it (RiddleSetup.channel). Channel-mode messages
// (120-127: all notes off, reset ...) are never sent.
import Foundation

struct RiddleLearnRow {
    let control: Int
    let controlName: String
    let slot: Int?
    let instrument: String
    let colour: Int?
    let channel: Int?               // 1-16; nil for SysEx-type messages (MMC)
    let parameter: String           // the linked parameter, else Enigma's guess, else ""
    let message: String             // RiddleDescribe.message
    let learn: Bool
    let hint: String                // the parameter's description (an unverified hint, a manual note)
    let bytes: [[UInt8]]            // what Send emits, one MIDI message per entry, in order; empty = nothing to send
}

enum RiddleLearn {
    /// The sheet for one preset: controls that send something, the linked ones first by slot, then the rest in definition order.
    /// `learnOnly` keeps the rows whose parameter is `learn`.
    static func rows(_ p: RiddlePreset, def: RiddleDefinition, catalog: RiddleCatalog, learnOnly: Bool) -> [RiddleLearnRow] {
        let elements = p["controls"] as? [RiddleElement] ?? []
        let slots = RiddleSetup.slots(p)
        var out: [RiddleLearnRow] = []
        for c in def.controls.indices {
            let e = c < elements.count ? elements[c] : [:]
            let m = e["MIDICC"] as? Int ?? def.defaultValue("controls", "MIDICC")
            guard m != 255 else { continue }
            var learn = false, hint = "", pname = ""
            if let o = e["origin"] as? Int, let hit = catalog.parameter(origin: o) {
                learn = hit.1.learn; hint = hit.1.desc; pname = hit.1.name
            } else if let g = catalog.parameterName(e, def: def) {
                pname = g.name
            }
            if learnOnly && !learn { continue }
            let s = e["riddle slot"] as? Int
            let slot = s.flatMap { $0 < slots.count ? slots[$0] : nil }
            let ch = RiddleSetup.channel(of: c, in: p, def: def)
            out.append(RiddleLearnRow(control: c, controlName: def.controls[c].name, slot: slot == nil ? nil : s, instrument: slot?.name ?? "",
                                      colour: slot?.colour, channel: ch, parameter: pname,
                                      message: RiddleDescribe.message(e, def: def, names: [:]), learn: learn, hint: hint,
                                      bytes: messages(e, channel: ch, def: def)))
        }
        // linked rows grouped by slot (stable: definition order inside a slot), unlinked last
        return out.enumerated().sorted { a, b in
            let sa = a.element.slot ?? Int.max, sb = b.element.slot ?? Int.max
            return sa != sb ? sa < sb : a.offset < b.offset
        }.map { $0.element }
    }

    /// The test messages for a control: a small movement around the middle for a CC (MIDI Learn takes the controller number from the first
    /// one; the value ends where it started), pitch bend around centre, a note on / off, a program change with its bank, an MMC command.
    static func messages(_ e: RiddleElement, channel ch: Int?, def: RiddleDefinition) -> [[UInt8]] {
        func v(_ f: String) -> Int { return e[f] as? Int ?? def.defaultValue("controls", f) }
        let m = v("MIDICC")
        func b(_ x: Int) -> UInt8 { return UInt8(max(0, min(127, x))) }
        if m == 149 {                                                        // MMC: F0 7F <device> 06 <command> F7; the device id is the channel field
            let dev = v("channel")
            return [[0xF0, 0x7F, b(dev == 0 ? 127 : dev), 0x06, b(v("lsb")), 0xF7]]
        }
        guard let c = ch, (1...16).contains(c) else { return [] }
        let n = UInt8(c - 1)
        func cc(_ num: Int, _ values: [Int]) -> [[UInt8]] { return values.map { [0xB0 | n, b(num), b($0)] } }
        switch m {
        case 0...119: return cc(m, [64, 72, 64])
        case 144: return [[0xE0 | n, 0x00, 0x40], [0xE0 | n, 0x00, 0x48], [0xE0 | n, 0x00, 0x40]]
        case 145:
            var out: [[UInt8]] = []
            let msb = v("msb"), lsb = v("lsb")
            if msb <= 127 { out += cc(0, [msb]) }
            if lsb <= 127 { out += cc(32, [lsb]) }
            return out + [[0xC0 | n, b(v("program"))]]
        case 146: return cc(v("program"), [v("msb"), v("lsb")])          // button: CC on value (data 3), then off value (data 2)
        case 147, 148: return [[0x90 | n, b(v("program")), 100], [0x80 | n, b(v("program")), 0]]
        case 153, 154: return cc(v("program"), [64])
        default: return []                                                // 120-127 channel mode (never), RPN / NRPN, GM2 SysEx, Off
        }
    }

    /// A parameter name short enough for a label on the picture: words abbreviated (whole words only: "Brightness" is not "Bright" + "ness"),
    /// spaces dropped if still too long, cut to `max` characters keeping a trailing number ("Button 1" -> "Btn1", never "Button")
    static func shortLabel(_ name: String, max: Int = 8) -> String {
        let abbreviations: [(String, String)] = [
            ("sustain pedal", "Sus"), ("soft pedal", "Soft"), ("pitch bend", "PB"), ("fast forward", "FFwd"), ("master volume", "Mst Vol"),
            ("volume", "Vol"), ("cutoff", "Cut"), ("resonance", "Res"), ("attack", "Att"), ("decay", "Dec"), ("sustain", "Sus"),
            ("release", "Rel"), ("expression", "Expr"), ("modulation", "Mod"), ("dynamics", "Dyn"), ("vibrato", "Vib"), ("envelope", "Env"),
            ("filter", "Flt"), ("amount", "Amt"), ("reverb", "Rev"), ("chorus", "Cho"), ("delay", "Dly"), ("macro", "M"), ("drawbar", "DB"),
            ("master", "Mst"), ("aftertouch", "AT"), ("portamento", "Porta"), ("frequency", "Freq"), ("oscillator", "Osc"), ("level", "Lvl"),
            ("brightness", "Bright"), ("timbre", "Timb"), ("sostenuto", "Sost"), ("button", "Btn"), ("fader", "Fdr"), ("joystick", "Joy"),
            ("right", "R"), ("left", "L"), ("down", "Dn"), ("rewind", "Rew"), ("record", "Rec")]
        var s = name.trimmingCharacters(in: .whitespaces)
        for (long, short) in abbreviations {
            guard let re = try? NSRegularExpression(pattern: "\\b" + NSRegularExpression.escapedPattern(for: long) + "\\b", options: [.caseInsensitive]) else { continue }
            s = re.stringByReplacingMatches(in: s, options: [], range: NSRange(location: 0, length: (s as NSString).length), withTemplate: short)
        }
        while s.contains("  ") { s = s.replacingOccurrences(of: "  ", with: " ") }
        if s.count <= max { return s }
        let joined = s.replacingOccurrences(of: " ", with: "")
        if joined.count <= max { return joined }
        let digits = String(joined.reversed().prefix { $0 >= "0" && $0 <= "9" }.reversed())
        if !digits.isEmpty && digits.count < max { return String(joined.prefix(max - digits.count)) + digits }
        return String(joined.prefix(max))
    }
}
