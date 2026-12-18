import Foundation

// The engine checks every value of a config file as it loads it. Each config struct has a loader that asks a
// reader for one key at a time and gives the limits the key must keep. These are the words for what such a
// loader says, and the reader's own vocabulary, which is read from the reader's declaration and never listed
// here: a call the engine adds to its reader is understood the day it is added.

/// What sort of value a key holds, as the reader call that reads it says.
public enum ConfigValueKind: String, Sendable, Equatable, Codable {
    case real
    case whole
    case toggle
    case text
    /// Three numbers that are read together.
    case vector
    /// Any number of values, or of objects.
    case list
    /// An object with keys of its own.
    case group
}

/// One limit of a key, as the loader writes it.
public struct ConfigBound: Sendable, Equatable, Codable {
    /// The number, where what is written could be worked out: a literal, sums and shifts of literals, or a
    /// constant the same file or its companion declares. Nil otherwise, and never a guess.
    public let value: Double?
    /// The limit as the source writes it: "128u", "64u << 20", "kFieldBusMaxConfiguredCapacity".
    public let written: String
    /// Whether it is only the largest or smallest number the value's type can hold, which is no limit of the
    /// loader's own.
    public let isTypeLimit: Bool
    /// Whether the loader left the limit out and it is the one the reader's own declaration gives.
    public let isImplied: Bool

    public init(value: Double?, written: String, isTypeLimit: Bool = false, isImplied: Bool = false) {
        self.value = value
        self.written = written
        self.isTypeLimit = isTypeLimit
        self.isImplied = isImplied
    }

    /// The number, when it is a limit and not only where the type ends.
    public var limit: Double? { isTypeLimit ? nil : value }
}

/// One key a loader reads.
public struct ConfigLoaderKey: Sendable, Equatable, Codable {
    /// The keys down to the value: ["follow_spring_arm", "lens", "focal_length_mm"]. A key of each object
    /// of a list has "[]" where the list is. "*" stands for a key the loader works out as it runs, such as
    /// the name of each room.
    public let path: [String]
    public let kind: ConfigValueKind
    /// What each item of a list or each component of a vector is.
    public let items: ConfigValueKind?
    /// The reader call that reads it: "requireUintAtLeast".
    public let call: String
    /// The least and greatest value: of the number, of each component of a vector, of each item of a list.
    public let least: ConfigBound?
    public let most: ConfigBound?
    /// How few and how many items a list may have.
    public let leastCount: ConfigBound?
    public let mostCount: ConfigBound?
    public let powerOfTwo: Bool
    /// The words a text value may be, where the loader compares it with a few.
    public let words: [String]
    /// The member of the config struct the value is read into, as written after the struct's own variable:
    /// "followSpringArm.lens.focalLengthMm". Empty when it is read into something else.
    public let field: String
    /// Counted from one, in the file the loader is in.
    public let line: Int

    /// Whether a place in a config file is this key. A name the loader works out as it runs stands for any,
    /// and so does the number of an item in a list.
    public func matches(_ place: [String]) -> Bool {
        place.count == path.count && zip(path, place).allSatisfy { $0 == $1 || $0 == "*" || ($0 == "[]" && Int($1) != nil) }
    }

    public init(
        path: [String], kind: ConfigValueKind, items: ConfigValueKind? = nil, call: String, least: ConfigBound? = nil, most: ConfigBound? = nil,
        leastCount: ConfigBound? = nil, mostCount: ConfigBound? = nil, powerOfTwo: Bool = false, words: [String] = [], field: String = "", line: Int = 0
    ) {
        self.path = path
        self.kind = kind
        self.items = items
        self.call = call
        self.least = least
        self.most = most
        self.leastCount = leastCount
        self.mostCount = mostCount
        self.powerOfTwo = powerOfTwo
        self.words = words
        self.field = field
        self.line = line
    }

    /// Whether a number here is a whole one, by itself or as one of several.
    public var isWhole: Bool { kind == .whole || items == .whole }

    /// The limits as the source writes them, for showing beside the key: "1u, 128u".
    public var rangeAsWritten: String {
        [least, most].compactMap { $0?.written }.joined(separator: ", ")
    }
}

/// A rule a loader checks beyond one value's own limits, in the sentence it fails with. Most are across
/// fields: "min_arm_length_cm must be <= desired_arm_length_cm".
public struct ConfigLoaderRule: Sendable, Equatable, Codable {
    /// The key the rule is reported against, with the keys down to it. Only the object, where the loader
    /// names no key of it.
    public let path: [String]
    /// What the loader says when the rule is broken, with "…" where it puts in a value as it runs.
    public let sentence: String
    public let line: Int

