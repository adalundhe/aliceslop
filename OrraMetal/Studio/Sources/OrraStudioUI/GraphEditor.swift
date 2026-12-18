import AppKit
import OrraKit
import SwiftUI

/// The node graph editor: every graph the engine compiles, one of them open on a canvas.
///
/// The canvas is a view of the graph's document. Moving, wiring and editing change the document;
/// the engine's own compiler says after each change whether the graph is valid and what type every
/// value has, and its previewer runs the graph so each node shows what it computes.
struct GraphEditor: View {
    let studio: Studio
    private let navigator: StudioNavigator
    private let graphs: GraphStore
    @ObservedObject private var documents: DocumentStore
    @State private var filter = ""

    init(studio: Studio) {
        self.studio = studio
        navigator = studio.navigator
        graphs = studio.graphs
        documents = studio.documents
    }

    private var path: String? {
        guard let ref = navigator.current, ref.editor == .graphs, ref.kind != "plan" else { return nil }
        return ref.container
    }

    private var plan: (path: String, domain: PlanDomain)? {
        guard let ref = navigator.current, ref.kind == "plan" else { return nil }
        return graphs.plans.first { $0.path == ref.container }
    }

    var body: some View {
        HStack(alignment: .top, spacing: Theme.gap) {
            if navigator.sidebarOpen {
                EditorSidebar(prompt: "Filter graphs", filter: $filter) {
                    if !graphs.problem.isEmpty {
                        Text(graphs.problem).font(Theme.label(12)).foregroundStyle(Theme.red).padding(8)
                    }
                    let domains = graphs.entries.map(\.domain).reduce(into: [String]()) { if !$0.contains($1) { $0.append($1) } }.sorted()
                    ForEach(domains, id: \.self) { domain in
                        let members = graphs.entries.filter { $0.domain == domain && (filter.isEmpty || $0.name.localizedCaseInsensitiveContains(filter)) }
                        if !members.isEmpty {
                            SectionTitle(title: domain, note: "\(members.count)")
                            ForEach(members) { entry in
                                let dirty = documents.open[entry.path]?.isDirty == true
                                ListRow(
                                    title: entry.name, note: dirty ? "edited" : "\(entry.nodes)",
                                    mark: !entry.issue.isEmpty ? Theme.red : dirty ? Theme.gold : nil, selected: path == entry.path
                                ) { navigator.open(ObjectRef(.graphs, "graph", entry.path, title: entry.name)) }
                            }
                        }
                    }
                    // What the enemies can set out to do, which ends in the graphs above.
                    let plans = graphs.plans.filter { one in filter.isEmpty || one.domain.name.localizedCaseInsensitiveContains(filter) || one.domain.tasks.contains { $0.name.localizedCaseInsensitiveContains(filter) } }
                    if !plans.isEmpty {
                        SectionTitle(title: "Plans", note: "\(plans.count)")
                        ForEach(plans, id: \.path) { one in
                            ListRow(title: PlanDomain.spaced(one.domain.name), note: "\(one.domain.tasks.count) tasks", selected: plan?.path == one.path && navigator.current?.member == nil) {
                                navigator.open(ObjectRef(.graphs, "plan", one.path, title: PlanDomain.spaced(one.domain.name)))
                            }
                            if plan?.path == one.path || !filter.isEmpty {
                                ForEach(one.domain.tasks.filter { filter.isEmpty || $0.name.localizedCaseInsensitiveContains(filter) }) { task in
                                    ListRow(title: PlanDomain.spaced(task.name), note: "", selected: navigator.current?.kind == "plan" && navigator.current?.member == task.name) {
                                        navigator.open(ObjectRef(.graphs, "plan", one.path + "#" + task.name, title: PlanDomain.spaced(task.name)))
                                    }
                                    .padding(.leading, 12)
                                }
                            }
                        }
                    }
                }
            }
            if let plan {
                EditorSurface { PlanPage(studio: studio, path: plan.path, domain: plan.domain, navigator: navigator) }.id(plan.path)
            } else if let path, let document = documents.document(path) {
                GraphSurface(studio: studio, document: document, graphs: graphs, navigator: navigator, game: studio.game)
                    .id(path)
            } else {
                EditorSurface {
                    EmptyNote(symbol: Editor.graphs.symbol, text: graphs.loaded ? "Select a graph" : "Loading graphs…")
                }
            }
        }
        .onAppear { graphs.load() }
    }
}

/// One graph: its heading, the canvas or its generated code, and the timeline of its trace.
private struct GraphSurface: View {
    enum Showing: Hashable {
        case canvas
        case cpp
        case metal
    }

    let studio: Studio
    @ObservedObject var document: Document
    let graphs: GraphStore
    let navigator: StudioNavigator
    let game: StudioModel
    @State private var showing = Showing.canvas
    @State private var playing = false
    /// The entity whose own decision is shown on the boxes, in place of the trace.
    @State private var followed: String?
    @State private var live = JSON.null
    @State private var liveIssue = ""

    private var name: String { document.value["name"].stringValue ?? "" }

    /// The entities this graph decides for, when the running game can show a graph at work.
    @State private var subjects: [(id: String, name: String)] = []

    /// The game says which graphs it can show, and names the kind of entity each is for in its own words.
    private func findSubjects() async {
        guard game.connected, let method = game.methods.first(where: { $0.name == "graph.live" }),
            let known = method.properties.first(where: { $0.name == "graph" })?.schema["enum"].arrayValue, known.contains(where: { $0.stringValue == name }),
            let listed = try? await game.ask("entity.list", ["limit": 500])
        else {
            subjects = []
            return
        }
        let words = (method.properties.first { $0.name == "entity" }?.schema["description"].stringValue ?? "").lowercased()
        subjects = (listed["entities"].arrayValue ?? []).compactMap { entry in
            guard let id = entry["id"].stringValue, let kind = entry["kind"].stringValue, !kind.isEmpty, words.contains(kind.lowercased()) else { return nil }
            return (id, entry["name"].stringValue ?? kind)
        }
    }

    private var checking: Bool {
        let status = graphs.shaderStatus(document)
        return status == .checking || status == .previous
    }

