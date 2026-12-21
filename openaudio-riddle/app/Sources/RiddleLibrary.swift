// OpenAudio Riddle -- the parameter library (plan RIDDLE_LIBRARY_PLAN_v1 §3, L1): instruments and their parameters from Enigma 1.2.2's `.ell`
// libraries (A7 E2-library.md, R153), Riddle's own libraries and the user's (`.riddlelib`). A `.riddlelib` is the same plist as an `.ell`'s
// definition.xml (`{"library": {…, "controls": [{name, desc, control}]}}`) plus: vendor, category, kind (fixed / learn), provenance, and per
// entry group, role and learn. One entry = one control's message (Enigma's `control` string).
import Foundation

struct RiddleParameter {
    let name: String
    let desc: String
    /// The fields the entry writes (control string): MIDICC, msb, lsb, program, channel. Absent = left as it is ("-").
    let fields: [String: Int]
    /// No fixed message (the plug-in learns it): Riddle picks a free CC per channel (RiddleSetup.learnPool)
    let learn: Bool
    let group: String
    /// What the parameter is, across instruments ("cutoff", "dynamics", "play"): swapping the instrument of a slot remaps by role
    let role: String
    var message: Int? { return learn ? nil : fields["MIDICC"] }
}

final class RiddleInstrument {
    enum Source: String { case enigma, riddle, user }
    let uid: Int                     // Enigma's library `unique id` (Enigma 1-2890, Riddle 20000-29999, user 30000-32767)
    let name: String, shortName: String, vendor: String, category: String
    let priority: Int
    let source: Source
    let provenance: String
    /// Where the numbers come from (Riddle's libraries: manual / forum references, PRESETS_RESEARCH_v1)
    var sources: [String] = []
    /// false: no ready-made preset from this library (riddle.xml `preset`; user, 2026-12-20: generic tables and tables that drive a host app)
    var readyPreset = true
    let parameters: [RiddleParameter]
    /// Suggested layout: control row ("faders", "knobs", "joystick", "buttons", "transport", "wheels") -> parameter roles, in order
    let layout: [String: [String]]
    let url: URL?

    init(uid: Int, name: String, shortName: String, vendor: String, category: String, priority: Int, source: Source, provenance: String,
         parameters: [RiddleParameter], layout: [String: [String]], url: URL?) {
        self.uid = uid; self.name = name; self.shortName = shortName; self.vendor = vendor; self.category = category
        self.priority = priority; self.source = source; self.provenance = provenance; self.parameters = parameters; self.layout = layout; self.url = url
    }

    var isLearn: Bool { for p in parameters where p.learn { return true }; return false }

    /// Enigma's `origin`: (library unique id << 16) | entry index (E2 §2, FUN_0000fc6a)
    func origin(_ index: Int) -> Int { return uid << 16 | index }
    static func split(origin: Int) -> (uid: Int, index: Int) { return (origin >> 16, origin & 0xffff) }

    func parameter(role: String) -> Int? { return parameters.index { $0.role == role } }
}

enum RiddleLibrary {
    static let riddleUIDs = 20000...29999, userUIDs = 30000...32767
    /// The definition's own list (`midicc.xml`, "Ozonic Controllers": the messages 128-154 and Off) has no unique id; Riddle gives it 19999
    /// and priority 0 so it comes first, as in Enigma's drawer (A7 E3)
    static let deviceUID = 19999

    static func deviceInstrument(_ def: RiddleDefinition) -> RiddleInstrument? {
        guard var lib = readPlist(def.folder.appendingPathComponent("midicc.xml")) else { return nil }
        lib["unique id"] = deviceUID; lib["priority"] = 0; lib["category"] = def.name
        if lib["short name"] == nil { lib["short name"] = "" }
        return instrument(lib, vendor: def.manufacturer, source: .enigma, url: nil)
    }

    /// Enigma's control string: `midicc=149 channel=127 msb=- lsb=1` -> [MIDICC: 149, channel: 127, lsb: 1]; nil for a template (`midicc=CC#`)
    static func parseControl(_ s: String) -> [String: Int]? {
        var out: [String: Int] = [:]
        for part in s.split(separator: " ") {
            let kv = part.split(separator: "=", maxSplits: 1).map(String.init)
            guard kv.count == 2 else { continue }
            let key = kv[0].lowercased() == "midicc" ? "MIDICC" : kv[0].lowercased()
            guard ["MIDICC", "msb", "lsb", "program", "channel"].contains(key) else { continue }
            if kv[1] == "-" || kv[1].isEmpty { continue }            // "-" (MMC) and "" (the definition's midicc.xml: `msb= lsb=`) = unset
            guard let v = Int(kv[1]) else { return nil }
            out[key] = v
        }
        return out["MIDICC"] == nil ? nil : out
    }

    static func controlString(_ f: [String: Int]) -> String {
        return ["MIDICC", "channel", "program", "msb", "lsb"].compactMap { k in f[k].map { "\(k == "MIDICC" ? "midicc" : k)=\($0)" } }.joined(separator: " ")
    }

