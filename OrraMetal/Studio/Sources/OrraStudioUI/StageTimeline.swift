import OrraKit
import SwiftUI

/// The shot from start to end: what happened when, the curves a person has drawn, and what the engine made
/// of them. The line down it is the moment the picture shows.
struct StageTimeline: View {
    let store: StageStore
    let selected: String?
    let select: (String?) -> Void
    @State private var allDriven = false
    /// Whether what happened is also shown system by system.
    @State private var byVoice = false

    static let gutter: CGFloat = 204

    /// One line of the timeline.
    private struct Line: Identifiable {
        enum What {
            /// A list of an item's that is a curve along the shot, and the engine's value for what it drives.
            case curve(StageItem, StageField, resolved: StagePerformance.Curve?)
            /// How much a thing is in force, from nothing to wholly.
            case weight(StageItem, StagePerformance.Curve)
            /// A value the engine is moving that no curve of the person's is behind.
            case driven(String, StagePerformance.Curve)
        }
        let id: String
        let title: String
        let symbol: String
        let tint: Color
        let what: What
        /// The item to show when the line is chosen.
        let item: String?
        /// Where the engine keeps its value now, to write beside the title.
        let read: (thing: String, name: String)?
    }

    var body: some View {
        let stage = store.stage, catalog = store.catalog, performance = store.performance
        let lines = lines(stage, catalog, performance)
        let moments = stage.items.filter { item in
            guard let field = catalog.kind(item.kind)?.time else { return false }
            return (store.value(item, field.name).doubleValue ?? -1) >= 0
        }
        VStack(spacing: 0) {
            StageTransport(store: store, select: select)
            Divider().overlay(Theme.hairline)
            GeometryReader { proxy in
                let wide = max(proxy.size.width - StageTimeline.gutter - 14, 40)
                ZStack(alignment: .topLeading) {
                    VStack(spacing: 0) {
                        row("", "") { StageRuler(store: store, seconds: stage.seconds, wide: wide) }.frame(height: 22)
                        happened(performance, wide: wide, seconds: stage.seconds)
                        if !moments.isEmpty {
                            row("Scheduled", "clock") { StageMoments(store: store, items: moments, seconds: stage.seconds, wide: wide, selected: selected, select: select) }
                                .frame(height: 26)
                        }
                        ScrollView {
                            VStack(spacing: 0) {
                                ForEach(lines) { line in
                                    lineRow(line, wide: wide, seconds: stage.seconds)
                                }
                                if !allDriven, hiddenDriven(performance, stage, catalog) > 0 {
                                    Button { allDriven = true } label: {
                                        Text("\(hiddenDriven(performance, stage, catalog)) more active").font(Theme.label(11, .bold)).foregroundStyle(Theme.gold)
                                            .frame(maxWidth: .infinity, minHeight: 24, alignment: .leading).padding(.leading, 14)
                                    }
                                    .buttonStyle(.studio)
                                }
                            }
                        }
                        .scrollIndicators(.never)
                    }
                    StagePlayhead(store: store, seconds: stage.seconds, wide: wide).allowsHitTesting(false)
                }
            }
        }
    }

    /// What happened, on one line; and, opened, one line for each of the engine's systems that said something,
    /// with what its steps cost beside its name. The engine's systems speak only through what happens, so this
    /// is where a person sees which of them is behind a thing.
    @ViewBuilder private func happened(_ performance: StagePerformance?, wide: CGFloat, seconds: Double) -> some View {
        let spoke = Set((performance?.events ?? []).map(\.from)).subtracting([""])
        let voices = (performance?.systems ?? []).filter { spoke.contains($0.name) }
        HStack(spacing: 0) {
            Button { byVoice.toggle() } label: {
                HStack(spacing: 7) {
                    Image(systemName: voices.isEmpty ? "sparkles" : "chevron.right").font(.system(size: voices.isEmpty ? 10 : 8, weight: .bold))
                        .rotationEffect(.degrees(byVoice && !voices.isEmpty ? 90 : 0)).foregroundStyle(Theme.muted).frame(width: 14)
                    Text("Events").font(Theme.label(11, .bold)).foregroundStyle(Theme.muted)
                    Spacer(minLength: 0)
                }
                .padding(.leading, 14)
                .frame(width: StageTimeline.gutter)
                .frame(maxHeight: .infinity)
                .contentShape(Rectangle())
            }
            .buttonStyle(.studio)
            .disabled(voices.isEmpty)
            .help(voices.isEmpty ? "" : "Group by system")
            StageHappenings(store: store, performance: performance, seconds: seconds, wide: wide, select: select)
            Spacer(minLength: 14)
        }
        .frame(height: 24)
        if byVoice {
            let frames = Double(max(performance?.frames ?? 1, 1))
            ForEach(voices) { voice in
                HStack(spacing: 0) {
                    HStack(spacing: 7) {
                        Text(Property.name(voice.name).label).font(Theme.label(11)).foregroundStyle(Theme.text).lineLimit(1)
                        Spacer(minLength: 4)
                        Text(StagePerformance.Voice.spoken(micros: voice.micros / frames)).font(Theme.mono(10)).foregroundStyle(Theme.muted)
                    }
                    .padding(.leading, 35)
                    .padding(.trailing, 8)
                    .frame(width: StageTimeline.gutter)
                    .help("Avg/step · Peak: \(StagePerformance.Voice.spoken(micros: voice.peakMicros)) · Total: \(StagePerformance.Voice.spoken(micros: voice.micros))")
                    StageHappenings(store: store, performance: performance, seconds: seconds, wide: wide, select: select, from: voice.name)
                    Spacer(minLength: 14)
                }
                .frame(height: 20)
            }
        }
    }

