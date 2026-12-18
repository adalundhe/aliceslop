import Foundation

/// A part of the code that uses a table: a folder of the game or of the engine.
struct TableArea: Hashable {
    /// The folder from the engine's root, as in "Game/Physics".
    let id: String

    /// The folder's own name, which is its heading: "Physics".
    var title: String { id.split(separator: "/").last.map(String.init) ?? id }
}

/// The tables of the vault under short headings that say what uses them. Nothing here names a table: a
/// heading comes from the part of the code whose sources name the table, and where that is not known, from
/// the records themselves.
enum TableGroups {
    struct Group: Identifiable, Equatable {
        let id: String
        let title: String
        /// Why these stand together, for the heading's tooltip.
        let why: String
        let tables: [String]
    }

    /// Which tables each table's records refer to, read from the records: a record that holds the uuid of a
    /// record of another table ties the two tables.
    static func links(targets: [String: ResourceStore.Target], users: [String: [ResourceStore.Link]]) -> [String: Set<String>] {
        var out: [String: Set<String>] = [:]
        for (uuid, referrers) in users {
            guard let target = targets[uuid], target.graph.isEmpty, !target.table.isEmpty else { continue }
            for link in referrers where link.table != target.table { out[link.table, default: []].insert(target.table) }
        }
        return out
    }

    /// Puts every table under one heading.
    ///
    /// A table whose users are known goes under the part of the code that names it most; `areas` lists a
    /// table's parts with that one first. Of the tables no part is known for, those whose records refer to
    /// one another stand together under the one most referred to, and whatever is left stands under "Other".
    /// The parts come first by name, then the tables tied by their records, then the rest.
    static func grouped(_ tables: [String], areas: [String: [TableArea]], links: [String: Set<String>]) -> [Group] {
        var placed: [TableArea: [String]] = [:]
        var unplaced: [String] = []
        for name in tables.sorted() {
            if let area = areas[name]?.first { placed[area, default: []].append(name) } else { unplaced.append(name) }
        }
        // Two parts with the same name, one in the engine and one in the game, are told apart by saying which.
        let sharing = Dictionary(grouping: placed.keys, by: \.title).filter { $0.value.count > 1 }
        var out = placed.map { area, members in
            Group(
                id: "area:" + area.id, title: sharing[area.title] == nil ? area.title : area.id.replacingOccurrences(of: "/", with: " · "),
                why: "Named in the sources of " + area.id, tables: members)
        }
        .sorted { ($0.title, $0.id) < ($1.title, $1.id) }

        // The tables tied by their records, each set found by following the ties both ways.
        let open = Set(unplaced)
        var tied: [String: Set<String>] = [:]
        for name in unplaced {
            for other in links[name] ?? [] where open.contains(other) && other != name {
                tied[name, default: []].insert(other)
                tied[other, default: []].insert(name)
            }
        }
        var seen = Set<String>()
        var alone: [String] = []
        var sets: [Group] = []
        for name in unplaced where !seen.contains(name) {
            var members: [String] = []
            var next = [name]
            seen.insert(name)
            while let at = next.popLast() {
                members.append(at)
                for other in (tied[at] ?? []).sorted() where seen.insert(other).inserted { next.append(other) }
            }
            guard members.count > 1 else {
                alone.append(name)
                continue
            }
            members.sort()
            // The heading is the table the others refer to most, which is what they have in common.
            func referrers(_ table: String) -> Int { members.filter { $0 != table && (links[$0] ?? []).contains(table) }.count }
            let hub = members.max { (referrers($0), $1) < (referrers($1), $0) } ?? name
            sets.append(Group(id: "tied:" + hub, title: hub, why: "Their records refer to one another", tables: members))
        }
        out += sets.sorted { $0.title < $1.title }
        if !alone.isEmpty {
            let why = areas.isEmpty
                ? "Their records do not refer to one another, and what uses them in the code is not known"
                : "Nothing that was read of the code names these, and their records do not refer to one another"
            out.append(Group(id: "other", title: "Other", why: why, tables: alone))
        }
        return out
    }
}
