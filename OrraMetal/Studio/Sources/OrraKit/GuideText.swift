import Foundation

/// Reads the small things a guide writes in a table: its cells, the keys in one, a number, a range, a default.
enum GuideText {
    // MARK: Cells

    /// The cells of a table's row. A stroke inside code type does not end a cell, nor does one written `\|`.
    static func cells(_ line: Substring) -> [String] {
        let balanced = line.filter { $0 == "`" }.count % 2 == 0
        var out: [String] = []
        var cell = ""
        var code = false
        var escaped = false
        for character in line.trimmingCharacters(in: .whitespaces).dropFirst() {
            if escaped {
                if character != "|" { cell.append("\\") }
                cell.append(character)
                escaped = false
                continue
            }
            switch character {
            case "\\":
                escaped = true
            case "|" where !(code && balanced):
                out.append(cell.trimmingCharacters(in: .whitespaces))
                cell = ""
            default:
                if character == "`" { code.toggle() }
                cell.append(character)
            }
        }
        let rest = cell.trimmingCharacters(in: .whitespaces)
        if !rest.isEmpty { out.append(rest) }
        return out
    }

    /// A cell cut at its strokes or arrows: "`1` / `3` / `8`", "`1` → `3` → `8`" and "`1 / 3 / 8`" all give three.
    static func strokes(_ cell: String) -> [String] {
        var out: [String] = []
        var part = ""
        var code = false
        func close() {
            let text = part.trimmingCharacters(in: .whitespaces)
            if !text.isEmpty { out.append(text) }
            part = ""
        }
        for character in cell {
            if character == "`" { code.toggle() }
            if character == "/" || character == "→", !code { close() } else { part.append(character) }
        }
        close()
        // One piece of code type may itself hold a value for each.
        if out.count == 1, out[0].hasPrefix("`"), out[0].filter({ $0 == "`" }).count == 2, out[0].contains(" / ") {
            return out[0].trimmingCharacters(in: CharacterSet(charactersIn: "`")).components(separatedBy: " / ").map { $0.trimmingCharacters(in: .whitespaces) }
        }
        return out
    }

    /// A cell cut at its commas, but not at one inside brackets or code type: "`[0, 1]`, `[0, 8]`" is two.
    static func commas(_ cell: String) -> [String] {
        var out: [String] = []
        var part = ""
        var depth = 0
        var code = false
        for character in cell {
            if character == "`" { code.toggle() }
            if "([{".contains(character) { depth += 1 } else if ")]}".contains(character) { depth -= 1 }
            if character == ",", depth <= 0, !code {
                out.append(part.trimmingCharacters(in: .whitespaces))
                part = ""
            } else {
                part.append(character)
            }
        }
        return (out + [part.trimmingCharacters(in: .whitespaces)]).filter { !$0.isEmpty }
    }

    /// Whether a cell makes one plain statement, which then holds for every key of its row. One that names keys,
    /// or says several things, speaks of each in turn.
    static func isPlain(_ cell: String) -> Bool {
        guard strokes(cell).count == 1, commas(cell).count == 1, !cell.contains(";") else { return false }
        return !plain(cell).split { !($0.isLetter || $0.isNumber || $0 == "_") }.contains { $0.contains("_") && isKey($0) }
    }

    /// A piece of Markdown as it reads, without its marks and without where its links lead.
    static func plain(_ text: String) -> String {
        var out = ""
        var rest = Substring(text)
        while let open = rest.firstIndex(of: "[") {
            guard let close = rest[open...].firstIndex(of: "]"), rest[close...].hasPrefix("]("), let end = rest[close...].firstIndex(of: ")") else {
                out += rest[...open]
                rest = rest[rest.index(after: open)...]
                continue
            }
            out += rest[..<open] + rest[rest.index(after: open)..<close]
            rest = rest[rest.index(after: end)...]
        }
        out += rest
        if out.contains("$") { out = formula(out) }
        for (mark, plain) in [("<br>", ", "), ("<br/>", ", "), ("**", ""), ("`", ""), ("$", ""), ("\\|", "|")] { out = out.replacingOccurrences(of: mark, with: plain) }
        return out.split(whereSeparator: \.isWhitespace).joined(separator: " ").trimmingCharacters(in: CharacterSet(charactersIn: "* "))
    }

