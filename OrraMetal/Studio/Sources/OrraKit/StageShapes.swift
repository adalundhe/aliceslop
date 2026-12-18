import Foundation
import simd

// The shapes a thing's numbers are in the world. A radius is a ring, two angles are a cone, a width and a height
// are a panel. Which of a struct's numbers is which is said by the helper's notes (`Kind::reach` and those after it
// in Stage.hpp) and never here. This file puts a note and a thing's values together into a shape where the thing
// stands, says where that shape can be taken hold of, and turns the place a hand has moved it to back into a value
// of the field. It draws nothing: the picture does, from this.

/// The unit a length or an angle is kept in.
public enum StageShapeUnit: String, Sendable {
    case centimetres = "cm"
    case metres = "m"
    case millimetres = "mm"
    case degrees = "deg"
    case radians = "rad"

    /// One of it, in centimetres or in radians.
    public var size: Double {
        switch self {
        case .centimetres, .radians: return 1
        case .metres: return 100
        case .millimetres: return 0.1
        case .degrees: return .pi / 180
        }
    }

    public var isAngle: Bool { self == .degrees || self == .radians }

    /// How it is written after a number.
    public var sign: String { self == .degrees ? "°" : " " + rawValue }

    /// A value to the step a hand moves it by: a centimetre, half a degree. A small one moves by smaller steps.
    func stepped(_ value: Double) -> Double {
        let each: Double
        switch self {
        case .centimetres: each = abs(value) < 10 ? 10 : 1
        case .metres: each = abs(value) < 10 ? 100 : 10
        case .millimetres: each = 1
        case .degrees: each = 2
        case .radians: each = 100
        }
        return (value * each).rounded() / each
    }
}

// MARK: - What a kind says

/// A note that a field is a shape, with the names of the other fields it goes by.
public struct StageShape: Equatable, Sendable {
    public enum Form: Equatable, Sendable {
        /// A distance from a place.
        case reach
        /// An angle about a way, from the middle out or, when `whole`, from one side to the other.
        case cone(whole: Bool)
        /// A panel's width or, when `up`, its height, from edge to edge.
        case side(up: Bool)
        /// Half of a volume's size each way.
        case halves
        /// The way the thing points.
        case aim
        /// A second place, which makes a line with the first.
        case end
        /// A height, counted downwards when `down`.
        case level(down: Bool)
    }

    public let form: Form
    public let unit: StageShapeUnit?
    /// The place it is measured from, or the thing's own when empty.
    public let from: String
    /// What it is about: a direction, a place looked at, an angle about the upright or a turn.
    public let about: String
    /// The distance it goes on from.
    public let past: String
    /// What the engine multiplies it by.
    public let by: String
    /// The angle inside this one, and the one outside it.
    public let inner: String
    public let outer: String
    /// The other side of the panel this is a side of, and what a performance records of the way the two run.
    public let beside: String
    public let across: String
    public let up: String
    /// The choices of other fields for which the field is this shape at all.
    let condition: JSON

    /// The notes on a field. The helper lists them, since a field may be laid one way for one choice of another
    /// field and another way for the next.
    static func read(_ rule: JSON) -> [StageShape] {
        func each(_ key: String, _ form: (JSON) -> Form) -> [StageShape] {
            (rule[key].arrayValue ?? []).map { note in
                func name(_ part: String) -> String { note[part].stringValue ?? "" }
                return StageShape(
                    form: form(note), unit: StageShapeUnit(rawValue: name("unit")), from: name("from"), about: name("about"), past: name("past"),
                    by: name("by"), inner: name("inner"), outer: name("outer"), beside: name("beside"), across: name("across"), up: name("up"),
                    condition: note["when"])
            }
        }
        return each("x-reach") { _ in .reach }
            + each("x-cone") { .cone(whole: $0["whole"].boolValue ?? false) }
            + each("x-size") { $0["side"].isNull ? .halves : .side(up: $0["side"].stringValue == "up") }
            + each("x-aim") { _ in .aim }
            + each("x-end") { _ in .end }
            + each("x-level") { .level(down: $0["down"].boolValue ?? false) }
    }

    /// Whether the field is this shape while the values beside it are what they are.
    func holds(_ read: (String) -> JSON) -> Bool { condition.isNull || StageField.holds(condition, read) }

    /// Every other field the note goes by.
    private var names: [String] {
        ([from, about, past, by, inner, outer, beside] + (condition.objectValue?.keys ?? [])).filter { !$0.isEmpty }
    }

    /// The first note in a kind's rules that names a field which is not there, in words, or nothing. The helper
    /// holds its notes against the engine's structs; this is for a helper older or newer than this program.
    static func fault(in rules: JSON, of type: String) -> String {
        func look(_ fields: [StageField], _ around: JSON) -> String? {
            for field in fields {
                for shape in field.shapes {
                    if let lost = shape.names.first(where: { StageField.named($0, in: around) == nil }) { return "\(type) has no \(lost) any more" }
                }
                let inside: String?
                switch field.form {
                case .group: inside = look(field.members, around)
                case .list: inside = look(field.members, field.rule["items"])
                default: inside = nil
                }
                if let inside { return inside }
            }
            return nil
        }
        let fields = (rules["properties"].objectValue?.members ?? []).map { StageField(name: $0.key, rule: $0.value) }
        return look(fields, rules) ?? ""
    }
}

