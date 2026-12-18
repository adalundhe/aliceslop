import OrraKit
import SwiftUI

/// A subsystem at work on its page, run by its binding: what goes in on the left, what comes out on the right.
/// Everything is made from what the program says of the binding, so a subsystem that is bound has this with no view
/// of its own.
struct RunningBinding: View {
    let studio: Studio
    /// What there is to run of the subject. The first is shown until another is asked for.
    let bindings: [SystemBinding]
    /// Whether the page is about more than the one module, so that its name has to be said here.
    var named = false
    /// The preset that is picked out on the page, which is tried here when it changes these settings.
    var picked: String?
    let room: CGSize
    @State private var chosen: String?

    var body: some View {
        if let binding = bindings.first(where: { $0.id == chosen }) ?? bindings.first {
            let bench = studio.bindings.bench(binding)
            VStack(alignment: .leading, spacing: 10) {
                heading(binding, bench)
                content(binding, bench)
            }
            .task(id: binding.id) { bench.open() }
            .onChange(of: "\(binding.id)/\(picked ?? "")/\(bench.card != nil)", initial: true) { attempt(bench) }
        }
    }

    /// Tries the preset that is picked out on the page, and stops when none is.
    private func attempt(_ bench: BindingBench) {
        guard let offered = bench.card?.config?.presets else { return }
        let wanted = picked.flatMap { id in offered.contains { $0.id == id } ? id : nil } ?? ""
        if bench.request.preset != wanted { bench.attempt(preset: wanted) }
    }

    private func heading(_ binding: SystemBinding, _ bench: BindingBench) -> some View {
        HStack(spacing: 8) {
            Image(systemName: BindingMark.symbol).font(.system(size: 14, weight: .semibold)).foregroundStyle(Theme.gold)
            if named { Text((binding.header as NSString).lastPathComponent.components(separatedBy: ".").first ?? "").font(Theme.label(14, .bold)).foregroundStyle(Theme.ink).lineLimit(1).layoutPriority(1) }
            Text(binding.about).font(Theme.label(14, named ? .regular : .bold)).foregroundStyle(named ? Theme.text : Theme.ink).lineLimit(1)
                .help(([binding.header] + binding.also).joined(separator: "\n")).copyable(binding.header)
            if studio.bindings.state == .on, bench.answer != nil { Chip(text: "running", tint: Theme.green, dot: true) }
            if !binding.needs.isEmpty { Chip(text: binding.needs.uppercased()).help("Runs on the GPU, off the screen") }
            ForEach(bindings.filter { $0.id != binding.id }) { other in
                LinkChip(text: other.part.isEmpty ? (other.header as NSString).lastPathComponent.components(separatedBy: ".").first ?? other.id : other.part, leaves: false) { chosen = other.id }.help(other.about)
            }
            Spacer(minLength: 0)
            if bench.answer != nil {
                StepButton(symbol: "square.on.square.dashed", label: bench.held == nil ? "Pin snapshot for comparison" : "Clear comparison snapshot", enabled: true, on: bench.held != nil) { bench.hold() }
                StepButton(symbol: "arrow.counterclockwise", label: "Reset to default", enabled: bench.isChanged) { bench.reset() }
            }
        }
    }

    @ViewBuilder private func content(_ binding: SystemBinding, _ bench: BindingBench) -> some View {
        if !binding.fault.isEmpty {
            Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: "Binding fault: " + binding.fault)
        } else if let card = bench.card {
            // Beside each other where there is room for both, so that what comes out is seen as soon as the page opens,
            // and otherwise one under the other. The form gives up a little width before it goes under.
            let wide = room.width >= 600
            let row = wide ? AnyLayout(HStackLayout(alignment: .top, spacing: 12)) : AnyLayout(VStackLayout(alignment: .leading, spacing: 12))
            row {
                BindingForm(studio: studio, bench: bench, card: card).frame(width: wide ? (room.width >= 820 ? 300 : 260) : nil, alignment: .topLeading)
                BindingResults(bench: bench, card: card, room: room).frame(maxWidth: .infinity, alignment: .topLeading)
            }
        } else if case .failed(let why) = studio.bindings.state {
            Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: why)
            PillButton(symbol: "arrow.clockwise", title: "Retry") { bench.open() }
        } else if !bench.problem.isEmpty {
            Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: bench.problem)
        } else {
            EmptyNote(symbol: BindingMark.symbol, text: "Loading…").frame(height: 200)
        }
    }
}

