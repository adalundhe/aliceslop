import OrraKit
import SwiftUI

/// How the running game keeps time: one sentence on whether it holds its frame rate and what stops
/// it, then the frame times, the costliest work on the processor and the memory behind it.
struct PerformanceCard: View {
    let game: StudioModel
    @State private var scopes: [JSON] = []
    /// The frame's passes, once they have been timed. Timing them slows the game, so it is asked for.
    @State private var passes = JSON.null
    @State private var timing = false
    @State private var memory: (targets: JSON, textures: JSON) = (.null, .null)

    /// A frame's time at 60 and at 30 pictures a second, in milliseconds.
    private static let budget = 1000.0 / 60
    private static let floor = 1000.0 / 30

    /// A timer's name without the program's own: "SaintOrra.DrawFrame" is "Draw frame".
    static func name(_ scope: String) -> String {
        let last = scope.split(separator: ".").last.map(String.init) ?? scope
        return last.contains(" ") ? last : Property.name(last).label
    }

    /// One kind of work on the processor, as its share of a frame. A tick may take 3.5 ms, but five of them run in
    /// a frame that took 42, so what a scope takes once does not say what fills the frame.
    struct Work: Equatable {
        let name: String
        let times: Int
        let typical: Double
        let slow: Double
        let once: Double
        /// The whole of a frame on the processor, which the others are parts of.
        let whole: Bool
    }

    /// The game's timers as parts of a frame, in the order it gives them. What ran once or twice was the start of
    /// the session and not the work of a frame.
    static func work(_ scopes: [JSON]) -> [Work] {
        let frame = scopes.first { ($0["name"].stringValue ?? "").hasSuffix(".DrawFrame") }
        let frames = frame?["calls"].doubleValue ?? 0
        return scopes.compactMap { scope in
            guard let title = scope["name"].stringValue, let calls = scope["calls"].doubleValue, calls > 20 else { return nil }
            let once = scope["medianMs"].doubleValue ?? 0, times = frames > 0 ? Int((calls / frames).rounded()) : 1
            guard times > 1 else { return Work(name: name(title), times: 1, typical: once, slow: scope["p95Ms"].doubleValue ?? once, once: once, whole: scope == frame) }
            let share = (scope["totalMs"].doubleValue ?? once * calls) / frames
            return Work(name: name(title), times: times, typical: share, slow: share, once: once, whole: false)
        }
    }

    /// What holds the frame back, if anything does.
    static func verdict(gpu: Double, work: [Work], shown: Double, slow: Double) -> (title: String, reason: String, tint: Color) {
        let cpu = (work.first(where: \.whole) ?? work.first)?.typical ?? 0
        if max(gpu, cpu) > budget {
            let tint = max(gpu, cpu) > floor ? Theme.red : Theme.amber
            // The processor may stand waiting for the GPU inside its frame, but never for longer than the GPU takes.
            guard cpu > gpu * 1.15 else { return ("The GPU is the limit", "\(Property.brief(gpu)) ms of 16.7", tint) }
            let parts = work.filter { !$0.whole }.sorted { $0.typical > $1.typical }.prefix(2).map { " · \($0.name) \(Property.brief($0.typical))" }
            return ("The processor is the limit", "\(Property.brief(cpu)) ms of 16.7" + parts.joined(), tint)
        }
        if shown > budget * 1.15 { return ("Frames are waiting", "Frame time: \(Property.brief(shown)) ms (within budget)", Theme.amber) }
        if slow > budget * 1.6 { return ("Frame hitches", "P95: \(Property.brief(slow)) ms", Theme.amber) }
        return ("Inside its budget", "\(Property.brief(max(gpu, cpu))) ms of 16.7", Theme.green)
    }

    private func time(_ lane: String, _ figure: String) -> Double { game.pacing[lane][figure].doubleValue ?? 0 }

    var body: some View {
        if (game.pacing["gpu"]["samples"].intValue ?? 0) > 0 {
            let work = PerformanceCard.work(scopes)
            let verdict = PerformanceCard.verdict(gpu: time("gpu", "medianMs"), work: work, shown: time("display", "medianMs"), slow: time("display", "p95Ms"))
            VStack(alignment: .leading, spacing: 14) {
                HStack(alignment: .firstTextBaseline, spacing: 10) {
                    Circle().fill(verdict.tint).frame(width: 9, height: 9)
                    Text(verdict.title).font(Theme.display(22)).foregroundStyle(Theme.ink)
                    Spacer(minLength: 0)
                    Text("since launch").font(Theme.label(11)).foregroundStyle(Theme.muted)
                }
                Text(verdict.reason).font(Theme.label(13)).foregroundStyle(Theme.text)
                VStack(alignment: .leading, spacing: 6) {
                    lane("Display", "display")
                    lane("GPU", "gpu")
                }
                if !work.isEmpty {
                    VStack(alignment: .leading, spacing: 5) {
                        Text("CPU Frame Breakdown").font(Theme.label(12, .bold)).foregroundStyle(Theme.muted).help("Per-frame CPU time by profiler scope.")
                        ForEach(Array(work.prefix(7).enumerated()), id: \.offset) { _, part in
                            if part.times > 1 {
                                bar("\(part.name) ×\(part.times)", typical: part.typical, slow: part.slow)
                                    .help("\(part.times)× per frame (\(Property.brief(part.once)) ms each)")
                            } else {
                                bar(part.name, typical: part.typical, slow: part.slow)
                            }
                        }
                    }
                }
                if game.methods.contains(where: { $0.name == "render.profile" }) { drawing }
                HStack(spacing: 18) {
                    if memory.textures["totalBytes"].doubleValue != nil {
                        figure("Textures", memory.textures["totalBytes"], "\(memory.textures["total"].intValue ?? 0) total")
                        figure("Targets", memory.targets["totalBytes"], "\(memory.targets["total"].intValue ?? 0) total")
                    }
                    figure("Process", game.pacing["processPeakBytes"], "peak")
                    figure("Metal", game.pacing["metalBytes"], "current")
                    figure("Dropped", game.pacing["dropped"], "of \(game.pacing["submitted"].intValue ?? 0)")
                }
            }
            .padding(14)
            .card()
            .task(id: game.methods.count) {
                guard game.methods.contains(where: { $0.name == "render.textures" }) else { return }
                // A total is in every answer, however few of the records are asked for.
                if let targets = try? await game.ask("render.targets", ["limit": 1]), let textures = try? await game.ask("render.textures", ["limit": 1]) { memory = (targets, textures) }
            }
            .task(id: game.connected) {
                // It sorts every kept sample, so it is asked for gently.
                while game.connected, !Task.isCancelled {
                    game.request("profiler.scopes", JSON(pairs: ["limit": 16])) { result in
                        if case .success(let value) = result { scopes = value["scopes"].arrayValue ?? [] }
                    }
                    try? await Task.sleep(for: .seconds(5))
                }
            }
        }
    }

