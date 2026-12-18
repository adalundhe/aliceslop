import Foundation
import OrraKit
import simd

/// A list of things with places that the game publishes, such as its lamps or its loose bodies. Each is a layer
/// that can be drawn over the picture.
struct WorldList: Identifiable, Equatable {
    /// The method that answers with the list.
    let method: MethodInfo
    /// The member of the answer that holds the things, or nothing when the answer is itself the list.
    let key: String

    var id: String { method.name + "#" + key }
    var owner: String { WorldShapes.owner(of: method.name) }

    /// What the list is called. A method named for what it lists gives the name: "lamps". One that lists
    /// something beside what it is named for is called by its system and that thing: "Lighting lamps".
    var title: String {
        let last = WorldShapes.lastWord(of: method.name)
        if key.isEmpty || key.caseInsensitiveCompare(last) == .orderedSame { return Property.name(last).label }
        return Property.name(owner).label + " " + Property.name(key).label.lowercased()
    }

    /// What to ask the method with. Where it takes a whole number called `limit`, it is asked for as many
    /// things as it allows, up to `most`: left out, the game gives only the nearest few.
    func question(most: Int) -> JSON {
        guard let rule = method.properties.first(where: { $0.name == "limit" })?.schema, rule["type"].stringValue == "integer" else { return .object(JSONObject()) }
        var wanted = Double(most)
        if let ceiling = rule["maximum"].doubleValue { wanted = min(wanted, ceiling) }
        if let floor = rule["minimum"].doubleValue { wanted = max(wanted, floor) }
        return JSON(pairs: ["limit": JSON(wanted.rounded())])
    }
}

/// One thing of a list: a lamp, a body.
struct WorldThing: Identifiable, Equatable {
    /// The list it came in.
    let list: String
    /// Its id as words, which tells it from the others of its list.
    let key: String
    /// Its id as the game wrote it, which is what a method that acts on it is sent.
    let target: JSON
    /// Where it is, in world centimetres.
    let at: SIMD3<Double>
    /// Everything the list said about it.
    let record: JSON

    var id: String { list + "/" + key }
    /// The system whose list it came in.
    var owner: String { WorldShapes.owner(of: list) }
    /// The entity it belongs to, when its record names one.
    var entity: String? { record["entity"].stringValue.flatMap { $0.isEmpty ? nil : $0 } }
}

/// How many things of a list are marked, and how many there are in all when the game says.
struct WorldCount: Equatable {
    let marked: Int
    let total: Int?
}

/// A method that does something to one thing of a list.
struct WorldAction: Identifiable, Equatable {
    enum Kind: Equatable {
        /// It takes one number, by this name: a value dragged at the thing.
        case dial(String)
        /// It takes three numbers that are one vector, named by this stem and X, Y and Z: a pull dragged from
        /// the thing across the picture.
        case push(String)
        /// It takes `x`, `y` and `z`: somewhere to put the thing, which is dragged there.
        case place
        /// Anything else, which is filled in as a form.
        case form
    }

    let method: MethodInfo
    let kind: Kind
    /// The lists whose things it acts on.
    let lists: [String]

    var id: String { method.name }
    var title: String { Property.name(WorldShapes.lastWord(of: method.name)).label }

    /// What the game says of one of its parameters.
    func rule(_ parameter: String) -> JSON { method.params["properties"][parameter] }

    /// The limits of a number it takes, when the game gives both.
    func range(_ parameter: String) -> ClosedRange<Double>? {
        guard let least = rule(parameter)["minimum"].doubleValue, let most = rule(parameter)["maximum"].doubleValue, least < most else { return nil }
        return least...most
    }

    /// A number brought inside the limits the game gives for it.
    func limited(_ value: Double, _ parameter: String) -> Double {
        var kept = value
        if let most = rule(parameter)["maximum"].doubleValue { kept = min(kept, most) }
        if let least = rule(parameter)["minimum"].doubleValue { kept = max(kept, least) }
        return kept
    }

