import AppKit
import OrraKit
import SwiftUI

/// The list of the Runs editor: one list and one field. The state of the build stands first, then what is
/// running or waiting, then what ran lately and what runs left behind for finding a fault with, then the tests,
/// the films and the builds that were kept, each of which folds away. The field looks through all of it at once
/// and shows what it finds under short headings, so nothing has to be switched to before it can be found.
struct RunsSidebar: View {
    let studio: Studio
    @Binding var filter: String
    private let navigator: StudioNavigator
    private let runs: RunsModel
    private let films: FilmStore
    private let kept: KeptBuilds
    /// The folding parts that are open ("tests", "films", "builds"), and the long lists that are shown whole.
    @State private var unfolded: Set<String>

    /// How many of what ran lately show before the rest is asked for, and how many of what is found under one heading.
    private static let few = 6
    private static let many = 30

    init(studio: Studio, filter: Binding<String>) {
        self.studio = studio
        _filter = filter
        navigator = studio.navigator
        runs = studio.runs
        films = studio.films
        kept = studio.kept
        // The part that holds what is selected is open from the first, so that the list can show it in its place.
        _unfolded = State(initialValue: Set([RunsSidebar.part(of: studio.navigator.current?.kind)].compactMap { $0 }))
    }

    /// The folding part a kind of thing is listed in. A job and the build's state stand in none.
    private static func part(of kind: String?) -> String? {
        switch kind {
        case "test", "group": return "tests"
        case "film", "films": return "films"
        case "kept": return "builds"
        default: return nil
        }
    }

    private var query: String { filter.trimmingCharacters(in: .whitespaces) }
    private var kind: String? { navigator.current?.kind }

    private func selected(_ kind: String, _ key: String) -> Bool {
        navigator.current?.kind == kind && navigator.current?.key == key
    }

    /// The row the list keeps in view, by the key of what it opens: the selected one, once the part that holds it
    /// is open. While something is looked for there is none, so that clearing the field brings back what was opened.
    private var revealed: String? {
        guard query.isEmpty, let ref = navigator.current else { return nil }
        if let part = RunsSidebar.part(of: ref.kind), !unfolded.contains(part) { return nil }
        return ref.key
    }

    var body: some View {
        EditorSidebar(prompt: "Filter runs", filter: $filter, reveal: revealed) {
            if query.isEmpty {
                now
                jobs
                diagnostics
                tests
                filmFolders
                builds
            } else {
                found
            }
        }
        .onAppear {
            kept.list(from: studio.workspace)
            films.look(in: studio.workspace)
        }
        // A test arrived at from anywhere is shown in its place, with the part that holds it open.
        .onChange(of: navigator.current) {
            if let part = RunsSidebar.part(of: kind) { unfolded.insert(part) }
        }
        // A job that starts or ends may have kept a build, and so may one the build's page has seen arrive.
        .onChange(of: runs.jobList) {
            kept.list(from: studio.workspace)
            films.look(in: studio.workspace)
        }
        .onChange(of: runs.records.count) { kept.list(from: studio.workspace) }
        // What was unfolded among the things found belongs to what was typed then.
        .onChange(of: filter) { unfolded = unfolded.filter { !$0.hasPrefix("found.") } }
    }

    private func fold(_ part: String) {
        if unfolded.contains(part) { unfolded.remove(part) } else { unfolded.insert(part) }
    }

    // MARK: The parts

    /// The state of the build. It opens the build's own page, which is also what shows when nothing is chosen.
    private var now: some View {
        let state = BuildState(runs)
        return ListRow(title: "Now", note: state.word, mark: state.tint, selected: kind == nil || kind == "build") {
            navigator.open(ObjectRef(.runs, "build", "now", title: "Build"))
        }
        .help(state.why)
    }

    /// What is running or waiting for the machine, then what ran lately.
    @ViewBuilder private var jobs: some View {
        let active = runs.active
        if !active.isEmpty {
            SectionTitle(title: "Active", note: "\(active.count)")
            ForEach(active, id: \.id) { jobRow($0) }
        }
        let done = runs.jobList.filter(\.isFinished)
        if !done.isEmpty {
            // All of them when asked for, when the rest would be one row, and when the selected one is among the rest.
            let whole = unfolded.contains("lately") || done.count <= RunsSidebar.few + 1 || done.dropFirst(RunsSidebar.few).contains { selected("job", $0.id) }
            SectionTitle(title: "Recent", note: "\(done.count)")
            ForEach(done.prefix(whole ? done.count : RunsSidebar.few), id: \.id) { jobRow($0) }
            if !whole { more(done.count - RunsSidebar.few, of: "lately") }
        }
    }

