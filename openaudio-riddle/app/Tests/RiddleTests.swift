// OpenAudio Riddle host tests (plan BUILD_OZONIC_PLAN_v3 R-2 / R-3 / R-6 / R-7): the protocol bytes (E1), the Ozonic definition and layout
// (R152), download / upload against the simulated keyboard, timing, files. Argument 1 = the Enigma Definitions folder (private _vendor copy).
import Foundation

// Swift 4.1 has no allSatisfy (4.2)
extension Sequence {
    func allSame(_ p: (Element) -> Bool) -> Bool { for e in self where !p(e) { return false }; return true }
    func allSatisfy2(_ p: (Element) -> Bool) -> Bool { return allSame(p) }
}

var fails = 0, checks = 0
func ok(_ c: Bool, _ what: String) { checks += 1; print((c ? "OK   " : "FAIL ") + what); if !c { fails += 1 } }
func hex(_ b: [UInt8]) -> String { return b.map { String(format: "%02X", $0) }.joined(separator: " ") }

let defsDir = CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : "../../_vendor/Enigma-1.2.2/Enigma.app/Contents/Resources/Definitions"
// a plain constant, not a top-level `guard let` (Swift 4.1 SILGen crashes on autoclosures that capture top-level guard bindings)
let ozOrNil = RiddleDefinition(folder: URL(fileURLWithPath: defsDir).appendingPathComponent("Ozonic.eld"))
if ozOrNil == nil { print("SKIP: no Ozonic definition at \(defsDir) (private material)"); exit(0) }
let oz = ozOrNil!

// ---- protocol bytes (E1 §3-§5) ----
ok(RiddleSysex.identityRequest == [0xF0, 0x7E, 0x7F, 0x06, 0x01, 0xF7], "identity request F0 7E 7F 06 01 F7")
let reply: [UInt8] = [0xF0, 0x7E, 0x7F, 0x06, 0x02, 0x00, 0x20, 0x08, 0x63, 0x0E, 0x16, 0x02, 0x30, 0x31, 0x30, 0x30, 0xF7]
let id = RiddleSysex.parseIdentityReply(reply)
ok(id?.vid == 1891 && id?.pid == 278 && id?.version == 100 && id?.deviceID == 0x7F, "identity reply -> VID 1891, PID 278, version 100")
ok(id.map(RiddleSysex.identityReply) == reply, "identity reply round trip")
var other = reply; other[7] = 0x07
ok(RiddleSysex.parseIdentityReply(other) == nil, "other manufacturer refused (Enigma: \"manufacturer is unknown\")")
let f1 = RiddleSysex.dataFrame(group: 0x11, device: 0x7F, id: 0x0C, preset: 1, values: [0, 2, 3, 0], nibble: false)
ok(f1 == [0xF0, 0x00, 0x20, 0x08, 0x11, 0x7F, 0x0C, 0x01, 0x04, 0x00, 0x02, 0x03, 0x00, 0x6A, 0xF7],
   "zone channels frame: " + hex(f1) + " (checksum = -(0C+01+04+00+02+03+00) & 7F = 6A)")
let f2 = RiddleSysex.dataFrame(group: 0x11, device: 0x7F, id: 0x12, preset: 2, values: [0xFE, 0x01], nibble: true)
ok(Array(f2[8...12]) == [0x04, 0x0F, 0x0E, 0x00, 0x01], "nibble frame: count 4 (transmitted bytes), -2 -> 0F 0E, 1 -> 00 01")
let p2 = RiddleSysex.parseDataFrame(f2)
ok(p2?.checksumOK == true && p2?.values(nibble: true) == [0xFE, 0x01], "parse: checksum OK, nibbles joined")
var bad = f2; bad[bad.count - 2] ^= 1
ok(RiddleSysex.parseDataFrame(bad)?.checksumOK == false, "a wrong checksum is detected")
ok(RiddleSysex.shortFrame(group: 0x11, device: 0x7F, code: 0, arg: 1) == [0xF0, 0x00, 0x20, 0x08, 0x11, 0x7F, 0x00, 0x01, 0xF7], "download request F0 00 20 08 11 7F 00 01 F7")
ok(RiddleSysex.split([0x90, 0xF0, 1, 0xF7, 0x80, 0xF0, 2, 3, 0xF7]) == [[0xF0, 1, 0xF7], [0xF0, 2, 3, 0xF7]], "stream split into SysEx messages")

// ---- definition and layout (A7 README, E1 §5d, R152) ----
ok(oz.vid == 1891 && oz.pid == 278 && oz.group == 0x11 && oz.presetCount == 20, "Ozonic: VID 1891, PID 278, group 0x11, 20 presets")
ok(oz.controls.count == 50 && oz.zoneCount == 3 && oz.variableCount == 8, "Ozonic: 50 controls, 3 zones, 8 variables")
ok(oz.dataIDs == (2...19).map { UInt8($0) }, "data IDs 2-19 (sysex list)")
ok(oz.buttonSplit == 33 && oz.zoneFrameCount == 33, "split 33 (manual B1 / B2, p.18; Enigma sends it, E4), zone frames 33 elements as Enigma")
func r(_ i: UInt8) -> CountableRange<Int> { return oz.range(oz.field(i)!) }
ok(r(2) == 0..<33 && r(5) == 0..<33 && r(6) == 33..<50 && r(10) == 33..<50 && r(11) == 0..<33 && r(12) == 0..<33 && r(19) == 0..<33,
   "ranges as Enigma uploads them (E4): knobs 0-32, keys 33-49, variables and zones 33 elements")
ok(oz.field(3)!.nibble && oz.field(7)!.nibble && oz.field(11)!.nibble && oz.field(18)!.nibble && oz.field(19)!.nibble && !oz.field(2)!.nibble,
   "nibble IDs 3, 7, 11, 18, 19")
