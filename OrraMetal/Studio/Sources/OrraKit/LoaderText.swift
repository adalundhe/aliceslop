import Foundation

/// One header and what stands beside it, being read for loaders.
final class LoaderText {
    /// A namespace or a struct, from its opening brace to its closing one.
    struct Scope {
        let keyword: Int
        let open: Int
        let close: Int
        let name: String
        let isType: Bool
    }

    /// Something a reader can be handed to: a function, or a lambda.
    struct Callable {
        var name: String
        /// The token of its name. Minus one for a lambda.
        var nameIndex: Int
        var parameters: [String]
        /// Which of its parameters are readers.
        var readers: [Int]
        var body: Range<Int>
        var isLambda: Bool
    }

    /// What names mean while one body is read.
    struct Frame {
        /// A reader variable, and the keys down to the object it reads.
        var readers: [String: [String]] = [:]
        /// A parameter of the function being followed, and the tokens it was handed where it was called.
        var handed: [String: Range<Int>] = [:]
        /// The lambdas kept under a name so far.
        var lambdas: [String: Callable] = [:]
        /// The struct whose loader this is, which says whose helper an unqualified call means.
        var owner = ""
        var depth = 0
    }

    /// Where a value read from the file goes.
    struct Target {
        /// The names assigned to: `cfg.lens.focalLengthMm` is three, a local variable is one.
        var chain: [String] = []
        var tokens: Range<Int>?
        /// The function the call is handed straight to, by the token of its name, and as which argument.
        var passed: (function: Int, position: Int)?
    }

    /// The words of the language that are followed by a bracket and are not functions.
    static let keywords: Set<String> = [
        "if", "for", "while", "switch", "catch", "return", "sizeof", "decltype", "alignof", "alignas", "static_assert", "requires", "noexcept", "defined",
        "operator", "new", "delete", "throw",
    ]

    let source: CxxSource
    /// Tokens before this one are the header's own. The rest are its companion's.
    let headerEnd: Int
    let forms: ConfigReaderForms
    private var scopes: [Scope] = []
    private lazy var constants = CxxConstants(source)
    private lazy var functions: [String: [Callable]] = findFunctions()
    private var keys: [ConfigLoaderKey] = []
    private var places: [String: Int] = [:]
    private var rules: [ConfigLoaderRule] = []
    private var unread: [ConfigUnread] = []
    private var wants: [String] = []

    init(header: String, companion: String, forms: ConfigReaderForms) {
        source = CxxSource(companion.isEmpty ? header : header + "\n" + companion)
        let boundary = Int32(header.utf8.count)
        headerEnd = source.tokens.firstIndex { $0.start >= boundary } ?? source.tokens.count
        self.forms = forms
        scopes = findScopes()
    }

    func read() -> ConfigLoaderReading {
        var reading = ConfigLoaderReading()
        var index = 0
        while index < headerEnd {
            if source.isWord(index, forms.loader), source.isMark(index + 1, "("), let close = source.close(index + 1), let body = body(after: close),
                source.arguments(index + 1).first.map({ first in first.contains { source.isWord($0, forms.object) } }) == true
            {
                reading.loaders.append(loader(at: index, body: body))
                index = body.upperBound
            } else if let binding = binding(at: index) {
                reading.bindings.append(binding)
                index += 1
            } else {
                index += 1
            }
        }
        if !reading.loaders.isEmpty, !source.balanced {
            unread.append(ConfigUnread(line: 0, what: "brackets do not pair up somewhere in the file, so what follows the break may be misread"))
        }
        reading.unread = unread
        reading.wants = wants
        return reading
    }

    private func want(_ name: String) {
        if !wants.contains(name) { wants.append(name) }
    }

    private func line(_ index: Int) -> Int {
        source.tokens.indices.contains(index) ? Int(source.tokens[index].line) : 0
    }

    // MARK: The shape of the file

