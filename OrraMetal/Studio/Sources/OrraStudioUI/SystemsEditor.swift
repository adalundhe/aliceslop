import AppKit
import OrraKit
import SwiftUI

/// The systems of the engine and the game, the presets that tune them, the project's own settings
/// and the manuals written about them, all read from the tree.
@MainActor
@Observable
final class SystemsStore {
    /// One directory of modules: "Physics/Rigid/Frontier".
    struct Area: Identifiable, Equatable {
        let layer: String
        let directory: String
        let count: Int
        /// How many are compiled into the game, and how many have settings the game reads.
        let live: Int
        var read = 0
        var id: String { layer + "/" + directory }
        /// A subsystem the engine only runs for a game that asks for it.
        var optional: Bool { SystemsCatalog.isOptIn(directory, of: layer) }
    }

    /// One system: a top-level directory with everything under it. "Physics" holds Rigid,
    /// Collision, Fluids and their Frontier subsystems.
    struct Group: Identifiable, Equatable {
        let layer: String
        let name: String
        let areas: [Area]
        var id: String { layer + "/" + name }
        var count: Int { areas.reduce(0) { $0 + $1.count } }
        var live: Int { areas.reduce(0) { $0 + $1.live } }
        var read: Int { areas.reduce(0) { $0 + $1.read } }
    }

    /// A module's settings as they stand: its own file, what the engine will read with the
    /// project's presets and overrides applied, and where each value comes from, by the keys down to it.
    struct Resolved {
        let standard: JSON
        let values: JSON
        let origins: [String: SettingOrigin]
    }

    private(set) var modules: [SystemModule] = []
    private(set) var areas: [Area] = []
    private(set) var groups: [Group] = []
    private(set) var guides: [Guide] = []
    /// Where each module is written about, by the module's name.
    private(set) var written: [String: GuideSpot] = [:]
    private(set) var presets: [Preset] = []
    private(set) var active: [String] = []
    /// Raised by every change to the project's settings, so what shows them is drawn again.
    private(set) var revision = 0
    private(set) var problem = ""
    private(set) var loaded = false
    @ObservationIgnored private var loading = false
    @ObservationIgnored private var blocks: [String: [GuideBlock]] = [:]
    /// What each setting means, what it may be, and what the guides say is not used. Nil until it has been read.
    private(set) var knowledge: ConfigKnowledge?
    @ObservationIgnored private var configLibrary: ConfigLibrary?
    @ObservationIgnored private var learned = Date.distantPast
    @ObservationIgnored private var learning = false
    @ObservationIgnored private var workspace: Workspace?
    /// What recent sessions of the game read, which is what says whether a setting matters here.
    private(set) var usage = GameUsage(configs: [], sessions: 0, newest: nil)
    /// How many of a preset's files the game reads, by the preset's id. One that is missing changes nothing here.
    private(set) var reach: [String: Int] = [:]
    /// The presets the game would refuse to start with, and why.
    private(set) var refused: [String: String] = [:]
    @ObservationIgnored private var reported: (active: [String], revision: Int, report: StackReport)?
    @ObservationIgnored private var readers: [String: [String: String]] = [:]
    /// The text of the guides, for reading and searching.
    private(set) var manual: GuideLibrary?
    /// The systems each name belongs to, in lower case: a system's own, its parts' and its modules'.
    private(set) var homes: [String: Set<String>] = [:]
    /// Every module's path by its name, the engine's before the game's: what a guide means by a name.
    private(set) var named: [String: String] = [:]
    /// Every setting by name, once `indexSettings` has read them.
    private(set) var settingIndex: [SettingEntry] = []
    @ObservationIgnored private var indexed = false
    @ObservationIgnored private var entryConfigs: [String: String?] = [:]
    @ObservationIgnored private var changedList: (at: Date, revision: Int, list: [Changed])?
    /// What search offers from here, kept until what was read changes.
    @ObservationIgnored var searched: (stamp: String, results: [SearchResult])?
    @ObservationIgnored var searchedSettings: (count: Int, results: [SearchResult])?
    /// Everything found by name, kept until what was read changes: the systems, parts, modules, presets and guides.
    @ObservationIgnored var found: (stamp: String, items: [Findable])?

