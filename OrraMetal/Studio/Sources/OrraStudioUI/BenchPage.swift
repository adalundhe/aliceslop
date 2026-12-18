import AppKit
import OrraKit
import SwiftUI
import simd

/// The bench as Studio holds it: what is on it, its settings and its latest results.
@MainActor
@Observable
final class BenchStore {
    enum State: Equatable {
        case off
        case starting
        case on
        case failed(String)
    }

    private(set) var state = State.off
    private(set) var labs: [BenchLab] = []
    private(set) var results: [String: JSON] = [:]
    private(set) var methods: [MethodInfo] = []
    private(set) var problem = ""
    @ObservationIgnored private var client: RemoteClient?
    private let workspace: Workspace
    /// Changes not sent yet. A drag makes them faster than a lab works them out, so they are gathered
    /// and only the latest of each goes.
    @ObservationIgnored private var waiting: [String: JSONObject] = [:]
    @ObservationIgnored private var busy: Set<String> = []

    init(workspace: Workspace) {
        self.workspace = workspace
        // What was on it last time, so there is something to choose from before it is up.
        labs = FileManager.default.contents(atPath: workspace.studioHome + "/bench.json").flatMap { try? JSON.parse($0) }.map { ($0["labs"].arrayValue ?? []).compactMap(BenchLab.init) } ?? []
    }

    func start() {
        guard client == nil, state != .starting else { return }
        state = .starting
        let workspace = workspace
        DispatchQueue.global(qos: .userInitiated).async {
            let found = Result { try BenchService.attach(workspace, name: "Orra Studio", kind: "editor") }
            DispatchQueue.main.async { self.adopt(found) }
        }
    }

    private func adopt(_ found: Result<RemoteClient, Error>) {
        switch found {
        case .failure(let failure):
            state = .failed((failure as? RemoteError)?.message ?? failure.localizedDescription)
        case .success(let fresh):
            client = fresh
            fresh.onClose = { [weak self] in
                Task { @MainActor in
                    self?.client = nil
                    self?.state = .off
                }
            }
            send("rpc.describe", .object(JSONObject())) { [weak self] told in
                self?.methods = (told["methods"].arrayValue ?? []).compactMap { entry in
                    entry["name"].stringValue.map { MethodInfo(name: $0, summary: entry["summary"].stringValue ?? "", access: entry["access"].stringValue ?? "read", params: entry["params"]) }
                }
            }
            send("bench.labs", .object(JSONObject())) { [weak self] told in
                guard let self else { return }
                self.labs = (told["labs"].arrayValue ?? []).compactMap(BenchLab.init)
                self.state = .on
                try? told.pretty().write(toFile: self.workspace.studioHome + "/bench.json", atomically: true, encoding: .utf8)
            }
        }
    }

    private func send(_ method: String, _ params: JSON, then: @escaping (JSON) -> Void) {
        client?.call(method, params, timeout: 20) { [weak self] result in
            Task { @MainActor in
                switch result {
                case .success(let value):
                    self?.problem = ""
                    then(value)
                case .failure(let failure):
                    self?.problem = failure.message
                    then(.null)
                }
            }
        }
    }

    func lab(_ owner: String) -> BenchLab? { labs.first { $0.owner == owner } }
    func labs(for path: String) -> [BenchLab] { labs.filter { $0.module == path } }
    func labs(in category: String) -> [BenchLab] { labs.filter { $0.category == category } }
    var categories: [String] {
        let extra = labs.map(\.category).filter { !BenchLab.categories.contains($0) }.reduce(into: [String]()) { if !$0.contains($1) { $0.append($1) } }
        return (BenchLab.categories + extra).filter { category in labs.contains { $0.category == category } }
    }
    func setter(_ owner: String) -> MethodInfo? { methods.first { $0.name == owner + ".set" } }
    /// A lab's settings as properties: what its setter takes, with the values they have now.
    func settings(of owner: String) -> [Property] {
        setter(owner).map { Property.editable(schema: $0.params, values: results[owner] ?? .null) } ?? []
    }
    /// What a lab can be made to do, apart from reading and setting it.
    func actions(_ owner: String) -> [MethodInfo] {
        methods.filter { $0.name.hasPrefix(owner + ".") && $0.name != owner + ".get" && $0.name != owner + ".set" }
    }