    /// For a push, the names of its three numbers.
    var axes: [String] {
        guard case .push(let stem) = kind else { return [] }
        return ["X", "Y", "Z"].map { stem + $0 }
    }

    /// For a push, the longest vector it takes whichever way it points: the least of its limits on either side of
    /// nothing. Nil when the game does not say the most of all three, since a drag then has nothing to be
    /// measured against.
    var reach: Double? {
        let most = axes.compactMap { rule($0)["maximum"].doubleValue }
        let other = axes.compactMap { rule($0)["minimum"].doubleValue }.map { -$0 }.filter { $0 > 0 }
        guard most.count == 3, let least = (most + other).min(), least > 0 else { return nil }
        return least
    }

    /// For a push, the unit its three numbers are in: the one their name ends in, or else the one all three
    /// descriptions open with. Empty when the game gives neither.
    var unit: String {
        guard case .push(let stem) = kind else { return "" }
        let named = Property.name(stem).unit
        if !named.isEmpty { return named }
        let units = Set(axes.map { WorldShapes.unit(opening: rule($0)["description"].stringValue ?? "") })
        return units.count == 1 ? units.first ?? "" : ""
    }
}

/// What a ray cast into the world met.
struct WorldHit: Equatable {
    /// What sort of thing the game says it is.
    let kind: String
    /// Its id as words, when it has one.
    let key: String?
    /// The entity it belongs to, the game's name for that, and what it is made of, when the game says.
    let entity: String?
    let name: String?
    let material: String?
    /// Where the ray met it, in world centimetres.
    let point: SIMD3<Double>
    /// The way its surface faces there, one long, when the game says.
    let normal: SIMD3<Double>?

    /// Nil for an answer that met nothing, or that does not say where.
    init?(_ answer: JSON) {
        guard answer["hit"].boolValue == true, let point = WorldShapes.place(answer["pointCm"]) else { return nil }
        self.point = point
        normal = WorldShapes.place(answer["normal"]).flatMap { simd_length($0) > 1e-6 ? simd_normalize($0) : nil }
        kind = answer["kind"].stringValue ?? ""
        key = WorldShapes.idText(answer["id"])
        entity = answer["entity"].stringValue.flatMap { $0.isEmpty ? nil : $0 }
        name = answer["name"].stringValue.flatMap { $0.isEmpty ? nil : $0 }
        material = answer["material"].stringValue.flatMap { $0.isEmpty ? nil : $0 }
    }
}

/// What is at a place in the picture.
enum WorldFound: Equatable {
    case nothing
    /// A thing of a list, pointed at by its marker.
    case thing(WorldThing)
    /// What a ray met there, and the thing of a list that is, when it is one.
    case hit(WorldHit, WorldThing?)

    var thing: WorldThing? {
        switch self {
        case .nothing: return nil
        case .thing(let thing): return thing
        case .hit(_, let thing): return thing
        }
    }

    var hit: WorldHit? {
        if case .hit(let hit, _) = self { return hit }
        return nil
    }

    /// The place in the world it was found at: where the ray met it, or where the thing stands.
    var point: SIMD3<Double>? {
        switch self {
        case .nothing: return nil
        case .thing(let thing): return thing.at
        case .hit(let hit, _): return hit.point
        }
    }

    /// The entity it says it belongs to.
    var entity: String? { hit?.entity ?? thing?.entity }
}

/// One number of the ground that the game samples on a grid, such as how warm the air is: a layer that can be laid
/// over the picture.
struct WorldField: Identifiable, Equatable {
    /// The method that samples it.
    let method: MethodInfo
    /// The member of the answer that holds it.
    let key: String

    var id: String { method.name + "#" + key }
    var owner: String { WorldShapes.owner(of: method.name) }
    var title: String { Property.name(key).label }
    var unit: String { Property.name(key).unit }