    /// Repro capsules, crash bundles and traces, newest first, with what each is and how big. Pressing one shows it in
    /// the Finder, since nothing here opens them.
    @ViewBuilder private var diagnostics: some View {
        let left = films.diagnostics
        if !left.isEmpty {
            let whole = unfolded.contains("diagnostics") || left.count <= RunsSidebar.few + 1
            SectionTitle(title: "Diagnostics", note: "\(left.count)").help("Repro capsules, crash bundles and Perfetto traces that runs left behind")
            ForEach(left.prefix(whole ? left.count : RunsSidebar.few)) { diagnosticRow($0) }
            if !whole { more(left.count - RunsSidebar.few, of: "diagnostics") }
        }
    }

    /// The tests in their groups: the batches that run several, the ones that can be built, and the ones that cannot.
    @ViewBuilder private var tests: some View {
        let open = unfolded.contains("tests")
        FoldTitle(title: "Tests", note: runs.tests.isEmpty ? "" : "\(runs.tests.count)", open: open) { fold("tests") }
        if open {
            let batches = runs.suiteGroups.filter { !$0.suites.isEmpty }
            if !batches.isEmpty {
                SectionTitle(title: "Domain batches", note: "\(batches.count)")
                ForEach(batches) { batchRow($0) }
            }
            let ready = runs.tests.filter(runs.canRun)
            SectionTitle(title: "Suites", note: "\(ready.count)")
            ForEach(ready, id: \.self) { testRow($0) }
            let idle = runs.tests.filter { !runs.canRun($0) }
            if !idle.isEmpty {
                SectionTitle(title: "No build rule", note: "\(idle.count)").help("No Makefile target defined for these tests.")
                ForEach(idle, id: \.self) { testRow($0) }
            }
        }
    }

    /// The films by folder, the folder with the newest film first, as the films themselves are ordered.
    private var folders: [(path: String, films: [Film])] {
        var order: [String] = []
        var members: [String: [Film]] = [:]
        for film in films.films {
            let folder = film.folder
            if members[folder] == nil { order.append(folder) }
            members[folder, default: []].append(film)
        }
        return order.map { (path: $0, films: members[$0] ?? []) }
    }

    /// The wall of every film, then the newest few of each folder.
    @ViewBuilder private var filmFolders: some View {
        let open = unfolded.contains("films")
        FoldTitle(title: "Films", note: films.films.isEmpty ? "" : "\(films.films.count)", open: open) { fold("films") }
        if open {
            if films.films.isEmpty { quiet(films.loaded ? "No films found" : "Scanning films…") }
            ListRow(title: "All films", note: films.films.isEmpty ? "" : "\(films.films.count)", selected: kind == "films") {
                navigator.open(ObjectRef(.runs, "films", "all", title: "Films"))
            }
            .id("all")
            ForEach(folders.prefix(40), id: \.path) { folder in
                SectionTitle(title: (folder.path as NSString).lastPathComponent, note: "\(folder.films.count)").help(folder.path)
                ForEach(folder.films.prefix(8)) { film in
                    ListRow(title: film.name, selected: selected("film", film.path)) { navigator.open(ObjectRef(.runs, "film", film.path, title: film.name)) }
                        .id(film.path)
                }
            }
        }
    }

    /// The builds that were kept, newest first, each named by when it was made and what set it apart.
    @ViewBuilder private var builds: some View {
        let open = unfolded.contains("builds")
        FoldTitle(title: "Verified builds", note: kept.listed.isEmpty ? "" : "\(kept.listed.count)", open: open) { fold("builds") }
            .help("Each build the project's provenance step verified, by when it was made and how it differs from the one before")
        if open {
            if kept.listed.isEmpty { quiet(kept.looked ? "No verified builds" : "Scanning builds…") }
            ForEach(kept.listed) { build in
                keptRow(id: build.id, title: RunTime.brief(build.date), opens: ObjectRef(.runs, "kept", build.id, title: "Build " + RunTime.dated(build.date)))
            }
        }
    }

    /// What the field found, under the heading of each kind of thing, the heading with the best answer first.
    @ViewBuilder private var found: some View {
        let sections = RunsFinder.find(query, in: entries)
        if sections.isEmpty { quiet("No results") }
        ForEach(sections) { section in
            let part = "found." + section.part.rawValue
            let whole = unfolded.contains(part) || section.entries.count <= RunsSidebar.many + 1
            SectionTitle(title: section.part.rawValue, note: "\(section.entries.count)")
            ForEach(section.entries.prefix(whole ? section.entries.count : RunsSidebar.many)) { entry in row(entry) }
            if !whole { more(section.entries.count - RunsSidebar.many, of: part) }
        }
    }

