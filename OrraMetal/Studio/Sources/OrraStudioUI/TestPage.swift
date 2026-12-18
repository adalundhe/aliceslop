import Foundation
import OrraKit
import SwiftUI

/// What the records of a test's own runs say at a glance. A batch runs many tests as one job, which records how the
/// batch ended and not how each test did, so it is not counted here.
struct TestHistory: Equatable {
    /// The last runs, the newest last.
    let runs: [Job]
    /// How long the last run that came to an end took, and the one before it.
    let took: TimeInterval?
    let before: TimeInterval?

    /// How many runs the line of them has room for.
    static let most = 12

    /// From the jobs on record, in any order.
    init(_ jobs: [Job], of test: String) {
        let own = jobs.filter { $0.kind == "test" && $0.title == test }.sorted { $0.createdAt > $1.createdAt }
        runs = own.prefix(Self.most).reversed()
        // A run that was cancelled says nothing of how long the test takes.
        let times = own.filter { $0.state == .succeeded || $0.state == .failed }.compactMap(TestHistory.time)
        took = times.first
        before = times.dropFirst().first
    }

    /// How long a run took once it had the machine, the building of the test included.
    static func time(_ run: Job) -> TimeInterval? { run.startedAt.flatMap { began in run.finishedAt.map { $0.timeIntervalSince(began) } } }
}

/// The page of one test: whether it passes, how long it takes, which systems it covers, and the log of its last run.
struct TestPage: View {
    let studio: Studio
    let name: String
    private let runs: RunsModel
    private let systems: SystemsStore
    /// Whether every system it covers is shown.
    @State private var whole = false

    /// How many systems are shown before the rest is asked for. A test of the engine's studios covers a hundred.
    private static let few = 24

    init(studio: Studio, name: String) {
        self.studio = studio
        self.name = name
        runs = studio.runs
        systems = studio.systems
    }

    /// The test's own source, from the repository's root.
    private var source: String? {
        [".cpp", ".mm"].map { "OrraMetal/tests/" + name + $0 }.first { FileManager.default.fileExists(atPath: studio.workspace.path($0)) }
    }

    var body: some View {
        let last = runs.lastRun(of: name)
        VStack(alignment: .leading, spacing: 12) {
            heading(last)
            if !runs.canRun(name) {
                Notable(symbol: "hammer.slash", tint: Theme.amber, text: "Missing Makefile build rule — cannot execute.")
            }
            history
            covered
            if let last {
                LogView(text: runs.logs[last.id] ?? "", waiting: last.state == .queued ? "Queued (waiting for build lock)" : last.isFinished ? "No output" : "No output yet")
            } else {
                EmptyNote(symbol: "checkmark.seal", text: "Run test to inspect output")
            }
        }
    }

    private func heading(_ last: Job?) -> some View {
        HStack(alignment: .firstTextBaseline, spacing: 10) {
            Text(name).font(Theme.display(24)).foregroundStyle(Theme.ink).lineLimit(1).minimumScaleFactor(0.6).copyable(name)
            if let last {
                Chip(text: RunsEditor.word(last), tint: RunsEditor.tint(last), dot: true)
                Ago(date: last.finishedAt ?? last.startedAt ?? last.createdAt).font(Theme.label(12)).foregroundStyle(Theme.muted)
            } else {
                Chip(text: "not run yet")
            }
            Spacer(minLength: 0)
            if let source {
                PillButton(symbol: "chevron.left.forwardslash.chevron.right", title: "Source") { studio.edit(source) }.help(source)
            }
            if let last, !last.isFinished {
                PillButton(symbol: "xmark", title: "Cancel", tint: Theme.red) { runs.cancel(last) }
            } else if runs.canRun(name) {
                PillButton(symbol: "play.fill", title: "Run", prominent: true) { runs.run(test: name) }
            }
        }
    }

    /// Its last runs, a dot each with the newest last, and how long the last one took beside the one before.
    @ViewBuilder private var history: some View {
        let past = TestHistory(runs.jobList, of: name)
        if !past.runs.isEmpty {
            HStack(spacing: 6) {
                ForEach(past.runs, id: \.id) { run in
                    Circle().fill(RunsEditor.tint(run)).frame(width: 8, height: 8).padding(.vertical, 6).contentShape(Rectangle())
                        .help(([RunsEditor.word(run), RunTime.dated(run.startedAt ?? run.createdAt)] + (TestHistory.time(run).map { [FilmPage.clock($0)] } ?? [])).joined(separator: " · "))
                }
                if let took = past.took {
                    HStack(spacing: 6) {
                        Text(FilmPage.clock(took)).foregroundStyle(Theme.ink)
                        if let before = past.before { Text("was " + FilmPage.clock(before)).foregroundStyle(Theme.muted) }
                    }
                    .font(Theme.mono(12)).padding(.leading, 6)
                    .help("How long the last run took" + (past.before == nil ? "" : ", and the one before it") + ", building included and waiting for the machine not")
                }
            }
        }
    }

    /// The systems whose files it includes, each a link to its page.
    @ViewBuilder private var covered: some View {
        let covered = systems.modules.filter { $0.tests.contains(name) }
        if !covered.isEmpty {
            // One more is shown rather than a chip that says there is one more.
            let all = whole || covered.count <= Self.few + 1
            FlowLayout(spacing: 6) {
                ForEach(covered.prefix(all ? covered.count : Self.few)) { module in
                    Button {
                        studio.navigator.open(ObjectRef(.systems, "module", module.path, title: module.name))
                    } label: {
                        Chip(text: module.name, tint: module.read ? Theme.green : nil)
                    }
                    .buttonStyle(.studio)
                    .help(module.read ? "The game reads its config" : module.purpose)
                }
                if !all {
                    Button { whole = true } label: { Chip(text: "\(covered.count - Self.few) more", tint: Theme.gold) }.buttonStyle(.studio)
                }
            }
        }
    }
}
