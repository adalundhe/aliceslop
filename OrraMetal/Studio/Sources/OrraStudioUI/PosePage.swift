import AppKit
import OrraKit
import SwiftUI
import UniformTypeIdentifiers
import simd

extension StudioModel {
    /// One call to the running game, awaited.
    func ask(_ method: String, _ params: JSON = .object(JSONObject())) async throws -> JSON {
        try await withCheckedThrowingContinuation { continuation in
            request(method, params) { continuation.resume(with: $0) }
        }
    }
}

/// The character's motion: as it is now, recorded a step at a time, or opened from a file.
@MainActor
@Observable
final class MotionStore {
    /// What to have her do while a sequence is taken.
    struct Cue: Equatable {
        var forward = 0.0
        var side = 0.0
        var sprint = false
        var press = ""
        var isStill: Bool { forward == 0 && side == 0 && press.isEmpty }
    }

    private(set) var saved: [(name: String, path: String, modified: Date)] = []
    /// The sequence being looked at. Nil while the running game is shown as it is.
    private(set) var sequence: MotionSequence?
    private(set) var path: String?
    private(set) var live: MotionSequence?
    /// The soles on the ground, left then right. Empty until the game has tested for it.
    private(set) var planted: [Bool] = []
    private(set) var progress: (done: Int, of: Int)?
    var frame = 0
    var notice = ""
    /// What the sequences opened so far call themselves, by path.
    private(set) var titles: [String: String] = [:]
    @ObservationIgnored private var tracks: [MotionSequence.Track] = []
    @ObservationIgnored private var names: [String] = []
    @ObservationIgnored private var asking = false
    @ObservationIgnored private var stopping = false

    func rescan(_ workspace: Workspace) { saved = MotionCatalog.scan(workspace) }

    func open(_ path: String, in workspace: Workspace) {
        guard path != self.path else { return }
        guard let read = MotionCatalog.read(path.hasPrefix("/") ? path : workspace.path(path)) else {
            notice = "Invalid motion sequence: \((path as NSString).lastPathComponent)"
            return
        }
        sequence = read
        self.path = path
        titles[path] = read.heading
        frame = 0
        notice = ""
    }

    func showLive() {
        sequence = nil
        path = nil
        frame = 0
    }

    // MARK: The running game

    /// The chains to draw, asked for once: they do not change while the game runs.
    private func learn(_ game: StudioModel) async {
        guard tracks.isEmpty, let told = try? await game.ask("player.skeleton", JSON(pairs: ["detail": "hands"])) else { return }
        names = (told["points"].arrayValue ?? []).map { $0["name"].stringValue ?? "" }
        tracks = (told["segments"].arrayValue ?? []).compactMap { segment in
            guard let from = segment["from"].intValue, let to = segment["to"].intValue, names.indices.contains(Int(from)), names.indices.contains(Int(to)) else { return nil }
            let radii = (segment["radiusCm"].arrayValue ?? []).compactMap(\.doubleValue)
            let side = segment["side"].stringValue ?? ""
            return MotionSequence.Track(
                group: side == "left" || side == "right" ? side : "spine", joints: [names[Int(from)], names[Int(to)]], radii: radii.count == 2 ? radii.map { max($0, 0.6) } : [1, 1])
        }
        if !tracks.isEmpty { tracks.append(MotionSequence.Track(group: "prop", joints: ["eye", "gaze"], radii: [0.4, 0.4])) }
    }

    /// The named points of one answer, with her heading along X and the given place as the origin.
    private func place(_ told: JSON, yaw: Double, about root: SIMD3<Double>) -> MotionSequence.Frame {
        func point(_ value: JSON) -> SIMD3<Double>? {
            guard let at = value.arrayValue?.compactMap(\.doubleValue), at.count == 3 else { return nil }
            return SIMD3(at[0], at[1], at[2])
        }
        var out = MotionSequence.Frame()
        for (name, value) in zip(names, told["pointsCm"].arrayValue ?? []) { out[name] = point(value) }
        if let pelvis = point(told["pelvisCm"]) { out["pelvis"] = pelvis }
        if let eye = point(told["focus"]["eyeCm"]), let gaze = point(told["focus"]["gaze"]) ?? point(told["focus"]["facing"]) {
            out["eye"] = eye
            out["gaze"] = eye + gaze * 45
        }
        return MotionSequence.turned(out, by: -yaw, about: SIMD3(root.x, root.y, 0))
    }

