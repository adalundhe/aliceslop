import Foundation

/// What one file gives the atlas, read without looking at any other file. That is what makes it safe to
/// keep from one start to the next: a file's facts change only when the file does. Tying the facts of
/// different files together is the builder's work.
struct AtlasFacts: Equatable, Sendable {
    /// A field, an enum case, a JSON key, a heading or a preset.
    struct Member: Equatable, Sendable {
        var name = ""
        var type = ""
        var value = ""
        var comment = ""
        var line = 0
        var isConstant = false
        var key = ""
        var range = ""
    }

    /// A struct, class, union or enum defined at namespace level or inside another type.
    struct Declaration: Equatable, Sendable {
        var keyword = ""
        var name = ""
        var namespace = ""
        /// The types it is nested in, outermost first, joined by "::".
        var outer = ""
        var line = 0
        /// The first paragraph of the comment above it.
        var comment = ""
        var isTemplate = false
        var isPublic = true
        /// What it derives from, as written, without the words for how and without template arguments.
        var bases: [String] = []
        var members: [Member] = []
        /// `using Name = Type;` inside it: the name, the type as written, the line.
        var aliases: [Member] = []
        /// `receive( const M&, ... )`: the first parameter's type as written, the line.
        var receives: [Member] = []
        /// Methods without parameters that hand out a reference that can be written through: name, type, line.
        var accessors: [Member] = []
        /// Whether it declares `fromConfig` or `loadDefaultConfig`.
        var readsConfig = false
        /// Keys its `fromConfig` reads that are not put straight into one of its fields.
        var looseKeys: [Member] = []
    }

    /// One of the forms the reader understands, with the types written in it.
    struct Use: Equatable, Sendable {
        var form = ""
        var arguments: [String] = []
        var line = 0
        var namespace = ""
        var outer = ""
        /// The first string the call is given, for the forms that take a path.
        var text = ""
    }

    /// A name written at a line, and what it was doing there.
    struct Mention: Equatable, Sendable {
        var name = ""
        var role = ""
        var line = 0
        var namespace = ""
        var outer = ""
        /// How often, where that is counted.
        var weight = 0
    }

    struct Unread: Equatable, Sendable {
        var line = 0
        var what = ""
        var text = ""
    }

    /// A guide's title, or the id of a preset or a catalogue.
    var title = ""
    /// The file's opening comment, or a preset's own summary.
    var summary = ""
    /// Quoted includes: the path as written, the line, and the namespace and type they stand inside.
    var includes: [Mention] = []
    var declarations: [Declaration] = []
    /// `using Name = Type;` and `using a::b::Name;` at namespace level: the qualified name, and the target as its role.
    var aliases: [Mention] = []
    /// `namespace a = b;`: the qualified alias, and the target as its role.
    var namespaceAliases: [Mention] = []
    var uses: [Use] = []
    /// Type names in the heads of functions: the role is "R" returned, "I" taken to read, "O" taken to fill, "V" taken by value.
    /// In a guide: the role is "link", "file", "heading" or "code". In a preset: "module", "category", "domain".
    var mentions: [Mention] = []
    /// `accessor().method(` in a file that names a hooked system: the accessor, and the method as its role.
    var chains: [Mention] = []
    /// User-defined literals: the suffix, and the type the operator gives as its role.
    var literals: [Mention] = []
    /// The words on either side of "Per" in the constants of a file that declares literals.
    var unitWords: [String] = []
    /// The first line that names each hooked system the reader was told to watch for.
    var hookLines: [Mention] = []
    /// A guide's headings, a config file's keys, a catalogue's presets.
    var members: [Member] = []
    var unread: [Unread] = []
    /// How many type definitions were read, with the ones that are not kept.
    var read = 0
}

// MARK: - The cache's bytes

/// Writes facts as bytes: numbers as variable-length integers, text as a length and UTF-8.
struct AtlasArchive {
    private(set) var bytes: [UInt8] = []

    mutating func put(_ value: Int) {
        var rest = UInt64(bitPattern: Int64(value << 1 ^ value >> 63))
        while rest >= 0x80 {
            bytes.append(UInt8(rest & 0x7f) | 0x80)
            rest >>= 7
        }
        bytes.append(UInt8(rest))
    }

