// OpenAudio Riddle -- the editors shared by both layouts: one control, the zones, the preset's variables, the list of every control (Enigma's
// list view: control · CC · Parameter · Ch · data 3 · data 2 · data 1 · Comment, A7 E3), the setup's instrument chips (Improved) and
// Enigma's floating Editor panel (Classic). No explanatory text; the info bar carries the words.
import AppKit

extension Sequence {
    /// Swift 4.1 has no allSatisfy (4.2)
    func allSame(_ p: (Element) -> Bool) -> Bool { for e in self where !p(e) { return false }; return true }
}

// MARK: - one control

final class ControlEditor: FlippedView {
    private let doc: RiddleDocument
    private let title = makeLabel("", size: 15, weight: .semibold, color: Theme.text)
    private let kind = makeLabel("", size: 11, color: Theme.text3)
    private let parameter = makeLabel("", size: 12, weight: .medium, color: Theme.text2)
    private let channel = ValueField("Channel", min: 0, max: 19)
    private let cc = ValueField("MIDI CC", min: 0, max: 255)
    private let data3 = ValueField("Data 3 / Max", min: 0, max: 127)
    private let data2 = ValueField("Data 2 / Min", min: 0, max: 127)
    private let data1 = ValueField("Data 1 / Prog", min: 0, max: 127)
    private let commentCaption = makeLabel("Comment", size: 11, weight: .medium, color: Theme.text3)
    private let comment = NSTextField()
    let zones = SegmentedBar(items: [.text("Zone 1"), .text("Zone 2"), .text("Zone 3")], segmentWidth: 70)
    var preset = 0, control = 0
    var onZone: ((Int) -> Void)?
    var showsZoneBar = true

    init(doc: RiddleDocument) {
        self.doc = doc
        super.init(frame: .zero)
        channel.display = { v in v == 0 ? "Global" : (v >= 17 && v <= 19 ? "Zone \(v - 16)" : nil) }
        cc.display = { [weak doc] v in doc?.ccNames[v] }
        for (f, key) in [(channel, "channel"), (cc, "MIDICC"), (data1, "program"), (data2, "lsb"), (data3, "msb")] {
            f.onChange = { [weak self] v in guard let me = self else { return }; me.doc.set(me.preset, "controls", me.control, key, v) }
        }
        comment.font = Theme.font(12); comment.textColor = Theme.text; comment.backgroundColor = Theme.raised; comment.isBordered = false
        comment.drawsBackground = true; comment.focusRingType = .none; comment.target = self; comment.action = #selector(commented)
        zones.onSelect = { [weak self] i in self?.onZone?(i) }
        [title, kind, parameter, channel, cc, data3, data2, data1, commentCaption, comment, zones].forEach { addSubview($0) }
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    @objc private func commented() { doc.setComment(preset, control, comment.stringValue) }

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        title.frame = NSRect(x: 0, y: 0, width: 260, height: 20)
        kind.frame = NSRect(x: 0, y: 22, width: 260, height: 16)
        zones.setFrameOrigin(NSPoint(x: s.width - zones.frame.width, y: 0))
        parameter.frame = NSRect(x: 0, y: 44, width: Swift.min(520, s.width), height: 18)
        let fw = Swift.min(380, s.width)
        for (i, f) in [cc, channel, data3, data2, data1].enumerated() { f.frame = NSRect(x: 0, y: 68 + CGFloat(i) * 30, width: fw, height: 26) }
        commentCaption.frame = NSRect(x: 0, y: 68 + 5 * 30 + 5, width: 92, height: 16)
        comment.frame = NSRect(x: 94, y: 68 + 5 * 30 + 3, width: Swift.max(100, fw - 94), height: 20)
    }

