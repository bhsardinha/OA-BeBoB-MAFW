// OpenAudio Riddle -- banks and the preset library (plan RIDDLE_LIBRARY_PLAN_v2 §4b, Enigma's bank list: A7 E3).
// Banks: Factory (the definition's rom.xml, read only, as Enigma's ROM bank), Keyboard (what Receive brought in), and the user's banks
// (New / Duplicate / Rename / Delete / Import / Export), each an Enigma-format bank file in Application Support/OpenAudio Riddle/Banks.
// Preset library: single presets (`.riddlepreset`, same plist keys as a bank's preset) in Application Support/OpenAudio Riddle/Presets.
// A store without a folder keeps everything in memory (--demo, tests).
import Foundation

final class RiddleBank {
    enum Kind { case factory, keyboard, user }
    var name: String
    let kind: Kind
    var presets: [RiddlePreset]
    var url: URL?
    var readOnly: Bool { return kind == .factory }
    init(name: String, kind: Kind, presets: [RiddlePreset], url: URL?) { self.name = name; self.kind = kind; self.presets = presets; self.url = url }
}

final class RiddleBankStore {
    let definition: RiddleDefinition
    let folder: URL?
    private(set) var banks: [RiddleBank] = []
    static let keyboardName = "Keyboard"

    /// Factory + the banks in `folder`. With no user bank yet, "My Bank" is made from `legacy` (0.1.0's autosave) or the Factory bank.
    /// Riddle's Starter bank (read only, as Factory); new banks start from it when present
    private(set) var starter: [RiddlePreset]?

    init(definition: RiddleDefinition, folder: URL?, legacy: URL? = nil, starter: (name: String, presets: [RiddlePreset])? = nil) {
        self.definition = definition; self.folder = folder
        banks.append(RiddleBank(name: "Factory", kind: .factory, presets: definition.romBank(), url: nil))
        if let s = starter { self.starter = s.presets; banks.append(RiddleBank(name: s.name, kind: .factory, presets: s.presets, url: nil)) }
        if let f = folder {
            try? FileManager.default.createDirectory(at: f, withIntermediateDirectories: true, attributes: nil)
            let files = (try? FileManager.default.contentsOfDirectory(at: f, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles])) ?? []
            for u in files.filter({ $0.pathExtension.lowercased() == "xml" }).sorted(by: { $0.lastPathComponent.lowercased() < $1.lastPathComponent.lowercased() }) {
                guard let b = RiddleFiles.readEnigmaBank(u, for: definition) else { continue }
                let name = u.deletingPathExtension().lastPathComponent
                banks.append(RiddleBank(name: name, kind: name == RiddleBankStore.keyboardName ? .keyboard : .user, presets: normalised(b.presets), url: u))
            }
        }
        if !banks.contains(where: { $0.kind == .user }) {
            let start = legacy.flatMap { RiddleFiles.readEnigmaBank($0, for: definition)?.presets } ?? self.starter ?? definition.romBank()
            _ = add(name: "My Bank", presets: start)
        }
        sort()
    }

    /// 20 presets, each with full control / zone / variable arrays (a short file or a hand-made bank still edits safely)
    func normalised(_ p: [RiddlePreset]) -> [RiddlePreset] {
        var out = p
        while out.count < definition.presetCount { out.append(definition.emptyPreset("Preset \(out.count + 1)")) }
        if out.count > definition.presetCount { out = Array(out[0..<definition.presetCount]) }
        for i in out.indices {
            for (a, n) in [("controls", definition.controls.count), ("zones", definition.zoneCount), ("variables", definition.variableCount)] {
                var e = out[i][a] as? [RiddleElement] ?? []
                while e.count < n { e.append([:]) }
                out[i][a] = e
            }
        }
        return out
    }

    private func sort() {
        let rank: (RiddleBank) -> Int = { $0.kind == .factory ? 0 : ($0.kind == .keyboard ? 1 : 2) }
        banks.sort { rank($0) != rank($1) ? rank($0) < rank($1) : $0.name.lowercased() < $1.name.lowercased() }
    }

    func index(of b: RiddleBank) -> Int? { return banks.index { $0 === b } }

    func uniqueName(_ base: String) -> String {
        let names = Set(banks.map { $0.name.lowercased() })
        if !names.contains(base.lowercased()) { return base }
        var n = 2
        while names.contains("\(base) \(n)".lowercased()) { n += 1 }
        return "\(base) \(n)"
    }

    private static func fileName(_ name: String) -> String {
        let bad = CharacterSet(charactersIn: "/:\\")
        return name.components(separatedBy: bad).joined(separator: "-") + ".xml"
    }

    @discardableResult
    func save(_ b: RiddleBank) -> Bool {
        guard !b.readOnly, let f = folder else { return true }
        let u = b.url ?? f.appendingPathComponent(RiddleBankStore.fileName(b.name))
        b.url = u
        return RiddleFiles.writeEnigmaBank(RiddleFiles.Bank(name: b.name, presets: b.presets), for: definition, to: u)
    }

    /// A new user bank; returns its index after sorting
    @discardableResult
    func add(name: String, presets: [RiddlePreset], kind: RiddleBank.Kind = .user) -> RiddleBank {
        let b = RiddleBank(name: kind == .keyboard ? name : uniqueName(name), kind: kind, presets: normalised(presets), url: nil)
        banks.append(b); save(b); sort()
        return b
    }

    func duplicate(_ b: RiddleBank) -> RiddleBank { return add(name: b.name + " copy", presets: b.presets) }

    @discardableResult
    func rename(_ b: RiddleBank, to name: String) -> Bool {
        let n = name.trimmingCharacters(in: .whitespaces)
        guard b.kind == .user, !n.isEmpty, n.lowercased() != RiddleBankStore.keyboardName.lowercased(),
              !banks.contains(where: { $0 !== b && $0.name.lowercased() == n.lowercased() }) else { return false }
        if let old = b.url { try? FileManager.default.removeItem(at: old) }
        b.name = n; b.url = nil; save(b); sort()
        return true
    }

    @discardableResult
    func delete(_ b: RiddleBank) -> Bool {
        guard b.kind != .factory, let i = index(of: b) else { return false }
        if let u = b.url { try? FileManager.default.removeItem(at: u) }
        banks.remove(at: i)
        return true
    }

    /// Receive: the Keyboard bank holds what the keyboard sent (created the first time)
    func keyboardBank(_ presets: [RiddlePreset]) -> RiddleBank {
        if let b = banks.first(where: { $0.kind == .keyboard }) { b.presets = normalised(presets); save(b); return b }
        return add(name: RiddleBankStore.keyboardName, presets: presets, kind: .keyboard)
    }

    /// Import an Enigma bank (.xml) or raw SysEx (.syx) as a new user bank
    func importBank(_ url: URL) -> RiddleBank? {
        let name = url.deletingPathExtension().lastPathComponent
        if url.pathExtension.lowercased() == "syx" {
            guard let d = try? Data(contentsOf: url) else { return nil }
            var p = normalised(definition.romBank().map { _ in definition.emptyPreset("") })
            for i in p.indices { p[i]["name"] = "Preset \(i + 1)" }
            let r = RiddleFiles.readSyx(d, for: definition, into: &p)
            guard r.used > 0 else { return nil }
            return add(name: name, presets: p)
        }
        guard let b = RiddleFiles.readEnigmaBank(url, for: definition) else { return nil }
        return add(name: b.name.isEmpty ? name : b.name, presets: b.presets)
    }
}

