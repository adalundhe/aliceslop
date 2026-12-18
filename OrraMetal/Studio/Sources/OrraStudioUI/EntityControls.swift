import OrraKit
import SwiftUI
import simd

/// What can be changed about the selected entity in the running game, in its inspector.
///
/// Nothing here knows about lamps or loose bodies. A method that changes one thing takes an `id`, and
/// says in its schema which list that id comes from: "The lamp's id from lighting.lamps." The entity
/// is looked for in that list, by an id one of its components carries or by where it stands, and the
/// method is offered for the record that is it.
struct EntityControls: View {
    let game: StudioModel
    let entity: String
    @State private var found: [Control] = []

    struct Control {
        let method: MethodInfo
        /// What the method knows the entity by.
        let target: JSON
        /// The entity's record in the list that came from, for the values things have now.
        var record: JSON
    }

    /// The list a method's `id` comes from, when its schema names one.
    static func source(of method: MethodInfo) -> String? {
        guard method.access == "write", let about = method.properties.first(where: { $0.name == "id" })?.schema["description"].stringValue else { return nil }
        let words = about.split(whereSeparator: { " ,;()".contains($0) }).map { $0.trimmingCharacters(in: CharacterSet(charactersIn: ".")) }
        guard let from = words.firstIndex(of: "from"), words.indices.contains(from + 1), words[from + 1].contains(".") else { return nil }
        return words[from + 1]
    }

    /// The record in a list that is this entity: one with an id its components carry, or else the one
    /// that stands exactly where it does.
    static func match(_ detail: JSON, in records: [JSON]) -> JSON? {
        let carried = Set((detail["components"].arrayValue ?? []).compactMap { component -> String? in
            let id = component["fields"]["id"]
            return id.stringValue ?? id.intValue.map(String.init)
        })
        if let known = records.first(where: { record in (record["id"].stringValue ?? record["id"].intValue.map(String.init)).map(carried.contains) ?? false }) { return known }
        func place(_ value: JSON) -> SIMD3<Double>? {
            let at = (value.arrayValue ?? []).compactMap(\.doubleValue)
            return at.count == 3 ? SIMD3(at[0], at[1], at[2]) : nil
        }
        guard let here = place(detail["position"]) else { return nil }
        let near = records.compactMap { record in place(record["positionCm"]).map { (record, simd_distance($0, here)) } }.min { $0.1 < $1.1 }
        guard let near, near.1 < 2 else { return nil }
        return near.0
    }

    var body: some View {
        VStack(spacing: 8) {
            ForEach(found.indices, id: \.self) { index in
                if found.indices.contains(index) { row(index) }
            }
        }
        .task(id: "\(entity)/\(game.methods.count)") { await look() }
    }

    private func look() async {
        found = []
        let methods = game.methods.compactMap { method in EntityControls.source(of: method).map { (method, $0) } }
        guard !methods.isEmpty, let detail = try? await game.ask("entity.get", ["id": .string(entity)]) else { return }
        var lists: [String: [JSON]] = [:]
        for (method, source) in methods {
            if lists[source] == nil {
                let answer = try? await game.ask(source, ["limit": 256])
                lists[source] = (answer?.objectValue?.members ?? []).compactMap { member in
                    member.value.arrayValue.flatMap { $0.first?.objectValue == nil ? nil : $0 }
                }.first ?? []
            }
            guard !Task.isCancelled else { return }
            if let record = EntityControls.match(detail, in: lists[source] ?? []), !record["id"].isNull { found.append(Control(method: method, target: record["id"], record: record)) }
        }
    }

    @ViewBuilder private func row(_ index: Int) -> some View {
        let control = found[index]
        let fields = control.method.properties.filter { $0.name != "id" }
        // What the record already has is a state to set. Anything else is something to do.
        let states = fields.filter { !control.record[$0.name].isNull }
        if !states.isEmpty {
            PropertyGrid(
                properties: Property.editable(schema: JSON(pairs: ["properties": .object(states.reduce(into: JSONObject()) { $0[$1.name] = $1.schema })]), values: control.record),
                change: { property, value in
                    if var record = control.record.objectValue, found.indices.contains(index) {
                        record[property.id] = value
                        found[index].record = .object(record)
                    }
                    game.call(control.method.name, JSON(pairs: ["id": control.target, property.id: value]))
                }
            )
            .help(control.method.summary)
        } else {
            ActionForm(method: control.method, hidden: ["id"]) { params in
                var sent = params.objectValue ?? JSONObject()
                sent["id"] = control.target
                game.call(control.method.name, .object(sent))
            }
        }
    }
}
