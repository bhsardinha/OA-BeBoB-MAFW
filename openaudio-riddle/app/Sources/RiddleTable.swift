// OpenAudio Riddle -- one list view for the bank list, the presets and the libraries: an NSTableView (keyboard navigation, drag and drop,
// inline rename) in the panel's colours, fed by closures. Hover goes to the info bar through `onHover`.
import AppKit

/// RIDDLE_DEBUG=1: drag-and-drop steps on stderr (diagnosis)
let riddleDebug = ProcessInfo.processInfo.environment["RIDDLE_DEBUG"] != nil
func dlog(_ s: @autoclosure () -> String) { if riddleDebug { FileHandle.standardError.write((s() + "\n").data(using: .utf8)!) } }

final class HoverTableView: NSTableView {
    var onHover: ((Int?) -> Void)?
    var onKeyDelete: (() -> Void)?
    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        trackingAreas.forEach { removeTrackingArea($0) }
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect], owner: self, userInfo: nil))
    }
    override func mouseMoved(with event: NSEvent) {
        let r = row(at: convert(event.locationInWindow, from: nil))
        onHover?(r >= 0 ? r : nil)
    }
    override func mouseExited(with event: NSEvent) { onHover?(nil) }
    override func keyDown(with event: NSEvent) {
        if let k = event.charactersIgnoringModifiers?.unicodeScalars.first, k == "\u{7F}" || k == "\u{F728}", let d = onKeyDelete { d(); return }
        super.keyDown(with: event)
    }
}

final class RiddleTable: NSScrollView, NSTableViewDataSource, NSTableViewDelegate {
    struct Column {
        let id: String, title: String, width: CGFloat, flexible: Bool, align: NSTextAlignment, mono: Bool
        init(_ id: String, _ title: String = "", width: CGFloat = 100, flexible: Bool = false, align: NSTextAlignment = .left, mono: Bool = false) {
            self.id = id; self.title = title; self.width = width; self.flexible = flexible; self.align = align; self.mono = mono
        }
    }
    let table = HoverTableView()
    private(set) var columns: [Column] = []
    var count: () -> Int = { 0 }
    var text: (Int, String) -> String = { _, _ in "" }
    var colour: ((Int, String) -> NSColor?)?
    var isGroup: ((Int) -> Bool)?
    var onSelect: ((Int) -> Void)?
    var onDoubleClick: ((Int) -> Void)?
    var onHover: ((Int?) -> Void)? { didSet { table.onHover = onHover } }
    var drag: ((Int) -> NSPasteboardItem?)?
    var willDrag: ((Int) -> Void)?
    var canDrop: ((NSPasteboard, Int) -> Bool)?
    var drop: ((NSPasteboard, Int) -> Bool)?
    /// Column that can be renamed in place (double-click), and what to do with the new text
    var editableColumn: String?
    var canEdit: ((Int) -> Bool)?
    var onEdit: ((Int, String) -> Void)?
    var fontSize: CGFloat = 12
    private var editingRow = -1

