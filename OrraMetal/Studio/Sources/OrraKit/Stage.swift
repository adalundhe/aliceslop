import Foundation

/// The stage host: a small program beside the game that performs a stage with the engine's own systems.
/// Whoever wants it starts it, and it ends by itself some minutes after the last client has gone.
public enum StageService {
    public static func socket(_ workspace: Workspace) -> String { workspace.helper("orra-stage", socket: "stage.sock").socket }
    public static func binary(_ workspace: Workspace) -> String { workspace.helper("orra-stage", socket: "stage.sock").program }
    public static func log(_ workspace: Workspace) -> String { workspace.path("Saved/OrraMetal/Studio/stage.log") }

    /// Where a project keeps its stages, and the things it has kept to start new ones from.
    public static let folder = "OrraMetal/Game/Stages"
    /// The ones that come with Studio. They are files like a project's own.
    public static let shipped = "OrraMetal/Studio/Stage/Stages"

    public static func attach(_ workspace: Workspace, name: String, kind: String) throws -> RemoteClient {
        try HelperProcess.attach(
            binary: binary(workspace), socket: socket(workspace), log: log(workspace), root: workspace.path(""), name: name, kind: kind, called: "Stage host")
    }
}

// MARK: - What a stage can hold

/// One field of a kind, with the engine's rule for it.
public struct StageField: Identifiable, Equatable, Sendable {
    public enum Form: Equatable, Sendable {
        case number(integer: Bool)
        case toggle
        case choice([String])
        case text
        /// Two to four numbers that are one quantity: a place, a direction, a turn.
        case vector(Int)
        /// The id of another item, of one of these kinds. "*" allows any name at all.
        case reference([String])
        /// So many of one thing, at most.
        case list(most: Int?)
        /// Fields under one name.
        case group
        case unknown
    }

    /// The names that lead to it from its item, joined by dots.
    public let name: String
    public let rule: JSON
    public var id: String { name }

    public init(name: String, rule: JSON) {
        self.name = name
        self.rule = rule
    }

    public var form: Form {
        if let kinds = rule["x-ref"].arrayValue?.compactMap(\.stringValue) { return .reference(kinds) }
        switch rule["type"].stringValue {
        case "number": return .number(integer: false)
        case "integer": return .number(integer: true)
        case "boolean": return .toggle
        case "string":
            if let options = rule["enum"].arrayValue?.compactMap(\.stringValue) { return .choice(options) }
            if let options = rule["examples"].arrayValue?.compactMap(\.stringValue), !options.isEmpty { return .choice(options) }
            return .text
        case "array":
            let each = rule["items"]
            if each["type"].stringValue == "number", let parts = rule["minItems"].intValue, parts == rule["maxItems"].intValue, (2...4).contains(parts) {
                return .vector(Int(parts))
            }
            return .list(most: rule["maxItems"].intValue.map(Int.init))
        case "object": return .group
        default: return .unknown
        }
    }

    /// The last of its names, which is the engine's name for the field.
    public var key: String { name.split(separator: ".").last.map(String.init) ?? name }
    public var usual: JSON { rule["default"] }
    /// The type the engine declares it with.
    public var type: String { rule["x-type"].stringValue ?? "" }
    /// A place in the world, in centimetres.
    public var isPlace: Bool { rule["x-point"].boolValue == true }
    /// A time on the shot, in seconds.
    public var isTime: Bool { rule["x-time"].boolValue == true }
    /// A turn the engine keeps as a quaternion with its real part last.
    public var isTurn: Bool { rule["x-turn"].boolValue == true }

    /// For a list that is a curve: the field of each entry that says where along, and the one that says how
    /// much.
    public var curve: (along: String, amount: String)? {
        guard let along = rule["x-curve"]["x"].stringValue, let amount = rule["x-curve"]["y"].stringValue else { return nil }
        return (along, amount)
    }

    /// Whether a curve runs along the shot's own time, given the values beside it.
    public func runsOnShot(_ read: (String) -> JSON) -> Bool {
        let condition = rule["x-curve"]["shotWhen"]
        for member in condition.objectValue?.members ?? [] {
            let allowed = member.value.arrayValue?.compactMap(\.stringValue) ?? []
            if !allowed.contains(read(member.key).stringValue ?? "") { return false }
        }
        return true
    }

    /// The fields under it, for a group, or of one element, for a list of records.
    public var members: [StageField] {
        let inside = rule["type"].stringValue == "array" ? rule["items"] : rule
        let lead = rule["type"].stringValue == "array" ? "" : name + "."
        return (inside["properties"].objectValue?.members ?? []).map { StageField(name: lead + $0.key, rule: $0.value) }
    }

    /// What one of the engine's catch-all slots is while the field it goes by has the value it has: a title, a
    /// unit, the kinds of thing it names, or the names it is one of. Nil when the slot plays no part then, or is
    /// no such slot.
    public func part(_ read: (String) -> JSON) -> JSON? {
        let said = rule["x-as"]
        guard let by = said["by"].stringValue else { return nil }
        let now = read(by).stringValue ?? ""
        let part = said["roles"][now]
        // Said in full: a bare nil beside a JSON value is read as JSON's own null, which is a value.
        if part.isNull { return Optional<JSON>.none }
        return part
    }

