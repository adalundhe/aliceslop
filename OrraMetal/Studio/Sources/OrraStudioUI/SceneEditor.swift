import AppKit
import OrraKit
import SwiftUI

/// The scene: the game's picture in the middle, everything in it listed on the left, the
/// transport underneath. In the game's own window the picture is the game itself.
struct SceneEditor: View {
    let studio: Studio
    private let navigator: StudioNavigator
    private let game: StudioModel
    private let runs: RunsModel
    private let motion: MotionStore
    @State private var filter = ""
    /// Kinds of entity whose whole list is showing, not only its first few, and the folding parts of the list
    /// that are open.
    @State private var unfolded: Set<String> = []

    init(studio: Studio) {
        self.studio = studio
        navigator = studio.navigator
        game = studio.game
        runs = studio.runs
        motion = studio.motion
    }

    /// Whether a page of the scene's own is open in place of the picture.
    private var paged: Bool { navigator.current.map { current in StudioNavigator.scenePages.contains { $0.ref.kind == current.kind } } ?? false }

    /// Whether the page a session is started from shows: no game runs, and nothing else of the scene's is open.
    /// The map is that page then, since a place on it is where a session can start.
    private var starting: Bool { !game.connected && (!paged || navigator.current?.kind == "map") }

    var body: some View {
        if starting { StartPage(studio: studio) } else { scene }
    }

