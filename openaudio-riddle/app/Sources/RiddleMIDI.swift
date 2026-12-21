// OpenAudio Riddle -- CoreMIDI link (plan BUILD_OZONIC_PLAN_v3 R-3). Finds the keyboard as Enigma 1.2.2 does (E1 §2): every online CoreMIDI
// device, entity 0, source 0 / destination 0, no name match; the one that answers the identity request with the definition's VID / PID is used.
// With the OpenAudio driver that is the Ozonic's "Keyboard" port (kPortNames[0], A3-M7: one entity, ports in the kext's order).
import Foundation
import CoreMIDI

final class RiddleMIDI: RiddleLink {
    struct Endpoint { let name: String; let source: MIDIEndpointRef; let destination: MIDIEndpointRef }

    var onMessage: (([UInt8]) -> Void)?             // complete SysEx messages from the used endpoint, on the main queue
    var onSetupChanged: (() -> Void)?
    private(set) var current: Endpoint?
    private var client = MIDIClientRef(), inPort = MIDIPortRef(), outPort = MIDIPortRef()
    private var connected: [MIDIEndpointRef] = []
    private var partial: [Int: [UInt8]] = [:]       // per source index: a SysEx message spread over packets
    private var probing: [Endpoint] = []
    private var probeHandler: ((Endpoint, RiddleSysex.Identity) -> Void)?

    init?() {
        let name = "OpenAudio Riddle" as CFString
        guard MIDIClientCreateWithBlock(name, &client, { [weak self] _ in DispatchQueue.main.async { self?.onSetupChanged?() } }) == noErr,
              MIDIOutputPortCreate(client, "out" as CFString, &outPort) == noErr,
              MIDIInputPortCreateWithBlock(client, "in" as CFString, &inPort, { [weak self] list, ref in self?.read(list, ref) }) == noErr
        else { return nil }
    }

    /// Online devices with entity 0 having at least one source and one destination (FUN_00009352)
    static func candidates() -> [Endpoint] {
        var out: [Endpoint] = []
        for i in 0..<MIDIGetNumberOfDevices() {
            let dev = MIDIGetDevice(i)
            var offline: Int32 = 0
            MIDIObjectGetIntegerProperty(dev, kMIDIPropertyOffline, &offline)
            guard offline == 0, MIDIDeviceGetNumberOfEntities(dev) > 0 else { continue }
            let ent = MIDIDeviceGetEntity(dev, 0)
            guard MIDIEntityGetNumberOfSources(ent) > 0, MIDIEntityGetNumberOfDestinations(ent) > 0 else { continue }
            var name: Unmanaged<CFString>?
            MIDIObjectGetStringProperty(dev, kMIDIPropertyName, &name)
            out.append(Endpoint(name: (name?.takeRetainedValue() as String?) ?? "MIDI device",
                                source: MIDIEntityGetSource(ent, 0), destination: MIDIEntityGetDestination(ent, 0)))
        }
        return out
    }

    /// Sends the identity request to every candidate; `found` gets the first that answers with the definition's VID / PID
    func probe(vid: Int, pid: Int, found: @escaping (Endpoint, RiddleSysex.Identity) -> Void) {
        disconnectAll()
        probing = RiddleMIDI.candidates()
        probeHandler = { e, id in if id.vid == vid && id.pid == pid { found(e, id) } }
        for (i, e) in probing.enumerated() {
            MIDIPortConnectSource(inPort, e.source, UnsafeMutableRawPointer(bitPattern: i + 1))
            connected.append(e.source)
            send(RiddleSysex.identityRequest, to: e.destination)
        }
    }

    /// Uses one endpoint for the session (the others are disconnected)
    func use(_ e: Endpoint) {
        disconnectAll()
        probing = []; probeHandler = nil
        current = e
        MIDIPortConnectSource(inPort, e.source, UnsafeMutableRawPointer(bitPattern: 1))
        connected = [e.source]
    }

    private func disconnectAll() {
        for s in connected { MIDIPortDisconnectSource(inPort, s) }
        connected = []; partial = [:]
    }

    func send(_ message: [UInt8]) { if let d = current?.destination { send(message, to: d) } }

