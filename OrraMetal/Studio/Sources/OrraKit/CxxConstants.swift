import Foundation

/// The numbers a C++ source writes as expressions: a literal, sums, products and shifts of them, the largest
/// value a type holds, and a name the same source declares constant. Anything else has no value here, and the
/// caller keeps the words as written: a limit is never guessed.
struct CxxConstants {
    struct Value: Equatable {
        var number: Double
        /// Whether it is only the largest or the smallest number its type can hold.
        var typeLimit = false
    }

    let source: CxxSource
    /// Where each constant is given its value, by name. A name may be declared in more than one place.
    private let named: [String: [Range<Int>]]

    init(_ source: CxxSource) {
        self.source = source
        named = CxxConstants.definitions(in: source)
    }

    func value(_ range: Range<Int>) -> Value? {
        evaluate(range, depth: 0)
    }

    /// The text a range stands for: a string written out, or a constant that is one.
    func text(_ range: Range<Int>) -> String? {
        if let literal = source.literal(range) { return literal }
        guard let last = range.last, let name = source.word(last), let places = named[name] else { return nil }
        let texts = places.compactMap { source.literal($0) }
        return texts.count == places.count && Set(texts).count == 1 ? texts[0] : nil
    }

    /// Whether the source gives a name a value anywhere.
    func knows(_ name: String) -> Bool { named[name] != nil }

    private func evaluate(_ range: Range<Int>, depth: Int) -> Value? {
        guard !range.isEmpty, depth < 8 else { return nil }
        var at = range.lowerBound
        guard let value = shifted(&at, range.upperBound, depth), at == range.upperBound else { return nil }
        return value
    }

    /// `<<` and `>>` arrive as two marks each, since elsewhere the same marks close templates.
    private func shifted(_ at: inout Int, _ end: Int, _ depth: Int) -> Value? {
        guard var left = summed(&at, end, depth) else { return nil }
        while at + 1 < end, source.tokens[at].end == source.tokens[at + 1].start {
            let up = source.isMark(at, "<") && source.isMark(at + 1, "<")
            let down = source.isMark(at, ">") && source.isMark(at + 1, ">")
            guard up || down else { break }
            at += 2
            guard let right = summed(&at, end, depth), right.number >= 0, right.number < 64 else { return nil }
            left = Value(number: up ? left.number * pow(2, right.number) : (left.number / pow(2, right.number)).rounded(.down))
        }
        return left
    }

    private func summed(_ at: inout Int, _ end: Int, _ depth: Int) -> Value? {
        guard var left = multiplied(&at, end, depth) else { return nil }
        while at < end, source.isMark(at, "+") || source.isMark(at, "-") {
            let plus = source.isMark(at, "+")
            at += 1
            guard let right = multiplied(&at, end, depth) else { return nil }
            left = Value(number: plus ? left.number + right.number : left.number - right.number)
        }
        return left
    }

    private func multiplied(_ at: inout Int, _ end: Int, _ depth: Int) -> Value? {
        guard var left = signed(&at, end, depth) else { return nil }
        while at < end, source.isMark(at, "*") || source.isMark(at, "/") {
            let times = source.isMark(at, "*")
            at += 1
            guard let right = signed(&at, end, depth), times || right.number != 0 else { return nil }
            left = Value(number: times ? left.number * right.number : left.number / right.number)
        }
        return left
    }

    private func signed(_ at: inout Int, _ end: Int, _ depth: Int) -> Value? {
        guard at < end else { return nil }
        if source.isMark(at, "-") || source.isMark(at, "+") {
            let minus = source.isMark(at, "-")
            at += 1
            guard let inner = signed(&at, end, depth) else { return nil }
            return minus ? Value(number: -inner.number, typeLimit: inner.typeLimit) : inner
        }
        return single(&at, end, depth)
    }

