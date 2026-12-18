import Foundation
import simd

/// The city's plan as the running game reads it out: what stands on each cell, in strips joined from
/// the lowest Y to the highest. Distances are in metres. X runs to the right and Y down the page, so
/// what is on the right of someone facing along X is below them, as it is on the ground.
public struct CityPlan: Sendable, Equatable {
    public struct Cell: Sendable, Equatable {
        public let district: String
        public let use: String
        public let water: Bool
    }

    public let columns: Int
    public private(set) var rows = 0
    public let low: SIMD2<Double>
    public let cell: SIMD2<Double>
    public private(set) var districts: [String] = []
    public let uses: [String]
    /// One entry a cell, a row at a time.
    public private(set) var district: [UInt8] = []
    public private(set) var use: [UInt8] = []
    public private(set) var water: [Bool] = []

    public var size: SIMD2<Double> { SIMD2(Double(columns) * cell.x, Double(rows) * cell.y) }

    /// Joins the answers to `world.map`. Nil when there are none or they do not fit together.
    public init?(strips: [JSON]) {
        func pair(_ value: JSON) -> SIMD2<Double>? {
            guard let each = value.arrayValue?.compactMap(\.doubleValue), each.count >= 2 else { return nil }
            return SIMD2(each[0], each[1])
        }
        guard let first = strips.first, let columns = first["columns"].intValue, columns > 0, let low = pair(first["lowM"]), let cell = pair(first["cellM"]), cell.x > 0, cell.y > 0 else {
            return nil
        }
        self.columns = Int(columns)
        self.low = low
        self.cell = cell
        uses = (first["landUses"].arrayValue ?? []).compactMap(\.stringValue)
        for strip in strips {
            // Names join the list as they are met, so the longest list has them all.
            let names = (strip["districts"].arrayValue ?? []).compactMap(\.stringValue)
            if names.count > districts.count { districts = names }
            func digits(_ key: String) -> [[UInt8]] {
                (strip[key].arrayValue ?? []).compactMap(\.stringValue).map { $0.utf8.map { $0 &- 48 } }
            }
            let (d, u, w) = (digits("district"), digits("landUse"), digits("water"))
            guard d.count == u.count, d.count == w.count, (d + u + w).allSatisfy({ $0.count == self.columns }) else { return nil }
            district += d.joined()
            use += u.joined()
            water += w.joined().map { $0 == 1 }
            rows += d.count
        }
        guard rows > 0 else { return nil }
    }

    /// What is at a place, in metres. Nil outside the city.
    public subscript(at: SIMD2<Double>) -> Cell? {
        let x = Int(((at.x - low.x) / cell.x).rounded(.down)), y = Int(((at.y - low.y) / cell.y).rounded(.down))
        guard x >= 0, y >= 0, x < columns, y < rows else { return nil }
        let index = y * columns + x
        func name(_ list: [String], _ at: UInt8) -> String { Int(at) < list.count ? list[Int(at)] : "" }
        return Cell(district: name(districts, district[index]), use: name(uses, use[index]), water: water[index])
    }

    /// Where to write each district's name: in the middle of it, or at the part of it nearest there
    /// when it bends round something else. The smallest, which have no room for a name, are left out.
    public var labels: [(name: String, at: SIMD2<Double>, cells: Int)] {
        var sums = [(x: Int, y: Int, count: Int)](repeating: (0, 0, 0), count: districts.count)
        for index in district.indices where Int(district[index]) < sums.count {
            sums[Int(district[index])].x += index % columns
            sums[Int(district[index])].y += index / columns
            sums[Int(district[index])].count += 1
        }
        return sums.indices.compactMap { which in
            let sum = sums[which]
            guard sum.count > 0 else { return nil }
            let middle = SIMD2(Double(sum.x) / Double(sum.count), Double(sum.y) / Double(sum.count))
            var best: (distance: Double, at: SIMD2<Double>)?
            for index in district.indices where Int(district[index]) == which {
                let here = SIMD2(Double(index % columns), Double(index / columns))
                let distance = simd_distance_squared(here, middle)
                if distance < best?.distance ?? .infinity { best = (distance, here) }
            }
            return best.map { (districts[which], low + ($0.at + 0.5) * cell, sum.count) }
        }
    }
}

/// The game's day: 72 minutes of it, three to the hour, starting at eleven at night.
public enum CityClock {
    public static let day = 4320.0