    private func findScopes() -> [Scope] {
        var out: [Scope] = []
        let tokens = source.tokens
        for index in tokens.indices where tokens[index].kind == .word {
            if source.isWord(index, "namespace") {
                var at = index + 1
                var parts: [String] = []
                while at < tokens.count, at - index < 16, let part = source.word(at) ?? (source.isMark(at, "::") ? "" : nil) {
                    if !part.isEmpty, part != "inline" { parts.append(part) }
                    at += 1
                }
                if source.isMark(at, "{"), let close = source.close(at) {
                    out.append(Scope(keyword: index, open: at, close: close, name: parts.joined(separator: "::"), isType: false))
                }
            } else if source.isWord(index, "struct") || source.isWord(index, "class") || source.isWord(index, "union") {
                guard !source.isWord(index - 1, "enum") else { continue }
                var at = index + 1
                // An attribute or an alignment may stand before the name.
                while at < tokens.count, at - index < 12 {
                    if source.isMark(at, "["), let close = source.close(at) {
                        at = close + 1
                    } else if source.isWord(at, "alignas"), let close = source.close(at + 1) {
                        at = close + 1
                    } else {
                        break
                    }
                }
                guard var name = source.word(at) else { continue }
                at += 1
                while source.isMark(at, "::"), let inner = source.word(at + 1) {
                    name = inner
                    at += 2
                }
                if let after = source.afterAngles(at) { at = after }
                if source.isWord(at, "final") { at += 1 }
                if source.isMark(at, ":") {
                    // What it is built on is passed over, up to the brace of its own body.
                    var probe = at
                    while probe < tokens.count, probe - at < 64, !source.isMark(probe, "{"), !source.isMark(probe, ";") { probe += 1 }
                    at = probe
                }
                if source.isMark(at, "{"), let close = source.close(at) {
                    out.append(Scope(keyword: index, open: at, close: close, name: name, isType: true))
                }
            }
        }
        return out
    }

    /// The struct a token is in: its name, the name with everything around it, and where its keyword is.
    private func owner(of index: Int) -> (name: String, qualified: String, keyword: Int?) {
        var names: [String] = []
        var name = ""
        var keyword: Int?
        for scope in scopes where scope.open < index && index < scope.close {
            if !scope.name.isEmpty { names.append(scope.name) }
            if scope.isType {
                name = scope.name
                keyword = scope.keyword
            }
        }
        // Defined outside its struct: `Outer::Config::fromConfig(`.
        if source.isMark(index - 1, "::"), let last = source.word(index - 2) {
            var parts = [last]
            var at = index - 3
            while at >= 1, source.isMark(at, "::"), let more = source.word(at - 1) {
                parts.insert(more, at: 0)
                at -= 2
            }
            names += parts
            name = last
            keyword = scopes.first { $0.isType && $0.name == last }?.keyword
        }
        return (name, names.joined(separator: "::"), keyword)
    }

    /// The body of the function whose parameters close at `close`, or nil where no body follows.
    private func body(after close: Int) -> Range<Int>? {
        var at = close + 1
        var steps = 0
        var arrow = false
        while at < source.tokens.count, steps < 24 {
            steps += 1
            if source.isMark(at, "{") { return source.close(at).map { (at + 1)..<$0 } }
            if source.tokens[at].kind == .word {
                at += 1
            } else if source.isMark(at, "->") {
                arrow = true
                at += 1
            } else if arrow, source.isMark(at, "::") || source.isMark(at, "<") || source.isMark(at, ">") || source.isMark(at, "*") || source.isMark(at, "&") {
                at += 1
            } else if source.isMark(at, "["), let end = source.close(at) {
                at = end + 1
            } else {
                return nil
            }
        }
        return nil
    }

    private func parameters(of open: Int) -> (names: [String], readers: [Int]) {
        var names: [String] = []
        var readers: [Int] = []
        for (position, argument) in source.arguments(open).enumerated() {
            let equals = argument.first { source.isMark($0, "=") && source.inside[$0] == Int32(open) }
            let declared = argument.lowerBound..<(equals ?? argument.upperBound)
            names.append(declared.last.flatMap { source.word($0) } ?? "")
            if declared.contains(where: { source.isWord($0, forms.reader) }) { readers.append(position) }
        }
        return (names, readers)
    }