    /// Stray text after a closing tag (Novation V-Station line 96: `</string> mikemorework`) is dropped so Foundation can read the plist
    static func repair(_ data: Data) -> Data {
        guard var s = String(data: data, encoding: .utf8) ?? String(data: data, encoding: .isoLatin1) else { return data }
        guard let re = try? NSRegularExpression(pattern: "(</(string|integer|key|real|date|data)>)[ \\t]*[^\\s<][^<\\n]*", options: []) else { return data }
        s = re.stringByReplacingMatches(in: s, options: [], range: NSRange(location: 0, length: (s as NSString).length), withTemplate: "$1")
        return s.data(using: .utf8) ?? data
    }

    /// riddle.xml beside an .ell's definition.xml (Riddle's catalog, user 2026-12-15: definition.xml stays exactly Enigma's schema): library
    /// keys (vendor, category, provenance, sources, layout) and, per control in the same order, role / group / learn
    static func merge(_ lib: [String: Any], _ extra: URL) -> [String: Any] {
        guard let d = NSDictionary(contentsOf: extra) as? [String: Any], let r = d["riddle"] as? [String: Any] else { return lib }
        var out = lib
        for (k, v) in r where k != "controls" { out[k] = v }
        if var cs = lib["controls"] as? [[String: Any]], let xs = r["controls"] as? [[String: Any]] {
            for i in cs.indices where i < xs.count { for (k, v) in xs[i] { cs[i][k] = v } }
            out["controls"] = cs
        }
        return out
    }

    static func readPlist(_ url: URL) -> [String: Any]? {
        guard let data = try? Data(contentsOf: url) else { return nil }
        for d in [data, repair(data)] {
            // `try?` then a separate cast: the same code on Swift 4.1 (nested optional) and Swift 5
            if let any = try? PropertyListSerialization.propertyList(from: d, options: [], format: nil), let p = any as? [String: Any],
               let lib = p["library"] as? [String: Any] {
                return lib
            }
        }
        return nil
    }

    /// One instrument from a library dictionary (`.ell` definition.xml or `.riddlelib`)
    static func instrument(_ lib: [String: Any], vendor: String, source: RiddleInstrument.Source, url: URL?) -> RiddleInstrument? {
        guard let uid = lib["unique id"] as? Int, uid > 0, uid < 32768, let name = lib["name"] as? String else { return nil }
        var params: [RiddleParameter] = []
        for c in lib["controls"] as? [[String: Any]] ?? [] {
            let learn = c["learn"] as? Bool ?? false
            let ctl = c["control"] as? String ?? ""
            var fields: [String: Int] = [:]
            if !learn { guard let f = parseControl(ctl) else { continue }; fields = f }
            else if let f = parseControl(ctl) { fields = f }
            let pname = c["name"] as? String ?? ""
            params.append(RiddleParameter(name: pname, desc: c["desc"] as? String ?? "", fields: fields, learn: learn,
                                          group: c["group"] as? String ?? "", role: c["role"] as? String ?? pname.lowercased()))
        }
        guard !params.isEmpty else { return nil }
        let inst = RiddleInstrument(uid: uid, name: name, shortName: lib["short name"] as? String ?? name,
                                vendor: lib["vendor"] as? String ?? vendor, category: lib["category"] as? String ?? (source == .enigma ? "Enigma" : "Generic"),
                                priority: lib["priority"] as? Int ?? 500, source: source, provenance: lib["provenance"] as? String ?? "",
                                parameters: params, layout: lib["layout"] as? [String: [String]] ?? [:], url: url)
        inst.sources = lib["sources"] as? [String] ?? []
        inst.readyPreset = lib["preset"] as? Bool ?? true
        return inst
    }

