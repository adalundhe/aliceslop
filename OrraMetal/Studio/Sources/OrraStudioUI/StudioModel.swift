import Foundation
import Observation
import OrraKit
import SwiftUI

/// Another client attached to the game: an agent, a tool, or this Studio.
public struct Peer: Identifiable, Equatable {
    public let id: Int64
    public let name: String
    public let kind: String

    /// Two letters to stand for the client in a small circle.
    public var initials: String {
        let words = name.split(whereSeparator: { !$0.isLetter && !$0.isNumber })
        if words.count >= 2 { return String(words[0].prefix(1) + words[1].prefix(1)).capitalized }
        return String(name.prefix(2)).capitalized
    }
}

/// One call another client made.
public struct Activity: Identifiable, Equatable {
    public let id: Int
    public let who: String
    public let method: String
    public let ok: Bool
    public let at: Date
}

public struct Place: Identifiable, Equatable {
    public let id: Int
    public let name: String
    public let kind: String
    public var district = ""
    /// Where it puts the player, in metres on the plan. Nil when the game does not say.
    public var metres: SIMD2<Double>?

    /// The places in what `world.places` answers.
    static func read(_ value: JSON) -> [Place] {
        (value["places"].arrayValue ?? []).compactMap { entry in
            guard let index = entry["place"].intValue else { return nil }
            let at = (entry["position"].arrayValue ?? []).compactMap(\.doubleValue)
            return Place(
                id: Int(index), name: entry["name"].stringValue ?? "Place \(index)", kind: entry["kind"].stringValue ?? "place", district: entry["district"].stringValue ?? "",
                metres: at.count == 3 ? SIMD2(at[0], at[1]) / 100 : nil)
        }
    }
}

public struct Actor: Identifiable, Equatable {
    public let id: String
    public let name: String
    public let family: String
    /// Everything the game said about it.
    public let fields: JSON
}

/// One entity of the running game, as the outliner lists it.
public struct EntitySummary: Identifiable, Equatable {
    /// "index:generation", which stays valid only while the entity lives.
    public let id: String
    public let kind: String
    public let name: String
    public let components: [String]
}

extension EntitySummary {
    /// The same of one entity, from all that the game tells of it. Nil when that is of another, or not there yet.
    init?(detail: JSON, id wanted: String) {
        guard let id = detail["id"].stringValue, id == wanted else { return nil }
        self.init(
            id: id, kind: detail["kind"].stringValue ?? "entity", name: detail["name"].stringValue ?? id,
            components: (detail["components"].arrayValue ?? []).compactMap { $0["type"].stringValue ?? $0.stringValue })
    }
}

/// One kind of component the game describes: what it is, how many entities carry it, its fields.
public struct ComponentType: Identifiable, Equatable {
    public let name: String
    public let summary: String
    public let count: Int
    /// Each field with the schema the game gave it.
    public let fields: [JSONObject.Member]
    /// The traits it declares, which is how a system finds it without knowing its type. Empty from a game
    /// that does not say, and for a component that declares none.
    public var traits: [String] = []
    /// The typed messages it takes part in answering, by name.
    public var answers: [String] = []
    public var id: String { name }

    /// A component's C++ name as it reads: "physics::light_transfer::Sink" is "Light transfer · Sink".
    /// The last two parts are kept, which is enough to tell one Layer or Memory from another.
    public static func title(_ name: String) -> String {
        let parts = name.components(separatedBy: "::").filter { !$0.isEmpty }
        return parts.suffix(2).map { Property.name($0).label }.joined(separator: " · ")
    }
}

/// One typed message of the running game: a request sent to one entity and answered by its components in turn,
/// each given the reply so far. This is how the game's systems talk, so it is what an entity can be asked.
public struct MessageType: Identifiable, Equatable {
    public struct Receiver: Equatable {
        public let name: String
        /// Whether the game describes this component, so that it can be opened.
        public let described: Bool
    }

