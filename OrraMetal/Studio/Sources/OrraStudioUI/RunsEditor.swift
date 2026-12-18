import AppKit
import OrraKit
import SwiftUI

/// Builds, tests and sessions: every job on this machine, whoever started it, and its log. Beside
/// them, the films the sessions made.
struct RunsEditor: View {
    let studio: Studio
    private let navigator: StudioNavigator
    private let runs: RunsModel
    private let game: StudioModel
    private let systems: SystemsStore
    private let films: FilmStore
    @State private var filter = ""

    init(studio: Studio) {
        self.studio = studio
        navigator = studio.navigator
        runs = studio.runs
        game = studio.game
        systems = studio.systems
        films = studio.films
    }

    /// Whether the build's own page shows: with nothing chosen, on its state now, and on a build that was kept.
    private var onBuild: Bool {
        guard let kind = navigator.current?.kind else { return true }
        return kind == "build" || kind == "kept"
    }

    /// Whether the films show: all of them, or the one that is chosen.
    private var onFilms: Bool { navigator.current?.kind == "film" || navigator.current?.kind == "films" }

    private var film: Film? {
        guard let ref = navigator.current, ref.kind == "film" else { return nil }
        return films.films.first { $0.path == ref.key }
    }

    private var test: String? {
        guard let ref = navigator.current, ref.kind == "test" else { return nil }
        return ref.key
    }

    private var suiteGroup: TestSuiteGroup? {
        guard let ref = navigator.current, ref.kind == "group" else { return nil }
        return runs.suiteGroups.first { $0.id == ref.key }
    }

    var body: some View {
        HStack(alignment: .top, spacing: Theme.gap) {
            if navigator.sidebarOpen { RunsSidebar(studio: studio, filter: $filter) }
            EditorSurface {
                if onBuild {
                    ScrollView { BuildPage(studio: studio).padding(16) }
                } else {
                    VStack(alignment: .leading, spacing: 12) {
                        if let film {
                            FilmPage(studio: studio, film: film, store: films, navigator: navigator)
                        } else if onFilms {
                            FilmWall(studio: studio, store: films, navigator: navigator, filter: filter)
                        } else if let suiteGroup {
                            groupPage(suiteGroup)
                        } else if let test {
                            TestPage(studio: studio, name: test).id(test)
                        } else if let job = runs.shown(for: navigator.current) {
                            jobPage(job)
                        } else {
                            EmptyNote(symbol: "hammer", text: "No jobs yet")
                        }
                    }
                    .padding(16)
                }
            }
        }
        .onAppear { films.load(from: studio.workspace) }
    }

    @ViewBuilder private func jobPage(_ job: Job) -> some View {
        HStack(alignment: .firstTextBaseline, spacing: 10) {
            Text(job.title).font(Theme.display(24)).foregroundStyle(Theme.ink)
            Chip(text: RunsEditor.word(job), tint: RunsEditor.tint(job), dot: true)
            Ago(date: job.finishedAt ?? job.startedAt ?? job.createdAt).font(Theme.label(12)).foregroundStyle(Theme.muted)
            Spacer(minLength: 0)
            if job.kind == "launch", job.state == .running, game.connected {
                // A running game is asked to quit. To cancel its job would be to kill it.
                PillButton(symbol: "stop.fill", title: "Stop game", tint: Theme.red) { studio.stopGame() }
            } else if !job.isFinished {
                PillButton(symbol: "xmark", title: "Cancel", tint: Theme.red) { runs.cancel(job) }
            }
        }
        if job.state == .failed {
            ForEach(JobProblem.find(in: runs.logs[job.id] ?? "", root: studio.workspace.path(""), limit: 6)) { problem in
                ProblemCard(problem: problem, module: problem.kind == .setting ? systems.module(of: problem.file) : nil) { module in
                    navigator.open(ObjectRef(.systems, "module", module.path, title: module.name))
                } file: {
                    studio.edit(problem.file, line: problem.line)
                } retry: {
                    // What was written while it ran is written now: the same job again.
                    switch job.kind {
                    case "build": open(runs.build())
                    case "launch": open(runs.launch())
                    case "test": open(runs.run(test: job.title))
                    default: break
                    }
                }
            }
        }
        LogView(text: runs.logs[job.id] ?? "", waiting: job.state == .queued ? "Queued (waiting for build lock)" : job.isFinished ? "No output" : "No output yet")
    }

