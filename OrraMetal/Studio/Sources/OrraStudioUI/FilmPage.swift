import AVFoundation
import AppKit
import OrraKit
import SwiftUI

/// The movies the project has made: a wall of them, one at a time frame by frame, or two beside
/// each other in step, with what each was made from. And, found on the same walk through the game's
/// output, what its programs left there for finding a fault with.
@MainActor
@Observable
final class FilmStore {
    private(set) var films: [Film] = []
    private(set) var loaded = false
    /// What the walk found, and what the server's own folder held when it was last looked in.
    private var walked: [DiagnosticFile] = []
    private var kept: [DiagnosticFile] = []
    private(set) var stills: [String: NSImage] = [:]
    private(set) var lengths: [String: Double] = [:]
    /// What made a film, once it has been looked up. A film without a record keeps an empty entry.
    private(set) var records: [String: FilmRecord?] = [:]
    @ObservationIgnored private var asked = Set<String>()
    @ObservationIgnored private var loading = false

    func load(from workspace: Workspace, force: Bool = false) {
        guard !loading, force || !loaded else { return }
        loading = true
        let first = films.isEmpty
        DispatchQueue.global(qos: .userInitiated).async {
            if first {
                // Looking everywhere takes a while. Until then there is what was found last time, or the review folder.
                let known = FilmCatalog.remembered(workspace)
                let early = known.films.isEmpty ? FilmCatalog.scan(workspace, in: FilmCatalog.reviews) : known
                DispatchQueue.main.async { if !self.loaded { self.take(early) } }
            }
            let found = FilmCatalog.scan(workspace)
            DispatchQueue.main.async {
                self.take(found)
                self.loaded = true
                self.loading = false
            }
        }
    }

    /// Takes what a walk found. One that was cut short found nothing to go by, and what was known before stands.
    private func take(_ found: FilmCatalog.Found?) {
        guard let found else { return }
        films = found.films
        walked = found.diagnostics
    }

    /// Repro capsules, crash bundles and traces, newest first.
    var diagnostics: [DiagnosticFile] { (kept + walked).sorted { $0.modified > $1.modified } }

    /// Looks again in the folder the MCP server keeps capsules in, which an agent may add to at any time. The rest of
    /// the output is only walked for the films.
    func look(in workspace: Workspace) {
        DispatchQueue.global(qos: .utility).async {
            let found = DiagnosticFile.kept(in: workspace)
            DispatchQueue.main.async { if found != self.kept { self.kept = found } }
        }
    }

    /// A still from a third of the way in, where something is usually happening.
    func still(of film: Film, in workspace: Workspace) {
        guard stills[film.path] == nil, asked.insert("still/" + film.path).inserted else { return }
        let asset = AVURLAsset(url: URL(fileURLWithPath: workspace.path(film.path)))
        Task { [weak self] in
            guard let duration = try? await asset.load(.duration) else { return }
            let generator = AVAssetImageGenerator(asset: asset)
            generator.appliesPreferredTrackTransform = true
            generator.maximumSize = CGSize(width: 480, height: 480)
            let image = try? await generator.image(at: CMTime(seconds: duration.seconds / 3, preferredTimescale: 600)).image
            guard let self else { return }
            self.lengths[film.path] = duration.seconds
            if let image { self.stills[film.path] = NSImage(cgImage: image, size: .zero) }
        }
    }

    func lookUp(_ film: Film, in workspace: Workspace) {
        guard records[film.path] == nil, asked.insert("record/" + film.path).inserted else { return }
        DispatchQueue.global(qos: .utility).async {
            let found = FilmCatalog.record(of: film, in: workspace)
            DispatchQueue.main.async { self.records[film.path] = .some(found) }
        }
    }
}

/// One or two films played in step.
@MainActor
final class FilmDeck: ObservableObject {
    @Published private(set) var time = 0.0
    @Published private(set) var length = 0.0
    @Published private(set) var frame = 1.0 / 60
    @Published private(set) var playing = false
    @Published var speed = 1.0 { didSet { if playing { run() } } }
    let first = AVPlayer()
    let second = AVPlayer()
    private var paths: (String, String?) = ("", nil)
    private var watch: Any?
    private var end: NSObjectProtocol?

    private var players: [AVPlayer] { paths.1 == nil ? [first] : [first, second] }

