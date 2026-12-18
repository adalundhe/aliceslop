import Combine
import Foundation
import OrraKit
import SwiftUI

/// The stage that is open, what the engine makes of it, and where in the shot the person is looking.
///
/// A stage is a file. Every change to it is a typed event, applied to the file's text and nothing else. What
/// follows from a change is a typed effect, and the only one that matters is that the engine performs the
/// stage again. What is shown is always the engine's answer to the file as it stands.
@MainActor
@Observable
final class StageStore {
    enum State: Equatable {
        case off
        case starting
        case on
        case failed(String)
    }

    /// The engine host.
    private(set) var state = State.off
    private(set) var catalog = StageCatalog.empty
    /// The stage that is open, by its path in the repository.
    private(set) var path: String?
    private(set) var stage = StageDocument()
    private(set) var performance: StagePerformance?
    /// A performance kept to hold the next ones against: what the engine did before something was changed. A
    /// performance follows from the document alone, so two of them differ only by what was changed between.
    private(set) var held: StagePerformance?
    /// Counts the performances, so that what is built from one knows when there is another.
    private(set) var performed = 0
    /// The recorded values a person has put on the timeline, by the item they are of. With none chosen for a
    /// thing the timeline shows the first few of it that move.
    private(set) var charted: [String: Set<String>] = [:]
    @ObservationIgnored private var trails: [String: [SIMD3<Double>]] = [:]
    /// Why the last change was not made, until the next one is.
    private(set) var refusal = ""
    private(set) var files: [String] = []
    private(set) var starters: [StageStarter] = []
    /// Where in the shot the playhead is.
    var seconds = 0.0
    var playing = false
    /// Whether the picture is seen through the stage's own camera.
    var throughCamera = false
    /// The kind that the next click on the ground puts down, and what it starts from.
    var armed: StageKind?
    var armedStarter: StageStarter?
    /// The number of the engine's field bus that is shown over the stage, when one is.
    private(set) var layer: StageLayerRequest?

    @ObservationIgnored private var client: RemoteClient?
    @ObservationIgnored private let workspace: Workspace
    @ObservationIgnored private let documents: DocumentStore
    @ObservationIgnored private var document: Document?
    @ObservationIgnored private var watching: AnyCancellable?
    @ObservationIgnored private var read = ""
    @ObservationIgnored private var asked = 0
    @ObservationIgnored private var waiting = false
    /// The field the performance now being made was asked for.
    @ObservationIgnored private var asking: StageLayerRequest?
    @ObservationIgnored private var player: Task<Void, Never>?
    /// Told which item to show after a change that makes or removes one.
    @ObservationIgnored var onSelect: (String?) -> Void = { _ in }

    init(workspace: Workspace, documents: DocumentStore) {
        self.workspace = workspace
        self.documents = documents
        // What the engine offered last time, so there is something to work with before the host is up.
        if let kept = FileManager.default.contents(atPath: workspace.studioHome + "/stage-kinds.json"), let told = try? JSON.parse(kept) {
            catalog = StageCatalog(told)
        }
    }

    var frame: Int { performance?.frame(at: seconds) ?? 0 }
    /// Where a kept item is written.
    var workspaceForKit: Workspace { workspace }

    /// A file's path as a stage keeps it: from the top of the project when it is inside it, so that a stage
    /// means the same on another machine.
    func kept(_ file: String) -> String {
        let root = workspace.root.path + "/"
        let whole = URL(fileURLWithPath: file).standardizedFileURL.path
        return whole.hasPrefix(root) ? String(whole.dropFirst(root.count)) : whole
    }
    var isDirty: Bool { document?.isDirty ?? false }
    var canUndo: Bool { document?.canUndo ?? false }

    // MARK: The host

    func start() {
        rescan()
        guard client == nil, state != .starting else { return }
        state = .starting
        let workspace = workspace
        DispatchQueue.global(qos: .userInitiated).async {
            let found = Result { try StageService.attach(workspace, name: "Orra Studio", kind: "editor") }
            DispatchQueue.main.async { self.adopt(found) }
        }
    }

    private func adopt(_ found: Result<RemoteClient, Error>) {
        switch found {
        case .failure(let failure):
            state = .failed((failure as? RemoteError)?.message ?? failure.localizedDescription)
        case .success(let fresh):
            client = fresh
            fresh.onClose = { [weak self] in
                Task { @MainActor in
                    self?.client = nil
                    self?.state = .off
                }
            }
            fresh.call("stage.kinds", .object(JSONObject()), timeout: 30) { [weak self] result in
                Task { @MainActor in
                    guard let self else { return }
                    switch result {
                    case .success(let told):
                        self.catalog = StageCatalog(told)
                        self.state = .on
                        try? told.serialized().write(toFile: self.workspace.studioHome + "/stage-kinds.json", atomically: true, encoding: .utf8)
                        self.perform()
                    case .failure(let failure):
                        self.state = .failed(failure.message)
                    }
                }
            }
        }
    }

