// OpenAudio Riddle -- the info bar (user, 2026-12-14: "an info bar that shows info on the mouse-over and selection, to help"): the bottom
// strip of both layouts. It shows what is under the mouse, else the current selection: a name, what it sends / is, and a short hint.
// This bar is where help text lives; the rest of the window stays free of explanations (user rule).
import AppKit

struct InfoText {
    var title: String
    var detail: String = ""
    var hint: String = ""
    var colour: NSColor? = nil
    init(_ title: String, _ detail: String = "", hint: String = "", colour: NSColor? = nil) { self.title = title; self.detail = detail; self.hint = hint; self.colour = colour }
}

final class InfoHub {
    static let shared = InfoHub()
    var hover: InfoText? { didSet { onUpdate?() } }
    var selection: InfoText? { didSet { onUpdate?() } }
    var onUpdate: (() -> Void)?
    var shown: InfoText? { return hover ?? selection }
}

final class InfoBar: FlippedView {
    override init(frame: NSRect) {
        super.init(frame: frame)
        InfoHub.shared.onUpdate = { [weak self] in self?.needsDisplay = true }
    }
    required init?(coder: NSCoder) { fatalError("unused") }

    override func draw(_ dirtyRect: NSRect) {
        Theme.chrome.setFill(); bounds.fill()
        Theme.hairline.setFill(); NSRect(x: 0, y: 0, width: bounds.width, height: 1).fill()
        guard let t = InfoHub.shared.shown else { return }
        var x: CGFloat = Theme.pad
        if let c = t.colour { c.setFill(); NSBezierPath(ovalIn: NSRect(x: x, y: bounds.midY - 4, width: 8, height: 8)).fill(); x += 14 }
        let tf = Theme.font(12, .semibold)
        let tw = min(Theme.textWidth(t.title, font: tf) + 2, bounds.width * 0.3)
        Theme.draw(t.title, in: NSRect(x: x, y: 6, width: tw, height: 16), font: tf, color: Theme.text, align: .left)
        x += tw + 12
        let hw = t.hint.isEmpty ? 0 : min(Theme.textWidth(t.hint, font: Theme.font(11)) + 4, bounds.width * 0.35)
        Theme.draw(t.detail, in: NSRect(x: x, y: 7, width: max(0, bounds.width - x - hw - 2 * Theme.pad), height: 16), font: Theme.font(11), color: Theme.text2, align: .left)
        if hw > 0 { Theme.draw(t.hint, in: NSRect(x: bounds.width - Theme.pad - hw, y: 7, width: hw, height: 16), font: Theme.font(11), color: Theme.text3, align: .right) }
    }
}

/// A transparent layer over any view that reports the mouse to the info bar (clicks pass through)
final class HoverZone: NSView {
    let info: () -> InfoText?
    init(_ info: @escaping () -> InfoText?) { self.info = info; super.init(frame: .zero) }
    required init?(coder: NSCoder) { fatalError("unused") }
    override func hitTest(_ point: NSPoint) -> NSView? { return nil }
    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        trackingAreas.forEach { removeTrackingArea($0) }
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseEnteredAndExited, .activeInKeyWindow, .inVisibleRect], owner: self, userInfo: nil))
    }
    override func mouseEntered(with event: NSEvent) { InfoHub.shared.hover = info() }
    override func mouseExited(with event: NSEvent) { InfoHub.shared.hover = nil }
}

func addHover(_ v: NSView, _ info: @escaping () -> InfoText?) {
    let h = HoverZone(info)
    h.frame = v.bounds; h.autoresizingMask = [.width, .height]
    v.addSubview(h)
}

/// Colours of the setup's instruments (slot n)
enum SlotColours {
    static let all: [NSColor] = [Theme.accent, Theme.green, Theme.solo, Theme.hex(0xB07CFF), Theme.hex(0x3CC8C8), Theme.hex(0xFF9F43), Theme.hex(0xFF6BB5), Theme.mute]
    static func colour(_ i: Int) -> NSColor { return all[((i % all.count) + all.count) % all.count] }
}

// MARK: - drag and drop inside the app (payload kept here; the pasteboard carries the type and a key)

enum RiddleDrag {
    static let parameter = NSPasteboard.PasteboardType(rawValue: "com.openaudio.riddle.parameter")     // "uid:index"
    static let instrument = NSPasteboard.PasteboardType(rawValue: "com.openaudio.riddle.instrument")   // "uid"
    static let preset = NSPasteboard.PasteboardType(rawValue: "com.openaudio.riddle.preset")           // RiddleDrag.presetPayload
    static var presetPayload: RiddlePreset?
    static let presets = NSPasteboard.PasteboardType(rawValue: "com.openaudio.riddle.presets")         // "<bank>:<rows>" (Enigma copy.source.presets)
    static let bank = NSPasteboard.PasteboardType(rawValue: "com.openaudio.riddle.bank")               // "<bank>" (copy.source.bank)
    static let controls = NSPasteboard.PasteboardType(rawValue: "com.openaudio.riddle.controls")       // "<preset>:<rows>" (copy.source.controls)
    /// "a:1,2,3" -> (a, [1, 2, 3])
    static func rows(_ pb: NSPasteboard, _ t: NSPasteboard.PasteboardType) -> (Int, [Int])? {
        guard let s = pb.string(forType: t) else { return nil }
        let parts = s.split(separator: ":")
        guard parts.count == 2, let a = Int(parts[0]) else { return nil }
        return (a, parts[1].split(separator: ",").compactMap { Int($0) })
    }
    static func encode(_ a: Int, _ rows: [Int]) -> String { return "\(a):" + rows.map { String($0) }.joined(separator: ",") }
    /// Enigma: a plain drop swaps, Option copies (`copy.swap`, modifierFlags & 0x80000)
    static var optionHeld: Bool { return NSEvent.modifierFlags.contains(.option) }

    static func item(_ type: NSPasteboard.PasteboardType, _ s: String) -> NSPasteboardItem {
        let i = NSPasteboardItem(); i.setString(s, forType: type); return i
    }
    static func pasteboard(_ info: NSDraggingInfo) -> NSPasteboard {
        #if swift(>=4.2)
        return info.draggingPasteboard
        #else
        return info.draggingPasteboard()
        #endif
    }
    static func location(_ info: NSDraggingInfo) -> NSPoint {
        #if swift(>=4.2)
        return info.draggingLocation
        #else
        return info.draggingLocation()
        #endif
    }
    /// (uid, index) of a dragged parameter, uid of a dragged instrument
    static func parameter(_ pb: NSPasteboard) -> (Int, Int)? {
        guard let s = pb.string(forType: parameter) else { return nil }
        let v = s.split(separator: ":").compactMap { Int($0) }
        return v.count == 2 ? (v[0], v[1]) : nil
    }
    static func instrument(_ pb: NSPasteboard) -> Int? { return pb.string(forType: instrument).flatMap { Int($0) } }
}