    private var shaderBar: some View {
        HStack(spacing: 10) {
            PillButton(symbol: "checkmark.seal", title: "Check in game") {
                graphs.checkInGame(document)
            }
            .keyboardShortcut(.return, modifiers: .command)
            .disabled(checking || graphs.saving[document.path] != nil || !check.ok)
            .help("Compile this draft with the project’s shaders without publishing  ⌘↩")
            switch graphs.shaderStatus(document) {
            case .idle:
                Text("Check this draft against the game’s shaders without publishing.")
                    .foregroundStyle(Theme.muted)
            case .checking, .previous:
                ProgressView().controlSize(.small)
                Text(graphs.shaderStatus(document) == .previous ? "Checking an earlier draft" : "Waiting for the build or compiling shaders")
                    .foregroundStyle(Theme.muted)
            case .passed(let count, let added):
                Label("Linked \(count) shader inputs" + (added ? " including this new graph" : ""), systemImage: "checkmark.circle")
                    .foregroundStyle(Theme.green)
            case .failed(let message):
                if let repair = GraphStore.OutputRepair.match(message, in: document) {
                    VStack(alignment: .leading, spacing: 5) {
                        Text("The game still reads \(repair.before). The draft calls it \(repair.after).")
                            .foregroundStyle(Theme.red).lineLimit(2)
                        Text(message).foregroundStyle(Theme.muted).lineLimit(2).help(message).copyable(message)
                    }
                    PillButton(symbol: "arrow.uturn.backward", title: "Restore \(repair.before)") {
                        graphs.restoreOutput(repair, in: document, navigator: navigator)
                    }
                    .help("Restore this output name in the draft. Check again to verify it.")
                } else {
                    Text(message).foregroundStyle(Theme.red).lineLimit(4).help(message).copyable(message)
                }
                PillButton(symbol: "chevron.left.forwardslash.chevron.right", title: "View Metal") {
                    showing = .metal
                    graphs.generate(document)
                }
            }
            Spacer(minLength: 0)
        }
        .font(Theme.label(12, .medium))
    }

    private var check: GraphStore.Check { graphs.checks[document.path] ?? GraphStore.Check() }
    private var trace: GraphStore.Trace { graphs.traces[document.path] ?? GraphStore.Trace() }

    var body: some View {
        let scene = GraphScene.build(document.value, types: check.types)
        EditorSurface {
            VStack(alignment: .leading, spacing: 10) {
                HStack(spacing: 10) {
                    Text(document.value["name"].stringValue ?? "Graph").font(Theme.display(24)).foregroundStyle(Theme.ink)
                    Chip(text: document.value["domain"].stringValue ?? "")
                    if graphs.editingName(document) {
                        Chip(text: "editing name", tint: Theme.gold)
                    } else if graphs.checks[document.path] == nil {
                        Chip(text: "checking", tint: Theme.muted)
                    } else if check.ok {
                        Chip(text: check.gpu ? "graph valid" : "valid", tint: Theme.green, dot: true)
                    } else {
                        Chip(text: "invalid", tint: Theme.red, dot: true).help(check.issue)
                    }
                    if document.isDirty { Chip(text: "edited", tint: Theme.gold, dot: true) }
                    if document.conflicted { Chip(text: "changed on disk", tint: Theme.amber, dot: true) }
                    if let blocked = graphs.entries.first(where: { $0.path == document.path })?.blocked, !blocked.isEmpty {
                        Chip(text: "cannot publish", tint: Theme.amber, dot: true)
                            .help("Generated code is out of sync with the graph compiler (\(blocked)). Rebuild before publishing.")
                    }
                    if let state = graphs.saving[document.path] { Chip(text: state, tint: Theme.blue, dot: true) }
                    Spacer(minLength: 0)
                    if !subjects.isEmpty {
                        ChoiceField(
                            options: ["trace"] + subjects.map(\.id), selected: followed ?? "trace",
                            titles: Dictionary([("trace", "Trace")] + subjects.enumerated().map { ($1.id, "Live · \($1.name) \($0 + 1)") }, uniquingKeysWith: { first, _ in first })
                        ) { followed = $0 == "trace" ? nil : $0 }
                        .help("Displays live runtime values per node for the selected entity.")
                    }
                    let examples = followed == nil ? graphs.examples(document) : []
                    if examples.count > 1 {
                        ChoiceField(options: examples, selected: examples[min(graphs.example[document.path] ?? 0, examples.count - 1)]) { name in
                            graphs.example[document.path] = examples.firstIndex(of: name) ?? 0
                        }
                        .help("Active trace preset")
                    } else if let only = examples.first {
                        Chip(text: only, tint: Theme.violet).help("Active trace preset")
                    }
                    Segments(
                        options: [(Showing.canvas, "Graph"), (Showing.cpp, "C++")] + (check.gpu ? [(Showing.metal, "Metal")] : []),
                        selection: showing, compact: true
                    ) { next in
                        showing = next
                        if next != .canvas { graphs.generate(document) }
                    }
                    if document.isDirty || graphs.editingName(document) {
                        PillButton(symbol: "arrow.uturn.backward", title: "Revert") { graphs.cancelName(document); document.revert() }
                        PillButton(symbol: "arrow.up.circle.fill", title: "Publish", prominent: true) { graphs.publish(document) { _ in } }
                            .disabled(checking || graphs.saving[document.path] != nil)
                            .help("Validate, save, and regenerate C++/Metal code under the build lock (⌘S).")
                    }
                }
                if check.gpu, graphs.shaderRecipe != nil { shaderBar }
                if !check.ok {
                    Text(check.issue).font(Theme.label(12, .medium)).foregroundStyle(Theme.red).lineLimit(3).copyable(check.issue)
                }
                if followed != nil {
                    let note = !liveIssue.isEmpty ? liveIssue : document.isDirty ? "Showing values from compiled binary (unsaved edits not reflected)" : live["running"].boolValue == false ? "Idle" : ""
                    if !note.isEmpty { Text(note).font(Theme.label(12)).foregroundStyle(Theme.amber).lineLimit(2) }
                }
                switch showing {
                case .canvas:
                    GraphCanvas(
                        scene: scene, selected: navigator.current?.member, values: values(in: scene),
                        operators: graphs.operators,
                        select: { id in
                            if let id, let box = scene.box(id) {
                                navigator.open(ObjectRef(.graphs, "node", document.path + "#" + id, title: box.name))
                            } else {
                                navigator.open(ObjectRef(.graphs, "graph", document.path, title: document.value["name"].stringValue ?? "Graph"))
                            }
                        },
                        move: { box, point in GraphEdits.move(document, box, to: point) },
                        connect: { from, to, port in GraphEdits.connect(document, from: from, to: to, port: port) },
                        unlink: { box, port in GraphEdits.unlink(document, box, port: port, type: scene.box(box.ports[port].source ?? "")?.type ?? "float") },
                        add: { op, arity, point in
                            if let id = GraphEdits.add(document, op: op, arity: arity, at: point) {
                                navigator.open(ObjectRef(.graphs, "node", document.path + "#node/" + id, title: id))
                            }
                        }
                    )
                    if followed != nil {
                        // The boxes are showing the game, so there is no line of time to scrub.
                        EmptyView()
                    } else if trace.samples > 1 {
                        TraceStrip(
                            curves: curves(in: scene), samples: trace.samples, sample: min(graphs.sample, trace.samples - 1),
                            interpreted: trace.interpreted, playing: playing, play: { playing.toggle() }
                        ) { graphs.sample = $0 }
                        // Plays the two seconds at their own speed, round and round, until paused.
                        .task(id: playing) {
                            while playing, !Task.isCancelled {
                                try? await Task.sleep(for: .milliseconds(33))
                                let count = graphs.traces[document.path]?.samples ?? 0
                                if count > 1 { graphs.sample = (graphs.sample + 2) % count }
                            }
                        }
                    }
                    if followed == nil, let difference = trace.difference {
                        Text(difference.title).font(Theme.label(12, .medium)).foregroundStyle(Theme.red).lineLimit(1)
                            .help(difference.detail).copyable(difference.title + ". " + difference.detail)
                    }
                    if followed == nil, !trace.issue.isEmpty {
                        Text(trace.issue).font(Theme.label(12)).foregroundStyle(Theme.amber).lineLimit(2)
                    }
                case .cpp, .metal:
                    let code = graphs.code[document.path]
                    ScrollView {
                        Text((showing == .cpp ? code?.cpp : code?.metal) ?? "Generating…")
                            .font(Theme.mono(11.5)).foregroundStyle(Theme.text).textSelection(.enabled)
                            .frame(maxWidth: .infinity, alignment: .leading).padding(12)
                    }
                    .background(RoundedRectangle(cornerRadius: 14, style: .continuous).fill(Theme.well))
                }
            }
            .padding(16)
        }
        .task(id: "\(game.connected)/\(game.methods.count)") { await findSubjects() }
        .task(id: followed) {
            live = .null
            liveIssue = ""
            while let followed, !Task.isCancelled {
                do {
                    live = try await game.ask("graph.live", ["graph": .string(name), "entity": .string(followed)])
                    liveIssue = ""
                } catch {
                    liveIssue = (error as? RemoteError)?.message ?? "\(error)"
                    if !game.connected { self.followed = nil }
                }
                try? await Task.sleep(for: .milliseconds(200))
            }
        }
        .onAppear { graphs.examine(document) }
        .onChange(of: document.working.text) {
            graphs.examine(document)
            if showing != .canvas { graphs.generate(document) }
        }
        .onChange(of: graphs.inputs[document.path]) { graphs.examine(document) }
        .onChange(of: graphs.example[document.path]) { graphs.examine(document) }
    }

