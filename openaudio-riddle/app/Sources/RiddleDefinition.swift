// OpenAudio Riddle -- a keyboard definition (M-Audio's Enigma `.eld/definition.xml`, plists) and the frame layout per SysEx ID.
// Sources: A7-enigma/README.md (files), E1 §5d (table @0x67020, ranges, defaults; R152) and its addendum (Ozonic split 33 from the manual).
import Foundation

typealias RiddleElement = [String: Any]           // one control / zone / variable: sparse, a missing field = the definition's default
typealias RiddlePreset = [String: Any]            // {"name", "controls", "zones", "variables"} as in Enigma's rom.xml / preset files

struct RiddleControl {
    let id: Int, name: String, type: String
    let position: [Double]                        // x, y (and slider travel) in the device picture
}

/// One row of the SysEx table (Enigma @0x67020 = the definition's `sysex list`): which array and field, nibbles or not, before / after the split.
struct RiddleSysexField {
    let id: UInt8, array: String, field: String, nibble: Bool, offset: Bool
}

final class RiddleDefinition {
    let name: String, manufacturer: String
    let vid: Int, pid: Int, group: UInt8
    let presetCount: Int
    let controls: [RiddleControl]
    let zoneCount: Int, variableCount: Int
    let fields: [RiddleSysexField]
    let defaults: [String: [String: Int]]         // "controls" / "zones" -> field -> default value (MIDI.default values)
    let folder: URL                                // the .eld bundle (graphics/, rom.xml, midicc.xml)
    let raw: [String: Any]

    /// Element count of the "knob" IDs (2-5); the "key" IDs (6-10) cover the rest. Enigma reads `device.MIDI.sysex button index`, which no
    /// shipped definition has (split 0, E1 §5d). Riddle: the key when present, else the per-device value from the manual (Ozonic: 33 =
    /// faders/rotaries/joystick/wheels/aftertouch/expression before the sustain pedals and buttons, Appendix B1/B2, p.18; R152 addendum).
    let buttonSplit: Int
    /// Elements per zone frame. Correction (2026-12-15, emulated keyboard on the SL rig, A7 E4): Enigma 1.2.2 sends `split` (33) elements
    /// in every non-key frame, zones and variables included (padded with the defaults), not the "4 bytes" the definition's comments
    /// describe; Riddle sends what Enigma sends. Its receive stores only the elements a preset has (Enigma crashes on more, E4).
    var zoneFrameCount: Int { return buttonSplit }

    static let knownSplits: [Int: Int] = [278: 33]     // PID -> split (Ozonic)
    static let enigmaNibbleIDs: Set<Int> = [3, 7, 11, 18, 19]

    init?(folder: URL) {
        guard let d = NSDictionary(contentsOf: folder.appendingPathComponent("definition.xml")) as? [String: Any],
              let dev = d["device"] as? [String: Any], let midi = dev["MIDI"] as? [String: Any] else { return nil }
        self.folder = folder; raw = dev
        name = dev["name"] as? String ?? folder.deletingPathExtension().lastPathComponent
        manufacturer = dev["manufacturer"] as? String ?? ""
        vid = dev["VID"] as? Int ?? 0; pid = dev["PID"] as? Int ?? 0
        group = UInt8((dev["Group ID"] as? Int ?? 0x10) & 0x7F)                                  // FUN_00009ac8: default 0x10
        presetCount = (dev["preset"] as? [String: Any])?["count"] as? Int ?? 0
        let limits = midi["limits"] as? [String: Any] ?? [:]
        zoneCount = limits["zones"] as? Int ?? 0; variableCount = limits["variables"] as? Int ?? 0
        controls = (dev["controls"] as? [[String: Any]] ?? []).map { c in
            let pos = (c["position"] as? String ?? "").split(separator: ",").compactMap { Double($0.trimmingCharacters(in: .whitespaces)) }
            return RiddleControl(id: c["ID"] as? Int ?? 0, name: c["name"] as? String ?? "", type: c["type"] as? String ?? "", position: pos)
        }
        fields = (midi["sysex list"] as? [[String: Any]] ?? []).compactMap { e in
            guard let id = e["sysex"] as? Int, let a = e["array"] as? String, let f = e["tag name"] as? String else { return nil }
            // nibble flags from Enigma's own table @0x67020 (IDs 3, 7, 11, 18, 19), not the definition: the definition marks ID 15 (zone
            // program) as nibbles but Enigma 1.2.2 sends it as bytes (emulated keyboard on the SL rig, 2026-12-15, A7 E4)
            return RiddleSysexField(id: UInt8(id), array: a, field: f, nibble: RiddleDefinition.enigmaNibbleIDs.contains(id), offset: e["offset"] as? Bool ?? false)
        }
        var defs: [String: [String: Int]] = [:]
        for (k, v) in midi["default values"] as? [String: Any] ?? [:] { defs[k] = v as? [String: Int] ?? [:] }
        defaults = defs
        buttonSplit = (midi["sysex button index"] as? Int) ?? RiddleDefinition.knownSplits[dev["PID"] as? Int ?? 0] ?? 0
    }

