import AppKit
import OrraKit
import SwiftUI

/// What the engine's resource compiler says about the tables: their fields, whether each is valid,
/// and which record every UUID in the project belongs to.
@MainActor
@Observable
final class ResourceStore {
    struct Field: Equatable {
        let name: String
        let type: String
    }

    struct Table: Identifiable, Equatable {
        let name: String
        let path: String
        let fields: [Field]
        let records: Int
        let about: String
        /// The project has declared this file off limits.
        let protected: Bool
        /// Why this table cannot be published now, when the compiler and the generated code on disk
        /// disagree about it. Empty when they agree.
        let blocked: String
        let issue: String
        var id: String { name }
    }

    /// What a UUID names: a record of a table, or a graph.
    struct Target: Equatable {
        let table: String
        let record: String
        let graph: String
    }

    /// A record that refers to another through one of its fields.
    struct Link: Equatable {
        let table: String
        let record: String
        let field: String
    }

    private(set) var tables: [Table] = []
    private(set) var targets: [String: Target] = [:]
    /// For each UUID, the records that refer to it.
    private(set) var users: [String: [Link]] = [:]
    private(set) var loaded = false
    private(set) var problem = ""
    private(set) var issues: [String: String] = [:]
    private(set) var saving: Set<String> = []

    private let service: EngineService
    private let workspace: Workspace
    @ObservationIgnored private var examined: [String: String] = [:]
    @ObservationIgnored private var loading = false

    init(workspace: Workspace, service: EngineService) {
        self.workspace = workspace
        self.service = service
    }

    func table(at path: String) -> Table? { tables.first { $0.path == path } }

    func load(force: Bool = false) {
        guard !loading, force || !loaded else { return }
        loading = true
        service.request("resource.catalogue") { result in
            Task { @MainActor in
                self.loading = false
                switch result {
                case .success(let found):
                    self.tables = (found["tables"].arrayValue ?? []).map { entry in
                        Table(
                            name: entry["name"].stringValue ?? "?", path: entry["path"].stringValue ?? "",
                            fields: (entry["fields"].objectValue?.members ?? []).map { Field(name: $0.key, type: $0.value.stringValue ?? "") },
                            records: Int(entry["records"].intValue ?? 0), about: entry["about"].stringValue ?? "",
                            protected: entry["protected"].boolValue ?? false, blocked: entry["out_of_step"].stringValue ?? "",
                            issue: entry["issue"].stringValue ?? "")
                    }
                    var targets: [String: Target] = [:]
                    for member in found["uuids"].objectValue?.members ?? [] {
                        targets[member.key] = Target(
                            table: member.value["table"].stringValue ?? "", record: member.value["id"].stringValue ?? "",
                            graph: member.value["graph"].stringValue ?? "")
                    }
                    self.targets = targets
                    var users: [String: [Link]] = [:]
                    for member in found["links"].objectValue?.members ?? [] {
                        users[member.key] = (member.value.arrayValue ?? []).map {
                            Link(table: $0["table"].stringValue ?? "", record: $0["id"].stringValue ?? "", field: $0["field"].stringValue ?? "")
                        }
                    }
                    self.users = users
                    self.problem = ""
                    self.loaded = true
                case .failure(let failure):
                    self.problem = failure.message
                }
            }
        }
    }

    /// Asks the compiler whether a table is valid as it stands. Skipped when nothing changed.
    func examine(_ document: Document, name: String) {
        let text = document.working.text
        guard examined[document.path] != text else { return }
        examined[document.path] = text
        var payload = JSONObject()
        payload["name"] = .string(name)
        payload["text"] = .string(text)
        let path = document.path
        service.request("resource.check", payload) { result in
            Task { @MainActor in
                guard self.examined[path] == text else { return }
                if case .failure(let failure) = result { self.issues[path] = failure.message } else { self.issues[path] = "" }
            }
        }
    }

    /// Writes the table exactly as edited and cooks it, under the machine's build lock. The lock
    /// can be busy for a while, so this runs apart and reports back.
    func publish(_ document: Document, name: String) {
        let path = document.path
        guard !saving.contains(path) else { return }
        let submitted = document.working.text
        var payload = JSONObject()
        payload["name"] = .string(name)
        payload["text"] = .string(submitted)
        payload["revision"] = .string(document.baseRevision)
        saving.insert(path)
        service.once("resource.save", payload) { result in
            Task { @MainActor in
                self.saving.remove(path)
                switch result {
                case .success(let reply):
                    document.acknowledgePublish(submitted, revision: reply["revision"].stringValue)
                    self.examined[path] = nil
                    self.load(force: true)
                case .failure(let failure):
                    self.issues[path] = failure.message
                    if failure.code == RemoteError.busy {
                        document.markConflicted(failure.message)
                    }
                }
            }
        }
    }
}

