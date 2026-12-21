// OpenAudio Glue app - one channel's card in the matrix: number, label (the device's channel name; double-click to rename) and its
// routing, the ON pill, the compressor (Source menu, threshold slider, gain-reduction bar with the Drums hit lift), the EQ graph with its
// HP and LP filter knobs, and the three FX sends.
// Static parts are drawn once into the card's layer; the meter bars move as layers (GPU-first, the main panel's rule).
import AppKit

/// A horizontal value slider in 0.5 dB steps. Threshold: -40 ... 0 dB, filled from the knob to the right, 0 = off (the resting value).
/// Drive, Output and the FX send are filled from the left. Drag across; double-click = the resting value.
final class ThresholdSlider: FlippedView {
    var value = 0.0 { didSet { if value != oldValue { needsDisplay = true } } }
    var isEnabled = true { didSet { needsDisplay = true } }
    var onChange: ((Double) -> Void)?
    var range: ClosedRange<Double> = GlueOptions.thresholdRange
    var rest = 0.0                                  // the double-click value
    var off: Double? = 0.0                          // drawn without a fill (nil: always filled)
    var fillFromLeft = false
    private var t: CGFloat { return CGFloat((value - range.lowerBound) / (range.upperBound - range.lowerBound)) }

    override func draw(_ dirtyRect: NSRect) {
        Theme.dimmed(isEnabled ? 1 : Theme.disabledAlpha) {
            let track = NSRect(x: 0, y: bounds.midY - 2, width: bounds.width, height: 4)
            Theme.fill(track, radius: 2, Theme.track)
            let off = value == self.off
            if !off {
                let fill = fillFromLeft ? NSRect(x: 0, y: track.minY, width: bounds.width * t, height: 4)
                                        : NSRect(x: bounds.width * t, y: track.minY, width: bounds.width * (1 - t), height: 4)
                Theme.fill(fill, radius: 2, Theme.accent.withAlphaComponent(0.55))
            }
            let knob = NSRect(x: max(0, min(bounds.width - 10, bounds.width * t - 5)), y: bounds.midY - 6, width: 10, height: 12)
            Theme.fill(knob, radius: 3, off ? Theme.text3 : Theme.capFace)
        }
    }

    private func set(_ p: NSPoint) {
        let r = range
        let v = r.lowerBound + Double(min(max(p.x / bounds.width, 0), 1)) * (r.upperBound - r.lowerBound)
        let stepped = (v * 2).rounded() / 2
        if stepped != value { value = stepped; onChange?(stepped) }
    }
    override func mouseDown(with event: NSEvent) {
        guard isEnabled else { return }
        if event.clickCount == 2 { value = rest; onChange?(rest); return }
        set(convert(event.locationInWindow, from: nil))
    }
    override func mouseDragged(with event: NSEvent) { guard isEnabled else { return }; set(convert(event.locationInWindow, from: nil)) }
}

/// The card's name: lets clicks through to the card (double-click to rename) except while it is being edited.
final class LabelField: NSTextField {
    var passesClicks = true
    override func hitTest(_ point: NSPoint) -> NSView? { return passesClicks ? nil : super.hitTest(point) }
}

final class ChannelCard: FlippedView {
    static let width: CGFloat = 196, height: CGFloat = 316        // the standard size; the parts follow the card, the EQ graph takes the extra height
    static let minHeight: CGFloat = 284
    static let maxGrDb: Float = 20

    let index: Int
    var label: String { didSet { labelField.stringValue = label; needsDisplay = true } }
    var routing: String = "" { didSet { if routing != oldValue { needsDisplay = true } } }
    var channel = GlueChannel() { didSet { apply() } }
    var rate = 48000.0 { didSet { eq.rate = rate } }
    var onChange: ((GlueChannel) -> Void)?
    var onRename: ((String) -> Void)?
    var onResetName: (() -> Void)?
    /// Set on the second channel of a linked pair: it shows its leader's settings and its controls are locked.
    var follows: Int? { didSet { if follows != oldValue { apply(); needsDisplay = true } } }
    var isLeaderSlot: Bool { return index % 2 == 0 }

    private let on = PillButton("ON")
    private let link = PillButton("LINK")
    private let polarity = PillButton("\u{00D8}")
    private let source = FlatButton("General")
    private let threshold = ThresholdSlider()
    private let eq = EQGraphView(frame: .zero)
    private let filters = [StepKnob(positions: GlueEQMath.filterPositions), StepKnob(positions: GlueEQMath.filterPositions)]      // HP, LP
    private let sends = GlueFx.names.map { _ in SendKnob() }
    private let sendValues = GlueFx.names.map { _ in makeLabel("", size: 10, color: Theme.text2, align: .center) }
    private let labelField = LabelField(string: "")
    private var renaming = false
    private let thrValue = makeLabel("Off", size: 10, color: Theme.text2, align: .right)
    private let grValue = makeLabel("", size: 10, color: Theme.solo, align: .center)      // the colour of its bar; no caption
    private let grWell = CALayer(), grBar = CALayer(), hitBar = CALayer()

