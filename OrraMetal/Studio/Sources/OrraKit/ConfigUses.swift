import Foundation

// Whether the engine reads a setting is not written down where Studio could look it up. The guides say of some
// that nothing does, and the engine goes on changing after a guide is written. The source can settle it one way:
// a line that takes the setting out of its config struct, outside the loader that put it there, shows that it is
// read. Finding no such line shows nothing, because there are ways to read one that are not followed here.

/// What one source file shows of settings being read.
public struct ConfigUses: Sendable, Equatable, Codable {
    /// The line each member is first read on, counted from one, by config struct and then by the member as
    /// written after the struct's variable: "gjkMaxIterations", "compiler.maxRegisters". Where an object of the
    /// struct is passed on whole it is the object alone, "defaultStick".
    public var reads: [String: [String: Int]] = [:]
    /// The members of config structs that are config structs themselves. The "compiler" of SubstrateMaterialConfig
    /// is a MaterialCompilerConfig, so whatever reads a member of the one reads a setting of the other.
    public var parts: [String: [String: String]] = [:]

    public init(reads: [String: [String: Int]] = [:], parts: [String: [String: String]] = [:]) {
        self.reads = reads
        self.parts = parts
    }

    /// Reads a source file. It follows the names the file itself gives a config struct: a parameter inside its
    /// function, a member inside its class, a variable inside its block. A member that is only written to is not
    /// read, and neither is one inside a function that has the config reader in hand, which is a loader.
    ///
    /// One convention stands behind this: the name of a config struct ends in Config.
    public static func read(_ text: String, forms: ConfigReaderForms) -> ConfigUses {
        ConfigUseReader(source: CxxSource(text), reader: forms.reader).read()
    }

    /// Whether a text can name a config struct at all, told from its bytes alone.
    static func concerns(_ text: Data) -> Bool { text.range(of: Data("Config".utf8)) != nil }
}

/// One source file, being read for where it takes settings out of their structs.
private struct ConfigUseReader {
    /// A name the source gives a config struct, and the tokens among which the name means it.
    struct Declared {
        let type: String
        let reach: Range<Int>
    }

    let source: CxxSource
    let reader: String
    private var aliases: [(name: String, type: String)] = []
    private var declared: [String: [Declared]] = [:]
    private var found = ConfigUses()

    init(source: CxxSource, reader: String) {
        self.source = source
        self.reader = reader
    }

    func read() -> ConfigUses {
        var work = self
        work.findAliases()
        work.findDeclarations()
        if !work.declared.isEmpty { work.findReads() }
        return work.found
    }

    // MARK: Names of config structs

    private static let ending = Array("Config".utf8)

    /// The config struct a token names, by its own name or by one the source gives it. A name that begins small, as
    /// `fromConfig` does, is a function's.
    private func config(_ index: Int) -> String? {
        guard source.tokens.indices.contains(index), source.tokens[index].kind == .word else { return nil }
        let start = Int(source.tokens[index].start), end = Int(source.tokens[index].end)
        if end - start > 6, (65...90).contains(source.bytes[start]), source.bytes[(end - 6)..<end].elementsEqual(ConfigUseReader.ending) { return source.string(index) }
        return aliases.first { source.isWord(index, $0.name) }?.type
    }

    /// `using Profiles = cine::OpticalFiltersAndFilmConfig;`
    private mutating func findAliases() {
        for index in source.tokens.indices where source.isWord(index, "using") && source.isMark(index + 2, "=") {
            guard let name = source.word(index + 1) else { continue }
            var at = source.isMark(index + 3, "::") ? index + 4 : index + 3
            while source.word(at) != nil, source.isMark(at + 1, "::") { at += 2 }
            if let type = config(at), source.isMark(at + 1, ";") { aliases.append((name, type)) }
        }
    }

    private mutating func findDeclarations() {
        for index in source.tokens.indices {
            guard let type = config(index) else { continue }
            // `auto cfg = lab::ProbeConfig::standard()`
            var first = index
            while source.isMark(first - 1, "::"), source.word(first - 2) != nil { first -= 2 }
            if source.isMark(first - 1, "="), let name = source.word(first - 2) { declare(name, type, at: first - 2) }
            // `ProbeConfig::Mode mode` is of a type inside the struct.
            guard !source.isMark(index + 1, "::") else { continue }
            // `const ProbeConfig& cfg`, `ProbeConfig cfg_{};`, `const ProbeConfig& config() const`, `ConfigResult<ProbeConfig> cfg`,
            // `std::array<RingConfig, 4> rings{};`
            let before = source.isWord(first - 1, "const") ? first - 2 : first - 1
            var at = source.afterAngles(before) ?? index + 1
            while source.isWord(at, "const") || ["&", "&&", "*", ">"].contains(where: { source.isMark(at, $0) }) { at += 1 }
            guard let name = source.word(at), [",", ")", ";", "=", "{", "(", "[", ":"].contains(where: { source.isMark(at + 1, $0) }) else { continue }
            declare(name, type, at: at)
        }
    }

