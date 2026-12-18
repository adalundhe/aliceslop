import Foundation

// The engine's physical field bus as a stage shows it: which of its numbers can be laid over the ground, and
// the grids the stage host answers with when one is asked for. The host reads the ports and their records
// from the engine as it is built, so nothing here knows what ports there are, what any of them holds, or
// what unit anything is in.

/// One number of the field bus that can be shown over a stage: a member of the record that one of the bus's
/// ports answers with.
public struct StageFieldMember: Identifiable, Equatable, Sendable {
    /// The bus's name for the port.
    public let port: String
    /// The engine's name for the member.
    public let name: String
    /// The name without the unit it ends in, to make words of.
    public let stem: String
    /// The unit, which the host reads from the end of the name. Empty when the name says none, and then none
    /// is shown: nothing here guesses one.
    public let unit: String

    public init(port: String, name: String, stem: String, unit: String) {
        self.port = port
        self.name = name
        self.stem = stem
        self.unit = unit
    }

    public var id: String { port + "." + name }
    public var request: StageLayerRequest { StageLayerRequest(port: port, member: name) }
}

/// A port of the field bus that answers by place, with the numbers of the record it answers with.
public struct StageFieldPort: Identifiable, Equatable, Sendable {
    public let name: String
    /// The engine's name for the record.
    public let record: String
    public let members: [StageFieldMember]
    public var id: String { name }

    public init(name: String, record: String, members: [StageFieldMember]) {
        self.name = name
        self.record = record
        self.members = members
    }

    /// The ports as `stage.kinds` lists them under `fields`. What has no name is left out.
    public static func read(_ list: JSON) -> [StageFieldPort] {
        (list.arrayValue ?? []).compactMap { entry in
            guard let port = entry["port"].stringValue else { return nil }
            let members = (entry["members"].arrayValue ?? []).compactMap { member -> StageFieldMember? in
                guard let name = member["name"].stringValue else { return nil }
                return StageFieldMember(port: port, name: name, stem: member["stem"].stringValue ?? name, unit: member["unit"].stringValue ?? "")
            }
            return StageFieldPort(name: port, record: entry["record"].stringValue ?? "", members: members)
        }
    }
}

/// How a number of the bus is written beside its unit. Which unit a number has is the host's to say, from
/// the engine's own names. This is only how one reads on screen.
public enum StageUnit {
    /// How the host writes the unit of a share of a whole, as the engine's guides do.
    public static let share = "0..1"

    /// Whether a number in this unit has the unit written after it. A share is a bare number, and so is a
    /// number whose name says no unit.
    public static func follows(_ unit: String) -> Bool { !unit.isEmpty && unit != share }

    public static func written(_ number: String, _ unit: String) -> String { follows(unit) ? number + " " + unit : number }
}

/// What is asked of a performance beside the stage itself: one number of one port, as a grid over the ground
/// through the shot. The host chooses the ground and how fine the grid is, which is everything that has a
/// place, modestly.
public struct StageLayerRequest: Equatable, Hashable, Sendable {
    public let port: String
    public let member: String

    public init(port: String, member: String) {
        self.port = port
        self.member = member
    }

    /// As `stage.perform` takes it, one of its `layers`.
    public var json: JSON { JSON(pairs: ["port": .string(port), "member": .string(member)]) }
}

/// One number of the bus over the ground through the shot, as the engine sampled it.
public struct StageLayer: Equatable, Sendable {
    public let port: String
    public let member: String
    public let unit: String
    /// Two corners of the ground it covers, in centimetres.
    public let low: SIMD2<Double>
    public let high: SIMD2<Double>
    /// How far above the ground it was read.
    public let heightCm: Double
    public let columns: Int
    public let rows: Int
    /// One grid for every so many frames of the shot.
    public let every: Int
    /// The least and the most of all its grids, which is what its colours run between. Nil when the engine
    /// read no number anywhere.
    public let span: ClosedRange<Double>?
    /// How high the ground is at each place of the grid, in centimetres: a row after a row, from the low corner.
    public let ground: [Float]
    /// The grids, each laid out like `ground`. A place where the engine read no number holds none.
    public let grids: [[Float]]
    /// What the host says it held back from what was asked.
    public let cut: String
    /// Why there is nothing at all, when there is not.
    public let fault: String