extension StageField {
    /// What shapes in the world it is.
    public var shapes: [StageShape] { StageShape.read(rule) }
    /// What a performance calls it as the shot runs: the engine moves a thing on from where it was set.
    public var recorded: String { rule["x-recorded"].stringValue ?? name }
    /// Whether it is a shape, or holds one.
    var isShaped: Bool {
        if !shapes.isEmpty { return true }
        switch form {
        case .group, .list: return members.contains(where: \.isShaped)
        default: return false
        }
    }

    /// A field of a struct by its dotted name, however deep in its groups.
    static func named(_ name: String, in rules: JSON) -> StageField? {
        var rule = rules
        var lead = ""
        for part in name.split(separator: ".").map(String.init) {
            rule = rule["properties"][part]
            guard !rule.isNull else { return nil }
            lead = lead.isEmpty ? part : lead + "." + part
        }
        return lead.isEmpty ? nil : StageField(name: lead, rule: rule)
    }
}

/// Where the light of a thing that gives light is: the angle its beam opens to, and what a performance records of
/// the light's colour and, from nothing to full, of its strength.
public struct StageShine: Equatable, Sendable {
    public let beam: String
    public let colour: String
    public let strength: String

    init?(_ entry: JSON) {
        guard let beam = entry["beam"].stringValue else { return nil }
        self.beam = beam
        colour = entry["colour"].stringValue ?? ""
        strength = entry["strength"].stringValue ?? ""
    }
}

extension Array where Element == JSONText.Step {
    /// The steps as one word: "/knots/2/positionCm".
    public var path: String {
        map { step -> String in
            switch step {
            case .key(let key): return "/" + key
            case .index(let index): return "/\(index)"
            }
        }.joined()
    }
}

// MARK: - Where the shapes of one thing stand

/// A thing on a stage at one moment of the shot: what a person set of it, and what the performance says of it then.
public struct StageStance {
    /// A place of it that can be taken hold of, and the way to its value.
    public struct Place: Equatable, Sendable {
        public let steps: [JSONText.Step]
        public let at: SIMD3<Double>
    }

    /// One struct's fields and how they are read: the item's own, or those of one entry of a list it keeps.
    private struct Scope {
        let rules: JSON
        let steps: [JSONText.Step]
        let read: (String) -> JSON
        /// Whether it is the item itself, whose values a performance may record as the shot runs.
        let whole: Bool

        var fields: [StageField] { (rules["properties"].objectValue?.members ?? []).map { StageField(name: $0.key, rule: $0.value) } }
        func field(_ name: String) -> StageField? { StageField.named(name, in: rules) }
    }

    public let item: StageItem
    public let kind: StageKind
    private let performance: StagePerformance?
    private let frame: Int
    /// Where another thing on the stage is now, by its id.
    private let others: (String) -> SIMD3<Double>?

    public init(item: StageItem, kind: StageKind, performance: StagePerformance?, frame: Int, others: @escaping (String) -> SIMD3<Double>? = { _ in nil }) {
        self.item = item
        self.kind = kind
        self.performance = performance
        self.frame = frame
        self.others = others
    }

    private var itself: Scope { Scope(rules: kind.rules, steps: [], read: { [item, kind] in item.value($0, in: kind) }, whole: true) }

    /// Where it is: where the engine has it now, or else where it was put.
    public var at: SIMD3<Double>? {
        if let now = performance?.point(item.id, "positionCm", at: frame) { return now }
        return kind.place.flatMap { StageStance.point(item.value($0.name, in: kind)) }
    }

    /// Every place it holds that can be taken hold of: its own, those in a list, and those of each entry of a list,
    /// such as the knots of a rail. Only those that mean something as the thing is now.
    public var places: [Place] {
        var out: [Place] = []
        walk(kind.fields, itself) { field, scope in
            let steps = scope.steps + StageEdit.steps(field.name), value = scope.read(field.name)
            if case .list = field.form {
                guard field.isPlace else { return }
                for (index, entry) in (value.arrayValue ?? []).enumerated() {
                    if let at = StageStance.point(entry) { out.append(Place(steps: steps + [.index(index)], at: at)) }
                }
            } else if holdsPlace(field, scope), let at = StageStance.point(value) {
                out.append(Place(steps: steps, at: at))
            }
        }
        return out
    }

    /// Its shapes as they were set, for taking hold of, where the thing is now.
    public var grips: [StageGrip] { grips(asSet: true) { _ in true } }

    /// The shapes that are the whole of what it looks like, as the engine has them now: a panel, a volume, a disk,
    /// and the line to a far end.
    public var look: [StageGrip] {
        grips(asSet: false) { shape in
            switch shape.form {
            case .side, .halves, .end: return true
            case .reach: return !shape.about.isEmpty
            default: return false
            }
        }
    }

    /// The light it gives now. Only what the engine performed gives any.
    public var beam: StageBeam? {
        let scope = itself
        guard let shine = kind.shine, let field = kind.field(shine.beam), field.applies(scope.read), let from = at,
            let shape = field.shapes.first(where: { if case .cone = $0.form { return $0.holds(scope.read) } else { return false } }), let unit = shape.unit,
            let angle = performance?.value(item.id, field.recorded, at: frame), let about = scope.field(shape.about),
            let way = way(about, from: from, scope, asSet: false)
        else { return nil }
        return StageBeam(
            apex: from, along: way, far: far(about, from: from, scope, asSet: false), angle: angle * unit.size,
            strength: performance?.value(item.id, shine.strength, at: frame) ?? 1, colour: performance?.point(item.id, shine.colour, at: frame))
    }