    private func single(_ at: inout Int, _ end: Int, _ depth: Int) -> Value? {
        guard at < end else { return nil }
        if source.isMark(at, "::") { at += 1 }
        guard at < end else { return nil }
        switch source.tokens[at].kind {
        case .number:
            at += 1
            return CxxSource.number(source.string(at - 1)).map { Value(number: $0) }
        case .mark:
            guard source.isMark(at, "("), let close = source.close(at), close < end else { return nil }
            let inner = evaluate((at + 1)..<close, depth: depth)
            at = close + 1
            return inner
        case .word:
            return namedValue(&at, end, depth)
        default:
            return nil
        }
    }

    /// The arithmetic types of the language itself, which may be written as a call: `float( kCount )`.
    private static let arithmetic: Set<String> = [
        "float", "double", "int", "unsigned", "long", "short", "size_t", "ptrdiff_t", "int8_t", "int16_t", "int32_t", "int64_t", "uint8_t", "uint16_t",
        "uint32_t", "uint64_t",
    ]

    private func namedValue(_ at: inout Int, _ end: Int, _ depth: Int) -> Value? {
        let first = source.string(at)
        // static_cast<float>( ... ) is the value inside it.
        if first.hasSuffix("_cast"), let open = source.afterAngles(at + 1), open < end, source.isMark(open, "("), let close = source.close(open), close < end {
            let inner = evaluate((open + 1)..<close, depth: depth)
            at = close + 1
            return inner
        }
        var last = at
        var name = first
        while last + 2 < end, source.isMark(last + 1, "::"), source.tokens[last + 2].kind == .word {
            last += 2
            name = source.string(last)
        }
        // std::numeric_limits<uint32_t>::max()
        if name == "numeric_limits", let after = source.afterAngles(last + 1), after + 3 < end + 1, source.isMark(after, "::"),
            let function = source.word(after + 1), source.isMark(after + 2, "("), let close = source.close(after + 2), close < end, close == after + 3,
            let type = (last + 2..<after - 1).reversed().compactMap({ source.word($0) }).first,
            let limit = CxxConstants.limit(of: type, function)
        {
            at = close + 1
            return limit
        }
        if last == at, CxxConstants.arithmetic.contains(name), at + 1 < end, source.isMark(at + 1, "("), let close = source.close(at + 1), close < end {
            let inner = evaluate((at + 2)..<close, depth: depth)
            at = close + 1
            return inner
        }
        // A plain name: one this source declares constant, wherever it does so, as long as it always says the same.
        if last + 1 < end, source.isMark(last + 1, "(") || source.isMark(last + 1, ".") || source.isMark(last + 1, "->") || source.isMark(last + 1, "[") {
            return nil
        }
        guard let places = named[name], !places.isEmpty else { return nil }
        var found: Value?
        for place in places {
            guard let value = evaluate(place, depth: depth + 1) else { return nil }
            if let found, found.number != value.number { return nil }
            found = value
        }
        at = last + 1
        return found
    }

    /// The largest and smallest numbers of the language's own types, as `std::numeric_limits` gives them.
    private static func limit(of type: String, _ function: String) -> Value? {
        let unsigned: [String: Double] = [
            "uint8_t": 255, "uint16_t": 65535, "uint32_t": 4_294_967_295, "unsigned": 4_294_967_295, "uint64_t": 18_446_744_073_709_551_615,
            "size_t": 18_446_744_073_709_551_615,
        ]
        let whole: [String: Double] = [
            "int8_t": 127, "int16_t": 32767, "int32_t": 2_147_483_647, "int": 2_147_483_647, "int64_t": 9_223_372_036_854_775_807,
            "ptrdiff_t": 9_223_372_036_854_775_807, "long": 9_223_372_036_854_775_807,
        ]
        let real: [String: (most: Double, tiny: Double, step: Double)] = [
            "float": (Double(Float.greatestFiniteMagnitude), Double(Float.leastNormalMagnitude), Double(Float.ulpOfOne)),
            "double": (Double.greatestFiniteMagnitude, Double.leastNormalMagnitude, Double.ulpOfOne),
        ]
        switch function {
        case "max":
            return (unsigned[type] ?? whole[type] ?? real[type]?.most).map { Value(number: $0, typeLimit: true) }
        case "lowest":
            if unsigned[type] != nil { return Value(number: 0, typeLimit: true) }
            return (whole[type].map { -$0 - 1 } ?? real[type].map { -$0.most }).map { Value(number: $0, typeLimit: true) }
        case "min":
            if unsigned[type] != nil { return Value(number: 0, typeLimit: true) }
            if let most = whole[type] { return Value(number: -most - 1, typeLimit: true) }
            return real[type].map { Value(number: $0.tiny) }
        case "epsilon":
            return real[type].map { Value(number: $0.step) }
        default:
            return nil
        }
    }