    /// What the strip plots: the selected value first, then the graph's outputs.
    private func curves(in scene: GraphScene) -> [TraceStrip.Curve] {
        func numbers(_ column: String) -> [Double]? {
            guard let samples = trace.columns[column] else { return nil }
            let values = samples.compactMap { $0.boolValue.map { $0 ? 1.0 : 0.0 } ?? $0.doubleValue }
            return values.count == samples.count ? values : nil
        }
        var out: [TraceStrip.Curve] = []
        if let id = navigator.current?.member, let box = scene.box(id), box.role != .output, let values = numbers(box.name) {
            out.append(TraceStrip.Curve(id: id, name: box.name, tint: Theme.ink, values: values))
        }
        let palette = [Theme.gold, Theme.blue, Theme.violet, Theme.green, Color(hex: 0xFF9A4D), Color(hex: 0x1FE2C6)]
        for (index, box) in scene.boxes.filter({ $0.role == .output }).enumerated() {
            guard let values = numbers("@" + box.name) else { continue }
            out.append(TraceStrip.Curve(id: box.id, name: box.name, tint: palette[index % palette.count], values: values))
        }
        return out
    }

    /// What each box holds at the chosen moment of the trace.
    private func values(in scene: GraphScene) -> [String: String] {
        var out: [String: String] = [:]
        if followed != nil {
            for box in scene.boxes {
                let held = live[box.role == .output ? "outputs" : box.role == .input ? "inputs" : "nodes"][box.name]
                if !held.isNull { out[box.id] = Property.text(held) }
            }
            return out
        }
        for box in scene.boxes {
            let column = box.role == .output ? "@" + box.name : box.name
            guard let samples = trace.columns[column], samples.indices.contains(graphs.sample) else { continue }
            out[box.id] = Property.text(samples[graphs.sample])
        }
        return out
    }
}

// MARK: - Canvas

/// The graph as boxes and wires. Drag the background to move about, pinch or hold Command and
/// scroll to zoom, drag a box to move it, drag from a box's outlet to an inlet to wire it, and
/// double-click empty space to add a node there.
struct GraphCanvas: View {
    let scene: GraphScene
    let selected: String?
    let values: [String: String]
    let operators: [(name: String, arity: Int)]
    let select: (String?) -> Void
    let move: (GraphScene.Box, CGPoint) -> Void
    let connect: (GraphScene.Box, GraphScene.Box, Int) -> Void
    let unlink: (GraphScene.Box, Int) -> Void
    let add: (String, Int, CGPoint) -> Void

    @State private var pan = CGSize.zero
    @State private var panStart: CGSize?
    @State private var zoom: CGFloat = 1
    @State private var fitted = false
    @State private var dragging: (id: String, offset: CGSize)?
    @State private var wiring: (from: String, to: CGPoint)?
    @State private var adding: CGPoint?
    @State private var query = ""
    @State private var hovering = false
    @State private var scroll = ScrollWatch()
    /// The size of the canvas, for what happens outside a drawing.
    @State private var area = CGSize.zero

