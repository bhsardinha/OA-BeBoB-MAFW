// OpenAudio Glue app - the window (GLUE_PLAN_v1.md phase 4): header (screens, the unit's bypass, state, its aggregate),
// the global colour card (the four stage selectors, Drive, Output), the three FX buses and the channel matrix, 6 cards per row (user, 2026-10-28)
// or, from a window 1700 points wide up, 8 wider ones ("full HD mode", user, 2026-12-17). Settings go to the
// device as one plist, at most every 33 ms while dragging; meters are read at 15 Hz.
import AppKit

final class GlueRootView: FlippedView {
    override func draw(_ dirtyRect: NSRect) {
        Theme.window.setFill(); bounds.fill()
        Theme.chrome.setFill(); NSRect(x: 0, y: 0, width: bounds.width, height: Theme.headerHeight).fill()
    }
}

final class GlueWindowController: NSObject, NSWindowDelegate {
    static let perRow = 6, perRowWide = 8, gap: CGFloat = 8
    static let wideFrom: CGFloat = 1700              // points
    static let fullHDKey = "window.fullHD"
    let window: NSWindow
    private let backend: GlueBackend
    private let root = GlueRootView()
    private let scroll = NSScrollView()
    private let matrix = FlippedView()
    private let globalCard = Card(title: "GLOBAL COLOUR  \u{00B7}  every channel of this unit")
    private var stageBars: [SegmentedBar] = []
    private var unitBar: SegmentedBar?
    private let bypass = PillButton("BYPASS")
    private let align = PillButton("ALIGN"), alignOpen = FlatButton("\u{2026}")
    private var alignPanel: AlignPanel?
    private let drive = ThresholdSlider()
    private let driveCaption = makeLabel("DRIVE", size: 9, weight: .medium, color: Theme.text3)
    private let driveValue = makeLabel("0.0 dB", size: 11, color: Theme.text2, align: .right)
    private let output = ThresholdSlider()
    private let outputCaption = makeLabel("OUTPUT", size: 9, weight: .medium, color: Theme.text3)
    private let outputValue = makeLabel("", size: 11, color: Theme.text2, align: .right)
    private var fxCards: [FxCard] = []
    private var colourHeight: CGFloat { return backend.hasMix ? 158 : 120 }          // with Vari-mu and the tape speed: three rows
    private let variBar = SegmentedBar(items: GlueOptions.levelNames.map { SegmentedBar.Item.text($0) }, segmentWidth: 62)
    private let variCaption = makeLabel("VARI-MU", size: 9, weight: .medium, color: Theme.text3)
    private let ipsBar = SegmentedBar(items: [.text("15 ips"), .text("30 ips")], segmentWidth: 46)
    private let qualityBar = SegmentedBar(items: [.text("Live"), .text("Studio")], segmentWidth: 62)
    private let qualityCaption = makeLabel("QUALITY", size: 9, weight: .medium, color: Theme.text3)
    // The screens beside the units: the stereo mix's strips, and its master section
    private enum Screen { case channels, summing, master }
    private var screen = Screen.channels
    private let summing = SummingView(), master = MasterView(), masterScroll = NSScrollView()
    private var mixDirty = false
    private let status = makeLabel("", size: 11, color: Theme.text3)
    private let title = makeLabel("OpenAudio Glue", size: 14, weight: .semibold, color: Theme.text)
    private let aggregateButton = FlatButton("Create Aggregate")
    private let empty = makeLabel("No Glue device. Glue needs the OpenAudio driver with the Glue tap and the Glue plug-in.", size: 12, color: Theme.text3)
    private var cards: [ChannelCard] = []
    private var unitIndex = 0
    private var settings = GlueSettings()
    private var dirty = false
    private var timers: [Timer] = []

