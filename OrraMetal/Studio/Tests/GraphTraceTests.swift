import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

/// An answer as the engine service gives it: the interpreter's, with how far off it may be, or the compiled one.
private func answer(_ columns: KeyValuePairs<String, [JSON]>, interpreted: Bool) -> GraphStore.Trace {
    var found: JSON = ["samples": JSON(columns.first?.value.count ?? 0)]
    found["columns"] = .object(JSONObject(columns.map { JSONObject.Member(key: $0.key, value: .array($0.value)) }))
    if interpreted {
        found["interpreted"] = true
        found["tolerance"] = 2
    }
    return GraphStore.Trace(.success(found))
}

private func refusal(_ message: String) -> GraphStore.Trace {
    GraphStore.Trace(.failure(RemoteError(code: RemoteError.invalidParams, message: message)))
}

/// A graph whose one wire holds the number of its draft, so what is on screen says which draft it is of.
private func edit(_ tracing: inout GraphTracing, _ text: String) -> GraphTracing.Draft? {
    tracing.change(text: text, values: JSONObject(), keys: [])
}

private func held(_ tracing: GraphTracing) -> Double? { tracing.shown.columns["wave"]?.first?.doubleValue }

@Test func theCompiledTraceTakesThePlaceOfTheInterpretedOne() throws {
    var tracing = GraphTracing()
    let draft = try #require(edit(&tracing, "one"))
    #expect(draft.number == 1 && draft.text == "one")
    #expect(tracing.uncompiled == nil, "nothing is compiled before the draft has been looked at")
    #expect(tracing.interpreted(answer(["wave": [0.5, 0.25]], interpreted: true), for: 1) == nil)
    #expect(tracing.shown.interpreted && tracing.shown.samples == 2 && held(tracing) == 0.5)
    #expect(tracing.uncompiled == draft)
    tracing.compiled(answer(["wave": [0.5, 0.25]], interpreted: false), for: 1)
    #expect(!tracing.shown.interpreted && tracing.shown.difference == nil && held(tracing) == 0.5)
    #expect(tracing.uncompiled == nil)
}

@Test func anInterpretedAnswerThatComesLastDoesNotReplaceTheCompiledOne() {
    var tracing = GraphTracing()
    _ = edit(&tracing, "one")
    tracing.compiled(answer(["wave": [1.5]], interpreted: false), for: 1)
    #expect(!tracing.shown.interpreted && held(tracing) == 1.5 && tracing.shown.difference == nil)
    // It is still held against it.
    _ = tracing.interpreted(answer(["wave": [1.0]], interpreted: true), for: 1)
    #expect(!tracing.shown.interpreted && held(tracing) == 1.5)
    #expect(tracing.shown.difference?.wire == "wave")
}

@Test func oneDraftIsOutAtATimeAndTheNewestIsNext() throws {
    var tracing = GraphTracing()
    #expect(edit(&tracing, "one")?.number == 1)
    // A value is dragged while the interpreter is at the first draft. The ones in between are never asked about.
    #expect(edit(&tracing, "two") == nil)
    #expect(edit(&tracing, "three") == nil)
    #expect(edit(&tracing, "four") == nil)
    let next = tracing.interpreted(answer(["wave": [1.0]], interpreted: true), for: 1)
    #expect(next?.number == 4 && next?.text == "four")
    // What has come is shown although the drag has gone on, or nothing would move until it stopped.
    #expect(held(tracing) == 1)
    #expect(tracing.uncompiled == nil, "the newest draft has not been worked out yet")
    #expect(edit(&tracing, "five") == nil)
    #expect(tracing.interpreted(answer(["wave": [4.0]], interpreted: true), for: 4)?.number == 5)
    #expect(tracing.interpreted(answer(["wave": [5.0]], interpreted: true), for: 5) == nil)
    #expect(held(tracing) == 5 && tracing.uncompiled?.text == "five")
}

