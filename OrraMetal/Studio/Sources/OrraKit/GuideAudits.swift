import Foundation

/// Finds what one statement of a guide, such as an item of a list or a row of a table, says of config keys
/// that are not used as they are set.
///
/// The guides say it in a few ways of speaking, and each is read for itself:
///   the key is the subject        "`max_descriptors` is validated, but not enforced inside …"
///   the key is the object         "… ignores `cfg.maxLights`", "… instead of consuming `cfg.epsilon`"
///   parsed, and then something    "the config parses `max_lights`, but `initialize()` hardcodes 1024"
///   changing it does nothing      "Changing `glare_divisor` in JSON has no effect"
/// A statement is cut into clauses first, so that a key named in the advice that follows is not taken for the
/// key that is not used. A sentence that fits none of these says nothing here.
enum GuideAudits {
    struct Finding: Equatable {
        let kind: GuideKeyAudit.Kind
        let keys: [String]
        let words: String
    }

    /// `audit` says whether the statement stands where a guide sets the code against its config. There the
    /// bare contrast "it is parsed, whereas the solver …" is enough.
    static func read(_ text: String, audit: Bool) -> [Finding] {
        guard text.contains("`"), audit || concerns(text) else { return [] }
        let statement = GuideStatement(text)
        return statement.isSettled ? [] : statement.findings(audit: audit)
    }

    /// What a key table's own row remarks on its key: "Parsed, currently unused", "Floored to `100`".
    static func row(keys: [String], notes: [String]) -> (kind: GuideKeyAudit.Kind, words: String)? {
        for note in notes where concerns(note) {
            let statement = GuideStatement(note)
            guard !statement.isSettled, let kind = statement.remark(single: keys.count == 1) else { continue }
            return (kind, statement.words(0..<statement.pieces.count))
        }
        return nil
    }

    private static let stems = [
        "unused", "unenforced", "unwired", "inert", "ignor", "hard-cod", "hardcod", "regardless", "rather than", "instead of", "never", "not ", "n't ", " effect", "floor",
        "clamp", "compile-time", "overridden", "unconditional", "always", "dropping", "whereas", "fixed ", "capped", " caps",
    ]

    /// A cheap look before a statement is taken apart.
    private static func concerns(_ text: String) -> Bool {
        let lowered = text.lowercased()
        return stems.contains { lowered.contains($0) }
    }
}

/// A statement as pieces: words, marks and what is in code type, cut into clauses.
struct GuideStatement {
    struct Piece {
        enum Kind { case word, mark, code }
        let kind: Kind
        /// A word in lower case, a mark, or code as written.
        let text: String
        /// Where it stands in the statement as it reads.
        let range: Range<Int>
    }

    struct Clause {
        let pieces: Range<Int>
        /// Which sentence it is in, and which cell of a row.
        let sentence: Int
        let cell: Int
        /// It begins with a word that sets it against what came before: but, yet, whereas.
        let contrast: Bool
    }

    let pieces: [Piece]
    let clauses: [Clause]
    private let plain: [Character]

    init(_ text: String) {
        (pieces, plain) = GuideStatement.cut(text)
        clauses = GuideStatement.clauses(pieces)
    }

    private static let contrasts: Set<String> = ["but", "yet", "whereas", "while", "however", "although", "though"]
    private static let negations: Set<String> = ["not", "never", "isn't", "aren't", "doesn't", "don't", "neither", "nor"]
    private static let participles: Set<String> = [
        "read", "used", "consumed", "enforced", "wired", "applied", "stored", "referenced", "honoured", "honored", "checked", "passed", "forwarded", "copied", "auto-copied",
        "loaded", "populated", "respected",
    ]
    private static let verbs: Set<String> = [
        "read", "reads", "use", "uses", "consume", "consumes", "take", "takes", "load", "loads", "accept", "accepts", "honour", "honor", "check", "checks", "enforce", "enforces",
        "apply", "applies", "store", "stores", "forward", "forwards",
    ]
    private static let parsing: Set<String> = [
        "parsed", "parses", "parse", "validated", "validates", "accepts", "accepted", "allows", "defines", "defined", "loads", "loaded", "stored", "stores", "converted", "exposed",
        "exposes", "populated",
    ]
    private static let changing: Set<String> = ["changing", "adjusting", "setting", "raising", "lowering", "overriding", "tuning", "increasing", "values", "custom"]
    /// The verbs advice begins with. A clause that begins so tells the reader what to do, not what the code does.
    private static let advice: Set<String> = [
        "use", "pass", "set", "prefer", "override", "keep", "tune", "raise", "lower", "call", "apply", "populate", "author", "treat", "ensure", "configure", "initialize", "copy",
        "toggle", "drive", "increase", "explicitly", "manually", "read", "check", "verify", "run", "wire",
    ]

