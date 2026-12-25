// OpenAudio Glue app - the mix's K-12 meters (0 = -12 dBFS): RMS in full colour, the peak above it in half light, the peak's hold as one bright
// block; segmented, in the K-system's zones (green under 0, amber 0 to +4, red above), unlit segments faintly in their own colour, as the main
// panel's big meter. Scales and zones are drawn once; only layers move, a whole segment at a time (the panel's GPU-first rule).
import AppKit

private func still(_ l: CALayer) { l.actions = ["position": NSNull(), "bounds": NSNull(), "frame": NSNull(), "hidden": NSNull(), "backgroundColor": NSNull(), "path": NSNull()] }

enum K12 {
    static let top = 12.0, bottom = -28.0, segments = 80
    static let zones: [(name: String, from: Double, to: Double, color: NSColor)] = [
        ("Normal", bottom, 0, Theme.meterLow), ("Loud", 0, 4, Theme.meterMid), ("Hot", 4, top, Theme.meterHigh)]
    static func fraction(_ v: Double) -> CGFloat { return CGFloat((min(max(v, bottom), top) - bottom) / (top - bottom)) }
    static func lit(_ v: Double) -> Int { return Int((fraction(v) * CGFloat(segments)).rounded(.up)) }
    static func color(segment i: Int) -> NSColor {
        let v = bottom + (Double(i) + 0.5) * (top - bottom) / Double(segments)
        return zones.first { v < $0.to }?.color ?? Theme.meterHigh
    }
    static func text(_ v: Float) -> String { return v <= -100 ? "-\u{221E}" : String(format: "%+.1f", v) }
}

/// One channel's bar, in either direction.
private final class K12Bar {
    let well = CALayer()
    private let colors = K12.zones.map { _ in CALayer() }, overPeak = CALayer(), overRms = CALayer(), hold = CALayer(), gaps = CAShapeLayer()
    private var size = CGSize.zero, held = K12.bottom, shown = (-1, -1, -1)
    private let horizontal: Bool

    init(horizontal: Bool) {
        self.horizontal = horizontal
        for l in [well, overPeak, overRms, hold, gaps] + colors { still(l) }
        well.backgroundColor = Theme.well.cgColor; well.cornerRadius = 3; well.masksToBounds = true
        for (l, z) in zip(colors, K12.zones) { l.backgroundColor = z.color.cgColor; well.addSublayer(l) }
        overRms.backgroundColor = Theme.well.withAlphaComponent(0.58).cgColor           // from the RMS up: half light
        overPeak.backgroundColor = Theme.well.withAlphaComponent(0.72).cgColor          // from the peak up: unlit
        gaps.fillColor = Theme.well.cgColor
        for l in [overRms, overPeak, hold, gaps] { well.addSublayer(l) }
    }
    private func span(_ a: CGFloat, _ b: CGFloat) -> CGRect {                           // fractions of the bar
        return horizontal ? CGRect(x: a * size.width, y: 0, width: (b - a) * size.width, height: size.height)
                          : CGRect(x: 0, y: (1 - b) * size.height, width: size.width, height: (b - a) * size.height)
    }
    func resize(_ r: CGRect) {
        well.frame = r; size = r.size
        for (l, z) in zip(colors, K12.zones) { l.frame = span(K12.fraction(z.from), K12.fraction(z.to)) }
        gaps.frame = well.bounds
        let p = CGMutablePath()
        for i in 1..<K12.segments {
            let c = span(CGFloat(i) / CGFloat(K12.segments), CGFloat(i) / CGFloat(K12.segments))
            p.addRect(horizontal ? CGRect(x: c.minX.rounded() - 1, y: 0, width: 2, height: size.height) : CGRect(x: 0, y: c.minY.rounded() - 1, width: size.width, height: 2))
        }
        gaps.path = p
        shown = (-1, -1, -1)
    }
    func set(rms: Double, peak: Double) {
        held = max(peak, held - 0.8)                                                    // falls 12 dB a second at 15 readings
        let n = (K12.lit(rms), max(K12.lit(rms), K12.lit(peak)), K12.lit(held))
        if n == shown { return }
        shown = n
        let s = CGFloat(K12.segments)
        overRms.frame = span(CGFloat(n.0) / s, 1); overPeak.frame = span(CGFloat(n.1) / s, 1)
        hold.isHidden = n.2 == 0
        if n.2 > 0 { hold.frame = span(CGFloat(n.2 - 1) / s, CGFloat(n.2) / s); hold.backgroundColor = K12.color(segment: n.2 - 1).cgColor }
    }
}