    func refresh() {
        guard control < doc.definition.controls.count else { return }
        let c = doc.definition.controls[control]
        title.stringValue = c.name
        kind.stringValue = c.type.replacingOccurrences(of: "_", with: " ")
        let perZone = c.name.hasPrefix("Z") && c.name.count > 1 && Int(String(c.name.dropFirst().prefix(1))) != nil
        zones.isHidden = !perZone || !showsZoneBar
        if perZone { zones.selected = (Int(String(c.name.dropFirst().prefix(1))) ?? 1) - 1 }
        if let n = doc.parameterName(preset, control) {
            parameter.stringValue = n.name
            parameter.textColor = n.linked ? (doc.slotOf(preset, control).map { SlotColours.colour($0) } ?? Theme.text) : Theme.text2
        } else { parameter.stringValue = "" }
        cc.showValue(doc.value(preset, "controls", control, "MIDICC"))
        channel.showValue(doc.value(preset, "controls", control, "channel"))
        data1.showValue(doc.value(preset, "controls", control, "program")); data1.isEnabled = doc.isKey(control)
        data2.showValue(doc.value(preset, "controls", control, "lsb"))
        data3.showValue(doc.value(preset, "controls", control, "msb"))
        if window?.firstResponder !== comment.currentEditor() { comment.stringValue = doc.comment(preset, control) }
    }
}

// MARK: - zones and global

/// One zone's fields (Classic editor: the zone of the tab)
final class ZoneColumnView: FlippedView {
    private let doc: RiddleDocument
    private var fields: [ValueField] = []
    var preset = 0, zone = 0

    init(doc: RiddleDocument, captions: Bool = true) {
        self.doc = doc
        super.init(frame: .zero)
        let limits = ZonesView.limits(doc)
        for (label, key) in ZonesView.rows {
            let lim = limits[key] ?? (0, 127)
            let f = ValueField(captions ? label : "", min: lim.0, max: lim.1)
            ZonesView.decorate(f, key)
            f.onChange = { [weak self] v in guard let me = self else { return }; me.doc.set(me.preset, "zones", me.zone, key, v) }
            fields.append(f); addSubview(f)
        }
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        for (r, f) in fields.enumerated() { f.frame = NSRect(x: 0, y: CGFloat(r) * 30, width: Swift.min(260, s.width), height: 26) }
    }
    var preferredHeight: CGFloat { return CGFloat(fields.count) * 30 }
    func refresh() { for (r, f) in fields.enumerated() { f.showValue(doc.value(preset, "zones", zone, ZonesView.rows[r].1)) } }
}

final class ZonesView: FlippedView {
    private let doc: RiddleDocument
    let keyboard: KeyboardZonesView
    private var fields: [[ValueField]] = []          // [zone][field]
    private var heads: [NSTextField] = []
    var preset = 0
    static let rows: [(String, String)] = [("Channel", "channel"), ("Lower limit", "note low"), ("Upper limit", "note high"), ("Program", "program"),
                                           ("Bank MSB", "msb"), ("Bank LSB", "lsb"), ("Octave", "octave"), ("Transpose", "transpose")]

    static func limits(_ doc: RiddleDocument) -> [String: (Int, Int)] {
        var out: [String: (Int, Int)] = [:]
        for d in doc.definition.raw["zone data fields"] as? [[String: Any]] ?? [] {
            if let t = d["tag name"] as? String, let a = d["value min"] as? Int, let b = d["value max"] as? Int { out[t] = (a, b) }
        }
        return out
    }
    /// Zone limits as note names (Enigma's editor: C2-C5), channel 0 = Global
    static func decorate(_ f: ValueField, _ key: String) {
        if key == "channel" { f.display = { v in v == 0 ? "Global" : nil } }
        if key == "note low" || key == "note high" { f.display = { v in RiddleDescribe.note(v) } }
    }

