import Foundation
import OrraKit
import SwiftUI

/// The bindings as Studio holds them: which subsystems can be run by themselves, why some cannot, and each one a
/// person has looked at, as they left it.
@MainActor
@Observable
final class BindingStore {
    enum State: Equatable {
        case off
        case starting
        case on
        case failed(String)
    }

    private(set) var state = State.off
    private(set) var bindings: [SystemBinding] = []
    /// The files of bindings that are not in the program, because they did not compile.
    private(set) var unbuilt: [UnbuiltBindings] = []
    /// Why a subsystem has no binding, by its id.
    private(set) var unbound: [String: String] = [:]
    @ObservationIgnored private var client: RemoteClient?
    @ObservationIgnored private let workspace: Workspace
    @ObservationIgnored private var benches: [String: BindingBench] = [:]
    @ObservationIgnored private var byHeader: [String: [SystemBinding]] = [:]
    /// Whether the program has been asked for its list since Studio came up.
    @ObservationIgnored private var asked = false

    private var remembered: String { workspace.studioHome + "/bindings.json" }

    init(workspace: Workspace) {
        self.workspace = workspace
        // What there was last time, so that a page knows at once whether its subsystem has one.
        if let kept = FileManager.default.contents(atPath: remembered), let told = try? JSON.parse(kept) { take(told) }
    }

    /// Asks the program what there is, when what is remembered cannot be relied on: nothing is, or the program was
    /// built again since.
    func wake() {
        guard !asked else { return }
        asked = true
        let workspace = workspace
        DispatchQueue.global(qos: .utility).async {
            let reasons = BindingService.unbound(workspace)
            DispatchQueue.main.async { if self.unbound != reasons { self.unbound = reasons } }
        }
        func date(_ path: String) -> Date? { (try? FileManager.default.attributesOfItem(atPath: path))?[.modificationDate] as? Date }
        guard let built = date(BindingService.binary(workspace)) else { return }
        if bindings.isEmpty || (date(remembered) ?? .distantPast) < built { start() }
    }

    func start() {
        guard client == nil, state != .starting else { return }
        state = .starting
        asked = true
        let workspace = workspace
        DispatchQueue.global(qos: .userInitiated).async {
            let found = Result { try BindingService.attach(workspace, name: "Orra Studio", kind: "editor") }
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
            call("bind.list", .object(JSONObject())) { [weak self] result in
                guard let self else { return }
                switch result {
                case .success(let told):
                    self.take(told)
                    self.state = .on
                    try? FileManager.default.createDirectory(atPath: self.workspace.studioHome, withIntermediateDirectories: true)
                    try? told.serialized().write(toFile: self.remembered, atomically: true, encoding: .utf8)
                    for bench in self.benches.values { bench.refresh() }
                case .failure(let failure):
                    self.state = .failed(failure.message)
                }
            }
        }
    }

    private func take(_ told: JSON) {
        bindings = (told["bindings"].arrayValue ?? []).compactMap(SystemBinding.init)
        unbuilt = (told["missing"].arrayValue ?? []).compactMap(UnbuiltBindings.init)
        byHeader = [:]
        for binding in bindings { for header in binding.headers { byHeader[header, default: []].append(binding) } }
    }

    /// Asks the program something, starting it when it is not up. The answer comes back on the main thread.
    fileprivate func call(_ method: String, _ params: JSON, then: @escaping @MainActor (Result<JSON, RemoteError>) -> Void) {
        guard let client else { return start() }
        client.call(method, params, timeout: 120) { result in Task { @MainActor in then(result) } }
    }

    fileprivate var isUp: Bool { client != nil }

    // MARK: Which module has one

    /// The bindings that run any of these modules, in the modules' order. One that only makes use of a module is
    /// after those that are about it.
    func bindings(of modules: [SystemModule]) -> [SystemBinding] {
        var out: [SystemBinding] = [], seen = Set<String>()
        for module in modules {
            let found = module.files.flatMap { byHeader[$0] ?? [] }
            for binding in found.filter({ module.files.contains($0.header) }) + found.filter({ !module.files.contains($0.header) }) where seen.insert(binding.id).inserted { out.append(binding) }
        }
        return out
    }

    /// Whether a module has a binding of its own, or is run by another's.
    func binds(_ module: SystemModule) -> Bool { module.files.contains { byHeader[$0] != nil } }