    @ViewBuilder private func groupPage(_ group: TestSuiteGroup) -> some View {
        let last = runs.lastRun(of: group.title + " suite")
        HStack(alignment: .firstTextBaseline, spacing: 10) {
            Text(group.title).font(Theme.display(24)).foregroundStyle(Theme.ink)
            Chip(text: "\(group.suites.count) suites", tint: Theme.gold)
            if let last {
                Chip(text: RunsEditor.word(last), tint: RunsEditor.tint(last), dot: true)
                Ago(date: last.finishedAt ?? last.startedAt ?? last.createdAt).font(Theme.label(12)).foregroundStyle(Theme.muted)
            }
            Spacer(minLength: 0)
            if let last, !last.isFinished {
                PillButton(symbol: "xmark", title: "Cancel", tint: Theme.red) { runs.cancel(last) }
            } else if !group.suites.isEmpty {
                PillButton(symbol: "play.fill", title: "Run batch", prominent: true) {
                    open(runs.run(group: group))
                }
                .help("Run all suites in this batch serially under the build lock.")
            }
        }
        Text(group.description).font(Theme.label(13)).foregroundStyle(Theme.muted)
        FlowLayout(spacing: 6) {
            ForEach(group.suites, id: \.self) { suite in
                let ran = runs.lastRun(of: suite)
                Button {
                    navigator.open(ObjectRef(.runs, "test", suite, title: suite))
                } label: {
                    Chip(text: suite, tint: ran.map(RunsEditor.tint), dot: ran != nil)
                }
                .buttonStyle(.studio)
            }
        }
        if let last {
            LogView(text: runs.logs[last.id] ?? "", waiting: last.state == .queued ? "Queued (waiting for build lock)" : last.isFinished ? "No output" : "No output yet")
        } else {
            EmptyNote(symbol: "checkmark.seal", text: "Run this domain batch to verify all \(group.suites.count) suites")
        }
    }

    private func open(_ job: Job?) {
        guard let job else { return }
        navigator.open(ObjectRef(.runs, "job", job.id, title: job.title))
    }

    static func tint(_ job: Job) -> Color {
        switch job.state {
        case .queued: return Theme.amber
        case .running: return Theme.blue
        case .succeeded: return Theme.green
        case .failed: return Theme.red
        case .cancelled: return Theme.muted
        }
    }

    static func word(_ job: Job) -> String {
        switch job.state {
        case .queued: return "queued"
        case .running: return "running"
        case .succeeded: return job.kind == "launch" ? "ended" : "passed"
        case .failed: return "failed"
        case .cancelled: return "cancelled"
        }
    }
}

/// One cause of a failed job, with the way to it.
private struct ProblemCard: View {
    let problem: JobProblem
    let module: SystemModule?
    let open: (SystemModule) -> Void
    let file: () -> Void
    var retry: () -> Void = {}

    var body: some View {
        HStack(alignment: .center, spacing: 12) {
            Image(systemName: problem.kind == .setting ? "slider.horizontal.3" : problem.kind == .changed ? "arrow.triangle.2.circlepath" : "exclamationmark.triangle.fill")
                .font(.system(size: 14, weight: .bold)).foregroundStyle(Theme.red).frame(width: 22)
            VStack(alignment: .leading, spacing: 3) {
                Text((problem.key.map { Property.name($0).label + ": " } ?? "") + problem.message).font(Theme.label(13, .medium)).foregroundStyle(Theme.ink)
                    .copyable(problem.message).fixedSize(horizontal: false, vertical: true)
                if !problem.file.isEmpty {
                    Text(problem.file + (problem.line.map { ":\($0)" } ?? "")).font(Theme.mono(11)).foregroundStyle(Theme.muted).lineLimit(1).truncationMode(.head)
                }
            }
            Spacer(minLength: 8)
            if problem.kind == .changed {
                PillButton(symbol: "arrow.clockwise", title: "Retry", prominent: true, action: retry)
                    .help("Input files changed during execution. Retry build.")
            }
            if let module { PillButton(symbol: "arrow.up.right", title: module.name) { open(module) } }
            if !problem.file.isEmpty { PillButton(symbol: "doc.text", title: "File", action: file) }
        }
        .padding(12)
        .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(Theme.red.opacity(0.1)))
    }
}

/// The end of a log, kept scrolled to its last line.
struct LogView: View {
    let text: String
    var waiting = "No output yet"

    var body: some View {
        ScrollViewReader { reader in
            ScrollView {
                Text(text.isEmpty ? waiting : text)
                    .font(Theme.mono(11.5))
                    .foregroundStyle(Theme.text)
                    .textSelection(.enabled)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(12)
                    .id("end")
            }
            .background(RoundedRectangle(cornerRadius: 14, style: .continuous).fill(Theme.well))
            .onChange(of: text) { reader.scrollTo("end", anchor: .bottom) }
            .onAppear { reader.scrollTo("end", anchor: .bottom) }
        }
    }
}

extension Studio {
    func inspectRun(_ ref: ObjectRef) -> Inspection? {
        switch ref.kind {
        case "film": return inspectFilm(ref)
        case "films": return nil
        case "job":
            guard let job = runs.jobList.first(where: { $0.id == ref.key }) else { return nil }
            var found = Inspection(kind: job.kind.capitalized, title: job.title, subtitle: job.id, marks: [(RunsEditor.word(job), RunsEditor.tint(job))])
            found.properties = Property.readouts(job.json)
            if !job.isFinished {
                found.actions.append(InspectionAction(id: "Cancel", symbol: "xmark.circle.fill", tint: Theme.red) { [runs] in runs.cancel(job) })
            }
            found.actions.append(InspectionAction(id: "Log file", symbol: "doc.text") {
                NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: job.logPath)])
            })
            return found
        // The page of a test, and of a batch of them, has all there is to say of it and to do with it.
        default:
            return nil
        }
    }
}