    func rescan() {
        let workspace = workspace
        DispatchQueue.global(qos: .utility).async {
            let files = StageFiles.scan(workspace), starters = StageStarter.scan(workspace)
            DispatchQueue.main.async {
                if self.files != files { self.files = files }
                if self.starters != starters { self.starters = starters }
            }
        }
    }

    // MARK: The file

    func open(_ wanted: String) {
        guard wanted != path, let found = documents.document(wanted) else { return }
        path = wanted
        document = found
        seconds = 0
        playing = false
        held = nil
        charted = [:]
        trails = [:]
        watching = found.objectWillChange.sink { [weak self] in
            // The document says it is about to change, so what it has become is read a moment later.
            DispatchQueue.main.async { self?.took() }
        }
        read = ""
        took()
    }

    /// Whether all of a quantity of an item is on the timeline because a person put it there.
    func charts(_ item: String, _ row: StageMeasures.Row) -> Bool {
        charted[item].map { $0.isSuperset(of: row.curves) } ?? false
    }

    /// Puts a quantity of an item on the timeline, or takes it off again.
    func chart(_ item: String, _ row: StageMeasures.Row) {
        var chosen = charted[item] ?? []
        if chosen.isSuperset(of: row.curves) { chosen.subtract(row.curves) } else { chosen.formUnion(row.curves) }
        charted[item] = chosen.isEmpty ? nil : chosen
    }

    /// Keeps what the engine does now, to see the next change against it; or lets go of what was kept.
    func hold() {
        held = held == nil ? performance : nil
        trails = trails.filter { $0.key.hasPrefix("now/") }
    }

    /// The way a thing goes over the shot, in this performance or in the one that is held. Worked out once for
    /// each performance, since the picture asks for it every time the playhead moves.
    func trail(_ item: String, held before: Bool = false) -> [SIMD3<Double>] {
        let key = (before ? "held/" : "now/") + item
        if let known = trails[key] { return known }
        let made = (before ? held : performance)?.trail(item) ?? []
        trails[key] = made
        return made
    }

    @discardableResult
    func create(_ name: String) -> String? {
        guard let made = StageFiles.create(name, in: workspace) else {
            refusal = "Invalid stage filename."
            return nil
        }
        if !files.contains(made) { files.append(made) }
        open(made)
        return made
    }

    /// Reads the file's text again when it has changed, by an edit here, an undo, or another program.
    private func took() {
        guard let document, document.working.text != read else { return }
        read = document.working.text
        let next = StageDocument(document.value)
        guard next != stage || performance == nil else { return }
        stage = next
        if seconds > stage.seconds { seconds = stage.seconds }
        perform()
    }

    // MARK: Events and effects

    /// Makes a change. Whether it was made is the answer; why not is in `refusal`.
    @discardableResult
    func send(_ event: StageEvent) -> Bool {
        guard let document else {
            refusal = "No stage is currently open."
            return false
        }
        var effects: [StageEffect] = []
        let made = document.edit { text in effects = try StageEdit.apply(event, to: &text) }
        refusal = made ? "" : (document.problem ?? "Edit rejected.")
        guard made else { return false }
        took()
        for effect in effects { run(effect) }
        return true
    }

    private func run(_ effect: StageEffect) {
        switch effect {
        case .perform:
            // Reading the changed file has already asked for it.
            break
        case .select(let id):
            onSelect(id)
        }
    }

    func undo() { document?.undo() }
    func redo() { document?.redo() }
    func save() { document?.save() }

    /// Asks the engine to perform the stage as it stands. Changes come faster than performances during a drag,
    /// so only the latest is ever sent: one is out at a time, and one may wait.
    func perform() {
        guard let client, path != nil else { return }
        guard asked == 0 else {
            waiting = true
            return
        }
        asked += 1
        asking = layer
        // A field that is shown is asked for with the stage, so that it is of the same performance as the rest.
        var request = JSONObject()
        request["document"] = stage.json
        request["timed"] = true
        if let layer { request["layers"] = .array([layer.json]) }
        client.call("stage.perform", .object(request), timeout: 60) { [weak self] result in
            // Read off the main thread: a long shot is a few megabytes.
            let read: StagePerformance? = (try? result.get()).flatMap(StagePerformance.init)
            let failed: String? = { if case .failure(let failure) = result { return failure.message } else { return nil } }()
            Task { @MainActor in
                guard let self else { return }
                self.asked = 0
                self.asking = nil
                if let read {
                    self.performance = read
                    self.trails = self.trails.filter { $0.key.hasPrefix("held/") }
                    self.performed += 1
                } else if let failed {
                    self.refusal = failed
                }
                if self.waiting {
                    self.waiting = false
                    self.perform()
                }
            }
        }
    }

    // MARK: Fields over the stage

    /// The layer the engine answered with for the field that is shown, once it has.
    var layerShown: StageLayer? { layer.flatMap { performance?.layer($0) } }

