import AppKit
import OrraKit
import SwiftUI

/// One thing the search field can take the person to, or do.
struct SearchResult: Identifiable {
    let id: String
    let title: String
    let kind: String
    let symbol: String
    let run: () -> Void
    /// The title in lower case, and the title with the kind: worked out once, because a search
    /// looks through every setting, preset and guide heading of the engine at each keystroke.
    let lower: String
    let match: String

    init(id: String, title: String, kind: String, symbol: String, run: @escaping () -> Void) {
        self.id = id
        self.title = title
        self.kind = kind
        self.symbol = symbol
        self.run = run
        lower = title.lowercased()
        match = lower + " " + kind.lowercased()
    }
}

/// The one field that finds anything in the engine and goes there: editors, graphs, tables,
/// systems, tests, places, methods, and whatever the engine's own sources declare. Results open under it, in
/// place. Return takes the first.
struct SearchField: View {
    let studio: Studio
    let navigator: StudioNavigator
    let game: StudioModel

    @State private var query = ""
    @State private var highlighted = 0
    /// What was found for what is typed. Worked out once for each change of it, since there are thousands of
    /// things to look through, and not each time the list is drawn or a key is pressed.
    @State private var found: [SearchResult] = []
    @FocusState private var focused: Bool
    /// Whether the list was asked for: by pressing the field, by ⌘K or by typing. The keyboard can come to the field
    /// by itself, and then nothing opens over the page.
    @State private var asked = false
    /// Where the field and its list are in the window, for a click elsewhere to close the list.
    @State private var bar = CGRect.zero
    @State private var listed = CGRect.zero
    @State private var monitor: Any?

    var body: some View {
        HStack(spacing: 12) {
            Image(systemName: "magnifyingglass").font(.system(size: 14, weight: .semibold)).foregroundStyle(Theme.muted)
            TextField("", text: $query, prompt: Text("Search").foregroundStyle(Theme.muted))
                .textFieldStyle(.plain)
                .font(Theme.label(15))
                .foregroundStyle(Theme.ink)
                .focused($focused)
                // The text bar is a field's own; a press in it also asks for the list.
                .pointerStyle(.horizontalText)
                .simultaneousGesture(TapGesture().onEnded { asked = true })
                .onSubmit { if found.indices.contains(highlighted) { run(found[highlighted]) } }
                .onKeyPress(.downArrow) {
                    highlighted = min(highlighted + 1, max(found.count - 1, 0))
                    return .handled
                }
                .onKeyPress(.upArrow) {
                    highlighted = max(highlighted - 1, 0)
                    return .handled
                }
                .onKeyPress(.escape) {
                    close()
                    return .handled
                }
                .accessibilityLabel("Search")
            KeyCap(text: "⌘K")
        }
        .padding(.leading, 18)
        .padding(.trailing, 12)
        .frame(height: 48)
        .glass(radius: 24)
        .takesMouse()
        .onGeometryChange(for: CGRect.self) { $0.frame(in: .global) } action: { bar = $0 }
        .overlay(alignment: .top) {
            if focused && (asked || !query.isEmpty) {
                VStack(alignment: .leading, spacing: 2) {
                    if found.isEmpty {
                        Text("No results").font(Theme.label(13)).foregroundStyle(Theme.muted).padding(12)
                    }
                    ForEach(Array(found.enumerated()), id: \.element.id) { index, result in
                        ResultRow(result: result, highlighted: index == highlighted) { run(result) }
                            .onHover { if $0 { highlighted = index } }
                    }
                }
                .padding(8)
                .frame(maxWidth: .infinity, alignment: .leading)
                .glass(radius: 20, strength: 0.9)
                .takesMouse()
                .fixedSize(horizontal: false, vertical: true)
                .offset(y: 56)
                .onGeometryChange(for: CGRect.self) { $0.frame(in: .global).offsetBy(dx: 0, dy: 56) } action: { listed = $0 }
            }
        }
        .onAppear(perform: watch)
        .onDisappear {
            if let monitor { NSEvent.removeMonitor(monitor) }
            monitor = nil
        }
        .onChange(of: navigator.searchRequests) {
            if let text = navigator.searchText {
                navigator.searchText = nil
                query = text
                focused = !text.isEmpty
                asked = !text.isEmpty
            } else {
                focused = true
                asked = true
            }
        }
        .onChange(of: query) { look() }
        .onChange(of: focused) {
            guard focused else {
                asked = false
                return
            }
            // What the engine declares is read the first time anybody looks for something.
            studio.atlasShelf.load(studio.workspace)
            look()
        }
        .onChange(of: studio.atlasShelf.readings) { if focused { look() } }
    }

    private func look() {
        found = matches
        highlighted = 0
    }

    private func run(_ result: SearchResult) {
        result.run()
        close()
    }

    /// A click anywhere but the field and its list closes the list, and still does what it does where it lands.
    private func watch() {
        guard monitor == nil else { return }
        monitor = NSEvent.addLocalMonitorForEvents(matching: [.leftMouseDown, .rightMouseDown, .otherMouseDown]) { event in
            guard focused, let content = event.window?.contentView else { return event }
            let at = event.locationInWindow, point = CGPoint(x: at.x, y: content.bounds.height - at.y)
            if !bar.contains(point), !listed.contains(point) { close() }
            return event
        }
    }

    private func close() {
        query = ""
        asked = false
        focused = false
        if studio.host == .game && navigator.editor == .scene { navigator.returnKeyboard() }
    }

    // MARK: What can be found

