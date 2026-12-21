// OpenAudio Riddle -- phase L4 of RIDDLE_LIBRARY_PLAN_v2 (§4): the learn sheet (Send from Riddle's virtual MIDI source) and the overlay card
// (print / PDF: the keyboard picture with every control's parameter in its instrument's colour, the instruments, the zones, a legend).
// No explanatory text on screen (user rule, 2026-12-14): the README explains both.
import AppKit

/// The learn sheet: a floating panel listing the selected preset's controls (Learn = the `learn` parameters only, All = every control that
/// sends something). Send (button, Return or double-click) emits the row's message from "OpenAudio Riddle".
final class LearnSheetPanel: NSObject {
    let panel: NSPanel
    private let doc: RiddleDocument
    private let source: RiddleVirtualSource?
    private let filter = SegmentedBar(items: [.text("Learn"), .text("All")], segmentWidth: 78)
    private let title = makeLabel("", size: 13, weight: .semibold, color: Theme.text)
    private let port = makeLabel("", size: 11, weight: .regular, color: Theme.text3)
    private let table = RiddleTable(columns: [RiddleTable.Column("control", "Control", width: 62),
                                              RiddleTable.Column("instrument", "Instrument", width: 150),
                                              RiddleTable.Column("ch", "Ch", width: 34, align: .right, mono: true),
                                              RiddleTable.Column("parameter", "Parameter", width: 170, flexible: true),
                                              RiddleTable.Column("message", "Message", width: 150, mono: true)],
                                    header: false, rowHeight: 22, stripes: true)
    private let heads = ["Control", "Instrument", "Ch", "Parameter", "Message"].map { makeLabel($0, size: 10, weight: .semibold, color: Theme.text3) }
    private let sendB = SendButton("Send")
    private var rows: [RiddleLearnRow] = []
    private var preset = 0

    init(doc: RiddleDocument, source: RiddleVirtualSource?) {
        self.doc = doc; self.source = source
        // Used beside the plug-in in MIDI Learn: a non-activating panel that stays on screen when Riddle is not the active app, so clicking it does
        // not bring Riddle forward (the plug-in keeps its learn state) and the click itself sends (2026-12-16: the sheet hid as soon as the plug-in
        // was clicked, and the first click only activated Riddle)
        panel = NSPanel(contentRect: NSRect(x: 0, y: 0, width: 640, height: 460), styleMask: [.titled, .closable, .resizable, .utilityWindow, .nonactivatingPanel],
                        backing: .buffered, defer: true)
        super.init()
        panel.title = "Learn Sheet"
        panel.isFloatingPanel = true; panel.hidesOnDeactivate = false; panel.becomesKeyOnlyIfNeeded = false
        panel.appearance = NSAppearance(named: .vibrantDark); panel.backgroundColor = Theme.surface
        panel.minSize = NSSize(width: 520, height: 260)
        let root = LearnSheetRoot(frame: NSRect(x: 0, y: 0, width: 640, height: 460))
        root.onResize = { [weak self] in self?.layout() }
        panel.contentView = root
        [filter, title, port, table, sendB].forEach { root.addSubview($0) }
        heads.forEach { root.addSubview($0) }
        port.stringValue = source == nil ? "" : "→ " + RiddleVirtualSource.name
        sendB.keyEquivalent = "\r"; sendB.isEnabled = false
        sendB.onAction = { [weak self] in self?.sendSelected() }
        filter.onSelect = { [weak self] _ in self?.reload() }
        table.table.firstMouse = true
        table.count = { [weak self] in self?.rows.count ?? 0 }
        table.text = { [weak self] r, col in
            guard let me = self, r < me.rows.count else { return "" }
            let row = me.rows[r]
            switch col {
            case "control": return row.controlName
            case "instrument": return row.instrument
            case "ch": return row.channel.map { "\($0)" } ?? ""
            case "parameter": return row.parameter
            default: return row.message
            }
        }
        table.colour = { [weak self] r, col in
            guard let me = self, r < me.rows.count else { return nil }
            let row = me.rows[r]
            if col == "instrument", let c = row.colour { return SlotColours.colour(c) }
            if col == "parameter", row.learn, me.filter.selected == 1 { return Theme.accent }
            return nil
        }
        table.onSelect = { [weak self] _ in self?.updateSend() }
        table.onDoubleClick = { [weak self] r in self?.send(r) }
        table.onHover = { [weak self] r in
            guard let me = self else { return }
            guard let r = r, r < me.rows.count else { InfoHub.shared.hover = nil; return }
            let row = me.rows[r]
            InfoHub.shared.hover = InfoText(row.controlName + "  " + row.parameter, row.hint.isEmpty ? row.message : row.message + "   " + row.hint,
                                            hint: row.bytes.isEmpty ? "" : "Double-click or Return: send", colour: row.colour.map { SlotColours.colour($0) })
        }
        layout()
    }

