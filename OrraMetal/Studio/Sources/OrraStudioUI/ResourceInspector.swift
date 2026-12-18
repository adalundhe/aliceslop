import AppKit
import OrraKit
import SwiftUI

// The inspector of the resource editor shows what the page does not. The page shows a record's values, as
// dials or as its row of the grid, so the inspector never lists them again. It says what a record is tied to:
// who in the running game is built on it, which component type is built on its table, the records it refers
// to and the records that refer to it. Its uuid is under its name, where the menu copies it.

extension Studio {
    func inspectResource(_ ref: ObjectRef) -> Inspection? {
        guard let table = resources.table(at: ref.container), let document = documents.document(ref.container) else { return nil }
        let records = document.value["resources"].arrayValue ?? []
        // A table with one record is that record, whichever of the two was opened.
        let chosen = ref.member.flatMap { member in records.firstIndex { $0["id"].stringValue == member } }
        guard let index = chosen ?? (records.count == 1 ? 0 : nil) else { return inspectTable(table, document) }
        return inspectRecord(table, document, records, index)
    }

    /// A table of several records: what it is for in its author's words, and what its records are tied to as a whole.
    private func inspectTable(_ table: ResourceStore.Table, _ document: Document) -> Inspection {
        var found = Inspection(kind: "Table", title: table.name, subtitle: table.path)
        if table.protected { found.marks.append(("hands-off", Theme.amber)) }
        if document.isDirty { found.marks.append(("edited", Theme.gold)) }
        found.note = table.about
        found.properties = [applies] + builtFor(table)
        found.actions = publishing(table, document) + [source(of: table)]
        let links = TableGroups.links(targets: resources.targets, users: resources.users)
        found.extra = AnyView(ResourceRelationsCard(
            studio: self, table: table.name, uuid: nil, relations: ResourceRelations.neighbours(of: table.name, links: links, tables: resources.tables),
            change: { _, _ in }))
        return found
    }

    /// One record. When it is the only one of its table it also stands for the table, and takes what the table has to say.
    private func inspectRecord(_ table: ResourceStore.Table, _ document: Document, _ records: [JSON], _ index: Int) -> Inspection {
        let record = records[index]
        let member = record["id"].stringValue ?? ""
        let uuid = record["uuid"].stringValue ?? ""
        let editable = !table.protected
        let alone = records.count == 1
        let base: [JSONText.Step] = [.key("resources"), .index(index)]
        var found = Inspection(kind: table.name, title: member, subtitle: uuid)
        if table.protected { found.marks.append(("hands-off", Theme.amber)) }
        if alone, document.isDirty { found.marks.append(("edited", Theme.gold)) }
        // Its author's words are read whole under the heading, the table's first when the record stands for it.
        // Where they may be changed, the row below is where the record's own are.
        found.note = [alone ? table.about : "", record["note"].stringValue ?? ""].filter { !$0.isEmpty }.joined(separator: "\n\n")
        var properties: [Property] = []
        if editable, let note = record["note"].stringValue {
            properties.append(Property(id: "note", label: "Note", value: .string(note), kind: .text, editable: true))
        }
        if alone { properties.append(applies) }
        properties += builtFor(table)
        found.properties = properties
        // Only what the page does not show is changed from here: the note, and a uuid that leads nowhere.
        let change: (Property, JSON) -> Void = { property, value in
            let parts = property.id.split(separator: ".").map(String.init)
            if property.id == "note" {
                document.edit { try $0.set(base + [.key("note")], value) }
            } else if parts.count == 2, parts[0] == "values" {
                document.edit { try $0.set(base + [.key("values"), .key(parts[1])], value) }
            }
        }
        found.change = change
        if alone { found.actions = publishing(table, document) }
        if editable {
            found.actions.append(InspectionAction(id: "Duplicate", symbol: "plus.square.on.square") { [navigator] in
                var copy = record
                var name = member + "Copy"
                var number = 2
                while records.contains(where: { $0["id"].stringValue == name }) {
                    name = member + "Copy\(number)"
                    number += 1
                }
                copy["id"] = .string(name)
                copy["uuid"] = .string(UUID().uuidString.lowercased())
                if document.edit({ try $0.append([.key("resources")], copy) }) {
                    navigator.open(ObjectRef(.resources, "record", document.path + "#" + name, title: name))
                }
            })
            if !alone {
                found.actions.append(InspectionAction(id: "Delete", symbol: "trash", tint: Theme.red) { [navigator] in
                    document.edit { try $0.remove(base) }
                    navigator.open(ObjectRef(.resources, "table", document.path, title: table.name))
                })
            }
        }
        if alone { found.actions.append(source(of: table)) }
        let relations =
            ResourceRelations.refersTo(record, of: table, targets: resources.targets, tables: resources.tables, editable: editable)
            + ResourceRelations.referredBy(uuid, users: resources.users, tables: resources.tables)
        found.extra = AnyView(ResourceRelationsCard(studio: self, table: table.name, uuid: uuid, relations: relations, change: change))
        return found
    }

