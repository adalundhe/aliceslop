import Foundation

// A setting is a name and a value. What it means is in the engine's guides, what it may be is in the loader
// that reads it, and that nothing uses it is said only in the guides' audits, where the source may have moved on
// since. This joins them, key by key, for every config file of the engine and the game.

/// What a guide says a key means.
public struct ConfigMeaning: Sendable, Equatable {
    /// The guide's sentence, empty where its table only gives figures.
    public let sentence: String
    /// The default and the range the guide states.
    public let standard: String
    public let range: GuideRange?
    public let spot: GuideSpot
    /// Whether the guide's section settles which config file it speaks of. Where it does not, every file it
    /// may mean has the sentence, and it is shown with the guide's name.
    public let isCertain: Bool
}

/// What a guide says of a key the engine does not use as it is set.
public struct ConfigAudit: Sendable, Equatable {
    public let kind: GuideKeyAudit.Kind
    /// The guide's own words.
    public let words: String
    public let spot: GuideSpot
    /// Whether it is said of the key by name, and not of an object it is in or of the config as a whole.
    public let isOfKey: Bool
}

/// A place where the guide and the engine say different things of a key. The engine is right: the loader
/// decides what may be loaded, the config file beside it is the default, and a line that reads a setting reads it.
public struct ConfigDisagreement: Sendable, Equatable {
    public enum Subject: String, Sendable {
        case range
        case standard
        /// The guide says that nothing reads it, and a line of the source does.
        case use
    }

    public let subject: Subject
    public let guide: String
    public let engine: String
    public let spot: GuideSpot
}

/// Everything known of one key of one config file besides its value.
public struct ConfigKeyKnowledge: Sendable, Equatable {
    /// The config file, from the repository's root.
    public let config: String
    public let path: [String]
    /// What the loader says of it, or nil where no loader that was read asks for it.
    public let loader: ConfigLoaderKey?
    /// The rules the loader checks that name this key, in its sentences.
    public let rules: [String]
    /// What the guides say, the likeliest first.
    public let meanings: [ConfigMeaning]
    /// What the guides say is not used as it is set, the strongest first. That nothing reads it is among the
    /// disagreements instead, where a line of the source does.
    public let audits: [ConfigAudit]
    public let disagreements: [ConfigDisagreement]

    /// The guides' sentence for it, when one of them has one.
    public var meaning: ConfigMeaning? { meanings.first { !$0.sentence.isEmpty } }

    /// The least and greatest value the loader takes, where it sets a limit that could be worked out.
    public var least: Double? { loader?.least?.limit }
    public var most: Double? { loader?.most?.limit }
    /// The words a text value may be.
    public var words: [String] { loader?.words ?? [] }

    /// Whether it is known which values the loader takes: limits for a number, the words for a text.
    public var hasRange: Bool { least != nil || most != nil || !words.isEmpty }

    /// What a number field can be dragged over: both limits, where the loader sets both and they are near
    /// enough for a drag to mean anything.
    public var span: ClosedRange<Double>? {
        guard let least, let most, least < most, most - least < 1e7 else { return nil }
        return least...most
    }

    /// The nearest value the loader takes. A value outside would stop the next launch.
    public func allowed(_ value: Double) -> Double {
        guard let loader else { return value }
        guard value.isFinite else { return least ?? most ?? 0 }
        func held(_ value: Double) -> Double { min(max(value, least ?? -.infinity), most ?? .infinity) }
        guard loader.powerOfTwo else { return held(loader.isWhole ? value.rounded() : value) }
        var power = pow(2, log2(max(held(value), 1)).rounded())
        if let most, power > most { power /= 2 }
        if let least, power < least { power *= 2 }
        return power
    }
}

/// How much is known, for the engine's files alone.
public struct ConfigCoverage: Sendable, Equatable {
    public struct Share: Sendable, Equatable {
        public var keys = 0
        public var files = 0
    }

    /// Every value of every file, and the files that have any.
    public var all = Share()
    public var meaning = Share()
    public var range = Share()
    public var unused = Share()
    public var disagreement = Share()
}

