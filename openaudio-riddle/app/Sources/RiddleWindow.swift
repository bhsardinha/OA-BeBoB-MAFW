// OpenAudio Riddle -- the window (plan RIDDLE_LIBRARY_PLAN_v2; user 2026-12-14: "a very familiar one and an improved one").
// Classic = Enigma 1.2.2's arrangement (A7 E3): toolbar, bank list over the numbered presets with + and refresh, the picture (or the list,
// ⌘B) with the three zone rows below, the library drawer, the floating Editor (⌘I). Improved = bank menu and A1-B10, the preset name and the
// setup's instruments over the picture, Picture / List, the editor tabs, the library panel with search and presets. Both: the info bar.
import AppKit

final class RiddleWindowController: NSObject, NSWindowDelegate {
    enum Layout: Int { case classic = 0, improved = 1 }

    let window: NSWindow
    let doc: RiddleDocument
    private let root = FillView(Theme.surface)
    // header
    private let header = FillView(Theme.raised)
    private let titleLabel = makeLabel("", size: 14, weight: .semibold, color: Theme.text)
    private let status = makeLabel("", size: 12, color: Theme.text2)
    private let nameBox = FillView(Theme.well)
    private let nameBoxTitle = makeLabel("", size: 12, weight: .semibold, color: Theme.text)
    let layoutBar = SegmentedBar(items: [.text("Classic"), .text("Improved")], segmentWidth: 84)
    private let receiveB = FlatButton("Receive"), sendB = FlatButton("Send"), sendAllB = FlatButton("Send All")
    private let editorB = FlatButton("Editor"), libraryB = FlatButton("Library")
    // left
    private let bankTable = RiddleTable(columns: [.init("icon", width: 14, align: .center), .init("name", width: 180, flexible: true)], header: false, rowHeight: 18)
    let presetTable: RiddleTable
    private let newBankB = FlatButton("+"), refreshB = FlatButton("↻")
    private let bankPopup = NSPopUpButton(frame: .zero, pullsDown: false)
    private let bankMenuB = FlatButton("⋯")
    // centre
    let picture: DevicePictureView
    private let listScroll = NSScrollView()
    let controlList: ControlListView
    private let zoneRows: KeyboardZonesView
    private let nameField = NSTextField()
    private let chips: InstrumentChips
    let viewBar = SegmentedBar(items: [.text("Picture"), .text("List")], segmentWidth: 72)
    let pages = SegmentedBar(items: [.text("Control"), .text("Zones"), .text("Global")], segmentWidth: 84)
    private let controlEditor: ControlEditor
    private let zonesP: ZonesView, globalP: GlobalView
    // right, bottom
    private let libraryModel: LibraryModel
    let drawer: ClassicLibraryDrawer
    let libraryPanel: ImprovedLibraryPanel
    private let infoBar = InfoBar(frame: .zero)
    let editorPanel: ClassicEditorPanel

    var session: RiddleSession?
    var selectedPreset = 0 { didSet { refresh() } }
    var selectedControl = 0
    private(set) var layoutMode: Layout = .improved
    var listMode = false { didSet { layout(); refresh() } }
    /// L4: the learn sheet (set by the app delegate, with Riddle's virtual source) and the picture's name labels (View > Show Names on Picture)
    var learnSheet: LearnSheetPanel?
    var badgeNames = false { didSet { picture.staggerBadges = badgeNames } }
    var libraryVisible = true { didSet { layout() } }
    var onReceive: (() -> Void)?, onSend: ((Bool) -> Void)?, onFind: (() -> Void)?
    private var copiedPreset: RiddlePreset?

