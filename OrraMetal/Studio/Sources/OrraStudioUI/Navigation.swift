import Foundation
import OrraKit
import SwiftUI

/// The editors Studio is made of. Each is one entry in the rail and one number key.
public enum Editor: String, CaseIterable, Identifiable, Codable {
    case scene
    case stage
    case graphs
    case resources
    case systems
    case runs
    case agents

    public var id: String { rawValue }

    var title: String {
        switch self {
        case .scene: return "Scene"
        case .stage: return "Stage"
        case .graphs: return "Graphs"
        case .resources: return "Resources"
        case .systems: return "Systems"
        case .runs: return "Runs"
        case .agents: return "Agents"
        }
    }

    var symbol: String {
        switch self {
        case .scene: return "cube.transparent"
        case .stage: return "theatermasks"
        case .graphs: return "point.3.connected.trianglepath.dotted"
        case .resources: return "tablecells"
        case .systems: return "square.stack.3d.up"
        case .runs: return "hammer"
        case .agents: return "person.2.wave.2"
        }
    }

    var key: String { String((Editor.allCases.firstIndex(of: self) ?? 0) + 1) }
}

/// A thing that can be selected, inspected and returned to: an entity, a graph or one of its
/// nodes, a table or one of its records, a module, a method. Everything Studio shows is one of
/// these, which is what lets one inspector, one history and one search serve every editor.
public struct ObjectRef: Hashable, Codable, Identifiable {
    public var editor: Editor
    /// What sort of thing: "entity", "live", "place", "graph", "node", "table", "record", "module",
    /// "config", "test", "method", "job", "client".
    public var kind: String
    /// Stable within its kind: a path, a name, or a path and a member joined by "#".
    public var key: String
    public var title: String

    public var id: String { editor.rawValue + "/" + kind + "/" + key }

    public init(_ editor: Editor, _ kind: String, _ key: String, title: String) {
        self.editor = editor
        self.kind = kind
        self.key = key
        self.title = title
    }

    /// A thing known only by its key, named after the last part of it: a record or node by its own
    /// name, a file by its name without the extension.
    public static func named(_ editor: Editor, _ kind: String, _ key: String) -> ObjectRef {
        let parts = key.split(separator: "#", maxSplits: 1).map(String.init)
        var tail = parts.last ?? key
        // A place in a guide is a line number, which names nothing; the guide does.
        if parts.count == 2, tail.allSatisfy(\.isNumber) { tail = parts[0] }
        let last = tail.split(separator: "/").last.map(String.init) ?? tail
        return ObjectRef(editor, kind, key, title: (last as NSString).deletingPathExtension)
    }

    /// The part of a compound key before "#": the file a node or record belongs to.
    var container: String { key.split(separator: "#", maxSplits: 1).first.map(String.init) ?? key }
    /// The part after "#".
    var member: String? {
        let parts = key.split(separator: "#", maxSplits: 1)
        return parts.count == 2 ? String(parts[1]) : nil
    }
}

/// Where the person is in Studio, where they have been, and what is selected in each editor.
/// Saved to disk on every move, so the app window and the game window open in the same place.
@MainActor
@Observable
public final class StudioNavigator {
    public private(set) var editor: Editor {
        didSet { if editor != oldValue { onEditor?(editor) } }
    }
    /// Told when another editor opens, for what is not a view.
    @ObservationIgnored public var onEditor: ((Editor) -> Void)?
    public private(set) var selection: [Editor: ObjectRef] = [:]
    public private(set) var past: [ObjectRef] = []
    public private(set) var future: [ObjectRef] = []
    public private(set) var recent: [ObjectRef] = []
    /// The documents that have been opened, oldest first: graphs, tables, plans. Kept so that one with unsaved
    /// changes can be found again from anywhere.
    public private(set) var opened: [ObjectRef] = []
    public var inspectorOpen: Bool
    public var sidebarOpen: Bool
    /// How wide and how high a person has made the panes.
    public let panes = PaneSizes()
    /// Hides every panel so only the picture shows. Scene only.
    public var panelsHidden = false
    /// How many ticks one press of Step runs.
    public var stepSize = 1
    /// Raised to put the keyboard in the search field; `searchText`, when set, is typed for the person.
    public var searchRequests = 0
    @ObservationIgnored public var searchText: String?
    /// Gives the keyboard back to the game, when Studio is inside its window.
    @ObservationIgnored public var returnKeyboard: () -> Void = {}
    /// Whether moves are written to disk. Off for a window that is only opened for its picture.
    @ObservationIgnored public var persists = true