    /// The way it faces or points now, for a thing that points one way.
    public var facing: SIMD3<Double>? {
        let scope = itself
        guard let from = at else { return nil }
        for field in kind.shaped where field.applies(scope.read) {
            guard field.shapes.contains(where: { $0.form == .aim && $0.from.isEmpty && $0.holds(scope.read) }) else { continue }
            return way(field, from: from, scope, asSet: false)
        }
        return nil
    }

    // MARK: Putting a shape together

    /// Goes to every field that means something now, into groups and into each entry of each list.
    private func walk(_ fields: [StageField], _ scope: Scope, _ visit: (StageField, Scope) -> Void) {
        for field in fields where field.applies(scope.read) {
            switch field.form {
            case .group:
                walk(field.members, scope, visit)
            case .list:
                visit(field, scope)
                let members = field.members
                guard !members.isEmpty else { continue }
                for (index, entry) in (scope.read(field.name).arrayValue ?? []).enumerated() {
                    walk(
                        members,
                        Scope(
                            rules: field.rule["items"], steps: scope.steps + StageEdit.steps(field.name) + [.index(index)],
                            read: StageEdit.beside(entry, members), whole: false), visit)
                }
            default:
                visit(field, scope)
            }
        }
    }

    private func grips(asSet: Bool, _ wanted: (StageShape) -> Bool) -> [StageGrip] {
        var out: [StageGrip] = []
        walk(kind.shaped, itself) { field, scope in
            for shape in field.shapes where wanted(shape) && shape.holds(scope.read) {
                guard let value = numbers(field, scope, asSet: asSet), let form = form(shape, of: field, value, scope, asSet: asSet) else { continue }
                out.append(StageGrip(
                    item: item.id, key: field.key, steps: scope.steps + StageEdit.steps(field.name), form: form, value: value, unit: shape.unit,
                    limits: limits(shape, of: field, scope)))
            }
        }
        return out
    }

    /// The shape where it stands, or nil while something it is measured from is not there or means nothing.
    private func form(_ shape: StageShape, of field: StageField, _ value: [Double], _ scope: Scope, asSet: Bool) -> StageGrip.Form? {
        if case .level(let down) = shape.form {
            guard !shape.from.isEmpty else { return .level(at: own(scope) ?? at ?? .zero, base: 0, down: down) }
            return origin(shape, scope).map { .level(at: $0, base: $0.z, down: down) }
        }
        guard let from = origin(shape, scope) else { return nil }
        switch shape.form {
        case .reach:
            var past = 0.0
            if !shape.past.isEmpty {
                guard let before = scope.field(shape.past), before.applies(scope.read), let length = numbers(before, scope, asSet: asSet)?.first,
                    let unit = before.shapes.compactMap(\.unit).first
                else { return nil }
                past = length * unit.size
            }
            guard !shape.about.isEmpty else { return .ring(middle: from, facing: SIMD3(0, 0, 1), past: past) }
            guard let about = scope.field(shape.about), let way = way(about, from: from, scope, asSet: asSet) else { return nil }
            return .ring(middle: from, facing: way, past: past)
        case .cone(let whole):
            guard let about = scope.field(shape.about) else { return nil }
            if case .number = about.form { return angle(about, scope, asSet: asSet).map { .fan(apex: from, yaw: $0, whole: whole) } }
            guard let way = way(about, from: from, scope, asSet: asSet) else { return nil }
            return .rim(apex: from, along: way, far: far(about, from: from, scope, asSet: asSet), whole: whole, outermost: shape.outer.isEmpty)
        case .side(let up):
            guard let across = performance?.point(item.id, shape.across, at: frame), let upward = performance?.point(item.id, shape.up, at: frame),
                let other = scope.field(shape.beside), let span = numbers(other, scope, asSet: asSet)?.first,
                let unit = other.shapes.compactMap(\.unit).first
            else { return nil }
            return .side(middle: from, along: up ? upward : across, beside: up ? across : upward, span: span * unit.size)
        case .halves:
            guard value.count == 3 else { return nil }
            var by = SIMD3<Double>(1, 1, 1)
            if !shape.by.isEmpty {
                guard let scale = scope.field(shape.by).flatMap({ StageStance.point(scope.read($0.name)) }) else { return nil }
                by = scale
            }
            return axes(shape.about, scope).map { .box(middle: from, axes: $0, by: by) }
        case .aim:
            if field.isPlace { return value.count == 3 ? .line(from: from, to: SIMD3(value[0], value[1], value[2]), solid: false) : nil }
            return value.count == 1 ? .facing(from: from) : .tip(from: from)
        case .end:
            return value.count == 3 ? .line(from: from, to: SIMD3(value[0], value[1], value[2]), solid: true) : nil
        case .level:
            return nil
        }
    }