let rom = oz.romBank()
// the exact bytes Enigma 1.2.2 sent for Factory preset 1 to the emulated keyboard (A7 E4, emulator log 2026-12-15): Riddle sends the same
let enigmaID12: [UInt8] = [0xF0, 0x00, 0x20, 0x08, 0x11, 0x7F, 0x0C, 0x01, 0x21, 0x00, 0x02, 0x03] + [UInt8](repeating: 0, count: 30)
let riddleID12 = oz.frames(for: rom[0], number: 1, device: 0x7F).first { $0[6] == 0x0C }
// all 360 frames of the Factory bank = what Enigma uploaded to the emulated keyboard (tools/ozemu, A7 E4), if that capture is present
let enigmaUpload = URL(fileURLWithPath: defsDir).deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
    .deletingLastPathComponent().appendingPathComponent("../docs/system-map/A7-enigma/captures/enigma-upload-factory.syx").standardizedFileURL
if let up = try? Data(contentsOf: enigmaUpload) {
    let mine = RiddleFiles.syx(rom, for: oz)
    ok(up == mine, "Factory bank: Riddle's 360 frames = Enigma 1.2.2's upload, byte for byte (\(up.count) bytes)")
}
ok(riddleID12.map { Array($0[0..<($0.count - 2)]) } == enigmaID12, "zone channels frame of preset 1 = Enigma's bytes (count 0x21 = 33)")
ok(rom.count == 20 && rom[0]["name"] as? String == "GM Preset" && rom[19]["name"] as? String == "Undefined Bank B", "ROM bank: 20 presets, \"GM Preset\" ... \"Undefined Bank B\"")
let ctl33 = (rom[0]["controls"] as! [RiddleElement])[33]
ok(ctl33["program"] as? Int == 64, "ROM preset 1 control 33 (Z1 sustain) has a program field = key class (supports split 33)")

func same(_ a: RiddlePreset, _ b: RiddlePreset) -> Bool {
    for i in oz.dataIDs { let f = oz.field(i)!; if oz.values(of: a, for: f) != oz.values(of: b, for: f) { return false } }
    return true
}
var round = true
for (n, p) in rom.enumerated() {
    var q = oz.emptyPreset("x")
    for m in oz.frames(for: p, number: n + 1, device: 0x7F) {
        guard let d = RiddleSysex.parseDataFrame(m), let f = oz.field(d.id) else { round = false; continue }
        oz.store(d.values(nibble: f.nibble), for: f, into: &q)
    }
    if !same(p, q) { round = false }
}
ok(round, "all 20 ROM presets survive frames -> parse -> store (18 frames each)")

// ---- session against the simulated keyboard ----
var events: [String] = []
let kb = RiddleKeyboardSim(definition: oz, bank: rom)
let s = RiddleSession(definition: oz, link: kb, bank: [])
kb.host = s
s.onEvent = { e in if case .progress = e {} else { events.append("\(e)") } }
s.identify(at: 0)
ok(s.state == .ready && s.identity?.pid == 278, "identify: the keyboard answers, session ready")
kb.corruptNext = 1
s.download(at: 0)
ok(s.state == .ready && events.contains("downloadDone"), "download: 360 frames (20 presets x 18 IDs), done")
ok((0..<20).allSame { same(s.bank[$0], rom[$0]) }, "downloaded bank equals the keyboard's (ROM)")
ok(kb.received.contains { RiddleSysex.parseShortFrame($0)?.code == RiddleSysex.resend }, "a corrupted frame was answered with resend (7E) and resent")

var edited = s.bank[2]
var ctls = edited["controls"] as! [RiddleElement]; ctls[0]["MIDICC"] = 20; ctls[40]["program"] = 99; edited["controls"] = ctls
var zones = edited["zones"] as! [RiddleElement]; zones[1]["octave"] = -2; zones[2]["transpose"] = 7; edited["zones"] = zones
s.bank[2] = edited
s.upload([3], at: 0)
ok(s.state == .ready && events.contains("uploadDone") && same(kb.bank[2], edited), "upload preset 3 (CC, program, octave -2, transpose +7): the keyboard stores it")
let sentFrames = kb.received.compactMap { RiddleSysex.parseDataFrame($0) }
let allPreset3 = sentFrames.allSatisfy2 { $0.preset == 3 }    // closures outside && (Swift 4.1 SILGen crash on closures in autoclosures)
let sentIDs = sentFrames.map { $0.id }
ok(sentFrames.count == 18 && sentIDs == oz.dataIDs && allPreset3, "upload order: preset 3, IDs 2-19")

// ---- timing (E1 §5b) ----
final class Silent: RiddleLink { var sent: [[UInt8]] = []; func send(_ m: [UInt8]) { sent.append(m) } }
let quiet = Silent()
let t = RiddleSession(definition: oz, link: quiet, bank: [])
var notRecognised = false
t.onEvent = { e in if case .notRecognised = e { notRecognised = true } }
t.identify(at: 10); t.tick(10.9)
ok(quiet.sent.count == 1, "no identity retry before 1 s")
t.tick(11.1)
ok(quiet.sent.count == 2, "identity request re-sent once after 1 s")
t.tick(14.9); ok(!notRecognised, "still waiting before 5 s")
t.tick(15.1); ok(notRecognised && t.state == .idle, "not recognised after 5 s")