@Test func anAnswerForADraftThatIsGoneIsDropped() {
    var tracing = GraphTracing()
    _ = edit(&tracing, "one")
    _ = tracing.interpreted(answer(["wave": [1.0]], interpreted: true), for: 1)
    _ = edit(&tracing, "two")
    _ = tracing.interpreted(answer(["wave": [2.0]], interpreted: true), for: 2)
    // The machine was busy, and the first draft's program is ready only now.
    tracing.compiled(answer(["wave": [1.0]], interpreted: false), for: 1)
    #expect(held(tracing) == 2 && tracing.shown.interpreted && tracing.shown.difference == nil)
    tracing.compiled(refusal("Native compile failed"), for: 1)
    #expect(tracing.shown.issue.isEmpty)
    #expect(tracing.uncompiled?.number == 2)
    tracing.compiled(answer(["wave": [2.0]], interpreted: false), for: 2)
    #expect(held(tracing) == 2 && !tracing.shown.interpreted)
    _ = tracing.interpreted(answer(["wave": [1.0]], interpreted: true), for: 1)
    #expect(held(tracing) == 2 && !tracing.shown.interpreted)
}

@Test func aDifferenceIsReportedWithTheFirstWireThatHasIt() throws {
    var tracing = GraphTracing()
    _ = edit(&tracing, "one")
    let ours = answer(
        ["phase": [0.1, 0.2, 0.3], "flutter": [0.5, 0.5, 0.5], "armed": [true, true, true], "@out": [1.0, 1.0, 1.0]], interpreted: true)
    let theirs = answer(
        ["phase": [0.1, 0.2, 0.3], "flutter": [0.5, 0.5031, 0.501], "armed": [true, true, false], "@out": [1.0, 9.0, 1.0]], interpreted: false)
    _ = tracing.interpreted(ours, for: 1)
    tracing.compiled(theirs, for: 1)
    let difference = try #require(tracing.shown.difference)
    #expect(difference.wire == "flutter" && difference.sample == 1 && difference.count == 3)
    #expect(difference.interpreted == 0.5 && difference.compiled == 0.5031)
    #expect(difference.title == "flutter differs by 0.003")
    #expect(difference.detail.contains("0.5031") && difference.detail.contains("frame 1") && difference.detail.contains("3 wires"))
    // The compiled values are the ones on screen, and the next draft starts with nothing held against it.
    #expect(!tracing.shown.interpreted && tracing.shown.columns["flutter"]?[1] == 0.5031)
    _ = edit(&tracing, "two")
    _ = tracing.interpreted(ours, for: 2)
    #expect(tracing.shown.difference == nil)
}

@Test func roundingIsNoDifferenceAndAWrongFlagIsOne() {
    // The neighbours of a tenth among 32-bit floats, written with nine digits as both answers write them.
    let tenth: JSON = 0.100000001, twoUp: JSON = 0.100000016, threeUp: JSON = 0.100000024
    #expect(TraceDifference.apart(tenth, tenth) == 0)
    #expect(TraceDifference.apart(tenth, twoUp) == 2 && TraceDifference.apart(threeUp, tenth) == 3)
    #expect(TraceDifference.apart(.number(0), .number(-0.0)) == 0)
    #expect(TraceDifference.apart(.number(1.40129846e-45), .number(-1.40129846e-45)) == 2)
    #expect(TraceDifference.apart(true, false) == .max && TraceDifference.apart(4294967295, 4294967294) == .max && TraceDifference.apart(7, 7) == 0)
    #expect(TraceDifference.apart([1.0, tenth, 3.0], [1.0, threeUp, 3.0]) == 3 && TraceDifference.apart([1.0], [1.0, 2.0]) == .max)

    func between(_ a: [JSON], _ b: [JSON]) -> TraceDifference? {
        TraceDifference(answer(["tone": a], interpreted: true), answer(["tone": b], interpreted: false))
    }
    #expect(between([tenth], [twoUp]) == nil)
    #expect(between([tenth], [threeUp])?.wire == "tone")
    #expect(between([[0.0, 1.0, 2.0]], [[0.0, 1.25, 2.0]])?.title == "tone differs by 0.25")
    #expect(between([false], [true])?.title == "tone differs")
    #expect(between([3], [5])?.title == "tone differs by 2")
    // A wire or a sample that only one of them has is a difference too.
    #expect(between([1.0, 1.0], [1.0])?.sample == 1)
    let missing = TraceDifference(answer(["tone": [1.0]], interpreted: true), answer(["tone": [1.0], "extra": [1.0]], interpreted: false))
    #expect(missing?.wire == "extra" && missing?.interpreted == JSON.null)
}

