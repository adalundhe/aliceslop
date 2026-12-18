import Foundation

// The engine keeps every tunable in a config file beside its module, and lets a project change any
// single key without copying the file: an override directory holds partial files that are merged
// over the defaults, and a preset is such a directory with a manifest. What follows reads that
// arrangement from the tree and writes the project's own overrides. Nothing here changes a default.

/// The limits a module puts on one key of its config file, as its own reader states them.
public struct SettingRule: Sendable, Equatable {
    public enum Kind: String, Sendable {
        case real
        case whole
        case toggle
        case text
        case vector
        case list
    }

    public var kind: Kind
    public var least: Double?
    public var most: Double?

    public init(kind: Kind, least: Double? = nil, most: Double? = nil) {
        self.kind = kind
        self.least = least
        self.most = most
    }

    /// Whether a floating-point value is strictly finite and within this rule's limits.
    public func isValid(_ value: Double) -> Bool {
        guard value.isFinite else { return false }
        if let least, value < least { return false }
        if let most, value > most { return false }
        return true
    }

    /// Validates a JSON value against this rule, rejecting NaN / Infinity and out-of-range numbers.
    public func validate(_ value: JSON, key: String = "") throws {
        try SettingsCatalog.validateFinite(value, path: key.isEmpty ? [] : [key])
        let label = key.isEmpty ? "setting" : "key '\(key)'"
        switch value {
        case .number(let number):
            guard isValid(number) else {
                throw JobError(description: "\(label): value \(number) is outside allowed range")
            }
        case .int(let number):
            guard isValid(Double(number)) else {
                throw JobError(description: "\(label): value \(number) is outside allowed range")
            }
        case .array(let items) where kind == .vector:
            for item in items {
                if let number = item.doubleValue, !isValid(number) {
                    throw JobError(description: "\(label): component \(number) is outside allowed range")
                }
            }
        default:
            break
        }
    }
}

public enum SettingsCatalog {
    private static let kinds: [(prefix: String, kind: SettingRule.Kind)] = [
        ("PowerOfTwoUint", .whole), ("FloatArray", .list), ("FloatVector", .list), ("IntVector", .list), ("StringVector", .list),
        ("Array", .list), ("Vec3", .vector), ("Float", .real), ("Double", .real), ("Int", .whole), ("Uint", .whole), ("Size", .whole),
        ("Bool", .toggle), ("String", .text),
    ]

    /// Reads the rules out of a module's source: every `require…( "key", least, most )` its config
    /// reader calls. A key read in two places under different limits keeps only its kind, because
    /// which of the two applies cannot be told from here.
    public static func rules(in source: String) -> [String: SettingRule] {
        var out: [String: SettingRule] = [:]
        var clashed = Set<String>()
        var search = source.startIndex
        while let found = source.range(of: "require", range: search..<source.endIndex) {
            search = found.upperBound
            let rest = source[found.upperBound...]
            guard let entry = kinds.first(where: { rest.hasPrefix($0.prefix) }) else { continue }
            var cursor = source.index(found.upperBound, offsetBy: entry.prefix.count)
            // requireVec3As, requireFloatAtLeast and the like carry a suffix before the bracket.
            while cursor < source.endIndex, source[cursor].isLetter || source[cursor].isNumber || source[cursor] == "<" || source[cursor] == ">"
                || source[cursor] == ":" || source[cursor] == "_"
            {
                cursor = source.index(after: cursor)
            }
            let suffix = source[source.index(found.upperBound, offsetBy: entry.prefix.count)..<cursor]
            guard cursor < source.endIndex, source[cursor] == "(" else { continue }
            let arguments = split(source, from: source.index(after: cursor))
            guard let first = arguments.first, first.hasPrefix("\""), first.hasSuffix("\""), first.count > 2 else { continue }
            let key = String(first.dropFirst().dropLast())
            guard key.allSatisfy({ $0.isLetter || $0.isNumber || $0 == "_" }) else { continue }
            var rule = SettingRule(kind: entry.kind, least: nil, most: nil)
            if entry.kind == .real || entry.kind == .whole || entry.kind == .vector {
                rule.least = arguments.count > 1 ? number(arguments[1]) : nil
                rule.most = arguments.count > 2 ? number(arguments[2]) : nil
                // An unsigned value cannot be negative, whatever else its reader allows.
                if rule.least == nil, entry.prefix.contains("Uint") || entry.prefix == "Size", !suffix.contains("AtLeast") || arguments.count < 2 {
                    rule.least = 0
                }
            }
            if let known = out[key], known != rule {
                clashed.insert(key)
                out[key] = SettingRule(kind: known.kind == rule.kind ? rule.kind : known.kind, least: nil, most: nil)
            } else if !clashed.contains(key) {
                out[key] = rule
            }
        }
        return out
    }

