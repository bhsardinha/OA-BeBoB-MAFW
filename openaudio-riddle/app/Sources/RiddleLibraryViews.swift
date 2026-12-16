// OpenAudio Riddle -- the library on screen (plan RIDDLE_LIBRARY_PLAN_v2 §4 / §4b). Classic: Enigma's drawer, "Libraries" over "Controls"
// (A7 E3). Improved: search, category, instruments over parameters, and a Presets tab (Factory, My Presets). Drag a parameter onto a
// control, an instrument onto a row of controls, a preset onto a slot; double-click does the same for the selected control / slot.
import AppKit

extension RiddleDescribe {
    /// A library entry's message without a channel ("CC 74", "Pitch Bend", "MMC Stop", "Note C3", "learn")
    static func short(_ p: RiddleParameter) -> String {
        if p.learn { return "learn" }
        let m = p.fields["MIDICC"] ?? 255, prog = p.fields["program"] ?? 0, lsb = p.fields["lsb"] ?? 0
        // the device list names the message types themselves (no data): show the type number
        if m >= 128 && m != 255 && p.fields["program"] == nil && p.fields["lsb"] == nil { return m == 144 ? "PB" : "#\(m)" }
        switch m {
        case 0...127: return "CC \(m)"
        case 144: return "PB"
        case 145: return "Program \(prog)"
        case 146: return "CC \(prog) on/off"
        case 147, 148: return "Note \(note(prog))"
        case 149: return "MMC " + (mmc[lsb] ?? "\(lsb)")
        case 255: return "Off"
        default: return "#\(m)"
        }
    }
}

/// Shared by both library views: the catalog in Enigma's order, filtered by text and category
final class LibraryModel {
    let doc: RiddleDocument
    var search = "" { didSet { refilter() } }
    /// Every view showing this model reloads on a change (the Classic drawer and the Improved panel share it; a hidden table that is not
    /// reloaded still lays out and asked for rows that no longer existed: crash 2026-12-15)
    var observers: [() -> Void] = []
    /// True while the views follow a change: their own selection callbacks must not set the model again (stack overflow, 2026-12-15)
    private(set) var syncing = false
    private func changed() {
        guard !syncing else { return }
        syncing = true; observers.forEach { $0() }; syncing = false
    }
    func select(_ i: RiddleInstrument) { if !syncing && selected !== i { selected = i } }
    func instrument(at r: Int) -> RiddleInstrument? { return r >= 0 && r < instruments.count ? instruments[r] : nil }
    func parameter(at r: Int) -> (RiddleInstrument, Int)? {
        guard let i = selected, r >= 0, r < parameters.count, parameters[r] < i.parameters.count else { return nil }
        return (i, parameters[r])
    }
    var category = "" { didSet { refilter() } }
    private(set) var instruments: [RiddleInstrument] = []
    /// Only a different instrument counts as a change (a view following the model re-selects the same row: no loop)
    var selected: RiddleInstrument? { didSet { if selected !== oldValue { refilterParameters(); changed() } } }
    private(set) var parameters: [Int] = []          // indices into selected.parameters

    init(doc: RiddleDocument) { self.doc = doc; refilter() }

    var categories: [String] { return Array(Set(doc.catalog.instruments.map { $0.category })).sorted() }

    private func matches(_ s: String) -> Bool { return search.isEmpty || s.range(of: search, options: .caseInsensitive) != nil }

    func refilter() {
        instruments = doc.catalog.byPriority.filter { i in
            (category.isEmpty || i.category == category) && (matches(i.name) || matches(i.vendor) || i.parameters.contains { matches($0.name) })
        }
        if let s = selected, !instruments.contains(where: { $0 === s }) { selected = nil } else { refilterParameters(); changed() }
    }

    func refilterParameters() {
        guard let s = selected else { parameters = []; return }
        let byName = matches(s.name) || matches(s.vendor)
        parameters = s.parameters.indices.filter { byName || matches(s.parameters[$0].name) }
    }

    func info(_ i: RiddleInstrument) -> InfoText {
        let kind = i.source == .enigma ? "" : (i.provenance == "learn" ? "learn" : (i.provenance == "community" ? "CCs from forum reports" : "CCs from the manual"))
        var d = [i.vendor, i.category, "\(i.parameters.count) parameters", kind].filter { !$0.isEmpty }.joined(separator: " · ")
        if let s = i.sources.first { d += "   " + s }
        return InfoText(i.name, d, hint: "Drag onto a row of controls")
    }

