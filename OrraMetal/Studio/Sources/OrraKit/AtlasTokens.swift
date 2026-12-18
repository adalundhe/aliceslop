import Foundation

// The first half of the Atlas reader: a file's bytes become tokens. Comments are set aside for summaries,
// literals become single tokens, directives are taken out, and the branches of conditionals that are known
// not to be compiled as C++ are dropped. `AtlasReader.swift` says in full what the reader understands.

enum AtlasTokenKind: UInt8 {
    case word, number, text, mark, ifUnknown, ifTaken, ifSkipped, otherwise, endIf, include
}

struct AtlasToken {
    var start: Int32
    var end: Int32
    var line: Int32
    var kind: AtlasTokenKind
}

/// The marks the reader tells apart, as the bytes of each packed into a number.
enum AtlasMark {
    static func code(_ text: StaticString) -> UInt32 {
        var value: UInt32 = 0
        for index in 0..<text.utf8CodeUnitCount { value |= UInt32(text.utf8Start[index]) << UInt32(8 * index) }
        return value
    }
    static let openBrace = code("{"), closeBrace = code("}"), openParen = code("("), closeParen = code(")")
    static let openSquare = code("["), closeSquare = code("]"), openAttribute = code("[["), closeAttribute = code("]]")
    static let less = code("<"), greater = code(">"), shiftRight = code(">>")
    static let semicolon = code(";"), comma = code(","), colon = code(":"), scope = code("::"), equal = code("=")
    static let star = code("*"), amp = code("&"), ampAmp = code("&&"), caret = code("^"), tilde = code("~")
    static let dot = code("."), arrow = code("->"), minus = code("-"), plus = code("+")
}

enum AtlasScopeKind { case namespace, type, function, block }

struct AtlasScope {
    var kind: AtlasScopeKind
    var name = ""
    /// The declaration its fields go to, or -1.
    var declaration = -1
    var isPublic = true
    var keyword = ""
    var membersAtOpen = 0
}

/// One reading of one file. It lives for the length of `AtlasReader.read` and no longer, because it
/// reads the file's bytes in place.
final class AtlasPass {
    let source: UnsafeBufferPointer<UInt8>
    /// Where the file's first byte is.
    let base: UnsafePointer<UInt8>
    let hooks: [String]
    var facts = AtlasFacts()

    var tokens: [AtlasToken] = []
    var comments: [(start: Int32, end: Int32, line: Int32, endLine: Int32)] = []
    var ownCommentEnding: [Int32: Int] = [:]
    var trailingComment: [Int32: Int] = [:]

    var scopes: [AtlasScope] = []
    var namespace = ""
    var outer = ""
    var afterType: (name: String, at: Int) = ("", -1)
    /// In a function: a name and the tokens of the type it was declared with.
    var locals: [(name: Int, typeFrom: Int, typeTo: Int)] = []
    var watching = false
    var seenUses = Set<String>()
    var seenMentions = Set<String>()
    var seenChains = Set<String>()
    /// The last lines of the comments that are about the declaration after them.
    var attachedComments = Set<Int32>()

    /// Nil for an empty file, which has nothing to read.
    init?(_ source: UnsafeBufferPointer<UInt8>, hooks: [String]) {
        guard let base = source.baseAddress, !source.isEmpty else { return nil }
        self.source = source
        self.base = base
        self.hooks = hooks
    }

    func run() {
        tokenize()
        dropUntaken()
        noteHooks()
        structure()
        noteLiterals()
        tieKeys()
        dropTemplateParameters()
        notePathsNotWritten()
        facts.summary = fileSummary()
    }

    // MARK: Tokens

    static func isNameStart(_ byte: UInt8) -> Bool {
        (byte >= 0x41 && byte <= 0x5a) || (byte >= 0x61 && byte <= 0x7a) || byte == 0x5f || byte == 0x24 || byte >= 0x80
    }

    static func isDigit(_ byte: UInt8) -> Bool { byte >= 0x30 && byte <= 0x39 }

    static func isNameByte(_ byte: UInt8) -> Bool { isNameStart(byte) || isDigit(byte) }