    func read(_ owner: String) {
        guard state == .on, busy.insert(owner).inserted else { return }
        send(owner + ".get", .object(JSONObject())) { [weak self] told in self?.took(owner, told) }
    }

    func set(_ owner: String, _ field: String, _ value: JSON) {
        // Shown at once, and put right by the answer.
        if var known = results[owner]?.objectValue {
            known[field] = value
            results[owner] = .object(known)
        }
        waiting[owner, default: JSONObject()][field] = value
        flush(owner)
    }

    func act(_ method: MethodInfo, _ params: JSON = .object(JSONObject())) {
        let owner = String(method.name.split(separator: ".").first ?? "")
        send(method.name, params) { [weak self] told in if told.objectValue != nil { self?.results[owner] = told } }
    }

    private func flush(_ owner: String) {
        guard state == .on, let changes = waiting[owner], busy.insert(owner).inserted else { return }
        waiting[owner] = nil
        send(owner + ".set", .object(changes)) { [weak self] told in self?.took(owner, told) }
    }

    private func took(_ owner: String, _ told: JSON) {
        busy.remove(owner)
        // An answer that is behind a change still waiting would put the old value back for a moment.
        if waiting[owner] == nil, told.objectValue != nil { results[owner] = told }
        flush(owner)
    }
}

// MARK: - A lab

/// One subsystem at work, on a page of its own. Its settings are in the inspector, like everything else that
/// can be changed.
struct LabPage: View {
    let studio: Studio
    let owner: String
    let bench: BenchStore
    let navigator: StudioNavigator

    var body: some View {
        let lab = bench.lab(owner)
        ScrollView {
            VStack(alignment: .leading, spacing: 14) {
                HStack(spacing: 10) {
                    Text(lab?.title ?? "Bench").font(Theme.display(26)).foregroundStyle(Theme.ink).help(lab?.summary ?? "")
                    if let category = lab?.category, !category.isEmpty { Chip(text: category) }
                    Chip(text: "opt-in", tint: Theme.blue).help("Standalone offline bench lab (inactive in game runtime).")
                    if bench.state == .on { Chip(text: "running", tint: Theme.green, dot: true) }
                    Spacer(minLength: 0)
                    LabButtons(owner: owner, bench: bench)
                    // Only a module the tree has: a lab that names something else would lead to a page that says it is gone.
                    if let module = lab?.module, studio.systems.modules.contains(where: { $0.path == module }) {
                        PillButton(symbol: "shippingbox", title: "Module") { navigator.open(ObjectRef.named(.systems, "module", module)) }.help(module)
                    }
                }
                LabBench(owner: owner, bench: bench)
            }
            .padding(16)
        }
        .scrollIndicators(.never)
    }
}

/// What a lab can be told to do that needs no telling how much, and a way to hear what it made.
struct LabButtons: View {
    let owner: String
    let bench: BenchStore
    @State private var player: NSSound?

    var body: some View {
        if let file = bench.results[owner]?["soundFile"].stringValue {
            PillButton(symbol: "play.fill", title: "Play audio", prominent: true) {
                player?.stop()
                player = NSSound(contentsOfFile: file, byReference: false)
                player?.play()
            }
        }
        ForEach(bench.actions(owner).filter { $0.properties.isEmpty }) { method in
            PillButton(symbol: "arrow.counterclockwise", title: Property.name(String(method.name.split(separator: ".").last ?? "")).label) { bench.act(method) }.help(method.summary)
        }
    }
}