    /// The project's settings as they are on disk. Whoever asks is drawn again when they change.
    private var settings: ProjectSettings? {
        _ = revision
        return workspace.map(ProjectSettings.init)
    }

    @ObservationIgnored private var seen = ""
    @ObservationIgnored private var looking = false

    /// Notices that an agent or a text editor changed the project's settings. Called every second or so.
    func lookForEdits() {
        guard loaded, !looking, let workspace else { return }
        looking = true
        DispatchQueue.global(qos: .utility).async {
            let stamp = ProjectSettings(workspace: workspace).stamp()
            DispatchQueue.main.async {
                self.looking = false
                let known = self.seen
                self.seen = stamp
                guard !known.isEmpty, known != stamp else { return }
                if let now = try? ProjectSettings(workspace: workspace).readStack(), now != self.active { self.active = now }
                self.revision += 1
            }
        }
    }

    /// Reads what is known of the settings, and later what of it a guide or a header has changed. Only dates are
    /// looked at when nothing has, so it may be asked every second; it looks every few.
    func learn() {
        guard !learning, let workspace, Date().timeIntervalSince(learned) > 4 else { return }
        learning = true
        let library = configLibrary ?? ConfigLibrary(workspace: workspace)
        configLibrary = library
        // Nothing can be set until the first reading is done, so that one is waited for.
        DispatchQueue.global(qos: knowledge == nil ? .userInitiated : .utility).async {
            let known = library.current()
            DispatchQueue.main.async {
                self.learning = false
                self.learned = Date()
                guard known.edition != self.knowledge?.edition else { return }
                self.knowledge = known
                // A page that keeps the settings it read draws them again.
                self.revision += 1
            }
        }
    }

    func load(from workspace: Workspace, force: Bool = false) {
        guard !loading, force || !loaded else { return }
        loading = true
        self.workspace = workspace
        learn()
        let library = manual ?? GuideLibrary(workspace: workspace)
        manual = library
        DispatchQueue.global(qos: .userInitiated).async {
            let modules = SystemsCatalog.scan(workspace)
            var order: [String] = []
            var grouped: [String: [SystemModule]] = [:]
            for module in modules {
                let key = module.layer + "/" + module.directory
                if grouped[key] == nil { order.append(key) }
                grouped[key, default: []].append(module)
            }
            let areas = order.map { key -> Area in
                let members = grouped[key] ?? []
                return Area(
                    layer: members.first?.layer ?? "", directory: members.first?.directory ?? "", count: members.count,
                    live: members.filter(\.live).count, read: members.filter(\.read).count)
            }
            var names: [String] = []
            var parts: [String: [Area]] = [:]
            for area in areas {
                let key = area.layer + "/" + SystemsStore.top(area.directory, in: area.layer)
                if parts[key] == nil { names.append(key) }
                parts[key, default: []].append(area)
            }
            let groups = names.map { key -> Group in
                let members = parts[key] ?? []
                return Group(layer: members[0].layer, name: SystemsStore.top(members[0].directory, in: members[0].layer), areas: members)
            }
            let guides = library.guides()
            let written = GuideCatalog.modules(in: guides) { library.text(of: $0.path) }
            let presets = PresetCatalog.scan(workspace)
            let usage = UsageCatalog.read(workspace)
            let root = ProjectSettings(workspace: workspace).presetRoot() ?? ""
            var reach: [String: Int] = [:]
            var refused: [String: String] = [:]
            for preset in presets {
                // Presets change engine modules only, by their place under the engine's config folder.
                let read = preset.modules.filter { usage.configs.contains("OrraMetal/Engine/Config/" + $0) }.count
                if read > 0 { reach[preset.id] = read }
                if let why = preset.refusal(library: root) { refused[preset.id] = why }
            }
            let stack = Result { try ProjectSettings(workspace: workspace).readStack() }
            DispatchQueue.main.async {
                self.modules = modules
                self.named = Dictionary(modules.map { ($0.name, $0.path) }, uniquingKeysWith: { first, _ in first })
                var homes: [String: Set<String>] = [:]
                for module in modules {
                    let home = module.layer + "/" + SystemsStore.top(module.directory, in: module.layer)
                    for name in module.directory.split(separator: "/").map(String.init) + [module.name] { homes[name.lowercased(), default: []].insert(home) }
                }
                self.homes = homes
                self.areas = areas
                self.groups = groups
                self.guides = guides
                self.written = written
                self.presets = presets
                self.usage = usage
                self.reach = reach
                self.refused = refused
                do {
                    self.active = try stack.get()
                    self.problem = ""
                } catch {
                    self.active = []
                    self.problem = String(describing: error)
                }
                self.loaded = true
                self.loading = false
            }
        }
    }

