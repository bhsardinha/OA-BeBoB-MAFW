// OpenAudio Glue app - the drum phase align's window: asks for single snare hits, counts them, shows what it found for channels 1-10 and applies it.
import AppKit

final class AlignPanel: NSObject, NSWindowDelegate {
    private let backend: GlueBackend
    private let unit: GlueUnit
    private let names: [String]
    private var roles: [GlueAlignRole]
    private let window: NSPanel
    private let view: AlignView
    private var timer: Timer?
    var onApply: ((GlueAlignStatus, [GlueAlignRole]) -> Void)?
    var onClose: (() -> Void)?

    init(backend: GlueBackend, unit: GlueUnit, names: [String], roles: [GlueAlignRole]) {
        self.backend = backend; self.unit = unit; self.names = names; self.roles = roles
        let size = NSSize(width: 560, height: 150 + CGFloat(roles.count) * 30 + 62)
        window = NSPanel(contentRect: NSRect(origin: .zero, size: size), styleMask: [.titled, .closable], backing: .buffered, defer: false)
        view = AlignView(frame: NSRect(origin: .zero, size: size), names: names, roles: roles)
        super.init()
        window.title = "Drum Phase Align"
        window.appearance = NSAppearance(named: .vibrantDark)
        window.backgroundColor = Theme.window
        window.isReleasedWhenClosed = false
        window.hidesOnDeactivate = false
        window.contentView = view
        window.delegate = self
        view.onRole = { [weak self] c, r in self?.setRole(c, r) }
        view.onMeasure = { [weak self] in self?.measure() }
        view.onApply = { [weak self] in self?.apply() }
        view.canMeasure = roles.contains(.snareTop)
    }

    func show(over parent: NSWindow) {
        window.setFrameOrigin(NSPoint(x: parent.frame.midX - window.frame.width / 2, y: parent.frame.midY - window.frame.height / 2))
        window.makeKeyAndOrderFront(nil)
    }
    var number: Int { return window.windowNumber }
    var frameWindow: NSWindow { return window }

    private func setRole(_ c: Int, _ r: GlueAlignRole) {
        if r == .snareTop || r == .snareBottom, let old = roles.index(of: r) { roles[old] = .out }      // there is one of each; the old one is left untouched
        roles[c] = r
        view.roles = roles
        view.canMeasure = roles.contains(.snareTop)
    }

    func measure() {
        if timer != nil { stop(); view.status = GlueAlignStatus(); return }
        guard backend.startAlign(unit, parts: roles.map { $0.rawValue }) else { view.failed = true; return }
        view.failed = false
        view.listening = true
        timer = Timer.scheduledTimer(withTimeInterval: 1.0 / 15, repeats: true) { [weak self] _ in self?.poll() }
    }
    private func poll() {
        let s = backend.alignStatus(unit)
        view.status = s
        if s.state == .done || s.state == .failed { timer?.invalidate(); timer = nil; view.listening = false; view.failed = s.state == .failed }
    }
    private func stop() { timer?.invalidate(); timer = nil; view.listening = false; backend.stopAlign(unit) }
    private func apply() { if view.status.state == .done { onApply?(view.status, roles) }; window.close() }
    func windowWillClose(_ notification: Notification) { if timer != nil { stop() }; onClose?() }
}

final class AlignView: FlippedView {
    private let names: [String]
    var roles: [GlueAlignRole] { didSet { for (c, b) in buttons.enumerated() { b.title = roles[c].title }; needsDisplay = true } }
    var status = GlueAlignStatus() { didSet { refresh() } }
    var listening = false { didSet { refresh() } }
    var failed = false { didSet { refresh() } }
    var canMeasure = true { didSet { refresh() } }
    var onRole: ((Int, GlueAlignRole) -> Void)?
    var onMeasure: (() -> Void)?, onApply: (() -> Void)?
    private var buttons: [FlatButton] = []
    private let go = FlatButton("Measure"), use = FlatButton("Apply")
    private let well = CALayer(), bar = CALayer()
    private static let top: CGFloat = 150, row: CGFloat = 30

