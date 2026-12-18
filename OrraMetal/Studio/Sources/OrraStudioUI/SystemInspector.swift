import AppKit
import OrraKit
import SwiftUI

// What the inspector shows beside a system's page. The page has the system's state, what runs, its anatomy,
// its changed dials, its presets and its modules, so the inspector shows none of those again. It shows what
// the page has no room for: a module's whole settings grid, the members of a declaration that was picked
// out, what a preset changes here, and the tests and guides of a domain.

extension Studio {
    /// What the inspector shows for a selection that a system's page shows.
    func inspect(_ selection: SystemSelection, title: String) -> Inspection? {
        switch selection.detail {
        case .declaration(let id):
            return inspectDeclaration(id, title: title)
        case .module(let path):
            return systems.modules.first { $0.path == path }.map { inspectModule($0, own: false) }
        case .preset(let id):
            return systems.presets.first { $0.id == id }.map { inspectPreset($0, on: selection.subject) }
        case nil:
            if case .module(let module, _) = selection.subject { return inspectModule(module, own: true) }
            return inspectSet(selection.subject)
        }
    }

    /// A domain or a part: where it is, how large, and the tests and guides of all its modules.
    private func inspectSet(_ subject: SystemSubject) -> Inspection {
        let members = systems.members(of: subject)
        var found = Inspection(kind: subject.group.layer, title: subject.title, subtitle: subject.folder)
        var properties = [Property(id: "lines", label: "Lines", value: .string(members.reduce(0) { $0 + $1.lines }.formatted()), kind: .readout)]
        // The guides that write about any of it, each once, at the first place it does.
        var guides: [GuideSpot] = []
        for spot in members.compactMap({ systems.written[$0.name] }) where !guides.contains(where: { $0.path == spot.path }) { guides.append(spot) }
        for spot in guides {
            properties.append(Property(
                id: "guide." + spot.path, label: spot.guide, value: .null,
                kind: .reference(ObjectRef(.systems, "guide", spot.path + "#\(spot.line)", title: spot.guide)), group: "Guides"))
        }
        let tests = members.flatMap(\.tests).reduce(into: [String]()) { if !$0.contains($1) { $0.append($1) } }
        for test in tests {
            properties.append(Property(id: "test." + test, label: test, value: .string(test), kind: .reference(ObjectRef(.runs, "test", test, title: test)), group: "Tests"))
        }
        found.properties = properties
        found.actions = [
            InspectionAction(id: "Folder", symbol: "folder") { [workspace] in
                NSWorkspace.shared.open(URL(fileURLWithPath: workspace.path(subject.folder)))
            }
        ]
        return found
    }

