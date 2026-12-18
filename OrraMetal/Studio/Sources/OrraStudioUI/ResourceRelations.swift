import Foundation
import OrraKit

/// What the entities of the running game say of the records they are built on. A resource is authored once
/// and never changes; what changes is the instances that point to it, so this is how a record is tied to what
/// is in the world now.
///
/// The game says it one entity at a time: `component.types` counts the carriers of each type, `entity.list`
/// names them, and only `entity.get` gives a component's record, as `{"uuid", "family"}` where the family is
/// the table's name. So this is built up from those three answers, and it knows how much of the game it has
/// read.
struct ResourceUse: Equatable {
    /// An entity with a component that is built on a record.
    struct User: Identifiable, Equatable {
        /// The entity's id in the running game.
        let entity: String
        let name: String
        /// The component of it that is built on the record, by the game's name for the type.
        let component: String
        /// The record's uuid. Empty when the component holds no record just now.
        let uuid: String

        var id: String { entity + "/" + component }
    }

    /// The carriers of one component type, as far as they were read.
    struct Reading: Equatable {
        /// How many entities carry the type. `users` are the ones of them that were read.
        var carriers = 0
        var users: [User] = []
    }

    /// How many entities carry each component type now.
    private(set) var counts: [String: Int] = [:]
    /// The table each component type is built on, for the types that have shown a record.
    private(set) var families: [String: String] = [:]
    /// The types some entity has been read for, whether or not it showed a record.
    private(set) var sampled: Set<String> = []
    private(set) var readings: [String: Reading] = [:]

    /// Takes the answer of `component.types`: how many entities carry each type.
    mutating func take(types answer: JSON) {
        counts = [:]
        for type in answer["types"].arrayValue ?? [] {
            if let name = type["name"].stringValue { counts[name] = Int(type["count"].intValue ?? 0) }
        }
    }

    /// The types that some entity carries and no entity has been read for yet, by name. One whose sample died
    /// before it could be read is among them still, so nothing is claimed of it until another is read.
    var unsampled: [String] { counts.filter { $0.value > 0 && !sampled.contains($0.key) }.keys.sorted() }

    /// Takes the answer of `entity.get` for any entity. Every component it carries is a type that has now been
    /// looked at, and one that names a resource says which table its type is built on.
    mutating func sample(_ detail: JSON) {
        for component in detail["components"].arrayValue ?? [] {
            guard let type = component["type"].stringValue else { continue }
            sampled.insert(type)
            if let family = component["resource"]["family"].stringValue, !family.isEmpty { families[type] = family }
        }
    }

    /// Takes the carriers of one type: how many there are, and for each that was read its row of `entity.list`
    /// with the answer of `entity.get`. One that died in between, or dropped the component, is left out.
    mutating func take(carriers total: Int, of type: String, read: [(summary: JSON, detail: JSON)]) {
        var reading = Reading(carriers: total)
        for entry in read {
            guard let id = entry.summary["id"].stringValue, entry.detail["alive"].boolValue != false else { continue }
            sample(entry.detail)
            guard let component = (entry.detail["components"].arrayValue ?? []).first(where: { $0["type"].stringValue == type }) else { continue }
            let name = entry.detail["name"].stringValue ?? entry.summary["name"].stringValue ?? id
            reading.users.append(User(entity: id, name: name, component: type, uuid: component["resource"]["uuid"].stringValue ?? ""))
        }
        readings[type] = reading
    }

    /// The component types built on a table's records, by name.
    func components(on table: String) -> [String] { families.filter { $0.value == table }.keys.sorted() }

    /// How many entities carry a component built on some record of a table.
    func carriers(of table: String) -> Int { components(on: table).reduce(0) { $0 + (counts[$1] ?? 0) } }

    /// How many of those carriers were read, of how many there were when they were read.
    func coverage(of table: String) -> (read: Int, carriers: Int) {
        components(on: table).reduce(into: (read: 0, carriers: 0)) { sum, type in
            sum.read += readings[type]?.users.count ?? 0
            sum.carriers += readings[type]?.carriers ?? 0
        }
    }

    /// The entities built on one record, among those that were read.
    func users(of uuid: String, table: String) -> [User] {
        guard !uuid.isEmpty else { return [] }
        return components(on: table).flatMap { readings[$0]?.users ?? [] }.filter { $0.uuid == uuid }
    }
}

extension ResourceUse {
    /// How much can be said of the running game.
    enum Phase: Equatable {
        /// The game is not running.
        case stopped
        /// The game is running and does not publish its entities and their components.
        case unpublished
        /// The game is being asked.
        case asking
        case known
    }

    /// How many entities are listed by name before the count stands for the rest.
    static let listed = 40