    /// The field as it stands beside the values it goes by: a slot takes the form its part gives it.
    public func seen(_ read: (String) -> JSON) -> StageField {
        guard let part = part(read), var changed = rule.objectValue else { return self }
        if let kinds = part["names"].arrayValue {
            changed["type"] = .string("string")
            changed["x-ref"] = .array(kinds)
            changed["default"] = .string("")
        } else if let names = part["enum"].arrayValue {
            // The engine keeps a number. Its usual number is shown by the name that number has.
            let usual = rule["default"].intValue.map(Int.init) ?? 0
            changed["type"] = .string("string")
            changed["enum"] = .array(names)
            changed["default"] = names.indices.contains(usual) ? names[usual] : .string("")
        }
        if let title = part["title"].stringValue { changed["title"] = .string(title) }
        if let unit = part["unit"].stringValue { changed["x-unit"] = .string(unit) }
        return StageField(name: name, rule: .object(changed))
    }

    /// What only the running game can feed in, for the value a field has now: a rule that waits on the senses
    /// never comes true on a stage.
    public func needs(_ value: String) -> String? { rule["x-needs"][value].stringValue }

    /// Whether the fields beside it take their form from this one.
    public func decides(_ others: [StageField]) -> Bool { others.contains { $0.rule["x-as"]["by"].stringValue == name } }

    /// The kinds of file it may name, by the end of the name, for a field that is the path of a file.
    public var files: [String]? { rule["x-file"].arrayValue?.compactMap(\.stringValue) }

    /// Whether it means anything while the values beside it are what they are. The engine says which of a
    /// struct's fields belong to which choice of another, so only those are shown.
    public func applies(_ read: (String) -> JSON) -> Bool {
        // A slot is shown for the values that use it, and for a value nobody has written notes on.
        let said = rule["x-as"]
        if let by = said["by"].stringValue, part(read) == nil {
            let now = read(by).stringValue ?? ""
            if said["known"].arrayValue?.contains(where: { $0.stringValue == now }) ?? false { return false }
        }
        if !rule["x-when"].isNull, !StageField.holds(rule["x-when"], read) { return false }
        if !rule["x-unless"].isNull, StageField.holds(rule["x-unless"], read) { return false }
        return true
    }

    /// Whether every field a condition names has one of the values it gives for that field.
    static func holds(_ condition: JSON, _ read: (String) -> JSON) -> Bool {
        for member in condition.objectValue?.members ?? [] {
            let allowed = member.value.arrayValue?.compactMap(\.stringValue) ?? []
            let now = read(member.key)
            let text = now.stringValue ?? now.boolValue.map { $0 ? "true" : "false" } ?? now.intValue.map(String.init) ?? ""
            if !allowed.contains(text) { return false }
        }
        return true
    }
}

/// One kind of thing a stage can hold: one of the engine's structs, as the compiler describes it, with the
/// host's notes on how to treat it.
public struct StageKind: Identifiable, Equatable, Sendable {
    /// "show.zone": the system that takes it and the part it plays.
    public let kind: String
    public let owner: String
    public let role: String
    /// The engine's name for the struct.
    public let type: String
    /// How it drives a parameter, when it does: where, when, time, from, keep or cue. And the field that names
    /// the parameter.
    public let pillar: String
    public let param: String
    public let single: Bool
    /// The fields to show first.
    public let head: [String]
    public let rules: JSON
    public let fault: String
    /// What sort of thing it is, in one of the helper's few words, and the tone it is drawn in. Empty when the kind
    /// says neither.
    public let sort: String
    public let tone: String
    /// Where its light is, for a kind that gives light.
    public let shine: StageShine?
    /// The fields that are shapes in the world, or hold some. Found once, since the picture asks at every frame.
    let shaped: [StageField]
    public var id: String { kind }

    public init?(_ entry: JSON) {
        guard let kind = entry["kind"].stringValue, entry["rules"].objectValue != nil else { return nil }
        self.kind = kind
        owner = entry["owner"].stringValue ?? ""
        role = entry["role"].stringValue ?? ""
        type = entry["type"].stringValue ?? ""
        pillar = entry["pillar"].stringValue ?? ""
        param = entry["param"].stringValue ?? ""
        single = entry["single"].boolValue ?? false
        head = entry["head"].arrayValue?.compactMap(\.stringValue) ?? []
        rules = entry["rules"]
        fault = entry["fault"].stringValue ?? StageShape.fault(in: entry["rules"], of: type)
        sort = entry["sort"].stringValue ?? ""
        tone = entry["tone"].stringValue ?? ""
        shine = StageShine(entry["shine"])
        shaped = (entry["rules"]["properties"].objectValue?.members ?? []).map { StageField(name: $0.key, rule: $0.value) }.filter(\.isShaped)
    }