/// How a subsystem that can be run on its page is marked wherever subsystems are listed.
enum BindingMark {
    static let symbol = "waveform.path.ecg"
}

// MARK: - What goes in

/// What goes into a binding, in the rows a stage's form has. Pressing a name charts along it. The ones the binding
/// charts, limits or changes over time come first where there are many, and the rest are folded.
struct BindingForm: View {
    let studio: Studio
    let bench: BindingBench
    let card: BindingCard
    /// Whether the config is open, once a person has said so.
    @State private var opened: Bool?

    /// How many rows are shown whole.
    private static let short = 14

    /// How many single values some fields come to.
    static func count(_ fields: [StageField]) -> Int {
        fields.reduce(0) { sum, field in if case .group = field.form { return sum + count(field.members) } else { return sum + 1 } }
    }

    /// The fields without some of those inside them, by their dotted names. A group with nothing left is gone.
    static func without(_ names: Set<String>, _ fields: [StageField]) -> [StageField] {
        fields.compactMap { field in
            if names.contains(field.name) { return nil }
            guard case .group = field.form, names.contains(where: { $0.hasPrefix(field.name + ".") }), var rule = field.rule.objectValue else { return field }
            let left = without(names, field.members)
            guard !left.isEmpty else { return nil }
            rule["properties"] = .object(JSONObject(left.map { JSONObject.Member(key: $0.key, value: $0.rule) }))
            return StageField(name: field.name, rule: .object(rule))
        }
    }