    mutating func put(_ value: Bool) { bytes.append(value ? 1 : 0) }

    mutating func put(_ value: String) {
        put(value.utf8.count)
        bytes.append(contentsOf: value.utf8)
    }

    mutating func put<Item>(_ items: [Item], _ each: (inout AtlasArchive, Item) -> Void) {
        put(items.count)
        for item in items { each(&self, item) }
    }
}

/// Reads what `AtlasArchive` wrote. Anything that does not fit marks the whole read as failed, and the
/// caller then throws the cache away: a damaged cache must never become facts.
struct AtlasUnarchive {
    let bytes: [UInt8]
    private(set) var at = 0
    private(set) var failed = false

    init(_ bytes: [UInt8]) { self.bytes = bytes }

    var atEnd: Bool { at >= bytes.count }

    mutating func int() -> Int {
        var value: UInt64 = 0
        var shift: UInt64 = 0
        while at < bytes.count, shift < 64 {
            let byte = bytes[at]
            at += 1
            value |= UInt64(byte & 0x7f) << shift
            if byte < 0x80 { return Int(Int64(bitPattern: value >> 1) ^ -Int64(bitPattern: value & 1)) }
            shift += 7
        }
        failed = true
        return 0
    }

    mutating func bool() -> Bool {
        guard at < bytes.count else {
            failed = true
            return false
        }
        at += 1
        return bytes[at - 1] != 0
    }

    mutating func string() -> String {
        let count = int()
        guard !failed, count >= 0, count <= bytes.count - at else {
            failed = true
            return ""
        }
        at += count
        return String(decoding: bytes[(at - count)..<at], as: UTF8.self)
    }

    mutating func list<Item>(_ each: (inout AtlasUnarchive) -> Item) -> [Item] {
        let count = int()
        // Every item takes at least one byte, so a count beyond what is left is damage.
        guard !failed, count >= 0, count <= bytes.count - at else {
            failed = true
            return []
        }
        var out: [Item] = []
        out.reserveCapacity(count)
        for _ in 0..<count where !failed { out.append(each(&self)) }
        return out
    }
}

extension AtlasFacts {
    func write(to archive: inout AtlasArchive) {
        archive.put(title)
        archive.put(summary)
        archive.put(includes, AtlasFacts.put)
        archive.put(declarations) { archive, item in
            archive.put(item.keyword)
            archive.put(item.name)
            archive.put(item.namespace)
            archive.put(item.outer)
            archive.put(item.line)
            archive.put(item.comment)
            archive.put(item.isTemplate)
            archive.put(item.isPublic)
            archive.put(item.bases) { $0.put($1) }
            archive.put(item.members, AtlasFacts.put)
            archive.put(item.aliases, AtlasFacts.put)
            archive.put(item.receives, AtlasFacts.put)
            archive.put(item.accessors, AtlasFacts.put)
            archive.put(item.readsConfig)
            archive.put(item.looseKeys, AtlasFacts.put)
        }
        archive.put(aliases, AtlasFacts.put)
        archive.put(namespaceAliases, AtlasFacts.put)
        archive.put(uses) { archive, item in
            archive.put(item.form)
            archive.put(item.arguments) { $0.put($1) }
            archive.put(item.line)
            archive.put(item.namespace)
            archive.put(item.outer)
            archive.put(item.text)
        }
        archive.put(mentions, AtlasFacts.put)
        archive.put(chains, AtlasFacts.put)
        archive.put(literals, AtlasFacts.put)
        archive.put(unitWords) { $0.put($1) }
        archive.put(hookLines, AtlasFacts.put)
        archive.put(members, AtlasFacts.put)
        archive.put(unread) { archive, item in
            archive.put(item.line)
            archive.put(item.what)
            archive.put(item.text)
        }
        archive.put(read)
    }

