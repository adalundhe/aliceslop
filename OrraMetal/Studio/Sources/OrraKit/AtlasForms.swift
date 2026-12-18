import Foundation

/// The forms the reader looks for, and what each argument written in one is.
enum AtlasForms {
    enum Role: Sendable {
        case eventOut, eventIn, eventNamed, trait, message, component, data, config
    }

    /// Forms written with their types in angle brackets. A form that takes any number of types repeats one role.
    static let typed: [String: [Role]] = [
        "emit": [.eventOut], "emitIf": [.eventOut], "publish": [.eventOut], "tryPublish": [.eventOut], "publishImmediate": [.eventOut],
        "Emits": [.eventOut],
        "subscribe": [.eventIn], "drain": [.eventIn], "tryDrain": [.eventIn], "peek": [.eventIn], "tryPeek": [.eventIn],
        "drainEach": [.eventIn], "drainEffect": [.eventIn], "forEachEvent": [.eventIn], "wakeDomainOn": [.eventIn],
        "wakeOnEvent": [.eventIn], "EventCursor": [.eventIn], "EventEnvelope": [.eventIn], "RingSlice": [.eventIn],
        "Consumes": [.eventIn],
        "routeEventToEntityOpen": [.eventIn, .message, .trait], "routeEventToEntitySend": [.eventIn, .message, .trait],
        "registerEvent": [.eventNamed], "wireEvent": [.eventNamed],
        "TraitsList": [.trait], "Messages": [.message], "Components": [.component],
        "attach": [.component], "registerComponent": [.component], "registerHandler": [.component, .message],
        "Instance": [.data], "Resource": [.data],
        "loadEngine": [.config], "loadGame": [.config], schemaMacro: [.config],
    ]

    /// The macro that registers a config struct with the module it mirrors: `MACRO( T, "Module/Path" )`.
    static let schemaMacro = "ORRA_REGISTER_CONFIG_SCHEMA_TRAITS"

    /// Forms whose every argument has the first role, however many there are.
    static let repeating: Set<String> = ["Emits", "Consumes", "TraitsList", "Messages", "Components"]

    /// Calls whose type is not in angle brackets but shown by an argument.
    static let deduced: [String: Role] = [
        "emit": .eventOut, "emitIf": .eventOut, "publish": .eventOut, "tryPublish": .eventOut, "publishImmediate": .eventOut,
        "send": .message, "dispatch": .message,
    ]

    /// The macro that is defined only where a shared header is compiled as a shader.
    static let shaderSide = "__METAL_VERSION__"

    /// What an argument of a form is, by its place.
    static func role(of form: String, argument: Int) -> Role? {
        if form.hasSuffix("()") { return deduced[String(form.dropLast(2))] }
        guard let roles = typed[form] else { return nil }
        if repeating.contains(form) { return roles[0] }
        return argument < roles.count ? roles[argument] : nil
    }
}

/// Forms: the uses the reader records wherever they are written, and what a function's body shows.
extension AtlasPass {
    // MARK: Forms

    static let formNames: [UInt64: [UInt8]] = {
        var out: [UInt64: [UInt8]] = [:]
        for name in Set(AtlasForms.typed.keys).union(AtlasForms.deduced.keys) { out[hash(Array(name.utf8)[...])] = Array(name.utf8) }
        return out
    }()

    static func hash<Bytes: Collection>(_ bytes: Bytes) -> UInt64 where Bytes.Element == UInt8 {
        var value: UInt64 = 14_695_981_039_346_656_037
        for byte in bytes { value = (value ^ UInt64(byte)) &* 1_099_511_628_211 }
        return value
    }

    /// The macro at namespace level that says which module a config struct mirrors.
    func schemaRegistration(_ open: Int, _ close: Int) {
        guard open > 0, isWord(open - 1), string(open - 1) == AtlasForms.schemaMacro,
            let comma = (open..<close).first(where: { mark($0) == AtlasMark.comma }), comma + 1 < close, tokens[comma + 1].kind == .text
        else { return }
        keep(AtlasForms.schemaMacro, [text(open + 1, comma)], tokens[open - 1].line, unquoted(comma + 1))
    }