    init(doc: RiddleDocument) {
        self.doc = doc
        keyboard = KeyboardZonesView(definition: doc.definition)
        super.init(frame: .zero)
        addSubview(keyboard)
        let limits = ZonesView.limits(doc)
        for z in 0..<doc.definition.zoneCount {
            let h = makeLabel("Zone \(z + 1)", size: 12, weight: .semibold, color: Theme.text); heads.append(h); addSubview(h)
            var col: [ValueField] = []
            for (label, key) in ZonesView.rows {
                let lim = limits[key] ?? (0, 127)
                let f = ValueField(z == 0 ? label : "", min: lim.0, max: lim.1)
                ZonesView.decorate(f, key)
                f.onChange = { [weak self] v in guard let me = self else { return }; me.doc.set(me.preset, "zones", z, key, v) }
                col.append(f); addSubview(f)
            }
            fields.append(col)
        }
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    /// The fields take ~430 pt; the zone keyboard goes beside them when the view is wide, else on top
    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        let beside = s.width >= 760
        let kw = beside ? min(620, s.width - 486) : s.width
        keyboard.frame = beside ? NSRect(x: 486, y: 24, width: kw, height: keyboard.height(for: kw)) : NSRect(x: 0, y: 0, width: kw, height: keyboard.height(for: kw))
        let top: CGFloat = beside ? 0 : keyboard.frame.maxY + 14
        for (z, col) in fields.enumerated() {
            let x: CGFloat = z == 0 ? 0 : 104 + CGFloat(z) * 124
            heads[z].frame = NSRect(x: z == 0 ? 94 : x - 94 + 94, y: top, width: 100, height: 18)
            for (r, f) in col.enumerated() {
                f.frame = z == 0 ? NSRect(x: 0, y: top + 24 + CGFloat(r) * 30, width: 212, height: 26) : NSRect(x: x - 94, y: top + 24 + CGFloat(r) * 30, width: 212, height: 26)
            }
        }
    }

    var preferredHeight: CGFloat { return (fields.first?.last?.frame.maxY ?? 260) }

    func refresh() {
        for (z, col) in fields.enumerated() { for (r, f) in col.enumerated() { f.showValue(doc.value(preset, "zones", z, ZonesView.rows[r].1)) } }
        keyboard.zones = ZonesView.zoneList(doc, preset)
    }

    static func zoneList(_ doc: RiddleDocument, _ p: Int) -> [KeyboardZonesView.Zone] {
        let active = doc.value(p, "variables", 4, "value")          // Active Zones (bitmask)
        return (0..<doc.definition.zoneCount).map { z in
            KeyboardZonesView.Zone(low: doc.value(p, "zones", z, "note low"), high: doc.value(p, "zones", z, "note high"), active: active & (1 << z) != 0)
        }
    }
}

/// The preset's variables (Enigma's "Preset Extra Variables"): Drawbar and Active Zones as toggles, the others as numbers
final class GlobalView: FlippedView {
    private let doc: RiddleDocument
    private var fields: [(Int, ValueField)] = []
    private var drawbar: (Int, ChoiceButton)?
    private var zoneChecks: (Int, [ChoiceButton])?
    private let zonesCaption = makeLabel("Active Zones", size: 11, weight: .medium, color: Theme.text3)
    var preset = 0

    init(doc: RiddleDocument) {
        self.doc = doc
        super.init(frame: .zero)
        for (i, d) in (doc.definition.raw["variables"] as? [[String: Any]] ?? []).enumerated() {
            let name = d["name"] as? String ?? "Value \(i + 1)"
            if name == "Drawbar" {
                let b = ChoiceButton(check: "Drawbar")
                b.onAction = { [weak self, weak b] in guard let me = self, let b = b else { return }; me.doc.set(me.preset, "variables", i, "value", b.on ? 1 : 0) }
                drawbar = (i, b); addSubview(b); continue
            }
            if name == "Active Zones" {
                let checks = (1...doc.definition.zoneCount).map { ChoiceButton(check: "\($0)") }
                for (z, c) in checks.enumerated() {
                    c.onAction = { [weak self] in
                        guard let me = self else { return }
                        var v = me.doc.value(me.preset, "variables", i, "value")
                        v ^= (1 << z)
                        if v == 0 { v = 1 << z }                     // at least one zone (definition: min 1)
                        me.doc.set(me.preset, "variables", i, "value", v)
                    }
                    addSubview(c)
                }
                zoneChecks = (i, checks); addSubview(zonesCaption); continue
            }
            let f = ValueField(name, min: d["value min"] as? Int ?? 0, max: d["value max"] as? Int ?? 127)
            f.onChange = { [weak self] v in guard let me = self else { return }; me.doc.set(me.preset, "variables", i, "value", v) }
            fields.append((i, f)); addSubview(f)
        }
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        var y: CGFloat = 0
        for (_, f) in fields { f.frame = NSRect(x: 0, y: y, width: Swift.min(300, s.width), height: 26); y += 30 }
        if let (_, checks) = zoneChecks {
            zonesCaption.frame = NSRect(x: 0, y: y + 5, width: 92, height: 16)
            for (z, c) in checks.enumerated() { c.frame = NSRect(x: 94 + CGFloat(z) * 44, y: y + 3, width: 40, height: 20) }
            y += 30
        }
        if let (_, b) = drawbar { b.frame = NSRect(x: 94, y: y + 3, width: 100, height: 20); y += 30 }
    }
    var preferredHeight: CGFloat { return CGFloat(fields.count + (zoneChecks == nil ? 0 : 1) + (drawbar == nil ? 0 : 1)) * 30 }

