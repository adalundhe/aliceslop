import Foundation
import Observation
import OrraKit

/// What the engine's atlas says of one table: where in the code it is named, and what is built on it.
struct TableFacts: Equatable {
    /// The parts of the code whose sources name the table, the part that names it in the most files first.
    var areas: [TableArea] = []
    /// The source files that name it, from the repository's root.
    var sources: [String] = []
    /// The component types whose instances are built on its records, by their names in the code.
    var components: [String] = []
}

/// Where in the code each table is used, as the engine's atlas knows it. This is the one place in the
/// resource editor that speaks the atlas's names, so a change of name there is a change here and nowhere else.
///
/// Until the atlas has been read, and for any table it says nothing of, nothing is known and nothing is made
/// up: the list of tables then goes by what the records themselves say.
@MainActor
@Observable
final class TableUses {
    /// What is known of each table, by the table's name.
    private(set) var known: [String: TableFacts] = [:]

    /// The parts of the code that use each table, for the tables the atlas places.
    var areas: [String: [TableArea]] { known.compactMapValues { $0.areas.isEmpty ? nil : $0.areas } }

    /// Takes what the atlas says of the tables, each time it has been read.
    func take(_ atlas: Atlas) {
        let facts = TableUses.facts(in: atlas)
        if facts != known { known = facts }
    }

    /// What an atlas says of the tables.
    ///
    /// A table is a node of the kind `resourceTable`, which is the header generated from it; the header is named
    /// after the table, and that is the only convention relied on. Every edge that ends at that node, or at
    /// something the header declares, is shown by a place in some source file: that file names the table. A
    /// component built on the table's data is the edge `builtOn` among them.
    nonisolated static func facts(in atlas: Atlas) -> [String: TableFacts] {
        var out: [String: TableFacts] = [:]
        for table in atlas.nodes(.resourceTable) {
            let name = ((table.place.path as NSString).lastPathComponent as NSString).deletingPathExtension
            guard !name.isEmpty else { continue }
            var arriving = atlas.edges(to: table.id)
            for declared in atlas.edges(from: table.id, .declares) { arriving += atlas.edges(to: declared.to) }
            // What the header says of itself is not a use of it.
            let naming = arriving.filter { $0.from != table.id && $0.evidence.path != table.place.path }
            var facts = TableFacts()
            facts.sources = Set(naming.map(\.evidence.path)).sorted()
            facts.components = Set(naming.filter { $0.relation == .builtOn }.compactMap { atlas.node($0.from)?.qualifiedName }).sorted()
            var files: [TableArea: Int] = [:]
            for path in facts.sources {
                if let area = area(of: path) { files[area, default: 0] += 1 }
            }
            facts.areas = files.sorted { $0.value != $1.value ? $0.value > $1.value : $0.key.id < $1.key.id }.map(\.key)
            out[name] = facts
        }
        return out
    }

    /// The part of the code a source file belongs to: its folder under the engine or the game, as "Game/Physics"
    /// for "OrraMetal/Game/Physics/Matter.hpp". A file that stands directly in a layer belongs to the layer.
    nonisolated static func area(of path: String) -> TableArea? {
        var parts = path.split(separator: "/").map(String.init)
        if parts.first == "OrraMetal" { parts.removeFirst() }
        guard parts.count >= 2 else { return nil }
        return TableArea(id: parts.count >= 3 ? parts[0] + "/" + parts[1] : parts[0])
    }
}