    private mutating func declare(_ name: String, _ type: String, at index: Int) {
        declared[name, default: []].append(Declared(type: type, reach: reach(of: index)))
        if let whole = holder(of: index), whole != type { found.parts[whole, default: [:]][name] = type }
    }

    /// The tokens among which a name declared at a token means what is declared there.
    private func reach(of index: Int) -> Range<Int> {
        let count = source.tokens.count
        let open = Int(source.inside[index])
        guard open >= 0 else { return 0..<count }
        guard source.isMark(open, "("), let close = source.close(open) else { return open..<(source.close(open) ?? count) }
        // A parameter: to the end of the function's body, past the members a constructor sets before it.
        var at = close + 1
        while at < count, !source.isMark(at, ";"), !source.isMark(at, ")"), !source.isMark(at, "}"), !source.isMark(at, "]") {
            guard let end = source.close(at) else {
                at += 1
                continue
            }
            if source.isMark(at, "{"), !source.isMark(end + 1, ","), !source.isMark(end + 1, "{") { return open..<end }
            at = end + 1
        }
        return open..<at
    }

    /// The config struct a member is declared in, if it is in one.
    private func holder(of index: Int) -> String? { keyword(of: Int(source.inside[index])).flatMap { config($0 + 1) } }

    /// The word `struct` or `class` that begins the type whose body a brace opens, if it opens one.
    private func keyword(of open: Int) -> Int? {
        guard source.isMark(open, "{") else { return nil }
        // Back over what the type is built on.
        var at = open - 1
        while at >= 0, open - at < 32, source.word(at) != nil || ["::", ":", ",", "<", ">"].contains(where: { source.isMark(at, $0) }) {
            if source.isWord(at, "struct") || source.isWord(at, "class") { return at }
            at -= 1
        }
        return nil
    }

    // MARK: Where they are read

    private mutating func findReads() {
        let loaders = loaders()
        for index in source.tokens.indices where source.tokens[index].kind == .word {
            var at = index + 1
            // A function that gives the struct, or a list of them: `config().`, `rings_[ i ].`
            while source.isMark(at, "(") || source.isMark(at, "["), let close = source.close(at) { at = close + 1 }
            guard isAccess(at), let places = declared[source.string(index)], let type = type(among: places, at: index), !loaders.contains(where: { $0.contains(index) }) else { continue }
            var members: [String] = []
            while isAccess(at), let member = source.word(at + 1) {
                at += 2
                if source.isMark(at, "("), let close = source.close(at) {
                    // `value()`, `size()`: what a call gives is no member.
                    at = close + 1
                } else {
                    members.append(member)
                    while source.isMark(at, "["), let close = source.close(at) { at = close + 1 }
                }
            }
            guard !members.isEmpty, !isWritten(at) else { continue }
            let member = members.joined(separator: ".")
            if found.reads[type]?[member] == nil { found.reads[type, default: [:]][member] = Int(source.tokens[index].line) }
        }
    }

    private func isAccess(_ index: Int) -> Bool { source.isMark(index, ".") || source.isMark(index, "->") }

    private func isWritten(_ index: Int) -> Bool {
        ["=", "+=", "-=", "*=", "/=", "|=", "&=", "++", "--"].contains { source.isMark(index, $0) }
    }

    /// Which struct a name means where it stands: the one declared nearest around it. Outside all of them, as in
    /// a method written below its class, the one it means everywhere else in the file, if that is one.
    private func type(among places: [Declared], at index: Int) -> String? {
        if let near = places.filter({ $0.reach.contains(index) }).min(by: { $0.reach.count < $1.reach.count }) { return near.type }
        // A bare name in the body of another class is that one's own, and what it is was not seen.
        var open = Int(source.inside[index])
        while !isAccess(index - 1), open >= 0 {
            if keyword(of: open) != nil { return nil }
            open = Int(source.inside[open])
        }
        return Set(places.map(\.type)).count == 1 ? places[0].type : nil
    }

    /// The functions that have the config reader in hand, as a parameter or as a variable of their own.
    private func loaders() -> [Range<Int>] {
        source.tokens.indices.compactMap { index in
            guard source.isWord(index, reader) else { return nil }
            return source.isMark(Int(source.inside[index]), "(") ? reach(of: index) : function(around: index)
        }
    }

    /// The body of the outermost function a token is in.
    private func function(around index: Int) -> Range<Int>? {
        var found: Range<Int>?
        var open = Int(source.inside[index])
        while open >= 0 {
            if source.isMark(open, "{"), let close = source.close(open), isFunction(open) { found = open..<close }
            open = Int(source.inside[open])
        }
        return found
    }

    /// Whether a brace opens the body of a function: what stands before it goes back to its parameters.
    private func isFunction(_ open: Int) -> Bool {
        var at = open - 1
        while at >= 0, open - at < 16, !source.isMark(at, ")") {
            let isScope = ["namespace", "struct", "class", "union", "enum"].contains { source.isWord(at, $0) }
            guard !isScope, source.word(at) != nil || ["::", "<", ">", "&", "*", "->"].contains(where: { source.isMark(at, $0) }) else { return false }
            at -= 1
        }
        return source.isMark(at, ")")
    }
}