    /// The least and the most the field may be, in its own unit: what the engine holds it to, what the shape itself
    /// can be, and, for one of a cone's two angles, the other.
    private func limits(_ shape: StageShape, of field: StageField, _ scope: Scope) -> ClosedRange<Double> {
        var least = -Double.greatestFiniteMagnitude, most = Double.greatestFiniteMagnitude
        func angle(_ name: String) -> Double? { scope.field(name).flatMap { numbers($0, scope, asSet: true)?.first } }
        switch shape.form {
        case .reach, .side, .halves:
            least = 0
        case .cone(let whole):
            least = max(0, angle(shape.inner) ?? 0)
            most = (whole ? 2 : 1) * .pi / (shape.unit?.size ?? 1)
            if let outer = angle(shape.outer) { most = min(most, outer) }
        case .level:
            if !shape.from.isEmpty { least = 0 }
        case .aim, .end:
            break
        }
        if let floor = field.rule["minimum"].doubleValue { least = max(least, floor) }
        if let ceiling = field.rule["maximum"].doubleValue { most = min(most, ceiling) }
        return least...max(least, most)
    }

    // MARK: Reading what a shape goes by

    static func point(_ value: JSON) -> SIMD3<Double>? {
        guard let each = value.arrayValue?.compactMap(\.doubleValue), each.count == 3 else { return nil }
        return SIMD3(each[0], each[1], each[2])
    }

    /// A field's one number or its three. `asSet` is what the person wrote; otherwise what the engine has now, where
    /// the performance records it.
    private func numbers(_ field: StageField, _ scope: Scope, asSet: Bool) -> [Double]? {
        if !asSet, scope.whole, let performance {
            if let now = performance.value(item.id, field.recorded, at: frame) { return [now] }
            if let now = performance.point(item.id, field.recorded, at: frame) { return [now.x, now.y, now.z] }
        }
        let value = scope.read(field.name)
        if let one = value.doubleValue { return [one] }
        return StageStance.point(value).map { [$0.x, $0.y, $0.z] }
    }

    /// Whether a field is a place in the world as the values beside it are. A far end is one, though the same numbers
    /// may be a size for another choice.
    private func holdsPlace(_ field: StageField, _ scope: Scope) -> Bool {
        field.isPlace || field.shapes.contains { $0.form == .end && $0.holds(scope.read) }
    }

    /// The struct's own place: where the engine has the thing, or else the first place the struct holds that means
    /// anything now and is not itself an aim or a far end.
    private func own(_ scope: Scope) -> SIMD3<Double>? {
        if scope.whole, let now = performance?.point(item.id, "positionCm", at: frame) { return now }
        let first = scope.fields.first { field in
            field.isPlace && field.applies(scope.read) && !field.shapes.contains { $0.form == .aim || $0.form == .end }
        }
        return first.flatMap { place($0, scope) }
    }

    /// The place a shape is measured from.
    private func origin(_ shape: StageShape, _ scope: Scope) -> SIMD3<Double>? {
        shape.from.isEmpty ? own(scope) : scope.field(shape.from).flatMap { place($0, scope) }
    }

    /// Where a field has something: the place it holds, the first of a run of places, or where the thing it names is.
    private func place(_ field: StageField, _ scope: Scope) -> SIMD3<Double>? {
        let value = scope.read(field.name)
        if case .reference = field.form { return value.stringValue.flatMap { $0.isEmpty ? nil : others($0) } }
        if scope.whole, let now = performance?.point(item.id, field.recorded, at: frame) { return now }
        guard field.applies(scope.read) else { return nil }
        if case .list = field.form { return StageStance.point(value[0]) }
        return StageStance.point(value)
    }

    /// Three numbers of a field a shape is about. What was set is used while it means something; a light that follows
    /// somebody points where the engine points it, whatever was set.
    private func vector(_ field: StageField, _ scope: Scope, asSet: Bool) -> SIMD3<Double>? {
        let applies = field.applies(scope.read), set = applies ? StageStance.point(scope.read(field.name)) : nil
        if asSet, let set { return set }
        return (scope.whole ? performance?.point(item.id, field.recorded, at: frame) : nil) ?? set
    }

    /// An angle about the upright, in radians.
    private func angle(_ field: StageField, _ scope: Scope, asSet: Bool) -> Double? {
        guard field.applies(scope.read), let unit = field.shapes.compactMap(\.unit).first(where: \.isAngle), let value = numbers(field, scope, asSet: asSet)?.first
        else { return nil }
        return value * unit.size
    }

    /// The way a field points from a place: at the place it holds, along the direction, or towards the angle.
    private func way(_ field: StageField, from: SIMD3<Double>, _ scope: Scope, asSet: Bool) -> SIMD3<Double>? {
        if case .number = field.form { return angle(field, scope, asSet: asSet).map { SIMD3(cos($0), sin($0), 0) } }
        guard let held = vector(field, scope, asSet: asSet) else { return nil }
        let way = holdsPlace(field, scope) ? held - from : held
        let length = simd_length(way)
        return length > 1e-6 ? way / length : nil
    }

    /// How far off the place is that a field looks at. A direction looks at none.
    private func far(_ field: StageField, from: SIMD3<Double>, _ scope: Scope, asSet: Bool) -> Double? {
        holdsPlace(field, scope) ? vector(field, scope, asSet: asSet).map { simd_length($0 - from) } : nil
    }

    /// The three ways a volume's sides run: the world's own, or turned with an angle about the upright or with a turn.
    private func axes(_ about: String, _ scope: Scope) -> [SIMD3<Double>]? {
        let world = [SIMD3<Double>(1, 0, 0), SIMD3<Double>(0, 1, 0), SIMD3<Double>(0, 0, 1)]
        guard !about.isEmpty else { return world }
        guard let field = scope.field(about) else { return nil }
        if case .number = field.form {
            return angle(field, scope, asSet: true).map { yaw in world.map { StageStance.turned($0, simd_quatd(angle: yaw, axis: SIMD3(0, 0, 1))) } }
        }
        guard let q = scope.read(field.name).arrayValue?.compactMap(\.doubleValue), q.count == 4 else { return nil }
        let turn = simd_quatd(ix: q[0], iy: q[1], iz: q[2], r: q[3])
        // A turn of no length is no turn, as the engine reads it.
        guard simd_length(turn) > 1e-6 else { return world }
        return world.map { StageStance.turned($0, simd_normalize(turn)) }
    }

