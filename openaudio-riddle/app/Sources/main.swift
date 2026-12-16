// OpenAudio Riddle -- app entry point. Arguments:
//   --demo               a simulated Ozonic (RiddleKeyboardSim) instead of CoreMIDI; banks in memory only
//   --definitions DIR    the Enigma Definitions folder (development; the app bundles Ozonic.eld in Resources/Definitions)
//   --library DIR        Enigma's Library folder (development; the app bundles it in Resources/Library/Enigma)
//   --classic / --improved, --list   start in that layout / in the list view
//   --snapshot DIR       write the window as PNGs (both layouts, list, zones, global, editor) and quit
//   --probe DIR          volunteer run (plan BUILD_OZONIC_PLAN_v3 V-1): list the MIDI candidates, identify the keyboard, Receive its 20 presets
//                        (never Send), write probe.txt (identity, every received message in hex), received.xml and received.syx, quit
import AppKit

final class AppDelegate: NSObject, NSApplicationDelegate {
    private var controller: RiddleWindowController?
    private var session: RiddleSession?
    private var midi: RiddleMIDI?
    private var sim: RiddleKeyboardSim?
    private var timer: Timer?
    private var probeDir: URL?
    private var probeLog: [String] = []
    private let probeStart = CFAbsoluteTimeGetCurrent()
    private let args = CommandLine.arguments
    private var definition: RiddleDefinition!

    private func value(after flag: String) -> String? {
        guard let i = args.index(of: flag), i + 1 < args.count else { return nil }
        return args[i + 1]
    }

    /// The Ozonic definition: --definitions, the app's Resources, an installed Enigma 1.2.2, or a folder the user chooses
    private func loadDefinition() -> RiddleDefinition? {
        var dirs: [URL] = []
        if let d = value(after: "--definitions") { dirs.append(URL(fileURLWithPath: d)) }
        if let r = Bundle.main.resourceURL { dirs.append(r.appendingPathComponent("Definitions")) }
        dirs.append(URL(fileURLWithPath: "/Applications/Enigma.app/Contents/Resources/Definitions"))
        for d in dirs { if let def = RiddleDefinition(folder: d.appendingPathComponent("Ozonic.eld")) { return def } }
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true; panel.canChooseFiles = false; panel.message = "Enigma Definitions folder"
        guard panel.runModal() == .OK, let u = panel.url else { return nil }
        return RiddleDefinition(folder: u.appendingPathComponent("Ozonic.eld")) ?? RiddleDefinition(folder: u)
    }