    private var scene: some View {
        HStack(alignment: .top, spacing: Theme.gap) {
            if navigator.sidebarOpen { outliner }
            VStack(spacing: Theme.gap) {
                if paged {
                    EditorSurface {
                        switch navigator.current?.kind {
                        case "map": MapPage(studio: studio, store: studio.city, game: game, navigator: navigator)
                        case "fight": FightPage(studio: studio, store: studio.fight, game: game)
                        default: PosePage(studio: studio, store: motion, game: game, navigator: navigator)
                        }
                    }
                    if game.connected { Dock(studio: studio, navigator: navigator, game: game) }
                } else {
                    ViewportReadouts(game: game)
                    ViewCaption(game: game)
                    if studio.host == .game { WorldOverlay(world: studio.world, game: game, navigator: navigator) } else { Spacer(minLength: 0) }
                    if studio.host == .app {
                        VStack(spacing: 12) {
                            Text(game.paused ? "Paused" : "Running").font(Theme.display(64)).foregroundStyle(Theme.ink)
                            PillButton(symbol: "macwindow", title: "Show game", prominent: true) { showGame() }
                        }
                        Spacer(minLength: 0)
                    }
                    Dock(studio: studio, navigator: navigator, game: game)
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
        }
        .onAppear {
            game.listsScene = true
            motion.rescan(studio.workspace)
            watch()
        }
        .onDisappear { game.listsScene = false }
        .onChange(of: navigator.current) { watch() }
        .onChange(of: game.owners) { watch() }
    }

    /// Keeps fresh what is on screen: the player and camera, which the picture's read-outs show.
    private func watch() {
        game.watched = navigator.current?.kind == "map" ? ["player.get", "camera.get", "world.here"] : ["player.get", "camera.get"]
        game.watchedEntity = navigator.current.flatMap { $0.kind == "entity" ? $0.key : nil }
        game.watchedComponent = navigator.current.flatMap { $0.kind == "component" ? $0.key : nil }
    }

    private func showGame() {
        guard let pid = game.about["pid"].intValue, let app = NSRunningApplication(processIdentifier: pid_t(pid)) else { return }
        app.activate()
    }

    private func shows(_ text: String) -> Bool {
        filter.isEmpty || text.localizedCaseInsensitiveContains(filter)
    }

    /// Whether a folding part of the list shows what is in it: when it was opened, and always while looking
    /// for something, so one field finds an entity, a component, a system or a place alike.
    private func open(_ part: String) -> Bool { !filter.isEmpty || unfolded.contains(part) }

    /// The heading of a folding part. While something is being looked for it is a plain heading, since the part
    /// is open whatever was chosen.
    @ViewBuilder private func heading(_ part: String, _ title: String, _ count: Int) -> some View {
        if filter.isEmpty {
            FoldTitle(title: title, note: "\(count)", open: unfolded.contains(part)) { unfolded.formSymmetricDifference([part]) }
        } else {
            SectionTitle(title: title, note: "\(count)")
        }
    }

    private func selected(_ kind: String, _ key: String) -> Bool {
        navigator.current?.kind == kind && navigator.current?.key == key
    }

    private var outliner: some View {
        EditorSidebar(prompt: "Filter scene", filter: $filter) {
            if filter.isEmpty {
                SectionTitle(title: "Views")
                ForEach(StudioNavigator.scenePages, id: \.ref.id) { page in
                    ListRow(title: page.ref.title, note: page.note, mark: Theme.gold, selected: selected(page.ref.kind, page.ref.key)) { navigator.open(page.ref) }
                }
            }
            let takes = motion.saved.filter { shows($0.name) }
            if !takes.isEmpty {
                heading("motion", "Motion", takes.count)
                if open("motion") {
                    ForEach(takes.prefix(60), id: \.path) { take in
                        ListRow(title: take.name, selected: selected("pose", take.path)) { navigator.open(ObjectRef(.scene, "pose", take.path, title: take.name)) }
                    }
                }
            }
            let actors = game.entities.isEmpty ? game.actors.filter { shows($0.name) } : []
            if !actors.isEmpty {
                SectionTitle(title: "Characters", note: "\(game.actors.count)")
                ForEach(actors) { actor in
                    let player = actor.family == "player"
                    ListRow(
                        title: actor.name, note: actor.family, mark: player ? Theme.gold : nil, selected: selected("actor", actor.id)
                    ) { navigator.open(ObjectRef(.scene, "actor", actor.id, title: actor.name)) }
                }
            }
            // Entities, grouped by what the game says each one is. A long group shows its first few
            // until it is unfolded; filtering looks through all of it.
            let kinds = game.entities.map(\.kind).reduce(into: [String]()) { if !$0.contains($1) { $0.append($1) } }
            ForEach(kinds, id: \.self) { kind in
                let members = game.entities.filter { $0.kind == kind && shows($0.name) }
                if !members.isEmpty {
                    let all = unfolded.contains(kind) || !filter.isEmpty || members.count <= 8
                    SectionTitle(title: Property.name(kind).label, note: "\(members.count)")
                    ForEach(members.prefix(all ? 400 : 6)) { entity in
                        ListRow(
                            title: entity.name, note: entity.components.count == 1 ? "1 component" : "\(entity.components.count) components",
                            selected: selected("entity", entity.id)
                        ) { navigator.open(ObjectRef(.scene, "entity", entity.id, title: entity.name)) }
                    }
                    if !all {
                        Button {
                            unfolded.insert(kind)
                        } label: {
                            Text("\(members.count - 6) more").font(Theme.label(12, .medium)).foregroundStyle(Theme.gold)
                                .padding(.leading, 26).frame(maxWidth: .infinity, minHeight: 24, alignment: .leading).contentShape(Rectangle())
                        }
                        .buttonStyle(.studio)
                    }
                }
            }
            if game.entityTotal > game.entities.count {
                Text("First \(game.entities.count) of \(game.entityTotal) entities").font(Theme.label(11)).foregroundStyle(Theme.muted).padding(.horizontal, 10)
            }
            // The rest is one step away until it is wanted, and found by the same field as the entities.
            let types = game.componentTypes.filter { shows($0.name) || shows(ComponentType.title($0.name)) }
            if !types.isEmpty {
                heading("components", "Components", types.count)
                if open("components") {
                    ForEach(types) { type in
                        ListRow(
                            title: ComponentType.title(type.name), note: "\(type.count)", mark: type.count > 0 ? Theme.blue : nil,
                            selected: selected("component", type.name)
                        ) { navigator.open(ObjectRef(.scene, "component", type.name, title: ComponentType.title(type.name))) }
                        .help(type.name)
                    }
                }
            }
            // What an entity can be asked: the typed messages the game's systems send to one another.
            let messages = game.messageTypes.filter { shows($0.name) || shows($0.title) }
            if !messages.isEmpty {
                heading("messages", "Messages", messages.count)
                if open("messages") {
                    ForEach(messages) { message in
                        ListRow(
                            title: message.title, note: message.method.isEmpty ? "" : "tool", mark: message.method.isEmpty ? nil : Theme.gold,
                            selected: selected("message", message.name)
                        ) { navigator.open(ObjectRef(.scene, "message", message.name, title: message.title)) }
                        .help(message.summary.isEmpty ? message.name : message.summary)
                    }
                }
            }
            let owners = game.owners.filter { shows($0.title) }
            if !owners.isEmpty {
                heading("systems", "Systems", owners.count)
                if open("systems") {
                    ForEach(owners) { owner in
                        ListRow(title: owner.title, note: owner.setter == nil ? "" : "editable", selected: selected("live", owner.name)) {
                            navigator.open(ObjectRef(.scene, "live", owner.name, title: owner.title))
                        }
                    }
                }
            }
            let places = game.places.filter { $0.kind == "place" && shows($0.name) }
            if !places.isEmpty {
                heading("places", "Places", places.count)
                if open("places") { ForEach(places) { place in placeRow(place) } }
            }
            let encounters = game.places.filter { $0.kind != "place" && shows($0.name) }
            if !encounters.isEmpty {
                heading("encounters", "Encounters", encounters.count)
                if open("encounters") { ForEach(encounters) { place in placeRow(place) } }
            }
        }
    }

    private func placeRow(_ place: Place) -> some View {
        let here = place.name == game.currentPlace
        return ListRow(
            title: place.name, note: here ? "here" : "", mark: here ? Theme.blue : nil, selected: selected("place", String(place.id))
        ) { navigator.open(ObjectRef(.scene, "place", String(place.id), title: place.name)) }
    }
}

// MARK: - Inspecting what is in the scene

extension Studio {
    func inspectScene(_ ref: ObjectRef) -> Inspection? {
        switch ref.kind {
        case "live":
            guard let owner = game.owners.first(where: { $0.name == ref.key }) else { return nil }
            return inspect(owner: owner)
        case "pose":
            return inspectPose()
        case "map":
            return inspectCity()
        case "fight":
            var found = Inspection(kind: "Player", title: game.player["name"].stringValue ?? "Player")
            guard game.connected else { return found }
            found.marks = [("live", Theme.green)]
            // Her effort has a card of its own below.
            found.properties = Property.readouts(game.player).filter { $0.group != "Effort" }
            found.extra = AnyView(VStack(spacing: 8) { EffortCard(effort: game.player["effort"]); MuscleCard(game: game) })
            return found
        case "actor":
            guard let actor = game.actors.first(where: { $0.id == ref.key }) else { return nil }
            var found = Inspection(kind: actor.family.capitalized, title: actor.name, marks: [("live", Theme.green)])
            if actor.family == "player" {
                found.properties = Property.readouts(game.player)
                found.extra = AnyView(EffortCard(effort: game.player["effort"]))
            } else {
                found.properties = Property.readouts(actor.fields)
            }
            return found
        case "component":
            guard let type = game.componentTypes.first(where: { $0.name == ref.key }) else { return nil }
            var found = Inspection(kind: "Component", title: ComponentType.title(type.name), subtitle: type.name, marks: [("live", Theme.green)])
            found.note = type.summary
            var properties = [Property(id: "count", label: "Entities", value: JSON(type.count), kind: .readout)]
            if !type.traits.isEmpty {
                properties.append(Property(
                    id: "traits", label: "Traits", value: .string(type.traits.map { ComponentType.title($0) }.joined(separator: ", ")), kind: .readout,
                    help: "What a system looks for when it does not care which component this is: " + type.traits.joined(separator: ", ")))
            }
            for name in type.answers {
                properties.append(Property(
                    id: "answers." + name, label: MessageType.title(name), value: .null,
                    kind: .reference(ObjectRef(.scene, "message", name, title: MessageType.title(name))), help: name, group: "Receives"))
            }
            for field in type.fields {
                let named = Property.name(field.key)
                let kind = field.value["type"].stringValue ?? (field.value["enum"].isNull ? "value" : "choice")
                properties.append(Property(
                    id: "field." + field.key, label: named.label, value: .string(named.unit.isEmpty ? kind : kind + " · " + named.unit), kind: .readout,
                    help: field.value["description"].stringValue ?? "", group: "Fields"))
            }
            for entity in game.carriers.prefix(60) {
                properties.append(Property(
                    id: "entity." + entity.id, label: entity.name, value: .null,
                    kind: .reference(ObjectRef(.scene, "entity", entity.id, title: entity.name)),
                    group: game.carrierTotal > 60 ? "Entities · first 60 of \(game.carrierTotal)" : "Entities"))
            }
            found.properties = properties
            return found
        case "entity":
            let detail = game.entity
            // The lists hold the first few hundred. One that is in neither is known by what the game says of it.
            guard let summary = (game.entities + game.carriers).first(where: { $0.id == ref.key }) ?? EntitySummary(detail: detail, id: ref.key) else {
                var waiting = Inspection(kind: "Entity", title: ref.title, subtitle: ref.key)
                waiting.note = game.connected ? "Loading…" : "Game offline"
                return waiting
            }
            var found = Inspection(kind: summary.kind.capitalized, title: summary.name, subtitle: summary.id, marks: [("live", Theme.green)])
            var properties: [Property] = []
            if !detail["position"].isNull {
                properties.append(Property(id: "position", label: "Position", value: detail["position"], kind: .readout, unit: "cm"))
            }
            // One group per component. A component built on a resource links to its record.
            for component in detail["components"].arrayValue ?? [] {
                let type = component["type"].stringValue ?? "Component"
                if let uuid = component["resource"]["uuid"].stringValue, let target = resources.targets[uuid],
                    let table = resources.tables.first(where: { $0.name == target.table })
                {
                    properties.append(Property(
                        id: type + ".resource", label: "Record", value: .string(uuid),
                        kind: .reference(ObjectRef(.resources, "record", table.path + "#" + target.record, title: "\(target.table).\(target.record)")),
                        group: ComponentType.title(type)))
                }
                // Each component leads to everything else that carries it.
                let named = ComponentType.title(type)
                let carried = game.componentTypes.first { $0.name == type }?.count ?? 0
                properties.append(Property(
                    id: type + ".type", label: "On", value: .null,
                    kind: .reference(ObjectRef(.scene, "component", type, title: carried == 1 ? "1 entity" : "\(carried) entities")), help: type, group: named))
                properties += Property.readouts(component["fields"], group: named, prefix: type + "/")
            }
            // What it can be asked: the messages its components answer between them. The game says so itself;
            // one that does not is worked out from who answers what.
            let asked = detail["messages"].arrayValue?.compactMap(\.stringValue) ?? game.messageTypes.filter { $0.answered(by: summary.components) }.map(\.name)
            for name in asked {
                properties.append(Property(
                    id: "asked." + name, label: MessageType.title(name), value: .null,
                    kind: .reference(ObjectRef(.scene, "message", name, title: MessageType.title(name))),
                    help: game.messageTypes.first { $0.name == name }?.summary ?? name, group: "Messages"))
            }
            // The player is also what the game reports about its character: effort, speed, actions.
            if summary.kind == "player" {
                properties += Property.readouts(game.player, group: "Player", prefix: "player/")
                found.extra = AnyView(EffortCard(effort: game.player["effort"]))
            } else {
                // What the game lets be changed about this one.
                found.extra = AnyView(EntityControls(game: game, entity: summary.id).id(summary.id))
            }
            if properties.isEmpty {
                properties = summary.components.map { Property(id: $0, label: $0, value: "", kind: .readout, group: "Components") }
            }
            found.properties = properties
            return found
        case "message":
            guard let message = game.messageTypes.first(where: { $0.name == ref.key }) else { return nil }
            var found = Inspection(kind: message.closed ? "Message" : "Open message", title: message.title, subtitle: message.name, marks: [("live", Theme.green)])
            found.note = message.summary
            var properties = [
                Property(id: "reply", label: "Reply", value: .string(message.reply), kind: .readout, help: "What comes back, after each receiver in turn has added to it"),
                Property(id: "error", label: "Error", value: .string(message.error), kind: .readout, help: "What a receiver gives when it refuses, which ends the fold there"),
                Property(id: "services", label: "Needs", value: .string(message.services), kind: .readout, help: "What the receivers are handed to answer with"),
            ]
            if let owner = game.owners.first(where: { !message.method.isEmpty && message.method.hasPrefix($0.name + ".") }) {
                properties.append(Property(
                    id: "method", label: "Sent by", value: .null, kind: .reference(ObjectRef(.scene, "live", owner.name, title: message.method)),
                    help: "The method of the game that sends this for a tool"))
            }
            // In the order they answer: each is given what the ones before it made of the reply.
            let answering = message.requireAll ? "Receivers · all needed" : "Receivers · any"
            for (index, receiver) in message.receivers.enumerated() {
                properties.append(Property(
                    id: "receiver." + receiver.name, label: "\(index + 1)", value: receiver.described ? .null : .string(ComponentType.title(receiver.name)),
                    kind: receiver.described ? .reference(ObjectRef(.scene, "component", receiver.name, title: ComponentType.title(receiver.name))) : .readout,
                    help: receiver.described ? receiver.name : receiver.name + ", which the game does not describe", group: answering))
            }
            let able = game.entities.filter { message.answered(by: $0.components) }
            for entity in able.prefix(40) {
                properties.append(Property(
                    id: "entity." + entity.id, label: entity.name, value: .null,
                    kind: .reference(ObjectRef(.scene, "entity", entity.id, title: entity.name)),
                    group: able.count > 40 ? "Entities · first 40 of \(able.count)" : "Entities"))
            }
            found.properties = properties
            return found
        case "place":
            guard let place = game.places.first(where: { String($0.id) == ref.key }) else { return nil }
            var found = Inspection(kind: place.kind.capitalized, title: place.name)
            found.properties = [
                Property(id: "number", label: "Number", value: JSON(place.id), kind: .readout),
                Property(id: "here", label: "Player here", value: .bool(place.name == game.currentPlace), kind: .readout),
            ]
            if game.canRelocate {
                found.actions = [InspectionAction(id: "Go", symbol: "arrow.right.circle.fill", prominent: true) { [game] in game.go(to: place) }]
            } else {
                found.marks = [("fixed session", Theme.amber)]
            }
            return found
        default:
            return nil
        }
    }

    /// One live system: what it reports, what can be set, what can be done. Built entirely from
    /// the methods the game publishes for it.
    func inspect(owner: LiveOwner) -> Inspection {
        var found = Inspection(kind: "System", title: owner.title, subtitle: owner.name + ".*", marks: [("live", Theme.green)])
        let state = game.reading(owner.name + ".get")
        var editable: Set<String> = []
        if let setter = owner.setter {
            let fields = Property.editable(schema: setter.params, values: state)
            editable = Set(fields.map(\.id))
            found.properties += fields
        }
        for read in owner.reads {
            let verb = String(read.name.split(separator: ".").last ?? "")
            let group = verb == "get" ? "" : Property.name(verb).label
            found.properties += Property.readouts(game.reading(read.name), group: group, prefix: read.name + "/")
                .filter { property in
                    let key = String(property.id.split(separator: "/").last ?? "")
                    // A field that can be set is shown once, and so is the list of what it may be.
                    return !(verb == "get" && (editable.contains(key) || (key.hasSuffix("s") && editable.contains(String(key.dropLast())))))
                }
        }
        found.change = { [game] property, value in game.set(owner.name, property.id, value) }
        let simple = owner.actions.filter { $0.properties.isEmpty }
        found.actions = simple.map { method in
            let verb = Property.name(String(method.name.split(separator: ".").last ?? "")).label
            return InspectionAction(
                id: verb, symbol: method.access == "destructive" ? "xmark.circle.fill" : "bolt.fill",
                tint: method.access == "destructive" ? Theme.red : nil
            ) { [game] in game.call(method.name) { _ in game.read(owner.name + ".get") } }
        }
        let forms = owner.actions.filter { !$0.properties.isEmpty }
        if !forms.isEmpty {
            found.extra = AnyView(VStack(spacing: 8) { ForEach(forms) { MethodRunner(game: self.game, method: $0, brief: true) } })
        }
        return found
    }
}

/// The exertion model as levels. One model drives every map, so one card shows it.
private struct EffortCard: View {
    let effort: JSON

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            Text("Effort").font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
            Meter(label: "Burst", value: effort["burst"].doubleValue ?? 0, tint: Theme.green)
            Meter(label: "Legs", value: effort["legs"].doubleValue ?? 0)
            Meter(label: "Oxygen", value: effort["oxygen"].doubleValue ?? 0)
            Meter(label: "Form", value: effort["form"].doubleValue ?? 0)
            Meter(label: "Pulse", value: effort["pulse"].doubleValue ?? 0, tint: Theme.red)
            Meter(label: "Lactate", value: effort["lactate"].doubleValue ?? 0, tint: Theme.amber)
            Meter(label: "Heat", value: effort["thermalLoad"].doubleValue ?? 0, tint: Theme.amber)
        }
        .padding(14)
        .card()
    }
}

