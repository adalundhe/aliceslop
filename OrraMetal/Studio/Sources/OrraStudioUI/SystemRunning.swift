import OrraKit
import SwiftUI

extension Studio {
    /// The systems of the running game that publish for a page's subject: those named after the domain, the
    /// part, or the module itself.
    func owners(for subject: SystemSubject) -> [LiveOwner] {
        switch subject {
        case .domain(let group): return owners(for: group)
        case .part(let area, _): return owners(for: area)
        case .module(let module, _): return game.owners.filter { $0.name.lowercased() == module.name.lowercased() }
        }
    }
}

/// A system at work, on its own page and not a link away: the bench lab that runs it, the binding that runs it by
/// itself, what the running game publishes for it, and the kinds of thing it adds to a stage. Whichever there is.
struct SystemRunning: View {
    let studio: Studio
    let subject: SystemSubject
    let parts: SystemPageParts
    let labs: [BenchLab]
    /// The bindings that run a module of the subject by itself, and the preset picked out on the page, which a
    /// binding tries when it changes that module's settings.
    var bindings: [SystemBinding] = []
    var picked: String?
    let owners: [LiveOwner]
    /// The kinds of thing the subject adds to a stage, and the stage systems that bind it.
    let kinds: [StageKind]
    let stageSystems: [String]
    /// The lab on the page, of several that run parts of the subject. The first until another is asked for.
    @State private var chosen: String?
    /// The room this part of the page has, which a person changes by the bar under it. A lab draws as large as
    /// that allows, so dragging the bar down makes the thing itself larger.
    @State private var room = CGSize(width: 700, height: 340)

    var body: some View {
        ScrollView { content.frame(maxWidth: .infinity, alignment: .leading) }
            .scrollIndicators(.never)
            .onGeometryChange(for: CGSize.self) { $0.size } action: { room = $0 }
    }

    /// Whether the page is one module's own, whose name the page already has.
    private var own: Bool {
        if case .module = subject { return true }
        return false
    }

    private var content: some View {
        let game = studio.game
        return VStack(alignment: .leading, spacing: 10) {
            if let lab = labs.first(where: { $0.owner == chosen }) ?? labs.first {
                RunningLab(lab: lab, others: labs.filter { $0.owner != lab.owner }, bench: studio.bench, room: room) { chosen = $0.owner }.id(lab.owner)
            }
            if parts.running.contains(.binding) {
                RunningBinding(studio: studio, bindings: bindings, named: !own, picked: picked, room: room)
            }
            if parts.running.contains(.live) {
                // How the frame's time is spent belongs to the whole domain that measures it.
                if case .domain = subject, owners.contains(where: { $0.name == "frame" || $0.name == "profiler" }) { PerformanceCard(game: game) }
                ForEach(owners) { owner in
                    // One that only answers when it is told about what has nothing to show here.
                    if !owner.reads.isEmpty || owner.setter != nil || StudioNavigator.page(for: owner.name) != nil {
                        LiveCard(studio: studio, owner: owner, game: game, navigator: studio.navigator)
                    }
                    ForEach(owner.reads) { read in
                        AnswerDrawings(answer: game.reading(read.name))
                        AnswerCharts(answer: game.reading(read.name))
                    }
                    // Whatever the system lists, as a table.
                    ForEach(owner.actions.filter(LiveTable.fits)) { method in LiveTable(studio: studio, game: game, method: method, siblings: owner.actions) }
                }
            }
            if parts.running.contains(.stopped) {
                HStack(spacing: 8) {
                    Circle().fill(Theme.muted.opacity(0.6)).frame(width: 8, height: 8)
                    Text(owners.filter { SystemPageParts.shows($0) }.map(\.title).joined(separator: ", ")).font(Theme.label(14, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                    Chip(text: "offline")
                    Spacer(minLength: 0)
                }
                .padding(12)
                .card()
                .help("The game publishes this while it runs, and it is not running")
            }
            if parts.running.contains(.stage) { staged }
        }
    }

    /// The stage systems that perform the subject, the kinds of thing it adds to a stage, and the way there.
    private var staged: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 8) {
                Image(systemName: Editor.stage.symbol).font(.system(size: 14)).foregroundStyle(Theme.gold)
                Text("On a stage").font(Theme.label(14, .bold)).foregroundStyle(Theme.ink)
                ForEach(stageSystems, id: \.self) { name in
                    Chip(text: Property.name(name).label).help("The stage system that binds it")
                }
                Spacer(minLength: 0)
                PillButton(symbol: Editor.stage.symbol, title: Editor.stage.title) { studio.navigator.show(.stage) }
            }
            if !kinds.isEmpty {
                FlowLayout(spacing: 6) {
                    ForEach(kinds) { kind in
                        HStack(spacing: 6) {
                            Image(systemName: StageWords.symbol(sort: kind.sort)).font(.system(size: 11, weight: .semibold)).foregroundStyle(StageScene.tint(tone: kind.tone))
                            Text(StageWords.name(kind.role)).font(Theme.label(12)).foregroundStyle(Theme.text).lineLimit(1)
                        }
                        .fixedSize()
                        .padding(.horizontal, 10)
                        .padding(.vertical, 3)
                        .background(Capsule().fill(Color.white.opacity(0.08)))
                        .help("A kind of thing it adds to a stage: " + (kind.type.isEmpty ? kind.kind : kind.kind + ", the engine's " + kind.type))
                    }
                }
            }
        }
        .padding(12)
        .frame(maxWidth: .infinity, alignment: .leading)
        .card()
    }
}