    public let name: String
    public let summary: String
    /// Closed when the message itself lists who answers; open when components opt in.
    public let closed: Bool
    public let receivers: [Receiver]
    /// Whether an entity must carry every receiver, and not only one of them.
    public let requireAll: Bool
    /// The C++ types of what comes back, of what can go wrong, and of what the answering needs.
    public let reply: String
    public let error: String
    public let services: String
    /// The remote method that sends it for a tool, when the game has one.
    public let method: String
    public var id: String { name }

    public init?(_ entry: JSON) {
        guard let name = entry["name"].stringValue, !name.isEmpty else { return nil }
        self.name = name
        summary = entry["summary"].stringValue ?? ""
        closed = entry["kind"].stringValue != "open"
        receivers = (entry["receivers"].arrayValue ?? []).compactMap { each in
            // A name alone is a described receiver: an older shape of the same answer.
            if let plain = each.stringValue { return Receiver(name: plain, described: true) }
            return each["name"].stringValue.map { Receiver(name: $0, described: each["described"].boolValue ?? true) }
        }
        requireAll = entry["requireAll"].boolValue ?? false
        reply = entry["reply"].stringValue ?? ""
        error = entry["error"].stringValue ?? ""
        services = entry["services"].stringValue ?? ""
        method = entry["method"].stringValue ?? ""
    }

    /// A message's C++ name as it reads: "physics::Push" is "Physics · Push". One made from a pattern also names
    /// what it was made for: "physics::ObservePose<physics::WornFrame>" is "Physics · Observe pose · Worn frame".
    public static func title(_ name: String) -> String {
        let whole = name.split(separator: "<", maxSplits: 1).map(String.init)
        guard let stem = whole.first else { return name }
        guard whole.count == 2 else { return ComponentType.title(stem) }
        let inner = whole[1].replacingOccurrences(of: ">", with: "").components(separatedBy: "::").last ?? ""
        return ComponentType.title(stem) + (inner.isEmpty ? "" : " · " + Property.name(inner).label)
    }

    public var title: String { MessageType.title(name) }

    /// Whether an entity that carries these components can answer it: one receiver is enough, unless the message
    /// asks for all of them.
    public func answered(by components: [String]) -> Bool {
        let carried = receivers.filter { components.contains($0.name) }.count
        return requireAll ? carried == receivers.count && carried > 0 : carried > 0
    }
}

/// One engine method, as the game publishes it.
public struct MethodInfo: Identifiable, Equatable {
    public var id: String { name }
    public let name: String
    public let summary: String
    public let access: String
    public let params: JSON

    /// Parameters the caller must supply.
    public var required: [String] { (params["required"].arrayValue ?? []).compactMap(\.stringValue) }
    public var properties: [(name: String, schema: JSON)] {
        (params["properties"].objectValue?.members ?? []).map { ($0.key, $0.value) }
    }
}

/// One system of the running game as its methods describe it: what can be read, what can be set,
/// and what can be done. Studio draws every owner the same way, so a system the game starts
/// publishing appears here with no new code.
public struct LiveOwner: Identifiable, Equatable {
    public let name: String
    public var id: String { name }
    /// Methods that take nothing and change nothing: the owner's state.
    public let reads: [MethodInfo]
    /// `<owner>.set`, whose schema says which fields can be changed and within what limits.
    public let setter: MethodInfo?
    /// Everything else: things to do.
    public let actions: [MethodInfo]

    public var title: String { Property.name(name).label }
}

/// A short message shown in place, where the thing happened. Studio has no alerts.
public struct Notice: Equatable {
    public enum Tone {
        case good
        case bad
        case neutral
    }

    public let text: String
    public let tone: Tone
    public let at: Date
}

/// Everything Studio knows about the running game, kept current over the engine's remote protocol.
///
/// The model is one more client of the same socket the MCP server uses. Inside the game's own
/// window it must never wait for a reply on the main thread, because the game answers calls from
/// that thread between frames; every call here is asynchronous.
///
/// Drawing the panels takes time from the same thread, so a view is told only of what it shows: each
/// property is observed by itself, each read method's answer by itself, and an answer that is the same
/// as the last is not news.
@MainActor
@Observable
public final class StudioModel {
    /// The latest answer of one read method.
    @Observable
    final class Reading {
        fileprivate(set) var value = JSON.null
    }