// ---- files (R-6, R-7) ----
let tmp = URL(fileURLWithPath: NSTemporaryDirectory()).appendingPathComponent("riddle-test-\(getpid())")
try? FileManager.default.createDirectory(at: tmp, withIntermediateDirectories: true, attributes: nil)
let romFile = oz.folder.appendingPathComponent("rom.xml")
let romBank = RiddleFiles.readEnigmaBank(romFile, for: oz)
ok(romBank?.presets.count == 20 && romBank?.name == "Ozonic Defaults", "reads an Enigma bank (rom.xml: \"Ozonic Defaults\")")
let bankURL = tmp.appendingPathComponent("bank.xml")
ok(RiddleFiles.writeEnigmaBank(RiddleFiles.Bank(name: "Test", presets: s.bank), for: oz, to: bankURL), "writes an Enigma bank")
let back = RiddleFiles.readEnigmaBank(bankURL, for: oz)
let backSame = back.map { b in (0..<20).allSame { same(b.presets[$0], s.bank[$0]) } } ?? false
ok(backSame, "Enigma bank round trip")
let syx = RiddleFiles.syx(s.bank, for: oz)
var fromSyx = (0..<20).map { oz.emptyPreset("P\($0 + 1)") }
let res = RiddleFiles.readSyx(syx, for: oz, into: &fromSyx)
let syxSame = (0..<20).allSame { same(fromSyx[$0], s.bank[$0]) }
ok(res.used == 360 && res.skipped == 0 && syxSame, ".syx round trip: 360 frames, \(syx.count) bytes")

// ---- library (plan RIDDLE_LIBRARY_PLAN_v1 L1; A7 E2-library.md) ----
ok(RiddleLibrary.parseControl("midicc=149 channel=127 msb=- lsb=1")! == ["MIDICC": 149, "channel": 127, "lsb": 1], "control string: MMC Stop, '-' = not set")
ok(RiddleLibrary.parseControl("midicc=CC# channel=Channel # program=Program # msb=MSB lsb=LSB") == nil, "control string: the 3D Chorus template is refused")
let enigmaLib = URL(fileURLWithPath: defsDir).deletingLastPathComponent().appendingPathComponent("Library")
let cat = RiddleCatalog()
cat.add(enigmaLib, source: .enigma)
let enigmaCount = cat.instruments.count
ok(enigmaCount == 98, "Enigma 1.2.2: 98 libraries read (V-Station after repair); got \(enigmaCount), skipped \(cat.skipped)")
ok(cat.skipped.sorted() == ["3D Chorus.ell", "MIDI CC toggle.ell"], "skipped: the 3D Chorus template and the empty MIDI CC toggle")
let paramCount = cat.instruments.reduce(0) { $0 + $1.parameters.count }
ok(paramCount == 3857, "parameters: 3,857 (plistlib survey, E2 §1); got \(paramCount)")
let sub = cat.instruments.first { $0.name == "Reason Subtractor" }
ok(sub?.vendor == "Reason" && sub?.uid == 104 && sub?.parameters.count == 80, "Reason Subtractor: vendor Reason, uid 104, 80 parameters")
let mmcOrNil = cat.instruments.first { $0.uid == 11 }
// without Enigma's libraries (public tree) the MMC checks use the same entry built here
let mmc = mmcOrNil ?? RiddleInstrument(uid: 11, name: "MMC messages", shortName: "MMC", vendor: "", category: "Enigma", priority: 320, source: .enigma,
                                       provenance: "", parameters: [RiddleParameter(name: "Stop", desc: "", fields: ["MIDICC": 149, "channel": 127, "lsb": 1],
                                       learn: false, group: "", role: "stop")], layout: [:], url: nil)
ok(mmc.parameters.first?.fields == ["MIDICC": 149, "channel": 127, "lsb": 1], "MMC library: Stop = 149, device 127, command 1")
let o = sub.map { $0.origin(5) } ?? 0
ok(o == 104 << 16 | 5 && cat.parameter(origin: o)?.1.name == sub?.parameters[5].name, "origin = uid << 16 | index, and back (FUN_0000fc6a)")

// supported sets and rows (definition's controller types)
ok(oz.supported(0).contains(144) && !oz.supported(0).contains(149) && oz.supported(41).contains(149) && oz.supported(41).contains(147),
   "slider: 0-144 (no MMC); button: up to 154 (MMC, notes)")
ok(oz.row("faders") == Array(0...8) && oz.row("knobs") == Array(9...16) && oz.row("joystick") == Array(17...20)
   && oz.row("transport") == Array(36...40) && oz.row("buttons") == Array(41...49), "rows: faders 0-8, knobs 9-16, joystick 17-20, transport 36-40, buttons 41-49")

// a learn instrument (no fixed CCs) and a fixed one
func par(_ n: String, _ f: [String: Int], learn: Bool = false) -> RiddleParameter {
    return RiddleParameter(name: n, desc: "", fields: f, learn: learn, group: "", role: n.lowercased())
}
let synth = RiddleInstrument(uid: 20001, name: "Test Synth", shortName: "Synth", vendor: "Test", category: "Synth", priority: 500, source: .riddle,
                             provenance: "learn", parameters: [par("Cutoff", [:], learn: true), par("Resonance", [:], learn: true), par("Drive", [:], learn: true)],
                             layout: ["knobs": ["cutoff", "resonance", "missing", "drive"]], url: nil)
let synth2 = RiddleInstrument(uid: 20002, name: "Other Synth", shortName: "Other", vendor: "Test", category: "Synth", priority: 500, source: .riddle,
                              provenance: "manual", parameters: [par("Cutoff", ["MIDICC": 74]), par("Drive", ["MIDICC": 70])], layout: [:], url: nil)
cat.add(synth); cat.add(synth2)
var sp = oz.emptyPreset("Setup")
ok(RiddleSetup.assign(synth, 0, to: 9, in: &sp, def: oz) && RiddleSetup.slots(sp).count == 1 && RiddleSetup.slots(sp)[0].channel == 1,
   "first instrument: slot 0 on channel 1")
