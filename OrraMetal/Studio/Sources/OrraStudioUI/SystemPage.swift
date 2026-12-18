import AppKit
import OrraKit
import SwiftUI

/// The page of one system: a whole domain, one part of it, or one module. From the top, each part there only
/// when it has something: its name and state, the system at work, what it is made of and whom it talks to,
/// its dials, its presets and its modules. Which parts it has is decided by `SystemPageParts`.
struct SystemPage: View {
    let studio: Studio
    let subject: SystemSubject
    /// What is picked out on the page, which the inspector shows.
    let detail: SystemDetail?
    private let systems: SystemsStore
    private let navigator: StudioNavigator
    private let game: StudioModel
    /// What takes file reads or a pass over the whole atlas to work out, kept until what it is read from
    /// changes: the dials, the presets that reach the subject, and its anatomy.
    @State private var dials: [ModuleDials] = []
    @State private var reaching: [Preset] = []
    @State private var anatomy = SystemAnatomy.none
    @State private var wiring: SystemWiring?
    /// The kinds of thing the subject adds to a stage, and the stage systems that bind it.
    @State private var kinds: [StageKind] = []
    @State private var stageSystems: [String] = []
    /// Whether the picture of the wiring was asked for.
    @State private var wired = StudioFlags.unfolded
    /// On a page of several modules, the one that is pointed at and so shown at work, by its path.
    @State private var pointed: String?
    /// Counts the steps taken with the arrow keys, for the list to follow.
    @State private var steps = 0
    @State private var resting: Task<Void, Never>?
    @FocusState private var walking: Bool

    init(studio: Studio, subject: SystemSubject, detail: SystemDetail?) {
        self.studio = studio
        self.subject = subject
        self.detail = detail
        systems = studio.systems
        navigator = studio.navigator
        game = studio.game
    }

    private var own: Bool {
        if case .module = subject { return true }
        return false
    }

    var body: some View {
        let members = systems.members(of: subject)
        let walk = walk(members), shown = shown(members, walk)
        let labs = studio.systemAtlas.labs(studio.bench.labs, running: shown)
        // With a lab for the whole of a page, a binding is shown once its module is pointed at.
        let bindings = own || pointed != nil || labs.isEmpty ? studio.bindings.bindings(of: shown) : []
        let owners = studio.owners(for: subject)
        let configs = members.filter { $0.config != nil }
        let parts = SystemPageParts.choose(
            modules: members.count, own: own, configs: configs.count, presets: reaching.count, labs: labs, bindings: bindings, owners: owners, connected: game.connected,
            kinds: kinds, stageSystems: stageSystems, anatomy: anatomy, wiring: wiring)
        VStack(alignment: .leading, spacing: 12) {
            SystemHeading(studio: studio, subject: subject, members: members, state: state(members, configs), purpose: introduction, reason: reason)
            if parts.divided {
                // The system at work above, everything else about it below, and between them an edge to drag. A lab
                // or what the game publishes needs room; the stage's card and a line that says the game is stopped
                // need little, so each of the two cases has a size of its own.
                let large = parts.running.contains(.lab) || parts.running.contains(.binding) || parts.running.contains(.live)
                GeometryReader { room in
                    let height = Double(room.size.height)
                    VStack(spacing: Theme.gap) {
                        running(parts, labs, bindings, owners)
                        ScrollViewReader { list in
                            ScrollView { about(parts, members) }
                                .scrollIndicators(.never)
                                .onChange(of: steps) { if let pointed { list.scrollTo(pointed) } }
                        }
                            .overlay(alignment: .top) { Rectangle().fill(Theme.hairline).frame(height: 1).offset(y: -Theme.gap / 2) }
                            // What runs is what the page is for: it has most of the room until the edge is dragged.
                            .resizableHeight(navigator.panes, large ? "systems.about" : "systems.about.low", usual: large ? 190 : max(height - 170, 120), range: 120...max(height - 100, 121))
                    }
                }
            } else if parts.reachable {
                running(parts, labs, bindings, owners)
            } else {
                ScrollView {
                    VStack(alignment: .leading, spacing: 10) {
                        if reason.isEmpty {
                            SectionTitle(title: "Running", note: "not yet").padding(.horizontal, -8)
                                .help("Studio cannot reach this yet. A bench lab or a binding would have to run it, the running game publish something for it, or a stage system bind it.")
                        }
                        about(parts, members)
                    }
                    .frame(maxWidth: .infinity, alignment: .leading)
                }
                .scrollIndicators(.never)
            }
        }
        .padding(16)
        .focusable(walk.count > 1)
        .focusEffectDisabled()
        .focused($walking)
        .onKeyPress(.downArrow) { step(1, along: walk) }
        .onKeyPress(.upArrow) { step(-1, along: walk) }
        .onKeyPress(.return) { open(pointed, members) }
        .onAppear { studio.bindings.wake() }
        .onChange(of: walk.count > 1, initial: true) { if walk.count > 1 { takeKeys() } }
        .onAppear { game.askConfigs(configs.map(SystemsStore.key)) }
        .onChange(of: game.methods) { game.askConfigs(configs.map(SystemsStore.key)) }
        .onChange(of: "\(systems.revision)/\(systems.active.count)/\(systems.modules.count)", initial: true) { dials = studio.dials(of: members, keeping: dials) }
        .onChange(of: "\(systems.presets.count)/\(systems.modules.count)", initial: true) { reaching = studio.presets(reaching: subject) }
        .onChange(of: "\(studio.atlasShelf.readings)/\(systems.modules.count)/\(studio.stage.catalog.kinds.count)", initial: true) {
            let atlas = studio.systemAtlas
            anatomy = atlas.anatomy(of: members)
            wiring = atlas.wiring(of: members, named: subject.title)
            kinds = atlas.kinds(studio.stage.catalog.kinds, addedBy: members)
            stageSystems = atlas.stageSystems(binding: members)
            // A lab that runs this is shown here, and the bench has to be up to say which lab that is.
            if studio.bench.labs.isEmpty, atlas.benchBinds(members) { studio.bench.start() }
        }
    }