    /// When a change to a table reaches the game.
    private var applies: Property {
        Property(
            id: "takes", label: "Applies", value: "next build", kind: .readout,
            help: "A table's values are compiled into the game, so a change is in the game after the next build")
    }

    /// The component types the code builds on a table's records, as the atlas knows them. Once the running game
    /// has shown one it is under "Used by", as a link to it in the scene, and is not said twice.
    private func builtFor(_ table: ResourceStore.Table) -> [Property] {
        guard !game.connected || resourceUses.use.components(on: table.name).isEmpty else { return [] }
        return (tableUses.known[table.name]?.components ?? []).map { name in
            Property(
                id: "component." + name, label: "Component", value: .string(name.components(separatedBy: "::").last ?? name), kind: .readout,
                help: name + " is built on a record of this table, in the code")
        }
    }

    /// Publishing a table's unsaved changes, or putting them back. Nothing when there are none.
    private func publishing(_ table: ResourceStore.Table, _ document: Document) -> [InspectionAction] {
        guard document.isDirty else { return [] }
        return [
            InspectionAction(id: "Publish", symbol: "arrow.up.circle.fill", prominent: true) { [resources] in resources.publish(document, name: table.name) },
            InspectionAction(id: "Revert", symbol: "arrow.uturn.backward") { document.revert() },
        ]
    }

    /// Showing the table's file where it is.
    private func source(of table: ResourceStore.Table) -> InspectionAction {
        InspectionAction(id: "Source", symbol: "doc.text") { [workspace] in
            NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: workspace.path(table.path))])
        }
    }
}

/// What a record, or a whole table, is tied to. First who uses it in the running game, which is asked for
/// only while this is on screen; then the links among the records themselves.
struct ResourceRelationsCard: View {
    let studio: Studio
    /// The table's name, which is what a component calls the family of its record.
    let table: String
    /// The record's uuid, or nil for the table as a whole.
    let uuid: String?
    /// The records it refers to and that refer to it, as rows.
    let relations: [Property]
    let change: (Property, JSON) -> Void

    var body: some View {
        let game = studio.game, uses = studio.resourceUses
        VStack(spacing: Theme.gap) {
            PropertyGrid(properties: uses.use.rows(uses.phase(of: table, record: uuid != nil, in: game), table: table, uuid: uuid), follow: { studio.navigator.open($0) })
                .padding(12)
                .card()
            if !relations.isEmpty {
                PropertyGrid(properties: relations, change: change, follow: { studio.navigator.open($0) })
                    .padding(12)
                    .card()
            }
        }
        // The game is asked while this shows and it runs, and again every half minute, since entities come and go.
        // Going from one record of a table to another asks nothing new: the table's carriers answer for all its records.
        .task(id: "\(table)/\(uuid != nil)/\(game.connected)") {
            while game.connected, !Task.isCancelled {
                await uses.look(at: table, record: uuid != nil, in: game)
                try? await Task.sleep(for: .seconds(30))
            }
        }
    }
}
