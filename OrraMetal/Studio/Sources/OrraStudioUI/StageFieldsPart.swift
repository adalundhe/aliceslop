import OrraKit
import SwiftUI

/// The part of the stage's list that shows the engine's field bus: one row for every number of it that can be
/// laid over the ground, under the port that answers with it. A click shows that field over the stage, and a
/// second click hides it. One shows at a time.
///
/// The rows are what the stage host lists, which it reads from the engine's own records. The field that looks
/// through the rest of the list looks through these too.
struct StageFieldsPart: View {
    let store: StageStore
    /// What is typed in the list's one field.
    let filter: String
    /// Whether the part is folded open. While something is typed it shows whatever matches.
    let open: Bool
    let fold: () -> Void

    private func matches(_ port: StageFieldPort, _ member: StageFieldMember) -> Bool {
        filter.isEmpty || (StageFieldWords.title(member) + " " + member.name + " " + StageWords.name(port.name) + " " + port.record + " fields").localizedCaseInsensitiveContains(filter)
    }

    /// How many systems answer a port, in the engine's own word for them. They are set when the stage is built, so
    /// the count holds all through the shot and the list does not follow the playhead.
    private func feeding(_ port: StageFieldPort) -> String {
        guard let count = store.performance?.producers(of: port.name, at: 0) else { return "" }
        return count == 1 ? "1 producer" : "\(count) producers"
    }

    var body: some View {
        let ports = store.catalog.fields
        let found = ports.map { port in (port: port, members: port.members.filter { matches(port, $0) }) }.filter { !$0.members.isEmpty }
        if store.path != nil {
            if filter.isEmpty {
                FoldTitle(title: "Fields", note: ports.isEmpty ? "" : "\(ports.reduce(0) { $0 + $1.members.count })", open: open, toggle: fold)
            }
            // An engine that lists no fields is said to list none: nothing is offered in their place.
            if open, filter.isEmpty, ports.isEmpty {
                Text(store.state == .starting ? "Asking the engine" : "The engine has not said what fields it has").font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.horizontal, 12).padding(.top, 6)
            }
            if open || !filter.isEmpty {
                ForEach(found, id: \.0.id) { port, members in
                    SectionTitle(title: filter.isEmpty ? StageWords.name(port.name) : "Fields · " + StageWords.name(port.name), note: feeding(port))
                        .help("\(port.record), which the field bus answers with at a place. A port that no system feeds answers with the engine's usual values")
                    ForEach(members) { member in
                        let shown = store.layer == member.request
                        ListRow(title: StageFieldWords.title(member), note: member.unit, mark: shown ? StageFieldRamp.colour(0.5) : nil, selected: shown) {
                            store.show(member.request)
                        }
                        .help("\(port.record).\(member.name), read on the ground through the shot. It shows what the systems that feed this port answer, and changes nothing")
                    }
                }
            }
        }
    }
}