    /// Its fields in the order the engine declares them.
    public var fields: [StageField] {
        (rules["properties"].objectValue?.members ?? []).map { StageField(name: $0.key, rule: $0.value) }
    }

    /// A field by its dotted name, however deep.
    public func field(_ name: String) -> StageField? { StageField.named(name, in: rules) }

    /// The field that says where a thing of this kind stands, if it stands anywhere.
    public var place: StageField? { fields.first { $0.isPlace && $0.form == .vector(3) } }
    /// The field that is the path of a file, for a thing that stands for one, such as a model.
    public var file: StageField? { fields.first { $0.files != nil } }
    /// For a thing that is a run of places, such as a rail or a path: the list, and the field of each entry
    /// that is where it is. A slot that is a place for some sorts of entry only does not make a list one.
    public var trail: (list: StageField, place: StageField)? {
        for field in fields {
            guard case .list = field.form, let place = field.members.first(where: { $0.isPlace && $0.form == .vector(3) && $0.rule["x-as"].isNull }) else { continue }
            return (field, place)
        }
        return nil
    }
    /// Every place it holds: single ones, and lists of them.
    public var places: [StageField] { fields.filter(\.isPlace) }
    public var time: StageField? { fields.first(where: \.isTime) }
    /// Clean human-readable palette group label for this kind's owning subsystem.
    public var groupLabel: String { StageCatalog.ownerTitle(owner) }
}

/// A value a system can be made to drive, with the limits the engine gives it.
public struct StageParam: Identifiable, Equatable, Sendable {
    public let name: String
    public let least: Double
    public let most: Double
    public let usual: Double
    /// How two values of it are mixed, when not plainly: "diopters" or "stops".
    public let blend: String
    public var id: String { name }
}

public struct StageCatalog: Equatable, Sendable {
    public struct Group: Identifiable, Equatable, Sendable {
        public let name: String
        public let params: [StageParam]
        public var id: String { name }
    }
    public struct Input: Identifiable, Equatable, Sendable {
        public let name: String
        public let usual: Double
        public var id: String { name }
    }

    public let kinds: [StageKind]
    /// What can be driven, by the system that drives it.
    public let params: [String: [Group]]
    /// What a rehearsal can feed in.
    public let inputs: [Input]
    public let faults: [String]
    /// For a system whose causes each act on one thing of its own, such as one light: the field of a cause
    /// that names the thing.
    public let targets: [String: String]
    /// The numbers of the engine's field bus that can be shown over the stage, port by port.
    public let fields: [StageFieldPort]

    public static let empty = StageCatalog(.null)

    public init(_ reply: JSON) {
        kinds = (reply["kinds"].arrayValue ?? []).compactMap(StageKind.init)
        var params: [String: [Group]] = [:]
        var targets: [String: String] = [:]
        for owner in reply["params"].objectValue?.members ?? [] {
            if let target = owner.value["target"].stringValue { targets[owner.key] = target }
            params[owner.key] = (owner.value["groups"].arrayValue ?? []).map { group in
                Group(name: group["name"].stringValue ?? "", params: (group["params"].arrayValue ?? []).compactMap { each in
                    guard let name = each["name"].stringValue else { return nil }
                    return StageParam(
                        name: name, least: each["least"].doubleValue ?? 0, most: each["most"].doubleValue ?? 1, usual: each["usual"].doubleValue ?? 0,
                        blend: each["blend"].stringValue ?? "")
                })
            }
        }
        self.params = params
        self.targets = targets
        fields = StageFieldPort.read(reply["fields"])
        inputs = (reply["inputs"].arrayValue ?? []).compactMap { each in each["name"].stringValue.map { Input(name: $0, usual: each["usual"].doubleValue ?? 0) } }
        faults = (reply["faults"].arrayValue ?? []).compactMap { $0["message"].stringValue } + kinds.map(\.fault).filter { !$0.isEmpty }
    }

    public var isEmpty: Bool { kinds.isEmpty }
    public func kind(_ name: String) -> StageKind? { kinds.first { $0.kind == name } }

    public func param(_ owner: String, _ name: String) -> StageParam? {
        for group in params[owner] ?? [] {
            if let found = group.params.first(where: { $0.name == name }) { return found }
        }
        return nil
    }

    /// The kinds that can drive one of a system's parameters, in the order the host lists them.
    public func drivers(of owner: String) -> [StageKind] { kinds.filter { $0.owner == owner && !$0.pillar.isEmpty } }

    /// Clean group heading for a Stage kind's owner prefix (`lens.*`, `sensor.*`, `gaffer.*`, `di.*`,
    /// `director.*`, `show.*`, `world.*`, `vp.*`, and core Stage domains).
    public static func ownerTitle(_ owner: String) -> String {
        switch owner.lowercased() {
        case "lens": return "Lens & Wave Optics"
        case "sensor": return "Sensor & Film"
        case "gaffer": return "Gaffer & Grip"
        case "di": return "DI Color & Grading"
        case "director": return "Autonomous Director"
        case "show": return "Show & Automation"
        case "world": return "World & Weather"
        case "vp": return "Virtual Production"
        case "try": return "Rehearsal"
        case "camera": return "Camera"
        case "lights": return "Lights"
        case "people": return "People"
        case "objects": return "Objects"
        case "tracks": return "Tracks"
        case "terrain": return "Terrain"
        default:
            guard let first = owner.first else { return owner }
            return first.uppercased() + owner.dropFirst()
        }
    }
}

