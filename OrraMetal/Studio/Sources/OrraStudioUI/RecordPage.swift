import OrraKit
import SwiftUI

/// A table that holds one record, shown as that record: each field a dial with its unit, to be dragged or
/// typed into where it stands. A table of one row said nothing a list of its fields does not say better.
struct RecordDials: View {
    let table: ResourceStore.Table
    let record: JSON
    let targets: [String: ResourceStore.Target]
    let editable: Bool
    /// Writes one field of the record, or one axis of it.
    let change: (ResourceStore.Field, Int?, JSON) -> Void
    /// Goes to the record or graph a uuid names.
    let follow: (String) -> Void

    private static let axes = ["X", "Y", "Z"]

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                // The record's own name, which need not be its table's. Its note and its uuid are in the inspector.
                Text(record["id"].stringValue ?? "").font(Theme.label(15, .bold)).foregroundStyle(Theme.ink)
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 240, maximum: 380), spacing: 10, alignment: .top)], alignment: .leading, spacing: 10) {
                    ForEach(table.fields, id: \.name) { field in dial(field) }
                }
            }
            .frame(maxWidth: .infinity, alignment: .leading)
        }
        .scrollIndicators(.never)
    }

    /// One field: its name and unit above, its value below.
    private func dial(_ field: ResourceStore.Field) -> some View {
        let named = Property.name(field.name)
        return VStack(alignment: .leading, spacing: 8) {
            HStack(alignment: .firstTextBaseline, spacing: 6) {
                Text(named.label).font(Theme.label(12)).foregroundStyle(Theme.text).lineLimit(1)
                Spacer(minLength: 4)
                if !named.unit.isEmpty { Text(named.unit).font(Theme.mono(11)).foregroundStyle(Theme.muted) }
            }
            control(field, record["values"][field.name])
        }
        .padding(12)
        .card(radius: 12)
        .help(field.name + " · " + field.type)
    }

    @ViewBuilder private func control(_ field: ResourceStore.Field, _ value: JSON) -> some View {
        switch field.type {
        case "bool":
            if editable {
                Switch(on: value.boolValue ?? false) { change(field, nil, .bool($0)) }.frame(height: 24)
            } else {
                still(value.boolValue == true ? "yes" : "no")
            }
        case "uuid":
            let uuid = value.stringValue ?? ""
            if let target = targets[uuid] {
                Button {
                    follow(uuid)
                } label: {
                    HStack(spacing: 4) {
                        Text(target.graph.isEmpty ? target.table + "." + target.record : target.graph).font(Theme.label(12, .medium)).lineLimit(1)
                        Image(systemName: "arrow.up.right").font(.system(size: 9, weight: .bold))
                    }
                    .foregroundStyle(Theme.gold)
                    .frame(height: 24)
                    .contentShape(Rectangle())
                }
                .buttonStyle(.studio)
                .help(uuid)
            } else if editable {
                // A uuid that leads nowhere can only be put right by typing the one that was meant.
                StageText(text: uuid, prompt: "uuid") { change(field, nil, .string($0)) }
            } else {
                still(uuid.isEmpty ? "–" : uuid)
            }
        case "float3":
            HStack(spacing: 6) {
                ForEach(0..<3, id: \.self) { axis in
                    HStack(spacing: 4) {
                        Text(RecordDials.axes[axis]).font(Theme.label(10, .bold)).foregroundStyle(Theme.muted)
                        if editable {
                            NumberField(value: value[axis].doubleValue ?? 0) { change(field, axis, JSON($0)) }
                        } else {
                            still(Property.text(value[axis]))
                        }
                    }
                }
            }
        default:
            let whole = field.type == "int" || field.type == "uint"
            if editable {
                NumberField(value: value.doubleValue ?? 0, integer: whole) { change(field, nil, whole ? JSON(Int($0.rounded())) : JSON($0)) }
            } else {
                still(Property.text(value))
            }
        }
    }

    /// A value that may not be changed here, as it is written.
    private func still(_ text: String) -> some View {
        Text(text).font(Theme.mono(12)).foregroundStyle(Theme.ink).monospacedDigit().lineLimit(1)
            .frame(maxWidth: .infinity, minHeight: 24, alignment: .leading)
            .copyable(text)
    }
}
