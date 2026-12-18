import OrraKit
import SwiftUI

/// A list the running game publishes, as a table: the lamps of the district, the loose bodies in
/// the physics world, the profiler's scopes. Any read method that can be called with nothing and
/// answers with a list of records is drawn this way, so a system that starts publishing one gets
/// its table with no new code.
///
/// A number in it can be changed where it stands when the same system publishes a method that
/// writes it: one that takes the record's `id` and a parameter named like the column, as
/// `lighting.lamp.set` takes `id` and `valve`. The parameter's limits are the cell's limits. A
/// record that says `adjustable: false`, or an answer that says `editable: false`, stays read-only.
///
/// A value that is a record's UUID is written as the record's name and leads to it.
struct LiveTable: View {
    let studio: Studio
    let game: StudioModel
    let method: MethodInfo
    /// The other methods of the system that published the list.
    var siblings: [MethodInfo] = []
    @State private var answer = JSON.null
    @State private var problem = ""

    /// The method that writes one column of one record, and the schema of the value it takes.
    private func writer(of column: String) -> (method: MethodInfo, schema: JSON)? {
        guard column != "id" else { return nil }
        for sibling in siblings where sibling.access == "write" && sibling.properties.contains(where: { $0.name == "id" }) {
            if let found = sibling.properties.first(where: { $0.name == column }) { return (sibling, found.schema) }
        }
        return nil
    }

    /// Writes one value, and shows it at once: the list itself is only asked for every few seconds.
    private func write(_ value: Double, to column: String, of index: Int, in list: String, with writer: MethodInfo, whole: Bool) {
        guard var members = answer.objectValue, var records = members[list]?.arrayValue, records.indices.contains(index),
            var record = records[index].objectValue, let id = record["id"]
        else { return }
        let sent: JSON = whole ? JSON(Int(value.rounded())) : JSON(value)
        game.call(writer.name, JSON(pairs: ["id": id, column: sent]))
        record[column] = sent
        records[index] = .object(record)
        members[list] = .array(records)
        answer = .object(members)
    }

    /// Whether a method can be shown as a table without being told anything: it only reads, and
    /// every parameter it takes can be left out.
    static func fits(_ method: MethodInfo) -> Bool {
        method.access == "read" && method.required.isEmpty && !method.properties.isEmpty
    }

    /// The first member of an answer that is a list of records.
    private var rows: (name: String, records: [JSON]) {
        for member in answer.objectValue?.members ?? [] {
            if let items = member.value.arrayValue, let first = items.first, first.objectValue != nil { return (member.key, items) }
        }
        return ("", [])
    }

    /// The record a value stands for, when it is the UUID of one.
    private func named(_ value: JSON) -> (name: String, ref: ObjectRef)? {
        guard let text = value.stringValue, text.count == 36, let target = studio.resources.targets[text],
            let table = studio.resources.tables.first(where: { $0.name == target.table })
        else { return nil }
        let name = target.table + "." + target.record
        return (name, ObjectRef(.resources, "record", table.path + "#" + target.record, title: name))
    }

    /// The members that are single values or short vectors, in the order the first record has them.
    private func columns(_ records: [JSON]) -> [(key: String, label: String, unit: String, width: CGFloat)] {
        guard let first = records.first?.objectValue else { return [] }
        return first.members.compactMap { member in
            switch member.value {
            case .object: return nil
            case .array(let items) where items.count > 4 || items.contains(where: { $0.doubleValue == nil }): return nil
            default: break
            }
            let title = Property.name(member.key)
            var widest = CGFloat(max(title.label.count, title.unit.count)) * 6.6
            for record in records.prefix(60) { widest = max(widest, CGFloat((named(record[member.key])?.name ?? Property.text(record[member.key])).count) * 7.2) }
            return (member.key, title.label, title.unit, min(max(widest, 44), 260))
        }
    }

