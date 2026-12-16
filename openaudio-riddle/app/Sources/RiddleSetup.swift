// OpenAudio Riddle -- a preset as a setup of several instruments (plan RIDDLE_LIBRARY_PLAN_v1 §2-§3, L1). The preset keeps Enigma's fields;
// Riddle adds `riddle slots` (the setup's instruments: uid, name, channel, colour) and, per control / zone, `riddle slot`. The control's link to
// its parameter is Enigma's own `origin` = (library uid << 16) | entry index (A7 E2 §2). The keyboard frames carry only the resolved message.
// Channels (manual p.23, definition): control channel 0 = Global (variables[1]), 1-16, 17-19 = the channel of zone 1-3; zone channel 0 = Global.
import Foundation

struct RiddleSlot {
    var uid: Int, name: String, channel: Int, colour: Int
    var dict: [String: Any] { return ["uid": uid, "name": name, "channel": channel, "colour": colour] }
    init(uid: Int, name: String, channel: Int, colour: Int) { self.uid = uid; self.name = name; self.channel = channel; self.colour = colour }
    init?(_ d: [String: Any]) {
        guard let u = d["uid"] as? Int, let c = d["channel"] as? Int else { return nil }
        uid = u; name = d["name"] as? String ?? ""; channel = c; colour = d["colour"] as? Int ?? 0
    }
}

extension RiddleDefinition {
    /// Message numbers a control accepts: its controller type's `MIDI.supported cc` ("0-127, 128-144, 255"; Enigma checks it on drop, E2 §2)
    func supported(_ control: Int) -> Set<Int> {
        let type = controls[control].type
        let types = raw["controller types"] as? [[String: Any]] ?? []
        guard let t = types.first(where: { $0["name"] as? String == type }), let midi = t["MIDI"] as? [String: Any],
              let s = midi["supported cc"] as? String else { return Set(0...127) }
        var out = Set<Int>()
        for part in s.split(separator: ",") {
            let r = part.trimmingCharacters(in: .whitespaces).split(separator: "-").compactMap { Int($0) }
            if r.count == 2 { out.formUnion(r[0]...r[1]) } else if r.count == 1 { out.insert(r[0]) }
        }
        return out
    }

    /// Control rows by kind, in definition order: faders (Slider), knobs (Knob), joystick (stick_*), transport (A27-A31), buttons (C32-C40)
    func row(_ name: String) -> [Int] {
        return controls.indices.filter { i in
            let c = controls[i]
            switch name {
            case "faders": return c.type == "Slider"
            case "knobs": return c.type == "Knob"
            case "joystick": return c.type.hasPrefix("stick_")
            case "transport": return c.type == "Button" && c.name.hasPrefix("A")
            case "buttons": return c.type == "Button" && !c.name.hasPrefix("A")
            default: return false
            }
        }
    }
}

enum RiddleSetup {
    /// CCs Riddle gives to `learn` parameters: numbers MIDI leaves undefined (14-15, 20-31, 85-90, 102-119), so no instrument reacts to them
    /// by default
    static let learnPool: [Int] = Array(14...15) + Array(20...31) + Array(85...90) + Array(102...119)
    static let maxSlots = 16

    // MARK: slots

    static func slots(_ p: RiddlePreset) -> [RiddleSlot] { return (p["riddle slots"] as? [[String: Any]] ?? []).compactMap { RiddleSlot($0) } }
    static func setSlots(_ s: [RiddleSlot], _ p: inout RiddlePreset) { p["riddle slots"] = s.map { $0.dict } }

    /// The slot of an instrument (the first one with its uid), created on the lowest channel no other slot uses
    static func slot(for inst: RiddleInstrument, in p: inout RiddlePreset) -> Int? {
        var s = slots(p)
        if let i = s.index(where: { $0.uid == inst.uid }) { return i }
        guard s.count < maxSlots else { return nil }
        let used = Set(s.map { $0.channel })
        let ch = (1...16).first { !used.contains($0) } ?? 1
        s.append(RiddleSlot(uid: inst.uid, name: inst.shortName, channel: ch, colour: s.count))
        setSlots(s, &p)
        return s.count - 1
    }