    private func row<Content: View>(_ title: String, _ symbol: String, @ViewBuilder content: () -> Content) -> some View {
        HStack(spacing: 0) {
            HStack(spacing: 7) {
                if !symbol.isEmpty { Image(systemName: symbol).font(.system(size: 10, weight: .semibold)).foregroundStyle(Theme.muted).frame(width: 14) }
                Text(title).font(Theme.label(11, .bold)).foregroundStyle(Theme.muted)
                Spacer(minLength: 0)
            }
            .padding(.leading, 14)
            .frame(width: StageTimeline.gutter)
            content()
            Spacer(minLength: 14)
        }
    }

    @ViewBuilder private func lineRow(_ line: Line, wide: CGFloat, seconds: Double) -> some View {
        let chosen = line.item != nil && line.item == selected
        HStack(spacing: 0) {
            Button {
                select(line.item)
            } label: {
                HStack(spacing: 7) {
                    Image(systemName: line.symbol).font(.system(size: 10, weight: .semibold)).foregroundStyle(line.tint).frame(width: 14)
                    Text(line.title).font(Theme.label(12, chosen ? .bold : .regular)).foregroundStyle(chosen ? Theme.ink : Theme.text).lineLimit(1)
                    Spacer(minLength: 4)
                    if let read = line.read { StageReadout(store: store, thing: read.thing, name: read.name) }
                }
                .padding(.leading, 14)
                .padding(.trailing, 8)
                .frame(width: StageTimeline.gutter)
                .frame(maxHeight: .infinity)
                .contentShape(Rectangle())
            }
            .buttonStyle(.studio)
            .disabled(line.item == nil)
            switch line.what {
            case .curve(let item, let field, let resolved):
                StageCurveLine(store: store, item: item, field: field, resolved: resolved, seconds: seconds, wide: wide, tint: line.tint, snap: StageSnap(store: store, seconds: seconds, wide: wide))
            case .weight(let item, let curve):
                StageSpark(curve: curve, was: store.held?.values[item.id]?["weight"], seconds: seconds, wide: wide, tint: line.tint, filled: true, span: 0...1, store: store)
            case .driven(let name, let curve):
                // A value of the show's that the engine moves can be taken in hand: a click makes it a lane.
                let owner = line.item == nil ? line.read?.thing ?? "" : ""
                let automate: ((Double) -> Void)? = owner.isEmpty || store.lane(for: name, owner: owner) == nil ? nil : { at in
                    let snap = StageSnap(store: store, seconds: seconds, wide: wide)
                    let moment = snap.time(at, coarse: NSEvent.modifierFlags.contains(.shift))
                    let frame = Int((moment / max(seconds, 1e-6) * Double(max((store.performance?.frames ?? 1) - 1, 0))).rounded())
                    store.automate(name, owner: owner, at: moment, value: curve.at(frame))
                }
                StageSpark(curve: curve, was: line.read.flatMap { store.held?.values[$0.thing]?[$0.name] }, seconds: seconds, wide: wide, tint: line.tint, filled: false, span: nil, store: store, automate: automate)
            }
            Spacer(minLength: 14)
        }
        .frame(height: { if case .curve = line.what { return 58 } else { return 26 } }())
        .background(chosen ? Color.white.opacity(0.045) : Color.clear)
    }

    /// What the engine drives that no line shows, counted.
    private func hiddenDriven(_ performance: StagePerformance?, _ stage: StageDocument, _ catalog: StageCatalog) -> Int {
        max(0, moving(performance, stage, catalog).count - 4)
    }

