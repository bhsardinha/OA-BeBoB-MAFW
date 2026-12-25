// OpenAudio Glue app - the MASTER screen: the mix's meters, EQ, colour, bus compressor and limiter (user, 2026-12-22: "a kind of master bus tab
// with all controls avaliable and possibility to push it up to -0.1dBFS with some measurement tools, some limiter that i can control the
// threshold and some RMS and K-12 scale"). In the order of the signal: Input, EQ, Desk, compressor, Vari-mu, Tape, Width, Output, limiter.
import AppKit

final class MasterView: FlippedView {
    var mix = GlueMix() { didSet { if mix != oldValue { apply() } } }
    var rate = 48000.0 { didSet { eq.rate = rate } }
    var onChange: ((GlueMix) -> Void)?
    var onRestart: (() -> Void)?

    private final class Cell { let spec: GlueMasterKnob, knob = Knob(), caption: NSTextField, value: NSTextField
        init(_ s: GlueMasterKnob) { spec = s; caption = makeLabel(s.name.uppercased(), size: 9, weight: .medium, color: Theme.text3, align: .center); value = makeLabel("", size: 11, color: Theme.text2, align: .center) } }
    private struct Row { let key: GlueMasterKey, bar: SegmentedBar, caption: NSTextField, values: [Double] }

    static let minHeight = 2 * Theme.pad + 2 * gap + MasterReadings.minHeight + mid + low        // under it the screen scrolls
    private static let gap: CGFloat = 8, mid: CGFloat = 156, low: CGFloat = 118

    private let eqCard = Card(title: "EQ"), colour = Card(title: "COLOUR"), comp = Card(title: "BUS COMPRESSOR"), level = Card(title: "LEVEL"), limit = Card(title: "LIMITER")
    private let meter = MasterMeterView(), readings = MasterReadings()
    private var ticks = 0
    private let eq = EQGraphView(frame: .zero), hp = StepKnob(positions: GlueEQMath.filterPositions), lp = StepKnob(positions: GlueEQMath.filterPositions)
    private let hpCaption = makeLabel("HP", size: 9, weight: .medium, color: Theme.text3, align: .center), lpCaption = makeLabel("LP", size: 9, weight: .medium, color: Theme.text3, align: .center)
    private var rows: [Row] = [], ips = SegmentedBar(items: [.text("15 ips"), .text("30 ips")], segmentWidth: 50)
    private var levelCells: [Cell] = [], compCells: [Cell] = [], apiCells: [Cell] = [], limitCells: [Cell] = []
    private let mode = SegmentedBar(items: GlueMix.modes.map { SegmentedBar.Item.text($0) }, segmentWidth: 44)
    private var apiRows: [Row] = []                                     // knee, side-chain tilt, type
    private let mono = PillButton("MONO"), limiterOn = PillButton("ON")

