import CryptoKit
import Foundation

/// A movie the project has made.
public struct Film: Identifiable, Sendable, Equatable {
    /// Repository-relative.
    public let path: String
    public let bytes: Int
    public let modified: Date
    public var id: String { path }
    public var name: String { ((path as NSString).lastPathComponent as NSString).deletingPathExtension }
    /// The folder it is in, from the repository's root.
    public var folder: String { (path as NSString).deletingLastPathComponent }
}

/// What made a movie, as the game recorded it. The record is named after the movie's own hash, so
/// a file that has been changed since has none.
public struct FilmRecord: Sendable, Equatable {
    public let build: String
    /// The launch: its options, and what it ran with.
    public let shot: String
    public let options: [String]
    public let rays: String
    public let take: String?
    public let width: Int?
    public let height: Int?
    public let pictures: Int?
    /// How much play was recorded, at 120 steps a second.
    public let seconds: Double?
    public let render: [JSONObject.Member]
}

public enum FilmCatalog {
    /// Where films are kept for looking at. It is small, and so quick to look through.
    public static let reviews = ["Previews"]
    public static let everywhere = reviews + ["Saved/OrraMetal"]

    /// What one walk finds, newest first: the films, and what was left behind for finding a fault with.
    public struct Found: Sendable {
        public private(set) var films: [Film] = []
        public private(set) var diagnostics: [DiagnosticFile] = []

        /// Tells files apart by their names.
        init(_ files: [Film]) {
            for file in files.sorted(by: { $0.modified > $1.modified }) {
                if let left = DiagnosticFile(path: file.path, bytes: file.bytes, modified: file.modified) { diagnostics.append(left) } else { films.append(file) }
            }
        }
    }

    /// Every movie in the review folders and the game's output, and whatever else is looked for there, on one walk.
    /// The output holds well over a million files. Most are in copies of the source tree that studies were made in,
    /// which hold the project's own few films over again and are passed by; what such a copy made itself, in its own
    /// Saved, is not. That leaves `find` seconds of walking, or half a minute when the machine is busy. Nil when it was
    /// cut short, since a part of the list would pass for all of it. The server's own folder of capsules is left to
    /// `DiagnosticFile.kept`, which can be asked at any time.
    public static func scan(_ workspace: Workspace, in places: [String] = everywhere) -> Found? {
        func named(_ names: [String]) -> [String] { Array(names.flatMap { ["-o", "-name", $0] }.dropFirst()) }
        let capsules = (DiagnosticFile.folder as NSString).lastPathComponent
        let passed = named(["build", "Cache", "stage", "Builds", "Shots", "Takes", "Movies", capsules, "OrraMetal"]) + ["!", "-path", "*/Saved/OrraMetal"]
        let wanted = named(["*.mp4", "*.mov"] + DiagnosticFile.Kind.allCases.map { "*" + $0.ending })
        let arguments = places.map(workspace.path) + ["("] + passed + [")", "-prune", "-o", "-type", "f", "("] + wanted + [")", "-print"]
        let listed = Shell.run("/usr/bin/find", arguments, directory: workspace.path(""), timeout: 120)
        // It ends with 1 when something went away while it looked, which is usual here and no harm.
        guard listed.status <= 1 else { return nil }
        let root = workspace.path("")
        let out = listed.output.split(separator: "\n").compactMap { line -> Film? in
            guard line.hasPrefix(root), let about = try? FileManager.default.attributesOfItem(atPath: String(line)) else { return nil }
            return Film(path: String(line.dropFirst(root.count).drop { $0 == "/" }), bytes: (about[.size] as? Int) ?? 0, modified: (about[.modificationDate] as? Date) ?? .distantPast)
        }
        if places == everywhere { remember(out, in: workspace) }
        return Found(out)
    }

    private static func memory(_ workspace: Workspace) -> String { workspace.studioHome + "/films.json" }

    private static func remember(_ files: [Film], in workspace: Workspace) {
        let saved = JSON.array(files.map { JSON(pairs: ["path": .string($0.path), "bytes": JSON($0.bytes), "modified": JSON($0.modified.timeIntervalSince1970)]) })
        try? saved.serialized().write(toFile: memory(workspace), atomically: true, encoding: .utf8)
    }

    /// What was found last time, to show while it is looked for again.
    public static func remembered(_ workspace: Workspace) -> Found {
        guard let data = FileManager.default.contents(atPath: memory(workspace)), let saved = try? JSON.parse(data) else { return Found([]) }
        return Found((saved.arrayValue ?? []).compactMap { entry in
            guard let path = entry["path"].stringValue else { return nil }
            return Film(path: path, bytes: Int(entry["bytes"].intValue ?? 0), modified: Date(timeIntervalSince1970: entry["modified"].doubleValue ?? 0))
        })
    }

    /// Finds what made a movie by hashing it and looking for the record of that name.
    public static func record(of film: Film, in workspace: Workspace) -> FilmRecord? {
        guard let handle = FileHandle(forReadingAtPath: workspace.path(film.path)) else { return nil }
        defer { try? handle.close() }
        var sum = SHA256()
        while let chunk = try? handle.read(upToCount: 4 << 20), !chunk.isEmpty { sum.update(data: chunk) }
        let digest = sum.finalize().map { String(format: "%02x", $0) }.joined()
        guard let line = try? String(contentsOfFile: workspace.path("Saved/OrraMetal/Movies/\(digest).txt"), encoding: .utf8) else { return nil }
        return record(line) { folder, name in
            FileManager.default.contents(atPath: workspace.path("Saved/OrraMetal/\(folder)/\(name).json")).flatMap { try? JSON.parse($0) }
        }
    }

    /// "Saint Orra build <id> shot <id> take <id>"
    static func record(_ line: String, load: (_ folder: String, _ name: String) -> JSON?) -> FilmRecord? {
        let words = line.split(whereSeparator: \.isWhitespace).map(String.init)
        func after(_ word: String) -> String? {
            words.firstIndex(of: word).flatMap { words.indices.contains($0 + 1) ? words[$0 + 1] : nil }
        }
        guard let shot = after("shot") else { return nil }
        let launch = load("Shots", shot) ?? .null
        let take = after("take")
        let taken = take.flatMap { load("Takes", $0) } ?? .null
        return FilmRecord(
            build: after("build") ?? "", shot: shot, options: (launch["options"].arrayValue ?? []).compactMap(\.stringValue), rays: launch["ray_mode"].stringValue ?? "",
            take: take, width: taken["width"].intValue.map(Int.init), height: taken["height"].intValue.map(Int.init),
            pictures: taken["pictures"].intValue.map(Int.init), seconds: taken["input_ticks"].intValue.map { Double($0) / 120 },
            render: taken["render"].objectValue?.members ?? [])
    }
}