// MARK: - Transport

/// Run, pause and step the simulation, frame the camera, take a frame, end the session.
struct Dock: View {
    let studio: Studio
    let navigator: StudioNavigator
    let game: StudioModel
    @State private var confirmingQuit = false

    var body: some View {
        HStack(spacing: 12) {
            HStack(spacing: 6) {
                RoundButton(symbol: game.paused ? "play.fill" : "pause.fill", label: game.paused ? "Resume" : "Pause", size: 52, prominent: true) {
                    game.togglePause()
                }
                RoundButton(symbol: "forward.frame.fill", label: "Step \(navigator.stepSize)") { game.step(navigator.stepSize) }
            }
            Segments(options: [(1, "1"), (12, "12"), (120, "120")], selection: navigator.stepSize, compact: true) { size in
                navigator.stepSize = size
                navigator.save()
            }
            .help("Ticks per step")
            Segments(options: [(false, "Travel"), (true, "Portrait")], selection: game.camera["portrait"].boolValue ?? false, compact: true) {
                game.setPortrait($0)
            }
            RoundButton(symbol: "camera.fill", label: "Capture frame") { game.capture() }
            RecordButton(studio: studio, game: game)
            SoundButton(game: game)
            if studio.host == .game {
                RoundButton(symbol: "rectangle.dashed", label: "Hide panels  ⌘\\") { navigator.panelsHidden = true }
            }
            if confirmingQuit {
                PillButton(symbol: "stop.fill", title: "End?", tint: Theme.red) { studio.stopGame() }
                    .task {
                        try? await Task.sleep(for: .seconds(3))
                        confirmingQuit = false
                    }
            } else {
                RoundButton(symbol: "stop.fill", label: "End session", tint: Theme.red) { confirmingQuit = true }
            }
        }
        .padding(.leading, 10)
        .padding(.trailing, 14)
        .padding(.vertical, 8)
        .glass(radius: 36, strength: 0.8)
        .takesMouse()
        .animation(.snappy(duration: 0.18), value: confirmingQuit)
    }
}

