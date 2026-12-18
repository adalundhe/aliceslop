import Foundation

// The engine's guides say what a config key means, in tables whose rows begin with the key, and in their
// audits which keys change nothing. Both are read here from a guide's text alone. Which config file a row
// is about is not decided here: the row keeps the names written around it, nearest first, and whoever knows
// the config files settles it.

/// A range as a guide states it.
public struct GuideRange: Sendable, Equatable, Codable {
    /// The words of the guide: "[1, 65535]", "power of 2 >= 2".
    public let written: String
    public let least: Double?
    public let most: Double?
    /// Whether the limit itself is left out, as in "> 0" or "(0, 1]".
    public let aboveLeast: Bool
    public let belowMost: Bool
    /// Whether it gives a limit in words that are no number, such as "[0, peer_count - 1]".
    public let isPartial: Bool

    public init(written: String, least: Double? = nil, most: Double? = nil, aboveLeast: Bool = false, belowMost: Bool = false, isPartial: Bool = false) {
        self.written = written
        self.least = least
        self.most = most
        self.aboveLeast = aboveLeast
        self.belowMost = belowMost
        self.isPartial = isPartial
    }
}

/// One key as one row of a guide's table states it.
public struct GuideKey: Sendable, Equatable, Codable {
    /// As the row writes it, with dots for the objects it is in: "rollback.tick_rate_hz".
    public let key: String
    /// The default the row states, empty when it states none.
    public let standard: String
    public let range: GuideRange?
}

/// One row: the keys it names and the one sentence it gives them.
public struct GuideKeyRow: Sendable, Equatable, Codable {
    public let keys: [GuideKey]
    /// Empty where the table has no column that explains.
    public let sentence: String
    /// Counted from zero, as headings are.
    public let line: Int
}

/// A table that documents keys.
public struct GuideKeyTable: Sendable, Equatable, Codable {
    public let heading: String
    /// The names around the table that may be a config file, its struct or its header, in groups: in the
    /// table's own header, just above it, in its heading, earlier in its section, and so outward.
    public let names: [[String]]
    public let rows: [GuideKeyRow]
}

/// What a guide says of keys the engine does not use as they are set.
public struct GuideKeyAudit: Sendable, Equatable, Codable {
    public enum Kind: String, Sendable, Codable {
        /// Nothing reads it: it is parsed and then unused, not wired, or a fixed value is used in its place.
        case unused
        /// Some code passes it over.
        case ignored
        /// It is used only within limits of the code's own: floored, clamped, capped.
        case clamped
        /// Something else is used in its place when it is there.
        case overridden
    }

    public let kind: Kind
    /// As the guide names them: a key, or the member of the config struct it is read into. None at all when
    /// the guide says it of a config as a whole.
    public let keys: [String]
    /// The guide's own words.
    public let words: String
    public let heading: String
    public let names: [[String]]
    public let line: Int
}

/// Everything one guide says about config keys.
public struct GuideKeyReading: Sendable, Equatable, Codable {
    public let title: String
    public let tables: [GuideKeyTable]
    public let audits: [GuideKeyAudit]
    /// Every name in the guide that may be a config file, its struct or its header: the last resort for a row
    /// that nothing nearer ties to a file.
    public let names: [String]
}

public enum GuideKeys {
    /// Reads a guide.
    public static func read(_ text: String, title: String = "") -> GuideKeyReading {
        var reader = GuideKeyReader(text: text, title: title)
        return reader.read()
    }
}

// MARK: - Sections and the names in them

/// Walks a guide from top to bottom, keeping the headings it is under and the names said there.
private struct GuideKeyReader {
    /// A heading with what has been said under it so far.
    struct Section {
        let level: Int
        let text: String
        let names: [String]
        let isAudit: Bool
        /// The names in the lines under it, each with its line.
        var said: [(line: Int, names: [String])] = []
    }

    let title: String
    let lines: [Substring]
    var sections: [Section] = []
    var tables: [GuideKeyTable] = []
    var audits: [GuideKeyAudit] = []
    var all: [String] = []
    var seen = Set<String>()
    /// The line the last heading or table ended on: what is under it and above the next table is "just above".
    var boundary = -1

    init(text: String, title: String) {
        lines = text.split(separator: "\n", omittingEmptySubsequences: false)
        self.title = title
    }

