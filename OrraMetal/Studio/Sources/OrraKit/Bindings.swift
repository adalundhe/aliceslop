import Foundation

// The engine's subsystems, each run by itself. Most of them are plain libraries that no game and no lab calls,
// and a small program runs any of them from a short binding that says which call to make. It answers in the
// engine's own names and units, and says what can be set, between which limits and starting where, so nothing
// here knows what any subsystem is.

/// The program that runs the bindings. Whoever wants it starts it, and it ends by itself some minutes after the
/// last client has gone.
public enum BindingService {
    public static func socket(_ workspace: Workspace) -> String { workspace.helper("orra-bind", socket: "bind.sock").socket }
    public static func binary(_ workspace: Workspace) -> String { workspace.helper("orra-bind", socket: "bind.sock").program }
    public static func log(_ workspace: Workspace) -> String { workspace.path("Saved/OrraMetal/Studio/bind.log") }

    /// Where the bindings are written.
    public static let folder = "OrraMetal/Studio/Bench/Bindings"

    /// A connection to the program, which is started first when it is not up. It can take a moment, so it is
    /// never called on the main thread.
    public static func attach(_ workspace: Workspace, name: String, kind: String) throws -> RemoteClient {
        try HelperProcess.attach(
            binary: binary(workspace), socket: socket(workspace), log: log(workspace), root: workspace.path(""), name: name, kind: kind, called: "Binding host")
    }

    /// Why a subsystem has no binding, in the words of whoever looked, by the id the engine's index gives it.
    /// The reasons are kept beside the bindings, in every file there whose name begins with "Unbound".
    public static func unbound(_ workspace: Workspace) -> [String: String] {
        let home = workspace.path(folder)
        let files = ((try? FileManager.default.contentsOfDirectory(atPath: home)) ?? []).filter { $0.hasPrefix("Unbound") && $0.hasSuffix(".json") }.sorted()
        var out: [String: String] = [:]
        for file in files {
            guard let data = FileManager.default.contents(atPath: home + "/" + file), let reasons = try? JSON.parse(data) else { continue }
            for member in reasons.objectValue?.members ?? [] {
                if let reason = member.value.stringValue, !reason.isEmpty { out[member.key] = reason }
            }
        }
        return out
    }

    /// The engine index's id of a header: "OrraMetal/Engine/Graph/Spring.hpp" is "Graph/Spring".
    public static func id(of header: String) -> String {
        let root = "OrraMetal/Engine/"
        let path = header.hasPrefix(root) ? String(header.dropFirst(root.count)) : header
        return (path as NSString).deletingPathExtension
    }
}

/// One thing of a subsystem that can be run by itself.
public struct SystemBinding: Identifiable, Equatable, Sendable {
    /// The index's id of its header. A further binding of the same header has its own name after a "#".
    public let id: String
    public let header: String
    /// What is seen, as a short noun phrase.
    public let about: String
    /// The name of a further binding of one header, and empty for the first.
    public let part: String
    /// Further headers it truly runs.
    public let also: [String]
    /// Whether it moves over time, so that running it is a performance.
    public let moves: Bool
    /// What the machine has to have for it, such as a GPU.
    public let needs: String
    /// What is wrong with the binding itself, when it cannot be run.
    public let fault: String

    public init?(_ entry: JSON) {
        guard let id = entry["id"].stringValue, let header = entry["header"].stringValue else { return nil }
        self.id = id
        self.header = header
        about = entry["about"].stringValue ?? ""
        part = entry["part"].stringValue ?? ""
        also = (entry["also"].arrayValue ?? []).compactMap(\.stringValue)
        moves = entry["state"].boolValue ?? false
        needs = entry["needs"].stringValue ?? ""
        fault = entry["fault"].stringValue ?? ""
    }

    /// Every header it runs, the one it is about first.
    public var headers: [String] { [header] + also }
}