    /// Fields as two lists: those to see at once, with the group each is in said before its name, and the rest.
    static func parted(_ fields: [StageField], head: [StageField], whole: Bool) -> (first: [StageField], rest: [StageField]) {
        if whole { return (fields.map(BindingWords.titled), []) }
        let first = head.map { field -> StageField in
            let titled = BindingWords.titled(field)
            let groups = field.name.split(separator: ".").dropLast().map { BindingWords.label(String($0), .null) }
            guard !groups.isEmpty, var rule = titled.rule.objectValue else { return titled }
            rule["title"] = .string((groups + [titled.rule["title"].stringValue ?? field.key]).joined(separator: " · "))
            return StageField(name: field.name, rule: .object(rule))
        }
        return (first, without(Set(head.map(\.name)), fields).map(BindingWords.titled))
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            if !card.inputs.isEmpty {
                let head = card.head.filter { !$0.hasPrefix(BindingCard.config) }.compactMap(card.input)
                let lists = BindingForm.parted(card.inputs, head: head, whole: head.isEmpty || BindingForm.count(card.inputs) <= BindingForm.short)
                FieldsForm(first: lists.first, rest: lists.rest, target: target(config: false), read: { bench.value($0) })
            }
            if let config = card.config { settings(config) }
        }
    }

    /// The subsystem's config, as the project has it. What is changed here is tried here and nowhere else, until it
    /// is kept as a preset.
    @ViewBuilder private func settings(_ config: BindingCard.Config) -> some View {
        let changed = bench.request.config.count, count = BindingForm.count(config.fields)
        // Open where it is short, or where there is nothing else to set.
        let open = opened ?? (StudioFlags.unfolded || card.inputs.isEmpty || count <= 8 || changed > 0)
        FoldTitle(title: "Config", note: changed > 0 ? "\(changed) changed" : "\(count)", open: open) { opened = !open }.padding(.horizontal, -8)
            .help("\(config.type), read from \(config.file)")
        if !config.fault.isEmpty { Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: config.fault) }
        if let preset = config.presets.first(where: { $0.id == bench.request.preset }) {
            Chip(text: preset.title.count > 34 ? preset.title.prefix(33) + "…" : preset.title, tint: Theme.gold, dot: true).help("The preset picked out on this page is laid under these values.\n" + preset.title)
        }
        if open, count > 0 {
            let named = card.head.filter { $0.hasPrefix(BindingCard.config) }.map { String($0.dropFirst(BindingCard.config.count)) }
            let head = named.compactMap { name in card.input(BindingCard.config + name) }
            let lists = BindingForm.parted(config.fields, head: head, whole: head.isEmpty)
            // With none to put first, a long list is laid out by its parts, each a step away.
            FieldsForm(first: head.isEmpty && count > BindingForm.short ? [] : lists.first, rest: head.isEmpty && count > BindingForm.short ? lists.first : lists.rest, target: target(config: true), read: { bench.value(BindingCard.config + $0) })
        }
        if changed > 0 { BindingKeep(studio: studio, bench: bench, config: config) }
    }

    private func target(config: Bool) -> FormTarget {
        let lead = config ? BindingCard.config : ""
        var target = FormTarget { steps, value in bench.set(config: config, steps, value) }
        // The chart of something that moves runs over time, and a chart of lists has no input to run along.
        guard !card.answers["properties"].isNull, !bench.binding.moves else {
            target.tint = { field in bench.lanes.contains { $0.name == lead + field.name } ? Theme.violet : nil }
            target.hint = { field in bench.lanes.contains { $0.name == lead + field.name } ? "Changes over time. Setting it holds it" : "" }
            return target
        }
        target.press = { field in bench.canChart(field) ? { bench.chart(lead + field.name) } : nil }
        target.tint = { field in
            let name = lead + field.name, request = bench.request
            if request.along == name || request.along.hasPrefix(name + ".") { return Theme.gold }
            return request.against == name || request.against.hasPrefix(name + ".") ? Theme.blue : nil
        }
        target.hint = { field in bench.canChart(field) ? "Press to chart along it" : "" }
        return target
    }
}

/// Keeps the config values that were changed here as a preset of the project.
private struct BindingKeep: View {
    let studio: Studio
    let bench: BindingBench
    let config: BindingCard.Config
    @State private var name = ""

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 8) {
                WellField(symbol: "slider.horizontal.3", prompt: "Preset name", text: $name)
                PillButton(title: "Save preset", prominent: !ProjectSettings.presetFolder(name).isEmpty, compact: true) { keep() }
                    .disabled(ProjectSettings.presetFolder(name).isEmpty)
            }
            if !bench.refusal.isEmpty { Text(bench.refusal).font(Theme.label(11)).foregroundStyle(Theme.red).lineLimit(3).help(bench.refusal) }
        }
    }

    private func keep() {
        bench.keep(name, changing: config.file, under: studio.systems.presets, in: studio.workspace) { id in
            name = ""
            studio.systems.load(from: studio.workspace, force: true)
            _ = id
        }
    }
}

// MARK: - What comes out

/// Everything a binding answered: what the engine would not do, pictures, single values, the charts, the grid over
/// two inputs, and the lists.
struct BindingResults: View {
    let bench: BindingBench
    let card: BindingCard
    let room: CGSize
    @State private var all = StudioFlags.unfolded

