import OrraKit
import SwiftUI

/// One module's dials on a system's page: how many it has, how many the project changed, and the ones whose
/// value is not the module's own, ready to be shown and changed.
struct ModuleDials: Identifiable {
    let module: SystemModule
    /// How many single values its config file holds.
    let keys: Int
    /// How many of them the project has changed itself.
    let overridden: Int
    /// Its settings, read only when one of them is changed by the project or by a preset that is on.
    let settings: ModuleSettings?
    var id: String { module.path }

    var changed: [Property] { settings?.changed ?? [] }
}

extension Studio {
    /// The dials of a set of modules as the project's settings stand. Reading them takes file reads, so a page
    /// asks once for each state of the settings and not each time it is drawn; `known` is what it had before,
    /// from which the counts that cannot have changed are kept.
    func dials(of members: [SystemModule], keeping known: [ModuleDials] = []) -> [ModuleDials] {
        // The files the presets that are on lay over. Only a module with one of them, or with a change of the
        // project's own, has a value that is not its own, and only its settings are read in full.
        let chosen = systems.active.compactMap { id in systems.presets.first { $0.id == id } }
        let laid = Set(chosen.flatMap { preset in preset.modules.compactMap { systems.config(for: $0) } })
        return members.compactMap { module in
            guard let config = module.config else { return nil }
            let overridden = systems.overridden(module)
            let settings = overridden > 0 || laid.contains(config) ? settings(of: module) : nil
            var keys = known.first { $0.id == module.path }?.keys
            if keys == nil, let data = FileManager.default.contents(atPath: workspace.path(config)), let values = try? JSON.parse(data) {
                keys = ProjectSettings.leaves(values).count
            }
            return ModuleDials(module: module, keys: keys ?? 0, overridden: overridden, settings: settings)
        }
    }
}

/// A system's config. The values that are not their module's own come first, each to be changed or put back
/// where it stands; the rest are behind their module's name, and a press brings them up in the inspector.
struct SystemDials: View {
    let subject: SystemSubject
    let dials: [ModuleDials]
    let detail: SystemDetail?
    let navigator: StudioNavigator

    /// How many changed values of one module a page of several modules shows.
    private static let most = 8

    /// Whether the page is one module's own, whose settings the inspector shows without being asked.
    private var own: Bool {
        if case .module = subject { return true }
        return false
    }

    var body: some View {
        let changed = dials.filter { !$0.changed.isEmpty }
        let count = changed.reduce(0) { $0 + $1.changed.count }
        let total = dials.reduce(0) { $0 + $1.keys }
        VStack(alignment: .leading, spacing: 8) {
            SectionTitle(title: "Config", note: count > 0 ? "\(count) changed" : "\(total)").padding(.horizontal, -8)
                .help(
                    (total == 1 ? "1 setting" : "\(total) settings") + (dials.count > 1 ? " in \(dials.count) config files" : "")
                        + (count > 0 ? ". The ones shown here have a value that is not their module's own." : ". None is changed.")
                        + (own ? " All of them are in the inspector." : ""))
            if !changed.isEmpty {
                CardColumns(least: 320) {
                    ForEach(changed) { entry in
                        if let settings = entry.settings {
                            // A preset can set a great many values of one module. On a page of several modules
                            // the first few are shown and the rest are one press away, in the inspector.
                            let all = shown(entry)
                            let brief = own || all.count <= Self.most + 1 ? all : Array(all.prefix(Self.most))
                            VStack(alignment: .leading, spacing: 2) {
                                PropertyGrid(properties: brief, change: settings.change, reset: settings.reset)
                                if brief.count < all.count {
                                    ListRow(title: "\(all.count - brief.count) more") {
                                        navigator.pick(.module(entry.module.path), on: subject, title: entry.module.name, now: nil)
                                    }
                                    .padding(.horizontal, -10)
                                    .help("Brings all of its settings up in the inspector")
                                }
                            }
                            .padding(.horizontal, 12)
                            .padding(.vertical, 8)
                            .frame(maxWidth: .infinity, alignment: .leading)
                            .card()
                        }
                    }
                }
            }
            if own, !navigator.inspectorOpen {
                // The grid that holds all of them is in the inspector, and that has been put away.
                ListRow(title: "Show all") {
                    navigator.inspectorOpen = true
                    navigator.save()
                }
            }
            if !own {
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 230), spacing: 10)], alignment: .leading, spacing: 2) {
                    ForEach(dials) { entry in
                        ListRow(
                            title: entry.module.name, note: "\(entry.keys)", mark: entry.overridden > 0 ? Theme.gold : entry.changed.isEmpty ? nil : Theme.violet,
                            selected: detail == .module(entry.module.path)
                        ) { navigator.pick(.module(entry.module.path), on: subject, title: entry.module.name, now: detail) }
                        .help(says(entry))
                    }
                }
            }
        }
    }

    /// The changed settings of one module as the grid on the page shows them: under the module's name where the
    /// page holds several modules, and with a nested group's name before the setting's, since the grid here has
    /// no heading for it.
    private func shown(_ entry: ModuleDials) -> [Property] {
        entry.changed.map { property in
            var one = property
            if property.group != ModuleSettings.heading, !property.group.isEmpty { one.label = property.group + " · " + property.label }
            one.group = own ? "" : Property.name(entry.module.name).label
            return one
        }
    }

    private func says(_ entry: ModuleDials) -> String {
        var said = entry.keys == 1 ? "1 setting" : "\(entry.keys) settings"
        if entry.overridden > 0 { said += ", \(entry.overridden) overridden by the project" }
        if entry.overridden == 0, !entry.changed.isEmpty { said += ", some set by a preset that is on" }
        return said + ". Press to bring them up in the inspector."
    }
}
