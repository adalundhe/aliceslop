import AppKit
import OrraKit
import SwiftUI

/// The build of the game: whether what is on disk is what the files would make now, who has the machine, how
/// far a build has come, what is wrong with the project, what went into each build it verified, and the way to
/// pack one up.
struct BuildPage: View {
    let studio: Studio
    private let runs: RunsModel
    private let game: StudioModel
    private let navigator: StudioNavigator
    @State private var folder = ""
    @State private var districts: [SIMD2<Int>] = []
    @State private var whole = false

    init(studio: Studio) {
        self.studio = studio
        runs = studio.runs
        game = studio.game
        navigator = studio.navigator
    }

    /// The kept build that is open, when one is: the page then says what that build was made from.
    private var picked: String? {
        guard let ref = navigator.current, ref.kind == "kept" else { return nil }
        return ref.key
    }

    /// The state of the build, which the list beside the page says in the same word.
    private var state: BuildState { BuildState(runs) }

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            header
            HStack(spacing: 10) {
                StatTile(value: gameWord.0, label: gameWord.1, tint: gameWord.2)
                StatTile(value: runs.changed.map { "\($0.count)" } ?? "–", label: "Modified inputs", tint: (runs.changed?.count ?? 0) > 0 ? Theme.gold : Theme.ink)
                    .help("Build inputs modified since the last verified build.")
                StatTile(value: machineWord.0, label: machineWord.1, tint: runs.lock == .held ? Theme.amber : Theme.ink)
                    .help(runs.holder.map { "Lock held by PID \($0.pid)." } ?? "Build and capture jobs run serially on this Mac.")
                StatTile(value: "\(runs.records.count)", label: "Verified builds")
            }
            if let job = runs.activeBuild ?? lastBuild, let plan = runs.plan { steps(job, plan) }
            if let picked {
                RecordCard(studio: studio, id: picked)
            } else if state.reason?.input != nil || !(runs.changed?.isEmpty ?? true) {
                // The input the record blames leads the list, whether or not its bytes differ from what was built.
                DifferenceCard(title: "Changed since the last build", difference: runs.changed ?? BuildDifference(), first: state.reason?.input, why: state.why) { studio.edit($0) }
            }
            if picked == nil { HealthCard(studio: studio) }
            package
            dag
        }
        .onAppear { runs.watchingBuild = true }
        .onDisappear { runs.watchingBuild = false }
    }

    private var lastBuild: Job? { runs.jobList.first { $0.kind == "build" } }

    /// The one thing worth doing now, and beside the title what state things are in.
    private var header: some View {
        HStack(alignment: .firstTextBaseline, spacing: 10) {
            Text("Build").font(Theme.display(24)).foregroundStyle(Theme.ink)
            Chip(text: state.word, tint: state.tint, dot: true).help(state.why)
            Spacer(minLength: 0)
            if let job = runs.activeBuild {
                PillButton(symbol: "xmark", title: "Cancel", tint: Theme.red) { runs.cancel(job) }
            } else if game.connected {
                PillButton(symbol: "stop.fill", title: "Stop game", tint: Theme.red) { studio.stopGame() }
            } else if runs.built == nil || stale {
                PillButton(symbol: "hammer.fill", title: "Build", prominent: true) { show(runs.build()) }
                    .help("Compile binary and shaders with provenance verification.")
            } else {
                PillButton(symbol: "play.fill", title: "Play", prominent: true) { show(runs.launch()) }
                PillButton(symbol: "hammer.fill", title: "Build") { show(runs.build()) }
            }
        }
    }

    /// Stale by either measure: the build record's, and what the last verified build read against the files now.
    private var stale: Bool { state.behind }

    private var gameWord: (String, String, Color) {
        guard let built = runs.built else { return ("None", "Game", Theme.red) }
        return (Ago.span(since: built), "Last build age", stale ? Theme.gold : Theme.ink)
    }

    private var machineWord: (String, String) {
        switch runs.lock {
        case .free: return ("Free", "Build lock")
        case .unknown: return ("–", "Build lock")
        case .held:
            let who = runs.holder.map { $0.command.isEmpty ? "job" : $0.command } ?? "job"
            let long = runs.holder.map { " · " + Ago.span(since: $0.since) } ?? ""
            return (runs.waiting > 0 ? "\(runs.waiting) queued" : "Held", who + long)
        }
    }

    /// The build's steps in the order make takes them, each a mark that fills as its product appears.
    private func steps(_ job: Job, _ plan: BuildPlan) -> some View {
        let running = job.state == .running
        let made = running ? runs.progress : BuildPlan.Progress()
        let done = job.state == .succeeded
        let began = job.startedAt
        return VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 8) {
                Text(running ? "Building" : job.state == .queued ? "Queued (waiting for lock)" : "Last build").font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
                Chip(text: RunsEditor.word(job), tint: RunsEditor.tint(job), dot: true)
                if running, let began {
                    TimelineView(.periodic(from: .now, by: 1)) { moment in
                        let spent = moment.date.timeIntervalSince(began)
                        Text(FilmPage.clock(spent) + (runs.usualBuildSeconds.map { " / ~" + FilmPage.clock($0) } ?? "")).font(Theme.mono(12)).foregroundStyle(Theme.muted)
                    }
                } else if let began, let ended = job.finishedAt {
                    Text(FilmPage.clock(ended.timeIntervalSince(began))).font(Theme.mono(12)).foregroundStyle(Theme.muted)
                }
                Spacer(minLength: 0)
                Button { navigator.open(ObjectRef(.runs, "job", job.id, title: job.title)) } label: {
                    Text("Log").font(Theme.label(12, .bold)).foregroundStyle(Theme.gold).frame(height: 22).contentShape(Rectangle())
                }
                .buttonStyle(.studio)
            }
            FlowLayout(spacing: 6) {
                BuildStep(name: "Shaders", state: done || made.shaders ? .done : running && made.made.isEmpty ? .doing : .waiting)
                ForEach(Array(plan.objects.enumerated()), id: \.offset) { index, object in
                    let name = (object as NSString).lastPathComponent.replacingOccurrences(of: ".o", with: "")
                    let isMade = done || made.made.contains(object) || made.made.contains((object as NSString).lastPathComponent)
                    // The one being compiled is the first not yet made, once the shaders are through.
                    let next = plan.objects.first { !made.made.contains($0) && !made.made.contains(($0 as NSString).lastPathComponent) }
                    BuildStep(name: name, state: isMade ? .done : running && next == object ? .doing : .waiting)
                }
                BuildStep(name: "Link", state: done || made.linked ? .done : .waiting)
            }
            if job.state == .failed {
                ForEach(JobProblem.find(in: runs.logs[job.id] ?? "", root: studio.workspace.path(""), limit: 3)) { problem in
                    HStack(spacing: 10) {
                        Image(systemName: problem.kind == .changed ? "arrow.triangle.2.circlepath" : "exclamationmark.triangle.fill").foregroundStyle(Theme.red)
                        Text(problem.message).font(Theme.label(12, .medium)).foregroundStyle(Theme.ink).lineLimit(2)
                        Spacer(minLength: 6)
                        if problem.kind == .changed { PillButton(symbol: "arrow.clockwise", title: "Retry", prominent: true) { show(runs.build()) } }
                        if !problem.file.isEmpty { PillButton(symbol: "doc.text", title: "File") { studio.edit(problem.file, line: problem.line) } }
                    }
                }
            }
        }
        .padding(14)
        .card()
    }

    /// Packing the game into a folder of its own, with the light of chosen districts baked.
    private var package: some View {
        let packed = runs.jobList.filter { $0.kind == "package" }
        return VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 8) {
                Text("Package").font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
                Text("Export binary, configuration, and baked lighting into a standalone directory.").font(Theme.label(12)).foregroundStyle(Theme.muted)
                Spacer(minLength: 0)
            }
            HStack(spacing: 8) {
                Text("Saved/").font(Theme.mono(12)).foregroundStyle(Theme.muted)
                StageText(text: folder, prompt: "Reviews/City") { folder = $0 }.frame(width: 200)
                ForEach(Array(districts.enumerated()), id: \.offset) { index, district in
                    Button { districts.remove(at: index) } label: {
                        Chip(text: "\(district.x / 100), \(district.y / 100) m", tint: Theme.blue)
                    }
                    .buttonStyle(.studio)
                    .help("Baked lighting district. Click to remove.")
                }
                Button {
                    // Where the player stands now, on the half-block grid the bake uses. With no game running, the origin.
                    let at = game.connected ? game.status["player"]["positionCm"].arrayValue?.compactMap(\.doubleValue) : nil
                    let snapped = SIMD2(Int(((at?.first ?? 0) / 2500).rounded()) * 2500, Int(((at?.dropFirst().first ?? 0) / 2500).rounded()) * 2500)
                    if !districts.contains(snapped) { districts.append(snapped) }
                } label: {
                    Chip(text: game.connected ? "+ here" : "+ origin", tint: Theme.gold)
                }
                .buttonStyle(.studio)
                .help(game.connected ? "Add player's current district for light baking." : "Add origin district for light baking (uses player position when game is running).")
                Spacer(minLength: 0)
                PillButton(symbol: "shippingbox.fill", title: "Package") {
                    show(runs.package(folder: folder, districts: districts.map { ($0.x, $0.y) }))
                }
                .disabled(folder.trimmingCharacters(in: .whitespaces).isEmpty || districts.isEmpty)
                .opacity(folder.trimmingCharacters(in: .whitespaces).isEmpty || districts.isEmpty ? 0.45 : 1)
                .help("Builds binary, bakes selected districts, and packages assets. Requires a new destination directory and at least one district.")
            }
            ForEach(packed.prefix(4), id: \.id) { job in
                Button { navigator.open(ObjectRef(.runs, "job", job.id, title: job.title)) } label: {
                    HStack(spacing: 8) {
                        Circle().fill(RunsEditor.tint(job)).frame(width: 7, height: 7)
                        Text(job.title).font(Theme.label(12)).foregroundStyle(Theme.text)
                        Ago(date: job.finishedAt ?? job.startedAt ?? job.createdAt).font(Theme.label(11)).foregroundStyle(Theme.muted)
                        Spacer(minLength: 0)
                    }
                    .frame(height: 22).contentShape(Rectangle())
                }
                .buttonStyle(.studio)
            }
        }
        .padding(14)
        .card()
    }

    /// The engine's own build tool, as it stands. The game is not built by it, so this says what there is of it.
    @ViewBuilder private var dag: some View {
        if let dag = runs.dag {
            HStack(spacing: 10) {
                Image(systemName: "point.3.connected.trianglepath.dotted").foregroundStyle(Theme.muted)
                Text("OrraDag").font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
                if let built = dag.built {
                    Text("Built " + Ago.span(since: built) + " ago · \(dag.blobs) blobs · \(dag.tags) tags · " + ByteCountFormatter.string(fromByteCount: Int64(dag.storeBytes), countStyle: .file))
                        .font(Theme.label(12)).foregroundStyle(Theme.muted)
                } else {
                    Text("not built").font(Theme.label(12)).foregroundStyle(Theme.muted)
                }
                Spacer(minLength: 0)
                Chip(text: "packaging only")
                    .help("OrraDag handles asset baking and packaging. Game binary compilation is managed by Make with provenance checks.")
            }
            .padding(.horizontal, 14).padding(.vertical, 10)
            .card()
        }
    }

    private func show(_ job: Job?) {
        guard let job else { return }
        navigator.open(ObjectRef(.runs, "job", job.id, title: job.title))
    }
}