    /// Why a module has none, as whoever looked has written it down; or that the file its binding is in did not
    /// compile, with what the compiler said.
    func reason(for module: SystemModule) -> String? {
        if binds(module) { return nil }
        if let file = unbuilt.first(where: { !Set($0.headers).isDisjoint(with: module.files) }) { return "Binding not built: " + file.problem }
        return module.files.lazy.compactMap { self.unbound[BindingService.id(of: $0)] }.first
    }

    /// The bench of one binding: made when it is first looked at, and kept as it was left.
    func bench(_ binding: SystemBinding) -> BindingBench {
        if let known = benches[binding.id] { return known }
        let made = BindingBench(binding, store: self)
        benches[binding.id] = made
        return made
    }
}

// MARK: - One binding at work

/// One binding as a person works with it: what they have set, what came out, what they hold it against and where in
/// it they are looking. Every change runs it again, and what is shown is always its answer to what is set.
@MainActor
@Observable
final class BindingBench {
    let binding: SystemBinding
    private(set) var card: BindingCard?
    private(set) var request: BindingRequest
    private(set) var answer: BindingAnswer?
    /// The answer taken apart, and its numbers as charts: worked out once for each answer, since a page asks for
    /// them each time it is drawn.
    private(set) var contents = BindingContents()
    private(set) var charts: [BindingChart] = []
    /// An answer kept to see the next ones against: what came out before something was changed.
    private(set) var held: BindingAnswer?
    private(set) var heldContents: BindingContents?
    /// Why the settings that were changed could not be kept as a preset.
    private(set) var refusal = ""
    /// Why the last run has no answer, in the engine's or the program's words. What is shown is then of before.
    private(set) var problem = ""
    /// Where in a performance a person is looking, in seconds.
    private(set) var playhead: Double?
    private(set) var playing = false

    @ObservationIgnored private weak var store: BindingStore?
    /// Whether it has been on screen, and so is to be asked about as soon as the program is up.
    @ObservationIgnored private var wanted = false
    @ObservationIgnored private var out = false
    @ObservationIgnored private var waiting = false
    @ObservationIgnored private var player: Task<Void, Never>?
    @ObservationIgnored private var settling: Task<Void, Never>?

    init(_ binding: SystemBinding, store: BindingStore?) {
        self.binding = binding
        self.store = store
        request = BindingRequest(id: binding.id)
    }

    /// Asks what it is made of and runs it, when that has not been done. Called when it comes on screen.
    func open() {
        guard let store, card == nil, binding.fault.isEmpty else { return }
        wanted = true
        guard store.isUp else { return store.start() }
        guard !out else { return }
        out = true
        store.call("bind.describe", JSON(pairs: ["id": .string(binding.id)])) { [weak self] result in
            guard let self else { return }
            self.out = false
            switch result {
            case .success(let told):
                guard let card = BindingCard(told) else { return self.problem = "The program says nothing of what it is made of" }
                self.take(card)
                self.run()
            case .failure(let failure): self.problem = failure.message
            }
        }
    }

    /// What it is made of has been learnt: its chart runs along what the binding says.
    func take(_ card: BindingCard) {
        self.card = card
        if request.along.isEmpty { request.along = card.sweep?.name ?? "" }
    }

    /// The program has come up, for the first time or again and perhaps built anew: what this is made of may have
    /// changed.
    func refresh() {
        guard wanted else { return }
        card = nil
        out = false
        open()
    }

    // MARK: What is set

    /// The value something that goes in has now, by the name a chart gives it: what a person set, or else what the
    /// project's config says, or where the binding starts.
    func value(_ name: String) -> JSON {
        let own = name.hasPrefix(BindingCard.config) ? String(name.dropFirst(BindingCard.config.count)) : name
        let changes = JSON.object(own == name ? request.input : request.config)
        let way = own.split(separator: ".").map(String.init)
        let set = way.reduce(changes) { $0[$1] }
        if !set.isNull { return set }
        // With a preset on trial, the value is the preset's, which the last answer has.
        if own != name, let config = answer?.config {
            let found = way.reduce(config) { $0[$1] }
            if !found.isNull { return found }
        }
        if let field = card?.input(name), !field.usual.isNull { return field.usual }
        // One of the numbers of a vector.
        guard let part = ["x", "y", "z", "w"].firstIndex(of: way.last ?? ""), way.count > 1 else { return .null }
        return value(String(name[..<(name.lastIndex(of: ".") ?? name.startIndex)]))[part]
    }

