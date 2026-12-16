// OpenAudio Riddle -- places an instrument's parameters on the Ozonic by what each control is good at (user, 2026-12-15: "the presets must
// make intelligent use of the available buttons, faders and joystick positions, with pertinent functions on the hardware").
//   faders (9)   levels and envelopes: dynamics / expression / vibrato (orchestral), drawbars 1-9 (organ), ADSR, volumes, mixes, sends
//   knobs (8)    tone: cutoff, resonance, env amount, drive, LFO, glide, FX mix, reverb / delay / chorus, macros, tune
//   joystick     only an instrument's real XY parameters (vector / XY pad / X-Y axis): X on Joystick R, Y on Joystick Up, and those
//                parameters nowhere else; no XY parameters = joystick left free (user, 2026-12-15: "the joystick only makes sense for XY
//                parameters that don't conflict")
//   buttons (9)  switches: articulation, legato, rotary speed, percussion, vibrato-chorus, sostenuto, soft, preset prev / next, notes
//   wheel / strip / pedals: mod wheel = dynamics or modulation, aftertouch strip = vibrato, expression pedal, sustain pedal
// Fixed-CC parameters come before learn ones (they work without MIDI Learn). Unknown roles are classed by their words.
import Foundation

enum RiddleAutoLayout {
    enum Kind { case fader, knob, button }

    static let faderOrder: [String] = ["dynamics", "expression", "vibrato"] + (1...9).map { "drawbar\($0)" } + ["attack", "decay", "sustain", "release"]
    /// after every other fader-class parameter (so envelopes stay together): output and sends
    static let faderLast: [String] = ["volume", "mic-mix", "reverb", "delay", "chorus", "pan"]
    static let knobOrder: [String] = ["cutoff", "resonance", "env-amount", "drive", "lfo-rate", "lfo-amount", "glide", "fx-mix",
        "timbre", "tone", "macro1", "macro2", "macro3", "macro4", "macro5", "macro6", "macro7", "macro8", "reverb", "delay", "chorus",
        "phaser", "tremolo-rate", "tremolo-depth", "tune", "key-follow", "lfo-delay", "lid", "hammer", "release", "mic-mix"]
    static let buttonOrder: [String] = ["articulation", "legato", "rotary-speed", "percussion", "vibrato-chorus", "sostenuto", "soft",
        "sustain-button", "preset-prev", "preset-next", "lfo-wave"]
    /// An XY parameter's axis: roles x-axis / y-axis (or x / y, vector-x / -y, xy-x / -y), or names such as "Vector X", "X Axis", "XY Pad Y"
    static func axis(_ p: RiddleParameter) -> Character? {
        let r = p.role.lowercased()
        if ["x-axis", "x", "vector-x", "xy-x", "joystick-x"].contains(r) { return "x" }
        if ["y-axis", "y", "vector-y", "xy-y", "joystick-y"].contains(r) { return "y" }
        let n = " " + p.name.lowercased().replacingOccurrences(of: "-", with: " ") + " "
        // Omnisphere's Orb is its 2-D controller (angle / radius)
        for (k, words) in [("x", [" x axis ", " vector x ", " xy x ", " xy pad x ", " joystick x ", " x position ", " morph x ", " orb angle "]),
                           ("y", [" y axis ", " vector y ", " xy y ", " xy pad y ", " joystick y ", " y position ", " morph y ", " orb radius "])] as [(Character, [String])] {
            if words.contains(where: { n.contains($0) }) { return k }
        }
        return nil
    }

    /// The mod wheel itself (not a "mod wheel amount / depth" setting): a fixed CC1 that is not orchestral dynamics, role "modulation",
    /// or a name such as "Mod Wheel", "ModWheel", "Modulation Wheel", "Wheel" (wheels audit, user 2026-12-15)
    static func isModWheel(_ p: RiddleParameter) -> Bool {
        if isPitchBend(p) || isPressure(p) { return false }
        let n = p.name.lowercased()
        if ["amount", "depth", "sens", "range", "intensity", "lfo", "target", "->"].contains(where: { n.contains($0) }) && p.fields["MIDICC"] != 1 { return false }
        if !p.learn && p.fields["MIDICC"] == 1 && p.role != "dynamics" { return true }
        if p.role == "modulation" { return true }
        return ["mod wheel", "modwheel", "modulation wheel", "modw wheel"].contains(where: { n.contains($0) }) || n == "wheel" || n.hasPrefix("wheel ")
    }
    static func isPitchBend(_ p: RiddleParameter) -> Bool {
        return (!p.learn && p.fields["MIDICC"] == 144) || ["pitch-bend", "pitchbend"].contains(p.role) || p.name.lowercased().contains("pitch bend")
    }
    static func isPressure(_ p: RiddleParameter) -> Bool { return (!p.learn && p.fields["MIDICC"] == 131) || p.role == "aftertouch" }
    /// a breath controller is a performance source: the expression pedal only
    static func isBreath(_ p: RiddleParameter) -> Bool {
        let n = p.name.lowercased()
        return n.contains("breath") || p.role == "breath" || n.contains("foot controller") || n.contains("foot pedal")     // pedal inputs
    }