/// A file of bindings that is not in the program, and the first thing the compiler said about it.
public struct UnbuiltBindings: Identifiable, Equatable, Sendable {
    public let file: String
    public let problem: String
    /// The headers it binds.
    public let headers: [String]
    public var id: String { file }

    public init?(_ entry: JSON) {
        guard let file = entry["file"].stringValue else { return nil }
        self.file = file
        problem = entry["problem"].stringValue ?? ""
        headers = (entry["headers"].arrayValue ?? []).compactMap(\.stringValue)
    }
}

// MARK: - What a binding is made of

/// What goes into a binding and what comes out of it, as rules: read from the engine's own types by the
/// compiler, and from its loaders for a config's limits.
public struct BindingCard: Equatable, Sendable {
    /// A range of one number that goes in.
    public struct Span: Equatable, Sendable {
        public let name: String
        public let from: Double
        public let to: Double
    }

    /// A preset of the engine's library that changes the config.
    public struct Preset: Identifiable, Equatable, Sendable {
        public let id: String
        public let title: String
    }

    /// The subsystem's config: its own keys, each with the value the project gives it.
    public struct Config: Equatable, Sendable {
        /// The engine's name for the struct, and the file it is read from, from the repository's root.
        public let type: String
        public let file: String
        public let fields: [StageField]
        public let presets: [Preset]
        /// Why it could not be read, or why the project's presets are not in it.
        public let fault: String
    }

    /// An input that changes while something is performed: its value at times.
    public struct Lane: Equatable, Sendable {
        public let name: String
        public let keys: [JSON]
    }

    /// What a list of numbers runs along, from its first to its last.
    public struct Axis: Equatable, Sendable {
        public let stem: String
        public let unit: String
        public let first: Double
        public let last: Double
    }

    /// What is put before a config's key where it stands beside the inputs, in a chart's name for one.
    public static let config = "config."

    public let inputs: [StageField]
    public let config: Config?
    /// The rules of what comes out, as a schema.
    public let answers: JSON
    /// The inputs the binding charts, limits or changes over time, which are the ones to show first.
    public let head: [String]
    /// What the first chart runs along. Nothing for what is performed, and for an answer that is a line itself.
    public let sweep: Span?
    /// How long a performance lasts, and its steps a second.
    public let seconds: Double
    public let rate: Double
    public let lanes: [Lane]
    public let axes: [String: Axis]

    public init?(_ told: JSON) {
        guard told["input"].objectValue != nil, told["answer"].objectValue != nil else { return nil }
        inputs = BindingCard.fields(told["input"])
        answers = told["answer"]
        head = (told["head"].arrayValue ?? []).compactMap(\.stringValue)
        if told["config"].objectValue != nil {
            let about = told["config"]
            config = Config(
                type: about["type"].stringValue ?? "", file: about["file"].stringValue ?? "", fields: BindingCard.fields(about["rules"]),
                presets: (about["presets"].arrayValue ?? []).compactMap { entry in
                    entry["id"].stringValue.map { Preset(id: $0, title: entry["title"].stringValue ?? $0) }
                }, fault: about["fault"].stringValue ?? "")
        } else {
            config = nil
        }
        if let name = told["sweep"]["name"].stringValue, let from = told["sweep"]["from"].doubleValue, let to = told["sweep"]["to"].doubleValue {
            sweep = Span(name: name, from: from, to: to)
        } else {
            sweep = nil
        }
        seconds = told["run"]["seconds"].doubleValue ?? 0
        rate = told["run"]["rate"].doubleValue ?? 0
        lanes = (told["over"].objectValue?.members ?? []).map { Lane(name: $0.key, keys: $0.value.arrayValue ?? []) }
        axes = (told["axes"].objectValue?.members ?? []).reduce(into: [:]) { out, member in
            guard let first = member.value["first"].doubleValue, let last = member.value["last"].doubleValue else { return }
            out[member.key] = Axis(stem: member.value["stem"].stringValue ?? "", unit: member.value["unit"].stringValue ?? "", first: first, last: last)
        }
    }

