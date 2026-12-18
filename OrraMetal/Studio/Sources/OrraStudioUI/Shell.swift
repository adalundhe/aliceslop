import AppKit
import OrraKit
import SwiftUI

/// What the inspector shows for the selected thing: a heading, its properties, and what can be
/// done to it. Every editor describes its objects this way, so there is one inspector.
struct Inspection {
    var kind: String
    var title: String
    var subtitle = ""
    var tint: Color?
    /// One-word states shown as chips beside the kind: "unsaved", "live", "stale".
    var marks: [(text: String, tint: Color)] = []
    /// A sentence or two about the thing, in its author's words, shown under the heading.
    var note = ""
    var properties: [Property] = []
    var change: (Property, JSON) -> Void = { _, _ in }
    /// Follows a link in a way of its own; otherwise a link is simply opened.
    var follow: ((ObjectRef) -> Void)?
    /// Puts a value back to what it would be without the project's change.
    var reset: (Property) -> Void = { _ in }
    var actions: [InspectionAction] = []
    /// A view of its own under the properties, for the few things a grid cannot show.
    var extra: AnyView?

    /// Whether there is more to show than a name, which the path at the top already says.
    var says: Bool { !note.isEmpty || !properties.isEmpty || !actions.isEmpty || extra != nil }
}

struct InspectionAction: Identifiable {
    let id: String
    var symbol: String
    var prominent = false
    var tint: Color?
    let run: () -> Void
}

/// The whole of Studio in one window: a rail of editors, a bar to move about and search, the
/// editor that is showing, the inspector, and a status line.
public struct StudioShell: View {
    @ObservedObject var studio: Studio
    let navigator: StudioNavigator
    let game: StudioModel

    public init(studio: Studio) {
        self.studio = studio
        navigator = studio.navigator
        game = studio.game
    }

    /// The game's picture shows through only in the scene editor, inside the game's own window.
    private var overPicture: Bool { studio.host == .game && navigator.editor == .scene }