    init(frame: NSRect, names: [String], roles: [GlueAlignRole]) {
        self.names = names; self.roles = roles
        super.init(frame: frame)
        wantsLayer = true
        for c in 0..<roles.count {
            let b = FlatButton(roles[c].title)
            b.frame = NSRect(x: 190, y: AlignView.top + CGFloat(c) * AlignView.row + 3, width: 110, height: 24)
            b.onAction = { [weak self, weak b] in guard let s = self, let b = b else { return }; s.menu(c, b) }
            buttons.append(b); addSubview(b)
        }
        go.frame = NSRect(x: bounds.width - 20 - 110, y: 26, width: 110, height: 30)
        use.frame = NSRect(x: bounds.width - 20 - 110, y: bounds.height - 46, width: 110, height: 30)
        go.primary = true
        go.onAction = { [weak self] in self?.onMeasure?() }
        use.onAction = { [weak self] in self?.onApply?() }
        addSubview(go); addSubview(use)
        for l in [well, bar] { l.cornerRadius = 2; l.actions = ["bounds": NSNull(), "position": NSNull(), "frame": NSNull()]; layer?.addSublayer(l) }
        well.backgroundColor = Theme.well.cgColor; bar.backgroundColor = Theme.green.cgColor
        well.frame = CGRect(x: 20, y: 104, width: bounds.width - 40, height: 5)
        refresh()
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    private func menu(_ c: Int, _ b: FlatButton) {
        let m = NSMenu()
        for r in GlueAlignRole.all {
            let i = NSMenuItem(title: r.title, action: #selector(pick(_:)), keyEquivalent: "")
            i.target = self; i.tag = c * 10 + r.rawValue; i.state = r == roles[c] ? .on : .off
            m.addItem(i)
        }
        m.popUp(positioning: nil, at: NSPoint(x: b.frame.minX, y: b.frame.maxY + 2), in: self)
    }
    @objc private func pick(_ i: NSMenuItem) { if let r = GlueAlignRole(rawValue: i.tag % 10) { onRole?(i.tag / 10, r) } }

    private func refresh() {
        go.title = listening ? "Stop" : (status.state == .done ? "Measure Again" : "Measure")
        go.isEnabled = canMeasure
        use.isEnabled = status.state == .done && !listening
        use.primary = use.isEnabled; go.primary = !use.isEnabled
        for b in buttons { b.isEnabled = !listening }
        let db = status.level > 0 ? 20 * log10(status.level) : -100, f = listening ? CGFloat(min(max((db + 60) / 60, 0), 1)) : 0
        bar.frame = CGRect(x: well.frame.minX, y: well.frame.minY, width: well.frame.width * f, height: well.frame.height)
        needsDisplay = true
    }

    override func draw(_ dirtyRect: NSRect) {
        Theme.window.setFill(); bounds.fill()
        let done = status.state == .done && !listening
        let head = failed ? "No input from the unit" : (!canMeasure ? "Choose the snare top" : (done ? String(format: "The kit waits %.1f ms", status.waitMs) : (status.kickPass ? "Play single kick hits" : "Play single snare hits")))
        Theme.draw(head, in: NSRect(x: 20, y: 22, width: 360, height: 24), font: Theme.font(17, .semibold), color: failed ? Theme.red : Theme.text, align: .left)
        let n = status.of, s: CGFloat = 12
        for i in 0..<n {                                                                          // one dot per hit
            Theme.fill(NSRect(x: 20 + CGFloat(i) * (s + 8), y: 62, width: s, height: s), radius: s / 2, i < status.hits ? Theme.green : Theme.ledOff)
        }
        Theme.draw("\(status.hits) / \(n)", in: NSRect(x: 20 + CGFloat(n) * (s + 8) + 4, y: 60, width: 60, height: 16), font: Theme.mono(12, .medium), color: Theme.text2, align: .left)
        for (x, w, t) in [(CGFloat(20), CGFloat(160), "CHANNEL"), (190, 110, "PART"), (316, 90, "LATE BY"), (412, 30, "\u{00D8}"), (452, 88, "MATCH")] {
            Theme.caption(t, in: NSRect(x: x, y: AlignView.top - 22, width: w, height: 12), color: Theme.text3, align: .left, size: 9)
        }
        for c in 0..<roles.count {
            let y = AlignView.top + CGFloat(c) * AlignView.row
            if c % 2 == 0 { Theme.fill(NSRect(x: 12, y: y, width: bounds.width - 24, height: AlignView.row), radius: 6, Theme.surface) }
            let dim = roles[c] == .out
            Theme.draw("\(c + 1)", in: NSRect(x: 20, y: y + 7, width: 20, height: 16), font: Theme.mono(11, .medium), color: Theme.text3, align: .left)
            Theme.draw(names[c], in: NSRect(x: 44, y: y + 7, width: 140, height: 16), font: Theme.font(12, .medium), color: dim ? Theme.text4 : Theme.text, align: .left)
            guard done, c < status.results.count, !dim else { continue }
            let r = status.results[c], place = NSRect(x: 316, y: y + 7, width: 226, height: 16)
            if roles[c] == .snareTop { Theme.draw("reference", in: place, font: Theme.font(11), color: Theme.text3, align: .left); continue }
            let firstKick = roles.index(of: .kick) == c
            if firstKick { Theme.draw("kick reference", in: place, font: Theme.font(11), color: Theme.text3, align: .left); continue }
            if r.verdict != 1 { Theme.draw(r.verdict == 3 ? "too far, left as it is" : roles[c] == .kick ? "hardly hears the kick, left as it is" : "hardly hears the snare, left as it is", in: place, font: Theme.font(11), color: Theme.solo, align: .left); continue }
            Theme.draw(String(format: "%.2f ms", r.lateMs), in: NSRect(x: 316, y: y + 7, width: 90, height: 16), font: Theme.mono(11, .medium), color: Theme.text, align: .left)
            if r.invert { Theme.draw("\u{00D8}", in: NSRect(x: 410, y: y + 7, width: 16, height: 16), font: Theme.font(12, .semibold), color: Theme.accent) }
            Theme.fill(NSRect(x: 452, y: y + 13, width: 60, height: 4), radius: 2, Theme.track)
            Theme.fill(NSRect(x: 452, y: y + 13, width: 60 * CGFloat(min(max(r.match, 0), 1)), height: 4), radius: 2, Theme.green)
        }
    }
}