    mutating func read() -> GuideKeyReading {
        var fence: Substring?
        var index = 0
        // The items of the list being read, by how far in each starts, with the names each gives what is under it.
        var items: [(indent: Int, names: [String], audit: Bool)] = []
        while index < lines.count {
            let line = lines[index]
            let start = line.drop { $0 == " " || $0 == "\t" }
            if let open = fence {
                if start.hasPrefix(open) { fence = nil }
                index += 1
                continue
            }
            if start.hasPrefix("```") || start.hasPrefix("~~~") {
                fence = start.prefix(3)
                index += 1
                continue
            }
            if line.hasPrefix("#") {
                let level = line.prefix { $0 == "#" }.count
                if level <= 6, line.dropFirst(level).hasPrefix(" ") {
                    open(level: level, heading: line.dropFirst(level), at: index)
                    items = []
                    index += 1
                    continue
                }
            }
            if start.hasPrefix("|"), index + 1 < lines.count, GuideKeyReader.separates(lines[index + 1]) {
                index = table(at: index)
                items = []
                continue
            }
            if !start.isEmpty {
                let indent = line.count - start.count
                items.removeAll { $0.indent >= indent }
                let names = GuideMentions.scan(start)
                let quoted = start.drop { $0 == ">" || $0 == " " }
                let audit = sections.contains(where: \.isAudit) || items.contains(where: \.audit) || GuideKeyReader.isAudit(quoted.prefix(160))
                note(names, at: index)
                statement(String(quoted), under: items.reversed().map(\.names), names: names, audit: audit, at: index)
                items.append((indent, names, audit))
            }
            index += 1
        }
        return GuideKeyReading(title: title, tables: tables, audits: audits, names: all)
    }

    private mutating func open(level: Int, heading: Substring, at line: Int) {
        sections.removeAll { $0.level >= level }
        let names = GuideMentions.scan(heading, heading: true)
        sections.append(Section(level: level, text: GuideCatalog.plain(String(heading)), names: names, isAudit: GuideKeyReader.isAudit(heading)))
        keep(names)
        boundary = line
    }

    private mutating func note(_ names: [String], at line: Int) {
        guard !names.isEmpty else { return }
        keep(names)
        if !sections.isEmpty { sections[sections.count - 1].said.append((line, names)) }
    }

    private mutating func keep(_ names: [String]) {
        for name in names where seen.insert(name).inserted { all.append(name) }
    }

    /// The names around a place, nearest first: just above it, its heading, earlier under that heading, and
    /// then the same of each heading above.
    private func around() -> [[String]] {
        var groups: [[String]] = []
        for (depth, section) in sections.reversed().enumerated() {
            let near = depth == 0 ? section.said.filter { $0.line > boundary } : []
            let far = depth == 0 ? section.said.filter { $0.line <= boundary } : section.said
            groups.append(GuideKeyReader.nearest(near))
            groups.append(section.names)
            groups.append(GuideKeyReader.nearest(far))
        }
        return groups
    }

    /// The names said in some lines, the last line first, each once. A long section says a great many, and
    /// those far off seldom decide anything.
    private static func nearest(_ said: [(line: Int, names: [String])]) -> [String] {
        var out: [String] = []
        for entry in said.reversed() {
            for name in entry.names where !out.contains(name) { out.append(name) }
            if out.count >= 24 { break }
        }
        return out
    }

    /// Whether a heading or the opening of a note says that what follows sets the code against its config.
    private static func isAudit(_ text: Substring) -> Bool {
        let lowered = text.lowercased()
        return ["audit", "discrepanc", "nuance", "finding", "mismatch", "caveat", "wiring gap", "vs-config", "vs config"].contains { lowered.contains($0) }
    }

    // MARK: Tables

    /// The row of dashes under a table's header.
    private static func separates(_ line: Substring) -> Bool {
        line.contains("-") && line.contains("|") && line.allSatisfy { "|:- \t".contains($0) }
    }

