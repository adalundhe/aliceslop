import AppKit
import Observation
import OrraKit
import SwiftUI

/// Builds, tests and game sessions: what is queued or running on this machine, and how the next
/// session will start.
@MainActor
@Observable
public final class RunsModel {
    let workspace: Workspace
    let jobs: JobStore

    var options: LaunchOptions
    private(set) var jobList: [Job] = []
    private(set) var logs: [String: String] = [:]
    private(set) var lock = Workspace.LockState.unknown
    private(set) var waiting = 0
    private(set) var built: Date?
    private(set) var tests: [String] = []
    /// Curated domain test batches dynamically filtered against Makefile rules.
    private(set) var suiteGroups: [TestSuiteGroup] = []
    /// The diagnostic views a launch can be given, by the names the game knows them by.
    private(set) var views: [String] = []
    /// The names the Makefile knows. A test it never names cannot be built.
    private var rules: Set<String> = []
    /// The game on disk is not what the tree would build now, as the build's own record reports it.
    private(set) var outOfDate = false
    /// Which product is behind which input, when the game is out of date.
    private(set) var staleWhy = ""
    var notice: Notice?

    // What the build page shows. It is read only while that page is open.
    /// Whether the build page is on screen, which is when these are kept up.
    var watchingBuild = false
    private(set) var records: [(id: String, date: Date)] = []
    /// The newest record, read whole: what the last verified build was made from.
    private(set) var lastRecord: BuildRecord?
    /// What is not now as that build read it.
    private(set) var changed: BuildDifference?
    private(set) var holder: MachineHold?
    private(set) var plan: BuildPlan?
    private(set) var progress = BuildPlan.Progress()
    private(set) var dag: (built: Date?, storeBytes: Int, blobs: Int, tags: Int)?
    @ObservationIgnored private var probing = false

    @ObservationIgnored private var beats = 0
    private let optionsPath: String

    init(workspace: Workspace) {
        self.workspace = workspace
        jobs = JobStore(workspace: workspace)
        optionsPath = workspace.studioHome + "/launch.json"
        var saved = LaunchOptions()
        var restoreIssue: Notice?
        saved.studio = true
        if let data = FileManager.default.contents(atPath: optionsPath) {
            do {
                let parsed = try JSON.parse(data)
                if let issue = LaunchOptions.malformedOption(in: parsed) { throw JobError(description: issue) }
                saved = LaunchOptions(json: parsed)
            } catch {
                restoreIssue = Notice(text: "Failed to restore launch options: \(error)", tone: .bad, at: Date())
            }
        }
        options = saved
        notice = restoreIssue
    }

    var activeLaunch: Job? { jobList.first { $0.kind == "launch" && !$0.isFinished } }
    var activeBuild: Job? { jobList.first { $0.kind == "build" && !$0.isFinished } }
    var active: [Job] { jobList.filter { !$0.isFinished } }

    /// The most recent run of a test by name.
    func lastRun(of test: String) -> Job? { jobList.first { $0.kind == "test" && $0.title == test } }

    /// The job whose log is on screen for a selection: the job itself, a test's last run, or
    /// otherwise the newest job.
    func shown(for ref: ObjectRef?) -> Job? {
        if let ref, ref.kind == "job" { return jobList.first { $0.id == ref.key } }
        if let ref, ref.kind == "test" { return lastRun(of: ref.key) }
        return active.first ?? jobList.first
    }

    /// Reads the jobs from disk, the log of the job being looked at, and now and then the machine's lock.
    func refresh(watching job: String?) {
        beats += 1
        // This runs every second, and only what changed is news to the views that show it.
        let listed = jobs.jobs()
        if listed != jobList { jobList = listed }
        if tests.isEmpty {
            views = workspace.diagnosticViews()
            rules = workspace.testsWithRules()
            tests = workspace.testNames()
            suiteGroups = workspace.testSuiteGroups()
        }
        if let job {
            let tail = jobs.tail(job, bytes: 12000)
            if logs[job] != tail { logs[job] = tail }
        }
        let made = (try? FileManager.default.attributesOfItem(atPath: workspace.gameBinary))?[.modificationDate] as? Date
        if made != built { built = made }
        if watchingBuild { watchBuild() }
        if beats % 2 == 1 {
            let workspace = workspace
            let probe = beats % 30 == 1
            DispatchQueue.global(qos: .utility).async {
                let state = workspace.lockState()
                let waiting = workspace.lockWaiters()
                let fresh = probe ? workspace.gameFreshness() : nil
                DispatchQueue.main.async {
                    if self.lock != state { self.lock = state }
                    if self.waiting != waiting { self.waiting = waiting }
                    if let fresh {
                        if self.outOfDate != (fresh.current == false) { self.outOfDate = fresh.current == false }
                        if self.staleWhy != fresh.why { self.staleWhy = fresh.why }
                    }
                }
            }
        }
    }

    /// How long the last build that passed took, to say how far along one is.
    var usualBuildSeconds: Double? {
        jobList.first { $0.kind == "build" && $0.state == .succeeded && $0.startedAt != nil && $0.finishedAt != nil }
            .flatMap { job in job.finishedAt.flatMap { end in job.startedAt.map { end.timeIntervalSince($0) } } }
    }