    init(columns: [Column], header: Bool, rowHeight: CGFloat = 20, stripes: Bool = false) {
        super.init(frame: .zero)
        self.columns = columns
        for c in columns {
            let tc = NSTableColumn(identifier: NSUserInterfaceItemIdentifier(rawValue: c.id))
            tc.title = c.title; tc.width = c.width; tc.minWidth = 16
            tc.resizingMask = c.flexible ? .autoresizingMask : []
            table.addTableColumn(tc)
        }
        table.headerView = header ? NSTableHeaderView() : nil
        table.rowHeight = rowHeight
        table.intercellSpacing = NSSize(width: 6, height: 2)
        table.backgroundColor = Theme.sidebar
        table.usesAlternatingRowBackgroundColors = stripes
        // the flexible column takes the width left (the first one in the library lists, the last one in the preset list)
        table.columnAutoresizingStyle = columns.first?.flexible == true ? .firstColumnOnlyAutoresizingStyle : .lastColumnOnlyAutoresizingStyle
        table.focusRingType = .none
        table.allowsEmptySelection = true
        table.dataSource = self; table.delegate = self
        table.target = self; table.doubleAction = #selector(doubled)
        table.setDraggingSourceOperationMask(.copy, forLocal: true)
        documentView = table
        hasVerticalScroller = true; autohidesScrollers = true; drawsBackground = false; borderType = .noBorder
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    func accept(_ types: [NSPasteboard.PasteboardType]) { table.registerForDraggedTypes(types) }
    func reload() { table.reloadData() }
    var selected: Int {
        get { return table.selectedRow }
        set { if newValue >= 0 && newValue < count() { table.selectRowIndexes(IndexSet(integer: newValue), byExtendingSelection: false); table.scrollRowToVisible(newValue) } else { table.deselectAll(nil) } }
    }

    // data
    func numberOfRows(in tableView: NSTableView) -> Int { return count() }
    func tableView(_ tableView: NSTableView, isGroupRow row: Int) -> Bool { return isGroup?(row) ?? false }
    func tableView(_ tableView: NSTableView, shouldSelectRow row: Int) -> Bool { return !(isGroup?(row) ?? false) }

    func tableView(_ tableView: NSTableView, viewFor tableColumn: NSTableColumn?, row: Int) -> NSView? {
        let id = tableColumn?.identifier.rawValue ?? columns.first?.id ?? ""
        let reuse = NSUserInterfaceItemIdentifier(rawValue: "cell-" + id)
        let f = (tableView.makeView(withIdentifier: reuse, owner: self) as? NSTextField) ?? {
            let t = NSTextField(); t.identifier = reuse; t.isBordered = false; t.drawsBackground = false; t.lineBreakMode = .byTruncatingTail
            t.target = self; t.action = #selector(edited(_:)); return t
        }()
        let col = columns.first { $0.id == id }
        let group = isGroup?(row) ?? false
        f.stringValue = group ? text(row, columns.first?.id ?? "") : text(row, id)
        f.font = group ? Theme.font(10, .semibold) : (col?.mono == true ? Theme.mono(fontSize - 1) : Theme.font(fontSize))
        f.textColor = group ? Theme.text3 : (colour?(row, id) ?? Theme.text)
        f.alignment = col?.align ?? .left
        f.isEditable = false
        return f
    }

    func tableViewSelectionDidChange(_ notification: Notification) { if table.selectedRow >= 0 && editingRow < 0 { onSelect?(table.selectedRow) } }

    @objc private func doubled() {
        let r = table.clickedRow
        guard r >= 0 else { return }
        if let col = editableColumn, canEdit?(r) ?? false, let ci = columns.index(where: { $0.id == col }),
           let f = table.view(atColumn: ci, row: r, makeIfNecessary: false) as? NSTextField {
            editingRow = r
            f.isEditable = true; f.textColor = Theme.text
            window?.makeFirstResponder(f)
            return
        }
        onDoubleClick?(r)
    }

    @objc private func edited(_ sender: NSTextField) {
        let r = editingRow
        editingRow = -1
        sender.isEditable = false
        if r >= 0 { onEdit?(r, sender.stringValue) }
        window?.makeFirstResponder(table)
    }

    // drag
    var onBeginDrag: ((IndexSet) -> Void)?
    func tableView(_ tableView: NSTableView, draggingSession session: NSDraggingSession, willBeginAt screenPoint: NSPoint, forRowIndexes rowIndexes: IndexSet) {
        onBeginDrag?(rowIndexes)
    }
    func tableView(_ tableView: NSTableView, pasteboardWriterForRow row: Int) -> NSPasteboardWriting? {
        guard !(isGroup?(row) ?? false) else { return nil }
        willDrag?(row)
        let item = drag?(row)
        dlog("drag source row \(row): \(item?.types.map { $0.rawValue } ?? ["nil"])")
        return item
    }

    func tableView(_ tableView: NSTableView, validateDrop info: NSDraggingInfo, proposedRow row: Int,
                   proposedDropOperation op: NSTableView.DropOperation) -> NSDragOperation {
        let pb = RiddleDrag.pasteboard(info)
        let target = min(row, max(0, count() - 1))
        dlog("validate drop row \(row) op \(op.rawValue) types \(pb.types?.map { $0.rawValue } ?? []) canDrop \(canDrop.map { $0(pb, target) } as Any)")
        guard let c = canDrop, c(pb, target) else { return [] }
        tableView.setDropRow(target, dropOperation: .on)
        return .copy
    }

    func tableView(_ tableView: NSTableView, acceptDrop info: NSDraggingInfo, row: Int, dropOperation: NSTableView.DropOperation) -> Bool {
        let ok = drop?(RiddleDrag.pasteboard(info), row) ?? false
        dlog("accept drop row \(row): \(ok)")
        return ok
    }
}