/// A lab on a system's page: its canvas, its read-outs and what it can be made to do, with its settings beside
/// them. It is a view of its own because a lab that moves answers many times a second, and nothing else on the
/// page changes with it.
private struct RunningLab: View {
    let lab: BenchLab
    /// The other labs that run parts of the same subject, each brought up in place of this one.
    let others: [BenchLab]
    let bench: BenchStore
    let room: CGSize
    let choose: (BenchLab) -> Void

    var body: some View {
        let settings = bench.settings(of: lab.owner)
        // Beside each other where there is room for both, and otherwise one under the other.
        let wide = room.width >= 600
        let row = wide ? AnyLayout(HStackLayout(alignment: .top, spacing: 12)) : AnyLayout(VStackLayout(alignment: .leading, spacing: 12))
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 8) {
                Image(systemName: "flask.fill").font(.system(size: 14)).foregroundStyle(Theme.gold)
                Text(lab.title).font(Theme.label(14, .bold)).foregroundStyle(Theme.ink).lineLimit(1).help("Runs " + lab.summary)
                if bench.state == .on { Chip(text: "running", tint: Theme.green, dot: true) }
                ForEach(others) { other in
                    LinkChip(text: other.title, leaves: false) { choose(other) }.help("Runs " + other.summary)
                }
                Spacer(minLength: 0)
                LabButtons(owner: lab.owner, bench: bench)
            }
            row {
                // What it draws is as high as what is left of the room under the line with its name.
                LabBench(owner: lab.owner, bench: bench, canvas: min(max(room.height - 54, 200), 720)).frame(maxWidth: .infinity, alignment: .leading)
                if !settings.isEmpty {
                    PropertyGrid(properties: settings, change: { property, value in bench.set(lab.owner, property.id, value) })
                        .padding(12)
                        .card()
                        .frame(width: wide ? 290 : nil)
                }
            }
        }
    }
}

/// What the running game publishes for a system, with the fields it lets be changed.
struct LiveCard: View {
    let studio: Studio
    let owner: LiveOwner
    let game: StudioModel
    let navigator: StudioNavigator

    var body: some View {
        let found = studio.inspect(owner: owner)
        // What can be set comes first; a system with a great many read-outs shows its first few here.
        let shown = found.properties.filter(\.editable) + found.properties.filter { !$0.editable }.prefix(8)
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 8) {
                Circle().fill(game.connected ? Theme.green : Theme.muted).frame(width: 8, height: 8)
                Text(owner.title).font(Theme.label(14, .bold)).foregroundStyle(Theme.ink)
                Text(owner.name + ".*").font(Theme.mono(11)).foregroundStyle(Theme.muted)
                Spacer(minLength: 0)
                // A system with a page of its own in the scene is better looked at there.
                if let page = StudioNavigator.page(for: owner.name) {
                    PillButton(symbol: page.symbol, title: page.ref.title) { navigator.open(page.ref) }
                }
                PillButton(symbol: "arrow.up.right", title: "Inspect") {
                    navigator.open(ObjectRef(.scene, "live", owner.name, title: owner.title))
                }
            }
            if game.connected, !shown.isEmpty {
                PropertyGrid(
                    properties: shown.map { property in
                        var flat = property
                        flat.group = ""
                        return flat
                    }, change: found.change, follow: { navigator.open($0) })
            }
        }
        .padding(12)
        .card()
    }
}