/// The resource editor: every table of authored constants, one of them open: as a grid of its records, or as
/// its one record when it has only one.
struct ResourceEditor: View {
    let studio: Studio
    private let navigator: StudioNavigator
    private let resources: ResourceStore
    @ObservedObject private var documents: DocumentStore
    @State private var filter = ""

    init(studio: Studio) {
        self.studio = studio
        navigator = studio.navigator
        resources = studio.resources
        documents = studio.documents
    }

    private var path: String? {
        guard let ref = navigator.current, ref.editor == .resources else { return nil }
        return ref.container
    }

    var body: some View {
        HStack(alignment: .top, spacing: Theme.gap) {
            if navigator.sidebarOpen { ResourceSidebar(studio: studio, filter: $filter) }
            if let path, let table = resources.table(at: path), let document = documents.document(path) {
                TableSurface(table: table, document: document, resources: resources, navigator: navigator).id(path)
            } else {
                EditorSurface {
                    EmptyNote(symbol: Editor.resources.symbol, text: resources.loaded ? "Select a table" : "Loading tables…")
                }
            }
        }
        .onAppear {
            resources.load()
            // What uses each table in the code, for the list's headings and the inspector.
            studio.atlasShelf.load(studio.workspace)
        }
        // The engine's atlas is read once for the whole of Studio; this editor takes from it what it says of tables.
        .onChange(of: studio.atlasShelf.readings, initial: true) {
            if let atlas = studio.atlasShelf.atlas { studio.tableUses.take(atlas) }
        }
    }
}

/// One table: its heading, and its records as a grid or its one record as dials.
private struct TableSurface: View {
    let table: ResourceStore.Table
    @ObservedObject var document: Document
    let resources: ResourceStore
    let navigator: StudioNavigator

    /// Writes one field of one record, or one axis of it, into the working copy.
    private func change(_ index: Int, _ field: ResourceStore.Field, _ axis: Int?, _ value: JSON) {
        var path: [JSONText.Step] = [.key("resources"), .index(index), .key("values"), .key(field.name)]
        if let axis { path.append(.index(axis)) }
        var written = value
        // An unsigned field cannot hold a negative number; the compiler would refuse the table.
        if field.type == "uint", let whole = value.intValue, whole < 0 { written = 0 }
        document.edit { try $0.set(path, written) }
    }

    /// Goes to the record or the graph a uuid names.
    private func follow(_ uuid: String) {
        guard let target = resources.targets[uuid] else { return }
        if target.graph.isEmpty, let other = resources.tables.first(where: { $0.name == target.table }) {
            navigator.open(ObjectRef(.resources, "record", other.path + "#" + target.record, title: target.record))
        } else if !target.graph.isEmpty {
            navigator.open(ObjectRef(.graphs, "graph", "OrraMetal/Game/Graphs/\(target.graph).json", title: target.graph))
        }
    }

    var body: some View {
        let issue = resources.issues[document.path] ?? ""
        let records = document.value["resources"].arrayValue ?? []
        EditorSurface {
            VStack(alignment: .leading, spacing: 10) {
                HStack(spacing: 10) {
                    Text(table.name).font(Theme.display(24)).foregroundStyle(Theme.ink)
                    Chip(text: records.count == 1 ? "1 record" : "\(records.count) records")
                    Chip(text: table.fields.count == 1 ? "1 field" : "\(table.fields.count) fields")
                    if table.protected { Chip(text: "read-only", tint: Theme.amber, dot: true) }
                    if !table.blocked.isEmpty {
                        Chip(text: "cannot publish", tint: Theme.amber, dot: true)
                            .help("Generated code is out of sync with the resource compiler (\(table.blocked)). Rebuild before publishing.")
                    }
                    if issue.isEmpty {
                        Chip(text: "valid", tint: Theme.green, dot: true)
                    } else {
                        Chip(text: "invalid", tint: Theme.red, dot: true).help(issue)
                    }
                    if document.isDirty { Chip(text: "edited", tint: Theme.gold, dot: true) }
                    if document.conflicted { Chip(text: "changed on disk", tint: Theme.amber, dot: true) }
                    if resources.saving.contains(document.path) { Chip(text: "Publishing", tint: Theme.blue, dot: true) }
                    Spacer(minLength: 0)
                    if document.isDirty {
                        PillButton(symbol: "arrow.uturn.backward", title: "Revert") { document.revert() }
                        PillButton(symbol: "arrow.up.circle.fill", title: "Publish", prominent: true) {
                            resources.publish(document, name: table.name)
                        }
                        .help("Save table and regenerate compiled code under the build lock (⌘S).")
                    }
                }
                if !issue.isEmpty {
                    Text(issue).font(Theme.label(12, .medium)).foregroundStyle(Theme.red).lineLimit(3).copyable(issue)
                }
                // A table with one record is shown as that record. A table with several is a table.
                if records.count == 1 {
                    RecordDials(
                        table: table, record: records[0], targets: resources.targets, editable: !table.protected,
                        change: { field, axis, value in change(0, field, axis, value) }, follow: { follow($0) })
                } else {
                    ResourceGrid(
                        table: table, records: records, targets: resources.targets, selected: navigator.current?.member,
                        editable: !table.protected,
                        select: { id in navigator.open(ObjectRef(.resources, "record", document.path + "#" + id, title: id)) },
                        change: { index, field, axis, value in change(index, field, axis, value) }, follow: { follow($0) })
                }
            }
            .padding(16)
        }
        .onAppear { resources.examine(document, name: table.name) }
        .onChange(of: document.working.text) { resources.examine(document, name: table.name) }
    }
}

