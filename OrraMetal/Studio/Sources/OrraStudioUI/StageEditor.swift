import AppKit
import OrraKit
import SwiftUI
import simd

/// The stage: a scene a person lays out and directs. Things are put down in the picture and moved by hand,
/// what drives them is drawn on the shot's own time underneath, and the engine performs the result after
/// every change.
struct StageEditor: View {
    let studio: Studio
    private let store: StageStore
    private let navigator: StudioNavigator
    @State private var filter = ""
    /// The parts of the list that are folded open: what can be added, and the other stages.
    @State private var unfolded: Set<String> = []
    /// The system whose kinds are listed under its heading, to add another of them.
    @State private var adding: String?
    @State private var naming = ""
    /// What the pointer is over in the picture.
    @State private var pointer = StagePointer.ground

    init(studio: Studio) {
        self.studio = studio
        store = studio.stage
        navigator = studio.navigator
    }

    /// The item that is selected, when the selection is on the stage that is open.
    private var selected: String? {
        guard let ref = navigator.current, ref.kind == "item", ref.container == store.path else { return nil }
        return ref.member
    }

    private func select(_ id: String?) {
        guard let path = store.path else { return }
        if let id, let item = store.stage.item(id) {
            navigator.open(ObjectRef(.stage, "item", path + "#" + id, title: item.name.isEmpty ? id : item.name))
            // Something that is of one moment is looked at in that moment: a pose shows the body posed.
            if !store.playing, let field = store.catalog.kind(item.kind)?.time, let at = store.value(item, field.name).doubleValue {
                store.seconds = min(max(at, 0), store.stage.seconds)
            }
        } else {
            navigator.open(ObjectRef(.stage, "stage", path, title: StageFiles.title(path)))
        }
    }

    var body: some View {
        HStack(alignment: .top, spacing: Theme.gap) {
            if navigator.sidebarOpen { shelf }
            if store.path == nil {
                EditorSurface { opening }
            } else {
                VStack(spacing: Theme.gap) {
                    EditorSurface { picture }
                    StageTimeline(store: store, selected: selected, select: select)
                        .resizableHeight(navigator.panes, "stage.timeline", usual: 236, range: 120...720)
                        .glass(strength: 0.6)
                        .takesMouse()
                }
            }
        }
        .onAppear {
            store.onSelect = { id in select(id) }
            store.start()
            follow()
        }
        .onChange(of: navigator.current) { follow() }
        .onChange(of: store.files) { follow() }
        // Escape lets go of a thing that was about to be put down.
        .onKeyPress(.escape) {
            guard store.armed != nil else { return .ignored }
            store.armed = nil
            store.armedStarter = nil
            return .handled
        }
        .onKeyPress(.space) {
            guard store.path != nil else { return .ignored }
            if store.playing { store.pause() } else { store.play() }
            return .handled
        }
    }

    /// Opens the stage the selection is on, or the last one worked on, or the first there is.
    private func follow() {
        if let ref = navigator.current, ref.kind == "stage" || ref.kind == "item" {
            store.open(ref.container)
        } else if store.path == nil, let first = store.files.first {
            navigator.open(ObjectRef(.stage, "stage", first, title: StageFiles.title(first)))
        }
    }

    // MARK: The picture