    init(from archive: inout AtlasUnarchive) {
        title = archive.string()
        summary = archive.string()
        includes = archive.list(AtlasFacts.mention)
        declarations = archive.list { archive in
            var item = Declaration()
            item.keyword = archive.string()
            item.name = archive.string()
            item.namespace = archive.string()
            item.outer = archive.string()
            item.line = archive.int()
            item.comment = archive.string()
            item.isTemplate = archive.bool()
            item.isPublic = archive.bool()
            item.bases = archive.list { $0.string() }
            item.members = archive.list(AtlasFacts.member)
            item.aliases = archive.list(AtlasFacts.member)
            item.receives = archive.list(AtlasFacts.member)
            item.accessors = archive.list(AtlasFacts.member)
            item.readsConfig = archive.bool()
            item.looseKeys = archive.list(AtlasFacts.member)
            return item
        }
        aliases = archive.list(AtlasFacts.mention)
        namespaceAliases = archive.list(AtlasFacts.mention)
        uses = archive.list { archive in
            var item = Use()
            item.form = archive.string()
            item.arguments = archive.list { $0.string() }
            item.line = archive.int()
            item.namespace = archive.string()
            item.outer = archive.string()
            item.text = archive.string()
            return item
        }
        mentions = archive.list(AtlasFacts.mention)
        chains = archive.list(AtlasFacts.mention)
        literals = archive.list(AtlasFacts.mention)
        unitWords = archive.list { $0.string() }
        hookLines = archive.list(AtlasFacts.mention)
        members = archive.list(AtlasFacts.member)
        unread = archive.list { archive in
            Unread(line: archive.int(), what: archive.string(), text: archive.string())
        }
        read = archive.int()
    }

    private static func put(_ archive: inout AtlasArchive, _ item: Member) {
        archive.put(item.name)
        archive.put(item.type)
        archive.put(item.value)
        archive.put(item.comment)
        archive.put(item.line)
        archive.put(item.isConstant)
        archive.put(item.key)
        archive.put(item.range)
    }

    private static func member(_ archive: inout AtlasUnarchive) -> Member {
        Member(
            name: archive.string(), type: archive.string(), value: archive.string(), comment: archive.string(), line: archive.int(),
            isConstant: archive.bool(), key: archive.string(), range: archive.string())
    }

    private static func put(_ archive: inout AtlasArchive, _ item: Mention) {
        archive.put(item.name)
        archive.put(item.role)
        archive.put(item.line)
        archive.put(item.namespace)
        archive.put(item.outer)
        archive.put(item.weight)
    }

    private static func mention(_ archive: inout AtlasUnarchive) -> Mention {
        Mention(name: archive.string(), role: archive.string(), line: archive.int(), namespace: archive.string(), outer: archive.string(), weight: archive.int())
    }
}

// MARK: - What is written beside the sources

/// The readers for the files that are not C++: guides, config files, presets, and the head of a test.
enum AtlasPages {
    /// A guide: its title and headings as the Guides catalog reads them, and the names it puts in code
    /// type or gives as a header file. A header may be named anywhere; a type only outside listings.
    static func guide(path: String, bytes: [UInt8]) -> AtlasFacts {
        var facts = AtlasFacts()
        let guide = GuideCatalog.guide(path: path, text: String(decoding: bytes, as: UTF8.self))
        facts.title = guide.title
        facts.members = guide.headings.map { AtlasFacts.Member(name: $0.text, type: "h\($0.level)", line: $0.line + 1) }
        var seen = Set<String>()
        func note(_ name: String, _ role: String, _ line: Int) {
            if seen.insert(role + "|" + name).inserted { facts.mentions.append(AtlasFacts.Mention(name: name, role: role, line: line)) }
        }
        var line = 0
        var start = 0
        var fence: [UInt8]?
        while start <= bytes.count {
            var end = start
            while end < bytes.count, bytes[end] != 0x0a { end += 1 }
            line += 1
            var first = start
            while first < end, bytes[first] == 0x20 { first += 1 }
            let marked = end - first >= 3 && (bytes[first] == 0x60 || bytes[first] == 0x7e) && bytes[first + 1] == bytes[first] && bytes[first + 2] == bytes[first]
            var listing = fence != nil
            if let open = fence {
                if marked, bytes[first] == open[0] { fence = nil }
            } else if marked {
                fence = [bytes[first]]
                listing = true
            }
            headerNames(in: bytes, start, end, guide: path, line: line, note: note)
            if !listing {
                let heading = start < end && bytes[start] == 0x23
                codeNames(in: bytes, start, end, role: heading ? "heading" : "code", line: line, note: note)
            }
            start = end + 1
        }
        return facts
    }