/// A lab at work, wherever it is shown: what it makes, what it measures, and the things it can be made to do.
/// Showing it starts the bench, and it is asked again for as long as it is on screen.
struct LabBench: View {
    let owner: String
    let bench: BenchStore
    /// How high what it draws is, for a place with less room than a page of its own.
    var canvas: CGFloat?

    var body: some View {
        let result = bench.results[owner] ?? .null
        VStack(alignment: .leading, spacing: 14) {
            switch bench.state {
            case .failed(let why):
                Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: why)
                PillButton(symbol: "arrow.clockwise", title: "Retry") { bench.start() }
            case .off, .starting:
                EmptyNote(symbol: "flask", text: "Starting Bench service…").frame(height: 240)
            case .on:
                if !bench.problem.isEmpty { Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: bench.problem) }
                if let said = result["problem"].stringValue { Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.amber, text: said) }
                content(result)
            }
        }
        .onAppear { bench.start() }
        .task(id: "\(owner)/\(bench.state == .on)") {
            guard bench.state == .on else { return }
            while !Task.isCancelled {
                bench.read(owner)
                // What moves by itself is looked at often. The rest only changes when it is set.
                let moving = bench.results[owner]?["running"].boolValue == true
                try? await Task.sleep(for: .milliseconds(moving ? 60 : 1500))
            }
        }
    }

    @ViewBuilder private func content(_ result: JSON) -> some View {
        let shapes = (result["shapes"].arrayValue ?? []).compactMap(GroundShape.init)
        if !shapes.isEmpty { SolidScene(shapes: shapes).frame(height: canvas ?? 380) }
        AnswerDrawings(answer: result, height: canvas ?? 320)
        measured(result)
        ForEach(lists(result), id: \.name) { list in RecordTable(title: list.name, records: list.records) }
        AnswerCharts(answer: result)
        ForEach(bench.actions(owner).filter { !$0.properties.isEmpty }) { method in
            ActionForm(method: method) { bench.act(method, $0) }
        }
    }

    /// The single values a lab measured, leaving out its settings.
    private func measured(_ result: JSON) -> some View {
        let settings = Set(bench.setter(owner)?.properties.map(\.name) ?? [])
        let shown = (result.objectValue?.members ?? []).filter { member in
            guard !settings.contains(member.key), !["problem", "soundFile"].contains(member.key) else { return false }
            switch member.value {
            case .object, .null: return false
            case .array(let items): return !items.isEmpty && items.allSatisfy { $0.stringValue != nil }
            default: return true
            }
        } + (result.objectValue?.members ?? []).filter { !settings.contains($0.key) && $0.key != "figure" }.flatMap { member in
            // A small group of counts, such as the faults a batch of fights was watched for.
            (member.value.objectValue?.members ?? []).filter { ($0.value.doubleValue ?? 0) != 0 }.map { JSONObject.Member(key: $0.key, value: $0.value) }
        }
        return FlowLayout(spacing: 8) {
            ForEach(Array(shown.enumerated()), id: \.offset) { _, member in
                let named = Property.name(member.key)
                let text = member.value.arrayValue.map { $0.compactMap(\.stringValue).joined(separator: ", ") } ?? Property.large(member.value) ?? Property.text(member.value, unit: named.unit)
                VStack(alignment: .leading, spacing: 1) {
                    HStack(alignment: .firstTextBaseline, spacing: 4) {
                        Text(text).font(Theme.display(18)).foregroundStyle(Theme.ink).monospacedDigit()
                        if !named.unit.isEmpty, member.value.doubleValue != nil { Text(named.unit).font(Theme.label(11)).foregroundStyle(Theme.muted) }
                    }
                    Text(named.label).font(Theme.label(11)).foregroundStyle(Theme.muted)
                }
                .padding(.horizontal, 12).padding(.vertical, 8)
                .background(RoundedRectangle(cornerRadius: 11, style: .continuous).fill(Theme.raised))
            }
        }
    }

    private func lists(_ result: JSON) -> [(name: String, records: [JSON])] {
        (result.objectValue?.members ?? []).compactMap { member in
            guard !["shapes", "charts", "swatches"].contains(member.key), let items = member.value.arrayValue, items.first?.objectValue != nil else { return nil }
            return (Property.name(member.key).label, items)
        }
    }
}