// MARK: - The document

public struct StageItem: Identifiable, Equatable, Sendable {
    public var id: String
    public var kind: String
    public var name: String
    /// Only what differs from the kind's usual values.
    public var values: JSON

    public init(id: String, kind: String, name: String, values: JSON = .object(JSONObject())) {
        self.id = id
        self.kind = kind
        self.name = name
        self.values = values
    }

    public init?(_ entry: JSON) {
        guard let id = entry["id"].stringValue, let kind = entry["kind"].stringValue else { return nil }
        self.id = id
        self.kind = kind
        name = entry["name"].stringValue ?? ""
        values = entry["values"].objectValue == nil ? .object(JSONObject()) : entry["values"]
    }

    public var json: JSON { JSON(pairs: ["id": .string(id), "kind": .string(kind), "name": .string(name), "values": values]) }

    /// A value by its dotted name, or the kind's usual one when the item does not set it.
    public func value(_ name: String, in kind: StageKind?) -> JSON {
        var at = values
        for part in name.split(separator: ".") { at = at[String(part)] }
        return at.isNull ? (kind?.field(name)?.usual ?? .null) : at
    }
}

/// A stage as its file holds it.
public struct StageDocument: Equatable, Sendable {
    public var seconds = 10.0
    public var rate = 30.0
    public var items: [StageItem] = []

    /// A new stage's file.
    public static let fresh = "{\n  \"stage\": 1,\n  \"seconds\": 10,\n  \"rate\": 30,\n  \"items\": []\n}\n"

    public init() {}

    public init(_ json: JSON) {
        seconds = json["seconds"].doubleValue ?? 10
        rate = json["rate"].doubleValue ?? 30
        items = (json["items"].arrayValue ?? []).compactMap(StageItem.init)
    }

    public func item(_ id: String) -> StageItem? { items.first { $0.id == id } }

    /// What the host is sent.
    public var json: JSON {
        JSON(pairs: ["seconds": .number(seconds), "rate": .number(rate), "items": .array(items.map(\.json))])
    }

    /// A name no item has yet, from the part its kind plays: "zone", "zone 2".
    public func freshId(for kind: StageKind) -> String {
        let taken = Set(items.map(\.id))
        if !taken.contains(kind.role) { return kind.role }
        var number = 2
        while taken.contains("\(kind.role) \(number)") { number += 1 }
        return "\(kind.role) \(number)"
    }
}

// MARK: - Edits

/// What a person does to a stage. Every change to one is one of these, so every change can be undone, sent
/// to an agent, replayed, and tested without a window.
public enum StageEvent: Equatable, Sendable {
    case add(StageItem)
    case remove(String)
    case rename(String, to: String)
    /// Sets one value of an item, by the steps that lead to it. Null takes the value away, which puts the
    /// field back to what the engine makes it.
    case set(String, [JSONText.Step], JSON)
    case length(Double)
}

/// What has to follow from an edit.
public enum StageEffect: Equatable, Sendable {
    /// The engine has to perform the stage again.
    case perform
    case select(String?)
}

public enum StageEdit {
    public struct Refused: Error, CustomStringConvertible, Equatable {
        public let description: String
    }