    func refresh() {
        for (i, f) in fields { f.showValue(doc.value(preset, "variables", i, "value")) }
        if let (i, b) = drawbar { b.on = doc.value(preset, "variables", i, "value") != 0 }
        if let (i, checks) = zoneChecks { let v = doc.value(preset, "variables", i, "value"); for (z, c) in checks.enumerated() { c.on = v & (1 << z) != 0 } }
    }
}

// MARK: - every control in one table (Enigma's list view)

final class ControlListView: FlippedView, NSDraggingSource {
    private let doc: RiddleDocument
    private struct Row { let name: NSTextField; let param: NSTextField; let fields: [ValueField]; let comment: NSTextField; let index: Int; var y: CGFloat }
    private var rows: [Row] = []
    private var heads: [(NSTextField, CGFloat)] = []
    var preset = 0
    var selected = -1 { didSet { needsDisplay = true } }
    var onSelect: ((Int) -> Void)?
    var onHover: ((Int?) -> Void)?
    var canDrop: ((NSPasteboard, Int) -> Bool)?
    var drop: ((NSPasteboard, Int) -> Bool)?
    var dragPayload: ((Int) -> NSPasteboardItem?)?
    private var dropTarget: Int? { didSet { if dropTarget != oldValue { needsDisplay = true } } }
    private var downAt: NSPoint?, downRow: Int?
    var conflicts: Set<Int> = [] { didSet { needsDisplay = true } }

    /// Enigma's columns: C, Ch., MS, LS, Pg (A7 E3 e06); x and width of each value cell
    static let columns: [(String, String, Int, Int)] = [("CC", "MIDICC", 0, 255), ("Ch", "channel", 0, 19), ("Data 3", "msb", 0, 127),
                                                       ("Data 2", "lsb", 0, 127), ("Data 1", "program", 0, 127)]
    static let nameW: CGFloat = 104, paramW: CGFloat = 190, cellW: CGFloat = 62, commentW: CGFloat = 150
    static let rowH: CGFloat = 26
    static func cellX(_ k: Int) -> CGFloat { return k == 0 ? nameW : nameW + cellW + paramW + CGFloat(k - 1) * cellW }
    static var paramX: CGFloat { return nameW + cellW + 6 }
    static var commentX: CGFloat { return cellX(columns.count) + 6 }
    static var width: CGFloat { return commentX + commentW + 4 }

    static func sectionName(_ type: String) -> String {
        switch type {
        case "Slider": return "Faders"
        case "Knob": return "Knobs"
        case "Button": return "Buttons"
        case "Wheel", "AT_strip", "Volume", "Pedal": return "Wheels, strip and pedals"
        default: return type.hasPrefix("stick") ? "Joystick" : type
        }
    }

