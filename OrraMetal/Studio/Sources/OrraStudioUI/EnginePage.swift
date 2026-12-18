import OrraKit
import SwiftUI

/// How far the game, Studio and the project's writing reach into a set of modules: the small marks on a tile.
/// Every number is a count of subsystems, read off the atlas.
struct SystemCoverage: Equatable {
    /// How many of the modules the engine index lists as subsystems.
    var count = 0
    /// How many of them a source file of the game includes.
    var inGame = 0
    /// How many a bench lab includes, and how many a stage system does.
    var labs = 0
    var staged = 0
    /// How many a guide names, and how many a test covers.
    var guides = 0
    var tests = 0
    /// How many are bound, and so can be run by themselves.
    var bound = 0
}

/// The manual's guides by track. A track is the first folder a guide is filed in under the manual's root, so
/// "Physics/Rigid" and "Physics/Fluids" are both Physics; the guides at the root are the track named for them.
enum GuideTracks {
    static func of(_ guides: [Guide]) -> [(name: String, guides: [Guide])] {
        guides.filter(\.isManual).reduce(into: [(name: String, guides: [Guide])]()) { out, guide in
            let track = guide.group.split(separator: "/").first.map(String.init) ?? guide.group
            if let at = out.firstIndex(where: { $0.name == track }) { out[at].guides.append(guide) } else { out.append((track, [guide])) }
        }
    }

    /// The project's own notes by the part of the project each is about, in the order they are kept.
    static func notes(_ guides: [Guide]) -> [(name: String, guides: [Guide])] {
        guides.filter { !$0.isManual }.reduce(into: [(name: String, guides: [Guide])]()) { out, guide in
            if let at = out.firstIndex(where: { $0.name == guide.group }) { out[at].guides.append(guide) } else { out.append((guide.group, [guide])) }
        }
    }
}

/// The front page of the systems editor, shown when nothing is selected: the engine at a glance. A tile for
/// every domain, the labs that run parts of it, the guides written about it, and what this project changed.
struct EnginePage: View {
    let studio: Studio
    private let navigator: StudioNavigator
    private let systems: SystemsStore
    private let bench: BenchStore
    /// The marks of every domain, worked out when what they are read from changes and not each time the page is drawn.
    @State private var coverage: [String: SystemCoverage] = [:]
    /// The folders of notes that were opened. There are hundreds of notes, so they start closed.
    @State private var unfolded: Set<String> = []
    /// The order of presets the project's author shipped. All of them switched off is a change as well.
    @State private var shipped: [String] = []