    /// Whether the statement tells of something that was so and no longer is.
    var isSettled: Bool {
        let words = pieces.filter { $0.kind == .word }.map(\.text)
        return words.contains("resolved") || words.contains("previously") || zip(words, words.dropFirst()).contains { $0 == "now" && ["fully", "wired", "read", "consumed", "dynamically"].contains($1) }
    }

    // MARK: Findings

    func findings(audit: Bool) -> [GuideAudits.Finding] {
        var found: [(key: String, kind: GuideKeyAudit.Kind, range: Range<Int>)] = []
        func add(_ kind: GuideKeyAudit.Kind, _ keys: [String], from first: Int, to last: Int) {
            for key in keys where key != "schema_version" {
                let range = clauses[first].pieces.lowerBound..<clauses[max(first, last)].pieces.upperBound
                // The strongest thing said of a key stands.
                if let at = found.firstIndex(where: { $0.key == key }) {
                    if rank(kind) < rank(found[at].kind) { found[at] = (key, kind, range) }
                } else {
                    found.append((key, kind, range))
                }
            }
        }
        for (index, clause) in clauses.enumerated() {
            if let (at, kind) = predicate(clause.pieces) {
                var holder = index
                var keys = keys(in: clause.pieces.lowerBound..<at)
                // "… is parsed into the config, but never read": the subject is in the clause before, or in the cell before.
                if keys.isEmpty, !self.hasSubject(before: at, in: clause), let earlier = earlier(than: index) {
                    holder = earlier
                    keys = self.keys(in: clauses[earlier].pieces)
                }
                if !keys.isEmpty {
                    add(kind, keys, from: holder, to: index)
                } else if kind == .unused, let config = config(in: clause.pieces.lowerBound..<at) {
                    // Said of the config as a whole: the keys it goes on to list, or every one.
                    let listed = clauses[(index + 1)...].filter { parses($0.pieces) }.flatMap { self.keys(in: $0.pieces) }
                    add(kind, listed.isEmpty ? [config] : listed, from: index, to: index)
                }
            }
            for (keys, kind) in objects(clause.pieces, audit: audit) { add(conditional(index) ? .ignored : kind, keys, from: index, to: index) }
            if let keys = unmoved(index) { add(.unused, keys, from: index, to: index) }
            if let (keys, kind, last) = parsedAndPassedOver(index, audit: audit) { add(kind, keys, from: index, to: last) }
        }
        var out: [GuideAudits.Finding] = []
        for entry in found {
            let words = words(entry.range)
            if let at = out.firstIndex(where: { $0.kind == entry.kind && $0.words == words }) {
                out[at] = GuideAudits.Finding(kind: entry.kind, keys: out[at].keys + [entry.key], words: words)
            } else {
                out.append(GuideAudits.Finding(kind: entry.kind, keys: [entry.key], words: words))
            }
        }
        return out
    }

    private func rank(_ kind: GuideKeyAudit.Kind) -> Int {
        switch kind {
        case .unused: return 0
        case .clamped: return 1
        case .overridden: return 2
        case .ignored: return 3
        }
    }

    /// What a remark in a key's own row says of it. The row is about the key, so it need not be named.
    func remark(single: Bool) -> GuideKeyAudit.Kind? {
        var limited: GuideKeyAudit.Kind?
        for clause in clauses {
            if let (_, kind) = predicate(clause.pieces), kind == .unused { return .unused }
            for at in clause.pieces where pieces[at].kind == .word {
                let word = pieces[at].text
                if single, hardcodes(word) || (word == "fixed" && at == clause.pieces.lowerBound && ["in", "at", "by"].contains(text(at + 1))) { return .unused }
                if word == "overridden", text(at + 1) == "by" { limited = .overridden }
            }
            if limited == nil, limits(clause.pieces) { limited = .clamped }
        }
        return limited
    }