    /// Shows a number of the field bus over the stage, or hides it when it is the one showing. The engine
    /// performs again only when it has not already answered for that field, or been asked to.
    func show(_ field: StageLayerRequest) {
        layer = layer == field ? nil : field
        if StageLayers.mustAsk(for: layer, held: performance?.layers ?? [], asking: asking) { perform() }
    }

    // MARK: Putting things on the stage

    /// A new item of a kind, with what a starter gives it and, for a thing that stands somewhere, a place.
    /// Says why something a person did came to nothing.
    func refuse(_ why: String) { refusal = why }

    func add(_ kind: StageKind, from starter: StageStarter? = nil, at place: SIMD3<Double>? = nil, file: String? = nil) {
        guard !kind.single || !stage.items.contains(where: { $0.kind == kind.kind }) else {
            if let only = stage.items.first(where: { $0.kind == kind.kind }) { onSelect(only.id) }
            return
        }
        var values = starter?.values.objectValue ?? JSONObject()
        func point(_ at: SIMD3<Double>) -> JSON { .array([.number(at.x.rounded()), .number(at.y.rounded()), .number(at.z.rounded())]) }
        if let file, let field = kind.file { values[field.name] = .string(kept(file)) }
        if let place, let field = kind.place {
            // As high over the ground as its kind usually is, or what it starts from: a lamp is hung and not laid down.
            let height = (values[field.name] ?? field.usual).arrayValue?.last?.doubleValue ?? 0
            values[field.name] = point(SIMD3(place.x, place.y, place.z + height))
        } else if let place, let trail = kind.trail, values[trail.list.name] == nil {
            // A run of places begins as two, the second a few steps on, so that there is something to see and
            // to take hold of.
            let height = trail.place.usual.arrayValue?.last?.doubleValue ?? 0
            values[trail.list.name] = .array([0.0, 300.0].map { along in
                .object([trail.place.name: point(SIMD3(place.x + along, place.y, height))])
            })
        }
        let id = stage.freshId(for: kind)
        send(.add(StageItem(id: id, kind: kind.kind, name: starter?.name ?? "", values: .object(values))))
    }

    func value(_ item: StageItem, _ name: String) -> JSON { item.value(name, in: catalog.kind(item.kind)) }

    /// The kind of an owner's that keeps a curve along the shot for one of the values that owner drives: a lane.
    func lane(for param: String, owner: String) -> StageKind? {
        catalog.kinds.first { kind in
            guard kind.owner == owner, kind.pillar == "time", kind.fields.contains(where: { $0.curve != nil }),
                let named = kind.fields.first(where: { $0.name == kind.param })
            else { return false }
            if case .choice(let options) = named.form { return options.contains(param) }
            return true
        }
    }

    /// Takes a value the engine drives into a person's hands: a lane of its own for it, with one key where it was
    /// asked for, at what the engine had there, so that nothing changes until the key is moved. Says the new item.
    @discardableResult
    func automate(_ param: String, owner: String, at seconds: Double, value: Double) -> String? {
        guard let kind = lane(for: param, owner: owner), let keys = kind.fields.first(where: { $0.curve != nil }), let curve = keys.curve else { return nil }
        var values = JSONObject()
        values[kind.param] = .string(param)
        values[keys.name] = .array([.object([curve.along: .number(seconds), curve.amount: .number(value)])])
        let id = stage.freshId(for: kind)
        guard send(.add(StageItem(id: id, kind: kind.kind, name: "", values: .object(values)))) else { return nil }
        onSelect(id)
        return id
    }

    func set(_ item: String, _ name: String, _ value: JSON) { send(.set(item, StageEdit.steps(name), value)) }

    /// The items that drive one parameter of a system, in the order they were made.
    func drivers(of param: String, owner: String, target: String? = nil) -> [(item: StageItem, kind: StageKind)] {
        stage.items.compactMap { item in
            guard let kind = catalog.kind(item.kind), kind.owner == owner, !kind.pillar.isEmpty else { return nil }
            // A cause that names one thing is that thing's alone. One that names none acts on all of them.
            if let target, let field = catalog.targets[owner], let named = item.value(field, in: kind).stringValue, !named.isEmpty, named != target { return nil }
            let named = item.value(kind.param, in: kind)
            if named.stringValue == param { return (item, kind) }
            // A zone or a cue names what it sets in a list.
            if let targets = named.arrayValue, targets.contains(where: { $0["param"].stringValue == param }) { return (item, kind) }
            return nil
        }
    }

    // MARK: The playhead

    func play() {
        guard !playing, performance != nil else { return }
        if seconds >= stage.seconds - 1e-6 { seconds = 0 }
        playing = true
        let began = Date(), from = seconds
        player?.cancel()
        player = Task { [weak self] in
            while let self, self.playing, !Task.isCancelled {
                let at = from + Date().timeIntervalSince(began)
                if at >= self.stage.seconds {
                    self.seconds = self.stage.seconds
                    self.playing = false
                    break
                }
                self.seconds = at
                try? await Task.sleep(for: .milliseconds(33))
            }
        }
    }

    func pause() {
        playing = false
        player?.cancel()
    }
}