    public init(path: [String], sentence: String, line: Int) {
        self.path = path
        self.sentence = sentence
        self.line = line
    }

    /// Whether the rule is about a key: it is reported against it, or its sentence names it, beside the key
    /// it is reported against, inside the object it is reported against, or by a dotted path.
    public func names(_ key: [String]) -> Bool {
        if key == path { return true }
        guard let last = key.last else { return false }
        let near = key.dropLast() == path.dropLast() || (key.count > path.count && Array(key.prefix(path.count)) == path)
        let dotted = "." + key.joined(separator: ".")
        return sentence.split { !($0.isLetter || $0.isNumber || $0 == "_" || $0 == ".") }.contains { piece in
            let word = piece.trimmingCharacters(in: CharacterSet(charactersIn: "."))
            return word.contains(".") ? dotted.hasSuffix("." + word) : near && word == last
        }
    }

    /// Whether it refuses a number that is no power of two.
    var saysPowerOfTwo: Bool { sentence.lowercased().replacingOccurrences(of: "-", with: " ").contains("power of two") }

    /// The words it lists, when it is the kind that says which words a text may be: "expected one of: axial, radial".
    var listed: [String] {
        guard let start = sentence.range(of: "one of:") else { return [] }
        let words = sentence[start.upperBound...].split(separator: ",").map { $0.trimmingCharacters(in: CharacterSet(charactersIn: " .'\"")) }
        return words.allSatisfy { !$0.isEmpty && $0.allSatisfy { $0.isLetter || $0.isNumber || $0 == "_" } } ? words : []
    }
}

/// The loader of one config struct.
public struct ConfigLoader: Sendable, Equatable, Codable {
    /// "ParallelSolverConfig", and with its namespaces "engine::physics::rigid::ParallelSolverConfig".
    public let name: String
    public let qualifiedName: String
    public let line: Int
    /// The config file the comment above the struct says it mirrors, as written there. Empty when it names none.
    public let mirrors: String
    public let keys: [ConfigLoaderKey]
    public let rules: [ConfigLoaderRule]

    public init(name: String, qualifiedName: String, line: Int, mirrors: String = "", keys: [ConfigLoaderKey], rules: [ConfigLoaderRule] = []) {
        self.name = name
        self.qualifiedName = qualifiedName
        self.line = line
        self.mirrors = mirrors
        self.keys = keys
        self.rules = rules
    }
}

/// A place where the source says which module path a config struct is loaded under.
public struct ConfigBinding: Sendable, Equatable, Codable {
    /// The struct as written, without a leading `::`: "ParallelSolverConfig", "engine::ai::htn::TraceConfig".
    public let type: String
    /// "Physics/Rigid/ParallelSolver".
    public let module: String
    /// "Engine" or "Game" where the call says which, as `loadEngine<T>` does. Empty where it does not.
    public let layer: String
    public let line: Int

    public init(type: String, module: String, layer: String, line: Int) {
        self.type = type
        self.module = module
        self.layer = layer
        self.line = line
    }
}

/// Something in a loader that could not be read, so that nothing is passed over in silence.
public struct ConfigUnread: Sendable, Equatable, Codable {
    public let line: Int
    public let what: String

    public init(line: Int, what: String) {
        self.line = line
        self.what = what
    }
}

/// Everything one header says about config loading.
public struct ConfigLoaderReading: Sendable, Equatable, Codable {
    public var loaders: [ConfigLoader]
    public var bindings: [ConfigBinding]
    public var unread: [ConfigUnread]
    /// The functions and constants the loaders need that neither text declares, as the source names them:
    /// "TextureStreamPoolConfig::readFields". With the text of the file that declares them, more can be read.
    public var wants: [String]

    public init(loaders: [ConfigLoader] = [], bindings: [ConfigBinding] = [], unread: [ConfigUnread] = [], wants: [String] = []) {
        self.loaders = loaders
        self.bindings = bindings
        self.unread = unread
        self.wants = wants
    }

    public var isEmpty: Bool { loaders.isEmpty && bindings.isEmpty && unread.isEmpty }
}