    /// Pitch bend, pressure and the mod wheel are the wheels' and the strip's: never on a fader, knob, button or the joystick
    static func isPerformance(_ p: RiddleParameter) -> Bool { return isPitchBend(p) || isPressure(p) || isModWheel(p) || isBreath(p) }

    static func kind(_ p: RiddleParameter) -> Kind {
        if p.fields["MIDICC"].map({ $0 >= 145 && $0 <= 154 }) ?? false { return .button }       // program, CC on/off, notes, MMC
        if buttonOrder.contains(p.role) { return .button }
        let words = (p.name + " " + p.role).lowercased()                                    // a switch is a button whatever its role
        if words.contains("drawbar") { return .fader }                                        // drawbars are continuous (pedal drawbars too)
        if ["switch", "on/off", "toggle", "bypass", "trigger", "run/stop", "slow/fast", "fast/slow"].contains(where: { words.contains($0) }) { return .button }
        if p.role.hasPrefix("percussion") && !["volume", "level", "decay"].contains(where: { words.contains($0) }) { return .button }   // percussion on / soft / fast / third
        if words.contains("pedal") && !words.contains("expression") && !words.contains("dry/wet") && !words.contains("noise") { return .button }   // soft / sostenuto pedals
        if faderOrder.contains(p.role) || p.role.hasPrefix("drawbar") { return .fader }
        if knobOrder.contains(p.role) { return .knob }
        let w = (p.name + " " + p.role).lowercased()
        if ["mode", "switch", "on/off", "trigger", "select", "toggle", "bypass", " on", "hold", "latch"].contains(where: { w.contains($0) }) { return .button }
        if ["level", "volume", "mix", "send", "amount", "gain", "attack", "decay", "release", "sustain"].contains(where: { w.contains($0) }) { return .fader }
        return .knob
    }

    /// The instrument's parameters for one control class, in placement order: the class's role order first, then the rest of that class;
    /// fixed-CC parameters before learn ones within each step. Each parameter once.
    static func ordered(_ inst: RiddleInstrument, _ k: Kind, order: [String], last: [String] = [], skip: Set<Int>) -> [Int] {
        let idx = inst.parameters.indices.filter { !skip.contains($0) && !isPerformance(inst.parameters[$0]) && axis(inst.parameters[$0]) == nil && kind(inst.parameters[$0]) == k
            && !["modulation", "sustain-pedal"].contains(inst.parameters[$0].role) }
        var out: [Int] = []
        for role in order {
            let hits = idx.filter { inst.parameters[$0].role == role && !out.contains($0) }.sorted { !inst.parameters[$0].learn && inst.parameters[$1].learn }
            if let h = hits.first { out.append(h) }
        }
        let tail = last.compactMap { role in idx.first { inst.parameters[$0].role == role && !out.contains($0) } }
        let rest = idx.filter { !out.contains($0) && !tail.contains($0) }.sorted { (!inst.parameters[$0].learn ? 0 : 1) < (!inst.parameters[$1].learn ? 0 : 1) }
        return out + rest + tail
    }