    @ViewBuilder private var picture: some View {
        let scene = scene()
        ZStack(alignment: .topLeading) {
            StageViewport(
                scene: scene, select: select,
                move: { handle, at in store.send(.set(handle.item, handle.steps, .array([.number(at.x), .number(at.y), .number(at.z)]))) },
                reshape: { grip, value in store.send(.set(grip.item, grip.steps, value)) },
                extend: { at in
                    guard let item = selected.flatMap({ store.stage.item($0) }), let trail = store.catalog.kind(item.kind)?.trail else { return }
                    // On the level of the place before it, so a rail laid at head height stays there.
                    let entries = store.value(item, trail.list.name).arrayValue ?? []
                    let height = entries.last?[trail.place.name].arrayValue?.last?.doubleValue ?? trail.place.usual.arrayValue?.last?.doubleValue ?? 0
                    store.send(.set(item.id, [.key(trail.list.name), .index(entries.count)], .object([trail.place.name: .array([.number(at.x), .number(at.y), .number(height)])])))
                },
                place: { at in
                    guard let kind = store.armed else { return }
                    store.add(kind, from: store.armedStarter, at: at)
                    if !NSEvent.modifierFlags.contains(.shift) {
                        store.armed = nil
                        store.armedStarter = nil
                    }
                },
                drop: { text, at in dropped(text, at) },
                point: { pointer = $0 })
            .pointerStyle(pointer.style)
            HStack(spacing: 8) {
                Chip(text: "Layout view").help(
                    "Drag the ground to turn the view; Option-drag turns it from anywhere.\n"
                        + "Right- or middle-drag, Shift-drag or two fingers slide it. Pinch or the wheel brings it nearer.\n"
                        + "Drag a place to move it over the ground; Control-drag raises or lowers it.")
                if let performance = store.performance, !performance.camera.isEmpty {
                    Segments(options: [(false, "Free"), (true, "Camera")], selection: store.throughCamera, compact: true) { store.throughCamera = $0 }
                        .frame(width: 150)
                }
                if let kind = store.armed {
                    Chip(text: "Click to place \(store.armedStarter?.name ?? StageWords.name(kind.role).lowercased())", tint: Theme.gold, dot: true)
                        .help("Hold ⇧ to place multiple. Press Esc to cancel.")
                }
                Spacer(minLength: 0)
                switch store.state {
                case .starting: Chip(text: "Starting", tint: Theme.amber, dot: true)
                case .failed(let why): Chip(text: "Host unresponsive", tint: Theme.red, dot: true).help(why)
                case .off: Chip(text: "Host offline", tint: Theme.muted, dot: true)
                case .on: EmptyView()
                }
                if !store.refusal.isEmpty { Chip(text: store.refusal, tint: Theme.red, dot: true) }
                if let performance = store.performance, performance.hasSafetyViolation {
                    SafetyViolationChip(violations: performance.safetyViolations)
                }
            }
            .padding(12)
            if store.stage.items.isEmpty {
                EmptyNote(symbol: "theatermasks", text: "Add an item to begin").allowsHitTesting(false)
            }
            if let layer = store.layerShown {
                StageLayerLegend(layer: layer, title: StageFieldWords.title(store.catalog, layer.request))
                    .padding(12)
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .bottomLeading)
            }
        }
    }

    /// What the picture shows at the moment the playhead is on.
    private func scene() -> StageScene {
        let performance = store.performance, frame = store.frame, selected = selected
        var out = StageScene()
        out.stage = store.path ?? ""
        out.armed = store.armed != nil
        if let layer = store.layerShown, let index = layer.index(at: frame) {
            out.layer = StageLayerShown(performed: store.performed, layer: layer, index: index)
        }
        for item in store.stage.items {
            guard let kind = store.catalog.kind(item.kind) else { continue }
            let stance = store.stance(item, kind, frame: frame), at = stance.at
            if item.id == selected {
                out.extends = kind.trail != nil
                // Every place the selected thing holds can be taken hold of, and every number of it that is a shape.
                out.handles = stance.places.map { StageScene.Handle(item: item.id, steps: $0.steps, at: $0.at) }
                out.grips = stance.grips
            }
            var shapes = performance?.shapes[item.id] ?? []
            if let limbs = performance?.limbs(item.id, at: frame), !limbs.isEmpty {
                shapes.append(StagePerformance.Shape(form: "segments", tone: "limbs", points: limbs))
            }
            guard at != nil || !shapes.isEmpty else { continue }
            var thing = StageScene.Thing(id: item.id, title: item.name.isEmpty ? item.id : item.name, sort: kind.sort, tone: kind.tone, at: at, shapes: shapes)
            thing.selected = item.id == selected
            thing.beam = stance.beam
            thing.facing = stance.facing
            // What the engine gave no lines is drawn by the shapes that are all there is to see of it.
            if !thing.selected, shapes.isEmpty { thing.look = stance.look }
            thing.faulty = !(performance?.faults(of: item.id).isEmpty ?? true)
            thing.weight = performance?.value(item.id, "weight", at: frame) ?? 0
            if thing.selected {
                thing.trail = store.trail(item.id)
                thing.heldTrail = store.trail(item.id, held: true)
            }
            if let held = store.held, let was = held.point(item.id, "positionCm", at: held.frame(at: store.seconds)), let at, simd_distance(was, at) > 1 { thing.ghost = was }
            if let forward = performance?.point(item.id, "forward", at: frame), let up = performance?.point(item.id, "up", at: frame) {
                thing.lens = StageScene.Lens(
                    forward: forward, up: up, focalMm: performance?.value(item.id, "focalLengthMm", at: frame) ?? 35,
                    sensorMm: performance?.value(item.id, "sensorWidthMm", at: frame) ?? 36, focusCm: performance?.value(item.id, "focusDistanceCm", at: frame) ?? 350)
            }
            if let mesh = performance?.texts[item.id]?["mesh"] {
                thing.mesh = mesh
                thing.scale = performance?.point(item.id, "scale", at: frame) ?? SIMD3(1, 1, 1)
                if let turn = performance?.point(item.id, "turn", at: frame), let real = performance?.value(item.id, "turn.w", at: frame) {
                    thing.turn = SIMD4(turn.x, turn.y, turn.z, real)
                }
            }
            if store.throughCamera, item.id == performance?.camera, thing.lens != nil { out.eye = thing }
            out.things.append(thing)
        }
        return out
    }

    /// Something dragged onto the ground: a kind from the shelf, or a file from anywhere.
    private func dropped(_ text: String, _ at: SIMD3<Double>) {
        if text.hasPrefix(StageEditor.dragged) {
            let parts = text.dropFirst(StageEditor.dragged.count).split(separator: "|", maxSplits: 1, omittingEmptySubsequences: false).map(String.init)
            guard let kind = store.catalog.kind(parts.first ?? "") else { return }
            store.add(kind, from: store.starters.first { $0.path == (parts.count > 1 ? parts[1] : "") }, at: at)
            return
        }
        // A file from anywhere: it becomes a thing of whichever kind stands for files of that sort.
        let ending = (text as NSString).pathExtension.lowercased()
        if text.hasPrefix("/"), let kind = store.catalog.kinds.first(where: { $0.file?.files?.contains(ending) ?? false }) {
            store.add(kind, at: at, file: text)
        } else if text.hasPrefix("/") {
            store.refuse("Unsupported file type: .\(ending)")
        }
    }

    static let dragged = "orra-stage-kind:"

    // MARK: Before a stage is open

    private var opening: some View {
        VStack(spacing: 18) {
            Image(systemName: "theatermasks").font(.system(size: 40, weight: .light)).foregroundStyle(Theme.gold)
            Text("Stage").font(Theme.display(34)).foregroundStyle(Theme.ink)
            HStack(spacing: 8) {
                StageText(text: naming, prompt: "New stage name") { naming = $0 }.frame(width: 220)
                PillButton(symbol: "plus", title: "New", prominent: true) { make() }
            }
            if !store.files.isEmpty {
                VStack(spacing: 2) {
                    ForEach(store.files, id: \.self) { path in
                        ListRow(title: StageFiles.title(path), note: path.hasPrefix(StageService.shipped) ? "example" : "") {
                            navigator.open(ObjectRef(.stage, "stage", path, title: StageFiles.title(path)))
                        }
                    }
                }
                .frame(width: 300)
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }

    private func make() {
        let name = naming.trimmingCharacters(in: .whitespaces)
        guard let made = store.create(name.isEmpty ? "Untitled" : name) else { return }
        naming = ""
        navigator.open(ObjectRef(.stage, "stage", made, title: StageFiles.title(made)))
    }

    // MARK: The shelf

    /// One list and one field: what is on the stage, then what can be added to it, then the other stages. The field
    /// looks through all three at once, so finding a thing, adding one and going elsewhere are the same gesture.
    private var shelf: some View {
        EditorSidebar(prompt: "Find or add", filter: $filter, reveal: selected) {
            things
            palette
            StageFieldsPart(store: store, filter: filter, open: shows("fields")) { fold("fields") }
            stages
        }
    }

    private func matches(_ text: String) -> Bool { filter.isEmpty || text.localizedCaseInsensitiveContains(filter) }

    /// Whether a folding part of the list shows what is in it: when it was opened, and always while looking for something.
    private func shows(_ part: String) -> Bool { !filter.isEmpty || unfolded.contains(part) }

    private func fold(_ part: String) {
        if unfolded.contains(part) { unfolded.remove(part) } else { unfolded.insert(part) }
    }

    /// What a system can add to a stage.
    private func makers(of owner: String) -> [StageKind] { store.catalog.kinds.filter { $0.owner == owner && $0.fault.isEmpty } }

    /// Takes a kind up to be put down in the picture, or adds it at once when it stands nowhere.
    private func take(_ kind: StageKind) {
        if kind.place != nil {
            store.armed = store.armed == kind && store.armedStarter == nil ? nil : kind
            store.armedStarter = nil
        } else {
            store.add(kind, from: nil)
        }
    }

    @ViewBuilder private var things: some View {
        // Under the engine system each thing belongs to, in the order the engine lists its systems. A system's
        // plus lists what it can add right there, so adding another light is done where the lights are.
        let known = store.stage.items.compactMap { item in store.catalog.kind(item.kind).map { (item, $0) } }
        let present = Set(known.map(\.1.owner))
        let owners = store.catalog.kinds.map(\.owner).reduce(into: [String]()) { if present.contains($1), !$0.contains($1) { $0.append($1) } }
        ForEach(owners, id: \.self) { owner in
            let title = StageCatalog.ownerTitle(owner)
            let rows = known.filter { $0.1.owner == owner && matches($0.0.name + " " + $0.0.id + " " + StageWords.name($0.1.role) + " " + title) }
            if !rows.isEmpty {
                let makers = makers(of: owner)
                HStack(spacing: 0) {
                    SectionTitle(title: title, note: "\(rows.count)")
                    if !makers.isEmpty {
                        let lit = adding == owner || (makers.count == 1 && store.armed == makers[0])
                        Button {
                            // With only one thing to add there is nothing to choose from.
                            if makers.count == 1 { take(makers[0]) } else { adding = adding == owner ? nil : owner }
                        } label: {
                            Image(systemName: "plus").font(.system(size: 9, weight: .bold)).rotationEffect(.degrees(adding == owner ? 45 : 0))
                                .foregroundStyle(lit ? Theme.gold : Theme.muted).frame(width: 22, height: 22).contentShape(Rectangle())
                        }
                        .buttonStyle(.studio)
                        .padding(.top, 6)
                        .help("Add to \(title.lowercased())")
                        .accessibilityLabel("Add to \(title)")
                    }
                }
                if adding == owner, filter.isEmpty {
                    VStack(spacing: 0) { ForEach(makers) { StageKindRow(store: store, kind: $0, starter: nil) } }
                        .background(RoundedRectangle(cornerRadius: Theme.rowRadius, style: .continuous).fill(Theme.well))
                        .padding(.bottom, 6)
                }
                ForEach(rows, id: \.0.id) { item, kind in
                    let itemFaults = store.performance?.faults(of: item.id) ?? []
                    let hasSafety = itemFaults.contains(where: \.isSafetyViolation)
                    let faulty = !itemFaults.isEmpty
                    ListRow(
                        title: item.name.isEmpty ? item.id : item.name,
                        note: hasSafety ? "WCAG safety" : faulty ? "fault" : StageWords.name(kind.role).lowercased(),
                        mark: faulty ? Theme.red : StageScene.tint(tone: kind.tone), symbol: StageWords.symbol(sort: kind.sort), selected: item.id == selected
                    ) { select(item.id) }
                    .id(item.id)
                }
            }
        }
        // What is in the file and this engine has no kind for is said, and left alone.
        ForEach(store.stage.items.filter { store.catalog.kind($0.kind) == nil && !store.catalog.isEmpty }) { item in
            ListRow(title: item.name.isEmpty ? item.id : item.name, note: "unknown kind", mark: Theme.red, selected: item.id == selected) { select(item.id) }
        }
    }

    /// What can be added, under the engine system that owns each kind. Open by itself on an empty stage, where
    /// adding is all there is to do.
    @ViewBuilder private var palette: some View {
        let owners = store.catalog.kinds.map(\.owner).reduce(into: [String]()) { if !$0.contains($1) { $0.append($1) } }
        let open = shows("add") || store.stage.items.isEmpty
        if store.path != nil {
            if filter.isEmpty {
                FoldTitle(title: "Add", note: store.catalog.isEmpty ? "" : "\(store.catalog.kinds.count)", open: open) { fold("add") }
            }
            if open, store.catalog.isEmpty {
                Text(store.state == .starting ? "Loading catalog…" : "Catalog unavailable").font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.horizontal, 12).padding(.top, 6)
            }
            if open {
                ForEach(owners, id: \.self) { owner in
                    let groupTitle = StageCatalog.ownerTitle(owner)
                    let kinds = store.catalog.kinds.filter { $0.owner == owner && matches(StageWords.name($0.role) + " " + $0.type + " " + $0.kind + " " + groupTitle) }
                    if !kinds.isEmpty {
                        SectionTitle(title: filter.isEmpty ? groupTitle : "Add · " + groupTitle, note: "\(kinds.count)")
                        ForEach(kinds) { kind in
                            StageKindRow(store: store, kind: kind, starter: nil)
                            ForEach(store.starters.filter { $0.kind == kind.kind && matches($0.name) }) { starter in
                                StageKindRow(store: store, kind: kind, starter: starter)
                            }
                        }
                    }
                }
            }
        }
    }

    /// The other stages, and a place to name a new one.
    @ViewBuilder private var stages: some View {
        let found = store.files.filter { matches(StageFiles.title($0)) }
        if filter.isEmpty {
            FoldTitle(title: "Stages", note: "\(store.files.count)", open: shows("stages")) { fold("stages") }
        } else if !found.isEmpty {
            SectionTitle(title: "Stages", note: "\(found.count)")
        }
        if shows("stages") {
            if filter.isEmpty {
                HStack(spacing: 6) {
                    StageText(text: naming, prompt: "New stage") { naming = $0 }
                    Button { make() } label: {
                        Image(systemName: "plus").font(.system(size: 11, weight: .bold)).foregroundStyle(Theme.onGold).frame(width: 24, height: 24).background(Circle().fill(Theme.gold))
                    }
                    .buttonStyle(.studio)
                    .help("Create stage")
                }
                .padding(.horizontal, 4)
                .padding(.bottom, 6)
            }
            ForEach(found, id: \.self) { path in
                ListRow(title: StageFiles.title(path), note: path.hasPrefix(StageService.shipped) ? "example" : "", mark: path == store.path ? Theme.gold : nil, selected: path == store.path) {
                    navigator.open(ObjectRef(.stage, "stage", path, title: StageFiles.title(path)))
                }
            }
        }
    }
}