    public static func text(_ seconds: Double) -> String {
        let minutes = Int(((23 * 60 + seconds / 3).rounded(.down))) % (24 * 60)
        return String(format: "%02d:%02d", (minutes + 24 * 60) % (24 * 60) / 60, (minutes + 24 * 60) % 60)
    }

    /// The seconds of the day at which an hour begins.
    public static func seconds(hour: Int) -> Double { Double((hour - 23 + 48) % 24) * 180 }
}

/// A storm that will cross the city: when, and along what line.
public struct StormTrack: Identifiable, Sendable, Equatable {
    public let id: Int
    /// On the game's day clock.
    public let starts: Double
    public let ends: Double
    public let from: SIMD2<Double>
    public let to: SIMD2<Double>
    public let strikes: Double
    public let strikeAt: SIMD2<Double>

    public init?(_ entry: JSON) {
        func metres(_ value: JSON) -> SIMD2<Double>? {
            guard let each = value.arrayValue?.compactMap(\.doubleValue), each.count >= 2 else { return nil }
            return SIMD2(each[0], each[1]) / 100
        }
        guard let serial = entry["serial"].intValue, let starts = entry["startsSeconds"].doubleValue, let ends = entry["endsSeconds"].doubleValue, let from = metres(entry["fromCm"]),
            let to = metres(entry["toCm"])
        else { return nil }
        id = Int(serial)
        self.starts = starts
        self.ends = ends
        self.from = from
        self.to = to
        strikes = entry["strikeSeconds"].doubleValue ?? starts
        strikeAt = metres(entry["strikeCm"]) ?? from
    }

    /// Where its centre is at a time of day, while it is over the city.
    public func centre(at clock: Double) -> SIMD2<Double>? {
        let length = ends >= starts ? ends - starts : ends + CityClock.day - starts
        let since = clock >= starts ? clock - starts : clock + CityClock.day - starts
        guard length > 0, since <= length else { return nil }
        return from + (to - from) * (since / length)
    }
}

/// A collision shape round the player, as seen from above.
public struct GroundShape: Identifiable, Sendable, Equatable {
    public let id: String
    /// "body", "fixture", "driven" or "static".
    public let kind: String
    public let shape: String
    public let entity: String?
    public let material: String?
    public let asleep: Bool
    /// In metres.
    public let centre: SIMD3<Double>
    public let half: SIMD3<Double>
    public let rotation: simd_quatd

    public init?(_ entry: JSON) {
        func triple(_ value: JSON) -> SIMD3<Double>? {
            guard let each = value.arrayValue?.compactMap(\.doubleValue), each.count == 3 else { return nil }
            return SIMD3(each[0], each[1], each[2]) / 100
        }
        guard let id = entry["id"].stringValue, let centre = triple(entry["positionCm"]), let half = triple(entry["halfCm"]) else { return nil }
        let turn = (entry["rotation"].arrayValue ?? []).compactMap(\.doubleValue)
        self.id = id
        kind = entry["kind"].stringValue ?? "static"
        shape = entry["shape"].stringValue ?? "box"
        entity = entry["entity"].stringValue
        material = entry["material"].stringValue
        asleep = entry["asleep"].boolValue ?? false
        self.centre = centre
        self.half = half
        rotation = turn.count == 4 ? simd_quatd(ix: turn[0], iy: turn[1], iz: turn[2], r: turn[3]) : simd_quatd(ix: 0, iy: 0, iz: 0, r: 1)
    }

    /// Its outline on the ground: the corners of the box it fills, turned, and what they enclose.
    public var footprint: [SIMD2<Double>] {
        var corners: [SIMD2<Double>] = []
        for x in [-1.0, 1] {
            for y in [-1.0, 1] {
                for z in [-1.0, 1] {
                    let at = centre + rotation.act(half * SIMD3(x, y, z))
                    corners.append(SIMD2(at.x, at.y))
                }
            }
        }
        corners.sort { ($0.x, $0.y) < ($1.x, $1.y) }
        func side(_ points: [SIMD2<Double>]) -> [SIMD2<Double>] {
            var out: [SIMD2<Double>] = []
            for point in points {
                while out.count > 1 {
                    let (a, b) = (out[out.count - 2], out[out.count - 1])
                    if (b.x - a.x) * (point.y - a.y) - (b.y - a.y) * (point.x - a.x) > 1e-12 { break }
                    out.removeLast()
                }
                out.append(point)
            }
            return Array(out.dropLast())
        }
        return side(corners) + side(corners.reversed())
    }
}