    func info(_ i: RiddleInstrument, _ k: Int) -> InfoText {
        let p = i.parameters[k]
        return InfoText(RiddleCatalog.join(i, p), [RiddleDescribe.short(p), p.desc].filter { !$0.isEmpty }.joined(separator: " · "), hint: "Drag onto a control")
    }

    func dragInstrument(_ i: RiddleInstrument) -> NSPasteboardItem { return RiddleDrag.item(RiddleDrag.instrument, "\(i.uid)") }
    func dragParameter(_ i: RiddleInstrument, _ k: Int) -> NSPasteboardItem { return RiddleDrag.item(RiddleDrag.parameter, "\(i.uid):\(k)") }
}

// MARK: - Classic: Enigma's drawer

final class ClassicLibraryDrawer: FlippedView {
    let model: LibraryModel
    private let libCaption = makeLabel("Libraries:", size: 11, weight: .medium, color: Theme.text2)
    private let ctlCaption = makeLabel("Controls:", size: 11, weight: .medium, color: Theme.text2)
    let libraries = RiddleTable(columns: [.init("name", flexible: true)], header: false, rowHeight: 16, stripes: false)
    let controls = RiddleTable(columns: [.init("name", width: 140, flexible: true), .init("msg", width: 58, align: .right, mono: true)],
                               header: false, rowHeight: 16, stripes: true)
    var onAssign: ((Int, Int) -> Void)?           // uid, parameter index: double-click

    init(model: LibraryModel) {
        self.model = model
        super.init(frame: .zero)
        [libCaption, ctlCaption, libraries, controls].forEach { addSubview($0) }
        libraries.fontSize = 11; controls.fontSize = 11
        libraries.count = { [weak self] in self?.model.instruments.count ?? 0 }
        libraries.text = { [weak self] r, _ in self?.model.instrument(at: r)?.name ?? "" }
        libraries.onSelect = { [weak self] r in guard let me = self, let i = me.model.instrument(at: r) else { return }; me.model.select(i) }
        libraries.onHover = { [weak self] r in guard let me = self else { return }; InfoHub.shared.hover = r.flatMap { me.model.instrument(at: $0) }.map { me.model.info($0) } }
        libraries.drag = { [weak self] r in guard let me = self, let i = me.model.instrument(at: r) else { return nil }; return me.model.dragInstrument(i) }
        controls.count = { [weak self] in self?.model.parameters.count ?? 0 }
        controls.text = { [weak self] r, col in
            guard let me = self, let (i, k) = me.model.parameter(at: r) else { return "" }
            let p = i.parameters[k]
            return col == "name" ? p.name : RiddleDescribe.short(p)
        }
        controls.colour = { _, col in col == "msg" ? Theme.text3 : nil }
        controls.onHover = { [weak self] r in
            guard let me = self else { return }
            InfoHub.shared.hover = r.flatMap { me.model.parameter(at: $0) }.map { me.model.info($0.0, $0.1) }
        }
        controls.drag = { [weak self] r in guard let me = self, let (i, k) = me.model.parameter(at: r) else { return nil }; return me.model.dragParameter(i, k) }
        controls.onDoubleClick = { [weak self] r in guard let me = self, let (i, k) = me.model.parameter(at: r) else { return }; me.onAssign?(i.uid, k) }
        model.observers.append { [weak self] in self?.syncFromModel() }
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    /// The shared model changed (here or in the other layout's panel): show the same list and selection
    func syncFromModel() {
        libraries.reload(); controls.reload()
        if let s = model.selected, let r = model.instruments.index(where: { $0 === s }), libraries.selected != r { libraries.selected = r }
    }

    func reload() {
        libraries.reload(); controls.reload()
        if model.selected == nil, !model.instruments.isEmpty { model.selected = model.instruments[0]; libraries.selected = 0; controls.reload() }
    }

    override func draw(_ dirtyRect: NSRect) { Theme.sidebar.setFill(); bounds.fill(); Theme.hairline.setFill(); NSRect(x: 0, y: 0, width: 1, height: bounds.height).fill() }

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        let p: CGFloat = 12, lh = min(190, s.height * 0.3)
        libCaption.frame = NSRect(x: p, y: 10, width: s.width - 2 * p, height: 16)
        libraries.frame = NSRect(x: p, y: 30, width: s.width - 2 * p, height: lh)
        ctlCaption.frame = NSRect(x: p, y: 30 + lh + 10, width: s.width - 2 * p, height: 16)
        controls.frame = NSRect(x: p, y: 30 + lh + 30, width: s.width - 2 * p, height: s.height - (30 + lh + 30) - p)
    }
}