/// The calls the engine's config reader offers, read from the header that declares it.
///
/// Conventions over that declaration, all of them here: a reading call is a public method whose name begins
/// with `require` and that has a parameter named `key`; a parameter whose name begins with `min` or `max` is a
/// limit, of a count when its name ends in `Len` and of the value otherwise; a parameter passed as `Fn&&` is
/// handed a reader of a nested object; what the call returns says what sort of value it reads; a call whose
/// own failure message says "power of two" needs one. The method with a `key` and a `message` reports a broken
/// rule. The loader is the function the `ConfigSchema` concept requires of a struct. A call whose name begins
/// with `load` and that takes a `modulePath` loads from the config folder of the layer its name ends in.
public struct ConfigReaderForms: Sendable, Equatable {
    /// Where the engine declares its reader.
    public static let home = "OrraMetal/Engine/Core/Config.hpp"

    public enum Role: String, Sendable, Equatable {
        case key
        case least
        case most
        case leastCount
        case mostCount
        case nested
        case message
        case other
    }

    public struct Parameter: Sendable, Equatable {
        public let name: String
        public let role: Role
        /// What the declaration gives when the caller leaves the argument out.
        public let standard: ConfigBound?
        /// The same, when it is a string, as the key of the schema version is.
        public let standardText: String?
    }

    public struct Form: Sendable, Equatable {
        public let name: String
        public let kind: ConfigValueKind
        public let items: ConfigValueKind?
        public let parameters: [Parameter]
        public let powerOfTwo: Bool

        /// Whether the call hands a reader to a function, once for an object or once for each object of a list.
        public var nests: Bool { parameters.contains { $0.role == .nested } }
        public var nestsEach: Bool { nests && parameters.contains { $0.role == .leastCount || $0.role == .mostCount } }

        func index(_ role: Role) -> Int? { parameters.firstIndex { $0.role == role } }
    }

    /// The reader's class, "ConfigReader".
    public let reader: String
    /// The function every config struct must have, "fromConfig", and the type of what it is given, "ConfigObject".
    public let loader: String
    public let object: String
    /// The reader's call that reports a broken rule, "fail", with where its key and its sentence are.
    public let failure: Form?
    public let forms: [String: Form]
    /// The calls that load a struct by its module path, and the layer each looks in: "loadEngine" in "Engine".
    public let loads: [String: String]
    /// Every method the reader has, so that a call to one that is no reading call is known for what it is.
    public let members: Set<String>

    /// Whether the declaration gave what a loader cannot be read without.
    public var isComplete: Bool { !forms.isEmpty && !loader.isEmpty }