/// The index of it all: made once from what was read, and then only looked things up in.
public struct ConfigKnowledge: Sendable {
    public struct File: Sendable {
        public let path: String
        /// The header its loader is in, and the struct.
        public let header: String?
        public let type: String?
        /// Its keys, with the keys down to each joined by strokes.
        fileprivate let keys: [String: ConfigKeyKnowledge]
        /// Those whose path holds a name the loader works out as it runs.
        fileprivate let open: [ConfigKeyKnowledge]
        /// The single values the file itself holds, in its order.
        fileprivate let values: [String]
    }

    public let files: [String: File]
    /// What could not be read, by file.
    public let unread: [(file: String, items: [ConfigUnread])]
    /// Counts up each time a file has changed and this was made anew, so whoever shows it can tell.
    public let edition: Int

    /// What is known of a value, by its config file and the keys down to it. The number of an item in a list
    /// may be given or left out.
    public func about(_ config: String, _ path: [String]) -> ConfigKeyKnowledge? {
        guard let file = files[config] else { return nil }
        if let known = file.keys[path.joined(separator: "/")] { return known }
        if let open = file.open.first(where: { $0.loader?.matches(path) == true }) { return open }
        // One component of a vector or one item of a list is under what its whole is.
        return path.count > 1 && path.last.flatMap { Int($0) } != nil ? about(config, Array(path.dropLast())) : nil
    }

    /// Every key of a file of which anything is known, by its path.
    public func keys(of config: String) -> [ConfigKeyKnowledge] {
        (files[config]?.keys.values).map { $0.sorted { $0.path.joined(separator: "/") < $1.path.joined(separator: "/") } } ?? []
    }

    public var coverage: ConfigCoverage {
        var out = ConfigCoverage()
        for file in files.values where file.path.contains("/Engine/") {
            func count(_ share: WritableKeyPath<ConfigCoverage, ConfigCoverage.Share>, _ keep: (ConfigKeyKnowledge?) -> Bool) {
                let held = file.values.filter { keep(about(file.path, $0.components(separatedBy: "/"))) }.count
                out[keyPath: share].keys += held
                out[keyPath: share].files += held > 0 ? 1 : 0
            }
            count(\.all) { _ in true }
            count(\.meaning) { $0?.meaning != nil }
            count(\.range) { $0?.hasRange == true }
            count(\.unused) { $0?.audits.contains { $0.kind == .unused } == true }
            count(\.disagreement) { $0.map { !$0.disagreements.isEmpty } ?? false }
        }
        return out
    }
}

// MARK: - Joining

extension ConfigKnowledge {
    /// Joins what the headers, the sources, the guides and the config files say. Everything is given by its path
    /// from the repository's root, so a test can hand in a few made up in memory.
    public init(headers: [String: ConfigLoaderReading], uses: [String: ConfigUses] = [:], guides: [String: GuideKeyReading], configs: [String: JSON], edition: Int = 0) {
        let join = ConfigJoin(headers: headers, uses: uses, configs: configs)
        for (path, guide) in guides.sorted(by: { $0.key < $1.key }) { join.add(guide, at: path) }
        (files, unread) = join.finish()
        self.edition = edition
    }
}

/// The work of tying loaders and guides to config files.
private struct ConfigJoin {
    /// One config file: what its loader reads, what it holds, and where its keys are by the ways they are named.
    final class Entry {
        let path: String
        let holds: JSON
        var header: String?
        var type: String?
        var keys: [String: ConfigLoaderKey] = [:]
        /// The struct whose loader reads each key.
        var structs: [String: String] = [:]
        var rules: [ConfigLoaderRule] = []
        /// Every path in it, single values and objects alike.
        var paths: [String: [String]] = [:]
        var values: [String] = []
        /// The paths that end in a key, and those read into a member of the struct.
        var byKey: [String: [[String]]] = [:]
        var byMember: [String: [[String]]] = [:]
        var meanings: [String: [ConfigMeaning]] = [:]
        var audits: [String: [ConfigAudit]] = [:]