    func show(_ path: String, beside other: String?) {
        guard paths != (path, other) else { return }
        pause()
        paths = (path, other)
        for (player, file) in [(first, path as String?), (second, other)] {
            player.actionAtItemEnd = .pause
            player.automaticallyWaitsToMinimizeStalling = false
            player.isMuted = file != path
            player.replaceCurrentItem(with: file.map { AVPlayerItem(url: URL(fileURLWithPath: $0)) })
        }
        time = 0
        if let watch { first.removeTimeObserver(watch) }
        watch = first.addPeriodicTimeObserver(forInterval: CMTime(value: 1, timescale: 30), queue: .main) { [weak self] now in
            MainActor.assumeIsolated { self?.time = now.seconds.isFinite ? now.seconds : 0 }
        }
        if let end { NotificationCenter.default.removeObserver(end) }
        // A short take is watched over and over.
        end = NotificationCenter.default.addObserver(forName: AVPlayerItem.didPlayToEndTimeNotification, object: first.currentItem, queue: .main) { [weak self] _ in
            MainActor.assumeIsolated {
                guard let self, self.playing else { return }
                self.seek(0) { self.run() }
            }
        }
        guard let asset = first.currentItem?.asset else { return }
        Task { [weak self] in
            let duration = try? await asset.load(.duration)
            let rate = try? await asset.loadTracks(withMediaType: .video).first?.load(.nominalFrameRate)
            self?.length = duration?.seconds ?? 0
            self?.frame = rate.flatMap { $0 > 0 ? 1 / Double($0) : nil } ?? 1.0 / 60
        }
    }

    private func run() {
        playing = true
        // Both start on the same tick of the same clock.
        let start = CMTimeAdd(CMClockGetTime(CMClockGetHostTimeClock()), CMTime(value: 1, timescale: 20))
        for player in players { player.setRate(Float(speed), time: .invalid, atHostTime: start) }
    }

    func pause() {
        playing = false
        for player in [first, second] { player.pause() }
    }

    func toggle() {
        if playing { pause() } else if time >= length - frame { seek(0) { self.run() } } else { run() }
    }

    func seek(_ seconds: Double, then: (@MainActor () -> Void)? = nil) {
        let at = min(max(seconds, 0), max(length, seconds))
        let goal = CMTime(seconds: at, preferredTimescale: 60_000)
        var waiting = players.count
        for player in players {
            player.seek(to: goal, toleranceBefore: .zero, toleranceAfter: .zero) { _ in
                DispatchQueue.main.async {
                    waiting -= 1
                    if waiting == 0 { then?() }
                }
            }
        }
        time = at
    }

    func step(_ count: Int) {
        pause()
        seek((time / frame).rounded() * frame + Double(count) * frame)
    }
}

private struct Screen: NSViewRepresentable {
    let player: AVPlayer

    final class View: NSView {
        let layerView = AVPlayerLayer()
        override init(frame: NSRect) {
            super.init(frame: frame)
            wantsLayer = true
            layer = layerView
            layerView.videoGravity = .resizeAspect
        }
        required init?(coder: NSCoder) { nil }
    }

    func makeNSView(context: Context) -> View {
        let view = View(frame: .zero)
        view.layerView.player = player
        return view
    }

    func updateNSView(_ view: View, context: Context) { view.layerView.player = player }
}

// MARK: - Pages

/// Every film, newest first, as a wall of stills.
struct FilmWall: View {
    let studio: Studio
    let store: FilmStore
    let navigator: StudioNavigator
    let filter: String