    init(studio: Studio) {
        self.studio = studio
        navigator = studio.navigator
        systems = studio.systems
        bench = studio.bench
    }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 6) {
                domains
                labs
                guides
                changed
            }
            .padding(16)
        }
        .scrollIndicators(.never)
        .onChange(of: systems.revision, initial: true) { shipped = systems.authoredStack() }
        .onAppear { studio.bindings.wake() }
        .onChange(of: "\(systems.modules.count)/\(studio.atlasShelf.readings)/\(studio.bindings.bindings.count)", initial: true) {
            let atlas = studio.systemAtlas
            var marks: [String: SystemCoverage] = [:]
            for group in systems.groups {
                let members = systems.members(of: group)
                guard var found = atlas.coverage(of: members) else { continue }
                found.bound = min(members.filter(studio.bindings.binds).count, found.count)
                // The atlas counts every header in the bench's folder that includes a subsystem. Once the bench has
                // said which labs it has, only what one of those runs is counted.
                let labs = studio.bench.labs
                if !labs.isEmpty { found.labs = min(members.filter { !atlas.labs(labs, running: [$0]).isEmpty }.count, found.count) }
                marks[group.id] = found
            }
            coverage = marks
        }
    }

    // MARK: Domains

    @ViewBuilder private var domains: some View {
        let problems = studio.systemAtlas.problems
        let layers = systems.groups.map(\.layer).reduce(into: [String]()) { if !$0.contains($1) { $0.append($1) } }
        ForEach(layers, id: \.self) { layer in
            let groups = systems.groups.filter { $0.layer == layer }
            HStack(spacing: 10) {
                SectionTitle(title: layer, note: "\(groups.reduce(0) { $0 + $1.count })").padding(.horizontal, -8)
                // The marks on the tiles are read off the atlas, so what it could not read is said beside them.
                if layer == layers.first, !problems.isEmpty {
                    Chip(text: "gaps", tint: Theme.amber, dot: true)
                        .help("The marks may miss something.\n" + problems.prefix(6).joined(separator: "\n") + (problems.count > 6 ? "\nand \(problems.count - 6) more" : ""))
                }
            }
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 168), spacing: 10)], alignment: .leading, spacing: 10) {
                ForEach(groups) { group in
                    DomainTile(group: group, coverage: coverage[group.id]) {
                        navigator.open(SystemSubject.domain(group).ref)
                    }
                }
            }
        }
    }

    // MARK: Labs

    @ViewBuilder private var labs: some View {
        // With nothing remembered from last time the bench has to be asked what is on it, which starts it.
        let waiting = bench.labs.isEmpty && (bench.state == .off || bench.state == .starting)
        SectionTitle(title: "Labs", note: waiting ? "starting" : "\(bench.labs.count)").padding(.horizontal, -8)
            .onAppear { if bench.labs.isEmpty { bench.start() } }
        ScrollView(.horizontal) {
            HStack(spacing: 10) {
                ForEach(bench.categories.flatMap { bench.labs(in: $0) }) { lab in
                    LabCard(lab: lab, running: bench.state == .on) { navigator.open(ObjectRef(.systems, "bench", lab.owner, title: lab.title)) }
                }
            }
        }
        .scrollIndicators(.never)
        if case .failed(let why) = bench.state, bench.labs.isEmpty {
            Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: why)
            PillButton(symbol: "arrow.clockwise", title: "Retry") { bench.start() }
        }
    }

    // MARK: Guides

    @ViewBuilder private var guides: some View {
        let tracks = GuideTracks.of(systems.guides)
        if !tracks.isEmpty {
            SectionTitle(title: "Guides", note: "\(tracks.reduce(0) { $0 + $1.guides.count })").padding(.horizontal, -8)
            CardColumns {
                ForEach(tracks, id: \.name) { track in
                    VStack(alignment: .leading, spacing: 2) {
                        SectionTitle(title: track.name, note: "\(track.guides.count)").padding(.top, -6)
                        ForEach(track.guides) { guideRow($0) }
                    }
                    .padding(6)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .card()
                }
            }
        }
        let notes = GuideTracks.notes(systems.guides)
        if !notes.isEmpty {
            SectionTitle(title: "Notes", note: "\(notes.reduce(0) { $0 + $1.guides.count })").padding(.horizontal, -8)
            CardColumns {
                ForEach(notes, id: \.name) { group in
                    let open = StudioFlags.unfolded || unfolded.contains(group.name)
                    VStack(alignment: .leading, spacing: 2) {
                        FoldTitle(title: group.name, note: "\(group.guides.count)", open: open) { unfolded.formSymmetricDifference([group.name]) }.padding(.top, -6)
                        if open { ForEach(group.guides) { guideRow($0) } }
                    }
                    .padding(6)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .card()
                }
            }
        }
    }

    private func guideRow(_ guide: Guide) -> some View {
        ListRow(title: guide.title) { navigator.open(ObjectRef(.systems, "guide", guide.path, title: guide.title)) }.help(guide.path)
    }

    // MARK: Changed here

    @ViewBuilder private var changed: some View {
        let modules = systems.changedModules()
        let presets = !systems.active.isEmpty || shipped != systems.active
        if presets || !modules.isEmpty {
            SectionTitle(title: "Project overrides", note: "\(modules.count + (presets ? 1 : 0))").padding(.horizontal, -8)
            FlowLayout(spacing: 8) {
                if presets {
                    LinkChip(text: "Presets", note: systems.active.isEmpty ? "none" : "\(systems.active.count)", tint: Theme.gold) { navigator.open(.stack) }
                        .help("Preset application order and override conflicts.")
                }
                ForEach(modules) { entry in
                    LinkChip(text: entry.module.name, note: "\(entry.count)", tint: Theme.gold) {
                        navigator.open(ObjectRef(.systems, "module", entry.module.path, title: entry.module.name))
                    }
                    .help(entry.count == 1 ? "1 project override" : "\(entry.count) project overrides")
                }
            }
        }
    }
}