let c9 = (sp["controls"] as! [RiddleElement])[9]
ok(c9["MIDICC"] as? Int == 14 && c9["channel"] as? Int == 1 && c9["origin"] as? Int == synth.origin(0) && c9["riddle slot"] as? Int == 0,
   "learn: first free pool CC (14), channel, origin, slot written")
RiddleSetup.assign(synth, 0, to: 0, in: &sp, def: oz)
ok((sp["controls"] as! [RiddleElement])[0]["MIDICC"] as? Int == 14, "the same learn parameter on a second control keeps its CC")
RiddleSetup.assign(synth, 1, to: 10, in: &sp, def: oz)
ok((sp["controls"] as! [RiddleElement])[10]["MIDICC"] as? Int == 15, "the next learn parameter takes the next free CC (15)")
ok(!RiddleSetup.assign(mmc, 0, to: 1, in: &sp, def: oz) && RiddleSetup.assign(mmc, 0, to: 36, in: &sp, def: oz),
   "MMC refused on a fader, accepted on transport A27 (supported cc)")
ok((sp["controls"] as! [RiddleElement])[36]["channel"] as? Int == 127, "MMC keeps its own channel (device ID 127)")
var lp = oz.emptyPreset("Layout")
let wrote = RiddleSetup.applyLayout(synth, row: "knobs", in: &lp, def: oz)
ok(wrote == [9, 10, 12], "layout onto the knobs: roles 1, 2, 4 written, the missing role skipped")
RiddleSetup.assign(synth2, 0, to: 11, in: &lp, def: oz)
ok(RiddleSetup.slots(lp).map { $0.channel } == [1, 2], "second instrument: its own slot on channel 2")
ok(RiddleSetup.conflicts(lp, def: oz).isEmpty, "no conflict: different channels")
RiddleSetup.setChannel(1, slot: 1, in: &lp, catalog: cat)
ok((lp["controls"] as! [RiddleElement])[11]["channel"] as? Int == 1, "slot channel change: its controls follow")
var cp = lp
RiddleSetup.assign(synth2, 1, to: 13, in: &cp, def: oz)               // CC70 on ch 1: fine
var clash = cp
var ce = clash["controls"] as! [RiddleElement]; ce[13]["MIDICC"] = 14; clash["controls"] = ce   // CC14 on ch 1 = synth's cutoff
ok(RiddleSetup.conflicts(clash, def: oz) == [9, 13], "conflict: two parameters on the same channel and CC are flagged")
ok(RiddleSetup.conflicts(oz.romBank()[0], def: oz).isEmpty, "the ROM's unlinked presets are not flagged")
RiddleSetup.replace(slot: 0, with: synth2, in: &lp, def: oz, catalog: cat)
let le = lp["controls"] as! [RiddleElement]
ok(le[9]["MIDICC"] as? Int == 74 && le[9]["origin"] as? Int == synth2.origin(0) && le[10].isEmpty && le[12]["MIDICC"] as? Int == 70,
   "swap the slot's instrument: cutoff -> cutoff (CC74), drive -> drive (CC70), resonance (missing) cleared")
RiddleSetup.linkZone(1, slot: 1, in: &lp)
ok((lp["zones"] as! [RiddleElement])[1]["channel"] as? Int == 1, "zone linked to a slot takes its channel")
var rp = lp
RiddleSetup.removeSlot(0, in: &rp)
let rpe = rp["controls"] as! [RiddleElement]
ok(RiddleSetup.slots(rp).count == 1 && rpe[9].isEmpty && rpe[11]["riddle slot"] as? Int == 0 && RiddleSetup.controls(ofSlot: 0, in: rp) == [11],
   "remove a slot: its controls Off, the next slot moves up")
let sf = oz.frames(for: lp, number: 1, device: 0x7F)
ok(sf.count == 18, "a setup still makes the 18 data frames (link keys are not sent)")

// L4: the learn sheet and its test messages (RiddleLearn); `sp` = Synth's learn cutoff on C1 and K1 (CC14), resonance on K2 (CC15), MMC Stop on A27
let sheet = RiddleLearn.rows(sp, def: oz, catalog: cat, learnOnly: true)
ok(sheet.map { $0.control } == [0, 9, 10] && !sheet.contains { !$0.learn || $0.instrument != "Synth" || $0.channel != 1 },
   "learn sheet: the three learn controls of the Synth slot, in definition order, channel 1")
ok(sheet.first.map { $0.bytes == [[0xB0, 14, 64], [0xB0, 14, 72], [0xB0, 14, 64]] && $0.parameter == "Cutoff" } ?? false,
   "send: CC 14 on channel 1, a small movement that ends at 64")
let wholeSheet = RiddleLearn.rows(sp, def: oz, catalog: cat, learnOnly: false)
ok(wholeSheet.map { $0.control } == [0, 9, 10, 36] && wholeSheet.last.map { !$0.learn && $0.bytes == [[0xF0, 0x7F, 0x7F, 0x06, 0x01, 0xF7]] } ?? false,
   "all controls: the MMC Stop button too, sent as F0 7F 7F 06 01 F7")
let cm: RiddleElement = ["MIDICC": 121, "channel": 3]
ok(RiddleLearn.messages(cm, channel: 3, def: oz).isEmpty, "channel-mode messages (reset all controllers ...) are never sent")
ok(RiddleLearn.messages(["MIDICC": 144], channel: 2, def: oz) == [[0xE1, 0, 0x40], [0xE1, 0, 0x48], [0xE1, 0, 0x40]], "pitch bend: around centre on channel 2")
ok(RiddleLearn.messages(["MIDICC": 147, "program": 60], channel: 10, def: oz) == [[0x99, 60, 100], [0x89, 60, 0]], "note: on and off (C3, channel 10)")
ok(RiddleLearn.shortLabel("Filter Envelope Amount") == "FltEnvAm" && RiddleLearn.shortLabel("Cutoff") == "Cut"
   && RiddleLearn.shortLabel("Master Volume") == "Mst Vol" && RiddleLearn.shortLabel("Drawbar 16'").count <= 8,
   "picture labels: abbreviated, at most 8 characters")