    private let path: String

    /// The scene's own pages, in the order they are listed.
    static let scenePages: [(ref: ObjectRef, note: String, symbol: String)] = [
        (ObjectRef(.scene, "map", "city", title: "Map"), "world & weather", "map"),
        (ObjectRef(.scene, "pose", "live", title: "Pose"), "orthographic wireframe", "figure.walk"),
        (ObjectRef(.scene, "fight", "live", title: "Fight"), "combat & telemetry", "figure.fencing"),
    ]

    /// The page that shows what a system of the running game publishes, where there is one.
    static func page(for owner: String) -> (ref: ObjectRef, note: String, symbol: String)? {
        let kind = ["world": "map", "weather": "map", "combat": "fight", "encounter": "fight", "player": "pose"][owner]
        return scenePages.first { $0.ref.kind == kind }
    }

    public init(workspace: Workspace) {
        path = workspace.studioHome + "/session.json"
        let saved = FileManager.default.contents(atPath: path).flatMap { try? JSON.parse($0) } ?? .null
        editor = saved["editor"].stringValue.flatMap(Editor.init(rawValue:)) ?? .scene
        inspectorOpen = saved["inspector"].boolValue ?? true
        sidebarOpen = saved["sidebar"].boolValue ?? true
        for member in saved["panes"].objectValue?.members ?? [] {
            if let size = member.value.doubleValue, size > 40 { panes.sizes[member.key] = size }
        }
        panes.kept = { [weak self] in self?.save() }
        panes.shut = ["sidebar": { [weak self] in self?.sidebarOpen = false }, "inspector": { [weak self] in self?.inspectorOpen = false }]
        stepSize = saved["step"].intValue.map(Int.init) ?? 1
        for member in saved["selection"].objectValue?.members ?? [] {
            if let space = Editor(rawValue: member.key), let ref = StudioNavigator.decode(member.value) { selection[space] = ref }
        }
        recent = (saved["recent"].arrayValue ?? []).compactMap(StudioNavigator.decode)
        opened = (saved["opened"].arrayValue ?? []).compactMap(StudioNavigator.decode)
    }

    /// The document a thing belongs to: a node's graph, a record's table.
    public static func document(of ref: ObjectRef) -> ObjectRef? {
        let stem = (ref.container as NSString).lastPathComponent.replacingOccurrences(of: ".json", with: "")
        switch ref.kind {
        case "graph", "table", "job", "system", "preset", "stack", "film", "map", "pose", "fight", "bench": return ref
        case "guide": return ObjectRef(.systems, "guide", ref.container, title: ref.title)
        case "module":
            // A module is looked at on its system's page, so the system is what stays open.
            let parts = ref.key.split(separator: "/").map(String.init)
            guard parts.count >= 3, parts[0] == "OrraMetal" else { return ref }
            let name = parts.count > 3 ? parts[2] : parts[1]
            return ObjectRef(.systems, "system", parts[1] + "/" + name, title: name)
        case "part":
            // A part is looked at on its system's page as well: "Engine/Physics/Rigid" stays under Physics.
            let parts = ref.key.split(separator: "/").map(String.init)
            guard let layer = parts.first else { return ref }
            let name = parts.count > 1 ? parts[1] : layer
            return ObjectRef(.systems, "system", layer + "/" + name, title: name)
        case "node": return ObjectRef(.graphs, "graph", ref.container, title: stem)
        case "plan": return ObjectRef(.graphs, "plan", ref.container, title: PlanDomain.spaced(stem.replacingOccurrences(of: ".htn", with: "")))
        case "record": return ObjectRef(.resources, "table", ref.container, title: stem)
        default: return nil
        }
    }