/// A kind of thing in the shelf, or one a person kept to start from. A click takes it up, to be put down in
/// the picture, or adds it at once when it stands nowhere. It can also be dragged in.
private struct StageKindRow: View {
    let store: StageStore
    let kind: StageKind
    let starter: StageStarter?
    @State private var hovering = false

    /// What a drag of the row carries: the kind, and the file of what it starts from.
    private var carried: String { StageEditor.dragged + kind.kind + "|" + (starter?.path ?? "") }
    private var about: String {
        guard kind.fault.isEmpty else { return kind.fault }
        // What the host says a kind does and does not do is said with its name.
        let said = kind.rules["description"].stringValue.map { kind.type + " · " + $0 } ?? kind.type
        guard let starter else { return said }
        return said + " · " + starter.path
    }

    var body: some View {
        let taken = store.armed == kind && store.armedStarter == starter
        let pillar = kind.pillar.isEmpty ? nil : StageWords.pillar(kind.pillar)
        Button {
            if kind.place != nil {
                store.armed = taken ? nil : kind
                store.armedStarter = taken ? nil : starter
            } else {
                store.add(kind, from: starter)
            }
        } label: {
            HStack(spacing: 9) {
                Image(systemName: StageWords.symbol(sort: kind.sort)).font(.system(size: 12, weight: .semibold))
                    .foregroundStyle(pillar?.tint ?? StageScene.tint(tone: kind.tone)).frame(width: 18)
                Text(starter?.name ?? StageWords.name(kind.role)).font(Theme.label(13, taken ? .bold : .regular)).foregroundStyle(taken ? Theme.gold : starter == nil ? Theme.ink : Theme.text).lineLimit(1)
                Spacer(minLength: 4)
                if let pillar, starter == nil { Text(pillar.title.lowercased()).font(Theme.label(11)).foregroundStyle(Theme.muted) }
                if starter != nil { Text("preset").font(Theme.label(11)).foregroundStyle(Theme.muted) }
            }
            .padding(.leading, starter == nil ? 10 : 26)
            .padding(.trailing, 10)
            .frame(height: 30)
            .background(RoundedRectangle(cornerRadius: Theme.rowRadius, style: .continuous).fill(taken ? Theme.gold.opacity(0.14) : hovering ? Theme.hover : Color.clear))
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
        .draggable(carried)
        .help(about)
    }
}

// MARK: - The inspector

extension Studio {
    func inspectStage(_ ref: ObjectRef) -> Inspection? {
        let store = stage
        guard store.path == ref.container else { return Inspection(kind: "Stage", title: ref.title) }
        let select: (String?) -> Void = { [navigator] id in
            guard let path = store.path else { return }
            if let id, let item = store.stage.item(id) {
                navigator.open(ObjectRef(.stage, "item", path + "#" + id, title: item.name.isEmpty ? id : item.name))
            } else {
                navigator.open(ObjectRef(.stage, "stage", path, title: StageFiles.title(path)))
            }
        }
        guard ref.kind == "item", let id = ref.member, let item = store.stage.item(id) else {
            var found = Inspection(kind: "Stage", title: StageFiles.title(ref.container), subtitle: ref.container)
            if store.isDirty { found.marks.append(("unsaved", Theme.amber)) }
            found.extra = AnyView(StageSummary(store: store, select: select))
            return found
        }
        guard let kind = store.catalog.kind(item.kind) else {
            var found = Inspection(kind: item.kind, title: item.name.isEmpty ? item.id : item.name, tint: Theme.red)
            found.note = "Unknown stage kind: \(item.kind)"
            found.actions = [InspectionAction(id: "Remove", symbol: "trash", tint: Theme.red) { store.send(.remove(item.id)) }]
            return found
        }
        let faults = store.performance?.faults(of: item.id) ?? []
        let safetyFaults = faults.filter(\.isSafetyViolation)
        let otherFaults = faults.filter { !$0.isSafetyViolation }
        var found = Inspection(
            kind: StageWords.name(kind.role), title: item.name.isEmpty ? item.id : item.name, subtitle: kind.type,
            tint: kind.pillar.isEmpty ? StageScene.tint(tone: kind.tone) : StageWords.pillar(kind.pillar).tint)
        if !kind.pillar.isEmpty { found.marks.append((StageWords.pillar(kind.pillar).title.lowercased(), StageWords.pillar(kind.pillar).tint)) }
        if let said = kind.rules["description"].stringValue { found.note = said }
        if !safetyFaults.isEmpty { found.marks.append(("WCAG safety", Theme.red)) }
        if !otherFaults.isEmpty { found.marks.append((otherFaults.count == 1 ? "fault" : "\(otherFaults.count) faults", Theme.red)) }
        found.actions = [
            InspectionAction(id: "Duplicate", symbol: "plus.square.on.square") {
                var copy = item
                copy.id = store.stage.freshId(for: kind)
                store.send(.add(copy))
            },
            InspectionAction(id: "Save preset", symbol: "tray.and.arrow.down") {
                StageStarter.keep(item, in: store.workspaceForKit)
                store.rescan()
            },
            InspectionAction(id: "Remove", symbol: "trash", tint: Theme.red) { store.send(.remove(item.id)) },
        ]
        found.extra = AnyView(
            VStack(alignment: .leading, spacing: 12) {
                ForEach(safetyFaults) { fault in
                    SafetyViolationCard(fault: fault)
                }
                ForEach(otherFaults) { fault in
                    Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.red, text: (fault.path.isEmpty ? "" : StageWords.field(fault.path).label + " ") + fault.message)
                }
                HStack(spacing: 10) {
                    Text("Name").font(Theme.label(12)).foregroundStyle(Theme.text)
                    Spacer(minLength: 6)
                    StageText(text: item.name, prompt: item.id) { store.send(.rename(item.id, to: $0)) }.frame(width: 190)
                }
                .padding(12)
                .card()
                StageForm(store: store, item: item, kind: kind, open: { select($0) })
                StageMeasured(store: store, item: item.id)
                // A thing that has causes of its own, such as a light, lists them here.
                if let field = store.catalog.targets[kind.owner], store.catalog.kinds.contains(where: { each in
                    if case .reference(let kinds)? = each.field(field)?.form { return each.owner == kind.owner && kinds.contains(kind.kind) }
                    return false
                }) {
                    StageDriveAll(store: store, owner: kind.owner, target: item.id, select: select)
                }
            })
        return found
    }
}