    /// How many charts are shown before the rest have to be asked for.
    private static let most = 6

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            if !bench.problem.isEmpty { Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.red, text: bench.problem) }
            if let answer = bench.answer {
                VStack(alignment: .leading, spacing: 12) { shown(answer) }
                    // What is there is of before the change that was refused, and must not pass for its answer.
                    .opacity(bench.problem.isEmpty ? 1 : 0.4)
            } else if bench.problem.isEmpty {
                EmptyNote(symbol: BindingMark.symbol, text: "Loading…").frame(height: 160)
            }
        }
    }

    @ViewBuilder private func shown(_ answer: BindingAnswer) -> some View {
        let contents = bench.contents
        ForEach(Array(answer.faults.prefix(4).enumerated()), id: \.offset) { _, fault in
            Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: (fault.name.isEmpty ? "" : BindingWords.label(fault.name, .null) + ": ") + fault.message)
        }
        ForEach(contents.pictures) { BindingPictureView(picture: $0, height: min(max(room.height * 0.6, 180), 420)) }
        if !answer.figure.isNull { FigureView(figure: answer.figure).frame(height: min(max(room.height * 0.7, 220), 460)) }
        let shapes = (answer.shapes.arrayValue ?? []).compactMap(GroundShape.init)
        if !shapes.isEmpty { SolidScene(shapes: shapes).frame(height: min(max(room.height * 0.8, 240), 480)) }
        if !contents.readings.isEmpty { BindingReadings(bench: bench) }
        if bench.binding.moves { BindingTime(bench: bench, card: card) } else { BindingAlong(bench: bench, card: card) }
        curves(answer)
        if let grid = answer.grid, !bench.request.against.isEmpty {
            let rule = card.answer(grid.number)
            BindingGridView(grid: grid, title: BindingWords.path(grid.number, card.answers), unit: BindingWords.unit(rule), along: along(grid.along), against: along(grid.against)) { first, second in
                bench.set([(grid.along, first), (grid.against, second)])
            }
        }
        lists(contents)
    }

    /// What something a chart runs along is called.
    private func along(_ name: String) -> BindingChartView.Along {
        if bench.binding.moves { return BindingChartView.Along(label: "Time", unit: "s") }
        return BindingChartView.Along(label: BindingWords.input(name, card), unit: card.input(name).map { BindingWords.unit($0.rule) } ?? "")
    }

    @ViewBuilder private func curves(_ answer: BindingAnswer) -> some View {
        if let curves = answer.curves, !bench.charts.isEmpty {
            let charts = all || bench.charts.count <= BindingResults.most + 1 ? bench.charts : Array(bench.charts.prefix(BindingResults.most))
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 320), spacing: 12, alignment: .top)], alignment: .leading, spacing: 12) {
                ForEach(charts) { chart in BindingMovingChart(bench: bench, chart: chart, curves: curves, along: along(curves.along)) }
            }
            if bench.charts.count > charts.count || all && bench.charts.count > BindingResults.most + 1 {
                PillButton(title: all ? "Show less" : "Show all \(bench.charts.count) charts", compact: true) { all.toggle() }
            }
            if let reached = curves.reached, let wanted = curves.wanted {
                Chip(text: BindingWords.number(reached) + " of " + BindingWords.number(wanted) + (bench.binding.moves ? " s" : " points"), tint: Theme.amber, dot: true)
                    .help("The run was stopped after two seconds. This is how far it got")
            }
        } else if answer.curves != nil, !bench.contents.readings.isEmpty {
            Text("No change along \(along(answer.curves?.along ?? "").label.lowercased())").font(Theme.label(12)).foregroundStyle(Theme.muted)
        }
    }

    @ViewBuilder private func lists(_ contents: BindingContents) -> some View {
        let lines = BindingCharts.group(contents.lines)
        if !lines.isEmpty {
            let held = bench.heldContents?.lines ?? []
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 320), spacing: 12, alignment: .top)], alignment: .leading, spacing: 12) {
                ForEach(lines, id: \.chart.id) { each in
                    BindingChartView(
                        chart: each.chart, x: each.curves.x, along: BindingChartView.Along(label: each.curves.label, unit: ""),
                        held: BindingCurves(lines: held.filter { line in each.chart.lines.contains { $0.id == line.name } && line.values.count == each.curves.count }, x: each.curves.x))
                }
            }
        }
        ForEach(contents.places) { BindingPlan(places: $0) }
        ForEach(contents.tables) { BindingTable(table: $0) }
    }
}