@Test func aCompilerThatRefusesLeavesTheInterpretedValuesAndSaysWhy() {
    var tracing = GraphTracing()
    _ = edit(&tracing, "one")
    _ = tracing.interpreted(answer(["wave": [1.0]], interpreted: true), for: 1)
    tracing.compiled(refusal("Native compile failed"), for: 1)
    #expect(tracing.shown.interpreted && held(tracing) == 1 && tracing.shown.issue == "Native compile failed")
    #expect(tracing.uncompiled?.number == 1, "it may be asked for again when the graph is next looked at")
    // The next draft's values come without the last one's trouble.
    _ = edit(&tracing, "two")
    _ = tracing.interpreted(answer(["wave": [2.0]], interpreted: true), for: 2)
    #expect(tracing.shown.issue.isEmpty)
}

@Test func anInterpreterThatRefusesWaitsForTheCompiler() {
    var tracing = GraphTracing()
    _ = edit(&tracing, "one")
    _ = tracing.interpreted(refusal("bend is a 'atan' of float, which the graph interpreter does not support yet"), for: 1)
    #expect(tracing.shown.samples == 0 && tracing.shown.issue.contains("atan"))
    #expect(tracing.uncompiled?.number == 1)
    // The compiled values are there then, and the reason stays: it is why they do not follow a drag.
    tracing.compiled(answer(["wave": [1.0]], interpreted: false), for: 1)
    #expect(held(tracing) == 1 && tracing.shown.issue.contains("atan") && tracing.shown.difference == nil)
}

@Test func aDraftThatIsNoValidGraphKeepsTheLastValues() {
    var tracing = GraphTracing()
    _ = edit(&tracing, "one")
    _ = tracing.interpreted(answer(["wave": [1.0]], interpreted: true), for: 1)
    _ = edit(&tracing, "broken")
    #expect(edit(&tracing, "mended") == nil)
    #expect(tracing.interpreted(nil, for: 2)?.text == "mended")
    #expect(held(tracing) == 1)
    #expect(tracing.interpreted(answer(["wave": [3.0]], interpreted: true), for: 3) == nil)
    #expect(held(tracing) == 3 && tracing.uncompiled?.number == 3)
    // Nor is the machine asked to compile one.
    _ = edit(&tracing, "broken again")
    #expect(tracing.interpreted(nil, for: 4) == nil)
    #expect(held(tracing) == 3 && tracing.uncompiled == nil)
}

/// Looks again and again until something is so, for at most `seconds`.
@MainActor private func comes(within seconds: Double, _ condition: () -> Bool) async -> Bool {
    let end = Date().addingTimeInterval(seconds)
    while Date() < end {
        if condition() { return true }
        try? await Task.sleep(for: .milliseconds(15))
    }
    return condition()
}