/// Small readouts over the picture: where the player is and how the frames are running.
struct ViewportReadouts: View {
    let game: StudioModel

    var body: some View {
        HStack(alignment: .top, spacing: 8) {
            let district = game.status["district"].stringValue ?? ""
            Text([district, game.currentPlace == district ? "" : game.currentPlace].filter { !$0.isEmpty }.joined(separator: "  ·  "))
                .font(Theme.label(13, .medium)).foregroundStyle(Theme.ink)
                .padding(.horizontal, 14).frame(height: 36)
                .glass(radius: 16, strength: 0.6)
            Spacer(minLength: 0)
            HStack(alignment: .bottom, spacing: 10) {
                VStack(alignment: .leading, spacing: 0) {
                    Text(String(format: "%.0f", game.framesPerSecond)).font(Theme.display(28)).foregroundStyle(Theme.ink).monospacedDigit()
                    Text("fps").font(Theme.label(11)).foregroundStyle(Theme.muted)
                }
                Sparkline(values: game.frameHistory).frame(width: 64, height: 26)
            }
            .padding(.horizontal, 14).padding(.vertical, 8)
            .glass(radius: 16, strength: 0.6)
            VStack(alignment: .leading, spacing: 0) {
                Text(game.pacing["gpu"]["medianMs"].shown("%.1f")).font(Theme.display(28)).foregroundStyle(Theme.ink).monospacedDigit()
                Text("ms GPU").font(Theme.label(11)).foregroundStyle(Theme.muted)
            }
            .padding(.horizontal, 14).padding(.vertical, 8)
            .glass(radius: 16, strength: 0.6)
        }
        .allowsHitTesting(false)
    }
}