    /// The key the engine's config registry knows a module's settings by: "Engine/Physics/Rigid/ParallelSolver".
    nonisolated static func key(_ module: SystemModule) -> String {
        module.layer + "/" + (module.directory.isEmpty ? "" : module.directory + "/") + module.name
    }

    /// The system a directory belongs to: its first part, or the layer for a file at the top.
    nonisolated static func top(_ directory: String, in layer: String) -> String {
        directory.split(separator: "/").first.map(String.init) ?? layer
    }

    func group(of module: SystemModule) -> Group? {
        groups.first { $0.layer == module.layer && $0.name == SystemsStore.top(module.directory, in: module.layer) }
    }

    func members(of group: Group) -> [SystemModule] {
        modules.filter { $0.layer == group.layer && SystemsStore.top($0.directory, in: $0.layer) == group.name }
    }

    func module(of file: String) -> SystemModule? { SystemsStore.module(of: file, among: modules) }

    /// The module a file belongs to: one whose file it is, or whose settings it holds, be it the module's own config
    /// file or one that is laid over it, which has the same place under another folder.
    nonisolated static func module(of file: String, among modules: [SystemModule]) -> SystemModule? {
        modules.first { $0.files.contains(file) || $0.config == file }
            ?? modules.first { module in module.config.map { file.hasSuffix("/" + ProjectSettings.module(of: $0)) } ?? false }
    }

    // MARK: Parts

    /// A part by its id: "Engine/Physics/Rigid/Frontier".
    func area(_ id: String) -> Area? {
        areas.first { $0.id == id }
    }

    func group(of area: Area) -> Group? {
        groups.first { $0.layer == area.layer && $0.name == SystemsStore.top(area.directory, in: area.layer) }
    }

    func members(of area: Area) -> [SystemModule] {
        modules.filter { $0.layer == area.layer && $0.directory == area.directory }
    }

    /// The presets that change the settings of any of these modules, whichever system they are filed under.
    func presets(touching members: [SystemModule]) -> [Preset] {
        let configs = Set(members.compactMap(\.config))
        guard !configs.isEmpty else { return [] }
        return presets.filter { preset in preset.modules.contains { entry in knownConfig(for: entry).map(configs.contains) ?? false } }
    }

    /// `config(for:)`, remembered: a page asks it of every preset each time it is drawn.
    private func knownConfig(for entry: String) -> String? {
        if let known = entryConfigs[entry] { return known }
        let found = config(for: entry)
        entryConfigs[entry] = found
        return found
    }

    /// A module with settings the project has changed, and how many.
    struct Changed: Identifiable {
        let module: SystemModule
        let count: Int
        var id: String { module.path }
    }

    /// Every module whose settings the project has changed. Read from the override files themselves
    /// and kept for two seconds: an agent or a text editor may write them as well.
    func changedModules() -> [Changed] {
        // Asked before the systems were read, the answer is empty and must not be kept.
        guard loaded else { return [] }
        if let known = changedList, known.revision == revision, Date().timeIntervalSince(known.at) < 2 { return known.list }
        var list: [Changed] = []
        if let workspace, FileManager.default.fileExists(atPath: workspace.path(ProjectSettings.root)) {
            for module in modules where module.config != nil {
                let count = overridden(module)
                if count > 0 { list.append(Changed(module: module, count: count)) }
            }
        }
        changedList = (Date(), revision, list)
        return list
    }

    /// One setting of one module, for search.
    struct SettingEntry: Identifiable {
        let key: String
        let label: String
        let module: SystemModule
        var id: String { module.path + "#" + key }
    }

