import OrraKit
import SwiftUI

/// A module's settings as the property grid shows them, with what changing one of them or putting it back
/// does. The inspector's grid and the dials on a system's page are both made from this, so there is one way
/// a setting is shown and one way it is written.
struct ModuleSettings {
    let module: SystemModule
    /// Every setting, in the order its file holds them. A nested object is a group.
    let properties: [Property]
    let change: (Property, JSON) -> Void
    let reset: (Property) -> Void

    /// The heading of the settings that are in no nested group.
    static let heading = "Settings"

    /// The ones whose value does not come from the module's own file: the project changed them, or a preset
    /// that is on did.
    var changed: [Property] { properties.filter { $0.mark != nil } }
}

extension Studio {
    /// A module's settings as the engine will read them. A change is the project's override; the file of
    /// defaults is never written. Nil for a module without settings, or whose file cannot be read.
    func settings(of module: SystemModule) -> ModuleSettings? {
        guard let now = systems.resolved(module) else { return nil }
        let about: ([String]) -> ConfigKeyKnowledge? = { [systems] keys in module.config.flatMap { systems.knowledge?.about($0, keys) } }
        let known = SettingFacts(
            origins: now.origins, fixed: systems.fixed(in: module), about: about, ready: systems.knowledge != nil, notes: systemAtlas.notes(on: module))
        let properties = settingProperties(now.values, standard: now.standard, known, path: [], group: ModuleSettings.heading)
        let change: (Property, JSON) -> Void = { [systems] property, value in
            guard property.id.hasPrefix("set/") else { return }
            var keys = Studio.settingPath(property.id)
            // Never past what the module's loader accepts: a value outside stops the next launch.
            func allowed(_ value: JSON, _ keys: [String]) -> JSON { about(keys)?.kept(value) ?? value }
            // One component of a vector: the vector is written back whole with that component changed.
            if keys.count >= 2, let index = keys.last.flatMap({ Int($0) }), let now = systems.resolved(module) {
                keys.removeLast()
                var holder = now.values
                for key in keys { holder = holder[key] }
                guard var items = holder.arrayValue, items.indices.contains(index) else { return }
                items[index] = allowed(value, keys)
                systems.set(module, keys, .array(items))
            } else {
                systems.set(module, keys, allowed(value, keys))
            }
        }
        let reset: (Property) -> Void = { [systems] property in
            guard property.id.hasPrefix("set/") else { return }
            var keys = Studio.settingPath(property.id)
            // A vector is put back whole.
            if keys.count >= 2, Int(keys[keys.count - 1]) != nil { keys.removeLast() }
            systems.reset(module, keys)
        }
        return ModuleSettings(module: module, properties: properties, change: change, reset: reset)
    }

    /// The keys from "set/a/b/2": the path into the config file, with a trailing number for one
    /// component of a vector.
    static func settingPath(_ id: String) -> [String] {
        id.split(separator: "/").dropFirst().map(String.init)
    }

    /// What is known of a module's settings besides their values: where each comes from, by the keys
    /// down to it; the ones that cannot change, with the reason; and what the loader and the guides say of each.
    private struct SettingFacts {
        let origins: [String: SettingOrigin]
        let fixed: [String: String]
        let about: ([String]) -> ConfigKeyKnowledge?
        /// Whether that has been read. Until it has, the limits are not known and nothing can be changed.
        let ready: Bool
        /// What the declaration of each setting says of it, by its key.
        let notes: [String: SystemAtlas.Note]
    }

    /// A config file's values as editable properties, each within the limits its module's loader
    /// gives it. Keys are shown as written, so the units in their names show; a nested object is a
    /// group; a value a preset or the project has changed carries a dot that says so, and every value's
    /// tooltip says what the guides say of it and where it comes from.
    private func settingProperties(_ values: JSON, standard: JSON, _ known: SettingFacts, path: [String], group: String) -> [Property] {
        var out: [Property] = []
        var nested: [(String, JSON)] = []
        for member in values.objectValue?.members ?? [] where member.key != "schema_version" {
            let named = Property.name(member.key)
            let keys = path + [member.key]
            let id = "set/" + keys.joined(separator: "/")
            var made: [Property] = []
            switch member.value {
            case .object:
                nested.append((member.key, member.value))
                continue
            case .bool:
                made = [Property(id: id, label: named.label, value: member.value, kind: .toggle, group: group, editable: known.ready)]
            case .int, .number:
                // The module's loader says whether it is a whole number; failing that, how the file writes it.
                var written = false
                if case .int = standard[member.key] { written = true }
                made = [Property(
                    id: id, label: named.label, value: member.value, kind: .number(range: nil, integer: written), unit: named.unit, group: group, editable: known.ready)]
            case .string:
                made = [Property(id: id, label: named.label, value: member.value, kind: .text, group: group, editable: known.ready)]
            case .array(let items) where items.count >= 2 && items.count <= 4 && items.allSatisfy({ $0.doubleValue != nil }):
                // A short vector is edited a component at a time and written back whole.
                made = items.enumerated().map { index, item in
                    Property(
                        id: id + "/\(index)", label: named.label + " " + ["X", "Y", "Z", "W"][index], value: item,
                        kind: .number(range: nil, integer: false), unit: named.unit, group: group, editable: known.ready)
                }
            default:
                made = [Property(id: id, label: named.label, value: member.value, kind: .readout, group: group)]
            }
            if let reason = known.fixed[member.key] {
                for index in made.indices {
                    made[index].editable = false
                    made[index].locked = reason
                }
            }
            let origin = known.origins[keys.joined(separator: "/")] ?? .standard
            let note = known.notes[SystemAtlas.noteKey(member.key, inside: !path.isEmpty)]
            for index in made.indices {
                switch origin {
                case .project:
                    made[index].mark = Theme.gold
                    made[index].origin = "Project override"
                    made[index].resettable = index == 0
                case .preset(let title):
                    made[index].mark = Theme.violet
                    made[index].origin = "Set by the preset " + title
                case .standard:
                    break
                }
                let from = made[index].origin.isEmpty ? "The module's own value" : made[index].origin
                made[index].take(known.about(keys), key: member.key, comment: note?.about ?? "", origin: from)
            }
            out += made
        }
        for (key, child) in nested {
            out += settingProperties(child, standard: standard[key], known, path: path + [key], group: Property.name(key).label)
        }
        return out
    }
}