    private static func fields(_ rules: JSON) -> [StageField] {
        (rules["properties"].objectValue?.members ?? []).map { StageField(name: $0.key, rule: $0.value) }
    }

    /// The rule at the end of a dotted name, under the rules of a struct: a record's own, or those of one entry of a
    /// list.
    public static func rule(_ name: String, in rules: JSON) -> JSON {
        name.split(separator: ".").reduce(rules) { $0["properties"][String($1)] }
    }

    /// Something that goes in, by the name a chart gives it: a field of the input, or one of the config's under
    /// "config.". A part of a vector, such as "raw.x", is that part's.
    public func input(_ name: String) -> StageField? {
        let own = name.hasPrefix(BindingCard.config) ? String(name.dropFirst(BindingCard.config.count)) : name
        let fields = own == name ? inputs : config?.fields ?? []
        let pieces = own.split(separator: ".").map(String.init)
        guard let head = pieces.first, let top = fields.first(where: { $0.name == head }) else { return nil }
        if pieces.count == 1 { return top }
        let found = BindingCard.rule(pieces.dropFirst().joined(separator: "."), in: top.rule)
        if !found.isNull { return StageField(name: own, rule: found) }
        // One of the numbers of a vector.
        let vector = pieces.count == 2 ? top.rule : BindingCard.rule(pieces.dropFirst().dropLast().joined(separator: "."), in: top.rule)
        guard case .vector(let parts) = StageField(name: own, rule: vector).form, let at = ["x", "y", "z", "w"].firstIndex(of: pieces[pieces.count - 1]), at < parts else { return nil }
        return StageField(name: own, rule: vector["items"])
    }

    /// The rule of a number that comes out, by its curve's name. A part of a vector has the vector's, and how long
    /// a list is has none.
    public func answer(_ name: String) -> JSON {
        let own = BindingCard.rule(name, in: answers)
        guard own.isNull, let dot = name.lastIndex(of: "."), ["x", "y", "z", "w"].contains(String(name[name.index(after: dot)...])) else { return own }
        let vector = BindingCard.rule(String(name[..<dot]), in: answers)
        return vector["items"].isNull || vector["minItems"].isNull ? .null : vector
    }
}

// MARK: - What comes out

/// One number of an answer along a chart: what it is at each place, or the one value it has at all of them. A
/// place where the engine gave no number has none.
public struct BindingSeries: Identifiable, Equatable, Sendable {
    public let name: String
    private let values: [Double?]
    /// Whether it is the same everywhere, and so says nothing as a curve.
    public let steady: Bool
    public var id: String { name }

    public init(name: String, values: [Double?]) {
        self.name = name
        self.values = values
        steady = false
    }

    public init(name: String, steady value: Double?) {
        self.name = name
        values = [value]
        steady = true
    }

    public func at(_ place: Int) -> Double? {
        if steady { return values.first ?? nil }
        return values.indices.contains(place) ? values[place] : nil
    }

    /// The least and the most of it, when it has any number at all.
    public var span: ClosedRange<Double>? {
        let found = values.compactMap { $0 }
        guard let low = found.min(), let high = found.max() else { return nil }
        return low...high
    }
}

/// Every number of an answer along one of the things that go in, or over the seconds of a performance.
public struct BindingCurves: Equatable, Sendable {
    /// Why there is no answer over a part of the chart, in the engine's words.
    public struct Refusal: Equatable, Sendable {
        public let message: String
        public let from: Double
        public let to: Double
    }

    public let along: String
    /// The value the input has now.
    public let now: Double?
    public let x: [Double]
    /// Whether its places are equal factors apart, and not equal steps.
    public let log: Bool
    public let series: [BindingSeries]
    public let refusals: [Refusal]
    /// How far it got, for a run that was stopped: so many places of so many, or so many seconds of so many.
    public let reached: Double?
    public let wanted: Double?