    public let workspace: Workspace
    public let jobs: JobStore

    public private(set) var connected = false
    @ObservationIgnored private var readings: [String: Reading] = [:]
    public private(set) var paused = false
    public private(set) var ticks: Int64 = 0
    public private(set) var framesPerSecond = 0.0
    public private(set) var places: [Place] = []
    public private(set) var currentPlace = ""
    public private(set) var canRelocate = false
    public private(set) var actors: [Actor] = []
    /// The game's entities, when it publishes them.
    public private(set) var entities: [EntitySummary] = []
    public private(set) var entityTotal = 0
    /// Everything about the entity that is being looked at.
    public private(set) var entity = JSON.null
    /// The entity to keep `entity` fresh for.
    @ObservationIgnored public var watchedEntity: String? {
        didSet { if watchedEntity != oldValue { entity = .null } }
    }
    /// The component types the game describes, when it describes any.
    public private(set) var componentTypes: [ComponentType] = []
    /// The typed messages the game describes, when it describes any. They are fixed for a session.
    public private(set) var messageTypes: [MessageType] = []
    /// The entities that carry the component type being looked at.
    public private(set) var carriers: [EntitySummary] = []
    public private(set) var carrierTotal = 0
    @ObservationIgnored public var watchedComponent: String? {
        didSet {
            if watchedComponent != oldValue {
                carriers = []
                carrierTotal = 0
                refreshEntities()
            }
        }
    }
    public private(set) var peers: [Peer] = []
    public private(set) var activity: [Activity] = []
    public private(set) var methods: [MethodInfo] = []
    public private(set) var owners: [LiveOwner] = []
    public private(set) var topics: [JSON] = []
    public private(set) var about = JSON.null
    public private(set) var lastCapture: String?
    public var notice: Notice?

    /// Whether to follow the player, camera, picture and weather. The app's launch window only
    /// needs to know that the game is up, so it turns this off.
    @ObservationIgnored public var followsDetail = true
    /// Called when the connection to the game ends.
    @ObservationIgnored public var onDisconnect: (() -> Void)?
    /// Called when another client asks the panels to arrange themselves.
    @ObservationIgnored public var onArrange: ((JSON) -> Void)?

    @ObservationIgnored private var client: RemoteClient?
    @ObservationIgnored private var selfID: Int64 = -1
    @ObservationIgnored private var nextActivity = 0
    @ObservationIgnored private var lastBeat = Date.distantPast
    @ObservationIgnored private var fast: Timer?
    @ObservationIgnored private var slow: Timer?
    private var history: [Double] = []

    public init(workspace: Workspace) {
        self.workspace = workspace
        jobs = JobStore(workspace: workspace)
        // What the game published when it last ran, so its API can be read while it is stopped. The
        // MCP server keeps the same file, in the same form, for the same reason.
        if let data = FileManager.default.contents(atPath: catalogPath), let saved = try? JSON.parse(data) { adopt(catalog: saved["catalog"]) }
        if let data = FileManager.default.contents(atPath: placesPath), let saved = try? JSON.parse(data) { places = Place.read(saved) }
    }

    /// The named places as the last game told them. A session can be started at one, which is asked for while no
    /// game runs.
    private var placesPath: String { workspace.studioHome + "/places.json" }

    private var catalogPath: String { workspace.studioHome + "/catalog.json" }

    private func remember(_ described: JSON) {
        var saved = JSONObject()
        saved["savedAt"] = .string(Job.stamp(Date()))
        saved["about"] = about
        saved["catalog"] = described
        try? FileManager.default.createDirectory(atPath: workspace.studioHome, withIntermediateDirectories: true)
        try? JSON.object(saved).serialized().write(toFile: catalogPath, atomically: true, encoding: .utf8)
    }

