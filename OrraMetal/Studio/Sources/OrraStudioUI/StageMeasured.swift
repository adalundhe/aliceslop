import OrraKit
import SwiftUI

/// What the engine says of a thing that it was not told, at the moment shown: how big a model stands, how fast
/// somebody walks, how warm it is where a probe is. A click on a row puts its curve on the timeline, and another
/// takes it off.
struct StageMeasured: View {
    let store: StageStore
    let item: String
    @State private var folded: Set<String> = []

    /// With more than this, the records start folded, so that the card does not push the rest away.
    private static let few = 14

    var body: some View {
        let measures = StageMeasures(store.performance?.values[item] ?? [:])
        if measures.count > 0 {
            let many = measures.count > StageMeasured.few && measures.groups.count > 1
            VStack(alignment: .leading, spacing: 2) {
                HStack(spacing: 8) {
                    Text("MEASURED").font(Theme.display(11)).tracking(0.9).foregroundStyle(Theme.muted)
                    Spacer(minLength: 0)
                    Text("\(measures.count)").font(Theme.label(11)).foregroundStyle(Theme.muted)
                }
                .padding(.bottom, 4)
                ForEach(measures.groups) { group in
                    // Folded by default when there are many, and then the set holds the ones that were opened.
                    let open = group.name.isEmpty || folded.contains(group.name) == many
                    if !group.name.isEmpty {
                        FoldTitle(title: StageWords.measured(group.name), note: "\(group.rows.count)", open: open) { folded.formSymmetricDifference([group.name]) }
                            .padding(.horizontal, -8)
                    }
                    if open { ForEach(group.rows) { StageMeasuredRow(store: store, item: item, row: $0) } }
                }
            }
            .padding(12)
            .card()
        }
    }
}

/// One quantity, its value now, and whether it is on the timeline.
private struct StageMeasuredRow: View {
    let store: StageStore
    let item: String
    let row: StageMeasures.Row
    @State private var hovering = false

    var body: some View {
        let on = store.charts(item, row)
        let words = StageWords.field(row.short)
        Button { store.chart(item, row) } label: {
            HStack(spacing: 8) {
                Image(systemName: "waveform.path").font(.system(size: 9, weight: .semibold))
                    .foregroundStyle(on ? Theme.gold : Theme.muted).opacity(on || hovering ? 1 : 0).frame(width: 12)
                Text(words.label).font(Theme.label(12, on ? .bold : .regular)).foregroundStyle(on ? Theme.ink : Theme.text).lineLimit(1)
                Spacer(minLength: 6)
                StageMeasuredValue(store: store, item: item, row: row, unit: words.unit)
            }
            .padding(.vertical, 3)
            .background(RoundedRectangle(cornerRadius: 6, style: .continuous).fill(hovering ? Theme.hover : Color.clear).padding(.horizontal, -6))
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
        .help(row.name + (on ? "\nOn the timeline" : "\nPut it on the timeline"))
    }
}

/// The value itself, which is the only part of a row that changes as the shot plays.
private struct StageMeasuredValue: View {
    let store: StageStore
    let item: String
    let row: StageMeasures.Row
    let unit: String

    var body: some View {
        let frame = store.frame
        let parts = row.curves.compactMap { store.performance?.value(item, $0, at: frame) }
        Text(parts.map { Property.brief($0) }.joined(separator: "  ") + (unit.isEmpty ? "" : " " + unit))
            .font(Theme.mono(12)).foregroundStyle(Theme.ink).monospacedDigit().lineLimit(1)
    }
}