    public var request: StageLayerRequest { StageLayerRequest(port: port, member: member) }

    /// One layer of a performance's answer. Nil for what names no port and member. An answer that does not fit
    /// its own grid is a layer with a fault and no grids: nothing is drawn from part of one.
    public init?(_ entry: JSON) {
        guard let port = entry["port"].stringValue, let member = entry["member"].stringValue else { return nil }
        self.port = port
        self.member = member
        unit = entry["unit"].stringValue ?? ""
        cut = entry["cut"].stringValue ?? ""
        heightCm = entry["heightCm"].doubleValue ?? 0
        every = max(Int(entry["every"].intValue ?? 1), 1)
        let from = entry["fromCm"].arrayValue?.compactMap(\.doubleValue) ?? [], to = entry["toCm"].arrayValue?.compactMap(\.doubleValue) ?? []
        let columns = Int(entry["columns"].intValue ?? 0), rows = Int(entry["rows"].intValue ?? 0)
        let count = columns * rows
        var grids: [[Float]] = []
        var sound = entry["fault"].stringValue == nil && from.count == 2 && to.count == 2 && columns >= 2 && rows >= 2 && columns <= 4096 && rows <= 4096
        if sound {
            for grid in entry["grids"].arrayValue ?? [] {
                if let values = grid.arrayValue, values.count == count {
                    grids.append(values.map { value in value.doubleValue.map { Float($0) } ?? Float.nan })
                } else if grid.isNull, let before = grids.last {
                    // A grid the same as the one before is sent as nothing.
                    grids.append(before)
                } else {
                    sound = false
                    break
                }
            }
        }
        var ground: [Float] = []
        if let level = entry["groundCm"].doubleValue {
            ground = Array(repeating: Float(level), count: max(count, 0))
        } else if let each = entry["groundCm"].arrayValue?.compactMap(\.doubleValue), each.count == count {
            ground = each.map { Float($0) }
        } else {
            sound = false
        }
        guard sound, !grids.isEmpty else {
            fault = entry["fault"].stringValue ?? "The engine's answer does not fit its own grid"
            low = .zero
            high = .zero
            self.columns = 0
            self.rows = 0
            span = nil
            self.ground = []
            self.grids = []
            return
        }
        fault = ""
        low = SIMD2(from[0], from[1])
        high = SIMD2(to[0], to[1])
        self.columns = columns
        self.rows = rows
        self.ground = ground
        self.grids = grids
        if let least = entry["least"].doubleValue, let most = entry["most"].doubleValue, least <= most { span = least...most } else { span = nil }
    }

    /// The layers of a performance's answer, in the order they were asked for.
    public static func read(_ list: JSON) -> [StageLayer] { (list.arrayValue ?? []).compactMap(StageLayer.init) }

    /// Which grid stands at a frame of the shot: the last one sampled at or before it.
    public func index(at frame: Int) -> Int? { grids.isEmpty ? nil : min(max(frame, 0) / every, grids.count - 1) }

    /// Where one place of the grid is in the world, in centimetres: on the ground, and as far above it as the
    /// layer was read.
    public func place(row: Int, column: Int) -> SIMD3<Double> {
        let x = low.x + (high.x - low.x) * Double(column) / Double(max(columns - 1, 1))
        let y = low.y + (high.y - low.y) * Double(row) / Double(max(rows - 1, 1))
        return SIMD3(x, y, Double(ground[row * columns + column]) + heightCm)
    }