    private static func turned(_ way: SIMD3<Double>, _ turn: simd_quatd) -> SIMD3<Double> { simd_act(turn, way) }
}

/// The light a thing gives at one moment.
public struct StageBeam: Equatable, Sendable {
    public let apex: SIMD3<Double>
    public let along: SIMD3<Double>
    /// How far off what it is pointed at is. Nil for a light that is given only a direction.
    public let far: Double?
    /// From its middle to its edge, in radians.
    public let angle: Double
    /// From nothing to full.
    public let strength: Double
    public let colour: SIMD3<Double>?

    /// Its edges from the lamp to where it is pointed, and the pool it makes there. One pointed only some way is drawn
    /// an `arm` long, and one too narrow to see as two degrees.
    public func lines(arm: Double) -> [StageGrip.Line] {
        let pool = StageGrip.rim(apex, along, far: far ?? arm, angle: max(angle, 2 * .pi / 180))
        return StageGrip.cone(apex, pool).map { StageGrip.Line(points: $0, broken: false) }
    }
}

// MARK: - A shape that can be held

/// One shape of a thing, standing in the world: what is drawn of it, where it can be taken hold of, and what its
/// field becomes when what is held is moved. Lengths are in centimetres and angles in radians, except for the value
/// and its limits, which are in the field's own unit.
///
/// A direction has no length, and a ring of no size cannot be held. So the picture says how long an `arm` is where
/// the shape stands, which looks the same from near and from far; a direction is drawn that long, and nothing is
/// drawn smaller than a hand can find.
public struct StageGrip: Equatable, Sendable, Identifiable {
    public enum Form: Equatable, Sendable {
        case ring(middle: SIMD3<Double>, facing: SIMD3<Double>, past: Double)
        case rim(apex: SIMD3<Double>, along: SIMD3<Double>, far: Double?, whole: Bool, outermost: Bool)
        /// An angle about a way that is level, such as what somebody looks over: it lies flat.
        case fan(apex: SIMD3<Double>, yaw: Double, whole: Bool)
        /// The two edges of a panel that one of its sides sets. `beside` and `span` are the way and the length of the
        /// other side, which is how long the edges are.
        case side(middle: SIMD3<Double>, along: SIMD3<Double>, beside: SIMD3<Double>, span: Double)
        case box(middle: SIMD3<Double>, axes: [SIMD3<Double>], by: SIMD3<Double>)
        case tip(from: SIMD3<Double>)
        case facing(from: SIMD3<Double>)
        case level(at: SIMD3<Double>, base: Double, down: Bool)
        /// From the thing to a place of its own, which is held as a place is. A far end is the rest of the thing
        /// itself; a place looked at is only looked at.
        case line(from: SIMD3<Double>, to: SIMD3<Double>, solid: Bool)
    }

    public struct Line: Equatable, Sendable {
        public let points: [SIMD3<Double>]
        /// Not to size, or there only to show what belongs to what.
        public let broken: Bool
    }

    /// Something of it that can be held: a dot and, for an edge or a ring, the whole of the line the dot is on.
    public struct Handle: Equatable, Sendable {
        /// Which of its parts this is: one of a panel's two edges, one of a volume's six faces.
        public let part: Int
        public let dot: SIMD3<Double>
        public let line: [SIMD3<Double>]
    }

    public let item: String
    /// The engine's name for the field.
    public let key: String
    /// The way to the field's value from the item.
    public let steps: [JSONText.Step]
    public let form: Form
    public let value: [Double]
    public let unit: StageShapeUnit?
    public let limits: ClosedRange<Double>
    public var id: String { item + steps.path }

    /// The least a ring, an edge or a face that is to be held is drawn from its middle, as a share of an arm: clear of
    /// the thing's own dot.
    private static let least = 0.16

    private var size: Double { (value.first ?? 0) * (unit?.size ?? 1) }

    /// Where it stands.
    public var middle: SIMD3<Double> {
        switch form {
        case .ring(let middle, _, _), .side(let middle, _, _, _), .box(let middle, _, _): return middle
        case .rim(let apex, _, _, _, _), .fan(let apex, _, _): return apex
        case .tip(let from), .facing(let from), .line(let from, _, _): return from
        case .level(let at, _, _): return at
        }
    }

    // MARK: What is drawn

