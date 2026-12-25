// OpenAudio Glue app - the SUMMING screen: pan, mute, solo and fader of every track and FX return into the stereo mix, and
// the mix's level. On its own screen, away from the channel cards (user, 2026-12-22: "it will be too crowded ... a summing mode").
import AppKit

final class SummingStrip: FlippedView {
    var strip = GlueMixStrip() { didSet { if strip != oldValue { apply() } } }
    var heard = true { didSet { if heard != oldValue { fader.alphaValue = heard ? 1 : 0.45; meter.alphaValue = fader.alphaValue } } }
    var onChange: ((GlueMixStrip) -> Void)?
    private let number: String, name: String, isReturn: Bool
    private let pan = Knob(), fader = Fader(), meter = MeterBar(), mute = PillButton("M"), solo = PillButton("S")
    private let panText = makeLabel("C", size: 9, color: Theme.text3, align: .center), levelText = makeLabel("0.0", size: 10, color: Theme.text2, align: .center)

    init(number: String, name: String, isReturn: Bool) {
        self.number = number; self.name = name; self.isReturn = isReturn
        super.init(frame: .zero)
        pan.minValue = -100; pan.maxValue = 100; pan.bipolar = true
        pan.onChange = { [weak self] v in self?.edit { $0.pan = abs(v) < 3 ? 0 : v } }       // a detent in the middle
        fader.onChange = { [weak self] v in self?.edit { $0.level = v } }
        mute.solid = true; mute.onColor = Theme.mute; mute.onClick = { [weak self] b in self?.edit { $0.mute = b.isOn } }
        solo.solid = true; solo.onColor = Theme.solo; solo.onClick = { [weak self] b in self?.edit { $0.solo = b.isOn } }
        solo.isHidden = isReturn
        meter.showsClip = false
        fader.law = .mix
        for v in [pan, panText, mute, solo, fader, meter, levelText] as [NSView] { addSubview(v) }
        if isReturn { pan.accent = Theme.green }
        apply()
    }
    required init?(coder: NSCoder) { fatalError("unused") }
    private func edit(_ f: (inout GlueMixStrip) -> Void) { f(&strip); onChange?(strip) }
    private func apply() {
        pan.value = strip.pan; fader.value = strip.level; mute.isOn = strip.mute; solo.isOn = strip.solo
        panText.stringValue = strip.panText; levelText.stringValue = strip.levelText
    }
    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        let w = s.width
        pan.frame = NSRect(x: (w - 32) / 2, y: 48, width: 32, height: 32)
        panText.frame = NSRect(x: 0, y: 80, width: w, height: 13)
        let bw = ((w - 13) / 2).rounded(.down)
        mute.frame = NSRect(x: 5, y: 97, width: isReturn ? w - 10 : bw, height: 18)
        solo.frame = NSRect(x: w - 5 - bw, y: 97, width: bw, height: 18)
        let top: CGFloat = 121, h = max(40, s.height - top - 20)
        fader.frame = NSRect(x: (w - 38) / 2, y: top, width: 24, height: h)
        meter.frame = NSRect(x: (w - 38) / 2 + 30, y: top + Fader.trackPad, width: 5, height: h - 2 * Fader.trackPad)
        levelText.frame = NSRect(x: 0, y: s.height - 18, width: w, height: 14)
        needsDisplay = true
    }
    override func draw(_ dirtyRect: NSRect) {
        Theme.fill(bounds, radius: 6, Theme.surface)
        Theme.draw(number, in: NSRect(x: 0, y: 5, width: bounds.width, height: 11), font: Theme.mono(9, .medium), color: isReturn ? Theme.green : Theme.text3)
        let p = NSMutableParagraphStyle(); p.alignment = .center; p.lineBreakMode = .byWordWrapping
        let longest = name.split(separator: " ").map { Theme.textWidth(String($0), font: Theme.font(9.5, .medium)) }.max() ?? 0
        let size = min(9.5, max(7, (9.5 * (bounds.width - 4) / max(1, longest) * 4).rounded(.down) / 4))          // a word is never broken
        (name as NSString).draw(with: NSRect(x: 1, y: 18, width: bounds.width - 2, height: 27), options: [.usesLineFragmentOrigin, .truncatesLastVisibleLine],
                                attributes: [.font: Theme.font(size, .medium), .foregroundColor: Theme.text, .paragraphStyle: p], context: nil)
    }
    func setMeter(_ db: Float) { meter.db = Int(max(-64, min(0, db)).rounded()) }
}

