import OrraKit
import SwiftUI

// The parts of a running session that have controls of their own: recording it, hearing it, what a
// picture's colours mean, and what a relaunch would change.

/// Starts and stops a recording, as the R key does. When it stops, the game writes the movie and
/// answers nothing until it is done, which this says.
struct RecordButton: View {
    let studio: Studio
    let game: StudioModel
    @State private var take = JSON.null
    @State private var writing = false

    private var recording: Bool { take["recording"].boolValue == true }

    var body: some View {
        if game.methods.contains(where: { $0.name == "take.start" }), take["allowed"].boolValue == true || recording || writing {
            HStack(spacing: 8) {
                RoundButton(symbol: recording ? "stop.circle.fill" : "record.circle", label: recording ? "Stop recording & export" : "Record", tint: Theme.red) {
                    if recording { stop() } else { start() }
                }
                .disabled(writing)
                if recording {
                    Text("\(Property.trimmed(take["seconds"].doubleValue ?? 0)) s").font(Theme.mono(12)).foregroundStyle(Theme.red).monospacedDigit()
                        .help("Auto-stops after \(take["limitSeconds"].intValue ?? 0) s.")
                } else if writing {
                    Text("Encoding movie…").font(Theme.label(12)).foregroundStyle(Theme.muted)
                }
            }
            .task(id: recording) {
                while recording, !Task.isCancelled {
                    try? await Task.sleep(for: .milliseconds(250))
                    if let told = try? await game.ask("take.status") { take = told }
                }
            }
        } else {
            // Asked once the game has said what it can do.
            Color.clear.frame(width: 0, height: 0)
                .task(id: game.methods.count) {
                    if game.methods.contains(where: { $0.name == "take.status" }), let told = try? await game.ask("take.status") { take = told }
                }
        }
    }

    private func start() {
        Task {
            do { take = try await game.ask("take.start") } catch { game.say((error as? RemoteError)?.message ?? "\(error)", .bad) }
        }
    }

    private func stop() {
        Task {
            do {
                let told = try await game.ask("take.stop")
                take = told
                writing = true
                let movie = told["movie"].stringValue ?? ""
                // The calls made meanwhile wait, so this comes back when the movie is there.
                for _ in 0..<600 {
                    try? await Task.sleep(for: .seconds(1))
                    if let now = try? await game.ask("take.status") {
                        take = now
                        if now["written"].boolValue == true { break }
                    }
                    if !game.connected { break }
                }
                writing = false
                guard !movie.isEmpty else { return }
                // Films are known by their place in the repository.
                let root = studio.workspace.path("")
                let path = movie.hasPrefix(root) ? String(movie.dropFirst(root.count).drop { $0 == "/" }) : movie
                studio.films.load(from: studio.workspace, force: true)
                studio.navigator.open(ObjectRef(.runs, "film", path, title: ((path as NSString).lastPathComponent as NSString).deletingPathExtension))
            } catch {
                writing = false
                game.say((error as? RemoteError)?.message ?? "\(error)", .bad)
            }
        }
    }
}

/// Turns the sound of a review session on and off. One that is played normally always has it.
struct SoundButton: View {
    let game: StudioModel
    @State private var sound = JSON.null
    @State private var asked = false

    var body: some View {
        Group {
            if sound["editable"].boolValue == true {
                let on = sound["on"].boolValue == true, opening = !on && (asked || sound["opening"].boolValue == true)
                RoundButton(symbol: on || opening ? "speaker.wave.2.fill" : "speaker.slash.fill", label: on || opening ? "Mute audio" : "Enable audio") {
                    asked = !(on || opening)
                    Task {
                        do { sound = try await game.ask("audio.set", ["on": .bool(!(on || opening))]) } catch { game.say((error as? RemoteError)?.message ?? "\(error)", .bad) }
                        asked = false
                    }
                }
                // A device that sleeps takes its time. Until it is open the button is pale.
                .opacity(opening ? 0.55 : 1)
                .help(opening ? "Initializing audio output…" : "")
                .task(id: opening) {
                    while opening, !Task.isCancelled {
                        try? await Task.sleep(for: .seconds(1))
                        if !asked, let told = try? await game.ask("audio.get") { sound = told }
                    }
                }
            } else {
                Color.clear.frame(width: 0, height: 0)
            }
        }
        .task(id: game.methods.count) {
            if game.methods.contains(where: { $0.name == "audio.set" }), let told = try? await game.ask("audio.get") { sound = told }
        }
    }
}

