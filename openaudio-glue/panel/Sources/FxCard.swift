// OpenAudio Glue app - one FX bus (Plate, Echo or Room): its name, the device channels its return comes back on, a level bar, and its
// four knobs (GlueFx.params). Double-click a knob for its default. The bar moves as a layer (GPU-first, the main panel's rule).
import AppKit

final class FxCard: FlippedView {
    static let height: CGFloat = 112
    let bus: Int
    var routing = "" { didSet { if routing != oldValue { needsDisplay = true } } }
    var values: [Double] { didSet { if values != oldValue { apply() } } }
    var onChange: (([Double]) -> Void)?
    private var knobs: [Knob] = []
    private var readouts: [NSTextField] = []
    private let well = CALayer(), bar = CALayer()
    private static let steps = 400                    // knob positions over a parameter's range

    init(bus: Int) {
        self.bus = bus
        values = GlueFx.defaults[bus]
        super.init(frame: .zero)
        wantsLayer = true
        for (i, p) in GlueFx.params[bus].enumerated() {
            let k = Knob(frame: NSRect(x: 0, y: 0, width: 38, height: 38))
            k.minValue = 0; k.maxValue = FxCard.steps
            k.defaultValue = Int((p.position(p.def) * Double(FxCard.steps)).rounded())
            k.onChange = { [weak self] pos in
                guard let s = self else { return }
                s.values[i] = pos == k.defaultValue ? p.def : p.value(Double(pos) / Double(FxCard.steps))
                s.onChange?(s.values)
            }
            knobs.append(k); addSubview(k)
            let r = makeLabel("", size: 10, color: Theme.text2, align: .center)
            readouts.append(r); addSubview(r)
        }
        for l in [well, bar] { l.actions = ["bounds": NSNull(), "position": NSNull(), "frame": NSNull()]; l.cornerRadius = 2; layer?.addSublayer(l) }
        well.backgroundColor = Theme.well.cgColor
        bar.backgroundColor = Theme.green.cgColor
        apply()
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    private func columnX(_ i: Int) -> CGFloat { return 8 + (bounds.width - 16) * CGFloat(i) / CGFloat(knobs.count) }
    private var columnWidth: CGFloat { return (bounds.width - 16) / CGFloat(max(1, knobs.count)) }

    override func setFrameSize(_ newSize: NSSize) {
        super.setFrameSize(newSize)
        for (i, k) in knobs.enumerated() {
            k.frame.origin = NSPoint(x: columnX(i) + (columnWidth - k.frame.width) / 2, y: 33)
            readouts[i].frame = NSRect(x: columnX(i), y: 88, width: columnWidth, height: 14)
        }
        well.frame = CGRect(x: bounds.width - 16 - 90, y: 18, width: 90, height: 4)
        needsDisplay = true
    }

    override func draw(_ dirtyRect: NSRect) {
        Theme.fill(bounds, radius: 12, Theme.surface)
        Theme.caption(GlueFx.names[bus].uppercased(), in: NSRect(x: 16, y: 12, width: 60, height: 16), align: .left)
        Theme.caption(routing, in: NSRect(x: 72, y: 13, width: bounds.width - 72 - 116, height: 14), color: Theme.text3, align: .left, size: 9)
        for (i, p) in GlueFx.params[bus].enumerated() {
            Theme.caption(p.name.uppercased(), in: NSRect(x: columnX(i), y: 74, width: columnWidth, height: 12), color: Theme.text3, align: .center, size: 9)
        }
    }

    private func apply() {
        for (i, p) in GlueFx.params[bus].enumerated() {
            knobs[i].value = Int((p.position(values[i]) * Double(FxCard.steps)).rounded())
            readouts[i].stringValue = p.text(values[i])
        }
    }

    /// The return's peak (linear): -60...0 dBFS across the bar.
    func setMeter(_ peak: Float) {
        let db = peak > 0 ? 20 * log10(Double(peak)) : -100
        let f = CGFloat(min(max((db + 60) / 60, 0), 1))
        bar.frame = CGRect(x: well.frame.minX, y: well.frame.minY, width: well.frame.width * f, height: well.frame.height)
    }
}
