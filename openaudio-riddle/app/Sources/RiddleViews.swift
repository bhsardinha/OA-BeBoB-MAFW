// OpenAudio Riddle -- views in the OA MAFW panel style (Theme / Widgets from openaudio-mafw-bebob/control-panel, compiled unmodified).
// No explanatory text on screen (user rule 2026-12-14): labels are names and values only.
import AppKit

/// Name, number and a stepper; edits in [min, max]; `display` may show a name instead of the number (e.g. CC 255 = "Off").
final class ValueField: FlippedView {
    let title: String
    var min: Int, max: Int
    var onChange: ((Int) -> Void)?
    var display: ((Int) -> String?)?
    var isEnabled = true { didSet { field.isEnabled = isEnabled; stepper.isEnabled = isEnabled; caption.textColor = isEnabled ? Theme.text3 : Theme.text4 } }
    private(set) var value = 0
    private let caption: NSTextField
    private let field = NSTextField()
    private let note = makeLabel("", size: 11, color: Theme.text3)
    private let stepper = StepperControl()

    /// Compact (list cells): no caption, no note; the value box and the stepper only
    var compact = false { didSet { caption.isHidden = compact; note.isHidden = compact; needsLayout = true; setFrameSize(frame.size) } }

    init(_ title: String, min: Int, max: Int) {
        self.title = title; self.min = min; self.max = max
        caption = makeLabel(title, size: 11, weight: .medium, color: Theme.text3)
        super.init(frame: NSRect(x: 0, y: 0, width: 200, height: 26))
        field.font = Theme.mono(12); field.textColor = Theme.text; field.backgroundColor = Theme.raised; field.isBordered = false
        field.drawsBackground = true; field.alignment = .right; field.focusRingType = .none; field.target = self; field.action = #selector(edited)   // target/action: same on the 10.13 and 15 SDKs
        stepper.onStep = { [weak self] d in guard let me = self else { return }; me.commit(me.value + d) }
        [caption, field, stepper, note].forEach { addSubview($0) }
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    override func setFrameSize(_ s: NSSize) {
        super.setFrameSize(s)
        if compact {
            field.frame = NSRect(x: 0, y: 3, width: Swift.max(30, s.width - 20), height: 20)
            stepper.frame = NSRect(x: s.width - 18, y: 0, width: 18, height: 26)
            return
        }
        caption.frame = NSRect(x: 0, y: 5, width: 92, height: 16)
        field.frame = NSRect(x: 94, y: 3, width: 46, height: 20)
        stepper.frame = NSRect(x: 144, y: 0, width: 18, height: 26)
        note.frame = NSRect(x: 168, y: 5, width: Swift.max(0, s.width - 168), height: 16)
    }

    func showValue(_ v: Int) {
        value = v
        field.stringValue = "\(v)"
        note.stringValue = display?(v) ?? ""
        stepper.canUp = v < max; stepper.canDown = v > min
    }

    private func commit(_ v: Int) {
        let c = Swift.min(max, Swift.max(min, v))
        showValue(c); onChange?(c)
    }

    @objc private func edited() { commit(Int(field.stringValue.trimmingCharacters(in: .whitespaces)) ?? value) }
}

/// The keyboard picture from the definition (graphics/background.png) with every control's sprite at its position (centre) and the selected
/// one in its "selected" sprite, as Enigma draws it. Controls that share a position (the per-zone group A) are drawn once.
/// Also: hover (info bar), CC badges (Enigma's "Show CC/Channel on Graphic"), the selected instrument's controls ringed, and drag and drop:
/// a library parameter / instrument or controls dropped on a control, a control dragged off to another one (plain = swap, Option = copy).
final class DevicePictureView: FlippedView, NSDraggingSource {
    let definition: RiddleDefinition
    var selected = 0 { didSet { needsDisplay = true } }
    var onSelect: ((Int) -> Void)?
    var onHover: ((Int?) -> Void)?
    /// Badge per control: text and colour (nil = none); `showBadges` turns them on
    var badge: ((Int) -> (String, NSColor)?)?
    var showBadges = false { didSet { needsDisplay = true } }
    /// Badges of neighbouring controls staggered (names are wider than CC numbers): faders, knobs and buttons alternate up / down along their
    /// row, the four joystick directions stack
    var staggerBadges = false { didSet { needsDisplay = true } }
    var badgeFont = Theme.mono(9, .semibold)
    private lazy var badgeShift: [Int: CGFloat] = {
        var out: [Int: CGFloat] = [:]
        for row in ["faders", "knobs", "buttons", "transport"] { for (k, c) in definition.row(row).enumerated() { out[c] = k % 2 == 0 ? -8 : 8 } }
        for (k, c) in definition.row("joystick").enumerated() { out[c] = CGFloat(k) * 15 - 22 }
        return out
    }()
    /// Controls to ring in a colour (the selected instrument of the setup)
    var ringed: [Int: NSColor] = [:] { didSet { needsDisplay = true } }
    var conflicts: Set<Int> = [] { didSet { needsDisplay = true } }
    var backgroundColour = Theme.surface { didSet { needsDisplay = true } }
    /// Drag and drop: what the window does with a drop on control `c` (validate, then perform); the drag payload for a control
    var canDrop: ((NSPasteboard, Int) -> Bool)?
    var drop: ((NSPasteboard, Int) -> Bool)?
    var dragPayload: ((Int) -> NSPasteboardItem?)?
    private var dropTarget: Int? { didSet { if dropTarget != oldValue { needsDisplay = true } } }
    private var downAt: NSPoint?, downControl: Int?