    func tokenize() {
        let count = source.count
        tokens.reserveCapacity(count / 5 + 16)
        var at = 0
        var line: Int32 = 1
        var lineHasCode = false
        func add(_ kind: AtlasTokenKind, _ start: Int, _ end: Int, _ line: Int32) {
            tokens.append(AtlasToken(start: Int32(start), end: Int32(end), line: line, kind: kind))
        }
        func keep(_ start: Int, _ end: Int, _ first: Int32, _ last: Int32) {
            comments.append((Int32(start), Int32(end), first, last))
            if lineHasCode { trailingComment[first] = comments.count - 1 } else { ownCommentEnding[last] = comments.count - 1 }
        }
        while at < count {
            let byte = source[at]
            if byte == 0x0a {
                line += 1
                lineHasCode = false
                at += 1
            } else if byte == 0x20 || byte == 0x09 || byte == 0x0d || byte == 0x0c || byte == 0x0b {
                at += 1
            } else if byte == 0x2f, at + 1 < count, source[at + 1] == 0x2f {
                let start = at
                while at < count, source[at] != 0x0a { at += 1 }
                keep(start, at, line, line)
            } else if byte == 0x2f, at + 1 < count, source[at + 1] == 0x2a {
                let start = at
                let first = line
                at += 2
                while at < count, !(source[at] == 0x2a && at + 1 < count && source[at + 1] == 0x2f) {
                    if source[at] == 0x0a { line += 1 }
                    at += 1
                }
                at = min(count, at + 2)
                keep(start, at, first, line)
            } else if byte == 0x23, !lineHasCode {
                at = directive(at, &line)
            } else if byte == 0x22 {
                let start = at
                let first = line
                var raw = false
                if let last = tokens.last, last.kind == .word, Int(last.end) == at, source[at - 1] == 0x52 {
                    // R"delimiter( ... )delimiter"
                    var open = at + 1
                    while open < count, open - at <= 17, source[open] != 0x28, source[open] != 0x0a { open += 1 }
                    if open < count, source[open] == 0x28 {
                        raw = true
                        tokens.removeLast()
                        let delimiter = Array(source[(at + 1)..<open])
                        at = open + 1
                        scan: while at < count {
                            if source[at] == 0x0a { line += 1 }
                            if source[at] == 0x29, at + delimiter.count + 1 < count, source[at + delimiter.count + 1] == 0x22 {
                                var same = true
                                for index in 0..<delimiter.count where source[at + 1 + index] != delimiter[index] { same = false }
                                if same {
                                    at += delimiter.count + 2
                                    break scan
                                }
                            }
                            at += 1
                        }
                    }
                }
                if !raw {
                    at += 1
                    while at < count, source[at] != 0x22, source[at] != 0x0a {
                        at += source[at] == 0x5c && at + 1 < count && source[at + 1] != 0x0a ? 2 : 1
                    }
                    if at < count, source[at] == 0x22 { at += 1 }
                }
                add(.text, start, at, first)
                lineHasCode = true
            } else if byte == 0x27 {
                // A character literal closes within a few bytes on its own line; anything else is a stray mark.
                var close = at + 1
                while close < count, close - at < 12, source[close] != 0x27, source[close] != 0x0a {
                    close += source[close] == 0x5c ? 2 : 1
                }
                if close < count, source[close] == 0x27, close > at + 1 {
                    add(.text, at, close + 1, line)
                    at = close + 1
                } else {
                    add(.mark, at, at + 1, line)
                    at += 1
                }
                lineHasCode = true
            } else if AtlasPass.isDigit(byte) || (byte == 0x2e && at + 1 < count && AtlasPass.isDigit(source[at + 1])) {
                let start = at
                at += 1
                while at < count {
                    let next = source[at]
                    if AtlasPass.isNameByte(next) || next == 0x2e {
                        at += 1
                    } else if next == 0x27, at + 1 < count, AtlasPass.isNameByte(source[at + 1]) {
                        at += 2
                    } else if next == 0x2b || next == 0x2d, [0x65, 0x45, 0x70, 0x50].contains(source[at - 1]) {
                        at += 1
                    } else {
                        break
                    }
                }
                add(.number, start, at, line)
                lineHasCode = true
            } else if AtlasPass.isNameStart(byte) {
                let start = at
                at += 1
                while at < count, AtlasPass.isNameByte(source[at]) { at += 1 }
                add(.word, start, at, line)
                lineHasCode = true
            } else {
                var length = 1
                if at + 1 < count {
                    let next = source[at + 1]
                    let third: UInt8 = at + 2 < count ? source[at + 2] : 0
                    switch (byte, next) {
                    case (0x3c, 0x3d) where third == 0x3e, (0x3c, 0x3c) where third == 0x3d, (0x3e, 0x3e) where third == 0x3d,
                        (0x2e, 0x2e) where third == 0x2e:
                        length = 3
                    case (0x3a, 0x3a), (0x2d, 0x3e), (0x5b, 0x5b), (0x5d, 0x5d), (0x3c, 0x3d), (0x3e, 0x3d), (0x3d, 0x3d), (0x21, 0x3d),
                        (0x26, 0x26), (0x7c, 0x7c), (0x3c, 0x3c), (0x3e, 0x3e), (0x2b, 0x3d), (0x2d, 0x3d), (0x2a, 0x3d), (0x2f, 0x3d),
                        (0x7c, 0x3d), (0x26, 0x3d), (0x5e, 0x3d), (0x25, 0x3d), (0x2b, 0x2b), (0x2d, 0x2d):
                        length = 2
                    default:
                        break
                    }
                }
                add(.mark, at, at + length, line)
                at += length
                lineHasCode = true
            }
        }
    }