    /// Reads the forms from the text of the header that declares the reader.
    public init(declaration text: String, reader: String = "ConfigReader") {
        self.reader = reader
        let source = CxxSource(text)
        let constants = CxxConstants(source)
        let tokens = source.tokens
        var forms: [String: Form] = [:]
        var members = Set<String>()
        var failure: Form?
        var loader = ""
        var object = ""

        // concept ConfigSchema = ... requires( const ConfigObject& obj, ... ) { { T::fromConfig( obj, path ) } ... };
        if let concept = tokens.indices.first(where: { source.isWord($0, "concept") }) {
            var at = concept
            while at + 3 < tokens.count, !source.isMark(at, ";") {
                if source.isWord(at, "requires"), source.isMark(at + 1, "("), object.isEmpty {
                    object = source.arguments(at + 1).first.flatMap { range in range.compactMap { source.word($0) }.first { $0 != "const" } } ?? ""
                }
                if tokens[at].kind == .word, source.isMark(at + 1, "::"), tokens[at + 2].kind == .word, source.isMark(at + 3, "("), loader.isEmpty,
                    source.inside[at] >= 0, source.isMark(Int(source.inside[at]), "{")
                {
                    loader = source.string(at + 2)
                }
                at += 1
            }
        }

        // class ConfigReader { ... }: every method directly in its body.
        var body: Range<Int>?
        // What a class holds is its own until it says otherwise; what a struct holds is anyone's.
        var open = false
        for index in tokens.indices where source.isWord(index, "class") || source.isWord(index, "struct") {
            if source.isWord(index + 1, reader), source.isMark(index + 2, "{"), let close = source.close(index + 2) {
                body = (index + 2)..<close
                open = source.isWord(index, "struct")
                break
            }
        }
        if let body {
            let top = Int32(body.lowerBound)
            var at = body.lowerBound + 1
            while at < body.upperBound {
                if tokens[at].kind == .word, source.inside[at] == top, source.isMark(at + 1, ":") {
                    let access = source.string(at)
                    if access == "public" || access == "private" || access == "protected" { open = access == "public" }
                }
                guard tokens[at].kind == .word, source.inside[at] == top, source.isMark(at + 1, "("), let close = source.close(at + 1) else {
                    at += 1
                    continue
                }
                let name = source.string(at)
                // What follows the brackets: a body, or the end of a declaration.
                var after = close + 1
                while after < body.upperBound, tokens[after].kind == .word { after += 1 }
                let block: Range<Int>? = source.isMark(after, "{") ? source.close(after).map { (after + 1)..<$0 } : nil
                // What stands before the name, back to the member before it, says what the call returns.
                var start = at
                while start - 1 > body.lowerBound, source.inside[start - 1] != top || !(source.isMark(start - 1, ";") || source.isMark(start - 1, "}") || source.isMark(start - 1, ":")) {
                    start -= 1
                }
                let returned = (start..<at).compactMap { source.word($0)?.lowercased() }
                members.insert(name)

                var parameters: [Parameter] = []
                // The type words of what it returns and of what it fills, which say what the items of a list are.
                var types = returned
                for argument in source.arguments(at + 1) {
                    let equals = argument.first { source.isMark($0, "=") && source.inside[$0] == Int32(at + 1) }
                    let declared = argument.lowerBound..<(equals ?? argument.upperBound)
                    guard let last = declared.last, let parameter = source.word(last) else { continue }
                    let lowered = parameter.lowercased()
                    var role = Role.other
                    if lowered == "key" {
                        role = .key
                    } else if lowered == "message" {
                        role = .message
                    } else if declared.contains(where: { source.isMark($0, "&&") }) {
                        role = .nested
                    } else if lowered.hasPrefix("min") {
                        role = lowered.hasSuffix("len") ? .leastCount : .least
                    } else if lowered.hasPrefix("max") {
                        role = lowered.hasSuffix("len") ? .mostCount : .most
                    }
                    var standard: ConfigBound?
                    var standardText: String?
                    if let equals {
                        let given = (equals + 1)..<argument.upperBound
                        standardText = source.literal(given)
                        if standardText == nil, !given.isEmpty {
                            let value = constants.value(given)
                            standard = ConfigBound(value: value?.number, written: source.written(given), isTypeLimit: value?.typeLimit ?? false, isImplied: true)
                        }
                    }
                    parameters.append(Parameter(name: parameter, role: role, standard: standard, standardText: standardText))
                    if role == .other || role == .least { types += declared.dropLast().compactMap { source.word($0)?.lowercased() } }
                }

                let said = block.map { range in range.contains { tokens[$0].kind == .text && source.string($0).lowercased().contains("power of two") } } ?? false
                let kind = ConfigReaderForms.kind(returned: returned, parameters: parameters)
                let nested = parameters.contains { $0.role == .nested }
                let items = kind == .vector ? .real : kind == .list && !nested ? ConfigReaderForms.single(types) : nil
                let form = Form(name: name, kind: kind, items: items, parameters: parameters, powerOfTwo: said)
                if open, name.hasPrefix("require"), form.index(.key) != nil {
                    forms[name] = form
                } else if open, form.index(.key) != nil, form.index(.message) != nil {
                    failure = form
                }
                at = (block?.upperBound ?? close) + 1
            }
        }

        var loads: [String: String] = [:]
        for index in tokens.indices where tokens[index].kind == .word && source.isMark(index + 1, "(") {
            guard let name = source.word(index), name.hasPrefix("load"), name.count > 4,
                source.arguments(index + 1).contains(where: { range in range.last.map { source.isWord($0, "modulePath") } == true })
            else { continue }
            loads[name] = String(name.dropFirst(4))
        }

        self.forms = forms
        self.loads = loads
        self.members = members
        self.failure = failure
        self.loader = loader
        self.object = object
    }

    /// What sort of value a call reads, from the type words of what it returns. A call that returns nothing
    /// reads an object when it hands on a reader, and otherwise fills a list it is given.
    private static func kind(returned: [String], parameters: [Parameter]) -> ConfigValueKind {
        if returned.contains(where: { $0.contains("vector") || $0.contains("array") }) { return .list }
        if returned.contains(where: { $0.contains("vec3") }) { return .vector }
        if let single = single(returned) { return single }
        if parameters.contains(where: { $0.role == .nested }) {
            return parameters.contains { $0.role == .leastCount || $0.role == .mostCount } ? .list : .group
        }
        return .list
    }

    /// The sort of single value some type words name, if they do.
    private static func single(_ types: [String]) -> ConfigValueKind? {
        if types.contains("string") { return .text }
        if types.contains("float") || types.contains("double") { return .real }
        if types.contains(where: { $0.hasSuffix("_t") || $0 == "int" || $0 == "unsigned" || $0 == "long" }) { return .whole }
        return types.contains("bool") ? .toggle : nil
    }
}