    var body: some View {
        GeometryReader { proxy in
            ZStack(alignment: .topLeading) {
                Dots(pan: pan, zoom: zoom)
                    .contentShape(Rectangle())
                    .gesture(
                        DragGesture(minimumDistance: 2)
                            .onChanged { drag in
                                let start = panStart ?? pan
                                if panStart == nil { panStart = pan }
                                pan = CGSize(width: start.width + drag.translation.width, height: start.height + drag.translation.height)
                            }
                            .onEnded { _ in panStart = nil }
                    )
                    .grabbable(panStart != nil)
                    .gesture(
                        SpatialTapGesture(count: 2).onEnded { tap in
                            adding = CGPoint(x: (tap.location.x - pan.width) / zoom, y: (tap.location.y - pan.height) / zoom)
                            query = ""
                        }
                    )
                    .onTapGesture {
                        adding = nil
                        select(nil)
                    }
                // Wires are drawn in the view's own space, so they stay sharp at any zoom and a graph
                // may extend in any direction.
                Canvas { context, _ in
                    let focused = selected.flatMap { scene.box($0) } != nil
                    // The wires of the selected box are drawn last, over the others.
                    for lit in [false, true] {
                        for wire in scene.wires where (!focused || wire.from == selected || wire.to == selected) == lit {
                            guard let from = scene.box(wire.from), let to = scene.box(wire.to) else { continue }
                            let rest: Double = from.role == .node ? 0.9 : 0.42
                            context.stroke(
                                GraphCanvas.curve(onScreen(from.outlet + offset(of: from.id)), onScreen(to.inlet(wire.port) + offset(of: to.id))),
                                with: .color(Operators.colour(of: wire.type).opacity(!focused ? rest : lit ? 1 : 0.18)),
                                style: StrokeStyle(lineWidth: max(1.2, (lit && focused ? 2.8 : 2.1) * zoom), lineCap: .round))
                        }
                    }
                    if let wiring, let from = scene.box(wiring.from) {
                        context.stroke(
                            GraphCanvas.curve(onScreen(from.outlet), onScreen(wiring.to)), with: .color(Theme.gold),
                            style: StrokeStyle(lineWidth: max(1.2, 2.2 * zoom), lineCap: .round, dash: [6, 5]))
                    }
                }
                .allowsHitTesting(false)
                ZStack(alignment: .topLeading) {
                    ForEach(scene.boxes) { box in
                        BoxView(
                            box: box, selected: selected == box.id, faded: !(near?.contains(box.id) ?? true), value: values[box.id],
                            unlink: { unlink(box, $0) },
                            wire: { point in wiring = point.map { (box.id, inGraph($0)) } },
                            drop: { point in
                                wiring = nil
                                if let target = inlet(at: inGraph(point)), let to = scene.box(target.box), to.id != box.id {
                                    connect(box, to, target.port)
                                }
                            }
                        )
                        .frame(width: box.size.width, height: box.size.height, alignment: .topLeading)
                        .offset(
                            x: box.position.x + offset(of: box.id).width + GraphCanvas.shift,
                            y: box.position.y + offset(of: box.id).height + GraphCanvas.shift)
                        .gesture(
                            DragGesture(minimumDistance: 3, coordinateSpace: .named("graph"))
                                .onChanged { dragging = (box.id, $0.translation) }
                                .onEnded { drag in
                                    dragging = nil
                                    move(box, CGPoint(x: box.position.x + drag.translation.width, y: box.position.y + drag.translation.height))
                                }
                        )
                        .onTapGesture { select(box.id) }
                        .clickable()
                    }
                }
                .frame(width: GraphCanvas.shift * 2, height: GraphCanvas.shift * 2, alignment: .topLeading)
                .coordinateSpace(.named("graph"))
                .scaleEffect(zoom, anchor: .topLeading)
                .offset(x: pan.width - GraphCanvas.shift * zoom, y: pan.height - GraphCanvas.shift * zoom)
                if let adding {
                    AddNode(query: $query, operators: operators) { op, arity in
                        add(op, arity, adding)
                        self.adding = nil
                    }
                    .offset(x: adding.x * zoom + pan.width, y: adding.y * zoom + pan.height)
                }
            }
            .frame(width: proxy.size.width, height: proxy.size.height, alignment: .topLeading)
            .clipShape(RoundedRectangle(cornerRadius: 14, style: .continuous))
            .background(RoundedRectangle(cornerRadius: 14, style: .continuous).fill(Theme.well))
            .overlay(alignment: .bottomTrailing) {
                HStack(spacing: 2) {
                    StepButton(symbol: "plus.square", label: "Add node", enabled: true) {
                        adding = CGPoint(x: (proxy.size.width / 2 - 120 - pan.width) / zoom, y: (proxy.size.height / 2 - 130 - pan.height) / zoom)
                        query = ""
                    }
                    StepButton(symbol: "minus", label: "Zoom out", enabled: true) { zoom(by: 0.8, in: proxy.size) }
                    Text("\(Int((zoom * 100).rounded()))%").font(Theme.mono(11)).foregroundStyle(Theme.text).frame(width: 44)
                    StepButton(symbol: "plus", label: "Zoom in", enabled: true) { zoom(by: 1.25, in: proxy.size) }
                    StepButton(symbol: "arrow.up.left.and.arrow.down.right", label: "Zoom to fit", enabled: true) { fit(into: proxy.size, whole: true) }
                }
                .padding(.horizontal, 6)
                .frame(height: 34)
                .glass(radius: 17, strength: 0.9)
                .padding(12)
            }
            .onContinuousHover { phase in
                if case .active = phase { hovering = true } else { hovering = false }
                scroll.active = hovering
            }
            .onChange(of: selected) { _, next in reveal(next, in: proxy.size) }
            .onChange(of: proxy.size, initial: true) { _, next in area = next }
            .onAppear {
                if !fitted {
                    fit(into: proxy.size)
                    reveal(selected, in: proxy.size)
                }
                scroll.start { delta, magnify in
                    if magnify != 0 {
                        zoom(by: 1 + magnify, in: area)
                    } else {
                        pan = CGSize(width: pan.width + delta.width, height: pan.height + delta.height)
                    }
                }
            }
            .onDisappear { scroll.stop() }
        }
    }