    /// Everything the field looks through.
    private var entries: [RunEntry] {
        RunEntry.all(
            state: BuildState(runs).word, jobs: runs.jobList, diagnostics: films.diagnostics, batches: runs.suiteGroups.filter { !$0.suites.isEmpty }, tests: runs.tests,
            films: films.films, builds: kept.listed.map { (id: $0.id, date: $0.date) })
    }

    // MARK: The rows
    // Each is known to the list by the key of what it opens, which is how the list finds the one to keep in view.

    /// A thing that was found, drawn as it is in its own part of the list.
    @ViewBuilder private func row(_ entry: RunEntry) -> some View {
        switch entry.ref.kind {
        case "job":
            if let job = runs.jobList.first(where: { $0.id == entry.ref.key }) { jobRow(job) }
        case "diagnostic":
            if let file = films.diagnostics.first(where: { $0.path == entry.ref.key }) { diagnosticRow(file) }
        case "group":
            if let batch = runs.suiteGroups.first(where: { $0.id == entry.ref.key }) { batchRow(batch) }
        case "test":
            testRow(entry.ref.key)
        case "build":
            now
        case "kept":
            keptRow(id: entry.ref.key, title: entry.title, opens: entry.ref)
        default:
            ListRow(title: entry.title, note: entry.note, selected: navigator.current?.id == entry.ref.id) { navigator.open(entry.ref) }
        }
    }

    private func jobRow(_ job: Job) -> some View {
        let word = RunsEditor.word(job)
        let ended = job.finishedAt ?? job.startedAt ?? job.createdAt
        // When it ended stands with its name, since every launch of the game has the same one.
        return ListRow(
            title: job.isFinished ? job.title + ", " + RunTime.brief(ended) : job.title, note: word, mark: RunsEditor.tint(job), selected: selected("job", job.id)
        ) { navigator.open(ObjectRef(.runs, "job", job.id, title: job.title)) }
        .help(job.kind.capitalized)
        .id(job.id)
    }

    private func diagnosticRow(_ file: DiagnosticFile) -> some View {
        ListRow(title: file.name, note: file.kind.rawValue + " · " + ByteCountFormatter.string(fromByteCount: Int64(file.bytes), countStyle: .file), mark: file.kind == .crash ? Theme.red : nil) {
            studio.reveal(file)
        }
        .help(file.path + "\n" + RunTime.dated(file.modified) + (file.kind == .trace ? "\nShows it in the Finder and copies its path, to open in Perfetto" : "\nShows it in the Finder"))
        .copyable(studio.workspace.path(file.path))
        .id(file.path)
    }

    private func batchRow(_ batch: TestSuiteGroup) -> some View {
        let last = runs.lastRun(of: batch.runTitle)
        return ListRow(
            title: batch.title, note: last.map(RunsEditor.word) ?? "\(batch.suites.count)", mark: last.map(RunsEditor.tint) ?? Theme.gold.opacity(0.8),
            selected: selected("group", batch.id)
        ) { navigator.open(ObjectRef(.runs, "group", batch.id, title: batch.title)) }
        .help(batch.description)
        .id(batch.id)
    }

    private func testRow(_ name: String) -> some View {
        let last = runs.lastRun(of: name)
        return ListRow(title: name, note: last.map(RunsEditor.word) ?? "", mark: last.map(RunsEditor.tint), selected: selected("test", name)) {
            navigator.open(ObjectRef(.runs, "test", name, title: name))
        }
        .id(name)
    }

    /// A kept build. Its record is read while the row is on screen and at no other time; until then it has only its time.
    /// The digest the project knows it by is in the tooltip, and the menu copies it.
    private func keptRow(id: String, title: String, opens ref: ObjectRef) -> some View {
        let name = kept.names[id]
        return ListRow(title: title, note: name?.apart ?? "", mark: name == BuildName.unreadable ? Theme.red : nil, selected: selected("kept", id)) {
            navigator.open(ref)
        }
        .help((name.map { $0.detail + "\n" } ?? "") + id)
        .copyable(id)
        .onAppear { kept.show(id) }
        .onDisappear { kept.hide(id) }
        .id(id)
    }

    private func quiet(_ text: String) -> some View {
        Text(text).font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.horizontal, 10).padding(.vertical, 4)
    }

    /// The rest of a long part, one press away.
    private func more(_ count: Int, of part: String) -> some View {
        Button {
            unfolded.insert(part)
        } label: {
            Text("\(count) more").font(Theme.label(12, .medium)).foregroundStyle(Theme.gold)
                .padding(.leading, 26).frame(maxWidth: .infinity, minHeight: 24, alignment: .leading).contentShape(Rectangle())
        }
        .buttonStyle(.studio)
    }
}
