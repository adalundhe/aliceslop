import Foundation
import simd

/// A figure in motion: named points over time and the chains that join them. Kept in the format the
/// project's animation review tool reads (Tools/Skills/animation-blocking), so a sequence recorded
/// here opens there and the other way round. X is forward, Y right, Z up, in centimetres.
public struct MotionSequence: Sendable, Equatable {
    /// A chain of points with the thickness of the body along it.
    public struct Track: Sendable, Equatable {
        /// "spine", "left", "right", "body" or "prop".
        public let group: String
        public let joints: [String]
        public let radii: [Double]
        /// Whether the line through the middle is drawn.
        public let line: Bool

        public init(group: String, joints: [String], radii: [Double], line: Bool = true) {
            self.group = group
            self.joints = joints
            self.radii = radii
            self.line = line
        }
    }

    public typealias Frame = [String: SIMD3<Double>]

    public var title: String
    /// What the samples are: "Proposed pose", or the build and route they were taken from.
    public var source: String
    public var fps: Double
    public var loop = false
    public var ground = true
    public var floor = 0.0
    /// The point a following camera keeps in the middle.
    public var follow: String
    public var tracks: [Track]
    public var frames: [Frame]
    /// The key poses, by frame, in order. They are numbered from one when shown.
    public var marks: [Int] = []

    public init(title: String, source: String, fps: Double, follow: String, tracks: [Track], frames: [Frame]) {
        self.title = title
        self.source = source
        self.fps = fps
        self.follow = follow
        self.tracks = tracks
        self.frames = frames
    }

    /// The title on one line with single spaces, as studies space theirs out for their own pages.
    public var heading: String { title.split(whereSeparator: \.isWhitespace).joined(separator: " ") }

    public var seconds: Double { fps > 0 ? Double(max(frames.count - 1, 0)) / fps : 0 }

    public init?(json: JSON) {
        guard let tracks = json["tracks"].arrayValue, let frames = json["frames"].arrayValue, !tracks.isEmpty, !frames.isEmpty else { return nil }
        self.tracks = tracks.compactMap { entry in
            guard let joints = entry["joints"].arrayValue?.compactMap(\.stringValue), joints.count > 1 else { return nil }
            let radii = entry["radii"].arrayValue?.compactMap(\.doubleValue) ?? []
            return Track(
                group: entry["group"].stringValue ?? "body", joints: joints, radii: radii.count == joints.count ? radii : Array(repeating: 2, count: joints.count),
                line: entry["line"].boolValue ?? true)
        }
        self.frames = frames.map { frame in
            (frame.objectValue?.members ?? []).reduce(into: Frame()) { out, member in
                if let place = member.value.arrayValue?.compactMap(\.doubleValue), place.count == 3 { out[member.key] = SIMD3(place[0], place[1], place[2]) }
            }
        }
        guard !self.tracks.isEmpty, !(self.frames.first?.isEmpty ?? true) else { return nil }
        title = json["title"].stringValue ?? "Motion"
        source = json["source"].stringValue ?? ""
        fps = json["fps"].doubleValue ?? 60
        loop = json["loop"].boolValue ?? false
        ground = json["ground"].boolValue ?? true
        floor = json["floor"].doubleValue ?? 0
        follow = json["follow"].stringValue ?? self.tracks[0].joints[0]
        marks = (json["marks"].arrayValue ?? []).compactMap { $0.intValue.map(Int.init) }.filter { $0 >= 0 && $0 < frames.count }
    }

    public var json: JSON {
        func place(_ at: SIMD3<Double>) -> JSON { .array([at.x, at.y, at.z].map { JSON(($0 * 100).rounded() / 100) }) }
        var out = JSONObject()
        out["title"] = .string(title)
        out["source"] = .string(source.isEmpty ? "Not recorded" : source)
        out["fps"] = JSON(fps)
        out["loop"] = .bool(loop)
        out["ground"] = .bool(ground)
        out["floor"] = JSON(floor)
        out["follow"] = .string(follow)
        if !marks.isEmpty { out["marks"] = .array(marks.map { JSON($0) }) }
        out["tracks"] = .array(tracks.map { track in
            JSON(pairs: ["group": .string(track.group), "joints": JSON(track.joints), "radii": .array(track.radii.map { JSON($0) }), "line": .bool(track.line)])
        })
        // Every point in every frame, in one order, which is what the review tool asks for. The one the
        // camera follows may be in no chain, and is needed all the same.
        let names = (tracks.flatMap(\.joints) + [follow]).reduce(into: [String]()) { if !$0.contains($1) { $0.append($1) } }
        out["frames"] = .array(frames.map { frame in
            var each = JSONObject()
            for name in names { each[name] = place(frame[name] ?? .zero) }
            return .object(each)
        })
        return .object(out)
    }