    var isVisible: Bool { return panel.isVisible }
    func show(near w: NSWindow) {
        if !panel.isVisible { panel.setFrameTopLeftPoint(NSPoint(x: w.frame.minX + 60, y: w.frame.maxY - 80)) }
        panel.makeKeyAndOrderFront(nil)
    }
    func hide() { panel.orderOut(nil) }

    func refresh(preset p: Int) {
        preset = p
        guard p < doc.bank.count else { rows = []; table.reload(); return }
        title.stringValue = PresetSlot.name(p) + "  " + (doc.bank[p]["name"] as? String ?? "")
        reload()
    }

    private func reload() {
        guard preset < doc.bank.count else { return }
        let keep = table.selected
        rows = RiddleLearn.rows(doc.bank[preset], def: doc.definition, catalog: doc.catalog, learnOnly: filter.selected == 0)
        table.reload()
        table.selected = rows.isEmpty ? -1 : (keep >= 0 && keep < rows.count ? keep : 0)   // a row is always selected: Send is ready
        updateSend()
    }

    private func updateSend() {
        let r = table.selected
        sendB.isEnabled = source != nil && r >= 0 && r < rows.count && !rows[r].bytes.isEmpty
    }
    private func sendSelected() { send(table.selected) }
    private func send(_ r: Int) {
        guard let s = source, r >= 0, r < rows.count, !rows[r].bytes.isEmpty else { return }
        s.send(rows[r].bytes)
    }

    private func layout() {
        guard let root = panel.contentView else { return }
        let w = root.bounds.width, h = root.bounds.height, p: CGFloat = 14
        filter.setFrameOrigin(NSPoint(x: p, y: 12))
        title.frame = NSRect(x: filter.frame.maxX + 14, y: 18, width: w - filter.frame.maxX - 200, height: 18)
        port.frame = NSRect(x: w - 180 - p, y: 19, width: 180, height: 16); port.alignment = .right
        table.frame = NSRect(x: p, y: 70, width: w - 2 * p, height: h - 70 - 50)
        table.table.sizeLastColumnToFit()
        for (i, l) in heads.enumerated() where i < table.table.numberOfColumns {          // the header: the columns' own positions
            let r = table.table.rect(ofColumn: i)
            l.frame = NSRect(x: p + r.minX + 3, y: 52, width: r.width - 6, height: 14)
            l.alignment = i == 2 ? .right : .left
        }
        sendB.frame = NSRect(x: w - p - 96, y: h - 40, width: 96, height: 26)
    }
}

/// The sheet's Send: as FlatButton (primary), but a click on the panel while another app is in front sends at once (acceptsFirstMouse); disabled
/// it is drawn grey, not pale blue, so it never looks pressable when it is not
final class SendButton: NSView {
    let title: String
    var isEnabled = true { didSet { if isEnabled != oldValue { needsDisplay = true } } }
    var onAction: (() -> Void)?
    var keyEquivalent: String?
    private var pressed = false
    init(_ title: String) { self.title = title; super.init(frame: NSRect(x: 0, y: 0, width: 96, height: 26)) }
    required init?(coder: NSCoder) { fatalError("unused") }
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { return true }
    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        if isEnabled, let k = keyEquivalent, event.charactersIgnoringModifiers == k { onAction?(); return true }
        return super.performKeyEquivalent(with: event)
    }
    override func draw(_ dirtyRect: NSRect) {
        let fill = !isEnabled ? Theme.control : (pressed ? Theme.accent.withAlphaComponent(0.8) : Theme.accent)
        Theme.fill(bounds, radius: 6, fill)
        Theme.draw(title, in: bounds, font: Theme.font(11, .medium), color: isEnabled ? Theme.textOn(Theme.accent) : Theme.text3)
    }
    override func mouseDown(with event: NSEvent) { guard isEnabled else { return }; pressed = true; needsDisplay = true }
    override func mouseUp(with event: NSEvent) {
        guard isEnabled, pressed else { return }
        pressed = false; needsDisplay = true
        if bounds.contains(convert(event.locationInWindow, from: nil)) { onAction?() }
    }
}

/// Flipped content view that reports resizes (the panel is resizable)
private final class LearnSheetRoot: FlippedView {
    var onResize: (() -> Void)?
    override func setFrameSize(_ s: NSSize) { super.setFrameSize(s); onResize?() }
}