    /// Reads a directive that starts at `at` and returns where its last line ends.
    func directive(_ start: Int, _ line: inout Int32) -> Int {
        let count = source.count
        let first = line
        var at = start + 1
        while at < count, source[at] == 0x20 || source[at] == 0x09 { at += 1 }
        let wordStart = at
        while at < count, AtlasPass.isNameByte(source[at]) { at += 1 }
        let word = String(decoding: source[wordStart..<at], as: UTF8.self)
        let restStart = at
        while at < count, source[at] != 0x0a {
            // A line that ends with a backslash goes on.
            if source[at] == 0x5c, at + 1 < count, source[at + 1] == 0x0a {
                line += 1
                at += 1
            }
            at += 1
        }
        switch word {
        case "include", "import":
            var open = restStart
            while open < at, source[open] == 0x20 || source[open] == 0x09 { open += 1 }
            if open < at, source[open] == 0x22 {
                var close = open + 1
                while close < at, source[close] != 0x22 { close += 1 }
                tokens.append(AtlasToken(start: Int32(open + 1), end: Int32(close), line: first, kind: .include))
            }
        case "if", "ifdef", "ifndef":
            // Whether the branch is compiled as C++ can be told only for the shader's side, which never is.
            var text: [UInt8] = []
            var index = restStart
            while index < at, !(source[index] == 0x2f && index + 1 < at && (source[index + 1] == 0x2f || source[index + 1] == 0x2a)) {
                if source[index] != 0x20, source[index] != 0x09 { text.append(source[index]) }
                index += 1
            }
            let condition = String(decoding: text, as: UTF8.self)
            let shader = AtlasForms.shaderSide
            var kind = AtlasTokenKind.ifUnknown
            if word == "ifdef", condition == shader {
                kind = .ifSkipped
            } else if word == "ifndef", condition == shader {
                kind = .ifTaken
            } else if word == "if" {
                if condition == "defined(\(shader))" || condition == "defined\(shader)" || condition == "0" { kind = .ifSkipped }
                if condition == "!defined(\(shader))" || condition == "!defined\(shader)" || condition == "1" { kind = .ifTaken }
            }
            tokens.append(AtlasToken(start: Int32(start), end: Int32(start), line: first, kind: kind))
        case "else", "elif", "elifdef", "elifndef":
            tokens.append(AtlasToken(start: Int32(start), end: Int32(start), line: first, kind: .otherwise))
        case "endif":
            tokens.append(AtlasToken(start: Int32(start), end: Int32(start), line: first, kind: .endIf))
        default:
            break
        }
        return at
    }

    /// Takes out the branches that are known not to be compiled as C++, with the marks of the conditionals
    /// so decided. What is left has marks only for the conditionals that cannot be decided.
    func dropUntaken() {
        guard tokens.contains(where: { $0.kind == .ifSkipped || $0.kind == .ifTaken }) else { return }
        enum Branch { case unknown, taken, skipped, done, dead }
        var out: [AtlasToken] = []
        out.reserveCapacity(tokens.count)
        var stack: [Branch] = []
        var keeping = [true]
        for token in tokens {
            switch token.kind {
            case .ifUnknown, .ifTaken, .ifSkipped:
                if keeping.last == false {
                    stack.append(.dead)
                    keeping.append(false)
                } else if token.kind == .ifUnknown {
                    stack.append(.unknown)
                    keeping.append(true)
                    out.append(token)
                } else {
                    stack.append(token.kind == .ifTaken ? .taken : .skipped)
                    keeping.append(token.kind == .ifTaken)
                }
            case .otherwise:
                guard let branch = stack.last else { continue }
                if branch == .unknown {
                    out.append(token)
                } else if branch == .skipped {
                    stack[stack.count - 1] = .taken
                    keeping[keeping.count - 1] = true
                } else if branch == .taken {
                    stack[stack.count - 1] = .done
                    keeping[keeping.count - 1] = false
                }
            case .endIf:
                guard let branch = stack.popLast() else { continue }
                keeping.removeLast()
                if branch == .unknown { out.append(token) }
            default:
                if keeping.last == true { out.append(token) }
            }
        }
        tokens = out
    }

