// OpenAudio Glue app - where the Glue devices come from: Core Audio (the AudioServerPlugIn's devices, UID com.openaudio.glue:<GUID>,
// settings as the custom property 'glst', meters as 'glmt'; openaudio-glue/driver/src/GlueDevice.h) or a demo with two simulated
// 16-channel FW1814s (--demo, for the layout snapshots).
import AppKit
import CoreAudio

struct GlueUnit {
    let key: String                 // the device UID (demo: "demo-<n>")
    let guidHex: String
    let name: String
    let channels: Int               // the device's: the unit's inputs, then the FX returns (Plate, Echo, Room; left and right)
    let inputs: Int
    let channelNames: [String]
    let rate: Double
    let latency: Int                // input latency in frames, Glue's compensation included
}

struct GlueMeters {
    var gr: [Float] = []
    var hit: [Float] = []
    var fx: [Float] = []            // each FX return's peak, linear
    var running = false
}

protocol GlueBackend: AnyObject {
    var units: [GlueUnit] { get }
    var onUnitsChanged: (() -> Void)? { get set }
    func settings(_ unit: GlueUnit) -> GlueSettings
    func setSettings(_ unit: GlueUnit, _ s: GlueSettings)
    func meters(_ unit: GlueUnit) -> GlueMeters
    /// The drum phase align's run: each channel's part (GlueAlignRole).
    func startAlign(_ unit: GlueUnit, parts: [Int]) -> Bool
    func stopAlign(_ unit: GlueUnit)
    func alignStatus(_ unit: GlueUnit) -> GlueAlignStatus
    /// The order of the main panel's Dual aggregate (unit GUIDs, A first), if it exists.
    func dualOrder() -> [String]
    func dualGlueExists() -> Bool
    func createDualGlue(guidA: String, guidB: String) -> OSStatus
    func removeDualGlue()
}

enum GlueIDs {
    static let gluePrefix = "com.openaudio.glue:"
    static let unitPrefix = "com_m_audio_FWEngine2:"                    // the units' own Core Audio UIDs (FWBaseEngine::getGlobalUniqueID)
    static let dualUID = "com.openaudio.bebobmafw.dual1814"             // the main panel's aggregate (AdvancedDual.swift)
    static let dualGlueUID = "com.openaudio.glue.dual"
    static let dualGlueName = "Dual FireWire 1814 Glue"
    static let settingsSelector: AudioObjectPropertySelector = 0x676C7374   // 'glst'
    static let metersSelector: AudioObjectPropertySelector = 0x676C6D74     // 'glmt'
    static let alignSelector: AudioObjectPropertySelector = 0x676C616C      // 'glal'
}

// MARK: - Core Audio

final class CoreAudioGlueBackend: GlueBackend {
    private(set) var units: [GlueUnit] = []
    private var ids: [String: AudioObjectID] = [:]
    var onUnitsChanged: (() -> Void)?

    init() {
        rescan()
        var a = AudioObjectPropertyAddress(mSelector: kAudioHardwarePropertyDevices, mScope: kAudioObjectPropertyScopeGlobal,
                                           mElement: kAudioObjectPropertyElementMaster)
        AudioObjectAddPropertyListenerBlock(AudioObjectID(kAudioObjectSystemObject), &a, DispatchQueue.main) { [weak self] _, _ in
            self?.rescan()
            self?.onUnitsChanged?()
        }
    }

    private func deviceIDs() -> [AudioObjectID] {
        var a = AudioObjectPropertyAddress(mSelector: kAudioHardwarePropertyDevices, mScope: kAudioObjectPropertyScopeGlobal,
                                           mElement: kAudioObjectPropertyElementMaster)
        var size: UInt32 = 0
        guard AudioObjectGetPropertyDataSize(AudioObjectID(kAudioObjectSystemObject), &a, 0, nil, &size) == noErr else { return [] }
        var list = [AudioObjectID](repeating: 0, count: Int(size) / MemoryLayout<AudioObjectID>.size)
        guard AudioObjectGetPropertyData(AudioObjectID(kAudioObjectSystemObject), &a, 0, nil, &size, &list) == noErr else { return [] }
        return list
    }

