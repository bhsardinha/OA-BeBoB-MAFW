// OpenAudio Glue app - where the Glue devices come from: Core Audio (the AudioServerPlugIn's devices, UID com.openaudio.glue:<GUID>,
// settings as the custom property 'glst', meters as 'glmt'; openaudio-glue/driver/src/GlueDevice.h) or a demo with a simulated
// 16-channel FW1814 (--demo, for the layout snapshots).
import AppKit
import CoreAudio

/// Names and window choices. The demo keeps its own: its units carry real GUIDs, and a demo run once wrote over a real unit's names (2026-12-22).
enum GluePrefs {
    static let store: UserDefaults = CommandLine.arguments.contains("--demo") ? (UserDefaults(suiteName: "com.openaudio.glue.demo") ?? .standard) : .standard
}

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
    /// The input latency now, in frames: the Quality changes it.
    func latency(_ unit: GlueUnit) -> Int
    /// The drum phase align's run: each channel's part (GlueAlignRole).
    func startAlign(_ unit: GlueUnit, parts: [Int]) -> Bool
    func stopAlign(_ unit: GlueUnit)
    func alignStatus(_ unit: GlueUnit) -> GlueAlignStatus
    /// The unit's aggregate "FireWire 1814 + Glue". `singleGlueReady`: the unit's own device is there and the panel's Dual aggregate is not.
    func singleGlueExists(_ guid: String) -> Bool
    func singleGlueReady(_ guid: String) -> Bool
    func createSingleGlue(_ guid: String) -> OSStatus
    func removeSingleGlue(_ guid: String)
    /// The stereo mix, Vari-mu and the tape speed: only where the driver has them (2.0). Each unit has its own mix.
    var hasMix: Bool { get }
    func mix(_ unit: GlueUnit) -> GlueMix
    func setMix(_ unit: GlueUnit, _ m: GlueMix)
    func mixMeters(_ unit: GlueUnit) -> GlueMixMeters
    func restartMixMeters(_ unit: GlueUnit)
}
extension GlueBackend {
    var hasMix: Bool { return false }
    func mix(_ unit: GlueUnit) -> GlueMix { return GlueMix() }
    func setMix(_ unit: GlueUnit, _ m: GlueMix) {}
    func mixMeters(_ unit: GlueUnit) -> GlueMixMeters { return GlueMixMeters() }
    func restartMixMeters(_ unit: GlueUnit) {}
}

enum GlueIDs {
    static let gluePrefix = "com.openaudio.glue:"
    static let unitPrefix = "com_m_audio_FWEngine2:"                    // the units' own Core Audio UIDs (FWBaseEngine::getGlobalUniqueID)
    static let dualUID = "com.openaudio.bebobmafw.dual1814"             // the main panel's aggregate (AdvancedDual.swift)
    // One unit's aggregate; the installer makes and removes the same one (installer/aggregate/glue-aggregate.c: keep UID, name and key equal).
    // The UID must not end with the GUID: panel 2.3 took any such device for the unit (main R167).
    static func singleUID(_ guid: String) -> String { return "com.openaudio.glue.single.\(guid).io" }
    static let singleName = "FireWire 1814 + Glue"
    static func madeKey(_ guid: String) -> String { return "aggregateMade.\(guid)" }
    static let settingsSelector: AudioObjectPropertySelector = 0x676C7374   // 'glst'
    static let metersSelector: AudioObjectPropertySelector = 0x676C6D74     // 'glmt'
    static let alignSelector: AudioObjectPropertySelector = 0x676C616C      // 'glal'
    static let mixSelector: AudioObjectPropertySelector = 0x676C6D78        // 'glmx'
    static let mixMetersSelector: AudioObjectPropertySelector = 0x676C6D6D  // 'glmm'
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
        findMix()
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

    func latency(_ unit: GlueUnit) -> Int { return ids[unit.key].map { Int(uint32($0, kAudioDevicePropertyLatency, scope: kAudioObjectPropertyScopeInput)) } ?? unit.latency }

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