/// One domain on the front page: its name, how many subsystems it holds, and how far the game and Studio
/// reach into it. Pressing it opens the domain.
private struct DomainTile: View {
    let group: SystemsStore.Group
    /// Its marks, once the atlas has been read. The game's own domains, which the engine index does not list,
    /// have none.
    let coverage: SystemCoverage?
    let action: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: action) {
            VStack(alignment: .leading, spacing: 8) {
                Text(group.name).font(Theme.display(17)).foregroundStyle(Theme.ink).lineLimit(1)
                HStack(alignment: .center, spacing: 8) {
                    Text("\(group.count)").font(Theme.display(26)).foregroundStyle(Theme.text).monospacedDigit().help(counted)
                    Spacer(minLength: 0)
                    if let coverage { CoverageMarks(coverage: coverage) }
                }
            }
            .padding(12)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(RoundedRectangle(cornerRadius: Theme.cardRadius, style: .continuous).fill(hovering ? Theme.hover : Theme.raised))
            .overlay(RoundedRectangle(cornerRadius: Theme.cardRadius, style: .continuous).strokeBorder(Theme.raisedEdge, lineWidth: 1))
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
        .accessibilityLabel(group.name)
    }

    /// What the number counts: the modules the tree holds, and how many of them the engine index lists.
    private var counted: String {
        var said = group.count == 1 ? "1 module" : "\(group.count) modules"
        if group.areas.count > 1 { said += " in \(group.areas.count) parts" }
        if let coverage { said += ". The engine index lists \(coverage.count) as subsystems" }
        return said
    }
}

/// Six small marks that say how far a set of subsystems is reached: by the game, by a bench lab, by a binding that
/// runs it on its page, by a stage, by a guide and by tests. One that is lit holds for at least one of them; the
/// sentence, with how many, is in its tooltip.
struct CoverageMarks: View {
    let coverage: SystemCoverage

    var body: some View {
        HStack(spacing: 6) {
            mark("gamecontroller.fill", coverage.inGame, several: "included by the game", alone: "The game includes it", never: "The game includes none of it")
            mark("flask.fill", coverage.labs, several: "run by a bench lab", alone: "A bench lab runs it", never: "No bench lab runs it")
            mark(BindingMark.symbol, coverage.bound, several: "run on their page", alone: "It runs on its page", never: "None of it runs on its page")
            mark("theatermasks.fill", coverage.staged, several: "bound by a stage system", alone: "A stage system binds it", never: "No stage system binds it")
            mark("book.fill", coverage.guides, several: "named in a guide", alone: "A guide names it", never: "No guide names it")
            mark("checkmark.seal.fill", coverage.tests, several: "covered by a test", alone: "A test covers it", never: "No test covers it")
        }
    }

    /// One mark: lit when the count is not nothing, and saying how many of the subsystems it holds for.
    private func mark(_ symbol: String, _ count: Int, several: String, alone: String, never: String) -> some View {
        let says = count == 0 ? never : coverage.count == 1 ? alone : "\(count) of \(coverage.count) " + several
        return Image(systemName: symbol).font(.system(size: 10, weight: .semibold)).foregroundStyle(count > 0 ? Theme.text : Color.white.opacity(0.14))
            .frame(width: 15, height: 15).contentShape(Rectangle()).help(says).accessibilityLabel(says)
    }
}

/// A lab on the front page. Pressing it opens the lab.
private struct LabCard: View {
    let lab: BenchLab
    let running: Bool
    let action: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: action) {
            HStack(spacing: 10) {
                Image(systemName: "flask.fill").font(.system(size: 15)).foregroundStyle(running ? Theme.gold : Theme.muted)
                VStack(alignment: .leading, spacing: 2) {
                    Text(lab.title).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                    Text(lab.category).font(Theme.label(11)).foregroundStyle(Theme.muted).lineLimit(1)
                }
            }
            .fixedSize()
            .padding(.horizontal, 12)
            .frame(height: 50)
            .background(RoundedRectangle(cornerRadius: Theme.cardRadius, style: .continuous).fill(hovering ? Theme.hover : Theme.raised))
            .overlay(RoundedRectangle(cornerRadius: Theme.cardRadius, style: .continuous).strokeBorder(Theme.raisedEdge, lineWidth: 1))
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
        .help("Runs " + lab.summary)
    }
}

/// A chip that is pressed: it goes to what it names, or brings it up in place.
struct LinkChip: View {
    let text: String
    /// A count or a word said quietly after the name.
    var note = ""
    var tint: Color? = nil
    /// Whether it leads away from the page, which an arrow says.
    var leaves = true
    let action: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: action) {
            HStack(spacing: 6) {
                Text(text).font(Theme.label(12, .bold)).lineLimit(1)
                if !note.isEmpty { Text(note).font(Theme.label(11)).monospacedDigit().opacity(0.75) }
                if leaves { Image(systemName: "arrow.up.right").font(.system(size: 8, weight: .bold)).opacity(0.75) }
            }
            .fixedSize()
            .foregroundStyle(tint ?? Theme.text)
            .padding(.horizontal, 10)
            .padding(.vertical, 3)
            .background(Capsule().fill((tint ?? Color.white).opacity(hovering ? 0.24 : tint == nil ? 0.08 : 0.14)))
            .contentShape(Capsule())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
    }
}
