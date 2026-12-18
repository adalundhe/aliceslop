import Foundation

/// What the engine recorded of one thing over a shot, in the rows and groups a person reads it in.
///
/// The host records every number of a struct under its own name: a plain one ("speedCmps"), one part of a vector
/// ("velocity.x"), or one inside a record ("thermalPhase.temperatureK"). Here the parts of a vector are one row
/// again, and what is inside a record is grouped under the record.
public struct StageMeasures: Equatable, Sendable {
    /// One quantity: a number, or a vector as its parts.
    public struct Row: Identifiable, Equatable, Sendable {
        /// The whole name without the part of a vector, such as "thermalPhase.temperatureK".
        public let name: String
        /// The curves it is made of, in order: one, or x, y, z and w.
        public let curves: [String]
        /// Whether any of it changes over the shot.
        public let moves: Bool
        public var id: String { name }

        /// The name inside its group: "temperatureK".
        public var short: String { name.split(separator: ".").last.map(String.init) ?? name }
    }

    public struct Group: Identifiable, Equatable, Sendable {
        /// The record the rows are of, or nothing for the thing's own.
        public let name: String
        public let rows: [Row]
        public var id: String { name }
    }

    public let groups: [Group]
    public var count: Int { groups.reduce(0) { $0 + $1.rows.count } }

    /// What says again what the picture already shows: where a thing stands, how it is turned and how large it is,
    /// and how much it is in force, which has a line of its own on the timeline. These are the host's own names.
    static let shownElsewhere: Set<String> = ["positionCm", "scale", "turn", "yawRad", "weight", "value"]
    private static let axes = ["x", "y", "z", "w"]

    public init(_ values: [String: StagePerformance.Curve]) {
        // The parts of each quantity, by its name without them.
        var parts: [String: [String: String]] = [:]
        for name in values.keys {
            // A body's bones are the picture's: there are hundreds, and each is only a place.
            if name.hasPrefix("j.") { continue }
            let pieces = name.split(separator: ".").map(String.init)
            if pieces.count > 1, let last = pieces.last, StageMeasures.axes.contains(last) {
                parts[pieces.dropLast().joined(separator: "."), default: [:]][last] = name
            } else {
                parts[name, default: [:]][""] = name
            }
        }
        var grouped: [String: [Row]] = [:]
        for (name, found) in parts where !StageMeasures.shownElsewhere.contains(name) {
            let curves = found[""].map { [$0] } ?? StageMeasures.axes.compactMap { found[$0] }
            let row = Row(name: name, curves: curves, moves: curves.contains { values[$0]?.moves == true })
            let pieces = name.split(separator: ".")
            grouped[pieces.count > 1 ? pieces.dropLast().joined(separator: ".") : "", default: []].append(row)
        }
        // A thing's own quantities first, then its records, each by name so that nothing jumps about.
        groups = grouped.keys.sorted().map { Group(name: $0, rows: grouped[$0, default: []].sorted { $0.name < $1.name }) }
    }
}