    /// The names of the parameters of every template in the file. Where one is written it stands for any
    /// type, so it is never the declared type that happens to have the same name.
    func templateParameters() -> Set<String> {
        var names = Set<String>()
        let count = tokens.count
        for at in tokens.indices where at + 1 < count && word(at, "template") && mark(at + 1) == AtlasMark.less {
            guard let close = closingAngle(at + 1, min(count, at + 400)) else { continue }
            var last = -1
            var settled = false
            var depth = 0
            for index in (at + 2)...close {
                let code = mark(index)
                if index == close || (depth == 0 && code == AtlasMark.comma) {
                    if last >= 0 { names.insert(string(last)) }
                    last = -1
                    settled = false
                } else if code == AtlasMark.less {
                    depth += 1
                } else if code == AtlasMark.greater {
                    depth -= 1
                } else if depth == 0, code == AtlasMark.equal {
                    // What comes after is the default, not the name.
                    settled = true
                } else if depth == 0, !settled, isWord(index) {
                    last = index
                }
            }
        }
        return names
    }

    /// Takes out the names that are parameters of a template in this file and not types declared in it.
    func dropTemplateParameters() {
        let parameters = templateParameters().subtracting(facts.declarations.map(\.name))
        guard !parameters.isEmpty else { return }
        func stands(_ written: String) -> Bool {
            parameters.contains { written == $0 || (written.contains($0) && AtlasAssembly.plainName(written) == $0) }
        }
        for index in facts.uses.indices { facts.uses[index].arguments = facts.uses[index].arguments.map { stands($0) ? "" : $0 } }
        facts.mentions.removeAll { parameters.contains($0.name) }
    }

    /// A config loaded from a path that is not written at the call cannot be tied to its file from here.
    func notePathsNotWritten() {
        for use in facts.uses where (use.form == "loadEngine" || use.form == "loadGame") && use.text.isEmpty {
            guard let name = use.arguments.first, !name.isEmpty else { continue }
            facts.unread.append(AtlasFacts.Unread(line: use.line, what: "module path", text: "\(use.form)<\(name)>( … )"))
        }
    }

    /// The name of the form a word is, if it is one.
    func formName(_ index: Int) -> [UInt8]? {
        let token = tokens[index]
        let length = Int(token.end - token.start)
        guard length >= 4, length <= 24 else { return nil }
        let slice = UnsafeBufferPointer(rebasing: source[Int(token.start)..<Int(token.end)])
        guard let name = AtlasPass.formNames[AtlasPass.hash(slice)], name.count == length, slice.elementsEqual(name) else { return nil }
        return name
    }

    func isForm(_ index: Int) -> Bool {
        formName(index).map { AtlasForms.typed[String(decoding: $0, as: UTF8.self)] != nil } ?? false
    }

    func scanUses(_ from: Int, _ to: Int) {
        let count = tokens.count
        var index = from
        while index < min(to, count - 1) {
            if isWord(index), mark(index + 1) == AtlasMark.less, isForm(index) { use(index) }
            index += 1
        }
    }

    func keep(_ form: String, _ arguments: [String], _ line: Int32, _ text: String = "") {
        guard seenUses.insert(form + "|" + arguments.joined(separator: ",") + "|" + namespace + "|" + outer).inserted else { return }
        facts.uses.append(AtlasFacts.Use(form: form, arguments: arguments, line: Int(line), namespace: namespace, outer: outer, text: text))
    }

    /// `form<A, B>` at a word: the arguments as written.
    func use(_ at: Int) {
        let count = tokens.count
        guard let close = closingAngle(at + 1, min(count, at + 400)), !(at > 0 && isClassKey(at - 1)) else { return }
        var arguments: [String] = []
        var start = at + 2
        var depth = 0
        for index in (at + 2)...close {
            let code = mark(index)
            if index == close || (depth == 0 && code == AtlasMark.comma) {
                if index > start { arguments.append(text(start, index)) }
                start = index + 1
            } else if code == AtlasMark.less {
                depth += 1
            } else if code == AtlasMark.greater {
                depth -= 1
            } else if code == AtlasMark.shiftRight {
                depth -= 2
            } else {
                depth += depthChange(code)
            }
        }
        let form = string(at)
        var path = ""
        if form == "loadEngine" || form == "loadGame", close + 2 < count, mark(close + 1) == AtlasMark.openParen, tokens[close + 2].kind == .text {
            path = unquoted(close + 2)
        }
        keep(form, arguments, tokens[at].line, path)
    }

