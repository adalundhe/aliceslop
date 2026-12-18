import Foundation

// The engine says a good deal about itself only in C++: which keys a config loader asks for, within what
// limits, under which names. Studio reads that as text. What follows turns a source file into tokens, with
// the comments gone and each string kept whole, so that a reader of loaders follows calls and brackets and is
// never misled by a brace inside a comment or a word inside a string. It knows the shape of the language and
// nothing of what a program means.

/// One token of C++ source: what sort of thing it is and where it stands.
struct CxxToken {
    enum Kind: UInt8 {
        /// A name or a keyword.
        case word
        case number
        /// A string literal. Its range is what is between the quotes.
        case text
        /// A character literal, quotes included.
        case character
        /// Punctuation: one mark, or one of the few pairs that mean one thing, such as `::` and `==`.
        case mark
    }

    var kind: Kind
    var start: Int32
    var end: Int32
    /// Counted from one.
    var line: Int32
}

/// A C++ source as tokens, with every bracket matched to its partner.
struct CxxSource {
    let bytes: [UInt8]
    private(set) var tokens: [CxxToken] = []
    /// For a bracket, the token that closes or opens it. Minus one for anything else, and for a bracket the
    /// source leaves open.
    private(set) var partner: [Int32] = []
    /// The opening bracket each token is directly inside. Minus one at the top of the file.
    private(set) var inside: [Int32] = []
    /// Whether every bracket found its partner. Where they did not, what was read after the break may be wrong.
    private(set) var balanced = true

    init(_ text: String) {
        bytes = Array(text.utf8)
        lex()
        pair()
    }

    // MARK: Reading tokens

    func isWord(_ index: Int, _ word: String) -> Bool {
        tokens.indices.contains(index) && tokens[index].kind == .word && holds(index, word)
    }

    func isMark(_ index: Int, _ mark: String) -> Bool {
        tokens.indices.contains(index) && tokens[index].kind == .mark && holds(index, mark)
    }

    private func holds(_ index: Int, _ text: String) -> Bool {
        let token = tokens[index]
        var at = Int(token.start)
        guard Int(token.end) - at == text.utf8.count else { return false }
        for byte in text.utf8 {
            if bytes[at] != byte { return false }
            at += 1
        }
        return true
    }

    /// Whether two tokens read the same.
    func same(_ first: Int, _ second: Int) -> Bool {
        guard tokens.indices.contains(first), tokens.indices.contains(second), tokens[first].kind == tokens[second].kind else { return false }
        return bytes[Int(tokens[first].start)..<Int(tokens[first].end)].elementsEqual(bytes[Int(tokens[second].start)..<Int(tokens[second].end)])
    }

    /// The name at a token, or nil when the token is not a word.
    func word(_ index: Int) -> String? {
        guard tokens.indices.contains(index), tokens[index].kind == .word else { return nil }
        return string(index)
    }

    /// A token as it reads. For a string that is what it holds, with its escapes undone.
    func string(_ index: Int) -> String {
        let token = tokens[index]
        let raw = String(decoding: bytes[Int(token.start)..<Int(token.end)], as: UTF8.self)
        guard token.kind == .text, raw.contains("\\") else { return raw }
        var out = ""
        var escaped = false
        for character in raw {
            if escaped {
                switch character {
                case "n": out.append("\n")
                case "t": out.append("\t")
                case "r": out.append("\r")
                case "0": out.append("\0")
                default: out.append(character)
                }
                escaped = false
            } else if character == "\\" {
                escaped = true
            } else {
                out.append(character)
            }
        }
        return out
    }

    /// The text of string literals written one after another, which the language joins into one. Nil when the
    /// range holds anything else.
    func literal(_ range: Range<Int>) -> String? {
        guard !range.isEmpty, range.allSatisfy({ tokens.indices.contains($0) && tokens[$0].kind == .text }) else { return nil }
        return range.map(string).joined()
    }

    /// A run of tokens as the source writes them, on one line and without the padding inside brackets.
    func written(_ range: Range<Int>) -> String {
        var out = ""
        var before: CxxToken?
        for index in range where tokens.indices.contains(index) {
            let token = tokens[index]
            let quoted = token.kind == .text
            if let before, Int(token.start) - (quoted ? 1 : 0) > Int(before.end) + (before.kind == .text ? 1 : 0) { out += " " }
            let body = String(decoding: bytes[Int(token.start)..<Int(token.end)], as: UTF8.self)
            out += quoted ? "\"" + body + "\"" : body
            before = token
        }
        return out.replacingOccurrences(of: "( ", with: "(").replacingOccurrences(of: " )", with: ")")
    }

    /// The token that closes the bracket opened at `open`.
    func close(_ open: Int) -> Int? {
        guard partner.indices.contains(open), partner[open] > Int32(open) else { return nil }
        return Int(partner[open])
    }

    /// The token that opens the bracket closed at `close`.
    func open(_ close: Int) -> Int? {
        guard partner.indices.contains(close), partner[close] >= 0, partner[close] < Int32(close) else { return nil }
        return Int(partner[close])
    }