    /// The selected thing in the editor that is showing.
    public var current: ObjectRef? { selection[editor] }

    /// Shows an editor, keeping what was selected in it.
    public func show(_ next: Editor) {
        panelsHidden = false
        guard next != editor else { return }
        editor = next
        save()
    }

    /// Goes to a thing: switches editor, selects it, and remembers where the person came from.
    public func open(_ ref: ObjectRef) {
        if let here = current, here != ref {
            past.append(here)
            if past.count > 80 { past.removeFirst(past.count - 80) }
            future.removeAll()
        }
        land(on: ref)
    }

    public func goBack() {
        guard let previous = past.popLast() else { return }
        if let here = current { future.append(here) }
        land(on: previous)
    }

    public func goForward() {
        guard let next = future.popLast() else { return }
        if let here = current { past.append(here) }
        land(on: next)
    }

    /// Forgets the visits of things that are no longer there: a guide that was moved, a module that was renamed.
    /// What is open now stays, and says so itself.
    func forget(where gone: (ObjectRef) -> Bool) {
        let open = current
        func keep(_ ref: ObjectRef) -> Bool { ref == open || !gone(ref) }
        guard !(opened.allSatisfy(keep) && recent.allSatisfy(keep)) else { return }
        opened = opened.filter(keep)
        recent = recent.filter(keep)
        save()
    }

    public func clearSelection() {
        selection[editor] = nil
        save()
    }

    private func land(on ref: ObjectRef) {
        panelsHidden = false
        editor = ref.editor
        selection[ref.editor] = ref
        recent.removeAll { $0 == ref }
        recent.insert(ref, at: 0)
        if recent.count > 12 { recent.removeLast(recent.count - 12) }
        if let document = StudioNavigator.document(of: ref), !opened.contains(where: { $0.id == document.id }) {
            opened.append(document)
            if opened.count > 40 { opened.removeFirst(opened.count - 40) }
        }
        save()
    }

    public func save() {
        guard persists else { return }
        var out = JSONObject()
        out["editor"] = .string(editor.rawValue)
        out["inspector"] = .bool(inspectorOpen)
        out["sidebar"] = .bool(sidebarOpen)
        out["panes"] = .object(JSONObject(panes.sizes.sorted { $0.key < $1.key }.map { .init(key: $0.key, value: .number($0.value.rounded())) }))
        out["step"] = JSON(stepSize)
        var chosen = JSONObject()
        for (space, ref) in selection.sorted(by: { $0.key.rawValue < $1.key.rawValue }) { chosen[space.rawValue] = StudioNavigator.encode(ref) }
        out["selection"] = .object(chosen)
        out["recent"] = .array(recent.map(StudioNavigator.encode))
        out["opened"] = .array(opened.map(StudioNavigator.encode))
        try? FileManager.default.createDirectory(atPath: (path as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
        try? JSON.object(out).pretty().write(toFile: path, atomically: true, encoding: .utf8)
    }

    private static func encode(_ ref: ObjectRef) -> JSON {
        JSON(pairs: [
            "editor": .string(ref.editor.rawValue), "kind": .string(ref.kind), "key": .string(ref.key), "title": .string(ref.title),
        ])
    }

    private static func decode(_ value: JSON) -> ObjectRef? {
        guard let space = value["editor"].stringValue.flatMap(Editor.init(rawValue:)), let kind = value["kind"].stringValue,
            let key = value["key"].stringValue
        else { return nil }
        return ObjectRef(space, kind, key, title: value["title"].stringValue ?? key)
    }
}
