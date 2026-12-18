import OrraKit
import SwiftUI

/// The scene while no game runs: the city with the places a session can start at, the day it starts in, and what
/// there is to do about the game. A click on the map says where, a drag along the day says when.
struct StartPage: View {
    let studio: Studio
    private let navigator: StudioNavigator
    @Environment(PaneSizes.self) private var kept: PaneSizes?
    @State private var own = PaneSizes()

    init(studio: Studio) {
        self.studio = studio
        navigator = studio.navigator
    }

    var body: some View {
        HStack(alignment: .top, spacing: Theme.gap) {
            StartPanel(studio: studio, runs: studio.runs, game: studio.game)
                .resizableWidth(kept ?? own, "start", usual: 372, range: 320...560, edge: .trailing)
            EditorSurface { MapPage(studio: studio, store: studio.city, game: studio.game, navigator: navigator) }
        }
    }
}

/// The state of the game in a word or two, what to do about it, and how the next session starts.
private struct StartPanel: View {
    let studio: Studio
    let runs: RunsModel
    let game: StudioModel
    @State private var unfolded = false

    private var headline: String {
        if let session = runs.activeLaunch { return session.state == .queued ? "Queued" : "Starting" }
        if let build = runs.activeBuild { return build.state == .queued ? "Queued" : "Building" }
        if runs.built == nil { return "Not built" }
        return runs.outOfDate ? "Out of date" : "Ready"
    }

    private var line: String {
        if runs.activeLaunch?.state == .queued || runs.activeBuild?.state == .queued {
            return runs.waiting > 0 ? "\(runs.waiting) queued ahead" : "Next in queue"
        }
        if runs.activeLaunch != nil || runs.activeBuild != nil { return "" }
        return runs.built.map { "Built " + $0.formatted(.relative(presentation: .named)) } ?? ""
    }

    private var place: Place? { runs.options.site.flatMap { site in game.places.first { $0.id == site } } }

    var body: some View {
        EditorSurface {
            ScrollView {
                VStack(alignment: .leading, spacing: 16) {
                    VStack(alignment: .leading, spacing: 2) {
                        Text(headline).font(Theme.display(56)).foregroundStyle(Theme.ink).lineLimit(1).minimumScaleFactor(0.5)
                            .help(runs.outOfDate ? runs.staleWhy : "")
                        if !line.isEmpty { Text(line).font(Theme.label(14)).foregroundStyle(Theme.muted) }
                    }
                    FlowLayout(spacing: 8) {
                        LaunchButton(studio: studio)
                        if let build = runs.activeBuild {
                            PillButton(symbol: "xmark", title: "Cancel build", tint: Theme.red) { runs.cancel(build) }
                        } else if runs.activeLaunch == nil {
                            PillButton(symbol: "hammer.fill", title: "Build") { runs.build() }
                        }
                    }
                    VStack(alignment: .leading, spacing: 10) {
                        Segments(options: [(true, "Review"), (false, "Campaign")], selection: runs.options.review) { runs.play(review: $0) }
                            .help("A review session starts anywhere, at any hour, and saves nothing. A campaign goes on from where it was saved.")
                        row("Start") {
                            if runs.options.review {
                                Text(place?.name ?? runs.options.site.map { "Place \($0)" } ?? "Default").font(Theme.label(13, .bold)).foregroundStyle(place == nil ? Theme.text : Theme.gold).lineLimit(1)
                                if runs.options.site != nil { clear("Start at the default place") { runs.start(at: nil) } }
                            } else {
                                Text("last checkpoint").font(Theme.label(13)).foregroundStyle(Theme.muted)
                            }
                        }
                        .help(!runs.options.review ? "" : game.places.isEmpty ? "The game lists its places here once it has run" : "Click a place on the map to start there")
                        if runs.options.review {
                            row("Time") {
                                Text(CityClock.text(Double(runs.options.climate ?? 0))).font(Theme.mono(13)).foregroundStyle(runs.options.climate == nil ? Theme.text : Theme.gold)
                                if runs.options.climate != nil { clear("Start at the beginning of the day") { runs.start(atSeconds: 0) } }
                            }
                            .help("Drag along the day under the map to start at another hour")
                        }
                    }
                    .padding(14)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .card()
                    VStack(alignment: .leading, spacing: 4) {
                        FoldTitle(title: "Options", note: runs.options.set > 0 ? "\(runs.options.set) set" : "", open: unfolded) { unfolded.toggle() }.padding(.horizontal, -8)
                        if unfolded { LaunchOptionRows(runs: runs) }
                    }
                    VStack(alignment: .leading, spacing: 2) {
                        SectionTitle(title: "Views").padding(.horizontal, -8)
                        ForEach(StudioNavigator.scenePages.filter { $0.ref.kind != "map" }, id: \.ref.id) { page in
                            ListRow(title: page.ref.title, note: page.note, mark: Theme.gold, symbol: page.symbol) { studio.navigator.open(page.ref) }
                        }
                    }
                }
                .padding(20)
            }
            .scrollIndicators(.never)
        }
    }