ok(RiddleLearn.shortLabel("Button 1", max: 6) == "Btn 1" && RiddleLearn.shortLabel("Joystick Right", max: 6) == "Joy R"
   && RiddleLearn.shortLabel("Brightness") == "Bright" && RiddleLearn.shortLabel("Oscillator Level 12", max: 6) == "OscL12",
   "picture labels: whole words only, a trailing number kept")
let libRoot = tmp.appendingPathComponent("UserLib")
let written = RiddleLibrary.write(synth, root: libRoot)
ok(written?.lastPathComponent == "Test Synth.ell" && written?.deletingLastPathComponent().lastPathComponent == "Test.ell", "a library is written as <Vendor>.ell/<Name>.ell")
let wdef = written.flatMap { NSDictionary(contentsOf: $0.appendingPathComponent("definition.xml")) as? [String: Any] }?["library"] as? [String: Any]
ok(wdef?["unique id"] as? Int == 20001 && (wdef?["controls"] as? [[String: Any]])?.first?["MIDICC"] as? Int == 255
   && Set(((wdef?["controls"] as? [[String: Any]])?.first ?? [:]).keys) == ["MIDICC", "name", "desc", "control", "Button"],
   "definition.xml: Enigma's control keys only; a learn entry is Off (255)")
let reread = RiddleLibrary.load(libRoot, source: .user).instruments.first
ok(reread?.parameters.count == 3 && reread?.parameters[0].learn == true && reread?.layout["knobs"]?.count == 4 && reread?.uid == 20001,
   "read back with riddle.xml merged: learn flags, layout, uid")

// ---- device list, descriptions, Enigma's parameter guess (A7 E3: Enigma's list view of preset 20) ----
let devLib = RiddleLibrary.deviceInstrument(oz)
ok(devLib?.parameters.count == 28 && devLib?.parameters.first?.name == "Pitch-Bend Sensitivity" && devLib?.parameters.first?.fields == ["MIDICC": 128],
   "device list (midicc.xml, empty msb= lsb=): 28 entries, first Pitch-Bend Sensitivity")
if let d = devLib { cat.add(d) }
ok(RiddleDescribe.note(48) == "C2" && RiddleDescribe.note(60) == "C3" && RiddleDescribe.note(84) == "C5", "note names as Enigma: 48 C2, 60 C3, 84 C5")
let r1 = (rom[0]["controls"] as! [RiddleElement])
ok(RiddleDescribe.message(r1[36], def: oz, names: [:]) == "MMC Rewind" && RiddleDescribe.message(r1[21], def: oz, names: [:]) == "Pitch Bend · Global ch",
   "describe: A27 = MMC Rewind, Z1 wheel = Pitch Bend on the global channel")
ok(RiddleDescribe.message(r1[33], def: oz, names: [64: "Sustain"]) == "CC 64 Sustain on/off 0/127 · Global ch", "describe: Z1 sustain = CC 64 on/off")
if enigmaCount > 0 {
    let r20 = (rom[19]["controls"] as! [RiddleElement])
    let guess = [0, 21, 24, 27, 30, 33].map { cat.parameterName(r20[$0], def: oz)?.name ?? "" }
    ok(guess == ["GM General Purpose Controller 4", "Pitch Bend", "GM Modulation", "Channel Pressure", "GM Expression", "MIDI CC Toggle"],
       "parameter guess = Enigma's list view (C1, Z1 wheels, strip, expression, sustain): \(guess)")
    ok(cat.parameterName(r20[1], def: oz) == nil, "C2 (CC 52): no library names it (blank in Enigma too)")
}
var linkedP = oz.emptyPreset("L"); RiddleSetup.assign(synth2, 0, to: 9, in: &linkedP, def: oz)
let ln = cat.parameterName((linkedP["controls"] as! [RiddleElement])[9], def: oz)
ok(ln?.name == "Other Cutoff" && ln?.linked == true, "a linked control is named by its origin")

// ---- banks (A7 E3 bank list) ----
let mem = RiddleBankStore(definition: oz, folder: nil)
ok(mem.banks.map { $0.name } == ["Factory", "My Bank"] && mem.banks[0].readOnly && !mem.banks[1].readOnly, "in memory: Factory (read only) + My Bank")
let dup = mem.duplicate(mem.banks[1])
ok(dup.name == "My Bank copy" && mem.banks.count == 3, "duplicate")
ok(mem.rename(dup, to: "Live") && !mem.rename(mem.banks[0], to: "X") && !mem.rename(dup, to: "my bank"), "rename: user banks only, no duplicate names")
let kbBank = mem.keyboardBank(rom)
ok(kbBank.kind == .keyboard && mem.banks[1] === kbBank, "Receive -> the Keyboard bank, listed after Factory")
let bankDir = tmp.appendingPathComponent("Banks")
let disk = RiddleBankStore(definition: oz, folder: bankDir)
var b1 = disk.banks[1]; b1.presets[0]["name"] = "Changed"; disk.save(b1)
_ = disk.add(name: "Second", presets: rom)
let disk2 = RiddleBankStore(definition: oz, folder: bankDir)
ok(disk2.banks.map { $0.name } == ["Factory", "My Bank", "Second"] && disk2.banks[1].presets[0]["name"] as? String == "Changed", "banks saved and read back")
ok(disk2.delete(disk2.banks[2]) && RiddleBankStore(definition: oz, folder: bankDir).banks.count == 2, "delete removes the file")
let plib = RiddlePresetLibrary(definition: oz, folder: tmp.appendingPathComponent("Presets"))
plib.save(rom[2]); plib.save(rom[2])
ok(plib.items.count == 2 && plib.items[0].name == "Reason Mixer", "preset library: saved twice (second file numbered)")