    /// The lines of it. One that is only looked at is drawn `toSize`, however small that is.
    public func lines(arm: Double, toSize: Bool = false) -> [Line] {
        let least = toSize ? 0 : arm * StageGrip.least
        switch form {
        case .ring(let middle, let facing, let past):
            // One of no size that goes on from another stands a little outside it, so that both can be told and held.
            return [Line(points: StageGrip.circle(middle, facing, past + max(size, least)), broken: size < least)]
        case .rim(let apex, let along, let far, _, let outermost):
            let edge = rim(apex, along, far ?? arm, least: least)
            let ring = Line(points: edge, broken: true)
            return outermost ? StageGrip.cone(apex, edge).map { Line(points: $0, broken: false) } : [ring]
        case .fan(let apex, let yaw, _):
            let half = half(of: size)
            let arc: [SIMD3<Double>] = (0...24).map { StageGrip.level(apex, yaw - half + 2 * half * Double($0) / 24, arm) }
            return [Line(points: [apex] + arc + [apex], broken: false)]
        case .side(let middle, let along, let beside, let span):
            return edges(middle, along, beside, span, least).map { Line(points: $0.line, broken: size / 2 < least) }
        case .box(let middle, let axes, _):
            let halves = reach(least)
            var out: [Line] = []
            for corner in 0..<8 {
                for bit in 0..<3 where corner & (1 << bit) == 0 {
                    out.append(Line(points: [StageGrip.corner(corner, middle, axes, halves), StageGrip.corner(corner | (1 << bit), middle, axes, halves)], broken: false))
                }
            }
            return out
        case .tip(let from), .facing(let from):
            return handles(arm: arm).map { Line(points: [from, $0.dot], broken: false) }
        case .level(let at, let base, _):
            let on = SIMD3(at.x, at.y, height)
            return [
                Line(points: StageGrip.circle(on, SIMD3(0, 0, 1), arm * 0.6), broken: false),
                Line(points: [SIMD3(at.x, at.y, base), on], broken: true),
            ]
        case .line(let from, let to, let solid):
            return [Line(points: [from, to], broken: !solid)]
        }
    }

    /// Where it can be taken hold of.
    public func handles(arm: Double) -> [Handle] {
        let least = arm * StageGrip.least
        switch form {
        case .ring(let middle, let facing, let past):
            let ring = StageGrip.circle(middle, facing, past + max(size, least))
            return [Handle(part: 0, dot: ring[0], line: ring)]
        case .rim(let apex, let along, let far, _, _):
            let edge = rim(apex, along, far ?? arm, least: least)
            return [Handle(part: 0, dot: edge[0], line: edge)]
        case .fan(let apex, let yaw, _):
            let half = half(of: size)
            return [half, -half].enumerated().map { part, turn in
                let end = StageGrip.level(apex, yaw + turn, arm)
                return Handle(part: part, dot: end, line: [apex, end])
            }
        case .side(let middle, let along, let beside, let span):
            return edges(middle, along, beside, span, least)
        case .box(let middle, let axes, _):
            let halves = reach(least)
            return (0..<6).map { part in
                let off = halves[part / 2] * (part % 2 == 0 ? 1 : -1)
                return Handle(part: part, dot: middle + axes[part / 2] * off, line: [])
            }
        case .tip(let from):
            let way = SIMD3(value[0], value[1], value[2]), length = simd_length(way)
            return length > 1e-9 ? [Handle(part: 0, dot: from + way * (arm / length), line: [])] : []
        case .facing(let from):
            return [Handle(part: 0, dot: StageGrip.level(from, size, arm), line: [])]
        case .level(let at, _, _):
            return [Handle(part: 0, dot: SIMD3(at.x, at.y, height), line: [])]
        case .line:
            return []
        }
    }

    // MARK: What a hand does

    /// Where a part of it may go while it is held. Nil for what is held as a place.
    public func path(_ part: Int, arm: Double) -> StagePath.Over? {
        switch form {
        case .ring(let middle, let facing, _): return .flat(through: middle, facing: facing)
        case .rim(let apex, let along, let far, _, _): return .cone(apex: apex, along: along, far: far ?? arm)
        case .fan(let apex, _, _): return .flat(through: apex, facing: SIMD3(0, 0, 1))
        case .side(let middle, let along, _, _): return .line(through: middle, along: along)
        case .box(let middle, let axes, _): return axes.indices.contains(part / 2) ? .line(through: middle, along: axes[part / 2]) : nil
        case .tip(let from): return .ball(middle: from, radius: arm)
        case .facing(let from): return .flat(through: from, facing: SIMD3(0, 0, 1))
        case .level(let at, _, _): return .line(through: at, along: SIMD3(0, 0, 1))
        case .line: return nil
        }
    }

    /// What the field becomes when the part that is held is moved to a place: in the field's own unit, within what it
    /// may be, and to the step a hand moves by. With an `arm` it allows for a shape too small to be held at its own edge,
    /// so that a handle where it is drawn says what the thing already has.
    public func value(at place: SIMD3<Double>, part: Int = 0, arm: Double = 0) -> [Double] {
        let one = unit?.size ?? 1, least = arm * StageGrip.least
        switch form {
        case .ring(let middle, _, let past):
            return [held(StageGrip.meant(simd_length(place - middle) - past, size, least) / one)]
        case .rim(let apex, let along, let far, let whole, _):
            let drawn = StageGrip.angle(place - apex, along)
            return [held(StageGrip.meant(drawn, half(of: size), StageGrip.narrowest(far ?? arm, least)) * (whole ? 2 : 1) / one)]
        case .fan(let apex, let yaw, let whole):
            let turned = atan2(place.y - apex.y, place.x - apex.x) - yaw
            return [held(abs(atan2(sin(turned), cos(turned))) * (whole ? 2 : 1) / one)]
        case .side(let middle, let along, _, _):
            return [held(2 * StageGrip.meant(abs(simd_dot(place - middle, along)), size / 2, least) / one)]
        case .box(let middle, let axes, let by):
            let axis = part / 2
            guard axes.indices.contains(axis), value.count == 3, abs(by[axis]) > 1e-9 else { return value }
            var next = value
            let each = one * abs(by[axis]), drawn = abs(simd_dot(place - middle, axes[axis]))
            next[axis] = held(StageGrip.meant(drawn, abs(value[axis]) * each, least) / each)
            return next
        case .tip(let from):
            let way = place - from, length = simd_length(way)
            guard length > 1e-9 else { return value }
            return [way.x, way.y, way.z].map { ($0 / length * 10_000).rounded() / 10_000 }
        case .facing(let from):
            return [held(atan2(place.y - from.y, place.x - from.x) / one)]
        case .level(_, let base, let down):
            return [held((place.z - base) * (down ? -1 : 1) / one)]
        case .line:
            return value
        }
    }

