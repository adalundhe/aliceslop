import OrraKit
import SwiftUI
import simd

/// How the ground is asked for round a place: a square of points, in strips where the game does not answer all of
/// it at once. The points lie on whole steps of the world, so that they stay where they are while the square moves
/// along with the camera.
struct WorldGridPlan: Equatable {
    /// The side of the square, in points, and the distance between two of them. Twenty metres across is what can be
    /// made out round somebody's feet, and half a metre is about one step.
    static let side = 40
    static let stepCm = 50.0
    /// The most strips a square may take, since the game answers each between two of its frames. A game that says
    /// less in each has a smaller square.
    static let mostStrips = 8

    let method: MethodInfo
    /// The first point, which has the least x and the least y, and the height it is all asked for at.
    let low: SIMD3<Double>
    let step: Double
    let columns: Int
    let rows: Int
    /// How many rows are asked for at once.
    let each: Int

    /// The square round a place. Nil when the game allows none, which is when it allows no row of two points.
    init?(_ method: MethodInfo, round place: SIMD3<Double>, side: Int = WorldGridPlan.side) {
        func limit(_ name: String, _ bound: String) -> Double? { method.params["properties"][name][bound].doubleValue }
        let across = limit("columns", "maximum") ?? .infinity, down = limit("rows", "maximum") ?? .infinity
        // One answer holds no more points than the most it allows along one side: a game that allows 256 of either
        // allows 256 in all.
        let whole = min(across, down)
        var found: (side: Int, each: Int)?
        for tried in stride(from: side, through: 2, by: -1) where Double(tried) <= across {
            let each = Int(min(whole / Double(tried), down, Double(tried)))
            if each >= 1, (tried + each - 1) / each <= WorldGridPlan.mostStrips {
                found = (tried, each)
                break
            }
        }
        guard let found else { return nil }
        self.init(method, round: place, columns: found.side, rows: found.side, each: found.each)
    }

    private init(_ method: MethodInfo, round place: SIMD3<Double>, columns: Int, rows: Int, each: Int) {
        let rule = method.params["properties"]["stepCm"]
        let between = max(min(WorldGridPlan.stepCm, rule["maximum"].doubleValue ?? .infinity), rule["minimum"].doubleValue ?? 0)
        func first(_ middle: Double, _ count: Int) -> Double { ((middle / between).rounded() - Double(count / 2)) * between }
        self.method = method
        self.columns = columns
        self.rows = rows
        self.each = each
        step = between
        low = SIMD3(first(place.x, columns), first(place.y, rows), place.z)
    }

    /// A few points, to see what a method gives for each.
    static func sample(_ method: MethodInfo, round place: SIMD3<Double>) -> WorldGridPlan { WorldGridPlan(method, round: place, columns: 2, rows: 3, each: 3) }

    var strips: Int { (rows + each - 1) / each }

    /// What to ask the method with for one strip. It is told the middle of what it is to sample.
    func question(_ strip: Int) -> JSON {
        let from = strip * each, count = min(each, rows - from)
        var asked = JSONObject()
        asked["x"] = JSON(low.x + step * Double(columns - 1) / 2)
        asked["y"] = JSON(low.y + step * (Double(from) + Double(count - 1) / 2))
        asked["z"] = JSON(low.z)
        asked["stepCm"] = JSON(step)
        asked["columns"] = JSON(columns)
        asked["rows"] = JSON(count)
        return .object(asked)
    }
}

/// The ground as the game sampled it: some numbers at every point of a grid, one of which is the height of the
/// floor there.
struct WorldGrid: Equatable {
    /// The first point, which has the least x and the least y, in world centimetres.
    let low: SIMD2<Double>
    let step: Double
    let columns: Int
    let rows: Int
    /// The members that hold a number for every point, in the order the game gives them.
    let keys: [String]
    /// What each holds: a row after a row from the first point, and none where the game gave none.
    let values: [String: [Double?]]
    /// The member that is the height of the floor.
    let floor: String