    private func offset(of id: String) -> CGSize {
        dragging?.id == id ? dragging?.offset ?? .zero : .zero
    }

    /// The selected box with everything wired to it, or nothing when no box is selected.
    private var near: Set<String>? {
        guard let selected, scene.box(selected) != nil else { return nil }
        var out: Set<String> = [selected]
        for wire in scene.wires where wire.from == selected || wire.to == selected {
            out.insert(wire.from)
            out.insert(wire.to)
        }
        return out
    }

    /// Brings a box into view when it is outside it, as when a link to it is followed.
    private func reveal(_ id: String?, in size: CGSize) {
        guard let id, let box = scene.box(id), size.width > 0 else { return }
        let frame = CGRect(origin: onScreen(box.position), size: CGSize(width: box.size.width * zoom, height: box.size.height * zoom))
        guard !CGRect(origin: .zero, size: size).insetBy(dx: 20, dy: 20).contains(frame) else { return }
        pan = CGSize(
            width: size.width / 2 - (box.position.x + box.size.width / 2) * zoom,
            height: size.height / 2 - (box.position.y + box.size.height / 2) * zoom)
    }

    /// The boxes sit in a large plane whose corner is far up and to the left of the graph's own
    /// origin, so a box at a negative position is still inside it.
    static let shift: CGFloat = 10000

    private func onScreen(_ point: CGPoint) -> CGPoint {
        CGPoint(x: point.x * zoom + pan.width, y: point.y * zoom + pan.height)
    }

    /// A point given in the plane of the boxes, in the graph's own coordinates.
    private func inGraph(_ point: CGPoint) -> CGPoint {
        CGPoint(x: point.x - GraphCanvas.shift, y: point.y - GraphCanvas.shift)
    }

    /// Frames the graph. When first opened it is shown no smaller than can be read, starting
    /// from its inputs; `whole` shows all of it whatever the size.
    private func fit(into size: CGSize, whole: Bool = false) {
        guard scene.bounds.width > 0, size.width > 0 else { return }
        fitted = true
        let all = min(1, min((size.width - 80) / scene.bounds.width, (size.height - 80) / scene.bounds.height))
        zoom = whole ? max(all, 0.2) : max(all, 0.7)
        let fits = scene.bounds.width * zoom <= size.width - 60
        pan = CGSize(
            width: fits ? (size.width - scene.bounds.width * zoom) / 2 - scene.bounds.minX * zoom : 30 - scene.bounds.minX * zoom,
            height: (size.height - scene.bounds.height * zoom) / 2 - scene.bounds.minY * zoom)
    }

    private func zoom(by factor: CGFloat, in size: CGSize) {
        let next = min(max(zoom * factor, 0.2), 1.4)
        // Keep the middle of the view where it is.
        let centre = CGPoint(x: (size.width / 2 - pan.width) / zoom, y: (size.height / 2 - pan.height) / zoom)
        zoom = next
        pan = CGSize(width: size.width / 2 - centre.x * next, height: size.height / 2 - centre.y * next)
    }

    /// The inlet nearest a point, if one is close enough to mean it.
    private func inlet(at point: CGPoint) -> (box: String, port: Int)? {
        var best: (box: String, port: Int, distance: CGFloat)?
        for box in scene.boxes where !box.ports.isEmpty {
            for index in box.ports.indices {
                let inlet = box.inlet(index)
                // Anywhere along the port's row counts, so a drop need not hit the dot.
                let dx = max(0, max(inlet.x - point.x - 12, point.x - (inlet.x + box.size.width)))
                let distance = hypot(dx, inlet.y - point.y)
                if distance < 14, distance < best?.distance ?? .infinity { best = (box.id, index, distance) }
            }
        }
        return best.map { ($0.box, $0.port) }
    }

    static func curve(_ from: CGPoint, _ to: CGPoint) -> Path {
        var path = Path()
        let reach = max(40, abs(to.x - from.x) / 2)
        path.move(to: from)
        path.addCurve(to: to, control1: CGPoint(x: from.x + reach, y: from.y), control2: CGPoint(x: to.x - reach, y: to.y))
        return path
    }
}

private func + (point: CGPoint, size: CGSize) -> CGPoint {
    CGPoint(x: point.x + size.width, y: point.y + size.height)
}

/// Two-finger scrolling and Command-scroll over the canvas. SwiftUI has no gesture for the scroll
/// wheel outside a scroll view, so the canvas listens for it while the pointer is over it.
final class ScrollWatch {
    var active = false
    private var monitor: Any?

    func start(_ handle: @escaping (CGSize, CGFloat) -> Void) {
        guard monitor == nil else { return }
        monitor = NSEvent.addLocalMonitorForEvents(matching: [.scrollWheel, .magnify]) { [weak self] event in
            guard let self, self.active else { return event }
            if event.type == .magnify {
                handle(.zero, event.magnification)
            } else if event.modifierFlags.contains(.command) {
                handle(.zero, event.scrollingDeltaY * 0.004)
            } else {
                handle(CGSize(width: event.scrollingDeltaX, height: event.scrollingDeltaY), 0)
            }
            return nil
        }
    }

    func stop() {
        if let monitor { NSEvent.removeMonitor(monitor) }
        monitor = nil
        active = false
    }

    deinit { stop() }
}

/// The dotted ground the graph sits on. It moves and scales with the graph.
private struct Dots: View {
    let pan: CGSize
    let zoom: CGFloat

    var body: some View {
        Canvas { context, size in
            let step = 47 * zoom
            guard step > 9 else { return }
            var x = pan.width.truncatingRemainder(dividingBy: step)
            while x < size.width {
                var y = pan.height.truncatingRemainder(dividingBy: step)
                while y < size.height {
                    context.fill(Path(ellipseIn: CGRect(x: x - 1, y: y - 1, width: 2, height: 2)), with: .color(Color.white.opacity(0.09)))
                    y += step
                }
                x += step
            }
        }
    }
}

/// One box: an input, an operator, a state, a spring or an output.
private struct BoxView: View {
    let box: GraphScene.Box
    let selected: Bool
    /// Stepped back because another box is selected and this one is not wired to it.
    var faded = false
    let value: String?
    let unlink: (Int) -> Void
    /// Called while a wire is being pulled from this box's outlet, with where its loose end is.
    let wire: (CGPoint?) -> Void
    let drop: (CGPoint) -> Void