/// The stage as a whole: how it stands with the engine, and what is driven. This is also where anything the
/// engine can drive is found and given a cause.
private struct StageSummary: View {
    let store: StageStore
    let select: (String?) -> Void
    @State private var query = ""

    var body: some View {
        let performance = store.performance
        VStack(alignment: .leading, spacing: 12) {
            if let performance {
                ForEach(performance.safetyViolations) { fault in
                    SafetyViolationCard(fault: fault)
                }
                ForEach(performance.faults.filter { $0.item.isEmpty && !$0.isSafetyViolation }) { fault in
                    Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.red, text: (fault.path.isEmpty ? "" : fault.path + " ") + fault.message)
                }
            }
            ForEach(store.catalog.faults, id: \.self) { fault in
                Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: fault)
            }
            HStack(spacing: 8) {
                StatTile(value: "\(store.stage.items.count)", label: "Items")
                StatTile(value: Property.trimmed(store.stage.seconds), label: "Seconds")
                if let performance { StatTile(value: "\(performance.events.count)", label: "Events") }
            }
            ForEach(store.catalog.params.keys.sorted().filter { store.catalog.targets[$0] == nil }, id: \.self) { owner in
                StageDrive(store: store, owner: owner, target: nil, select: select, query: $query)
            }
        }
    }
}