    /// The rows of "Used by", for a record when `uuid` is given and for its whole table otherwise.
    ///
    /// With the game stopped there is one row with one word and nothing else. With it running: the component
    /// type built on the table, each a link to that type in the scene; then for a table how many entities
    /// carry it, and for a record the entities built on it, each a link, with their number when there are many.
    func rows(_ phase: Phase, table: String, uuid: String?) -> [Property] {
        let group = "Used by"
        func word(_ text: String, help: String = "") -> [Property] {
            [Property(id: "used.game", label: "Game", value: .string(text), kind: .readout, help: help, group: group)]
        }
        switch phase {
        case .stopped: return word("offline")
        case .asking: return word("asking")
        case .unpublished:
            return word("not published", help: "The running game does not list its entities and their components, so nothing can say who uses a record. It would have to answer component.types, entity.list and entity.get.")
        case .known: break
        }
        let types = components(on: table)
        guard !types.isEmpty else {
            // A type not yet read may be the one that is built on this table.
            guard unsampled.isEmpty else { return word("asking") }
            return [
                Property(
                    id: "used.component", label: "Component", value: "none", kind: .readout,
                    help: "No entity in the game now carries a component built on this table. The game says which table a component is built on only through an entity that carries one.",
                    group: group)
            ]
        }
        var out = types.map { type in
            Property(
                id: "used.component." + type, label: "Component", value: .null,
                kind: .reference(ObjectRef(.scene, "component", type, title: ComponentType.title(type))), help: type, group: group)
        }
        guard let uuid else {
            out.append(Property(
                id: "used.entities", label: "Entities", value: JSON(carriers(of: table)), kind: .readout,
                help: "How many entities carry a component built on a record of this table", group: group))
            return out
        }
        let users = users(of: uuid, table: table)
        let covered = coverage(of: table)
        if covered.read < covered.carriers {
            out.append(Property(
                id: "used.entities", label: "Entities", value: .string("\(users.count) of the first \(covered.read)"), kind: .readout,
                help: "\(covered.carriers) entities carry the component. The game gives a component's record for one entity at a time, so the first \(covered.read) were read. A count over all of them needs entity.list to take a record's uuid."
                    + (users.count > ResourceUse.listed ? " The first \(ResourceUse.listed) are listed." : ""),
                group: group))
        } else if users.isEmpty {
            out.append(Property(id: "used.entities", label: "Entities", value: "none", kind: .readout, help: "No entity in the game is built on this record now", group: group))
        } else if users.count > ResourceUse.listed {
            out.append(Property(id: "used.entities", label: "Entities", value: JSON(users.count), kind: .readout, help: "The first \(ResourceUse.listed) are listed", group: group))
        }
        out += users.prefix(ResourceUse.listed).map { user in
            Property(
                id: "used.entity." + user.id, label: user.entity, value: .null,
                kind: .reference(ObjectRef(.scene, "entity", user.entity, title: user.name)), help: ComponentType.title(user.component), group: group)
        }
        return out
    }
}

/// How the records of the vault are tied to one another, as links a person can follow: what a record refers
/// to through its uuid fields, and what refers to it.
enum ResourceRelations {
    /// Where a uuid leads: to a record of a table, or to a graph. Nil when nothing is known by it.
    static func link(to uuid: String, targets: [String: ResourceStore.Target], tables: [ResourceStore.Table]) -> ObjectRef? {
        guard let target = targets[uuid] else { return nil }
        guard target.graph.isEmpty else { return ObjectRef(.graphs, "graph", "OrraMetal/Game/Graphs/\(target.graph).json", title: target.graph) }
        guard let table = tables.first(where: { $0.name == target.table }) else { return nil }
        return ObjectRef(.resources, "record", table.path + "#" + target.record, title: target.table + "." + target.record)
    }

    /// What a record refers to: one row for each of its uuid fields. A uuid that leads somewhere is a link. One
    /// that leads nowhere is shown as it is written, and can be typed over where the table may be changed,
    /// since it is the only place a stray uuid can be put right.
    static func refersTo(_ record: JSON, of table: ResourceStore.Table, targets: [String: ResourceStore.Target], tables: [ResourceStore.Table], editable: Bool) -> [Property] {
        table.fields.filter { $0.type == "uuid" }.map { field -> Property in
            let value = record["values"][field.name]
            let label = Property.name(field.name).label
            if let target = value.stringValue.flatMap({ link(to: $0, targets: targets, tables: tables) }) {
                return Property(id: "values." + field.name, label: label, value: value, kind: .reference(target), help: field.name, group: "Refers to")
            }
            return Property(id: "values." + field.name, label: label, value: value, kind: .text, help: field.name + " · unresolved", group: "Refers to", editable: editable)
        }
    }

    /// The records that refer to one, each a link, with their number first when there are more than are listed.
    static func referredBy(_ uuid: String, users: [String: [ResourceStore.Link]], tables: [ResourceStore.Table], limit: Int = 40) -> [Property] {
        let paths = Dictionary(tables.map { ($0.name, $0.path) }, uniquingKeysWith: { first, _ in first })
        let referrers = (users[uuid] ?? []).filter { paths[$0.table] != nil }
        var out: [Property] = []
        if referrers.count > limit {
            out.append(Property(id: "users.count", label: "Records", value: JSON(referrers.count), kind: .readout, help: "The first \(limit) are listed", group: "Referred to by"))
        }
        out += referrers.prefix(limit).map { referrer in
            Property(
                id: "user.\(referrer.table).\(referrer.record).\(referrer.field)", label: Property.name(referrer.field).label, value: .null,
                kind: .reference(ObjectRef(.resources, "record", (paths[referrer.table] ?? "") + "#" + referrer.record, title: referrer.table + "." + referrer.record)),
                help: referrer.field, group: "Referred to by")
        }
        return out
    }

    /// The tables a table's records refer to, and the tables whose records refer to it, each a link.
    static func neighbours(of table: String, links: [String: Set<String>], tables: [ResourceStore.Table]) -> [Property] {
        func row(_ name: String, _ group: String) -> Property? {
            guard let other = tables.first(where: { $0.name == name }) else { return nil }
            return Property(
                id: group + "." + name, label: name, value: .null, kind: .reference(ObjectRef(.resources, "table", other.path, title: name)), group: group)
        }
        let named = (links[table] ?? []).sorted().compactMap { row($0, "Refers to") }
        let naming = links.filter { $0.value.contains(table) }.keys.sorted().compactMap { row($0, "Referred to by") }
        return named + naming
    }
}