    /// A value of it as it is read.
    func written(_ value: Double) -> String { Property.brief(value) + (unit.isEmpty ? "" : " " + unit) }
}

/// How Studio tells what the game publishes about its world, from shape alone. These are all the conventions the
/// tools in the picture rest on, and this is the only place they are written. A game that publishes another
/// list, dial, push, place, probe or field in these shapes has it shown with no change here. The world's z is up, and
/// everything is in centimetres.
///
/// - `camera.optics` is the picture's own camera, and the one method known by name.
/// - A method **lists things** when it only reads, needs no parameter, and its answer holds, at the top or one
///   member down, a list of records that each have an `id` and a `positionCm` of three numbers. Which methods
///   do can only be found by asking, so one is not asked when its own summary says that calling it saves,
///   writes or captures something. An empty list says nothing yet and is asked about again later. An answer with
///   one list in it says under `total` how many things there are, where it holds only some of them.
/// - A method **acts on a thing** of a list when it belongs to the same system (the name before the first dot),
///   does more than read, and requires an `id`. Where its `id` is described as coming "from" one of that
///   system's methods, it acts on that method's things alone. Requiring one number besides, it is a **dial**;
///   requiring three numbers named by one stem and X, Y and Z, it is a **push**; requiring exactly `x`, `y` and `z`,
///   it **places** the thing there, on the terms its list gives its place in; otherwise it is a form.
/// - A thing's record may say half its size under `halfCm`, three numbers. Put on a surface it stands that far off it.
/// - A thing's record says what a dial stands at under the parameter's own name. A record that says
///   `adjustable: false`, and a list whose answer says `editable: false`, are only read.
/// - Two lists of one system that give one `id` to something at one place mean one thing by it. So a loose body
///   that was found among the shapes is pushed as the body it is.
/// - A method **probes a point** when it only reads and requires exactly `x`, `y` and `z`, or `x` and `y`, and does not
///   sample the ground.
/// - The method that **picks** only reads and requires exactly `fromX`, `fromY`, `fromZ`, `toX`, `toY`, `toZ`.
///   It answers `hit`, and then `pointCm`, and what it can of `normal`, `kind`, `id`, `entity`, `name` and `material`.
/// - A method **samples the ground** when it only reads, requires `x`, `y` and `z`, takes `stepCm`, `columns` and `rows`
///   as numbers too, and requires nothing else. It answers with `lowCm`, the x and y of its first point, and the
///   `stepCm`, `columns` and `rows` it used. Points run along x and rows up y. Each member with a number for every
///   point, row by row or in one run, and null where there is none, is a **field** that can be laid over the picture.
///   It is laid at the height of the one named `floor` in centimetres, and an answer without that one offers none. One
///   answer is taken to hold no more points in all than the most it allows along one side.
/// - The player's own entity is the one the game's list of entities gives the kind `player`.
enum WorldShapes {
    /// The picture's own camera.
    static let optics = "camera.optics"
    /// The kind the game's list of entities gives its player, and the name of the system that publishes her.
    static let playerKind = "player"
    /// The two ends of a ray, as a method that casts one names them.
    static let rayFrom = ["fromX", "fromY", "fromZ"]
    static let rayTo = ["toX", "toY", "toZ"]
    /// A place, as a method that takes one names its numbers.
    static let coordinates = ["x", "y", "z"]
    /// What a method that samples the ground is told of its grid.
    static let gridding = ["columns", "rows", "stepCm"]

    /// The system a method belongs to: the part of its name before the first dot.
    static func owner(of method: String) -> String { String(method.split(separator: ".").first ?? "") }

    /// The last word of a method's name, which says what it gives or does.
    static func lastWord(of method: String) -> String { String(method.split(separator: ".").last ?? "") }

    static func reads(_ method: MethodInfo) -> Bool { method.access == "read" }