    // MARK: Ways of speaking

    /// Where a clause says that its subject is not used.
    private func predicate(_ range: Range<Int>) -> (at: Int, kind: GuideKeyAudit.Kind)? {
        for at in range where pieces[at].kind == .word {
            let word = pieces[at].text
            let next = at + 1 < range.upperBound ? pieces[at + 1] : nil
            switch word {
            case "unused", "unenforced", "unwired", "inert":
                // "unused channels" is about the channels.
                if let next, next.kind == .code { continue }
                if let next, next.kind == .word, !["by", "in", "on", "at", "today", "currently", "anywhere", "and", "when", "unless"].contains(next.text) { continue }
                return (at, .unused)
            case "ignored":
                guard at > range.lowerBound, ["is", "are", "silently", "currently"].contains(pieces[at - 1].text) else { continue }
                return (at, beyond(range) ? .clamped : .ignored)
            case "no":
                let ahead = (at + 1)..<min(at + 5, range.upperBound)
                guard let effect = ahead.first(where: { pieces[$0].text == "effect" }), changes(range.lowerBound..<at) else { continue }
                return (at, (at..<effect).contains { pieces[$0].text == "additional" } || beyond(range) ? .clamped : .unused)
            default:
                guard GuideStatement.negations.contains(word), let verb = after(at, range.upperBound), GuideStatement.participles.contains(pieces[verb].text) else { continue }
                // "does not read" is followed by what is not read, as "can never read" is. "is not read" has said it.
                let modal: Set<String> = ["does", "do", "will", "to", "can", "could", "may", "must", "should", "would"]
                if ["doesn't", "don't"].contains(word) || (at > range.lowerBound && modal.contains(pieces[at - 1].text)) { continue }
                return (at, .unused)
            }
        }
        return nil
    }

    /// The keys a clause says something passes over, with how it says so.
    private func objects(_ range: Range<Int>, audit: Bool) -> [(keys: [String], kind: GuideKeyAudit.Kind)] {
        guard let first = range.first(where: { pieces[$0].kind != .mark }) else { return [] }
        let advised = GuideStatement.advice.contains(pieces[first].text)
        var out: [([String], GuideKeyAudit.Kind)] = []
        for at in range where pieces[at].kind == .word {
            let word = pieces[at].text
            var kind: GuideKeyAudit.Kind?
            var reach = 4
            var start = at + 1
            switch word {
            case "ignores", "ignoring", "ignore": kind = .ignored
            case "regardless" where text(at + 1) == "of" && audit:
                // "always runs all four regardless of `harmonics`". Without such a word it only says two things do not depend on each other.
                guard range.contains(where: { ["always", "must", "unconditional", "unconditionally", "never"].contains(pieces[$0].text) }) else { continue }
                (kind, start) = (.ignored, at + 2)
            case "dropping": (kind, reach) = (.unused, 2)
            case "unused", "unwired", "unenforced": (kind, reach) = (.unused, 1)
            case "rather" where text(at + 1) == "than" && !advised, "instead" where text(at + 1) == "of" && !advised:
                // It has to be the code that does one thing in place of the other, and in the same breath: it reads, uses,
                // hardcodes. "… was left at its defaults, or `x` was raised instead of `y`" is somebody's mistake. A
                // comma after something in code type only parts what is listed.
                let breath = (range.lowerBound..<at).last { $0 > range.lowerBound && text($0) == "," && pieces[$0].kind == .mark && pieces[$0 - 1].kind != .code } ?? range.lowerBound
                let acts = (breath..<at).contains { hardcodes(pieces[$0].text) || GuideStatement.verbs.contains(pieces[$0].text) || ["computes", "binds", "takes", "defaults"].contains(pieces[$0].text) }
                if acts { (kind, start) = (.unused, at + 2) }
            case "without": if ["reading", "using", "consuming", "taking", "applying", "honouring", "honoring", "loading"].contains(text(at + 1)) { (kind, start) = (.unused, at + 2) }
            default:
                // "does not store `cfg.appearance`", "never reads `params.cosine`"
                if GuideStatement.negations.contains(word), let verb = after(at, range.upperBound), GuideStatement.verbs.contains(pieces[verb].text) { (kind, start, reach) = (.unused, verb + 1, 2) }
            }
            guard let kind else { continue }
            let keys = listed(from: start, within: reach, end: range.upperBound)
            if !keys.isEmpty { out.append((keys, kind)) }
        }
        return out
    }