    /// How high the ground is under her, from whichever sole is lower. Her own height will not do:
    /// it rises as she climbs.
    private func floor(_ told: JSON) -> Double {
        let under = (told["soles"].arrayValue ?? []).compactMap { sole -> Double? in
            guard let lowest = sole["lowestCm"].arrayValue?.last?.doubleValue, let gap = sole["gapCm"].doubleValue else { return nil }
            return lowest - gap
        }
        return under.min() ?? root(told).at.z
    }

    private func root(_ told: JSON) -> (at: SIMD3<Double>, yaw: Double) {
        let at = (told["positionCm"].arrayValue ?? []).compactMap(\.doubleValue)
        return (at.count == 3 ? SIMD3(at[0], at[1], at[2]) : .zero, told["yawRad"].doubleValue ?? 0)
    }

    private func made(_ title: String, _ source: String, _ fps: Double, _ frames: [MotionSequence.Frame], floor: Double) -> MotionSequence {
        // A point that is missing from any frame would break the chain it is in, so that chain is left out.
        let held = tracks.filter { track in track.joints.allSatisfy { name in frames.allSatisfy { $0[name] != nil } } }
        var out = MotionSequence(title: title, source: source, fps: fps, follow: frames.first?["pelvis"] != nil ? "pelvis" : names.first ?? "", tracks: held, frames: frames)
        out.floor = floor
        return out
    }

    /// Shows her as she is now. Called many times a second while the page is open.
    func look(at game: StudioModel) async {
        guard sequence == nil, progress == nil, !asking, game.connected else { return }
        asking = true
        defer { asking = false }
        await learn(game)
        guard !tracks.isEmpty, let told = try? await game.ask("player.points") else { return }
        let (at, yaw) = root(told)
        live = made("Now", "Running game", 60, [place(told, yaw: yaw, about: at)], floor: floor(told))
        planted = (told["soles"].arrayValue ?? []).compactMap { $0["planted"].boolValue }
    }

    /// Takes a sequence by stepping the simulation, so every sample is exact and evenly spaced
    /// however long the calls take. She is paused before it and left as she was found.
    func record(_ game: StudioModel, seconds: Double, fps: Int, cue: Cue) async {
        guard progress == nil, game.connected else { return }
        await learn(game)
        guard !tracks.isEmpty else {
            notice = "Rebuild game binary first"
            return
        }
        let total = max(1, Int(seconds * Double(fps)))
        let running = !game.paused
        stopping = false
        notice = ""
        progress = (0, total)
        var told: [JSON] = []
        do {
            if running { _ = try await game.ask("sim.pause") }
            told.append(try await game.ask("player.points"))
            if cue.forward != 0 || cue.side != 0 {
                _ = try await game.ask("input.move", JSON(pairs: ["forward": JSON(cue.forward), "side": JSON(cue.side), "sprint": .bool(cue.sprint)]))
            }
            if !cue.press.isEmpty { _ = try await game.ask("input.press", JSON(pairs: ["action": .string(cue.press)])) }
            for step in 1...total where !stopping {
                _ = try await game.ask("sim.step", JSON(pairs: ["ticks": JSON(120 / fps)]))
                told.append(try await game.ask("player.points"))
                progress = (step, total)
            }
        } catch {
            notice = (error as? RemoteError)?.message ?? "\(error)"
        }
        if !cue.isStill { _ = try? await game.ask("input.release") }
        if running { _ = try? await game.ask("sim.resume") }
        progress = nil
        guard told.count > 1 else { return }
        // Her first heading is forward for the whole sequence, so travel and turns stay in it.
        let (start, yaw) = root(told[0])
        let what = cue.isStill ? "Stand" : [cue.forward > 0 ? "Forward" : cue.forward < 0 ? "Back" : "", cue.side > 0 ? "Right" : cue.side < 0 ? "Left" : "", cue.sprint ? "Sprint" : "",
            cue.press.isEmpty ? "" : Property.name(cue.press).label].filter { !$0.isEmpty }.joined(separator: " ")
        sequence = made(what, "Running game, tick \(told[0]["tick"].intValue ?? 0)", Double(fps), told.map { place($0, yaw: yaw, about: start) }, floor: floor(told[0]))
        path = nil
        frame = 0
    }

    func stop() { stopping = true }

    // MARK: Keeping

    func mark(_ frame: Int) {
        guard var held = sequence else { return }
        if held.marks.isEmpty { held.marks = held.shownMarks }
        if let at = held.marks.firstIndex(of: frame) { held.marks.remove(at: at) } else { held.marks = (held.marks + [frame]).sorted() }
        sequence = held
    }

    func save(in workspace: Workspace) {
        guard let sequence else { return }
        do {
            path = try MotionCatalog.save(sequence, in: workspace)
            rescan(workspace)
        } catch {
            notice = "Save failed: \(error.localizedDescription)"
        }
    }