    private func adopt(catalog described: JSON) {
        methods = (described["methods"].arrayValue ?? []).compactMap { entry in
            guard let name = entry["name"].stringValue else { return nil }
            return MethodInfo(
                name: name, summary: entry["summary"].stringValue ?? "", access: entry["access"].stringValue ?? "write",
                params: entry["params"]
            )
        }
        topics = described["topics"].arrayValue ?? []
        owners = StudioModel.owners(in: methods)
    }

    /// Recent frame rates, oldest first, for the sparkline.
    public var frameHistory: [Double] { history }

    /// The latest answer of a read method, null before the first. A view that asks is drawn again when that
    /// method's answer changes, and not when another's does.
    public func reading(_ method: String) -> JSON { box(method).value }

    private func box(_ method: String) -> Reading {
        if let known = readings[method] { return known }
        let fresh = Reading()
        readings[method] = fresh
        return fresh
    }

    private func keep(_ method: String, _ value: JSON) {
        let box = box(method)
        if box.value != value { box.value = value }
    }

    /// Sets a property only when that changes it, since setting one is news to whatever shows it.
    private func take<Value: Equatable>(_ property: ReferenceWritableKeyPath<StudioModel, Value>, _ value: Value) {
        if self[keyPath: property] != value { self[keyPath: property] = value }
    }

    public var status: JSON { reading("engine.status") }
    public var player: JSON { reading("player.get") }
    public var camera: JSON { reading("camera.get") }
    public var picture: JSON { reading("render.get") }
    public var here: JSON { reading("world.here") }
    public var pacing: JSON { reading("frame.stats") }

    /// Read methods to keep fresh four times a second, because something on screen shows them.
    @ObservationIgnored public var watched: Set<String> = []
    /// The registry keys of the config files the running game has loaded, of those asked about.
    public private(set) var loadedConfigs: Set<String> = []

    /// Whether the game can report its launch configuration.
    public var managesConfigs: Bool { connected && methods.contains { $0.name == "config.status" } }

    /// Asks the game which of these config files it has loaded.
    public func askConfigs(_ keys: [String]) {
        guard managesConfigs else { return }
        for start in stride(from: 0, to: keys.count, by: 500) {
            call("config.status", ["keys": JSON(Array(keys[start..<min(start + 500, keys.count)]))], quiet: true) { [weak self] value in
                self?.loadedConfigs.formUnion((value["loaded"].arrayValue ?? []).compactMap(\.stringValue))
            }
        }
    }

    /// Read methods to keep fresh every second or two: the read-outs of the selected system.
    @ObservationIgnored public var followed: Set<String> = [] {
        didSet { for method in followed.subtracting(oldValue) { read(method) } }
    }
    /// Whether the outliner is on screen, which is when the scene's lists are worth asking for.
    @ObservationIgnored public var listsScene = false {
        didSet {
            if listsScene && !oldValue {
                read("world.actors")
                read("world.places")
                refreshEntities()
            }
        }
    }
    @ObservationIgnored private var slowBeats = 0

    // MARK: Connection

    /// Tries to attach to the game. Returns false at once when nothing is listening.
    @discardableResult
    public func connect(socket: String? = nil, name: String = "Orra Studio") -> Bool {
        guard client == nil else { return true }
        let fresh = RemoteClient(path: socket ?? workspace.socketPath)
        fresh.onEvent = { [weak self] topic, payload in
            Task { @MainActor in self?.received(topic, payload) }
        }
        fresh.onClose = { [weak self] in
            Task { @MainActor in self?.dropped() }
        }
        do {
            try fresh.connect()
        } catch {
            return false
        }
        client = fresh
        let hello: JSON = ["name": .string(name), "kind": "editor", "version": "0.1.0"]
        fresh.call("rpc.hello", hello, timeout: 10) { [weak self] result in
            Task { @MainActor in
                guard let self, case .success(let greeting) = result else { return }
                self.selfID = greeting["client"].intValue ?? -1
                self.about = greeting["about"]
                self.connected = true
                self.begin()
            }
        }
        return true
    }

    public func disconnect() {
        client?.close()
        dropped()
    }

    private func dropped() {
        guard client != nil else { return }
        client = nil
        connected = false
        fast?.invalidate()
        slow?.invalidate()
        fast = nil
        slow = nil
        peers = []
        loadedConfigs = []
        messageTypes = []
        onDisconnect?()
    }

