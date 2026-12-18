import OrraKit
import SwiftUI

extension ObjectRef {
    /// The presets that are on, in the order they are applied: one page, the same wherever it is opened from.
    static let stack = ObjectRef(.systems, "stack", "active", title: "Active presets")
}

/// The list down the left of the systems editor: the engine's map, and one field that finds anything in it.
/// With nothing typed it is what was changed here, then the engine by domain with the open domain's parts,
/// then the game. With something typed it is whatever answers, of every sort at once, under short headings
/// and best first.
struct SystemsSidebar: View {
    let studio: Studio
    @Binding var filter: String
    private let navigator: StudioNavigator
    private let systems: SystemsStore
    private let bench: BenchStore
    /// What answers by name.
    @State private var found: [SystemsFinder.Section] = []
    /// The sections of the guides whose text holds what is typed. The text is fifteen megabytes, so it is
    /// searched off the main thread, a moment after the last key.
    @State private var passages: [GuideLibrary.Passage] = []
    /// What was typed when both of those were last brought up to date.
    @State private var settled = ""
    /// The order of presets the project's author shipped, which a person can go back to.
    @State private var shipped: [String] = []
    /// The headings whose finds were all asked for, until something else is typed.
    @State private var whole: Set<String> = []

    /// How many finds a heading shows before they are all asked for.
    private static let brief = 12
    /// How many sections of the guides' text are listed at most.
    private static let passageLimit = 40

    init(studio: Studio, filter: Binding<String>) {
        self.studio = studio
        _filter = filter
        navigator = studio.navigator
        systems = studio.systems
        bench = studio.bench
    }

    var body: some View {
        let open = navigator.current.flatMap { systems.selection($0)?.subject }
        // A space alone asks for nothing.
        let asking = !SystemsFinder.Query(filter).isEmpty
        EditorSidebar(prompt: "Find anything", filter: $filter, reveal: asking ? nil : open.map(row)) {
            if asking { finds } else { map(open) }
        }
        // Asked again when more can be found: the tree has been read, or the bench has said what is on it.
        .task(id: "\(filter)\n\(systems.loaded)/\(systems.presets.count)/\(systems.guides.count)/\(bench.labs.count)") { await look() }
        .onChange(of: filter) { whole = [] }
        .onChange(of: systems.revision, initial: true) { shipped = systems.authoredStack() }
    }

    /// The row of the list that stands for a page: the domain's, or the part's when the domain lists its parts.
    /// It is the identity the list gives the row itself, since a row that is not on screen yet has no other. The
    /// part at the top of a domain has the domain's, which is the row above it.
    private func row(_ subject: SystemSubject) -> String {
        let group = subject.group
        guard group.areas.count > 1 else { return group.id }
        switch subject {
        case .domain: return group.id
        case .part(let area, _): return area.id
        case .module(let module, _): return module.layer + "/" + module.directory
        }
    }

    // MARK: The map

    @ViewBuilder private func map(_ open: SystemSubject?) -> some View {
        changed
        // The layers are whatever the tree was read into, in the order it was read.
        let layers = systems.groups.map(\.layer).reduce(into: [String]()) { if !$0.contains($1) { $0.append($1) } }
        ForEach(layers, id: \.self) { layer in
            let groups = systems.groups.filter { $0.layer == layer }
            SectionTitle(title: layer, note: "\(groups.reduce(0) { $0 + $1.count })")
            ForEach(groups) { group in
                ListRow(
                    title: group.name, note: "\(group.count)", mark: group.read > 0 ? Theme.green : group.live > 0 ? Theme.muted.opacity(0.7) : nil,
                    selected: shows(group, open)
                ) { navigator.open(SystemSubject.domain(group).ref) }
                .help(
                    group.read > 0 ? "The game reads the settings of \(group.read) of its \(group.count)"
                        : group.live > 0 ? "\(group.live) of its \(group.count) are compiled into the game" : "Not compiled into binary")
                // The open domain's parts, each one click away.
                if open?.group.id == group.id, group.areas.count > 1 {
                    ForEach(group.areas) { area in
                        PartRow(area: area, selected: shows(area, open)) { navigator.open(area.ref) }
                    }
                }
            }
        }
    }

    /// Whether a domain's own row stands for what is being looked at: its page, or a page inside it when it
    /// lists no parts for one of them to stand for it.
    private func shows(_ group: SystemsStore.Group, _ open: SystemSubject?) -> Bool {
        guard let open, open.group.id == group.id else { return false }
        if case .domain = open { return true }
        return group.areas.count <= 1
    }

    /// Whether a part is the one being looked at: its own page, or the page of one of its modules.
    private func shows(_ area: SystemsStore.Area, _ open: SystemSubject?) -> Bool {
        switch open {
        case .part(let shown, _): return shown.id == area.id
        case .module(let module, _): return module.layer == area.layer && module.directory == area.directory
        default: return false
        }
    }

