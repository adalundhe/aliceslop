import Foundation
import OrraKit

/// The trace of one graph while it is edited: which draft to ask about next, and which answer to show.
///
/// Two answers come for a draft. The interpreted one is there in milliseconds. The compiled one waits for the
/// machine, which can be in use for an hour, and comes when it comes. Meanwhile the graph goes on changing, so an
/// answer can be for a draft that is gone. One is shown only when nothing later is on screen, and the compiled one
/// stands in for the interpreted one of the same draft, after the two have been compared.
struct GraphTracing {
    /// One state of the graph with what its trace is run with. Drafts are numbered in the order they were made.
    struct Draft: Equatable {
        let number: Int
        let text: String
        let values: JSONObject
        let keys: [JSON]
    }

    private(set) var newest: Draft?
    private(set) var shown = GraphStore.Trace()
    /// The draft the interpreter is at. There is never a second one out: while a value is dragged the drafts in
    /// between are passed over, and the next question is about the newest.
    private var asked: Int?
    private var answered = 0
    private var shownDraft = 0
    private var showsCompiled = false
    /// The last answer of the interpreter about a valid graph, for the compiled one to be held against.
    private var interpreted: (draft: Int, trace: GraphStore.Trace)?

    /// The newest draft, if it is a valid graph and its compiled values have not come.
    var uncompiled: Draft? {
        guard let newest, interpreted?.draft == newest.number, !(showsCompiled && shownDraft == newest.number) else { return nil }
        return newest
    }

    /// The graph has changed. Gives the draft to ask the interpreter about, if it is free.
    mutating func change(text: String, values: JSONObject, keys: [JSON]) -> Draft? {
        newest = Draft(number: (newest?.number ?? 0) + 1, text: text, values: values, keys: keys)
        return next()
    }

    /// The interpreter has answered, with nothing when the draft is no valid graph. What is on screen then stays.
    /// Gives the draft to ask about next, if the graph has changed in the meantime.
    mutating func interpreted(_ trace: GraphStore.Trace?, for draft: Int) -> Draft? {
        if asked == draft { asked = nil }
        answered = max(answered, draft)
        guard let trace, draft >= shownDraft else { return next() }
        interpreted = (draft, trace)
        if draft == shownDraft, showsCompiled {
            shown = compared(shown, for: draft)
        } else {
            (shown, shownDraft, showsCompiled) = (trace, draft, false)
        }
        return next()
    }

    /// The compiled answer has come. When the compiler or the machine refused, the interpreted values stay, with the reason.
    mutating func compiled(_ trace: GraphStore.Trace, for draft: Int) {
        guard draft >= shownDraft else { return }
        if trace.samples == 0, draft == shownDraft, shown.samples > 0 {
            shown.issue = trace.issue
        } else {
            (shown, shownDraft, showsCompiled) = (compared(trace, for: draft), draft, trace.samples > 0)
        }
    }

    private mutating func next() -> Draft? {
        guard asked == nil, let newest, newest.number > answered else { return nil }
        asked = newest.number
        return newest
    }

    /// A compiled answer with what there is to say against it: where the interpreted one differs, or why there was none.
    private func compared(_ compiled: GraphStore.Trace, for draft: Int) -> GraphStore.Trace {
        guard compiled.samples > 0, let interpreted, interpreted.draft == draft else { return compiled }
        var out = compiled
        out.issue = interpreted.trace.issue
        if interpreted.trace.samples > 0 { out.difference = TraceDifference(interpreted.trace, compiled) }
        return out
    }
}

extension GraphStore.Trace {
    /// From the engine service's answer to `graph.trace`, or why there is none.
    init(_ answer: Result<JSON, RemoteError>) {
        self.init()
        switch answer {
        case .success(let found):
            for member in found["columns"].objectValue?.members ?? [] {
                wires.append(member.key)
                columns[member.key] = member.value.arrayValue ?? []
            }
            samples = Int(found["samples"].intValue ?? 0)
            interpreted = found["interpreted"].boolValue ?? false
            tolerance = Int(found["tolerance"].intValue ?? 0)
        case .failure(let failure):
            issue = failure.message
        }
    }
}

/// Where the interpreted and the compiled values of one draft part by more than rounding can explain. One of the two
/// is wrong then, and a person has to know.
struct TraceDifference: Equatable {
    /// The first wire that differs, in the graph's own order. What comes after it may only be passing it on.
    let wire: String
    /// The moment at which it differs the most, and what it is there.
    let sample: Int
    let interpreted: JSON
    let compiled: JSON
    /// How many wires differ in all.
    let count: Int

    /// Compares two answers wire by wire. Flags and whole numbers have to be the same. A float may be as many units in
    /// the last place away as the interpreter allows itself. Nothing when they agree.
    init?(_ interpreted: GraphStore.Trace, _ compiled: GraphStore.Trace) {
        var first: (wire: String, sample: Int)?
        var count = 0
        for wire in interpreted.wires + compiled.wires.filter({ interpreted.columns[$0] == nil }) {
            let ours = interpreted.columns[wire] ?? [], theirs = compiled.columns[wire] ?? []
            var worst = (sample: 0, apart: interpreted.tolerance)
            for sample in 0..<max(ours.count, theirs.count) {
                let apart = sample < min(ours.count, theirs.count) ? TraceDifference.apart(ours[sample], theirs[sample]) : .max
                if apart > worst.apart { worst = (sample, apart) }
            }
            guard worst.apart > interpreted.tolerance else { continue }
            count += 1
            if first == nil { first = (wire, worst.sample) }
        }
        guard let first else { return nil }
        func held(_ trace: GraphStore.Trace) -> JSON {
            let column = trace.columns[first.wire] ?? []
            return column.indices.contains(first.sample) ? column[first.sample] : .null
        }
        wire = first.wire
        sample = first.sample
        self.interpreted = held(interpreted)
        self.compiled = held(compiled)
        self.count = count
    }

    /// How far apart two values are, in units in the last place of a 32-bit float. Values that are not both numbers are
    /// the same or as far apart as can be, and so are whole numbers.
    static func apart(_ a: JSON, _ b: JSON) -> Int {
        /// Where a float stands among all of them, so that neighbours are one apart, and the two zeros none.
        func place(_ value: Double) -> Int {
            let bits = Int(Int32(bitPattern: Float(value).bitPattern))
            return bits < 0 ? Int(Int32.min) - bits : bits
        }
        switch (a, b) {
        case (.number(let a), .number(let b)):
            return abs(place(a) - place(b))
        case (.array(let a), .array(let b)) where a.count == b.count:
            return zip(a, b).map { apart($0, $1) }.max() ?? 0
        default:
            return a == b ? 0 : .max
        }
    }

    /// The wire and by how much, for the line under the strip.
    var title: String {
        let name = wire.hasPrefix("@") ? String(wire.dropFirst()) : wire
        var gap: Double?
        for (a, b) in zip(interpreted.arrayValue ?? [interpreted], compiled.arrayValue ?? [compiled]) {
            if let a = a.doubleValue, let b = b.doubleValue { gap = max(gap ?? 0, abs(a - b)) }
        }
        return gap.map { "\(name) differs by \(Property.trimmed($0))" } ?? "\(name) differs"
    }

    var detail: String {
        "Interpreted \(interpreted.serialized()), compiled \(compiled.serialized()) at frame \(sample)."
            + (count > 1 ? " \(count) wires differ, this one first." : "")
            + " One of the two is wrong. The compiled values are shown."
    }
}