/// Text that redraws only itself, and only when it changes.
final class ReadingText: FlippedView {
    var text = "" { didSet { if text != oldValue { needsDisplay = true } } }
    var color = Theme.text { didSet { if color != oldValue { needsDisplay = true } } }
    private let font: NSFont, align: NSTextAlignment
    init(_ size: CGFloat, _ weight: NSFont.Weight = .medium, align: NSTextAlignment = .right) {
        font = Theme.mono(size, weight); self.align = align
        super.init(frame: .zero)
        wantsLayer = true; layerContentsRedrawPolicy = .onSetNeedsDisplay
    }
    required init?(coder: NSCoder) { fatalError("unused") }
    override func draw(_ dirtyRect: NSRect) { Theme.draw(text, in: bounds, font: font, color: color, align: align) }
}

/// The SUMMING screen's: upright, left and right side by side.
final class K12Meter: FlippedView {
    private let bars = [K12Bar(horizontal: false), K12Bar(horizontal: false)]
    private static let scaleWidth: CGFloat = 26, inset: CGFloat = 7
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true; layerContentsRedrawPolicy = .onSetNeedsDisplay
        for b in bars { layer?.addSublayer(b.well) }
    }
    required init?(coder: NSCoder) { fatalError("unused") }
    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        let w = ((s.width - K12Meter.scaleWidth - 3) / 2).rounded(.down)
        for (c, b) in bars.enumerated() { b.resize(CGRect(x: K12Meter.scaleWidth + CGFloat(c) * (w + 3), y: K12Meter.inset, width: w, height: max(1, s.height - 2 * K12Meter.inset))) }
        needsDisplay = true
    }
    override func draw(_ dirtyRect: NSRect) {
        for m in stride(from: 12, through: -28, by: -4) {
            let y = K12Meter.inset + (1 - K12.fraction(Double(m))) * (bounds.height - 2 * K12Meter.inset)
            Theme.draw(m > 0 ? "+\(m)" : "\(m)", in: NSRect(x: 0, y: y - 6, width: K12Meter.scaleWidth - 6, height: 12), font: Theme.mono(9, m == 0 ? .bold : .regular),
                       color: m == 0 ? Theme.text : Theme.text3, align: .right)
        }
    }
    /// k12: RMS on the K-12 scale; peak: dBFS.
    func set(k12: [Float], peak: [Float]) { for (c, b) in bars.enumerated() { b.set(rms: Double(k12[c]), peak: Double(peak[c]) + 12) } }
}