    /// The arguments of a call, from just inside its opening bracket to the bracket that closes it.
    static func split(_ source: String, from start: String.Index) -> [String] {
        var out: [String] = []
        var depth = 0
        var current = ""
        var quoted = false
        var index = start
        var steps = 0
        while index < source.endIndex, steps < 600 {
            let character = source[index]
            steps += 1
            if quoted {
                current.append(character)
                if character == "\"" { quoted = false }
            } else if character == "\"" {
                quoted = true
                current.append(character)
            } else if character == "(" || character == "{" || character == "[" {
                depth += 1
                current.append(character)
            } else if character == ")" || character == "}" || character == "]" {
                if depth == 0 {
                    if character == ")" {
                        out.append(current.trimmingCharacters(in: .whitespacesAndNewlines))
                        return out
                    }
                } else {
                    depth -= 1
                }
                current.append(character)
            } else if character == ",", depth == 0 {
                out.append(current.trimmingCharacters(in: .whitespacesAndNewlines))
                current = ""
            } else {
                current.append(character)
            }
            index = source.index(after: index)
        }
        return []
    }

    /// A C++ number as written: `0.f`, `500.f`, `1024u`, `-1.0e6`, `1'000'000`. Anything that is
    /// not a plain number, such as a named constant, gives no limit.
    static func number(_ text: String) -> Double? {
        // Sizes are often written as a product or a shift: `64u << 20`, `4 * 1024`.
        for (mark, apply) in [("<<", { $0 * pow(2, $1) }), ("*", { $0 * $1 })] as [(String, (Double, Double) -> Double)] {
            let parts = text.components(separatedBy: mark)
            if parts.count == 2, let first = number(parts[0]), let second = number(parts[1]) {
                let computed = apply(first, second)
                return computed.isFinite ? computed : nil
            }
        }
        var literal = text.replacingOccurrences(of: "'", with: "").trimmingCharacters(in: .whitespaces)
        while let last = literal.last, "fFuUlL".contains(last), literal.count > 1, !literal.lowercased().hasPrefix("0x") { literal.removeLast() }
        if literal.hasSuffix(".") { literal += "0" }
        guard !literal.isEmpty, literal.allSatisfy({ $0.isNumber || "+-.eE".contains($0) }), let value = Double(literal), value.isFinite else {
            return nil
        }
        return value
    }

    /// Recursively rejects non-finite floating-point numbers (NaN or +/-Infinity) in a config value.
    public static func validateFinite(_ value: JSON, path: [String] = []) throws {
        switch value {
        case .number(let number):
            guard number.isFinite else {
                let whereText = path.isEmpty ? "setting" : path.joined(separator: ".")
                throw JobError(description: "Non-finite number at \(whereText)")
            }
        case .array(let items):
            for (index, item) in items.enumerated() {
                try validateFinite(item, path: path + ["[\(index)]"])
            }
        case .object(let object):
            for member in object.members {
                try validateFinite(member.value, path: path + [member.key])
            }
        default:
            break
        }
    }

    /// Validates a JSON value for strict finiteness and against an optional C++ reader rule.
    public static func validate(_ value: JSON, against rule: SettingRule?, path: [String] = []) throws {
        try validateFinite(value, path: path)
        if let rule {
            try rule.validate(value, key: path.last ?? "")
        }
    }
}