    /// Assigns the instrument to the preset's controls (its slot), as above. Returns the controls written.
    @discardableResult
    /// `only`: the parts to fill ("faders", "knobs", "buttons", "joystick", "wheels"; nil = all) — a split / layer gives each instrument its
    /// own rows; `zone`: whose wheels, strip and pedals (the Ozonic's group A controls exist per zone: Z1 / Z2 / Z3)
    static func apply(_ inst: RiddleInstrument, to p: inout RiddlePreset, def: RiddleDefinition, slot s: Int, only: Set<String>? = nil, zone: Int = 0) -> [Int] {
        var written: [Int] = []
        func put(_ pi: Int, _ c: Int) { if RiddleSetup.assign(inst, pi, to: c, in: &p, def: def, slot: s) { written.append(c) } }
        func uses(_ part: String) -> Bool { return only?.contains(part) ?? true }
        func control(_ name: String) -> Int? {
            guard uses("wheels") else { return nil }
            let zoned = name.hasPrefix("Z1 ") ? "Z\(zone + 1) " + name.dropFirst(3) : name
            return def.controls.index { $0.name == zoned }
        }
        // wheels, strip, pedals first: their parameters are taken out of the rows below only when they are the wheel's job
        var onWheels = Set<Int>()
        if let c = control("Z1 Sustain"), let pi = inst.parameter(role: "sustain-pedal") { put(pi, c); onWheels.insert(pi) }
        // the mod wheel: orchestral dynamics when the product puts it there (fixed CC), else the product's own mod wheel message (fixed only:
        // a learn CC on the wheel would replace its CC1)
        if let c = control("Z1 Modulation") {
            if let pi = inst.parameter(role: "dynamics"), !inst.parameters[pi].learn { put(pi, c) }
            else if let pi = inst.parameters.indices.first(where: { isModWheel(inst.parameters[$0]) && !inst.parameters[$0].learn }) { put(pi, c) }
        }
        func firstCC(_ roles: [String]) -> Int? {
            return roles.compactMap { r in inst.parameters.indices.first { inst.parameters[$0].role == r && !isPerformance(inst.parameters[$0]) } }.first
        }
        // every wheel / strip parameter is out of the rows, placed or not
        for i in inst.parameters.indices where isPerformance(inst.parameters[i]) { onWheels.insert(i) }
        // the expression pedal: the parameter named Expression first, then any expression role, then a breath / foot input; not repeated in the rows
        let named = inst.parameters.indices.first { inst.parameters[$0].name.lowercased() == "expression" && !inst.parameters[$0].learn }
        if let c = control("Z1 Expression"), let pi = named ?? firstCC(["expression"]) ?? inst.parameters.indices.first(where: { isBreath(inst.parameters[$0]) && !inst.parameters[$0].learn }) {
            put(pi, c)
            // orchestral practice rides dynamics (CC1) and expression (CC11) on faders as well: only other instruments lose it from the rows
            if inst.parameter(role: "dynamics") == nil { onWheels.insert(pi) }
        }
        // the instrument's own pitch bend / pressure on the wheel and the strip; else vibrato on the strip
        if let c = control("Z1 Pitch Bend"), let pi = inst.parameters.indices.first(where: { !inst.parameters[$0].learn && inst.parameters[$0].fields["MIDICC"] == 144 && inst.parameters[$0].fields["channel"] == nil }) { put(pi, c) }
        if let c = control("Z1 Aftertouch Strip") {
            if let pi = inst.parameters.indices.first(where: { !inst.parameters[$0].learn && inst.parameters[$0].fields["MIDICC"] == 131 }) { put(pi, c) }
            else if let pi = firstCC(["vibrato", "tremolo-depth"]), !isModWheel(inst.parameters[pi]) { put(pi, c) }
        }
        // rows; C9 (the last fader) is the master volume whenever the instrument has one (user, 2026-12-15)
        var faders = uses("faders") ? def.row("faders") : []
        var knobs = uses("knobs") ? def.row("knobs") : []
        let buttons = uses("buttons") ? def.row("buttons") : [], joy = uses("joystick") ? def.row("joystick") : []
        // an organ keeps all nine faders for drawbars: its volume goes on the last knob instead (user, 2026-12-15)
        if RiddleSetup.isOrgan(inst) {
            if let v = RiddleSetup.masterVolume(inst), let last = knobs.last { put(v, last); onWheels.insert(v); knobs.removeLast() }
        } else if let v = RiddleSetup.masterVolume(inst), let last = faders.last {
            put(v, last); onWheels.insert(v); faders.removeLast()
        }
        let fOrder = ordered(inst, .fader, order: faderOrder, last: faderLast, skip: onWheels)
        for (k, pi) in fOrder.prefix(faders.count).enumerated() { put(pi, faders[k]) }
        // knob class, then the fader-class parameters that did not fit on the faders
        // a full set of 8 macro / performance knobs goes 1-8 on the Ozonic's 8 knobs, in order (Wavestate, Massive X, Pigments style)
        let macros = (1...8).compactMap { k in inst.parameters.indices.first { inst.parameters[$0].role == "macro\(k)" && !onWheels.contains($0) } }
        let knobFirst = macros.count == 8 ? macros : []
        // fader-class parameters that did not fit: drawbars first (an organ's further drawbars: lower manual, pedals)
        let overflow = uses("faders") ? Array(fOrder.dropFirst(faders.count)) : fOrder
        let overflowDrawbars = overflow.filter { inst.parameters[$0].role.hasPrefix("drawbar") || inst.parameters[$0].name.lowercased().contains("drawbar") }
        let kOrder = knobFirst + overflowDrawbars + ordered(inst, .knob, order: knobOrder, skip: onWheels.union(knobFirst)) + overflow.filter { !overflowDrawbars.contains($0) }
        for (k, pi) in kOrder.prefix(knobs.count).enumerated() { put(pi, knobs[k]) }
        // free faders take the knob-class parameters that did not fit on the knobs (macros, effects)
        let freeFaders = faders.dropFirst(min(fOrder.count, faders.count))
        for (c, pi) in zip(freeFaders, kOrder.dropFirst(knobs.count)) { put(pi, c) }
        let bOrder = ordered(inst, .button, order: buttonOrder, skip: onWheels)
        for (k, pi) in bOrder.prefix(buttons.count).enumerated() { put(pi, buttons[k]) }
        // joystick: X on R, Y on Up (definition order R, L, Up, Down); XY parameters are kept out of the rows above
        if joy.count >= 3 {
            // an "XY" that is really bend / modulation (the TRITON joystick) belongs to the Ozonic's own wheels, not its joystick
            func realXY(_ i: Int) -> Bool {
                let p = inst.parameters[i], n = p.name.lowercased()
                return !isPerformance(p) && !n.contains("bend") && !n.contains("modulation")
            }
            if let x = inst.parameters.indices.first(where: { axis(inst.parameters[$0]) == "x" && realXY($0) }) { put(x, joy[0]) }
            if let y = inst.parameters.indices.first(where: { axis(inst.parameters[$0]) == "y" && realXY($0) }) { put(y, joy[2]) }
        }
        return written
    }
}
