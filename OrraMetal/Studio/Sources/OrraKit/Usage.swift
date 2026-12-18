import Foundation

// A module can have settings, presets and a guide and still change nothing in this game, because
// the game never reads its config file. What follows finds out which settings matter here, from
// what sessions of the game recorded about themselves, and says what a choice of presets comes to.

/// The config files recent sessions of the game read.
public struct GameUsage: Sendable, Equatable {
    public let configs: Set<String>
    /// How many sessions this was learned from, and when the newest of them started.
    public let sessions: Int
    public let newest: Date?

    public init(configs: Set<String>, sessions: Int, newest: Date?) {
        self.configs = configs
        self.sessions = sessions
        self.newest = newest
    }

    /// Whether the game reads a config file. Nil when no session has been recorded to tell from.
    public func reads(_ config: String?) -> Bool? {
        guard sessions > 0, let config else { return nil }
        return configs.contains(config)
    }
}

public enum UsageCatalog {
    private static let receipts = "Saved/OrraMetal/Shots"

    /// Each session of the game writes a receipt of every file it started from, config files
    /// included. The newest ones together say what the game reads now.
    public static func read(_ workspace: Workspace, sessions: Int = 40) -> GameUsage {
        let directory = URL(fileURLWithPath: workspace.path(receipts))
        let files = (try? FileManager.default.contentsOfDirectory(at: directory, includingPropertiesForKeys: [.contentModificationDateKey])) ?? []
        let dated = files.filter { $0.pathExtension == "json" }.map { file in
            (file: file, at: (try? file.resourceValues(forKeys: [.contentModificationDateKey]))?.contentModificationDate ?? .distantPast)
        }.sorted { $0.at > $1.at }
        var configs = Set<String>()
        var counted = 0
        var newest: Date?
        for (file, at) in dated.prefix(sessions * 2) where counted < sessions {
            guard let data = try? Data(contentsOf: file), let receipt = try? JSON.parse(data), let assets = receipt["assets"].objectValue else { continue }
            // A layer or a preset is recorded under the file it was laid over: "…_config.json#layer/1".
            let read = assets.keys.compactMap { key -> String? in
                let path = key.split(separator: "#", maxSplits: 1).first.map(String.init) ?? key
                return path.hasSuffix("_config.json") && path.contains("/Config/") ? path : nil
            }
            guard !read.isEmpty else { continue }
            configs.formUnion(read)
            counted += 1
            if newest == nil { newest = at }
        }
        return GameUsage(configs: configs, sessions: counted, newest: newest)
    }

    /// The files the game's shader library is made from: what the Makefile's rule for a .metallib
    /// is built out of. Shaders leave no dependency files, so this is the only record of them.
    static func shaders(_ workspace: Workspace) -> Set<String> {
        guard let text = try? String(contentsOfFile: workspace.path("OrraMetal/Makefile"), encoding: .utf8) else { return [] }
        var out = Set<String>()
        let joined = text.replacingOccurrences(of: "\\\n", with: " ")
        for line in joined.split(separator: "\n") where !line.hasPrefix("\t") {
            guard let colon = line.firstIndex(of: ":"), line[..<colon].contains(".metallib") else { continue }
            var rest = String(line[line.index(after: colon)...])
            while let open = rest.range(of: "$(wildcard "), let close = rest.range(of: ")", range: open.upperBound..<rest.endIndex) {
                let pattern = String(rest[open.upperBound..<close.lowerBound])
                let directory = (pattern as NSString).deletingLastPathComponent
                let suffix = "." + (pattern as NSString).pathExtension
                for name in (try? FileManager.default.contentsOfDirectory(atPath: workspace.path(directory))) ?? [] where name.hasSuffix(suffix) {
                    out.insert(directory + "/" + name)
                }
                rest.removeSubrange(open.lowerBound..<close.upperBound)
            }
            for token in rest.split(separator: " ") where token.hasPrefix("OrraMetal/") { out.insert(String(token)) }
        }
        return out
    }
}

// MARK: - Settings that cannot change

extension SettingsCatalog {
    /// The keys a reader accepts only at the value the code was compiled with, and the reason it
    /// gives for refusing any other. Readers write this one way: a small check that fails with a
    /// sentence, then that check called with a comparison and a key,
    /// `layout( cfg.side == City::side, "side" )`.
    public static func fixed(in source: String) -> [String: String] {
        var out: [String: String] = [:]
        var search = source.startIndex
        while let found = source.range(of: "= [&]( bool ", range: search..<source.endIndex) ?? source.range(of: "= [&](bool ", range: search..<source.endIndex) {
            search = found.upperBound
            let name = String(source[..<found.lowerBound].reversed().drop { $0 == " " }.prefix { $0.isLetter || $0.isNumber || $0 == "_" }.reversed())
            // The sentence is the last piece of text before the check ends.
            guard !name.isEmpty, let end = source.range(of: "};", range: found.upperBound..<source.endIndex), source[found.upperBound..<end.lowerBound].contains(".fail(")
            else { continue }
            let pieces = source[found.upperBound..<end.lowerBound].split(separator: "\"", omittingEmptySubsequences: false)
            guard pieces.count >= 3 else { continue }
            let reason = stride(from: 1, to: pieces.count, by: 2).map { String(pieces[$0]) }.joined()
            var at = end.upperBound
            while let call = source.range(of: name, range: at..<source.endIndex) {
                at = call.upperBound
                let before = call.lowerBound > source.startIndex ? source[source.index(before: call.lowerBound)] : " "
                guard !before.isLetter, !before.isNumber, before != "_", before != ".", at < source.endIndex, source[at] == "(" else { continue }
                let arguments = split(source, from: source.index(after: at))
                guard arguments.count == 2, arguments[0].contains("=="), arguments[1].hasPrefix("\""), arguments[1].hasSuffix("\"") else { continue }
                out[String(arguments[1].dropFirst().dropLast())] = reason
            }
        }
        return out
    }
}