/// Records down, fields across. The headings and the record names stay in view while the values
/// scroll beneath them, and the selected record's values are changed where they stand.
private struct ResourceGrid: View {
    struct Column: Identifiable {
        let field: ResourceStore.Field
        let label: String
        let unit: String
        let width: CGFloat
        var id: String { field.name }
    }

    let table: ResourceStore.Table
    let records: [JSON]
    let targets: [String: ResourceStore.Target]
    let selected: String?
    let editable: Bool
    let select: (String) -> Void
    let change: (Int, ResourceStore.Field, Int?, JSON) -> Void
    let follow: (String) -> Void
    @State private var across: CGFloat = 0

    private static let nameWidth: CGFloat = 184
    private static let rowHeight: CGFloat = 30
    private static let ground = Color(hex: 0x0C0E14)
    private static let lit = Color(hex: 0x262A35)
    private static let head = Color(hex: 0x13161E)

    /// Each column is as wide as its heading and its widest value need.
    private var columns: [Column] {
        table.fields.map { field in
            let named = Property.name(field.name)
            let heading = CGFloat(max(named.label.count, (named.unit.isEmpty ? field.type : named.unit).count)) * 6.4
            var widest: CGFloat = 0
            for record in records.prefix(160) { widest = max(widest, CGFloat(text(record["values"][field.name], field).count) * 7.3) }
            let least: CGFloat = field.type == "float3" ? 150 : field.type == "bool" ? 44 : 58
            return Column(field: field, label: named.label, unit: named.unit, width: min(max(heading, widest, least), 240))
        }
    }

    private func text(_ value: JSON, _ field: ResourceStore.Field) -> String {
        switch field.type {
        case "uuid":
            guard let uuid = value.stringValue else { return "–" }
            guard let target = targets[uuid] else { return String(uuid.prefix(13)) }
            return target.graph.isEmpty ? "\(target.table).\(target.record)" : target.graph
        default:
            return Property.text(value)
        }
    }

    var body: some View {
        let columns = self.columns
        GeometryReader { proxy in
            ScrollView([.horizontal, .vertical]) {
                LazyVStack(alignment: .leading, spacing: 0, pinnedViews: [.sectionHeaders]) {
                    Section {
                        ForEach(Array(records.enumerated()), id: \.offset) { index, record in
                            row(index, record, columns)
                        }
                    } header: {
                        heading(columns)
                    }
                }
                // A scroll view centres what is smaller than it; the grid starts at the top left.
                .frame(minWidth: proxy.size.width, minHeight: proxy.size.height, alignment: .topLeading)
            }
            .onScrollGeometryChange(for: CGFloat.self) { max(0, $0.contentOffset.x) } action: { _, next in across = next }
        }
        .background(RoundedRectangle(cornerRadius: 14, style: .continuous).fill(ResourceGrid.ground))
        .clipShape(RoundedRectangle(cornerRadius: 14, style: .continuous))
    }

    private func heading(_ columns: [Column]) -> some View {
        HStack(spacing: 0) {
            Text("Record")
                .padding(.leading, 14)
                .frame(width: ResourceGrid.nameWidth, height: 40, alignment: .leading)
                .background(ResourceGrid.head)
                .offset(x: across)
                .zIndex(1)
            ForEach(columns) { column in
                VStack(alignment: column.field.type == "uuid" ? .leading : .trailing, spacing: 1) {
                    Text(column.label).foregroundStyle(Theme.text).lineLimit(1)
                    Text(column.unit.isEmpty ? (column.field.type == "float" ? " " : column.field.type) : column.unit).font(Theme.mono(10)).foregroundStyle(Theme.muted.opacity(0.75))
                }
                .frame(width: column.width, alignment: column.field.type == "uuid" ? .leading : .trailing)
                .padding(.horizontal, 9)
                .help(column.field.name + " · " + column.field.type)
            }
            Spacer(minLength: 0)
        }
        .font(Theme.label(11, .medium))
        .foregroundStyle(Theme.muted)
        .frame(height: 40)
        .background(ResourceGrid.head)
    }

