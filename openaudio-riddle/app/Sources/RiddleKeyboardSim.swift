// OpenAudio Riddle -- a simulated keyboard for tests and the demo (plan BUILD_OZONIC_PLAN_v3 R-3). Answers the identity request, serves its
// bank on the download request (one frame at a time, the next one after the host's ACK) and stores uploaded frames (ACK each). Built only
// from the decoded protocol (E1); it says nothing about the real keyboard's timing or the exact identity digits.
import Foundation

final class RiddleKeyboardSim: RiddleLink {
    let definition: RiddleDefinition
    var bank: [RiddlePreset]
    var identity: RiddleSysex.Identity
    weak var host: RiddleSession?
    var corruptNext = 0                     // tests: corrupt the checksum of the next n frames
    private var pending: [[UInt8]] = []
    private var sending = false
    private(set) var received: [[UInt8]] = []

    init(definition: RiddleDefinition, bank: [RiddlePreset], version: Int = 100) {
        self.definition = definition; self.bank = bank
        identity = RiddleSysex.Identity(deviceID: 0x7F, vid: definition.vid, pid: definition.pid, version: version)
    }

    /// The host sends a message to the keyboard
    func send(_ m: [UInt8]) {
        received.append(m)
        if m == RiddleSysex.identityRequest { deliver(RiddleSysex.identityReply(identity)); return }
        if let s = RiddleSysex.parseShortFrame(m) {
            if s.code == 0 && s.arg == 1 {                                       // download request: queue the whole bank
                pending = (0..<bank.count).flatMap { definition.frames(for: bank[$0], number: $0 + 1, device: identity.deviceID, asKeyboard: true) }
                sending = true; sendNextFrame()
            } else if s.code == RiddleSysex.ack, sending { sendNextFrame() }
            else if s.code == RiddleSysex.resend, sending, let last = lastSent { deliver(last) }
            else if s.code == RiddleSysex.abort { pending = []; sending = false }
            return
        }
        if let d = RiddleSysex.parseDataFrame(m), let f = definition.field(d.id) {       // upload frame
            let ok = d.checksumOK
            if ok, Int(d.preset) >= 1, Int(d.preset) <= bank.count { definition.store(d.values(nibble: f.nibble), for: f, into: &bank[Int(d.preset) - 1]) }
            deliver(RiddleSysex.shortFrame(group: definition.group, device: identity.deviceID, code: ok ? RiddleSysex.ack : RiddleSysex.resend, arg: d.preset))
        }
    }

    private var lastSent: [UInt8]?
    private func sendNextFrame() {
        guard !pending.isEmpty else { sending = false; return }
        var f = pending.removeFirst()
        lastSent = f
        if corruptNext > 0 { corruptNext -= 1; f[f.count - 2] ^= 0x01 }
        deliver(f)
    }

    private func deliver(_ m: [UInt8]) { host?.receive(m, at: 0) }
}