    init(backend: GlueBackend) {
        self.backend = backend
        let width = Theme.pad * 2 + CGFloat(GlueWindowController.perRow) * ChannelCard.width + CGFloat(GlueWindowController.perRow - 1) * 8
        window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: width, height: 900), styleMask: [.titled, .closable, .miniaturizable, .resizable],
                          backing: .buffered, defer: false)
        super.init()
        window.title = "OpenAudio Glue"
        window.appearance = NSAppearance(named: .vibrantDark)
        window.backgroundColor = Theme.chrome
        window.minSize = NSSize(width: width, height: 480)
        window.delegate = self
        root.wantsLayer = true
        window.contentView = root
        for v in [title, status, bypass, align, alignOpen, aggregateButton, globalCard, empty] as [NSView] { root.addSubview(v) }
        align.onColor = Theme.green
        align.solid = true
        align.onClick = { [weak self] b in self?.alignClicked(b.isOn) }
        alignOpen.onAction = { [weak self] in self?.openAlign() }
        bypass.onColor = Theme.solo
        bypass.solid = true
        bypass.onClick = { [weak self] b in guard let s = self else { return }; s.settings.bypass = b.isOn; s.dirty = true }
        aggregateButton.onAction = { [weak self] in self?.toggleAggregate() }
        drive.range = 0...18
        drive.fillFromLeft = true
        drive.onChange = { [weak self] v in guard let s = self else { return }; s.settings.drive = v; s.updateDriveLabel(); s.dirty = true }
        output.range = GlueOptions.outputRange
        output.rest = GlueOptions.outputDefault
        output.off = nil
        output.fillFromLeft = true
        output.onChange = { [weak self] v in guard let s = self else { return }; s.settings.output = v; s.updateDriveLabel(); s.dirty = true }
        for v in [drive, driveCaption, driveValue, output, outputCaption, outputValue] as [NSView] { globalCard.addSubview(v) }
        for k in 0..<GlueFx.names.count {
            let card = FxCard(bus: k)
            card.onChange = { [weak self] v in guard let s = self else { return }; s.settings.fx[k] = v; s.dirty = true }
            fxCards.append(card)
            root.addSubview(card)
        }
        for (k, name) in GlueOptions.stageNames.enumerated() {
            let items = GlueOptions.options(k).map { SegmentedBar.Item.text($0) }
            let bar = SegmentedBar(items: items, segmentWidth: k == GlueOptions.deskStage ? 58 : 62)
            bar.onSelect = { [weak self] i in guard let s = self else { return }; s.settings.stages[k] = i; s.dirty = true }
            globalCard.addSubview(bar)
            stageBars.append(bar)
            let cap = makeLabel(name.uppercased(), size: 9, weight: .medium, color: Theme.text3)
            cap.tag = 100 + k
            globalCard.addSubview(cap)
        }
        do {                                                             // always: the devices may appear after the window
            variBar.onSelect = { [weak self] i in guard let s = self else { return }; s.settings.variMu = i; s.dirty = true }
            ipsBar.onSelect = { [weak self] i in guard let s = self else { return }; s.settings.ips = i == 0 ? 15 : 30; s.dirty = true }
            qualityBar.onSelect = { [weak self] i in guard let s = self else { return }; s.settings.quality = i; s.dirty = true }
            for v in [variBar, variCaption, ipsBar, qualityBar, qualityCaption] as [NSView] { globalCard.addSubview(v) }
            summing.onChange = { [weak self] m in self?.mixChanged(m) }
            master.onChange = { [weak self] m in self?.mixChanged(m) }
            master.onRestart = { [weak self] in guard let s = self, let u = s.currentUnit() else { return }; s.backend.restartMixMeters(u) }
            summing.isHidden = true; masterScroll.isHidden = true
            masterScroll.drawsBackground = false; masterScroll.hasVerticalScroller = true; masterScroll.autohidesScrollers = true; masterScroll.documentView = master
            root.addSubview(summing); root.addSubview(masterScroll)
        }
        scroll.drawsBackground = false
        scroll.hasVerticalScroller = true
        scroll.autohidesScrollers = true
        scroll.documentView = matrix
        root.addSubview(scroll)
        backend.onUnitsChanged = { [weak self] in self?.reloadUnits() }
        reloadUnits()
        timers.append(Timer.scheduledTimer(withTimeInterval: 1.0 / 30, repeats: true) { [weak self] _ in self?.flush() })
        timers.append(Timer.scheduledTimer(withTimeInterval: 1.0 / 15, repeats: true) { [weak self] _ in self?.updateMeters() })
        window.center()
    }


    // MARK: units
    private func unitTitle(_ u: GlueUnit) -> String {
        let tail = String(u.guidHex.suffix(4))
        return backend.units.count > 1 ? "\u{2026}\(tail)" : "CHANNELS"
    }

    private func reloadUnits() {
        for v in [variBar, variCaption, ipsBar, qualityBar, qualityCaption] as [NSView] { v.isHidden = !backend.hasMix }
        if !backend.hasMix && screen != .channels { summing.isHidden = true; masterScroll.isHidden = true; screen = .channels }
        unitBar?.removeFromSuperview()
        let units = backend.units
        if units.count > 1 || (backend.hasMix && !units.isEmpty) {
            var items = units.map { SegmentedBar.Item.text(unitTitle($0)) }
            if backend.hasMix { items += [.text("SUMMING"), .text("MASTER")] }
            let bar = SegmentedBar(items: items, segmentWidth: backend.hasMix ? 88 : 120)
            bar.onSelect = { [weak self] i in self?.selectSegment(i) }
            root.addSubview(bar)
            unitBar = bar
        } else {
            unitBar = nil
        }
        unitIndex = min(unitIndex, max(0, units.count - 1))
        selectUnit(unitIndex)
        singleTimer?.invalidate()                                        // 5 s after the last change: a second unit may be on its way
        singleTimer = Timer.scheduledTimer(withTimeInterval: 5, repeats: false) { [weak self] _ in self?.ensureSingle() }
    }

    /// One unit: its aggregate with Glue, made once (the installer makes it when the unit is on; user, 2026-12-25). Not made again after the
    /// user removes it.
    private var singleTimer: Timer?
    private func ensureSingle() {
        guard backend.units.count == 1, let g = backend.units.first?.guidHex, backend.singleGlueReady(g) else { return }
        if !backend.singleGlueExists(g) {
            if GluePrefs.store.bool(forKey: GlueIDs.madeKey(g)) { return }
            guard backend.createSingleGlue(g) == noErr else { return }
        }
        GluePrefs.store.set(true, forKey: GlueIDs.madeKey(g))
        layout()
    }

    private func selectSegment(_ i: Int) {
        let n = backend.units.count
        if i < n { selectUnit(i) } else { show(i == n ? .summing : .master); unitBar?.selected = i }
    }

    // MARK: the stereo mix
    private func show(_ s: Screen) {
        flush()
        screen = s
        guard backend.hasMix else { return }
        if let u = currentUnit() {
            let m = backend.mix(u)
            if s == .summing { summing.build(names: (0..<u.inputs).map { label(u, $0) }) }
            summing.mix = m; master.mix = m; master.rate = u.rate
        }
        summing.isHidden = s != .summing; masterScroll.isHidden = s != .master
        for v in [globalCard, scroll] as [NSView] { v.isHidden = s != .channels || currentUnit() == nil }
        updateFxCards(currentUnit())
        updateStatus(); updateMixMeters(); layout()
    }
    private func mixChanged(_ m: GlueMix) { summing.mix = m; master.mix = m; mixDirty = true }
    private func updateMixMeters() {
        guard screen != .channels, let u = currentUnit() else { return }
        let m = backend.mixMeters(u)
        if screen == .summing { summing.setMeters(m) } else { master.setMeters(m) }
    }
    /// The sides of the pairs, from the names: after a names template that also sets the settings.
    private func panByName() {
        guard backend.hasMix, let u = currentUnit() else { return }
        var m = backend.mix(u)
        for c in 0..<min(u.inputs, GlueMix.tracks) { m.track[c].pan = GlueMix.pan(forName: label(u, c)) }
        backend.setMix(u, m)
        if screen != .channels { show(screen) }
    }

    private func selectUnit(_ i: Int) {
        flush()
        show(.channels)
        unitIndex = i
        unitBar?.selected = i
        let units = backend.units
        guard i < units.count else { buildCards(nil); return }
        let u = units[i]
        settings = backend.settings(u)
        buildCards(u)
    }

    private func currentUnit() -> GlueUnit? { let u = backend.units; return unitIndex < u.count ? u[unitIndex] : nil }

    // MARK: cards
    private func labelKey(_ u: GlueUnit, _ c: Int) -> String { return "label.\(u.guidHex).\(c)" }
    private func label(_ u: GlueUnit, _ c: Int) -> String {
        return GluePrefs.store.string(forKey: labelKey(u, c)) ?? (c < u.channelNames.count ? u.channelNames[c] : "Input \(c + 1)")
    }

    /// An FX return's two channels in the Glue device.
    private func fxRouting(_ u: GlueUnit, _ bus: Int) -> String { let c = u.inputs + 2 * bus; return "In \(c + 1)\u{2013}\(c + 2)" }

    private func updateFxCards(_ u: GlueUnit?) {
        for (k, card) in fxCards.enumerated() {
            card.isHidden = !hasFx(u) || screen != .channels
            guard let u = u else { continue }
            card.values = settings.fx[k]
            card.routing = fxRouting(u, k)
        }
    }

    private func hasFx(_ u: GlueUnit?) -> Bool { return (u?.channels ?? 0) >= (u?.inputs ?? 0) + 2 * GlueFx.names.count }
    private var fxBlock: CGFloat { return hasFx(currentUnit()) ? FxCard.height + Theme.pad : 0 }       // the FX row and the space under it

    private func buildCards(_ u: GlueUnit?) {
        cards.forEach { $0.removeFromSuperview() }
        cards = []
        empty.isHidden = u != nil
        globalCard.isHidden = u == nil || screen != .channels
        updateFxCards(u)
        guard let u = u else { layout(); return }
        invertSnareBottoms(u)
        for c in 0..<u.inputs {
            let card = ChannelCard(index: c, label: label(u, c))
            card.rate = u.rate
            card.routing = "In \(c + 1)"
            card.channel = settings.channels[c]
            card.onChange = { [weak self] ch in self?.channelChanged(c, ch) }
            card.onResetName = { [weak self, weak card] in
                guard let s = self, let u = s.currentUnit() else { return }
                GluePrefs.store.removeObject(forKey: s.labelKey(u, c))
                card?.label = c < u.channelNames.count ? u.channelNames[c] : "Input \(c + 1)"
            }
            card.onRename = { [weak self, weak card] t in
                guard let s = self, let u = s.currentUnit() else { return }
                if t.isEmpty { GluePrefs.store.removeObject(forKey: s.labelKey(u, c)); card?.label = c < u.channelNames.count ? u.channelNames[c] : "Input \(c + 1)" }
                else { GluePrefs.store.set(t, forKey: s.labelKey(u, c)); card?.label = t; s.nameChanged(u) }
            }
            matrix.addSubview(card)
            cards.append(card)
        }
        refreshLinks()
        for (k, bar) in stageBars.enumerated() { bar.selected = settings.stages[k] }
        variBar.selected = settings.variMu; ipsBar.selected = settings.ips == 15 ? 0 : 1; qualityBar.selected = settings.quality
        drive.value = settings.drive
        output.value = settings.output
        updateDriveLabel()
        bypass.isOn = settings.bypass
        align.isOn = settings.alignOn && settings.isAligned
        updateStatus()
        layout()
    }

    private func updateDriveLabel() {
        driveValue.stringValue = settings.drive == 0 ? "0 dB" : String(format: "+%.1f dB", settings.drive)
        outputValue.stringValue = settings.output == 0 ? "0 dB" : String(format: "%.1f dB", settings.output)
    }

    // MARK: stereo link
    private func channelChanged(_ c: Int, _ ch: GlueChannel) {
        let wasLinked = settings.channels[c].link
        settings.channels[c] = ch
        settings.propagateLink(from: c)
        if c + 1 < cards.count && (ch.link || wasLinked) { cards[c + 1].channel = settings.channels[c + 1] }
        refreshLinks()
        dirty = true
    }

    private func refreshLinks() {
        for (c, card) in cards.enumerated() { card.follows = settings.isFollower(c) ? c - 1 : nil }
    }

    // MARK: drum phase align
    private func alignClicked(_ on: Bool) {
        guard settings.isAligned else { align.isOn = false; openAlign(); return }
        settings.alignOn = on
        dirty = true
    }

    private func openAlign() {
        guard alignPanel == nil, let u = currentUnit() else { return }
        let names = cards.prefix(GlueAlign.channels).map { $0.label }
        let p = AlignPanel(backend: backend, unit: u, names: Array(names), roles: GlueAlign.suggest(names: Array(names), sources: settings.channels.map { $0.source }))
        p.onApply = { [weak self] s, roles in
            guard let w = self, w.currentUnit()?.key == u.key else { return }
            w.settings.apply(s, roles: roles)
            w.dirty = true
            w.buildCards(u)
        }
        p.onClose = { [weak self] in self?.alignPanel = nil }
        alignPanel = p
        p.show(over: window)
    }
    func debugAlign() -> NSWindow? { openAlign(); alignPanel?.measure(); return alignPanel?.frameWindow }

    /// The snare bottom is inverted by default, always (user, 2026-12-17): when a channel takes that name, and once for one that already has it.
    /// After that its button decides.
    private func invertSnareBottoms(_ u: GlueUnit) {
        for c in 0..<min(u.inputs, settings.channels.count) {
            let key = "snareBottom.\(u.guidHex).\(c)", named = GlueAlign.isSnareBottom(label(u, c))
            if named && !GluePrefs.store.bool(forKey: key) {
                GluePrefs.store.set(true, forKey: key)
                if !settings.channels[c].invert { settings.channels[c].invert = true; dirty = true }
            } else if !named {
                GluePrefs.store.removeObject(forKey: key)
            }
        }
    }
    private func nameChanged(_ u: GlueUnit) {
        invertSnareBottoms(u)
        for (c, card) in cards.enumerated() { card.channel = settings.channels[c] }
    }

    // MARK: names (the Names menu)
    static let alsoSettingsKey = "templates.alsoSettings"
    var templatesAlsoSetSettings: Bool {
        get { return GluePrefs.store.object(forKey: GlueWindowController.alsoSettingsKey) as? Bool ?? true }
        set { GluePrefs.store.set(newValue, forKey: GlueWindowController.alsoSettingsKey) }
    }

    private func applyTemplate(_ t: [GlueTemplateEntry], to u: GlueUnit) {
        var s = (u.key == currentUnit()?.key) ? settings : backend.settings(u)
        let names = GlueTemplates.apply(t, to: &s, channels: u.inputs, settings: templatesAlsoSetSettings)
        for (c, n) in names.enumerated() { GluePrefs.store.set(n, forKey: labelKey(u, c)) }
        backend.setSettings(u, s)                                                  // names alone still invert the snare bottom
        if u.key == currentUnit()?.key { settings = s }
    }

    func applyBand16() {
        guard let u = currentUnit() else { return }
        flush()
        applyTemplate(GlueTemplates.band16, to: u)
        buildCards(u)
        if templatesAlsoSetSettings { panByName() }
    }

    func resetNames() {
        guard let u = currentUnit() else { return }
        for c in 0..<u.inputs { GluePrefs.store.removeObject(forKey: labelKey(u, c)) }
        buildCards(u)
    }

    // MARK: layout
    func windowDidResize(_ notification: Notification) { layout() }

    private var isWide: Bool { return root.bounds.width >= GlueWindowController.wideFrom }
    private var perRow: Int { return isWide ? GlueWindowController.perRowWide : GlueWindowController.perRow }
    private var rows: Int { return max(1, (cards.count + perRow - 1) / perRow) }

    // The View menu: 6 per row at the standard size, or the whole screen with 8 wider cards per row.
    var isFullHD: Bool { return isWide }
    var canFullHD: Bool { return (window.screen ?? NSScreen.main)?.visibleFrame.width ?? 0 >= GlueWindowController.wideFrom }
    func setFullHD(_ on: Bool, remember: Bool = true) {
        if remember { GluePrefs.store.set(on, forKey: GlueWindowController.fullHDKey) }
        guard on, canFullHD, let screen = window.screen ?? NSScreen.main else {
            var f = window.frame
            f.size.width = window.minSize.width
            window.setFrame(f, display: false)
            fitToContent()
            window.center()
            return
        }
        window.setFrame(screen.visibleFrame, display: true)
        layout()
    }

    private func layout() {
        let w = root.bounds.width, pad = Theme.pad
        title.frame = NSRect(x: pad, y: 16, width: 140, height: 20)
        if let bar = unitBar { bar.frame.origin = NSPoint(x: pad + 150, y: 11) }
        aggregateButton.isHidden = backend.units.isEmpty
        if let u = currentUnit() { aggregateButton.title = backend.singleGlueExists(u.guidHex) ? "Remove Aggregate" : "Create Aggregate" }
        aggregateButton.setFrameSize(aggregateButton.intrinsicContentSize)
        aggregateButton.frame.origin = NSPoint(x: w - pad - aggregateButton.frame.width, y: 13)
        bypass.setFrameSize(NSSize(width: 62, height: 22))
        bypass.frame.origin = NSPoint(x: (aggregateButton.isHidden ? w - pad : aggregateButton.frame.minX - 12) - 62, y: 15)
        // ALIGN switches the phase align on and off; the button beside it opens its window (before the first measurement, ALIGN does)
        alignOpen.frame = NSRect(x: bypass.frame.minX - 12 - 24, y: 15, width: 24, height: 22)
        align.frame = NSRect(x: alignOpen.frame.minX - 2 - 54, y: 15, width: 54, height: 22)
        align.isHidden = currentUnit() == nil || screen != .channels; alignOpen.isHidden = align.isHidden; bypass.isHidden = screen != .channels
        let edge = align.isHidden ? (aggregateButton.isHidden ? w - pad : aggregateButton.frame.minX - 12) : align.frame.minX - 12
        let left = (unitBar?.frame.maxX ?? title.frame.maxX) + 16
        let sw = min(Theme.textWidth(status.stringValue, font: Theme.font(11)) + 8, max(0, edge - left))
        status.frame = NSRect(x: edge - sw, y: 18, width: sw, height: 16)
        status.alignment = .right
        for v in [summing, masterScroll] as [NSView] where backend.hasMix { v.frame = NSRect(x: 0, y: Theme.headerHeight, width: w, height: max(0, root.bounds.height - Theme.headerHeight)) }
        master.frame = NSRect(x: 0, y: 0, width: w, height: max(MasterView.minHeight, masterScroll.frame.height))
        let gy = Theme.headerHeight + pad
        globalCard.frame = NSRect(x: pad, y: gy, width: w - pad * 2, height: colourHeight)
        // Two columns: Transformer / Desk on the left, Tube / Tape on the right, captions centred on their bars; then Drive and Output.
        let capW: CGFloat = 92
        let colW = capW + stageBars.reduce(0) { max($0, $1.frame.width) }
        let dw: CGFloat = isWide ? 420 : 120                                // Drive and Output
        let pitch = max(colW + 16, (globalCard.frame.width - 36 - dw - 24) / 2)
        // Transformer, Tube / Desk, Tape; with Vari-mu, in the signal's order: Transformer, Tube / Vari-mu, Desk / Tape and its speed, Quality
        let all: [(SegmentedBar, NSView?)] = stageBars.enumerated().map { ($0.element, globalCard.viewWithTag(100 + $0.offset)) }
        let order = backend.hasMix ? [all[0], all[1], (variBar, variCaption), all[2], all[3], (qualityBar, qualityCaption)] : all
        for (k, (bar, cap)) in order.enumerated() {
            let row = k / 2, col = k % 2
            let x = 18 + CGFloat(col) * pitch
            let y: CGFloat = Card.contentTop - 4 + CGFloat(row) * 38
            bar.frame.origin = NSPoint(x: x + capW, y: y)
            cap?.frame = NSRect(x: x, y: y + (bar.frame.height - 14) / 2 + 1, width: capW, height: 14)
        }
        ipsBar.frame.origin = NSPoint(x: stageBars[3].frame.maxX + 6, y: stageBars[3].frame.minY)
        // Drive and Output: right of the stage columns, each a caption and value with its slider under them
        let dx = globalCard.frame.width - 18 - dw
        for (caption, value, slider, y) in [(driveCaption, driveValue, drive, CGFloat(30)), (outputCaption, outputValue, output, CGFloat(72))] {
            caption.frame = NSRect(x: dx, y: y + 2, width: 60, height: 14)
            value.frame = NSRect(x: dx + dw - 70, y: y, width: 70, height: 16)
            slider.frame = NSRect(x: dx, y: y + 17, width: dw, height: 16)
        }
        let fy = gy + globalCard.frame.height + pad, fw = (w - pad * 2 - 16) / 3
        for (k, card) in fxCards.enumerated() { card.frame = NSRect(x: pad + CGFloat(k) * (fw + 8), y: fy, width: fw, height: FxCard.height) }
        let my = fy + fxBlock
        scroll.frame = NSRect(x: 0, y: my, width: w, height: max(0, root.bounds.height - my))
        empty.frame = NSRect(x: pad, y: my + 8, width: w - pad * 2, height: 18)
        let gap = GlueWindowController.gap, n = perRow
        let cw = ((w - pad * 2 - CGFloat(n - 1) * gap) / CGFloat(n)).rounded(.down)
        // Wide: the rows share the height, so every card is on screen when they fit; otherwise (and at 6 per row) the standard height, scrolling.
        let share = ((scroll.frame.height - (pad - gap)) / CGFloat(rows) - gap).rounded(.down)
        let ch = isWide && share >= ChannelCard.minHeight ? min(share, 420) : ChannelCard.height
        matrix.frame = NSRect(x: 0, y: 0, width: w, height: max(scroll.frame.height, CGFloat(rows) * (ch + gap) + pad - gap))
        for (i, card) in cards.enumerated() {
            let r = i / n, c = i % n
            card.frame = NSRect(x: pad + CGFloat(c) * (cw + gap), y: CGFloat(r) * (ch + gap), width: cw, height: ch)
        }
    }

    /// Fits the window to the matrix (up to the screen's height).
    func fitToContent() {
        let want = Theme.headerHeight + Theme.pad + colourHeight + Theme.pad + fxBlock + CGFloat(rows) * (ChannelCard.height + GlueWindowController.gap) + Theme.pad
        let screenH = (window.screen ?? NSScreen.main)?.visibleFrame.height ?? 1000
        var f = window.frame
        let content = window.contentRect(forFrameRect: f)
        let h = min(want, screenH - (f.height - content.height))
        f.size.height = h + (f.height - content.height)
        window.setFrame(f, display: true)
        layout()
    }

    // MARK: state
    private func updateStatus() {
        guard let u = currentUnit() else { status.stringValue = ""; return }
        let m = backend.meters(u)
        let rate = u.rate.truncatingRemainder(dividingBy: 1000) == 0 ? String(format: "%.0f", u.rate / 1000) : String(format: "%.1f", u.rate / 1000)
        let text = "\(u.name)  \u{00B7}  \(m.running ? "running" : "idle")  \u{00B7}  \(rate) kHz  \u{00B7}  \(u.inputs) inputs  \u{00B7}  latency \(backend.latency(u))"
        if text != status.stringValue { status.stringValue = text; layout() }
    }

    private func updateMeters() {
        guard let u = currentUnit() else { return }
        let m = backend.meters(u)
        for (c, card) in cards.enumerated() {
            card.setMeters(gr: c < m.gr.count ? m.gr[c] : 0, hit: c < m.hit.count ? m.hit[c] : 0)
        }
        for (k, card) in fxCards.enumerated() { card.setMeter(k < m.fx.count ? m.fx[k] : 0) }
        updateStatus()
        updateMixMeters()
    }

    private func flush() {
        if mixDirty { mixDirty = false; if let u = currentUnit() { backend.setMix(u, summing.mix) } }
        guard dirty, let u = currentUnit() else { return }
        dirty = false
        backend.setSettings(u, settings)
    }

    private func toggleAggregate() {
        guard let g = currentUnit()?.guidHex else { return }
        GluePrefs.store.set(true, forKey: GlueIDs.madeKey(g))            // from here on it is the user's choice
        if backend.singleGlueExists(g) { backend.removeSingleGlue(g) }
        else {
            let r = backend.createSingleGlue(g)
            if r != noErr {
                let a = NSAlert(); a.messageText = "Could not create the aggregate"; a.informativeText = "Core Audio error \(r)."
                a.runModal()
            }
        }
        layout()
    }

    func debugTouchFilter(_ c: Int, _ filter: Int) { if c < cards.count { cards[c].debugTouchFilter(filter) } }
    func debugBeginRename(_ c: Int) { if c < cards.count { cards[c].beginRename() } }

    func debugShowMix(master m: Bool) { selectSegment(backend.units.count + (m ? 1 : 0)) }

    func windowWillClose(_ notification: Notification) { flush(); timers.forEach { $0.invalidate() }; NSApp.terminate(nil) }
}
