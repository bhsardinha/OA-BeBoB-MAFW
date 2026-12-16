// OpenAudio Riddle -- the document: the bank list (RiddleBankStore), the bank being edited, undo / redo, the library catalog and the words
// the info bar shows (plan RIDDLE_LIBRARY_PLAN_v2 §4 / §4b). Every edit goes through `mutate`; the Factory bank is read only, as Enigma's ROM.
import Foundation

final class RiddleDocument {
    let definition: RiddleDefinition
    let store: RiddleBankStore
    let catalog: RiddleCatalog
    let presetLibrary: RiddlePresetLibrary
    let ccNames: [Int: String]
    /// One ready-made preset per instrument (RiddleStarter.instrumentPresets), shown in the library's Presets tab by category
    var instrumentPresets: [(category: String, preset: RiddlePreset)] = []

    private(set) var bankIndex: Int
    var current: RiddleBank { return store.banks[bankIndex] }
    var bank: [RiddlePreset] { return current.presets }
    var readOnly: Bool { return current.readOnly }

    var onChange: (() -> Void)?          // values of the current bank
    var onBanks: (() -> Void)?           // the bank list or the selected bank
    var onRefused: (() -> Void)?         // an edit of a read-only bank

    private var undoStack: [[RiddlePreset]] = [], redoStack: [[RiddlePreset]] = []
    private var saveScheduled = false

    init(definition: RiddleDefinition, store: RiddleBankStore, catalog: RiddleCatalog, presetLibrary: RiddlePresetLibrary, bank name: String? = nil) {
        self.definition = definition; self.store = store; self.catalog = catalog; self.presetLibrary = presetLibrary
        var names: [Int: String] = [255: "Off"]
        if let d = NSDictionary(contentsOf: definition.folder.appendingPathComponent("midicc.xml")) as? [String: Any],
           let lib = d["library"] as? [String: Any], let controls = lib["controls"] as? [[String: Any]] {
            for c in controls { if let n = c["MIDICC"] as? Int, let t = c["name"] as? String { names[n] = t } }
        }
        if let gm = catalog.instrument(1) { for p in gm.parameters { if let m = p.message, m < 128, names[m] == nil { names[m] = p.name } } }   // GM names for CCs
        ccNames = names
        bankIndex = store.banks.index { $0.name == name } ?? store.banks.index { $0.kind == .user } ?? 0
    }

    // MARK: banks

    func select(bank i: Int) {
        guard i >= 0, i < store.banks.count, i != bankIndex else { return }
        flush()
        bankIndex = i; undoStack = []; redoStack = []
        onBanks?(); onChange?()
    }

    func select(_ b: RiddleBank) { if let i = store.index(of: b) { select(bank: i) } }

    private func reselect(_ b: RiddleBank) {
        bankIndex = store.index(of: b) ?? min(bankIndex, store.banks.count - 1)
        undoStack = []; redoStack = []
        onBanks?(); onChange?()
    }

    func newBank() { flush(); reselect(store.add(name: "New Bank", presets: store.starter ?? definition.romBank())) }
    func duplicateBank() { flush(); reselect(store.duplicate(current)) }
    @discardableResult func renameBank(_ name: String) -> Bool { let b = current; let ok = store.rename(b, to: name); reselect(b); return ok }
    func deleteBank() {
        guard current.kind != .factory else { return }
        store.delete(current)
        bankIndex = store.banks.index { $0.kind == .user } ?? 0
        undoStack = []; redoStack = []
        if !store.banks.contains(where: { $0.kind == .user }) { reselect(store.add(name: "My Bank", presets: store.starter ?? definition.romBank())); return }
        onBanks?(); onChange?()
    }
    @discardableResult func importBank(_ url: URL) -> Bool {
        guard let b = store.importBank(url) else { return false }
        flush(); reselect(b); return true
    }
    /// Receive: the Keyboard bank gets what the keyboard sent and becomes the current bank
    func received(_ presets: [RiddlePreset]) { flush(); reselect(store.keyboardBank(presets)) }

    // MARK: edits

    @discardableResult
    func mutate(_ f: (inout [RiddlePreset]) -> Void) -> Bool {
        guard !readOnly else { onRefused?(); onChange?(); return false }
        undoStack.append(current.presets)
        if undoStack.count > 200 { undoStack.removeFirst() }
        redoStack = []
        var p = current.presets
        f(&p)
        current.presets = p
        scheduleSave()
        onChange?()
        return true
    }

    var canUndo: Bool { return !undoStack.isEmpty }
    var canRedo: Bool { return !redoStack.isEmpty }
    func undo() { guard let last = undoStack.popLast() else { return }; redoStack.append(current.presets); current.presets = last; scheduleSave(); onChange?() }
    func redo() { guard let next = redoStack.popLast() else { return }; undoStack.append(current.presets); current.presets = next; scheduleSave(); onChange?() }

