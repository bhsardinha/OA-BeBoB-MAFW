// OpenAudio Riddle -- the keyboard SysEx protocol of M-Audio's Enigma 1.2.2 (docs/system-map/A7-enigma/E1-midi-protocol.md; R147, R152).
// Pure byte logic, no CoreMIDI: frames are [UInt8] including F0 ... F7.
import Foundation

enum RiddleSysex {
    /// Manufacturer ID Enigma accepts in the identity reply and uses in every data frame (E1 §3-4)
    static let manufacturer: [UInt8] = [0x00, 0x20, 0x08]
    /// Universal identity request, device 7F = all (E1 §3, builder args 0xf07e7f 0x601f7)
    static let identityRequest: [UInt8] = [0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7]
    /// Handshake codes (definition "control 125-127"; E1 §4)
    static let ack: UInt8 = 0x7F, resend: UInt8 = 0x7E, abort: UInt8 = 0x7D

    struct Identity: Equatable {
        var deviceID: UInt8
        var vid: Int          // "family", 14 bits, LSB first on the wire
        var pid: Int          // "member", 14 bits, LSB first
        var version: Int      // four ASCII digits, atoi
    }

    /// F0 7E <dev> 06 02 00 20 08 <vid lo> <vid hi> <pid lo> <pid hi> <4 ASCII digits> F7 (FUN_00009ac8 state 2)
    static func parseIdentityReply(_ m: [UInt8]) -> Identity? {
        guard m.count >= 17, m[0] == 0xF0, m[1] == 0x7E, m[3] == 0x06, m[4] == 0x02, m[m.count - 1] == 0xF7,
              Array(m[5...7]) == manufacturer else { return nil }
        let vid = Int(m[9]) << 7 | Int(m[8]), pid = Int(m[11]) << 7 | Int(m[10])
        let digits = String(bytes: m[12...15], encoding: .ascii) ?? ""
        return Identity(deviceID: m[2], vid: vid, pid: pid, version: Int(digits.trimmingCharacters(in: .whitespaces)) ?? 0)
    }

    static func identityReply(_ id: Identity) -> [UInt8] {
        let digits = Array(String(format: "%04d", id.version % 10000).utf8)
        return [0xF0, 0x7E, id.deviceID, 0x06, 0x02] + manufacturer
            + [UInt8(id.vid & 0x7F), UInt8(id.vid >> 7 & 0x7F), UInt8(id.pid & 0x7F), UInt8(id.pid >> 7 & 0x7F)] + digits + [0xF7]
    }

    /// 7-bit two's complement of the sum from the SysEx ID (7th byte) through the last data byte (builder flag 0x10000000; E1 §4-5)
    static func checksum<C: Collection>(_ bytes: C) -> UInt8 where C.Element == UInt8 {
        var s = 0
        for b in bytes { s += Int(b) }
        return UInt8((-s) & 0x7F)
    }

    /// Data frame: F0 00 20 08 <group> <dev> <id> <preset 1-based> <count> <data> <checksum> F7. `values` are one byte per element; nibble IDs
    /// send each as two nibbles, high first, and <count> counts the transmitted bytes (E1 §4).
    static func dataFrame(group: UInt8, device: UInt8, id: UInt8, preset: UInt8, values: [UInt8], nibble: Bool) -> [UInt8] {
        var payload: [UInt8] = []
        if nibble { for v in values { payload.append(v >> 4); payload.append(v & 0x0F) } } else { payload = values.map { $0 & 0x7F } }
        let body: [UInt8] = [id, preset, UInt8(payload.count)] + payload
        return [0xF0] + manufacturer + [group, device] + body + [checksum(body), 0xF7]
    }

    struct DataFrame: Equatable {
        var group: UInt8, device: UInt8, id: UInt8, preset: UInt8
        var bytes: [UInt8]        // transmitted data bytes (nibbles not joined)
        var checksumOK: Bool
        func values(nibble: Bool) -> [UInt8] {
            guard nibble else { return bytes }
            var out: [UInt8] = []
            var i = 0
            while i + 1 < bytes.count { out.append(bytes[i] << 4 | (bytes[i + 1] & 0x0F)); i += 2 }
            return out
        }
    }

    /// Any F0 00 20 08 frame. Data frames (id < 0x14) carry <count> + data + checksum; others (request, ACK, abort) are F0 00 20 08 g d c a F7.
    static func parseDataFrame(_ m: [UInt8]) -> DataFrame? {
        guard m.count >= 11, m[0] == 0xF0, Array(m[1...3]) == manufacturer, m[m.count - 1] == 0xF7 else { return nil }
        let count = Int(m[8])
        guard m.count == 9 + count + 2 else { return nil }
        let data = Array(m[9..<(9 + count)])
        return DataFrame(group: m[4], device: m[5], id: m[6], preset: m[7], bytes: data, checksumOK: checksum(m[6..<(9 + count)]) == m[m.count - 2])
    }

    /// F0 00 20 08 <group> <dev> <code> <arg> F7 -- the download request (code 0, arg 1), ACK / resend / abort (code 7F / 7E / 7D, arg = preset)
    static func shortFrame(group: UInt8, device: UInt8, code: UInt8, arg: UInt8) -> [UInt8] {
        return [0xF0] + manufacturer + [group, device, code, arg, 0xF7]
    }

    static func parseShortFrame(_ m: [UInt8]) -> (group: UInt8, device: UInt8, code: UInt8, arg: UInt8)? {
        guard m.count == 9, m[0] == 0xF0, Array(m[1...3]) == manufacturer, m[8] == 0xF7 else { return nil }
        return (m[4], m[5], m[6], m[7])
    }

    /// Splits a byte stream (a .syx file, a MIDI packet list) into complete SysEx messages
    static func split(_ stream: [UInt8]) -> [[UInt8]] {
        var out: [[UInt8]] = [], cur: [UInt8] = [], inside = false
        for b in stream {
            if b == 0xF0 { cur = [b]; inside = true; continue }
            guard inside else { continue }
            cur.append(b)
            if b == 0xF7 { out.append(cur); inside = false }
        }
        return out
    }
}