/// What the colours mean, while the picture shows one of the renderer's own views and not the game.
struct ViewCaption: View {
    let game: StudioModel
    @State private var legends: [String: String] = [:]

    var body: some View {
        let view = game.picture["view"].stringValue ?? "beauty"
        Group {
            if view != "beauty" {
                HStack(spacing: 8) {
                    Text(Property.name(view.replacingOccurrences(of: "-", with: "_")).label).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
                    if let legend = legends[view] { Text(legend).font(Theme.label(12)).foregroundStyle(Theme.text).lineLimit(2) }
                }
                .padding(.horizontal, 14).padding(.vertical, 8)
                .glass(radius: 14, strength: 0.7)
            } else {
                Color.clear.frame(width: 0, height: 0)
            }
        }
        .task(id: game.methods.count) {
            guard legends.isEmpty, game.methods.contains(where: { $0.name == "render.views" }), let told = try? await game.ask("render.views") else { return }
            for entry in told["views"].arrayValue ?? [] {
                if let name = entry["view"].stringValue { legends[name] = entry["colours"].stringValue }
            }
        }
    }
}

/// Whether the settings on disk would start the game, and what starting it again would change. The
/// running game reads them the way a launch does, so what it says is what a launch would find.
struct RelaunchNotice: View {
    let studio: Studio
    let game: StudioModel
    let systems: SystemsStore
    let navigator: StudioNavigator
    @State private var found = JSON.null

    var body: some View {
        let problems = found["problems"].arrayValue ?? []
        let changed = (found["changed"].arrayValue ?? []).compactMap(\.stringValue)
        VStack(spacing: 0) {
            if let first = problems.first {
                bar(symbol: "exclamationmark.octagon.fill", tint: Theme.red, title: "Config validation error (launch blocked)", detail: line(first) + (problems.count > 1 ? "  +\(problems.count - 1) more" : "")) {
                    if let target = module(of: first) { PillButton(symbol: "arrow.right", title: "Show") { navigator.open(target) } }
                }
            } else if !changed.isEmpty {
                bar(symbol: "arrow.triangle.2.circlepath", tint: Theme.gold, title: changed.count == 1 ? "1 module modified since launch" : "\(changed.count) modules modified since launch", detail: changed.map { $0.split(separator: "/").last.map(String.init) ?? $0 }.joined(separator: ", ")) {
                    if studio.host == .app {
                        PillButton(symbol: "play.fill", title: "Relaunch", prominent: true) { studio.relaunch() }.help("Stop current session and relaunch.")
                    }
                }
            }
        }
        .animation(.snappy(duration: 0.2), value: changed.count + problems.count)
        .task(id: "\(game.about["pid"].intValue ?? 0)/\(systems.revision)/\(game.methods.count)") {
            guard game.connected, game.methods.contains(where: { $0.name == "config.check" }) else {
                found = .null
                return
            }
            // A drag writes many times, and only where it ends matters.
            try? await Task.sleep(for: .milliseconds(700))
            guard !Task.isCancelled, let told = try? await game.ask("config.check", ["scope": "loaded"]) else { return }
            found = told
        }
    }

    private func line(_ problem: JSON) -> String {
        let file = (problem["file"].stringValue as NSString?)?.lastPathComponent
        let place = [file, problem["line"].intValue.map { "line \($0)" }].compactMap { $0 }.joined(separator: ", ")
        return [problem["key"].stringValue ?? "", problem["message"].stringValue ?? "", place].filter { !$0.isEmpty }.joined(separator: " · ")
    }

    /// The module a problem's file belongs to, when it names one.
    private func module(of problem: JSON) -> ObjectRef? {
        guard let file = problem["file"].stringValue else { return nil }
        let name = (file as NSString).lastPathComponent
        return systems.modules.first { ($0.config.map { ($0 as NSString).lastPathComponent }) == name }.map { ObjectRef(.systems, "module", $0.path, title: $0.name) }
    }