        init(path: String, holds: JSON) {
            self.path = path
            self.holds = holds
        }

        func value(at path: [String]) -> JSON {
            path.reduce(holds) { $0[$1] }
        }
    }

    private var entries: [String: Entry] = [:]
    private var unread: [String: [ConfigUnread]] = [:]
    /// The config files a name may mean: a file's name, a struct, a header, a module.
    private var named: [String: [String]] = [:]
    /// Where each member of each config struct is first read, and the members that are config structs themselves.
    private var reads: [String: [String: (path: String, line: Int)]] = [:]
    private var parts: [String: [String: String]] = [:]

    init(headers: [String: ConfigLoaderReading], uses: [String: ConfigUses], configs: [String: JSON]) {
        for (path, holds) in configs { entries[path] = Entry(path: path, holds: holds) }
        for (path, reading) in headers where !reading.unread.isEmpty { unread[path] = reading.unread }
        // Of several files that read a member, the one its struct is in is named before the others.
        let homes = Dictionary(headers.flatMap { path, reading in reading.loaders.map { ($0.name, path) } }, uniquingKeysWith: { first, second in min(first, second) })
        for path in uses.keys.sorted() {
            for (type, members) in uses[path]!.reads { for (member, line) in members where reads[type]?[member] == nil || homes[type] == path { reads[type, default: [:]][member] = (path, line) } }
            for (type, members) in uses[path]!.parts { parts[type, default: [:]].merge(members) { first, _ in first } }
        }
        tie(headers)
        for entry in entries.values { index(entry) }
        name()
    }

    // MARK: Loaders

    private struct Loader {
        let header: String
        let loader: ConfigLoader
    }

    /// Gives each config file the loader that reads it. The header says so where it loads the struct by its
    /// module path. Where none does, the engine's naming rule ties them: `ParallelSolverConfig`, or the header
    /// ParallelSolver, to parallel_solver_config.json in the folder of the same name; and last the file the
    /// comment above the struct says it mirrors.
    private mutating func tie(_ headers: [String: ConfigLoaderReading]) {
        var all: [Loader] = []
        var byName: [String: [Int]] = [:]
        for path in headers.keys.sorted() {
            for loader in headers[path]!.loaders {
                byName[loader.name, default: []].append(all.count)
                all.append(Loader(header: path, loader: loader))
            }
        }
        var found: [String: [Int]] = [:]
        for path in headers.keys.sorted() {
            for binding in headers[path]!.bindings {
                let layer = binding.layer.isEmpty ? ConfigJoin.layer(of: path) : binding.layer
                let config = "OrraMetal/\(layer)/Config/" + ConfigJoin.file(ofModule: binding.module)
                guard entries[config] != nil else { continue }
                let same = byName[binding.type.components(separatedBy: "::").last ?? binding.type] ?? []
                let exact = same.filter { ("::" + all[$0].loader.qualifiedName).hasSuffix("::" + binding.type) }
                let here = (exact.isEmpty ? same : exact).filter { all[$0].header == path }
                for each in !here.isEmpty ? here : !exact.isEmpty ? exact : same where !found[config, default: []].contains(each) { found[config, default: []].append(each) }
            }
        }
        for config in entries.keys.sorted() where found[config] == nil {
            let layer = ConfigJoin.layer(of: config)
            let module = ProjectSettings.module(of: config)
            let folder = (module as NSString).deletingLastPathComponent
            let stem = ConfigJoin.stem(of: config)
            let near = all.indices.filter { all[$0].header.hasPrefix("OrraMetal/\(layer)/" + (folder.isEmpty ? "" : folder + "/")) && (all[$0].header as NSString).deletingLastPathComponent == "OrraMetal/\(layer)" + (folder.isEmpty ? "" : "/" + folder) }
            let byStruct = near.filter { ConfigJoin.snake(ofStruct: all[$0].loader.name) == stem }
            let byHeader = near.filter { SystemsCatalog.snake(((all[$0].header as NSString).lastPathComponent as NSString).deletingPathExtension) == stem }
            let byComment = all.indices.filter { !all[$0].loader.mirrors.isEmpty && config.hasSuffix("/" + all[$0].loader.mirrors.split(separator: "/").last!) }
            let chosen = !byStruct.isEmpty ? byStruct : byHeader.count == 1 ? byHeader : byComment.count == 1 ? byComment : []
            if !chosen.isEmpty { found[config] = chosen }
        }
        for (config, loaders) in found {
            guard let entry = entries[config] else { continue }
            // Where two structs read one file, the one named after it speaks first.
            let stem = ConfigJoin.stem(of: config)
            for each in loaders.sorted(by: { (ConfigJoin.snake(ofStruct: all[$0].loader.name) == stem ? 0 : 1, $0) < (ConfigJoin.snake(ofStruct: all[$1].loader.name) == stem ? 0 : 1, $1) }) {
                let loader = all[each].loader
                if entry.header == nil { (entry.header, entry.type) = (all[each].header, loader.qualifiedName) }
                for key in loader.keys {
                    let id = key.path.joined(separator: "/")
                    if entry.keys[id] == nil { (entry.keys[id], entry.structs[id]) = (key, loader.name) }
                }
                entry.rules += loader.rules.filter { !entry.rules.contains($0) }
            }
        }
        for config in entries.keys where found[config] == nil { unread[config] = [ConfigUnread(line: 0, what: "no loader was found that reads this file")] }
    }