    /// A value as a stage's file holds it.
    public static func json(_ value: [Double]) -> JSON {
        value.count == 1 ? .number(value[0]) : .array(value.map { .number($0) })
    }

    // MARK: The arithmetic of it

    private func held(_ value: Double) -> Double {
        let stepped = unit?.stepped(value) ?? value
        return min(max(stepped, limits.lowerBound), limits.upperBound)
    }

    /// How large a shape is to be when a hand has `drawn` its edge out this far. One smaller than the `least` that can be
    /// held is held outside its own edge, so it begins at the size it has and is nothing once the hand is at its middle.
    /// On the way out it catches up: from twice the least on, its edge is under the hand.
    private static func meant(_ drawn: Double, _ size: Double, _ least: Double) -> Double {
        guard size < least else { return drawn }
        return drawn < least ? size * drawn / least : min(size + (drawn - least) * (2 - size / least), drawn)
    }

    /// The angle of the narrowest cone whose edge can be held, this far from its point.
    private static func narrowest(_ far: Double, _ least: Double) -> Double { atan(least / max(far, 1e-6)) }

    /// The height a level is at.
    private var height: Double {
        if case .level(_, let base, let down) = form { return base + size * (down ? -1 : 1) }
        return 0
    }

    /// An angle from the middle out, for one that may be kept from side to side.
    private func half(of angle: Double) -> Double {
        switch form {
        case .rim(_, _, _, let whole, _), .fan(_, _, let whole): return whole ? angle / 2 : angle
        default: return angle
        }
    }

    /// The two edges of a panel that one of its sides sets, each as long as the other side is.
    private func edges(_ middle: SIMD3<Double>, _ along: SIMD3<Double>, _ beside: SIMD3<Double>, _ span: Double, _ least: Double) -> [Handle] {
        let half = max(size / 2, least), long = max(span / 2, least)
        return [half, -half].enumerated().map { part, off in
            let dot = middle + along * off
            return Handle(part: part, dot: dot, line: [dot - beside * long, dot + beside * long])
        }
    }

    /// Half of a volume's size each way, as it is drawn.
    private func reach(_ least: Double) -> [Double] {
        guard case .box(_, _, let by) = form, value.count == 3 else { return [least, least, least] }
        return (0..<3).map { max(abs(value[$0] * by[$0]) * (unit?.size ?? 1), least) }
    }

    private func rim(_ apex: SIMD3<Double>, _ along: SIMD3<Double>, _ far: Double, least: Double) -> [SIMD3<Double>] {
        StageGrip.rim(apex, along, far: far, angle: max(half(of: size), StageGrip.narrowest(far, least)))
    }

    /// The edge of a cone. It lies on the flat that what the cone is pointed at stands on, out to sixty degrees. Past
    /// that it would run off to nowhere, so it keeps the length it has there and closes round behind.
    public static func rim(_ apex: SIMD3<Double>, _ along: SIMD3<Double>, far: Double, angle: Double) -> [SIMD3<Double>] {
        let slant = far / max(cos(angle), 0.5)
        return circle(apex + along * (slant * cos(angle)), along, slant * sin(angle))
    }

    /// The edge of a cone, and four lines to it from its point.
    static func cone(_ apex: SIMD3<Double>, _ rim: [SIMD3<Double>]) -> [[SIMD3<Double>]] {
        [rim] + stride(from: 0, to: rim.count - 1, by: max((rim.count - 1) / 4, 1)).map { [apex, rim[$0]] }
    }

    /// A ring as a run of points that ends where it began. The first is level with the middle.
    static func circle(_ middle: SIMD3<Double>, _ facing: SIMD3<Double>, _ radius: Double) -> [SIMD3<Double>] {
        let upright = abs(facing.z) > 0.95
        let side: SIMD3<Double> = simd_normalize(simd_cross(upright ? SIMD3(0, 1, 0) : SIMD3(0, 0, 1), facing))
        let other: SIMD3<Double> = simd_cross(facing, side)
        return (0...64).map { step in
            let turn = 2 * Double.pi * Double(step) / 64
            let out: SIMD3<Double> = side * cos(turn) + other * sin(turn)
            return middle + out * radius
        }
    }

    private static func level(_ from: SIMD3<Double>, _ yaw: Double, _ length: Double) -> SIMD3<Double> {
        from + SIMD3(cos(yaw), sin(yaw), 0) * length
    }

    private static func corner(_ corner: Int, _ middle: SIMD3<Double>, _ axes: [SIMD3<Double>], _ halves: [Double]) -> SIMD3<Double> {
        var out = middle
        for bit in 0..<3 { out += axes[bit] * (corner & (1 << bit) == 0 ? -halves[bit] : halves[bit]) }
        return out
    }