    /// The show's values that move over the shot and have no curve of the person's behind them.
    private func moving(_ performance: StagePerformance?, _ stage: StageDocument, _ catalog: StageCatalog) -> [(String, StagePerformance.Curve)] {
        guard let show = performance?.values["show"] else { return [] }
        let drawn = Set(stage.items.compactMap { item -> String? in
            guard let kind = catalog.kind(item.kind), kind.pillar == "time" else { return nil }
            return item.value(kind.param, in: kind).stringValue
        })
        // In the order the engine lists its parameters, so the lines do not jump about between performances.
        let order = (catalog.params["show"] ?? []).flatMap(\.params).map(\.name)
        return order.compactMap { name in
            guard let curve = show[name], curve.moves, !drawn.contains(name) else { return nil }
            return (name, curve)
        }
    }

    private func lines(_ stage: StageDocument, _ catalog: StageCatalog, _ performance: StagePerformance?) -> [Line] {
        var out: [Line] = []
        // What the thing that is selected does over the shot: a few of its own values that move. A body's bones
        // and the three parts of a place are left to the picture.
        // Those a person chose in the inspector come instead of the first few, moving or not.
        if let selected, let item = stage.item(selected), let kind = catalog.kind(item.kind), let values = performance?.values[selected] {
            let chosen = store.charted[selected] ?? []
            let shown = chosen.isEmpty
                ? StageMeasures(values).groups.flatMap(\.rows).filter { $0.moves && $0.curves.count == 1 }.prefix(6).flatMap(\.curves)
                : chosen.sorted()
            for name in shown {
                guard let curve = values[name] else { continue }
                out.append(Line(
                    id: selected + "/does/" + name, title: StageWords.measured(name), symbol: StageWords.symbol(sort: kind.sort), tint: StageScene.tint(tone: kind.tone),
                    what: .driven(name, curve), item: selected, read: (selected, name)))
            }
        }
        for item in stage.items {
            guard let kind = catalog.kind(item.kind) else { continue }
            for field in kind.fields where field.curve != nil && field.runsOnShot({ item.value($0, in: kind) }) {
                let param = kind.param.isEmpty ? "" : (item.value(kind.param, in: kind).stringValue ?? "")
                let resolved = param.isEmpty ? performance?.values[item.id]?["value"] : performance?.values[kind.owner]?[param]
                let title = !item.name.isEmpty ? item.name : !param.isEmpty ? StageWords.field(param).label : StageWords.name(item.value("input", in: kind).stringValue ?? item.id)
                out.append(Line(
                    id: item.id + "/" + field.name, title: title, symbol: StageWords.symbol(sort: kind.sort),
                    tint: kind.pillar.isEmpty ? Theme.violet : StageWords.pillar(kind.pillar).tint, what: .curve(item, field, resolved: resolved),
                    item: item.id, read: param.isEmpty ? (item.id, "value") : (kind.owner, param)))
            }
        }
        for item in stage.items {
            guard let kind = catalog.kind(item.kind), let weight = performance?.values[item.id]?["weight"] else { continue }
            out.append(Line(
                id: item.id + "/weight", title: item.name.isEmpty ? item.id : item.name, symbol: StageWords.symbol(sort: kind.sort),
                tint: StageScene.tint(tone: kind.tone), what: .weight(item, weight), item: item.id, read: nil))
        }
        let driven = moving(performance, stage, catalog)
        for (name, curve) in allDriven ? driven : Array(driven.prefix(4)) {
            out.append(Line(id: "driven/" + name, title: StageWords.field(name).label, symbol: "arrow.right", tint: Theme.muted, what: .driven(name, curve), item: nil, read: ("show", name)))
        }
        return out
    }
}

/// Where a time is across the timeline, and back.
private func across(_ at: Double, _ seconds: Double, _ wide: CGFloat) -> CGFloat { seconds > 0 ? wide * CGFloat(at / seconds) : 0 }
private func time(_ x: CGFloat, _ seconds: Double, _ wide: CGFloat) -> Double { wide > 0 ? min(max(Double(x / wide), 0), 1) * seconds : 0 }

/// The value a line stands for at the moment shown. It is the only part of a line that changes as the shot
/// plays.
private struct StageReadout: View {
    let store: StageStore
    let thing: String
    let name: String

    var body: some View {
        if let value = store.performance?.value(thing, name, at: store.frame) {
            // Gold where it is no longer what it was in the performance that is held.
            let before = store.held.flatMap { $0.value(thing, name, at: $0.frame(at: store.seconds)) }
            let moved = before.map { abs($0 - value) > 1e-6 } ?? false
            Text(Property.brief(value)).font(Theme.mono(11)).foregroundStyle(moved ? Theme.gold : Theme.muted).monospacedDigit()
                .help(moved ? "Baseline: " + Property.brief(before ?? value) : "")
        }
    }
}

/// The line down the timeline at the moment shown.
private struct StagePlayhead: View {
    let store: StageStore
    let seconds: Double
    let wide: CGFloat

    var body: some View {
        Rectangle().fill(Theme.ink).frame(width: 1.5)
            .shadow(color: Theme.ink.opacity(0.5), radius: 3)
            .offset(x: StageTimeline.gutter + across(store.seconds, seconds, wide) - 0.75)
    }
}