    /// Every function the text defines, by name.
    private func findFunctions() -> [String: [Callable]] {
        var out: [String: [Callable]] = [:]
        let tokens = source.tokens
        for index in tokens.indices where tokens[index].kind == .word && source.isMark(index + 1, "(") {
            guard !source.isMark(index - 1, "."), !source.isMark(index - 1, "->"), let close = source.close(index + 1), let body = body(after: close) else { continue }
            let name = source.string(index)
            guard !LoaderText.keywords.contains(name) else { continue }
            let (names, readers) = parameters(of: index + 1)
            out[name, default: []].append(Callable(name: name, nameIndex: index, parameters: names, readers: readers, body: body, isLambda: false))
        }
        return out
    }

    /// The lambda whose capture list opens at `open`, and the token after its body.
    private func lambda(at open: Int) -> (callable: Callable, end: Int)? {
        guard source.isMark(open, "["), let captured = source.close(open) else { return nil }
        var names: [String] = []
        var readers: [Int] = []
        var last = captured
        if source.isMark(captured + 1, "("), let close = source.close(captured + 1) {
            (names, readers) = parameters(of: captured + 1)
            last = close
        }
        guard let body = body(after: last) else { return nil }
        return (Callable(name: "", nameIndex: -1, parameters: names, readers: readers, body: body, isLambda: true), body.upperBound + 1)
    }

    /// The config file the comment directly above a struct says it mirrors.
    private func mirrored(above keyword: Int) -> String {
        let bytes = source.bytes
        var end = Int(source.tokens[keyword].start)
        while end > 0, bytes[end - 1] != 0x0a { end -= 1 }
        var words: [Substring] = []
        while end > 0 {
            var start = end - 1
            while start > 0, bytes[start - 1] != 0x0a { start -= 1 }
            let line = String(decoding: bytes[start..<(end - 1)], as: UTF8.self).trimmingCharacters(in: .whitespaces)
            if line.hasPrefix("//") {
                words = line.split(separator: " ") + words
            } else if !(line.hasPrefix("template") || line.hasPrefix("[[")) {
                break
            }
            end = start
        }
        guard let found = words.first(where: { $0.contains("_config.json") }), let tail = found.range(of: "_config.json") else { return "" }
        return String(found[..<tail.upperBound]).trimmingCharacters(in: CharacterSet(charactersIn: "`'\"(<"))
    }

    // MARK: Where a struct is loaded from

    /// `loadEngine<T>( "Dir/Name" )` loads T from the engine's config folder. A macro with CONFIG in its name
    /// that is given a type and a module path registers that path for the type, as the engine's bootstrap
    /// does for the structs it knows.
    private func binding(at index: Int) -> ConfigBinding? {
        guard let word = source.word(index) else { return nil }
        if let layer = forms.loads[word], let after = source.afterAngles(index + 1), source.isMark(after, "("),
            let module = source.arguments(after).first.flatMap({ constants.text($0) }), LoaderText.isModule(module)
        {
            let type = LoaderText.type(source.written((index + 2)..<(after - 1)))
            return type.count > 1 ? ConfigBinding(type: type, module: module, layer: layer, line: line(index)) : nil
        }
        if word.contains("CONFIG"), word == word.uppercased(), source.isMark(index + 1, "("), !source.isWord(index - 1, "define") {
            let arguments = source.arguments(index + 1)
            guard arguments.count == 2, let module = source.literal(arguments[1]), LoaderText.isModule(module),
                arguments[0].allSatisfy({ source.tokens[$0].kind == .word || source.isMark($0, "::") }),
                let last = arguments[0].last.flatMap({ source.word($0) }), last.first?.isUppercase == true
            else { return nil }
            return ConfigBinding(type: LoaderText.type(source.written(arguments[0])), module: module, layer: "", line: line(index))
        }
        return nil
    }

    private static func type(_ written: String) -> String {
        let plain = written.replacingOccurrences(of: " ", with: "")
        return plain.hasPrefix("::") ? String(plain.dropFirst(2)) : plain
    }

    private static func isModule(_ text: String) -> Bool {
        guard let first = text.first, first.isLetter, !text.hasSuffix("/") else { return false }
        return text.allSatisfy { $0.isLetter || $0.isNumber || $0 == "_" || $0 == "/" }
    }

    // MARK: One loader