/// The MASTER screen's: across, with the zones as coloured regions behind and above the bars, and each side's RMS at the end.
final class MasterMeterView: FlippedView {
    static let height: CGFloat = 164
    private static let pad: CGFloat = 18, label: CGFloat = 20, read: CGFloat = 92, barTop: CGFloat = 40, barH: CGFloat = 38, scaleH: CGFloat = 24
    private let bars = [K12Bar(horizontal: true), K12Bar(horizontal: true)], values = [ReadingText(24, .semibold), ReadingText(24, .semibold)]
    private typealias M = MasterMeterView

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true; layerContentsRedrawPolicy = .onSetNeedsDisplay
        for b in bars { layer?.addSublayer(b.well) }
        values.forEach { addSubview($0) }
    }
    required init?(coder: NSCoder) { fatalError("unused") }
    private var barX: CGFloat { return M.pad + M.label }
    private var barW: CGFloat { return max(1, bounds.width - barX - M.read - M.pad) }
    private func barY(_ c: Int) -> CGFloat { return M.barTop + CGFloat(c) * (M.barH + M.scaleH) }
    private func x(_ v: Double) -> CGFloat { return barX + K12.fraction(v) * barW }

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        for c in 0..<2 {
            bars[c].resize(CGRect(x: barX, y: barY(c), width: barW, height: M.barH))
            values[c].frame = NSRect(x: bounds.width - M.pad - M.read + 8, y: barY(c) + 4, width: M.read - 8, height: 30)
        }
        needsDisplay = true
    }
    override func draw(_ dirtyRect: NSRect) {
        Theme.fill(bounds, radius: 12, Theme.surface)
        Theme.caption("K-12", in: NSRect(x: bounds.width - M.pad - M.read, y: 14, width: M.read, height: 16), align: .right)
        for z in K12.zones {
            let r = NSRect(x: x(z.from) + 1, y: 12, width: x(z.to) - x(z.from) - 2, height: barY(1) + M.barH + 6 - 12)
            Theme.fill(r, radius: 5, z.color.withAlphaComponent(0.07))
            Theme.fill(NSRect(x: r.minX, y: r.minY, width: r.width, height: 20), radius: 5, z.color.withAlphaComponent(0.16))
            Theme.caption(z.name, in: NSRect(x: r.minX, y: r.minY, width: r.width, height: 20), color: z.color)
        }
        for (c, n) in ["L", "R"].enumerated() {
            Theme.draw(n, in: NSRect(x: M.pad, y: barY(c), width: M.label, height: M.barH), font: Theme.font(13, .semibold), color: Theme.text2, align: .left)
        }
        let sy = barY(0) + M.barH
        for m in stride(from: Int(K12.bottom), through: Int(K12.top), by: 2) {
            let major = m % 4 == 0, px = x(Double(m)), c = m == 0 ? Theme.text : Theme.text3
            c.setFill()
            NSRect(x: px - 0.5, y: sy + 2, width: 1, height: major ? 5 : 3).fill(); NSRect(x: px - 0.5, y: sy + M.scaleH - (major ? 7 : 5), width: 1, height: major ? 5 : 3).fill()
            if major { Theme.draw(m > 0 ? "+\(m)" : "\(m)", in: NSRect(x: px - 16, y: sy + 6, width: 32, height: 12), font: Theme.mono(10, m == 0 ? .bold : .regular), color: c) }
        }
    }
    func set(k12: [Float], peak: [Float], text: Bool) {
        for c in 0..<2 {
            bars[c].set(rms: Double(k12[c]), peak: Double(peak[c]) + 12)
            if text { values[c].text = K12.text(k12[c]); values[c].color = k12[c] >= 4 ? Theme.meterHigh : (k12[c] >= 0 ? Theme.meterMid : Theme.text) }
        }
    }
}

/// Gain reduction, 0 at the right, growing to the left.
final class ReductionBar: FlippedView {
    var range = 12.0
    private let bar = CALayer()
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layer?.backgroundColor = Theme.track.cgColor; layer?.cornerRadius = 2
        still(bar); bar.cornerRadius = 2; bar.backgroundColor = Theme.solo.cgColor
        layer?.addSublayer(bar)
    }
    required init?(coder: NSCoder) { fatalError("unused") }
    func set(_ gr: Float) {
        let w = bounds.width * CGFloat(min(max(-Double(gr) / range, 0), 1))
        bar.frame = CGRect(x: bounds.width - w, y: 0, width: w, height: bounds.height)
    }
}

/// -1 ... 0 ... +1: a mark, red on the left half.
final class CorrelationBar: FlippedView {
    private let mark = CALayer()
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layerContentsRedrawPolicy = .onSetNeedsDisplay
        still(mark); mark.cornerRadius = 2
        layer?.addSublayer(mark)
    }
    required init?(coder: NSCoder) { fatalError("unused") }
    override func draw(_ dirtyRect: NSRect) {
        let half = bounds.width / 2
        Theme.fill(NSRect(x: 0, y: 3, width: half - 1, height: 4), radius: 2, Theme.red.withAlphaComponent(0.28))
        Theme.fill(NSRect(x: half + 1, y: 3, width: half - 1, height: 4), radius: 2, Theme.green.withAlphaComponent(0.28))
        for (t, f, a) in [("-1", CGFloat(0), NSTextAlignment.left), ("0", 0.5, .center), ("+1", 1, .right)] {
            Theme.draw(t, in: NSRect(x: f * (bounds.width - 30), y: 13, width: 30, height: 11), font: Theme.mono(9), color: Theme.text3, align: a)
        }
    }
    func set(_ c: Float) {
        mark.frame = CGRect(x: CGFloat((min(max(c, -1), 1) + 1) / 2) * (bounds.width - 5), y: 0, width: 5, height: 10)
        mark.backgroundColor = (c < 0 ? Theme.red : Theme.green).cgColor
    }
}