final class SummingView: FlippedView {
    var mix = GlueMix() { didSet { if mix != oldValue { apply() } } }
    var onChange: ((GlueMix) -> Void)?
    private var tracks: [Int: SummingStrip] = [:], returns: [Int: SummingStrip] = [:]
    private let side = Card(title: "MIX"), meter = K12Meter(), peak = makeLabel("", size: 11, color: Theme.text2, align: .center), k12 = makeLabel("K-12", size: 9, weight: .medium, color: Theme.text3, align: .center)

    init() {
        super.init(frame: .zero)
        for v in [meter, k12, peak] as [NSView] { side.addSubview(v) }
        addSubview(side)
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    /// The unit's inputs, which may be fewer than 16.
    func build(names: [String]) {
        (Array(tracks.values) + Array(returns.values)).forEach { $0.removeFromSuperview() }
        tracks = [:]; returns = [:]
        for (i, n) in names.prefix(GlueMix.tracks).enumerated() {
            let s = SummingStrip(number: "\(i + 1)", name: n, isReturn: false)
            s.onChange = { [weak self] v in guard let w = self else { return }; w.mix.track[i] = v; w.onChange?(w.mix) }
            tracks[i] = s; addSubview(s)
        }
        for (i, n) in GlueFx.names.enumerated() {
            let s = SummingStrip(number: "FX", name: n, isReturn: true)
            s.onChange = { [weak self] v in guard let w = self else { return }; w.mix.fx[i] = v; w.onChange?(w.mix) }
            returns[i] = s; addSubview(s)
        }
        apply(); layoutStrips()
    }
    private func apply() {
        for (i, s) in tracks { s.strip = mix.track[i]; s.heard = mix.isHeard(track: i) }
        for (i, s) in returns { s.strip = mix.fx[i]; s.heard = !mix.fx[i].mute }
    }
    override func setFrameSize(_ s: NSSize) { super.setFrameSize(s); layoutStrips() }
    private func layoutStrips() {
        let pad = Theme.pad, sideW: CGFloat = 104, gap: CGFloat = 4, group: CGFloat = 10
        side.frame = NSRect(x: bounds.width - pad - sideW, y: pad, width: sideW, height: max(0, bounds.height - 2 * pad))
        meter.frame = NSRect(x: 12, y: 36, width: sideW - 28, height: max(0, side.frame.height - 36 - 46))
        k12.frame = NSRect(x: 0, y: side.frame.height - 42, width: sideW, height: 12)
        peak.frame = NSRect(x: 0, y: side.frame.height - 27, width: sideW, height: 16)
        let n = CGFloat(GlueMix.tracks + GlueMix.returns), room = side.frame.minX - 12 - pad - group
        let w = ((room - (n - 1) * gap) / n).rounded(.down)
        let h = max(0, (bounds.height - 2 * pad).rounded(.down))
        func place(_ v: SummingStrip, _ col: Int) {
            v.frame = NSRect(x: pad + CGFloat(col) * (w + gap) + (col >= GlueMix.tracks ? group : 0), y: pad, width: w, height: h)
        }
        for (i, s) in tracks { place(s, i) }
        for (i, s) in returns { place(s, GlueMix.tracks + i) }
    }
    func setMeters(_ m: GlueMixMeters) {
        for (i, s) in tracks { s.setMeter(m.track[i]) }
        for (i, s) in returns { s.setMeter(m.fx[i]) }
        meter.set(k12: m.k12, peak: m.peak)
        let p = max(m.truePeak[0], m.truePeak[1])
        peak.stringValue = p <= -100 ? "-\u{221E}" : String(format: "%.1f dBTP", p)
    }
}