    private func begin() {
        call("rpc.subscribe", ["topics": ["frame.tick", "sim.state", "rpc.clients", "rpc.activity"]], quiet: true)
        // Asked for separately: a game built before this topic existed refuses the whole request.
        call("rpc.subscribe", ["topics": ["studio.layout"]], quiet: true)
        call("rpc.describe", quiet: true) { [weak self] described in
            guard let self else { return }
            self.adopt(catalog: described)
            self.remember(described)
            self.refreshSlow()
        }
        call("rpc.clients", quiet: true) { [weak self] roster in self?.adopt(roster: roster) }
        read("engine.status")
        fast = Timer.scheduledTimer(withTimeInterval: 0.25, repeats: true) { [weak self] _ in
            Task { @MainActor in self?.refreshFast() }
        }
        slow = Timer.scheduledTimer(withTimeInterval: 1.5, repeats: true) { [weak self] _ in
            Task { @MainActor in self?.refreshSlow() }
        }
    }

    // MARK: Calls

    /// Calls an engine method. A failure is shown as a notice unless `quiet`.
    public func call(_ method: String, _ params: JSON = .object(JSONObject()), quiet: Bool = false, then: ((JSON) -> Void)? = nil) {
        guard let client else {
            if !quiet { say("Game is not running.", .bad) }
            return
        }
        client.call(method, params, timeout: 30) { [weak self] result in
            Task { @MainActor in
                switch result {
                case .success(let value): then?(value)
                case .failure(let problem): if !quiet { self?.say(problem.message, .bad) }
                }
            }
        }
    }

    /// Calls an engine method and hands back whatever came of it, for callers that show the outcome themselves.
    public func request(_ method: String, _ params: JSON = .object(JSONObject()), completion: @escaping (Result<JSON, RemoteError>) -> Void) {
        guard let client else {
            completion(.failure(RemoteError(code: RemoteError.notRunning, message: "Game is not running.")))
            return
        }
        client.call(method, params, timeout: 30) { result in
            Task { @MainActor in completion(result) }
        }
    }

    public func say(_ text: String, _ tone: Notice.Tone = .neutral) {
        notice = Notice(text: text, tone: tone, at: Date())
    }

    // MARK: Keeping current

    private func received(_ topic: String, _ payload: JSON) {
        switch topic {
        case "frame.tick":
            take(\.paused, payload["paused"].boolValue ?? paused)
            beat(ticks: payload["ticks"].intValue, rate: payload["framesPerSecond"].doubleValue)
        case "sim.state":
            take(\.paused, payload["paused"].boolValue ?? paused)
            take(\.ticks, payload["ticks"].intValue ?? ticks)
        case "rpc.clients":
            adopt(roster: payload)
        case "studio.layout":
            onArrange?(payload)
        case "rpc.activity":
            guard payload["client"].intValue != selfID else { return }
            nextActivity += 1
            let who = payload["name"].stringValue.flatMap { $0.isEmpty ? nil : $0 } ?? "Unknown client"
            activity.insert(
                Activity(id: nextActivity, who: who, method: payload["method"].stringValue ?? "", ok: payload["ok"].boolValue ?? true, at: Date()),
                at: 0
            )
            if activity.count > 60 { activity.removeLast(activity.count - 60) }
        default:
            break
        }
    }

    /// The game sends its clock ten times a second, and four are enough to read. A step by hand shows at once.
    private func beat(ticks next: Int64?, rate: Double?) {
        let now = Date()
        guard paused || now.timeIntervalSince(lastBeat) > 0.24 else { return }
        lastBeat = now
        if let next { take(\.ticks, next) }
        guard let rate, !paused || rate != framesPerSecond else { return }
        framesPerSecond = rate
        history.append(rate)
        if history.count > 60 { history.removeFirst(history.count - 60) }
    }