    private static func layer(of path: String) -> String {
        path.split(separator: "/").dropFirst().first.map(String.init) ?? ""
    }

    private static func stem(of config: String) -> String {
        let name = (config as NSString).lastPathComponent
        return name.hasSuffix("_config.json") ? String(name.dropLast("_config.json".count)) : name
    }

    private static func snake(ofStruct name: String) -> String {
        SystemsCatalog.snake(name.hasSuffix("Config") ? String(name.dropLast("Config".count)) : name)
    }

    /// "Physics/Rigid/ParallelSolver" is mirrored by "Physics/Rigid/parallel_solver_config.json".
    private static func file(ofModule module: String) -> String {
        let folder = (module as NSString).deletingLastPathComponent
        let name = (module as NSString).lastPathComponent
        return (folder.isEmpty ? "" : folder + "/") + SystemsCatalog.snake(name) + "_config.json"
    }

    // MARK: Names

    private func index(_ entry: Entry) {
        func add(_ path: [String]) {
            let id = path.joined(separator: "/")
            guard entry.paths[id] == nil, let last = path.last, last != "[]", last != "*" else { return }
            entry.paths[id] = path
            entry.byKey[last, default: []].append(path)
            let written = entry.keys[id]?.field.split(separator: ".").last.map(String.init) ?? ""
            for member in Set([ConfigJoin.camel(last), written]) where !member.isEmpty { entry.byMember[member, default: []].append(path) }
        }
        func walk(_ value: JSON, _ path: [String]) {
            for member in value.objectValue?.members ?? [] where !(path.isEmpty && member.key == "schema_version") {
                add(path + [member.key])
                if member.value.objectValue != nil { walk(member.value, path + [member.key]) } else { entry.values.append((path + [member.key]).joined(separator: "/")) }
            }
        }
        walk(entry.holds, [])
        for key in entry.keys.values where key.path != ["schema_version"] { for count in 1...key.path.count { add(Array(key.path.prefix(count))) } }
    }

    private static func camel(_ key: String) -> String {
        let words = key.split(separator: "_")
        return (words.first.map(String.init) ?? "") + words.dropFirst().map { $0.prefix(1).uppercased() + $0.dropFirst() }.joined()
    }

    private mutating func name() {
        func add(_ name: String, _ config: String) {
            if named[name]?.contains(config) != true { named[name, default: []].append(config) }
        }
        for config in entries.keys.sorted() {
            guard let entry = entries[config] else { continue }
            add((config as NSString).lastPathComponent, config)
            add(ConfigJoin.stem(of: config), config)
            if let type = entry.type?.components(separatedBy: "::").last { add(type, config) }
            if let header = entry.header.map({ ($0 as NSString).lastPathComponent }) {
                add(header, config)
                add((header as NSString).deletingPathExtension, config)
            }
        }
    }