    private func loader(at index: Int, body: Range<Int>) -> ConfigLoader {
        keys = []
        places = [:]
        rules = []
        let owner = owner(of: index)
        var frame = Frame()
        frame.owner = owner.name
        let before = unread.count
        scan(body, frame)
        if keys.isEmpty, unread.count == before {
            unread.append(ConfigUnread(line: line(index), what: "\(owner.name): the loader reads no key in its own body"))
        }
        // A text that is compared with a word or two may still be anything else, unless the loader fails over it. And
        // where no comparison shows which words it may be, the sentence the loader fails with may list them.
        // A number may be read by a plain call and then refused for not being a power of two.
        let told = keys.map { key -> ConfigLoaderKey in
            let insisted = rules.filter { $0.path == key.path }
            let words = key.kind != .text || insisted.isEmpty ? [] : key.words.isEmpty ? insisted.first { !$0.listed.isEmpty }?.listed ?? [] : key.words
            return ConfigLoaderKey(
                path: key.path, kind: key.kind, items: key.items, call: key.call, least: key.least, most: key.most, leastCount: key.leastCount, mostCount: key.mostCount,
                powerOfTwo: key.powerOfTwo || insisted.contains(where: \.saysPowerOfTwo), words: words, field: key.field, line: key.line)
        }
        return ConfigLoader(
            name: owner.name, qualifiedName: owner.qualified, line: line(index), mirrors: owner.keyword.map { mirrored(above: $0) } ?? "", keys: told,
            rules: rules)
    }

    /// Reads one body from its first token to its last, with what its names mean on the way in.
    private func scan(_ range: Range<Int>, _ incoming: Frame) {
        var frame = incoming
        let tokens = source.tokens
        var at = range.lowerBound
        while at < range.upperBound {
            guard tokens[at].kind == .word else {
                at += 1
                continue
            }
            let name = source.string(at)
            // A reader of the loader's own: `ConfigReader r( obj, path )`.
            if name == forms.reader, let made = source.word(at + 1), source.isMark(at + 2, "(") || source.isMark(at + 2, "{") {
                frame.readers[made] = []
                at = (source.close(at + 2) ?? at + 2) + 1
                continue
            }
            // A lambda kept under a name, to be followed where it is called.
            if source.isMark(at + 1, "="), source.isMark(at + 2, "["), let made = lambda(at: at + 2) {
                var kept = made.callable
                kept.name = name
                frame.lambdas[name] = kept
                at = made.end
                continue
            }
            if let path = frame.readers[name], source.isMark(at + 1, "."), let called = source.word(at + 2) {
                at = call(called, on: at, path: path, frame: frame, end: range.upperBound)
                continue
            }
            if source.isMark(at + 1, "("), let close = source.close(at + 1), !source.isMark(at - 1, "."), !source.isMark(at - 1, "->") {
                let arguments = source.arguments(at + 1)
                let handsReader = arguments.contains { $0.count == 1 && source.word($0.lowerBound).map { frame.readers[$0] != nil } == true }
                if let callee = callable(name, at: at, frame, handsReader: handsReader) {
                    follow(callee, arguments, frame, at: at)
                    at = close + 1
                    continue
                } else if handsReader {
                    let called = (qualifier(at).map { $0 + "::" } ?? "") + name
                    want(called)
                    unread.append(ConfigUnread(line: line(at), what: "a reader is handed to \(called), which is declared in another file"))
                }
            }
            at += 1
        }
    }

    /// The definitions a name means where it is called. Several structs may have a helper of one name: the
    /// call's own qualifier says which, and without one it is the struct that is being loaded, then a function
    /// that belongs to none. A qualifier that matches nothing here means a file that is not here.
    private func definitions(of name: String, at: Int, owner: String) -> [Callable] {
        let all = functions[name] ?? []
        guard !all.isEmpty else { return [] }
        let homes = all.map { self.owner(of: $0.nameIndex) }
        func those(_ keep: (Int) -> Bool) -> [Callable] { all.indices.filter(keep).map { all[$0] } }
        if let qualifier = qualifier(at) {
            return those { homes[$0].name == qualifier || (homes[$0].name.isEmpty && homes[$0].qualified.components(separatedBy: "::").last == qualifier) }
        }
        let own = those { homes[$0].name == owner }
        if !own.isEmpty { return own }
        let free = those { homes[$0].name.isEmpty }
        return !free.isEmpty ? free : all.count == 1 ? all : []
    }