    public init?(_ told: JSON) {
        guard let along = told["along"].stringValue, let x = told["x"].arrayValue?.compactMap(\.doubleValue), x.count == told["x"].arrayValue?.count else { return nil }
        self.along = along
        self.x = x
        now = told["now"].doubleValue
        log = told["log"].boolValue ?? false
        series = (told["values"].objectValue?.members ?? []).map { member in
            if let each = member.value.arrayValue { return BindingSeries(name: member.key, values: each.map(\.doubleValue)) }
            return BindingSeries(name: member.key, steady: member.value.doubleValue)
        }
        refusals = (told["faults"].arrayValue ?? []).compactMap { entry in
            guard let message = entry["message"].stringValue, let from = entry["from"].doubleValue, let to = entry["to"].doubleValue else { return nil }
            return Refusal(message: message, from: from, to: to)
        }
        reached = told["stopped"]["reached"].doubleValue
        wanted = told["stopped"]["of"].doubleValue
    }

    /// Lines over places of their own, as an answer's lists are drawn.
    public init(x: [Double], series: [BindingSeries]) {
        along = ""
        now = nil
        self.x = x
        log = false
        self.series = series
        refusals = []
        reached = nil
        wanted = nil
    }

    /// The place nearest to a value.
    public func place(near value: Double) -> Int? {
        x.indices.min { abs(x[$0] - value) < abs(x[$1] - value) }
    }
}

/// One number of an answer over two of the things that go in, a row after a row from the lowest.
public struct BindingGrid: Equatable, Sendable {
    public let along: String
    public let against: String
    public let number: String
    public let x: [Double]
    public let y: [Double]
    public let logAlong: Bool
    public let logAgainst: Bool
    /// Where the two inputs stand now.
    public let now: (along: Double, against: Double)?
    private let values: [Double?]
    /// The least and the most in it, and nothing when the engine gave no number anywhere.
    public let span: ClosedRange<Double>?

    public init?(_ told: JSON) {
        guard let along = told["along"].stringValue, let against = told["against"].stringValue, let number = told["number"].stringValue,
            let x = told["x"].arrayValue?.compactMap(\.doubleValue), let y = told["y"].arrayValue?.compactMap(\.doubleValue), let cells = told["values"].arrayValue,
            !x.isEmpty, !y.isEmpty, cells.count == x.count * y.count
        else { return nil }
        self.along = along
        self.against = against
        self.number = number
        self.x = x
        self.y = y
        logAlong = told["logAlong"].boolValue ?? false
        logAgainst = told["logAgainst"].boolValue ?? false
        values = cells.map(\.doubleValue)
        if let first = told["now"][0].doubleValue, let second = told["now"][1].doubleValue { now = (first, second) } else { now = nil }
        if let least = told["least"].doubleValue, let most = told["most"].doubleValue, least <= most { span = least...most } else { span = nil }
    }

    public func value(column: Int, row: Int) -> Double? {
        x.indices.contains(column) && y.indices.contains(row) ? values[row * x.count + column] : nil
    }

    /// Where a value lies between the least and the most. What is the same everywhere lies in the middle.
    public func share(_ value: Double) -> Double {
        guard let span, span.upperBound > span.lowerBound else { return 0.5 }
        return min(max((value - span.lowerBound) / (span.upperBound - span.lowerBound), 0), 1)
    }

    public static func == (one: BindingGrid, other: BindingGrid) -> Bool {
        one.along == other.along && one.against == other.against && one.number == other.number && one.x == other.x && one.y == other.y && one.values == other.values
            && one.now?.along == other.now?.along && one.now?.against == other.now?.against
    }
}

/// What a binding answered: everything that came out, and what was asked of it besides.
public struct BindingAnswer: Equatable, Sendable {
    /// Something the engine would not do, in its own words, and which answer it was about when it was one.
    public struct Fault: Equatable, Sendable {
        public let message: String
        public let name: String
    }