    /// Sets something that goes in, or puts it back where it starts when the value is null.
    func set(_ name: String, _ value: JSON) {
        set(config: name.hasPrefix(BindingCard.config), StageEdit.steps(name.hasPrefix(BindingCard.config) ? String(name.dropFirst(BindingCard.config.count)) : name), value)
    }

    /// Sets numbers by the names a chart gives them, as a mark that is dragged does: a whole number to a whole one,
    /// and each held within its limits. They are run once.
    func set(_ numbers: [(name: String, value: Double)]) {
        for (name, value) in numbers {
            guard let field = card?.input(name) else { continue }
            var next = value
            if let least = field.rule["minimum"].doubleValue { next = max(next, least) }
            if let most = field.rule["maximum"].doubleValue { next = min(next, most) }
            let config = name.hasPrefix(BindingCard.config)
            let steps = StageEdit.steps(config ? String(name.dropFirst(BindingCard.config.count)) : name)
            if case .number(integer: true) = field.form { place(config: config, steps, .int(Int64(next.rounded()))) } else { place(config: config, steps, .number(BindingBench.rounded(next))) }
        }
        run()
    }

    /// A dragged number to six figures, which is more than a hand can place and reads as a number somebody chose.
    static func rounded(_ value: Double) -> Double {
        guard value != 0, value.isFinite else { return value }
        // By a whole power of ten each way, so that six figures come back as the number those figures write: a step
        // of 1e-5 multiplied back would give 9.123460000000001 for 9.12346.
        let places = 5 - Int(floor(log10(abs(value))))
        let scale = pow(10, Double(abs(places)))
        return places >= 0 ? (value * scale).rounded() / scale : (value / scale).rounded() * scale
    }

    func set(config: Bool, _ steps: [JSONText.Step], _ value: JSON) {
        place(config: config, steps, value)
        run()
    }

    private func place(config: Bool, _ steps: [JSONText.Step], _ value: JSON) {
        let lead = steps.prefix { if case .key = $0 { return true } else { return false } }
        let keys = lead.compactMap { step -> String? in if case .key(let key) = step { return key } else { return nil } }
        guard !keys.isEmpty else { return }
        let name = keys.joined(separator: "."), prefix = config ? BindingCard.config : ""
        var next = value, way = keys
        if lead.count < steps.count {
            next = BindingRequest.changed(self.value(prefix + name), steps.dropFirst(lead.count), to: value)
        } else if keys.count > 1, let part = ["x", "y", "z", "w"].firstIndex(of: keys[keys.count - 1]), case .vector? = card?.input(prefix + keys.dropLast().joined(separator: "."))?.form {
            // A vector goes in whole.
            way = Array(keys.dropLast())
            let whole = self.value(prefix + way.joined(separator: "."))
            next = value.isNull ? .null : BindingRequest.changed(whole, [.index(part)][...], to: value)
        }
        if config { request.config = BindingRequest.set(request.config, way[...], next) } else { request.input = BindingRequest.set(request.input, way[...], next) }
        steady(prefix + way.joined(separator: "."), freed: next.isNull)
        refusal = ""
    }

    /// An input that changes over a performance stays as a person sets it, until it is put back.
    private func steady(_ name: String, freed: Bool) {
        guard let card, card.lanes.contains(where: { $0.name == name }) else { return }
        let kept = request.lanes ?? card.lanes
        let next = freed ? card.lanes.filter { lane in lane.name == name || kept.contains { $0.name == lane.name } } : kept.filter { $0.name != name }
        request.lanes = next.count == card.lanes.count ? nil : next
    }

    /// The inputs that go on changing during the performance.
    var lanes: [BindingCard.Lane] { request.lanes ?? card?.lanes ?? [] }

    /// Whether anything is set that is not where the binding starts.
    var isChanged: Bool { !request.input.isEmpty || !request.config.isEmpty || !request.preset.isEmpty || request.lanes != nil || request.seconds != nil }