    /// What is left of a formula where only plain words can be shown: "26.8\ \text{N/cm}^2" is "26.8 N/cm^2".
    private static func formula(_ text: String) -> String {
        var out = text
        for (mark, plain) in [
            ("\\,", " "), ("\\ ", " "), ("\\;", " "), ("\\times", "×"), ("\\cdot", "·"), ("\\mu", "µ"), ("\\pi", "π"), ("\\leq", "≤"), ("\\le", "≤"), ("\\geq", "≥"), ("\\ge", "≥"),
            ("\\approx", "≈"), ("\\pm", "±"), ("\\circ", "°"), ("\\omega", "ω"), ("\\zeta", "ζ"), ("\\sigma", "σ"), ("\\alpha", "α"), ("\\beta", "β"), ("\\lambda", "λ"), ("\\Delta", "Δ"),
            ("\\theta", "θ"), ("\\rho", "ρ"), ("\\tau", "τ"), ("\\text", ""), ("\\mathrm", ""), ("\\mathbf", ""), ("{", ""), ("}", ""),
        ] { out = out.replacingOccurrences(of: mark, with: plain) }
        return out
    }

    // MARK: Keys

    /// Whether a word is written as a config key is: `max_players`, `rollback.max_players`, `enabled`.
    static func isKey(_ word: Substring) -> Bool {
        guard let first = word.first, first.isLowercase, let last = word.last, last != ".", last != "_" else { return false }
        return word.allSatisfy { $0.isASCII && ($0.isLowercase || $0.isNumber || "_.{},*[]".contains($0)) }
    }

    /// The keys a row begins with: those in code type before anything else is said, with strokes or commas
    /// between. "`rollback.tick_rate_hz` / `enable_checksum`" is two, and so is "`cluster_dim_x/y`".
    static func keys(in cell: String) -> [String] {
        let opening = cell.prefix { $0 != "(" }
        var out: [String] = []
        let parts = opening.split(separator: "`", omittingEmptySubsequences: false)
        let spans: [Substring] = parts.count > 1 ? stride(from: 1, to: parts.count, by: 2).map { parts[$0] } : [opening]
        for span in spans {
            for word in split(span) {
                let bare = word.drop { $0 == "\"" }
                let key = bare.hasSuffix("\"") ? bare.dropLast() : bare
                if isKey(key) { out += braces(String(key)) } else if out.isEmpty { return [] }
            }
        }
        return out
    }

    /// Cut at strokes and commas, but not at a comma inside braces.
    private static func split(_ text: Substring) -> [Substring] {
        var out: [Substring] = []
        var depth = 0
        var start = text.startIndex
        var at = text.startIndex
        while at < text.endIndex {
            let character = text[at]
            if character == "{" { depth += 1 } else if character == "}" { depth -= 1 }
            if character == "/" || (character == "," && depth == 0) {
                out.append(text[start..<at])
                start = text.index(after: at)
            }
            at = text.index(after: at)
        }
        out.append(text[start...])
        return out.map { Substring($0.trimmingCharacters(in: .whitespaces)) }.filter { !$0.isEmpty }
    }

    /// "rings.{near,far}.budget" is rings.near.budget and rings.far.budget.
    static func braces(_ key: String) -> [String] {
        guard let open = key.firstIndex(of: "{"), let close = key[open...].firstIndex(of: "}") else { return [key] }
        return key[key.index(after: open)..<close].split(separator: ",").flatMap { braces(key[..<open] + $0.trimmingCharacters(in: .whitespaces) + key[key.index(after: close)...]) }
    }