    func field(_ id: UInt8) -> RiddleSysexField? { return fields.first { $0.id == id } }
    var dataIDs: [UInt8] { return fields.map { $0.id }.sorted() }

    /// Element range a data ID carries (E1 §5d: non-offset [0, split), offset [split, count); zones / variables: their own frame size)
    func range(_ f: RiddleSysexField) -> CountableRange<Int> {
        switch f.array {
        case "controls": return f.offset ? buttonSplit..<controls.count : 0..<buttonSplit
        default: return 0..<buttonSplit                                     // zones and variables: 33 as Enigma (E4), not 4 / 8
        }
    }

    func defaultValue(_ array: String, _ field: String) -> Int { return defaults[array]?[field] ?? 0 }

    /// Fields read as signed bytes: the definition's negative ranges (octave -10..10, transpose -12..12, variables -12..12). Enigma reads IDs
    /// 11 and 19 signed (FUN_00009ac8); Riddle also reads 18 (octave) signed because its range is negative (deviation, provenance RD2).
    func isSigned(_ f: RiddleSysexField) -> Bool { return f.array == "variables" || f.field == "octave" || f.field == "transpose" }

    // MARK: preset <-> frame values

    /// One byte per element of the ID's range: the element's field, or the default (E1 §5d fill loop)
    func values(of preset: RiddlePreset, for f: RiddleSysexField) -> [UInt8] {
        let elems = preset[f.array] as? [RiddleElement] ?? []
        return range(f).map { i -> UInt8 in
            let v = i < elems.count ? (elems[i][f.field] as? Int ?? defaultValue(f.array, f.field)) : defaultValue(f.array, f.field)
            return UInt8(truncatingIfNeeded: v)
        }
    }

    /// Stores received values (element = range start + i); a value equal to the default removes the field, as Enigma does.
    func store(_ values: [UInt8], for f: RiddleSysexField, into preset: inout RiddlePreset) {
        let r = range(f)
        var elems = preset[f.array] as? [RiddleElement] ?? []
        let size = f.array == "controls" ? controls.count : (f.array == "zones" ? zoneCount : variableCount)
        while elems.count < size { elems.append([:]) }
        for (i, b) in values.enumerated() {
            let idx = r.lowerBound + i
            guard idx < elems.count else { continue }                                 // the zone frame's 4th element has no zone
            let v = isSigned(f) ? Int(Int8(bitPattern: b)) : Int(b)
            if v == defaultValue(f.array, f.field) { elems[idx][f.field] = nil } else { elems[idx][f.field] = v }
        }
        preset[f.array] = elems
    }

    /// Every data frame of one preset, ID order (Enigma's upload order: preset-major, ID-minor; E1 §5b)
    func frames(for preset: RiddlePreset, number: Int, device: UInt8, asKeyboard: Bool = false) -> [[UInt8]] {
        return dataIDs.compactMap { (id: UInt8) -> [UInt8]? in
            guard let f = field(id) else { return nil }
            var v = values(of: preset, for: f)
            // the simulated keyboard answers as the emulator does (E4): only the zones / variables a preset has (Enigma accepts no more)
            if asKeyboard && f.array == "zones" { v = Array(v.prefix(zoneCount)) }
            if asKeyboard && f.array == "variables" { v = Array(v.prefix(variableCount)) }
            return RiddleSysex.dataFrame(group: group, device: device, id: id, preset: UInt8(number), values: v, nibble: f.nibble)
        }
    }

    func emptyPreset(_ name: String) -> RiddlePreset {
        return ["name": name, "controls": [RiddleElement](repeating: [:], count: controls.count),
                "zones": [RiddleElement](repeating: [:], count: zoneCount), "variables": [RiddleElement](repeating: [:], count: variableCount)]
    }

    /// The factory bank shipped with the definition (rom.xml, read only)
    func romBank() -> [RiddlePreset] {
        guard let d = NSDictionary(contentsOf: folder.appendingPathComponent("rom.xml")) as? [String: Any],
              let p = d["preset"] as? [String: Any], let presets = p["presets"] as? [RiddlePreset] else { return [] }
        return presets
    }
}
