// OpenAudio Riddle -- files: Enigma 1.2.2 preset banks (plist XML with a `preset` dictionary, as rom.xml; written by Enigma to
// ~/Library/Application Support/Enigma/Presets/, E1 §5c) and raw SysEx (.syx: the data frames, as the keyboard's MEM DUMP or Riddle's upload).
import Foundation

enum RiddleFiles {
    struct Bank {
        var name: String
        var presets: [RiddlePreset]
    }

    /// Reads an Enigma bank / rom.xml. Refuses a bank made for another device (Enigma: "Preset bank has PID/VID for an unknown device").
    static func readEnigmaBank(_ url: URL, for def: RiddleDefinition) -> Bank? {
        guard let d = NSDictionary(contentsOf: url) as? [String: Any], let p = d["preset"] as? [String: Any],
              let presets = p["presets"] as? [RiddlePreset] else { return nil }
        if let pid = p["PID"] as? Int, let vid = p["VID"] as? Int, pid != def.pid || vid != def.vid { return nil }
        return Bank(name: p["name"] as? String ?? url.deletingPathExtension().lastPathComponent, presets: presets)
    }

    /// Writes a bank in Enigma's format (keys as in rom.xml) so Enigma 1.2.2 can open it too
    static func writeEnigmaBank(_ bank: Bank, for def: RiddleDefinition, to url: URL) -> Bool {
        let p: [String: Any] = ["name": bank.name, "VID": def.vid, "PID": def.pid, "Group ID": Int(def.group), "presets": bank.presets]
        return (["preset": p] as NSDictionary).write(to: url, atomically: true)
    }

    /// All data frames of the bank, in upload order, as one .syx stream
    static func syx(_ presets: [RiddlePreset], for def: RiddleDefinition, device: UInt8 = 0x7F) -> Data {
        var out: [UInt8] = []
        for (i, p) in presets.enumerated() { for f in def.frames(for: p, number: i + 1, device: device) { out += f } }
        return Data(out)
    }

    /// Reads data frames from a .syx stream into a bank (frames of other IDs, other manufacturers or bad checksums are skipped and counted)
    static func readSyx(_ data: Data, for def: RiddleDefinition, into presets: inout [RiddlePreset]) -> (used: Int, skipped: Int) {
        var used = 0, skipped = 0
        for m in RiddleSysex.split([UInt8](data)) {
            guard let d = RiddleSysex.parseDataFrame(m), d.checksumOK, let f = def.field(d.id), Int(d.preset) >= 1, Int(d.preset) <= presets.count else {
                skipped += 1; continue
            }
            def.store(d.values(nibble: f.nibble), for: f, into: &presets[Int(d.preset) - 1]); used += 1
        }
        return (used, skipped)
    }
}