    /// Makes the project's own review page of it: a page that works on any machine, offline.
    func review(in workspace: Workspace) {
        if path == nil { save(in: workspace) }
        guard let path, sequence != nil else { return }
        let name = ((path as NSString).lastPathComponent as NSString).deletingPathExtension
        let out = "Previews/Studio/motion/\(name)-\(Int(Date().timeIntervalSince1970) % 100_000)"
        notice = "Generating offline review page…"
        DispatchQueue.global(qos: .userInitiated).async {
            // Node is usually installed for the person's shell, not for applications.
            func quoted(_ text: String) -> String { "'" + text.replacingOccurrences(of: "'", with: "'\\''") + "'" }
            let script = "mkdir -p Previews/Studio/motion && node Tools/Skills/animation-blocking/scripts/review.mjs \(quoted(path)) \(quoted(out)) --html-only"
            let result = Shell.run("/bin/zsh", ["-lc", script], directory: workspace.path(""), timeout: 120)
            DispatchQueue.main.async {
                let page = ((try? FileManager.default.contentsOfDirectory(atPath: workspace.path(out))) ?? []).first { $0.hasSuffix(".html") }
                if result.succeeded, let page {
                    self.notice = "Saved in \(out)"
                    NSWorkspace.shared.open(URL(fileURLWithPath: workspace.path(out + "/" + page)))
                } else {
                    self.notice = "Review page export failed: " + (result.output.split(separator: "\n").last.map(String.init) ?? "Node.js not found")
                }
            }
        }
    }
}

// MARK: - The page