    private func adopt(roster: JSON) {
        // Other Studio surfaces are the same person; presence is about everyone else.
        let next: [Peer] = (roster["clients"].arrayValue ?? []).compactMap { entry in
            guard let id = entry["id"].intValue, id != selfID, entry["kind"].stringValue != "editor" else { return nil }
            let name = entry["name"].stringValue ?? ""
            return Peer(id: id, name: name.isEmpty ? "Unnamed client" : name, kind: entry["kind"].stringValue ?? "")
        }
        take(\.peers, next)
    }

    /// Groups the game's methods by the system that owns them. Connection plumbing is left out.
    static func owners(in methods: [MethodInfo]) -> [LiveOwner] {
        var order: [String] = []
        var grouped: [String: [MethodInfo]] = [:]
        for method in methods where !method.name.hasPrefix("rpc.") {
            let owner = String(method.name.split(separator: ".").first ?? "")
            if grouped[owner] == nil { order.append(owner) }
            grouped[owner, default: []].append(method)
        }
        return order.map { owner in
            let all = grouped[owner] ?? []
            let reads = all.filter { $0.access == "read" && $0.properties.isEmpty }
            let setter = all.first { $0.name == owner + ".set" }
            return LiveOwner(name: owner, reads: reads, setter: setter, actions: all.filter { method in !reads.contains(method) && method != setter })
        }
    }

    /// Calls one read method and keeps its answer.
    public func read(_ method: String) {
        call(method, quiet: true) { [weak self] value in self?.store(method, value) }
    }

    private func store(_ method: String, _ value: JSON) {
        keep(method, value)
        switch method {
        case "engine.status":
            take(\.paused, value["paused"].boolValue ?? paused)
            take(\.ticks, value["ticks"].intValue ?? ticks)
            take(\.currentPlace, value["place"].stringValue ?? currentPlace)
        case "world.places":
            let next = Place.read(value)
            if next != places {
                places = next
                try? value.serialized().write(toFile: placesPath, atomically: true, encoding: .utf8)
            }
            take(\.currentPlace, value["current"].stringValue ?? currentPlace)
            take(\.canRelocate, value["movable"].boolValue ?? false)
        case "world.actors":
            var seen: [String: Int] = [:]
            let next: [Actor] = (value["actors"].arrayValue ?? []).map { entry in
                let name = entry["name"].stringValue ?? "Actor"
                let instance = entry["instance"].intValue.map { " \($0)" } ?? ""
                seen[name + instance, default: 0] += 1
                return Actor(
                    id: name + instance + "#\(seen[name + instance] ?? 0)", name: name, family: entry["family"].stringValue ?? "", fields: entry)
            }
            take(\.actors, next)
        default:
            break
        }
    }

    /// Whether the game can list its entities.
    public var listsEntities: Bool { methods.contains { $0.name == "entity.list" } }

    private func refreshFast() {
        guard followsDetail else { return }
        for method in watched { read(method) }
        if let id = watchedEntity, listsEntities {
            call("entity.get", ["id": .string(id)], quiet: true) { [weak self] value in
                if self?.watchedEntity == id { self?.take(\.entity, value) }
            }
        }
    }

    private static func summaries(_ value: JSON) -> [EntitySummary] {
        (value["entities"].arrayValue ?? []).compactMap { entry in
            guard let id = entry["id"].stringValue else { return nil }
            return EntitySummary(
                id: id, kind: entry["kind"].stringValue ?? "entity", name: entry["name"].stringValue ?? id,
                components: (entry["components"].arrayValue ?? []).compactMap(\.stringValue))
        }
    }