/// Play, the moment shown, and how long the shot is.
private struct StageTransport: View {
    let store: StageStore
    let select: (String?) -> Void

    var body: some View {
        HStack(spacing: 12) {
            RoundButton(symbol: store.playing ? "pause.fill" : "play.fill", label: store.playing ? "Pause" : "Play", size: 34, prominent: true) {
                if store.playing { store.pause() } else { store.play() }
            }
            RoundButton(symbol: "backward.end.fill", label: "Jump to start", size: 30) {
                store.pause()
                store.seconds = 0
            }
            Text(String(format: "%05.2f", store.seconds)).font(Theme.mono(15)).foregroundStyle(Theme.ink).monospacedDigit()
            HStack(spacing: 6) {
                Text("of").font(Theme.label(12)).foregroundStyle(Theme.muted)
                NumberField(value: store.stage.seconds, range: nil, unit: "s", alignment: .trailing) { store.send(.length(max($0, 0.1))) }
                    .frame(width: 84)
                    .help("Shot duration")
            }
            Spacer(minLength: 0)
            if store.performance != nil {
                StepButton(symbol: "square.on.square.dashed", label: store.held == nil ? "Pin snapshot for comparison" : "Clear comparison snapshot", enabled: true, on: store.held != nil) {
                    store.hold()
                }
            }
            if let performance = store.performance {
                if !performance.faults.isEmpty {
                    Button {
                        select(performance.faults.first { !$0.item.isEmpty }?.item)
                    } label: {
                        Chip(text: performance.faults.count == 1 ? "1 fault" : "\(performance.faults.count) faults", tint: Theme.red, dot: true)
                    }
                    .buttonStyle(.studio)
                    .help(performance.faults.prefix(6).map { ($0.item.isEmpty ? "" : $0.item + ": ") + ($0.path.isEmpty ? "" : $0.path + " ") + $0.message }.joined(separator: "\n"))
                }
                Text("\(performance.frames) frames").font(Theme.label(11)).foregroundStyle(Theme.muted)
                    .help("Simulated at \(Property.trimmed(performance.rate)) Hz")
            }
            if store.canUndo {
                RoundButton(symbol: "arrow.uturn.backward", label: "Undo  ⌘Z", size: 30) { store.undo() }
            }
        }
        .padding(.horizontal, 14)
        .frame(height: 50)
    }
}

/// The seconds of the shot. Dragging along it moves the moment shown.
private struct StageRuler: View {
    let store: StageStore
    let seconds: Double
    let wide: CGFloat

    var body: some View {
        Canvas { context, size in
            let marks = CurveData.ticks(0...max(seconds, 0.1), about: max(Int(wide / 70), 2))
            let step = marks.count > 1 ? marks[1] - marks[0] : 1
            for mark in marks {
                let x = across(mark, seconds, wide)
                context.fill(Path(CGRect(x: x, y: size.height - 6, width: 1, height: 6)), with: .color(Theme.muted.opacity(0.6)))
                context.draw(Text(CurveData.mark(mark, step: step)).font(Theme.label(10)).foregroundStyle(Theme.muted), at: CGPoint(x: x + 4, y: size.height / 2 - 1), anchor: .leading)
            }
        }
        .frame(width: wide)
        .contentShape(Rectangle())
        .gesture(DragGesture(minimumDistance: 0).onChanged { drag in
            store.pause()
            store.seconds = time(drag.location.x, seconds, wide)
        })
        .slides()
    }
}

/// What happened, each as a dot at its moment. The nearest one to the pointer says what it was.
private struct StageHappenings: View {
    let store: StageStore
    let performance: StagePerformance?
    let seconds: Double
    let wide: CGFloat
    let select: (String?) -> Void
    /// Only what this system made happen, when one is named.
    var from: String? = nil
    @State private var near: StagePerformance.Happening?

    /// The colour of each sort of happening. The sorts are the host's few; which kind is of which sort is said
    /// by the system that raises it, so nothing here names a system's events.
    static func tint(sort: String) -> Color {
        switch sort {
        case "where": return Theme.blue
        case "when": return Theme.gold
        case "decide": return Theme.amber
        case "reach": return Theme.green
        case "tell": return Theme.violet
        case "command", "alarm": return Theme.red
        default: return Theme.muted
        }
    }

    private func tint(_ kind: String) -> Color { StageHappenings.tint(sort: performance?.sayings[kind]?.sort ?? "") }

    /// How a kind reads after the name of what it happened to. One that no system described reads as its own
    /// name, which is the most that can honestly be said of it.
    private func words(_ kind: String) -> String {
        performance?.sayings[kind]?.reads ?? StageWords.name(kind).lowercased()
    }