    private func qualifier(_ index: Int) -> String? {
        source.isMark(index - 1, "::") ? source.word(index - 2) : nil
    }

    /// What a call by name means here: a lambda kept under that name, or the function of that name that takes
    /// a reader.
    private func callable(_ name: String, at: Int, _ frame: Frame, handsReader: Bool) -> Callable? {
        if qualifier(at) == nil, let kept = frame.lambdas[name] { return kept }
        return handsReader ? definitions(of: name, at: at, owner: frame.owner).first { !$0.readers.isEmpty } : nil
    }

    private func follow(_ callee: Callable, _ arguments: [Range<Int>], _ frame: Frame, at: Int) {
        guard frame.depth < 6 else {
            unread.append(ConfigUnread(line: line(at), what: "\(callee.name) hands its reader on too many times to follow"))
            return
        }
        var inner = Frame()
        inner.depth = frame.depth + 1
        if callee.isLambda {
            // A lambda sees what stands around it.
            inner = frame
            inner.depth = frame.depth + 1
        } else {
            let own = owner(of: callee.nameIndex).name
            inner.owner = own.isEmpty ? frame.owner : own
        }
        for (position, parameter) in callee.parameters.enumerated() where position < arguments.count && !parameter.isEmpty {
            let argument = arguments[position]
            inner.readers[parameter] = nil
            inner.handed[parameter] = argument
            if argument.count == 1, let word = source.word(argument.lowerBound) {
                if let path = frame.readers[word] {
                    inner.readers[parameter] = path
                    inner.handed[parameter] = nil
                } else if let outer = frame.handed[word] {
                    inner.handed[parameter] = outer
                }
            }
        }
        scan(callee.body, inner)
    }

    /// One call on a reader. Gives the token to go on from.
    private func call(_ called: String, on reader: Int, path: [String], frame: Frame, end: Int) -> Int {
        var open = reader + 3
        if let after = source.afterAngles(open) { open = after }
        guard source.isMark(open, "("), let close = source.close(open) else { return reader + 3 }
        let arguments = source.arguments(open)
        if let failure = forms.failure, called == failure.name {
            rule(failure, arguments, path, frame, at: reader)
        } else if let form = forms.forms[called] {
            key(form, arguments, path, frame, reader: reader, close: close, end: end)
        } else if !forms.members.contains(called) {
            unread.append(ConfigUnread(line: line(reader), what: "the reader has no call named \(called)"))
        }
        return close + 1
    }

    /// A string written out, or one a helper was handed in its place.
    private func text(_ range: Range<Int>, _ frame: Frame) -> String? {
        if let literal = source.literal(range) { return literal }
        if range.count == 1, let word = source.word(range.lowerBound), let handed = frame.handed[word] { return source.literal(handed) }
        return nil
    }

    private func rule(_ failure: ConfigReaderForms.Form, _ arguments: [Range<Int>], _ path: [String], _ frame: Frame, at: Int) {
        guard let keyAt = failure.index(.key), let messageAt = failure.index(.message), keyAt < arguments.count, messageAt < arguments.count else { return }
        var said = arguments[messageAt]
        if said.count == 1, let word = source.word(said.lowerBound), let handed = frame.handed[word] { said = handed }
        // The sentence is what is written out; whatever is worked out at run time between its pieces is left as a gap.
        var sentence = ""
        var gap = false
        for index in said {
            if source.tokens[index].kind == .text {
                if gap, !sentence.isEmpty { sentence += "…" }
                sentence += source.string(index)
                gap = false
            } else if source.tokens[index].kind != .mark {
                gap = true
            }
        }
        guard !sentence.isEmpty else { return }
        // A key may be given with the object it is in: "rates.char_full_temp_k".
        let key = (text(arguments[keyAt], frame) ?? "").split(separator: ".").map(String.init)
        rules.append(ConfigLoaderRule(path: path + key, sentence: sentence, line: line(at)))
    }