    /// The config files a name in a guide may mean.
    private func configs(meant name: String) -> [String] {
        if name.hasSuffix("_config.json") {
            let same = named[(name as NSString).lastPathComponent] ?? []
            // A name with folders means the file in those folders.
            let within = same.filter { $0.hasSuffix("/" + name) || $0.hasSuffix("/" + name.replacingOccurrences(of: "Engine/Config/", with: "")) }
            return within.isEmpty ? same : within
        }
        if name.contains("/") {
            return ["Engine", "Game"].map { "OrraMetal/\($0)/Config/" + ConfigJoin.file(ofModule: name) }.filter { entries[$0] != nil }
        }
        if let known = named[name] { return known }
        let module = (name as NSString).pathExtension.isEmpty ? name : (name as NSString).deletingPathExtension
        return named[module] ?? (name.hasSuffix("Config") ? nil : named[SystemsCatalog.snake(module)]) ?? []
    }

    // MARK: Guides

    func add(_ guide: GuideKeyReading, at path: String) {
        func spot(_ line: Int, _ heading: String) -> GuideSpot { GuideSpot(path: path, line: line, guide: guide.title, heading: heading) }
        for table in guide.tables {
            let groups = table.names.map { group in unique(group.flatMap { configs(meant: $0) }) } + [unique(guide.names.flatMap { configs(meant: $0) })]
            for row in table.rows {
                let tokens = row.keys.map(\.key)
                guard let chosen = groups.lazy.map({ $0.compactMap { self.match(tokens, in: $0) } }).first(where: { !$0.isEmpty }) else { continue }
                for (entry, paths) in chosen {
                    for (at, places) in paths.enumerated() {
                        for place in places where place != ["schema_version"] {
                            entry.meanings[place.joined(separator: "/"), default: []].append(ConfigMeaning(
                                sentence: row.sentence, standard: row.keys[at].standard, range: row.keys[at].range, spot: spot(row.line, table.heading),
                                isCertain: chosen.count == 1 && places.count == 1))
                        }
                    }
                }
            }
        }
        for audit in guide.audits {
            let groups = audit.names.map { group in unique(group.flatMap { configs(meant: $0) }) }
            func said(ofKey: Bool) -> ConfigAudit { ConfigAudit(kind: audit.kind, words: audit.words, spot: spot(audit.line, audit.heading), isOfKey: ofKey) }
            // Said of a config as a whole, it holds for every key of it.
            if audit.keys.count == 1, audit.keys[0].hasSuffix("Config") || audit.keys[0].hasSuffix("_config.json") {
                let whole = configs(meant: audit.keys[0])
                if whole.count == 1, let entry = entries[whole[0]] { for value in entry.values { entry.audits[value, default: []].append(said(ofKey: false)) } }
                continue
            }
            // Marking a key that is used would mislead, so one that fits more than one place is left alone, and only a
            // key written as the file has it is looked for beyond the configs the guide names there.
            var chosen = groups.lazy.map { $0.compactMap { self.match(audit.keys, in: $0) } }.first { !$0.isEmpty } ?? []
            if chosen.isEmpty, groups.allSatisfy(\.isEmpty), !audit.keys.contains(where: { $0.contains(where: \.isUppercase) }) {
                chosen = entries.keys.sorted().compactMap { self.match(audit.keys, in: $0) }
            }
            guard chosen.count == 1 else { continue }
            for places in chosen[0].1 where places.count == 1 {
                let place = places[0].joined(separator: "/")
                // Said of an object, it holds for what is in it.
                let held = chosen[0].0.values.filter { $0 == place || $0.hasPrefix(place + "/") }
                for value in held.isEmpty ? [place] : held {
                    let each = said(ofKey: held.isEmpty || value == place)
                    if chosen[0].0.audits[value]?.contains(each) != true { chosen[0].0.audits[value, default: []].append(each) }
                }
            }
        }
    }

