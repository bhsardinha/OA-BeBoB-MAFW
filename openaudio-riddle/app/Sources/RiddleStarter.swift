// OpenAudio Riddle -- the Starter bank (plan RIDDLE_LIBRARY_PLAN_v2 §5, L3): 20 modern multi-instrument presets built in the app from Riddle's
// own libraries and a recipe (Library/Starter.plist, written by tools/libraries/make-libraries.py). Built with the setup model, so every
// control is linked to its parameter (origin, slot) exactly as if dragged from the library.
import Foundation

enum RiddleStarter {
    /// The recipe's presets; nil if the recipe or one of its instruments is missing (the bank is then not offered)
    static func build(_ recipe: URL, def: RiddleDefinition, catalog: RiddleCatalog) -> (name: String, presets: [RiddlePreset])? {
        guard let d = NSDictionary(contentsOf: recipe) as? [String: Any], let list = d["presets"] as? [[String: Any]] else { return nil }
        var out: [RiddlePreset] = []
        for r in list {
            var p = def.emptyPreset(r["name"] as? String ?? "Preset \(out.count + 1)")
            let uids = r["instruments"] as? [Int] ?? []
            let insts = uids.compactMap { catalog.instrument($0) }
            guard insts.count == uids.count else { return nil }
            var slots: [Int] = []
            for i in insts { if let s = RiddleSetup.slot(for: i, in: &p) { slots.append(s) } }
            // the factory presets' variables: global channel 1, zone 1 active (ROM GM Preset)
            var v = p["variables"] as? [RiddleElement] ?? []
            if v.count > 4 { v[1]["value"] = 1; v[4]["value"] = 1 }
            p["variables"] = v
            let rows = r["rows"] as? [String: Int] ?? [:]
            for row in ["knobs", "faders", "joystick", "buttons", "transport"] {      // fixed order: the learn CCs come out predictable
                if let si = rows[row], si < insts.count { _ = RiddleSetup.applyLayout(insts[si], row: row, in: &p, def: def) }
            }
            // the layout engine (RiddleAutoLayout) for instruments placed by function: [slot, [parts], zone]
            for spec in r["auto"] as? [[Any]] ?? [] {
                guard spec.count >= 1, let si = spec[0] as? Int, si < insts.count else { continue }
                let parts = spec.count > 1 ? (spec[1] as? [String]).map { Set($0) } : nil
                let zone = spec.count > 2 ? spec[2] as? Int ?? 0 : 0
                RiddleAutoLayout.apply(insts[si], to: &p, def: def, slot: slots[si], only: parts, zone: zone)
            }
            for (name, spec) in (r["controls"] as? [String: [Any]] ?? [:]).sorted(by: { $0.key < $1.key }) {
                guard spec.count == 2, let si = spec[0] as? Int, si < insts.count, let role = spec[1] as? String,
                      let c = def.controls.index(where: { $0.name == name }), let k = insts[si].parameter(role: role) else { continue }
                _ = RiddleSetup.assign(insts[si], k, to: c, in: &p, def: def, slot: slots[si])
            }
            // C9 = master volume (user, 2026-12-15): the first instrument with one, when C9 is still free
            if let c9 = def.row("faders").last, (p["controls"] as? [RiddleElement] ?? [])[c9]["origin"] == nil {
                for (si, inst) in insts.enumerated() { if !RiddleSetup.isOrgan(inst), let v = RiddleSetup.masterVolume(inst), RiddleSetup.assign(inst, v, to: c9, in: &p, def: def, slot: slots[si]) { break } }
            }
            var active = 0
            for (z, spec) in (r["zones"] as? [[Int]] ?? []).enumerated() where z < def.zoneCount && spec.count == 4 && spec[0] < slots.count {
                RiddleSetup.linkZone(z, slot: slots[spec[0]], in: &p)
                var zs = p["zones"] as? [RiddleElement] ?? []
                zs[z]["note low"] = spec[1]; zs[z]["note high"] = spec[2]; zs[z]["octave"] = spec[3] == 0 ? nil : spec[3]
                p["zones"] = zs
                active |= 1 << z
            }
            if active != 0 { var v2 = p["variables"] as? [RiddleElement] ?? []; v2[4]["value"] = active; p["variables"] = v2 }
            out.append(p)
        }
        return (d["name"] as? String ?? "Starter", out)
    }

    /// One ready-made preset per instrument (user, 2026-12-15: "expand the preset list"): the factory GM preset's wheels, strip and pedals
    /// (pitch bend, aftertouch, sustain on the global channel = the instrument's channel 1), then the instrument's researched layout on the
    /// knobs / faders / buttons / joystick, its own sustain / modulation / expression roles on the pedal and wheels, MMC on the transport.
    /// Sorted by category, then name. Instruments of Enigma's libraries are left out (the 2004-2006 set; Riddle's and the catalog's only).
    static func instrumentPresets(def: RiddleDefinition, catalog: RiddleCatalog) -> [(category: String, preset: RiddlePreset)] {
        let rom = def.romBank()
        guard let gm = rom.first else { return [] }
        let mmc = catalog.instrument(20003)
        let basics = Set(def.controls.indices.filter { def.controls[$0].name.hasPrefix("Z") })     // wheels, strip, pedals (group A)
        var out: [(category: String, preset: RiddlePreset)] = []
        let insts = catalog.instruments.filter { $0.source != .enigma && $0.uid >= 20000 && !(["DAW", "Generic"].contains($0.category)) && $0.readyPreset }
        for inst in insts.sorted(by: { ($0.category, $0.name) < ($1.category, $1.name) }) {
            var p = def.emptyPreset(inst.name)
            let gmControls = gm["controls"] as? [RiddleElement] ?? []
            var cs = p["controls"] as? [RiddleElement] ?? []
            for i in basics where i < gmControls.count && i < cs.count { cs[i] = gmControls[i] }
            p["controls"] = cs; p["zones"] = gm["zones"]; p["variables"] = gm["variables"]
            var zs = p["zones"] as? [RiddleElement] ?? []                                        // one zone over the whole keyboard
            for z in zs.indices where z > 0 { zs[z] = [:] }
            p["zones"] = zs
            var v = p["variables"] as? [RiddleElement] ?? []
            if v.count > 4 { v[1]["value"] = 1; v[4]["value"] = 1 }
            p["variables"] = v
            guard let s = RiddleSetup.slot(for: inst, in: &p) else { continue }
            RiddleAutoLayout.apply(inst, to: &p, def: def, slot: s)                       // by function (RiddleAutoLayout)
            if let m = mmc { _ = RiddleSetup.applyLayout(m, row: "transport", in: &p, def: def) }
            // the instrument's own assignments win: a copied factory basic (mod wheel CC1, expression CC11, sustain CC64 on any zone) that sends
            // the same message on the same channel as a linked parameter is switched off
            var cs2 = p["controls"] as? [RiddleElement] ?? []
            for c in RiddleSetup.conflicts(p, def: def) where c < cs2.count && cs2[c]["origin"] == nil { cs2[c] = [:] }
            p["controls"] = cs2
            out.append((inst.category, p))
        }
        return out
    }
}