    init(doc: RiddleDocument) {
        self.doc = doc
        super.init(frame: .zero)
        var y: CGFloat = 22, last = ""
        for (i, c) in doc.definition.controls.enumerated() {
            let sec = ControlListView.sectionName(c.type)
            if sec != last {
                if !last.isEmpty { y += 8 }
                let h = makeLabel(sec.uppercased(), size: 10, weight: .semibold, color: Theme.text3); heads.append((h, y)); addSubview(h); y += 20; last = sec
            }
            let n = makeLabel(c.name, size: 12, weight: .medium, color: Theme.text)
            let pl = makeLabel("", size: 11, color: Theme.text2)
            var fs: [ValueField] = []
            for (_, key, lo, hi) in ControlListView.columns {
                let f = ValueField("", min: lo, max: hi); f.compact = true
                f.onChange = { [weak self] v in guard let me = self else { return }; me.doc.set(me.preset, "controls", i, key, v) }
                fs.append(f); addSubview(f)
            }
            let cm = NSTextField()
            cm.font = Theme.font(11); cm.textColor = Theme.text2; cm.backgroundColor = Theme.raised; cm.isBordered = false; cm.drawsBackground = true
            cm.focusRingType = .none; cm.tag = i; cm.target = self; cm.action = #selector(commented(_:))
            [n, pl, cm].forEach { addSubview($0) }
            rows.append(Row(name: n, param: pl, fields: fs, comment: cm, index: i, y: y))
            y += ControlListView.rowH
        }
        setFrameSize(NSSize(width: ControlListView.width, height: y + 10))
        registerForDraggedTypes([RiddleDrag.parameter, RiddleDrag.instrument, RiddleDrag.controls])
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    @objc private func commented(_ sender: NSTextField) { doc.setComment(preset, sender.tag, sender.stringValue) }

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        for (h, y) in heads { h.frame = NSRect(x: 4, y: y + 3, width: 300, height: 14) }
        for r in rows {
            r.name.frame = NSRect(x: 6, y: r.y + 5, width: ControlListView.nameW - 8, height: 16)
            for (k, f) in r.fields.enumerated() { f.frame = NSRect(x: ControlListView.cellX(k), y: r.y, width: ControlListView.cellW - 4, height: 26) }
            r.param.frame = NSRect(x: ControlListView.paramX, y: r.y + 5, width: ControlListView.paramW - 10, height: 16)
            r.comment.frame = NSRect(x: ControlListView.commentX, y: r.y + 3, width: ControlListView.commentW, height: 20)
        }
    }

    override func draw(_ dirtyRect: NSRect) {
        let caps = ["Control", "CC", "Parameter", "Ch", "Data 3", "Data 2", "Data 1", "Comment"]
        let xs = [6, ControlListView.cellX(0), ControlListView.paramX, ControlListView.cellX(1), ControlListView.cellX(2), ControlListView.cellX(3),
                  ControlListView.cellX(4), ControlListView.commentX]
        for (k, c) in caps.enumerated() { Theme.caption(c, in: NSRect(x: xs[k], y: 2, width: 90, height: 12), align: .left) }
        for r in rows {
            let band = NSRect(x: 0, y: r.y - 1, width: bounds.width, height: ControlListView.rowH)
            if r.index == selected { Theme.fill(band, radius: 5, Theme.controlHi) }
            if r.index == dropTarget { let p = NSBezierPath(roundedRect: band.insetBy(dx: 1, dy: 1), xRadius: 5, yRadius: 5); p.lineWidth = 2; Theme.accent.setStroke(); p.stroke() }
            if conflicts.contains(r.index) { Theme.red.setFill(); NSBezierPath(ovalIn: NSRect(x: ControlListView.nameW - 10, y: r.y + 9, width: 6, height: 6)).fill() }
        }
    }

    func refresh() {
        let readOnly = doc.readOnly
        for r in rows {
            for (k, f) in r.fields.enumerated() { f.showValue(doc.value(preset, "controls", r.index, ControlListView.columns[k].1)); f.isEnabled = !readOnly }
            r.fields[4].isEnabled = !readOnly && doc.isKey(r.index)
            if let n = doc.parameterName(preset, r.index) {
                r.param.stringValue = n.name
                r.param.textColor = n.linked ? (doc.slotOf(preset, r.index).map { SlotColours.colour($0) } ?? Theme.text) : Theme.text3
            } else { r.param.stringValue = "" }
            if window?.firstResponder !== r.comment.currentEditor() { r.comment.stringValue = doc.comment(preset, r.index) }
        }
        conflicts = doc.conflicts(preset)
    }