    private var images: [String: NSImage] = [:]
    private let background: NSImage?
    private let size: NSSize
    private var sprites: [String: (normal: String, selected: String, track: String?, trackSelected: String?)] = [:]
    /// Per control: the offset (px) that lines its sprite up with the background. The definition's centres can be a pixel off (the
    /// aftertouch strip, a slice of the keys: (393, 291) vs the match at (392, 292)); scaled, that pixel shows as a seam on the keys.
    private var nudge: [Int: NSPoint] = [:]

    init(definition: RiddleDefinition) {
        self.definition = definition
        let g = definition.folder.appendingPathComponent("graphics")
        background = NSImage(contentsOf: g.appendingPathComponent("background.png"))
        size = background?.size ?? NSSize(width: 712, height: 340)
        super.init(frame: .zero)
        for t in definition.raw["controller types"] as? [[String: Any]] ?? [] {
            guard let n = t["name"] as? String, let gr = t["graphic"] as? [String: String], let a = gr["normal"], let b = gr["selected"] else { continue }
            sprites[n] = (a, b, gr["background"], gr["background selected"])
            for f in [a, b, gr["background"], gr["background selected"]].compactMap({ $0 }) { images[f] = NSImage(contentsOf: g.appendingPathComponent(f)) }
        }
        alignSprites(g)
        registerForDraggedTypes([RiddleDrag.parameter, RiddleDrag.instrument, RiddleDrag.controls])
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    private static func rgba(_ url: URL) -> (w: Int, h: Int, px: [UInt8])? {
        guard let img = NSImage(contentsOf: url), let cg = img.cgImage(forProposedRect: nil, context: nil, hints: nil) else { return nil }
        let w = cg.width, h = cg.height
        var px = [UInt8](repeating: 0, count: w * h * 4)
        guard let ctx = CGContext(data: &px, width: w, height: h, bitsPerComponent: 8, bytesPerRow: w * 4, space: CGColorSpaceCreateDeviceRGB(),
                                  bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { return nil }
        ctx.draw(cg, in: CGRect(x: 0, y: 0, width: w, height: h))
        return (w, h, px)                                  // rows top-down (CGContext memory order)
    }

    private func alignSprites(_ g: URL) {
        guard let bg = DevicePictureView.rgba(g.appendingPathComponent("background.png")) else { return }
        var cache: [String: (w: Int, h: Int, px: [UInt8])] = [:]
        for (i, c) in definition.controls.enumerated() where c.position.count >= 2 {
            guard let sp = sprites[c.type] else { continue }
            if cache[sp.normal] == nil { cache[sp.normal] = DevicePictureView.rgba(g.appendingPathComponent(sp.normal)) }
            guard let s = cache[sp.normal] else { continue }
            let x0 = Int((c.position[0] - Double(s.w) / 2).rounded()), y0 = Int((c.position[1] - Double(s.h) / 2).rounded())
            func cost(_ dx: Int, _ dy: Int) -> Double {
                var sum = 0.0, n = 0
                for y in 0..<s.h {
                    for x in 0..<s.w {
                        let si = (y * s.w + x) * 4
                        let r = Int(s.px[si]), gg = Int(s.px[si + 1]), b = Int(s.px[si + 2]), a = Int(s.px[si + 3])
                        if a < 200 || (b > 150 && r < 100 && gg < 100) { continue }        // transparent, or the blue label
                        let bx = x0 + dx + x, by = y0 + dy + y
                        guard bx >= 0, by >= 0, bx < bg.w, by < bg.h else { return .infinity }
                        let bi = (by * bg.w + bx) * 4
                        sum += Double(abs(r - Int(bg.px[bi])) + abs(gg - Int(bg.px[bi + 1])) + abs(b - Int(bg.px[bi + 2]))); n += 1
                    }
                }
                return n > 0 ? sum / Double(n) : .infinity
            }
            let base = cost(0, 0)
            var best = (base, 0, 0)
            for dy in -3...3 { for dx in -3...3 where dx != 0 || dy != 0 { let v = cost(dx, dy); if v < best.0 { best = (v, dx, dy) } } }
            if best.0 < base * 0.8 { nudge[i] = NSPoint(x: best.1, y: best.2) }   // only a clear improvement (sprites drawn over blank areas keep 0)
        }
    }

    var scale: CGFloat { return Swift.min(bounds.width / size.width, bounds.height / size.height) }
    private var origin: NSPoint { return NSPoint(x: (bounds.width - size.width * scale) / 2, y: (bounds.height - size.height * scale) / 2) }

    private func rect(_ img: NSImage, centre c: NSPoint) -> NSRect {
        let s = scale, o = origin
        return NSRect(x: o.x + (c.x - img.size.width / 2) * s, y: o.y + (c.y - img.size.height / 2) * s, width: img.size.width * s, height: img.size.height * s)
    }

    private func centre(_ i: Int) -> NSPoint {
        let c = definition.controls[i], n = nudge[i] ?? .zero
        return NSPoint(x: c.position[0] + Double(n.x), y: c.position[1] + Double(n.y))
    }

    /// The control's rectangle on screen (its sprite, plus the slider track)
    func frameOf(_ i: Int) -> NSRect? {
        let c = definition.controls[i]
        guard c.position.count >= 2, let sp = sprites[c.type], let img = images[sp.normal] ?? images[sp.selected] else { return nil }
        let ce = centre(i)
        let cap = c.position.count >= 4 ? NSPoint(x: ce.x + CGFloat(c.position[2]), y: ce.y + CGFloat(c.position[3])) : ce
        var r = rect(img, centre: cap)
        if let t = sp.track, let ti = images[t] { r = r.union(rect(ti, centre: ce)) }
        return r
    }

    override func draw(_ dirtyRect: NSRect) {
        backgroundColour.setFill(); bounds.fill()
        background?.draw(in: NSRect(origin: origin, size: NSSize(width: size.width * scale, height: size.height * scale)), from: .zero, operation: .sourceOver,
                         fraction: 1, respectFlipped: true, hints: nil)
        var drawn = Set<String>(), firstAt: [String: Int] = [:]
        let sel = selected < definition.controls.count ? definition.controls[selected] : nil
        for (i, c) in definition.controls.enumerated() where c.position.count >= 2 {
            let key = "\(c.position[0]),\(c.position[1])"
            let isSel = sel.map { $0.position.count >= 2 && "\($0.position[0]),\($0.position[1])" == key } ?? false
            guard !drawn.contains(key) || (isSel && i == selected) else { continue }
            drawn.insert(key); if firstAt[key] == nil || i == selected { firstAt[key] = i }
            guard let sp = sprites[c.type] else { continue }
            let ce = centre(i)
            if let t = isSel ? sp.trackSelected : sp.track, let ti = images[t] { ti.draw(in: rect(ti, centre: ce), from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil) }
            let cap = c.position.count >= 4 ? NSPoint(x: ce.x + CGFloat(c.position[2]), y: ce.y + CGFloat(c.position[3])) : ce
            if let img = images[isSel ? sp.selected : sp.normal] {
                img.draw(in: rect(img, centre: cap), from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
            }
        }
        // rings (selected instrument, conflicts, drop target) and badges, once per position
        for (_, i) in firstAt {
            guard let r = frameOf(i) else { continue }
            if let col = ringed[i] { let p = NSBezierPath(roundedRect: r.insetBy(dx: -2, dy: -2), xRadius: 4, yRadius: 4); p.lineWidth = 2; col.setStroke(); p.stroke() }
            if conflicts.contains(i) { let p = NSBezierPath(roundedRect: r.insetBy(dx: -3, dy: -3), xRadius: 4, yRadius: 4); p.lineWidth = 1.5; Theme.red.setStroke(); p.stroke() }
            if showBadges, let (t, col) = badge?(i) {
                let f = badgeFont, w = Theme.textWidth(t, font: f) + 6
                let dy = staggerBadges ? (badgeShift[i] ?? 0) : 0
                let bh = (f.pointSize + 5).rounded()
                let b = NSRect(x: (r.midX - w / 2).rounded(), y: (r.midY - bh / 2 + dy).rounded(), width: w, height: bh)
                Theme.fill(b, radius: 3, NSColor(white: 0.08, alpha: 0.82))
                let ring = NSBezierPath(roundedRect: b.insetBy(dx: 0.5, dy: 0.5), xRadius: 3, yRadius: 3); ring.lineWidth = 1; col.setStroke(); ring.stroke()
                Theme.draw(t, in: b.offsetBy(dx: 0, dy: 1), font: f, color: Theme.text)
            }
        }
        if let d = dropTarget, let r = frameOf(d) {
            let p = NSBezierPath(roundedRect: r.insetBy(dx: -4, dy: -4), xRadius: 5, yRadius: 5); p.lineWidth = 3
            Theme.accent.setStroke(); p.stroke()
        }
    }

    /// The control under the point; among controls sharing a position, `preferred(index)` chooses (the zone being edited)
    var preferred: ((Int) -> Bool)?
    func hit(_ p: NSPoint) -> Int? {
        var hits: [Int] = []
        for i in definition.controls.indices { if let r = frameOf(i), r.insetBy(dx: -3, dy: -3).contains(p) { hits.append(i) } }
        guard let first = hits.first else { return nil }
        return hits.first { preferred?($0) ?? false } ?? first
    }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        trackingAreas.forEach { removeTrackingArea($0) }
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect], owner: self, userInfo: nil))
    }
    override func mouseMoved(with e: NSEvent) { onHover?(hit(convert(e.locationInWindow, from: nil))) }
    override func mouseExited(with e: NSEvent) { onHover?(nil) }