// the Factory bank as the emulated keyboard's memory (tools/ozemu): written next to the test binary
try? RiddleFiles.syx(rom, for: oz).write(to: URL(fileURLWithPath: CommandLine.arguments[0]).deletingLastPathComponent().appendingPathComponent("ozonic-factory.syx"))
// ---- Enigma's drag and drop on the document (A7 E3 §5: plain = swap, Option = copy, blocks, presets onto a bank, bank onto bank) ----
let dstore = RiddleBankStore(definition: oz, folder: nil)
let ddoc = RiddleDocument(definition: oz, store: dstore, catalog: cat, presetLibrary: RiddlePresetLibrary(definition: oz, folder: nil))
let n0 = ddoc.name(0), n1 = ddoc.name(1)
ddoc.dropPresets([0], from: ddoc.bankIndex, to: ddoc.bankIndex, at: 1, copy: false)
ok(ddoc.name(0) == n1 && ddoc.name(1) == n0, "preset drag in the same bank swaps")
ddoc.dropPresets([0], from: ddoc.bankIndex, to: ddoc.bankIndex, at: 5, copy: true)
ok(ddoc.name(5) == n1 && ddoc.name(0) == n1, "Option-drag copies")
ddoc.dropPresets([2, 3], from: 0, to: ddoc.bankIndex, at: 10, copy: false)
ok(ddoc.name(10) == (rom[2]["name"] as? String) && ddoc.name(11) == (rom[3]["name"] as? String), "two Factory presets dropped: copied as a block from the drop row")
ddoc.undo()
ok(ddoc.name(10) != (rom[2]["name"] as? String) || (rom[10]["name"] as? String) == (rom[2]["name"] as? String), "undo")
let c0 = ddoc.element(0, 0)["MIDICC"] as? Int, c1 = ddoc.element(0, 1)["MIDICC"] as? Int
ddoc.dropControls([0], fromPreset: 0, at: 1, in: 0, copy: false)
ok(ddoc.element(0, 1)["MIDICC"] as? Int == c0 && ddoc.element(0, 0)["MIDICC"] as? Int == c1, "control drag swaps two faders")
ddoc.dropControls([36], fromPreset: 0, at: 9, in: 0, copy: true)
ok(ddoc.element(0, 9)["MIDICC"] as? Int != 149, "an MMC button is not copied onto a knob (supported cc)")
let otherBank = dstore.add(name: "Other", presets: rom.map { _ in oz.emptyPreset("x") })
ddoc.dropBank(0, onto: dstore.index(of: otherBank)!)
ok(otherBank.presets[0]["name"] as? String == rom[0]["name"] as? String, "a bank dropped on another bank replaces its presets")
ddoc.select(bank: 0)
ok(ddoc.readOnly && !ddoc.mutate { _ in }, "the Factory bank refuses edits")

// ---- Riddle's libraries and the Starter bank (L3; tools/libraries/make-libraries.py) ----
let riddleLib = URL(fileURLWithPath: CommandLine.arguments.count > 2 ? CommandLine.arguments[2] : "Library")
let rcat = RiddleCatalog()
if let d = RiddleLibrary.deviceInstrument(oz) { rcat.add(d) }
rcat.add(riddleLib, source: .riddle)
let riddleCount = rcat.instruments.filter { $0.source == .riddle && $0.uid < 21000 }.count          // the catalog (21001+) is counted below
ok(riddleCount == 26 && rcat.skipped.isEmpty, "Riddle libraries: 26 read (\(riddleCount)), none skipped \(rcat.skipped)")
ok(rcat.instruments.filter { $0.source == .riddle && $0.uid < 21000 }.allSame { RiddleLibrary.riddleUIDs.contains($0.uid) && !$0.sources.isEmpty },
   "every Riddle library: uid in 20000-29999 and its sources")
// one ready-made preset per instrument (Riddle's libraries + the catalog)
let allCat = RiddleCatalog()
if let d = RiddleLibrary.deviceInstrument(oz) { allCat.add(d) }
allCat.add(riddleLib, source: .riddle)
let ips = RiddleStarter.instrumentPresets(def: oz, catalog: allCat)
let ipNames = ips.map { $0.preset["name"] as? String ?? "" }
// no ready-made preset from generic tables or tables that drive a host app (user, 2026-12-20); their commands are in Commands
let noPreset = allCat.instruments.filter { !$0.readyPreset }
ok(noPreset.map { $0.uid }.sorted() == [20013, 20030, 20047, 20050, 21045, 21049, 21050, 21054, 21071] && !noPreset.contains { ipNames.contains($0.name) },
   "no ready-made preset: \(noPreset.map { $0.name })")
let commands = allCat.instrument(20005)
ok(commands?.category == "DAW" && commands?.parameters.map { $0.role } == ["preset-prev", "preset-next", "page-prev", "page-next"]
   && commands?.parameters.allSame { $0.learn } == true && !ipNames.contains("Commands"), "Commands: previous / next preset and page, learned, no preset of its own")
ok(ips.count > 30 && ipNames.contains("Spitfire Audio") && ips.allSame { oz.frames(for: $0.preset, number: 1, device: 0x7F).count == 18 },
   "instrument presets: \(ips.count), one per instrument, all make their frames")