    /// Reads the table whose header is at a line and gives the line after it.
    private mutating func table(at start: Int) -> Int {
        let header = GuideText.cells(lines[start])
        var end = start + 2
        while end < lines.count, lines[end].drop(while: { $0 == " " || $0 == "\t" }).hasPrefix("|") { end += 1 }
        let names = header.flatMap { GuideMentions.scan(Substring($0)) }
        keep(names)
        let groups = ([names] + around()).filter { !$0.isEmpty }
        let heading = sections.last?.text ?? title
        let columns = GuideColumns(header)
        let audit = sections.contains(where: \.isAudit)
        var rows: [GuideKeyRow] = []
        for at in (start + 2)..<max(end, start + 2) {
            let cells = GuideText.cells(lines[at])
            guard let first = cells.first else { continue }
            let keys = columns.documentsKeys ? GuideText.keys(in: first) : []
            if !keys.isEmpty {
                let row = GuideKeyRow(keys: columns.read(keys, cells), sentence: columns.sentence(cells), line: at)
                if !row.sentence.isEmpty || row.keys.contains(where: { !$0.standard.isEmpty || $0.range != nil }) { rows.append(row) }
                if let found = GuideAudits.row(keys: keys, notes: columns.notes(cells)) {
                    audits.append(GuideKeyAudit(kind: found.kind, keys: keys, words: found.words, heading: heading, names: groups, line: at))
                }
                continue
            }
            let listed = columns.lists.filter { $0 < cells.count }.flatMap { GuideText.inline(cells[$0]) }
            if !listed.isEmpty {
                rows.append(GuideKeyRow(keys: listed, sentence: "", line: at))
                continue
            }
            let own = cells.flatMap { GuideMentions.scan(Substring($0)) }
            keep(own)
            statement(cells.joined(separator: " | "), under: [], names: own, audit: audit, at: at)
        }
        if !rows.isEmpty { tables.append(GuideKeyTable(heading: heading, names: groups, rows: rows)) }
        boundary = end - 1
        return end
    }

    /// Looks through one line of prose, one item or one row for what it says is not used.
    private mutating func statement(_ text: String, under parents: [[String]], names: [String], audit: Bool, at line: Int) {
        // The mark or the number an item of a list begins with is none of its words.
        let mark = text.prefix { $0.isNumber || "-*+.".contains($0) }
        let found = GuideAudits.read(text.dropFirst(mark.count).hasPrefix(" ") ? String(text.dropFirst(mark.count)) : text, audit: audit)
        guard !found.isEmpty else { return }
        let groups = ([names] + parents + around()).filter { !$0.isEmpty }
        for each in found {
            audits.append(GuideKeyAudit(kind: each.kind, keys: each.keys, words: each.words, heading: sections.last?.text ?? title, names: groups, line: line))
        }
    }
}

// MARK: - Names

/// Picks out of a guide's text the words that may name a config: a config file, a struct whose name ends in
/// Config, a header, a module's path, and in code type, in bold or in a heading any capitalised identifier,
/// since a module is called by its own name there.
enum GuideMentions {
    static func scan(_ text: Substring, heading: Bool = false) -> [String] {
        guard heading || text.contains("`") || text.contains("**") || text.contains("onfig") else { return [] }
        var out: [String] = []
        func add(_ name: String) {
            if !out.contains(name) { out.append(name) }
        }
        for (index, part) in text.split(separator: "`", omittingEmptySubsequences: false).enumerated() {
            let code = index % 2 == 1
            var strong = false
            for (at, piece) in (code ? [part] : part.split(separator: "**", omittingEmptySubsequences: false)).enumerated() {
                strong = at % 2 == 1
                for run in piece.split(whereSeparator: { !($0.isLetter || $0.isNumber || "_./:{},-".contains($0)) }) { name(in: run, loose: code || strong || heading, add) }
            }
        }
        return out
    }

    private static func name(in run: Substring, loose: Bool, _ add: (String) -> Void) {
        if let found = run.range(of: "_config.json") {
            add(String(run[..<found.upperBound].drop { "./:,-{}".contains($0) }))
            return
        }
        for suffix in [".hpp", ".metal", ".mm", ".h"] {
            if let found = run.range(of: suffix), found.upperBound == run.endIndex || !(run[found.upperBound].isLetter || run[found.upperBound].isNumber) {
                if let file = run[..<found.upperBound].split(separator: "/").last { add(String(file)) }
                return
            }
        }
        let parts = run.split(whereSeparator: { ":.,{}-".contains($0) })
        for part in parts where part.hasSuffix("Config") && part.count > 6 && part.first?.isUppercase == true { add(String(part)) }
        guard loose else { return }
        if run.contains("/"), run.split(separator: "/").allSatisfy({ $0.first?.isUppercase == true && $0.allSatisfy { $0.isLetter || $0.isNumber || $0 == "_" } }), run.split(separator: "/").count > 1 {
            add(String(run))
        } else if let first = parts.first, first.count > 3, first.first?.isUppercase == true, !first.contains("/"), first.contains(where: \.isLowercase) {
            add(String(first))
        }
    }
}