/// The same for one thing, with the words typed kept beside it.
private struct StageDriveAll: View {
    let store: StageStore
    let owner: String
    let target: String
    let select: (String?) -> Void
    @State private var query = ""

    var body: some View { StageDrive(store: store, owner: owner, target: target, select: select, query: $query) }
}

/// Everything one system can drive. With nothing typed it lists what is driven now; typing finds any value
/// the engine has, and each of its causes is one press away.
private struct StageDrive: View {
    let store: StageStore
    let owner: String
    /// The one thing these causes act on, for a system whose causes each name one.
    let target: String?
    let select: (String?) -> Void
    @Binding var query: String

    var body: some View {
        let groups = store.catalog.params[owner] ?? []
        let all = groups.flatMap { group in group.params.map { (group.name, $0) } }
        // What a person has given a cause. What only moves because the engine couples it to something else is
        // on the timeline, and is counted here.
        let moving = store.performance?.values[target ?? owner] ?? [:]
        let driven = all.filter { !store.drivers(of: $0.1.name, owner: owner, target: target).isEmpty }
        let coupled = all.filter { store.drivers(of: $0.1.name, owner: owner, target: target).isEmpty && (moving[StageDrive.read($0.1.name, target)]?.moves ?? false) }.count
        let found = query.isEmpty ? driven : all.filter { StageWords.field($0.1.name).label.localizedCaseInsensitiveContains(query) || StageWords.name($0.0).localizedCaseInsensitiveContains(query) }
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 8) {
                Text("Drive").font(Theme.label(15, .bold)).foregroundStyle(Theme.ink)
                Text("\(all.count)").font(Theme.label(11)).foregroundStyle(Theme.muted).help("Automatable engine parameters")
                Spacer(minLength: 0)
            }
            WellField(symbol: "magnifyingglass", prompt: "Filter parameters", text: $query)
            if found.isEmpty {
                Text(query.isEmpty ? "No driven parameters" : "No matching parameters").font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.vertical, 4)
            }
            ForEach(found.prefix(query.isEmpty ? 40 : 14), id: \.1.name) { group, param in
                StageDriveRow(store: store, owner: owner, target: target, group: group, param: param, offering: !query.isEmpty, select: select)
            }
            if found.count > 14, !query.isEmpty {
                Text("\(found.count - 14) more — filter to narrow results").font(Theme.label(11)).foregroundStyle(Theme.muted)
            }
            if query.isEmpty, coupled > 0 {
                Text("\(coupled) engine-driven").font(Theme.label(11)).foregroundStyle(Theme.muted)
                    .help("Engine-driven parameters (e.g., blast reactions). Shown on timeline.")
            }
        }
        .padding(12)
        .card()
    }

    /// The name the engine keeps a value under: the show's by the parameter's own name, a thing's by the same
    /// name as a field, which begins small.
    static func read(_ param: String, _ target: String?) -> String {
        target == nil ? param : param.prefix(1).lowercased() + param.dropFirst()
    }
}