    /// What is between the brackets opened at `open`, cut at each comma that is not inside brackets of its own.
    func arguments(_ open: Int) -> [Range<Int>] {
        guard let close = close(open) else { return [] }
        var out: [Range<Int>] = []
        var start = open + 1
        var at = open + 1
        while at < close {
            if let skip = self.close(at) {
                at = skip + 1
            } else {
                if isMark(at, ",") {
                    out.append(start..<at)
                    start = at + 1
                }
                at += 1
            }
        }
        if start < close { out.append(start..<close) }
        return out
    }

    /// The token after the angle brackets opened at `open`, as in `requireVec3As<simd_float3>(`. Angle brackets
    /// are also the signs for less and greater, so they are matched only where a caller knows they are brackets.
    func afterAngles(_ open: Int, limit: Int = 48) -> Int? {
        guard isMark(open, "<") else { return nil }
        var depth = 0
        var at = open
        while at < tokens.count, at - open < limit {
            if isMark(at, "<") {
                depth += 1
            } else if isMark(at, ">") {
                depth -= 1
                if depth == 0 { return at + 1 }
            } else if isMark(at, ";") || isMark(at, "{") {
                return nil
            }
            at += 1
        }
        return nil
    }

    /// A C++ number as written: `0.f`, `500.f`, `1024u`, `-1.0e6`, `1'000'000`, `0xFFu`. Nil for anything else.
    static func number(_ text: String) -> Double? {
        var literal = text.replacingOccurrences(of: "'", with: "").lowercased()
        if literal.hasPrefix("0x") || literal.hasPrefix("0b") {
            let radix = literal.hasPrefix("0x") ? 16 : 2
            literal.removeFirst(2)
            while let last = literal.last, "ulz".contains(last) { literal.removeLast() }
            return UInt64(literal, radix: radix).map { Double($0) }
        }
        while let last = literal.last, "fulz".contains(last), literal.count > 1 { literal.removeLast() }
        if literal.hasSuffix(".") { literal += "0" }
        if literal.hasPrefix(".") { literal = "0" + literal }
        guard let first = literal.first, first.isNumber, literal.allSatisfy({ $0.isNumber || ".e+-".contains($0) }), let value = Double(literal),
            value.isFinite
        else { return nil }
        return value
    }

    // MARK: Making tokens

