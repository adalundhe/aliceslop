import Foundation
import OrraKit

// What a system's page is about, what is picked out on it, which of its parts it has and what its chips say.
// All of it is worked out here from what is known of the system, so the views decide nothing and the
// deciding can be tested without a window.

/// What a system's page is about: a whole domain of the engine or the game, one part of it, or one module.
enum SystemSubject: Equatable, Identifiable {
    case domain(SystemsStore.Group)
    case part(SystemsStore.Area, of: SystemsStore.Group)
    case module(SystemModule, of: SystemsStore.Group)

    /// The domain it is, or is in.
    var group: SystemsStore.Group {
        switch self {
        case .domain(let group), .part(_, let group), .module(_, let group): return group
        }
    }

    var title: String {
        switch self {
        case .domain(let group): return group.name
        case .part(let area, _): return area.title
        case .module(let module, _): return module.name
        }
    }

    /// The selection that shows this page and nothing picked out on it.
    var ref: ObjectRef {
        switch self {
        case .domain(let group): return ObjectRef(.systems, "system", group.id, title: group.name)
        case .part(let area, _): return area.ref
        case .module(let module, _): return ObjectRef(.systems, "module", module.path, title: module.name)
        }
    }

    var id: String { ref.kind + ":" + ref.key }

    /// The folder its files are in, from the repository's root.
    var folder: String {
        switch self {
        // The files at the top of a layer are a domain named after it, and have no folder of their own.
        case .domain(let group): return "OrraMetal/" + (group.areas.contains { $0.directory.isEmpty } ? group.layer : group.id)
        case .part(let area, _): return "OrraMetal/" + area.id
        case .module(let module, _): return (module.path as NSString).deletingLastPathComponent
        }
    }

    /// The selection of a thing picked out on this page: the page stays, and the inspector shows the thing.
    func ref(_ detail: SystemDetail, title: String) -> ObjectRef { detail.ref(on: ref, title: title) }
}

/// A thing picked out on a system's page without leaving it.
enum SystemDetail: Equatable {
    /// Something the engine declares, by the atlas's id for it. The inspector shows its members.
    case declaration(String)
    /// A module of a wider page, by its path. The inspector shows its settings.
    case module(String)
    /// A preset, by its id. The inspector shows what it changes on this page.
    case preset(String)

    var word: String {
        switch self {
        case .declaration: return "declaration"
        case .module: return "module"
        case .preset: return "preset"
        }
    }

    var key: String {
        switch self {
        case .declaration(let key), .module(let key), .preset(let key): return key
        }
    }

    /// The selection of this thing picked out on a page, by the selection that shows the page alone: the two
    /// are joined as "module:OrraMetal/Engine/Audio/Foley.hpp#declaration:event:engine::audio::FoleyEvent".
    func ref(on page: ObjectRef, title: String) -> ObjectRef {
        ObjectRef(.systems, "detail", page.kind + ":" + page.key + "#" + word + ":" + key, title: title)
    }

    /// Reads "preset:Subsystems/Physics/Rigid_120Hz". An id may hold colons of its own, as a C++ name does.
    init?(_ text: String) {
        let parts = text.split(separator: ":", maxSplits: 1, omittingEmptySubsequences: false).map(String.init)
        guard parts.count == 2, !parts[1].isEmpty else { return nil }
        switch parts[0] {
        case "declaration": self = .declaration(parts[1])
        case "module": self = .module(parts[1])
        case "preset": self = .preset(parts[1])
        default: return nil
        }
    }
}

/// A selection in the systems editor that a system's page shows: the page, and what is picked out on it.
struct SystemSelection: Equatable {
    let subject: SystemSubject
    var detail: SystemDetail?

    /// The page and the detail a selection names, before either is looked up: ("system", "Engine/Physics") and
    /// what follows the "#".
    static func parts(of ref: ObjectRef) -> (kind: String, key: String, detail: SystemDetail?)? {
        guard ref.editor == .systems else { return nil }
        guard ref.kind == "detail" else { return (ref.kind, ref.key, nil) }
        let page = ref.container.split(separator: ":", maxSplits: 1, omittingEmptySubsequences: false).map(String.init)
        guard page.count == 2, let detail = ref.member.flatMap(SystemDetail.init) else { return nil }
        return (page[0], page[1], detail)
    }
}

extension StudioNavigator {
    /// Picks a thing out on a system's page, or lets go of it when it is the one picked out `now`. What is
    /// picked out is shown in the inspector and nowhere else, so an inspector that was put away comes back.
    func pick(_ wanted: SystemDetail, on subject: SystemSubject, title: String, now: SystemDetail?) {
        guard wanted != now else { return open(subject.ref) }
        inspectorOpen = true
        open(subject.ref(wanted, title: title))
    }
}