/// A directory preset or one entry in an engine preset catalog.
public struct Preset: Identifiable, Sendable, Equatable {
    /// The manifest's id, such as "Subsystems/Physics/Rigid_120Hz_Articulated".
    public let id: String
    /// Repository-relative directory or catalog file.
    public let path: String
    public let manifest: String
    fileprivate let catalogOverrides: JSONObject?
    public let category: String
    /// The system it tunes, such as "Physics". Empty for one that spans systems.
    public let domain: String
    public let title: String
    public let summary: String
    /// The author's recommendation. The chosen order controls precedence.
    public let layer: Int
    public let tags: [String]
    /// The config files it changes, as "Physics/Rigid/parallel_solver_config.json".
    public let modules: [String]
    /// What it costs, in the manifest's own words: "cpu_impact", "memory_impact", "notes".
    public let tradeoffs: [JSONObject.Member]
}

/// Filter criteria for searching and ranking presets across the engine's preset catalog.
public struct PresetFilter: Sendable, Equatable {
    public var query: String
    public var domain: String?
    public var tag: String?
    public var category: String?
    public var onlyReadByGame: Bool

    public init(
        query: String = "",
        domain: String? = nil,
        tag: String? = nil,
        category: String? = nil,
        onlyReadByGame: Bool = false
    ) {
        self.query = query
        self.domain = domain
        self.tag = tag
        self.category = category
        self.onlyReadByGame = onlyReadByGame
    }
}

public enum PresetCatalog {
    public static func load(_ workspace: Workspace) throws -> [Preset] {
        let settings = ProjectSettings(workspace: workspace)
        let library = try settings.projectConfig(ProjectSettings.library)
        guard let directory = library["default_presets_relative_dir"].stringValue,
            let filename = library["manifest_filename"].stringValue,
            let depth = library["max_discovery_depth"].intValue
        else {
            throw JobError(description: "Missing required preset library fields in \(ProjectSettings.library)")
        }
        let root = "OrraMetal/" + directory
        let base = workspace.path(root)
        guard let walker = FileManager.default.enumerator(atPath: base) else { return [] }
        var out: [Preset] = []
        for case let relative as String in walker {
            let name = (relative as NSString).lastPathComponent
            let catalog = name.hasSuffix(".preset_catalog.json")
            let parts = relative.split(separator: "/")
            guard (name == filename || catalog), parts.count - 1 <= depth, !parts.contains(where: { $0.hasPrefix(".") }) else {
                continue
            }
            let file = root + "/" + relative
            let data = try Data(contentsOf: URL(fileURLWithPath: base + "/" + relative))
            let source: JSON
            do {
                source = try JSON.parse(data)
            } catch {
                throw JobError(description: "Malformed preset JSON in \(file): \(error)")
            }
            appendPresets(from: source, file: file, catalog: catalog, into: &out)
        }
        return out.sorted { ($0.category, $0.domain, $0.title) < ($1.category, $1.domain, $1.title) }
    }

    public static func scan(_ workspace: Workspace) -> [Preset] {
        let settings = ProjectSettings(workspace: workspace)
        let library: JSON
        do {
            library = try settings.projectConfig(ProjectSettings.library)
        } catch {
            ProjectSettings.report("PresetCatalog.scan(\(ProjectSettings.library))", error)
            return []
        }
        guard let directory = library["default_presets_relative_dir"].stringValue,
            let filename = library["manifest_filename"].stringValue,
            let depth = library["max_discovery_depth"].intValue
        else {
            ProjectSettings.report("PresetCatalog.scan(\(ProjectSettings.library))", JobError(description: "Missing required preset library fields"))
            return []
        }
        let root = "OrraMetal/" + directory
        let base = workspace.path(root)
        guard let walker = FileManager.default.enumerator(atPath: base) else { return [] }
        var out: [Preset] = []
        for case let relative as String in walker {
            let name = (relative as NSString).lastPathComponent
            let catalog = name.hasSuffix(".preset_catalog.json")
            let parts = relative.split(separator: "/")
            guard (name == filename || catalog), parts.count - 1 <= depth, !parts.contains(where: { $0.hasPrefix(".") }) else {
                continue
            }
            let file = root + "/" + relative
            do {
                let data = try Data(contentsOf: URL(fileURLWithPath: base + "/" + relative))
                let source = try JSON.parse(data)
                appendPresets(from: source, file: file, catalog: catalog, into: &out)
            } catch {
                ProjectSettings.report("PresetCatalog.scan(\(file))", error)
            }
        }
        return out.sorted { ($0.category, $0.domain, $0.title) < ($1.category, $1.domain, $1.title) }
    }