    /// Reads an answer. Nil when it does not say where its points are, and when it does not say how high the floor
    /// is, since nothing of it could then be laid anywhere.
    init?(_ answer: JSON) {
        guard let from = answer["lowCm"].arrayValue, from.count == 2, let x = from[0].doubleValue, let y = from[1].doubleValue,
            let step = answer["stepCm"].doubleValue, step > 0, let across = answer["columns"].intValue, let down = answer["rows"].intValue,
            (1...4096).contains(across), (1...4096).contains(down)
        else { return nil }
        let columns = Int(across), rows = Int(down)
        var keys: [String] = [], values: [String: [Double?]] = [:]
        for member in answer.objectValue?.members ?? [] {
            guard let numbers = WorldGrid.numbers(member.value, columns: columns, rows: rows) else { continue }
            keys.append(member.key)
            values[member.key] = numbers
        }
        guard let floor = keys.first(where: WorldShapes.isFloor) else { return nil }
        (self.low, self.step, self.columns, self.rows) = (SIMD2(x, y), step, columns, rows)
        (self.keys, self.values, self.floor) = (keys, values, floor)
    }

    /// The strips of one square put together, in the order they were asked for. Nil when they do not follow on
    /// each other, as when the game did not sample what it was asked to.
    init?(strips: [WorldGrid]) {
        guard let first = strips.first else { return nil }
        var rows = 0, keys: [String] = []
        for strip in strips {
            let due = SIMD2(first.low.x, first.low.y + first.step * Double(rows))
            guard strip.columns == first.columns, strip.step == first.step, strip.floor == first.floor, simd_distance(strip.low, due) < first.step / 100 else { return nil }
            rows += strip.rows
            keys += strip.keys.filter { !keys.contains($0) }
        }
        // A number that a strip has none of at all is left out of its answer, and stands for none here.
        values = Dictionary(uniqueKeysWithValues: keys.map { key in (key, strips.flatMap { $0.values[key] ?? Array(repeating: nil, count: $0.columns * $0.rows) }) })
        (self.low, step, columns, self.rows) = (first.low, first.step, first.columns, rows)
        (self.keys, floor) = (keys, first.floor)
    }

    /// One number for every point, row by row or in one run, where null is none. Nil for anything else, and for
    /// what holds no number at all.
    static func numbers(_ value: JSON, columns: Int, rows: Int) -> [Double?]? {
        guard let entries = value.arrayValue else { return nil }
        var all = entries
        if entries.count == rows, entries.allSatisfy({ $0.arrayValue?.count == columns }) { all = entries.flatMap { $0.arrayValue ?? [] } }
        guard all.count == rows * columns, all.allSatisfy({ $0.isNull || $0.doubleValue != nil }), all.contains(where: { $0.doubleValue != nil }) else { return nil }
        return all.map(\.doubleValue)
    }

    /// Where a point is in the world: on the floor. Nil where the game gave no floor.
    func place(_ index: Int) -> SIMD3<Double>? {
        guard let height = values[floor]?[index] else { return nil }
        return SIMD3(low.x + step * Double(index % columns), low.y + step * Double(index / columns), height)
    }

    /// The least and the most of one of its numbers. Nil when it holds none.
    func span(_ key: String) -> ClosedRange<Double>? {
        let all = (values[key] ?? []).compactMap { $0 }
        guard let least = all.min(), let most = all.max() else { return nil }
        return least...most
    }

    /// The point whose square of floor a line of sight meets first, with no heed to what stands in between: the
    /// field is drawn over everything.
    func point(from origin: SIMD3<Double>, along direction: SIMD3<Double>) -> Int? {
        guard direction.z != 0 else { return nil }
        var first: (index: Int, along: Double)?
        for index in 0..<(columns * rows) {
            guard let at = place(index) else { continue }
            let along = (at.z - origin.z) / direction.z
            guard along > 0, along < first?.along ?? .infinity, abs(origin.x + direction.x * along - at.x) <= step / 2, abs(origin.y + direction.y * along - at.y) <= step / 2 else { continue }
            first = (index, along)
        }
        return first?.index
    }
}

/// The ground laid over the picture: which numbers the game samples it for, the one that is shown, and the square of
/// it round the place the camera looks at.
///
/// Only one call is out at a time. A square is begun no sooner than a second after the last, and nothing at all is
/// asked while nothing is shown, but for the one time each method is asked what it gives.
@MainActor
@Observable
final class WorldGround {
    /// The time between the beginnings of two squares, in seconds.
    static let pause = 1.0