    public var body: some View {
        ZStack {
            if !overPicture { Backdrop().takesMouse() }
            if navigator.panelsHidden && overPicture {
                VStack {
                    HStack {
                        Button {
                            navigator.panelsHidden = false
                        } label: {
                            HStack(spacing: 10) {
                                GemMark(size: 22)
                                Text("Studio").font(Theme.display(16)).foregroundStyle(Theme.ink)
                            }
                            .padding(.horizontal, 14)
                            .frame(height: 40)
                        }
                        .buttonStyle(.studio)
                        .glass(radius: 20)
                        .takesMouse()
                        Spacer()
                    }
                    Spacer()
                }
                .padding(Theme.gap)
            } else {
                HStack(spacing: Theme.gap) {
                    Rail(studio: studio, navigator: navigator, game: game)
                    VStack(spacing: Theme.gap) {
                        TopBar(studio: studio, navigator: navigator, game: game, documents: studio.documents, systems: studio.systems).zIndex(2)
                        HStack(alignment: .top, spacing: Theme.gap) {
                            editor.frame(maxWidth: .infinity, maxHeight: .infinity).steady()
                            if navigator.inspectorOpen {
                                InspectorPanel(
                                    studio: studio, navigator: navigator, game: game, documents: studio.documents, graphs: studio.graphs,
                                    resources: studio.resources, systems: studio.systems, runs: studio.runs)
                                    .transition(.move(edge: .trailing).combined(with: .opacity))
                            }
                        }
                        StatusStrip(studio: studio, navigator: navigator, game: game, runs: studio.runs, documents: studio.documents)
                    }
                }
                .padding(Theme.gap)
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .coordinateSpace(.named("studio"))
        .onPreferenceChange(RegionKey.self) { [regions = studio.regions] found in regions.set(found) }
        .animation(.snappy(duration: 0.2), value: navigator.inspectorOpen)
        .animation(.snappy(duration: 0.2), value: navigator.panelsHidden)
        .environment(\.colorScheme, .dark)
        .environment(\.overPicture, overPicture)
        .environment(navigator.panes)
        .tint(Theme.gold)
    }

    @ViewBuilder private var editor: some View {
        switch navigator.editor {
        case .scene: SceneEditor(studio: studio)
        case .stage: StageEditor(studio: studio)
        case .graphs: GraphEditor(studio: studio)
        case .resources: ResourceEditor(studio: studio)
        case .systems: SystemsEditor(studio: studio)
        case .runs: RunsEditor(studio: studio)
        case .agents: AgentsEditor(studio: studio)
        }
    }
}

/// A dark field with two soft lights in it.
struct Backdrop: View {
    var body: some View {
        ZStack {
            Theme.backdrop
            RadialGradient(colors: [Theme.gold.opacity(0.16), .clear], center: UnitPoint(x: 0.05, y: 0.05), startRadius: 0, endRadius: 700)
            RadialGradient(colors: [Theme.blue.opacity(0.10), .clear], center: UnitPoint(x: 0.98, y: 0.98), startRadius: 0, endRadius: 760)
        }
        .ignoresSafeArea()
    }
}

// MARK: - Rail

/// The editors, one above the other. This is how a person moves between the parts of the engine.
private struct Rail: View {
    let studio: Studio
    let navigator: StudioNavigator
    let game: StudioModel

    var body: some View {
        VStack(spacing: 4) {
            GemMark(size: 28).padding(.top, 12).padding(.bottom, 10)
            ForEach(Editor.allCases) { editor in
                RailButton(editor: editor, selected: navigator.editor == editor) { navigator.show(editor) }
            }
            Spacer(minLength: 0)
            Circle()
                .fill(light)
                .frame(width: 10, height: 10)
                .shadow(color: light.opacity(0.9), radius: 6)
                .padding(.bottom, 14)
                .help(game.connected ? (game.paused ? "Paused" : "Running") : "Not running")
        }
        .frame(width: 72)
        .frame(maxHeight: .infinity)
        .glass()
        .takesMouse()
    }

    private var light: Color {
        guard game.connected else { return Theme.muted.opacity(0.5) }
        return game.paused ? Theme.amber : Theme.green
    }
}

private struct RailButton: View {
    let editor: Editor
    let selected: Bool
    let action: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: action) {
            VStack(spacing: 4) {
                Image(systemName: editor.symbol).font(.system(size: 17, weight: .semibold)).frame(height: 22)
                Text(editor.title).font(Theme.label(10, selected ? .bold : .medium))
            }
            .foregroundStyle(selected ? Theme.gold : (hovering ? Theme.ink : Theme.muted))
            .frame(width: 60, height: 54)
            .background(
                RoundedRectangle(cornerRadius: 14, style: .continuous)
                    .fill(selected ? Theme.gold.opacity(0.14) : (hovering ? Theme.hover : Color.clear))
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
        .help("\(editor.title)  ⌘\(editor.key)")
        .accessibilityLabel(editor.title)
        .accessibilityAddTraits(selected ? .isSelected : [])
    }
}

// MARK: - Top bar

/// Back, forward and where you are; the search field; and the few controls that are always wanted.
private struct TopBar: View {
    let studio: Studio
    let navigator: StudioNavigator
    let game: StudioModel
    @ObservedObject var documents: DocumentStore
    /// The path at the top names things from the systems catalog, which is read after the window opens.
    let systems: SystemsStore

    var body: some View {
        HStack(alignment: .top, spacing: Theme.gap) {
            HStack(spacing: 6) {
                StepButton(symbol: "chevron.left", label: "Back  ⌘[", enabled: !navigator.past.isEmpty) { navigator.goBack() }
                StepButton(symbol: "chevron.right", label: "Forward  ⌘]", enabled: !navigator.future.isEmpty) { navigator.goForward() }
                Button {
                    navigator.clearSelection()
                } label: {
                    Text(navigator.editor.title).font(Theme.display(20)).foregroundStyle(Theme.ink)
                }
                .buttonStyle(.studio)
                if let ref = navigator.current {
                    ForEach(studio.trail(ref), id: \.self) { Crumb(text: $0) }
                    Crumb(text: studio.title(of: ref), strong: true)
                }
            }
            .padding(.leading, 8)
            .padding(.trailing, 16)
            .frame(height: 48)
            .glass(radius: 24)
            .takesMouse()

            Spacer(minLength: 0)
            SearchField(studio: studio, navigator: navigator, game: game)
                .frame(maxWidth: 520)
                .layoutPriority(1)
            Spacer(minLength: 0)

            HStack(spacing: 10) {
                if let dirty = documents.unsaved.first {
                    // What has been changed and not saved stays in reach here, wherever the person has gone since.
                    let edited = navigator.opened.filter { documents.open[$0.key]?.isDirty == true }
                    ForEach(edited.prefix(3)) { ref in
                        Button {
                            navigator.open(ref)
                        } label: {
                            HStack(spacing: 6) {
                                Circle().fill(Theme.gold).frame(width: 6, height: 6)
                                Text(studio.title(of: ref)).font(Theme.label(12, .medium)).foregroundStyle(Theme.ink).lineLimit(1).frame(maxWidth: 140)
                            }
                            .padding(.horizontal, 10)
                            .frame(height: 28)
                            .background(Capsule().fill(navigator.current.flatMap(StudioNavigator.document(of:))?.id == ref.id ? Theme.selected : Theme.hover))
                        }
                        .buttonStyle(.studio)
                        .help("Unsaved")
                    }
                    if edited.count > 3 {
                        Text("+\(edited.count - 3)").font(Theme.label(12)).foregroundStyle(Theme.muted)
                            .help(edited.dropFirst(3).map { studio.title(of: $0) }.joined(separator: ", "))
                    }
                    Button {
                        studio.commitAll()
                    } label: {
                        HStack(spacing: 6) {
                            Circle().fill(Theme.onGold).frame(width: 6, height: 6)
                            Text(documents.unsaved.count == 1 ? "Save" : "Save \(documents.unsaved.count)").font(Theme.label(13, .bold))
                        }
                        .foregroundStyle(Theme.onGold)
                        .padding(.horizontal, 14)
                        .frame(height: 32)
                        .background(Capsule().fill(LinearGradient(colors: [Theme.goldBright, Theme.gold], startPoint: .top, endPoint: .bottom)))
                    }
                    .buttonStyle(.studio)
                    .help("Save \(dirty.path)  ⌘S")
                }
                Presence(game: game) { navigator.show(.agents) }
                StepButton(symbol: "sidebar.right", label: "Inspector", enabled: true, on: navigator.inspectorOpen) {
                    navigator.inspectorOpen.toggle()
                    navigator.save()
                }
            }
            .padding(.horizontal, 10)
            .frame(height: 48)
            .glass(radius: 24)
            .takesMouse()
        }
    }
}

private struct Crumb: View {
    let text: String
    var strong = false
    var body: some View {
        HStack(spacing: 6) {
            Image(systemName: "chevron.right").font(.system(size: 9, weight: .bold)).foregroundStyle(Theme.muted)
            Text(text).font(Theme.label(13, strong ? .bold : .regular)).foregroundStyle(strong ? Theme.ink : Theme.text).lineLimit(1)
        }
    }
}

struct StepButton: View {
    let symbol: String
    let label: String
    let enabled: Bool
    var on = false
    let action: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: action) {
            Image(systemName: symbol)
                .font(.system(size: 12, weight: .bold))
                .foregroundStyle(enabled ? (on ? Theme.ink : Theme.text) : Theme.muted.opacity(0.4))
                .frame(width: 30, height: 30)
                .background(Circle().fill(Color.white.opacity(on ? 0.14 : (hovering && enabled ? 0.08 : 0))))
                .contentShape(Circle())
        }
        .buttonStyle(.studio)
        .disabled(!enabled)
        .onHover { hovering = $0 }
        .help(label)
        .accessibilityLabel(label)
    }
}