    /// Searches and ranks presets by query (multi-token + fuzzy subsequence), domain, tag, category,
    /// and optional game-session usage.
    public static func search(_ presets: [Preset], filter: PresetFilter, usage: GameUsage? = nil) -> [Preset] {
        let queryTokens = filter.query
            .lowercased()
            .split { $0.isWhitespace || $0 == "_" || $0 == "-" || $0 == "/" || $0 == "." || $0 == "," }
            .map(String.init)
        let wantedDomain = filter.domain?.trimmingCharacters(in: .whitespacesAndNewlines)
        let wantedTag = filter.tag?.trimmingCharacters(in: .whitespacesAndNewlines)
        let wantedCategory = filter.category?.trimmingCharacters(in: .whitespacesAndNewlines)

        var scored: [(preset: Preset, score: Int)] = []
        scored.reserveCapacity(presets.count)

        for preset in presets {
            if let wantedCategory, !wantedCategory.isEmpty {
                let matchesCategory = preset.category.caseInsensitiveCompare(wantedCategory) == .orderedSame
                    || preset.category.localizedCaseInsensitiveContains(wantedCategory)
                guard matchesCategory else { continue }
            }
            if let wantedDomain, !wantedDomain.isEmpty {
                let matchesDomain = preset.domain.caseInsensitiveCompare(wantedDomain) == .orderedSame
                    || preset.domain.localizedCaseInsensitiveContains(wantedDomain)
                    || preset.modules.contains { $0.lowercased().hasPrefix(wantedDomain.lowercased() + "/") }
                guard matchesDomain else { continue }
            }
            if let wantedTag, !wantedTag.isEmpty {
                guard preset.tags.contains(where: { $0.caseInsensitiveCompare(wantedTag) == .orderedSame || $0.localizedCaseInsensitiveContains(wantedTag) }) else {
                    continue
                }
            }
            if filter.onlyReadByGame {
                if let usage {
                    guard usage.sessions > 0,
                        preset.modules.contains(where: { usage.configs.contains("OrraMetal/Engine/Config/" + $0) })
                    else { continue }
                } else {
                    guard !preset.modules.isEmpty else { continue }
                }
            }

            if queryTokens.isEmpty {
                scored.append((preset, 0))
                continue
            }

            let idLow = preset.id.lowercased()
            let titleLow = preset.title.lowercased()
            let domainLow = preset.domain.lowercased()
            let categoryLow = preset.category.lowercased()
            let summaryLow = preset.summary.lowercased()
            let tagsLow = preset.tags.map { $0.lowercased() }
            let modulesLow = preset.modules.map { $0.lowercased() }

            var totalScore = 0
            var matchedAll = true
            for token in queryTokens {
                var tokenScore = 0
                if idLow == token || titleLow == token {
                    tokenScore = 100
                } else if titleLow.hasPrefix(token) || idLow.hasSuffix("/" + token) {
                    tokenScore = 80
                } else if titleLow.contains(token) {
                    tokenScore = 65
                } else if tagsLow.contains(token) || domainLow == token {
                    tokenScore = 60
                } else if tagsLow.contains(where: { $0.contains(token) }) || domainLow.contains(token) || categoryLow.contains(token) {
                    tokenScore = 45
                } else if idLow.contains(token) || modulesLow.contains(where: { $0.contains(token) }) {
                    tokenScore = 35
                } else if summaryLow.contains(token) {
                    tokenScore = 25
                } else if isSubsequence(token, of: titleLow) || isSubsequence(token, of: idLow) {
                    tokenScore = 15
                } else {
                    matchedAll = false
                    break
                }
                totalScore += tokenScore
            }
            if matchedAll {
                scored.append((preset, totalScore))
            }
        }

        if queryTokens.isEmpty {
            return scored.map(\.preset)
        }
        return scored.sorted { first, second in
            if first.score != second.score { return first.score > second.score }
            return (first.preset.category, first.preset.domain, first.preset.title, first.preset.id)
                < (second.preset.category, second.preset.domain, second.preset.title, second.preset.id)
        }.map(\.preset)
    }