    private func string(_ id: AudioObjectID, _ sel: AudioObjectPropertySelector, scope: AudioObjectPropertyScope = kAudioObjectPropertyScopeGlobal,
                        element: UInt32 = kAudioObjectPropertyElementMaster) -> String? {
        var a = AudioObjectPropertyAddress(mSelector: sel, mScope: scope, mElement: element)
        var v: Unmanaged<CFString>?
        var size = UInt32(MemoryLayout<Unmanaged<CFString>?>.size)
        guard AudioObjectGetPropertyData(id, &a, 0, nil, &size, &v) == noErr, let s = v else { return nil }
        return s.takeRetainedValue() as String
    }

    private func uint32(_ id: AudioObjectID, _ sel: AudioObjectPropertySelector, scope: AudioObjectPropertyScope) -> UInt32 {
        var a = AudioObjectPropertyAddress(mSelector: sel, mScope: scope, mElement: kAudioObjectPropertyElementMaster)
        var v: UInt32 = 0
        var size = UInt32(MemoryLayout<UInt32>.size)
        _ = AudioObjectGetPropertyData(id, &a, 0, nil, &size, &v)
        return v
    }

    private func inputChannels(_ id: AudioObjectID) -> Int {
        var a = AudioObjectPropertyAddress(mSelector: kAudioDevicePropertyStreamConfiguration, mScope: kAudioObjectPropertyScopeInput,
                                           mElement: kAudioObjectPropertyElementMaster)
        var size: UInt32 = 0
        guard AudioObjectGetPropertyDataSize(id, &a, 0, nil, &size) == noErr, size > 0 else { return 0 }
        let mem = UnsafeMutableRawPointer.allocate(byteCount: Int(size), alignment: 16)
        defer { mem.deallocate() }
        guard AudioObjectGetPropertyData(id, &a, 0, nil, &size, mem) == noErr else { return 0 }
        let list = UnsafeMutableAudioBufferListPointer(mem.assumingMemoryBound(to: AudioBufferList.self))
        return list.reduce(0) { $0 + Int($1.mNumberChannels) }
    }

    func rescan() {
        var found: [GlueUnit] = []
        ids = [:]
        for id in deviceIDs() {
            guard let uid = string(id, kAudioDevicePropertyDeviceUID), uid.hasPrefix(GlueIDs.gluePrefix) else { continue }
            let ch = inputChannels(id)
            var names: [String] = []
            for c in 0..<ch { names.append(string(id, kAudioObjectPropertyElementName, scope: kAudioObjectPropertyScopeInput, element: UInt32(c + 1)) ?? "Input \(c + 1)") }
            var a = AudioObjectPropertyAddress(mSelector: kAudioDevicePropertyNominalSampleRate, mScope: kAudioObjectPropertyScopeGlobal,
                                               mElement: kAudioObjectPropertyElementMaster)
            var rate: Float64 = 0; var size = UInt32(MemoryLayout<Float64>.size)
            _ = AudioObjectGetPropertyData(id, &a, 0, nil, &size, &rate)
            let inputs = (plist(id, GlueIDs.metersSelector)?["inputs"] as? NSNumber)?.intValue ?? ch      // a plug-in before 1.1 has no returns
            let unit = GlueUnit(key: uid, guidHex: String(uid.dropFirst(GlueIDs.gluePrefix.count)), name: string(id, kAudioObjectPropertyName) ?? "Glue",
                                channels: ch, inputs: min(inputs, ch), channelNames: names, rate: rate,
                                latency: Int(uint32(id, kAudioDevicePropertyLatency, scope: kAudioObjectPropertyScopeInput)))
            ids[uid] = id
            found.append(unit)
        }
        units = found.sorted { $0.guidHex < $1.guidHex }
    }