private struct StageDriveRow: View {
    let store: StageStore
    let owner: String
    let target: String?
    let group: String
    let param: StageParam
    /// Whether the causes it could be given are shown without being asked for.
    let offering: Bool
    let select: (String?) -> Void
    @State private var hovering = false

    var body: some View {
        let words = StageWords.field(param.name)
        let drivers = store.drivers(of: param.name, owner: owner, target: target)
        let now = store.performance?.value(target ?? owner, StageDrive.read(param.name, target), at: store.frame)
        let bounded = param.most > param.least
        VStack(alignment: .leading, spacing: 5) {
            HStack(spacing: 8) {
                Text(words.label).font(Theme.label(13, .medium)).foregroundStyle(Theme.ink).lineLimit(1)
                    .help("\(param.name) · \(StageWords.name(group))" + (bounded ? " · \(Property.trimmed(param.least)) to \(Property.trimmed(param.most))" : "") + (param.blend.isEmpty ? "" : " · blend: \(param.blend)"))
                Spacer(minLength: 4)
                if now != nil || bounded {
                    Text(Property.brief(now ?? param.usual) + (words.unit.isEmpty ? "" : " " + words.unit)).font(Theme.mono(12))
                        .foregroundStyle(bounded && (now.map { abs($0 - param.usual) > 1e-6 } ?? false) ? Theme.gold : Theme.muted).monospacedDigit()
                }
            }
            HStack(spacing: 5) {
                // The causes it has. Each shows the thing behind it.
                ForEach(drivers, id: \.item.id) { item, kind in
                    let pillar = StageWords.pillar(kind.pillar)
                    Button { select(item.id) } label: {
                        HStack(spacing: 4) {
                            Image(systemName: pillar.symbol).font(.system(size: 9, weight: .bold))
                            Text(item.name.isEmpty ? pillar.title : item.name).font(Theme.label(11, .bold)).lineLimit(1)
                        }
                        .foregroundStyle(pillar.tint)
                        .padding(.horizontal, 8)
                        .frame(height: 22)
                        .background(Capsule().fill(pillar.tint.opacity(0.16)))
                    }
                    .buttonStyle(.studio)
                    .help("\(StageWords.name(kind.role)) · \(kind.type)")
                }
                Spacer(minLength: 0)
                // The causes it could be given, one press each.
                if hovering || offering {
                    ForEach(store.catalog.drivers(of: owner).filter { !$0.param.isEmpty }) { kind in
                        let pillar = StageWords.pillar(kind.pillar)
                        Button { drive(with: kind, now ?? param.usual) } label: {
                            Image(systemName: pillar.symbol).font(.system(size: 10, weight: .bold)).foregroundStyle(pillar.tint)
                                .frame(width: 24, height: 22).background(Capsule().strokeBorder(pillar.tint.opacity(0.45), lineWidth: 1))
                        }
                        .buttonStyle(.studio)
                        .help("Add \(StageWords.name(kind.role).lowercased()) (\(pillar.title))")
                    }
                }
            }
        }
        .padding(.vertical, 5)
        .contentShape(Rectangle())
        .onHover { hovering = $0 }
    }

