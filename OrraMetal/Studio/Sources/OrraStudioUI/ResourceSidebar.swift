import OrraKit
import SwiftUI

/// The list of the resource editor: every table of authored constants, under headings that say what uses
/// it. A heading is the part of the code whose sources name the table, as the engine's atlas knows it; for
/// a table the atlas says nothing of, it is what the records themselves say. One field finds a table by its
/// name or by its heading.
struct ResourceSidebar: View {
    let studio: Studio
    @Binding var filter: String
    private let navigator: StudioNavigator
    private let resources: ResourceStore
    private let uses: TableUses
    @ObservedObject private var documents: DocumentStore

    init(studio: Studio, filter: Binding<String>) {
        self.studio = studio
        _filter = filter
        navigator = studio.navigator
        resources = studio.resources
        uses = studio.tableUses
        documents = studio.documents
    }

    /// The file of the table that is open, which is how its row is known.
    private var path: String? {
        guard let ref = navigator.current, ref.editor == .resources else { return nil }
        return ref.container
    }

    private var query: String { filter.trimmingCharacters(in: .whitespaces) }

    /// The headings with the tables under each that answer what was typed. A heading that answers it itself
    /// shows all its tables, so that typing a part of the code lists what that part uses.
    private var shown: [(group: TableGroups.Group, tables: [ResourceStore.Table])] {
        let byName = Dictionary(resources.tables.map { ($0.name, $0) }, uniquingKeysWith: { first, _ in first })
        let groups = TableGroups.grouped(
            resources.tables.map(\.name), areas: uses.areas, links: TableGroups.links(targets: resources.targets, users: resources.users))
        let query = query
        return groups.compactMap { group -> (group: TableGroups.Group, tables: [ResourceStore.Table])? in
            let whole = query.isEmpty || group.title.localizedCaseInsensitiveContains(query)
            let tables = group.tables.filter { whole || $0.localizedCaseInsensitiveContains(query) }.compactMap { byName[$0] }
            return tables.isEmpty ? nil : (group: group, tables: tables)
        }
    }

    var body: some View {
        let shown = shown
        // Each row is known to the list by its table's name, which is how the open table is brought into view.
        EditorSidebar(prompt: "Filter tables", filter: $filter, reveal: path.flatMap { resources.table(at: $0)?.name }) {
            if !resources.problem.isEmpty {
                Text(resources.problem).font(Theme.label(12)).foregroundStyle(Theme.red).padding(8)
            }
            ForEach(shown, id: \.group.id) { section in
                SectionTitle(title: section.group.title, note: "\(section.tables.count)").help(section.group.why)
                ForEach(section.tables) { table in row(table) }
            }
            if shown.isEmpty, resources.loaded, !query.isEmpty {
                Text("No results").font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.horizontal, 10).padding(.vertical, 4)
            }
        }
    }

    /// One table. Its note is how many records it holds, and its mark says when it is invalid or has unsaved changes.
    private func row(_ table: ResourceStore.Table) -> some View {
        let dirty = documents.open[table.path]?.isDirty == true
        return ListRow(
            title: table.name, note: dirty ? "edited" : "\(table.records)", mark: !table.issue.isEmpty ? Theme.red : dirty ? Theme.gold : nil,
            selected: path == table.path
        ) { navigator.open(ObjectRef(.resources, "table", table.path, title: table.name)) }
        .help(ResourceSidebar.about(table, uses.known[table.name]))
        .id(table.name)
    }

    /// What a table is for and who names it, for its tooltip: its author's words, then the files that name it.
    static func about(_ table: ResourceStore.Table, _ facts: TableFacts?) -> String {
        var lines: [String] = []
        if !table.about.isEmpty { lines.append(table.about) }
        if !table.issue.isEmpty { lines.append(table.issue) }
        if let facts, !facts.sources.isEmpty {
            let files = facts.sources.prefix(6).map { ($0 as NSString).lastPathComponent }.joined(separator: ", ")
            lines.append("Referenced in " + files + (facts.sources.count > 6 ? " and \(facts.sources.count - 6) more" : ""))
        }
        return lines.joined(separator: "\n")
    }
}