ok(ips.allSame { RiddleSetup.conflicts($0.preset, def: oz).isEmpty }, "instrument presets: no conflicting controls \(ips.filter { !RiddleSetup.conflicts($0.preset, def: oz).isEmpty }.map { $0.preset["name"] as? String ?? "" })")
// C9 = master volume whenever the instrument has one (user, 2026-12-15): instrument presets and Starter presets
func c9Ok(_ p: RiddlePreset, _ cat: RiddleCatalog) -> Bool {
    let e = (p["controls"] as! [RiddleElement])
    for s in RiddleSetup.slots(p) {
        guard let inst = cat.instrument(s.uid), !RiddleSetup.isOrgan(inst), let v = RiddleSetup.masterVolume(inst) else { continue }
        // the rule is for the instrument that owns the faders (in a layer the other instrument's level may sit on a knob to balance)
        let slotIndex = RiddleSetup.slots(p).index { $0.uid == s.uid }
        if !oz.row("faders").contains(where: { (e[$0]["riddle slot"] as? Int) == slotIndex }) { continue }
        let placed = e.indices.filter { (e[$0]["origin"] as? Int) == inst.origin(v) }
        if !placed.isEmpty && !placed.contains(8) { return false }
    }
    return true
}
ok(ips.allSame { c9Ok($0.preset, allCat) }, "instrument presets: master volume on C9 \(ips.filter { !c9Ok($0.preset, allCat) }.map { $0.preset["name"] as? String ?? "" })")
// organs: the nine faders are drawbars, the volume is on the last knob (user, 2026-12-15)
if let vb = ips.first(where: { $0.preset["name"] as? String == "VB3-II" })?.preset, let last = oz.row("knobs").last {
    let e = vb["controls"] as! [RiddleElement]
    let names = oz.row("faders").map { allCat.parameterName(e[$0], def: oz)?.name ?? "" }
    ok(names.allSame { $0.lowercased().contains("drawbar") } && (e[last]["MIDICC"] as? Int) == 7,
       "VB3-II: C1-C9 drawbars \(names), volume CC7 on the last knob")
}
if let mv = ips.first(where: { $0.preset["name"] as? String == "Mini V" })?.preset {
    ok(((mv["controls"] as! [RiddleElement])[8]["MIDICC"] as? Int) == 7, "Mini V: C9 = Volume CC7")
}
// the joystick carries only XY parameters, and nothing it carries sits on another control (user, 2026-12-15)
func joystickOk(_ p: RiddlePreset, _ cat: RiddleCatalog, xyOnly: Bool) -> Bool {
    let e = (p["controls"] as! [RiddleElement])
    for j in oz.row("joystick") {
        guard let o = e[j]["origin"] as? Int, let (_, par) = cat.parameter(origin: o) else { continue }
        if xyOnly && RiddleAutoLayout.axis(par) == nil { return false }
        if e.indices.contains(where: { $0 != j && !oz.row("joystick").contains($0) && (e[$0]["origin"] as? Int) == o }) { return false }
    }
    return true
}
ok(ips.allSame { joystickOk($0.preset, allCat, xyOnly: true) }, "instrument presets: joystick = XY parameters only, not repeated elsewhere")
// wheels audit (user, 2026-12-15): pitch bend only on the pitch wheels; the mod wheel's CC1 / modulation only on the mod wheels; the wheels
// carry nothing else. Returns "preset: control = what" for every misplacement.
func wheelProblems(_ p: RiddlePreset, _ cat: RiddleCatalog) -> [String] {
    var out: [String] = []
    let e = (p["controls"] as! [RiddleElement]), name = p["name"] as? String ?? ""
    for (i, el) in e.enumerated() {
        let c = oz.controls[i].name, m = el["MIDICC"] as? Int ?? 255
        let par = (el["origin"] as? Int).flatMap { cat.parameter(origin: $0) }?.1
        let isPB = m == 144, isMod = m != 144 && m != 131 && ((m == 1 && el["origin"] != nil && par?.role != "dynamics") || par?.role == "modulation")
        let label = par?.name ?? "message \(m)"
        let ownChannel = par?.fields["channel"] != nil                 // Mackie Control: fader n = pitch bend on channel n, by protocol
        if isPB && !ownChannel && !c.hasSuffix("Pitch Bend") { out.append("\(name): \(c) = \(label) (pitch bend off the pitch wheel)") }
        if isMod && !c.hasSuffix("Modulation") { out.append("\(name): \(c) = \(label) (mod wheel off the mod wheel)") }
        if c.hasSuffix("Pitch Bend") && m != 144 && m != 255 { out.append("\(name): \(c) = \(label) (not pitch bend on the pitch wheel)") }
        if c.hasSuffix("Modulation") && (m == 144 || m == 131) { out.append("\(name): \(c) = \(label) (bend / pressure on the mod wheel)") }
    }
    return out
}
var wheelIssues: [String] = []
for ip in ips { wheelIssues += wheelProblems(ip.preset, allCat) }
if let sp = RiddleStarter.build(riddleLib.appendingPathComponent("Starter.plist"), def: oz, catalog: allCat) { for p in sp.presets { wheelIssues += wheelProblems(p, allCat) } }
if ProcessInfo.processInfo.environment["RIDDLE_WHEELS"] != nil { wheelIssues.forEach { print("   " + $0) } }
ok(wheelIssues.isEmpty, "wheels: pitch bend and mod wheel only on their wheels (\(wheelIssues.count) misplaced)")
if let names = ProcessInfo.processInfo.environment["RIDDLE_DUMP"] {     // placement review: RIDDLE_DUMP="Mini V,Spitfire Audio" make test
    for ip in ips where names.split(separator: ",").contains(where: { String($0) == ip.preset["name"] as? String }) {
        print("== \(ip.preset["name"] as? String ?? "")")
        for (i, e) in (ip.preset["controls"] as! [RiddleElement]).enumerated() where e["origin"] != nil {
            if let (inst, par) = allCat.parameter(origin: e["origin"] as! Int) {
                print("   \(oz.controls[i].name.padding(toLength: 22, withPad: " ", startingAt: 0)) \(par.name.padding(toLength: 34, withPad: " ", startingAt: 0)) \(RiddleDescribe.message(e, def: oz, names: [:]))  [\(inst.shortName)]")
            }
        }
    }
}
if let sp = ips.first(where: { $0.preset["name"] as? String == "Spitfire Audio" })?.preset {
    let c1 = (sp["controls"] as! [RiddleElement])[0], mod = (sp["controls"] as! [RiddleElement])[oz.controls.index { $0.name == "Z1 Modulation" }!]
    ok(c1["MIDICC"] as? Int == 1 && mod["MIDICC"] as? Int == 1 && (sp["controls"] as! [RiddleElement])[39]["MIDICC"] as? Int == 149,
       "Spitfire preset: C1 dynamics CC1, mod wheel dynamics CC1, A30 MMC")
}