    /// The keys of a cell that lists them one after another, each with its default and range in brackets:
    /// "`render_width` (`640`, `[32, 3840]`), `render_height` (`360`, `[32, 2160]`)".
    static func inline(_ cell: String) -> [GuideKey] {
        guard cell.contains("` (`") else { return [] }
        let parts = cell.split(separator: "`", omittingEmptySubsequences: false)
        var out: [GuideKey] = []
        var at = 1
        while at + 2 < parts.count {
            let key = parts[at]
            guard key.contains("_"), isKey(key), parts[at + 1].trimmingCharacters(in: .whitespaces) == "(" else {
                at += 2
                continue
            }
            var stated: [Substring] = []
            var next = at + 2
            while next < parts.count {
                stated.append(parts[next])
                next += 2
                if parts[next - 1 < parts.count ? next - 1 : parts.count - 1].contains(")") { break }
            }
            // After the bracket comes the next key or the end. Anything else is a sentence that only names keys.
            if next - 1 < parts.count, let close = parts[next - 1].firstIndex(of: ")") {
                let after = parts[next - 1][parts[next - 1].index(after: close)...].trimmingCharacters(in: .whitespaces)
                guard after.isEmpty || ",.;".contains(after.first!) else { return [] }
            }
            let ranged = stated.last { $0.contains("[") || $0.hasPrefix(">") || $0.hasPrefix("<") }
            let standard = stated.first.map(String.init) ?? ""
            out.append(GuideKey(key: String(key), standard: standard == ranged.map(String.init) ? "" : GuideText.stated(standard), range: ranged.flatMap { range(String($0)) }))
            at = next
        }
        return out
    }

    // MARK: Values

    /// A default as a cell states it: the first thing in code type, or the cell.
    static func stated(_ cell: String) -> String {
        let parts = cell.split(separator: "`", omittingEmptySubsequences: false)
        let text = (parts.count > 2 ? String(parts[1]) : plain(cell)).trimmingCharacters(in: .whitespaces)
        return text == "—" || text == "-" ? "" : text
    }

    /// A number as a guide writes it: `1e9`, `1,048,576`, `0.5f`, `-π`, `4 KiB`, `2^32`, `UINT32_MAX`.
    static func number(_ written: String) -> Double? {
        var text = written.trimmingCharacters(in: CharacterSet(charactersIn: " `*_")).replacingOccurrences(of: "−", with: "-").replacingOccurrences(of: "\\", with: "")
        var sign = 1.0
        if text.hasPrefix("-") || text.hasPrefix("+") || text.hasPrefix("±") {
            if text.hasPrefix("-") { sign = -1 }
            text = String(text.dropFirst()).trimmingCharacters(in: .whitespaces)
        }
        let named: [String: Double] = [
            "π": .pi, "pi": .pi, "2π": 2 * .pi, "2pi": 2 * .pi, "π/2": .pi / 2, "pi/2": .pi / 2, "UINT32_MAX": 4_294_967_295, "INT32_MAX": 2_147_483_647, "UINT16_MAX": 65535,
            "INT64_MAX": 9_223_372_036_854_775_807, "UINT64_MAX": 18_446_744_073_709_551_615, "FLT_MAX": Double(Float.greatestFiniteMagnitude),
        ]
        if let known = named[text] { return sign * known }
        for (unit, size) in [("KiB", 1024.0), ("MiB", 1_048_576.0), ("GiB", 1_073_741_824.0)] where text.hasSuffix(unit) {
            return number(String(text.dropLast(unit.count))).map { sign * $0 * size }
        }
        if let caret = text.firstIndex(of: "^"), let base = Double(text[..<caret]), let power = Double(text[text.index(after: caret)...]) { return sign * pow(base, power) }
        text = text.replacingOccurrences(of: ",", with: "").replacingOccurrences(of: "'", with: "")
        while let last = text.last, "fFuUlL".contains(last), text.count > 1 { text.removeLast() }
        if text.hasSuffix(".") { text += "0" }
        guard let first = text.first, first.isNumber || first == ".", text.allSatisfy({ $0.isNumber || ".eE+-".contains($0) }), let value = Double(text), value.isFinite else { return nil }
        return sign * value
    }