    /// The comment that introduces the subject. Only a module has one: nothing in the tree speaks for a whole
    /// domain or a part of one.
    private var introduction: String {
        if case .module(let module, _) = subject { return module.purpose }
        return ""
    }

    /// What the chips beside the name are made from.
    private func state(_ members: [SystemModule], _ configs: [SystemModule]) -> SystemState {
        var optIn = false
        switch subject {
        case .domain: optIn = !members.isEmpty && members.allSatisfy(\.isOptIn)
        case .part(let area, _): optIn = area.optional
        case .module(let module, _): optIn = module.isOptIn
        }
        return SystemState(
            count: members.count, optIn: optIn, live: members.filter(\.live).count, configs: configs.count,
            read: configs.filter { $0.read || game.loadedConfigs.contains(SystemsStore.key($0)) }.count, readingKnown: systems.usage.sessions > 0 || game.managesConfigs,
            // A game that can check its own settings says, in the notice above the page, which of them differ.
            keepsLaunchSettings: game.managesConfigs && !game.methods.contains { $0.name == "config.check" }, problem: systems.problem)
    }

    private func running(_ parts: SystemPageParts, _ labs: [BenchLab], _ bindings: [SystemBinding], _ owners: [LiveOwner]) -> some View {
        var picked: String?
        if case .preset(let id)? = detail { picked = id }
        return SystemRunning(studio: studio, subject: subject, parts: parts, labs: labs, bindings: bindings, picked: picked, owners: owners, kinds: kinds, stageSystems: stageSystems)
    }

    /// Why the module of this page has nothing to run, when somebody has written it down.
    private var reason: String {
        if case .module(let module, _) = subject { return studio.bindings.reason(for: module) ?? "" }
        return ""
    }

    // MARK: Going through the modules

    /// The modules of a page of several that can be seen at work, in the order the page lists them.
    private func walk(_ members: [SystemModule]) -> [String] {
        guard !own else { return [] }
        var listed = members
        if case .domain(let group) = subject, group.areas.count > 1 { listed = group.areas.flatMap { area in members.filter { $0.directory == area.directory } } }
        return listed.filter(runs).map(\.path)
    }

    private func runs(_ module: SystemModule) -> Bool { studio.bindings.binds(module) || studio.bench.labs.contains { module.files.contains($0.module) } }

    /// The modules that are at work: the one pointed at, or all of them, of which a lab may run several. With no lab
    /// for any, the first that is bound.
    private func shown(_ members: [SystemModule], _ walk: [String]) -> [SystemModule] {
        guard !own else { return members }
        if let pointed, let module = members.first(where: { $0.path == pointed }) { return [module] }
        guard studio.systemAtlas.labs(studio.bench.labs, running: members).isEmpty, let first = walk.first else { return members }
        return members.filter { $0.path == first }
    }