// MARK: - Presets

extension Preset {
    /// Why the game would refuse to start with this preset on, or nil when it can be used. The game
    /// finds a preset's folder by its id, so one filed anywhere else stops the launch.
    public func refusal(library: String) -> String? {
        guard !path.hasSuffix(".json"), path != library + "/" + id else { return nil }
        return "Preset path mismatch: expected \(library)/\(id), found at \(path)."
    }
}

/// One value more than one part of the stack sets.
public struct SettingOverlap: Sendable, Equatable, Identifiable {
    public struct Claim: Sendable, Equatable {
        /// The preset's id, or nil for the project's own override, which comes after all of them.
        public let preset: String?
        public let value: JSON
    }

    public let config: String
    public let path: [String]
    /// In the order they are applied. The last one is the value the engine reads.
    public let claims: [Claim]
    public var id: String { config + "#" + path.joined(separator: "/") }
    /// Whether it matters: every claim that sets the same value is no conflict.
    public var differs: Bool { claims.dropFirst().contains { $0.value != claims[0].value } }
}

/// What the chosen presets and the project's overrides come to together.
public struct StackReport: Sendable, Equatable {
    /// How many values are set in each config file, in the order the files are first met.
    public let files: [(config: String, values: Int)]
    public let overlaps: [SettingOverlap]

    public init(files: [(config: String, values: Int)], overlaps: [SettingOverlap]) {
        self.files = files
        self.overlaps = overlaps
    }

    public static func == (first: StackReport, second: StackReport) -> Bool {
        first.files.map(\.config) == second.files.map(\.config) && first.files.map(\.values) == second.files.map(\.values) && first.overlaps == second.overlaps
    }
}

extension ProjectSettings {
    /// The single values in a partial config, each with the keys down to it. Arrays are one value,
    /// because an override replaces them whole.
    public static func leaves(_ value: JSON, under path: [String] = []) -> [(path: [String], value: JSON)] {
        guard let object = value.objectValue else { return [(path, value)] }
        return object.members.flatMap { member in path.isEmpty && member.key == "schema_version" ? [] : leaves(member.value, under: path + [member.key]) }
    }

    /// Where every value of a config file comes from, keyed by the keys down to it: "stick/dead_zone".
    /// A value that is in neither a preset nor an override is the module's own and is not listed.
    public func sources(_ config: String, standard: JSON, presets: [Preset]) -> [String: SettingOrigin] {
        var values = standard
        var out: [String: SettingOrigin] = [:]
        func lay(_ patch: JSON, _ origin: SettingOrigin, always: Bool) {
            for leaf in ProjectSettings.leaves(patch) {
                var before = values
                for key in leaf.path { before = before[key] }
                if always || before != leaf.value { out[leaf.path.joined(separator: "/")] = origin }
            }
            values = ProjectSettings.merge(values, patch)
        }
        for preset in applied(presets) {
            if let patch = patch(of: preset, for: config) { lay(patch, .preset(preset.title), always: false) }
        }
        lay(override(for: config), .project, always: true)
        return out
    }

    /// What an ordered choice of presets sets, and where its members disagree. `config` finds the
    /// file an entry such as "Physics/Rigid/x_config.json" stands for.
    public func report(_ chosen: [Preset], config: (String) -> String?) -> StackReport {
        var order: [String] = []
        var claims: [String: [(path: [String], claims: [SettingOverlap.Claim])]] = [:]
        func claim(_ file: String, _ patch: JSON, _ preset: String?) {
            if claims[file] == nil { order.append(file) }
            for leaf in ProjectSettings.leaves(patch) {
                let next = SettingOverlap.Claim(preset: preset, value: leaf.value)
                if let at = claims[file]?.firstIndex(where: { $0.path == leaf.path }) {
                    claims[file]?[at].claims.append(next)
                } else {
                    claims[file, default: []].append((leaf.path, [next]))
                }
            }
        }
        for preset in chosen {
            for entry in preset.modules {
                guard let file = config(entry), let patch = patch(of: preset, for: file) else { continue }
                claim(file, patch, preset.id)
            }
        }
        // The project's own overrides matter here only where a preset sets the same file.
        for file in order { claim(file, override(for: file), nil) }
        let overlaps = order.flatMap { file in
            (claims[file] ?? []).filter { $0.claims.count > 1 }.map { SettingOverlap(config: file, path: $0.path, claims: $0.claims) }
        }
        return StackReport(files: order.map { ($0, claims[$0]?.count ?? 0) }, overlaps: overlaps)
    }
}