    // MARK: Reading tokens

    @inline(__always) func mark(_ index: Int) -> UInt32 {
        let token = tokens[index]
        guard token.kind == .mark else { return 0 }
        var value: UInt32 = 0
        var shift: UInt32 = 0
        var at = Int(token.start)
        while at < Int(token.end) {
            value |= UInt32(source[at]) << shift
            shift += 8
            at += 1
        }
        return value
    }

    @inline(__always) func isWord(_ index: Int) -> Bool { tokens[index].kind == .word }

    func word(_ index: Int, _ text: StaticString) -> Bool {
        let token = tokens[index]
        guard token.kind == .word, Int(token.end - token.start) == text.utf8CodeUnitCount else { return false }
        return memcmp(base + Int(token.start), text.utf8Start, text.utf8CodeUnitCount) == 0
    }

    func string(_ index: Int) -> String {
        let token = tokens[index]
        return String(decoding: source[Int(token.start)..<Int(token.end)], as: UTF8.self)
    }

    func sameText(_ first: Int, _ second: Int) -> Bool {
        let one = tokens[first], other = tokens[second]
        guard one.end - one.start == other.end - other.start else { return false }
        return memcmp(base + Int(one.start), base + Int(other.start), Int(one.end - one.start)) == 0
    }

    func startsUpper(_ index: Int) -> Bool {
        let byte = source[Int(tokens[index].start)]
        return byte >= 0x41 && byte <= 0x5a
    }

    /// The source from one token up to another, with one space wherever the source had any between two tokens.
    func text(_ from: Int, _ to: Int) -> String {
        guard from < to else { return "" }
        var out: [UInt8] = []
        var previous: Int32 = -1
        for index in from..<to {
            let token = tokens[index]
            guard token.kind == .word || token.kind == .number || token.kind == .text || token.kind == .mark else { continue }
            if previous >= 0, token.start > previous { out.append(0x20) }
            out.append(contentsOf: source[Int(token.start)..<Int(token.end)])
            previous = token.end
        }
        return String(decoding: out, as: UTF8.self)
    }

    func isClassKey(_ index: Int) -> Bool { word(index, "struct") || word(index, "class") || word(index, "union") }

    func isSpecifier(_ index: Int) -> Bool {
        guard isWord(index) else { return false }
        return word(index, "static") || word(index, "inline") || word(index, "constexpr") || word(index, "constinit")
            || word(index, "consteval") || word(index, "mutable") || word(index, "thread_local") || word(index, "extern")
            || word(index, "virtual") || word(index, "explicit") || word(index, "typename") || word(index, "volatile")
    }

    /// Words that take parentheses without being the name of a function being declared.
    func isNotFunction(_ index: Int) -> Bool {
        guard isWord(index) else { return false }
        return word(index, "static_assert") || isNotCall(index) || word(index, "noexcept") || word(index, "requires")
            || word(index, "sizeof") || word(index, "alignof") || word(index, "if") || word(index, "for") || word(index, "while")
            || word(index, "switch") || word(index, "return") || word(index, "catch") || word(index, "throw")
    }

    /// Words whose parentheses belong to the type or the attributes, not to a parameter list.
    func isNotCall(_ index: Int) -> Bool {
        guard isWord(index) else { return false }
        return word(index, "alignas") || word(index, "decltype") || word(index, "__attribute__") || word(index, "__declspec")
    }

    /// How a mark changes the depth of round, square and curly brackets.
    @inline(__always) func depthChange(_ code: UInt32) -> Int {
        switch code {
        case AtlasMark.openParen, AtlasMark.openSquare, AtlasMark.openBrace: return 1
        case AtlasMark.closeParen, AtlasMark.closeSquare, AtlasMark.closeBrace: return -1
        case AtlasMark.openAttribute: return 2
        case AtlasMark.closeAttribute: return -2
        default: return 0
        }
    }