    func unquoted(_ index: Int) -> String {
        let token = tokens[index]
        guard token.end - token.start >= 2 else { return "" }
        return String(decoding: source[Int(token.start + 1)..<Int(token.end - 1)], as: UTF8.self)
    }

    /// One token inside a function body.
    func bodyToken(_ at: Int) {
        let count = tokens.count
        guard isWord(at) else {
            if watching, mark(at) == AtlasMark.dot, at >= 3, at + 2 < count, mark(at - 1) == AtlasMark.closeParen, mark(at - 2) == AtlasMark.openParen,
                isWord(at - 3), isWord(at + 1), mark(at + 2) == AtlasMark.openParen
            {
                let accessor = string(at - 3), method = string(at + 1)
                if seenChains.insert(accessor + "." + method).inserted {
                    facts.chains.append(AtlasFacts.Mention(name: accessor, role: method, line: Int(tokens[at].line)))
                }
            }
            return
        }
        guard at + 1 < count else { return }
        let next = mark(at + 1)
        if next == AtlasMark.less, isForm(at) {
            use(at)
            return
        }
        // A local: `Type name` followed by one of { ; = ( , )
        if startsUpper(at), at + 2 < count, !(at > 0 && (mark(at - 1) == AtlasMark.dot || mark(at - 1) == AtlasMark.arrow)) {
            var index = at + 1
            if next == AtlasMark.less, let close = closingAngle(index, min(count, index + 200)) { index = close + 1 }
            while index < count, [AtlasMark.amp, AtlasMark.star, AtlasMark.ampAmp].contains(mark(index)) || word(index, "const") { index += 1 }
            if index + 1 < count, isWord(index),
                [AtlasMark.openBrace, AtlasMark.semicolon, AtlasMark.equal, AtlasMark.openParen, AtlasMark.comma, AtlasMark.closeParen].contains(mark(index + 1))
            {
                var first = at
                while first >= 2, mark(first - 1) == AtlasMark.scope, isWord(first - 2) { first -= 2 }
                locals.append((index, first, at + 1))
            }
        }
        guard next == AtlasMark.openParen else { return }
        if let name = formName(at), AtlasForms.deduced[String(decoding: name, as: UTF8.self)] != nil { deducedCall(at) }
        if at + 2 < count, tokens[at + 2].kind == .text, tokens[at].end - tokens[at].start > 7,
            memcmp(base + Int(tokens[at].start), "require", 7) == 0
        {
            configKey(at)
        }
    }

    /// `emit( value )`, `x.send( request )`: the type each argument shows.
    func deducedCall(_ at: Int) {
        let count = tokens.count
        let form = string(at)
        let toEntity = form == "send" || form == "dispatch"
        if toEntity, !(at > 0 && (mark(at - 1) == AtlasMark.dot || mark(at - 1) == AtlasMark.arrow)) { return }
        guard let close = closing(at + 1, min(count, at + 600)) else { return }
        var found = false
        var start = at + 2
        var depth = 0
        var index = start
        while index <= close {
            let code = mark(index)
            if index == close || (depth == 0 && code == AtlasMark.comma) {
                if index > start, let type = shownType(start, index) {
                    keep(form + "()", [type], tokens[at].line)
                    found = true
                }
                start = index + 1
            } else {
                depth += depthChange(code)
            }
            index += 1
        }
        // Other functions are called `publish` and `emit` too, so only a call that is surely an event's is unread.
        let isEvents = at >= 2 && mark(at - 1) == AtlasMark.scope && word(at - 2, "events")
        if !found, isEvents || form == "tryPublish" || form == "publishImmediate" { unread(tokens[at].line, "event", text(at, close + 1)) }
    }