    /// A module: what it is for in its author's words, its files, its tests, and its settings as the engine will
    /// read them. `own` says its own page is showing, whose heading already has its state; picked out on a
    /// wider page it carries that state itself.
    func inspectModule(_ module: SystemModule, own: Bool) -> Inspection {
        var found = Inspection(kind: module.layer, title: module.name, subtitle: module.directory.isEmpty ? module.layer : module.layer + "/" + module.directory)
        if !own {
            let read = module.read || game.loadedConfigs.contains(SystemsStore.key(module))
            let state = SystemState(
                optIn: module.isOptIn, live: module.live ? 1 : 0, configs: module.config == nil ? 0 : 1, read: read ? 1 : 0,
                readingKnown: systems.usage.sessions > 0 || game.managesConfigs)
            found.marks = state.chips.map { chip in (chip.text, chip.tone.tint ?? Theme.muted) }
        }
        found.note = module.purpose
        // Its files, unlabelled so a long name has the whole width.
        var properties = [
            Property(id: "files", label: "", value: .string(module.files.map { ($0 as NSString).lastPathComponent }.joined(separator: "\n")), kind: .readout)
        ]
        properties += Studio.studios(of: module)
        for test in module.tests {
            properties.append(Property(
                id: "test." + test, label: test, value: .string(test), kind: .reference(ObjectRef(.runs, "test", test, title: test)), group: "Tests"))
        }
        let settings = settings(of: module)
        found.properties = properties + (settings?.properties ?? [])
        if let settings {
            found.change = settings.change
            found.reset = settings.reset
        }
        found.actions = [
            InspectionAction(id: "Source", symbol: "chevron.left.forwardslash.chevron.right") { [weak self] in
                self?.edit(module.path)
            }
        ]
        if !own {
            // Picked out on a wider page, its own page is one press away.
            found.actions.insert(InspectionAction(id: "Open", symbol: "arrow.up.right") { [navigator] in
                navigator.open(ObjectRef(.systems, "module", module.path, title: module.name))
            }, at: 0)
        }
        if let config = module.config {
            found.actions.append(InspectionAction(id: "Defaults", symbol: "doc.text") { [workspace] in
                NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: workspace.path(config))])
            })
        }
        // What is not in the game yet gets in by being included, so the line to write is one press away.
        if !module.live, module.path.hasSuffix(".hpp") || module.path.hasSuffix(".h") {
            let line = "#include \"" + module.path.dropFirst("OrraMetal/".count) + "\""
            found.actions.append(InspectionAction(id: "Copy include", symbol: "doc.on.doc") {
                NSPasteboard.general.clearContents()
                NSPasteboard.general.setString(line, forType: .string)
            })
        }
        return found
    }

    /// The studios that hand a module of the engine to a game, each a module itself and a link to its page. That it
    /// is in none is worth saying, and so is that nothing can say, with the command that mends it.
    nonisolated static func studios(of module: SystemModule) -> [Property] {
        guard module.layer == "Engine" else { return [] }
        func said(_ label: String, _ value: String, _ help: String) -> Property {
            Property(id: "studio." + label, label: label, value: .string(value), kind: .readout, help: help, group: "Studios")
        }
        guard let studios = module.studios else {
            return [
                said("Engine index", "missing", "The index says which headers under Engine/API include a module."),
                said("Made by", "Tools/orra index", "Every build of Studio runs it."),
            ]
        }
        if studios.isEmpty { return [said("Included by", "none", "No header under Engine/API includes it. A game that wants it includes it itself.")] }
        return studios.map { path in
            let name = ((path as NSString).lastPathComponent as NSString).deletingPathExtension
            return Property(id: "studio." + path, label: name, value: .null, kind: .reference(ObjectRef(.systems, "module", path, title: name)), group: "Studios")
        }
    }

    /// A preset. On its own page, which shows what it changes, the inspector has its switch, the systems it
    /// reaches and what else is on. Picked out on a system's page it shows what the preset changes there.
    func inspectPreset(_ preset: Preset, on subject: SystemSubject? = nil) -> Inspection {
        let on = systems.active.contains(preset.id)
        let refused = systems.refused[preset.id]
        var found = Inspection(kind: "Preset", title: preset.title, subtitle: preset.id)
        found.marks = [on ? ("on", Theme.gold) : ("off", Theme.muted)]
        if refused != nil { found.marks.append(("refused", Theme.red)) }
        var properties = [
            Property(id: "on", label: "On", value: .bool(on), kind: .toggle, editable: refused == nil || on),
            Property(
                id: "layer", label: "Layer", value: .string(layerName(preset.layer)), kind: .readout,
                help: "Stack precedence layer. Later presets override earlier ones."),
        ]
        if let refused { properties[0].locked = refused }
        if let subject {
            found.note = preset.summary
            // What it changes on this page, value by value. The rest of what it changes is on its own page.
            let here = Set(systems.members(of: subject).compactMap(\.config))
            let changes = systems.changes(of: preset)
            for change in changes where here.contains(change.config) {
                let heading = change.module?.name ?? (change.config as NSString).lastPathComponent
                for row in change.rows {
                    let named = Property.name(row.path.last ?? "")
                    properties.append(Property(
                        id: "set." + change.config + "/" + row.path.joined(separator: "/"),
                        label: (row.path.dropLast().map { Property.name($0).label } + [named.label]).joined(separator: " · "), value: row.after, kind: .readout, unit: named.unit,
                        help: row.path.joined(separator: ".") + "  ·  without it " + Property.text(row.before, unit: named.unit), group: heading))
                }
                if change.rows.isEmpty {
                    properties.append(Property(id: "same." + change.config, label: "", value: .string("Matches default"), kind: .readout, group: heading))
                }
            }
            let elsewhere = changes.filter { !here.contains($0.config) }.count
            if elsewhere > 0 {
                properties.append(Property(
                    id: "elsewhere", label: "Elsewhere", value: .string(elsewhere == 1 ? "1 file" : "\(elsewhere) files"), kind: .readout,
                    help: "Config files it changes outside this page"))
            }
        } else {
            // The systems it reaches into, each a link to that system's page.
            var reached: [String] = []
            for name in preset.modules.compactMap({ $0.split(separator: "/").first.map(String.init) }) where !reached.contains(name) { reached.append(name) }
            for name in reached {
                if let group = systems.groups.first(where: { $0.layer == "Engine" && $0.name == name }) {
                    properties.append(Property(
                        id: "system." + name, label: name, value: .null, kind: .reference(ObjectRef(.systems, "system", group.id, title: name)), group: "Systems"))
                }
            }
            // What else is on, in the order the engine applies them.
            let others = systems.active.filter { $0 != preset.id }.compactMap { id in systems.presets.first { $0.id == id } }
            for other in others {
                properties.append(Property(
                    id: "other." + other.id, label: other.title, value: .null, kind: .reference(ObjectRef(.systems, "preset", other.id, title: other.title)),
                    group: "Also on"))
            }
        }
        found.properties = properties
        found.change = { [systems] property, _ in if property.id == "on" { systems.toggle(preset) } }
        found.actions = [
            InspectionAction(id: "Folder", symbol: "folder") { [workspace] in
                NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: workspace.path(preset.manifest))])
            }
        ]
        if subject != nil {
            found.actions.insert(InspectionAction(id: "Open", symbol: "arrow.up.right") { [navigator] in
                navigator.open(ObjectRef(.systems, "preset", preset.id, title: preset.title))
            }, at: 0)
        }
        return found
    }
}