    var body: some View {
        let events = (performance?.events ?? []).filter { from == nil || $0.from == from }
        ZStack(alignment: .leading) {
            Canvas { context, size in
                for event in events {
                    let x = across(performance?.seconds(at: event.frame) ?? 0, seconds, wide)
                    let lit = event == near
                    let dot = CGRect(x: x - (lit ? 5 : 3.5), y: size.height / 2 - (lit ? 5 : 3.5), width: lit ? 10 : 7, height: lit ? 10 : 7)
                    let saying = performance?.sayings[event.kind]
                    // What brings another to an end is drawn as its hollow: leaving, of entering.
                    if !(saying?.ends ?? "").isEmpty {
                        context.stroke(Path(ellipseIn: dot), with: .color(tint(event.kind)), lineWidth: 1.6)
                    } else if saying?.sort == "alarm" {
                        // An alarm is a diamond, so that it is told from a command by more than where it sits.
                        var diamond = Path()
                        diamond.move(to: CGPoint(x: dot.midX, y: dot.minY - 1))
                        diamond.addLine(to: CGPoint(x: dot.maxX + 1, y: dot.midY))
                        diamond.addLine(to: CGPoint(x: dot.midX, y: dot.maxY + 1))
                        diamond.addLine(to: CGPoint(x: dot.minX - 1, y: dot.midY))
                        diamond.closeSubpath()
                        context.fill(diamond, with: .color(tint(event.kind)))
                    } else {
                        context.fill(Path(ellipseIn: dot), with: .color(tint(event.kind)))
                    }
                }
            }
            if let near {
                let named = store.stage.item(near.thing).map { $0.name.isEmpty ? $0.id : $0.name } ?? near.thing
                Text("\(Property.trimmed(((performance?.seconds(at: near.frame) ?? 0) * 100).rounded() / 100)) s · \(named) \(words(near.kind))\(near.text.isEmpty ? "" : " · " + near.text)")
                    .font(Theme.label(11, .bold)).foregroundStyle(Theme.ink).fixedSize()
                    .padding(.horizontal, 8).frame(height: 20)
                    .background(Capsule().fill(Theme.backdrop.opacity(0.95)))
                    .offset(x: min(across(performance?.seconds(at: near.frame) ?? 0, seconds, wide) + 10, max(wide - 220, 0)))
                    .allowsHitTesting(false)
            }
        }
        .frame(width: wide)
        .contentShape(Rectangle())
        .onContinuousHover { phase in
            switch phase {
            case .active(let at):
                let found = events.min { abs(across(performance?.seconds(at: $0.frame) ?? 0, seconds, wide) - at.x) < abs(across(performance?.seconds(at: $1.frame) ?? 0, seconds, wide) - at.x) }
                let close = found.map { abs(across(performance?.seconds(at: $0.frame) ?? 0, seconds, wide) - at.x) < 9 } ?? false
                if (close ? found : nil) != near { near = close ? found : nil }
            case .ended:
                near = nil
            }
        }
        .gesture(DragGesture(minimumDistance: 0).onChanged { drag in
            store.pause()
            store.seconds = time(drag.location.x, seconds, wide)
        }.onEnded { _ in
            if let near, store.stage.item(near.thing) != nil { select(near.thing) }
        })
        .pointerStyle(near.map { store.stage.item($0.thing) != nil } ?? false ? .link : .columnResize)
    }
}

/// Things set for a moment of the shot, such as a cue. Each can be dragged to another moment.
private struct StageMoments: View {
    let store: StageStore
    let items: [StageItem]
    let seconds: Double
    let wide: CGFloat
    let selected: String?
    let select: (String?) -> Void
    @State private var held: String?

    private func moment(_ item: StageItem) -> Double {
        guard let field = store.catalog.kind(item.kind)?.time else { return 0 }
        return store.value(item, field.name).doubleValue ?? 0
    }

    var body: some View {
        ZStack(alignment: .leading) {
            ForEach(items) { item in
                let tint = StageWords.pillar(store.catalog.kind(item.kind)?.pillar ?? "").tint
                let chosen = item.id == selected || item.id == held
                HStack(spacing: 4) {
                    Rectangle().fill(tint).frame(width: chosen ? 11 : 9, height: chosen ? 11 : 9).rotationEffect(.degrees(45))
                    Text(item.name.isEmpty ? item.id : item.name).font(Theme.label(10, chosen ? .bold : .regular)).foregroundStyle(chosen ? Theme.ink : Theme.text).fixedSize()
                }
                .offset(x: across(moment(item), seconds, wide) - 5)
                .gesture(DragGesture(minimumDistance: 0, coordinateSpace: .named("moments")).onChanged { drag in
                    held = item.id
                    guard abs(drag.translation.width) > 2, let field = store.catalog.kind(item.kind)?.time else { return }
                    store.set(item.id, field.name, .number((time(drag.location.x, seconds, wide) * 100).rounded() / 100))
                }.onEnded { _ in
                    held = nil
                    select(item.id)
                })
                .grabbable(held == item.id)
            }
        }
        .frame(width: wide, alignment: .leading)
        .coordinateSpace(.named("moments"))
    }
}