/// One chart of the answer, with the place that is looked at. It is a view of its own so that only the charts are
/// drawn again while a performance plays, and not everything round them.
private struct BindingMovingChart: View {
    let bench: BindingBench
    let chart: BindingChart
    let curves: BindingCurves
    let along: BindingChartView.Along

    var body: some View {
        let moves = bench.binding.moves
        BindingChartView(
            chart: chart, x: curves.x, log: curves.log, along: along, held: bench.held?.curves.flatMap { $0.along == curves.along ? $0 : nil },
            now: moves ? bench.playhead ?? curves.x.last : bench.value(curves.along).doubleValue ?? curves.now, refusals: curves.refusals,
            move: { value in if moves { bench.seek(value) } else { bench.set([(curves.along, value)]) } })
    }
}

/// What the chart runs along, and what a grid is over besides.
private struct BindingAlong: View {
    let bench: BindingBench
    let card: BindingCard

    /// Every single number that goes in, by the name a chart gives it.
    private var names: [String] {
        func leaves(_ fields: [StageField], _ lead: String) -> [String] {
            fields.flatMap { field -> [String] in
                switch field.form {
                case .number: return [lead + field.name]
                case .vector(let parts): return ["x", "y", "z", "w"].prefix(parts).map { lead + field.name + "." + $0 }
                case .group: return leaves(field.members, lead)
                default: return []
                }
            }
        }
        return leaves(card.inputs, "") + leaves(card.config?.fields ?? [], BindingCard.config)
    }

    var body: some View {
        if !bench.request.along.isEmpty {
            let names = names, titles = Dictionary(names.map { ($0, BindingWords.input($0, card)) } + [("", "None")], uniquingKeysWith: { first, _ in first })
            FlowLayout(spacing: 12) {
                HStack(spacing: 8) {
                    Text("Along").font(Theme.label(12)).foregroundStyle(Theme.muted)
                    ChoiceField(options: names, selected: bench.request.along, titles: titles) { name in bench.run(along: name) }
                }
                HStack(spacing: 8) {
                    Text("Against").font(Theme.label(12)).foregroundStyle(Theme.muted)
                    ChoiceField(options: [""] + names.filter { $0 != bench.request.along }, selected: bench.request.against, titles: titles) { name in bench.run(against: name) }
                }
                .help("A second input draws one number of the answer as a grid over both")
            }
        }
    }
}

// MARK: - Time

/// A performance's time: play, the moment looked at, how long it lasts, and the inputs that change during it. The
/// strip is dragged along to look at another moment.
private struct BindingTime: View {
    let bench: BindingBench
    let card: BindingCard

