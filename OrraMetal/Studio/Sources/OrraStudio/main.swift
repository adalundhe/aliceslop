import AppKit
import OrraKit
import OrraStudioUI
import SwiftUI

// Orra Studio, the app: every editor in one window. When the game is launched with Studio's
// panels, the same editors continue inside the game's own window and this one steps aside until
// the game stops.
//
//   OrraStudio [--editor NAME] [--open EDITOR:KIND:KEY] [--picture FILE.png [--after SECONDS]] [--probe FILE.json]
//
// --editor and --open start in a given place. --picture saves a picture of the window once it has
// settled and quits, for checking the look from a script. A window opened for its picture stays
// behind the others, takes no clicks, and leaves the saved place and window frame as they were, so
// it does not get in the way of someone at the machine. --probe works the controls by itself and writes
// down what answered, from a window that stays out of the way in the same manner.

@MainActor
final class AppDelegate: NSObject, NSApplicationDelegate {
    private var window: NSWindow?
    private var studio: Studio?
    private var commands: StudioCommands?

    func applicationDidFinishLaunching(_ notification: Notification) {
        let workspace = Workspace.discover(from: Bundle.main.bundleURL)
            ?? Workspace(root: URL(fileURLWithPath: FileManager.default.currentDirectoryPath))
        Theme.registerFonts(in: workspace)
        let studio = Studio(workspace: workspace, host: .app)
        self.studio = studio
        let pictured = CommandLine.arguments.contains("--picture") || CommandLine.arguments.contains("--probe")
        studio.navigator.persists = !pictured

        let window = NSWindow(
            contentRect: NSRect(x: 0, y: 0, width: 1480, height: 900),
            styleMask: [.titled, .closable, .miniaturizable, .resizable, .fullSizeContentView], backing: .buffered, defer: false
        )
        window.title = "Orra Studio"
        window.titlebarAppearsTransparent = true
        window.titleVisibility = .hidden
        window.appearance = NSAppearance(named: .darkAqua)
        window.backgroundColor = NSColor(srgbRed: 7 / 255, green: 9 / 255, blue: 15 / 255, alpha: 1)
        window.minSize = NSSize(width: 1100, height: 680)
        window.contentView = StudioHost(studio: studio)
        // When the window comes to the front, or a list that floated over it closes, the keyboard goes back to the
        // window itself. Left to AppKit it would go to the first text field there is, the search, which would open
        // its list over the page without anybody having asked.
        window.initialFirstResponder = window.contentView
        window.center()
        window.isReleasedWhenClosed = false
        if pictured {
            window.ignoresMouseEvents = true
            window.orderBack(nil)
            // A probe works the window by itself, so it is worked where nobody sees it, and nothing it opens comes
            // over what someone at the machine is doing.
            if CommandLine.arguments.contains("--probe") {
                window.setFrameOrigin(NSPoint(x: (NSScreen.screens.map(\.frame.maxX).max() ?? 0) + 4000, y: 0))
            }
        } else {
            window.setFrameAutosaveName("OrraStudio")
            window.makeKeyAndOrderFront(nil)
        }
        self.window = window

        NSApp.applicationIconImage = Theme.applicationIcon()
        NSApp.mainMenu = AppDelegate.menu()
        let commands = StudioCommands(studio: studio)
        commands.install(in: NSApp.mainMenu)
        self.commands = commands
        if !pictured { NSApp.activate(ignoringOtherApps: true) }

        // While the game shows Studio's panels itself, this window would be a second copy.
        studio.onGamePanels = { [weak window] up in
            if up {
                window?.orderOut(nil)
            } else {
                window?.makeKeyAndOrderFront(nil)
                NSApp.activate(ignoringOtherApps: true)
            }
        }
        studio.start()
        apply(CommandLine.arguments, to: studio, window: window)
    }

    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool { false }

    func applicationShouldHandleReopen(_ sender: NSApplication, hasVisibleWindows flag: Bool) -> Bool {
        window?.makeKeyAndOrderFront(nil)
        return true
    }

    private func apply(_ arguments: [String], to studio: Studio, window: NSWindow) {
        func value(after flag: String) -> String? {
            guard let index = arguments.firstIndex(of: flag), arguments.indices.contains(index + 1) else { return nil }
            return arguments[index + 1]
        }
        if let name = value(after: "--editor"), let editor = Editor(rawValue: name) { studio.navigator.show(editor) }
        if let target = value(after: "--open") {
            let parts = target.split(separator: ":", maxSplits: 2).map(String.init)
            if parts.count == 3, let editor = Editor(rawValue: parts[0]) {
                studio.navigator.open(ObjectRef.named(editor, parts[1], parts[2]))
            }
        }
        if let path = value(after: "--probe"), let host = window.contentView {
            Task { @MainActor in
                await Probe(host: host, studio: studio).run(to: path)
                NSApp.terminate(nil)
            }
        }
        if let path = value(after: "--picture") {
            let wait = value(after: "--after").flatMap(Double.init) ?? 4
            DispatchQueue.main.asyncAfter(deadline: .now() + wait) {
                // A locked screen shows no window, so the window's own views are drawn instead.
                let locked = WindowPicture.screenIsLocked
                let saved = locked ? WindowPicture.draw(window, to: path) : WindowPicture.save(window, to: path)
                FileHandle.standardError.write(Data((saved ? "Captured (\(locked ? "offscreen" : "window")): \(path)\n" : "Failed to capture Studio window screenshot.\n").utf8))
                NSApp.terminate(nil)
            }
        }
    }

    /// Only what the system expects every app to answer: quit, and the editing keys in text fields.
    private static func menu() -> NSMenu {
        let main = NSMenu()
        let app = NSMenuItem()
        app.submenu = NSMenu()
        app.submenu?.addItem(withTitle: "Hide Orra Studio", action: #selector(NSApplication.hide(_:)), keyEquivalent: "h")
        app.submenu?.addItem(withTitle: "Quit Orra Studio", action: #selector(NSApplication.terminate(_:)), keyEquivalent: "q")
        main.addItem(app)
        let edit = NSMenuItem()
        edit.submenu = NSMenu(title: "Edit")
        edit.submenu?.addItem(withTitle: "Cut", action: #selector(NSText.cut(_:)), keyEquivalent: "x")
        edit.submenu?.addItem(withTitle: "Copy", action: #selector(NSText.copy(_:)), keyEquivalent: "c")
        edit.submenu?.addItem(withTitle: "Paste", action: #selector(NSText.paste(_:)), keyEquivalent: "v")
        edit.submenu?.addItem(withTitle: "Select All", action: #selector(NSText.selectAll(_:)), keyEquivalent: "a")
        main.addItem(edit)
        return main
    }
}

MainActor.assumeIsolated {
    let application = NSApplication.shared
    let delegate = AppDelegate()
    application.delegate = delegate
    // Opened only for its picture, it shows no Dock icon and never comes to the front.
    application.setActivationPolicy(CommandLine.arguments.contains("--picture") || CommandLine.arguments.contains("--probe") ? .accessory : .regular)
    withExtendedLifetime(delegate) { application.run() }
}