    override func mouseDown(with e: NSEvent) {
        let p = convert(e.locationInWindow, from: nil)
        downAt = p; downControl = hit(p)
        guard let pick = downControl else { return }
        selected = pick; onSelect?(pick)
    }

    override func mouseDragged(with e: NSEvent) {
        let p = convert(e.locationInWindow, from: nil)
        guard let a = downAt, let c = downControl, hypot(p.x - a.x, p.y - a.y) > 5, let item = dragPayload?(c), let r = frameOf(c) else { return }
        downAt = nil
        let di = NSDraggingItem(pasteboardWriter: item)
        let img = NSImage(size: r.size)
        img.lockFocus(); Theme.accent.withAlphaComponent(0.35).setFill(); NSBezierPath(roundedRect: NSRect(origin: .zero, size: r.size), xRadius: 4, yRadius: 4).fill(); img.unlockFocus()
        di.setDraggingFrame(r, contents: img)
        beginDraggingSession(with: [di], event: e, source: self)
    }

    func draggingSession(_ session: NSDraggingSession, sourceOperationMaskFor context: NSDraggingContext) -> NSDragOperation { return [.copy, .move, .generic] }

    // drop
    private func target(_ info: NSDraggingInfo) -> Int? {
        let p = convert(RiddleDrag.location(info), from: nil)
        guard let c = hit(p), let ok = canDrop, ok(RiddleDrag.pasteboard(info), c) else { return nil }
        return c
    }
    override func draggingEntered(_ info: NSDraggingInfo) -> NSDragOperation { dropTarget = target(info); return dropTarget == nil ? [] : .copy }
    override func draggingUpdated(_ info: NSDraggingInfo) -> NSDragOperation {
        dropTarget = target(info)
        if let d = dropTarget { onHover?(d) }
        return dropTarget == nil ? [] : .copy
    }
    override func draggingExited(_ info: NSDraggingInfo?) { dropTarget = nil }
    override func performDragOperation(_ info: NSDraggingInfo) -> Bool {
        defer { dropTarget = nil }
        guard let c = target(info) else { return false }
        return drop?(RiddleDrag.pasteboard(info), c) ?? false
    }
}