extension SystemsStore {
    /// A page's subject by the kind and key of the selection that shows it.
    func subject(kind: String, key: String) -> SystemSubject? {
        switch kind {
        case "system": return groups.first { $0.id == key }.map { .domain($0) }
        case "part": return area(key).flatMap { area in group(of: area).map { .part(area, of: $0) } }
        case "module": return modules.first { $0.path == key }.flatMap { module in group(of: module).map { .module(module, of: $0) } }
        default: return nil
        }
    }

    /// The page a selection is shown on and what is picked out there, or nil for what a system's page does not
    /// show: a guide, a lab, a preset on its own page.
    func selection(_ ref: ObjectRef) -> SystemSelection? {
        guard let parts = SystemSelection.parts(of: ref), let subject = subject(kind: parts.kind, key: parts.key) else { return nil }
        return SystemSelection(subject: subject, detail: parts.detail)
    }

    func members(of subject: SystemSubject) -> [SystemModule] {
        switch subject {
        case .domain(let group): return members(of: group)
        case .part(let area, _): return members(of: area)
        case .module(let module, _): return [module]
        }
    }

    /// The directory that stands beside one as its Frontier or its default, among the directories of a layer: a
    /// folder of variants, as `SystemsCatalog.variantFolder` tells one, holds those of what its parent holds. So
    /// "Physics/Rigid/Frontier" stands beside "Physics/Rigid", and the other way about.
    nonisolated static func counterpart(of directory: String, among directories: [String]) -> (directory: String, frontier: Bool)? {
        let folders = directory.split(separator: "/").map(String.init)
        if let last = folders.last, SystemsCatalog.variantFolder(in: last) != nil {
            let parent = folders.dropLast().joined(separator: "/")
            return directories.contains(parent) ? (parent, false) : nil
        }
        let beside = directories.first { other in
            guard other.hasPrefix(directory + "/") else { return false }
            let rest = String(other.dropFirst(directory.count + 1))
            return !rest.contains("/") && SystemsCatalog.variantFolder(in: rest) != nil
        }
        return beside.map { ($0, true) }
    }

    /// The part that stands beside a subject as its Frontier or its default.
    func counterpart(of subject: SystemSubject) -> (area: Area, frontier: Bool)? {
        let layer = subject.group.layer
        let directory: String
        switch subject {
        case .domain(let group): directory = group.name
        case .part(let area, _): directory = area.directory
        case .module(let module, _): directory = module.directory
        }
        guard let beside = SystemsStore.counterpart(of: directory, among: areas.filter { $0.layer == layer }.map(\.directory)), let found = area(layer + "/" + beside.directory)
        else { return nil }
        return (found, beside.frontier)
    }
}

// MARK: - The parts of a page

/// The parts of a system's page, each there only when it has something to show. Which of them a page has is
/// worked out here from what is known of the system.
struct SystemPageParts: Equatable {
    /// A way the system can be seen at work, in the order the ways are shown.
    enum Running: Equatable {
        /// A bench lab runs one of its modules.
        case lab
        /// One of its modules is bound, and so can be run by itself.
        case binding
        /// The running game publishes something for it.
        case live
        /// The game publishes something for it when it runs, and is stopped.
        case stopped
        /// A stage system binds it, so it adds kinds of thing to a stage.
        case stage
    }

    var running: [Running] = []
    var anatomy: [SystemAnatomy.Card] = []
    /// Whether an event of its has anyone at the other end, which is what a picture of its wiring draws.
    var wiring = false
    var dials = false
    var presets = false
    var modules = false

    /// Whether Studio has any way to show the system at work. When it has none the page says so, and no more.
    var reachable: Bool { !running.isEmpty }
    /// Whether the page is in two panes: the system at work, and everything else about it.
    var divided: Bool { reachable && (!anatomy.isEmpty || wiring || dials || presets || modules) }

    /// What the running game publishes for a system that a page can show by itself: read-outs, fields to set,
    /// a page of its own in the scene, or a list. One that only answers when told about what has nothing to show.
    @MainActor
    static func shows(_ owner: LiveOwner) -> Bool {
        !owner.reads.isEmpty || owner.setter != nil || StudioNavigator.page(for: owner.name) != nil || owner.actions.contains { LiveTable.fits($0) }
    }