    var body: some View {
        let shown = store.films.filter { filter.isEmpty || $0.path.localizedCaseInsensitiveContains(filter) }
        if shown.isEmpty {
            EmptyNote(symbol: "film", text: !store.loaded ? "Scanning films…" : filter.isEmpty ? "No films found" : "No matching films")
        } else {
            ScrollView {
                LazyVGrid(columns: [GridItem(.adaptive(minimum: 220), spacing: 12)], spacing: 14) {
                    ForEach(shown) { film in
                        Button {
                            navigator.open(ObjectRef(.runs, "film", film.path, title: film.name))
                        } label: {
                            VStack(alignment: .leading, spacing: 6) {
                                ZStack(alignment: .bottomTrailing) {
                                    if let still = store.stills[film.path] {
                                        Image(nsImage: still).resizable().aspectRatio(contentMode: .fit).frame(maxWidth: .infinity)
                                    } else {
                                        Rectangle().fill(Theme.well)
                                    }
                                    if let length = store.lengths[film.path] {
                                        Text(FilmPage.clock(length)).font(Theme.label(11, .bold)).foregroundStyle(Theme.ink).padding(.horizontal, 6).frame(height: 18)
                                            .background(Capsule().fill(Color.black.opacity(0.65))).padding(6)
                                    }
                                }
                                .frame(height: 124)
                                .frame(maxWidth: .infinity)
                                .background(Color.black)
                                .clipShape(RoundedRectangle(cornerRadius: 10, style: .continuous))
                                Text(film.name).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                                HStack(spacing: 4) {
                                    Text((film.folder as NSString).lastPathComponent).lineLimit(1)
                                    Text("·")
                                    Ago(date: film.modified).lineLimit(1)
                                }
                                .font(Theme.label(11.5)).foregroundStyle(Theme.muted)
                            }
                            .contentShape(Rectangle())
                        }
                        .buttonStyle(.studio)
                        .onAppear { store.still(of: film, in: studio.workspace) }
                    }
                }
            }
            .scrollIndicators(.never)
        }
    }
}

/// One film, or two in step: play, slow down, step a frame at a time.
struct FilmPage: View {
    let studio: Studio
    let film: Film
    let store: FilmStore
    let navigator: StudioNavigator
    @StateObject private var deck = FilmDeck()
    @State private var other: Film?
    @State private var choosing = false
    @State private var query = ""

    static func clock(_ seconds: Double) -> String {
        let whole = Int(seconds)
        return String(format: "%d:%02d", whole / 60, whole % 60)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(alignment: .firstTextBaseline, spacing: 10) {
                Text(film.name).font(Theme.display(24)).foregroundStyle(Theme.ink).lineLimit(1)
                Text(film.folder).font(Theme.mono(11)).foregroundStyle(Theme.muted).lineLimit(1)
                Spacer(minLength: 0)
                PillButton(symbol: other == nil ? "rectangle.split.2x1" : "xmark", title: other == nil ? "Compare" : "Stop comparing") {
                    if other == nil { choosing.toggle() } else { other = nil }
                }
            }
            if choosing {
                WellField(symbol: "magnifyingglass", prompt: "Compare with", text: $query)
                let found = store.films.filter { $0.path != film.path && (query.isEmpty || $0.path.localizedCaseInsensitiveContains(query)) }
                ScrollView {
                    LazyVStack(spacing: 2) {
                        // The ones beside it come first: that is usually the version before.
                        ForEach((found.filter { $0.folder == film.folder } + found.filter { $0.folder != film.folder }).prefix(40)) { candidate in
                            ListRow(title: candidate.name, note: (candidate.folder as NSString).lastPathComponent) {
                                other = candidate
                                choosing = false
                            }
                        }
                    }
                }
                .frame(height: 190)
            }
            HStack(spacing: 8) {
                screen(deck.first, film)
                if let other { screen(deck.second, other) }
            }
            .frame(maxHeight: .infinity)
            HStack(spacing: 10) {
                FilmButton(symbol: deck.playing ? "pause.fill" : "play.fill", help: deck.playing ? "Pause" : "Play") { deck.toggle() }
                FilmButton(symbol: "backward.frame.fill", help: "Previous frame") { deck.step(-1) }
                FilmButton(symbol: "forward.frame.fill", help: "Next frame") { deck.step(1) }
                Scrubber(value: deck.time, length: deck.length) { at in
                    deck.pause()
                    deck.seek(at)
                }
                Text("\(Int((deck.time / deck.frame).rounded()))").font(Theme.mono(12)).foregroundStyle(Theme.ink).monospacedDigit().frame(minWidth: 44, alignment: .trailing)
                    .help("Frame")
                Segments(options: [(0.1, "⅒"), (0.25, "¼"), (0.5, "½"), (1.0, "1×")], selection: deck.speed, compact: true) { deck.speed = $0 }
            }
        }
        .onAppear { show() }
        .onChange(of: film) { other = nil; show() }
        .onChange(of: other) { show() }
        .onDisappear { deck.pause() }
    }

    private func show() {
        deck.show(studio.workspace.path(film.path), beside: other.map { studio.workspace.path($0.path) })
        store.lookUp(film, in: studio.workspace)
    }

    private func screen(_ player: AVPlayer, _ shown: Film) -> some View {
        Screen(player: player)
            .background(Color.black)
            .clipShape(RoundedRectangle(cornerRadius: 12, style: .continuous))
            .overlay(alignment: .topLeading) {
                if other != nil {
                    Text(shown.name).font(Theme.label(11, .bold)).foregroundStyle(Theme.ink).padding(.horizontal, 8).frame(height: 22)
                        .background(Capsule().fill(Color.black.opacity(0.65))).padding(8)
                }
            }
    }
}