    private func row(_ index: Int, _ record: JSON, _ columns: [Column]) -> some View {
        let id = record["id"].stringValue ?? ""
        let on = selected == id
        return HStack(spacing: 0) {
            Text(id)
                .font(Theme.label(12, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                .padding(.leading, 14)
                .frame(width: ResourceGrid.nameWidth, height: ResourceGrid.rowHeight, alignment: .leading)
                .background(on ? ResourceGrid.lit : ResourceGrid.ground)
                .offset(x: across)
                .zIndex(1)
            ForEach(columns) { column in
                cell(index, record["values"][column.field.name], column, live: on && editable)
                    .frame(width: column.width, alignment: column.field.type == "uuid" ? .leading : .trailing)
                    .padding(.horizontal, 9)
            }
            Spacer(minLength: 0)
        }
        .frame(height: ResourceGrid.rowHeight)
        .background(on ? ResourceGrid.lit : Color.clear)
        .contentShape(Rectangle())
        .onTapGesture { select(id) }
        .clickable()
    }

    @ViewBuilder private func cell(_ index: Int, _ value: JSON, _ column: Column, live: Bool) -> some View {
        let field = column.field
        switch field.type {
        case "bool":
            if live {
                Switch(on: value.boolValue ?? false) { change(index, field, nil, .bool($0)) }
            } else {
                Image(systemName: value.boolValue == true ? "checkmark" : "minus")
                    .font(.system(size: 10, weight: .bold))
                    .foregroundStyle(value.boolValue == true ? Theme.green : Theme.muted)
            }
        case "uuid":
            let known = value.stringValue.flatMap { targets[$0] } != nil
            Button {
                if let uuid = value.stringValue { follow(uuid) }
            } label: {
                Text(text(value, field)).font(Theme.mono(11)).foregroundStyle(known ? Theme.gold : Theme.muted).lineLimit(1)
            }
            .buttonStyle(.studio)
            .disabled(!known)
        case "float3":
            if live {
                HStack(spacing: 3) {
                    ForEach(0..<3, id: \.self) { axis in
                        NumberField(value: value[axis].doubleValue ?? 0, alignment: .trailing) { change(index, field, axis, JSON($0)) }
                    }
                }
            } else {
                Text(text(value, field)).font(Theme.mono(11.5)).foregroundStyle(Theme.text).monospacedDigit().lineLimit(1)
            }
        default:
            if live {
                let whole = field.type == "int" || field.type == "uint"
                NumberField(value: value.doubleValue ?? 0, integer: whole, alignment: .trailing) {
                    change(index, field, nil, whole ? JSON(Int($0.rounded())) : JSON($0))
                }
            } else {
                Text(text(value, field)).font(Theme.mono(11.5)).foregroundStyle(Theme.text).monospacedDigit().lineLimit(1)
            }
        }
    }
}

// MARK: - Finding tables and records

extension Studio {
    func searchResources() -> [SearchResult] {
        var out = resources.tables.map { table in
            SearchResult(id: "table-" + table.name, title: table.name, kind: "Table", symbol: Editor.resources.symbol) { [navigator] in
                navigator.open(ObjectRef(.resources, "table", table.path, title: table.name))
            }
        }
        // Every record, by its own name. A table with one record named after it would only repeat the table.
        let paths = Dictionary(resources.tables.map { ($0.name, $0.path) }, uniquingKeysWith: { first, _ in first })
        for (uuid, target) in resources.targets where target.graph.isEmpty && target.record != target.table {
            guard let path = paths[target.table] else { continue }
            out.append(SearchResult(id: "record-" + uuid, title: target.record, kind: "Record · " + target.table, symbol: "tablecells") { [navigator] in
                navigator.open(ObjectRef(.resources, "record", path + "#" + target.record, title: target.record))
            })
        }
        return out
    }

    /// Links back from a record or a graph to the records that refer to it.
    func usedBy(_ uuid: String) -> [Property] {
        let paths = Dictionary(resources.tables.map { ($0.name, $0.path) }, uniquingKeysWith: { first, _ in first })
        return (resources.users[uuid] ?? []).prefix(40).compactMap { link in
            guard let path = paths[link.table] else { return nil }
            return Property(
                id: "user.\(link.table).\(link.record).\(link.field)", label: Property.name(link.field).label, value: .null,
                kind: .reference(ObjectRef(.resources, "record", path + "#" + link.record, title: "\(link.table).\(link.record)")),
                group: "Used by")
        }
    }
}