    /// Applies an event to the text of a stage's file, changing only what the event is about, and says what
    /// has to follow.
    public static func apply(_ event: StageEvent, to text: inout JSONText) throws -> [StageEffect] {
        let now = text.value
        let items = now["items"].arrayValue ?? []
        func index(_ id: String) throws -> Int {
            guard let found = items.firstIndex(where: { $0["id"].stringValue == id }) else { throw Refused(description: "Item '\(id)' not found on stage.") }
            return found
        }
        switch event {
        case .add(let item):
            guard !item.id.isEmpty, !items.contains(where: { $0["id"].stringValue == item.id }) else { throw Refused(description: "Item ID '\(item.id)' is already in use.") }
            if now["items"].arrayValue == nil { try text.insert([], key: "items", .array([])) }
            try text.append([.key("items")], item.json)
            return [.perform, .select(item.id)]
        case .remove(let id):
            try text.remove([.key("items"), .index(try index(id))])
            return [.perform, .select(nil)]
        case .rename(let id, let name):
            try text.set([.key("items"), .index(try index(id)), .key("name")], .string(name))
            return []
        case .length(let seconds):
            guard seconds.isFinite, seconds >= 0.1, seconds <= 3600 else { throw Refused(description: "Shot duration must be between 0.1 s and 3600 s.") }
            if now["seconds"].isNull { try text.insert([], key: "seconds", .number(seconds)) } else { try text.set([.key("seconds")], .number(seconds)) }
            return [.perform]
        case .set(let id, let steps, let value):
            guard !steps.isEmpty else { throw Refused(description: "No field path specified.") }
            let at = try index(id)
            var path: [JSONText.Step] = [.key("items"), .index(at)]
            var here = items[at]
            if here["values"].objectValue == nil {
                guard !value.isNull else { return [] }
                try text.insert(path, key: "values", .object(JSONObject()))
                here = .object(JSONObject())
            } else {
                here = here["values"]
            }
            path.append(.key("values"))
            // The objects on the way are made as they are needed, so an item holds only what was changed.
            for (offset, step) in steps.enumerated() {
                let last = offset == steps.count - 1
                switch step {
                case .key(let key):
                    let next = here[key]
                    if last {
                        if value.isNull {
                            if !next.isNull { try text.remove(path + [step]) }
                        } else if next.isNull, here.objectValue?.keys.contains(key) != true {
                            try text.insert(path, key: key, value)
                        } else {
                            try text.set(path + [step], value)
                        }
                    } else if next.isNull {
                        guard !value.isNull else { return [] }
                        if case .index = steps[offset + 1] { try text.insert(path, key: key, .array([])) } else { try text.insert(path, key: key, .object(JSONObject())) }
                        here = .null
                    } else {
                        here = next
                    }
                case .index(let number):
                    let list = here.arrayValue ?? []
                    if last {
                        if value.isNull {
                            if number < list.count { try text.remove(path + [step]) }
                        } else if number < list.count {
                            try text.set(path + [step], value)
                        } else {
                            try text.append(path, value)
                        }
                    } else {
                        guard number < list.count else { throw Refused(description: "List index out of bounds.") }
                        here = list[number]
                    }
                }
                path.append(step)
            }
            return [.perform]
        }
    }

    /// The steps to a field of an item from its dotted name.
    public static func steps(_ name: String) -> [JSONText.Step] { name.split(separator: ".").map { .key(String($0)) } }

    /// A quaternion, its real part last, as three angles in degrees: about the upright, then nose up or down,
    /// then a lean to one side. The engine's world has z up and x forward.
    public static func angles(_ q: [Double]) -> [Double] {
        guard q.count == 4 else { return [0, 0, 0] }
        let x = q[0], y = q[1], z = q[2], w = q[3]
        let length = (x * x + y * y + z * z + w * w).squareRoot()
        guard length > 1e-9 else { return [0, 0, 0] }
        let (a, b, c, d) = (x / length, y / length, z / length, w / length)
        let turn = atan2(2 * (d * c + a * b), 1 - 2 * (b * b + c * c))
        let pitch = asin(min(max(2 * (d * b - c * a), -1), 1))
        let lean = atan2(2 * (d * a + b * c), 1 - 2 * (a * a + b * b))
        return [turn, pitch, lean].map { ($0 * 180 / .pi * 1000).rounded() / 1000 }
    }

    /// Three such angles as the quaternion, its real part last.
    public static func quaternion(_ degrees: [Double]) -> [Double] {
        guard degrees.count == 3 else { return [0, 0, 0, 1] }
        let half = degrees.map { $0 * .pi / 360 }
        let (cz, sz, cy, sy, cx, sx) = (cos(half[0]), sin(half[0]), cos(half[1]), sin(half[1]), cos(half[2]), sin(half[2]))
        let q = [sx * cy * cz - cx * sy * sz, cx * sy * cz + sx * cy * sz, cx * cy * sz - sx * sy * cz, cx * cy * cz + sx * sy * sz]
        return q.map { ($0 * 1_000_000).rounded() / 1_000_000 }
    }

    /// Reads a value of one entry of a list by its dotted name: the entry's own, or the usual one for the
    /// field of that name.
    public static func beside(_ entry: JSON, _ members: [StageField]) -> (String) -> JSON {
        { name in
            var own = entry
            var fields = members
            var usual = JSON.null
            for part in name.split(separator: ".").map(String.init) {
                own = own[part]
                let lead = fields.first { $0.key == part }
                usual = lead?.usual ?? .null
                fields = lead?.members ?? []
            }
            return own.isNull ? usual : own
        }
    }
}

// MARK: - A performance

/// What the engine did with a stage, over the whole shot.
public struct StagePerformance: Equatable, Sendable {
    /// One value over the shot: the same throughout, or one for every frame.
    public enum Curve: Equatable, Sendable {
        case steady(Double)
        case samples([Float])

        public func at(_ frame: Int) -> Double {
            switch self {
            case .steady(let value): return value
            case .samples(let each): return each.isEmpty ? 0 : Double(each[min(max(frame, 0), each.count - 1)])
            }
        }
        public var moves: Bool {
            if case .samples = self { return true }
            return false
        }
        public var span: ClosedRange<Double> {
            switch self {
            case .steady(let value): return value...value
            case .samples(let each):
                guard let least = each.min(), let most = each.max() else { return 0...0 }
                return Double(least)...Double(most)
            }
        }
    }