    /// Convenience overload that resolves game usage receipts from the workspace when `filter.onlyReadByGame` is set.
    public static func search(_ presets: [Preset], filter: PresetFilter, in workspace: Workspace) -> [Preset] {
        let usage = filter.onlyReadByGame ? UsageCatalog.read(workspace) : nil
        return search(presets, filter: filter, usage: usage)
    }

    private static func isSubsequence(_ needle: String, of haystack: String) -> Bool {
        guard !needle.isEmpty else { return true }
        var index = needle.startIndex
        for ch in haystack {
            if ch == needle[index] {
                index = needle.index(after: index)
                if index == needle.endIndex { return true }
            }
        }
        return false
    }

    private static func appendPresets(from source: JSON, file: String, catalog: Bool, into out: inout [Preset]) {
        let entries = catalog ? (source["presets"].arrayValue ?? []) : [source]
        for manifest in entries {
            let patches = catalog ? manifest["overrides"].objectValue : nil
            guard let id = manifest["id"].stringValue, !catalog || patches != nil else { continue }
            out.append(Preset(
                id: id, path: catalog ? file : (file as NSString).deletingLastPathComponent, manifest: file, catalogOverrides: patches,
                category: source["category"].stringValue ?? "", domain: source["domain"].stringValue ?? "",
                title: manifest["title"].stringValue ?? (id as NSString).lastPathComponent,
                summary: manifest["summary"].stringValue ?? "", layer: Int(manifest["recommended_stack_layer"].intValue ?? 0),
                tags: (manifest["tags"].arrayValue ?? []).compactMap(\.stringValue),
                modules: patches?.keys ?? (manifest["overridden_modules"].arrayValue ?? []).compactMap(\.stringValue),
                tradeoffs: manifest["tradeoffs"].objectValue?.members ?? []))
        }
    }
}

/// Where a setting's value comes from.
public enum SettingOrigin: Sendable, Equatable {
    /// The module's own config file.
    case standard
    /// An active preset, by its title.
    case preset(String)
    /// The project's override.
    case project
}

/// Project data used by every launcher. Session overrides stay outside these files.
public struct ProjectSettings: Sendable {
    public static let root = "OrraMetal/Game/Overrides"
    private static let selection = "OrraMetal/Game/Config/Runtime/studio_profiles_config.json"
    fileprivate static let library = "OrraMetal/Engine/Config/Core/preset_library_config.json"
    public let workspace: Workspace

    public init(workspace: Workspace) {
        self.workspace = workspace
    }

    fileprivate static func report(_ context: String, _ error: Error) {
        let message = "OrraKit \(context): \(error)\n"
        if let data = message.data(using: .utf8) {
            FileHandle.standardError.write(data)
        }
    }

    private func object(_ path: String) throws -> JSON {
        let data: Data
        do {
            data = try Data(contentsOf: URL(fileURLWithPath: workspace.path(path)))
        } catch {
            throw JobError(description: "Could not read config \(path): \(error.localizedDescription)")
        }
        let value: JSON
        do {
            value = try JSON.parse(data)
        } catch {
            throw JobError(description: "Malformed JSON in \(path): \(error)")
        }
        guard value.objectValue != nil else { throw JobError(description: "Expected a config object in \(path)") }
        try SettingsCatalog.validateFinite(value)
        return value
    }