    /// Reads the name of every setting of every module, once and off the main thread, so any of
    /// them can be found by name.
    func indexSettings() {
        guard !indexed, loaded, let workspace else { return }
        indexed = true
        let holders = modules.filter { $0.config != nil }
        DispatchQueue.global(qos: .utility).async {
            var found: [(key: String, module: SystemModule)] = []
            for module in holders {
                guard let config = module.config, let data = FileManager.default.contents(atPath: workspace.path(config)), let values = try? JSON.parse(data)
                else { continue }
                for member in values.objectValue?.members ?? [] where member.key != "schema_version" { found.append((member.key, module)) }
            }
            DispatchQueue.main.async {
                self.settingIndex = found.map { SettingEntry(key: $0.key, label: Property.name($0.key).label, module: $0.module) }
            }
        }
    }

    /// A guide's text as the pieces the reader draws, read when it is first opened.
    func blocks(of guide: Guide) -> [GuideBlock] {
        if let known = blocks[guide.path] { return known }
        let parsed = GuideBlock.parse(manual?.text(of: guide.path) ?? "")
        blocks[guide.path] = parsed
        return parsed
    }

    // MARK: Presets

    /// The presets made for one system. A preset names its system as its domain.
    func presets(for group: Group) -> [Preset] {
        guard group.layer == "Engine" else { return [] }
        return presets.filter { $0.domain.caseInsensitiveCompare(group.name) == .orderedSame }
    }

    /// Turns a preset on or off. A new one goes where its author recommends, after the others of
    /// its layer, so a preset for the hardware does not land on top of one for a system.
    func toggle(_ preset: Preset) {
        guard let settings else { return }
        do {
            var chosen = try settings.readStack()
            if chosen.contains(preset.id) {
                chosen.removeAll { $0 == preset.id }
            } else if let why = refused[preset.id] {
                problem = why
                revision += 1
                return
            } else {
                let layers = chosen.map { id in presets.first { $0.id == id }?.layer ?? 0 }
                chosen.insert(preset.id, at: layers.lastIndex { $0 <= preset.layer }.map { $0 + 1 } ?? 0)
            }
            choose(chosen)
        } catch {
            problem = String(describing: error)
            revision += 1
        }
    }

    /// Makes these the presets that are on, in this order. Later ones win.
    func choose(_ ids: [String]) {
        guard let settings else { return }
        do {
            try settings.setStack(ids)
            active = ids
            problem = ""
        } catch {
            problem = String(describing: error)
        }
        revision += 1
    }

    /// The order the project's author shipped, which is used until this project chooses its own.
    func authoredStack() -> [String] {
        (try? settings?.readStack(includingLocal: false)) ?? []
    }

    /// What the presets that are on come to: how much each file is changed, and where they disagree.
    func stackReport() -> StackReport {
        if let known = reported, known.active == active, known.revision == revision { return known.report }
        let chosen = active.compactMap { id in presets.first { $0.id == id } }
        let report = settings?.report(chosen) { self.knownConfig(for: $0) } ?? StackReport(files: [], overlaps: [])
        reported = (active, revision, report)
        return report
    }

    /// The config file a preset's entry changes: "Physics/Rigid/x_config.json" is the engine's
    /// file of that name, or the game's when the engine has none.
    func config(for entry: String) -> String? {
        guard let workspace else { return nil }
        for layer in ["Engine", "Game"] {
            let path = "OrraMetal/\(layer)/Config/\(entry)"
            if FileManager.default.fileExists(atPath: workspace.path(path)) { return path }
        }
        return nil
    }

    /// What a preset changes in one file, value by value, beside what each is without it.
    struct Change: Identifiable {
        let config: String
        let module: SystemModule?
        let rows: [(path: [String], before: JSON, after: JSON)]
        var id: String { config }
    }

    func changes(of preset: Preset) -> [Change] {
        guard let workspace, let settings else { return [] }
        return preset.modules.compactMap { entry in
            guard let config = config(for: entry), let patch = settings.patch(of: preset, for: config) else { return nil }
            let standard = (FileManager.default.contents(atPath: workspace.path(config)).flatMap { try? JSON.parse($0) }) ?? .null
            let rows = ProjectSettings.leaves(patch).compactMap { leaf -> (path: [String], before: JSON, after: JSON)? in
                var before = standard
                for key in leaf.path { before = before[key] }
                return before == leaf.value ? nil : (leaf.path, before, leaf.value)
            }
            return Change(config: config, module: modules.first { $0.config == config }, rows: rows)
        }
    }