    private(set) var fields: [WorldField] = []
    /// The field that is shown, by id. One at a time.
    private(set) var shown: String?
    private(set) var grid: WorldGrid?
    /// Why there is nothing to show, in the game's words or Studio's.
    private(set) var fault: String?

    @ObservationIgnored private let ask: WorldModel.Ask
    @ObservationIgnored private let now: () -> Date
    @ObservationIgnored private var samplers: [MethodInfo] = []
    /// How many times each method failed to say what it gives. One that has said, or failed three times, is done with.
    @ObservationIgnored private var tries: [String: Int] = [:]
    @ObservationIgnored private var flying = false
    @ObservationIgnored private var began: Date?
    /// Changes with what is shown, so that an answer about something else is known for what it is.
    @ObservationIgnored private var token = 0

    init(ask: @escaping WorldModel.Ask, now: @escaping () -> Date) {
        self.ask = ask
        self.now = now
    }

    var field: WorldField? { fields.first { $0.id == shown } }

    /// Takes in what the game publishes. What a method gives is kept for as long as it is published.
    func adopt(_ methods: [MethodInfo]) {
        samplers = methods.filter(WorldShapes.samples)
        let kept = fields.filter { field in samplers.contains { $0.name == field.method.name } }
        if kept != fields { fields = kept }
        tries = tries.filter { name, _ in samplers.contains { $0.name == name } }
        if shown != nil, field == nil { clear(nil) }
    }

    /// Shows a field in place of the one that is shown, or hides it when it is that one.
    func toggle(_ field: WorldField) { clear(shown == field.id ? nil : field.id) }

    private func clear(_ next: String?) {
        token += 1
        began = nil
        if shown != next { shown = next }
        if grid != nil { grid = nil }
        if fault != nil { fault = nil }
    }

    /// Nobody is looking any more. What was asked for is let go of, and what is chosen is kept.
    func rest() { clear(shown) }

    /// Asks for whatever is due, round the place the camera looks at.
    func beat(round target: SIMD3<Double>?) {
        guard !flying, let target else { return }
        if let next = samplers.first(where: { (tries[$0.name] ?? 0) < 3 }) {
            learn(next, round: target)
        } else if let field, began.map({ now().timeIntervalSince($0) >= WorldGround.pause }) ?? true {
            began = now()
            guard let plan = WorldGridPlan(field.method, round: target) else {
                if fault == nil { fault = "The game samples too few points at a time to show anything of the ground." }
                return
            }
            gather(plan, [], for: token)
        }
    }

    /// Asks a method for a few points, to see which numbers it gives for each.
    private func learn(_ method: MethodInfo, round target: SIMD3<Double>) {
        flying = true
        ask(method.name, WorldGridPlan.sample(method, round: target).question(0)) { [weak self] result in
            guard let self else { return }
            self.flying = false
            switch result {
            case .success(let answer):
                self.tries[method.name] = 3
                self.take(WorldGrid(answer)?.keys ?? [], from: method)
            case .failure:
                self.tries[method.name, default: 0] += 1
            }
        }
    }

    /// Adds what a method turns out to give. The few points asked first may have had no number of some kind.
    private func take(_ keys: [String], from method: MethodInfo) {
        let fresh = keys.map { WorldField(method: method, key: $0) }.filter { field in !fields.contains { $0.id == field.id } }
        if !fresh.isEmpty { fields += fresh }
    }

    /// Asks for one strip after another, and shows the square once all of them are there.
    private func gather(_ plan: WorldGridPlan, _ strips: [WorldGrid], for asked: Int) {
        flying = true
        ask(plan.method.name, plan.question(strips.count)) { [weak self] result in
            guard let self else { return }
            self.flying = false
            guard self.token == asked else { return }
            switch result {
            case .failure(let problem):
                self.fail(problem.message)
            case .success(let answer):
                guard let strip = WorldGrid(answer) else { return self.fail("\(plan.method.name) did not say where its points are, or how high the floor is there.") }
                let all = strips + [strip]
                guard all.count == plan.strips else { return self.gather(plan, all, for: asked) }
                guard let whole = WorldGrid(strips: all) else { return self.fail("\(plan.method.name) did not sample the ground it was asked about.") }
                if self.grid != whole { self.grid = whole }
                if self.fault != nil { self.fault = nil }
                self.take(whole.keys, from: plan.method)
            }
        }
    }

    private func fail(_ why: String) {
        if grid != nil { grid = nil }
        if fault != why { fault = why }
    }
}