    init(index: Int, label: String) {
        self.index = index
        self.label = label
        super.init(frame: NSRect(x: 0, y: 0, width: ChannelCard.width, height: ChannelCard.height))
        wantsLayer = true
        canDrawSubviewsIntoLayer = false
        on.onColor = Theme.green
        on.solid = true
        on.onClick = { [weak self] b in guard let s = self else { return }; s.channel.on = b.isOn; s.onChange?(s.channel) }
        link.onColor = Theme.accent
        link.solid = true
        link.fontSize = 9
        link.toolTip = "Stereo link: channel \(index + 2) follows this one (EQ, compressor, on/off; one gain reduction for both)"
        link.onClick = { [weak self] b in guard let s = self else { return }; s.channel.link = b.isOn; s.onChange?(s.channel) }
        polarity.fontSize = 10
        polarity.solid = true
        polarity.toolTip = "Polarity"
        polarity.onClick = { [weak self] b in guard let s = self else { return }; s.channel.invert = b.isOn; s.onChange?(s.channel) }
        source.onAction = { [weak self] in self?.showSourceMenu() }
        threshold.onChange = { [weak self] v in guard let s = self else { return }; s.channel.threshold = v; s.onChange?(s.channel) }
        eq.onChange = { [weak self] b in guard let s = self else { return }; s.channel.bands = b; s.onChange?(s.channel) }
        filters[0].onChange = { [weak self] v in guard let s = self else { return }; s.channel.highpass = v; s.onChange?(s.channel) }
        filters[1].onChange = { [weak self] v in guard let s = self else { return }; s.channel.lowpass = v; s.onChange?(s.channel) }
        for (k, knob) in filters.enumerated() { knob.onTouch = { [weak self] v in self?.eq.showFilter(k, v) } }        // the value shows in the graph, as a band's does
        for (k, knob) in sends.enumerated() {
            knob.onChange = { [weak self] v in guard let s = self else { return }; s.channel.sends[k] = v; s.onChange?(s.channel) }
            if k == 1 { knob.onRightClick = { [weak self] in guard let s = self else { return }; s.channel.echoLofi = !s.channel.echoLofi; s.onChange?(s.channel) } }
        }
        labelField.isBordered = false; labelField.drawsBackground = false; labelField.isEditable = false; labelField.isSelectable = false
        labelField.font = Theme.font(12, .semibold); labelField.textColor = Theme.text; labelField.stringValue = label
        labelField.lineBreakMode = .byTruncatingTail
        labelField.focusRingType = .none
        labelField.target = self; labelField.action = #selector(renamed)
        for v in [on, link, polarity, source, threshold, eq, labelField, thrValue, grValue] as [NSView] { addSubview(v) }
        for v in sends { addSubview(v) }
        for v in sendValues { addSubview(v) }
        for v in filters { addSubview(v) }
        link.isHidden = !isLeaderSlot
        for l in [grWell, grBar, hitBar] { l.actions = ["bounds": NSNull(), "position": NSNull(), "frame": NSNull()]; layer?.addSublayer(l) }
        grWell.backgroundColor = Theme.well.cgColor; grWell.cornerRadius = 2
        grBar.backgroundColor = Theme.solo.cgColor; grBar.cornerRadius = 2
        hitBar.backgroundColor = Theme.green.cgColor; hitBar.cornerRadius = 2
        layoutParts()
        apply()
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    override func setFrameSize(_ newSize: NSSize) {
        super.setFrameSize(newSize)
        layoutParts()
        needsDisplay = true
    }

    private static let eqTop: CGFloat = 136, sendKnob: CGFloat = 38, sendBlock: CGFloat = 38 + 28       // a send: knob, name, value
    private var eqHeight: CGFloat { return max(88, (bounds.height * 0.3).rounded()) }
    /// The send row, centred in what the graph leaves.
    private var sendTop: CGFloat {
        let bottom = ChannelCard.eqTop + eqHeight
        return bottom + ((bounds.height - bottom - ChannelCard.sendBlock) / 2).rounded()
    }
    private var sendWidth: CGFloat { return ((bounds.width - 16) / 3).rounded(.down) }
    private func sendX(_ k: Int) -> CGFloat { return 8 + CGFloat(k) * sendWidth }
    // "HP (knob) | (knob) LP", against the right edge of the Source's row
    private static let filterKnob: CGFloat = 26, filterText: CGFloat = 16
    private func filterX(_ k: Int) -> CGFloat {
        let right = bounds.width - 12 - ChannelCard.filterText - 2
        return k == 1 ? right - ChannelCard.filterKnob : right - 2 * ChannelCard.filterKnob - 9
    }

    private func layoutParts() {
        let w = bounds.width, m: CGFloat = 12
        labelField.frame = NSRect(x: m + 22, y: 9, width: w - m * 2 - 22 - 44, height: 17)
        on.frame = NSRect(x: w - m - 38, y: 9, width: 38, height: 20)
        link.frame = NSRect(x: w - m - 38, y: 31, width: 38, height: 15)        // on the routing line, under ON
        polarity.frame = NSRect(x: w - m - 38 - 4 - 20, y: 31, width: 20, height: 15)
        source.frame = NSRect(x: m, y: 52, width: filterX(0) - ChannelCard.filterText - 8 - m, height: 24)
        for k in 0..<2 { filters[k].frame = NSRect(x: filterX(k), y: 51, width: ChannelCard.filterKnob, height: ChannelCard.filterKnob) }
        grValue.frame = NSRect(x: (w / 2).rounded() - 18, y: 84, width: 36, height: 14)
        thrValue.frame = NSRect(x: w - m - 56, y: 84, width: 56, height: 14)
        threshold.frame = NSRect(x: m, y: 100, width: w - m * 2, height: 16)
        grWell.frame = CGRect(x: m, y: 122, width: w - m * 2, height: 5)
        eq.frame = NSRect(x: m, y: ChannelCard.eqTop, width: w - m * 2, height: eqHeight)
        for k in 0..<sends.count {                                                  // knob, the bus's name, its value, on one axis
            sends[k].frame = NSRect(x: sendX(k) + ((sendWidth - ChannelCard.sendKnob) / 2).rounded(), y: sendTop, width: ChannelCard.sendKnob, height: ChannelCard.sendKnob)
            sendValues[k].frame = NSRect(x: sends[k].frame.midX - 22, y: sendTop + ChannelCard.sendKnob + 14, width: 44, height: 14)
        }
    }

    override func draw(_ dirtyRect: NSRect) {
        Theme.fill(bounds, radius: Theme.radius, Theme.surface)
        let m: CGFloat = 12
        Theme.fill(NSRect(x: m, y: 9, width: 18, height: 18), radius: 4, Theme.raised)
        Theme.draw("\(index + 1)", in: NSRect(x: m, y: 9, width: 18, height: 18), font: Theme.mono(10, .semibold), color: Theme.text2)
        let route = follows.map { routing + "  \u{00B7}  LINKED TO \($0 + 1)" } ?? routing
        Theme.caption(route, in: NSRect(x: m, y: 31, width: bounds.width - m * 2 - 64, height: 12), color: follows == nil ? Theme.text3 : Theme.accent,
                      align: .left, size: 9)
        if follows != nil { Theme.fill(NSRect(x: 0, y: 14, width: 3, height: 10), radius: 1.5, Theme.accent) }   // the link, at the left edge
        Theme.caption("THRESHOLD", in: NSRect(x: m, y: 86, width: 80, height: 12), color: Theme.text3, align: .left, size: 9)
        let tw = ChannelCard.filterText
        Theme.caption("HP", in: NSRect(x: filterX(0) - tw - 2, y: 58, width: tw, height: 12), color: Theme.text3, align: .right, size: 9)
        Theme.caption("LP", in: NSRect(x: filterX(1) + ChannelCard.filterKnob + 2, y: 58, width: tw, height: 12), color: Theme.text3, align: .left, size: 9)
        Theme.fill(NSRect(x: filterX(1) - 5, y: 57, width: 1, height: 14), radius: 0, Theme.track)
        for (k, name) in GlueFx.names.enumerated() {                                // the Echo says when its send is full range
            let full = k == 1 && !channel.echoLofi
            Theme.caption(full ? "ECHO HI-FI" : name.uppercased(), in: NSRect(x: sends[k].frame.midX - 30, y: sendTop + ChannelCard.sendKnob + 3, width: 60, height: 11), color: full ? Theme.text2 : Theme.text3, align: .center, size: 8)
        }
    }

    private func apply() {
        let c = channel
        on.isOn = c.on
        on.title = c.on ? "ON" : "OFF"
        source.title = GlueOptions.sourceNames[min(max(c.source, 0), GlueOptions.sourceNames.count - 1)]
        threshold.value = c.threshold
        thrValue.stringValue = c.threshold >= 0 ? "Off" : String(format: "%.1f dB", c.threshold)
        eq.bands = c.bands
        link.isOn = c.link
        polarity.isOn = c.invert                                                   // each microphone's own, also in a linked pair
        let locked = follows != nil
        on.isEnabled = !locked
        let enabled = c.on && !locked
        source.isEnabled = enabled; threshold.isEnabled = enabled; eq.isEnabled = enabled
        thrValue.textColor = enabled ? Theme.text2 : Theme.text4
        eq.highpass = c.highpass
        eq.lowpass = c.lowpass
        for (k, position) in [c.highpass, c.lowpass].enumerated() {
            filters[k].value = position
            filters[k].isEnabled = enabled
        }
        for (k, s) in c.sends.enumerated() {                                        // a channel that is off still sends
            sends[k].send = s
            sends[k].isEnabled = !locked
            sendValues[k].stringValue = s.text
            sendValues[k].textColor = locked ? Theme.text4 : (s.on ? Theme.text : Theme.text3)
        }
        needsDisplay = true                                                        // the Echo's caption
        labelField.textColor = c.on ? Theme.text : Theme.text3
        if !enabled || c.threshold >= 0 { setMeters(gr: 0, hit: 0) }
    }

    /// Gain reduction grows from the right (<= 0 dB); the expander's hit lift shows as a green bar from the left.
    func setMeters(gr: Float, hit: Float) {
        let well = grWell.frame
        let f = CGFloat(min(max(-gr, 0), ChannelCard.maxGrDb) / ChannelCard.maxGrDb)
        grBar.frame = CGRect(x: well.maxX - well.width * f, y: well.minY, width: well.width * f, height: well.height)
        let h = CGFloat(min(max(hit, 0), 6) / 6) * well.width * 0.3
        hitBar.frame = CGRect(x: well.minX, y: well.minY, width: h, height: well.height)
        let text = channel.on && channel.threshold < 0 && gr <= -0.05 ? String(format: "%.1f", gr) : ""
        if grValue.stringValue != text { grValue.stringValue = text }
    }

    private func showSourceMenu() {
        let menu = NSMenu()
        for i in GlueOptions.sourceOrder {
            let item = NSMenuItem(title: GlueOptions.sourceNames[i], action: #selector(pickSource(_:)), keyEquivalent: "")
            item.target = self; item.tag = i; item.state = i == channel.source ? .on : .off
            menu.addItem(item)
        }
        menu.popUp(positioning: nil, at: NSPoint(x: source.frame.minX, y: source.frame.maxY + 2), in: self)
    }
    @objc private func pickSource(_ item: NSMenuItem) { channel.source = item.tag; onChange?(channel) }

    override func mouseDown(with event: NSEvent) {
        let p = convert(event.locationInWindow, from: nil)
        if event.clickCount == 2 && labelField.frame.insetBy(dx: -4, dy: -4).contains(p) { beginRename() }   // rename in place
    }

    /// Rename in place. selectText alone makes the field first responder and selects the name; calling makeFirstResponder first
    /// would start an edit that selectText then ends (NSWindow endEditingFor), firing renamed() at once (found 2026-10-28).
    @objc func beginRename() {
        renaming = true
        labelField.passesClicks = false
        labelField.isEditable = true; labelField.isSelectable = true; labelField.drawsBackground = true
        labelField.backgroundColor = Theme.raised
        labelField.selectText(nil)
    }

    func debugTouchFilter(_ k: Int) { eq.showFilter(k, filters[k].value) }           // the snapshots

    // Right-click: rename, or go back to the device's name.
    override func menu(for event: NSEvent) -> NSMenu? {
        let m = NSMenu()
        let r = NSMenuItem(title: "Rename\u{2026}", action: #selector(beginRename), keyEquivalent: ""); r.target = self; m.addItem(r)
        let d = NSMenuItem(title: "Use the Device's Name", action: #selector(resetName), keyEquivalent: ""); d.target = self; m.addItem(d)
        return m
    }
    @objc private func resetName() { onResetName?() }
    @objc private func renamed() {
        guard renaming else { return }                       // only the end of a rename this card started
        renaming = false
        labelField.passesClicks = true
        labelField.isEditable = false; labelField.isSelectable = false; labelField.drawsBackground = false
        let t = labelField.stringValue.trimmingCharacters(in: .whitespaces)
        onRename?(t)
    }
}