    public struct Shape: Equatable, Sendable {
        /// segments, line or dots.
        public let form: String
        public let tone: String
        public let points: [SIMD3<Double>]

        public init(form: String, tone: String, points: [SIMD3<Double>]) {
            self.form = form
            self.tone = tone
            self.points = points
        }
    }

    public struct Happening: Identifiable, Equatable, Sendable {
        public let frame: Int
        /// enter, leave, marker, rule, armed, cue, cut, held, try.
        public let kind: String
        public let thing: String
        public let text: String
        /// The system that made it happen, by the name of its class. Empty when the host did not say.
        public let from: String
        public var id: String { "\(frame)/\(kind)/\(thing)/\(text)/\(from)" }

        public init(frame: Int, kind: String, thing: String, text: String, from: String = "") {
            self.frame = frame
            self.kind = kind
            self.thing = thing
            self.text = text
            self.from = from
        }
    }

    /// What a kind of happening is, as a system that raises it said: how it reads after the name of the thing it
    /// happened to, what sort of happening it is, and the kind it brings to an end, if it ends one.
    public struct Saying: Equatable, Sendable {
        public let reads: String
        /// where, when, decide, reach, tell, command or alarm.
        public let sort: String
        public let ends: String

        public init(reads: String, sort: String, ends: String = "") {
            self.reads = reads
            self.sort = sort
            self.ends = ends
        }
    }

    /// One of the engine's systems that took part in the shot, with what its steps cost. The times are of this
    /// performance on this machine: they say which system is the heavy one, not how fast the game would be.
    public struct Voice: Identifiable, Equatable, Sendable {
        public let name: String
        /// All of its steps together, and its slowest one, in microseconds.
        public let micros: Double
        public let peakMicros: Double
        public var id: String { name }

        public init(name: String, micros: Double, peakMicros: Double) {
            self.name = name
            self.micros = micros
            self.peakMicros = peakMicros
        }

        /// A time as a person reads it: "38 µs", "1.4 ms", "2.1 s".
        public static func spoken(micros: Double) -> String {
            if micros < 999.5 { return String(format: "%.0f µs", micros) }
            if micros < 999_500 { return String(format: micros < 9_950 ? "%.1f ms" : "%.0f ms", micros / 1000) }
            return String(format: "%.1f s", micros / 1_000_000)
        }
    }

    public struct Fault: Identifiable, Equatable, Sendable {
        public let item: String
        public let path: String
        public let message: String
        /// Whether this fault flags a hard WCAG 2.3.1 / ITU-R BT.1702 photosensitive flash,
        /// reduced-motion, or safety governor violation.
        public var isSafetyViolation: Bool
        public var id: String { item + "/" + path + "/" + message }

        public init(item: String, path: String, message: String, isSafetyViolation: Bool? = nil) {
            self.item = item
            self.path = path
            self.message = message
            self.isSafetyViolation = isSafetyViolation ?? Self.detectsSafetyViolation(item: item, path: path, message: message)
        }

        /// Detects WCAG 2.3.1 / ITU-R BT.1702 photosensitive flash, strobe, and reduced-motion safety violations.
        public static func detectsSafetyViolation(item: String, path: String, message: String) -> Bool {
            let combined = "\(item) \(path) \(message)".lowercased()
            let directMarkers = [
                "wcag", "2.3.1", "bt.1702", "bt1702", "itu-r",
                "photosens", "seizure", "strobe",
                "reduced motion", "reduced-motion", "reduced_motion", "reducedmotion",
                "safety governor", "safety violation", "hard safety",
                "flashes/s", "flashes per sec", "flash rate", "flash luminance",
                "general flash", "red flash", "maxflashespersec", "flashluminancedelta",
                "audio peak spl", "loudness clamp", "maxaudiopeakspl",
            ]
            if directMarkers.contains(where: { combined.contains($0) }) { return true }
            if combined.contains("flash") && (combined.contains("hz") || combined.contains("limit") || combined.contains("clamp") || combined.contains("exceed") || combined.contains("safety") || combined.contains("violation") || combined.contains("luminance")) {
                return true
            }
            if (combined.contains("dutch roll") || combined.contains("fov warp") || combined.contains("trauma")) && (combined.contains("clamp") || combined.contains("safety") || combined.contains("motion") || combined.contains("violation")) {
                return true
            }
            return false
        }
    }

    public let seconds: Double
    public let rate: Double
    public let frames: Int
    public let values: [String: [String: Curve]]
    public let shapes: [String: [Shape]]
    /// What the host says of a thing in words, such as where it wrote a model for the picture.
    public let texts: [String: [String: String]]
    public let events: [Happening]
    /// What each kind of happening is, by its kind. A kind no system described is not here.
    public let sayings: [String: Saying]
    /// The systems in the order they ran. Empty from a host that does not time them.
    public let systems: [Voice]
    public let faults: [Fault]
    /// The item the shot is seen through.
    public let camera: String
    /// The numbers of the field bus that were asked for with the performance, each over the ground through the shot.
    public let layers: [StageLayer]

