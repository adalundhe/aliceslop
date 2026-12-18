import Foundation

/// Sets what a guide states beside what the engine does, and writes both as a person reads them.
enum ConfigStated {
    // MARK: Ranges

    /// Whether a guide's range and the loader's say different things. A side the guide does not state, or one
    /// the loader gives by a name that could not be worked out, is no disagreement.
    static func differs(_ stated: GuideRange, from key: ConfigLoaderKey) -> Bool {
        guard key.kind != .toggle, key.kind != .text, key.kind != .group, stated.least != nil || stated.most != nil else { return false }
        // For a list, a cell may give how many items there may be instead of what each may be.
        if let least = key.leastCount?.value, let most = key.mostCount?.value, same(stated.least, least), same(stated.most, most) { return false }
        if let least = stated.least, let bound = key.least, let value = bound.value, !same(least, value) {
            // "> 0" says only that nothing is not enough. The loader's own least may be a little above.
            if !(stated.aboveLeast && value > least && value - least <= max(abs(least), 1) * 0.1) { return true }
        }
        // The largest number of one type is as good as no limit, and so is that of another.
        let endless = key.most?.isTypeLimit == true && stated.most.map { ends.contains($0) } == true
        if let most = stated.most, let bound = key.most, let value = bound.value, !same(most, value), !endless {
            if !(stated.belowMost && value < most && most - value <= max(abs(most), 1) * 0.1) { return true }
        }
        // "At least 1" promises that there is no upper limit, and the loader sets one of its own. A bound in the
        // billions only keeps nonsense out.
        return stated.least != nil && stated.most == nil && !stated.isPartial && key.most.map { !$0.isImplied && ($0.limit ?? 1e9) < 1e9 } == true
    }

    /// The largest numbers the whole types of C++ hold, as a guide writes them.
    private static let ends: Set<Double> = [2_147_483_647, 4_294_967_295, 9_223_372_036_854_775_807, 18_446_744_073_709_551_615]

    private static func same(_ first: Double?, _ second: Double) -> Bool {
        guard let first else { return true }
        return abs(first - second) <= max(abs(second) * 2e-3, 1e-12)
    }

    /// The limits a loader gives a key, as a person reads them: "1 to 128", "at least 2, a power of two".
    static func range(of key: ConfigLoaderKey) -> String {
        if !key.words.isEmpty { return "one of " + key.words.joined(separator: ", ") }
        func side(_ bound: ConfigBound?) -> String? {
            guard let bound, !bound.isTypeLimit else { return nil }
            return bound.value.map(number) ?? bound.written
        }
        var out = ""
        switch (side(key.least), side(key.most)) {
        case (.some(let least), .some(let most)): out = least == most ? "only " + least : least + " to " + most
        case (.some(let least), .none): out = "at least " + least
        case (.none, .some(let most)): out = "at most " + most
        case (.none, .none): out = ""
        }
        if key.powerOfTwo { out += (out.isEmpty ? "" : ", ") + "a power of two" }
        return out
    }

    static func number(_ value: Double) -> String {
        if value == value.rounded(), abs(value) < 1e9 { return String(Int64(value)) }
        let size = abs(value)
        // "1e-06" and "1e+09" are the machine's way of writing 1e-6 and 1e9.
        return String(format: size >= 1e7 || size < 1e-4 ? "%.3g" : size >= 100 ? "%.1f" : "%.4g", value).replacingOccurrences(of: "e+", with: "e").replacingOccurrences(of: "e0", with: "e")
            .replacingOccurrences(of: "e-0", with: "e-")
    }

    // MARK: Defaults