/// The MASTER screen's numbers, in blocks: loudness, level by side, stereo, gain reduction.
final class MasterReadings: FlippedView {
    static let minHeight: CGFloat = 480
    let restart = FlatButton("Reset")
    private let integrated = ReadingText(38, .semibold, align: .left), short = ReadingText(17), momentary = ReadingText(17)
    private let truePeak = [ReadingText(17), ReadingText(17)], rms = [ReadingText(17), ReadingText(17)], crest = ReadingText(17), correlationText = ReadingText(17)
    private let correlation = CorrelationBar(), reductions = [ReductionBar(), ReductionBar(), ReductionBar()], reductionText = [ReadingText(13), ReadingText(13), ReadingText(13)]
    private static let head: CGFloat = 38, inset: CGFloat = 12, gap: CGFloat = 8, natural: [CGFloat] = [118, 128, 78, 108]

    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true; layerContentsRedrawPolicy = .onSetNeedsDisplay
        for v in [restart, integrated, short, momentary, crest, correlationText, correlation] as [NSView] { addSubview(v) }
        for v in truePeak + rms + reductionText { addSubview(v) }
        for v in reductions { addSubview(v) }
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    /// The four blocks: their natural heights, the spare height shared.
    private var blocks: [NSRect] {
        typealias R = MasterReadings
        let n = CGFloat(R.natural.count), spare = max(0, bounds.height - R.head - R.inset - R.gap * (n - 1) - R.natural.reduce(0, +)) / n
        var y = R.head
        return R.natural.map { h in defer { y += h + spare + R.gap }; return NSRect(x: R.inset, y: y, width: bounds.width - 2 * R.inset, height: h + spare) }
    }
    /// The rows of a block under its caption, evenly spread.
    private func rows(_ b: NSRect, _ n: Int, from top: CGFloat = 28) -> [NSRect] {
        let h = (b.height - top - 8) / CGFloat(n)
        return (0..<n).map { NSRect(x: b.minX + 14, y: b.minY + top + CGFloat($0) * h, width: b.width - 28, height: h) }
    }
    private func right(_ r: NSRect, _ w: CGFloat, _ h: CGFloat, inset: CGFloat = 0) -> NSRect { return NSRect(x: r.maxX - w - inset, y: r.midY - h / 2, width: w, height: h) }
    private static let column: CGFloat = 74

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        guard s.width > 100 else { return }
        let b = blocks, col = MasterReadings.column
        restart.frame = NSRect(x: s.width - 12 - 58, y: 8, width: 58, height: 22)
        integrated.frame = NSRect(x: b[0].minX + 14, y: b[0].midY - 14, width: b[0].width / 2 - 14, height: 44)
        for (v, r) in zip([short, momentary], rows(loudnessSide(b[0]), 2, from: 24)) { v.frame = right(r, 60, 22) }
        let l = rows(b[1], 3)
        for (pair, r) in zip([truePeak, rms], l) { pair[0].frame = right(r, col, 22, inset: col); pair[1].frame = right(r, col, 22) }
        crest.frame = right(l[2], col, 22)
        correlationText.frame = NSRect(x: b[2].maxX - 14 - 70, y: b[2].minY + 6, width: 70, height: 22)
        correlation.frame = NSRect(x: b[2].minX + 14, y: b[2].midY + 2, width: b[2].width - 28, height: 26)
        for (i, r) in rows(b[3], 3).enumerated() {
            reductionText[i].frame = right(r, 60, 18)
            reductions[i].frame = NSRect(x: r.minX + 88, y: r.midY - 3, width: r.width - 88 - 66, height: 6)
        }
        needsDisplay = true
    }
    private func loudnessSide(_ b: NSRect) -> NSRect { return NSRect(x: b.midX, y: b.minY, width: b.width / 2, height: b.height) }

    override func draw(_ dirtyRect: NSRect) {
        Theme.fill(bounds, radius: 12, Theme.surface)
        Theme.caption("Meters", in: NSRect(x: 18, y: 12, width: 100, height: 16), align: .left)
        let b = blocks, col = MasterReadings.column
        for (r, t) in zip(b, ["Loudness", "Level", "Correlation", "Gain reduction"]) {
            Theme.fill(r, radius: 8, Theme.window)
            Theme.caption(t, in: NSRect(x: r.minX + 14, y: r.minY + 9, width: 140, height: 14), align: .left)
        }
        func name(_ t: String, _ r: NSRect, unit: String = "") {
            Theme.draw(t, in: NSRect(x: r.minX, y: r.midY - 8, width: 130, height: 16), font: Theme.font(12), color: Theme.text2, align: .left)
            if !unit.isEmpty { Theme.draw(unit, in: NSRect(x: r.minX + Theme.textWidth(t, font: Theme.font(12)) + 6, y: r.midY - 7, width: 50, height: 16), font: Theme.font(9), color: Theme.text3, align: .left) }
        }
        func line(above r: NSRect) { Theme.hairline.setFill(); NSRect(x: r.minX, y: r.minY.rounded(), width: r.width, height: 1).fill() }
        Theme.draw("Integrated", in: NSRect(x: b[0].minX + 14, y: b[0].midY + 30, width: 120, height: 16), font: Theme.font(12), color: Theme.text2, align: .left)
        Theme.draw("LUFS", in: NSRect(x: b[0].maxX - 14 - 60, y: b[0].minY + 9, width: 60, height: 14), font: Theme.font(9), color: Theme.text3, align: .right)
        Theme.hairline.setFill(); NSRect(x: b[0].midX, y: b[0].minY + 30, width: 1, height: b[0].height - 44).fill()
        let side = rows(loudnessSide(b[0]), 2, from: 24)
        name("Short-term", side[0]); name("Momentary", side[1]); line(above: side[1])
        for (t, k) in [("L", CGFloat(1)), ("R", 0)] {
            Theme.draw(t, in: NSRect(x: b[1].maxX - 14 - col * (k + 1), y: b[1].minY + 9, width: col, height: 14), font: Theme.font(10, .semibold), color: Theme.text3, align: .right)
        }
        let l = rows(b[1], 3)
        name("True peak", l[0], unit: "dBTP"); name("RMS", l[1], unit: "dBFS"); name("Crest", l[2], unit: "dB"); line(above: l[1]); line(above: l[2])
        for (t, r) in zip(["Compressor", "Vari-mu", "Limiter"], rows(b[3], 3)) { name(t, r) }
    }

    /// `text`: the numbers too (they are read, so they change less often than the bars).
    func set(_ m: GlueMixMeters, text: Bool) {
        correlation.set(m.correlation)
        let gr = [m.compGr, m.variMuGr, m.limiterGr]
        for (b, g) in zip(reductions, gr) { b.set(g) }
        guard text else { return }
        func t(_ v: Float) -> String { return v <= -100 ? "-\u{221E}" : String(format: "%.1f", v) }
        integrated.text = t(m.integrated); short.text = t(m.shortTerm); momentary.text = t(m.momentary)
        for c in 0..<2 { truePeak[c].text = t(m.truePeak[c]); truePeak[c].color = m.truePeak[c] > 0 ? Theme.red : Theme.text; rms[c].text = t(m.rms[c]) }
        crest.text = t(m.crest); correlationText.text = String(format: "%+.2f", m.correlation)
        for (v, g) in zip(reductionText, gr) { v.text = g < -0.05 ? t(g) : "0.0"; v.color = g < -0.05 ? Theme.solo : Theme.text3 }
    }
}