    /// Resolves a module config path such as "Physics/Rigid/parallel_solver_config.json",
    /// preferring `OrraMetal/Engine/Config/` first before checking genuine `OrraMetal/Game/Config/` files.
    public static func configPath(for module: String, in workspace: Workspace) -> String {
        if module.hasPrefix("OrraMetal/Engine/Config/") || module.hasPrefix("OrraMetal/Game/Config/") {
            return module
        }
        let cleaned: String
        if module.hasPrefix("Engine/Config/") {
            cleaned = String(module.dropFirst("Engine/Config/".count))
        } else if module.hasPrefix("Game/Config/") {
            let gameCandidate = "OrraMetal/" + module
            if FileManager.default.fileExists(atPath: workspace.path(gameCandidate)) {
                return gameCandidate
            }
            cleaned = String(module.dropFirst("Game/Config/".count))
        } else {
            cleaned = module
        }
        let engineCandidate = "OrraMetal/Engine/Config/" + cleaned
        if FileManager.default.fileExists(atPath: workspace.path(engineCandidate)) {
            return engineCandidate
        }
        let gameCandidate = "OrraMetal/Game/Config/" + cleaned
        if FileManager.default.fileExists(atPath: workspace.path(gameCandidate)) {
            return gameCandidate
        }
        return engineCandidate
    }

    /// What the project's files are now, told by their names, sizes and dates, so that a change to any of them shows.
    public func stamp() -> String {
        var files = [Self.selection]
        if let walker = FileManager.default.enumerator(atPath: workspace.path(Self.root)) {
            files += walker.compactMap { $0 as? String }.filter { $0.hasSuffix(".json") }.sorted().map { Self.root + "/" + $0 }
        }
        return files.map { file in
            let about = try? FileManager.default.attributesOfItem(atPath: workspace.path(file))
            return "\(file) \((about?[.size] as? Int) ?? -1) \(((about?[.modificationDate] as? Date) ?? .distantPast).timeIntervalSince1970)"
        }.joined(separator: "\n")
    }

    /// ConfigRegistry considers all three names, in ascending precedence.
    private func layers(_ config: String, under directory: String) -> [String] {
        let parts = config.split(separator: "/").map(String.init)
        guard parts.count >= 4, parts[0] == "OrraMetal", ["Engine", "Game"].contains(parts[1]), parts[2] == "Config" else { return [] }
        let module = parts.dropFirst(3).joined(separator: "/")
        return [module, parts[1] + "/" + module, parts[1] + "/Config/" + module].map { directory + "/" + $0 }
    }

    private func merged(_ files: [String], over initial: JSON = [:]) throws -> JSON {
        var value = initial
        for file in files where FileManager.default.fileExists(atPath: workspace.path(file)) {
            value = Self.merge(value, try object(file))
        }
        return value
    }

    fileprivate func projectConfig(_ config: String, includingLocal: Bool = true) throws -> JSON {
        var files = layers(config, under: Self.root)
        if !includingLocal { _ = files.popLast() }
        return try merged(files, over: object(config))
    }

    private func validate(_ ids: [String]) throws {
        let library = try projectConfig(Self.library)
        guard let limit = library["max_stack_depth"].intValue, ids.count <= limit else {
            throw JobError(description: "Preset selection exceeds the engine stack limit")
        }
        var seen = Set<String>()
        for id in ids {
            let parts = id.split(separator: "/", omittingEmptySubsequences: false)
            guard !id.isEmpty, !parts.contains(where: { $0.isEmpty || $0 == "." || $0 == ".." }), seen.insert(id).inserted else {
                throw JobError(description: "Invalid or repeated preset ID \(id)")
            }
        }
    }

    public func readStack(includingLocal: Bool = true) throws -> [String] {
        let file = try projectConfig(Self.selection, includingLocal: includingLocal)
        guard file["schema_version"].intValue == 1, let items = file["presets"].arrayValue,
            items.allSatisfy({ $0.stringValue != nil }) else {
            throw JobError(description: "Expected an ordered list of preset IDs in \(Self.selection)")
        }
        let ids = items.compactMap(\.stringValue)
        try validate(ids)
        return ids
    }

    public func stack() -> [String] {
        do {
            return try readStack()
        } catch {
            Self.report("ProjectSettings.stack()", error)
            return []
        }
    }

    public func setStack(_ ids: [String]) throws {
        // Refuse to overwrite a malformed selection. Empty explicitly disables
        // a nonempty authored stack. Returning to the inherited order clears the patch.
        _ = try readStack()
        try validate(ids)
        if ids == (try readStack(includingLocal: false)) {
            try reset(Self.selection, ["presets"])
        } else {
            try set(Self.selection, ["presets"], JSON(ids), schemaVersion: 1)
        }
    }