/// One step of a build: made, being made, or still to come.
private struct BuildStep: View {
    enum State { case waiting, doing, done }
    let name: String
    let state: State

    var body: some View {
        HStack(spacing: 6) {
            Circle().fill(state == .done ? Theme.green : state == .doing ? Theme.blue : Theme.muted.opacity(0.45)).frame(width: 7, height: 7)
            Text(name).font(Theme.label(12, state == .doing ? .bold : .regular)).foregroundStyle(state == .waiting ? Theme.muted : Theme.text)
        }
        .padding(.horizontal, 10)
        .frame(height: 26)
        .background(Capsule().fill(state == .doing ? Theme.blue.opacity(0.16) : Theme.well))
    }
}

/// What differs: the files, and what they are part of.
struct DifferenceCard: View {
    let title: String
    let difference: BuildDifference
    /// The input the build's record names as written after a product was made. It leads the list, so that the
    /// first cause of a stale game is one press away.
    var first: String? = nil
    /// Why that one leads, for its tooltip.
    var why = ""
    let open: (String) -> Void
    @State private var whole = false

    var body: some View {
        let listed = difference.changed.map { ($0, "changed") } + difference.added.map { ($0, "new") } + difference.removed.map { ($0, "gone") }
        let leading: [(String, String)] = first.map { [($0, "newer")] } ?? []
        let files = leading + listed.filter { $0.0 != first }
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 8) {
                Text(title).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
                Text("\(files.count)").font(Theme.label(12)).foregroundStyle(Theme.muted)
                Spacer(minLength: 0)
                if difference.shaders { Chip(text: "shaders", tint: Theme.violet).help("Shader library is out of date.") }
                if difference.compiler { Chip(text: "compiler settings", tint: Theme.amber) }
            }
            if !difference.units.isEmpty {
                FlowLayout(spacing: 6) {
                    ForEach(difference.units, id: \.self) { unit in
                        Chip(text: ((unit as NSString).lastPathComponent as NSString).deletingPathExtension, tint: Theme.blue)
                            .help(unit + " requires recompilation (inputs changed).")
                    }
                }
            }
            ForEach(files.prefix(whole ? 200 : 8), id: \.0) { file, word in
                Button { open(file) } label: {
                    HStack(spacing: 8) {
                        Text(word).font(Theme.label(11, .bold)).foregroundStyle(word == "removed" ? Theme.red : word == "added" ? Theme.green : Theme.gold).frame(width: 60, alignment: .leading)
                        Text(file).font(Theme.mono(11.5)).foregroundStyle(Theme.text).lineLimit(1).truncationMode(.head)
                        Spacer(minLength: 0)
                    }
                    .frame(height: 20).contentShape(Rectangle())
                }
                .buttonStyle(.studio)
                .help(word == "newer" ? why : "")
            }
            if files.count > 8 {
                Button { whole.toggle() } label: {
                    Text(whole ? "Show less" : "Show \(files.count - 8) more").font(Theme.label(11, .bold)).foregroundStyle(Theme.gold).frame(height: 18).contentShape(Rectangle())
                }
                .buttonStyle(.studio)
            }
        }
        .padding(14)
        .card()
    }
}