    private var tint: Color {
        switch box.role {
        case .input: return Operators.colour(of: box.type)
        case .output: return Theme.gold
        case .state, .spring: return Theme.violet
        case .node: return Operators.tint(box.op)
        }
    }

    private var badge: String {
        switch box.role {
        case .node: return Operators.glyph(box.op)
        case .state: return "state"
        case .spring: return "spring"
        case .input: return "in"
        case .output: return "out"
        }
    }

    var body: some View {
        let slim = box.role == .input || box.role == .output
        ZStack(alignment: .topLeading) {
            RoundedRectangle(cornerRadius: slim ? 17 : 12, style: .continuous)
                .fill(Color(hex: 0x161A24))
                .overlay(
                    RoundedRectangle(cornerRadius: slim ? 17 : 12, style: .continuous)
                        .strokeBorder(selected ? Theme.gold : Color.white.opacity(0.12), lineWidth: selected ? 2 : 1)
                )
                .shadow(color: .black.opacity(0.5), radius: selected ? 14 : 8, y: 4)
            if slim {
                HStack(spacing: 8) {
                    if box.role == .output { Circle().fill(Operators.colour(of: box.type)).frame(width: 9, height: 9).offset(x: -5) }
                    Text(box.name).font(Theme.label(12, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                    Spacer(minLength: 4)
                    Text(value ?? (box.role == .input ? box.type : "")).font(Theme.mono(11)).foregroundStyle(tint).lineLimit(1)
                }
                .padding(.leading, box.role == .output ? 0 : 12)
                .padding(.trailing, box.role == .input ? 16 : 12)
                .frame(height: 34)
            } else {
                VStack(alignment: .leading, spacing: 0) {
                    HStack(spacing: 7) {
                        Text(badge)
                            .font(Theme.label(11, .bold))
                            .foregroundStyle(Color.black.opacity(0.82))
                            .padding(.horizontal, 5)
                            .frame(minWidth: 20, minHeight: 18)
                            .background(RoundedRectangle(cornerRadius: 6, style: .continuous).fill(tint))
                        Text(box.name).font(Theme.label(12.5, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                        Spacer(minLength: 2)
                        if let value { Text(value).font(Theme.mono(10.5)).foregroundStyle(Operators.colour(of: box.type)).lineLimit(1) }
                    }
                    .padding(.leading, 8)
                    .padding(.trailing, 14)
                    .frame(height: 30)
                    .background(
                        UnevenRoundedRectangle(topLeadingRadius: 12, topTrailingRadius: 12, style: .continuous).fill(tint.opacity(0.17)).padding(1)
                    )
                    .help(box.role == .node ? Operators.label(box.op) : "")
                    ForEach(Array(box.ports.enumerated()), id: \.offset) { index, port in
                        HStack(spacing: 6) {
                            Button {
                                if port.source != nil { unlink(index) }
                            } label: {
                                Circle()
                                    .fill(port.source == nil ? Color.white.opacity(0.18) : Theme.ink)
                                    .frame(width: 9, height: 9)
                            }
                            .buttonStyle(.studio)
                            .offset(x: -5)
                            .help(port.source == nil ? "" : "Unlink")
                            Text(port.label).font(Theme.label(11)).foregroundStyle(Theme.muted)
                            Spacer(minLength: 2)
                            Text(port.source == nil ? Property.text(port.value["uint"].isNull ? port.value : port.value["uint"]) : (port.value.stringValue ?? ""))
                                .font(Theme.mono(10.5))
                                .foregroundStyle(port.source == nil ? Theme.ink : Theme.text)
                                .lineLimit(1)
                        }
                        .padding(.trailing, 10)
                        .frame(height: 24)
                    }
                }
            }
            if box.role != .output {
                // The outlet: pull a wire from here.
                Circle()
                    .fill(Operators.colour(of: box.type))
                    .frame(width: 11, height: 11)
                    .overlay(Circle().strokeBorder(Color(hex: 0x161A24), lineWidth: 2))
                    .frame(width: 22, height: 22)
                    .contentShape(Rectangle())
                    .offset(x: box.size.width - 11, y: (box.role == .input ? 17 : 15) - 11)
                    .highPriorityGesture(
                        DragGesture(minimumDistance: 1, coordinateSpace: .named("graph"))
                            .onChanged { wire($0.location) }
                            .onEnded { drop($0.location) }
                    )
                    .help("Drag to connect to input port")
                    .grabbable()
            }
        }
        .opacity(faded ? 0.42 : 1)
    }
}

/// The trace as a strip to scrub or play: the selected value and every output across the two
/// seconds, each in its own range, with a playhead.
private struct TraceStrip: View {
    struct Curve: Identifiable {
        let id: String
        let name: String
        let tint: Color
        let values: [Double]
    }

    let curves: [Curve]
    let samples: Int
    let sample: Int
    /// Whether these values are the interpreter's, with the compiled ones still to come.
    let interpreted: Bool
    let playing: Bool
    let play: () -> Void
    let scrub: (Int) -> Void

    var body: some View {
        HStack(alignment: .center, spacing: 12) {
            RoundButton(symbol: playing ? "pause.fill" : "play.fill", label: playing ? "Pause" : "Play trace", size: 34, action: play)
            VStack(alignment: .leading, spacing: 3) {
                ForEach(curves.prefix(4)) { curve in
                    HStack(spacing: 6) {
                        Circle().fill(curve.tint).frame(width: 7, height: 7)
                        Text(curve.name).font(Theme.label(11, .medium)).foregroundStyle(Theme.text).lineLimit(1)
                        Spacer(minLength: 4)
                        Text(curve.values.indices.contains(sample) ? Property.text(JSON(curve.values[sample])) : "–")
                            .font(Theme.mono(11)).foregroundStyle(Theme.ink).lineLimit(1)
                    }
                }
            }
            .frame(width: 170)
            GeometryReader { proxy in
                Canvas { context, size in
                    // Drawn back to front, so the selected value's curve is on top.
                    for curve in curves.reversed() where curve.values.count > 1 {
                        let low = curve.values.min() ?? 0
                        let span = (curve.values.max() ?? 1) - low
                        var path = Path()
                        for (index, value) in curve.values.enumerated() {
                            let x = size.width * CGFloat(index) / CGFloat(curve.values.count - 1)
                            let level = span > 0 ? (value - low) / span : 0.5
                            let point = CGPoint(x: x, y: 7 + (size.height - 14) * CGFloat(1 - level))
                            if index == 0 { path.move(to: point) } else { path.addLine(to: point) }
                        }
                        context.stroke(path, with: .color(curve.tint), style: StrokeStyle(lineWidth: 1.6, lineCap: .round, lineJoin: .round))
                    }
                    let x = size.width * CGFloat(sample) / CGFloat(max(samples - 1, 1))
                    context.fill(Path(CGRect(x: x - 0.75, y: 0, width: 1.5, height: size.height)), with: .color(Theme.gold))
                }
                .contentShape(Rectangle())
                .gesture(
                    DragGesture(minimumDistance: 0).onChanged { drag in
                        let along = min(max(drag.location.x / max(proxy.size.width, 1), 0), 1)
                        scrub(Int((along * CGFloat(samples - 1)).rounded()))
                    }
                )
                .slides()
            }
            .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Theme.well))
            VStack(alignment: .trailing, spacing: 2) {
                Text(String(format: "%.2f s", Double(sample) / 60)).font(Theme.mono(12)).foregroundStyle(Theme.ink)
                Text("frame \(sample)").font(Theme.mono(10.5)).foregroundStyle(Theme.muted)
                // Its line is kept when it is not there, so the two above do not jump when the compiled values come.
                Text("Interpreted").font(Theme.label(10.5)).foregroundStyle(Theme.blue).opacity(interpreted ? 1 : 0)
                    .help(interpreted ? "Evaluated without compiling. The compiled trace replaces it when ready." : "")
                    .accessibilityHidden(!interpreted)
            }
            .frame(width: 64, alignment: .trailing)
        }
        .frame(height: 66)
    }
}

/// The list that opens where the canvas was double-clicked: type to find an operator, Return adds it.
private struct AddNode: View {
    @Binding var query: String
    let operators: [(name: String, arity: Int)]
    let pick: (String, Int) -> Void
    @FocusState private var focused: Bool

    private var matches: [(name: String, arity: Int)] {
        let all = operators.sorted { Operators.label($0.name) < Operators.label($1.name) }
        guard !query.isEmpty else { return all }
        return all.filter { Operators.label($0.name).localizedCaseInsensitiveContains(query) || $0.name.localizedCaseInsensitiveContains(query) }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            TextField("", text: $query, prompt: Text("Add node").foregroundStyle(Theme.muted))
                .textFieldStyle(.plain)
                .font(Theme.label(13))
                .foregroundStyle(Theme.ink)
                .focused($focused)
                .padding(.horizontal, 10)
                .frame(height: 30)
                .background(RoundedRectangle(cornerRadius: 9, style: .continuous).fill(Theme.well))
                .onSubmit { if let first = matches.first { pick(first.name, first.arity) } }
            ScrollView {
                VStack(alignment: .leading, spacing: 1) {
                    ForEach(matches, id: \.name) { op in
                        Button {
                            pick(op.name, op.arity)
                        } label: {
                            HStack(spacing: 8) {
                                RoundedRectangle(cornerRadius: 2).fill(Operators.tint(op.name)).frame(width: 4, height: 14)
                                Text(Operators.label(op.name)).font(Theme.label(12, .medium)).foregroundStyle(Theme.ink)
                                Spacer()
                                Text(Operators.group(op.name)).font(Theme.label(11)).foregroundStyle(Theme.muted)
                            }
                            .padding(.horizontal, 8)
                            .frame(height: 26)
                            .contentShape(Rectangle())
                        }
                        .buttonStyle(.studio)
                    }
                }
            }
            .frame(height: 220)
        }
        .padding(8)
        .frame(width: 240)
        .glass(radius: 14, strength: 0.92)
        .onAppear { focused = true }
    }
}

// MARK: - Inspecting graphs and their nodes

extension Studio {
    func searchGraphs() -> [SearchResult] {
        graphs.entries.map { entry in
            SearchResult(id: "graph-" + entry.name, title: entry.name, kind: "Graph · " + entry.domain, symbol: Editor.graphs.symbol) { [navigator] in
                navigator.open(ObjectRef(.graphs, "graph", entry.path, title: entry.name))
            }
        }
    }