    /// The type an argument shows: a value made in place, or a name whose type was written in this function,
    /// or a field of one, written "Type.field".
    func shownType(_ from: Int, _ to: Int) -> String? {
        if to - from >= 4, word(from, "std"), mark(from + 1) == AtlasMark.scope, word(from + 2, "move") || word(from + 2, "forward"),
            mark(from + 3) == AtlasMark.openParen, let close = closing(from + 3, to)
        {
            return shownType(from + 4, close)
        }
        var index = from
        while index + 2 < to, isWord(index), mark(index + 1) == AtlasMark.scope { index += 2 }
        guard index < to, isWord(index) else { return nil }
        if index + 1 < to, mark(index + 1) == AtlasMark.openBrace || mark(index + 1) == AtlasMark.openParen, startsUpper(index) {
            return text(from, index + 1)
        }
        guard index == from, let local = locals.last(where: { sameText($0.name, index) }) else { return nil }
        let type = text(local.typeFrom, local.typeTo)
        if index + 1 == to { return type }
        // A field of a local, or one item of a field that is a list: the builder looks the field up in the type.
        let isField = index + 3 <= to && mark(index + 1) == AtlasMark.dot && isWord(index + 2)
        guard isField, index + 3 == to || (mark(index + 3) == AtlasMark.openSquare && closing(index + 3, to) == to - 1) else { return nil }
        return type + "." + string(index + 2)
    }

    /// `x.field = r.requireKind( "key", bounds )` and `r.requireKindArray( "key", x.field, bounds )`.
    func configKey(_ at: Int) {
        guard let owner = scopes.last(where: { $0.kind == .type })?.declaration, owner >= 0,
            let close = closing(at + 1, min(tokens.count, at + 300))
        else { return }
        var after = at + 3
        if after < close, mark(after) == AtlasMark.comma { after += 1 }
        var range = after < close ? text(after, close) : ""
        var path: [String] = []
        // An assignment before the call, in the same statement.
        var first = at - 1
        while first > 0, ![AtlasMark.semicolon, AtlasMark.openBrace, AtlasMark.closeBrace].contains(mark(first)) { first -= 1 }
        if let equal = ((first + 1)..<at).first(where: { mark($0) == AtlasMark.equal }) {
            var index = equal - 1
            while index - 1 > first, isWord(index), mark(index - 1) == AtlasMark.dot {
                path.append(string(index))
                index -= 2
            }
            path.reverse()
        }
        if path.isEmpty {
            // The field handed to the call to fill.
            var index = at + 4
            while index + 2 < close {
                if isWord(index), mark(index + 1) == AtlasMark.dot, isWord(index + 2), mark(index - 1) == AtlasMark.comma {
                    var end = index + 1
                    while end + 1 < close, mark(end) == AtlasMark.dot, isWord(end + 1) {
                        path.append(string(end + 1))
                        end += 2
                    }
                    range = end + 1 < close && mark(end) == AtlasMark.comma ? text(end + 1, close) : ""
                    break
                }
                index += 1
            }
        }
        facts.declarations[owner].looseKeys.append(AtlasFacts.Member(
            name: path.joined(separator: "."), type: string(at), line: Int(tokens[at].line), key: unquoted(at + 2), range: range))
    }

    /// Puts each key on the field it is read into, and leaves the others loose.
    func tieKeys() {
        for index in facts.declarations.indices where !facts.declarations[index].looseKeys.isEmpty {
            var loose: [AtlasFacts.Member] = []
            for key in facts.declarations[index].looseKeys {
                if let field = facts.declarations[index].members.firstIndex(where: { $0.name == key.name && $0.key.isEmpty }) {
                    facts.declarations[index].members[field].key = key.key
                    facts.declarations[index].members[field].range = key.range
                } else {
                    loose.append(key)
                }
            }
            facts.declarations[index].looseKeys = loose
        }
    }

    // MARK: Hooks and units

    func noteHooks() {
        for hook in hooks {
            let name = Array(hook.utf8)
            guard !name.isEmpty, memmem(base, source.count, name, name.count) != nil else { continue }
            watching = true
            if let index = tokens.firstIndex(where: { $0.kind == .word && Int($0.end - $0.start) == name.count && source[Int($0.start)..<Int($0.end)].elementsEqual(name) }) {
                facts.hookLines.append(AtlasFacts.Mention(name: hook, line: Int(tokens[index].line)))
            } else if let found = memmem(base, source.count, name, name.count) {
                // The index counts a name in a comment, an include or a string as well. That is said on the edge.
                let offset = UnsafeRawPointer(base).distance(to: UnsafeRawPointer(found))
                let line = source[..<offset].reduce(1) { $1 == 0x0a ? $0 + 1 : $0 }
                facts.hookLines.append(AtlasFacts.Mention(name: hook, role: "named only in a comment, an include or a string", line: line))
            }
        }
    }