    /// The keys of a clause that says changing them changes nothing: "Changing `x` does not alter …".
    private func unmoved(_ index: Int) -> [String]? {
        let range = clauses[index].pieces
        guard let start = range.first(where: { GuideStatement.changing.contains(pieces[$0].text) }) else { return nil }
        for at in start..<range.upperBound where pieces[at].kind == .word {
            let word = pieces[at].text
            let unmoving = ["alter", "altering", "change", "affect", "permit", "influence"]
            guard GuideStatement.negations.contains(word) || word == "without", let verb = after(at, range.upperBound), unmoving.contains(pieces[verb].text) else { continue }
            let named = keys(in: start..<at)
            if !named.isEmpty { return named }
            // "Keep `bins` at 32; changing it …"
            guard (start..<at).contains(where: { pieces[$0].text == "it" }), index > 0, clauses[index - 1].cell == clauses[index].cell else { return nil }
            return keys(in: clauses[index - 1].pieces)
        }
        return nil
    }

    /// The keys of a clause that says the config reads them, when what follows sets the code against it.
    private func parsedAndPassedOver(_ index: Int, audit: Bool) -> (keys: [String], kind: GuideKeyAudit.Kind, last: Int)? {
        let clause = clauses[index]
        guard !clause.contrast, parses(clause.pieces) else { return nil }
        var named = keys(in: clause.pieces)
        let whole = named.isEmpty ? config(in: clause.pieces) : nil
        if let whole { named = [whole] }
        guard !named.isEmpty else { return nil }
        // The rest of the sentence, from the word that turns against it. The next sentence may turn instead, with
        // "however", and so may the next cell of a row, with no such word.
        var start = index + 1
        while start < clauses.count, clauses[start].sentence == clause.sentence, !clauses[start].contrast { start += 1 }
        guard start < clauses.count else { return nil }
        let across = clauses[start].cell == clause.cell + 1
        guard across || (clauses[start].contrast && clauses[start].cell == clause.cell && clauses[start].sentence <= clause.sentence + 1) else { return nil }
        var last = start
        while last + 1 < clauses.count, clauses[last + 1].sentence == clauses[start].sentence { last += 1 }
        let words = (clauses[start].pieces.lowerBound..<clauses[last].pieces.upperBound).filter { pieces[$0].kind == .word }.map { pieces[$0].text }
        let hardcoded = words.contains { hardcodes($0) }
        let fixed = hardcoded || words.contains { ["compile-time", "unconditionally", "always", "fixed"].contains($0) }
        let denied = words.contains { GuideStatement.negations.contains($0) || ["no", "lacks", "rather", "instead"].contains($0) }
        let limited = words.contains { word in word != "capacity" && ["floor", "clamp", "cap", "hard-clamp", "hard-cap", "reject"].contains { word.hasPrefix($0) } }
        // Of a config as a whole it takes plain words: its values are written into the code.
        if whole != nil, !hardcoded { return nil }
        // "The config allows up to 256, whereas …" is about how far a value carries, not about whether it is read.
        let bounding = clause.pieces.contains { ["accepts", "accepted", "allows"].contains(pieces[$0].text) }
        if limited, bounding || !fixed { return denied && !bounding ? (named, .unused, last) : (named, .clamped, last) }
        if across { return fixed || denied ? (named, .unused, last) : nil }
        if bounding { return audit && (fixed || denied) ? (named, .ignored, last) : audit ? (named, .clamped, last) : nil }
        // What only the next sentence turns against is one place in the code among others.
        if clauses[start].sentence != clause.sentence { return fixed ? (named, .ignored, last) : nil }
        if fixed || (audit && denied) { return (named, .unused, last) }
        // "The config defines 180, whereas the motor defaults to 0" sets one value against another and says nothing of use.
        let defining = clause.pieces.contains { ["defines", "defined"].contains(pieces[$0].text) }
        return audit && !defining ? (named, words.contains("only") ? .ignored : .unused, last) : nil
    }