    private func unique(_ names: [String]) -> [String] {
        var seen = Set<String>()
        return names.filter { seen.insert($0).inserted }
    }

    /// The places in a config file that a row's keys name, one list for each key. Nil when it has none of them.
    private func match(_ tokens: [String], in config: String) -> (Entry, [[[String]]])? {
        guard let entry = entries[config] else { return nil }
        var previous: [String]?
        let places = tokens.map { token -> [[String]] in
            let found = ConfigJoin.places(of: token, after: previous, in: entry)
            if let first = found.first { previous = first }
            return found
        }
        return places.contains { !$0.isEmpty } ? (entry, places) : nil
    }

    /// Where a key written in a guide is in a config file. It may be written whole, "rollback.tick_rate_hz";
    /// after another of the same object, "`rollback.max_players` / `input_delay`"; as the last words alone,
    /// "`cluster_dim_x` / `y`"; or without the object it is in, when only one place ends so. The member of the
    /// struct it is read into names it as well.
    private static func places(of token: String, after previous: [String]?, in entry: Entry) -> [[String]] {
        let parts = token.replacingOccurrences(of: "[]", with: ".[]").split(separator: ".").map(String.init).filter { $0 != "*" }
        guard let last = parts.last else { return [] }
        if last.contains(where: \.isUppercase) {
            let found = entry.byMember[last] ?? []
            guard parts.count > 1 else { return found }
            // "traumaShake.falloffRadiusCm" is that member of that object, and "sample.radiusCm" of neither.
            return found.filter { path in path.count >= parts.count && zip(path.suffix(parts.count), parts).allSatisfy { $0 == $1 || camel($0) == $1 } }
        }
        var tries = [parts]
        if let previous {
            tries.append(previous.dropLast() + parts)
            let words = (previous.last ?? "").split(separator: "_").map(String.init)
            for drop in 1..<max(words.count, 2) where words.count > drop { tries.append(previous.dropLast() + [(words.dropLast(drop) + [last]).joined(separator: "_")]) }
        }
        for path in tries { if let exact = entry.paths[path.joined(separator: "/")] { return [exact] } }
        return (entry.byKey[last] ?? []).filter { $0.count >= parts.count && Array($0.suffix(parts.count)) == parts }
    }

    // MARK: Finishing

    func finish() -> (files: [String: ConfigKnowledge.File], unread: [(file: String, items: [ConfigUnread])]) {
        var files: [String: ConfigKnowledge.File] = [:]
        for entry in entries.values {
            let domain = ProjectSettings.module(of: entry.path).split(separator: "/").first.map { "/" + $0 + "/" } ?? "/"
            var keys: [String: ConfigKeyKnowledge] = [:]
            for id in Set(entry.keys.keys).union(entry.meanings.keys).union(entry.audits.keys) where id != "schema_version" {
                let path = entry.paths[id] ?? entry.keys[id]?.path ?? id.components(separatedBy: "/")
                // A sentence that is surely about this file comes first, then one from a guide of the same domain.
                let meanings = (entry.meanings[id] ?? []).enumerated().sorted { first, second in
                    func rank(_ each: (offset: Int, element: ConfigMeaning)) -> (Int, Int, Int, Int) {
                        (each.element.isCertain ? 0 : 1, each.element.sentence.isEmpty ? 1 : 0, each.element.spot.path.contains(domain) ? 0 : 1, each.offset)
                    }
                    return rank(first) < rank(second)
                }.map(\.element)
                // What a rule of the key's own says of its words or of powers of two is said already.
                let loader = entry.keys[id]
                let rules = entry.rules.filter { $0.names(path) && !($0.path == path && (loader?.words.isEmpty == false || $0.saysPowerOfTwo)) }
                // That nothing reads it was true when the guide was written. A line that does read it settles the matter.
                // That some code passes it over may still be so beside such a line, and the text cannot say. It is left
                // out, since it would put a person off a setting that works.
                var audits: [ConfigAudit] = []
                var disagreements = ConfigJoin.disagreements(meanings, with: loader, holding: entry.value(at: path))
                for audit in (entry.audits[id] ?? []).sorted(by: { ConfigJoin.weight($0.kind) < ConfigJoin.weight($1.kind) }) {
                    guard audit.kind == .unused || audit.kind == .ignored, let loader, let type = entry.structs[id], let read = reading(of: ConfigJoin.member(loader), in: type, whole: !audit.isOfKey)
                    else {
                        audits.append(audit)
                        continue
                    }
                    if audit.kind == .unused, !disagreements.contains(where: { $0.subject == .use }) {
                        disagreements.append(ConfigDisagreement(subject: .use, guide: audit.words, engine: read, spot: audit.spot))
                    }
                }
                keys[id] = ConfigKeyKnowledge(
                    config: entry.path, path: path, loader: loader, rules: unique(rules.map(\.sentence)), meanings: meanings, audits: audits, disagreements: disagreements)
            }
            files[entry.path] = ConfigKnowledge.File(
                path: entry.path, header: entry.header, type: entry.type, keys: keys, open: keys.values.filter { $0.path.contains("*") || $0.path.contains("[]") }, values: entry.values)
        }
        return (files, unread.keys.sorted().map { ($0, unread[$0]!) })
    }