    /// What a grid holds at a point of the ground, between the four places of the grid round it. Nil outside
    /// the grid, and where any of the four holds no number.
    private func between(_ values: [Float], _ point: SIMD2<Double>) -> Double? {
        guard columns >= 2, rows >= 2, values.count == columns * rows, high.x > low.x, high.y > low.y else { return nil }
        let across = (point.x - low.x) / (high.x - low.x) * Double(columns - 1)
        let up = (point.y - low.y) / (high.y - low.y) * Double(rows - 1)
        guard across >= 0, up >= 0, across <= Double(columns - 1), up <= Double(rows - 1) else { return nil }
        let column = min(Int(across), columns - 2), row = min(Int(up), rows - 2)
        let along = across - Double(column), rise = up - Double(row)
        let near = values[row * columns + column], nearNext = values[row * columns + column + 1]
        let far = values[(row + 1) * columns + column], farNext = values[(row + 1) * columns + column + 1]
        let lower = Double(near) + (Double(nearNext) - Double(near)) * along
        let upper = Double(far) + (Double(farNext) - Double(far)) * along
        let found = lower + (upper - lower) * rise
        return found.isFinite ? found : nil
    }

    /// The value at a point of the ground in one of the grids.
    public func value(at point: SIMD2<Double>, grid index: Int) -> Double? {
        guard grids.indices.contains(index) else { return nil }
        return between(grids[index], point)
    }

    /// The value at a point of the ground at a frame of the shot.
    public func value(at point: SIMD2<Double>, frame: Int) -> Double? {
        index(at: frame).flatMap { value(at: point, grid: $0) }
    }

    /// How high the layer lies at a point of the ground, in centimetres.
    public func height(at point: SIMD2<Double>) -> Double? { between(ground, point).map { $0 + heightCm } }

    /// Where a value lies between the least and the most, from nothing to one. A field that is the same
    /// everywhere lies in the middle, since it is neither little nor much of anything.
    public func share(_ value: Double) -> Double {
        guard let span, span.upperBound > span.lowerBound else { return 0.5 }
        return min(max((value - span.lowerBound) / (span.upperBound - span.lowerBound), 0), 1)
    }

    /// The point of the ground that is looked at, given where the line of sight meets a level at any height.
    /// The layer lies on ground that may rise and fall, so the level looked for is the one the layer itself has
    /// where the sight meets it. The first try is the height the layer has at its low corner, the second the
    /// height it has where the first met it, and after that the two tries before say where the two heights
    /// agree. On level ground the first try is the answer.
    public func point(under sight: (Double) -> SIMD2<Double>?) -> SIMD2<Double>? {
        var level = heightCm + Double(ground.first ?? 0)
        guard var met = sight(level) else { return nil }
        // How far above the level tried the layer lies where the sight met that level. Outside the grid there is
        // no layer to be above or below.
        var over = (height(at: met) ?? level) - level
        var before: (level: Double, over: Double)?
        for _ in 0..<6 {
            if abs(over) <= 0.5 { break }
            var next = level + over
            if let before, abs(over - before.over) > 1e-9 { next = level - over * (level - before.level) / (over - before.over) }
            guard let there = sight(next) else { break }
            before = (level, over)
            level = next
            met = there
            over = (height(at: met) ?? level) - level
        }
        return met
    }
}

/// When the engine has to be asked again for a field to be shown.
public enum StageLayers {
    /// Only when a field is wanted that the last performance does not hold and the performance being made
    /// now was not asked for. Hiding a field asks nothing, and so does showing again one that is still held.
    public static func mustAsk(for wanted: StageLayerRequest?, held: [StageLayer], asking: StageLayerRequest?) -> Bool {
        guard let wanted else { return false }
        return wanted != asking && !held.contains { $0.request == wanted }
    }
}

extension StagePerformance {
    /// The thing the host keeps what the bus itself counts under: its producers port by port, and what was
    /// pushed on it frame by frame.
    public static let bus = "fields"

    /// The layer the engine answered with for a field, when it was asked for one.
    public func layer(_ wanted: StageLayerRequest) -> StageLayer? { layers.first { $0.request == wanted } }

    /// How many systems answer a port of the bus in this performance, by the bus's own count. Nil when the
    /// host does not say.
    public func producers(of port: String, at frame: Int) -> Int? {
        value(StagePerformance.bus, port + ".producerCount", at: frame).map { Int($0) }
    }
}