    private static func isNameByte(_ byte: UInt8) -> Bool {
        (byte >= 0x30 && byte <= 0x39) || (byte >= 0x41 && byte <= 0x5a) || (byte >= 0x61 && byte <= 0x7a) || byte == 0x5f
    }

    /// Words that end in ".hpp" or ".h", with the path before them. One that is the target of a link is
    /// resolved from the guide's own folder, so it is a path from the repository's root.
    private static func headerNames(in bytes: [UInt8], _ start: Int, _ end: Int, guide: String, line: Int, note: (String, String, Int) -> Void) {
        var at = start
        while at + 1 < end {
            guard bytes[at] == 0x2e, bytes[at + 1] == 0x68 else {
                at += 1
                continue
            }
            var stop = at + 2
            if stop + 1 < end, bytes[stop] == 0x70, bytes[stop + 1] == 0x70 { stop += 2 }
            guard stop == end || !isNameByte(bytes[stop]) else {
                at += 1
                continue
            }
            var first = at
            while first > start, isNameByte(bytes[first - 1]) || bytes[first - 1] == 0x2f || bytes[first - 1] == 0x2e || bytes[first - 1] == 0x2d { first -= 1 }
            if first < at {
                let written = String(decoding: bytes[first..<stop], as: UTF8.self)
                let linked = first >= start + 2 && bytes[first - 1] == 0x28 && bytes[first - 2] == 0x5d
                note(linked ? GuideCatalog.resolve(written, from: guide) : written, linked ? "link" : "file", line)
            }
            at = stop
        }
    }

    /// The names in code type on a line that begin with a capital. A span with a slash is a path, not a name.
    private static func codeNames(in bytes: [UInt8], _ start: Int, _ end: Int, role: String, line: Int, note: (String, String, Int) -> Void) {
        var at = start
        while at < end {
            guard bytes[at] == 0x60 else {
                at += 1
                continue
            }
            var close = at + 1
            while close < end, bytes[close] != 0x60 { close += 1 }
            guard close < end else { return }
            if !bytes[(at + 1)..<close].contains(0x2f) {
                var word = at + 1
                while word < close {
                    guard isNameByte(bytes[word]) else {
                        word += 1
                        continue
                    }
                    var stop = word
                    while stop < close, isNameByte(bytes[stop]) { stop += 1 }
                    if bytes[word] >= 0x41, bytes[word] <= 0x5a, stop - word >= 3 {
                        note(String(decoding: bytes[word..<stop], as: UTF8.self), role, line)
                    }
                    word = stop
                }
            }
            at = close + 1
        }
    }

    /// A config file: every leaf, named by its path of keys with dots, with its value as written.
    static func configFile(bytes: [UInt8]) -> AtlasFacts {
        var facts = AtlasFacts()
        guard let document = try? JSON.parse(bytes), document.objectValue != nil else {
            facts.unread.append(AtlasFacts.Unread(line: 1, what: "file", text: "not a JSON object"))
            return facts
        }
        var from = 0
        func walk(_ value: JSON, _ path: String) {
            if let object = value.objectValue, !object.isEmpty {
                for member in object.members {
                    // Keys come in the order they are written, so each is looked for after the one before.
                    if let found = Atlas.find(Array("\"\(member.key)\"".utf8), in: bytes, from: from) { from = found }
                    let line = lineNumber(bytes, at: from)
                    if member.value.objectValue?.isEmpty == false {
                        walk(member.value, path.isEmpty ? member.key : path + "." + member.key)
                    } else {
                        facts.members.append(AtlasFacts.Member(
                            name: path.isEmpty ? member.key : path + "." + member.key, type: kind(of: member.value),
                            value: shortened(member.value.serialized()), line: line))
                    }
                }
            }
        }
        walk(document, "")
        return facts
    }

    private static func kind(of value: JSON) -> String {
        switch value {
        case .null: return "null"
        case .bool: return "bool"
        case .int: return "integer"
        case .number: return "number"
        case .string: return "string"
        case .array: return "array"
        case .object: return "object"
        }
    }

    private static func shortened(_ text: String) -> String {
        text.count > 120 ? String(text.prefix(120)) + "…" : text
    }