    public func readApplied(_ presets: [Preset]) throws -> [Preset] {
        try readStack().compactMap { id in presets.first { $0.id == id } }
    }

    public func applied(_ presets: [Preset]) -> [Preset] {
        do {
            return try readApplied(presets)
        } catch {
            Self.report("ProjectSettings.applied()", error)
            return []
        }
    }

    /// The folder the engine looks for presets in, repository-relative.
    public func presetRoot() -> String? {
        (try? projectConfig(Self.library))?["default_presets_relative_dir"].stringValue.map { "OrraMetal/" + $0 }
    }

    /// Write only the mirrored source path. Lower-priority layers remain independent.
    public func overridePath(for config: String) -> String? {
        layers(config, under: Self.root).last
    }

    /// The part of a config file's path that presets and override directories name it by:
    /// "Physics/Rigid/x_config.json".
    public static func module(of config: String) -> String {
        let parts = config.split(separator: "/").map(String.init)
        guard parts.count >= 4, parts[2] == "Config" else { return config }
        return parts[3...].joined(separator: "/")
    }

    public func readOverride(for config: String) throws -> JSON {
        try merged(layers(config, under: Self.root))
    }

    public func override(for config: String) -> JSON {
        do {
            return try readOverride(for: config)
        } catch {
            Self.report("ProjectSettings.override(for: \(config))", error)
            return [:]
        }
    }

    public func readPatch(of preset: Preset, for config: String) throws -> JSON? {
        if let entries = preset.catalogOverrides {
            return config.hasPrefix("OrraMetal/Engine/Config/") ? entries[Self.module(of: config)] : nil
        }
        let paths = layers(config, under: preset.path)
        guard paths.contains(where: { FileManager.default.fileExists(atPath: workspace.path($0)) }) else { return nil }
        return try merged(paths)
    }

    public func patch(of preset: Preset, for config: String) -> JSON? {
        do {
            return try readPatch(of: preset, for: config)
        } catch {
            Self.report("ProjectSettings.patch(of: \(preset.id), for: \(config))", error)
            return nil
        }
    }

    /// Strict throwing variant of `resolved(_:standard:presets:)` that surfaces malformed overrides
    /// and presets instead of falling back to defaults.
    public func readResolved(_ config: String, standard: JSON, presets: [Preset]) throws -> (values: JSON, origins: [String: SettingOrigin]) {
        var values = standard
        var origins: [String: SettingOrigin] = [:]
        for preset in try readApplied(presets) {
            guard let patch = try readPatch(of: preset, for: config) else { continue }
            for member in patch.objectValue?.members ?? [] where member.key != "schema_version" && values[member.key] != member.value {
                origins[member.key] = .preset(preset.title)
            }
            values = ProjectSettings.merge(values, patch)
        }
        let mine = try readOverride(for: config)
        for member in mine.objectValue?.members ?? [] where member.key != "schema_version" { origins[member.key] = .project }
        values = ProjectSettings.merge(values, mine)
        return (values, origins)
    }

    /// A config file as the engine will read it with the project's choices applied, and where each
    /// of its top-level keys comes from.
    public func resolved(_ config: String, standard: JSON, presets: [Preset]) -> (values: JSON, origins: [String: SettingOrigin]) {
        var values = standard
        var origins: [String: SettingOrigin] = [:]
        for preset in applied(presets) {
            guard let patch = patch(of: preset, for: config) else { continue }
            for member in patch.objectValue?.members ?? [] where member.key != "schema_version" && values[member.key] != member.value {
                origins[member.key] = .preset(preset.title)
            }
            values = ProjectSettings.merge(values, patch)
        }
        let mine = override(for: config)
        for member in mine.objectValue?.members ?? [] where member.key != "schema_version" { origins[member.key] = .project }
        values = ProjectSettings.merge(values, mine)
        return (values, origins)
    }