    /// Gives the value a new cause of one kind, set up so that it does something at once: naming the value,
    /// starting from what the value is now, and standing where the camera is.
    private func drive(with kind: StageKind, _ now: Double) {
        var values = JSONObject()
        if let target, let field = store.catalog.targets[owner], kind.field(field) != nil { values[field] = .string(target) }
        if let field = kind.field(kind.param) {
            switch field.form {
            case .choice:
                values[kind.param] = .string(param.name)
            case .list:
                var entry = JSONObject()
                for member in field.members {
                    if case .choice(let options) = member.form, options.contains(param.name) {
                        entry[member.name] = .string(param.name)
                    } else if case .toggle = member.form, member.key == "enabled" {
                        entry[member.name] = true
                    } else if case .number = member.form, member.key.hasSuffix("Value") {
                        entry[member.name] = .number(now)
                    }
                }
                values[kind.param] = .array([.object(entry)])
            default:
                break
            }
        }
        for field in kind.fields {
            // A curve begins with one key, at the moment shown, holding the value as it is.
            if let curve = field.curve, field.runsOnShot({ kind.field($0)?.usual ?? .null }) {
                values[field.name] = .array([JSON(pairs: [curve.along: .number((store.seconds * 100).rounded() / 100), curve.amount: .number(now)])])
            }
            if case .number = field.form, field.key == "targetValue" { values[field.name] = .number(now) }
        }
        if let camera = store.performance?.camera, !camera.isEmpty, let at = store.performance?.point(camera, "positionCm", at: store.frame) {
            store.add(kind, from: StageStarter(path: "", kind: kind.kind, name: "", values: .object(values)), at: at)
        } else {
            store.add(kind, from: StageStarter(path: "", kind: kind.kind, name: "", values: .object(values)))
        }
    }
}