    /// The token that closes the bracket at `index`, before `end`.
    func closing(_ index: Int, _ end: Int) -> Int? {
        var depth = 0
        var at = index
        while at < end {
            depth += depthChange(mark(at))
            if depth <= 0 { return at > index || depth < 0 ? at : nil }
            at += 1
        }
        return nil
    }

    /// The `>` that closes the `<` at `index`, before `end`: nested angles are counted and brackets skipped whole.
    func closingAngle(_ index: Int, _ end: Int) -> Int? {
        var depth = 0
        var at = index
        while at < end {
            let code = mark(at)
            if code == AtlasMark.less {
                depth += 1
            } else if code == AtlasMark.greater {
                depth -= 1
                if depth == 0 { return at }
            } else if code == AtlasMark.shiftRight {
                depth -= 2
                if depth <= 0 { return at }
            } else if code == AtlasMark.openParen || code == AtlasMark.openSquare || code == AtlasMark.openBrace {
                guard let close = closing(at, end) else { return nil }
                at = close
            } else if code == AtlasMark.semicolon || code == AtlasMark.closeParen || code == AtlasMark.closeSquare || code == AtlasMark.closeBrace {
                return nil
            }
            at += 1
        }
        return nil
    }

    // MARK: Comments

    func commentAbove(_ line: Int32) -> String {
        var parts: [String] = []
        var at = line - 1
        while let index = ownCommentEnding[at] {
            let comment = comments[index]
            parts.append(String(decoding: source[Int(comment.start)..<Int(comment.end)], as: UTF8.self))
            at = comment.line - 1
        }
        return parts.isEmpty ? "" : AtlasReader.paragraph(parts.reversed().joined(separator: "\n"))
    }

    func commentAfter(_ line: Int32) -> String {
        guard let index = trailingComment[line] else { return "" }
        let comment = comments[index]
        return AtlasReader.paragraph(String(decoding: source[Int(comment.start)..<Int(comment.end)], as: UTF8.self))
    }

    /// Marks the comment before a declaration as the declaration's own. One with an empty line between is
    /// still the declaration's when it introduces a config struct, as the headings of this codebase do.
    func attachComment(before statement: Int, isConfig: Bool) {
        guard startsLine(statement) else { return }
        let start = tokens[statement].start
        let previous = statement > 0 ? tokens[statement - 1].end : 0
        // The comments are in order, so the last one before the statement is found by halving.
        var low = 0
        var high = comments.count
        while low < high {
            let middle = (low + high) / 2
            if comments[middle].end <= start { low = middle + 1 } else { high = middle }
        }
        guard low > 0, comments[low - 1].start >= previous else { return }
        let last = comments[low - 1].endLine
        if last == tokens[statement].line - 1 || isConfig { attachedComments.insert(last) }
    }

    /// What the file says it is: the first comment at the left margin, near its top, that is about the file
    /// and not about the one declaration after it.
    private func fileSummary() -> String {
        var index = 0
        while index < comments.count, comments[index].line <= 220 {
            let first = comments[index]
            guard ownCommentEnding[first.endLine] == index, first.start == 0 || source[Int(first.start) - 1] == 0x0a else {
                index += 1
                continue
            }
            var last = index
            while last + 1 < comments.count, comments[last + 1].line == comments[last].endLine + 1, ownCommentEnding[comments[last + 1].endLine] == last + 1 { last += 1 }
            if !attachedComments.contains(comments[last].endLine) {
                let found = SystemsCatalog.purpose(of: String(decoding: source[Int(first.start)..<Int(comments[last].end)], as: UTF8.self))
                if !found.isEmpty { return found }
            }
            index = last + 1
        }
        return ""
    }

    /// Whether a token is the first on its line. A comment above a line is about what starts that line.
    func startsLine(_ index: Int) -> Bool { index == 0 || tokens[index - 1].line != tokens[index].line }

    func both(_ above: String, _ after: String) -> String {
        above.isEmpty ? after : after.isEmpty ? above : above + " " + after
    }

    func unread(_ line: Int32, _ what: String, _ text: String) {
        facts.unread.append(AtlasFacts.Unread(line: Int(line), what: what, text: String(text.prefix(96))))
    }
}