    // MARK: Settings

    /// The settings a module's reader accepts only at their compiled value, and why. Read from its source once.
    func fixed(in module: SystemModule) -> [String: String] {
        if let known = readers[module.path] { return known }
        let text = module.files.filter { !$0.hasSuffix(".metal") }.compactMap { file in
            workspace.flatMap { try? String(contentsOfFile: $0.path(file), encoding: .utf8) }
        }.joined(separator: "\n")
        let found = SettingsCatalog.fixed(in: text)
        readers[module.path] = found
        return found
    }

    func resolved(_ module: SystemModule) -> Resolved? {
        guard let workspace, let settings, let config = module.config, let data = FileManager.default.contents(atPath: workspace.path(config)),
            let standard = try? JSON.parse(data), standard.objectValue != nil
        else { return nil }
        let now = settings.resolved(config, standard: standard, presets: presets)
        return Resolved(standard: standard, values: now.values, origins: settings.sources(config, standard: standard, presets: presets))
    }

    /// How many of a module's settings the project has changed itself.
    func overridden(_ module: SystemModule) -> Int {
        guard let settings, let config = module.config else { return 0 }
        return (settings.override(for: config).objectValue?.members ?? []).filter { $0.key != "schema_version" }.count
    }

    func set(_ module: SystemModule, _ path: [String], _ value: JSON) {
        guard let settings, let config = module.config, let now = resolved(module) else { return }
        do {
            try settings.set(config, path, value, schemaVersion: now.standard["schema_version"])
            problem = ""
        } catch {
            problem = "\(error.localizedDescription)"
        }
        revision += 1
    }

    func reset(_ module: SystemModule, _ path: [String]) {
        guard let settings, let config = module.config else { return }
        do {
            try settings.reset(config, path)
            problem = ""
        } catch {
            problem = "\(error.localizedDescription)"
        }
        revision += 1
    }

}

/// Every system the engine and the game are made of. One list finds any of them, a front page shows the
/// engine at a glance, and a system's page shows it at work, what it is made of, its dials, its presets and
/// its modules.
struct SystemsEditor: View {
    let studio: Studio
    private let navigator: StudioNavigator
    private let systems: SystemsStore
    /// What is typed in the field over the list. A guide opened while it holds words has them picked out.
    @State private var filter = ""

    init(studio: Studio) {
        self.studio = studio
        navigator = studio.navigator
        systems = studio.systems
    }

    var body: some View {
        HStack(alignment: .top, spacing: Theme.gap) {
            if navigator.sidebarOpen { SystemsSidebar(studio: studio, filter: $filter) }
            EditorSurface {
                VStack(spacing: 0) {
                    RelaunchNotice(studio: studio, game: studio.game, systems: systems, navigator: navigator)
                    page.frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                }
            }
        }
        .onAppear {
            systems.load(from: studio.workspace)
            studio.atlasShelf.load(studio.workspace)
        }
    }

