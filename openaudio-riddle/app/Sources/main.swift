// OpenAudio Riddle -- app entry point.
import AppKit

final class AppDelegate: NSObject, NSApplicationDelegate {
    private var controller: RiddleWindowController?
    private var session: RiddleSession?
    private var midi: RiddleMIDI?
    private var virtualSource: RiddleVirtualSource?          // "OpenAudio Riddle", the learn sheet's output (L4)
    private var timer: Timer?
    private var definition: RiddleDefinition!

    /// The Ozonic definition: the app's Resources, an installed Enigma 1.2.2, or a folder the user chooses
    private func loadDefinition() -> RiddleDefinition? {
        var dirs: [URL] = []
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

    /// The device's own list, Enigma's libraries (bundled or an installed Enigma), Riddle's, the user's
    private func catalog(_ def: RiddleDefinition) -> RiddleCatalog {
        let cat = RiddleCatalog()
        if let d = RiddleLibrary.deviceInstrument(def) { cat.add(d) }
        let fm = FileManager.default
        var enigma: [URL] = []
        if let r = Bundle.main.resourceURL { enigma.append(r.appendingPathComponent("Library/Enigma")) }
        enigma.append(def.folder.deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("Library"))
        enigma.append(URL(fileURLWithPath: "/Applications/Enigma.app/Contents/Resources/Library"))
        if let e = enigma.first(where: { fm.fileExists(atPath: $0.path) }) { cat.add(e, source: .enigma) }
        if let r = Bundle.main.resourceURL { cat.add(r.appendingPathComponent("Library/Riddle"), source: .riddle) }
        cat.add(support.appendingPathComponent("Library"), source: .user)
        return cat
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        // the Dock icon from the bundle itself: LaunchServices keeps the icon it cached for a path, so a rebuilt copy could show the old one
        if let u = Bundle.main.url(forResource: "Riddle", withExtension: "icns"), let i = NSImage(contentsOf: u) { NSApp.applicationIconImage = i }
        guard let def = loadDefinition() else { NSApp.terminate(nil); return }
        definition = def
        let cat = catalog(def)
        let starter = Bundle.main.resourceURL.flatMap { RiddleStarter.build($0.appendingPathComponent("Library/Riddle/Starter.plist"), def: def, catalog: cat) }
        let store = RiddleBankStore(definition: def, folder: support.appendingPathComponent("Banks"),
                                    legacy: support.appendingPathComponent("Current bank.xml"), starter: starter)
        let lib = RiddlePresetLibrary(definition: def, folder: support.appendingPathComponent("Presets"))
        let defaults = UserDefaults.standard
        let doc = RiddleDocument(definition: def, store: store, catalog: cat, presetLibrary: lib,
                                 bank: defaults.string(forKey: "bank"))
        doc.instrumentPresets = RiddleStarter.instrumentPresets(def: def, catalog: cat)
        let c = RiddleWindowController(doc: doc)
        controller = c
        // Improved unless the user chose Classic (user, 2026-12-15: Improved is the default)
        let saved: RiddleWindowController.Layout = defaults.object(forKey: "layout") == nil ? .improved
            : (RiddleWindowController.Layout(rawValue: defaults.integer(forKey: "layout")) ?? .improved)
        c.setLayout(saved)
        c.listMode = defaults.bool(forKey: "list")
        c.picture.showBadges = defaults.bool(forKey: "badges")
        c.badgeNames = defaults.bool(forKey: "badgeNames")
        virtualSource = RiddleVirtualSource()
        c.learnSheet = LearnSheetPanel(doc: doc, source: virtualSource)
        c.libraryVisible = !defaults.bool(forKey: "libraryHidden")
        c.onReceive = { [weak self] in self?.receive() }
        c.onSend = { [weak self] all in self?.send(all: all) }
        c.onFind = { [weak self] in self?.findKeyboard() }
        buildMenu()
        c.window.makeKeyAndOrderFront(nil)
        c.window.makeFirstResponder(nil)   // the preset name is not edited until clicked
        NSApp.activate(ignoringOtherApps: true)
        startMIDI(doc)
        timer = Timer.scheduledTimer(withTimeInterval: 0.1, repeats: true) { [weak self] _ in self?.session?.tick(CFAbsoluteTimeGetCurrent()) }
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

    private func startMIDI(_ doc: RiddleDocument) {
        guard let m = RiddleMIDI() else { controller?.setStatus("MIDI unavailable", color: Theme.red); return }
        midi = m
        let s = makeSession(doc, link: m)
        m.onMessage = { [weak s] msg in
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

    private func event(_ e: RiddleSession.Event) {
        guard let c = controller else { return }
        switch e {
        case .identified: c.setStatus(midi?.current?.name ?? definition.name, color: Theme.green); c.setTransfer(enabled: true)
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
                     item("Print Card…", #selector(RiddleWindowController.printCard), "p", target: c),
                     item("Export Card as PDF…", #selector(RiddleWindowController.exportCard), "p", mods: [.command, .option], target: c), .separator(),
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
                         .separator(), item("Learn Sheet", #selector(RiddleWindowController.toggleLearnSheet), "k", target: c),
                         .separator(), item("Find Keyboard", #selector(findKeyboard), "r")])
        add("View", [item("Classic Layout", #selector(RiddleWindowController.classicLayout), "1", target: c),
                     item("Improved Layout", #selector(RiddleWindowController.improvedLayout), "2", target: c), .separator(),
                     item("Picture / List", #selector(RiddleWindowController.toggleList), "b", target: c),
                     item("Show CC on Picture", #selector(RiddleWindowController.toggleBadges), "t", target: c),
                     item("Show Names on Picture", #selector(RiddleWindowController.toggleNames), "t", mods: [.command, .option], target: c),
                     item("Show Library", #selector(RiddleWindowController.toggleLibrary), "l", target: c),
                     item("Show Editor", #selector(toggleEditor), "i")])
        NSApp.mainMenu = main
    }
    @objc func toggleEditor() { controller?.toggleEditor() }
}

let app = NSApplication.shared
let delegate = AppDelegate()
app.delegate = delegate
app.setActivationPolicy(.regular)
app.run()