    private func plist(_ id: AudioObjectID, _ sel: AudioObjectPropertySelector) -> [String: Any]? {
        var a = AudioObjectPropertyAddress(mSelector: sel, mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMaster)
        var v: Unmanaged<CFPropertyList>?
        var size = UInt32(MemoryLayout<Unmanaged<CFPropertyList>?>.size)
        guard AudioObjectGetPropertyData(id, &a, 0, nil, &size, &v) == noErr, let p = v else { return nil }
        return p.takeRetainedValue() as? [String: Any]
    }

    func settings(_ unit: GlueUnit) -> GlueSettings {
        guard let id = ids[unit.key], let p = plist(id, GlueIDs.settingsSelector) else { return GlueSettings() }
        return GlueSettings(plist: p)
    }

    func setSettings(_ unit: GlueUnit, _ s: GlueSettings) {
        guard let id = ids[unit.key] else { return }
        var a = AudioObjectPropertyAddress(mSelector: GlueIDs.settingsSelector, mScope: kAudioObjectPropertyScopeGlobal,
                                           mElement: kAudioObjectPropertyElementMaster)
        var p: CFPropertyList = s.plist(channels: unit.inputs) as NSDictionary
        _ = AudioObjectSetPropertyData(id, &a, 0, nil, UInt32(MemoryLayout<CFPropertyList>.size), &p)
    }

    func meters(_ unit: GlueUnit) -> GlueMeters {
        guard let id = ids[unit.key], let p = plist(id, GlueIDs.metersSelector) else { return GlueMeters() }
        var m = GlueMeters()
        m.gr = (p["gr"] as? [NSNumber])?.map { $0.floatValue } ?? []
        m.hit = (p["hit"] as? [NSNumber])?.map { $0.floatValue } ?? []
        m.fx = (p["fx"] as? [NSNumber])?.map { $0.floatValue } ?? []
        m.running = (p["running"] as? Bool) ?? false
        return m
    }

    private func set(_ unit: GlueUnit, _ sel: AudioObjectPropertySelector, _ d: [String: Any]) -> OSStatus {
        guard let id = ids[unit.key] else { return OSStatus(kAudioHardwareBadObjectError) }
        var a = AudioObjectPropertyAddress(mSelector: sel, mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMaster)
        var p: CFPropertyList = d as NSDictionary
        return AudioObjectSetPropertyData(id, &a, 0, nil, UInt32(MemoryLayout<CFPropertyList>.size), &p)
    }
    func startAlign(_ unit: GlueUnit, parts: [Int]) -> Bool { return set(unit, GlueIDs.alignSelector, ["parts": parts]) == noErr }
    func stopAlign(_ unit: GlueUnit) { _ = set(unit, GlueIDs.alignSelector, ["stop": 1]) }
    func alignStatus(_ unit: GlueUnit) -> GlueAlignStatus {
        guard let id = ids[unit.key], let p = plist(id, GlueIDs.alignSelector) else { return GlueAlignStatus() }
        return GlueAlignStatus(plist: p)
    }

    private func device(uid: String) -> AudioObjectID? {
        for id in deviceIDs() where string(id, kAudioDevicePropertyDeviceUID) == uid { return id }
        return nil
    }

    func dualOrder() -> [String] {
        guard let id = device(uid: GlueIDs.dualUID) else { return [] }
        var a = AudioObjectPropertyAddress(mSelector: kAudioAggregateDevicePropertyFullSubDeviceList, mScope: kAudioObjectPropertyScopeGlobal,
                                           mElement: kAudioObjectPropertyElementMaster)
        var v: Unmanaged<CFArray>?
        var size = UInt32(MemoryLayout<Unmanaged<CFArray>?>.size)
        guard AudioObjectGetPropertyData(id, &a, 0, nil, &size, &v) == noErr, let arr = v?.takeRetainedValue() as? [String] else { return [] }
        return arr.filter { $0.hasPrefix(GlueIDs.unitPrefix) }.map { String($0.dropFirst(GlueIDs.unitPrefix.count)) }
    }

    func dualGlueExists() -> Bool { return device(uid: GlueIDs.dualGlueUID) != nil }