    /// The range a cell states, or nil when it states none that is a range. What cannot be read as numbers
    /// keeps its words.
    static func range(_ cell: String) -> GuideRange? {
        let written = plain(cell)
        guard !written.isEmpty, written != "—", written != "-" else { return nil }
        let text = written.replacingOccurrences(of: "≤", with: "<=").replacingOccurrences(of: "≥", with: ">=").replacingOccurrences(of: "−", with: "-")
        // The reader's own call: requireUintAtLeast(..., 1u, 65535u).
        if let call = text.range(of: "require"), let open = text[call.upperBound...].firstIndex(of: "("), let close = text[open...].lastIndex(of: ")") {
            let numbers = text[text.index(after: open)..<close].split(separator: ",").compactMap { number(String($0)) }
            return GuideRange(written: written, least: numbers.first, most: numbers.count > 1 ? numbers[1] : nil, isPartial: numbers.isEmpty)
        }
        if let found = interval(in: text) {
            // "`0` or `[16, 4096]`": what is allowed beside the interval widens it.
            let before = text[..<found.at].split(whereSeparator: { " ,(".contains($0) }).compactMap { number(String($0)) }
            let least = text.lowercased().contains(" or ") ? ([found.least] + before).compactMap { $0 }.min() : found.least
            return GuideRange(
                written: written, least: least, most: found.most, aboveLeast: found.open, belowMost: found.close, isPartial: found.least == nil || found.most == nil)
        }
        var least: Double?
        var most: Double?
        var above = false
        var below = false
        var partial = false
        // A remark in brackets is about something else: ">= 1 (clamped <= 64)".
        var rest = Substring(text.prefix { $0 != "(" })
        while let mark = rest.firstIndex(where: { $0 == "<" || $0 == ">" || $0 == "=" }) {
            var after = rest.index(after: mark)
            let equal = after < rest.endIndex && rest[after] == "="
            if equal { after = rest.index(after: after) }
            let value = leading(rest[after...])
            if value == nil { partial = true }
            switch rest[mark] {
            case ">" where value != nil && least == nil: (least, above) = (value, !equal)
            case "<" where value != nil && most == nil: (most, below) = (value, !equal)
            case "=" where value != nil && equal && least == nil && most == nil: (least, most) = (value, value)
            default: break
            }
            rest = rest[after...]
        }
        return GuideRange(written: written, least: least, most: most, aboveLeast: above, belowMost: below, isPartial: partial)
    }

    /// The number a text begins with: "16 KiB (default)" gives 16384.
    private static func leading(_ text: Substring) -> Double? {
        let words = text.split(separator: " ", maxSplits: 2, omittingEmptySubsequences: true).map { $0.trimmingCharacters(in: CharacterSet(charactersIn: ",;.)(")) }
        guard let first = words.first else { return nil }
        if words.count > 1, ["KiB", "MiB", "GiB"].contains(words[1]) { return number(first + words[1]) }
        return number(first)
    }

    /// The first pair of limits written as one: "[0, 1]", "(0, 1]", "0 .. 1", "0–1".
    private static func interval(in text: String) -> (least: Double?, most: Double?, open: Bool, close: Bool, at: String.Index)? {
        var from = text.startIndex
        while let start = text[from...].firstIndex(where: { $0 == "[" || $0 == "(" }) {
            from = text.index(after: start)
            guard let end = text[from...].firstIndex(where: { $0 == "]" || $0 == ")" || $0 == "[" || $0 == "(" }), text[end] == "]" || text[end] == ")" else { continue }
            let inside = text[from..<end]
            guard let parts = pair(inside) else { continue }
            let least = number(parts.0), most = number(parts.1)
            // Round brackets are also how a remark is set apart, so a pair in them must be two numbers.
            if text[start] == "(" && text[end] == ")" ? least != nil && most != nil : least != nil || most != nil {
                return (least, most, text[start] == "(", text[end] == ")", start)
            }
        }
        for word in [" .. ", "..", "–"] {
            guard let gap = text.range(of: word) else { continue }
            let first = text[..<gap.lowerBound].split(whereSeparator: { " [(".contains($0) }).last.flatMap { number(String($0)) }
            let second = leading(text[gap.upperBound...])
            if let first, let second { return (first, second, false, false, gap.lowerBound) }
        }
        return nil
    }

    private static func pair(_ text: Substring) -> (String, String)? {
        for mark in ["...", "..", "–", ", ", ","] {
            let parts = String(text).components(separatedBy: mark)
            if parts.count == 2 { return (parts[0], parts[1]) }
        }
        return nil
    }
}