/// The character as a wireframe from four sides. Live, or a sequence to play, scrub and number.
struct PosePage: View {
    let studio: Studio
    let store: MotionStore
    let game: StudioModel
    let navigator: StudioNavigator
    @State private var following = true
    @State private var onion = false
    @State private var taking = false
    @State private var playing = false
    @State private var cue = MotionStore.Cue()
    @State private var length = 2.0
    @State private var rate = 30

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            header
            if taking, store.sequence == nil { capture }
            if !store.notice.isEmpty { Notable(symbol: "info.circle.fill", tint: Theme.blue, text: store.notice) }
            if let sequence = store.sequence {
                let at = min(store.frame, sequence.frames.count - 1)
                let marks = sequence.shownMarks
                MotionQuad(sequence: sequence, frame: sequence.frames[at], following: following, ghosts: onion ? marks.map { sequence.frames[$0] } : [])
                transport(sequence, at)
                sheet(sequence, marks, at)
            } else if let live = store.live, let now = live.frames.first {
                MotionQuad(sequence: live, frame: now)
            } else {
                if game.connected {
                    EmptyNote(symbol: "figure.walk", text: "Loading skeleton…")
                } else {
                    OfflineNote(studio: studio, symbol: "figure.walk", text: "Launch the game, or open a motion sequence")
                }
            }
        }
        .padding(16)
        .onAppear { store.rescan(studio.workspace); follow() }
        .onChange(of: navigator.current) { follow() }
        .task(id: game.connected) {
            while game.connected, !Task.isCancelled {
                await store.look(at: game)
                try? await Task.sleep(for: .milliseconds(70))
            }
        }
        .task(id: playing) {
            guard playing, let sequence = store.sequence else { return }
            let began = Date()
            let from = store.frame >= sequence.frames.count - 1 ? 0 : store.frame
            while playing, !Task.isCancelled {
                let at = from + Int(Date().timeIntervalSince(began) * sequence.fps)
                // A short move is watched over and over.
                store.frame = at % sequence.frames.count
                try? await Task.sleep(for: .milliseconds(12))
            }
        }
        .dropDestination(for: URL.self) { files, _ in
            guard let file = files.first(where: { $0.pathExtension == "json" }) else { return false }
            store.open(file.path, in: studio.workspace)
            return true
        }
    }

    private func follow() {
        guard let ref = navigator.current, ref.kind == "pose" else { return }
        playing = false
        if ref.key == "live" { store.showLive() } else { store.open(ref.key, in: studio.workspace) }
    }

    private var header: some View {
        HStack(spacing: 10) {
            Text(store.sequence?.heading ?? "Pose").font(Theme.display(26)).foregroundStyle(Theme.ink).lineLimit(1)
            if let sequence = store.sequence {
                Chip(text: String(format: "%.1f s", sequence.seconds)).help("\(sequence.frames.count) frames @ \(Property.trimmed(sequence.fps)) fps · \(sequence.source)")
                if store.path == nil { Chip(text: "not saved", tint: Theme.amber, dot: true) }
            } else if store.live != nil, game.connected {
                Chip(text: "live", tint: Theme.green, dot: true)
                if store.planted.count == 2 {
                    Chip(text: store.planted == [true, true] ? "double support" : store.planted == [false, false] ? "airborne" : store.planted[0] ? "left support" : "right support")
                }
            }
            Spacer(minLength: 0)
            if let progress = store.progress {
                Text("\(progress.done) of \(progress.of)").font(Theme.mono(12)).foregroundStyle(Theme.ink).monospacedDigit()
                PillButton(symbol: "stop.fill", title: "Stop", tint: Theme.red) { store.stop() }
            } else if store.sequence != nil {
                Segments(options: [(true, "Follow"), (false, "Fixed")], selection: following, compact: true) { following = $0 }
                if store.path == nil { PillButton(symbol: "square.and.arrow.down", title: "Save") { store.save(in: studio.workspace) } }
                PillButton(symbol: "doc.richtext", title: "Review page") { store.review(in: studio.workspace) }
                    .help("Export standalone multi-angle HTML review page.")
                if game.connected { PillButton(symbol: "dot.radiowaves.left.and.right", title: "Live") { navigator.open(ObjectRef(.scene, "pose", "live", title: "Pose")); store.showLive() } }
            } else {
                PillButton(symbol: "folder", title: "Open") { pick() }.help("Open saved motion sequence (.json).")
                if game.connected { PillButton(symbol: "record.circle", title: "Record sequence", prominent: !taking) { taking.toggle() } }
            }
        }
    }

    private func pick() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.json]
        panel.directoryURL = URL(fileURLWithPath: studio.workspace.path("Saved/OrraMetal"))
        panel.begin { answer in
            guard answer == .OK, let file = panel.url else { return }
            navigator.open(ObjectRef(.scene, "pose", file.path, title: file.deletingPathExtension().lastPathComponent))
        }
    }

    /// What to take: a direction, an action, how long and how finely.
    private var capture: some View {
        VStack(alignment: .leading, spacing: 8) {
            row("Move") {
                Segments(
                    options: [([0.0, 0.0], "Stand"), ([1, 0], "Forward"), ([-1, 0], "Back"), ([0, -1], "Left"), ([0, 1], "Right"), ([1, 1], "Diagonal")], selection: [cue.forward, cue.side]
                ) { way in (cue.forward, cue.side) = (way[0], way[1]) }
                Text("Sprint").font(Theme.label(13)).foregroundStyle(Theme.text)
                Switch(on: cue.sprint) { cue.sprint = $0 }
            }
            if !actions.isEmpty {
                row("Action") {
                    ChoiceField(options: ["none"] + actions, selected: cue.press.isEmpty ? "none" : cue.press, titles: Dictionary(actions.map { ($0, Property.name($0).label) }, uniquingKeysWith: { first, _ in first })) {
                        cue.press = $0 == "none" ? "" : $0
                    }
                }
            }
            row("Length") {
                Segments(options: [(0.5, "½ s"), (1.0, "1 s"), (2.0, "2 s"), (4.0, "4 s"), (8.0, "8 s")], selection: length) { length = $0 }
                Segments(options: [(15, "15 fps"), (30, "30 fps"), (60, "60 fps")], selection: rate) { rate = $0 }
                Spacer(minLength: 0)
                PillButton(symbol: "record.circle.fill", title: "Start", prominent: true) {
                    taking = false
                    Task { await store.record(game, seconds: length, fps: rate, cue: cue) }
                }
            }
        }
        .padding(14)
        .card()
    }

    /// The actions the game's own input method lists.
    private var actions: [String] {
        let method = game.methods.first { $0.name == "input.press" }
        return method?.properties.first { $0.name == "action" }?.schema["enum"].arrayValue?.compactMap(\.stringValue) ?? []
    }

    private func row<Content: View>(_ name: String, @ViewBuilder content: () -> Content) -> some View {
        HStack(spacing: 12) {
            Text(name).font(Theme.label(13)).foregroundStyle(Theme.text).frame(width: 60, alignment: .leading)
            content()
            Spacer(minLength: 0)
        }
    }

    private func transport(_ sequence: MotionSequence, _ at: Int) -> some View {
        HStack(spacing: 10) {
            FilmButton(symbol: playing ? "pause.fill" : "play.fill", help: playing ? "Pause" : "Play") { playing.toggle() }
            FilmButton(symbol: "backward.frame.fill", help: "Previous frame") { playing = false; store.frame = max(at - 1, 0) }
            FilmButton(symbol: "forward.frame.fill", help: "Next frame") { playing = false; store.frame = min(at + 1, sequence.frames.count - 1) }
            MotionStrip(count: sequence.frames.count, at: at, marks: sequence.shownMarks) { playing = false; store.frame = $0 }
            Text("\(at)").font(Theme.mono(12)).foregroundStyle(Theme.ink).monospacedDigit().frame(minWidth: 34, alignment: .trailing).help("Frame")
            FilmButton(symbol: sequence.marks.contains(at) ? "bookmark.slash.fill" : "bookmark.fill", help: "Toggle key pose marker") { store.mark(at) }
            FilmButton(symbol: onion ? "square.stack.3d.down.right.fill" : "square.stack.3d.down.right", help: "Toggle key-pose onion skinning") { onion.toggle() }
        }
    }

    /// The numbered poses side by side, from the side.
    private func sheet(_ sequence: MotionSequence, _ marks: [Int], _ at: Int) -> some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 8) {
                ForEach(Array(marks.enumerated()), id: \.element) { number, frame in
                    Button {
                        playing = false
                        store.frame = frame
                    } label: {
                        MotionPane(sequence: sequence, frame: sequence.frames[frame], angle: .side, labelled: false)
                            .frame(width: 104, height: 132)
                            .overlay(alignment: .topLeading) {
                                Text("\(number + 1)").font(Theme.display(15)).foregroundStyle(Theme.gold).padding(8)
                            }
                            .overlay(alignment: .topTrailing) {
                                Text(String(format: "%.2f s", Double(frame) / max(sequence.fps, 1))).font(Theme.label(10)).foregroundStyle(Theme.muted).monospacedDigit().padding(8)
                            }
                            .overlay(RoundedRectangle(cornerRadius: 12, style: .continuous).strokeBorder(frame == at ? Theme.gold : Color.clear, lineWidth: 1.5))
                    }
                    .buttonStyle(.studio)
                }
            }
        }
        .frame(height: 134)
    }
}