    /// What the GPU spends the frame on, group by group.
    @ViewBuilder private var drawing: some View {
        VStack(alignment: .leading, spacing: 5) {
            HStack(spacing: 8) {
                Text("GPU Pass Breakdown").font(Theme.label(12, .bold)).foregroundStyle(Theme.muted)
                if let whole = passes["medianMs"].doubleValue {
                    Text("\(Property.brief(whole)) ms").font(Theme.label(11)).foregroundStyle(Theme.muted).help("Exceeds normal frame time due to per-group GPU synchronization.")
                }
                Spacer(minLength: 0)
                PillButton(symbol: "stopwatch", title: timing ? "Profiling…" : passes.isNull ? "Profile GPU passes" : "Re-profile") {
                    timing = true
                    Task {
                        do { passes = try await game.ask("render.profile", ["frames": 30]) } catch { game.say((error as? RemoteError)?.message ?? "\(error)", .bad) }
                        timing = false
                    }
                }
                .disabled(timing || !game.canRelocate)
                .opacity(game.canRelocate ? 1 : 0.45)
                .help(game.canRelocate ? "Profiles 30 frames with per-pass GPU synchronization (briefly stalls frame pacing)." : "GPU pass profiling requires a Review session (disabled while recording).")
            }
            ForEach(Array((passes["groups"].arrayValue ?? []).enumerated()), id: \.offset) { _, group in
                bar(Property.name(group["group"].stringValue ?? "").label, typical: group["medianMs"].doubleValue ?? 0, slow: group["worstMs"].doubleValue ?? 0)
                    .help(group["covers"].stringValue ?? "")
            }
        }
    }

    private func lane(_ name: String, _ key: String) -> some View {
        bar(name, typical: time(key, "medianMs"), slow: time(key, "p95Ms"), worst: time(key, "p99Ms"))
    }

    /// A typical time as a bar, the slow one in twenty as its paler end, against the frame budget.
    private func bar(_ name: String, typical: Double, slow: Double, worst: Double? = nil) -> some View {
        HStack(spacing: 10) {
            Text(name).font(Theme.label(12)).foregroundStyle(Theme.text).lineLimit(1).frame(width: 150, alignment: .leading)
            GeometryReader { proxy in
                let room = proxy.size.width
                let full = 40.0
                let place: (Double) -> CGFloat = { room * CGFloat(min(max($0 / full, 0), 1)) }
                ZStack(alignment: .leading) {
                    RoundedRectangle(cornerRadius: 4).fill(Theme.well)
                    UnevenRoundedRectangle(bottomTrailingRadius: 4, topTrailingRadius: 4).fill(Color(hex: 0x338CED).opacity(0.35)).frame(width: max(place(slow), 1))
                    UnevenRoundedRectangle(bottomTrailingRadius: 4, topTrailingRadius: 4).fill(Color(hex: 0x338CED)).frame(width: max(place(typical), 1))
                    ForEach([PerformanceCard.budget, PerformanceCard.floor], id: \.self) { mark in
                        Rectangle().fill(Theme.ink.opacity(0.4)).frame(width: 1).offset(x: place(mark))
                    }
                }
            }
            .frame(height: 12)
            .help("Median: \(Property.brief(typical)) ms · P95: \(Property.brief(slow)) ms\(worst.map { " · P99: \(Property.brief($0)) ms" } ?? "") · 60 / 30 FPS markers")
            Text(Property.brief(typical)).font(Theme.mono(12)).foregroundStyle(Theme.ink).monospacedDigit().frame(width: 52, alignment: .trailing)
            Text(Property.brief(slow)).font(Theme.mono(12)).foregroundStyle(Theme.muted).monospacedDigit().frame(width: 52, alignment: .trailing)
        }
    }

    private func figure(_ name: String, _ value: JSON, _ note: String) -> some View {
        VStack(alignment: .leading, spacing: 1) {
            Text(name == "Dropped" ? "\(value.intValue ?? 0)" : Property.text(value, unit: "bytes")).font(Theme.label(15, .bold)).foregroundStyle(Theme.ink)
            Text("\(name) · \(note)").font(Theme.label(11)).foregroundStyle(Theme.muted)
        }
    }
}