    static let gutter: CGFloat = 150

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 12) {
                RoundButton(symbol: bench.playing ? "pause.fill" : "play.fill", label: bench.playing ? "Pause" : "Play", size: 34, prominent: true) {
                    if bench.playing { bench.pause() } else { bench.play() }
                }
                RoundButton(symbol: "backward.end.fill", label: "Jump to start", size: 30) { bench.seek(0) }
                Text(String(format: "%05.2f", bench.playhead ?? bench.length)).font(Theme.mono(15)).foregroundStyle(Theme.ink).monospacedDigit()
                HStack(spacing: 6) {
                    Text("of").font(Theme.label(12)).foregroundStyle(Theme.muted)
                    NumberField(value: bench.length, range: nil, unit: " s", alignment: .trailing) { bench.last($0) }.frame(width: 84)
                }
                Spacer(minLength: 0)
                Text(BindingWords.number(card.rate) + " steps/s").font(Theme.label(11)).foregroundStyle(Theme.muted)
            }
            strip
        }
        .padding(12)
        .card()
    }

    private var strip: some View {
        let lanes = bench.lanes, high = CGFloat(22 + lanes.count * 26)
        return HStack(spacing: 8) {
            VStack(alignment: .leading, spacing: 0) {
                Color.clear.frame(height: 22)
                ForEach(lanes, id: \.name) { lane in
                    HStack(spacing: 4) {
                        Text(BindingWords.input(lane.name, card)).font(Theme.label(11)).foregroundStyle(Theme.text).lineLimit(1).help(lane.name)
                        Spacer(minLength: 0)
                        Button { bench.set(lane.name, bench.laneValue(lane)) } label: {
                            Image(systemName: "xmark").font(.system(size: 8, weight: .bold)).foregroundStyle(Theme.muted).frame(width: 18, height: 18)
                        }
                        .buttonStyle(.studio)
                        .help("Hold it at the value it has here")
                    }
                    .frame(height: 26)
                }
            }
            .frame(width: lanes.isEmpty ? 0 : BindingTime.gutter)
            GeometryReader { proxy in
                let wide = max(proxy.size.width, 1), length = max(bench.length, 1e-6)
                Canvas { context, size in
                    let axis = BindingAxis(range: 0...length, log: false)
                    for tick in axis.ticks(about: max(Int(wide / 70), 2)) {
                        let x = size.width * CGFloat(axis.share(tick.value))
                        context.fill(Path(CGRect(x: x, y: 16, width: 1, height: 6)), with: .color(Theme.muted.opacity(0.6)))
                        context.draw(Text(tick.text).font(Theme.label(10)).foregroundStyle(Theme.muted), at: CGPoint(x: x + 4, y: 10), anchor: .leading)
                    }
                    for (index, lane) in lanes.enumerated() {
                        let values = (0...120).map { BindingLanes.value(lane.keys, at: length * Double($0) / 120, glides: bench.glides(lane), names: bench.names(lane)) }
                        let low = values.min() ?? 0, span = max((values.max() ?? 1) - low, 1e-9), top = CGFloat(22 + index * 26)
                        var path = Path()
                        for (step, value) in values.enumerated() {
                            let at = CGPoint(x: size.width * CGFloat(step) / 120, y: top + 21 - 16 * CGFloat((value - low) / span))
                            if step == 0 { path.move(to: at) } else { path.addLine(to: at) }
                        }
                        context.fill(Path(CGRect(x: 0, y: top + 24, width: size.width, height: 1)), with: .color(Color.white.opacity(0.06)))
                        context.stroke(path, with: .color(Theme.violet), style: StrokeStyle(lineWidth: 1.5, lineJoin: .round))
                    }
                    let x = size.width * CGFloat(axis.share(bench.playhead ?? length))
                    context.fill(Path(CGRect(x: x - 0.75, y: 0, width: 1.5, height: size.height)), with: .color(Theme.ink))
                }
                .contentShape(Rectangle())
                .gesture(DragGesture(minimumDistance: 0).onChanged { drag in bench.seek(length * Double(min(max(drag.location.x / wide, 0), 1))) })
                .slides()
            }
        }
        .frame(height: high)
    }
}

/// An input that changes over a performance, at a moment of it: between two of its keys a number glides, and
/// everything else keeps the last. This is how the program reads the same keys.
enum BindingLanes {
    static func value(_ keys: [JSON], at seconds: Double, glides: Bool, names: [String] = []) -> Double {
        func amount(_ key: JSON) -> Double {
            let value = key["value"]
            if let on = value.boolValue { return on ? 1 : 0 }
            if let name = value.stringValue { return Double(names.firstIndex(of: name) ?? 0) }
            return value.doubleValue ?? 0
        }
        guard let first = keys.first else { return 0 }
        guard let after = keys.firstIndex(where: { ($0["at"].doubleValue ?? 0) > seconds }) else { return amount(keys[keys.count - 1]) }
        guard after > 0 else { return amount(first) }
        let last = keys[after - 1], next = keys[after], from = last["at"].doubleValue ?? 0, to = next["at"].doubleValue ?? 0
        guard glides, to > from else { return amount(last) }
        return amount(last) + (amount(next) - amount(last)) * (seconds - from) / (to - from)
    }
}