    func rowY(_ control: Int) -> CGFloat? { return rows.first { $0.index == control }?.y }

    private func row(at p: NSPoint) -> Int? { return rows.first { p.y >= $0.y - 1 && p.y < $0.y - 1 + ControlListView.rowH }?.index }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        trackingAreas.forEach { removeTrackingArea($0) }
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect], owner: self, userInfo: nil))
    }
    override func mouseMoved(with e: NSEvent) { onHover?(row(at: convert(e.locationInWindow, from: nil))) }
    override func mouseExited(with e: NSEvent) { onHover?(nil) }
    override func mouseDown(with e: NSEvent) {
        let p = convert(e.locationInWindow, from: nil)
        downAt = p; downRow = row(at: p)
        if let r = downRow { selected = r; onSelect?(r) }
    }
    /// Drag a row by its name (Enigma: copy.source.controls)
    override func mouseDragged(with e: NSEvent) {
        let p = convert(e.locationInWindow, from: nil)
        guard let a = downAt, let r = downRow, hypot(p.x - a.x, p.y - a.y) > 5, let item = dragPayload?(r), let y = rowY(r) else { return }
        downAt = nil
        let frame = NSRect(x: 0, y: y - 1, width: ControlListView.paramX + ControlListView.paramW, height: ControlListView.rowH)
        let di = NSDraggingItem(pasteboardWriter: item)
        let img = NSImage(size: frame.size)
        img.lockFocus(); Theme.accent.withAlphaComponent(0.3).setFill(); NSRect(origin: .zero, size: frame.size).fill()
        Theme.draw(doc.definition.controls[r].name, in: NSRect(x: 6, y: 0, width: 200, height: frame.height), font: Theme.font(12, .medium), color: Theme.text, align: .left)
        img.unlockFocus()
        di.setDraggingFrame(frame, contents: img)
        beginDraggingSession(with: [di], event: e, source: self)
    }
    func draggingSession(_ session: NSDraggingSession, sourceOperationMaskFor context: NSDraggingContext) -> NSDragOperation { return [.copy, .move, .generic] }

    private func target(_ info: NSDraggingInfo) -> Int? {
        guard let r = row(at: convert(RiddleDrag.location(info), from: nil)), let ok = canDrop, ok(RiddleDrag.pasteboard(info), r) else { return nil }
        return r
    }
    override func draggingEntered(_ info: NSDraggingInfo) -> NSDragOperation { dropTarget = target(info); return dropTarget == nil ? [] : .copy }
    override func draggingUpdated(_ info: NSDraggingInfo) -> NSDragOperation { dropTarget = target(info); if let d = dropTarget { onHover?(d) }; return dropTarget == nil ? [] : .copy }
    override func draggingExited(_ info: NSDraggingInfo?) { dropTarget = nil }
    override func performDragOperation(_ info: NSDraggingInfo) -> Bool {
        defer { dropTarget = nil }
        guard let r = target(info) else { return false }
        return drop?(RiddleDrag.pasteboard(info), r) ?? false
    }
}

// MARK: - the setup's instruments (Improved)

final class InstrumentChips: FlippedView {
    private let doc: RiddleDocument
    var preset = 0
    var highlighted: Int? { didSet { needsDisplay = true; onHighlight?(highlighted) } }
    var onHighlight: ((Int?) -> Void)?
    private var chipRects: [NSRect] = []
    private var dropOn: Int? { didSet { needsDisplay = true } }