    private func scheduleSave() {
        guard !saveScheduled else { return }
        saveScheduled = true
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.6) { [weak self] in self?.flush() }
    }
    func flush() { if saveScheduled { saveScheduled = false; store.save(current) } }

    // MARK: values

    private func elements(_ p: Int, _ array: String) -> [RiddleElement] { return p < bank.count ? bank[p][array] as? [RiddleElement] ?? [] : [] }
    func element(_ p: Int, _ c: Int) -> RiddleElement { let e = elements(p, "controls"); return c < e.count ? e[c] : [:] }

    func value(_ p: Int, _ array: String, _ i: Int, _ field: String) -> Int {
        let e = elements(p, array)
        return (i < e.count ? e[i][field] as? Int : nil) ?? definition.defaultValue(array, field)
    }

    /// Stores sparsely, as Enigma: a value equal to the default removes the field. Changing a control by hand drops its library link.
    func set(_ p: Int, _ array: String, _ i: Int, _ field: String, _ v: Int) {
        mutate { bank in
            var e = bank[p][array] as? [RiddleElement] ?? []
            guard i < e.count else { return }
            e[i][field] = v == definition.defaultValue(array, field) ? nil : v
            if array == "controls" && ["MIDICC", "program"].contains(field) { e[i]["origin"] = nil; e[i]["riddle slot"] = nil }
            bank[p][array] = e
        }
    }

    func comment(_ p: Int, _ c: Int) -> String { return element(p, c)["desc"] as? String ?? "" }
    func setComment(_ p: Int, _ c: Int, _ s: String) {
        mutate { bank in
            var e = bank[p]["controls"] as? [RiddleElement] ?? []
            guard c < e.count else { return }
            e[c]["desc"] = s.isEmpty ? nil : s
            bank[p]["controls"] = e
        }
    }

    func name(_ p: Int) -> String { return p < bank.count ? bank[p]["name"] as? String ?? "Preset \(p + 1)" : "" }
    func rename(_ p: Int, _ n: String) { mutate { $0[p]["name"] = n } }
    func isKey(_ control: Int) -> Bool { return control >= definition.buttonSplit }
    func clearControl(_ p: Int, _ c: Int) { mutate { RiddleSetup.clear(c, in: &$0[p]) } }

    /// A preset copied into a slot (drag from the library, another bank or another slot; Paste)
    func put(_ preset: RiddlePreset, at p: Int) {
        guard p < definition.presetCount else { return }
        mutate { bank in bank[p] = store.normalised([preset])[0] }
    }

    // MARK: Enigma's drag and drop (A7 E3 §5: FUN_00012fd4 sources, FUN_000128a6 destinations, `copy.swap`)
    // A plain drop swaps, an Option drop copies; several rows move as a block starting at the drop row. Between banks it is always a copy.

    /// Presets `rows` of bank `from` onto preset `at` of bank `to` (to == current bank for a drop on the preset list)
    func dropPresets(_ rows: [Int], from: Int, to: Int, at: Int, copy: Bool) {
        guard from < store.banks.count, to < store.banks.count, !rows.isEmpty else { return }
        let src = store.banks[from].presets
        let n = definition.presetCount
        if to == bankIndex {
            mutate { bank in
                for (k, r) in rows.sorted().enumerated() where at + k < n && r < src.count {
                    let d = at + k
                    if from == to && !copy { let t = bank[d]; bank[d] = src[r]; bank[r] = t } else { bank[d] = src[r] }
                }
            }
        } else {
            let dest = store.banks[to]
            guard !dest.readOnly else { onRefused?(); return }
            var p = dest.presets
            for (k, r) in rows.sorted().enumerated() where at + k < n && r < src.count { p[at + k] = src[r] }
            dest.presets = p; store.save(dest)
            onBanks?()
        }
    }

    /// A whole bank onto another bank (bank list drop)
    func dropBank(_ from: Int, onto to: Int) {
        guard from != to, from < store.banks.count, to < store.banks.count else { return }
        let dest = store.banks[to]
        guard !dest.readOnly else { onRefused?(); return }
        if to == bankIndex { mutate { $0 = store.normalised(store.banks[from].presets) } }
        else { dest.presets = store.normalised(store.banks[from].presets); store.save(dest); onBanks?() }
    }

    /// Controls `rows` of preset `fromPreset` onto control `at` of preset `p`: swap, or copy with Option. A control that does not accept
    /// the message (MMC onto a knob: the definition's supported cc) is left as it is.
    func dropControls(_ rows: [Int], fromPreset: Int, at: Int, in p: Int, copy: Bool) {
        let n = definition.controls.count
        mutate { bank in
            guard fromPreset < bank.count, p < bank.count else { return }
            let src = bank[fromPreset]["controls"] as? [RiddleElement] ?? []
            var dst = bank[p]["controls"] as? [RiddleElement] ?? []
            func ok(_ e: RiddleElement, _ c: Int) -> Bool {
                let m = e["MIDICC"] as? Int ?? definition.defaultValue("controls", "MIDICC")
                return definition.supported(c).contains(m)
            }
            for (k, r) in rows.sorted().enumerated() where at + k < n && r < src.count && r < dst.count && at + k < dst.count {
                let d = at + k
                if fromPreset == p && !copy {
                    guard r != d, ok(dst[r], d), ok(dst[d], r) else { continue }
                    dst.swapAt(r, d)
                } else {
                    guard ok(src[r], d) else { continue }
                    dst[d] = src[r]
                }
            }
            bank[p]["controls"] = dst
        }
    }

    // MARK: library

    func slots(_ p: Int) -> [RiddleSlot] { return p < bank.count ? RiddleSetup.slots(bank[p]) : [] }
    func slotOf(_ p: Int, _ c: Int) -> Int? { return element(p, c)["riddle slot"] as? Int }

    /// A parameter dropped on a control (Enigma's drop: only if the control accepts the message)
    func canAssign(_ uid: Int, _ index: Int, to c: Int, in p: Int) -> Bool {
        guard let inst = catalog.instrument(uid), p < bank.count else { return false }
        var copy = bank[p]
        return RiddleSetup.assign(inst, index, to: c, in: &copy, def: definition)
    }
    @discardableResult func assign(_ uid: Int, _ index: Int, to c: Int, in p: Int) -> Bool {
        guard let inst = catalog.instrument(uid), canAssign(uid, index, to: c, in: p) else { return false }
        return mutate { _ = RiddleSetup.assign(inst, index, to: c, in: &$0[p], def: definition) }
    }

    /// An instrument dropped on a control: its layout onto that control's row (faders, knobs, joystick, buttons, transport)
    func row(of c: Int) -> String? { return ["faders", "knobs", "joystick", "buttons", "transport"].first { definition.row($0).contains(c) } }
    func canApply(_ uid: Int, at c: Int) -> Bool {
        guard let inst = catalog.instrument(uid), let r = row(of: c) else { return false }
        return !(inst.layout[r] ?? []).isEmpty
    }
    @discardableResult func apply(_ uid: Int, at c: Int, in p: Int) -> Bool {
        guard let inst = catalog.instrument(uid), let r = row(of: c), canApply(uid, at: c) else { return false }
        return mutate { _ = RiddleSetup.applyLayout(inst, row: r, in: &$0[p], def: definition) }
    }

    func setSlotChannel(_ s: Int, _ ch: Int, in p: Int) { mutate { RiddleSetup.setChannel(ch, slot: s, in: &$0[p], catalog: catalog) } }
    func removeSlot(_ s: Int, in p: Int) { mutate { RiddleSetup.removeSlot(s, in: &$0[p]) } }
    func replaceSlot(_ s: Int, with uid: Int, in p: Int) {
        guard let inst = catalog.instrument(uid) else { return }
        mutate { RiddleSetup.replace(slot: s, with: inst, in: &$0[p], def: definition, catalog: catalog) }
    }
    func linkZone(_ z: Int, slot s: Int, in p: Int) { mutate { RiddleSetup.linkZone(z, slot: s, in: &$0[p]) } }
    func conflicts(_ p: Int) -> Set<Int> { return p < bank.count ? RiddleSetup.conflicts(bank[p], def: definition) : [] }

    // MARK: words (info bar, Parameter column)

    func parameterName(_ p: Int, _ c: Int) -> (name: String, linked: Bool)? { return catalog.parameterName(element(p, c), def: definition) }
    func message(_ p: Int, _ c: Int) -> String { return RiddleDescribe.message(element(p, c), def: definition, names: ccNames) }

    func controlInfo(_ p: Int, _ c: Int) -> (title: String, detail: String) {
        guard c < definition.controls.count else { return ("", "") }
        let ctl = definition.controls[c]
        var d = message(p, c)
        if let n = parameterName(p, c) { d += "   " + n.name }
        if let s = slotOf(p, c), s < slots(p).count { d += " · " + slots(p)[s].name }
        let cm = comment(p, c)
        if !cm.isEmpty { d += "   “" + cm + "”" }
        if conflicts(p).contains(c) { d += "   ⚠ same message as another parameter" }
        return (ctl.name, d)
    }
}