/// The figure and the swatches of an answer, when it has them.
struct AnswerDrawings: View {
    let answer: JSON
    var height: CGFloat = 320

    var body: some View {
        if !answer["figure"].isNull { FigureView(figure: answer["figure"]).frame(height: height) }
        if let patches = answer["swatches"].arrayValue, !patches.isEmpty { Swatches(patches: patches) }
    }
}

/// The charts of an answer, when it has them.
struct AnswerCharts: View {
    let answer: JSON

    var body: some View {
        let charts = (answer["charts"].arrayValue ?? []).compactMap(CurveData.init)
        if charts.count == 1 {
            CurveChart(data: charts[0])
        } else if !charts.isEmpty {
            let names = charts.contains(where: CurveChart.named)
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 320), spacing: 12, alignment: .top)], spacing: 12) {
                ForEach(Array(charts.enumerated()), id: \.offset) { _, chart in CurveChart(data: chart, namesRoom: names) }
            }
        }
    }
}

/// Something that can be done and has to be told how much.
struct ActionForm: View {
    let method: MethodInfo
    /// Parameters that whoever shows the form fills in.
    var hidden: Set<String> = []
    let run: (JSON) -> Void
    @State private var values = JSONObject()

    private var fields: [(name: String, schema: JSON)] { method.properties.filter { !hidden.contains($0.name) } }

    var body: some View {
        FlowLayout(spacing: 12) {
            Text(Property.name(String(method.name.split(separator: ".").last ?? "")).label).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).frame(height: 30)
            ForEach(fields, id: \.name) { field in
                let named = Property.name(field.name)
                let choices = enumChoices(field.schema)
                let schemaType = field.schema["type"].stringValue
                HStack(spacing: 6) {
                    Text(named.label).font(Theme.label(12)).foregroundStyle(Theme.text)
                    if !choices.isEmpty {
                        let fallback = defaultEnumChoice(field.schema, choices: choices)
                        Picker("", selection: Binding(
                            get: { values[field.name]?.stringValue ?? fallback },
                            set: { values[field.name] = .string($0) }
                        )) {
                            ForEach(choices, id: \.self) { option in
                                Text(option).tag(option)
                            }
                        }
                        .labelsHidden()
                        .pickerStyle(.menu)
                        .frame(minWidth: 110)
                    } else if schemaType == "boolean" {
                        let fallback = field.schema["default"].boolValue ?? false
                        Toggle("", isOn: Binding(
                            get: { values[field.name]?.boolValue ?? fallback },
                            set: { values[field.name] = .bool($0) }
                        ))
                        .labelsHidden()
                        .toggleStyle(.switch)
                    } else if schemaType == "string" {
                        let fallback = field.schema["default"].stringValue ?? ""
                        TextField("", text: Binding(
                            get: { values[field.name]?.stringValue ?? fallback },
                            set: { values[field.name] = .string($0) }
                        ))
                        .textFieldStyle(.roundedBorder)
                        .frame(width: 140)
                    } else {
                        let least = field.schema["minimum"].doubleValue ?? 0, most = field.schema["maximum"].doubleValue ?? 1
                        NumberField(value: values[field.name]?.doubleValue ?? start(field.schema), range: least...most, integer: schemaType == "integer", alignment: .trailing) {
                            values[field.name] = schemaType == "integer" ? JSON(Int($0.rounded())) : JSON($0)
                        }
                        .frame(width: 84)
                        if !named.unit.isEmpty { Text(named.unit).font(Theme.label(11)).foregroundStyle(Theme.muted) }
                    }
                }
                .frame(height: 30)
                .help(field.schema["description"].stringValue ?? "")
            }
            PillButton(symbol: "bolt.fill", title: "Run", prominent: true) {
                var sent = values
                for field in fields where sent[field.name] == nil {
                    sent[field.name] = defaultValue(for: field.schema)
                }
                run(.object(sent))
            }
        }
        .help(method.summary)
        .padding(12)
        .frame(maxWidth: .infinity, alignment: .leading)
        .card()
    }

    private func enumChoices(_ schema: JSON) -> [String] {
        (schema["enum"].arrayValue ?? []).compactMap(\.stringValue)
    }

    private func defaultEnumChoice(_ schema: JSON, choices: [String]) -> String {
        if let usual = schema["default"].stringValue, choices.contains(usual) { return usual }
        return choices.first ?? ""
    }

    private func defaultValue(for schema: JSON) -> JSON {
        let choices = enumChoices(schema)
        if !choices.isEmpty {
            return .string(defaultEnumChoice(schema, choices: choices))
        }
        switch schema["type"].stringValue {
        case "boolean":
            return .bool(schema["default"].boolValue ?? false)
        case "string":
            return .string(schema["default"].stringValue ?? "")
        case "integer":
            return JSON(Int(start(schema).rounded()))
        default:
            return JSON(start(schema))
        }
    }

    /// What the method itself suggests. Failing that, nothing at all when that is allowed, and otherwise a
    /// tenth of the way through the limits: enough to see, and far from the most.
    private func start(_ schema: JSON) -> Double {
        if let usual = schema["default"].doubleValue { return usual }
        let least = schema["minimum"].doubleValue ?? 0, most = schema["maximum"].doubleValue ?? 1
        return least < 0 && most > 0 ? 0 : (least + (most - least) * 0.1).rounded()
    }
}

