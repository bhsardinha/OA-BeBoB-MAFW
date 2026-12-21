// OpenAudio Glue app - one FX send's knob (user, 2026-12-17: "three knobs. off as default, double click alternates from off to -12 dB"). Drag up
// or down, or scroll: -47.5 ... +6 dB in 0.5 dB steps, all the way down = off. Double-click: off, or back on at the last level (GlueSend).
import AppKit

final class SendKnob: NSView {
    var send = GlueSend() { didSet { if send != oldValue { needsDisplay = true } } }
    var isEnabled = true { didSet { if isEnabled != oldValue { needsDisplay = true } } }
    var onChange: ((GlueSend) -> Void)?
    var onRightClick: (() -> Void)?                   // the Echo's: lo-fi on or off
    private var startY: CGFloat = 0, startShown = 0.0, startLevel = 0.0
    private var lastScroll: TimeInterval = 0, scrolled = 0.0
    private static let travel: CGFloat = 150          // points of drag over the whole range, as the panel's other knobs

    override func draw(_ dirtyRect: NSRect) {
        Theme.dimmed(isEnabled ? 1 : Theme.disabledAlpha) {
            let r = GlueOptions.sendRange, t = CGFloat((send.shown - r.lowerBound) / (r.upperBound - r.lowerBound))
            let c = NSPoint(x: bounds.midX, y: bounds.midY), ring = min(bounds.width, bounds.height) / 2 - 1.5, body = ring - 3.5, a = 225 - 270 * t
            let track = NSBezierPath()
            track.appendArc(withCenter: c, radius: ring, startAngle: 225, endAngle: -45, clockwise: true)
            track.lineWidth = 2; track.lineCapStyle = .roundLineCapStyle
            Theme.track.setStroke(); track.stroke()
            if send.on {
                let arc = NSBezierPath()
                arc.appendArc(withCenter: c, radius: ring, startAngle: 225, endAngle: a, clockwise: true)
                arc.lineWidth = 2; arc.lineCapStyle = .roundLineCapStyle
                Theme.green.setStroke(); arc.stroke()
            }
            Theme.controlHi.setFill()
            NSBezierPath(ovalIn: NSRect(x: c.x - body, y: c.y - body, width: 2 * body, height: 2 * body)).fill()
            let rad = a * .pi / 180, line = NSBezierPath()
            line.move(to: NSPoint(x: c.x + cos(rad) * body * 0.25, y: c.y + sin(rad) * body * 0.25))
            line.line(to: NSPoint(x: c.x + cos(rad) * (body - 1.5), y: c.y + sin(rad) * (body - 1.5)))
            line.lineWidth = 1.6; line.lineCapStyle = .roundLineCapStyle
            (send.on ? Theme.text : Theme.text3).setStroke(); line.stroke()
        }
    }

    private func change(_ body: (inout GlueSend) -> Void) {
        var s = send
        body(&s)
        if s != send { send = s; onChange?(s) }
    }
    private func take() { startShown = send.shown; startLevel = send.level }        // the hand takes the knob

    override func rightMouseDown(with event: NSEvent) { if isEnabled { onRightClick?() } }
    override func menu(for event: NSEvent) -> NSMenu? { return onRightClick == nil ? super.menu(for: event) : nil }
    override func mouseDown(with event: NSEvent) {
        guard isEnabled else { return }
        if event.modifierFlags.contains(.control), let r = onRightClick { r(); return }      // control-click, for a one-button mouse
        if event.clickCount % 2 == 0 { change { $0.toggle() } }         // every second click, so quick double-clicks keep alternating
        startY = event.locationInWindow.y
        take()
    }
    override func mouseDragged(with event: NSEvent) {
        guard isEnabled else { return }
        let dy = event.locationInWindow.y - startY, r = GlueOptions.sendRange
        if abs(dy) < 2 && send.shown == startShown { return }
        change { $0.turn(to: startShown + Double(dy / SendKnob.travel) * (r.upperBound - r.lowerBound), from: startLevel) }
    }
    override func scrollWheel(with event: NSEvent) {
        guard isEnabled else { super.scrollWheel(with: event); return }
        if event.timestamp - lastScroll > 0.6 { take(); scrolled = 0 }              // a new turn
        lastScroll = event.timestamp
        scrolled += Double(event.scrollingDeltaY) * (event.hasPreciseScrollingDeltas ? 0.15 : 0.5)
        let r = GlueOptions.sendRange
        scrolled = min(max(scrolled, r.lowerBound - startShown), r.upperBound - startShown)      // no dead travel past an end
        change { $0.turn(to: startShown + scrolled, from: startLevel) }
    }
}