/// Single presets kept for later (drag a preset into the library; drag one back onto a slot)
final class RiddlePresetLibrary {
    struct Item { let name: String; let preset: RiddlePreset; let url: URL? }
    let definition: RiddleDefinition
    let folder: URL?
    private(set) var items: [Item] = []

    init(definition: RiddleDefinition, folder: URL?) {
        self.definition = definition; self.folder = folder
        reload()
    }

    func reload() {
        items = []
        guard let f = folder else { return }
        try? FileManager.default.createDirectory(at: f, withIntermediateDirectories: true, attributes: nil)
        let files = (try? FileManager.default.contentsOfDirectory(at: f, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles])) ?? []
        for u in files.filter({ $0.pathExtension.lowercased() == "riddlepreset" }).sorted(by: { $0.lastPathComponent.lowercased() < $1.lastPathComponent.lowercased() }) {
            guard let d = NSDictionary(contentsOf: u) as? [String: Any], let p = d["preset"] as? RiddlePreset else { continue }
            if let pid = d["PID"] as? Int, pid != definition.pid { continue }
            items.append(Item(name: p["name"] as? String ?? u.deletingPathExtension().lastPathComponent, preset: p, url: u))
        }
    }

    @discardableResult
    func save(_ p: RiddlePreset) -> Bool {
        let name = (p["name"] as? String ?? "Preset").trimmingCharacters(in: .whitespaces)
        guard let f = folder else { items.append(Item(name: name, preset: p, url: nil)); return true }
        var file = name.components(separatedBy: CharacterSet(charactersIn: "/:\\")).joined(separator: "-")
        if file.isEmpty { file = "Preset" }
        var u = f.appendingPathComponent(file + ".riddlepreset"), n = 2
        while FileManager.default.fileExists(atPath: u.path) { u = f.appendingPathComponent("\(file) \(n).riddlepreset"); n += 1 }
        let ok = (["preset": p, "VID": definition.vid, "PID": definition.pid] as NSDictionary).write(to: u, atomically: true)
        reload()
        return ok
    }

    func delete(_ i: Int) {
        guard i < items.count else { return }
        if let u = items[i].url { try? FileManager.default.removeItem(at: u) }
        if folder == nil { items.remove(at: i) } else { reload() }
    }
}