/// A list of records a lab answered with.
private struct RecordTable: View {
    let title: String
    let records: [JSON]

    var body: some View {
        let columns = (records.first?.objectValue?.members ?? []).map(\.key).filter { key in records.contains { !$0[key].isNull } }
        VStack(alignment: .leading, spacing: 6) {
            Text(title).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
            Grid(alignment: .leading, horizontalSpacing: 22, verticalSpacing: 6) {
                GridRow {
                    ForEach(columns, id: \.self) { key in
                        let named = Property.name(key)
                        Text(named.unit.isEmpty ? named.label : "\(named.label), \(named.unit)").font(Theme.label(11)).foregroundStyle(Theme.muted)
                    }
                }
                ForEach(Array(records.enumerated()), id: \.offset) { _, record in
                    GridRow {
                        ForEach(columns, id: \.self) { key in
                            Text(Property.text(record[key])).font(Theme.label(13)).foregroundStyle(record[key].boolValue == false ? Theme.amber : Theme.text).monospacedDigit()
                        }
                    }
                }
            }
        }
        .padding(14)
        .card()
    }
}

/// Colours before and after, side by side.
private struct Swatches: View {
    let patches: [JSON]

    private func colour(_ text: String?) -> Color {
        Color(hex: UInt32((text ?? "").dropFirst(), radix: 16) ?? 0)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("Before and after").font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 92), spacing: 8)], spacing: 10) {
                ForEach(Array(patches.enumerated()), id: \.offset) { _, patch in
                    VStack(alignment: .leading, spacing: 4) {
                        HStack(spacing: 0) {
                            colour(patch["before"].stringValue)
                            colour(patch["after"].stringValue)
                        }
                        .frame(height: 54)
                        .clipShape(RoundedRectangle(cornerRadius: 8, style: .continuous))
                        Text(patch["name"].stringValue ?? "").font(Theme.label(11)).foregroundStyle(Theme.text).lineLimit(1)
                    }
                    .help("\(patch["before"].stringValue ?? "") → \(patch["after"].stringValue ?? "")")
                }
            }
        }
        .padding(14)
        .card()
    }
}

// MARK: - Drawings

/// A flat drawing a lab answered with: areas, lines and dots in one unit, shown as large as fits.
struct FigureView: View {
    let figure: JSON