    /// Everything that came out, by the engine's names.
    public let values: JSON
    public let faults: [Fault]
    /// How long the lists are that were cut, by their names.
    public let cut: [String: Int]
    /// The binding's own drawing, when it has one: flat, or bodies in space.
    public let figure: JSON
    public let shapes: JSON
    public let curves: BindingCurves?
    public let grid: BindingGrid?
    /// The config it ran with, by the keys of its file.
    public let config: JSON

    public init?(_ told: JSON) {
        guard told["answer"].objectValue != nil else { return nil }
        values = told["answer"]
        faults = (told["faults"].arrayValue ?? []).compactMap { entry in
            entry["message"].stringValue.map { Fault(message: $0, name: entry["name"].stringValue ?? "") }
        }
        cut = (told["cut"].objectValue?.members ?? []).reduce(into: [:]) { out, member in out[member.key] = member.value.intValue.map(Int.init) }
        figure = told["figure"]
        shapes = told["shapes"]
        curves = BindingCurves(told["curves"])
        grid = BindingGrid(told["grid"])
        config = told["config"]
    }
}

// MARK: - What is asked

/// What a person has set on a binding, and what they want to see of it. Only what differs from where the binding
/// starts is in it.
public struct BindingRequest: Equatable, Sendable {
    public let id: String
    public var input = JSONObject()
    public var config = JSONObject()
    /// A preset laid under the changed config values, by its id.
    public var preset = ""
    /// What the chart runs along, and what a grid runs against.
    public var along = ""
    public var against = ""
    /// Which number of the answer the grid is of.
    public var number = ""
    /// How long a performance lasts, when it is not the binding's own length, and the second whose whole answer is
    /// wanted.
    public var seconds: Double?
    public var at: Double?
    /// The inputs that go on changing during a performance. Nothing leaves all of the binding's own.
    public var lanes: [BindingCard.Lane]?

    public init(id: String) { self.id = id }

    /// As `bind.run` takes it.
    public var json: JSON {
        var out: JSONObject = ["id": .string(id)]
        if !input.isEmpty { out["input"] = .object(input) }
        if !config.isEmpty { out["config"] = .object(config) }
        if !preset.isEmpty { out["preset"] = .string(preset) }
        if !along.isEmpty { out["along"] = .string(along) }
        if !along.isEmpty, !against.isEmpty, !number.isEmpty {
            out["against"] = .string(against)
            out["number"] = .string(number)
        }
        if let seconds { out["seconds"] = .number(seconds) }
        if let at { out["at"] = .number(at) }
        if let lanes { out["over"] = .object(JSONObject(lanes.map { JSONObject.Member(key: $0.name, value: .array($0.keys)) })) }
        return .object(out)
    }

    /// Sets a value at the end of a way of keys, or takes it out when it is null. What is left empty by that goes.
    public static func set(_ object: JSONObject, _ way: ArraySlice<String>, _ value: JSON) -> JSONObject {
        var out = object
        guard let key = way.first else { return out }
        if way.count == 1 {
            out[key] = value.isNull ? Optional<JSON>.none : value
        } else {
            let inner = set(out[key]?.objectValue ?? JSONObject(), way.dropFirst(), value)
            out[key] = inner.isEmpty ? Optional<JSON>.none : .object(inner)
        }
        return out
    }

    /// A value with something inside it changed: an entry of a list set, added at its end or taken out, or a member
    /// of one.
    public static func changed(_ value: JSON, _ way: ArraySlice<JSONText.Step>, to next: JSON) -> JSON {
        guard let step = way.first else { return next }
        switch step {
        case .key(let key):
            var object = value.objectValue ?? JSONObject()
            let inner = changed(object[key] ?? .null, way.dropFirst(), to: next)
            object[key] = inner.isNull ? Optional<JSON>.none : inner
            return .object(object)
        case .index(let index):
            var items = value.arrayValue ?? []
            let inner = changed(items.indices.contains(index) ? items[index] : .null, way.dropFirst(), to: next)
            if items.indices.contains(index) {
                if inner.isNull { items.remove(at: index) } else { items[index] = inner }
            } else if !inner.isNull, index == items.count {
                items.append(inner)
            }
            return .array(items)
        }
    }
}