// MARK: - Over the picture

/// The field that is shown, as patches lying on the floor: one at each point the game sampled, dark where there is
/// least and light where there is most.
///
/// There are at most 1600 patches, the points of one square. They are filled a shade at a time, so however many
/// there are the drawing is sixteen fills.
struct WorldPatches: View {
    let grid: WorldGrid
    let field: WorldField
    let frame: PictureFrame

    /// How many shades the ramp is cut into. More could not be told apart through the picture.
    static let shades = 16
    /// How much of the distance between two points a patch covers.
    private static let cover = 0.84

    /// Which shade a value has between the least and the most. A field that is the same everywhere is neither
    /// little nor much of anything, and has the middle one.
    static func shade(_ value: Double, in span: ClosedRange<Double>) -> Int {
        guard span.upperBound > span.lowerBound else { return shades / 2 }
        return min(max(Int((value - span.lowerBound) / (span.upperBound - span.lowerBound) * Double(shades)), 0), shades - 1)
    }

    /// Every patch of a number that can be seen, gathered by shade. One with a corner behind the camera, or that
    /// lies wholly beside the picture, is left out.
    static func patches(_ key: String, of grid: WorldGrid, in frame: PictureFrame) -> [Path] {
        var found = Array(repeating: Path(), count: shades)
        guard let span = grid.span(key), let values = grid.values[key] else { return found }
        let half = grid.step * cover / 2
        let corners = [SIMD3(-half, -half, 0), SIMD3(half, -half, 0), SIMD3(half, half, 0), SIMD3(-half, half, 0)]
        let room = CGRect(origin: .zero, size: frame.size)
        for index in values.indices {
            guard let value = values[index], let at = grid.place(index) else { continue }
            let shown = corners.compactMap { frame.place(at + $0, margin: 2) }
            guard shown.count == 4 else { continue }
            let across = shown.map(\.x), down = shown.map(\.y)
            guard let left = across.min(), let right = across.max(), let top = down.min(), let foot = down.max(),
                room.intersects(CGRect(x: left, y: top, width: right - left, height: foot - top))
            else { continue }
            let shade = shade(value, in: span)
            found[shade].addLines(shown)
            found[shade].closeSubpath()
        }
        return found
    }

    var body: some View {
        let patches = WorldPatches.patches(field.key, of: grid, in: frame)
        Canvas { context, _ in
            for (shade, path) in patches.enumerated() where !path.isEmpty {
                context.fill(path, with: .color(StageFieldRamp.colour((Double(shade) + 0.5) / Double(WorldPatches.shades)).opacity(0.5)))
            }
        }
        .frame(width: frame.size.width, height: frame.size.height)
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }
}

/// What the shades stand for: the field's name and unit, and the least and the most of it that is shown.
struct WorldLegend: View {
    let field: WorldField
    let grid: WorldGrid?
    let fault: String?

    private static let wide: CGFloat = 132

    var body: some View {
        VStack(alignment: .leading, spacing: 5) {
            HStack(spacing: 6) {
                Text(field.title).font(Theme.label(12, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                if !field.unit.isEmpty { Text(field.unit).font(Theme.label(11)).foregroundStyle(Theme.muted) }
            }
            if let fault {
                Chip(text: "Not read", tint: Theme.red, dot: true).help(fault)
            } else if let span = grid?.span(field.key) {
                LinearGradient(colors: StageFieldRamp.colours, startPoint: .leading, endPoint: .trailing).frame(width: WorldLegend.wide, height: 7).clipShape(Capsule())
                HStack(spacing: 8) {
                    Text(Property.brief(span.lowerBound))
                    Spacer(minLength: 0)
                    Text(Property.brief(span.upperBound))
                }
                .font(Theme.mono(11)).foregroundStyle(Theme.text).monospacedDigit().frame(width: WorldLegend.wide)
            } else {
                Text("Asking").font(Theme.label(11)).foregroundStyle(Theme.muted)
            }
        }
        .padding(10)
        .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(Theme.glassTint.opacity(0.93)))
        .overlay(RoundedRectangle(cornerRadius: 12, style: .continuous).strokeBorder(Theme.hairline, lineWidth: 1))
        .help("Sampled on the ground round the place the camera looks at")
        .takesMouse()
    }
}