    public init?(_ reply: JSON) {
        guard let frames = reply["frames"].intValue, frames > 0 else { return nil }
        self.frames = Int(frames)
        seconds = reply["seconds"].doubleValue ?? 0
        rate = reply["rate"].doubleValue ?? 30
        camera = reply["camera"].stringValue ?? ""
        layers = StageLayer.read(reply["layers"])
        var values: [String: [String: Curve]] = [:]
        var shapes: [String: [Shape]] = [:]
        var texts: [String: [String: String]] = [:]
        for thing in reply["things"].objectValue?.members ?? [] {
            for said in thing.value["texts"].objectValue?.members ?? [] {
                if let text = said.value.stringValue { texts[thing.key, default: [:]][said.key] = text }
            }
            var curves: [String: Curve] = [:]
            for value in thing.value["values"].objectValue?.members ?? [] {
                if let each = value.value.arrayValue {
                    curves[value.key] = .samples(each.map { Float($0.doubleValue ?? 0) })
                } else if let steady = value.value.doubleValue {
                    curves[value.key] = .steady(steady)
                }
            }
            if !curves.isEmpty { values[thing.key] = curves }
            let drawn = (thing.value["shapes"].arrayValue ?? []).map { shape in
                Shape(
                    form: shape["form"].stringValue ?? "", tone: shape["tone"].stringValue ?? "",
                    points: (shape["points"].arrayValue ?? []).compactMap { point in
                        guard let at = point.arrayValue?.compactMap(\.doubleValue), at.count == 3 else { return nil }
                        return SIMD3(at[0], at[1], at[2])
                    })
            }
            if !drawn.isEmpty { shapes[thing.key] = drawn }
        }
        self.values = values
        self.shapes = shapes
        self.texts = texts
        events = (reply["events"].arrayValue ?? []).map {
            Happening(
                frame: Int($0["frame"].intValue ?? 0), kind: $0["kind"].stringValue ?? "", thing: $0["thing"].stringValue ?? "",
                text: $0["text"].stringValue ?? "", from: $0["from"].stringValue ?? "")
        }
        sayings = Dictionary(
            (reply["sayings"].objectValue?.members ?? []).map { entry in
                (entry.key, Saying(reads: entry.value["reads"].stringValue ?? "", sort: entry.value["sort"].stringValue ?? "", ends: entry.value["ends"].stringValue ?? ""))
            }, uniquingKeysWith: { first, _ in first })
        systems = (reply["systems"].arrayValue ?? []).compactMap { entry in
            guard let name = entry["name"].stringValue, !name.isEmpty else { return nil }
            return Voice(name: name, micros: entry["micros"].doubleValue ?? 0, peakMicros: entry["peakMicros"].doubleValue ?? 0)
        }
        faults = (reply["faults"].arrayValue ?? []).map { entry in
            let item = entry["item"].stringValue ?? ""
            let path = entry["path"].stringValue ?? ""
            let message = entry["message"].stringValue ?? ""
            let explicitSafety: Bool?
            if let flag = entry["isSafetyViolation"].boolValue ?? entry["safety"].boolValue {
                explicitSafety = flag
            } else if let category = (entry["category"].stringValue ?? entry["severity"].stringValue)?.lowercased(),
                category == "safety" || category == "wcag"
            {
                explicitSafety = true
            } else {
                explicitSafety = nil
            }
            return Fault(item: item, path: path, message: message, isSafetyViolation: explicitSafety)
        }
    }

    public func frame(at seconds: Double) -> Int { min(max(Int((seconds * rate).rounded()), 0), frames - 1) }
    public func seconds(at frame: Int) -> Double { rate > 0 ? Double(frame) / rate : 0 }
    public func value(_ thing: String, _ name: String, at frame: Int) -> Double? { values[thing]?[name]?.at(frame) }

    /// A place or direction a system moved: three values kept under one name.
    public func point(_ thing: String, _ name: String, at frame: Int) -> SIMD3<Double>? {
        guard let curves = values[thing], let x = curves[name + ".x"], let y = curves[name + ".y"], let z = curves[name + ".z"] else { return nil }
        return SIMD3(x.at(frame), y.at(frame), z.at(frame))
    }

    /// The way a thing goes over the whole shot, as places one after another: at most `most` of them, the first
    /// and the last always among them, and none said twice running. Empty for a thing that stays where it is.
    public func trail(_ thing: String, _ name: String = "positionCm", most: Int = 240) -> [SIMD3<Double>] {
        guard frames > 1, most > 1, let curves = values[thing], [".x", ".y", ".z"].contains(where: { curves[name + $0]?.moves == true }) else { return [] }
        let steps = min(frames, most)
        var out: [SIMD3<Double>] = []
        for step in 0..<steps {
            let frame = Int((Double(step) * Double(frames - 1) / Double(steps - 1)).rounded())
            guard let at = point(thing, name, at: frame) else { return [] }
            // Half a centimetre is nothing anybody could see.
            if let last = out.last, max(abs(at.x - last.x), abs(at.y - last.y), abs(at.z - last.z)) < 0.5 { continue }
            out.append(at)
        }
        return out.count > 1 ? out : []
    }