    private static func isNumber(_ rule: JSON) -> Bool { rule["type"].stringValue == "number" || rule["type"].stringValue == "integer" }

    /// Whether every one of these parameters of a method is a number.
    private static func numbers(_ names: [String], of method: MethodInfo) -> Bool {
        names.allSatisfy { isNumber(method.params["properties"][$0]) }
    }

    // MARK: Lists

    /// Whether a method's own summary says that calling it leaves something behind, as saving a picture of the
    /// frame does. Access cannot tell: the game counts such a method as one that only reads, since it changes
    /// nothing in the world.
    static func leavesSomething(_ method: MethodInfo) -> Bool {
        method.summary.lowercased().split(whereSeparator: { !$0.isLetter }).contains { word in
            word.hasPrefix("save") || word.hasPrefix("saving") || word.hasPrefix("writ") || word.hasPrefix("captur")
        }
    }

    /// Whether a method may be asked, with nothing, to see whether it lists things.
    static func mayList(_ method: MethodInfo) -> Bool {
        reads(method) && method.required.isEmpty && method.name != optics && !leavesSomething(method)
    }

    /// An id as words: text, or a whole number. Nil for anything else, and for no text at all.
    static func idText(_ value: JSON) -> String? {
        if let text = value.stringValue { return text.isEmpty ? nil : text }
        return value.intValue.map { String($0) }
    }

    /// A place: exactly three numbers.
    static func place(_ value: JSON) -> SIMD3<Double>? {
        guard let entries = value.arrayValue, entries.count == 3 else { return nil }
        let numbers = entries.compactMap(\.doubleValue)
        guard numbers.count == 3, numbers.allSatisfy(\.isFinite) else { return nil }
        return SIMD3(numbers[0], numbers[1], numbers[2])
    }

    /// What a list in an answer turned out to hold.
    enum Told: Equatable {
        /// Things: every record has an id and a place.
        case things
        /// Nothing at the moment, so it cannot be told what it would hold.
        case nothing
        /// Something else.
        case other
    }

    static func tell(_ items: [JSON]) -> Told {
        if items.isEmpty { return .nothing }
        return items.allSatisfy { $0.objectValue != nil && idText($0["id"]) != nil && place($0["positionCm"]) != nil } ? .things : .other
    }

    /// Every list an answer holds at the top or one member down, by the member that holds it. The answer
    /// itself, when it is a list, is the member with no name.
    static func lists(in answer: JSON) -> [(key: String, told: Told)] {
        if let items = answer.arrayValue { return [("", tell(items))] }
        return (answer.objectValue?.members ?? []).compactMap { member in member.value.arrayValue.map { (member.key, tell($0)) } }
    }

    /// The things of a list in what its method answered, no more than `most` of them. A record without an id
    /// or a place is left out: it cannot be drawn or acted on.
    static func things(of list: WorldList, in answer: JSON, most: Int) -> [WorldThing] {
        let items = (list.key.isEmpty ? answer : answer[list.key]).arrayValue ?? []
        return items.prefix(max(most, 0)).compactMap { item in
            guard let key = idText(item["id"]), let at = place(item["positionCm"]) else { return nil }
            return WorldThing(list: list.id, key: key, target: item["id"], at: at, record: item)
        }
    }

    /// Whether a list's answer says that this session may not change its things.
    static func closed(_ answer: JSON) -> Bool { answer["editable"].boolValue == false }

    /// How many things there are in all, when an answer says. Where it holds several lists nobody can tell which
    /// of them it counts.
    static func total(_ answer: JSON) -> Int? {
        guard lists(in: answer).count == 1 else { return nil }
        return answer["total"].intValue.map { Int($0) }
    }

    /// Short names for a row of buttons, each with its system's name in front where two would read the same.
    static func apart(_ named: [(owner: String, title: String)]) -> [String] {
        named.map { one in
            named.filter { $0.title == one.title }.count == 1 ? one.title : Property.name(one.owner).label + " " + one.title.lowercased()
        }
    }