/// Who else is attached, as overlapping circles.
private struct Presence: View {
    let game: StudioModel
    let open: () -> Void
    private static let tints: [Color] = [Theme.blue, Theme.violet, Theme.green, Theme.amber]

    var body: some View {
        Button(action: open) {
            HStack(spacing: -8) {
                Avatar(text: "You", tint: Theme.gold)
                ForEach(Array(game.peers.prefix(4).enumerated()), id: \.element.id) { index, peer in
                    Avatar(text: peer.initials, tint: Self.tints[index % Self.tints.count]).help(peer.name)
                }
            }
        }
        .buttonStyle(.studio)
        .help(game.peers.isEmpty ? "No agents attached" : game.peers.map(\.name).joined(separator: ", "))
    }
}

// MARK: - Status

/// One line at the bottom: the machine, the job in hand, the game.
private struct StatusStrip: View {
    let studio: Studio
    let navigator: StudioNavigator
    let game: StudioModel
    let runs: RunsModel
    @ObservedObject var documents: DocumentStore

    var body: some View {
        HStack(spacing: 14) {
            let busy = runs.lock == .held
            StatusItem(tint: busy ? Theme.amber : Theme.green, text: busy ? (runs.waiting > 0 ? "Lock held · \(runs.waiting) queued" : "Lock held") : "Lock free")
            if let job = runs.active.first {
                Button {
                    navigator.open(ObjectRef(.runs, "job", job.id, title: job.title))
                } label: {
                    StatusItem(tint: job.state == .queued ? Theme.amber : Theme.blue, text: "\(job.title) · \(job.state == .queued ? "queued" : "running")")
                }
                .buttonStyle(.studio)
            }
            if let notice = runs.notice ?? game.notice {
                StatusItem(tint: notice.tone == .bad ? Theme.red : Theme.blue, text: notice.text)
            }
            // The game says so when some of its methods failed to register.
            if game.connected, let fault = game.status["fault"].stringValue {
                StatusItem(tint: Theme.red, text: "RPC registration warning").help(fault)
            }
            Spacer(minLength: 0)
            if game.connected {
                Text(String(format: "%.0f fps", game.framesPerSecond)).monospacedDigit()
                Text("tick \(String(game.ticks))").monospacedDigit()
                Text(game.currentPlace)
            } else {
                Text("Game offline")
            }
        }
        .font(Theme.label(12))
        .foregroundStyle(Theme.muted)
        .padding(.horizontal, 16)
        .frame(height: 32)
        .glass(radius: 16, strength: 0.6)
        .takesMouse()
    }
}