    /// Goes to the next module that can be seen at work, or the one before.
    private func step(_ way: Int, along walk: [String]) -> KeyPress.Result {
        guard let next = SystemsWalk.next(after: pointed, by: way, along: walk) else { return .ignored }
        resting?.cancel()
        pointed = next
        steps += 1
        return .handled
    }

    private func open(_ path: String?, _ members: [SystemModule]) -> KeyPress.Result {
        guard let path, let module = members.first(where: { $0.path == path }) else { return .ignored }
        navigator.open(ObjectRef(.systems, "module", module.path, title: module.name))
        return .handled
    }

    /// Shows a module at work once the pointer has rested on its row. Crossing the list on the way to something else
    /// changes nothing.
    private func rest(on module: SystemModule?) {
        resting?.cancel()
        guard let module, module.path != pointed, runs(module) else { return }
        resting = Task {
            try? await Task.sleep(for: .milliseconds(300))
            guard !Task.isCancelled else { return }
            pointed = module.path
            takeKeys()
        }
    }

    /// Lets the arrow keys go through the list, unless somebody is typing.
    private func takeKeys() {
        if !(NSApp.keyWindow?.firstResponder is NSText) { walking = true }
    }

    /// Everything about the system besides the system at work.
    @ViewBuilder private func about(_ parts: SystemPageParts, _ members: [SystemModule]) -> some View {
        VStack(alignment: .leading, spacing: 10) {
            if !parts.anatomy.isEmpty {
                SystemAnatomyGrid(anatomy: anatomy, subject: subject, detail: detail, navigator: navigator)
            } else if studio.atlasShelf.reading {
                SectionTitle(title: "Anatomy", note: "reading").padding(.horizontal, -8).help("The engine's sources are being read. The first time takes the longest")
            }
            if let wiring {
                // Whom it talks with over the event bus, drawn when asked for.
                FoldTitle(title: "Wiring", note: "\(wiring.count)", open: wired) { wired.toggle() }.padding(.horizontal, -8)
                    .help("A picture of the systems that hear what it says and of the systems it hears, with the events that pass")
                if wired { SystemWiringPicture(wiring: wiring, systems: systems, navigator: navigator) }
            }
            if parts.dials { SystemDials(subject: subject, dials: dials, detail: detail, navigator: navigator) }
            if parts.presets { SystemPresets(subject: subject, reaching: reaching, detail: detail, systems: systems, navigator: navigator) }
            if parts.modules { modules(members) }
        }
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    // MARK: Modules

    /// The modules of a domain or a part, as compact rows. A domain of several parts lists them part by part.
    @ViewBuilder private func modules(_ members: [SystemModule]) -> some View {
        if case .domain(let group) = subject, group.areas.count > 1 {
            SectionTitle(title: "Modules", note: "\(members.count)").padding(.horizontal, -8)
            CardColumns {
                ForEach(group.areas) { area in
                    let inside = members.filter { $0.directory == area.directory }
                    VStack(alignment: .leading, spacing: 2) {
                        PartHeading(area: area, count: inside.count) { navigator.open(area.ref) }.padding(.horizontal, 8).padding(.top, -10)
                        ForEach(inside) { module in row(module) }
                    }
                    .padding(6)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .card()
                }
            }
        } else {
            SectionTitle(title: "Modules", note: "\(members.count)").padding(.horizontal, -8)
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 240), spacing: 10)], alignment: .leading, spacing: 2) {
                ForEach(members) { module in row(module) }
            }
        }
    }

    /// One module: a dot for how far the game takes it, its name, and how many of its settings the project
    /// changed. What it is for is its tooltip. Pressing it opens the module's own page.
    private func row(_ module: SystemModule) -> some View {
        let read = module.read || game.loadedConfigs.contains(SystemsStore.key(module))
        let changed = dials.first { $0.id == module.path }?.overridden ?? 0
        return ListRow(
            title: module.name, note: changed > 0 ? "\(changed)" : "", mark: read ? Theme.green : module.live ? Theme.muted.opacity(0.7) : nil,
            symbol: runs(module) ? BindingMark.symbol : nil, selected: module.path == pointed
        ) { navigator.open(ObjectRef(.systems, "module", module.path, title: module.name)) }
        .id(module.path)
        .onHover { over in rest(on: over ? module : nil) }
        .help(
            (module.purpose.isEmpty ? module.name : module.purpose) + "\n"
                + (read ? "Config loaded by game." : module.live ? "Compiled into binary." : "Not compiled into binary.")
                + (changed > 0 ? " \(changed) overridden by the project." : ""))
    }
}