/// The zone keyboard (Enigma's KeyboardZonesView): the definition's `zone keyboard` graphic (keyboard.png) with each zone's key range shaded in its
/// colour and a bar per zone under the keys; inactive zones (Global > Active Zones) are dimmed. Key rectangles from the definition's
/// `keyboard.octave` (base note, whites / blacks of one octave, in the graphic's coordinates; R152 notes).
final class KeyboardZonesView: FlippedView {
    struct Zone { var low: Int, high: Int, active: Bool }
    var zones: [Zone] = [] { didSet { needsDisplay = true } }
    static let colours: [NSColor] = [Theme.accent, Theme.green, NSColor(calibratedRed: 0.95, green: 0.72, blue: 0.25, alpha: 1)]
    private let image: NSImage?
    private let baseNote: Int, octaveX: CGFloat, octaveW: CGFloat, firstNote: Int, lastNote: Int
    private var whites: [NSRect] = [], blacks: [NSRect] = []
    static let barH: CGFloat = 6, barGap: CGFloat = 3

    init(definition d: RiddleDefinition) {
        let kb = d.raw["keyboard"] as? [String: Any] ?? [:]
        let oct = kb["octave"] as? [String: Any] ?? [:]
        func rects(_ k: String) -> [NSRect] {
            return (oct[k] as? [String] ?? []).map { s -> NSRect in
                let v = s.split(separator: ",").compactMap { Double($0.trimmingCharacters(in: .whitespaces)) }
                return v.count == 4 ? NSRect(x: v[0], y: v[1], width: v[2], height: v[3]) : .zero
            }
        }
        whites = rects("whites"); blacks = rects("blacks")
        baseNote = oct["base note"] as? Int ?? 60
        octaveX = whites.first?.minX ?? 0
        octaveW = whites.count == 7 ? whites[6].maxX - whites[0].minX + 1 : 253
        let size = kb["size"] as? Int ?? 37, baseIndex = oct["base index"] as? Int ?? 12
        firstNote = baseNote - baseIndex; lastNote = firstNote + size - 1
        let g = (d.raw["graphic"] as? [String: Any])?["zone keyboard"] as? [String: Any]
        image = NSImage(contentsOf: d.folder.appendingPathComponent("graphics").appendingPathComponent(g?["background"] as? String ?? "keyboard.png"))
        super.init(frame: .zero)
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    /// Height for a width: the graphic scaled to the width plus the zone bars
    func height(for w: CGFloat) -> CGFloat {
        let s = image.map { w / $0.size.width } ?? 1
        return (image?.size.height ?? 105) * s + 3 * (KeyboardZonesView.barH + KeyboardZonesView.barGap) + 4
    }

    /// The key's rectangle in the graphic, or nil for a note outside the keyboard
    private func keyRect(_ note: Int) -> (NSRect, Bool)? {
        guard note >= firstNote, note <= lastNote else { return nil }
        let rel = note - baseNote
        let oct = Int(floor(Double(rel) / 12)), semi = ((rel % 12) + 12) % 12
        let dx = CGFloat(oct) * octaveW
        if let w = [0: 0, 2: 1, 4: 2, 5: 3, 7: 4, 9: 5, 11: 6][semi], w < whites.count { return (whites[w].offsetBy(dx: dx, dy: 0), false) }
        if let b = [1: 0, 3: 1, 6: 2, 8: 3, 10: 4][semi], b < blacks.count { return (blacks[b].offsetBy(dx: dx, dy: 0), true) }
        return nil
    }

    /// Enigma's look (Classic): one keyboard row per zone, the zone's range tinted, "Zone n" in the middle (A7 E3 e01)
    var rows = false { didSet { needsDisplay = true } }

    private func drawRows(_ img: NSImage) {
        let n = max(1, zones.count), rh = bounds.height / CGFloat(n), s = bounds.width / img.size.width
        let colours = [NSColor(calibratedRed: 0.93, green: 0.35, blue: 0.33, alpha: 1), Theme.accent, Theme.green]
        for (z, zone) in zones.enumerated() {
            let row = NSRect(x: 0, y: CGFloat(z) * rh, width: bounds.width, height: rh - 1)
            img.draw(in: row, from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
            let lo = min(zone.low, zone.high), hi = max(zone.low, zone.high)
            if let a = keyRect(lo), let b = keyRect(hi) {
                let x0 = a.0.minX * s, x1 = b.0.maxX * s
                colours[z % colours.count].withAlphaComponent(zone.active ? 0.55 : 0.18).setFill()
                NSRect(x: x0, y: row.minY, width: x1 - x0, height: row.height).fill(using: .sourceOver)
            }
            let label = "Zone \(z + 1)", lf = Theme.font(11, .semibold), lw = Theme.textWidth(label, font: lf) + 16
            Theme.fill(NSRect(x: (row.midX - lw / 2).rounded(), y: (row.midY - 9).rounded(), width: lw, height: 18), radius: 9, NSColor(white: 1, alpha: zone.active ? 0.85 : 0.55))
            Theme.draw(label, in: row, font: lf, color: NSColor(white: 0.12, alpha: zone.active ? 0.9 : 0.45))
        }
    }

    override func draw(_ dirtyRect: NSRect) {
        guard let img = image else { return }
        if rows { drawRows(img); return }
        let s = bounds.width / img.size.width, kh = img.size.height * s
        img.draw(in: NSRect(x: 0, y: 0, width: bounds.width, height: kh), from: .zero, operation: .sourceOver, fraction: 1, respectFlipped: true, hints: nil)
        func scaled(_ r: NSRect) -> NSRect { return NSRect(x: r.minX * s, y: r.minY * s, width: r.width * s, height: r.height * s) }
        for (z, zone) in zones.enumerated() where z < KeyboardZonesView.colours.count {
            let c = KeyboardZonesView.colours[z].withAlphaComponent(zone.active ? 1 : 0.3)
            let lo = min(zone.low, zone.high), hi = max(zone.low, zone.high)
            if zone.active {
                for black in [false, true] {               // whites first, blacks over them
                    for n in lo...hi { if let (r, isBlack) = keyRect(n), isBlack == black { c.withAlphaComponent(black ? 0.55 : 0.22).setFill(); scaled(r).fill(using: .sourceOver) } }
                }
            }
            guard let a = keyRect(lo), let b = keyRect(hi) else { continue }
            let y = kh + 4 + CGFloat(z) * (KeyboardZonesView.barH + KeyboardZonesView.barGap)
            Theme.fill(NSRect(x: scaled(a.0).minX, y: y, width: scaled(b.0).maxX - scaled(a.0).minX, height: KeyboardZonesView.barH), radius: 3, c)
        }
    }
}