private struct StatusItem: View {
    let tint: Color
    let text: String
    var body: some View {
        HStack(spacing: 6) {
            Circle().fill(tint).frame(width: 7, height: 7)
            Text(text).foregroundStyle(Theme.text).lineLimit(1)
        }
    }
}

// MARK: - Inspector

/// The right-hand panel. It asks the editor that owns the selected thing to describe it and draws
/// the answer: heading, properties, actions. With nothing to describe it is not there at all, and the editor
/// has the room: what was visited lately is in the search field, where a person looks for it.
private struct InspectorPanel: View {
    let studio: Studio
    let navigator: StudioNavigator
    let game: StudioModel
    @ObservedObject var documents: DocumentStore
    let graphs: GraphStore
    let resources: ResourceStore
    let systems: SystemsStore
    let runs: RunsModel

    var body: some View {
        if let ref = navigator.current, let found = studio.inspect(ref), found.says {
            described(found)
                .resizableWidth(navigator.panes, "inspector", usual: 340, range: 280...680, edge: .leading)
        }
    }

    private func described(_ found: Inspection) -> some View {
        ScrollView {
            VStack(alignment: .leading, spacing: Theme.gap) {
                VStack(alignment: .leading, spacing: 6) {
                    HStack(spacing: 6) {
                        Chip(text: found.kind, tint: found.tint)
                        ForEach(found.marks, id: \.text) { mark in Chip(text: mark.text, tint: mark.tint, dot: true) }
                    }
                    Text(found.title).font(Theme.display(28)).foregroundStyle(Theme.ink).lineLimit(2).copyable(found.title)
                    if !found.subtitle.isEmpty {
                        Text(found.subtitle).font(Theme.mono(11)).foregroundStyle(Theme.muted).copyable(found.subtitle)
                            .fixedSize(horizontal: false, vertical: true)
                    }
                    if !found.note.isEmpty {
                        Text(found.note).font(Theme.label(12.5)).foregroundStyle(Theme.text).lineSpacing(2).copyable(found.note)
                            .fixedSize(horizontal: false, vertical: true).padding(.top, 4)
                    }
                }
                if !found.actions.isEmpty {
                    FlowLayout(spacing: 6) {
                        ForEach(found.actions) { action in
                            PillButton(symbol: action.symbol, title: action.id, tint: action.tint, prominent: action.prominent, compact: !action.prominent, action: action.run)
                        }
                    }
                }
                if !found.properties.isEmpty {
                    PropertyGrid(
                        properties: found.properties, change: found.change,
                        follow: { link in if let follow = found.follow { follow(link) } else { navigator.open(link) } },
                        reset: found.reset)
                        .padding(12)
                        .card()
                }
                if let extra = found.extra { extra }
            }
            .padding(16)
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .scrollIndicators(.never)
        .steady()
        .glass()
        .takesMouse()
    }
}

extension Studio {
    /// Asks the editor that owns a thing to describe it for the inspector.
    func inspect(_ ref: ObjectRef) -> Inspection? {
        switch ref.editor {
        case .scene: return inspectScene(ref)
        case .stage: return inspectStage(ref)
        case .graphs: return inspectGraph(ref)
        case .resources: return inspectResource(ref)
        case .systems: return inspectSystem(ref)
        case .runs: return inspectRun(ref)
        case .agents: return inspectAgent(ref)
        }
    }
}

// MARK: - Editor furniture shared by every editor

/// The list down the left of an editor: a filter, then rows under short headings.
struct EditorSidebar<Content: View>: View {
    let prompt: String
    @Binding var filter: String
    /// The id of the row that must be in view: the list scrolls just far enough to show it, when
    /// it first appears and whenever this changes.
    var reveal: String? = nil
    @ViewBuilder let content: () -> Content
    /// The sizes a person gave the panes, which the shell keeps. A sidebar shown outside the shell, as a test
    /// shows one, has a size of its own for as long as it is there, and is no reason to stop the program.
    @Environment(PaneSizes.self) private var kept: PaneSizes?
    @State private var own = PaneSizes()
    private var panes: PaneSizes { kept ?? own }

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            WellField(symbol: "line.3.horizontal.decrease", prompt: prompt, text: $filter)
            ScrollViewReader { reader in
                ScrollView {
                    LazyVStack(alignment: .leading, spacing: 2) { content() }
                }
                .scrollIndicators(.never)
                .onAppear {
                    if let reveal { reader.scrollTo(reveal, anchor: UnitPoint(x: 0.5, y: 0.2)) }
                }
                .onChange(of: reveal) { before, next in
                    // The first time, with room under it for what it holds; after that, only as far as needed.
                    if let next { reader.scrollTo(next, anchor: before == nil ? UnitPoint(x: 0.5, y: 0.2) : nil) }
                }
            }
        }
        .padding(12)
        .steady()
        .frame(maxHeight: .infinity)
        .glass()
        .takesMouse()
        .resizableWidth(panes, "sidebar", usual: 272, range: 200...560, edge: .trailing)
    }
}

/// A large surface an editor works on.
struct EditorSurface<Content: View>: View {
    @ViewBuilder let content: () -> Content
    var body: some View {
        content()
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            .steady()
            .glass(strength: 0.6)
            .takesMouse()
    }
}

/// What an editor shows when it has nothing to show: a symbol and a few words.
struct EmptyNote: View {
    let symbol: String
    let text: String
    var body: some View {
        VStack(spacing: 10) {
            Image(systemName: symbol).font(.system(size: 30, weight: .light)).foregroundStyle(Theme.muted)
            Text(text).font(Theme.label(14)).foregroundStyle(Theme.muted)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}
