import AppKit
import OrraKit
import SwiftUI

/// The view that carries Studio inside the game's window. It takes the mouse only where Studio
/// has drawn something; everywhere else the click, drag or scroll goes to the game underneath.
final class OverlayHost: StudioHost {
    private let regions: RegionStore

    init(root: AnyView, regions: RegionStore) {
        self.regions = regions
        super.init(rootView: root)
    }

    @MainActor required init(rootView: AnyView) {
        regions = RegionStore()
        super.init(rootView: rootView)
    }

    @available(*, unavailable)
    @MainActor required dynamic init?(coder: NSCoder) {
        fatalError("OverlayHost is created in code")
    }

    override func hitTest(_ point: NSPoint) -> NSView? {
        let local = convert(point, from: superview)
        guard regions.contains(local) else { return nil }
        return super.hitTest(point)
    }
}

/// Studio's shortcuts, as ordinary menu commands: they work whatever has the keyboard, and the
/// menu is where people look shortcuts up. Nothing else lives in a menu.
@MainActor
public final class StudioCommands: NSObject {
    private let studio: Studio

    public init(studio: Studio) {
        self.studio = studio
    }

    /// Adds the Studio menu to an application's menu bar.
    public func install(in main: NSMenu?) {
        guard let main else { return }
        let menu = NSMenu(title: "Studio")
        add("Search", #selector(search(_:)), "k", to: menu)
        add("Save", #selector(save(_:)), "s", to: menu)
        add("Undo", #selector(undo(_:)), "z", to: menu)
        add("Redo", #selector(redo(_:)), "z", [.command, .shift], to: menu)
        menu.addItem(.separator())
        add("Back", #selector(back(_:)), "[", to: menu)
        add("Forward", #selector(forward(_:)), "]", to: menu)
        for editor in Editor.allCases {
            let item = add(editor.title, #selector(show(_:)), editor.key, to: menu)
            item.representedObject = editor.rawValue
        }
        menu.addItem(.separator())
        add("Hide or Show Panels", #selector(panels(_:)), "\\", to: menu)
        let item = NSMenuItem()
        item.submenu = menu
        main.addItem(item)
    }

    @discardableResult
    private func add(_ title: String, _ action: Selector, _ key: String, _ modifiers: NSEvent.ModifierFlags = .command, to menu: NSMenu) -> NSMenuItem {
        let item = NSMenuItem(title: title, action: action, keyEquivalent: key)
        item.keyEquivalentModifierMask = modifiers
        item.target = self
        menu.addItem(item)
        return item
    }

    /// The document the selected thing lives in, if it lives in a file.
    private var document: Document? {
        guard let ref = studio.navigator.current else { return nil }
        return studio.documents.open[ref.container]
    }

    @objc func search(_ sender: Any?) {
        studio.navigator.panelsHidden = false
        studio.navigator.searchRequests += 1
    }

    @objc func save(_ sender: Any?) {
        if let document, document.isDirty { studio.commit(document) } else { studio.commitAll() }
        studio.documents.objectWillChange.send()
    }

    @objc func undo(_ sender: Any?) {
        // Typing in a field undoes itself first.
        if let text = NSApp.keyWindow?.firstResponder as? NSText, let manager = text.undoManager, manager.canUndo {
            manager.undo()
        } else {
            document?.undo()
        }
    }

    @objc func redo(_ sender: Any?) {
        if let text = NSApp.keyWindow?.firstResponder as? NSText, let manager = text.undoManager, manager.canRedo {
            manager.redo()
        } else {
            document?.redo()
        }
    }

    @objc func back(_ sender: Any?) { studio.navigator.goBack() }
    @objc func forward(_ sender: Any?) { studio.navigator.goForward() }
    @objc func panels(_ sender: Any?) { studio.navigator.panelsHidden.toggle() }

    @objc func show(_ sender: NSMenuItem) {
        if let name = sender.representedObject as? String, let editor = Editor(rawValue: name) { studio.navigator.show(editor) }
    }
}

/// Studio inside the running game: created once, when the game loads the overlay library.
@MainActor
public final class Overlay {
    public static let shared = Overlay()

    private var studio: Studio?
    private var host: OverlayHost?
    private var commands: StudioCommands?
    private var monitor: Any?
    private var fieldDone: NSObjectProtocol?
    private var typingEnded: NSObjectProtocol?
    private weak var gameView: NSView?

    /// Puts Studio over `gameView` and connects it to the game through the game's own socket.
    public func attach(to gameView: NSView, socket: String, root: String) {
        guard host == nil else { return }
        let workspace = Workspace(root: URL(fileURLWithPath: root))
        Theme.registerFonts(in: workspace)
        makeRoom(for: gameView)

        let studio = Studio(workspace: workspace, host: .game)
        studio.navigator.returnKeyboard = { [weak gameView] in
            guard let gameView else { return }
            gameView.window?.makeFirstResponder(gameView)
        }
        studio.game.onArrange = { [weak self] wanted in self?.arrange(wanted) }

        let host = OverlayHost(root: AnyView(StudioShell(studio: studio)), regions: studio.regions)
        host.sizingOptions = []
        host.translatesAutoresizingMaskIntoConstraints = false
        gameView.addSubview(host)
        NSLayoutConstraint.activate([
            host.leadingAnchor.constraint(equalTo: gameView.leadingAnchor),
            host.trailingAnchor.constraint(equalTo: gameView.trailingAnchor),
            host.topAnchor.constraint(equalTo: gameView.topAnchor),
            host.bottomAnchor.constraint(equalTo: gameView.bottomAnchor),
        ])
        self.studio = studio
        self.host = host
        self.gameView = gameView

        let commands = StudioCommands(studio: studio)
        commands.install(in: NSApp.mainMenu)
        self.commands = commands
        watchKeyboardOwner()
        studio.start(socket: socket)
        if let path = ProcessInfo.processInfo.environment["ORRA_STUDIO_PROBE"], !path.isEmpty {
            Task { @MainActor in await Probe(host: host, studio: studio).run(to: path) }
        }
    }

    /// An editor wants room. The game opens at 1280 points wide; with Studio attached the window
    /// grows to most of the screen, keeping its shape. The rendered picture is not resized.
    private func makeRoom(for gameView: NSView) {
        guard let window = gameView.window, let screen = window.screen ?? NSScreen.main, !window.styleMask.contains(.fullScreen) else { return }
        let visible = screen.visibleFrame
        let chrome = window.frame.height - window.contentLayoutRect.height
        var width = min(visible.width * 0.94, 2200)
        var height = width * 9 / 16
        if height + chrome > visible.height * 0.96 {
            height = visible.height * 0.96 - chrome
            width = height * 16 / 9
        }
        guard width > window.contentLayoutRect.width + 40 else { return }
        window.setFrame(
            NSRect(x: visible.midX - width / 2, y: visible.midY - (height + chrome) / 2, width: width, height: height + chrome), display: true)
    }

    /// The keyboard belongs to the game while the scene is showing and to Studio in every other
    /// editor. After a click on a panel in the scene it goes back to the game, unless the click
    /// put it in a text field; without that a press on Pause would leave the movement keys dead.
    private func watchKeyboardOwner() {
        monitor = NSEvent.addLocalMonitorForEvents(matching: .leftMouseUp) { [weak self] event in
            DispatchQueue.main.async {
                guard let self, let studio = self.studio, studio.navigator.editor == .scene, let gameView = self.gameView,
                    let window = gameView.window, event.window === window
                else { return }
                if window.firstResponder is NSText { return }
                if window.firstResponder !== gameView { window.makeFirstResponder(gameView) }
            }
            return event
        }
        fieldDone = NotificationCenter.default.addObserver(forName: .studioFieldDone, object: nil, queue: .main) { [weak self] _ in
            MainActor.assumeIsolated {
                guard let self, let studio = self.studio, studio.navigator.editor == .scene, let gameView = self.gameView,
                    let window = gameView.window
                else { return }
                // After the field has let go of the keyboard, which happens once this pass is over.
                DispatchQueue.main.async {
                    if !(window.firstResponder is NSText) { window.makeFirstResponder(gameView) }
                }
            }
        }
        // Return in any field of Studio's ends the typing, and over the scene the keys are then the game's. AppKit
        // says so of every field by itself, so no field has to remember to.
        typingEnded = NotificationCenter.default.addObserver(forName: NSControl.textDidEndEditingNotification, object: nil, queue: .main) { [weak self] note in
            let byReturn = (note.userInfo?["NSTextMovement"] as? Int) == NSTextMovement.return.rawValue
            let field = note.object as? NSView
            MainActor.assumeIsolated {
                guard byReturn, let self, let studio = self.studio, studio.navigator.editor == .scene, let gameView = self.gameView,
                    let window = gameView.window, let field, field.window === window
                else { return }
                DispatchQueue.main.async { window.makeFirstResponder(gameView) }
            }
        }
        studio?.navigator.onEditor = { [weak self] editor in self?.passKeyboard(to: editor) }
        if let editor = studio?.navigator.editor { passKeyboard(to: editor) }
    }

    private func passKeyboard(to editor: Editor) {
        DispatchQueue.main.async {
            guard let gameView = self.gameView, let window = gameView.window else { return }
            if editor == .scene {
                if !(window.firstResponder is NSText) { window.makeFirstResponder(gameView) }
            } else if window.firstResponder === gameView {
                window.makeFirstResponder(self.host)
            }
        }
    }

    /// Arranges Studio as another client asked through the game's studio.arrange method.
    private func arrange(_ wanted: JSON) {
        guard let navigator = studio?.navigator else { return }
        if let hidden = wanted["hidden"].boolValue { navigator.panelsHidden = hidden }
        if let open = wanted["navigator"].boolValue { navigator.sidebarOpen = open }
        if let open = wanted["inspector"].boolValue { navigator.inspectorOpen = open }
        if let name = wanted["editor"].stringValue, let editor = Editor(rawValue: name) { navigator.show(editor) }
        if let tab = wanted["tab"].stringValue {
            // The first form of the method named three lists; they are editors now.
            let editors: [String: Editor] = ["World": .scene, "Data": .resources, "Graphs": .graphs]
            if let editor = editors[tab] { navigator.show(editor) }
        }
        if wanted["activity"].boolValue == true { navigator.show(.agents) }
        if let open = wanted["open"].objectValue, let name = open["editor"]?.stringValue, let editor = Editor(rawValue: name),
            let kind = open["kind"]?.stringValue, let key = open["key"]?.stringValue
        {
            navigator.open(open["title"]?.stringValue.map { ObjectRef(editor, kind, key, title: $0) } ?? ObjectRef.named(editor, kind, key))
        }
        if let text = wanted["command"].stringValue {
            navigator.searchText = text
            navigator.searchRequests += 1
        }
        if let path = wanted["picture"].stringValue { picture(to: path) }
    }

    /// Saves a picture of the game window with Studio over it, where the game said it would be.
    private func picture(to path: String) {
        guard let window = gameView?.window, let studio, path.hasPrefix(studio.workspace.capturesDirectory + "/window-"),
            path.hasSuffix(".png"), !path.contains("..")
        else { return }
        // A moment later, so an arrangement asked for just before this has been laid out and drawn.
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.3) {
            if !WindowPicture.save(window, to: path) {
                FileHandle.standardError.write(Data("Failed to capture Studio window screenshot.\n".utf8))
            }
        }
    }
}