    private func send(_ m: [UInt8], to dest: MIDIEndpointRef) {
        var buffer = [UInt8](repeating: 0, count: 1024)
        buffer.withUnsafeMutableBytes { raw in
            guard let base = raw.baseAddress else { return }
            let list = base.assumingMemoryBound(to: MIDIPacketList.self)
            var pkt = MIDIPacketListInit(list)
            pkt = MIDIPacketListAdd(list, 1024, pkt, 0, m.count, m)
            MIDISend(outPort, dest, list)
        }
    }

    // CoreMIDI thread: gather SysEx bytes (a message may span packets), deliver complete messages on the main queue
    private func read(_ list: UnsafePointer<MIDIPacketList>, _ ref: UnsafeMutableRawPointer?) {
        let index = Int(bitPattern: ref)
        var done: [[UInt8]] = []
        var p = list.pointee.packet
        for _ in 0..<list.pointee.numPackets {
            let bytes: [UInt8] = withUnsafeBytes(of: &p.data) { Array($0.prefix(Int(p.length))) }
            var cur = partial[index] ?? []
            for b in bytes {
                if b == 0xF0 { cur = [b]; continue }
                if b >= 0xF8 { continue }                                  // real-time bytes may interleave
                guard !cur.isEmpty else { continue }
                cur.append(b)
                if b == 0xF7 { done.append(cur); cur = [] }
            }
            partial[index] = cur
            p = MIDIPacketNext(&p).pointee
        }
        guard !done.isEmpty else { return }
        DispatchQueue.main.async { [weak self] in
            guard let me = self else { return }
            for m in done {
                if !me.probing.isEmpty, index >= 1, index <= me.probing.count, let id = RiddleSysex.parseIdentityReply(m) {
                    me.probeHandler?(me.probing[index - 1], id)
                } else {
                    me.onMessage?(m)
                }
            }
        }
    }
}

/// Riddle's own MIDI source, "OpenAudio Riddle" (plan RIDDLE_LIBRARY_PLAN_v2 §4, L4): every app sees it as a MIDI input. The learn sheet sends
/// a control's message from it, so a plug-in can MIDI-learn the control without the keyboard. Exists while Riddle runs, keyboard or not.
/// A fixed unique ID keeps DAW mappings across launches (CoreMIDI gives a virtual source a new random ID each time unless the app sets one;
/// if another endpoint already has it, the set fails and the source keeps CoreMIDI's).
final class RiddleVirtualSource {
    static let name = "OpenAudio Riddle"
    static let uniqueID: Int32 = 0x52646C31            // "Rdl1"
    private var client = MIDIClientRef(), source = MIDIEndpointRef()

    init?() {
        guard MIDIClientCreateWithBlock("OpenAudio Riddle (source)" as CFString, &client, nil) == noErr,
              MIDISourceCreate(client, RiddleVirtualSource.name as CFString, &source) == noErr else { return nil }
        MIDIObjectSetIntegerProperty(source, kMIDIPropertyUniqueID, RiddleVirtualSource.uniqueID)
        MIDIObjectSetStringProperty(source, kMIDIPropertyManufacturer, "OpenAudio" as CFString)
    }

    deinit { MIDIEndpointDispose(source); MIDIClientDispose(client) }

    /// Sends the messages in order, `spacing` seconds apart (a plug-in's MIDI Learn sees a movement, not one jump)
    func send(_ messages: [[UInt8]], spacing: TimeInterval = 0.06) {
        for (i, m) in messages.enumerated() where !m.isEmpty {
            DispatchQueue.main.asyncAfter(deadline: .now() + spacing * Double(i)) { [weak self] in self?.emit(m) }
        }
    }

    private func emit(_ m: [UInt8]) {
        var buffer = [UInt8](repeating: 0, count: 256)
        buffer.withUnsafeMutableBytes { raw in
            guard let base = raw.baseAddress else { return }
            let list = base.assumingMemoryBound(to: MIDIPacketList.self)
            var pkt = MIDIPacketListInit(list)
            pkt = MIDIPacketListAdd(list, 256, pkt, 0, m.count, m)
            MIDIReceived(source, list)
        }
    }
}