    // MARK: What acts on a thing

    /// The three numbers of one vector among these names: one stem with X, Y and Z after it.
    static func vectorStem(_ names: [String]) -> String? {
        guard names.count == 3, let first = names.first(where: { $0.hasSuffix("X") }) else { return nil }
        let stem = String(first.dropLast())
        return !stem.isEmpty && names.contains(stem + "Y") && names.contains(stem + "Z") ? stem : nil
    }

    /// The methods that act on the things of these lists, in the order the game publishes them.
    @MainActor
    static func actions(in methods: [MethodInfo], on lists: [WorldList]) -> [WorldAction] {
        methods.compactMap { method in
            guard !reads(method), method.required.contains("id") else { return nil }
            var reached = lists.filter { $0.owner == owner(of: method.name) }
            // "The lamp's id from lighting.lamps" is that list's alone, however many lists its system has.
            if let source = EntityControls.source(of: method), owner(of: source) == owner(of: method.name), methods.contains(where: { $0.name == source }) {
                reached = reached.filter { $0.method.name == source }
            }
            guard !reached.isEmpty else { return nil }
            let others = method.required.filter { $0 != "id" }
            let kind: WorldAction.Kind
            if others.count == 1, numbers(others, of: method) {
                kind = .dial(others[0])
            } else if numbers(others, of: method), let stem = vectorStem(others) {
                kind = .push(stem)
            } else if others.sorted() == coordinates, numbers(others, of: method) {
                kind = .place
            } else {
                kind = .form
            }
            return WorldAction(method: method, kind: kind, lists: reached.map(\.id))
        }
    }

    /// Whether anything acts on the things of a list.
    static func acted(_ list: String, by actions: [WorldAction]) -> Bool { actions.contains { $0.lists.contains(list) } }

    /// A thing as it stands in a list of its system that something acts on, when nothing acts on the list it was
    /// found in: the loose body that one of the physics world's shapes is. The thing itself when there is none.
    static func twin(of thing: WorldThing, in lists: [WorldList], things: [String: [WorldThing]], actions: [WorldAction]) -> WorldThing {
        guard !acted(thing.list, by: actions) else { return thing }
        for list in lists where list.owner == thing.owner && acted(list.id, by: actions) {
            // Two centimetres is nothing to look at, and more than the rounding of two answers.
            if let same = things[list.id]?.first(where: { $0.key == thing.key && simd_distance($0.at, thing.at) < 2 }) { return same }
        }
        return thing
    }

    /// The unit a description opens with, when it opens with one the engine writes: "Newton-seconds along
    /// world X." is in N·s. The units are the ones every field's name is read for, and are not listed again.
    static func unit(opening description: String) -> String {
        let first = description.split(separator: " ").first.map(String.init) ?? ""
        let word = first.split(whereSeparator: { !$0.isLetter && !$0.isNumber }).map { $0.prefix(1).uppercased() + $0.dropFirst() }.joined()
        return word.isEmpty ? "" : Property.name("of" + word).unit
    }

    // MARK: Probes and picking

    /// The methods that answer about one point.
    static func probes(in methods: [MethodInfo]) -> [MethodInfo] {
        methods.filter { method in
            let needed = method.required.sorted()
            return reads(method) && (needed == coordinates || needed == ["x", "y"]) && numbers(needed, of: method) && !samples(method)
        }
    }

    /// What to ask a probe with, about one place.
    static func question(for probe: MethodInfo, at place: SIMD3<Double>) -> JSON {
        var asked = JSONObject()
        asked["x"] = JSON(place.x)
        asked["y"] = JSON(place.y)
        if probe.required.contains("z") { asked["z"] = JSON(place.z) }
        return .object(asked)
    }

    /// The method that casts a ray.
    static func picker(in methods: [MethodInfo]) -> MethodInfo? {
        methods.first { method in
            reads(method) && method.required.sorted() == (rayFrom + rayTo).sorted() && numbers(method.required, of: method)
        }
    }