    private struct Mark {
        let shape: String
        let tone: String
        let name: String
        let points: [SIMD2<Double>]
    }

    private static func tint(_ tone: String) -> Color {
        switch tone {
        case "ground": return Color(hex: 0x171B24)
        case "solid": return Color(hex: 0x667086)
        case "glass": return Color(hex: 0x7FB8FF)
        default: return CurveChart.tint(tone) ?? Theme.muted
        }
    }

    private var marks: [Mark] {
        (figure["marks"].arrayValue ?? []).map { entry in
            Mark(
                shape: entry["shape"].stringValue ?? "line", tone: entry["tone"].stringValue ?? "quiet", name: entry["name"].stringValue ?? "",
                points: (entry["points"].arrayValue ?? []).compactMap { point in
                    let at = (point.arrayValue ?? []).compactMap(\.doubleValue)
                    return at.count == 2 ? SIMD2(at[0], at[1]) : nil
                })
        }
    }

    var body: some View {
        let marks = marks
        let named = marks.filter { $0.shape == "line" && !$0.name.isEmpty }
        VStack(alignment: .leading, spacing: 6) {
            if !named.isEmpty {
                HStack(spacing: 14) {
                    // The lines are drawn last first, so that the first lies on top.
                    ForEach(Array(named.reversed().enumerated()), id: \.offset) { _, mark in
                        HStack(spacing: 6) {
                            Capsule().fill(FigureView.tint(mark.tone)).frame(width: 14, height: 3)
                            Text(mark.name).font(Theme.label(11)).foregroundStyle(Theme.text)
                        }
                    }
                    Spacer(minLength: 0)
                }
            }
            Canvas { context, size in draw(marks, context, size) }
        }
        .padding(12)
        .background(RoundedRectangle(cornerRadius: 14, style: .continuous).fill(Color(hex: 0x0C0F15)))
    }

    private func draw(_ marks: [Mark], _ context: GraphicsContext, _ size: CGSize) {
        let all = marks.flatMap(\.points)
        guard let first = all.first else { return }
        let low = all.reduce(first) { simd_min($0, $1) }, high = all.reduce(first) { simd_max($0, $1) }
        let span = simd_max(high - low, SIMD2(repeating: 1e-6))
        let pad = 18.0
        let scale = min((Double(size.width) - 2 * pad) / span.x, (Double(size.height) - 2 * pad) / span.y)
        let middle = (low + high) / 2
        func place(_ at: SIMD2<Double>) -> CGPoint {
            CGPoint(x: Double(size.width) / 2 + (at.x - middle.x) * scale, y: Double(size.height) / 2 - (at.y - middle.y) * scale)
        }
        for mark in marks {
            let tint = FigureView.tint(mark.tone)
            var path = Path()
            switch mark.shape {
            case "area":
                path.addLines(mark.points.map(place))
                path.closeSubpath()
                context.fill(path, with: .color(tint.opacity(mark.tone == "glass" ? 0.2 : 1)))
                if mark.tone == "glass" { context.stroke(path, with: .color(tint.opacity(0.9)), lineWidth: 1.2) }
            case "dot":
                guard let at = mark.points.first.map(place) else { continue }
                context.fill(Path(ellipseIn: CGRect(x: at.x - 6, y: at.y - 6, width: 12, height: 12)), with: .color(Color(hex: 0x0C0F15)))
                context.fill(Path(ellipseIn: CGRect(x: at.x - 4.5, y: at.y - 4.5, width: 9, height: 9)), with: .color(mark.tone == "quiet" ? Theme.ink : tint))
                // Above the dot and on a ground of its own, since lines start and end at dots.
                let name = context.resolve(Text(mark.name).font(Theme.label(11, .medium)).foregroundStyle(Theme.ink))
                let box = name.measure(in: size)
                let over = CGPoint(x: min(max(at.x, box.width / 2 + 4), size.width - box.width / 2 - 4), y: at.y < box.height + 16 ? at.y + 18 : at.y - 18)
                context.fill(
                    Path(roundedRect: CGRect(x: over.x - box.width / 2 - 5, y: over.y - box.height / 2 - 2, width: box.width + 10, height: box.height + 4), cornerRadius: 5),
                    with: .color(Color(hex: 0x0C0F15).opacity(0.8)))
                context.draw(name, at: over, anchor: .center)
            default:
                path.addLines(mark.points.map(place))
                context.stroke(path, with: .color(tint.opacity(mark.tone == "quiet" ? 0.5 : 0.95)), style: StrokeStyle(lineWidth: mark.name.isEmpty ? 1.2 : 2.5, lineCap: .round, lineJoin: .round))
            }
        }
        // A round length to measure it by.
        let lengths = [0.1, 0.2, 0.5, 1, 2, 5, 10, 20, 50, 100]
        if let length = lengths.last(where: { $0 * scale <= 110 }) {
            let y = Double(size.height) - 6
            context.fill(Path(CGRect(x: 4, y: y, width: length * scale, height: 2)), with: .color(Theme.text))
            context.draw(Text("\(Property.trimmed(length)) \(figure["unit"].stringValue ?? "")").font(Theme.label(10)).foregroundStyle(Theme.text), at: CGPoint(x: 4, y: y - 8), anchor: .leading)
        }
    }
}