/// The frames of a sequence as a line to drag along, with its numbered poses on it.
private struct MotionStrip: View {
    let count: Int
    let at: Int
    let marks: [Int]
    let seek: (Int) -> Void

    var body: some View {
        GeometryReader { proxy in
            let last = CGFloat(max(count - 1, 1))
            let place: (Int) -> CGFloat = { proxy.size.width * CGFloat($0) / last }
            ZStack(alignment: .leading) {
                Capsule().fill(Color.white.opacity(0.14)).frame(height: 5)
                Capsule().fill(Theme.gold).frame(width: max(5, place(at)), height: 5)
                ForEach(marks, id: \.self) { mark in
                    Circle().fill(mark <= at ? Theme.onGold : Theme.gold).frame(width: 5, height: 5).offset(x: place(mark) - 2.5)
                }
                Circle().fill(Theme.ink).frame(width: 13, height: 13).offset(x: place(at) - 6.5)
            }
            .frame(maxHeight: .infinity)
            .contentShape(Rectangle())
            .gesture(DragGesture(minimumDistance: 0).onChanged { drag in seek(Int((min(max(drag.location.x / max(proxy.size.width, 1), 0), 1) * last).rounded())) })
            .slides()
        }
        .frame(height: 24)
    }
}

extension Studio {
    /// The pose in figures: how bent each joint is, and how high she stands.
    func inspectPose() -> Inspection? {
        let shown = motion.sequence ?? motion.live
        guard let shown, !shown.frames.isEmpty else { return Inspection(kind: "Motion", title: "Pose") }
        let live = motion.sequence == nil
        let frame = shown.frames[min(motion.sequence == nil ? 0 : motion.frame, shown.frames.count - 1)]
        var found = Inspection(kind: "Motion", title: shown.heading, subtitle: shown.source.split(whereSeparator: \.isWhitespace).joined(separator: " "))
        var properties: [Property] = []
        if let pelvis = frame[shown.follow] {
            properties.append(Property(id: "pelvis", label: "Pelvis height", value: JSON(((pelvis.z - shown.floor) * 10).rounded() / 10), kind: .readout, unit: "cm"))
        }
        for bend in shown.angles(in: frame) {
            let side = bend.group == "left" ? "Left" : bend.group == "right" ? "Right" : "Spine"
            properties.append(Property(id: "angle." + bend.joint, label: MotionSequence.bare(bend.joint, side: bend.group), value: JSON(bend.degrees.rounded()), kind: .readout, unit: "°", group: side))
        }
        if live { found.extra = AnyView(MuscleCard(game: game)) }
        found.properties = properties.filter { $0.group.isEmpty } + ["Spine", "Left", "Right"].flatMap { group in properties.filter { $0.group == group } }
        return found
    }
}