    /// "Dual FireWire 1814 Glue": Glue A, Glue B, unit A, unit B; clock from unit A; no drift correction (B is locked to A).
    func createDualGlue(guidA: String, guidB: String) -> OSStatus {
        removeDualGlue()
        let subs: [[String: Any]] = [[kAudioSubDeviceUIDKey: GlueIDs.gluePrefix + guidA, kAudioSubDeviceDriftCompensationKey: 0],
                                     [kAudioSubDeviceUIDKey: GlueIDs.gluePrefix + guidB, kAudioSubDeviceDriftCompensationKey: 0],
                                     [kAudioSubDeviceUIDKey: GlueIDs.unitPrefix + guidA, kAudioSubDeviceDriftCompensationKey: 0],
                                     [kAudioSubDeviceUIDKey: GlueIDs.unitPrefix + guidB, kAudioSubDeviceDriftCompensationKey: 0]]
        let desc: [String: Any] = [kAudioAggregateDeviceUIDKey: GlueIDs.dualGlueUID, kAudioAggregateDeviceNameKey: GlueIDs.dualGlueName,
                                   kAudioAggregateDeviceSubDeviceListKey: subs, kAudioAggregateDeviceMasterSubDeviceKey: GlueIDs.unitPrefix + guidA,
                                   kAudioAggregateDeviceIsPrivateKey: 0]
        var out: AudioObjectID = 0
        return AudioHardwareCreateAggregateDevice(desc as CFDictionary, &out)
    }

    func removeDualGlue() {
        if let id = device(uid: GlueIDs.dualGlueUID) { _ = AudioHardwareDestroyAggregateDevice(id) }
    }
}

// MARK: - demo (no hardware)

final class DemoGlueBackend: GlueBackend {
    let units: [GlueUnit]
    var onUnitsChanged: (() -> Void)?
    private var stored: [String: GlueSettings] = [:]
    private var dual = false
    private let start = CFAbsoluteTimeGetCurrent()