/// Solid shapes in three dimensions, to walk round by dragging. Whatever moves is gold, and goes grey
/// when the solver has put it to sleep.
struct SolidScene: View {
    let shapes: [GroundShape]
    @State private var yaw = 0.7
    @State private var tilt = 0.32
    @State private var zoom = 1.0
    @State private var held: (yaw: Double, tilt: Double)?
    /// How large the scene was when it was first seen, so that it does not breathe as things move.
    @State private var reach = 0.0

    private static let faces: [(normal: SIMD3<Double>, corners: [SIMD3<Double>])] = [
        (SIMD3(0, 0, 1), [SIMD3(-1, -1, 1), SIMD3(1, -1, 1), SIMD3(1, 1, 1), SIMD3(-1, 1, 1)]),
        (SIMD3(0, 0, -1), [SIMD3(-1, -1, -1), SIMD3(-1, 1, -1), SIMD3(1, 1, -1), SIMD3(1, -1, -1)]),
        (SIMD3(1, 0, 0), [SIMD3(1, -1, -1), SIMD3(1, 1, -1), SIMD3(1, 1, 1), SIMD3(1, -1, 1)]),
        (SIMD3(-1, 0, 0), [SIMD3(-1, -1, -1), SIMD3(-1, -1, 1), SIMD3(-1, 1, 1), SIMD3(-1, 1, -1)]),
        (SIMD3(0, 1, 0), [SIMD3(-1, 1, -1), SIMD3(-1, 1, 1), SIMD3(1, 1, 1), SIMD3(1, 1, -1)]),
        (SIMD3(0, -1, 0), [SIMD3(-1, -1, -1), SIMD3(1, -1, -1), SIMD3(1, -1, 1), SIMD3(-1, -1, 1)]),
    ]

    /// How far the things that move reach from the middle, in metres.
    private var extent: Double {
        let moving = shapes.filter { $0.kind != "static" }
        return max((moving.isEmpty ? shapes : moving).map { max(abs($0.centre.x), abs($0.centre.y), $0.centre.z) + simd_reduce_max($0.half) }.max() ?? 1, 1)
    }

    var body: some View {
        Canvas { context, size in draw(context, size) }
            .background(Color(hex: 0x0C0F15))
            .clipShape(RoundedRectangle(cornerRadius: 14, style: .continuous))
            .contentShape(Rectangle())
            .gesture(
                DragGesture()
                    .onChanged { drag in
                        let start = held ?? (yaw, tilt)
                        if held == nil { held = start }
                        yaw = start.yaw - drag.translation.width / 160
                        tilt = min(max(start.tilt + drag.translation.height / 220, 0.02), 1.45)
                    }
                    .onEnded { _ in held = nil }
            )
            .gesture(MagnifyGesture().onChanged { zoom = min(max($0.magnification, 0.3), 5) })
            .grabbable(held != nil)
            .onAppear { reach = extent }
            .onChange(of: shapes.count) { reach = extent }
            .help("Drag to orbit. Pinch to zoom.")
    }