    // MARK: Small questions

    private func text(_ at: Int) -> String { pieces.indices.contains(at) ? pieces[at].text : "" }

    private func hardcodes(_ word: String) -> Bool { word.hasPrefix("hardcod") || word.hasPrefix("hard-cod") }

    private func parses(_ range: Range<Int>) -> Bool { range.contains { pieces[$0].kind == .word && GuideStatement.parsing.contains(pieces[$0].text) } }

    private func changes(_ range: Range<Int>) -> Bool { range.contains { GuideStatement.changing.contains(pieces[$0].text) } }

    private func beyond(_ range: Range<Int>) -> Bool { range.contains { ["beyond", "above", "over", "past"].contains(pieces[$0].text) } }

    /// The word a negation denies: the next that is no adverb.
    private func after(_ at: Int, _ end: Int) -> Int? {
        var next = at + 1
        while next < min(at + 5, end), pieces[next].kind == .word {
            let word = pieces[next].text
            guard word.hasSuffix("ly") || ["yet", "also", "be", "been", "then", "itself"].contains(word) else { return next }
            next += 1
        }
        return nil
    }

    /// Whether a clause says the value is held within limits of the code's own: "floored to `0.25`", "clamps
    /// runtime segments to `[3, 32]`", "shader floor `4u`". The limit has to be a number or a constant: a value
    /// clamped to another setting is how the two work together.
    private func limits(_ range: Range<Int>) -> Bool {
        for at in range where pieces[at].kind == .word {
            let word = pieces[at].text
            let before = at > range.lowerBound ? pieces[at - 1].text : ""
            switch word {
            case "floor", "cap":
                guard ["shader", "kernel", "gpu", "runtime", "compile-time", "hard"].contains(before) else { continue }
            case "floored", "clamped", "clamps", "clamp", "capped", "caps", "hard-clamps", "hard-caps":
                if ["maximum", "minimum", "max", "min"].contains(before) { continue }
            default:
                continue
            }
            // The limit comes at once, or after the word that leads to it.
            for next in (at + 1)..<max(at + 1, min(at + 6, range.upperBound)) where pieces[next].kind == .code {
                if next == at + 1 || ["to", "at", "by", "against", "compile-time"].contains(pieces[next - 1].text), isLimit(pieces[next].text) { return true }
                break
            }
        }
        return false
    }

    /// "`[1, 6]`", "`>= 5.0`", "`4u`", "`kMaxDecals = 256`".
    private func isLimit(_ code: String) -> Bool {
        guard let first = code.first else { return false }
        if first == "k", code.dropFirst().first?.isUppercase == true { return true }
        return (first.isNumber || "[<>(".contains(first)) && code.allSatisfy { !$0.isLetter || "ufeEF".contains($0) }
    }

    /// Whether a clause holds only in some case: "when both are true, the system binds … rather than …".
    private func conditional(_ index: Int) -> Bool {
        guard let start = clauses.first(where: { $0.sentence == clauses[index].sentence })?.pieces.first(where: { pieces[$0].kind == .word }) else { return false }
        return ["when", "if", "whenever", "calling"].contains(pieces[start].text)
    }

    /// Whether something in code type other than a key is what a clause speaks of, just before a place.
    private func hasSubject(before at: Int, in clause: Clause) -> Bool {
        var depth = 0
        for index in (clause.pieces.lowerBound..<at).reversed() {
            let piece = pieces[index]
            if piece.kind == .mark { depth += piece.text == ")" ? 1 : piece.text == "(" ? -1 : 0 }
            if depth == 0, piece.kind == .code { return config(in: index..<(index + 1)) == nil }
        }
        return false
    }