/// A value over the shot as a thin line, or a filled one for a share.
private struct StageSpark: View {
    let curve: StagePerformance.Curve
    /// The same value in the performance that is held, drawn behind as a broken line.
    var was: StagePerformance.Curve? = nil
    let seconds: Double
    let wide: CGFloat
    let tint: Color
    let filled: Bool
    let span: ClosedRange<Double>?
    let store: StageStore
    /// Makes the value a lane of the person's own, with a key at the moment pressed. Nothing where it cannot be.
    var automate: ((Double) -> Void)? = nil
    @State private var scrubbed = false

    var body: some View {
        Canvas { context, size in
            // A value that holds through the shot is a level line, which says so.
            let each: [Float] = { if case .samples(let found) = curve { return found } else { return [Float(curve.at(0)), Float(curve.at(0))] } }()
            guard each.count > 1 else { return }
            // One scale for both, so that what is held and what is now can be read against each other.
            let both = was.map { min($0.span.lowerBound, curve.span.lowerBound)...max($0.span.upperBound, curve.span.upperBound) }
            let range = span ?? both ?? curve.span
            let level = range.upperBound <= range.lowerBound
            let low = level ? range.lowerBound - 0.5 : range.lowerBound, high = level ? range.lowerBound + 0.5 : range.upperBound
            func height(_ value: Double) -> CGFloat { size.height - 3 - (size.height - 6) * CGFloat((value - low) / (high - low)) }
            if let was, was != curve {
                var before = Path()
                switch was {
                case .steady(let value):
                    before.move(to: CGPoint(x: 0, y: height(value)))
                    before.addLine(to: CGPoint(x: size.width, y: height(value)))
                case .samples(let old):
                    for (index, value) in old.enumerated() where old.count > 1 {
                        let at = CGPoint(x: size.width * CGFloat(index) / CGFloat(old.count - 1), y: height(Double(value)))
                        if index == 0 { before.move(to: at) } else { before.addLine(to: at) }
                    }
                }
                context.stroke(before, with: .color(Theme.ink.opacity(0.45)), style: StrokeStyle(lineWidth: 1, dash: [3, 3]))
            }
            var path = Path()
            for (index, value) in each.enumerated() {
                let x = size.width * CGFloat(index) / CGFloat(each.count - 1)
                let y = height(Double(value))
                if index == 0 { path.move(to: CGPoint(x: x, y: y)) } else { path.addLine(to: CGPoint(x: x, y: y)) }
            }
            if filled {
                var area = path
                area.addLine(to: CGPoint(x: size.width, y: size.height - 3))
                area.addLine(to: CGPoint(x: 0, y: size.height - 3))
                area.closeSubpath()
                context.fill(area, with: .color(tint.opacity(0.22)))
            }
            context.stroke(path, with: .color(tint.opacity(filled ? 0.9 : 0.75)), lineWidth: 1.4)
        }
        .frame(width: wide)
        .contentShape(Rectangle())
        .gesture(DragGesture(minimumDistance: 0).onChanged { drag in
            // Where it can be taken in hand, a press only scrubs once it moves.
            guard automate == nil || scrubbed || abs(drag.translation.width) > 3 else { return }
            scrubbed = true
            store.pause()
            store.seconds = time(drag.location.x, seconds, wide)
        }.onEnded { drag in
            defer { scrubbed = false }
            if let automate, !scrubbed { automate(time(drag.location.x, seconds, wide)) }
        })
        .pointerStyle(automate == nil ? .columnResize : .rectSelection)
        .help(automate == nil ? "Drag to move the playhead." : "Click to automate this value: a lane is made with a key here. Drag to move the playhead.")
    }
}

/// Where a key may go: on a frame of the shot, or with Shift on a quarter of the ruler's step; and a value to a
/// round figure of what the line spans, or with Shift to a tenth of it.
struct StageSnap {
    let frame: Double
    let grid: Double
    let seconds: Double

    @MainActor init(store: StageStore, seconds: Double, wide: CGFloat) {
        self.seconds = seconds
        let frames = Double(max((store.performance?.frames ?? 2) - 1, 1))
        frame = max(seconds, 1e-6) / frames
        let marks = CurveData.ticks(0...max(seconds, 0.1), about: max(Int(wide / 70), 2))
        grid = (marks.count > 1 ? marks[1] - marks[0] : 1) / 4
    }

    func time(_ at: Double, coarse: Bool) -> Double {
        let step = coarse ? grid : frame
        return min(max((at / step).rounded() * step, 0), seconds)
    }