    init(doc: RiddleDocument) {
        self.doc = doc
        super.init(frame: .zero)
        registerForDraggedTypes([RiddleDrag.instrument])
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    /// "Synth  ch 1"; instruments whose messages carry their own channel (MMC, Mackie, GM Drums) show the name only
    private func label(_ s: RiddleSlot) -> String {
        if let i = doc.catalog.instrument(s.uid), !i.parameters.isEmpty, i.parameters.allSame({ $0.fields["channel"] != nil }) { return s.name }
        return "\(s.name)  ch \(s.channel)"
    }

    override func draw(_ dirtyRect: NSRect) {
        chipRects = []
        var x: CGFloat = 0
        for (i, s) in doc.slots(preset).enumerated() {
            let w = Theme.textWidth(label(s), font: Theme.font(11, .medium)) + 30
            let r = NSRect(x: x, y: 2, width: w, height: 24)
            chipRects.append(r)
            Theme.fill(r, radius: 12, highlighted == i ? Theme.controlHi : Theme.raised)
            if dropOn == i { let p = NSBezierPath(roundedRect: r.insetBy(dx: 1, dy: 1), xRadius: 11, yRadius: 11); p.lineWidth = 2; Theme.accent.setStroke(); p.stroke() }
            SlotColours.colour(s.colour).setFill(); NSBezierPath(ovalIn: NSRect(x: r.minX + 10, y: r.midY - 4, width: 8, height: 8)).fill()
            Theme.draw(label(s), in: NSRect(x: r.minX + 22, y: r.minY, width: w - 26, height: r.height), font: Theme.font(11, .medium), color: Theme.text, align: .left)
            x += w + 8
        }
    }

    private func chip(at p: NSPoint) -> Int? { return chipRects.index { $0.contains(p) } }

    override func mouseDown(with e: NSEvent) {
        guard let i = chip(at: convert(e.locationInWindow, from: nil)) else { highlighted = nil; return }
        highlighted = highlighted == i ? nil : i
        let menu = NSMenu()
        let chMenu = NSMenu()
        let current = doc.slots(preset)[i].channel
        for ch in 1...16 {
            let it = NSMenuItem(title: "Channel \(ch)", action: #selector(setChannel(_:)), keyEquivalent: "")
            it.target = self; it.tag = i * 100 + ch; it.state = ch == current ? .on : .off; chMenu.addItem(it)
        }
        let chItem = NSMenuItem(title: "Channel", action: nil, keyEquivalent: ""); chItem.submenu = chMenu; menu.addItem(chItem)
        for z in 0..<doc.definition.zoneCount {
            let it = NSMenuItem(title: "Play on Zone \(z + 1)", action: #selector(linkZone(_:)), keyEquivalent: ""); it.target = self; it.tag = i * 100 + z; menu.addItem(it)
        }
        menu.addItem(.separator())
        let rm = NSMenuItem(title: "Remove", action: #selector(remove(_:)), keyEquivalent: ""); rm.target = self; rm.tag = i; menu.addItem(rm)
        menu.popUp(positioning: nil, at: NSPoint(x: chipRects[i].minX, y: chipRects[i].maxY + 4), in: self)
    }

    @objc private func setChannel(_ s: NSMenuItem) { doc.setSlotChannel(s.tag / 100, s.tag % 100, in: preset) }
    @objc private func linkZone(_ s: NSMenuItem) { doc.linkZone(s.tag % 100, slot: s.tag / 100, in: preset) }
    @objc private func remove(_ s: NSMenuItem) { highlighted = nil; doc.removeSlot(s.tag, in: preset) }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        trackingAreas.forEach { removeTrackingArea($0) }
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect], owner: self, userInfo: nil))
    }
    override func mouseMoved(with e: NSEvent) {
        guard let i = chip(at: convert(e.locationInWindow, from: nil)) else { InfoHub.shared.hover = nil; return }
        let s = doc.slots(preset)[i]
        let n = RiddleSetup.controls(ofSlot: i, in: doc.bank[preset]).count
        let inst = doc.catalog.instrument(s.uid)
        InfoHub.shared.hover = InfoText(inst?.name ?? s.name, "ch \(s.channel) · \(n) controls", hint: "Click: channel, zone, remove · drop an instrument to swap",
                                        colour: SlotColours.colour(s.colour))
    }
    override func mouseExited(with e: NSEvent) { InfoHub.shared.hover = nil }