/// The top of a system's page: its name, a word or two on its state, where its Frontier or default counterpart
/// is, what can be done with all of it, and under them its purpose in one line.
struct SystemHeading: View {
    let studio: Studio
    let subject: SystemSubject
    let members: [SystemModule]
    let state: SystemState
    let purpose: String
    /// Why there is nothing of it to run, in a few words, when that is known.
    var reason = ""

    var body: some View {
        let chips = state.chips
        let navigator = studio.navigator, runs = studio.runs, systems = studio.systems
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 10) {
                // A module's name can be as long as the page is wide, so it gives way to the buttons and not they to it.
                Text(subject.title).font(Theme.display(26)).foregroundStyle(Theme.ink).lineLimit(1).minimumScaleFactor(0.55).truncationMode(.middle)
                    .layoutPriority(1).help(subject.title).copyable(subject.title)
                Spacer(minLength: 0)
                let tests = members.flatMap(\.tests).reduce(into: [String]()) { if !$0.contains($1) { $0.append($1) } }.filter(runs.canRun)
                if !tests.isEmpty {
                    PillButton(symbol: "play.fill", title: tests.count == 1 ? "Run test" : "Run tests") {
                        if let job = runs.run(tests: tests, title: subject.title + " tests") {
                            navigator.open(ObjectRef(.runs, "job", job.id, title: job.title))
                        }
                    }
                    .help(tests.count == 1 ? tests[0] : "\(tests.count) tests, one after another")
                }
                if let spot = members.lazy.compactMap({ systems.written[$0.name] }).first {
                    // One module's page goes to the place that is about it; a wider page to the guide.
                    PillButton(symbol: "book", title: "Guide") {
                        navigator.open(ObjectRef(.systems, "guide", members.count == 1 ? spot.path + "#\(spot.line)" : spot.path, title: spot.guide))
                    }
                    .help(members.count == 1 ? spot.guide + " · " + spot.heading : spot.guide)
                }
            }
            if !purpose.isEmpty {
                Text(purpose).font(Theme.label(12.5)).foregroundStyle(Theme.text).lineLimit(1).help(purpose).copyable(purpose)
            }
            if !reason.isEmpty {
                Text(reason).font(Theme.label(12)).foregroundStyle(Theme.muted).lineLimit(1).help(reason).copyable(reason)
            }
            FlowLayout(spacing: 6) {
                ForEach(chips) { word($0) }
                counterpart
            }
        }
    }

    private func word(_ chip: SystemChip) -> some View {
        Chip(text: chip.text, tint: chip.tone.tint, dot: chip.dot).help(chip.help)
    }

    /// What stands beside this as its Frontier or its default, as a chip that goes there: the one module the
    /// atlas says a module builds on or is built on by, or else the part beside its part.
    @ViewBuilder private var counterpart: some View {
        if case .module(let module, _) = subject, let beside = studio.systemAtlas.counterparts(of: module), beside.modules.count == 1 {
            LinkChip(text: beside.frontier ? "Frontier" : "default", tint: Theme.blue) {
                studio.navigator.open(ObjectRef(.systems, "module", beside.modules[0].path, title: beside.modules[0].name))
            }
            .help(beside.frontier ? "Its opt-in Frontier variant: \(beside.modules[0].name)" : "The default it builds on: \(beside.modules[0].name)")
        } else if let beside = studio.systems.counterpart(of: subject) {
            LinkChip(text: beside.frontier ? "Frontier" : "default", tint: Theme.blue) { studio.navigator.open(beside.area.ref) }
                .help(beside.frontier ? "Its opt-in Frontier part: \(beside.area.title)" : "The default part it stands beside: \(beside.area.title)")
        }
    }
}

extension SystemChip.Tone {
    /// The colour a chip of this tone has. A plain one has none of its own.
    var tint: Color? {
        switch self {
        case .plain: return nil
        case .blue: return Theme.blue
        case .green: return Theme.green
        case .amber: return Theme.amber
        case .gold: return Theme.gold
        case .red: return Theme.red
        }
    }
}