struct FilmButton: View {
    let symbol: String
    let help: String
    let action: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: action) {
            Image(systemName: symbol).font(.system(size: 13, weight: .bold)).foregroundStyle(Theme.ink).frame(width: 36, height: 36)
                .background(Circle().fill(Color.white.opacity(hovering ? 0.2 : 0.1)))
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
        .help(help)
    }
}

private struct Scrubber: View {
    let value: Double
    let length: Double
    let seek: (Double) -> Void

    var body: some View {
        GeometryReader { proxy in
            let part = length > 0 ? CGFloat(min(max(value / length, 0), 1)) : 0
            ZStack(alignment: .leading) {
                Capsule().fill(Color.white.opacity(0.14)).frame(height: 5)
                Capsule().fill(Theme.gold).frame(width: max(5, proxy.size.width * part), height: 5)
                Circle().fill(Theme.ink).frame(width: 13, height: 13).offset(x: proxy.size.width * part - 6.5)
            }
            .frame(maxHeight: .infinity)
            .contentShape(Rectangle())
            .gesture(DragGesture(minimumDistance: 0).onChanged { drag in seek(Double(min(max(drag.location.x / max(proxy.size.width, 1), 0), 1)) * length) })
            .slides()
        }
        .frame(height: 24)
    }
}

extension Studio {
    /// What a film was made from: the launch it came out of, the take, and how it was drawn.
    func inspectFilm(_ ref: ObjectRef) -> Inspection? {
        guard let film = films.films.first(where: { $0.path == ref.key }) else { return nil }
        var found = Inspection(kind: "Film", title: film.name, subtitle: film.folder)
        var properties = [
            Property(id: "made", label: "Made", value: .string(film.modified.formatted(date: .abbreviated, time: .shortened)), kind: .readout),
            Property(id: "size", label: "Size", value: JSON(film.bytes), kind: .readout, unit: "bytes"),
        ]
        if let length = films.lengths[film.path] { properties.append(Property(id: "length", label: "Length", value: .string(FilmPage.clock(length)), kind: .readout)) }
        switch films.records[film.path] {
        case .none:
            found.marks = [("verifying provenance", Theme.muted)]
        case .some(.none):
            found.marks = [("unverified", Theme.muted)]
            found.note = "Missing export provenance manifest (external or modified file)."
        case .some(.some(let record)):
            found.marks = [("verified", Theme.green)]
            if let width = record.width, let height = record.height {
                properties.append(Property(id: "picture", label: "Resolution", value: .string("\(width) × \(height)"), kind: .readout))
            }
            if let pictures = record.pictures { properties.append(Property(id: "frames", label: "Frames", value: JSON(pictures), kind: .readout)) }
            if let seconds = record.seconds { properties.append(Property(id: "play", label: "Recorded duration", value: JSON(seconds), kind: .readout, unit: "s")) }
            if !record.rays.isEmpty { properties.append(Property(id: "rays", label: "Rays", value: .string(record.rays), kind: .readout)) }
            for member in record.render {
                properties.append(Property(id: "render." + member.key, label: Property.name(member.key).label, value: member.value, kind: .readout, group: "Render settings"))
            }
            properties.append(Property(id: "options", label: "", value: .string(record.options.joined(separator: " ")), kind: .readout, group: "Launch flags"))
            properties.append(Property(id: "build", label: "Build", value: .string(String(record.build.prefix(12))), kind: .readout, help: record.build, group: "Provenance"))
            properties.append(Property(id: "shot", label: "Shot", value: .string(String(record.shot.prefix(12))), kind: .readout, help: record.shot, group: "Provenance"))
            if let take = record.take { properties.append(Property(id: "take", label: "Take", value: .string(String(take.prefix(12))), kind: .readout, help: take, group: "Provenance")) }
        }
        found.properties = properties
        found.actions = [
            InspectionAction(id: "Show in Finder", symbol: "folder") { [workspace] in
                NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: workspace.path(film.path))])
            }
        ]
        return found
    }
}