    /// Puts everything back. What is charted stays as it is.
    func reset() {
        var fresh = BindingRequest(id: binding.id)
        fresh.along = request.along
        fresh.against = request.against
        fresh.number = request.number
        request = fresh
        run()
    }

    /// Lays a preset under the changed config values, to see what it does.
    func attempt(preset: String) {
        request.preset = preset
        run()
    }

    // MARK: What is charted

    /// Whether the chart can run along it: a single number, or one of a vector's.
    func canChart(_ field: StageField) -> Bool {
        guard !binding.moves else { return false }
        switch field.form {
        case .number, .vector: return true
        default: return false
        }
    }

    /// Runs the chart along another input. A vector's numbers are taken one after another.
    func chart(_ name: String) {
        // A choice, a switch or a text has no line to run along.
        guard let field = card?.input(name), canChart(field) else { return }
        var next = name
        if case .vector(let parts) = field.form {
            let letters = ["x", "y", "z", "w"].prefix(parts), now = letters.firstIndex { request.along == name + "." + $0 }
            next = name + "." + letters[now.map { ($0 + 1) % parts } ?? 0]
        }
        guard next != request.along else { return }
        request.along = next
        if request.against == next { request.against = "" }
        run()
    }

    /// Lays the number that is picked out over a second input as well, as a grid; or puts the grid away.
    func cross(_ name: String) {
        guard let field = card?.input(name) else { return }
        var next = name
        if case .vector = field.form { next = name + (request.along == name + ".x" ? ".y" : ".x") }
        request.against = request.against == next || next == request.along ? "" : next
        if request.number.isEmpty { request.number = firstNumber ?? "" }
        run()
    }

    /// Which number of the answer the grid is of.
    func pick(_ number: String) {
        guard number != request.number else { return }
        request.number = number
        if !request.against.isEmpty { run() }
    }

    /// The first number of the answer that changes along the chart.
    private var firstNumber: String? {
        guard let curves = answer?.curves else { return nil }
        return (curves.series.first { !$0.steady } ?? curves.series.first)?.name
    }

    /// The same, by the name itself: one of a list of them was picked.
    func run(along name: String) {
        guard name != request.along else { return }
        request.along = name
        if request.against == name { request.against = "" }
        run()
    }

    func run(against name: String) {
        guard name != request.against else { return }
        request.against = name
        if request.number.isEmpty { request.number = firstNumber ?? "" }
        run()
    }

    /// Keeps what came out now, to see the next answer against it; or lets go of what was kept.
    func hold() {
        held = held == nil ? answer : nil
        heldContents = held == nil ? nil : contents
    }

    /// What a value is at the place that is looked at: in a performance the one of that moment, which its curve has.
    func now(_ reading: BindingContents.Reading) -> JSON { moment(reading, answer?.curves) }

    /// What it was in the answer that is held, at the same moment.
    func before(_ reading: BindingContents.Reading) -> JSON? {
        guard let old = heldContents?.readings.first(where: { $0.name == reading.name }) else { return Optional<JSON>.none }
        return moment(old, held?.curves)
    }

    private func moment(_ reading: BindingContents.Reading, _ curves: BindingCurves?) -> JSON {
        guard binding.moves, let curves, let place = playhead.flatMap({ curves.place(near: $0) }) else { return reading.value }
        return reading.at(place, of: curves)
    }

    // MARK: Inputs over time

    /// Whether an input that changes over time passes through what lies between two of its values.
    func glides(_ lane: BindingCard.Lane) -> Bool {
        if case .number(let whole)? = card?.input(lane.name)?.form { return !whole }
        return false
    }

    func names(_ lane: BindingCard.Lane) -> [String] { card?.input(lane.name)?.rule["enum"].arrayValue?.compactMap(\.stringValue) ?? [] }

    /// What it is at the moment looked at, as it would be set.
    func laneValue(_ lane: BindingCard.Lane) -> JSON {
        let value = BindingLanes.value(lane.keys, at: playhead ?? length, glides: glides(lane), names: names(lane))
        switch card?.input(lane.name)?.form {
        case .toggle?: return .bool(value >= 0.5)
        case .choice(let options)?: return options.indices.contains(Int(value)) ? .string(options[Int(value)]) : .null
        case .number(integer: true)?: return .int(Int64(value.rounded()))
        default: return .number(value)
        }
    }

    // MARK: Time