    /// The member a key is read into. One that is worked out from the value, as a colour from its four numbers, is
    /// taken to have the key's own name.
    private static func member(_ key: ConfigLoaderKey) -> String {
        key.field.isEmpty ? key.path.map(camel).joined(separator: ".") : key.field
    }

    /// The line that reads a member of a config struct, in words, if one was found: the member itself or one
    /// component of it, through whatever struct it is part of. For a `whole` claim a line that passes on an object
    /// it is in will do as well.
    private func reading(of member: String, in type: String, whole: Bool, depth: Int = 0) -> String? {
        func told(_ read: (path: String, line: Int), _ what: String) -> String { (read.path as NSString).lastPathComponent + " " + what + " at line \(read.line)" }
        let known = reads[type] ?? [:]
        if let exact = known[member] { return told(exact, "reads it") }
        if let component = known.filter({ $0.key.hasPrefix(member + ".") }).min(by: { $0.key < $1.key }) { return told(component.value, "reads it") }
        for (part, holds) in (parts[type] ?? [:]).sorted(by: { $0.key < $1.key }) where depth < 4 && member.hasPrefix(part + ".") {
            if let found = reading(of: String(member.dropFirst(part.count + 1)), in: holds, whole: whole, depth: depth + 1) { return found }
        }
        guard whole else { return nil }
        var object = member
        while let dot = object.lastIndex(of: ".") {
            object = String(object[..<dot])
            if let passed = known[object] { return told(passed, "passes on " + object) }
        }
        return nil
    }

    private static func weight(_ kind: GuideKeyAudit.Kind) -> Int {
        [.unused, .clamped, .overridden, .ignored].firstIndex(of: kind) ?? 4
    }

    /// Where the guides state a range or a default that is not the engine's. Only a row that is surely about
    /// this key can be wrong about it.
    private static func disagreements(_ meanings: [ConfigMeaning], with key: ConfigLoaderKey?, holding value: JSON) -> [ConfigDisagreement] {
        var out: [ConfigDisagreement] = []
        for meaning in meanings where meaning.isCertain {
            if let key, let range = meaning.range, !out.contains(where: { $0.subject == .range }), ConfigStated.differs(range, from: key) {
                out.append(ConfigDisagreement(subject: .range, guide: range.written, engine: ConfigStated.range(of: key), spot: meaning.spot))
            }
            if !meaning.standard.isEmpty, !out.contains(where: { $0.subject == .standard }), ConfigStated.matches(meaning.standard, value) == false {
                out.append(ConfigDisagreement(subject: .standard, guide: meaning.standard, engine: ConfigStated.text(value), spot: meaning.spot))
            }
        }
        return out
    }
}