    /// The two ends of a ray for a method that casts one: from where the camera stands to as far along the line
    /// of sight as the method's own limits let the far end go. Nil when the camera stands outside those limits,
    /// or when the method gives none, since the ray then has no length that is not a guess.
    static func span(from origin: SIMD3<Double>, along direction: SIMD3<Double>, for picker: MethodInfo) -> (from: SIMD3<Double>, to: SIMD3<Double>)? {
        let rules = picker.params["properties"]
        var furthest = Double.infinity
        for axis in 0..<3 {
            let start = rules[rayFrom[axis]], end = rules[rayTo[axis]]
            if let least = start["minimum"].doubleValue, origin[axis] < least { return nil }
            if let most = start["maximum"].doubleValue, origin[axis] > most { return nil }
            if let least = end["minimum"].doubleValue, origin[axis] < least { return nil }
            if let most = end["maximum"].doubleValue, origin[axis] > most { return nil }
            if direction[axis] > 0, let most = end["maximum"].doubleValue { furthest = min(furthest, (most - origin[axis]) / direction[axis]) }
            if direction[axis] < 0, let least = end["minimum"].doubleValue { furthest = min(furthest, (least - origin[axis]) / direction[axis]) }
        }
        // A little short of the limit, so that rounding cannot carry the far end over it.
        let length = furthest * 0.999
        guard length.isFinite, length > 0 else { return nil }
        return (origin, origin + direction * length)
    }

    /// What to ask a method that casts a ray with.
    static func question(for picker: MethodInfo, from: SIMD3<Double>, to: SIMD3<Double>) -> JSON {
        var asked = JSONObject()
        for axis in 0..<3 {
            asked[rayFrom[axis]] = JSON(from[axis])
            asked[rayTo[axis]] = JSON(to[axis])
        }
        return .object(asked)
    }

    /// The thing of a list that a ray met, by its id, among the lists of the system that cast the ray. Where
    /// two of its lists hold it, it is taken from one that something acts on.
    static func thing(for hit: WorldHit, pickedBy picker: MethodInfo, in lists: [WorldList], things: [String: [WorldThing]], actions: [WorldAction]) -> WorldThing? {
        guard let key = hit.key else { return nil }
        let found = lists.filter { $0.owner == owner(of: picker.name) }.compactMap { list in things[list.id]?.first { $0.key == key } }
        return found.first { acted($0.list, by: actions) } ?? found.first
    }

    // MARK: A pull across the picture

    /// How much of the most a method takes a drag stands for. `share` is the drag's length in pictures' heights,
    /// and one whole height or more is all of it.
    ///
    /// Equal lengths of drag multiply what is given, and do not add to it. A game's limit covers the heaviest
    /// thing it holds, a million newton-seconds in this one, where a crate takes a few dozen: on a straight scale
    /// the first pixel of a drag would already be more than the crate may be given. A limit of about one, which
    /// needs no such help, comes out nearly straight.
    static func strength(_ share: Double, of reach: Double) -> Double {
        guard share > 0, reach > 0 else { return 0 }
        return min(pow(1 + reach, min(share, 1)) - 1, reach)
    }

    /// The vector a drag across the picture stands for: from a place in the world to where the pointer is, in
    /// the plane of the picture through that place, and as long as `strength` makes of the drag. Nil when the
    /// place is behind the camera, and until the pointer is a pixel away from it.
    static func pull(from place: SIMD3<Double>, to pixel: SIMD2<Double>, through camera: WorldCamera, reach: Double) -> (vector: SIMD3<Double>, length: Double)? {
        guard let tail = camera.project(place, margin: .infinity), let steps = camera.pixelSteps(at: place) else { return nil }
        let across = pixel.x - tail.pixel.x, down = pixel.y - tail.pixel.y
        let drawn = (across * across + down * down).squareRoot()
        let way = steps.right * across - steps.up * down
        let size = simd_length(way)
        guard drawn >= 1, size > 0, size.isFinite else { return nil }
        let length = strength(drawn / camera.height, of: reach)
        return (way / size * length, length)
    }