    private mutating func lex() {
        let count = bytes.count
        var at = 0
        var line: Int32 = 1
        tokens.reserveCapacity(count / 5)
        func letter(_ byte: UInt8) -> Bool { (byte >= 65 && byte <= 90) || (byte >= 97 && byte <= 122) || byte == 95 }
        func digit(_ byte: UInt8) -> Bool { byte >= 48 && byte <= 57 }
        let quote = UInt8(ascii: "\""), tick = UInt8(ascii: "'"), slash = UInt8(ascii: "/"), star = UInt8(ascii: "*")
        let back = UInt8(ascii: "\\"), dot = UInt8(ascii: "."), newline = UInt8(ascii: "\n")

        while at < count {
            let byte = bytes[at]
            if byte == newline {
                line += 1
                at += 1
            } else if byte == 0x20 || byte == 0x09 || byte == 0x0d || byte == 0x0c || byte == 0x0b {
                at += 1
            } else if byte == slash, at + 1 < count, bytes[at + 1] == slash {
                while at < count, bytes[at] != newline { at += 1 }
            } else if byte == slash, at + 1 < count, bytes[at + 1] == star {
                at += 2
                while at < count, !(bytes[at] == star && at + 1 < count && bytes[at + 1] == slash) {
                    if bytes[at] == newline { line += 1 }
                    at += 1
                }
                at = min(at + 2, count)
            } else if byte == quote {
                let started = line
                let start = at + 1
                at += 1
                while at < count, bytes[at] != quote {
                    if bytes[at] == back { at += 1 }
                    if at < count, bytes[at] == newline { line += 1 }
                    at += 1
                }
                tokens.append(CxxToken(kind: .text, start: Int32(start), end: Int32(min(at, count)), line: started))
                at = min(at + 1, count)
            } else if byte == tick {
                // A character literal, unless nothing closes it on this line, in which case it is only a mark.
                var end = at + 1
                if end < count, bytes[end] == back { end += 2 } else { end += 1 }
                while end < count, bytes[end] != tick, bytes[end] != newline, end - at < 12 { end += 1 }
                if end < count, bytes[end] == tick {
                    tokens.append(CxxToken(kind: .character, start: Int32(at), end: Int32(end + 1), line: line))
                    at = end + 1
                } else {
                    tokens.append(CxxToken(kind: .mark, start: Int32(at), end: Int32(at + 1), line: line))
                    at += 1
                }
            } else if digit(byte) || (byte == dot && at + 1 < count && digit(bytes[at + 1])) {
                let start = at
                let hex = byte == 48 && at + 1 < count && (bytes[at + 1] | 0x20) == 120
                at += 1
                while at < count {
                    let next = bytes[at]
                    if digit(next) || letter(next) || next == dot {
                        // The sign of an exponent belongs to the number: 1e-6, 0x1p+3.
                        let lowered = next | 0x20
                        let exponent = hex ? lowered == 112 : lowered == 101
                        if exponent, at + 1 < count, bytes[at + 1] == 43 || bytes[at + 1] == 45 { at += 1 }
                        at += 1
                    } else if next == tick, at + 1 < count, digit(bytes[at + 1]) || letter(bytes[at + 1]) {
                        at += 1
                    } else {
                        break
                    }
                }
                tokens.append(CxxToken(kind: .number, start: Int32(start), end: Int32(at), line: line))
            } else if letter(byte) {
                let start = at
                while at < count, letter(bytes[at]) || digit(bytes[at]) { at += 1 }
                if at < count, bytes[at] == quote, at - start <= 3 {
                    // A prefix of a string: u8"...", L"...", and the raw form R"tag(...)tag".
                    let prefix = String(decoding: bytes[start..<at], as: UTF8.self)
                    if prefix.hasSuffix("R"), ["R", "u8R", "uR", "UR", "LR"].contains(prefix) {
                        var open = at + 1
                        while open < count, bytes[open] != UInt8(ascii: "("), bytes[open] != newline, open - at < 20 { open += 1 }
                        if open < count, bytes[open] == UInt8(ascii: "(") {
                            let closing = [UInt8(ascii: ")")] + bytes[(at + 1)..<open] + [quote]
                            let started = line
                            var end = open + 1
                            while end + closing.count <= count, !bytes[end..<(end + closing.count)].elementsEqual(closing) {
                                if bytes[end] == newline { line += 1 }
                                end += 1
                            }
                            tokens.append(CxxToken(kind: .text, start: Int32(open + 1), end: Int32(min(end, count)), line: started))
                            at = min(end + closing.count, count)
                            continue
                        }
                    }
                    if ["u8", "u", "U", "L"].contains(prefix) { continue }
                }
                tokens.append(CxxToken(kind: .word, start: Int32(start), end: Int32(at), line: line))
            } else {
                var length = 1
                if at + 1 < count {
                    let next = bytes[at + 1]
                    let equals = UInt8(ascii: "=")
                    switch byte {
                    case UInt8(ascii: ":"): if next == byte { length = 2 }
                    case UInt8(ascii: "-"): if next == UInt8(ascii: ">") || next == byte || next == equals { length = 2 }
                    case UInt8(ascii: "="), UInt8(ascii: "!"), UInt8(ascii: "<"), UInt8(ascii: ">"), UInt8(ascii: "*"), UInt8(ascii: "/"), UInt8(ascii: "%"), UInt8(ascii: "^"):
                        if next == equals { length = 2 }
                    case UInt8(ascii: "+"), UInt8(ascii: "&"), UInt8(ascii: "|"): if next == byte || next == equals { length = 2 }
                    default: break
                    }
                }
                tokens.append(CxxToken(kind: .mark, start: Int32(at), end: Int32(at + length), line: line))
                at += length
            }
        }
    }

    /// Matches the brackets. A source may open the same function once under `#if` and again under `#else`, and
    /// close it only once. So each branch starts from what was open before the `#if`, and what the last branch
    /// leaves open goes on after the `#endif`.
    private mutating func pair() {
        partner = Array(repeating: -1, count: tokens.count)
        inside = Array(repeating: -1, count: tokens.count)
        var open: [Int32] = []
        var branches: [[Int32]] = []
        for index in tokens.indices {
            let token = tokens[index]
            inside[index] = open.last ?? -1
            guard token.kind == .mark, token.end - token.start == 1 else { continue }
            let byte = bytes[Int(token.start)]
            switch byte {
            case UInt8(ascii: "#"):
                if isWord(index + 1, "if") || isWord(index + 1, "ifdef") || isWord(index + 1, "ifndef") {
                    branches.append(open)
                } else if isWord(index + 1, "else") || isWord(index + 1, "elif") {
                    if let before = branches.last { open = before }
                } else if isWord(index + 1, "endif"), !branches.isEmpty {
                    branches.removeLast()
                }
            case UInt8(ascii: "("), UInt8(ascii: "["), UInt8(ascii: "{"):
                open.append(Int32(index))
            case UInt8(ascii: ")"), UInt8(ascii: "]"), UInt8(ascii: "}"):
                let wanted: UInt8 = byte == UInt8(ascii: ")") ? UInt8(ascii: "(") : byte == UInt8(ascii: "]") ? UInt8(ascii: "[") : UInt8(ascii: "{")
                // A closer that does not match what is open closes the nearest bracket of its own kind, if there is one.
                guard let found = open.lastIndex(where: { bytes[Int(tokens[Int($0)].start)] == wanted }) else {
                    balanced = false
                    continue
                }
                if found != open.count - 1 { balanced = false }
                let opener = open[found]
                open.removeSubrange(found...)
                partner[index] = opener
                partner[Int(opener)] = Int32(index)
                inside[index] = open.last ?? -1
            default:
                break
            }
        }
        if !open.isEmpty { balanced = false }
    }
}