// MARK: - Improved: search, category, presets

final class ImprovedLibraryPanel: FlippedView {
    let model: LibraryModel
    let doc: RiddleDocument
    let tabs = SegmentedBar(items: [.text("Parameters"), .text("Presets")], segmentWidth: 110)
    private let search = NSSearchField()
    private let category = NSPopUpButton(frame: .zero, pullsDown: false)
    let instruments = RiddleTable(columns: [.init("name", width: 170, flexible: true), .init("cat", width: 80, align: .right)], header: false, rowHeight: 22)
    let parameters = RiddleTable(columns: [.init("name", width: 170, flexible: true), .init("msg", width: 80, align: .right, mono: true)], header: false, rowHeight: 20)
    let presets = RiddleTable(columns: [.init("name", width: 200, flexible: true)], header: false, rowHeight: 20)
    var onAssign: ((Int, Int) -> Void)?           // uid, index: double-click a parameter
    var onApply: ((Int) -> Void)?                 // uid: double-click an instrument
    var onPreset: ((RiddlePreset) -> Void)?       // double-click a preset

    /// Presets tab rows: group headers and items
    private enum Row { case group(String), bank(Int, Int), mine(Int), instrument(Int) }
    private var rows: [Row] = []

    init(model: LibraryModel, doc: RiddleDocument) {
        self.model = model; self.doc = doc
        super.init(frame: .zero)
        search.placeholderString = "Search"; search.sendsSearchStringImmediately = true; search.target = self; search.action = #selector(searched)
        search.focusRingType = .none
        category.target = self; category.action = #selector(categoryChosen)
        [tabs, search, category, instruments, parameters, presets].forEach { addSubview($0) }
        tabs.onSelect = { [weak self] _ in self?.layoutTab() }

        instruments.count = { [weak self] in self?.model.instruments.count ?? 0 }
        instruments.text = { [weak self] r, col in guard let me = self, let i = me.model.instrument(at: r) else { return "" }; return col == "name" ? i.name : i.category }
        instruments.colour = { _, col in col == "cat" ? Theme.text3 : nil }
        instruments.onSelect = { [weak self] r in guard let me = self, let i = me.model.instrument(at: r) else { return }; me.model.select(i) }
        instruments.onHover = { [weak self] r in guard let me = self else { return }; InfoHub.shared.hover = r.flatMap { me.model.instrument(at: $0) }.map { me.model.info($0) } }
        instruments.drag = { [weak self] r in guard let me = self, let i = me.model.instrument(at: r) else { return nil }; return me.model.dragInstrument(i) }
        instruments.onDoubleClick = { [weak self] r in guard let me = self, let i = me.model.instrument(at: r) else { return }; me.onApply?(i.uid) }

        parameters.count = { [weak self] in self?.model.parameters.count ?? 0 }
        parameters.text = { [weak self] r, col in
            guard let me = self, let (i, k) = me.model.parameter(at: r) else { return "" }
            let p = i.parameters[k]
            return col == "name" ? p.name : RiddleDescribe.short(p)
        }
        parameters.colour = { _, col in col == "msg" ? Theme.text3 : nil }
        parameters.onHover = { [weak self] r in guard let me = self else { return }; InfoHub.shared.hover = r.flatMap { me.model.parameter(at: $0) }.map { me.model.info($0.0, $0.1) } }
        parameters.drag = { [weak self] r in guard let me = self, let (i, k) = me.model.parameter(at: r) else { return nil }; return me.model.dragParameter(i, k) }
        parameters.onDoubleClick = { [weak self] r in guard let me = self, let (i, k) = me.model.parameter(at: r) else { return }; me.onAssign?(i.uid, k) }
        model.observers.append { [weak self] in
            guard let me = self else { return }
            me.instruments.reload(); me.parameters.reload()
            if let s = me.model.selected, let r = me.model.instruments.index(where: { $0 === s }), me.instruments.selected != r { me.instruments.selected = r }
        }

        presets.count = { [weak self] in self?.rows.count ?? 0 }
        presets.isGroup = { [weak self] r in guard let rows = self?.rows, r < rows.count else { return false }; if case .group(_) = rows[r] { return true }; return false }
        presets.text = { [weak self] r, _ in
            guard let me = self, r < me.rows.count else { return "" }
            switch me.rows[r] {
            case .group(let g): return g
            case .bank(let b, let i): return me.doc.store.banks[b].presets[i]["name"] as? String ?? ""
            case .instrument(let i): return me.doc.instrumentPresets[i].preset["name"] as? String ?? ""
            case .mine(let i): return me.doc.presetLibrary.items[i].name
            }
        }
        presets.willDrag = { [weak self] r in RiddleDrag.presetPayload = self?.preset(r) }
        presets.drag = { [weak self] r in self?.preset(r) == nil ? nil : RiddleDrag.item(RiddleDrag.preset, "library") }
        presets.onHover = { [weak self] r in
            guard let me = self, let r = r, let p = me.preset(r) else { InfoHub.shared.hover = nil; return }
            let n = RiddleSetup.slots(p).map { $0.name }
            InfoHub.shared.hover = InfoText(p["name"] as? String ?? "", n.isEmpty ? "" : n.joined(separator: " · "), hint: "Drag onto a preset slot")
        }
        presets.onDoubleClick = { [weak self] r in if let p = self?.preset(r) { self?.onPreset?(p) } }
        presets.accept([RiddleDrag.preset])
        presets.canDrop = { _, _ in RiddleDrag.presetPayload != nil }
        presets.drop = { [weak self] _, _ in
            guard let me = self, let p = RiddleDrag.presetPayload else { return false }
            me.doc.presetLibrary.save(p); me.reloadPresets(); return true
        }
        presets.table.onKeyDelete = { [weak self] in
            guard let me = self, me.presets.selected >= 0, case .mine(let i) = me.rows[me.presets.selected] else { return }
            me.doc.presetLibrary.delete(i); me.reloadPresets()
        }
        reloadCategories()
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    private func preset(_ r: Int) -> RiddlePreset? {
        guard r >= 0, r < rows.count else { return nil }
        switch rows[r] {
        case .group: return nil
        case .bank(let b, let i): return doc.store.banks[b].presets[i]
        case .instrument(let i): return i < doc.instrumentPresets.count ? doc.instrumentPresets[i].preset : nil
        case .mine(let i): return doc.presetLibrary.items[i].preset
        }
    }

    func reloadCategories() {
        category.removeAllItems()
        category.addItem(withTitle: "All")
        category.addItems(withTitles: model.categories)
    }

    func reloadPresets() {
        rows = []
        for (b, bank) in doc.store.banks.enumerated() where bank.readOnly {
            rows += [.group(bank.name.uppercased())] + (0..<bank.presets.count).map { Row.bank(b, $0) }
        }
        var lastCategory = ""
        for (i, ip) in doc.instrumentPresets.enumerated() {
            if ip.category != lastCategory { rows.append(.group(ip.category.uppercased())); lastCategory = ip.category }
            rows.append(.instrument(i))
        }
        rows += [.group("MY PRESETS")] + (0..<doc.presetLibrary.items.count).map { Row.mine($0) }
        presets.reload()
    }

    func reload() {
        instruments.reload(); parameters.reload(); reloadPresets()
        if model.selected == nil, !model.instruments.isEmpty { model.selected = model.instruments[0]; instruments.selected = 0; parameters.reload() }
    }

    @objc private func searched() { model.search = search.stringValue; instruments.reload(); parameters.reload() }
    @objc private func categoryChosen() {
        model.category = category.indexOfSelectedItem <= 0 ? "" : (category.titleOfSelectedItem ?? "")
        instruments.reload(); parameters.reload()
    }

    override func draw(_ dirtyRect: NSRect) { Theme.sidebar.setFill(); bounds.fill(); Theme.hairline.setFill(); NSRect(x: 0, y: 0, width: 1, height: bounds.height).fill() }

    private func layoutTab() {
        let params = tabs.selected == 0
        [search, category, instruments, parameters].forEach { $0.isHidden = !params }
        presets.isHidden = params
    }

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        let p: CGFloat = 12, w = s.width - 2 * p
        tabs.setFrameOrigin(NSPoint(x: ((s.width - tabs.frame.width) / 2).rounded(), y: 10))
        search.frame = NSRect(x: p, y: 50, width: w * 0.58, height: 24)
        category.frame = NSRect(x: p + w * 0.6, y: 49, width: w * 0.4, height: 26)
        let top: CGFloat = 84, ih = (s.height - top - p) * 0.42
        instruments.frame = NSRect(x: p, y: top, width: w, height: ih)
        parameters.frame = NSRect(x: p, y: top + ih + 8, width: w, height: s.height - top - ih - 8 - p)
        presets.frame = NSRect(x: p, y: 50, width: w, height: s.height - 50 - p)
        layoutTab()
    }
}