    private var everything: [SearchResult] {
        var out: [SearchResult] = []
        for editor in Editor.allCases {
            out.append(SearchResult(id: "editor-" + editor.rawValue, title: editor.title, kind: "Editor", symbol: editor.symbol) { navigator.show(editor) })
        }
        for page in StudioNavigator.scenePages {
            out.append(SearchResult(id: "page-" + page.ref.kind, title: page.ref.title, kind: "Scene · " + page.note, symbol: page.symbol) { navigator.open(page.ref) })
        }
        for plan in studio.graphs.plans {
            for task in plan.domain.tasks {
                let title = PlanDomain.spaced(task.name)
                out.append(SearchResult(id: "plan-" + task.name, title: title, kind: "Plan task", symbol: "arrow.triangle.branch") { navigator.open(ObjectRef(.graphs, "plan", plan.path + "#" + task.name, title: title)) })
            }
        }
        for lab in studio.bench.labs {
            out.append(SearchResult(id: "bench-" + lab.owner, title: lab.title, kind: "Bench", symbol: "flask") { navigator.open(ObjectRef(.systems, "bench", lab.owner, title: lab.title)) })
        }
        if game.connected {
            out.append(SearchResult(id: "do-pause", title: game.paused ? "Resume" : "Pause", kind: "Action", symbol: game.paused ? "play.fill" : "pause.fill") {
                game.togglePause()
            })
            out.append(SearchResult(id: "do-capture", title: "Capture frame", kind: "Action", symbol: "camera.fill") { game.capture() })
        } else {
            out.append(SearchResult(id: "do-launch", title: "Launch", kind: "Action", symbol: "play.fill") { studio.runs.launch() })
        }
        out.append(SearchResult(id: "do-build", title: "Build", kind: "Action", symbol: "hammer.fill") { studio.runs.build() })
        for ref in navigator.recent {
            out.append(SearchResult(id: "recent-" + ref.id, title: studio.title(of: ref), kind: "Recent", symbol: ref.editor.symbol) { navigator.open(ref) })
        }
        for place in game.places {
            out.append(SearchResult(id: "place-\(place.id)", title: place.name, kind: "Place", symbol: "mappin.and.ellipse") {
                navigator.open(ObjectRef(.scene, "place", String(place.id), title: place.name))
            })
        }
        for owner in game.owners {
            out.append(SearchResult(id: "live-" + owner.name, title: owner.title, kind: "Live system", symbol: "dot.radiowaves.left.and.right") {
                navigator.open(ObjectRef(.scene, "live", owner.name, title: owner.title))
            })
        }
        for method in game.methods where !method.name.hasPrefix("rpc.") {
            let owner = String(method.name.split(separator: ".").first ?? "")
            out.append(SearchResult(id: "method-" + method.name, title: method.name, kind: "Method", symbol: "terminal.fill") {
                navigator.open(ObjectRef(.agents, "api", owner, title: Property.name(owner).label))
            })
        }
        out += studio.searchGraphs()
        out += studio.searchResources()
        out += studio.searchSystems()
        for name in studio.runs.tests {
            out.append(SearchResult(id: "test-" + name, title: name, kind: "Test", symbol: "checkmark.seal") {
                navigator.open(ObjectRef(.runs, "test", name, title: name))
            })
        }
        for film in studio.films.films {
            out.append(SearchResult(id: "film-" + film.path, title: film.name, kind: "Film", symbol: "film") {
                navigator.open(ObjectRef(.runs, "film", film.path, title: film.name))
            })
        }
        out += studio.searchSettings()
        return out
    }

    private var matches: [SearchResult] {
        // A setting is written "max_clients" in its file and shown as "Max clients"; either finds it.
        let words = query.lowercased().replacingOccurrences(of: "_", with: " ").split(separator: " ")
        guard !words.isEmpty else { return Array(everything.prefix(8)) }
        var scored: [(SearchResult, Int)] = []
        let first = words[0]
        for result in everything {
            guard words.allSatisfy({ result.match.contains($0) }) else { continue }
            scored.append((result, result.lower == first ? 0 : result.lower.hasPrefix(first) ? 10 : result.lower.contains(first) ? 20 : 30))
        }
        // What the sources declare comes just behind a page of the same standing: the page is the larger thing.
        for item in studio.systemAtlas.found(query) {
            let standing = [1, 12, 14, 22, 24, 16, 26, 32, 36][min(max(item.rank, 0), 8)]
            scored.append((SearchResult(id: "declared-" + item.id, title: item.title, kind: item.kind, symbol: "curlybraces") { navigator.open(item.ref) }, standing))
        }
        // Things of one standing keep the order they were found in, so the list does not jump about.
        return scored.enumerated().sorted { ($0.element.1, $0.offset) < ($1.element.1, $1.offset) }.prefix(12).map(\.element.0)
    }
}

private struct ResultRow: View {
    let result: SearchResult
    let highlighted: Bool
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            HStack(spacing: 12) {
                Image(systemName: result.symbol)
                    .font(.system(size: 12, weight: .bold))
                    .foregroundStyle(highlighted ? Theme.onGold : Theme.text)
                    .frame(width: 28, height: 28)
                    .background(RoundedRectangle(cornerRadius: 9, style: .continuous).fill(highlighted ? Theme.gold : Color.white.opacity(0.08)))
                Text(result.title).font(Theme.label(14, .medium)).foregroundStyle(Theme.ink).lineLimit(1)
                Spacer(minLength: 8)
                Text(result.kind).font(Theme.label(12)).foregroundStyle(Theme.muted)
                if highlighted { KeyCap(text: "↩") }
            }
            .padding(.horizontal, 8)
            .frame(height: 40)
            .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(highlighted ? Theme.selected : Color.clear))
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
    }
}
