// OpenAudio Riddle -- identify / download / upload state machine (Enigma 1.2.2 reloadMIDI + read proc; E1 §3-§5b, R147, R149, R152).
// No CoreMIDI here: the link sends byte messages, the owner feeds received messages and a clock (seconds).
import Foundation

protocol RiddleLink: AnyObject {
    func send(_ message: [UInt8])
}

final class RiddleSession {
    enum State: Equatable { case idle, identifying, ready, downloading, uploading, failed(String) }
    enum Event { case identified(RiddleSysex.Identity), notRecognised, progress(done: Int, total: Int), downloadDone, uploadDone, aborted(String) }

    private(set) var state: State = .idle
    private(set) var identity: RiddleSysex.Identity?
    var bank: [RiddlePreset]
    var onEvent: ((Event) -> Void)?
    let definition: RiddleDefinition
    private weak var link: RiddleLink?

    // timing in seconds (Enigma: Microseconds()/100 units; identity re-sent after 1 s, given up after 5 s, ACK timeout 5 s -- E1 §5b)
    static let identityRetry = 1.0, identityGiveUp = 5.0, ackTimeout = 5.0, maxResends = 4
    private var since = 0.0, now = 0.0, resent = false
    private var queue: [[UInt8]] = []            // upload frames still to send
    private var inFlight: [UInt8]?
    private var resends = 0
    private var expected = Set<String>()         // download: "preset/id" still missing
    private var total = 0

    init(definition: RiddleDefinition, link: RiddleLink, bank: [RiddlePreset]) {
        self.definition = definition; self.link = link; self.bank = bank
        while self.bank.count < definition.presetCount { self.bank.append(definition.emptyPreset("Preset \(self.bank.count + 1)")) }
    }

    private var device: UInt8 { return identity?.deviceID ?? 0x7F }

    func identify(at t: Double) {
        now = t; since = t; resent = false
        state = .identifying
        link?.send(RiddleSysex.identityRequest)
    }

    /// Download all presets (request id 0 arg 1, E1 §4); the keyboard then sends every preset x data ID, each ACKed
    func download(at t: Double) {
        guard state == .ready else { return }
        now = t; since = t
        expected = Set((1...definition.presetCount).flatMap { p in definition.dataIDs.map { "\(p)/\($0)" } })
        total = expected.count
        state = .downloading
        link?.send(RiddleSysex.shortFrame(group: definition.group, device: device, code: 0, arg: 1))
    }

    /// Upload the given presets (1-based), preset-major, ID-minor, one frame per ACK
    func upload(_ presets: [Int], at t: Double) {
        guard state == .ready else { return }
        queue = presets.sorted().flatMap { p in definition.frames(for: bank[p - 1], number: p, device: device) }
        total = queue.count
        state = .uploading
        now = t
        sendNext()
    }

    private func sendNext() {
        guard !queue.isEmpty else { inFlight = nil; state = .ready; onEvent?(.uploadDone); return }
        let f = queue.removeFirst()
        inFlight = f; resends = 0; since = now
        link?.send(f)
        onEvent?(.progress(done: total - queue.count - 1, total: total))
    }

    func tick(_ t: Double) {
        now = t
        switch state {
        case .identifying:
            if !resent && t - since > RiddleSession.identityRetry { resent = true; link?.send(RiddleSysex.identityRequest) }
            if t - since > RiddleSession.identityGiveUp { state = .idle; onEvent?(.notRecognised) }
        case .uploading:
            if t - since > RiddleSession.ackTimeout { fail("No answer from the keyboard") }
        case .downloading:
            if t - since > RiddleSession.ackTimeout { fail("No answer from the keyboard") }
        default: break
        }
    }

    private func fail(_ why: String) {
        link?.send(RiddleSysex.shortFrame(group: definition.group, device: device, code: RiddleSysex.abort, arg: 1))
        queue = []; inFlight = nil
        state = .failed(why)
        onEvent?(.aborted(why))
    }

    func receive(_ m: [UInt8], at t: Double) {
        now = t
        if state == .identifying, let id = RiddleSysex.parseIdentityReply(m) {
            guard id.vid == definition.vid, id.pid == definition.pid else { state = .idle; onEvent?(.notRecognised); return }
            identity = id; state = .ready; onEvent?(.identified(id)); return
        }
        if state == .uploading, let s = RiddleSysex.parseShortFrame(m) {
            switch s.code {
            case RiddleSysex.ack: sendNext()
            case RiddleSysex.resend:
                resends += 1
                if resends > RiddleSession.maxResends { fail("Transfer aborted") } else if let f = inFlight { since = t; link?.send(f) }
            case RiddleSysex.abort: queue = []; inFlight = nil; state = .failed("Aborted by the keyboard"); onEvent?(.aborted("Aborted by the keyboard"))
            default: break
            }
            return
        }
        if state == .downloading, let d = RiddleSysex.parseDataFrame(m), d.id < 0x14, let f = definition.field(d.id) {
            since = t
            guard d.checksumOK else {
                resends += 1
                let code = resends > RiddleSession.maxResends ? RiddleSysex.abort : RiddleSysex.resend
                link?.send(RiddleSysex.shortFrame(group: definition.group, device: device, code: code, arg: d.preset))
                if code == RiddleSysex.abort { state = .failed("Transfer aborted"); onEvent?(.aborted("Transfer aborted")) }
                return
            }
            resends = 0
            let p = Int(d.preset)
            if p >= 1 && p <= bank.count { definition.store(d.values(nibble: f.nibble), for: f, into: &bank[p - 1]) }
            link?.send(RiddleSysex.shortFrame(group: definition.group, device: device, code: RiddleSysex.ack, arg: d.preset))
            expected.remove("\(p)/\(d.id)")
            onEvent?(.progress(done: total - expected.count, total: total))
            if expected.isEmpty { state = .ready; onEvent?(.downloadDone) }
        }
    }

    /// The user stops a transfer (Enigma: Abort Current Transfer ⌘.): the abort frame, then ready again
    func abort() {
        switch state {
        case .downloading, .uploading: fail("Aborted"); reset()
        default: break
        }
    }

    /// Ends a failed transfer so a new one can start
    func reset() { if case .failed = state { state = identity == nil ? .idle : .ready } }
}