    // MARK: Putting a thing somewhere

    /// Whether what a ray met is the very thing that is being carried, or another part of the same entity.
    static func isItself(_ hit: WorldHit, _ held: WorldFound, pickedBy picker: MethodInfo) -> Bool {
        if let thing = held.thing, thing.owner == owner(of: picker.name), hit.key == thing.key { return true }
        return hit.entity != nil && hit.entity == held.entity
    }

    /// Where a thing goes that is put on what a ray met: off the surface by half its own size that way, so that it
    /// stands on a floor and touches a wall, and is sunk into neither. With no size in its record its own place is
    /// put on the surface, and a surface that does not say how it faces is taken for a floor.
    static func seat(_ thing: WorldThing, on hit: WorldHit) -> SIMD3<Double> {
        let half = place(thing.record["halfCm"]) ?? .zero, out = hit.normal ?? SIMD3(0, 0, 1)
        return hit.point + out * simd_dot(simd_abs(out), simd_abs(half))
    }

    /// Where a line of sight meets the level at some height. Nil when it looks away from that level, or so flatly
    /// along it that a hair's breadth of the pointer would be metres.
    static func level(_ height: Double, from origin: SIMD3<Double>, along direction: SIMD3<Double>) -> SIMD3<Double>? {
        guard abs(direction.z) > 0.02 else { return nil }
        let along = (height - origin.z) / direction.z
        return along > 0 ? origin + direction * along : nil
    }

    /// How high a line of sight passes over a place: where it goes through the upright there that faces the eye. Nil
    /// from straight above or below, and when it looks well to the side.
    static func height(over place: SIMD3<Double>, from origin: SIMD3<Double>, along direction: SIMD3<Double>) -> Double? {
        let facing = SIMD3(place.x - origin.x, place.y - origin.y, 0)
        let far = simd_length(facing), toward = simd_dot(direction, facing)
        guard far > 1, toward > 0.1 * far else { return nil }
        return origin.z + direction.z * (far * far / toward)
    }

    /// A distance as a person says it: in centimetres up to a metre, and in metres from there.
    static func far(_ centimetres: Double) -> String {
        centimetres < 99.5 ? "\(Int(centimetres.rounded())) cm" : Property.brief(centimetres / 100) + " m"
    }

    // MARK: The ground

    /// Whether a method samples the ground on a grid round one point.
    static func samples(_ method: MethodInfo) -> Bool {
        reads(method) && coordinates.allSatisfy(method.required.contains) && numbers(coordinates + gridding, of: method)
            && method.required.allSatisfy { (coordinates + gridding).contains($0) }
    }

    /// Whether a member of such an answer is the height of the floor, by its name.
    static func isFloor(_ key: String) -> Bool {
        let named = Property.name(key)
        return named.unit == "cm" && named.label.caseInsensitiveCompare("floor") == .orderedSame
    }

    // MARK: What may only be read

    /// Why nothing of the player character's is changed from here.
    static let authored = "The player character is authored by hand. Here she is only read."

    /// Why whatever belongs to this entity may only be read, or nil when it may be changed. The player
    /// character is authored by hand and is never pushed or adjusted from here. Until the game has listed its
    /// player, nothing that belongs to an entity can be told from her, so nothing is changed.
    static func lock(entity: String?, among entities: [EntitySummary]) -> String? {
        guard let entity else { return nil }
        let players = entities.filter { $0.kind == playerKind }
        if players.isEmpty { return "The game has not listed its player yet, so nothing that belongs to an entity is changed from here." }
        return players.contains { $0.id == entity } ? authored : nil
    }
}