    private(set) var hasMix = false
    private func findMix() {
        hasMix = !units.isEmpty && !units.contains { u in
            var a = AudioObjectPropertyAddress(mSelector: GlueIDs.mixSelector, mScope: kAudioObjectPropertyScopeGlobal, mElement: kAudioObjectPropertyElementMaster)
            return !AudioObjectHasProperty(ids[u.key] ?? 0, &a)
        }
    }
    private func stored(_ unit: GlueUnit, _ sel: AudioObjectPropertySelector) -> [String: Any]? { return ids[unit.key].flatMap { plist($0, sel) } }
    func mix(_ unit: GlueUnit) -> GlueMix { return GlueMix(stored: stored(unit, GlueIDs.mixSelector), unit: unit.guidHex) }
    func setMix(_ unit: GlueUnit, _ m: GlueMix) { _ = set(unit, GlueIDs.mixSelector, m.plist(unit: unit.guidHex)) }
    func mixMeters(_ unit: GlueUnit) -> GlueMixMeters { return GlueMixMeters(plist: stored(unit, GlueIDs.mixMetersSelector)) }
    func restartMixMeters(_ unit: GlueUnit) { _ = set(unit, GlueIDs.mixMetersSelector, ["restart": 1]) }

    private func device(uid: String) -> AudioObjectID? {
        for id in deviceIDs() where string(id, kAudioDevicePropertyDeviceUID) == uid { return id }
        return nil
    }

    func singleGlueExists(_ guid: String) -> Bool { return device(uid: GlueIDs.singleUID(guid)) != nil }
    func singleGlueReady(_ guid: String) -> Bool {
        return device(uid: GlueIDs.unitPrefix + guid) != nil && device(uid: GlueIDs.dualUID) == nil
    }
    /// Glue, then the unit (its raw inputs and its outputs); clock from the unit; no drift correction (Glue runs on the unit's clock).
    func createSingleGlue(_ guid: String) -> OSStatus {
        removeSingleGlue(guid)
        let subs: [[String: Any]] = [[kAudioSubDeviceUIDKey: GlueIDs.gluePrefix + guid, kAudioSubDeviceDriftCompensationKey: 0],
                                     [kAudioSubDeviceUIDKey: GlueIDs.unitPrefix + guid, kAudioSubDeviceDriftCompensationKey: 0]]
        let desc: [String: Any] = [kAudioAggregateDeviceUIDKey: GlueIDs.singleUID(guid), kAudioAggregateDeviceNameKey: GlueIDs.singleName,
                                   kAudioAggregateDeviceSubDeviceListKey: subs, kAudioAggregateDeviceMasterSubDeviceKey: GlueIDs.unitPrefix + guid,
                                   kAudioAggregateDeviceIsPrivateKey: 0]
        var out: AudioObjectID = 0
        return AudioHardwareCreateAggregateDevice(desc as CFDictionary, &out)
    }
    func removeSingleGlue(_ guid: String) {
        if let id = device(uid: GlueIDs.singleUID(guid)) { _ = AudioHardwareDestroyAggregateDevice(id) }
    }
}

// MARK: - demo (no hardware)

final class DemoGlueBackend: GlueBackend {
    let units: [GlueUnit]
    var onUnitsChanged: (() -> Void)?
    private var stored: [String: GlueSettings] = [:]
    private let start = CFAbsoluteTimeGetCurrent()