    init(doc: RiddleDocument) {
        self.doc = doc
        presetTable = RiddleTable(columns: [.init("num", width: 26, align: .right, mono: true), .init("name", width: 170, flexible: true)], header: true, rowHeight: 18, stripes: true)
        picture = DevicePictureView(definition: doc.definition)
        controlList = ControlListView(doc: doc)
        zoneRows = KeyboardZonesView(definition: doc.definition)
        chips = InstrumentChips(doc: doc)
        controlEditor = ControlEditor(doc: doc)
        zonesP = ZonesView(doc: doc); globalP = GlobalView(doc: doc)
        libraryModel = LibraryModel(doc: doc)
        drawer = ClassicLibraryDrawer(model: libraryModel)
        libraryPanel = ImprovedLibraryPanel(model: libraryModel, doc: doc)
        editorPanel = ClassicEditorPanel(doc: doc)
        window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 1340, height: 820), styleMask: [.titled, .closable, .miniaturizable, .resizable], backing: .buffered, defer: false)
        super.init()
        window.title = "OpenAudio Riddle"
        window.appearance = NSAppearance(named: .vibrantDark)
        window.backgroundColor = Theme.surface
        window.minSize = NSSize(width: 1300, height: 720)
        window.acceptsMouseMovedEvents = true
        window.delegate = self
        window.contentView = root
        zoneRows.rows = true

        nameField.font = Theme.font(15, .semibold); nameField.textColor = Theme.text; nameField.isBordered = false; nameField.drawsBackground = false
        nameField.focusRingType = .none; nameField.target = self; nameField.action = #selector(renamed)
        listScroll.documentView = controlList; listScroll.drawsBackground = false; listScroll.hasVerticalScroller = true; listScroll.hasHorizontalScroller = true
        listScroll.autohidesScrollers = true; listScroll.borderType = .noBorder
        [header, bankTable, presetTable, newBankB, refreshB, bankPopup, bankMenuB, picture, listScroll, zoneRows, nameField, chips, viewBar, pages,
         controlEditor, zonesP, globalP, drawer, libraryPanel, infoBar].forEach { root.addSubview($0) }
        [titleLabel, nameBox, status, layoutBar, receiveB, sendB, sendAllB, editorB, libraryB].forEach { header.addSubview($0) }   // status over the name box
        nameBox.addSubview(nameBoxTitle); nameBoxTitle.alignment = .center
        titleLabel.stringValue = doc.definition.name

        wireHeader(); wireBanks(); wirePresets(); wireControls(); wireLibrary()
        doc.onChange = { [weak self] in self?.refresh() }
        doc.onBanks = { [weak self] in self?.refreshBanks() }
        doc.onRefused = { InfoHub.shared.hover = InfoText("Read only", "The Factory bank cannot be changed", hint: "Duplicate it to edit (⌘D)", colour: Theme.red) }
        root.postsFrameChangedNotifications = true
        NotificationCenter.default.addObserver(self, selector: #selector(layoutNote), name: NSView.frameDidChangeNotification, object: root)
        refreshBanks(); layout(); refresh()
        window.center()
        window.initialFirstResponder = nil
    }

    // MARK: wiring

    private func wireHeader() {
        layoutBar.onSelect = { [weak self] i in self?.setLayout(Layout(rawValue: i) ?? .improved) }
        receiveB.onAction = { [weak self] in self?.onReceive?() }
        sendB.onAction = { [weak self] in self?.onSend?(false) }
        sendAllB.onAction = { [weak self] in self?.onSend?(true) }
        editorB.onAction = { [weak self] in self?.toggleEditor() }
        libraryB.onAction = { [weak self] in self?.toggleLibrary() }
        newBankB.onAction = { [weak self] in self?.doc.newBank() }
        refreshB.onAction = { [weak self] in self?.onFind?() }
        bankMenuB.onAction = { [weak self] in self?.showBankMenu() }
        bankPopup.target = self; bankPopup.action = #selector(bankChosen)
        addHover(receiveB) { InfoText("Receive", "All 20 presets from the Ozonic into the Keyboard bank", hint: "⇧⌘R") }
        addHover(sendB) { [weak self] in InfoText("Send", "Preset " + PresetSlot.name(self?.selectedPreset ?? 0) + " to the Ozonic", hint: "⌘U") }
        addHover(sendAllB) { InfoText("Send All", "The whole bank to the Ozonic's 20 memories", hint: "⇧⌘U") }
        addHover(editorB) { InfoText("Editor", "Control, zone and preset values", hint: "⌘I") }
        addHover(libraryB) { InfoText("Library", "Instruments and their parameters", hint: "⌘L") }
        addHover(newBankB) { InfoText("New Bank", "A bank of your own, from the factory presets", hint: "⌘N") }
        addHover(refreshB) { InfoText("Find Keyboard", "Looks for the Ozonic on every MIDI device", hint: "⌘R") }
        addHover(bankMenuB) { InfoText("Banks", "New · Duplicate · Rename · Delete · Import · Export") }
        addHover(layoutBar) { InfoText("Layout", "Classic: as Enigma · Improved: the modern editor", hint: "⌘1 · ⌘2") }
        addHover(viewBar) { InfoText("View", "The keyboard picture or every control in a list", hint: "⌘B") }
        viewBar.onSelect = { [weak self] i in self?.listMode = i == 1 }
        pages.onSelect = { [weak self] _ in self?.layout(); self?.refresh() }
    }

    private func wireBanks() {
        bankTable.fontSize = 12
        bankTable.count = { [weak self] in self?.doc.store.banks.count ?? 0 }
        bankTable.text = { [weak self] r, col in
            guard let me = self, r < me.doc.store.banks.count else { return "" }
            return col == "icon" ? "●" : me.doc.store.banks[r].name
        }
        bankTable.colour = { [weak self] r, col in
            guard col == "icon", let me = self, r < me.doc.store.banks.count else { return nil }
            let b = me.doc.store.banks[r]
            return b.kind == .factory ? Theme.text3 : (b.kind == .keyboard ? Theme.green : Theme.accent)
        }
        bankTable.onSelect = { [weak self] r in self?.doc.select(bank: r) }
        bankTable.editableColumn = "name"
        bankTable.canEdit = { [weak self] r in guard let me = self, r < me.doc.store.banks.count else { return false }; return me.doc.store.banks[r].kind == .user }
        bankTable.onEdit = { [weak self] r, s in guard let me = self else { return }; me.doc.select(bank: r); _ = me.doc.renameBank(s) }
        bankTable.drag = { r in RiddleDrag.item(RiddleDrag.bank, "\(r)") }
        bankTable.accept([RiddleDrag.presets, RiddleDrag.bank])
        bankTable.canDrop = { [weak self] pb, r in
            guard let me = self, r < me.doc.store.banks.count else { return false }
            if me.doc.store.banks[r].readOnly {
                InfoHub.shared.hover = InfoText(me.doc.store.banks[r].name + " is read only", "Drop on one of your banks", colour: Theme.red); return false
            }
            if let b = pb.string(forType: RiddleDrag.bank).flatMap({ Int($0) }) { return b != r }
            return RiddleDrag.rows(pb, RiddleDrag.presets) != nil
        }
        bankTable.drop = { [weak self] pb, r in
            guard let me = self else { return false }
            if let b = pb.string(forType: RiddleDrag.bank).flatMap({ Int($0) }) { me.doc.dropBank(b, onto: r); return true }
            if let (b, rows) = RiddleDrag.rows(pb, RiddleDrag.presets), let first = rows.min() {
                me.doc.dropPresets(rows, from: b, to: r, at: first, copy: true); return true          // Enigma: presets onto a bank row
            }
            return false
        }
        bankTable.onHover = { [weak self] r in
            guard let me = self, let r = r, r < me.doc.store.banks.count else { InfoHub.shared.hover = nil; return }
            let b = me.doc.store.banks[r]
            let kind = b.kind == .factory ? "Factory presets · read only" : (b.kind == .keyboard ? "What the keyboard sent" : "Your bank")
            InfoHub.shared.hover = InfoText(b.name, kind, hint: b.kind == .user ? "Double-click to rename · drop presets or a bank here" : "")
        }
    }

    private func wirePresets() {
        presetTable.table.allowsMultipleSelection = true
        presetTable.table.tableColumns.last?.title = "Preset"
        presetTable.table.tableColumns.first?.title = ""
        presetTable.count = { [weak self] in self?.doc.bank.count ?? 0 }
        presetTable.text = { [weak self] r, col in
            guard let me = self else { return "" }
            return col == "num" ? (me.layoutMode == .classic ? "\(r + 1)" : PresetSlot.name(r)) : me.doc.name(r)
        }
        presetTable.colour = { _, col in col == "num" ? Theme.text3 : nil }
        presetTable.onSelect = { [weak self] r in if self?.selectedPreset != r { self?.selectedPreset = r } }
        presetTable.editableColumn = "name"
        presetTable.canEdit = { [weak self] _ in !(self?.doc.readOnly ?? true) }
        presetTable.onEdit = { [weak self] r, s in self?.doc.rename(r, s) }
        presetTable.drag = { [weak self] r in
            guard let me = self else { return nil }
            let sel = me.presetTable.table.selectedRowIndexes
            let rows = sel.contains(r) ? Array(sel) : [r]
            let item = RiddleDrag.item(RiddleDrag.presets, RiddleDrag.encode(me.doc.bankIndex, rows))
            item.setString("bank", forType: RiddleDrag.preset)
            RiddleDrag.presetPayload = me.doc.bank[r]
            return item
        }
        presetTable.accept([RiddleDrag.presets, RiddleDrag.preset])
        presetTable.canDrop = { [weak self] pb, _ in
            guard let me = self else { return false }
            if me.doc.readOnly { me.refusedReadOnly(); return false }
            return RiddleDrag.rows(pb, RiddleDrag.presets) != nil || (pb.string(forType: RiddleDrag.preset) != nil && RiddleDrag.presetPayload != nil)
        }
        presetTable.drop = { [weak self] pb, r in
            guard let me = self else { return false }
            if let (b, rows) = RiddleDrag.rows(pb, RiddleDrag.presets) {
                me.doc.dropPresets(rows, from: b, to: me.doc.bankIndex, at: r, copy: RiddleDrag.optionHeld || b != me.doc.bankIndex)
            } else if let p = RiddleDrag.presetPayload { me.doc.put(p, at: r) } else { return false }
            me.selectedPreset = r
            return true
        }
        presetTable.onHover = { [weak self] r in
            guard let me = self, let r = r else { InfoHub.shared.hover = nil; return }
            let inst = me.doc.slots(r).map { $0.name }
            InfoHub.shared.hover = InfoText(PresetSlot.name(r) + "  " + me.doc.name(r), inst.joined(separator: " · "),
                                            hint: me.doc.readOnly ? "Read only · drag to copy into your bank" : "Drag: swap · ⌥ copy · double-click to rename")
        }
    }

    private func wireControls() {
        picture.onSelect = { [weak self] i in self?.selectControl(i) }
        picture.onHover = { [weak self] i in self?.hoverControl(i) }
        picture.preferred = { [weak self] i in
            guard let me = self, let z = me.zoneOfEditor else { return false }
            return me.doc.definition.controls[i].name.hasPrefix("Z\(z + 1) ")
        }
        picture.badge = { [weak self] i in
            guard let me = self else { return nil }
            let e = me.doc.element(me.selectedPreset, i)
            let m = e["MIDICC"] as? Int ?? 255
            guard m != 255 else { return nil }
            if me.badgeNames, let n = me.nameLabel(e) { return (n, me.slotColour(i) ?? Theme.text3) }
            return ("\(m)", me.slotColour(i) ?? Theme.text3)
        }
        let canDrop: (NSPasteboard, Int) -> Bool = { [weak self] pb, c in self?.canDrop(pb, on: c) ?? false }
        let drop: (NSPasteboard, Int) -> Bool = { [weak self] pb, c in self?.drop(pb, on: c) ?? false }
        let payload: (Int) -> NSPasteboardItem? = { [weak self] c in
            guard let me = self else { return nil }
            return RiddleDrag.item(RiddleDrag.controls, RiddleDrag.encode(me.selectedPreset, [c]))
        }
        picture.canDrop = canDrop; picture.drop = drop; picture.dragPayload = payload
        controlList.canDrop = canDrop; controlList.drop = drop; controlList.dragPayload = payload
        controlList.onSelect = { [weak self] i in self?.selectControl(i) }
        controlList.onHover = { [weak self] i in self?.hoverControl(i) }
        controlEditor.onZone = { [weak self] z in self?.switchZone(z) }
        editorPanel.onZone = { [weak self] z in self?.switchZone(z) }
        chips.onHighlight = { [weak self] _ in self?.refreshRings() }
    }

    private func wireLibrary() {
        drawer.onAssign = { [weak self] uid, k in guard let me = self else { return }; me.doc.assign(uid, k, to: me.selectedControl, in: me.selectedPreset) }
        libraryPanel.onAssign = { [weak self] uid, k in guard let me = self else { return }; me.doc.assign(uid, k, to: me.selectedControl, in: me.selectedPreset) }
        libraryPanel.onApply = { [weak self] uid in guard let me = self else { return }; me.doc.apply(uid, at: me.selectedControl, in: me.selectedPreset) }
        libraryPanel.onPreset = { [weak self] p in guard let me = self else { return }; me.doc.put(p, at: me.selectedPreset) }
        drawer.reload(); libraryPanel.reload()
    }

    /// The parameter's short name for a label on the picture: the linked parameter, else Enigma's guess (RiddleCatalog.parameterName)
    private func nameLabel(_ e: RiddleElement) -> String? {
        if let o = e["origin"] as? Int, let hit = doc.catalog.parameter(origin: o) { return RiddleLearn.shortLabel(hit.1.name) }
        return doc.catalog.parameterName(e, def: doc.definition).map { RiddleLearn.shortLabel($0.name) }
    }

    private func slotColour(_ c: Int) -> NSColor? {
        let sl = doc.slots(selectedPreset)
        guard let s = doc.slotOf(selectedPreset, c), s < sl.count else { return nil }
        return SlotColours.colour(sl[s].colour)
    }

    // MARK: drops on a control (picture or list)

    /// A drop on a read-only bank (Factory, Starter) is refused: the info bar says why, while the drag is over it
    private func refusedReadOnly() {
        InfoHub.shared.hover = InfoText(doc.current.name + " is read only", "Drops go into one of your banks", hint: "Duplicate it (⌘D) or pick My Bank", colour: Theme.red)
    }

    private func canDrop(_ pb: NSPasteboard, on c: Int) -> Bool {
        if doc.readOnly { refusedReadOnly(); return false }
        if let (uid, k) = RiddleDrag.parameter(pb) { return doc.canAssign(uid, k, to: c, in: selectedPreset) }
        if let uid = RiddleDrag.instrument(pb) { return doc.canApply(uid, at: c) }
        if let (p, rows) = RiddleDrag.rows(pb, RiddleDrag.controls) { return !(p == selectedPreset && rows == [c]) }
        return false
    }

    private func drop(_ pb: NSPasteboard, on c: Int) -> Bool {
        var done = false
        if let (uid, k) = RiddleDrag.parameter(pb) { done = doc.assign(uid, k, to: c, in: selectedPreset) }
        else if let uid = RiddleDrag.instrument(pb) { done = doc.apply(uid, at: c, in: selectedPreset) }
        else if let (p, rows) = RiddleDrag.rows(pb, RiddleDrag.controls) {
            doc.dropControls(rows, fromPreset: p, at: c, in: selectedPreset, copy: RiddleDrag.optionHeld || p != selectedPreset); done = true
        }
        if done { selectControl(c) }
        return done
    }

    // MARK: selection

    private var zoneOfEditor: Int? {
        let c = doc.definition.controls[selectedControl].name
        guard c.hasPrefix("Z"), let z = Int(String(c.dropFirst().prefix(1))) else { return nil }
        return z - 1
    }

    func selectControl(_ i: Int) {
        selectedControl = i
        picture.selected = i; controlList.selected = i
        if layoutMode == .improved && !listMode && pages.selected != 0 { pages.selected = 0; layout() }
        refresh()
    }

    private func hoverControl(_ i: Int?) {
        guard let i = i else { InfoHub.shared.hover = nil; return }
        let t = doc.controlInfo(selectedPreset, i)
        InfoHub.shared.hover = InfoText(t.title, t.detail, hint: doc.readOnly ? "" : "Drag to another control: swap · ⌥ copy", colour: slotColour(i))
    }

    private func switchZone(_ z: Int) {
        let c = doc.definition.controls[selectedControl]
        guard c.name.hasPrefix("Z") else { return }
        let base = String(c.name.dropFirst(3))
        if let j = doc.definition.controls.index(where: { $0.name == "Z\(z + 1) \(base)" }) { selectControl(j) }
    }

    @objc private func renamed() { doc.rename(selectedPreset, nameField.stringValue) }
    @objc private func layoutNote() { layout() }
    @objc private func bankChosen() { doc.select(bank: bankPopup.indexOfSelectedItem) }

    // MARK: layout

    func setLayout(_ l: Layout) {
        layoutMode = l; layoutBar.selected = l.rawValue
        if l == .improved { editorPanel.hide() }
        presetTable.table.headerView = l == .classic ? NSTableHeaderView() : nil
        presetTable.reload()
        UserDefaults.standard.set(l.rawValue, forKey: "layout")
        layout(); refresh()
    }

    func toggleEditor() {
        if layoutMode == .classic { if editorPanel.isVisible { editorPanel.hide() } else { editorPanel.show(near: window); refresh() } }
        else { listMode = false; pages.selected = 0; layout() }
    }

    func layout() {
        let w = root.bounds.width, h = root.bounds.height, hh: CGFloat = 52, ib: CGFloat = 28, p = Theme.pad
        let classic = layoutMode == .classic
        header.frame = NSRect(x: 0, y: 0, width: w, height: hh)
        infoBar.frame = NSRect(x: 0, y: h - ib, width: w, height: ib)
        // header
        titleLabel.isHidden = classic; nameBox.isHidden = !classic; editorB.isHidden = !classic
        layoutBar.setFrameOrigin(NSPoint(x: classic ? w - p - layoutBar.frame.width : ((w - layoutBar.frame.width) / 2).rounded(), y: 11))
        var x: CGFloat
        if classic {
            x = p
            for b in [receiveB, sendB, sendAllB] { let bw = b.intrinsicContentSize.width; b.frame = NSRect(x: x, y: 13, width: bw, height: 26); x += bw + 8 }
            let bx = x + 16
            var rx = layoutBar.frame.minX - 8
            for b in [libraryB, editorB] { let bw = b.intrinsicContentSize.width; rx -= bw; b.frame = NSRect(x: rx, y: 13, width: bw, height: 26); rx -= 8 }
            let bw = max(200, rx - 16 - bx)
            nameBox.frame = NSRect(x: bx, y: 7, width: bw, height: 38)
            nameBoxTitle.frame = NSRect(x: 8, y: 3, width: bw - 16, height: 16)
            status.frame = NSRect(x: bx + 8, y: 25, width: bw - 16, height: 16); status.alignment = .center
        } else {
            titleLabel.frame = NSRect(x: p, y: 16, width: 120, height: 20)
            status.frame = NSRect(x: p + 90, y: 18, width: 300, height: 18); status.alignment = .left
            x = w - p
            for b in [libraryB, sendAllB, sendB, receiveB] { let bw = b.intrinsicContentSize.width; x -= bw; b.frame = NSRect(x: x, y: 13, width: bw, height: 26); x -= 8 }
        }
        // left
        let lw: CGFloat = classic ? 230 : 210
        bankTable.isHidden = !classic; newBankB.isHidden = !classic; refreshB.isHidden = !classic
        bankPopup.isHidden = classic; bankMenuB.isHidden = classic
        if classic {
            bankTable.frame = NSRect(x: 8, y: hh + 8, width: lw - 16, height: 118)
            presetTable.frame = NSRect(x: 8, y: hh + 134, width: lw - 16, height: h - ib - hh - 134 - 44)
            newBankB.frame = NSRect(x: 8, y: h - ib - 38, width: 34, height: 26)
            refreshB.frame = NSRect(x: 48, y: h - ib - 38, width: 34, height: 26)
        } else {
            bankPopup.frame = NSRect(x: 8, y: hh + 10, width: lw - 16 - 40, height: 26)
            bankMenuB.frame = NSRect(x: lw - 8 - 34, y: hh + 10, width: 34, height: 26)
            presetTable.frame = NSRect(x: 8, y: hh + 44, width: lw - 16, height: h - ib - hh - 52)
        }
        // right
        let rw: CGFloat = libraryVisible ? (classic ? 250 : 300) : 0
        drawer.isHidden = !(classic && libraryVisible); libraryPanel.isHidden = !(!classic && libraryVisible)
        drawer.frame = NSRect(x: w - rw, y: hh, width: rw, height: h - hh - ib)
        libraryPanel.frame = drawer.frame
        // centre
        let cx = lw, cw = w - lw - rw, top = hh
        nameField.isHidden = classic; chips.isHidden = classic; viewBar.isHidden = classic
        zoneRows.isHidden = !classic
        picture.backgroundColour = classic ? NSColor(calibratedWhite: 0.93, alpha: 1) : Theme.surface
        if classic {
            let zh: CGFloat = 150                                   // the three zone rows (user: taller)
            let area = NSRect(x: cx + 8, y: top + 8, width: cw - 16, height: h - ib - top - 16 - zh - 8)
            picture.isHidden = listMode; listScroll.isHidden = !listMode
            picture.frame = area; listScroll.frame = area
            zoneRows.frame = NSRect(x: cx + 8, y: area.maxY + 8, width: cw - 16, height: zh)
            [pages, controlEditor, zonesP, globalP].forEach { $0.isHidden = true }
        } else {
            nameField.frame = NSRect(x: cx + p, y: top + 12, width: max(200, cw - 2 * p - viewBar.frame.width - 12), height: 22)
            viewBar.setFrameOrigin(NSPoint(x: cx + cw - p - viewBar.frame.width, y: top + 8))
            chips.frame = NSRect(x: cx + p, y: top + 42, width: cw - 2 * p, height: 28)
            var y = top + 76
            pages.isHidden = false
            if listMode {
                picture.isHidden = true
                pages.setFrameOrigin(NSPoint(x: cx + p, y: y)); y += 40
                let r = NSRect(x: cx + p, y: y, width: cw - 2 * p, height: h - ib - y - p)
                listScroll.isHidden = pages.selected != 0; listScroll.frame = r
                controlEditor.isHidden = true; zonesP.isHidden = pages.selected != 1; globalP.isHidden = pages.selected != 2
                zonesP.frame = r; globalP.frame = r
            } else {
                listScroll.isHidden = true; picture.isHidden = false
                let ph = min((h - ib - top) * 0.42, (cw - 2 * p) * 340 / 712)
                picture.frame = NSRect(x: cx + p, y: y, width: cw - 2 * p, height: ph); y += ph + 10
                pages.setFrameOrigin(NSPoint(x: cx + p, y: y)); y += 44
                let r = NSRect(x: cx + p, y: y, width: cw - 2 * p, height: h - ib - y - p)
                controlEditor.frame = r; zonesP.frame = r; globalP.frame = r
                controlEditor.isHidden = pages.selected != 0; zonesP.isHidden = pages.selected != 1; globalP.isHidden = pages.selected != 2
            }
        }
        viewBar.selected = listMode ? 1 : 0
    }

    // MARK: refresh

    func refreshBanks() {
        bankTable.reload()
        bankTable.selected = doc.bankIndex
        bankPopup.removeAllItems()
        bankPopup.addItems(withTitles: doc.store.banks.map { $0.name })
        bankPopup.selectItem(at: doc.bankIndex)
        libraryPanel.reloadPresets()
        presetTable.reload()
        if selectedPreset >= doc.bank.count { selectedPreset = 0 }
        UserDefaults.standard.set(doc.current.name, forKey: "bank")
    }

    private func refreshRings() {
        var ring: [Int: NSColor] = [:]
        if layoutMode == .improved, let s = chips.highlighted, s < doc.slots(selectedPreset).count {
            let col = SlotColours.colour(doc.slots(selectedPreset)[s].colour)
            for c in RiddleSetup.controls(ofSlot: s, in: doc.bank[selectedPreset]) { ring[c] = col }
        }
        picture.ringed = ring
    }

    func refresh() {
        let p = selectedPreset
        presetTable.reload()
        if !presetTable.table.selectedRowIndexes.contains(p) { presetTable.selected = p }
        if window.firstResponder !== nameField.currentEditor() { nameField.stringValue = doc.name(p) }
        nameField.isEditable = !doc.readOnly
        nameBoxTitle.stringValue = doc.current.name + (doc.readOnly ? "  (read only)" : "")
        controlEditor.preset = p; controlEditor.control = selectedControl
        zonesP.preset = p; globalP.preset = p; controlList.preset = p; chips.preset = p
        controlEditor.refresh(); zonesP.refresh(); globalP.refresh(); controlList.refresh(); chips.needsDisplay = true
        zoneRows.zones = ZonesView.zoneList(doc, p)
        picture.conflicts = doc.conflicts(p)
        refreshRings()
        picture.needsDisplay = true
        if editorPanel.isVisible { editorPanel.refresh(preset: p, control: selectedControl) }
        if let l = learnSheet, l.isVisible { l.refresh(preset: p) }
        let t = doc.controlInfo(p, selectedControl)
        InfoHub.shared.selection = InfoText(t.title, t.detail, colour: slotColour(selectedControl))
    }

    func setStatus(_ s: String, color: NSColor = Theme.text2) { status.stringValue = s; status.textColor = color }
    func setTransfer(enabled: Bool) { [receiveB, sendB, sendAllB].forEach { $0.isEnabled = enabled } }

    // MARK: bank commands (menus and the ⋯ button)

    private func showBankMenu() {
        let m = NSMenu()
        let items: [(String, Selector)] = [("New Bank", #selector(newBank)), ("Duplicate Bank", #selector(duplicateBank)), ("Rename Bank…", #selector(renameBank)),
                                           ("Delete Bank…", #selector(deleteBank)), ("", #selector(newBank)), ("Import Bank…", #selector(importBank)),
                                           ("Export Bank…", #selector(exportBank)), ("Export SysEx…", #selector(exportSyx))]
        for (t, s) in items {
            if t.isEmpty { m.addItem(.separator()); continue }
            let i = NSMenuItem(title: t, action: s, keyEquivalent: ""); i.target = self; m.addItem(i)
        }
        m.popUp(positioning: nil, at: NSPoint(x: 0, y: bankMenuB.bounds.height + 4), in: bankMenuB)
    }

    @objc func newBank() { doc.newBank() }
    @objc func duplicateBank() { doc.duplicateBank() }
    @objc func renameBank() {
        guard doc.current.kind == .user else { NSSound.beep(); return }
        let a = NSAlert(); a.messageText = "Rename Bank"
        let f = NSTextField(frame: NSRect(x: 0, y: 0, width: 260, height: 24)); f.stringValue = doc.current.name
        a.accessoryView = f; a.addButton(withTitle: "Rename"); a.addButton(withTitle: "Cancel")
        a.window.initialFirstResponder = f
        if a.runModal() == .alertFirstButtonReturn, !doc.renameBank(f.stringValue) { NSSound.beep() }
    }
    @objc func deleteBank() {
        guard doc.current.kind != .factory else { NSSound.beep(); return }
        let a = NSAlert(); a.messageText = "Delete “" + doc.current.name + "”?"
        a.addButton(withTitle: "Delete"); a.addButton(withTitle: "Cancel")
        if a.runModal() == .alertFirstButtonReturn { doc.deleteBank() }
    }
    @objc func importBank() {
        let p = NSOpenPanel(); p.allowedFileTypes = ["xml", "syx"]
        guard p.runModal() == .OK, let u = p.url else { return }
        if !doc.importBank(u) { NSSound.beep() }
    }
    @objc func exportBank() {
        let p = NSSavePanel(); p.allowedFileTypes = ["xml"]; p.nameFieldStringValue = doc.current.name + ".xml"
        guard p.runModal() == .OK, let u = p.url else { return }
        if !RiddleFiles.writeEnigmaBank(RiddleFiles.Bank(name: doc.current.name, presets: doc.bank), for: doc.definition, to: u) { NSSound.beep() }
    }
    @objc func exportSyx() {
        let p = NSSavePanel(); p.allowedFileTypes = ["syx"]; p.nameFieldStringValue = doc.current.name + ".syx"
        guard p.runModal() == .OK, let u = p.url else { return }
        do { try RiddleFiles.syx(doc.bank, for: doc.definition).write(to: u) } catch { NSSound.beep() }
    }

    // MARK: edit and view commands

    @objc func undo() { doc.undo() }
    @objc func redo() { doc.redo() }
    @objc func copyPreset() { copiedPreset = doc.bank[selectedPreset] }
    @objc func pastePreset() { if let p = copiedPreset { doc.put(p, at: selectedPreset) } }
    @objc func clearControl() { doc.clearControl(selectedPreset, selectedControl) }
    @objc func savePresetToLibrary() {
        doc.presetLibrary.save(doc.bank[selectedPreset]); libraryPanel.reloadPresets()
        InfoHub.shared.hover = InfoText(doc.name(selectedPreset), "Saved to My Presets")
    }
    @objc func toggleList() { listMode = !listMode; UserDefaults.standard.set(listMode, forKey: "list") }
    /// Show CC / Show Names: one badge mode at a time; choosing the mode that is on turns the badges off
    @objc func toggleBadges() { setBadges(on: !(picture.showBadges && !badgeNames), names: false) }
    @objc func toggleNames() { setBadges(on: !(picture.showBadges && badgeNames), names: true) }
    private func setBadges(on: Bool, names: Bool) {
        badgeNames = on && names; picture.showBadges = on
        UserDefaults.standard.set(on, forKey: "badges"); UserDefaults.standard.set(badgeNames, forKey: "badgeNames")
    }
    @objc func toggleLearnSheet() {
        guard let l = learnSheet else { return }
        if l.isVisible { l.hide() } else { l.refresh(preset: selectedPreset); l.show(near: window) }
    }
    @objc func printCard() { RiddleCardView(doc: doc, preset: selectedPreset).print(from: window) }
    @objc func exportCard() {
        let p = NSSavePanel(); p.allowedFileTypes = ["pdf"]
        p.nameFieldStringValue = PresetSlot.name(selectedPreset) + " " + doc.name(selectedPreset) + ".pdf"
        guard p.runModal() == .OK, let u = p.url else { return }
        do { try RiddleCardView(doc: doc, preset: selectedPreset).pdf().write(to: u) } catch { NSSound.beep() }
    }
    @objc func toggleLibrary() { libraryVisible = !libraryVisible; UserDefaults.standard.set(!libraryVisible, forKey: "libraryHidden") }
    @objc func classicLayout() { setLayout(.classic) }
    @objc func improvedLayout() { setLayout(.improved) }

    func windowWillClose(_ notification: Notification) { doc.flush(); editorPanel.hide(); learnSheet?.hide() }
}

enum PresetSlot {
    /// A1-A10, B1-B10 (the Ozonic's two banks of 10 memories, manual p.20)
    static func name(_ i: Int) -> String { return (i < 10 ? "A" : "B") + "\(i % 10 + 1)" }
}