    /// What this project has changed: the presets it has on, and the modules whose settings it overrides.
    @ViewBuilder private var changed: some View {
        let modules = systems.changedModules()
        let presets = !systems.active.isEmpty || shipped != systems.active
        if presets || !modules.isEmpty {
            SectionTitle(title: "Project overrides", note: "\(modules.count + (presets ? 1 : 0))")
            if presets {
                ListRow(
                    title: "Presets", note: systems.active.isEmpty ? "none" : "\(systems.active.count)", mark: Theme.gold, selected: navigator.current?.kind == "stack"
                ) { navigator.open(.stack) }
                .help("Preset application order and override conflicts.")
            }
            ForEach(modules) { entry in
                ListRow(title: entry.module.name, note: "\(entry.count)", mark: Theme.gold, selected: navigator.current?.key == entry.module.path) {
                    navigator.open(ObjectRef(.systems, "module", entry.module.path, title: entry.module.name))
                }
                .help(entry.count == 1 ? "1 project override" : "\(entry.count) project overrides")
            }
        }
    }

    // MARK: What was found

    /// Brings what is listed up to date with what is typed: the names at once, the guides' text a moment later.
    private func look() async {
        let query = filter
        guard !SystemsFinder.Query(query).isEmpty else {
            found = []
            passages = []
            settled = query
            return
        }
        found = SystemsFinder.find(query, among: [studio.findables(), others].joined())
        guard query.trimmingCharacters(in: .whitespaces).count > 1, let manual = systems.manual else {
            passages = []
            settled = query
            return
        }
        try? await Task.sleep(for: .milliseconds(160))
        guard !Task.isCancelled else { return }
        let limit = Self.passageLimit
        let text = await Task.detached(priority: .userInitiated) { manual.find(query, limit: limit) }.value
        guard !Task.isCancelled else { return }
        passages = text
        settled = query
    }

    /// What is found here besides what the tree holds: the labs on the bench, and the presets that are on.
    private var others: [Findable] {
        bench.labs.map { lab in
            Findable(.lab, lab.title, note: lab.category, more: lab.summary, help: "Runs " + lab.summary, ref: ObjectRef(.systems, "bench", lab.owner, title: lab.title))
        } + [Findable(.preset, ObjectRef.stack.title, help: "Preset application order.", ref: .stack)]
    }

    @ViewBuilder private var finds: some View {
        // A section found by its heading is not listed again for its text.
        let named = Set(found.flatMap { $0.found.map(\.ref.key) })
        let text = passages.filter { !named.contains($0.id) }
        if found.isEmpty, text.isEmpty, settled == filter {
            Text("No results").font(Theme.label(13)).foregroundStyle(Theme.muted).padding(.horizontal, 10).padding(.top, 10)
        }
        ForEach(found) { section in
            // One row more is shown rather than a line that says there is one more.
            let folds = section.found.count > Self.brief + 1 && !whole.contains(section.heading)
            SectionTitle(title: section.heading, note: "\(section.found.count)")
            ForEach(folds ? Array(section.found.prefix(Self.brief)) : section.found) { item in
                ListRow(
                    title: item.kind == .section ? GuideBlock.title(item.title) : item.title, note: place(item), mark: mark(item),
                    selected: navigator.current?.id == item.ref.id
                ) { navigator.open(item.ref) }
                .help(item.help)
            }
            if folds {
                ListRow(title: "\(section.found.count - Self.brief) more") { whole.insert(section.heading) }
            }
        }
        if !text.isEmpty {
            SectionTitle(title: "Text matches", note: passages.count == Self.passageLimit ? "\(text.count)+" : "\(text.count)")
            ForEach(text) { passage in
                PassageRow(passage: passage, selected: navigator.current?.key == passage.id) {
                    navigator.open(ObjectRef(.systems, "guide", passage.id, title: passage.guide))
                }
            }
        }
    }

    /// Where a found thing belongs, short enough to stand beside its name in a narrow list. A section's guide
    /// is in its tooltip; a module is placed by the last folder it is in.
    private func place(_ item: Findable) -> String {
        switch item.kind {
        case .section: return ""
        case .module: return item.note.split(separator: "/").last.map(String.init) ?? item.note
        default: return item.note
        }
    }

    /// A dot for the things whose state matters to whoever looks for them: a preset that is on or that reaches
    /// the game, a lab that is running.
    private func mark(_ item: Findable) -> Color? {
        switch item.kind {
        case .preset:
            let on = item.ref == .stack ? !systems.active.isEmpty : systems.active.contains(item.ref.key)
            return on ? Theme.gold : systems.reach[item.ref.key] != nil ? Theme.green : nil
        case .lab: return bench.state == .on ? Theme.gold : nil
        default: return nil
        }
    }
}