    private func key(_ form: ConfigReaderForms.Form, _ arguments: [Range<Int>], _ path: [String], _ frame: Frame, reader: Int, close: Int, end: Int) {
        guard let keyAt = form.index(.key) else { return }
        let named = keyAt < arguments.count ? text(arguments[keyAt], frame) : form.parameters[keyAt].standardText
        // A key that is worked out as the loader runs stands for whatever the file has there.
        let full = path + [named.flatMap { $0.isEmpty ? nil : $0 } ?? "*"]
        func bound(_ role: ConfigReaderForms.Role) -> ConfigBound? {
            guard let at = form.index(role) else { return nil }
            guard at < arguments.count else { return form.parameters[at].standard }
            var range = arguments[at]
            if range.count == 1, let word = source.word(range.lowerBound), let handed = frame.handed[word] { range = handed }
            let value = constants.value(range)
            if value == nil, let last = range.last, let name = source.word(last), !constants.knows(name) { want(name) }
            return ConfigBound(value: value?.number, written: source.written(range), isTypeLimit: value?.typeLimit ?? false)
        }

        if form.nests {
            if form.nestsEach {
                record(ConfigLoaderKey(path: full, kind: .list, call: form.name, leastCount: bound(.leastCount), mostCount: bound(.mostCount), line: line(reader)))
            }
            guard let nestedAt = form.index(.nested), nestedAt < arguments.count else { return }
            let argument = arguments[nestedAt]
            var callee: Callable?
            if source.isMark(argument.lowerBound, "[") {
                callee = lambda(at: argument.lowerBound)?.callable
            } else if let last = argument.last, let word = source.word(last) {
                callee = callable(word, at: last, frame, handsReader: true)
            }
            guard let callee, let position = callee.readers.first, position < callee.parameters.count, frame.depth < 6 else {
                unread.append(ConfigUnread(line: line(reader), what: "the object \(full.joined(separator: ".")) is read by something that could not be followed"))
                return
            }
            var inner = frame
            inner.depth += 1
            inner.readers[callee.parameters[position]] = form.nestsEach ? full + ["[]"] : full
            inner.handed[callee.parameters[position]] = nil
            scan(callee.body, inner)
            return
        }

        let target = target(of: reader)
        record(ConfigLoaderKey(
            path: full, kind: form.kind, items: form.items, call: form.name, least: bound(.least), most: bound(.most), leastCount: bound(.leastCount), mostCount: bound(.mostCount),
            powerOfTwo: form.powerOfTwo, words: form.kind == .text ? words(target, after: close, end: end, frame) : [], field: field(target, frame),
            line: line(reader)))
    }

    private func record(_ key: ConfigLoaderKey) {
        let id = key.path.joined(separator: "/")
        guard let known = places[id] else {
            places[id] = keys.count
            keys.append(key)
            return
        }
        let old = keys[known]
        if old.kind == key.kind, old.least == key.least, old.most == key.most, old.leastCount == key.leastCount, old.mostCount == key.mostCount { return }
        // Read in two places under different limits: which of them applies cannot be told from here, so none is given.
        keys[known] = ConfigLoaderKey(path: old.path, kind: old.kind, items: old.items, call: old.call, words: old.words, field: old.field, line: old.line)
        unread.append(ConfigUnread(line: key.line, what: "\(id) is read twice under different limits, so none is given"))
    }

    // MARK: Where a value goes, and the words it may be

    /// What the value read at `reader` is assigned to or handed to, found by going back to the start of its statement.
    private func target(of reader: Int) -> Target {
        var out = Target()
        var at = reader - 1
        var steps = 0
        var equals: Int?
        while at >= 0, steps < 64 {
            steps += 1
            if source.tokens[at].kind == .mark {
                if source.isMark(at, ";") || source.isMark(at, "{") || source.isMark(at, "}") { break }
                if source.isMark(at, "=") {
                    equals = at
                    break
                }
                if source.isMark(at, ")") || source.isMark(at, "]") {
                    guard let open = source.open(at) else { break }
                    at = open - 1
                    continue
                }
                if source.isMark(at, "("), out.passed == nil, source.word(at - 1) != nil, !source.isMark(at - 2, "."), !source.isMark(at - 2, "->"),
                    let position = source.arguments(at).firstIndex(where: { $0.lowerBound == reader })
                {
                    out.passed = (at - 1, position)
                }
            }
            at -= 1
        }
        guard let equals else { return out }
        var cursor = equals - 1
        var first = equals
        while cursor >= 0 {
            if source.isMark(cursor, "]"), let open = source.open(cursor) {
                cursor = open - 1
                continue
            }
            guard let name = source.word(cursor) else { break }
            out.chain.insert(name, at: 0)
            first = cursor
            guard source.isMark(cursor - 1, ".") || source.isMark(cursor - 1, "->") else { break }
            cursor -= 2
        }
        out.tokens = out.chain.isEmpty ? nil : first..<equals
        return out
    }