    private func bar<Trailing: View>(symbol: String, tint: Color, title: String, detail: String, @ViewBuilder trailing: () -> Trailing) -> some View {
        HStack(spacing: 10) {
            Image(systemName: symbol).foregroundStyle(tint)
            Text(title).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).fixedSize()
            Text(detail).font(Theme.label(12)).foregroundStyle(Theme.text).lineLimit(1).help(detail)
            Spacer(minLength: 0)
            trailing()
        }
        .padding(.horizontal, 14).padding(.vertical, 8)
        .background(tint.opacity(0.12))
        .overlay(alignment: .bottom) { Rectangle().fill(tint.opacity(0.35)).frame(height: 1) }
    }
}

extension Studio {
    /// Ends the session and starts the next one with the same options.
    func relaunch() {
        game.quit()
        Task { @MainActor in
            // The session leaves its socket and its place in the queue a moment after it is told to end.
            for _ in 0..<120 where game.connected || runs.activeLaunch != nil { try? await Task.sleep(for: .milliseconds(500)) }
            guard !game.connected, runs.activeLaunch == nil else {
                game.say("Previous session did not exit; relaunch cancelled.", .bad)
                return
            }
            _ = runs.launch()
        }
    }
}

/// How hard each muscle group works, left and right from the middle, the hardest first.
struct MuscleCard: View {
    let game: StudioModel
    @State private var groups: [JSON] = []
    @State private var region = "all"

    var body: some View {
        if game.methods.contains(where: { $0.name == "player.muscles" }) {
            VStack(alignment: .leading, spacing: 8) {
                HStack {
                    Text("Muscles").font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
                    Spacer(minLength: 0)
                    Text("left · right").font(Theme.label(11)).foregroundStyle(Theme.muted)
                }
                Segments(options: [("all", "All"), ("leg", "Legs"), ("core", "Core"), ("arm", "Arms")], selection: region) { region = $0 }
                ForEach(Array(shown.enumerated()), id: \.offset) { _, group in row(group) }
            }
            .padding(14)
            .card()
            .task(id: game.connected) {
                while game.connected, !Task.isCancelled {
                    if let told = try? await game.ask("player.muscles") { groups = told["groups"].arrayValue ?? [] }
                    try? await Task.sleep(for: .milliseconds(200))
                }
            }
        }
    }

    private var shown: [JSON] {
        // The order holds still: a list sorted by what it shows would jump with every step.
        let of = groups.filter { region == "all" || $0["region"].stringValue == region }
        return region == "all" ? Array(of.sorted { peak($0) > peak($1) }.prefix(12)) : of
    }

    private func pair(_ group: JSON, _ key: String) -> (Double, Double) {
        let both = (group[key].arrayValue ?? []).compactMap(\.doubleValue)
        return both.count == 2 ? (both[0], both[1]) : (0, 0)
    }

    private func peak(_ group: JSON) -> Double { max(pair(group, "activation").0, pair(group, "activation").1) }

    private func row(_ group: JSON) -> some View {
        let work = pair(group, "activation"), left = pair(group, "capacity")
        let name = Property.name(group["name"].stringValue ?? "").label
        return HStack(spacing: 8) {
            half(work.0, left.0, .trailing)
            Text(name).font(Theme.label(11)).foregroundStyle(Theme.text).lineLimit(1).frame(width: 112)
            half(work.1, left.1, .leading)
        }
        .frame(height: 16)
        .help("\(name) — Activation L/R: \(Int(work.0 * 100))% / \(Int(work.1 * 100))% · Capacity L/R: \(Int(left.0 * 100))% / \(Int(left.1 * 100))%")
    }

    private func half(_ work: Double, _ left: Double, _ side: Alignment) -> some View {
        GeometryReader { proxy in
            ZStack(alignment: side) {
                Capsule().fill(Color.white.opacity(0.06))
                Capsule().fill(left < 0.5 ? Theme.red : left < 0.8 ? Theme.amber : Color(hex: 0x338CED)).frame(width: max(proxy.size.width * min(work, 1), work > 0.005 ? 3 : 0))
            }
            .frame(maxWidth: .infinity, alignment: side)
        }
        .frame(height: 7)
    }
}