/// One build the project verified: when it was made, what set it apart, how much went into it, and how it
/// differs from the one before.
private struct RecordCard: View {
    let studio: Studio
    let id: String
    /// What was read, with the build it was read for, so that one build's card is never shown for another's.
    @State private var found: (id: String, build: KeptBuild)?

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            if let found, found.id == id {
                if let record = found.build.record { card(record, found.build) } else {
                    Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.red, text: "This build's record could not be read")
                }
            } else {
                EmptyNote(symbol: "doc.text.magnifyingglass", text: "Loading build record…")
            }
        }
        .task(id: id) {
            let workspace = studio.workspace, known = studio.runs.records, id = id
            let build = await Task.detached { () -> KeptBuild in
                // The page's own list is empty until its first look at the folder, and a build opened before then
                // would be taken for the oldest kept.
                let list = known.isEmpty ? BuildRecord.list(workspace) : known
                let before = list.firstIndex { $0.id == id }.flatMap { list.indices.contains($0 + 1) ? list[$0 + 1].id : nil }
                return KeptBuild(id, before: before) { BuildRecord.read(workspace, id: $0) }
            }.value
            // Another build was chosen while this one was read: its own reading is what shows.
            guard !Task.isCancelled else { return }
            found = (id, build)
        }
    }

    @ViewBuilder private func card(_ record: BuildRecord, _ build: KeptBuild) -> some View {
        HStack(spacing: 10) {
            // Named as it is in the list. The digest the project knows it by is in the tooltip, and the menu copies it.
            Text(RunTime.dated(record.date)).font(Theme.label(14, .bold)).foregroundStyle(Theme.ink).copyable(id).help(id)
            Text(build.name.apart).font(Theme.label(12)).foregroundStyle(Theme.muted)
            Chip(text: "\(record.inputs.count) files")
            Chip(text: "\(record.units.count) units")
            Spacer(minLength: 0)
        }
        .padding(14)
        .card()
        if let difference = build.difference {
            if difference.isEmpty {
                Notable(symbol: "equal.circle", tint: Theme.muted, text: "Made from the same files as the build before it")
            } else {
                DifferenceCard(title: "Different from the build before", difference: difference) { studio.edit($0) }
            }
        } else if build.name == .unknown {
            Notable(symbol: "questionmark.circle", tint: Theme.amber, text: "The record of the build before it could not be read")
        } else {
            Notable(symbol: "clock", tint: Theme.muted, text: "The oldest build kept")
        }
    }
}