    private static func lineNumber(_ bytes: [UInt8], at offset: Int) -> Int {
        var line = 1
        for byte in bytes[..<min(offset, bytes.count)] where byte == 0x0a { line += 1 }
        return line
    }

    /// The config module a preset names, as a path under the Config folder: the same paths the engine's
    /// own preset tooling accepts.
    static func module(_ written: String) -> String {
        var path = written.replacingOccurrences(of: "\\", with: "/")
        for lead in ["OrraMetal/Engine/Config/", "Engine/Config/", "Engine/"] where path.hasPrefix(lead) {
            path = String(path.dropFirst(lead.count))
            break
        }
        return path
    }

    /// A preset folder's manifest: its id, what it says of itself, and the config modules it lists.
    static func presetManifest(bytes: [UInt8]) -> AtlasFacts {
        var facts = AtlasFacts()
        guard let document = try? JSON.parse(bytes), document.objectValue != nil else {
            facts.unread.append(AtlasFacts.Unread(line: 1, what: "file", text: "not a JSON object"))
            return facts
        }
        facts.title = document["id"].stringValue ?? ""
        facts.summary = [document["title"].stringValue, document["summary"].stringValue].compactMap { $0 }.filter { !$0.isEmpty }.joined(separator: ". ")
        for module in document["overridden_modules"].arrayValue ?? [] {
            if let name = module.stringValue { facts.mentions.append(AtlasFacts.Mention(name: AtlasPages.module(name), role: "module", line: 1, weight: 1)) }
        }
        for field in ["category", "domain"] {
            if let value = document[field].stringValue { facts.mentions.append(AtlasFacts.Mention(name: value, role: field, line: 1)) }
        }
        return facts
    }

    /// A catalogue of presets: each preset as a member, and each config module with how many presets override it.
    static func presetCatalog(bytes: [UInt8]) -> AtlasFacts {
        var facts = AtlasFacts()
        guard let document = try? JSON.parse(bytes), let presets = document["presets"].arrayValue else {
            facts.unread.append(AtlasFacts.Unread(line: 1, what: "file", text: "no list of presets"))
            return facts
        }
        facts.title = document["catalog_id"].stringValue ?? ""
        for field in ["category", "domain"] {
            if let value = document[field].stringValue { facts.mentions.append(AtlasFacts.Mention(name: value, role: field, line: 1)) }
        }
        var order: [String] = []
        var counts: [String: Int] = [:]
        for preset in presets {
            guard let id = preset["id"].stringValue else { continue }
            let said = [preset["title"].stringValue, preset["summary"].stringValue].compactMap { $0 }.filter { !$0.isEmpty }.joined(separator: ". ")
            facts.members.append(AtlasFacts.Member(name: id, type: preset["category"].stringValue ?? "", comment: said, line: 1))
            for key in preset["overrides"].objectValue?.keys ?? [] {
                let module = AtlasPages.module(key)
                if counts[module] == nil { order.append(module) }
                counts[module, default: 0] += 1
            }
        }
        for module in order {
            let found = Atlas.find(Array(module.utf8), in: bytes, from: 0)
            facts.mentions.append(AtlasFacts.Mention(name: module, role: "module", line: found.map { lineNumber(bytes, at: $0) } ?? 1, weight: counts[module] ?? 0))
        }
        return facts
    }

    /// A test program: what it says it is, and the headers it includes.
    static func test(bytes: [UInt8]) -> AtlasFacts {
        var facts = AtlasFacts()
        facts.summary = SystemsCatalog.purpose(of: String(decoding: bytes.prefix(16_384), as: UTF8.self))
        let marker = Array("#include \"".utf8)
        var line = 0
        var start = 0
        while start < bytes.count {
            var end = start
            while end < bytes.count, bytes[end] != 0x0a { end += 1 }
            line += 1
            var first = start
            while first < end, bytes[first] == 0x20 || bytes[first] == 0x09 { first += 1 }
            if end - first > marker.count, bytes[first] == 0x23, Array(bytes[first..<(first + marker.count)]) == marker {
                var close = first + marker.count
                while close < end, bytes[close] != 0x22 { close += 1 }
                facts.includes.append(AtlasFacts.Mention(name: String(decoding: bytes[(first + marker.count)..<close], as: UTF8.self), line: line))
            }
            start = end + 1
        }
        return facts
    }
}