    /// The angle between two ways, in radians.
    static func angle(_ a: SIMD3<Double>, _ b: SIMD3<Double>) -> Double { atan2(simd_length(simd_cross(a, b)), simd_dot(a, b)) }
}

// MARK: - Following a hand

/// A line of sight, from the eye through a point of the screen.
public struct StageSight: Equatable, Sendable {
    public let eye: SIMD3<Double>
    public let way: SIMD3<Double>

    public init?(from eye: SIMD3<Double>, through place: SIMD3<Double>) {
        let along = place - eye, length = simd_length(along)
        guard length > 1e-9 else { return nil }
        self.eye = eye
        way = along / length
    }

    func at(_ length: Double) -> SIMD3<Double> { eye + way * length }
}

/// Where what is held goes as the hand moves: along a line, over a flat, over a ball, or over what the edge of a cone
/// sweeps as the cone opens. It keeps to the path and stays under the pointer.
public struct StagePath: Equatable, Sendable {
    public enum Over: Equatable, Sendable {
        case line(through: SIMD3<Double>, along: SIMD3<Double>)
        case flat(through: SIMD3<Double>, facing: SIMD3<Double>)
        case ball(middle: SIMD3<Double>, radius: Double)
        case cone(apex: SIMD3<Double>, along: SIMD3<Double>, far: Double)
    }

    private let over: Over
    /// Where it was last.
    private var last: SIMD3<Double>
    /// Whether it is on the half of a ball that faces away from the eye, and whether the hand has gone past the edge.
    private var behind = false
    private var outside = false

    /// `held` is the point of the shape that was taken hold of, and `sight` the line it was seen along.
    public init(_ over: Over, held: SIMD3<Double>, sight: StageSight) {
        self.over = over
        last = held
        if case .ball(let middle, _) = over { behind = simd_dot(held - middle, sight.way) > 0 }
    }

    /// The point of the path under a line of sight. Nil where there is none, such as on level ground above the horizon:
    /// what is held then stays where it was.
    public mutating func follow(_ sight: StageSight) -> SIMD3<Double>? {
        switch over {
        case .line(let through, let along):
            let between = through - sight.eye, lean = simd_dot(along, sight.way), square = 1 - lean * lean
            // Seen along its own length a line is a point, and the least move of a hand would be a great one along it.
            guard square > 0.01 else { return nil }
            last = through + along * ((lean * simd_dot(between, sight.way) - simd_dot(between, along)) / square)
            return last
        case .flat(let through, let facing):
            guard let met = StagePath.meet(sight, through, facing) else { return nil }
            last = met
            return last
        case .ball(let middle, let radius):
            guard let (near, beyond) = StagePath.cross(sight, middle, radius) else {
                // Past its edge it stays on the edge. Coming back, it is round on the other side: a direction that
                // points away from the eye is turned to point at it by going over the edge.
                outside = true
                last = StagePath.edge(sight, middle, radius)
                return last
            }
            if outside { behind.toggle() }
            outside = false
            last = behind ? beyond : near ?? beyond
            return last
        case .cone(let apex, let along, let far):
            if let met = StagePath.meet(sight, apex + along * far, along), StageGrip.angle(met - apex, along) <= .pi / 3 {
                last = met
                return last
            }
            // Past sixty degrees the edge of the cone sweeps a ball. Of the two places the hand may mean, it is the one
            // nearer to where it was.
            guard let (near, beyond) = StagePath.cross(sight, apex, far * 2) else {
                last = StagePath.edge(sight, apex, far * 2)
                return last
            }
            if let near, simd_distance(near, last) < simd_distance(beyond, last) { last = near } else { last = beyond }
            return last
        }
    }

    /// Where a line of sight meets a flat. Seen from its edge a flat is a line, and what counts is how far along it the
    /// hand is, so that is the point of the sight nearest to its middle.
    private static func meet(_ sight: StageSight, _ through: SIMD3<Double>, _ facing: SIMD3<Double>) -> SIMD3<Double>? {
        let lean = simd_dot(facing, sight.way), between = through - sight.eye
        guard abs(lean) > 0.03 else { return sight.at(max(simd_dot(between, sight.way), 0)) }
        let length = simd_dot(between, facing) / lean
        // Towards the horizon a flat goes on for ever. Ten kilometres is far enough for a stage.
        return length > 0 && length < 1e6 ? sight.at(length) : nil
    }

    /// The two places a line of sight crosses a ball, the nearer first. The nearer is nil when it is behind the eye.
    private static func cross(_ sight: StageSight, _ middle: SIMD3<Double>, _ radius: Double) -> (near: SIMD3<Double>?, beyond: SIMD3<Double>)? {
        let along = simd_dot(middle - sight.eye, sight.way), off = simd_length(sight.at(along) - middle)
        guard off < radius else { return nil }
        let half = (radius * radius - off * off).squareRoot()
        return (along - half > 0 ? sight.at(along - half) : nil, sight.at(along + half))
    }

    /// The place on the edge of a ball, as the eye sees it, nearest to a line of sight that misses it.
    private static func edge(_ sight: StageSight, _ middle: SIMD3<Double>, _ radius: Double) -> SIMD3<Double> {
        let out = sight.at(simd_dot(middle - sight.eye, sight.way)) - middle, length = simd_length(out)
        return length > 1e-9 ? middle + out * (radius / length) : middle
    }
}