    /// Turns a frame about the vertical by an angle, round a point: what puts a heading along X.
    public static func turned(_ frame: Frame, by angle: Double, about centre: SIMD3<Double>) -> Frame {
        let (s, c) = (sin(angle), cos(angle))
        return frame.mapValues { at in
            let from = at - centre
            return SIMD3(from.x * c - from.y * s, from.x * s + from.y * c, at.z)
        }
    }

    /// How open each joint is in one frame: 180 degrees is straight. A joint is where a chain bends,
    /// or where the next of the same side goes on from its end: of several, the first listed is the
    /// limb itself. Fingers are left out: there are dozens, and a hand is looked at rather than read.
    public func angles(in frame: Frame) -> [(joint: String, group: String, degrees: Double)] {
        func angle(_ a: String, _ b: String, _ c: String) -> Double? {
            guard let a = frame[a], let b = frame[b], let c = frame[c] else { return nil }
            let (u, v) = (a - b, c - b)
            guard simd_length(u) > 0.5, simd_length(v) > 0.5 else { return nil }
            return acos(min(max(simd_dot(simd_normalize(u), simd_normalize(v)), -1), 1)) * 180 / .pi
        }
        var out: [(joint: String, group: String, degrees: Double)] = []
        for track in tracks where (track.radii.max() ?? 0) >= 2 {
            let names = track.joints
            for middle in names.indices.dropFirst().dropLast() {
                if let degrees = angle(names[middle - 1], names[middle], names[middle + 1]) { out.append((names[middle], track.group, degrees)) }
            }
            if let onward = tracks.first(where: { $0.joints.first == names[names.count - 1] && $0.group == track.group }),
                let degrees = angle(names[names.count - 2], names[names.count - 1], onward.joints[1])
            {
                out.append((names[names.count - 1], track.group, degrees))
            }
        }
        return out
    }

    /// A joint's name without its side, for a list that is already headed by it: "LElbow", "Left Elbow"
    /// and "elbow_l" are all "Elbow".
    public static func bare(_ joint: String, side: String) -> String {
        var words: [String] = []
        let letters = Array(joint)
        for (index, letter) in letters.enumerated() {
            guard letter.isLetter || letter.isNumber else {
                words.append("")
                continue
            }
            let before = index > 0 ? letters[index - 1] : nil, after = index + 1 < letters.count ? letters[index + 1] : nil
            let starts = (letter.isUppercase && (before?.isLowercase == true || before?.isNumber == true || (before?.isUppercase == true && after?.isLowercase == true)))
                || (letter.isNumber && before?.isLetter == true)
            if words.isEmpty || starts { words.append("") }
            words[words.count - 1].append(letter)
        }
        let said = side.isEmpty ? [] : [side.lowercased(), String(side.lowercased().prefix(1))]
        let kept = words.map { $0.lowercased() }.filter { !$0.isEmpty && !said.contains($0) }
        let name = kept.joined(separator: " ")
        return name.isEmpty ? joint : name.prefix(1).uppercased() + name.dropFirst()
    }

    /// The key poses to show when none have been chosen: up to eight, spread evenly.
    public var shownMarks: [Int] {
        guard marks.isEmpty else { return marks }
        let count = min(8, frames.count)
        guard count > 1 else { return frames.isEmpty ? [] : [0] }
        return (0..<count).map { $0 * (frames.count - 1) / (count - 1) }
    }
}

public enum MotionCatalog {
    public static let folder = "Saved/OrraMetal/Studio/Motion"

    /// Sequences saved here, newest first.
    public static func scan(_ workspace: Workspace) -> [(name: String, path: String, modified: Date)] {
        let base = workspace.path(folder)
        return ((try? FileManager.default.contentsOfDirectory(atPath: base)) ?? []).filter { $0.hasSuffix(".json") }.map { file in
            let at = (try? FileManager.default.attributesOfItem(atPath: base + "/" + file))?[.modificationDate] as? Date
            return ((file as NSString).deletingPathExtension, folder + "/" + file, at ?? .distantPast)
        }.sorted { $0.modified > $1.modified }
    }

    public static func read(_ file: String) -> MotionSequence? {
        FileManager.default.contents(atPath: file).flatMap { try? JSON.parse($0) }.flatMap { MotionSequence(json: $0) }
    }

    public static func save(_ sequence: MotionSequence, in workspace: Workspace) throws -> String {
        let safe = sequence.title.map { $0.isLetter || $0.isNumber ? $0 : "-" }.reduce(into: "") { if !($0.hasSuffix("-") && $1 == "-") { $0.append($1) } }
        try FileManager.default.createDirectory(atPath: workspace.path(folder), withIntermediateDirectories: true)
        var name = safe.isEmpty ? "Motion" : safe
        var count = 2
        // An earlier take is never written over.
        while FileManager.default.fileExists(atPath: workspace.path("\(folder)/\(name).json")) {
            name = "\(safe)-\(count)"
            count += 1
        }
        let path = "\(folder)/\(name).json"
        try sequence.json.serialized().write(toFile: workspace.path(path), atomically: true, encoding: .utf8)
        return path
    }
}