    private func row<Content: View>(_ label: String, @ViewBuilder content: () -> Content) -> some View {
        HStack(spacing: 8) {
            Text(label).font(Theme.label(13)).foregroundStyle(Theme.text)
            Spacer(minLength: 8)
            content()
        }
        .frame(minHeight: 24)
    }

    private func clear(_ help: String, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Image(systemName: "xmark").font(.system(size: 9, weight: .bold)).foregroundStyle(Theme.muted).frame(width: 22, height: 22).contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .help(help)
        .accessibilityLabel(help)
    }
}

/// Starts the game from wherever a person is, and calls it off again while it waits or starts.
struct LaunchButton: View {
    let studio: Studio

    var body: some View {
        if let session = studio.runs.activeLaunch {
            PillButton(symbol: "xmark", title: session.state == .queued ? "Cancel launch" : "Starting…", tint: Theme.red) { studio.runs.cancel(session) }
                .help("Cancel the launch")
        } else {
            PillButton(symbol: "play.fill", title: "Launch", prominent: true) { studio.launch() }
                .help("Build what changed, verify it, and launch the game")
        }
    }
}

/// What a page of the running game shows while none runs: what would be here, and the way to start one.
struct OfflineNote: View {
    let studio: Studio
    let symbol: String
    let text: String

    var body: some View {
        VStack(spacing: 14) {
            Image(systemName: symbol).font(.system(size: 30, weight: .light)).foregroundStyle(Theme.muted)
            Text(text).font(Theme.label(14)).foregroundStyle(Theme.muted)
            LaunchButton(studio: studio)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}

/// How the picture of the next session is made. Each row is one of the game's launch flags.
private struct LaunchOptionRows: View {
    let runs: RunsModel

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            row("Width") {
                Segments(options: [(nil, "Auto"), (1280, "1280"), (1920, "1920"), (2560, "2560"), (3840, "3840")], selection: runs.options.width) { pick(\.width, $0) }
            }
            row("Samples") {
                Segments(options: [(Int?.none, "Auto")] + LaunchOptions.sampleCounts.map { (Optional($0), String($0)) }, selection: runs.options.samples) { pick(\.samples, $0) }
            }
            row("Rays") {
                ChoiceField(options: ["configured"] + LaunchOptions.rayModes, selected: runs.options.rays ?? "configured", titles: [:]) { pick(\.rays, $0 == "configured" ? nil : $0) }
            }
            row("Lighting") {
                ChoiceField(options: ["configured"] + LaunchOptions.lightingModes, selected: runs.options.lighting ?? "configured", titles: [:]) { pick(\.lighting, $0 == "configured" ? nil : $0) }
            }
            if runs.options.review, !runs.views.isEmpty {
                row("Inspect") {
                    ChoiceField(options: ["off"] + runs.views, selected: runs.options.inspect ?? "off", titles: Dictionary(runs.views.map { ($0, Property.name($0).label) }, uniquingKeysWith: { first, _ in first })) {
                        pick(\.inspect, $0 == "off" ? nil : $0)
                    }
                    .help("Launch with a diagnostic view of the picture on")
                }
            }
            row("Panels") {
                Segments(options: [(true, "Studio"), (false, "Game only")], selection: runs.options.studio) { pick(\.studio, $0) }
            }
        }
    }

    private func pick<Value>(_ option: WritableKeyPath<LaunchOptions, Value>, _ value: Value) {
        runs.options[keyPath: option] = value
        runs.remember()
    }

    private func row<Content: View>(_ label: String, @ViewBuilder content: () -> Content) -> some View {
        HStack(spacing: 12) {
            Text(label).font(Theme.label(12)).foregroundStyle(Theme.text).frame(width: 56, alignment: .leading)
            content()
            Spacer(minLength: 0)
        }
    }
}

extension LaunchOptions {
    /// How many of the options that stay folded away differ from what the game does by itself.
    var set: Int { [width != nil, samples != nil, rays != nil, lighting != nil, inspect != nil, !studio].filter { $0 }.count }
}

extension Studio {
    /// Starts a session, with its log a step back in the history, and shows the scene it will appear in.
    func launch() {
        guard let job = runs.launch() else { return }
        navigator.open(ObjectRef(.runs, "job", job.id, title: job.title))
        navigator.show(.scene)
    }
}