    /// What is open: a guide, a lab, the presets that are on, a preset, a system, or with nothing selected the
    /// engine at a glance.
    @ViewBuilder private var page: some View {
        let ref = navigator.current
        if !systems.loaded {
            EmptyNote(symbol: Editor.systems.symbol, text: "Reading the engine")
        } else if let ref, ref.kind == "guide", let guide = systems.guides.first(where: { $0.path == ref.container }) {
            GuideReader(
                guide: guide, blocks: systems.blocks(of: guide), root: studio.workspace.root.path, target: ref.member.flatMap { Int($0) },
                sought: filter.split(separator: " ").map(String.init).filter { $0.count > 1 },
                names: GuideNames(modules: systems.named) { path in
                    navigator.open(ObjectRef.named(.systems, "module", path))
                }
            ) { path, anchor in studio.follow(path, anchor: anchor) }
            .id(guide.path)
        } else if let ref, ref.kind == "bench" {
            LabPage(studio: studio, owner: ref.key, bench: studio.bench, navigator: navigator).id(ref.key)
        } else if ref?.kind == "stack" {
            StackPage(systems: systems, navigator: navigator)
        } else if let ref, ref.kind == "preset", let preset = systems.presets.first(where: { $0.id == ref.key }) {
            PresetPage(preset: preset, systems: systems, navigator: navigator).id(preset.id)
        } else if let ref, let selection = systems.selection(ref) {
            SystemPage(studio: studio, subject: selection.subject, detail: selection.detail).id(selection.subject.id)
        } else if let ref {
            // It was there when it was last opened. Another page in its place would only confuse.
            VStack(spacing: 14) {
                EmptyNote(symbol: ref.kind == "guide" ? "book" : "shippingbox", text: "\(ref.title) is gone").frame(height: 120)
                PillButton(symbol: Editor.systems.symbol, title: "All systems") { navigator.clearSelection() }
            }
            .help(ref.key)
        } else if systems.groups.isEmpty {
            EmptyNote(symbol: Editor.systems.symbol, text: "No systems found")
        } else {
            EnginePage(studio: studio)
        }
    }
}

// MARK: - Finding, following and inspecting

extension Studio {
    /// The systems of the running game that belong to a system of the engine: those whose methods
    /// are named after the system, one of its parts, or one of its modules. `physics.*` belongs to
    /// Physics, `profiler.*` to Telemetry through its Profiler module.
    func owners(for group: SystemsStore.Group) -> [LiveOwner] {
        game.owners.filter { owner in
            // What no system is named after, such as frame or player, is on the page of the code that publishes it.
            systems.homes[owner.name.lowercased()]?.contains(group.id) ?? (group.id == "Game/Runtime")
        }
    }

    /// Every setting of every system, by name. There are thousands, so they are offered after
    /// everything else a search finds. The first search starts reading them.
    func searchSettings() -> [SearchResult] {
        systems.indexSettings()
        if let known = systems.searchedSettings, known.count == systems.settingIndex.count { return known.results }
        let out = systems.settingIndex.map { entry in
            SearchResult(id: "setting-" + entry.id, title: entry.label, kind: "Setting · " + entry.module.name, symbol: "slider.horizontal.3") { [navigator] in
                navigator.open(ObjectRef(.systems, "module", entry.module.path, title: entry.module.name))
            }
        }
        systems.searchedSettings = (systems.settingIndex.count, out)
        return out
    }

    /// A thing's name as it is best shown. One opened by its key alone is named after its file
    /// until the catalog that knows its real title has been read.
    /// Files a link may open in the app made for them. Anything else, and above all anything that runs, is only
    /// shown where it is.
    private static let viewable: Set<String> = [
        "png", "jpg", "jpeg", "gif", "heic", "tif", "tiff", "exr", "pdf", "html", "htm", "txt", "log", "tsv", "csv", "json", "wav", "m4a", "aiff", "mp4", "mov",
    ]

    /// Goes to what a document links to: another document, a system, a graph, a table, a film, or the file.
    func follow(_ path: String, anchor: String? = nil) {
        if let other = systems.guides.first(where: { $0.path == path }) {
            let heading = anchor.flatMap { wanted in other.headings.first { GuideCatalog.anchor($0.text) == wanted } }
            navigator.open(ObjectRef(.systems, "guide", other.path + (heading.map { "#\($0.line)" } ?? ""), title: other.title))
        } else if let module = systems.modules.first(where: { $0.path == path }) {
            navigator.open(ObjectRef(.systems, "module", module.path, title: module.name))
        } else if let graph = graphs.entries.first(where: { $0.path == path }) {
            navigator.open(ObjectRef(.graphs, "graph", graph.path, title: graph.name))
        } else if let table = resources.table(at: path) {
            navigator.open(ObjectRef(.resources, "table", table.path, title: table.name))
        } else if let film = films.films.first(where: { $0.path == path }) {
            navigator.open(ObjectRef(.runs, "film", film.path, title: film.name))
        } else {
            let file = URL(fileURLWithPath: path.hasPrefix("/") ? path : workspace.path(path))
            guard FileManager.default.fileExists(atPath: file.path) else {
                runs.notice = Notice(text: "File not found: \(file.lastPathComponent)", tone: .bad, at: Date())
                return
            }
            if Self.viewable.contains(file.pathExtension.lowercased()) { NSWorkspace.shared.open(file) } else { NSWorkspace.shared.activateFileViewerSelecting([file]) }
        }
    }

