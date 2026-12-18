import AppKit
import OrraKit
import SwiftUI

// A system is made of parts: Physics holds Rigid, Collision, Fluids and their Frontier subsystems.
// Each part can be opened on its own. What follows names a part, lists it under its system, and says
// which of the running game's systems belong to it.

extension SystemsStore.Area {
    /// A part's name inside its system: "Physics/Rigid/Frontier" is "Rigid · Frontier". The files at
    /// the top of a system are the part named after it.
    var title: String {
        let parts = directory.split(separator: "/").map(String.init)
        return parts.count > 1 ? parts.dropFirst().joined(separator: " · ") : (parts.first ?? layer)
    }

    var ref: ObjectRef { ObjectRef(.systems, "part", id, title: title) }
}

/// Launch flags that matter only when Studio is opened to picture one page.
enum StudioFlags {
    /// `--unfold`: whatever a page keeps folded starts open, so a picture of it shows what is inside.
    static let unfolded = CommandLine.arguments.contains("--unfold")
}

extension Preset {
    /// One entry of an engine catalog: a file that holds several hundred variants.
    var fromCatalog: Bool { path.hasSuffix(".preset_catalog.json") }

    /// The heading a preset is listed under: what it is for, or the catalog it comes from.
    var shelf: String {
        if fromCatalog { return Property.name(domain).label }
        if category.hasPrefix("Subsystems") { return domain.isEmpty ? String(category.dropFirst("Subsystems".count).drop { $0 == "/" }) : domain }
        return category
    }
}

/// A part of the open system, listed under it.
struct PartRow: View {
    let area: SystemsStore.Area
    let selected: Bool
    let action: () -> Void
    @State private var hovering = false

    /// Whether it is an opt-in part the game does not have, which is said in place of how many it holds.
    private var apart: Bool { area.optional && area.live == 0 }

    private var says: String {
        let state = area.read > 0 ? "The game reads the settings of \(area.read) of its \(area.count)."
            : area.live > 0 ? "\(area.live) of its \(area.count) are compiled into the game." : "Not in the game."
        return area.optional ? "Opt-in: runs only in a game that uses it. " + state : state
    }

    var body: some View {
        Button(action: action) {
            HStack(spacing: 8) {
                Text(area.title).font(Theme.label(12, selected ? .bold : .regular)).foregroundStyle(selected ? Theme.ink : Theme.text).lineLimit(1)
                Spacer(minLength: 6)
                Text(apart ? "opt-in" : "\(area.count)").font(Theme.label(11)).foregroundStyle(apart ? Theme.blue : Theme.muted).monospacedDigit().lineLimit(1)
            }
            .padding(.leading, 26)
            .padding(.trailing, 10)
            .frame(height: 26)
            .background(
                RoundedRectangle(cornerRadius: Theme.rowRadius, style: .continuous).fill(selected ? Theme.selected : (hovering ? Theme.hover : Color.clear))
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
        .help(says)
    }
}

/// A section of a guide that holds what was searched for: its heading, the guide it is in and the
/// line that says it.
struct PassageRow: View {
    let passage: GuideLibrary.Passage
    let selected: Bool
    let action: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: action) {
            VStack(alignment: .leading, spacing: 2) {
                Text(GuideBlock.title(passage.section)).font(Theme.label(12.5, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                Text(passage.text).font(Theme.label(11.5)).foregroundStyle(Theme.text).lineLimit(2).multilineTextAlignment(.leading)
                Text(passage.guide).font(Theme.label(11)).foregroundStyle(Theme.muted).lineLimit(1)
            }
            .padding(.horizontal, 10)
            .padding(.vertical, 7)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(
                RoundedRectangle(cornerRadius: Theme.rowRadius, style: .continuous).fill(selected ? Theme.selected : (hovering ? Theme.hover : Color.clear))
            )
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
    }
}

/// The heading of one part on its system's page. Pressing it opens the part on its own.
struct PartHeading: View {
    let area: SystemsStore.Area
    let count: Int
    let open: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: open) {
            HStack(alignment: .firstTextBaseline, spacing: 8) {
                Text(area.title.uppercased()).font(Theme.display(13)).tracking(1.1)
                if area.optional { Text("OPT-IN").font(Theme.label(10, .bold)).tracking(0.6).foregroundStyle(Theme.blue) }
                Spacer(minLength: 0)
                Text("\(count)").font(Theme.label(12))
                Image(systemName: "chevron.right").font(.system(size: 9, weight: .bold)).opacity(hovering ? 1 : 0.4)
            }
            .foregroundStyle(hovering ? Theme.ink : Theme.muted)
            .padding(.top, 14)
            .padding(.bottom, 4)
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
        .help(area.optional ? "Opt-in subsystem (inactive unless enabled by the game). Click to open." : "Open subsystem")
    }
}

extension Studio {
    /// The systems of the running game that belong to one part: those named after it or after one
    /// of its modules. The part at the top of a system answers to the system's own name.
    func owners(for area: SystemsStore.Area) -> [LiveOwner] {
        let parts = area.directory.split(separator: "/").map { $0.lowercased() }
        var names = Set(parts.count > 1 ? Array(parts.dropFirst()) : parts)
        for module in systems.members(of: area) { names.insert(module.name.lowercased()) }
        return game.owners.filter { names.contains($0.name.lowercased()) }
    }

    /// The system whose page shows a selection made in the systems editor.
    func shownGroup(for ref: ObjectRef) -> SystemsStore.Group? {
        systems.selection(ref)?.subject.group
    }
}
