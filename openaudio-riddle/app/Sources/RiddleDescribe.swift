// OpenAudio Riddle -- what a control sends, in words, for the info bar and the list's Parameter column (no AppKit; tested).
// Message numbers: manual Appendix B (faders / knobs 0-144, buttons / pedals 0-154, 255 = Off); data fields as the definition names them
// (data 1 = program, data 2 = lsb, data 3 = msb). Note names as Enigma shows them (48 = C2, 60 = C3; A7 E3 editor).
import Foundation

enum RiddleDescribe {
    static let noteNames = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]
    static func note(_ n: Int) -> String { return noteNames[((n % 12) + 12) % 12] + "\(n / 12 - 2)" }

    /// MMC command numbers (MMC commands.ell: Stop 1, Play 2, Deferred Play 3, Fast Forward 4, Rewind 5, Record Strobe 6, Record Exit 7,
    /// Record Pause 8, Pause 9, Eject 10, Chase 11, Reset 13)
    static let mmc: [Int: String] = [1: "Stop", 2: "Play", 3: "Deferred Play", 4: "Fast Forward", 5: "Rewind", 6: "Record", 7: "Record Exit",
                                     8: "Record Pause", 9: "Pause", 10: "Eject", 11: "Chase", 13: "Reset"]

    static func channel(_ ch: Int) -> String {
        switch ch {
        case 0: return "Global ch"
        case 1...16: return "ch \(ch)"
        case 17...19: return "Zone \(ch - 16) ch"
        default: return "device \(ch)"
        }
    }

    /// One line: message, numbers and channel ("CC 74 · ch 1", "Note C3 · Zone 1 ch", "MMC Play", "Off")
    static func message(_ e: RiddleElement, def: RiddleDefinition, names: [Int: String]) -> String {
        func v(_ f: String) -> Int { return e[f] as? Int ?? def.defaultValue("controls", f) }
        let m = v("MIDICC"), ch = channel(v("channel")), prog = v("program"), lsb = v("lsb"), msb = v("msb")
        func cc(_ n: Int) -> String { return "CC \(n)" + (names[n].map { " " + $0 } ?? "") }
        switch m {
        case 0...119: return "\(cc(m)) · \(ch)"
        case 120...127: return "Channel mode \(m) · \(ch)"
        case 144: return "Pitch Bend · \(ch)"
        case 145: return "Program \(prog) · bank \(msb)/\(lsb) · \(ch)"
        case 146: return "\(cc(prog)) on/off \(lsb)/\(msb) · \(ch)"
        case 147: return "Note \(note(prog)) · \(ch)"
        case 148: return "Note \(note(prog)) toggle · \(ch)"
        case 149: return "MMC " + (mmc[lsb] ?? "command \(lsb)")
        case 153: return "\(cc(prog)) step down · \(ch)"
        case 154: return "\(cc(prog)) step up · \(ch)"
        case 255: return "Off"
        default: return (names[m] ?? "Message \(m)") + ((136...143).contains(m) || (150...152).contains(m) ? "" : " · \(ch)")
        }
    }
}

extension RiddleCatalog {
    /// The control's parameter name as Enigma shows it ("<library short name> <entry name>", E2 §2): by `origin` when the control has one,
    /// else the first library by priority (only priority <= 299: the device list, GM, GM2) with an entry sending the same message
    /// (Enigma's guess, FUN_000239ce; checked against Enigma's list view on the SL rig, A7 E3). `linked` = from origin.
    func parameterName(_ e: RiddleElement, def: RiddleDefinition) -> (name: String, linked: Bool)? {
        if let o = e["origin"] as? Int, let (i, p) = parameter(origin: o) { return (RiddleCatalog.join(i, p), true) }
        let m = e["MIDICC"] as? Int ?? def.defaultValue("controls", "MIDICC")
        let prog = e["program"] as? Int, lsb = e["lsb"] as? Int
        let key = "\(m)/\(prog ?? -1)/\(m == 149 ? lsb ?? -1 : -1)"
        if let hit = guessCache[key] { return hit.isEmpty ? nil : (hit, false) }
        var found = ""
        for i in byPriority where i.priority <= 299 {            // Enigma skips libraries above priority 299 (`if (299 < priority)`, FUN_000239ce)
            if let p = i.parameters.first(where: { p in
                guard p.fields["MIDICC"] == m else { return false }
                if m == 149, let l = p.fields["lsb"], l != (lsb ?? 0) { return false }
                if (145...148).contains(m) || m >= 153, let pr = p.fields["program"], pr != (prog ?? 0) { return false }
                return true
            }) { found = RiddleCatalog.join(i, p); break }
        }
        guessCache[key] = found
        return found.isEmpty ? nil : (found, false)
    }

    static func join(_ i: RiddleInstrument, _ p: RiddleParameter) -> String {
        let s = i.shortName.trimmingCharacters(in: .whitespaces)
        return s.isEmpty ? p.name : s + " " + p.name
    }
}