    public func faults(of item: String) -> [Fault] { faults.filter { $0.item == item } }

    /// All WCAG 2.3.1 / ITU-R BT.1702 photosensitive flash and reduced-motion safety violations in this performance.
    public var safetyViolations: [Fault] { faults.filter(\.isSafetyViolation) }
    public var hasSafetyViolation: Bool { faults.contains(where: \.isSafetyViolation) }

    /// A body's bones at one frame, each as the two places it joins: the host says once which bone hangs from
    /// which, and where every bone is in every frame.
    public func limbs(_ thing: String, at frame: Int) -> [SIMD3<Double>] {
        guard let joined = texts[thing]?["bones"] else { return [] }
        var out: [SIMD3<Double>] = []
        for pair in joined.split(separator: ",") {
            let ends = pair.split(separator: ">")
            guard ends.count == 2, let from = point(thing, "j." + ends[0], at: frame), let to = point(thing, "j." + ends[1], at: frame) else { continue }
            out.append(from)
            out.append(to)
        }
        return out
    }
}

// MARK: - Things kept to start from

/// An item a person has kept to make more like it. It is a file in the project, so it can be added, changed
/// and thrown away like any other, and nothing that can be placed is listed anywhere else.
public struct StageStarter: Identifiable, Equatable, Sendable {
    public let path: String
    public let kind: String
    public let name: String
    public let values: JSON
    public var id: String { path }

    public init(path: String, kind: String, name: String, values: JSON) {
        self.path = path
        self.kind = kind
        self.name = name
        self.values = values
    }

    public static func folders(_ workspace: Workspace) -> [String] { [StageService.folder + "/Kit", "OrraMetal/Studio/Stage/Kit"] }

    public static func scan(_ workspace: Workspace) -> [StageStarter] {
        var out: [StageStarter] = []
        for folder in folders(workspace) {
            let root = workspace.path(folder)
            guard let found = FileManager.default.enumerator(atPath: root) else { continue }
            for case let file as String in found where file.hasSuffix(".json") {
                guard let data = FileManager.default.contents(atPath: root + "/" + file), let read = try? JSON.parse(data), let kind = read["kind"].stringValue else { continue }
                let named = read["name"].stringValue ?? ((file as NSString).lastPathComponent as NSString).deletingPathExtension
                out.append(StageStarter(path: folder + "/" + file, kind: kind, name: named, values: read["values"].objectValue == nil ? .object(JSONObject()) : read["values"]))
            }
        }
        return out.sorted { ($0.kind, $0.name) < ($1.kind, $1.name) }
    }

    /// Keeps an item in the project's kit, under its kind.
    @discardableResult
    public static func keep(_ item: StageItem, in workspace: Workspace) -> String? {
        let name = item.name.isEmpty ? item.id : item.name
        let safe = name.map { $0.isLetter || $0.isNumber || $0 == " " || $0 == "-" ? $0 : "-" }
        let folder = StageService.folder + "/Kit/" + item.kind
        let path = folder + "/" + String(safe) + ".json"
        let record = JSON(pairs: ["kind": .string(item.kind), "name": .string(name), "values": item.values])
        do {
            try FileManager.default.createDirectory(atPath: workspace.path(folder), withIntermediateDirectories: true)
            try (record.pretty() + "\n").write(toFile: workspace.path(path), atomically: true, encoding: .utf8)
            return path
        } catch {
            return nil
        }
    }
}

/// The stage files of a project and those that come with Studio.
public enum StageFiles {
    public static func scan(_ workspace: Workspace) -> [String] {
        var out: [String] = []
        for folder in [StageService.folder, StageService.shipped] {
            let found = (try? FileManager.default.contentsOfDirectory(atPath: workspace.path(folder))) ?? []
            out += found.filter { $0.hasSuffix(".stage.json") }.sorted().map { folder + "/" + $0 }
        }
        return out
    }

    public static func title(_ path: String) -> String {
        let file = (path as NSString).lastPathComponent
        return file.hasSuffix(".stage.json") ? String(file.dropLast(".stage.json".count)) : file
    }

    /// Makes an empty stage in the project and says where.
    public static func create(_ name: String, in workspace: Workspace) -> String? {
        let safe = String(name.map { $0.isLetter || $0.isNumber || $0 == " " || $0 == "-" ? $0 : "-" })
        guard !safe.trimmingCharacters(in: .whitespaces).isEmpty else { return nil }
        var path = StageService.folder + "/" + safe + ".stage.json"
        var number = 2
        while FileManager.default.fileExists(atPath: workspace.path(path)) {
            path = StageService.folder + "/" + safe + " \(number).stage.json"
            number += 1
        }
        do {
            try FileManager.default.createDirectory(atPath: workspace.path(StageService.folder), withIntermediateDirectories: true)
            try StageDocument.fresh.write(toFile: workspace.path(path), atomically: true, encoding: .utf8)
            return path
        } catch {
            return nil
        }
    }
}