    /// `Type operator""_suffix(`, and in a file that has such operators the words around "Per" in its constants.
    func noteLiterals() {
        let count = tokens.count
        var seen = Set<String>()
        for index in tokens.indices where index >= 1 && index + 2 < count && word(index, "operator") {
            let quotes = tokens[index + 1]
            guard quotes.kind == .text, quotes.end - quotes.start == 2, isWord(index + 2), isWord(index - 1) else { continue }
            let suffix = string(index + 2)
            guard suffix.hasPrefix("_"), seen.insert(suffix).inserted else { continue }
            facts.literals.append(AtlasFacts.Mention(name: String(suffix.dropFirst()), role: string(index - 1), line: Int(tokens[index].line)))
        }
        guard !facts.literals.isEmpty else { return }
        var words = Set<String>()
        for index in tokens.indices where isWord(index) && tokens[index].end - tokens[index].start > 5 {
            let name = string(index)
            guard name.hasPrefix("k"), let per = name.range(of: "Per") else { continue }
            let before = AtlasReader.words(String(name[..<per.lowerBound])), after = AtlasReader.words(String(name[per.upperBound...]))
            if let last = before.last, last.first?.isUppercase == true, let next = after.first, next.first?.isUppercase == true {
                words.insert(last)
                words.insert(next)
            }
        }
        facts.unitWords = words.sorted()
    }
}


extension AtlasReader {
    /// A comment without its marks: banner lines dropped, lines joined, cut at the first empty comment line.
    static func paragraph(_ comment: String) -> String {
        var lines: [String] = []
        for raw in comment.split(separator: "\n", omittingEmptySubsequences: false) {
            var line = raw.trimmingCharacters(in: .whitespaces)
            if line.hasPrefix("//") {
                line = String(line.drop { $0 == "/" }.drop { $0 == "!" || $0 == "<" })
            } else {
                if line.hasPrefix("/*") { line = String(line.dropFirst(2).drop { $0 == "*" || $0 == "!" || $0 == "<" }) }
                if line.hasSuffix("*/") { line = String(line.dropLast(2)) }
                line = String(line.trimmingCharacters(in: .whitespaces).drop { $0 == "*" })
            }
            line = line.trimmingCharacters(in: .whitespaces)
            if line.allSatisfy({ " =-*/#~_+.".contains($0) }) {
                if !lines.isEmpty { break }
                continue
            }
            lines.append(line)
        }
        let joined = lines.joined(separator: " ")
        return joined.count > 600 ? String(joined.prefix(600)) + "…" : joined
    }

    /// The first sentence of a text: up to a full stop that is followed by a space and a capital or a digit,
    /// or by the end. "e.g." and the like do not end one.
    static func firstSentence(_ text: String, limit: Int = 240) -> String {
        let characters = Array(text)
        var end = characters.count
        var index = 0
        while index < characters.count {
            if ".!?".contains(characters[index]), !(index >= 2 && characters[index - 2] == ".") {
                var next = index + 1
                while next < characters.count, characters[next] == " " { next += 1 }
                if next == characters.count || (next > index + 1 && (characters[next].isUppercase || characters[next].isNumber || "([`\"'".contains(characters[next]))) {
                    end = index + 1
                    break
                }
            }
            index += 1
        }
        var out = String(characters[..<end])
        if out.count > limit {
            let cut = out.prefix(limit)
            out = String(cut[..<(cut.lastIndex(of: " ") ?? cut.endIndex)]) + "…"
        }
        return out
    }

    /// The words of a name written in camel case: "maxRangeKgM3" is max, Range, Kg, M, 3. A run of
    /// capitals is one word, except that its last capital starts the next word when small letters follow.
    static func words(_ name: String) -> [String] {
        var out: [String] = []
        var current = ""
        let characters = Array(name)
        for (index, character) in characters.enumerated() {
            let previous = index > 0 ? characters[index - 1] : " "
            let next = index + 1 < characters.count ? characters[index + 1] : " "
            var starts = false
            if character == "_" {
                if !current.isEmpty { out.append(current) }
                current = ""
                continue
            }
            if character.isNumber {
                starts = !previous.isNumber
            } else if character.isUppercase {
                starts = !previous.isUppercase || next.isLowercase
            } else {
                starts = previous.isNumber
            }
            if starts, !current.isEmpty {
                out.append(current)
                current = ""
            }
            current.append(character)
        }
        if !current.isEmpty { out.append(current) }
        return out
    }
}