    init() {
        var names = (1...8).map { "Input Analog \($0)" } + (1...8).map { "Input ADAT \($0)" }
        for n in GlueFx.names { names += [n + " L", n + " R"] }
        units = [GlueUnit(key: "demo-a", guidHex: "0xD6C040012337F", name: "FireWire 1814 Glue", channels: 22, inputs: 16, channelNames: names, rate: 48000, latency: 165)]
        var s = GlueSettings()
        s.stages = [2, 1, 2, 3]; s.variMu = 1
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
    }
    func settings(_ unit: GlueUnit) -> GlueSettings { return stored[unit.key] ?? GlueSettings() }
    func setSettings(_ unit: GlueUnit, _ s: GlueSettings) { stored[unit.key] = s }
    func latency(_ unit: GlueUnit) -> Int { return 113 + (settings(unit).quality == 0 ? 12 : 52) }      // the driver's at 48 kHz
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
    // The mix. Its meters are invented: a level that moves, with the controls' effect on it roughly right.
    let hasMix = true
    private var mixState: GlueMix = {
        var m = GlueMix()
        for (i, v) in [0, -12, -4, -16, -24, -10, -10, -9, -20, -20, -26, -14].enumerated() { m.track[i].level = v }
        m.fx[2].mute = true
        m.bands[0] = GlueBand(freq: 70, gain: 1.5); m.bands[1] = GlueBand(freq: 320, gain: -1.5); m.bands[3] = GlueBand(freq: 10000, gain: 2)
        m[.desk] = 6; m[.tape] = 2; m[.threshold] = -20; m[.keyFilter] = 2; m[.limiter] = 1; m[.limitThreshold] = -4
        if CommandLine.arguments.contains("--api") { m[.compMode] = 1; m[.apiThreshold] = -24; m[.apiTilt] = 1 }
        return m
    }()
    private var top: Float = -120
    func mix(_ unit: GlueUnit) -> GlueMix { return mixState }
    func setMix(_ unit: GlueUnit, _ m: GlueMix) { mixState = m }
    func restartMixMeters(_ unit: GlueUnit) { top = -120 }
    func mixMeters(_ unit: GlueUnit) -> GlueMixMeters {
        let t = CFAbsoluteTimeGetCurrent() - start, m = mixState
        var o = GlueMixMeters()
        for i in 0..<GlueMix.tracks where m.isHeard(track: i) && m.track[i].level > -129 { o.track[i] = Float(-12 + 5 * sin(t * (2 + Double(i % 5)) + Double(i)) + Double(m.track[i].level) / 2) }
        for i in 0..<GlueMix.returns where !m.fx[i].mute && m.fx[i].level > -129 { o.fx[i] = Float(-24 + 4 * sin(t * 1.5 + Double(i)) + Double(m.fx[i].level) / 2) }
        let on = m[.limiter] != 0, push = on ? m[.ceiling] - m[.limitThreshold] : 0, gain = m[.input] + m[.output] + push
        let into = -5.5 + 1.5 * sin(t * 5) + gain, ceiling = on ? m[.ceiling] : 6, out = min(into, ceiling)
        for c in 0..<2 {
            o.peak[c] = Float(out - Double(c) * 0.3); o.rms[c] = Float(-18.5 + 0.8 * sin(t * 1.3 + Double(c)) + gain); o.k12[c] = o.rms[c] + 15
        }
        top = max(top, o.peak[0]); o.truePeak = [top, top - 0.3]
        o.limiterGr = on ? Float(min(0, ceiling - into)) : 0
        o.compGr = m[.threshold] < 0 ? Float(-(1.8 + 0.9 * sin(t * 3))) : 0; o.variMuGr = m[.variMu] > 0 ? Float(-m[.variMu] * 0.8) : 0
        o.momentary = o.rms[0] + 2.2; o.shortTerm = Float(-16.4 + gain); o.integrated = Float(-16.9 + gain); o.crest = o.peak[0] - o.rms[0]
        o.correlation = m[.mono] != 0 ? 1 : Float(max(-1, 1 - 0.0045 * m[.width] + 0.06 * sin(t)))
        return o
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
    func singleGlueExists(_ guid: String) -> Bool { return false }
    func singleGlueReady(_ guid: String) -> Bool { return false }
    func createSingleGlue(_ guid: String) -> OSStatus { return noErr }
    func removeSingleGlue(_ guid: String) {}
}