    /// Keeps the build page's facts up: how far a build is every second, and the slower questions (who has
    /// the machine, what has changed since the last build) every few, off the main thread.
    private func watchBuild() {
        if plan == nil { plan = BuildPlan(workspace) }
        if let job = activeBuild, job.state == .running, let began = job.startedAt, let plan {
            let now = plan.progress(workspace, since: began)
            if now != progress { progress = now }
        }
        guard beats % 5 == 0 || records.isEmpty, !probing else { return }
        probing = true
        let workspace = workspace, known = lastRecord, held = lock == .held, wantsDag = dag == nil || beats % 60 == 0
        DispatchQueue.global(qos: .utility).async {
            let listed = BuildRecord.list(workspace)
            let record = listed.first.flatMap { $0.id == known?.id ? known : BuildRecord.read(workspace, id: $0.id) }
            let changed = record?.changedSince(workspace)
            let holder = held ? workspace.lockHolder() : nil
            let dag = wantsDag ? workspace.orraDag() : nil
            DispatchQueue.main.async {
                self.probing = false
                if listed.map(\.id) != self.records.map(\.id) { self.records = listed }
                if record != self.lastRecord { self.lastRecord = record }
                if changed != self.changed { self.changed = changed }
                if holder != self.holder { self.holder = holder }
                if let dag { self.dag = dag }
            }
        }
    }

    /// Packs the game into a folder under Saved, with the light of these districts baked.
    @discardableResult
    func package(folder: String, districts: [(x: Int, y: Int)]) -> Job? {
        begin(kind: "package", title: "Package " + folder, script: workspace.packageScript(folder: folder, districts: districts))
    }

    func remember() {
        try? FileManager.default.createDirectory(atPath: workspace.studioHome, withIntermediateDirectories: true)
        try? options.json.pretty().write(toFile: optionsPath, atomically: true, encoding: .utf8)
    }

    @discardableResult
    private func begin(kind: String, title: String, script: String, environment: [String: String] = [:],
                       jobClass: JobClass = .exclusive) -> Job? {
        do {
            let job = try jobs.start(kind: kind, title: title, script: script, environment: environment, jobClass: jobClass)
            notice = nil
            jobList = jobs.jobs()
            return job
        } catch {
            notice = Notice(text: "\(error)", tone: .bad, at: Date())
            return nil
        }
    }

    /// Where the next session starts: one of the game's places by its number, or nil for the game's own start.
    /// Only a review session can be started elsewhere, so choosing a place asks for one.
    func start(at place: Int?) {
        options.site = place
        if place != nil { options.review = true }
        remember()
    }

    /// The time of day the next session starts at, in seconds of the game's day. The day begins by itself at zero.
    func start(atSeconds seconds: Double) {
        let whole = min(max(Int(seconds.rounded()), 0), Int(CityClock.day) - 1)
        options.climate = whole == 0 ? nil : whole
        if whole != 0 { options.review = true }
        remember()
    }

    /// A campaign goes on from where it was saved, so it takes neither a place nor a time nor a diagnostic view.
    func play(review: Bool) {
        options.review = review
        if !review { (options.site, options.climate, options.inspect) = (nil, nil, nil) }
        remember()
    }

    @discardableResult
    func launch() -> Job? {
        guard activeLaunch == nil else { return activeLaunch }
        if let problem = options.problem() {
            notice = Notice(text: problem, tone: .bad, at: Date())
            return nil
        }
        return begin(kind: "launch", title: "Saint Orra", script: workspace.launchScript(options), environment: workspace.launchEnvironment(options))
    }

    @discardableResult
    func build() -> Job? {
        guard activeBuild == nil else { return activeBuild }
        return begin(kind: "build", title: "Build", script: workspace.buildScript())
    }

    @discardableResult
    func run(test name: String) -> Job? {
        begin(kind: "test", title: name, script: workspace.testScript(name), jobClass: workspace.testJobClass([name]))
    }

    func canRun(_ test: String) -> Bool { rules.isEmpty || rules.contains(test) }

    /// Runs several tests as one job, one after another, stopping at the first that fails. The ones
    /// with no build rule are left out.
    @discardableResult
    func run(tests all: [String], title: String) -> Job? {
        let names = all.filter(canRun)
        guard !names.isEmpty else { return nil }
        if names.count == 1 { return run(test: names[0]) }
        return begin(kind: "test", title: title, script: workspace.testScript(names), jobClass: workspace.testJobClass(names))
    }

    /// Runs a curated domain batch of test suites as one serialized job.
    @discardableResult
    func run(group: TestSuiteGroup) -> Job? {
        run(tests: group.suites, title: group.title + " suite")
    }

    func cancel(_ job: Job) {
        jobs.cancel(job.id)
        jobList = jobs.jobs()
    }
}

/// Everything one Studio window works with. The app's window and the panels inside the game's
/// window are each one of these, built from the same views; they share their place and their
/// unsaved work through files, so going from one to the other loses nothing.
@MainActor
public final class Studio: ObservableObject {
    public enum Host {
        /// The Studio app's own window. The game may or may not be running.
        case app
        /// Inside the running game's window, over its picture.
        case game
    }

