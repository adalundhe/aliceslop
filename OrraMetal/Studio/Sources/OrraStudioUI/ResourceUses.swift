import Foundation
import Observation
import OrraKit

/// Asks the running game which of its entities are built on which records, and keeps the answer.
///
/// The game answers every question on its main thread between two frames, so this asks little: one question
/// is in flight at a time, the types are sampled once for each game, and the carriers of a table's component
/// are read only while something on screen shows who uses that table, at most a few hundred of them, and no
/// more often than every quarter of a minute.
@MainActor
@Observable
final class ResourceUseStore {
    /// The game's methods this needs, by the names the game publishes them under.
    private enum Method {
        static let types = "component.types"
        static let list = "entity.list"
        static let get = "entity.get"
    }

    /// How many carriers of one component type are read. A record's users are counted among these.
    static let most = 200
    /// How long an answer is taken for what is true now.
    static let fresh: TimeInterval = 90

    private(set) var use = ResourceUse()
    /// When the component types were last asked for, and when each table's carriers were last read.
    private(set) var typesAt: Date?
    private(set) var readAt: [String: Date] = [:]
    /// The process of the game the answers came from, so that nothing of an earlier game is taken for this one's.
    @ObservationIgnored private var source: Int64?
    @ObservationIgnored private var busy = false

    /// Whether the game publishes what this asks for.
    static func published(_ methods: [MethodInfo]) -> Bool {
        let names = Set(methods.map(\.name))
        return names.contains(Method.types) && names.contains(Method.list) && names.contains(Method.get)
    }

    /// How much can be said now of who uses a table, or one of its records when `record` is true.
    func phase(of table: String, record: Bool, in game: StudioModel, now: Date = Date()) -> ResourceUse.Phase {
        guard game.connected else { return .stopped }
        guard ResourceUseStore.published(game.methods) else { return .unpublished }
        guard source == game.about["pid"].intValue, let asked = record ? readAt[table] : typesAt, now.timeIntervalSince(asked) < ResourceUseStore.fresh else { return .asking }
        return .known
    }

    /// Forgets everything, as when another game has taken the last one's place.
    private func forget() {
        use = ResourceUse()
        typesAt = nil
        readAt = [:]
        source = nil
    }

    /// Asks the game: how many entities carry each component type, which table each type is built on, and,
    /// when `record` is true, which record each carrier of this table's types is built on.
    func look(at table: String, record: Bool, in game: StudioModel) async {
        guard game.connected, ResourceUseStore.published(game.methods) else { return }
        // A look that was called off still has its last question out. This one starts when that has come back.
        while busy {
            try? await Task.sleep(for: .milliseconds(40))
            if Task.isCancelled { return }
        }
        busy = true
        defer { busy = false }
        let process = game.about["pid"].intValue
        if process != source {
            forget()
            source = process
        }
        guard let types = try? await game.ask(Method.types), !Task.isCancelled else { return }
        var next = use
        next.take(types: types)
        // One entity of each type nothing has been read for says which table the type is built on, and says it
        // of every other type it carries, so a handful of entities answer for all the types.
        for type in next.unsampled where !next.sampled.contains(type) {
            guard let page = try? await game.ask(Method.list, ["component": .string(type), "limit": 1]), !Task.isCancelled else { return }
            if let id = page["entities"][0]["id"].stringValue {
                guard let detail = try? await game.ask(Method.get, ["id": .string(id)]), !Task.isCancelled else { return }
                next.sample(detail)
            }
        }
        use = next
        typesAt = Date()
        // A table's carriers are not read again for a person who only goes from one of its records to another.
        guard record, readAt[table].map({ Date().timeIntervalSince($0) > 15 }) ?? true else { return }
        for type in next.components(on: table) {
            guard let page = try? await game.ask(Method.list, ["component": .string(type), "limit": JSON(ResourceUseStore.most)]), !Task.isCancelled else { return }
            var read: [(summary: JSON, detail: JSON)] = []
            for entry in page["entities"].arrayValue ?? [] {
                guard let id = entry["id"].stringValue else { continue }
                guard let detail = try? await game.ask(Method.get, ["id": .string(id)]), !Task.isCancelled else { return }
                read.append((summary: entry, detail: detail))
            }
            next.take(carriers: Int(page["total"].intValue ?? 0), of: type, read: read)
        }
        use = next
        readAt[table] = Date()
    }
}