    private func draw(_ context: GraphicsContext, _ size: CGSize) {
        let reach = reach > 0 ? reach : extent
        let target = SIMD3(0, 0, reach * 0.47)
        let away = reach * 2.1 / zoom
        let eye = target + away * SIMD3(cos(yaw) * cos(tilt), sin(yaw) * cos(tilt), sin(tilt))
        let forward = simd_normalize(target - eye)
        let right = simd_normalize(simd_cross(forward, SIMD3(0, 0, 1)))
        let up = simd_cross(right, forward)
        let lens = Double(size.height) * 1.35
        func project(_ at: SIMD3<Double>) -> CGPoint? {
            let from = at - eye
            let depth = simd_dot(from, forward)
            guard depth > 0.05 else { return nil }
            return CGPoint(x: Double(size.width) / 2 + lens * simd_dot(from, right) / depth, y: Double(size.height) / 2 - lens * simd_dot(from, up) / depth)
        }
        // The ground is a grid: a slab forty metres across would hide whatever it was drawn over.
        if shapes.contains(where: { $0.kind == "static" && $0.half.x > 10 }) {
            var lines = Path()
            let side = max((reach / 4).rounded(), 1), count = 6
            for step in -count...count {
                let at = Double(step) * side, far = Double(count) * side
                for (a, b) in [(SIMD3(at, -far, 0), SIMD3(at, far, 0)), (SIMD3(-far, at, 0), SIMD3(far, at, 0))] {
                    guard let from = project(a), let to = project(b) else { continue }
                    lines.move(to: from)
                    lines.addLine(to: to)
                }
            }
            context.stroke(lines, with: .color(Color.white.opacity(0.09)), lineWidth: 1)
        }
        let light = simd_normalize(SIMD3(0.45, -0.35, 0.82))
        for shape in shapes.filter({ $0.half.x <= 10 }).sorted(by: { simd_distance($0.centre, eye) > simd_distance($1.centre, eye) }) {
            let base = shape.kind == "static" ? SIMD3(0.36, 0.40, 0.48) : shape.asleep ? SIMD3(0.46, 0.50, 0.58) : SIMD3(0.92, 0.77, 0.55)
            for face in SolidScene.faces {
                let normal = shape.rotation.act(face.normal)
                let middle = shape.centre + shape.rotation.act(face.normal * shape.half)
                guard simd_dot(normal, eye - middle) > 0 else { continue }
                let corners = face.corners.compactMap { project(shape.centre + shape.rotation.act($0 * shape.half)) }
                guard corners.count == 4 else { continue }
                var path = Path()
                path.addLines(corners)
                path.closeSubpath()
                let lit = base * (0.42 + 0.58 * max(simd_dot(normal, light), 0))
                context.fill(path, with: .color(Color(.sRGB, red: lit.x, green: lit.y, blue: lit.z, opacity: 1)))
                context.stroke(path, with: .color(Color.black.opacity(0.35)), lineWidth: 0.8)
            }
        }
    }
}

extension Studio {
    func inspectLab(_ ref: ObjectRef) -> Inspection? {
        guard let lab = bench.lab(ref.key) else { return Inspection(kind: "Bench", title: ref.title) }
        var found = Inspection(kind: "Bench", title: lab.title, subtitle: lab.category)
        found.note = lab.summary
        found.marks = bench.state == .on ? [("live", Theme.green)] : []
        found.properties = bench.settings(of: lab.owner)
        found.change = { [bench] property, value in bench.set(lab.owner, property.id, value) }
        return found
    }
}