    /// The member of the config struct a value is read into: the names after the struct's own variable. A
    /// helper's parameter stands for what it was handed, so `l.focalLengthMm` inside a helper handed
    /// `cfg.followSpringArm.lens` is `followSpringArm.lens.focalLengthMm`.
    private func field(_ target: Target, _ frame: Frame) -> String {
        guard target.chain.count > 1 else { return "" }
        var names = Array(target.chain.dropFirst())
        if let handed = frame.handed[target.chain[0]] { names = chain(handed).dropFirst() + names }
        return names.joined(separator: ".")
    }

    /// The names of an expression such as `cfg.rings[ i ].budget`, without what is in its brackets.
    private func chain(_ range: Range<Int>) -> [String] {
        var out: [String] = []
        var at = range.lowerBound
        while at < range.upperBound {
            if source.isMark(at, "["), let close = source.close(at) {
                at = close
            } else if let name = source.word(at) {
                out.append(name)
            }
            at += 1
        }
        return out
    }

    /// The words a text value may be: the strings the variable holding it is compared with, where it stands
    /// or inside a function it is handed to.
    private func words(_ target: Target, after close: Int, end: Int, _ frame: Frame) -> [String] {
        var found: [String] = []
        func add(_ more: [String]) {
            for word in more where !word.isEmpty && !found.contains(word) { found.append(word) }
        }
        if let passed = target.passed { add(compared(by: passed.function, at: passed.position, frame)) }
        guard let written = target.tokens else { return found }
        let length = written.count
        var at = close + 1
        while at + length <= end {
            defer { at += 1 }
            guard (0..<length).allSatisfy({ source.same(written.lowerBound + $0, at + $0) }), !source.isMark(at - 1, "."), !source.isMark(at - 1, "->"),
                !source.isMark(at - 1, "::")
            else { continue }
            let after = at + length
            if source.isMark(after, "==") || source.isMark(after, "!="), source.literal((after + 1)..<(after + 2)) != nil {
                add([source.string(after + 1)])
            }
            if at >= 2, source.isMark(at - 1, "==") || source.isMark(at - 1, "!="), source.literal((at - 2)..<(at - 1)) != nil {
                add([source.string(at - 2)])
            }
            // Handed whole to a function that compares it.
            if source.isMark(at - 1, "(") || source.isMark(at - 1, ","), source.isMark(after, ",") || source.isMark(after, ")") {
                let open = Int(source.inside[at])
                if open > 0, source.isMark(open, "("), let position = source.arguments(open).firstIndex(where: { $0.lowerBound == at }) {
                    add(compared(by: open - 1, at: position, frame))
                }
            }
        }
        return found
    }

    /// The strings the function called at a token compares one of its parameters with.
    private func compared(by function: Int, at position: Int, _ frame: Frame) -> [String] {
        guard let name = source.word(function), !LoaderText.keywords.contains(name), !source.isMark(function - 1, "."), !source.isMark(function - 1, "->") else { return [] }
        let candidates = definitions(of: name, at: function, owner: frame.owner)
        if candidates.isEmpty { want((qualifier(function).map { $0 + "::" } ?? "") + name) }
        var found: [String] = []
        for candidate in candidates where position < candidate.parameters.count && !candidate.parameters[position].isEmpty {
            let parameter = candidate.parameters[position]
            for index in candidate.body where source.isWord(index, parameter) && !source.isMark(index - 1, ".") && !source.isMark(index - 1, "->") {
                var word: String?
                if source.isMark(index + 1, "==") || source.isMark(index + 1, "!="), source.literal((index + 2)..<(index + 3)) != nil {
                    word = source.string(index + 2)
                } else if index >= 2, source.isMark(index - 1, "==") || source.isMark(index - 1, "!="), source.literal((index - 2)..<(index - 1)) != nil {
                    word = source.string(index - 2)
                }
                if let word, !found.contains(word) { found.append(word) }
            }
        }
        return found
    }
}