    /// The clause a predicate without a subject looks back to: the nearest in the sentence that names keys, or in the cell before.
    private func earlier(than index: Int) -> Int? {
        let clause = clauses[index]
        for other in (0..<index).reversed() {
            let before = clauses[other]
            guard before.sentence == clause.sentence || (before.cell == clause.cell - 1 && clause.pieces.lowerBound == clauses.first { $0.cell == clause.cell }?.pieces.lowerBound) else { return nil }
            if !keys(in: before.pieces).isEmpty { return other }
        }
        return nil
    }

    /// Keys named one after another from a place on, the first within a few words of it.
    private func listed(from start: Int, within reach: Int, end: Int) -> [String] {
        var out: [String] = []
        var at = start
        var gap = 0
        while at < end {
            let piece = pieces[at]
            if piece.kind == .code {
                let named = GuideStatement.keys(in: piece.text)
                if named.isEmpty { return out }
                out += named
                gap = 0
            } else if out.isEmpty {
                gap += piece.kind == .word ? 1 : 0
                if gap > reach { return [] }
            } else if !(["and", "or"].contains(piece.text) || [",", "/"].contains(piece.text)) {
                return out
            }
            at += 1
        }
        return out
    }

    func keys(in range: Range<Int>) -> [String] {
        range.filter { pieces[$0].kind == .code }.flatMap { GuideStatement.keys(in: pieces[$0].text) }
    }

    /// The config struct or file the pieces name, if any.
    private func config(in range: Range<Int>) -> String? {
        for at in range where pieces[at].kind == .code {
            if let name = GuideMentions.scan(Substring("`" + pieces[at].text + "`")).first(where: { $0.hasSuffix("Config") || $0.hasSuffix("_config.json") }) { return name }
        }
        return nil
    }

    /// The keys a piece of code names: `max_lights`, `"max_lights": 4`, `max_lights > 8`, `cfg.maxLights`,
    /// `LightsConfig::maxLights`, `rings.{near,far}.budget`. A call is no key, nor is a member of anything that
    /// is not a config.
    static func keys(in code: String) -> [String] {
        let opened = code.drop { $0 == "\"" || $0 == "!" || $0 == " " }
        // A file is no key.
        if [".json", ".hpp", ".h", ".metal", ".mm", ".cpp", ".py", ".md"].contains(where: { opened.prefix { $0 != ":" && $0 != " " }.hasSuffix($0) }) { return [] }
        var name = opened.prefix { $0.isLetter || $0.isNumber || "_.:{},/[]".contains($0) }
        if opened[name.endIndex...].hasPrefix("(") { return [] }
        while let last = name.last, ":.,/".contains(last) { name = name.dropLast() }
        let scopes = String(name).components(separatedBy: "::")
        if scopes.count > 1 {
            guard scopes[scopes.count - 2].hasSuffix("Config") else { return [] }
            name = Substring(scopes[scopes.count - 1])
        }
        for holder in ["cfg_.", "cfg.", "config_.", "config.", "config()."] where name.hasPrefix(holder) { name = name.dropFirst(holder.count) }
        guard let first = name.first, first.isLowercase, !name.contains(":") else { return [] }
        if name.split(separator: "/").allSatisfy(GuideText.isKey) {
            return name.contains("_") || name.contains(".") ? GuideText.keys(in: "`" + name + "`") : []
        }
        // The member of a config struct: frameBudget60HzNs.
        guard name.contains(where: \.isUppercase), name.allSatisfy({ $0.isLetter || $0.isNumber || $0 == "_" || $0 == "." }) else { return [] }
        return [String(name)]
    }

    // MARK: Words