/// High-contrast viewport badge flagging WCAG 2.3.1 / ITU-R BT.1702 photosensitive flash or reduced-motion safety violations.
private struct SafetyViolationChip: View {
    let violations: [StagePerformance.Fault]

    var body: some View {
        HStack(spacing: 6) {
            Image(systemName: "exclamationmark.shield.fill")
                .font(.system(size: 11, weight: .bold))
            Text(violations.count == 1 ? "WCAG SAFETY VIOLATION" : "WCAG SAFETY · \(violations.count)")
                .font(Theme.display(11.5))
                .tracking(0.8)
        }
        .foregroundStyle(Theme.ink)
        .padding(.horizontal, 10)
        .padding(.vertical, 4)
        .background(
            Capsule()
                .fill(Theme.red.opacity(0.88))
                .overlay(Capsule().strokeBorder(Theme.ink.opacity(0.35), lineWidth: 1))
        )
        .help(violations.map(\.message).joined(separator: "\n"))
    }
}

/// Dedicated safety alert card rendered at the top of the Stage inspector whenever a WCAG or reduced-motion fault fires.
private struct SafetyViolationCard: View {
    let fault: StagePerformance.Fault

    var body: some View {
        HStack(alignment: .top, spacing: 10) {
            Image(systemName: "exclamationmark.shield.fill")
                .font(.system(size: 15, weight: .bold))
                .foregroundStyle(Theme.red)
                .padding(.top, 1)
            VStack(alignment: .leading, spacing: 3) {
                HStack(spacing: 6) {
                    Text("WCAG 2.3.1 / SAFETY VIOLATION")
                        .font(Theme.display(11))
                        .tracking(0.9)
                        .foregroundStyle(Theme.red)
                    if !fault.item.isEmpty {
                        Text(fault.item)
                            .font(Theme.mono(10.5))
                            .foregroundStyle(Theme.muted)
                    }
                }
                Text((fault.path.isEmpty ? "" : StageWords.field(fault.path).label + ": ") + fault.message)
                    .font(Theme.label(12.5, .medium))
                    .foregroundStyle(Theme.ink)
                    .fixedSize(horizontal: false, vertical: true)
            }
            Spacer(minLength: 0)
        }
        .padding(11)
        .background(
            RoundedRectangle(cornerRadius: 12, style: .continuous)
                .fill(Theme.red.opacity(0.16))
                .overlay(RoundedRectangle(cornerRadius: 12, style: .continuous).strokeBorder(Theme.red.opacity(0.65), lineWidth: 1.2))
        )
    }
}