    public let host: Host
    public let workspace: Workspace
    public let game: StudioModel
    public let navigator: StudioNavigator
    public let documents: DocumentStore
    public let runs: RunsModel
    public let regions = RegionStore()
    let service: EngineService
    let graphs: GraphStore
    let resources: ResourceStore
    let systems: SystemsStore
    let atlasShelf = AtlasShelf()
    let films: FilmStore
    let motion: MotionStore
    let city: CityStore
    let fight: FightStore
    let bench: BenchStore
    /// The subsystems that can be run by themselves on their pages, each by its binding.
    let bindings: BindingStore
    let stage: StageStore
    let world: WorldModel
    let agents = AgentSurfaceStore()
    /// What the project's own checks last said, asked while the page of the build is on screen.
    let health = HealthStore()
    /// The builds that were kept, and what set each apart, read as the list of runs shows them.
    let kept = KeptBuilds()
    /// Where in the code each resource table is used, as the engine's atlas knows it.
    let tableUses = TableUses()
    /// Which entities of the running game are built on which records.
    let resourceUses = ResourceUseStore()
    /// Called in the app when the game, with its own panels, comes up or goes away.
    public var onGamePanels: ((Bool) -> Void)?

    private var timer: Timer?
    private var panelsUp = false
    /// Whether what is remembered from last time has been held against what is there now.
    private var tidied = false

    public init(workspace: Workspace, host: Host) {
        self.host = host
        self.workspace = workspace
        game = StudioModel(workspace: workspace)
        navigator = StudioNavigator(workspace: workspace)
        documents = DocumentStore(workspace: workspace)
        runs = RunsModel(workspace: workspace)
        service = EngineService(workspace: workspace)
        graphs = GraphStore(workspace: workspace, service: service)
        resources = ResourceStore(workspace: workspace, service: service)
        systems = SystemsStore()
        films = FilmStore()
        motion = MotionStore()
        city = CityStore()
        fight = FightStore()
        bench = BenchStore(workspace: workspace)
        bindings = BindingStore(workspace: workspace)
        stage = StageStore(workspace: workspace, documents: documents)
        world = WorldModel(game: game)
    }

    /// Connects to the game and keeps the models current.
    public func start(socket: String? = nil) {
        // The catalogs behind search are read once, off the main thread, so everything is findable at once.
        graphs.load()
        resources.load()
        systems.load(from: workspace)
        agents.load(from: workspace)
        tick(socket: socket)
        timer = Timer.scheduledTimer(withTimeInterval: 1, repeats: true) { [weak self] _ in
            Task { @MainActor in self?.tick(socket: socket) }
        }
    }

    private func tick(socket: String?) {
        documents.refreshAll()
        systems.lookForEdits()
        // While settings can be on screen, a change to a header or a guide shows in what is said of them.
        if navigator.editor == .systems { systems.learn() }
        if systems.loaded, !tidied {
            tidied = true
            let guides = Set(systems.guides.map(\.path)), modules = Set(systems.modules.map(\.path))
            navigator.forget { ref in ref.kind == "guide" ? !guides.contains(ref.container) : ref.kind == "module" ? !modules.contains(ref.key) : false }
        }
        // The selected system's read-outs are the only ones worth asking the game for.
        var followed: Set<String> = []
        if let ref = navigator.current, ref.kind == "live" || ref.kind == "api", let owner = game.owners.first(where: { $0.name == ref.key }) {
            followed = Set(owner.reads.map(\.name))
        }
        // A system's page shows what the game publishes for it.
        if navigator.editor == .systems, let ref = navigator.current {
            if let group = shownGroup(for: ref) { followed.formUnion(owners(for: group).flatMap { $0.reads.map(\.name) }) }
        }
        if game.followed != followed { game.followed = followed }
        if !game.connected { game.connect(socket: socket, name: host == .game ? "Orra Studio" : "Orra Studio app") }
        runs.refresh(watching: runs.shown(for: navigator.editor == .runs ? navigator.current : nil)?.id)
        if host == .app {
            let up = game.connected && game.status["studio"].boolValue == true
            if up != panelsUp {
                panelsUp = up
                onGamePanels?(up)
            }
        }
    }

    /// Saves a document the way its kind is saved. A graph or a resource table is published
    /// through the engine's own tools, which also write its generated code; anything else is a
    /// plain file.
    public func commit(_ document: Document) {
        guard document.isDirty || graphs.editingName(document) else { return }
        if document.path.hasPrefix("OrraMetal/Game/Graphs/") {
            graphs.publish(document) { _ in }
        } else if document.path.hasPrefix("OrraMetal/Resources/"), let table = resources.table(at: document.path) {
            resources.publish(document, name: table.name)
        } else {
            document.save()
        }
    }

    public func commitAll() {
        for document in documents.unsaved { commit(document) }
        documents.objectWillChange.send()
    }

    public func stopGame() {
        if game.connected {
            game.quit()
        } else if let session = runs.activeLaunch {
            runs.cancel(session)
        }
    }
}
