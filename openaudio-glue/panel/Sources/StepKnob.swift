// OpenAudio Glue app - a small knob with a few fixed positions and a dot for each (the EQ's HP and LP filters). Click: the next position
// (after the last, the first); drag up or down, or scroll: one position at a time.
import AppKit

final class StepKnob: NSView {
    let positions: Int
    var value = 0 { didSet { if value != oldValue { needsDisplay = true } } }
    var isEnabled = true { didSet { if isEnabled != oldValue { needsDisplay = true } } }
    var onChange: ((Int) -> Void)?
    var onTouch: ((Int) -> Void)?                     // taken or turned: the value to show
    private var startY: CGFloat = 0, startValue = 0, dragged = false
    private var scrolled: CGFloat = 0

    init(positions: Int) {
        self.positions = positions
        super.init(frame: NSRect(x: 0, y: 0, width: 26, height: 26))
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    private func angle(_ i: Int) -> CGFloat { return (225 - 270 * CGFloat(i) / CGFloat(max(1, positions - 1))) * .pi / 180 }      // lower left to lower right

    override func draw(_ dirtyRect: NSRect) {
        Theme.dimmed(isEnabled ? 1 : Theme.disabledAlpha) {
            let c = NSPoint(x: bounds.midX, y: bounds.midY), ring = min(bounds.width, bounds.height) / 2 - 1.5, body = ring - 4
            for i in 0..<positions {
                let p = NSPoint(x: c.x + cos(angle(i)) * ring, y: c.y + sin(angle(i)) * ring), r: CGFloat = i == value ? 1.5 : 1
                (i == value && value > 0 ? Theme.accent : Theme.text3).setFill()
                NSBezierPath(ovalIn: NSRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r)).fill()
            }
            Theme.controlHi.setFill()
            NSBezierPath(ovalIn: NSRect(x: c.x - body, y: c.y - body, width: 2 * body, height: 2 * body)).fill()
            let a = angle(value), line = NSBezierPath()
            line.move(to: NSPoint(x: c.x + cos(a) * body * 0.2, y: c.y + sin(a) * body * 0.2))
            line.line(to: NSPoint(x: c.x + cos(a) * (body - 1.5), y: c.y + sin(a) * (body - 1.5)))
            line.lineWidth = 1.6; line.lineCapStyle = .roundLineCapStyle
            (value > 0 ? Theme.accent : Theme.text2).setStroke(); line.stroke()
        }
    }

    private func set(_ v: Int) {
        let n = min(max(v, 0), positions - 1)
        if n != value { value = n; onChange?(n) }
        onTouch?(n)
    }
    override func mouseDown(with event: NSEvent) { startY = event.locationInWindow.y; startValue = value; dragged = false; if isEnabled { onTouch?(value) } }
    override func mouseDragged(with event: NSEvent) {
        guard isEnabled else { return }
        let dy = event.locationInWindow.y - startY
        if abs(dy) > 4 { dragged = true }
        if dragged { set(startValue + Int((dy / 16).rounded())) }
    }
    override func mouseUp(with event: NSEvent) {
        guard isEnabled, !dragged else { return }
        set(value == positions - 1 ? 0 : value + 1)
    }
    override func scrollWheel(with event: NSEvent) {
        guard isEnabled else { super.scrollWheel(with: event); return }
        if event.phase == .began { scrolled = 0 }
        scrolled += event.hasPreciseScrollingDeltas ? event.scrollingDeltaY / 16 : event.scrollingDeltaY
        let steps = Int(scrolled)
        if steps != 0 { scrolled -= CGFloat(steps); set(value + steps) }
    }
}