    // MARK: elements

    private static func elements(_ p: RiddlePreset, _ a: String) -> [RiddleElement] { return p[a] as? [RiddleElement] ?? [] }

    static func value(_ e: RiddleElement, _ f: String, _ def: RiddleDefinition, _ array: String = "controls") -> Int {
        return e[f] as? Int ?? def.defaultValue(array, f)
    }

    /// The MIDI channel (1-16) a control sends on; nil for SysEx-type messages (MMC / GM2 SysEx use a device ID, manual p.29)
    static func channel(of c: Int, in p: RiddlePreset, def: RiddleDefinition) -> Int? {
        let e = elements(p, "controls")
        guard c < e.count else { return nil }
        let m = value(e[c], "MIDICC", def)
        if (136...143).contains(m) || (149...152).contains(m) { return nil }
        return resolve(value(e[c], "channel", def), in: p, def: def)
    }

    static func globalChannel(_ p: RiddlePreset, def: RiddleDefinition) -> Int {
        let v = elements(p, "variables")
        let g = v.count > 1 ? (v[1]["value"] as? Int ?? 1) : 1
        return (1...16).contains(g) ? g : 1
    }

    static func resolve(_ ch: Int, in p: RiddlePreset, def: RiddleDefinition) -> Int {
        switch ch {
        case 1...16: return ch
        case 17...19:
            let z = elements(p, "zones"), i = ch - 17
            let zc = i < z.count ? (z[i]["channel"] as? Int ?? 0) : 0
            return (1...16).contains(zc) ? zc : globalChannel(p, def: def)
        default: return globalChannel(p, def: def)
        }
    }

    /// What a control sends, as a conflict key: (kind, number). CC (0-119 on any control, 146 = button CC on/off with the CC in `program`),
    /// pitch bend (144), notes (147 / 148, note in `program`). Program changes, RPN/NRPN, SysEx and Off are not compared.
    static func messageKey(_ c: Int, in p: RiddlePreset, def: RiddleDefinition) -> (kind: Int, number: Int)? {
        let e = elements(p, "controls")
        guard c < e.count else { return nil }
        let m = value(e[c], "MIDICC", def)
        switch m {
        case 0...119: return (0, m)
        case 146: return (0, value(e[c], "program", def))
        case 144: return (1, 0)
        case 147, 148: return (2, value(e[c], "program", def))
        default: return nil
        }
    }

    // MARK: assign

    /// Enigma's drop (E2 §2): valid if the message is in the control's supported set; writes the entry's fields, `origin` and the slot.
    /// The channel is the slot's (unless the entry has its own, e.g. MMC's device ID 127). A `learn` parameter gets the CC it already has in
    /// this preset, else the first CC of the pool free on that channel.
    @discardableResult
    static func assign(_ inst: RiddleInstrument, _ index: Int, to c: Int, in p: inout RiddlePreset, def: RiddleDefinition, slot given: Int? = nil) -> Bool {
        guard index < inst.parameters.count, c < def.controls.count else { return false }
        let par = inst.parameters[index]
        guard let s = given ?? slot(for: inst, in: &p) else { return false }
        let sl = slots(p)
        guard s < sl.count else { return false }
        let ch = sl[s].channel
        let origin = inst.origin(index)
        var fields = par.fields
        if par.learn {
            guard let cc = learnCC(origin: origin, slot: s, channel: ch, except: c, in: p, def: def) else { return false }
            fields["MIDICC"] = cc
        }
        guard let msg = fields["MIDICC"], def.supported(c).contains(msg) else { return false }
        var e = elements(p, "controls")
        while e.count < def.controls.count { e.append([:]) }
        var el: RiddleElement = [:]
        for (k, v) in fields where v != def.defaultValue("controls", k) { el[k] = v }
        if fields["channel"] == nil { el["channel"] = ch }
        el["origin"] = origin
        el["riddle slot"] = s
        e[c] = el
        p["controls"] = e
        return true
    }