// MARK: - A table's columns

/// What each column of a key table holds, told from its header: "Default", "Valid Range", "C++ Field",
/// "Purpose".
private struct GuideColumns {
    private let header: [String]
    private var standard: Int?
    private var range: Int?
    private var says: Int?

    /// What a guide calls the column that explains.
    private static let explaining = [
        "meaning", "purpose", "description", "note", "role", "effect", "semantic", "behavior", "behaviour", "consumer", "guidance", "usage", "status", "invariant", "remark",
    ]
    /// The words a column of defaults is headed with. A table that sets several ways of tuning side by side
    /// heads one of them "Default Open World", and its figures are not the file's.
    private static let defaulting: Set<Substring> = ["default", "defaults", "json", "disk", "shipped", "live", "value", "struct", "c", "base", "header", "engine", "file"]

    init(_ cells: [String]) {
        header = cells.map { cell in cell.split(separator: "`", omittingEmptySubsequences: false).enumerated().filter { $0.offset % 2 == 0 }.map(\.element).joined(separator: " ").lowercased() }
        let standards = header.indices.filter { $0 > 0 && header[$0].contains("default") }
        // A table may give both what the file ships with and what the struct starts with. The file's is the default.
        standard = (standards.filter { at in ["json", "disk", "shipped", "live"].contains { header[at].contains($0) } }
            + standards.filter { at in !["struct", "c++"].contains { header[at].contains($0) } })
            .first { at in header[at].split { !$0.isLetter }.allSatisfy { GuideColumns.defaulting.contains($0) } }
        let limits = header.indices.filter { at in at > 0 && !standards.contains(at) && ["range", "bound", "constraint", "valid", "allowed"].contains { header[at].contains($0) } }
        range = limits.first { header[$0].contains("range") } ?? limits.first { header[$0].contains("bound") } ?? limits.first
        says = header.indices.last { at in at > 0 && at != range && !standards.contains(at) && GuideColumns.explaining.contains { header[at].contains($0) } }
    }

    /// A table documents keys when its first column says it holds keys, or when it holds fields or settings
    /// and another column gives their defaults or their range.
    var documentsKeys: Bool {
        guard let first = header.first else { return false }
        if ["key", "json", "knob"].contains(where: { first.contains($0) }) { return true }
        return (standard != nil || range != nil) && ["field", "param", "path", "setting", "name"].contains { first.contains($0) }
    }

    /// The columns, after the first, whose cells each list several keys.
    var lists: [Int] { header.indices.filter { $0 > 0 && header[$0].contains("key") } }

    func read(_ keys: [String], _ cells: [String]) -> [GuideKey] {
        let standards = shared(standard, cells, among: keys.count)
        let ranges = shared(range, cells, among: keys.count)
        return keys.indices.map { at in
            GuideKey(key: keys[at], standard: GuideText.stated(standards[at]), range: GuideText.range(ranges[at]))
        }
    }

    func sentence(_ cells: [String]) -> String {
        guard let says, says < cells.count else { return "" }
        let text = GuideText.plain(cells[says])
        return text.contains { $0.isLetter } ? text : ""
    }

    /// The cells that may carry a remark on the row's own key.
    func notes(_ cells: [String]) -> [String] {
        [says, range].compactMap { $0 }.filter { $0 < cells.count }.map { cells[$0] }
    }

    /// One cell's statement for each key of a row: the cell may give one for each, with strokes or commas
    /// between, or one plain statement for all of them. Where it does neither, what it says cannot be told
    /// apart, and it states nothing of any one key.
    private func shared(_ column: Int?, _ cells: [String], among count: Int) -> [String] {
        guard let column, column < cells.count else { return Array(repeating: "", count: count) }
        let cell = cells[column]
        guard count > 1 else { return [cell] }
        for parts in [GuideText.strokes(cell), GuideText.commas(cell)] where parts.count == count { return parts }
        return Array(repeating: GuideText.isPlain(cell) ? cell : "", count: count)
    }
}