    func inspectGraph(_ ref: ObjectRef) -> Inspection? {
        if ref.kind == "plan" { return inspectPlan(ref) }
        guard let document = documents.document(ref.container) else { return nil }
        let check = graphs.checks[document.path] ?? GraphStore.Check()
        let scene = GraphScene.build(document.value, types: check.types)
        let graph = document.value
        let trace = graphs.traces[document.path] ?? GraphStore.Trace()
        let moment = graphs.sample

        func traced(_ column: String) -> JSON {
            guard let samples = trace.columns[column], samples.indices.contains(moment) else { return .null }
            return samples[moment]
        }

        guard let member = ref.member, let box = scene.box(member) else {
            // The graph itself.
            var found = Inspection(kind: "Graph", title: graph["name"].stringValue ?? "Graph", subtitle: document.path)
            found.marks = [(graph["domain"].stringValue ?? "", Theme.blue)]
            if document.isDirty { found.marks.append(("edited", Theme.gold)) }
            if !check.ok { found.marks.append(("invalid", Theme.red)) }
            var properties: [Property] = [
                Property(id: "domain", label: "Domain", value: graph["domain"], kind: .choice(graphs.domains), editable: true),
                Property(id: "nodes", label: "Nodes", value: JSON(graph["nodes"].arrayValue?.count ?? 0), kind: .readout),
            ]
            for input in graph["inputs"].objectValue?.members ?? [] {
                properties.append(Property(
                    id: "inputs." + input.key, label: input.key, value: input.value, kind: .choice(["float", "float3", "uint", "bool"]),
                    group: "Inputs", editable: true))
            }
            for input in graph["inputs"].objectValue?.members ?? [] where input.value.stringValue == "float" || input.value.stringValue == "bool" {
                let held = graphs.inputs[document.path]?[input.key]
                properties.append(Property(
                    id: "try." + input.key, label: input.key, value: held ?? (input.value.stringValue == "bool" ? false : 0),
                    kind: input.value.stringValue == "bool" ? .toggle : .number(range: nil, integer: false), group: "Override inputs", editable: true))
            }
            for output in graph["outputs"].objectValue?.members ?? [] {
                properties.append(Property(
                    id: "outputs." + output.key, label: output.key, value: traced("@" + output.key), kind: .readout, group: "Outputs"))
            }
            properties += usedBy(graph["uuid"].stringValue ?? "")
            found.properties = properties
            found.change = { [graphs] property, value in
                if property.id == "domain" {
                    GraphEdits.set(document, [.key("domain")], value)
                } else if property.id.hasPrefix("inputs.") {
                    GraphEdits.set(document, [.key("inputs"), .key(String(property.id.dropFirst(7)))], value)
                } else if property.id.hasPrefix("try.") {
                    var held = graphs.inputs[document.path] ?? JSONObject()
                    held[String(property.id.dropFirst(4))] = value
                    graphs.inputs[document.path] = held
                }
            }
            if document.isDirty {
                found.actions = [
                    InspectionAction(id: "Publish", symbol: "arrow.up.circle.fill", prominent: true) { [graphs] in graphs.publish(document) { _ in } },
                    InspectionAction(id: "Revert", symbol: "arrow.uturn.backward") { document.revert() },
                ]
            }
            found.actions.append(InspectionAction(id: "Add input", symbol: "plus") { [navigator] in
                if let name = GraphEdits.addInput(document) {
                    navigator.open(ObjectRef(.graphs, "node", document.path + "#input/" + name, title: name))
                }
            })
            found.actions.append(InspectionAction(id: "Source", symbol: "doc.text") { [workspace] in
                NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: workspace.path(document.path))])
            })
            return found
        }

        // One box of the graph.
        let kinds: [GraphScene.Role: String] = [.input: "Input", .node: Operators.label(box.op), .state: "State", .spring: "Spring", .output: "Output"]
        var found = Inspection(kind: kinds[box.role] ?? "Node", title: box.name, tint: box.role == .node ? Operators.tint(box.op) : nil)
        if !box.type.isEmpty { found.marks = [(box.type, Operators.colour(of: box.type))] }
        var properties: [Property] = []
        if box.role == .node {
            properties.append(Property(id: "id", label: "Name", value: .string(box.name), kind: .text, editable: true))
            let alike = graphs.operators.filter { $0.arity == box.ports.count }.map(\.name)
            var operation = Property(id: "op", label: "Operator", value: .string(box.op), kind: .choice(alike.isEmpty ? [box.op] : alike), editable: true)
            operation.titles = Dictionary(alike.map { ($0, Operators.label($0)) }, uniquingKeysWith: { first, _ in first })
            properties.append(operation)
        }
        if box.role == .output {
            properties.append(Property(id: "outputName", label: "Name", value: .string(box.name), kind: .text,
                                       help: "The name callers use. Renaming leaves the value and its source intact.", editable: true))
            if let problem = document.problem { found.note = problem }
        }
        if box.role == .input {
            properties.append(Property(id: "type", label: "Type", value: .string(box.type), kind: .choice(["float", "float3", "uint", "bool"]), editable: true))
        }
        for (index, port) in box.ports.enumerated() {
            let label = port.label.isEmpty ? "Source" : port.label
            if let source = port.source, let from = scene.box(source) {
                properties.append(Property(
                    id: "port.\(index)", label: label, value: port.value,
                    kind: .reference(ObjectRef(.graphs, "node", document.path + "#" + source, title: from.name)), group: "Inputs"))
            } else if case .bool = port.value {
                properties.append(Property(id: "port.\(index)", label: label, value: port.value, kind: .toggle, group: "Inputs", editable: true))
            } else if !port.value["uint"].isNull {
                properties.append(Property(
                    id: "port.\(index)", label: label, value: port.value["uint"], kind: .number(range: nil, integer: true), group: "Inputs", editable: true))
            } else {
                properties.append(Property(
                    id: "port.\(index)", label: label, value: port.value, kind: .number(range: nil, integer: false), group: "Inputs", editable: true))
            }
        }
        let now = traced(box.role == .output ? "@" + box.name : box.name)
        if !now.isNull {
            properties.append(Property(id: "value", label: "Frame \(moment)", value: now, kind: .readout, group: "Trace"))
        }
        found.properties = properties
        if let index = found.properties.firstIndex(where: { $0.id == "id" || $0.id == "outputName" }) {
            found.properties[index].pendingText = graphs.nameField(document, box, navigator)
        }
        found.change = { [graphs] property, value in
            if let pending = property.pendingText, let name = value.stringValue {
                pending.wrappedValue = name
                graphs.finishName(document)
            } else if property.id == "op" {
                GraphEdits.set(document, box.path + [.key("op")], value)
            } else if property.id == "type" {
                GraphEdits.set(document, box.path, value)
            } else if property.id.hasPrefix("port."), let index = Int(property.id.dropFirst(5)), box.ports.indices.contains(index) {
                let wasUnsigned = !box.ports[index].value["uint"].isNull
                GraphEdits.set(document, box.ports[index].path, wasUnsigned ? JSON(pairs: ["uint": value]) : value)
            }
        }
        let home = ObjectRef(.graphs, "graph", document.path, title: graph["name"].stringValue ?? "Graph")
        if box.role != .output {
            // Its value becomes one of the graph's results.
            found.actions.append(InspectionAction(id: "Expose as output", symbol: "arrow.right.to.line") { [navigator] in
                if let name = GraphEdits.expose(document, box) {
                    navigator.open(ObjectRef(.graphs, "node", document.path + "#output/" + name, title: name))
                }
            })
        }
        if box.role == .node {
            found.actions.append(InspectionAction(id: "Delete", symbol: "trash", tint: Theme.red) { [navigator] in
                GraphEdits.delete(document, box, in: scene)
                navigator.open(home)
            })
        } else if box.role == .input || box.role == .output {
            found.actions.append(InspectionAction(id: "Remove", symbol: "trash", tint: Theme.red) { [navigator] in
                GraphEdits.removeEnd(document, box, in: scene)
                navigator.open(home)
            })
        }
        return found
    }
}