    /// How long a performance lasts.
    var length: Double { request.seconds ?? card?.seconds ?? 0 }

    func last(_ seconds: Double) {
        request.seconds = seconds == card?.seconds ? nil : max(seconds, 0.01)
        if let playhead, playhead > length { self.playhead = length }
        run()
    }

    /// Looks at another moment. What is of that moment alone is asked for once the person has come to rest there.
    func seek(_ seconds: Double) {
        pause()
        look(at: min(max(seconds, 0), length))
        settle()
    }

    private func look(at seconds: Double) { playhead = seconds }

    private func settle() {
        settling?.cancel()
        settling = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(140))
            guard let self, !Task.isCancelled, self.request.at != self.playhead, let card = self.card, let answer = self.answer, BindingContents(answer, card).isOfAMoment || !answer.figure.isNull || !answer.shapes.isNull else { return }
            self.request.at = self.playhead
            self.run()
        }
    }

    func play() {
        guard !playing, answer?.curves != nil else { return }
        let end = answer?.curves?.x.last ?? length
        if (playhead ?? end) >= end - 1e-6 { look(at: 0) }
        playing = true
        let began = Date(), from = playhead ?? 0
        player?.cancel()
        player = Task { [weak self] in
            while let self, self.playing, !Task.isCancelled {
                let at = from + Date().timeIntervalSince(began)
                self.look(at: min(at, end))
                if at >= end {
                    self.playing = false
                    self.settle()
                    break
                }
                try? await Task.sleep(for: .milliseconds(33))
            }
        }
    }

    func pause() {
        guard playing else { return }
        playing = false
        player?.cancel()
        settle()
    }

    /// The place in the curves that is looked at: of a performance the moment, and nothing for a chart along an input.
    var place: Int? {
        guard binding.moves, let curves = answer?.curves, !curves.x.isEmpty else { return nil }
        return playhead.flatMap { curves.place(near: $0) } ?? curves.x.count - 1
    }

    // MARK: Running

    /// Runs it as it is set. Changes come faster than answers during a drag, so only the latest is ever sent: one is
    /// out at a time, and one may wait.
    func run() {
        guard let store, card != nil else { return }
        guard store.isUp else { return store.start() }
        guard !out else {
            waiting = true
            return
        }
        out = true
        store.call("bind.run", request.json) { [weak self] result in
            guard let self else { return }
            self.out = false
            switch result {
            case .success(let told): self.take(told)
            case .failure(let failure): self.problem = failure.message
            }
            if self.waiting {
                self.waiting = false
                self.run()
            }
        }
    }

    func take(_ told: JSON) {
        guard let read = BindingAnswer(told) else { return problem = "The program's answer could not be read" }
        problem = ""
        answer = read
        if let card {
            contents = BindingContents(read, card)
            charts = read.curves.map { BindingChart.group($0, card) } ?? []
        }
        if request.number.isEmpty { request.number = firstNumber ?? "" }
    }

    // MARK: Keeping the settings

    /// Keeps the changed config values as a preset of the project, and goes on with that preset in their place. What
    /// is on trial under them is kept with them, since they were chosen on top of it. The engine is then asked to
    /// run with the preset as it was written: if it will not, the preset is taken away again and the values stay.
    func keep(_ name: String, changing config: String, under presets: [Preset], in workspace: Workspace, then saved: @escaping (String) -> Void) {
        guard let store, !out else { return }
        let settings = ProjectSettings(workspace: workspace), before = request
        let base = presets.first { $0.id == request.preset }.flatMap { settings.patch(of: $0, for: config) } ?? .object(JSONObject())
        let id: String
        do {
            id = try settings.savePreset(name, changing: config, ProjectSettings.merge(base, .object(request.config)).objectValue ?? request.config)
        } catch {
            refusal = "\(error)"
            return
        }
        request.config = JSONObject()
        request.preset = id
        out = true
        store.call("bind.run", request.json) { [weak self] result in
            guard let self else { return }
            self.out = false
            switch result {
            case .success(let told):
                self.refusal = ""
                self.take(told)
                saved(id)
            case .failure(let failure):
                try? settings.removePreset(id)
                self.request = before
                self.refusal = failure.message
            }
            if self.waiting {
                self.waiting = false
                self.run()
            }
        }
    }
}