extension StageField {
    /// The limits a number is dragged between, when they are near enough to be worth a slider. The program says how
    /// far a number is usefully moved, and where that is all the way between its limits they are these.
    public var slide: ClosedRange<Double>? {
        guard let least = rule["minimum"].doubleValue, let most = rule["maximum"].doubleValue, least < most, let from = rule["x-span"][0].doubleValue,
            let to = rule["x-span"][1].doubleValue
        else { return nil }
        let near = (most - least) * 1e-5
        // Limits that are hundreds of times apart are no use as one even slide.
        guard abs(from - least) <= near, abs(to - most) <= near, least <= 0 || most / least < 300 else { return nil }
        return least...most
    }
}

// MARK: - Keeping settings as a preset

extension ProjectSettings {
    /// The folder under the engine's presets that holds the project's own, which is also where their ids begin.
    public static let ownPresets = "Project"

    /// A name as a folder has it: its words, joined by underscores.
    public static func presetFolder(_ name: String) -> String {
        let plain = name.folding(options: [.diacriticInsensitive], locale: Locale(identifier: "en_US_POSIX"))
        return plain.split { !($0.isASCII && ($0.isLetter || $0.isNumber)) }.joined(separator: "_")
    }

    /// Keeps changed settings as a preset of the project: a folder beside the engine's own presets, with a manifest
    /// and the changed keys alone, laid out as every other preset is. It is not switched on by being kept. The id
    /// is the answer, and one of the same name is replaced.
    @discardableResult
    public func savePreset(_ name: String, changing config: String, _ changes: JSONObject) throws -> String {
        let folder = ProjectSettings.presetFolder(name), title = name.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !folder.isEmpty else { throw JobError(description: "A preset needs a name with letters or digits in it") }
        guard !changes.isEmpty else { throw JobError(description: "Nothing is changed, so there is nothing to keep") }
        guard config.hasPrefix("OrraMetal/Engine/Config/"), let root = presetRoot() else { throw JobError(description: "Not a config file of the engine: \(config)") }
        try SettingsCatalog.validateFinite(.object(changes))
        let id = ProjectSettings.ownPresets + "/" + folder, module = ProjectSettings.module(of: config)
        var kept: JSONObject = ["schema_version": JSON(1)]
        for member in changes.members where member.key != "schema_version" { kept[member.key] = member.value }
        let manifest: JSONObject = [
            "schema_version": JSON(1), "id": .string(id), "category": .string(ProjectSettings.ownPresets), "title": .string(title),
            "summary": .string("Kept from Orra Studio: \(changes.count == 1 ? "1 setting" : "\(changes.count) settings") of \(module)"), "recommended_stack_layer": JSON(5),
            "tags": JSON(["project"]), "overridden_modules": JSON([module]),
        ]
        let home = workspace.path(root + "/" + id)
        // What a preset of this name held before is gone, and nothing of it is left to be laid over the new one.
        if FileManager.default.fileExists(atPath: home) { try FileManager.default.removeItem(atPath: home) }
        for (file, text) in [(module, JSON.object(kept).pretty()), ("preset_manifest.json", JSON.object(manifest).pretty())] {
            let path = home + "/" + file
            try FileManager.default.createDirectory(atPath: (path as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
            try (text + "\n").write(toFile: path, atomically: true, encoding: .utf8)
        }
        return id
    }

    /// Takes a preset of the project's own away again.
    public func removePreset(_ id: String) throws {
        guard id.hasPrefix(ProjectSettings.ownPresets + "/"), !id.split(separator: "/").contains(".."), let root = presetRoot() else {
            throw JobError(description: "\(id) is not a preset of the project's own")
        }
        try FileManager.default.removeItem(atPath: workspace.path(root + "/" + id))
    }
}