    private var support: URL {
        let base = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0].appendingPathComponent("OpenAudio Riddle")
        try? FileManager.default.createDirectory(at: base, withIntermediateDirectories: true, attributes: nil)
        return base
    }

    /// The device's own list, Enigma's libraries (bundled, --library or an installed Enigma), Riddle's, the user's
    private func catalog(_ def: RiddleDefinition, demo: Bool) -> RiddleCatalog {
        let cat = RiddleCatalog()
        if let d = RiddleLibrary.deviceInstrument(def) { cat.add(d) }
        let fm = FileManager.default
        var enigma: [URL] = []
        if let d = value(after: "--library") { enigma.append(URL(fileURLWithPath: d)) }
        if let r = Bundle.main.resourceURL { enigma.append(r.appendingPathComponent("Library/Enigma")) }
        enigma.append(def.folder.deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("Library"))
        enigma.append(URL(fileURLWithPath: "/Applications/Enigma.app/Contents/Resources/Library"))
        if let e = enigma.first(where: { fm.fileExists(atPath: $0.path) }) { cat.add(e, source: .enigma) }
        if let r = Bundle.main.resourceURL { cat.add(r.appendingPathComponent("Library/Riddle"), source: .riddle) }
        if !demo { cat.add(support.appendingPathComponent("Library"), source: .user) }
        return cat
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        // the Dock icon from the bundle itself: LaunchServices keeps the icon it cached for a path, so a rebuilt copy could show the old one
        if let u = Bundle.main.url(forResource: "Riddle", withExtension: "icns"), let i = NSImage(contentsOf: u) { NSApp.applicationIconImage = i }
        guard let def = loadDefinition() else { NSApp.terminate(nil); return }
        definition = def
        let demo = args.contains("--demo")
        let cat = catalog(def, demo: demo)
        let starter = Bundle.main.resourceURL.flatMap { RiddleStarter.build($0.appendingPathComponent("Library/Riddle/Starter.plist"), def: def, catalog: cat) }
        let store = RiddleBankStore(definition: def, folder: demo ? nil : support.appendingPathComponent("Banks"),
                                    legacy: demo ? nil : support.appendingPathComponent("Current bank.xml"), starter: starter)
        let lib = RiddlePresetLibrary(definition: def, folder: demo ? nil : support.appendingPathComponent("Presets"))
        let defaults = UserDefaults.standard
        let doc = RiddleDocument(definition: def, store: store, catalog: cat, presetLibrary: lib,
                                 bank: demo ? nil : defaults.string(forKey: "bank"))
        doc.instrumentPresets = RiddleStarter.instrumentPresets(def: def, catalog: cat)
        let c = RiddleWindowController(doc: doc)
        controller = c
        // Improved unless the user chose Classic (user, 2026-12-15: Improved is the default)
        let saved: RiddleWindowController.Layout = defaults.object(forKey: "layout") == nil ? .improved
            : (RiddleWindowController.Layout(rawValue: defaults.integer(forKey: "layout")) ?? .improved)
        let layout: RiddleWindowController.Layout = args.contains("--classic") ? .classic : (args.contains("--improved") ? .improved : saved)
        c.setLayout(layout)
        c.listMode = args.contains("--list") || (!demo && defaults.bool(forKey: "list"))
        c.picture.showBadges = defaults.bool(forKey: "badges")
        c.libraryVisible = !defaults.bool(forKey: "libraryHidden")
        c.onReceive = { [weak self] in self?.receive() }
        c.onSend = { [weak self] all in self?.send(all: all) }
        c.onFind = { [weak self] in self?.findKeyboard() }
        buildMenu()
        c.window.makeKeyAndOrderFront(nil)
        c.window.makeFirstResponder(nil)   // the preset name is not edited until clicked
        NSApp.activate(ignoringOtherApps: true)
        if let dir = value(after: "--probe") { startProbe(dir, demo: demo) }       // armed before the keyboard link: the demo answers at once
        if demo { startDemo(doc) } else { startMIDI(doc) }
        timer = Timer.scheduledTimer(withTimeInterval: 0.1, repeats: true) { [weak self] _ in self?.session?.tick(CFAbsoluteTimeGetCurrent()) }
        if let dir = value(after: "--snapshot") { DispatchQueue.main.asyncAfter(deadline: .now() + 0.6) { self.snapshots(dir) } }
    }

    func applicationWillTerminate(_ notification: Notification) { controller?.doc.flush() }
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { return true }

    // MARK: keyboard

    private func makeSession(_ doc: RiddleDocument, link: RiddleLink) -> RiddleSession {
        let s = RiddleSession(definition: doc.definition, link: link, bank: doc.bank)
        s.onEvent = { [weak self] e in self?.event(e) }
        session = s
        return s
    }

    private func startDemo(_ doc: RiddleDocument) {
        let k = RiddleKeyboardSim(definition: doc.definition, bank: doc.definition.romBank())
        let s = makeSession(doc, link: k)
        k.host = s; sim = k
        s.identify(at: CFAbsoluteTimeGetCurrent())
    }

    private func startMIDI(_ doc: RiddleDocument) {
        guard let m = RiddleMIDI() else { controller?.setStatus("MIDI unavailable", color: Theme.red); return }
        midi = m
        let s = makeSession(doc, link: m)
        m.onMessage = { [weak self, weak s] msg in
            if self?.probeDir != nil { self?.plog("< " + msg.map { String(format: "%02X", $0) }.joined(separator: " ")) }
            s?.receive(msg, at: CFAbsoluteTimeGetCurrent())
        }
        m.onSetupChanged = { [weak self] in if self?.session?.identity == nil { self?.findKeyboard() } }
        _ = s
        findKeyboard()
    }

    /// Enigma's Refresh Device List (⌘R): Riddle knows one keyboard, so it looks for the Ozonic again on every MIDI device
    @objc func findKeyboard() {
        guard let m = midi, let s = session else { return }
        controller?.setStatus("Not found", color: Theme.text3); controller?.setTransfer(enabled: false)
        m.probe(vid: definition.vid, pid: definition.pid) { [weak self, weak s] e, _ in
            m.use(e)
            s?.identify(at: CFAbsoluteTimeGetCurrent())
            self?.controller?.setStatus(e.name)
        }
    }

    // MARK: volunteer probe (--probe DIR): read-only, nothing is sent to the keyboard but the identity request and the download request

    private func plog(_ line: String) { probeLog.append(String(format: "%7.3f ", CFAbsoluteTimeGetCurrent() - probeStart) + line) }

    private func startProbe(_ dir: String, demo: Bool) {
        let u = URL(fileURLWithPath: dir)
        try? FileManager.default.createDirectory(at: u, withIntermediateDirectories: true, attributes: nil)
        probeDir = u
        let info = Bundle.main.infoDictionary
        plog("OpenAudio Riddle \(info?["CFBundleShortVersionString"] as? String ?? "?"), definition \(definition.name) VID \(definition.vid) PID \(definition.pid)")
        plog("macOS " + ProcessInfo.processInfo.operatingSystemVersionString)
        if !demo { for e in RiddleMIDI.candidates() { plog("candidate: \(e.name)") } }
        // the keyboard answers within seconds; give the 20-preset download a generous margin
        DispatchQueue.main.asyncAfter(deadline: .now() + 30) { [weak self] in if self?.session?.identity == nil { self?.finishProbe("NOT FOUND: no MIDI device answered the identity request in 30 s") } }
        DispatchQueue.main.asyncAfter(deadline: .now() + 150) { [weak self] in self?.finishProbe("TIMEOUT: the download did not finish in 150 s") }
    }

    private func finishProbe(_ result: String) {
        guard let dir = probeDir else { return }
        probeDir = nil
        plog("RESULT: " + result)
        try? (probeLog.joined(separator: "\n") + "\n").write(to: dir.appendingPathComponent("probe.txt"), atomically: true, encoding: .utf8)
        NSApp.terminate(nil)
    }

    private func probeEvent(_ e: RiddleSession.Event) {
        guard let dir = probeDir else { return }
        switch e {
        case .identified(let id):
            plog("identified: \(midi?.current?.name ?? "demo") device 0x\(String(format: "%02X", id.deviceID)) VID \(id.vid) PID \(id.pid) version \(id.version)")
            plog("download requested")
            receive()
        case .notRecognised: plog("identity: no answer from the chosen port")
        case .progress(let done, let total): if done == total || done % 60 == 0 { plog("progress \(done) / \(total)") }
        case .downloadDone:
            let b = session?.bank ?? []
            _ = RiddleFiles.writeEnigmaBank(RiddleFiles.Bank(name: "Received", presets: b), for: definition, to: dir.appendingPathComponent("received.xml"))
            try? RiddleFiles.syx(b, for: definition).write(to: dir.appendingPathComponent("received.syx"))
            finishProbe("OK: \(b.count) presets received")
        case .uploadDone: break
        case .aborted(let why): finishProbe("ABORTED: " + why)
        }
    }

    private func event(_ e: RiddleSession.Event) {
        if probeDir != nil { probeEvent(e); return }
        guard let c = controller else { return }
        switch e {
        case .identified: c.setStatus(midi?.current?.name ?? "\(definition.name) (demo)", color: Theme.green); c.setTransfer(enabled: true)
        case .notRecognised: c.setStatus("Not found", color: Theme.text3); c.setTransfer(enabled: false)
        case .progress(let done, let total): c.setStatus("\(done) / \(total)")
        case .downloadDone:
            if let b = session?.bank { c.doc.received(b) }
            c.setStatus("Received", color: Theme.green); c.setTransfer(enabled: true)
        case .uploadDone: c.setStatus("Sent", color: Theme.green); c.setTransfer(enabled: true)
        case .aborted(let why): c.setStatus(why, color: Theme.red); session?.reset(); c.setTransfer(enabled: true)
        }
    }

    @objc func receive() {
        guard let s = session, s.state == .ready else { return }
        controller?.setTransfer(enabled: false)
        s.download(at: CFAbsoluteTimeGetCurrent())
    }

    func send(all: Bool) {
        guard let s = session, s.state == .ready, let c = controller else { return }
        s.bank = c.doc.bank
        c.setTransfer(enabled: false)
        s.upload(all ? Array(1...c.doc.bank.count) : [c.selectedPreset + 1], at: CFAbsoluteTimeGetCurrent())
    }
    @objc func sendPreset() { send(all: false) }
    @objc func sendAll() { send(all: true) }
    @objc func abortTransfer() { session?.abort() }

    // MARK: menus (Enigma's commands and keys where it has them, A7 E3)

    private func item(_ title: String, _ action: Selector, _ key: String = "", mods: NSEvent.ModifierFlags = .command, target: AnyObject? = nil) -> NSMenuItem {
        let i = NSMenuItem(title: title, action: action, keyEquivalent: key)
        i.keyEquivalentModifierMask = mods
        i.target = target ?? self
        return i
    }

    private func buildMenu() {
        guard let c = controller else { return }
        let main = NSMenu()
        func add(_ title: String, _ items: [NSMenuItem]) {
            let top = NSMenuItem(); main.addItem(top)
            let m = NSMenu(title: title); items.forEach { m.addItem($0) }; top.submenu = m
        }
        add("OpenAudio Riddle", [item("About OpenAudio Riddle", #selector(NSApplication.orderFrontStandardAboutPanel(_:)), target: NSApp), .separator(),
                                 item("Quit OpenAudio Riddle", #selector(NSApplication.terminate(_:)), "q", target: NSApp)])
        add("File", [item("New Bank", #selector(RiddleWindowController.newBank), "n", target: c),
                     item("Duplicate Bank", #selector(RiddleWindowController.duplicateBank), "d", target: c),
                     item("Rename Bank…", #selector(RiddleWindowController.renameBank), target: c),
                     item("Delete Bank…", #selector(RiddleWindowController.deleteBank), target: c), .separator(),
                     item("Import Bank…", #selector(RiddleWindowController.importBank), "o", target: c),
                     item("Export Bank…", #selector(RiddleWindowController.exportBank), "e", mods: [.command, .shift], target: c),
                     item("Export SysEx…", #selector(RiddleWindowController.exportSyx), "e", target: c), .separator(),
                     item("Save Preset to Library", #selector(RiddleWindowController.savePresetToLibrary), "s", target: c)])
        let edit = NSMenu(title: "Edit"), editTop = NSMenuItem(); main.addItem(editTop)
        edit.addItem(item("Undo", #selector(RiddleWindowController.undo), "z", target: c))
        edit.addItem(item("Redo", #selector(RiddleWindowController.redo), "z", mods: [.command, .shift], target: c))
        edit.addItem(.separator())
        for (t, s, k) in [("Cut", #selector(NSText.cut(_:)), "x"), ("Copy", #selector(NSText.copy(_:)), "c"), ("Paste", #selector(NSText.paste(_:)), "v"),
                          ("Select All", #selector(NSText.selectAll(_:)), "a")] { edit.addItem(NSMenuItem(title: t, action: s, keyEquivalent: k)) }
        edit.addItem(.separator())
        edit.addItem(item("Copy Preset", #selector(RiddleWindowController.copyPreset), "c", mods: [.command, .option], target: c))
        edit.addItem(item("Paste Preset", #selector(RiddleWindowController.pastePreset), "v", mods: [.command, .option], target: c))
        edit.addItem(item("Clear Control", #selector(RiddleWindowController.clearControl), "\u{8}", target: c))
        editTop.submenu = edit
        add("Keyboard", [item("Receive All", #selector(receive), "r", mods: [.command, .shift]), item("Send Preset", #selector(sendPreset), "u"),
                         item("Send All", #selector(sendAll), "u", mods: [.command, .shift]), item("Abort Current Transfer", #selector(abortTransfer), "."),
                         .separator(), item("Find Keyboard", #selector(findKeyboard), "r")])
        add("View", [item("Classic Layout", #selector(RiddleWindowController.classicLayout), "1", target: c),
                     item("Improved Layout", #selector(RiddleWindowController.improvedLayout), "2", target: c), .separator(),
                     item("Picture / List", #selector(RiddleWindowController.toggleList), "b", target: c),
                     item("Show CC on Picture", #selector(RiddleWindowController.toggleBadges), "t", target: c),
                     item("Show Library", #selector(RiddleWindowController.toggleLibrary), "l", target: c),
                     item("Show Editor", #selector(toggleEditor), "i")])
        NSApp.mainMenu = main
    }
    @objc func toggleEditor() { controller?.toggleEditor() }

    // MARK: snapshots (layout check without a keyboard)

    private func snapshots(_ dir: String) {
        guard let c = controller else { return }
        try? FileManager.default.createDirectory(atPath: dir, withIntermediateDirectories: true, attributes: nil)
        func save(_ v: NSView, _ name: String) {
            RunLoop.current.run(until: Date(timeIntervalSinceNow: 0.4))
            guard let rep = v.bitmapImageRepForCachingDisplay(in: v.bounds) else { return }
            v.cacheDisplay(in: v.bounds, to: rep)
            try? rep.representation(using: .png, properties: [:])?.write(to: URL(fileURLWithPath: "\(dir)/\(name).png"))
        }
        func shot(_ name: String) { if let v = c.window.contentView { save(v, name) } }
        InfoHub.shared.hover = nil
        c.setLayout(.classic); c.listMode = false; c.selectControl(9); shot("classic-picture")
        c.picture.showBadges = true; c.refresh(); shot("classic-badges"); c.picture.showBadges = false
        c.listMode = true; shot("classic-list"); c.listMode = false
        c.toggleEditor(); if let v = c.editorPanel.panel.contentView { save(v, "classic-editor") }; c.toggleEditor()
        c.setLayout(.improved); c.selectControl(9); shot("improved-picture")
        c.pages.selected = 1; c.layout(); c.refresh(); shot("improved-zones")
        c.pages.selected = 2; c.layout(); c.refresh(); shot("improved-global")
        c.pages.selected = 0; c.layout(); c.libraryPanel.tabs.selected = 1; c.libraryPanel.setFrameSize(c.libraryPanel.frame.size); shot("improved-presets")
        c.libraryPanel.tabs.selected = 0; c.libraryPanel.setFrameSize(c.libraryPanel.frame.size)
        c.listMode = true; shot("improved-list")
        NSApp.terminate(nil)
    }
}

let app = NSApplication.shared
let delegate = AppDelegate()
app.delegate = delegate
app.setActivationPolicy(.regular)
app.run()