    static func learnCC(origin: Int, slot: Int, channel ch: Int, except: Int, in p: RiddlePreset, def: RiddleDefinition) -> Int? {
        let e = elements(p, "controls")
        for (i, el) in e.enumerated() where i != except && el["origin"] as? Int == origin && el["riddle slot"] as? Int == slot {
            if let m = el["MIDICC"] as? Int, m < 120 { return m }
        }
        var used = Set<Int>()
        for i in e.indices where i != except {
            if channel(of: i, in: p, def: def) == ch, let k = messageKey(i, in: p, def: def), k.kind == 0 { used.insert(k.number) }
        }
        return learnPool.first { !used.contains($0) }
    }

    /// Back to Off (Enigma's default: MIDICC 255), link removed
    static func clear(_ c: Int, in p: inout RiddlePreset) {
        var e = elements(p, "controls")
        guard c < e.count else { return }
        e[c] = [:]
        p["controls"] = e
    }

    /// The instrument's master volume (role "volume", or a name such as "Master / Main / Output Volume"); a fixed CC before a learn one
    static func masterVolume(_ inst: RiddleInstrument) -> Int? {
        let hits = inst.parameters.indices.filter { i in
            let p = inst.parameters[i], n = p.name.lowercased()
            return p.role == "volume" || ["master volume", "main volume", "output volume", "master level", "main output"].contains { n.contains($0) }
        }
        return hits.first { !inst.parameters[$0].learn } ?? hits.first
    }

    /// An organ: all nine faders are drawbars and the volume goes to a knob (user, 2026-12-15) -- category Organ, or drawbars in its library
    static func isOrgan(_ inst: RiddleInstrument) -> Bool {
        if inst.category.lowercased().contains("organ") { return true }
        return inst.parameters.filter { ($0.role + " " + $0.name).lowercased().contains("drawbar") }.count >= 2
    }

    /// An instrument's suggested layout onto a control row (faders, knobs, …): role n -> the row's control n; roles the instrument lacks are
    /// skipped. On the faders the last one (C9) is always the master volume when the instrument has one (user, 2026-12-15); the other roles
    /// fill C1-C8. Returns the controls written.
    @discardableResult
    static func applyLayout(_ inst: RiddleInstrument, row: String, in p: inout RiddlePreset, def: RiddleDefinition) -> [Int] {
        guard var roles = inst.layout[row], let s = slot(for: inst, in: &p) else { return [] }
        var ctls = def.row(row)
        var done: [Int] = []
        let organ = isOrgan(inst)
        if row == (organ ? "knobs" : "faders"), let v = masterVolume(inst), let last = ctls.last {   // C9, or the last knob for an organ
            if assign(inst, v, to: last, in: &p, def: def, slot: s) { done.append(last) }
            roles = roles.filter { inst.parameter(role: $0) != v }
            ctls.removeLast()
        } else if let v = masterVolume(inst) {
            roles = roles.filter { inst.parameter(role: $0) != v }                 // the master volume lives on C9 (organ: the last knob) only
        }
        for (i, role) in roles.enumerated() where i < ctls.count {
            if let pi = inst.parameter(role: role), assign(inst, pi, to: ctls[i], in: &p, def: def, slot: s) { done.append(ctls[i]) }
        }
        return done
    }

    // MARK: slot edits

    /// A slot's channel: every control linked to it follows (except entries with their own channel), and the zones linked to it
    static func setChannel(_ ch: Int, slot s: Int, in p: inout RiddlePreset, catalog: RiddleCatalog) {
        var sl = slots(p)
        guard s < sl.count, (1...16).contains(ch) else { return }
        sl[s].channel = ch
        setSlots(sl, &p)
        var e = elements(p, "controls")
        for i in e.indices where e[i]["riddle slot"] as? Int == s {
            let own = (e[i]["origin"] as? Int).flatMap { catalog.parameter(origin: $0) }?.1.fields["channel"]
            if own == nil { e[i]["channel"] = ch }
        }
        p["controls"] = e
        var z = elements(p, "zones")
        for i in z.indices where z[i]["riddle slot"] as? Int == s { z[i]["channel"] = ch }
        p["zones"] = z
    }