    /// Every place a source gives a name a value and says the name is constant: a statement with `const` or
    /// `constexpr` (or a macro that stands for one, which this engine names `..._CONST`), a `#define` of a
    /// plain name, and the members of an `enum`. A default written for a parameter is no constant, so nothing
    /// inside round brackets counts.
    private static func definitions(in source: CxxSource) -> [String: [Range<Int>]] {
        var out: [String: [Range<Int>]] = [:]
        let tokens = source.tokens
        var constant = false
        var index = 0
        while index < tokens.count {
            let token = tokens[index]
            if token.kind == .word {
                if source.isWord(index, "const") || source.isWord(index, "constexpr") {
                    constant = true
                } else if source.isWord(index, "enum") {
                    var open = index + 1
                    while open < tokens.count, open - index < 10, !source.isMark(open, "{"), !source.isMark(open, ";") { open += 1 }
                    if source.isMark(open, "{") {
                        for member in source.arguments(open) where member.count >= 3 && tokens[member.lowerBound].kind == .word && source.isMark(member.lowerBound + 1, "=") {
                            out[source.string(member.lowerBound), default: []].append((member.lowerBound + 2)..<member.upperBound)
                        }
                    }
                } else if token.end - token.start > 6 {
                    let name = source.string(index)
                    if name.hasSuffix("_CONST"), name == name.uppercased() { constant = true }
                }
                index += 1
                continue
            }
            guard token.kind == .mark else {
                index += 1
                continue
            }
            if source.isMark(index, ";") || source.isMark(index, "}") {
                constant = false
            } else if source.isMark(index, "#"), source.isWord(index + 1, "define"), index + 2 < tokens.count, tokens[index + 2].kind == .word,
                tokens[index + 2].line == token.line
            {
                let name = index + 2
                var end = name + 1
                while end < tokens.count, tokens[end].line == token.line { end += 1 }
                // A macro that takes arguments has its bracket hard against its name, and is no constant.
                if end > name + 1, !(source.isMark(name + 1, "(") && tokens[name + 1].start == tokens[name].end) {
                    out[source.string(name), default: []].append((name + 1)..<end)
                }
                index = end
                continue
            } else if constant, index >= 2, tokens[index - 1].kind == .word, source.isMark(index, "=") || source.isMark(index, "{") {
                let within = source.inside[index]
                let bracketed = within >= 0 && !source.isMark(Int(within), "{")
                let before = tokens[index - 2]
                let typed = before.kind == .word || source.isMark(index - 2, ">") || source.isMark(index - 2, "*") || source.isMark(index - 2, "&")
                    || source.isMark(index - 2, "::")
                if !bracketed, typed {
                    if source.isMark(index, "=") {
                        var end = index + 1
                        while end < tokens.count, !source.isMark(end, ";"), !source.isMark(end, ",") {
                            end = (source.close(end) ?? end) + 1
                        }
                        out[source.string(index - 1), default: []].append((index + 1)..<min(end, tokens.count))
                    } else if let close = source.close(index), source.isMark(close + 1, ";") {
                        out[source.string(index - 1), default: []].append((index + 1)..<close)
                    }
                }
                if source.isMark(index, "{") { constant = false }
            } else if source.isMark(index, "{") {
                constant = false
            }
            index += 1
        }
        return out
    }
}