    init() {
        super.init(frame: .zero)
        for v in [meter, readings, eqCard, colour, comp, level, limit] as [NSView] { addSubview(v) }
        readings.restart.onAction = { [weak self] in self?.onRestart?() }
        eq.detailed = true
        for v in [eq, hp, lp, hpCaption, lpCaption] as [NSView] { eqCard.addSubview(v) }
        eq.onChange = { [weak self] b in self?.edit { $0.bands = b } }
        hp.onChange = { [weak self] v in self?.edit { $0.highpass = v } }; hp.onTouch = { [weak self] v in self?.eq.showFilter(0, v) }
        lp.onChange = { [weak self] v in self?.edit { $0.lowpass = v } }; lp.onTouch = { [weak self] v in self?.eq.showFilter(1, v) }
        for (key, name, items) in [(GlueMasterKey.desk, "DESK", GlueOptions.deskNames), (.variMu, "VARI-MU", GlueOptions.levelNames), (.tape, "TAPE", GlueOptions.levelNames)] {
            let bar = SegmentedBar(items: items.map { SegmentedBar.Item.text($0) }, segmentWidth: 58), cap = makeLabel(name, size: 9, weight: .medium, color: Theme.text3)
            bar.onSelect = { [weak self] i in self?.edit { $0[key] = Double(i) } }
            rows.append(Row(key: key, bar: bar, caption: cap, values: [])); colour.addSubview(bar); colour.addSubview(cap)
        }
        ips.onSelect = { [weak self] i in self?.edit { $0[.ips] = i == 0 ? 15 : 30 } }
        colour.addSubview(ips)
        func cells(_ specs: [GlueMasterKnob], in card: Card) -> [Cell] {
            return specs.map { s in
                let c = Cell(s)
                c.knob.minValue = 0; c.knob.maxValue = s.steps; c.knob.bipolar = s.bipolar; c.knob.defaultValue = s.step(GlueMix.rest(s.key))
                c.knob.onChange = { [weak self] v in self?.edit { $0[s.key] = s.value(v) } }
                for v in [c.knob, c.caption, c.value] as [NSView] { card.addSubview(v) }
                return c
            }
        }
        levelCells = cells([.input, .width, .output], in: level)
        compCells = cells(GlueMasterKnob.comp, in: comp)
        apiCells = cells(GlueMasterKnob.api, in: comp)
        mode.onSelect = { [weak self] i in self?.edit { $0[.compMode] = Double(i) } }
        comp.addSubview(mode)
        for (key, name, items) in [(GlueMasterKey.apiKnee, "KNEE", GlueMix.apiKnees), (.apiTilt, "SC TILT", GlueMix.apiTilts), (.apiType, "TYPE", GlueMix.apiTypes)] {
            let bar = SegmentedBar(items: items.map { SegmentedBar.Item.text($0) }, segmentWidth: 46), cap = makeLabel(name, size: 9, weight: .medium, color: Theme.text3)
            bar.onSelect = { [weak self] i in self?.edit { $0[key] = Double(i) } }
            apiRows.append(Row(key: key, bar: bar, caption: cap, values: [])); comp.addSubview(bar); comp.addSubview(cap)
        }
        limitCells = cells(GlueMasterKnob.limiter, in: limit)
        mono.solid = true; mono.onColor = Theme.solo; mono.onClick = { [weak self] b in self?.edit { $0[.mono] = b.isOn ? 1 : 0 } }
        limiterOn.solid = true; limiterOn.onColor = Theme.green; limiterOn.onClick = { [weak self] b in self?.edit { $0[.limiter] = b.isOn ? 1 : 0 } }
        level.addSubview(mono); limit.addSubview(limiterOn)
        apply()
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    private func edit(_ f: (inout GlueMix) -> Void) { f(&mix); onChange?(mix) }
    private func apply() {
        for c in levelCells + compCells + apiCells + limitCells { let v = mix[c.spec.key]; c.knob.value = c.spec.step(v); c.value.stringValue = c.spec.text(v) }
        for r in rows + apiRows { r.bar.selected = Int(mix[r.key]) }
        let api = mix[.compMode] == 1
        mode.selected = api ? 1 : 0
        for c in compCells { c.knob.isHidden = api; c.caption.isHidden = api; c.value.isHidden = api }
        for c in apiCells { c.knob.isHidden = !api; c.caption.isHidden = !api; c.value.isHidden = !api }
        for r in apiRows { r.bar.isHidden = !api; r.caption.isHidden = !api }
        ips.selected = mix[.ips] == 15 ? 0 : 1
        mono.isOn = mix[.mono] != 0; limiterOn.isOn = mix[.limiter] != 0
        for c in limitCells { c.knob.isEnabled = limiterOn.isOn }
        eq.bands = mix.bands; eq.highpass = mix.highpass; eq.lowpass = mix.lowpass; hp.value = mix.highpass; lp.value = mix.lowpass
    }

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        typealias V = MasterView
        let pad = Theme.pad, gap = V.gap, w = s.width - 2 * pad
        // above: the EQ over the meter on two thirds, the numbers on the other
        let top = max(MasterReadings.minHeight, s.height - 2 * pad - 2 * gap - V.mid - V.low), third = (w / 3).rounded(), wide = w - third - gap
        eqCard.frame = NSRect(x: pad, y: pad, width: wide, height: top - gap - MasterMeterView.height)
        meter.frame = NSRect(x: pad, y: eqCard.frame.maxY + gap, width: wide, height: MasterMeterView.height)
        readings.frame = NSRect(x: pad + wide + gap, y: pad, width: third, height: top)
        // below: the controls, both rows on the same columns
        let y2 = pad + top + gap, y3 = y2 + V.mid + gap, left = max(524, (w * 0.42).rounded()), right = w - left - gap
        colour.frame = NSRect(x: pad, y: y2, width: left, height: V.mid); comp.frame = NSRect(x: pad + left + gap, y: y2, width: right, height: V.mid)
        level.frame = NSRect(x: pad, y: y3, width: left, height: V.low); limit.frame = NSRect(x: pad + left + gap, y: y3, width: right, height: V.low)
        // EQ, its filters in the header
        eq.frame = NSRect(x: 12, y: 40, width: wide - 24, height: max(40, eqCard.frame.height - 52))
        for (k, (knob, cap)) in [(hp, hpCaption), (lp, lpCaption)].enumerated() {
            let x = wide - 12 - 130 + CGFloat(k) * 70
            cap.frame = NSRect(x: x, y: 14, width: 24, height: 12); knob.frame = NSRect(x: x + 28, y: 5, width: 30, height: 30)
        }
        for (i, r) in rows.enumerated() {
            let y = 34 + CGFloat(i) * 38
            r.caption.frame = NSRect(x: 18, y: y + 9, width: 64, height: 14); r.bar.frame.origin = NSPoint(x: 86, y: y)
        }
        ips.frame.origin = NSPoint(x: rows[2].bar.frame.maxX + 10, y: rows[2].bar.frame.minY)
        func place(_ cells: [Cell], x: CGFloat, width: CGFloat, y: CGFloat) {
            let c = width / CGFloat(cells.count)
            for (i, k) in cells.enumerated() {
                let cx = x + CGFloat(i) * c
                k.knob.frame = NSRect(x: cx + (c - 44) / 2, y: y, width: 44, height: 44)
                k.caption.frame = NSRect(x: cx, y: y + 45, width: c, height: 12); k.value.frame = NSRect(x: cx, y: y + 58, width: c, height: 15)
            }
        }
        mode.frame.origin = NSPoint(x: right - 14 - mode.frame.width, y: 4)
        place(compCells, x: 8, width: right - 16, y: 50)
        place(apiCells, x: 8, width: right - 16, y: 38)
        let captions: [CGFloat] = [36, 50, 34], bars = apiRows.reduce(0) { $0 + $1.bar.frame.width } + captions.reduce(0, +)
        let between = ((right - 36 - bars) / 2).rounded(.down)
        var x: CGFloat = 18
        for (r, c) in zip(apiRows, captions) { r.caption.frame = NSRect(x: x, y: 128, width: c, height: 14); r.bar.frame.origin = NSPoint(x: x + c, y: 119); x += c + r.bar.frame.width + between }
        place(levelCells, x: 8, width: left - 16 - 78, y: 34)
        mono.frame = NSRect(x: left - 18 - 58, y: 46, width: 58, height: 24)
        limiterOn.frame = NSRect(x: 18, y: 46, width: 58, height: 24)
        place(limitCells, x: 90, width: right - 90 - 8, y: 34)
    }

    func setMeters(_ m: GlueMixMeters) {
        let text = ticks % 4 == 0                                       // the numbers about four times a second
        ticks += 1
        meter.set(k12: m.k12, peak: m.peak, text: text)
        readings.set(m, text: text)
    }
}