@Test @MainActor func aDragIsFollowedAndOnlyWhereItEndsIsCompiled() async throws {
    // A service that answers the way the engine's does and writes down what it was asked. A wire holds the number the
    // graph was given. To compile one above a hundred takes it half a minute, as when the machine is in use.
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("graph-trace-" + UUID().uuidString)
    defer { try? FileManager.default.removeItem(at: root) }
    let service = root.appendingPathComponent("Saved/OrraMetal/orra")
    let log = root.appendingPathComponent("asked")
    let path = "OrraMetal/Game/Graphs/Wave.json"
    for file in [service, root.appendingPathComponent(path)] {
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
    }
    try """
        #!/bin/bash
        trap 'kill 0 2>/dev/null; exit 0' TERM INT
        re_id='[{,]"id"[[:space:]]*:[[:space:]]*([0-9]+)'
        re_num='args[^]]*,[[:space:]]*([0-9]+(\\.[0-9]+)?)[[:space:]]*\\]'
        while IFS= read -r line; do
            [[ "$line" =~ $re_id ]] || continue
            id="${BASH_REMATCH[1]}"
            [[ "$line" =~ $re_num ]] || continue
            num="${BASH_REMATCH[1]}"
            num_g="${num%.0}"
            if [[ "$line" == *'"command":"graph.check"'* || "$line" == *'"command": "graph.check"'* ]]; then
                kind="check"
            elif [[ "$line" == *'"quick":true'* || "$line" == *'"quick": true'* ]]; then
                kind="quick"
            else
                kind="compile"
            fi
            printf '%s %s\\n' "$kind" "$num_g" >> "\(log.path)"
            int_part="${num_g%%.*}"
            if [[ "$kind" == "compile" ]] && (( int_part > 100 )); then
                sleep 30 &
                wait $!
            fi
            if [[ "$kind" == "check" ]]; then
                printf '{"id":%s,"ok":{"types":{"wave":"float"},"outputs":{},"gpu":false}}\\n' "$id"
            elif [[ "$kind" == "quick" ]]; then
                printf '{"id":%s,"ok":{"columns":{"wave":[%s,%s,%s]},"samples":3,"cached":true,"interpreted":true,"tolerance":2}}\\n' "$id" "$num_g" "$num_g" "$num_g"
            else
                printf '{"id":%s,"ok":{"columns":{"wave":[%s,%s,%s]},"samples":3,"cached":true}}\\n' "$id" "$num_g" "$num_g" "$num_g"
            fi
        done
        """.write(to: service, atomically: true, encoding: .utf8)
    try FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: service.path)
    try #"{"name": "Wave", "nodes": [{"id": "wave", "op": "add", "args": ["a", 0.5]}]}"#
        .write(to: root.appendingPathComponent(path), atomically: true, encoding: .utf8)

    let workspace = Workspace(root: root)
    let store = GraphStore(workspace: workspace, service: EngineService(workspace: workspace))
    let document = try #require(Document(path: path, workspace: workspace))
    func number() -> Double? { store.traces[path]?.columns["wave"]?.first?.doubleValue }
    func interpreted() -> Bool { store.traces[path]?.interpreted == true }
    func drag(to value: Double) {
        GraphEdits.set(document, [.key("nodes"), .index(0), .key("args"), .index(1)], JSON(value))
        store.examine(document)
    }

    store.examine(document)
    #expect(await comes(within: 10) { number() == 0.5 && interpreted() })
    #expect(store.checks[path]?.ok == true && store.checks[path]?.types["wave"] == "float")
    #expect(await comes(within: 10) { number() == 0.5 && !interpreted() })

    // Forty steps before the first of them is answered: the rest wait, and only the last is asked about.
    for step in 1...40 { drag(to: 100 + Double(step)) }
    #expect(await comes(within: 10) { number() == 140 })
    #expect(interpreted())
    // The machine is busy with the end of that drag when the next change comes, and it is not waited for.
    #expect(await comes(within: 10) { (try? String(contentsOf: log, encoding: .utf8))?.contains("compile 140") == true })
    drag(to: 7)
    #expect(await comes(within: 10) { number() == 7 && interpreted() })
    #expect(await comes(within: 10) { number() == 7 && !interpreted() })
    #expect(store.traces[path]?.difference == nil && store.traces[path]?.issue == "")
    let asked = try String(contentsOf: log, encoding: .utf8).split(separator: "\n").map(String.init)
    #expect(asked.filter { $0.hasPrefix("quick") } == ["quick 0.5", "quick 101", "quick 140", "quick 7"])
    #expect(asked.filter { $0.hasPrefix("compile") } == ["compile 0.5", "compile 140", "compile 7"])
}