    /// Whether a default as a guide writes it is the value the config file holds. Nil where what is written
    /// cannot be read as a value of that kind, which claims nothing.
    static func matches(_ stated: String, _ value: JSON) -> Bool? {
        let text = stated.trimmingCharacters(in: CharacterSet(charactersIn: " `*"))
        switch value {
        case .bool(let held):
            return text == "true" ? held : text == "false" ? !held : nil
        case .int, .number:
            guard let held = value.doubleValue, let said = GuideText.number(text) else { return nil }
            return same(said, as: held, written: text)
        case .string(let held):
            guard text.hasPrefix("\""), text.hasSuffix("\""), text.count > 1 else { return nil }
            return String(text.dropFirst().dropLast()) == held
        case .array(let held):
            guard let open = text.first, "[{(".contains(open), let close = text.last, "]})".contains(close) else { return nil }
            let said = text.dropFirst().dropLast().split(separator: ",").map { $0.trimmingCharacters(in: .whitespaces) }
            guard said.count == held.count, !held.isEmpty else { return nil }
            let each = zip(said, held).map { matches($0, $1) }
            return each.contains(nil) ? nil : each.allSatisfy { $0 == true }
        default:
            return nil
        }
    }

    /// A guide rounds a long number. One written with three figures or more is the same as any it could have been rounded from.
    private static func same(_ said: Double, as held: Double, written: String) -> Bool {
        if abs(said - held) <= max(abs(held) * 1e-6, 1e-15) { return true }
        let mantissa = written.lowercased().split(separator: "e").first.map(String.init) ?? written
        let figures = mantissa.filter(\.isNumber).drop { $0 == "0" }.count
        guard figures >= 3 else { return false }
        let power = written.lowercased().split(separator: "e").dropFirst().first.flatMap { Double($0) } ?? 0
        let places = mantissa.split(separator: ".").dropFirst().first.map { $0.filter(\.isNumber).count } ?? 0
        return abs(said - held) <= 0.51 * pow(10, power - Double(places))
    }

    /// A value as a person reads it.
    static func text(_ value: JSON) -> String {
        switch value {
        case .number(let held): return number(held)
        case .string(let held): return "\"" + held + "\""
        case .array(let held): return "[" + held.map(text).joined(separator: ", ") + "]"
        default: return value.serialized()
        }
    }
}

// MARK: - Words for a person

extension ConfigKeyKnowledge {
    /// What to say of the key where it is set: the guide's sentence, the key with its limits, the rules that tie
    /// it to others, and where its value comes from. Where the guides cannot be told apart each is named, and
    /// where they say nothing of it `comment`, its author's own beside the declaration, stands in their place.
    public func explanation(comment: String = "", origin: String = "") -> String {
        var lines: [String] = []
        if let meaning {
            if meaning.isCertain {
                lines.append(meaning.sentence)
            } else {
                lines += meanings.filter { !$0.sentence.isEmpty }.prefix(3).map { $0.spot.guide + ": " + $0.sentence }
            }
        } else if !comment.isEmpty {
            lines.append(comment)
        }
        let limits = loader.map(ConfigStated.range) ?? ""
        lines.append((path.last ?? "") + (limits.isEmpty ? "" : "  ·  " + limits))
        lines += rules
        if !origin.isEmpty { lines.append(origin) }
        if let meaning { lines.append("From " + meaning.spot.guide + ", " + meaning.spot.heading) }
        return lines.joined(separator: "\n")
    }

    /// The marks a key carries where it is set, each a word with what is behind it: what the guides say is not
    /// used, and where a guide is out of date.
    public var marks: [(word: String, why: String)] {
        func from(_ spot: GuideSpot) -> String { "From " + spot.guide + ", " + spot.heading }
        var out: [(word: String, why: String)] = []
        if let audit = audits.first { out.append((audit.kind.rawValue, audit.words + "\n" + from(audit.spot))) }
        var lines: [String] = []
        for (at, each) in disagreements.enumerated() {
            switch each.subject {
            case .range: lines.append("The guide says \(each.guide). The loader takes \(each.engine).")
            case .standard: lines.append("The guide gives the default as \(each.guide). The config file has \(each.engine).")
            case .use: lines.append("The guide says it is not used. \(each.engine).\n\(each.guide)")
            }
            // Where several are from one place, the place is named once.
            if disagreements.dropFirst(at + 1).first.map({ from($0.spot) }) != from(each.spot) { lines.append(from(each.spot)) }
        }
        if !lines.isEmpty { out.append(("stale guide", lines.joined(separator: "\n"))) }
        return out
    }
}