    // an instrument dropped on a chip replaces it (each control keeps its role: cutoff stays cutoff)
    override func draggingUpdated(_ info: NSDraggingInfo) -> NSDragOperation {
        dropOn = chip(at: convert(RiddleDrag.location(info), from: nil))
        return dropOn == nil ? [] : .copy
    }
    override func draggingEntered(_ info: NSDraggingInfo) -> NSDragOperation { return draggingUpdated(info) }
    override func draggingExited(_ info: NSDraggingInfo?) { dropOn = nil }
    override func performDragOperation(_ info: NSDraggingInfo) -> Bool {
        defer { dropOn = nil }
        guard let i = chip(at: convert(RiddleDrag.location(info), from: nil)), let uid = RiddleDrag.instrument(RiddleDrag.pasteboard(info)) else { return false }
        doc.replaceSlot(i, with: uid, in: preset)
        return true
    }
}

// MARK: - Enigma's floating Editor (Classic, ⌘I): Zone tabs; control, zone and preset sections

final class ClassicEditorPanel: NSObject {
    let panel: NSPanel
    let control: ControlEditor
    let zone: ZoneColumnView
    let global: GlobalView
    let zoneTabs = SegmentedBar(items: [.text("Zone 1"), .text("Zone 2"), .text("Zone 3")], segmentWidth: 104)
    private let s1 = SectionLabel("Control Parameters"), s2 = SectionLabel("Zone Information"), s3 = SectionLabel("Preset Extra Variables")
    var onZone: ((Int) -> Void)?

    init(doc: RiddleDocument) {
        control = ControlEditor(doc: doc); control.showsZoneBar = false
        zone = ZoneColumnView(doc: doc)
        global = GlobalView(doc: doc)
        panel = NSPanel(contentRect: NSRect(x: 0, y: 0, width: 420, height: 760), styleMask: [.titled, .closable, .utilityWindow], backing: .buffered, defer: true)
        super.init()
        panel.title = "Editor"
        panel.isFloatingPanel = true; panel.hidesOnDeactivate = true; panel.becomesKeyOnlyIfNeeded = true
        panel.appearance = NSAppearance(named: .vibrantDark); panel.backgroundColor = Theme.surface
        let root = FlippedView(frame: NSRect(x: 0, y: 0, width: 420, height: 760))
        panel.contentView = root
        [zoneTabs, s1, control, s2, zone, s3, global].forEach { root.addSubview($0) }
        let p: CGFloat = 16, w: CGFloat = 420 - 2 * p
        zoneTabs.setFrameOrigin(NSPoint(x: ((420 - zoneTabs.frame.width) / 2).rounded(), y: 12))
        s1.frame = NSRect(x: p, y: 54, width: w, height: 16)
        control.frame = NSRect(x: p, y: 74, width: w, height: 250)
        s2.frame = NSRect(x: p, y: 332, width: w, height: 16)
        zone.frame = NSRect(x: p, y: 352, width: w, height: zone.preferredHeight)
        s3.frame = NSRect(x: p, y: 352 + zone.preferredHeight + 8, width: w, height: 16)
        global.frame = NSRect(x: p, y: 352 + zone.preferredHeight + 28, width: w, height: global.preferredHeight)
        zoneTabs.onSelect = { [weak self] z in guard let me = self else { return }; me.zone.zone = z; me.zone.refresh(); me.onZone?(z) }
    }

    var isVisible: Bool { return panel.isVisible }
    func show(near w: NSWindow) {
        if !panel.isVisible { panel.setFrameTopLeftPoint(NSPoint(x: w.frame.maxX - 440, y: w.frame.maxY - 60)) }
        panel.orderFront(nil)
    }
    func hide() { panel.orderOut(nil) }

    func refresh(preset: Int, control c: Int) {
        control.preset = preset; control.control = c; control.refresh()
        zone.preset = preset; zone.refresh()
        global.preset = preset; global.refresh()
    }
}