    private func refreshEntities() {
        guard connected, listsEntities else { return }
        call("entity.list", ["limit": 500], quiet: true) { [weak self] value in
            self?.take(\.entityTotal, Int(value["total"].intValue ?? 0))
            self?.take(\.entities, StudioModel.summaries(value))
        }
        if methods.contains(where: { $0.name == "component.types" }) {
            call("component.types", quiet: true) { [weak self] value in
                let next: [ComponentType] = (value["types"].arrayValue ?? []).map { type in
                    ComponentType(
                        name: type["name"].stringValue ?? "?", summary: type["summary"].stringValue ?? "", count: Int(type["count"].intValue ?? 0),
                        fields: (type["fields"].arrayValue ?? []).map { JSONObject.Member(key: $0["name"].stringValue ?? "?", value: $0["schema"]) },
                        traits: (type["traits"].arrayValue ?? []).compactMap(\.stringValue), answers: (type["answers"].arrayValue ?? []).compactMap(\.stringValue))
                }
                self?.take(\.componentTypes, next)
            }
        }
        // What the game's messages are does not change while it runs, so they are asked for once.
        if messageTypes.isEmpty, methods.contains(where: { $0.name == "message.types" }) {
            call("message.types", quiet: true) { [weak self] value in
                self?.take(\.messageTypes, (value["messages"].arrayValue ?? []).compactMap(MessageType.init))
            }
        }
        if let wanted = watchedComponent {
            call("entity.list", ["component": .string(wanted), "limit": 200], quiet: true) { [weak self] value in
                guard self?.watchedComponent == wanted else { return }
                self?.take(\.carrierTotal, Int(value["total"].intValue ?? 0))
                self?.take(\.carriers, StudioModel.summaries(value))
            }
        }
    }

    /// What is on screen, at a gentle rate. The game answers every call on its main thread between
    /// frames, so nothing is asked for that nobody is looking at: the scene's lists while the
    /// outliner shows, and the read-outs of the one system that is selected.
    private func refreshSlow() {
        read("engine.status")
        guard followsDetail else { return }
        slowBeats += 1
        if listsScene {
            read("world.actors")
            read("frame.stats")
            if places.isEmpty { read("world.places") }
            // The list of entities is the largest answer the game gives, so it comes half as often.
            if slowBeats % 2 == 1 { refreshEntities() }
        }
        for method in followed where !watched.contains(method) { read(method) }
    }

    public func refreshWorld() {
        read("world.places")
    }

    /// Sets one field through an owner's setter and takes its answer as the owner's new state.
    public func set(_ owner: String, _ field: String, _ value: JSON) {
        call(owner + ".set", JSON(pairs: [field: value])) { [weak self] result in
            if result.objectValue != nil { self?.keep(owner + ".get", result) }
        }
    }

    // MARK: Actions

    public func togglePause() {
        call(paused ? "sim.resume" : "sim.pause") { [weak self] value in
            self?.paused = value["paused"].boolValue ?? false
        }
    }

    public func step(_ count: Int) {
        call("sim.step", ["ticks": JSON(count)]) { [weak self] value in
            self?.ticks = value["ticks"].intValue ?? self?.ticks ?? 0
            self?.paused = true
        }
    }

    public func go(to place: Place) {
        call("world.goto", ["place": JSON(place.id)]) { [weak self] value in
            self?.currentPlace = value["place"].stringValue ?? place.name
            self?.say("Moved to \(place.name).", .good)
        }
    }

    public func setCamera(_ field: String, _ value: Double) {
        set("camera", field, JSON(value))
    }

    public func setPortrait(_ on: Bool) {
        set("camera", "portrait", .bool(on))
    }

    public func setExposure(stops: Double) {
        call("render.set", ["stops": JSON(stops)]) { [weak self] result in self?.keep("render.get", result) }
    }

    public func setView(_ name: String) {
        call("render.set", ["view": .string(name)]) { [weak self] result in self?.keep("render.get", result) }
    }

    public func capture() {
        call("frame.capture") { [weak self] shot in
            guard let self, let path = shot["path"].stringValue else { return }
            self.lastCapture = path
            self.say("Captured \((path as NSString).lastPathComponent).", .good)
        }
    }

    public func quit() {
        call("engine.quit", quiet: true)
    }

    /// The limits the game publishes for a numeric parameter, so controls never offer a value it refuses.
    public func range(of method: String, _ field: String, fallback: ClosedRange<Double>) -> ClosedRange<Double> {
        guard let schema = methods.first(where: { $0.name == method })?.params["properties"][field],
            let least = schema["minimum"].doubleValue, let most = schema["maximum"].doubleValue, least < most
        else { return fallback }
        return least...most
    }
}