    /// Every library under a folder: `.ell` folders (definition.xml; vendor folders nest them) and `.riddlelib` files. Unreadable ones are
    /// listed in `skipped` (Enigma 1.2.2: the 3D Chorus template, the empty MIDI CC toggle).
    static func load(_ folder: URL, source: RiddleInstrument.Source) -> (instruments: [RiddleInstrument], skipped: [String]) {
        var out: [RiddleInstrument] = [], skipped: [String] = []
        let fm = FileManager.default
        func walk(_ dir: URL, vendor: String) {
            guard let items = try? fm.contentsOfDirectory(at: dir, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles]) else { return }
            for u in items.sorted(by: { $0.lastPathComponent < $1.lastPathComponent }) {
                let ext = u.pathExtension.lowercased(), base = u.deletingPathExtension().lastPathComponent
                if ext == "riddlelib" {
                    if let lib = readPlist(u), let i = instrument(lib, vendor: vendor, source: source, url: u) { out.append(i) } else { skipped.append(u.lastPathComponent) }
                } else if ext == "ell" {
                    let def = u.appendingPathComponent("definition.xml")
                    if fm.fileExists(atPath: def.path) {
                        if let lib = readPlist(def), let i = instrument(merge(lib, u.appendingPathComponent("riddle.xml")), vendor: vendor, source: source, url: def) {
                            out.append(i)
                        } else { skipped.append(u.lastPathComponent) }
                    }
                    let nested = (try? fm.contentsOfDirectory(at: u, includingPropertiesForKeys: nil, options: [.skipsHiddenFiles]))?.filter { $0.pathExtension.lowercased() == "ell" } ?? []
                    if !nested.isEmpty { walk(u, vendor: base) }
                    else if !fm.fileExists(atPath: def.path) { skipped.append(u.lastPathComponent) }
                } else {
                    var isDir: ObjCBool = false
                    if fm.fileExists(atPath: u.path, isDirectory: &isDir), isDir.boolValue { walk(u, vendor: base) }
                }
            }
        }
        walk(folder, vendor: "")
        return (out, skipped)
    }

    /// Writes an instrument in Enigma's layout (user, 2026-12-15): <root>/<Vendor>.ell/<Name>.ell/definition.xml in exactly Enigma's schema and
    /// key order, riddle.xml beside it (tools/libraries/ell.py writes the same). Returns the product folder.
    @discardableResult
    static func write(_ i: RiddleInstrument, root: URL) -> URL? {
        func safe(_ s: String) -> String { return s.components(separatedBy: CharacterSet(charactersIn: "/:\\")).joined(separator: "-").trimmingCharacters(in: .whitespaces) }
        let editor = i.vendor + " default toggle"
        let controls: [NSDictionary] = i.parameters.map { p in
            let ctl = p.learn || p.fields.isEmpty ? "midicc=255" : controlString(p.fields)
            let d = NSMutableDictionary()
            d["MIDICC"] = p.learn ? 255 : (p.fields["MIDICC"] ?? 255); d["name"] = p.name; d["desc"] = p.desc.isEmpty ? (p.learn ? "learn" : "") : p.desc
            d["control"] = ctl; d["Button"] = editor
            return d
        }
        let editors: [[String: Any]] = [["name": editor, "values": [["name": "Toggle Value 1", "type": "unsigned7", "control": "msb:0-7"],
                                                                     ["name": "Toggle Value 2", "type": "unsigned7", "control": "lsb:0-7"]]]]
        let lib = NSMutableDictionary()
        lib["name"] = i.name; lib["short name"] = String(i.shortName.prefix(24)); lib["description"] = i.vendor + " " + i.category
        lib["unique id"] = i.uid; lib["priority"] = i.priority; lib["editors"] = editors; lib["controls"] = controls
        var extra: [String: Any] = ["vendor": i.vendor, "category": i.category, "provenance": i.provenance, "sources": i.sources, "layout": i.layout,
                                    "controls": i.parameters.map { p -> [String: Any] in
                                        var c: [String: Any] = ["role": p.role]
                                        if !p.group.isEmpty { c["group"] = p.group }
                                        if p.learn { c["learn"] = true }
                                        return c }]
        if !i.readyPreset { extra["preset"] = false }
        let dir = root.appendingPathComponent(safe(i.vendor.isEmpty ? "User" : i.vendor) + ".ell").appendingPathComponent(safe(i.name) + ".ell")
        do { try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true, attributes: nil) } catch { return nil }
        guard (["library": lib] as NSDictionary).write(to: dir.appendingPathComponent("definition.xml"), atomically: true),
              (["riddle": extra] as NSDictionary).write(to: dir.appendingPathComponent("riddle.xml"), atomically: true) else { return nil }
        return dir
    }
}

/// All instruments the app knows, by unique id (Enigma's, Riddle's, the user's). A uid seen twice keeps the first source loaded.
final class RiddleCatalog {
    private(set) var instruments: [RiddleInstrument] = []
    private var byUID: [Int: RiddleInstrument] = [:]
    private(set) var skipped: [String] = []
    /// Enigma's display order: priority (device list 0, GM 200, …, vendors 500), then name; Enigma's guess walks this order
    private(set) var byPriority: [RiddleInstrument] = []
    var guessCache: [String: String] = [:]

    private func changed() {
        byPriority = instruments.sorted { $0.priority != $1.priority ? $0.priority < $1.priority : $0.name.lowercased() < $1.name.lowercased() }
        guessCache = [:]
    }

    func add(_ folder: URL, source: RiddleInstrument.Source) {
        let r = RiddleLibrary.load(folder, source: source)
        skipped += r.skipped
        for i in r.instruments where byUID[i.uid] == nil { byUID[i.uid] = i; instruments.append(i) }
        changed()
    }

    func add(_ i: RiddleInstrument) { if byUID[i.uid] == nil { byUID[i.uid] = i; instruments.append(i); changed() } }

    func instrument(_ uid: Int) -> RiddleInstrument? { return byUID[uid] }

    func parameter(origin: Int) -> (RiddleInstrument, RiddleParameter)? {
        let (uid, idx) = RiddleInstrument.split(origin: origin)
        guard let i = byUID[uid], idx < i.parameters.count else { return nil }
        return (i, i.parameters[idx])
    }

    /// Next free uid for a user library
    func freeUserUID() -> Int? { for u in RiddleLibrary.userUIDs where byUID[u] == nil { return u }; return nil }
}