// the researched catalog (tools/libraries/import-catalog.py; user's 100-instrument list): Enigma's layout + riddle.xml
let ccat = RiddleLibrary.load(riddleLib.appendingPathComponent("Catalog"), source: .riddle)
ok(!ccat.instruments.isEmpty && ccat.skipped.isEmpty && ccat.instruments.allSame { (21001...21100).contains($0.uid) },
   "catalog: \(ccat.instruments.count) products read, uids 21001-21100, none skipped")
if let cfx = ccat.instruments.first(where: { $0.uid == 21008 }) {
    ok(cfx.parameters.contains { $0.role == "sustain-pedal" && !$0.learn }, "catalog: Garritan CFX has a fixed sustain pedal (manual)")
}
let st = RiddleStarter.build(riddleLib.appendingPathComponent("Starter.plist"), def: oz, catalog: rcat)
ok(st?.presets.count == 20, "Starter: 20 presets")
if let sp = st?.presets {
    let conflicted = sp.indices.filter { !RiddleSetup.conflicts(sp[$0], def: oz).isEmpty }
    ok(sp.allSame { c9Ok($0, rcat) }, "Starter: master volume on C9 where faders carry an instrument with one \(sp.filter { !c9Ok($0, rcat) }.map { $0["name"] as? String ?? "" })")
    ok(sp.allSame { joystickOk($0, rcat, xyOnly: false) }, "Starter: nothing on the joystick is repeated on another control")
    ok(conflicted.isEmpty, "Starter: no conflicting controls in any preset \(conflicted.map { sp[$0]["name"] as? String ?? "" })")
    ok(sp.allSame { oz.frames(for: $0, number: 1, device: 0x7F).count == 18 }, "Starter: every preset makes its 18 frames")
    func el(_ p: Int, _ name: String) -> RiddleElement { return (sp[p]["controls"] as! [RiddleElement])[oz.controls.index { $0.name == name }!] }
    if let want = ProcessInfo.processInfo.environment["RIDDLE_STARTER_DUMP"], let pi = sp.index(where: { ($0["name"] as? String) == want }) {
        print("== \(want)")
        for (i, e) in (sp[pi]["controls"] as! [RiddleElement]).enumerated() where e["origin"] != nil {
            if let (inst, par) = rcat.parameter(origin: e["origin"] as! Int) {
                print("   \(oz.controls[i].name.padding(toLength: 20, withPad: " ", startingAt: 0)) \(par.name.padding(toLength: 30, withPad: " ", startingAt: 0)) \(RiddleDescribe.message(e, def: oz, names: [:]))  [\(inst.shortName)]")
            }
        }
    }
    ok((sp[0]["name"] as? String) == "Grand Piano · CFX" && el(0, "Z1 Sustain")["program"] as? Int == 64 && el(0, "C32")["program"] as? Int == 66,
       "Grand Piano · CFX: sustain on the pedal, sostenuto on C32 (Garritan's table)")
    ok(el(0, "A30")["MIDICC"] as? Int == 149 && el(0, "A30")["lsb"] as? Int == 2, "A30 = MMC Play")
    ok(el(18, "C1")["MIDICC"] as? Int == 144 && el(18, "C1")["channel"] as? Int == 1 && el(18, "C9")["channel"] as? Int == 9 && el(18, "A30")["program"] as? Int == 94,
       "DAW Mixer: faders = pitch bend ch 1-8 + master 9, A30 = note 94 (Mackie Play)")
    ok(el(17, "C32")["MIDICC"] as? Int == 147 && el(17, "C32")["program"] as? Int == 36 && el(17, "C32")["channel"] as? Int == 10, "Beat: C32 = kick, note 36 on channel 10")
    ok(el(10, "C1")["MIDICC"] as? Int == 1 && el(10, "C3")["MIDICC"] as? Int == 21 && el(10, "Z1 Modulation")["MIDICC"] as? Int == 1,
       "Strings · Spitfire: C1 dynamics CC1, C3 vibrato CC21, mod wheel dynamics")
    let z = sp[14]["zones"] as! [RiddleElement]
    ok(z[0]["note high"] as? Int == 59 && z[0]["octave"] as? Int == -1 && z[1]["note low"] as? Int == 60 && z[1]["channel"] as? Int == 2
       && el(14, "Z2 Sustain")["channel"] as? Int == 2 && el(14, "Z2 Sustain")["program"] as? Int == 64,
       "Split: bass 48-59 octave -1 on ch 1, piano 60-84 on ch 2 with its sustain on zone 2's pedal")
}

try? FileManager.default.removeItem(at: tmp)
print(fails == 0 ? "ALL PASS (\(checks) checks)" : "\(fails) FAILED of \(checks)")
exit(fails == 0 ? 0 : 1)