    /// The sentences a run of pieces is in, as they read, and no longer than a tooltip can be.
    func words(_ range: Range<Int>) -> String {
        guard let first = range.first, let last = range.last, !pieces.isEmpty else { return "" }
        let ends: Set<String> = [".", "|", "!", "?"]
        var start = first
        while start > 0, !(pieces[start - 1].kind == .mark && ends.contains(pieces[start - 1].text)) { start -= 1 }
        var end = last
        while end + 1 < pieces.count, !(pieces[end].kind == .mark && ends.contains(pieces[end].text)) { end += 1 }
        func slice(_ from: Int, _ to: Int) -> String {
            String(plain[pieces[from].range.lowerBound..<pieces[to].range.upperBound]).replacingOccurrences(of: ". |", with: ".").replacingOccurrences(of: " |", with: ".")
                .trimmingCharacters(in: CharacterSet(charactersIn: " |"))
        }
        let whole = slice(start, end)
        guard whole.count > 320 else { return whole }
        let part = slice(first, last)
        guard part.count > 320 else { return part }
        let cut = part.prefix(320)
        return String(cut[..<(cut.lastIndex(of: " ") ?? cut.endIndex)]) + "…"
    }

    // MARK: Cutting

    private static func cut(_ text: String) -> ([Piece], [Character]) {
        var pieces: [Piece] = []
        var plain: [Character] = []
        for (index, part) in unlinked(text).split(separator: "`", omittingEmptySubsequences: false).enumerated() {
            if index % 2 == 1 {
                let start = plain.count
                plain += Array(part)
                pieces.append(Piece(kind: .code, text: String(part), range: start..<plain.count))
                continue
            }
            let characters = Array(part)
            var word = ""
            var began = 0
            func close() {
                guard !word.isEmpty else { return }
                pieces.append(Piece(kind: .word, text: word.lowercased().replacingOccurrences(of: "’", with: "'"), range: began..<(began + word.count)))
                word = ""
            }
            for (at, character) in characters.enumerated() {
                if character == "*" { continue }
                if character.isWhitespace {
                    close()
                    if plain.last != " " { plain.append(" ") }
                    continue
                }
                let next: Character? = at + 1 < characters.count ? characters[at + 1] : nil
                let joins = character.isLetter || character.isNumber || character == "_" || ("-'’".contains(character) && !word.isEmpty && next?.isLetter == true)
                    || (character == "." && !word.isEmpty && next.map { $0.isLetter || $0.isNumber } == true)
                if joins {
                    if word.isEmpty { began = plain.count }
                    word.append(character)
                    plain.append(character)
                    continue
                }
                // The point of "vs." and "e.g." ends no sentence.
                let abbreviated = character == "." && ["vs", "e.g", "i.e", "etc", "sec", "approx"].contains(word.lowercased())
                close()
                plain.append(character)
                if !abbreviated { pieces.append(Piece(kind: .mark, text: String(character), range: (plain.count - 1)..<plain.count)) }
            }
            close()
        }
        return (pieces, plain)
    }

    /// A text without where its links lead. What a link is called may hold code type, which stays.
    private static func unlinked(_ text: String) -> String {
        var out = ""
        var rest = Substring(text)
        while let turn = rest.range(of: "](") {
            guard let open = rest[..<turn.lowerBound].lastIndex(of: "["), let close = rest[turn.upperBound...].firstIndex(of: ")") else {
                out += rest[..<turn.upperBound]
                rest = rest[turn.upperBound...]
                continue
            }
            out += rest[..<open] + rest[rest.index(after: open)..<turn.lowerBound]
            rest = rest[rest.index(after: close)...]
        }
        return out + rest
    }

    private static func clauses(_ pieces: [Piece]) -> [Clause] {
        var out: [Clause] = []
        var start = 0
        var sentence = 0
        var cell = 0
        var contrast = false
        func close(_ end: Int) {
            if end > start { out.append(Clause(pieces: start..<end, sentence: sentence, cell: cell, contrast: contrast)) }
            contrast = false
            start = end
        }
        for (index, piece) in pieces.enumerated() {
            if piece.kind == .word, contrasts.contains(piece.text) {
                close(index)
                contrast = true
            } else if piece.kind == .mark {
                switch piece.text {
                case ".", "!", "?":
                    // A full stop in brackets ends what is in them, and not the sentence around them.
                    close(index + 1)
                    sentence += 1
                case "|":
                    close(index + 1)
                    sentence += 1
                    cell += 1
                case ";", ":", "—":
                    close(index + 1)
                default:
                    break
                }
            }
        }
        close(pieces.count)
        return out
    }
}