    var body: some View {
        let found = rows
        let columns = columns(found.records)
        // An answer with no list of records in it has nothing to tabulate, so nothing is drawn.
        let empty = !answer.isNull && found.name.isEmpty && problem.isEmpty
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 8) {
                Text(Property.name(String(method.name.split(separator: ".").dropFirst().joined(separator: " "))).label)
                    .font(Theme.label(14, .bold)).foregroundStyle(Theme.ink)
                Text(method.name).font(Theme.mono(11)).foregroundStyle(Theme.muted)
                if let total = answer["total"].intValue, Int(total) > found.records.count {
                    Chip(text: "\(found.records.count) of \(total)")
                } else if !found.records.isEmpty {
                    Chip(text: "\(found.records.count)")
                }
                Spacer(minLength: 0)
            }
            .help(method.summary)
            if !problem.isEmpty {
                Text(problem).font(Theme.label(12)).foregroundStyle(Theme.red).lineLimit(2)
            } else if found.records.isEmpty {
                Text(answer.isNull ? "Loading…" : "No entries").font(Theme.label(12)).foregroundStyle(Theme.muted)
            } else {
                ScrollView([.horizontal, .vertical]) {
                    LazyVStack(alignment: .leading, spacing: 0, pinnedViews: [.sectionHeaders]) {
                        Section {
                            ForEach(Array(found.records.prefix(200).enumerated()), id: \.offset) { index, record in
                                let open = answer["editable"].boolValue != false && record["adjustable"].boolValue != false && !record["id"].isNull
                                HStack(spacing: 0) {
                                    ForEach(columns, id: \.key) { column in
                                        if open, let number = record[column.key].doubleValue, let writer = writer(of: column.key) {
                                            let whole = writer.schema["type"].stringValue == "integer"
                                            let least = writer.schema["minimum"].doubleValue
                                            let most = writer.schema["maximum"].doubleValue
                                            NumberField(
                                                value: number, range: least.flatMap { low in most.flatMap { high in low < high ? low...high : nil } },
                                                integer: whole, alignment: .trailing
                                            ) { write($0, to: column.key, of: index, in: found.name, with: writer.method, whole: whole) }
                                            .frame(width: column.width + 8, height: 20)
                                            .padding(.horizontal, 4)
                                            .help(writer.method.summary)
                                        } else if let target = named(record[column.key]) {
                                            Button { studio.navigator.open(target.ref) } label: {
                                                Text(target.name).font(Theme.mono(11.5)).foregroundStyle(Theme.gold).lineLimit(1).frame(width: column.width, alignment: .leading).padding(.horizontal, 8)
                                            }
                                            .buttonStyle(.studio)
                                            .help(record[column.key].stringValue ?? "")
                                        } else {
                                            Text(Property.text(record[column.key]))
                                                .font(Theme.mono(11.5)).foregroundStyle(Theme.text).monospacedDigit().lineLimit(1)
                                                .frame(width: column.width, alignment: record[column.key].doubleValue == nil ? .leading : .trailing)
                                                .padding(.horizontal, 8)
                                        }
                                    }
                                }
                                .frame(height: 24)
                            }
                        } header: {
                            HStack(spacing: 0) {
                                ForEach(columns, id: \.key) { column in
                                    VStack(alignment: .leading, spacing: 0) {
                                        Text(column.label).foregroundStyle(Theme.text).lineLimit(1)
                                        if !column.unit.isEmpty { Text(column.unit).font(Theme.mono(10)).foregroundStyle(Theme.muted.opacity(0.75)) }
                                    }
                                    .frame(width: column.width, alignment: .leading)
                                    .padding(.horizontal, 8)
                                    .help(column.key)
                                }
                            }
                            .font(Theme.label(11, .medium))
                            .frame(height: 34)
                            .background(Color(hex: 0x13161E))
                        }
                    }
                    .frame(maxWidth: .infinity, alignment: .topLeading)
                }
                .frame(height: min(CGFloat(found.records.prefix(200).count) * 24 + 36, 240))
                .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Color(hex: 0x0C0E14)))
                .clipShape(RoundedRectangle(cornerRadius: 10, style: .continuous))
            }
        }
        .padding(12)
        .card()
        .frame(height: empty ? 0 : nil)
        .opacity(empty ? 0 : 1)
        // Asked for while it is on screen, at a gentle rate: the game answers between frames.
        .task(id: game.connected) {
            while game.connected, !Task.isCancelled {
                game.request(method.name) { result in
                    switch result {
                    case .success(let value):
                        answer = value
                        problem = ""
                    case .failure(let failure):
                        problem = failure.message
                    }
                }
                try? await Task.sleep(for: .seconds(3))
            }
        }
    }
}