    static func value(_ value: Double, span: ClosedRange<Double>, coarse: Bool) -> Double {
        let rough = max(span.upperBound - span.lowerBound, 1e-9) / (coarse ? 10 : 100)
        let power = pow(10, floor(log10(rough)))
        let step = [1.0, 2, 5, 10].map { $0 * power }.first { $0 >= rough } ?? rough
        return (value / step).rounded() * step
    }
}

/// A curve a person draws along the shot: its keys as dots, over the value the engine arrives at. A click on the line
/// puts a key there and holds it, so that it can be dragged into place at once; a click on a key takes hold of it, and
/// Option-click takes it out. Keys go onto the shot's frames, or with Shift onto the ruler's grid, and to a round
/// figure. Where a click would put one is shown before it is made.
private struct StageCurveLine: View {
    let store: StageStore
    let item: StageItem
    let field: StageField
    let resolved: StagePerformance.Curve?
    let seconds: Double
    let wide: CGFloat
    let tint: Color
    let snap: StageSnap
    @State private var held: Int?
    /// Whether the pointer is on a key, which is taken hold of. Anywhere else on the line a key is made.
    @State private var onKey = false
    /// Where the pointer is over the line, for the key a click would make there.
    @State private var hover: CGPoint?
    /// The scale the line had when a key was taken hold of, kept while it is held so that it does not move under the hand.
    @State private var frozen: ClosedRange<Double>?
    private static let inset: CGFloat = 7
    private static let reach: CGFloat = 11

    private var keys: [(at: Double, amount: Double)] {
        guard let curve = field.curve else { return [] }
        let usual = Dictionary(field.members.map { ($0.name, $0.usual.doubleValue ?? 0) }, uniquingKeysWith: { first, _ in first })
        return (store.value(item, field.name).arrayValue ?? []).map { ($0[curve.along].doubleValue ?? usual[curve.along] ?? 0, $0[curve.amount].doubleValue ?? usual[curve.amount] ?? 0) }
    }

    /// The least and the most the line has to show: every key and everything the engine arrived at.
    private func span(_ keys: [(at: Double, amount: Double)]) -> ClosedRange<Double> {
        var low = keys.map(\.amount).min() ?? 0, high = keys.map(\.amount).max() ?? 1
        if let resolved {
            low = min(low, resolved.span.lowerBound)
            high = max(high, resolved.span.upperBound)
        }
        if high - low < 1e-9 {
            let room = max(abs(high) * 0.5, 0.5)
            return (low - room)...(high + room)
        }
        return low...high
    }

    private func place(_ key: (at: Double, amount: Double), _ range: ClosedRange<Double>, _ high: CGFloat) -> CGPoint {
        CGPoint(
            x: across(key.at, seconds, wide),
            y: high - StageCurveLine.inset - (high - 2 * StageCurveLine.inset) * CGFloat((key.amount - range.lowerBound) / (range.upperBound - range.lowerBound)))
    }

    private func amount(_ y: CGFloat, _ range: ClosedRange<Double>, _ high: CGFloat) -> Double {
        let share = Double((high - StageCurveLine.inset - y) / max(high - 2 * StageCurveLine.inset, 1))
        return range.lowerBound + min(max(share, 0), 1) * (range.upperBound - range.lowerBound)
    }

    /// Where a key goes for a point of the line: snapped in time and in value.
    private func snapped(_ point: CGPoint, _ range: ClosedRange<Double>, _ high: CGFloat, coarse: Bool) -> (at: Double, amount: Double) {
        (snap.time(time(point.x, seconds, wide), coarse: coarse), StageSnap.value(amount(point.y, range, high), span: range, coarse: coarse))
    }

    /// The key nearest a point, when it is within reach.
    private func near(_ point: CGPoint, _ keys: [(at: Double, amount: Double)], _ range: ClosedRange<Double>, _ high: CGFloat) -> Int? {
        let found = keys.indices.min { hypot(place(keys[$0], range, high).x - point.x, place(keys[$0], range, high).y - point.y) < hypot(place(keys[$1], range, high).x - point.x, place(keys[$1], range, high).y - point.y) }
        guard let found, hypot(place(keys[found], range, high).x - point.x, place(keys[found], range, high).y - point.y) <= StageCurveLine.reach else { return nil }
        return found
    }

    private static func words(_ key: (at: Double, amount: Double)) -> String {
        String(format: "%.2f s · ", key.at) + Property.trimmed(key.amount)
    }