    /// Overrides one value. `path` is the key, or the keys down to it inside nested objects.
    /// Rejects non-finite numbers (`NaN` / `Infinity`) before writing to disk.
    public func set(_ config: String, _ path: [String], _ value: JSON, schemaVersion: JSON) throws {
        guard let target = overridePath(for: config), !path.isEmpty else { throw JobError(description: "Not a config file: \(config)") }
        try SettingsCatalog.validateFinite(value, path: path)
        var patch = try merged([target]).objectValue ?? JSONObject()
        if patch["schema_version"] == nil, !schemaVersion.isNull { patch["schema_version"] = schemaVersion }
        patch = ProjectSettings.setting(patch, path[...], value)
        try write(JSON.object(patch).pretty() + "\n", to: workspace.path(target))
    }

    /// Takes one override back, so the value is the preset's or the default again. The file goes
    /// when nothing is left in it.
    public func reset(_ config: String, _ path: [String]) throws {
        guard let target = overridePath(for: config), !path.isEmpty else { return }
        guard FileManager.default.fileExists(atPath: workspace.path(target)) else { return }
        var patch = try object(target).objectValue ?? JSONObject()
        patch = ProjectSettings.removing(patch, path[...])
        let file = workspace.path(target)
        if patch.members.allSatisfy({ $0.key == "schema_version" }) {
            try FileManager.default.removeItem(atPath: file)
            prune((file as NSString).deletingLastPathComponent)
        } else {
            try write(JSON.object(patch).pretty() + "\n", to: file)
        }
    }

    /// Strict throwing variant of `overrideDirectories(_:)`.
    public func readOverrideDirectories(_ presets: [Preset]) throws -> [String] {
        var out = try readApplied(presets).filter { $0.catalogOverrides == nil }.map { workspace.path($0.path) }
        let mine = workspace.path(ProjectSettings.root)
        if let walker = FileManager.default.enumerator(atPath: mine) {
            for case let file as String in walker where file.hasSuffix("_config.json") {
                out.append(mine)
                break
            }
        }
        return out
    }

    /// Project directories for inspection. Catalog entries are files and
    /// the launch environment belongs exclusively to session overrides.
    public func overrideDirectories(_ presets: [Preset]) -> [String] {
        do {
            return try readOverrideDirectories(presets)
        } catch {
            Self.report("ProjectSettings.overrideDirectories()", error)
            return []
        }
    }

    // MARK: Values

    /// Lays one object over another the way the engine does: objects merge key by key, anything
    /// else is replaced.
    public static func merge(_ under: JSON, _ over: JSON) -> JSON {
        guard var base = under.objectValue, let patch = over.objectValue else { return over }
        for member in patch.members {
            if let existing = base[member.key], existing.objectValue != nil, member.value.objectValue != nil {
                base[member.key] = merge(existing, member.value)
            } else {
                base[member.key] = member.value
            }
        }
        return .object(base)
    }

    private static func setting(_ object: JSONObject, _ path: ArraySlice<String>, _ value: JSON) -> JSONObject {
        var out = object
        guard let key = path.first else { return out }
        if path.count == 1 {
            out[key] = value
        } else {
            out[key] = .object(setting(out[key]?.objectValue ?? JSONObject(), path.dropFirst(), value))
        }
        return out
    }

    private static func removing(_ object: JSONObject, _ path: ArraySlice<String>) -> JSONObject {
        var out = object
        guard let key = path.first else { return out }
        if path.count == 1 {
            out[key] = nil
        } else if let inner = out[key]?.objectValue {
            let left = removing(inner, path.dropFirst())
            out[key] = left.isEmpty ? nil : .object(left)
        }
        return out
    }

    private func write(_ text: String, to file: String) throws {
        try FileManager.default.createDirectory(atPath: (file as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
        try text.write(toFile: file, atomically: true, encoding: .utf8)
    }

    /// Removes directories the last override left empty, up to the override root.
    private func prune(_ directory: String) {
        let top = workspace.path(ProjectSettings.root)
        var current = directory
        while current.hasPrefix(top), (try? FileManager.default.contentsOfDirectory(atPath: current))?.isEmpty == true {
            try? FileManager.default.removeItem(atPath: current)
            if current == top { break }
            current = (current as NSString).deletingLastPathComponent
        }
    }
}