    /// - Parameters:
    ///   - modules: how many modules the subject holds, and `own` whether the page is one module's own.
    ///   - configs: how many of them have settings.
    ///   - presets: how many presets reach them.
    ///   - labs: the bench labs that run one of them, and `bindings` the bindings that do.
    ///   - owners: the systems of the game that publish for them, and `connected` whether the game is running.
    ///   - kinds: the kinds of thing they add to a stage, and `stageSystems` the stage systems that bind them.
    ///   - anatomy: what the atlas knows of them, and `wiring` whom they talk with over the event bus.
    @MainActor
    static func choose(
        modules: Int, own: Bool, configs: Int, presets: Int, labs: [BenchLab], bindings: [SystemBinding] = [], owners: [LiveOwner], connected: Bool,
        kinds: [StageKind], stageSystems: [String] = [], anatomy: SystemAnatomy, wiring: SystemWiring? = nil
    ) -> SystemPageParts {
        var out = SystemPageParts()
        if !labs.isEmpty { out.running.append(.lab) }
        if !bindings.isEmpty { out.running.append(.binding) }
        if owners.contains(where: { shows($0) }) { out.running.append(connected ? .live : .stopped) }
        if !kinds.isEmpty || !stageSystems.isEmpty { out.running.append(.stage) }
        out.anatomy = anatomy.cards
        out.wiring = wiring != nil
        out.dials = configs > 0
        out.presets = presets > 0
        out.modules = !own && modules > 0
        return out
    }
}

/// Going through a page's modules with the arrow keys.
enum SystemsWalk {
    /// The stop after the one pointed at, or before it: from nothing the first or the last, and from an end it stays.
    static func next(after now: String?, by way: Int, along stops: [String]) -> String? {
        guard !stops.isEmpty else { return nil }
        guard let now, let at = stops.firstIndex(of: now) else { return way > 0 ? stops.first : stops.last }
        return stops[min(max(at + way, 0), stops.count - 1)]
    }
}

// MARK: - Chips

/// One word about a system beside its name, with the sentence that explains it.
struct SystemChip: Equatable, Identifiable {
    enum Tone: Equatable {
        case plain
        case blue
        case green
        case amber
        case gold
        case red
    }

    let text: String
    var tone = Tone.plain
    /// Whether it leads with a dot, as a state that should be noticed does.
    var dot = false
    let help: String
    var id: String { text }
}

/// What is known of a system that its chips say.
struct SystemState: Equatable {
    /// How many modules it holds.
    var count = 1
    /// Whether the engine runs it only for a game that asks for it.
    var optIn = false
    /// How many are compiled into the game on disk.
    var live = 0
    /// How many have settings, and how many of those the game reads: recent sessions did, or the running game has.
    var configs = 0
    var read = 0
    /// Whether anything says what the game reads: a recorded session, or a running game that answers.
    var readingKnown = false
    /// Whether the running game keeps the settings it started with and cannot say how they differ from the disk's.
    var keepsLaunchSettings = false
    /// Why the last change to the project's settings was not written, or empty.
    var problem = ""

    /// The chips, in the order they are shown.
    var chips: [SystemChip] {
        var out: [SystemChip] = []
        if optIn {
            out.append(SystemChip(text: "opt-in", tone: .blue, help: "The engine runs this only for a game that asks for it."))
        }
        if live > 0 {
            out.append(SystemChip(
                text: "compiled",
                help: count == 1 ? "Compiled into the game on disk. That alone does not mean the game uses it."
                    : "\(live) of \(count) are compiled into the game on disk. That alone does not mean the game uses them."))
        } else {
            out.append(SystemChip(text: "not compiled", help: count == 1 ? "Not compiled into the game on disk." : "None of its \(count) modules is compiled into the game on disk."))
        }
        if configs > 0 {
            if read > 0 {
                out.append(SystemChip(
                    text: "config loaded", tone: .green, dot: true,
                    help: configs == 1 ? "The game reads its settings when it starts." : "The game reads the settings of \(read) of \(configs) modules when it starts."))
            } else if readingKnown {
                out.append(SystemChip(
                    text: "config unused", tone: .amber, dot: true, help: "No recent session of the game read these settings, so changing them changes nothing here."))
            } else {
                out.append(SystemChip(
                    text: "no record", help: "No session of the game has been recorded and none is running, so whether the game reads these settings is not known."))
            }
        }
        if keepsLaunchSettings {
            out.append(SystemChip(text: "relaunch", tone: .gold, help: "The game keeps its launch settings throughout play and recording. Start it again to apply edits."))
        }
        if !problem.isEmpty { out.append(SystemChip(text: "save failed", tone: .red, dot: true, help: problem)) }
        return out
    }
}