    init() {
        var names = (1...8).map { "Input Analog \($0)" } + (1...8).map { "Input ADAT \($0)" }
        for n in GlueFx.names { names += [n + " L", n + " R"] }
        units = [GlueUnit(key: "demo-a", guidHex: "0xD6C040012337F", name: "FireWire 1814 Glue", channels: 22, inputs: 16, channelNames: names, rate: 48000, latency: 114),
                 GlueUnit(key: "demo-b", guidHex: "0xD6C040074B9FB", name: "FireWire 1814 Glue", channels: 22, inputs: 16, channelNames: names, rate: 48000, latency: 114)]
        var s = GlueSettings()
        s.stages = [2, 1, 2, 3]
        s.channels[0].threshold = -18; s.channels[0].source = 2
        s.channels[0].bands[0] = GlueBand(freq: 90, gain: -3); s.channels[0].bands[2] = GlueBand(freq: 3200, gain: 3.5)
        s.channels[1].threshold = -24; s.channels[1].source = 1; s.channels[1].bands[1] = GlueBand(freq: 380, gain: -5)
        s.channels[2].source = 5; s.channels[2].threshold = -22; s.channels[2].bands[3] = GlueBand(freq: 9000, gain: 4)
        s.channels[3].source = 4; s.channels[3].threshold = -20; s.channels[3].bands[0] = GlueBand(freq: 70, gain: 4); s.channels[3].bands[1] = GlueBand(freq: 250, gain: -4)
        s.channels[6].on = false; s.channels[7].on = false
        for c in 8..<16 { s.channels[c].on = false }
        s.channels[0].highpass = 2; s.channels[1].lowpass = 2; s.channels[3].highpass = 1; s.channels[3].lowpass = 3
        s.channels[0].sends[0] = GlueSend(level: -9, on: true)
        s.channels[1].sends[2] = GlueSend(level: -6, on: true)
        s.channels[2].sends[0] = GlueSend(level: -14, on: true); s.channels[2].sends[1] = GlueSend(level: -20.5, on: true); s.channels[2].echoLofi = false
        stored["demo-a"] = s
        stored["demo-b"] = GlueSettings()
    }
    func settings(_ unit: GlueUnit) -> GlueSettings { return stored[unit.key] ?? GlueSettings() }
    func setSettings(_ unit: GlueUnit, _ s: GlueSettings) { stored[unit.key] = s }
    func meters(_ unit: GlueUnit) -> GlueMeters {
        let s = settings(unit), t = CFAbsoluteTimeGetCurrent() - start
        var m = GlueMeters(); m.running = true
        for c in 0..<unit.inputs {
            let on = s.channels[c].on && s.channels[c].threshold < 0
            m.gr.append(on ? Float(-(4 + 3 * sin(t * 2 + Double(c)))) : 0)
            m.hit.append(on && [1, 4, 5].contains(s.channels[c].source) ? Float(max(0, 3 * sin(t * 7 + Double(c)))) : 0)
        }
        for k in 0..<GlueFx.names.count {
            let fed = s.channels.contains { $0.sends[k].on }
            m.fx.append(fed ? Float(0.12 + 0.08 * sin(t * 3 + Double(k))) : 0)
        }
        return m
    }
    private var alignStart: CFAbsoluteTime?, alignRoles: [Int] = []
    func startAlign(_ unit: GlueUnit, parts: [Int]) -> Bool { alignStart = CFAbsoluteTimeGetCurrent(); alignRoles = parts; return true }
    func stopAlign(_ unit: GlueUnit) { alignStart = nil }
    /// Snare hits every 0.7 s, then kick hits, and a plausible kit (late by: from the snare top, kicks from the first kick).
    func alignStatus(_ unit: GlueUnit) -> GlueAlignStatus {
        var s = GlueAlignStatus()
        guard let t0 = alignStart else { return s }
        let t = CFAbsoluteTimeGetCurrent() - t0, kicks = alignRoles.contains(5), pass = t > 5.6 ? 1 : 0
        s.kickPass = pass == 1 && kicks
        s.state = t > (kicks ? 11.2 : 5.6) ? .done : .listening
        s.hits = min(8, Int((t - 5.6 * Double(pass)) / 0.7)); s.level = 0.5 * exp(-(t.truncatingRemainder(dividingBy: 0.7)) * 9)
        guard s.state == .done else { return s }
        let late = [0.0, 1.38, 0, 0.21, 1.17, 0.88, 2.83, 3.40, 11.60, 13.25], inv = [0, 1, 0, 1, 0, 0, 1, 0, 1, 1], match = [1, 0.81, 1, 0.69, 0.49, 0.86, 0.78, 0.74, 0.52, 0.5]
        func group(_ p: Int) -> Int { return [1, 2, 3].contains(p) ? 0 : (p == 5 ? 1 : (p == 4 ? 2 : -1)) }       // as glue::AlignMeter::Combine
        var first = [1e9, 1e9, 1e9]
        for c in 0..<unit.inputs {
            var r = GlueAlignResult()
            let p = c < alignRoles.count ? alignRoles[c] : 0
            if c < late.count && p != 0 {
                r.lateMs = late[c]; r.invert = inv[c] == 1 || p == 3; r.match = match[c]; r.verdict = 1
                first[group(p)] = min(first[group(p)], r.lateMs)
            }
            s.results.append(r)
        }
        for c in 0..<s.results.count where s.results[c].verdict == 1 { s.waitMs = max(s.waitMs, s.results[c].lateMs - first[group(alignRoles[c])]) }
        for c in 0..<s.results.count {
            let r = s.results[c]
            s.results[c].delayMs = r.verdict == 1 ? s.waitMs - (r.lateMs - first[group(alignRoles[c])]) : s.waitMs
        }
        return s
    }
    func dualOrder() -> [String] { return [units[0].guidHex, units[1].guidHex] }
    func dualGlueExists() -> Bool { return dual }
    func createDualGlue(guidA: String, guidB: String) -> OSStatus { dual = true; return noErr }
    func removeDualGlue() { dual = false }
}