/// The overlay card (print / PDF): on white, landscape. Header (code, name, bank), the instruments, the picture with every assigned control's
/// parameter (short) in its instrument's colour, the zones, and a legend per instrument: control, parameter, message.
final class RiddleCardView: FlippedView {
    static let pageSize = NSSize(width: 842, height: 595)        // A4 landscape, points; a long legend runs onto a second page
    private let doc: RiddleDocument
    private let preset: Int
    private let picture: DevicePictureView
    /// Legend entries in reading order: a block title (instrument) or a line (control, parameter, message)
    private enum Entry { case title(String, NSColor), line(String, String, String) }
    private var entries: [Entry] = []
    private let margin: CGFloat = 28, columns = 4, lineH: CGFloat = 10.5, titleH: CGFloat = 16
    private var pictureRect = NSRect.zero, legendTop: CGFloat = 0, perColumn = 0

    init(doc: RiddleDocument, preset: Int) {
        self.doc = doc; self.preset = preset
        picture = DevicePictureView(definition: doc.definition)
        super.init(frame: NSRect(origin: .zero, size: RiddleCardView.pageSize))
        let p = preset < doc.bank.count ? doc.bank[preset] : [:]
        let rows = RiddleLearn.rows(p, def: doc.definition, catalog: doc.catalog, learnOnly: false)
        let grey = NSColor(white: 0.35, alpha: 1)
        var labels: [Int: (String, NSColor)] = [:]
        for r in rows {
            let col = r.colour.map { SlotColours.colour($0) } ?? grey
            labels[r.control] = (RiddleLearn.shortLabel(r.parameter.isEmpty ? r.message : r.parameter, max: 6), col)
        }
        picture.backgroundColour = .white
        picture.badge = { labels[$0] }
        picture.showBadges = true; picture.staggerBadges = true; picture.badgeFont = Theme.mono(7.5, .semibold)
        picture.selected = doc.definition.controls.count                 // past the end: nothing drawn as selected (draw tests selected < count)
        addSubview(picture)
        for (i, s) in RiddleSetup.slots(p).enumerated() {
            let mine = rows.filter { $0.slot == i }
            guard !mine.isEmpty else { continue }
            entries.append(.title(chipLabel(s), SlotColours.colour(s.colour)))
            entries += mine.map { .line($0.controlName, $0.parameter, $0.message.components(separatedBy: " · ").first ?? $0.message) }
        }
        let other = rows.filter { $0.slot == nil }
        if !other.isEmpty {
            entries.append(.title("Other controls", grey))
            entries += other.map { .line($0.controlName, $0.parameter, $0.message.components(separatedBy: " · ").first ?? $0.message) }
        }
        layoutCard()
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    /// "Synth  ch 1"; instruments whose messages carry their own channel (MMC, Mackie, GM Drums) show the name only (as the window's chips)
    private func chipLabel(_ s: RiddleSlot) -> String {
        if let i = doc.catalog.instrument(s.uid), !i.parameters.isEmpty, i.parameters.allSame({ $0.fields["channel"] != nil }) { return s.name }
        return "\(s.name)  ch \(s.channel)"
    }

    private func layoutCard() {
        let pw: CGFloat = 620, aspect: CGFloat = 340 / 712                // the definition's background (graphics/background.png)
        pictureRect = NSRect(x: ((RiddleCardView.pageSize.width - pw) / 2).rounded(), y: 84, width: pw, height: (pw * aspect).rounded())
        picture.frame = pictureRect
        legendTop = pictureRect.maxY + 34
        // the legend flows down 4 columns: as many lines per column as fill the page, more columns' worth on the next page
        let room = RiddleCardView.pageSize.height - margin - legendTop
        perColumn = max(8, Int(room / lineH))
        let needed = entries.reduce(CGFloat(0)) { $0 + (isTitle($1) ? titleH : lineH) }
        let fits = needed <= room * CGFloat(columns)
        let height = fits ? RiddleCardView.pageSize.height : legendTop + (needed / CGFloat(columns)).rounded(.up) + margin + 40
        setFrameSize(NSSize(width: RiddleCardView.pageSize.width, height: height))
        if !fits { perColumn = Int(((needed / CGFloat(columns)) / lineH).rounded(.up)) + 2 }
    }
    private func isTitle(_ e: Entry) -> Bool { if case .title = e { return true }; return false }

    override func draw(_ dirtyRect: NSRect) {
        NSColor.white.setFill(); bounds.fill()
        let ink = NSColor(white: 0.1, alpha: 1), grey = NSColor(white: 0.45, alpha: 1)
        let p = preset < doc.bank.count ? doc.bank[preset] : [:]
        Theme.draw(PresetSlot.name(preset) + "   " + (p["name"] as? String ?? ""), in: NSRect(x: margin, y: margin - 6, width: 600, height: 26),
                   font: Theme.font(20, .semibold), color: ink, align: .left)
        Theme.draw(doc.current.name + "  ·  OpenAudio Riddle", in: NSRect(x: bounds.width - margin - 300, y: margin, width: 300, height: 16),
                   font: Theme.font(10), color: grey, align: .right)
        var x = margin                                                   // the instruments
        for s in RiddleSetup.slots(p) {
            let label = chipLabel(s), f = Theme.font(10, .medium), tw = Theme.textWidth(label, font: f)
            SlotColours.colour(s.colour).setFill()
            NSBezierPath(ovalIn: NSRect(x: x, y: 59, width: 9, height: 9)).fill()
            Theme.draw(label, in: NSRect(x: x + 13, y: 56, width: tw + 4, height: 14), font: f, color: ink, align: .left)
            x += tw + 32
        }
        let zones = ZonesView.zoneList(doc, preset)                      // the zones, under the picture
        for (z, zone) in zones.enumerated() {
            let ch = doc.value(preset, "zones", z, "channel")
            let t = "Zone \(z + 1)   " + RiddleDescribe.note(zone.low) + "–" + RiddleDescribe.note(zone.high) + "   " + RiddleDescribe.channel(ch)
                + (zone.active ? "" : "   (off)")
            Theme.draw(t, in: NSRect(x: pictureRect.minX + CGFloat(z) * (pictureRect.width / 3), y: pictureRect.maxY + 10, width: pictureRect.width / 3, height: 14),
                       font: Theme.font(10, .medium), color: zone.active ? ink : grey, align: .left)
        }
        // the legend: control, parameter, message, flowing down the columns
        let colW = (bounds.width - 2 * margin) / CGFloat(columns)
        var col = 0, y = legendTop, used = 0
        for e in entries {
            let h = isTitle(e) ? titleH : lineH
            if used >= perColumn || (isTitle(e) && used > perColumn - 3) { col += 1; y = legendTop; used = 0 }
            let cx = margin + CGFloat(col) * colW
            switch e {
            case let .title(t, c):
                c.setFill(); NSBezierPath(ovalIn: NSRect(x: cx, y: y + 3, width: 8, height: 8)).fill()
                Theme.draw(t, in: NSRect(x: cx + 12, y: y, width: colW - 16, height: 14), font: Theme.font(9.5, .semibold), color: ink, align: .left)
            case let .line(c, par, msg):
                let inner = colW - 16                                       // 16 pt between columns
                Theme.draw(c, in: NSRect(x: cx, y: y, width: 50, height: lineH), font: Theme.font(7.5), color: grey, align: .left)
                Theme.draw(par.isEmpty ? msg : par, in: NSRect(x: cx + 52, y: y, width: inner - 52 - 54, height: lineH), font: Theme.font(7.5), color: ink, align: .left)
                Theme.draw(msg, in: NSRect(x: cx + inner - 52, y: y, width: 52, height: lineH), font: Theme.mono(7), color: grey, align: .right)
            }
            y += h; used += isTitle(e) ? 2 : 1
        }
    }

    // MARK: output

    /// The card as PDF data
    func pdf() -> Data { return dataWithPDF(inside: bounds) }

    /// The print panel (it also offers Save as PDF)
    func print(from window: NSWindow?) {
        let info = NSPrintInfo.shared.copy() as! NSPrintInfo
        info.orientation = .landscape
        // raw values (NSFitPagination 1, NSAutoPagination 0): the 10.13 SDK names them .fitPagination / .autoPagination, later ones .fit / .automatic
        if let fit = NSPrintInfo.PaginationMode(rawValue: 1), let auto = NSPrintInfo.PaginationMode(rawValue: 0) { info.horizontalPagination = fit; info.verticalPagination = auto }
        info.topMargin = 0; info.bottomMargin = 0; info.leftMargin = 0; info.rightMargin = 0
        info.isHorizontallyCentered = true; info.isVerticallyCentered = false
        let op = NSPrintOperation(view: self, printInfo: info)
        op.jobTitle = PresetSlot.name(preset) + " " + (preset < doc.bank.count ? (doc.bank[preset]["name"] as? String ?? "") : "")
        if let w = window { op.runModal(for: w, delegate: nil, didRun: nil, contextInfo: nil) } else { op.run() }
    }
}