    var body: some View {
        let keys = keys, range = frozen ?? span(keys)
        GeometryReader { proxy in
            let high = proxy.size.height
            Canvas { context, size in
                context.fill(Path(roundedRect: CGRect(origin: .zero, size: size).insetBy(dx: 0, dy: 2), cornerRadius: 6), with: .color(Color.white.opacity(0.03)))
                // The grid that Shift puts keys onto.
                if snap.grid > 0, seconds / snap.grid < 400 {
                    for moment in stride(from: snap.grid, to: seconds, by: snap.grid) {
                        context.fill(Path(CGRect(x: across(moment, seconds, wide), y: 3, width: 1, height: size.height - 6)), with: .color(Color.white.opacity(0.04)))
                    }
                }
                if case .samples(let each)? = resolved, each.count > 1 {
                    var path = Path()
                    for (index, value) in each.enumerated() {
                        let at = place((seconds * Double(index) / Double(each.count - 1), Double(value)), range, size.height)
                        if index == 0 { path.move(to: at) } else { path.addLine(to: at) }
                    }
                    context.stroke(path, with: .color(tint.opacity(0.9)), lineWidth: 1.6)
                }
                for (index, key) in keys.enumerated() {
                    let at = place(key, range, size.height), lit = index == held
                    let dot = CGRect(x: at.x - (lit ? 6 : 4.5), y: at.y - (lit ? 6 : 4.5), width: lit ? 12 : 9, height: lit ? 12 : 9)
                    context.fill(Path(ellipseIn: dot.insetBy(dx: -1.5, dy: -1.5)), with: .color(Theme.backdrop))
                    context.fill(Path(ellipseIn: dot), with: .color(Theme.ink))
                }
                // The key a click would make, or the one that is held, with where it is.
                let shown: (at: Double, amount: Double)? = held.flatMap { keys.indices.contains($0) ? keys[$0] : nil }
                    ?? (onKey ? nil : hover.map { snapped($0, range, size.height, coarse: NSEvent.modifierFlags.contains(.shift)) })
                if let shown {
                    let at = place(shown, range, size.height)
                    if held == nil {
                        context.stroke(Path(ellipseIn: CGRect(x: at.x - 4.5, y: at.y - 4.5, width: 9, height: 9)), with: .color(Theme.ink.opacity(0.7)), lineWidth: 1.2)
                    }
                    let label = context.resolve(Text(StageCurveLine.words(shown)).font(Theme.mono(10)).foregroundStyle(Theme.ink))
                    let measured = label.measure(in: size)
                    let x = min(max(at.x + 9, 2), size.width - measured.width - 2), y = at.y < size.height / 2 ? at.y + 6 : at.y - measured.height - 6
                    context.fill(Path(roundedRect: CGRect(x: x - 3, y: y - 1, width: measured.width + 6, height: measured.height + 2), cornerRadius: 4), with: .color(Theme.backdrop.opacity(0.85)))
                    context.draw(label, at: CGPoint(x: x, y: y), anchor: .topLeading)
                }
            }
            .contentShape(Rectangle())
            .onContinuousHover { phase in
                if case .active(let at) = phase {
                    hover = at
                    let over = near(at, keys, range, high) != nil
                    if over != onKey { onKey = over }
                } else {
                    hover = nil
                    if onKey { onKey = false }
                }
            }
            // A key held, a key under the pointer, or the line where a click makes one.
            .pointerStyle(held != nil ? .grabActive : onKey ? .grabIdle : .rectSelection)
            .gesture(DragGesture(minimumDistance: 0).onChanged { drag in
                guard let curve = field.curve else { return }
                let coarse = NSEvent.modifierFlags.contains(.shift)
                if held == nil, drag.translation == .zero {
                    frozen = range
                    if let nearest = near(drag.startLocation, keys, range, high) {
                        if NSEvent.modifierFlags.contains(.option) {
                            store.send(.set(item.id, StageEdit.steps(field.name) + [.index(nearest)], .null))
                            frozen = nil
                            return
                        }
                        held = nearest
                    } else {
                        // A click on the line puts a key there, and holds it so that it can be dragged into place.
                        let key = snapped(drag.startLocation, range, high, coarse: coarse)
                        store.send(.set(item.id, StageEdit.steps(field.name) + [.index(keys.count)], JSON(pairs: [curve.along: .number(key.at), curve.amount: .number(key.amount)])))
                        held = keys.count
                    }
                    return
                }
                guard let held, held < keys.count, abs(drag.translation.width) + abs(drag.translation.height) > 2 else { return }
                let key = snapped(drag.location, range, high, coarse: coarse), way = StageEdit.steps(field.name) + [.index(held)]
                if key.at != keys[held].at { store.send(.set(item.id, way + [.key(curve.along)], .number(key.at))) }
                if key.amount != keys[held].amount { store.send(.set(item.id, way + [.key(curve.amount)], .number(key.amount))) }
            }.onEnded { _ in
                held = nil
                frozen = nil
            })
        }
        .frame(width: wide)
        .help("Click to add a key and drag it into place; drag a key to move it. Keys go onto frames, or with Shift onto the grid. Option-click removes a key.")
    }
}