    /// Takes an instrument out of the setup: its controls back to Off, its zones keep their channel; later slots move up one
    static func removeSlot(_ s: Int, in p: inout RiddlePreset) {
        var sl = slots(p)
        guard s < sl.count else { return }
        var e = elements(p, "controls")
        for i in e.indices {
            guard let k = e[i]["riddle slot"] as? Int else { continue }
            if k == s { e[i] = [:] } else if k > s { e[i]["riddle slot"] = k - 1 }
        }
        p["controls"] = e
        var z = elements(p, "zones")
        for i in z.indices {
            guard let k = z[i]["riddle slot"] as? Int else { continue }
            if k == s { z[i]["riddle slot"] = nil } else if k > s { z[i]["riddle slot"] = k - 1 }
        }
        p["zones"] = z
        sl.remove(at: s)
        setSlots(sl, &p)
    }

    /// Controls linked to a slot
    static func controls(ofSlot s: Int, in p: RiddlePreset) -> [Int] {
        return elements(p, "controls").indices.filter { (elements(p, "controls")[$0]["riddle slot"] as? Int) == s }
    }

    /// The keys of a zone play the slot's instrument (the zone's channel = the slot's)
    static func linkZone(_ zone: Int, slot s: Int, in p: inout RiddlePreset) {
        let sl = slots(p)
        var z = elements(p, "zones")
        guard s < sl.count, zone < z.count else { return }
        z[zone]["riddle slot"] = s
        z[zone]["channel"] = sl[s].channel
        p["zones"] = z
    }

    /// Another instrument in a slot: each linked control keeps its role (cutoff -> cutoff); a role the new instrument lacks clears the control
    static func replace(slot s: Int, with inst: RiddleInstrument, in p: inout RiddlePreset, def: RiddleDefinition, catalog: RiddleCatalog) {
        var sl = slots(p)
        guard s < sl.count else { return }
        let linked = elements(p, "controls").enumerated().compactMap { (i, el) -> (Int, String?)? in
            guard el["riddle slot"] as? Int == s else { return nil }
            return (i, (el["origin"] as? Int).flatMap { catalog.parameter(origin: $0) }?.1.role)
        }
        sl[s].uid = inst.uid; sl[s].name = inst.shortName
        setSlots(sl, &p)
        for (i, _) in linked { clear(i, in: &p) }                 // learn CCs are re-picked for the new instrument
        for (i, role) in linked {
            if let r = role, let pi = inst.parameter(role: r) { assign(inst, pi, to: i, in: &p, def: def, slot: s) }
        }
    }

    // MARK: checks

    /// Controls whose message collides on the same channel with a control linked to another parameter (an accident: one control would move
    /// two things). Not flagged: controls with the same origin; controls neither of which is linked (Enigma presets); two parameters of the
    /// same instrument in the same slot (the product's own map gives them the same message, so they are the same target there).
    static func conflicts(_ p: RiddlePreset, def: RiddleDefinition) -> Set<Int> {
        let e = elements(p, "controls")
        var seen: [String: [(Int, Int?, Int?)]] = [:]
        for i in e.indices {
            guard let ch = channel(of: i, in: p, def: def), let k = messageKey(i, in: p, def: def) else { continue }
            seen["\(ch)/\(k.kind)/\(k.number)", default: []].append((i, e[i]["origin"] as? Int, e[i]["riddle slot"] as? Int))
        }
        var out = Set<Int>()
        for (_, list) in seen where list.count > 1 {
            for a in list { for b in list where a.0 != b.0 {
                let sameInstrument = a.1 != nil && b.1 != nil && a.2 != nil && a.2 == b.2
                if (a.1 != nil || b.1 != nil) && a.1 != b.1 && !sameInstrument { out.insert(a.0) }
            } }
        }
        return out
    }
}