    func title(of ref: ObjectRef) -> String {
        switch ref.kind {
        case "guide": return systems.guides.first { $0.path == ref.container }?.title ?? ref.title
        case "module": return systems.modules.first { $0.path == ref.key }?.name ?? ref.title
        case "part": return systems.area(ref.key)?.title ?? ref.title
        case "preset": return systems.presets.first { $0.id == ref.key }?.title ?? ref.title
        case "stack": return "Active presets"
        case "bench": return bench.lab(ref.key)?.title ?? ref.title
        case "films": return "Films"
        case "map", "fight": return StudioNavigator.scenePages.first { $0.ref.kind == ref.kind }?.ref.title ?? ref.title
        case "pose": return ref.key == "live" ? "Pose" : motion.titles[ref.key] ?? ref.title
        case "stage": return StageFiles.title(ref.key)
        case "build": return "Build"
        case "mcp": return AgentsEditor.heading(ref.key)
        case "item":
            // By the name it has now, which may have changed since it was last shown.
            guard ref.editor == .stage, stage.path == ref.container, let item = ref.member.flatMap({ stage.stage.item($0) }) else { return ref.title }
            return item.name.isEmpty ? item.id : item.name
        default: return ref.title
        }
    }

    /// What stands between an editor's name and the selected thing in the path at the top.
    func trail(_ ref: ObjectRef) -> [String] {
        switch ref.kind {
        case "node", "record":
            return [(ref.container as NSString).lastPathComponent.replacingOccurrences(of: ".json", with: "")]
        case "item" where ref.editor == .stage:
            return [StageFiles.title(ref.container)]
        case "module":
            return systems.modules.first { $0.path == ref.key }.map { $0.directory.isEmpty ? [$0.layer] : $0.directory.split(separator: "/").map(String.init) } ?? []
        case "part":
            // The part at the top of a system carries the system's own name, which need not be said twice.
            guard let area = systems.area(ref.key), let group = systems.group(of: area), group.name != area.title else { return [] }
            return [group.name]
        case "detail":
            // A thing picked out on a system's page stands under that page.
            guard let subject = systems.selection(ref)?.subject else { return [] }
            return trail(subject.ref) + [subject.title]
        case "preset", "stack":
            return ["Presets"]
        case "bench":
            return ["Bench"]
        case "guide":
            return ["Guides"]
        case "test", "group":
            return ["Tests"]
        default:
            return []
        }
    }

    func inspectSystem(_ ref: ObjectRef) -> Inspection? {
        switch ref.kind {
        case "guide": return inspectGuide(ref)
        case "preset": return systems.presets.first { $0.id == ref.key }.map { inspectPreset($0) }
        case "stack": return inspectStack()
        case "bench": return inspectLab(ref)
        default: return systems.selection(ref).flatMap { inspect($0, title: ref.title) }
        }
    }

    private func inspectGuide(_ ref: ObjectRef) -> Inspection? {
        guard let guide = systems.guides.first(where: { $0.path == ref.container }) else { return nil }
        var found = Inspection(kind: "Guide", title: guide.title, subtitle: guide.path)
        // The outline: every section, one click away.
        found.properties = guide.headings.filter { $0.level == 2 || $0.level == 3 }.map { heading in
            Property(
                id: "h\(heading.line)", label: String(GuideBlock.inline(heading.text).characters), value: .null,
                kind: .reference(ObjectRef(.systems, "guide", guide.path + "#\(heading.line)", title: String(GuideBlock.inline(heading.text).characters))),
                group: "Contents")
        }
        found.follow = { [navigator] link in
            // A section is a place in this guide, not a thing of its own, so the guide keeps its name.
            navigator.open(ObjectRef(.systems, "guide", link.key, title: guide.title))
        }
        found.actions = [
            InspectionAction(id: "File", symbol: "doc.text") { [workspace] in
                NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: workspace.path(guide.path))])
            }
        ]
        return found
    }
}
