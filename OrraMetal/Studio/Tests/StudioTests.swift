import AppKit
import Foundation
import SwiftUI
import Testing

@testable import OrraKit
@testable import OrraScript
@testable import OrraStudioUI

// MARK: JSON

@Test func jsonKeepsMemberOrderAndRoundTrips() throws {
    let text = #"{"b":1,"a":[true,null,-2.5,"x\né"],"c":{"z":{},"y":[]}}"#
    let parsed = try JSON.parse(text)
    #expect(parsed.serialized() == text)
    #expect(parsed["a"][3].stringValue == "x\né")
    #expect(parsed["missing"]["deeper"].isNull)
    #expect(try JSON.parse(parsed.pretty()) == parsed)
}

@Test func jsonRejectsWhatIsNotJSON() {
    for bad in ["", "{", "[1,]", "{\"a\":1,}", "nul", "\"\u{01}\"", "1 2", "{\"a\" 1}"] {
        #expect(throws: (any Error).self) { try JSON.parse(bad) }
    }
}

@Test func integersAndWholeDoublesReadAlike() throws {
    #expect(try JSON.parse("4").intValue == 4)
    #expect(try JSON.parse("4.0").intValue == 4)
    #expect(try JSON.parse("4.5").intValue == nil)
    #expect(JSON(Double.nan) == .null)
}

// MARK: Launch options

@Test func launchOptionsBecomeTheGamesFlags() {
    var options = LaunchOptions()
    options.width = 1280
    options.samples = 4
    options.inspect = "materials"
    #expect(options.problem() == nil)
    #expect(options.arguments == ["--review", "--width", "1280", "--samples", "4", "--inspect", "materials"])
    #expect(LaunchOptions(json: options.json) == options)
    options.samples = 1
    #expect(options.problem() == nil && LaunchOptions(json: options.json).samples == 1)
}

@Test func launchOptionsRefuseWhatTheGameWould() {
    var options = LaunchOptions()
    options.samples = 3
    #expect(options.problem() != nil)
    options = LaunchOptions()
    options.review = false
    options.site = 2
    #expect(options.problem() != nil)
    options = LaunchOptions()
    options.inspect = "materials; rm -rf"
    #expect(options.problem() != nil)
    options.inspect = ""
    #expect(options.problem() != nil)
    options = LaunchOptions()
    options.site = -1
    #expect(options.problem() != nil)
    #expect(LaunchOptions.malformedOption(in: ["session": "preview"]) != nil)
    #expect(LaunchOptions.malformedOption(in: ["width": "wide"]) != nil)
    #expect(LaunchOptions.malformedOption(in: LaunchOptions().json) == nil)
}

@Test func launchOptionsUseGuardedProjectCommands() {
    let workspace = Workspace(root: FileManager.default.temporaryDirectory)
    #expect(workspace.buildScript() == "exec /bin/bash OrraMetal/build.sh")
    #expect(workspace.testScript("BootContact") == "python3 -B OrraMetal/tests/boot_contact.py")
    var automatic = LaunchOptions()
    #expect(!automatic.arguments.contains("--rays"))
    automatic.rays = "auto"
    #expect(automatic.arguments.suffix(2) == ["--rays", "auto"])
    #expect(workspace.testScript("RemoteProtocolTest") ==
        "/bin/bash OrraMetal/build.sh 'Saved/OrraMetal/RemoteProtocolTest' && 'Saved/OrraMetal/RemoteProtocolTest'")
    #expect(!workspace.testScript("test'; echo oops").contains("oops"))
    var options = LaunchOptions()
    options.width = 1280
    options.samples = 1
    options.inspect = "film-sites"
    options.studio = true
    #expect(workspace.launchScript(options) ==
        "exec /bin/bash 'Play Saint Orra Metal.command' '--review' '--width' '1280' '--samples' '1' '--inspect' 'film-sites'")
    #expect(workspace.launchEnvironment(options)["ORRA_STUDIO"] == "1")
    #expect(JobStore.quoted("Nell's $path") == "'Nell'\\''s $path'")
    options = LaunchOptions()
    options.review = false
    #expect(workspace.launchScript(options) == "exec /bin/bash 'Play Saint Orra Metal.command'")
}

@Test func launchOptionsShareAnExistingJobAcrossStudioAndMCP() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra's test \(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    let workspace = Workspace(root: root)
    let directory = URL(fileURLWithPath: workspace.jobsDirectory).appendingPathComponent("launch-existing")
    try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: true)
    let record: JSON = [
        "kind": "launch", "title": "Session", "createdAt": 1, "pid": JSON(Int(ProcessInfo.processInfo.processIdentifier)),
    ]
    try record.serialized().write(to: directory.appendingPathComponent("job.json"), atomically: true, encoding: .utf8)
    let launch = try JobStore(workspace: workspace).start(kind: "launch", title: "Session", script: "exit 93")
    #expect(launch.id == "launch-existing")
    #expect(JobStore(workspace: workspace).jobs().count == 1)
}

// MCP unit tests (Skills frontmatter/manifest, static tool definitions, engine method tool schemas,
// and Stage path/event parsing) now live in pure C++20 under `OrraMetal/tests/OrraMcpServerTest.cpp`.

// MARK: Code mode, through the real worker process

private let workerBinary = ProcessInfo.processInfo.environment["ORRA_MCP_BINARY"]

private func run(_ code: String, api: [String] = [], globals: JSONObject = JSONObject(), seconds: TimeInterval = 10,
    host: ScriptRunner.Host = { _, _ in .success(.null) }) -> ScriptOutcome
{
    var request = ScriptRunner.Request(code: code)
    request.api = api
    request.apiName = api.isEmpty ? nil : "orra"
    request.globals = globals
    var limits = ScriptRunner.Limits()
    limits.seconds = seconds
    return ScriptRunner(executable: workerBinary ?? "").run(request, limits: limits, host: host)
}

@Suite(.enabled(if: workerBinary != nil, "set ORRA_MCP_BINARY to the built orra-mcp"))
struct CodeMode {
    @Test func returnsTheFunctionsValue() {
        let outcome = run("async () => ({ sum: 1 + 1, list: [1, 'two'] })")
        #expect(outcome.error == nil)
        #expect(outcome.value?["sum"].intValue == 2)
        #expect(outcome.value?["list"][1].stringValue == "two")
        #expect(outcome.sandbox == "applied" || outcome.sandbox == "inherited")
    }

    @Test func readsTheGlobalsItIsGiven() {
        var globals = JSONObject()
        globals["spec"] = ["methods": [["name": "camera.set"], ["name": "sim.pause"]]]
        let outcome = run("async () => spec.methods.map(m => m.name)", globals: globals)
        #expect(outcome.value == ["camera.set", "sim.pause"])
    }

    @Test func callsTheHostAndGetsItsAnswers() {
        var seen: [String] = []
        let outcome = run(
            """
            async () => {
              const a = await orra.math.double({ x: 4 });
              const b = await orra.call('math.double', { x: a.y });
              console.log('doubled twice', b);
              return b.y;
            }
            """, api: ["math.double"]
        ) { method, params in
            seen.append(method)
            return .success(JSON(pairs: ["y": JSON(Int((params["x"].intValue ?? 0) * 2))]))
        }
        #expect(outcome.error == nil)
        #expect(outcome.value?.intValue == 16)
        #expect(seen == ["math.double", "math.double"])
        #expect(outcome.calls == 2)
        #expect(outcome.logs == [#"doubled twice {"y":16}"#])
    }

    @Test func aFailedCallThrowsWithTheHostsWords() {
        let failing: ScriptRunner.Host = { _, _ in
            .failure(RemoteError(code: RemoteError.invalidParams, message: "params.pitch must be at most 0.98"))
        }
        let uncaught = run("async () => orra.camera.set({ pitch: 9 })", api: ["camera.set"], host: failing)
        #expect(uncaught.error == "Error: camera.set: params.pitch must be at most 0.98")
        let caught = run(
            "async () => { try { await orra.camera.set({ pitch: 9 }); } catch (e) { return [e.code, e.method]; } }",
            api: ["camera.set"], host: failing)
        #expect(caught.value == [-32602, "camera.set"])
    }

    @Test func parametersMustBeOneObject() {
        let outcome = run("async () => orra.sim.step(12)", api: ["sim.step"])
        #expect(outcome.error?.contains("takes one object of named parameters") == true)
        #expect(outcome.calls == 0)
    }

    @Test func reportsSyntaxAndRuntimeErrorsWithALine() {
        let syntax = run("async () => { return 1 +; }")
        #expect(syntax.error?.hasPrefix("SyntaxError") == true)
        let runtime = run("async () => {\n  const a = 1;\n  return a.b.c;\n}")
        #expect(runtime.error?.hasPrefix("TypeError") == true)
        #expect(runtime.error?.contains("(line 3)") == true)
        let notFunction = run("42")
        #expect(notFunction.error?.contains("must be one function") == true)
    }

    @Test func stopsAScriptThatNeverFinishes() {
        let began = Date()
        let outcome = run("async () => { for (;;) {} }", seconds: 1)
        #expect(outcome.error?.contains("ran longer than 1 s") == true)
        #expect(Date().timeIntervalSince(began) < 5)
    }

    @Test func stopsAScriptThatWaitsOnNothing() {
        let outcome = run("async () => { await new Promise(() => {}); }")
        #expect(outcome.error?.contains("nothing will settle") == true)
    }

    @Test func stopsAScriptThatEatsMemory() {
        var request = ScriptRunner.Request(code: "async () => { const all = []; for (;;) all.push(new Array(1 << 20).fill(7)); }")
        request.apiName = nil
        var limits = ScriptRunner.Limits()
        limits.seconds = 20
        limits.memoryBytes = 256 << 20
        let outcome = ScriptRunner(executable: workerBinary ?? "").run(request, limits: limits) { _, _ in .success(.null) }
        #expect(outcome.error?.contains("memory") == true)
    }

    @Test func hasNoWayOutExceptTheHost() {
        let outcome = run(
            """
            async () => [typeof __call, typeof __done, typeof __settle, typeof __start, typeof fetch, typeof require,
              typeof setTimeout, typeof process, typeof XMLHttpRequest, typeof readFile, typeof load, typeof orra]
            """)
        #expect(outcome.value == .array(Array(repeating: .string("undefined"), count: 12)))
    }

    @Test func keepsLogsWithinBounds() {
        let outcome = run("async () => { for (let i = 0; i < 1000; i += 1) console.log('line', i); return 'done'; }")
        #expect(outcome.value == "done")
        #expect(outcome.logs.count == 201)
        #expect(outcome.logs.last == "(further output was dropped)")
    }
}

// MARK: JSON edited in place

private let sample = """
    {
      "schema_version": 1,
      "name": "Garment",
      "limits": [0.10, 2.5e-3, 4],
      "resources": [
        {"name": "wool", "density": 1.310, "wet": false},
        {"name": "silk", "density": 1.34, "wet": true}
      ],
      "empty": {},
      "nested": {
        "inner": {
          "gain": 2
        }
      }
    }

    """

@Test func settingOneValueChangesOnlyItsBytes() throws {
    var document = try JSONText(sample)
    try document.set([.key("resources"), .index(1), .key("density")], 1.5)
    #expect(document.text == sample.replacingOccurrences(of: "\"density\": 1.34,", with: "\"density\": 1.5,"))
    // Untouched number spellings survive: 0.10 and 2.5e-3 are still written as they were.
    #expect(document.text.contains("[0.10, 2.5e-3, 4]"))
    try document.set([.key("nested"), .key("inner"), .key("gain")], 3.0)
    #expect(document.text.contains("\"gain\": 3\n"))
    try document.set([.key("name"), ], "Garment \"two\"")
    #expect(document.value["name"].stringValue == "Garment \"two\"")
    try document.set([.key("resources"), .index(0), .key("wet")], true)
    #expect(document.text.contains("{\"name\": \"wool\", \"density\": 1.310, \"wet\": true}"))
}

@Test func appendingFollowsTheStyleAround() throws {
    var document = try JSONText(sample)
    try document.append([.key("resources")], ["name": "linen", "density": 1.5, "wet": false])
    #expect(document.text.contains("""
              {"name": "silk", "density": 1.34, "wet": true},
              {
        """) || document.value["resources"].arrayValue?.count == 3)
    #expect(document.value["resources"][2]["name"].stringValue == "linen")
    try document.append([.key("limits")], 9)
    #expect(document.text.contains("[0.10, 2.5e-3, 4, 9]"))
    try document.insert([.key("empty")], key: "first", 1)
    #expect(document.text.contains("  \"empty\": {\n    \"first\": 1\n  },"))
    try document.insert([.key("nested"), .key("inner")], key: "bias", 0.25)
    #expect(document.text.contains("      \"gain\": 2,\n      \"bias\": 0.25\n    }"))
    #expect(throws: (any Error).self) { try document.insert([.key("nested")], key: "inner", 1) }
}

@Test func removingTakesTheCommaWithIt() throws {
    var document = try JSONText(sample)
    try document.remove([.key("resources"), .index(0)])
    #expect(document.text.contains("\"resources\": [\n    {\"name\": \"silk\", \"density\": 1.34, \"wet\": true}\n  ],"))
    try document.remove([.key("limits"), .index(2)])
    #expect(document.text.contains("[0.10, 2.5e-3]"))
    try document.remove([.key("limits"), .index(0)])
    #expect(document.text.contains("\"limits\": [2.5e-3],"))
    try document.remove([.key("limits"), .index(0)])
    #expect(document.text.contains("\"limits\": [],"))
    try document.remove([.key("nested")])
    #expect(document.text.hasSuffix("  \"empty\": {}\n}\n"))
    #expect(document.value["schema_version"].intValue == 1)
    #expect(throws: (any Error).self) { try document.remove([.key("nope")]) }
}

@Test func refusesAnEditThatWouldBreakTheFile() throws {
    var document = try JSONText("[1, 2]")
    #expect(throws: (any Error).self) { try document.set([.index(5)], 1) }
    #expect(throws: (any Error).self) { try JSONText("{ not json") }
    try document.append([], 3)
    #expect(document.text == "[1, 2, 3]")
}

// MARK: The engine's guides and systems, read from the tree

@Test func headingsAreNotReadOutOfCodeBlocks() {
    let text = """
        # Telemetry
        Intro.
        ```sh
        # 1. Compile all graphs
        ```
        ## 1.3 Typed CVars (`Console.hpp`)
        #notAHeading
        """
    let found = GuideCatalog.headings(in: text)
    #expect(found.map(\.text) == ["Telemetry", "1.3 Typed CVars (Console.hpp)"])
    #expect(found.map(\.level) == [1, 2])
    #expect(found.map(\.line) == [0, 5])
}

@Test func aHeadingNamesTheModulesItPutsInCodeType() {
    #expect(GuideCatalog.named(in: "### 1.3 Typed CVars & Live Command Console (`Console.hpp`)") == ["Console"])
    #expect(GuideCatalog.named(in: "### 4.1 Particles (`GpuVfxPipeline::encodeParticleStep`)") == ["GpuVfxPipeline"])
    #expect(GuideCatalog.named(in: "## Runs at `120 Hz` with `fx::Effect` and `DebugDraw`") == ["Effect", "DebugDraw"])
    #expect(GuideCatalog.anchor("1. Engine Architecture & Design Philosophy") == "1-engine-architecture--design-philosophy")
}

@Test func linksLeadFromTheDocumentTheyAreIn() {
    let guide = "OrraMetal/Engine/Docs/AI/Squads.md"
    #expect(GuideCatalog.resolve("../Combat/Posture.md", from: guide) == "OrraMetal/Engine/Docs/Combat/Posture.md")
    #expect(GuideCatalog.resolve("./Choreography/Paths.md", from: guide) == "OrraMetal/Engine/Docs/AI/Choreography/Paths.md")
    #expect(GuideCatalog.resolve("../../../../Previews/Reviews/Control.png", from: guide) == "Previews/Reviews/Control.png")
    #expect(GuideCatalog.resolve("../a.md", from: "/repo/Skills/one/SKILL.md") == "/repo/Skills/a.md" && GuideCatalog.resolve("/tmp/x.png", from: guide) == "/tmp/x.png")
}

@Test func theManualIsInItsOwnReadingOrderAndNotesFollowIt() {
    func guide(_ path: String) -> Guide { GuideCatalog.guide(path: "OrraMetal/" + path, text: "# " + path) }
    let guides = [
        "Game/City/Harbour.md", "Engine/Docs/AI/Squads.md", "ARCHITECTURE.md", "Engine/Docs/Foundations/02_Resources.md", "Game/MIGRATION.md", "Engine/Docs/Zones.md",
        "Engine/Docs/README.md", "Engine/Docs/Foundations/01_Model.md", "Engine/Docs/AI/Added.md", "Lighting/Research/Rain.md", "Game/Docs/Atelier/Hands.md",
    ].map(guide)
    let index = "Start with [one](Foundations/01_Model.md) and [two](Foundations/02_Resources.md#values), then [squads](AI/Squads.md). See [all](../../ARCHITECTURE.md)."
    let ordered = GuideCatalog.ordered(guides, index: index)
    #expect(ordered.map { String($0.path.dropFirst("OrraMetal/".count)) } == [
        "Engine/Docs/README.md", "Engine/Docs/Zones.md", "Engine/Docs/Foundations/01_Model.md", "Engine/Docs/Foundations/02_Resources.md", "Engine/Docs/AI/Squads.md",
        "Engine/Docs/AI/Added.md", "ARCHITECTURE.md", "Game/MIGRATION.md", "Game/Docs/Atelier/Hands.md", "Game/City/Harbour.md", "Lighting/Research/Rain.md",
    ])
    #expect(ordered.map(\.group) == ["Manual", "Manual", "Foundations", "Foundations", "AI", "AI", "Project", "Game", "Game · Atelier", "Game · City", "Lighting"])
    #expect(ordered.filter(\.isManual).count == 6)
}

@Test func aPictureOnItsOwnLineIsAPicture() {
    let blocks = GuideBlock.parse("Before.\n\n![Two slow steps, in profile](SlowCrouch.gif)\n\nText with ![a mark](a.png) inside.\n")
    guard blocks.count == 3, case .picture(let link, let caption, let line) = blocks[1] else {
        Issue.record("\(blocks)")
        return
    }
    #expect(link == "SlowCrouch.gif" && caption == "Two slow steps, in profile" && line == 2)
    if case .paragraph = blocks[2] {} else { Issue.record("the last is text") }
}

@Test func aSystemIsDescribedByItsOwnFirstComment() {
    // The engine writes its banner after the includes and the namespace.
    let engine = """
        #pragma once

        #include "Engine/Core/Config.hpp"
        #include <vector>

        namespace engine::telemetry {

        // ============================================================================
        // Typed CVar & Live Command Console
        //
        // Registers variables by name and runs commands typed against them.
        // ============================================================================
        class Console {};
        """
    #expect(SystemsCatalog.purpose(of: engine) == "Typed CVar & Live Command Console — Registers variables by name and runs commands typed against them.")
    // A list of features is not a description. What comes before it is.
    let listed = """
        namespace engine::telemetry {
        // ============================================================================
        // Zero-Allocation 3D Debug Primitive Collector
        //
        // Draws lines and boxes for one frame or for a while.
        // Pre-allocates its pools once at initialization:
        //   - Zero heap allocations on the hot path
        //   - 64 KiB default budget
        // ============================================================================
        """
    #expect(SystemsCatalog.purpose(of: listed) == "Zero-Allocation 3D Debug Primitive Collector — Draws lines and boxes for one frame or for a while.")
    // A long description is cut at a word, with a mark that there is more.
    let long = "// " + Array(repeating: "wordy", count: 80).joined(separator: " ") + "\nstruct X {};\n"
    let cut = SystemsCatalog.purpose(of: long)
    #expect(cut.hasSuffix("wordy…") && cut.count <= 241)
    // A licence notice is not a description; the comment after it is.
    let licensed = """
        // Copyright (c) Someone. All rights reserved.

        #pragma once
        /** Blends two poses by weight. */
        struct Blend {};
        """
    #expect(SystemsCatalog.purpose(of: licensed) == "Blends two poses by weight.")
    // A comment inside a function body says nothing about the file.
    #expect(SystemsCatalog.purpose(of: "#pragma once\nint f() {\n    // step one\n    return 1;\n}\n") == "")
    #expect(SystemsCatalog.snake("TerrainIK") == "terrain_ik")
    #expect(SystemsCatalog.snake("QBVH4") == "qbvh4")
}

@Test func membersAreAddedAndRemovedByKey() throws {
    var document = try JSONText("{\n  \"inputs\": {\"a\": \"float\", \"b\": \"bool\"},\n  \"outputs\": {\"x\": \"a\"}\n}\n")
    try document.insert([.key("inputs")], key: "c", "float")
    #expect(document.value["inputs"].objectValue?.keys == ["a", "b", "c"])
    try document.insert([.key("outputs")], key: "y", "b")
    #expect(document.value["outputs"]["y"].stringValue == "b")
    try document.remove([.key("inputs"), .key("a")])
    #expect(document.value["inputs"].objectValue?.keys == ["b", "c"])
    try document.remove([.key("outputs"), .key("x")])
    #expect(document.value["outputs"].objectValue?.keys == ["y"])
    // Whatever was done, the text is still the JSON the value says it is.
    #expect(try JSON.parse(document.text) == document.value)
}

// MARK: What the editors work out for themselves

@Test func unitsAreReadFromFieldNames() {
    #expect(Property.name("densityKgM3") == ("Density", "kg/m³"))
    #expect(Property.name("eyeOffsetCm") == ("Eye offset", "cm"))
    #expect(Property.name("airC") == ("Air", "°C"))
    #expect(Property.name("framesPerSecond") == ("Frames per second", ""))
    // Config files write their keys in snake case, with the unit as the last word.
    #expect(Property.name("reach_cm") == ("Reach", "cm"))
    #expect(Property.name("settle_sec") == ("Settle", "s"))
    #expect(Property.name("max_string_cvar_bytes") == ("Max string cvar", "bytes"))
    #expect(Property.name("schema_version") == ("Schema version", ""))
    #expect(Property.name("storedM3") == ("Stored", "m³") && Property.name("lengthM") == ("Length", "m") && Property.name("impulseNewtonSeconds") == ("Impulse", "N·s"))
    #expect(Property.name("salinityGkg") == ("Salinity", "g/kg") && Property.name("gaugePa") == ("Gauge", "Pa") && Property.name("levelHeardDb") == ("Level heard", "dB"))
    // A capital that only ends a word is not a unit.
    #expect(Property.name("usesGPU") == ("Uses GPU", ""))
    #expect(Property.trimmed(0.00046733) == "0.00047" && Property.trimmed(0) == "0" && Property.trimmed(12.5) == "12.5")
}

@Test func aGraphWithoutPositionsIsLaidOutByFlow() {
    // a feeds b, and b and c feed d. c reads nothing but inputs.
    let items = [
        GraphLayout.Item(id: "a", sources: [], height: 84), GraphLayout.Item(id: "b", sources: ["a"], height: 84),
        GraphLayout.Item(id: "c", sources: [], height: 108), GraphLayout.Item(id: "d", sources: ["b", "c"], height: 84),
    ]
    let placed = GraphLayout.place(items)
    let a = placed["a"]!, b = placed["b"]!, c = placed["c"]!, d = placed["d"]!
    #expect(a.x < b.x && b.x < d.x)
    // c sits just before what reads it, not out at the far left with a.
    #expect(c.x == b.x)
    // Two boxes in one column never overlap.
    let upper = min(b.y, c.y), lower = max(b.y, c.y)
    #expect(lower - upper >= 84 + GraphLayout.rowGap - 0.01)
    // A loop, which a half-edited graph can hold, is still placed.
    let looped = GraphLayout.place([GraphLayout.Item(id: "x", sources: ["y"], height: 84), GraphLayout.Item(id: "y", sources: ["x"], height: 84)])
    #expect(looped.count == 2)
}

@Test func columnsKeepTheirBoxesApartAndCentred() {
    let tops = GraphLayout.stack([(key: "one", centre: 100, height: 40), (key: "two", centre: 100, height: 40), (key: "three", centre: 400, height: 40)], gap: 10)
    #expect(abs(tops["two"]! - tops["one"]! - 50) < 0.01)
    #expect(tops["three"]! > tops["two"]! + 40)
    // The pair that wanted the same place ends up either side of it, not both below it.
    #expect(tops["one"]! < 80 && tops["two"]! + 40 > 100)
}

/// A button with a style of its own has no pointing hand and no give under the press, which is how all of
/// them once were without any picture showing it.
@Test func everyButtonHasTheStyleThatMakesItFeelLikeOne() throws {
    guard let workspace = Workspace.discover() else { return }
    let folder = workspace.path("OrraMetal/Studio/Sources/OrraStudioUI")
    var styled = 0
    for file in try FileManager.default.contentsOfDirectory(atPath: folder) where file.hasSuffix(".swift") {
        let source = try String(contentsOfFile: folder + "/" + file, encoding: .utf8)
        for other in [".buttonStyle(.plain)", ".buttonStyle(.borderless)", ".buttonStyle(.link)", ".buttonStyle(.bordered"] { #expect(!source.contains(other), "\(file) has \(other)") }
        styled += source.components(separatedBy: ".buttonStyle(.studio)").count - 1
    }
    #expect(styled > 40)
}

@Test func aRowIsSharedByNeed() {
    // Room to spare is divided evenly, and each still has what its words need.
    #expect(ShareLayout.widths([50, 40, 30], in: 154, spacing: 2) == [60, 50, 40])
    // Too little room is taken from all in proportion, to the whole width and no further.
    let tight = ShareLayout.widths([60, 30, 30], in: 64, spacing: 2)
    #expect(tight == [30, 15, 15] && ShareLayout.widths([50, 40], in: nil, spacing: 2) == [50, 40] && ShareLayout.widths([], in: 10, spacing: 2).isEmpty)
}

/// A child that counts how often it is asked for its size.
private struct Asked: Layout {
    final class Count { var asked = 0 }
    let count: Count
    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        count.asked += 1
        return CGSize(width: 40, height: 20)
    }
    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {}
}

/// Every number that changes in a panel would otherwise have the whole window measured again, on the thread that
/// draws the game: forty percent of its time on the Fight page.
@MainActor @Test func aPanelIsNotMeasuredFromOutside() {
    func asked(_ view: (Asked) -> AnyView) -> Int {
        let count = Asked.Count()
        let host = NSHostingController(rootView: HStack(spacing: 8) { view(Asked(count: count)); Color.clear.frame(width: 100) })
        // It still fills the height it is given, whatever is in it.
        #expect(host.sizeThatFits(in: CGSize(width: 900, height: 600)).height == 600)
        return count.asked
    }
    // The control: an ordinary frame that fills its room still asks what is in it.
    #expect(asked { child in AnyView(child { Color.clear }.frame(maxWidth: .infinity, maxHeight: .infinity)) } > 0)
    #expect(asked { child in AnyView(child { Color.clear }.steady()) } == 0)
    #expect(asked { child in AnyView(EditorSurface { child { Color.clear } }) } == 0)
    #expect(asked { child in AnyView(EditorSidebar(prompt: "Find", filter: .constant("")) { child { Color.clear } }) } == 0)
}

/// The figures are the game's own, from the street and from the portrait view.
@Test func theLargerOfTheTwoIsTheLimit() throws {
    func scope(_ name: String, _ calls: Int, _ median: Double, _ p95: Double) -> JSON {
        ["name": JSON(name), "calls": JSON(calls), "medianMs": JSON(median), "p95Ms": JSON(p95), "totalMs": JSON(median * Double(calls))]
    }
    let street = PerformanceCard.work([
        scope("Saint Orra scene setup", 1, 6400, 6400), scope("SaintOrra.DrawFrame", 1800, 42.7, 97), scope("SaintOrra.Tick", 9000, 3.54, 4.37),
        scope("SaintOrra.Render", 1800, 18.2, 23.3), scope("Contacts and world", 9000, 0.75, 0.91),
    ])
    #expect(street.map(\.name) == ["Draw frame", "Tick", "Render", "Contacts and world"] && street.map(\.times) == [1, 5, 1, 5])
    #expect(abs(street[1].typical - 17.7) < 0.001 && street[1].once == 3.54 && street[2].slow == 23.3 && street[0].whole && !street[2].whole)
    // Both are over the budget. The processor takes nearly twice as long, and what it spends it on is named.
    let held = PerformanceCard.verdict(gpu: 23.8, work: street, shown: 41.7, slow: 83.3)
    #expect(held.title == "The processor is the limit" && held.reason == "42.7 ms of 16.7 · Render 18.2 · Tick 17.7", "\(held.reason)")
    // A processor that takes as long as the GPU is waiting for it.
    let portrait = PerformanceCard.work([scope("SaintOrra.DrawFrame", 1800, 41.7, 50), scope("SaintOrra.Render", 1800, 30, 35)])
    #expect(PerformanceCard.verdict(gpu: 41, work: portrait, shown: 41.7, slow: 50).title == "The GPU is the limit")
    #expect(PerformanceCard.verdict(gpu: 41, work: [], shown: 41.7, slow: 50).title == "The GPU is the limit")
    let quick = PerformanceCard.work([scope("SaintOrra.DrawFrame", 1800, 9, 11)])
    #expect(PerformanceCard.verdict(gpu: 8, work: quick, shown: 16.7, slow: 17).title == "Inside its budget")
    #expect(PerformanceCard.verdict(gpu: 8, work: quick, shown: 33.3, slow: 34).title == "Frames are waiting")
}

@Test func aFightChangesOnlyWhereItShows() throws {
    func side(_ life: Double, _ progress: Double, _ ticks: Int) -> JSON {
        ["name": "Nell", "life": JSON(life), "lifeFull": 100, "recoverable": 12, "distanceCm": 214, "guard": ["left": true, "right": false, "broken": false],
         "move": ["name": "cut", "ageTicks": JSON(ticks), "phase": "call", "progress": JSON(progress)],
         "parts": [["name": "leftArm", "state": "hurt", "function": 0.62, "integrity": 0.8], ["name": "head", "state": "whole"]], "afflictions": ["bleeding"]]
    }
    let before = try #require(FightStore.Side(side(80, 0.4, 10)))
    #expect(before.life == 0.8 && before.metres == 2.1 && before.left && !before.right && before.ills == ["bleeding"])
    #expect(before.parts == [FightStore.Side.Part(name: "leftArm", state: "hurt", function: 62, integrity: 80)])
    // A hair of healing and the next tick of the same move change nothing that is drawn; a hit does.
    #expect(FightStore.Side(side(80.004, 0.4004, 11)) == before)
    #expect(FightStore.Side(side(71, 0.4, 11)) != before && FightStore.Side(side(80, 0.5, 11)) != before)
    #expect(FightStore.Side(.null) == nil)
    let calm = FightStore.Senses(["target": nil, "interest": 0.2, "side": -3]), same = FightStore.Senses(["target": nil, "interest": 0.2001, "side": -2])
    #expect(calm == same && calm.side == -1 && calm.target == nil && FightStore.Senses(["target": "Bell Widow", "interest": 0.2, "side": -3]) != calm)
}

@Test func markdownIsSplitTheWayTheGuidesWriteIt() {
    let text = "# Title\n\nSome **text**\nmore.\n\n- one\n- two\n  carried\n\n```cpp\nint x;\n```\n\n| A | B |\n| --- | --- |\n| 1 | 2 |\n\n> quote\n\n---\n"
    let read = GuideBlock.parse(text).map { block -> String in
        switch block {
        case .heading(let level, let text, let line): return "h\(level)@\(line):\(text)"
        case .paragraph(let text, let line): return "p@\(line):\(text)"
        case .code(let text, let language, let line): return "code(\(language))@\(line):\(text)"
        case .diagram(_, _, let line): return "diagram@\(line)"
        case .formula(let text, let line): return "formula@\(line):\(text)"
        case .item(let text, let depth, let marker, let line): return "item\(depth)\(marker)@\(line):\(text)"
        case .quote(let text, let line): return "quote@\(line):\(text)"
        case .callout(let kind, let text, let line): return "callout(\(kind))@\(line):\(text)"
        case .table(let rows, let line): return "table@\(line):\(rows)"
        case .picture(let link, let caption, let line): return "picture(\(link))@\(line):\(caption)"
        case .rule(let line): return "rule@\(line)"
        }
    }
    #expect(read == [
        "h1@0:Title", "p@2:Some **text** more.", "item0•@5:one", "item0•@6:two carried", "code(cpp)@9:int x;",
        "table@13:[[\"A\", \"B\"], [\"1\", \"2\"]]", "quote@17:quote", "rule@19",
    ])
}

// MARK: Settings: defaults, presets and the project's own overrides

@Test func aModulesOwnReaderGivesEachSettingItsLimits() {
    let source = """
        cfg.reachCm = r.requireFloat( "reach_cm", 0.f, 500.f );
        cfg.iterations = r.requireUint( "velocity_iterations", 1u, 64u );
        cfg.capacity = r.requireUintAtLeast( "initial_capacity", 16u );
        cfg.parallel = r.requireBool( "enable_parallel" );
        cfg.name = r.requireString( "profile", false );
        cfg.gravity = r.requireVec3As<simd_float3>( "gravity_mps2", -100.f, 100.f );
        cfg.cap = r.requireFloat( "ceiling", 0.f, std::numeric_limits<float>::max() );
        cfg.big = r.requireSizeAtLeast( "pool_bytes" );
        cfg.samples = r.requireFloatVector( "weights", 1u, 8u, 0.f, 1.f );
        a.x = sub.requireFloat( "gain", 0.f, 1.f );
        b.x = other.requireFloat( "gain", 0.f, 8.f );
        auto unrelated = requireConfigOrThrow( load() );
        """
    let rules = SettingsCatalog.rules(in: source)
    #expect(rules["reach_cm"] == SettingRule(kind: .real, least: 0, most: 500))
    #expect(rules["velocity_iterations"] == SettingRule(kind: .whole, least: 1, most: 64))
    #expect(rules["initial_capacity"] == SettingRule(kind: .whole, least: 16, most: nil))
    #expect(rules["enable_parallel"] == SettingRule(kind: .toggle, least: nil, most: nil))
    #expect(rules["profile"]?.kind == .text)
    #expect(rules["gravity_mps2"] == SettingRule(kind: .vector, least: -100, most: 100))
    // A limit that is a named constant, not a number, is no limit here.
    #expect(rules["ceiling"] == SettingRule(kind: .real, least: 0, most: nil))
    #expect(rules["pool_bytes"] == SettingRule(kind: .whole, least: 0, most: nil))
    #expect(rules["weights"]?.kind == .list)
    // Read twice under different limits, a key keeps its kind and no limits.
    #expect(rules["gain"] == SettingRule(kind: .real, least: nil, most: nil))
    #expect(rules.count == 10)
    #expect(SettingsCatalog.number("1'000'000u") == 1_000_000 && SettingsCatalog.number("-1.5e3f") == -1500 && SettingsCatalog.number("kMost") == nil)
}

@Test func theProjectOverridesOneKeyAndTakesItBack() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-settings-\(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    func put(_ text: String, at relative: String) throws {
        let file = root.appendingPathComponent(relative)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try text.write(to: file, atomically: true, encoding: .utf8)
    }
    let config = "OrraMetal/Engine/Config/Physics/Rigid/parallel_solver_config.json"
    try put(#"{"schema_version":1,"presets":[]}"#, at: "OrraMetal/Game/Config/Runtime/studio_profiles_config.json")
    try put(#"{"default_presets_relative_dir":"Engine/Presets","manifest_filename":"preset_manifest.json","max_discovery_depth":8,"max_stack_depth":4}"#,
            at: "OrraMetal/Engine/Config/Core/preset_library_config.json")
    try put(#"{"schema_version": 1, "velocity_iterations": 8, "enable_parallel": true, "pool": {"bytes": 64, "count": 2}}"#, at: config)
    let presetHome = "OrraMetal/Engine/Presets/Subsystems/Physics/Fast"
    try put(#"{"schema_version": 1, "velocity_iterations": 16, "pool": {"count": 4}}"#, at: presetHome + "/Physics/Rigid/parallel_solver_config.json")
    try put(
        #"{"schema_version": 1, "id": "Subsystems/Physics/Fast", "category": "Subsystems", "domain": "Physics", "title": "Fast", "summary": "More iterations.", "recommended_stack_layer": 5, "tags": ["physics"], "overridden_modules": ["Physics/Rigid/parallel_solver_config.json"], "tradeoffs": {"cpu_impact": "high"}}"#,
        at: presetHome + "/preset_manifest.json")

    let workspace = Workspace(root: root)
    let presets = PresetCatalog.scan(workspace)
    #expect(presets.count == 1 && presets[0].id == "Subsystems/Physics/Fast" && presets[0].domain == "Physics" && presets[0].layer == 5)
    #expect(presets[0].modules == ["Physics/Rigid/parallel_solver_config.json"] && presets[0].tradeoffs.first?.key == "cpu_impact")
    let settings = ProjectSettings(workspace: workspace)
    let standard = try JSON.parse(Data(contentsOf: root.appendingPathComponent(config)))

    // With nothing chosen the file reads as it is, and a launch gets no override directories.
    var now = settings.resolved(config, standard: standard, presets: presets)
    #expect(now.values == standard && now.origins.isEmpty)
    #expect(settings.overrideDirectories(presets).isEmpty)

    // A preset changes what it names and nothing else, merging into nested objects.
    try settings.setStack(["Subsystems/Physics/Fast"])
    now = settings.resolved(config, standard: standard, presets: presets)
    #expect(now.values["velocity_iterations"].intValue == 16 && now.origins["velocity_iterations"] == .preset("Fast"))
    #expect(now.values["pool"]["bytes"].intValue == 64 && now.values["pool"]["count"].intValue == 4)
    #expect(now.values["enable_parallel"].boolValue == true && now.origins["enable_parallel"] == nil)

    // The project's own override sits over the preset, in the layout the engine looks for.
    try settings.set(config, ["velocity_iterations"], 24, schemaVersion: standard["schema_version"])
    try settings.set(config, ["pool", "bytes"], 128, schemaVersion: standard["schema_version"])
    now = settings.resolved(config, standard: standard, presets: presets)
    #expect(now.values["velocity_iterations"].intValue == 24 && now.origins["velocity_iterations"] == .project)
    #expect(now.values["pool"]["bytes"].intValue == 128 && now.values["pool"]["count"].intValue == 4)
    let written = "OrraMetal/Game/Overrides/Engine/Config/Physics/Rigid/parallel_solver_config.json"
    #expect(settings.overridePath(for: config) == written)
    let patch = try JSON.parse(Data(contentsOf: root.appendingPathComponent(written)))
    #expect(patch == ["schema_version": 1, "velocity_iterations": 24, "pool": ["bytes": 128]])
    #expect(settings.overrideDirectories(presets) == [workspace.path(presetHome), workspace.path("OrraMetal/Game/Overrides")])
    #expect(workspace.launchEnvironment(LaunchOptions())["ORRA_CONFIG_OVERRIDES"] == nil)

    // Taking the overrides back leaves no file, and the preset's value shows again.
    try settings.reset(config, ["pool", "bytes"])
    try settings.reset(config, ["velocity_iterations"])
    #expect(!FileManager.default.fileExists(atPath: root.appendingPathComponent(written).path))
    now = settings.resolved(config, standard: standard, presets: presets)
    #expect(now.values["velocity_iterations"].intValue == 16 && now.values["pool"]["bytes"].intValue == 64)
    try settings.setStack([])
    #expect(settings.overrideDirectories(presets).isEmpty)
    #expect(!FileManager.default.fileExists(atPath: workspace.path("OrraMetal/Game/Overrides")))
    #expect(settings.resolved(config, standard: standard, presets: presets).values == standard)
}

@Test func theStudioStackKeepsAuthoredOrderAcrossLaunchers() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-stack-\(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    let workspace = Workspace(root: root)
    let settings = ProjectSettings(workspace: workspace)
    func put(_ text: String, _ path: String) throws {
        let file = root.appendingPathComponent(path)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try text.write(to: file, atomically: true, encoding: .utf8)
    }
    let selection = "OrraMetal/Game/Config/Runtime/studio_profiles_config.json"
    let local = "OrraMetal/Game/Overrides/Game/Config/Runtime/studio_profiles_config.json"
    let module = "OrraMetal/Engine/Config/Input/Frontier/input_config.json"
    let config: JSON = ["schema_version": 1, "limit": 1, "threshold": 10]
    let library = "OrraMetal/Engine/Config/Core/preset_library_config.json"
    let shelf = "OrraMetal/TestLibrary/"
    try put(#"{"default_presets_relative_dir":"TestLibrary","manifest_filename":"manifest.json","max_discovery_depth":8,"max_stack_depth":2}"#, library)
    try put(#"{"schema_version":1,"presets":["Street","Film"]}"#, selection)
    try put(#"{"id":"Street","title":"Street","recommended_stack_layer":8,"overridden_modules":["Input/Frontier/input_config.json"]}"#,
            shelf + "Street/manifest.json")
    try put(#"{"limit":2,"threshold":11}"#, shelf + "Street/Input/Frontier/input_config.json")
    try put(#"{"limit":3}"#, shelf + "Street/Engine/Config/Input/Frontier/input_config.json")
    try put(#"{"category":"Catalog","domain":"Input","presets":[{"id":"Film","title":"Film","recommended_stack_layer":1,"overrides":{"Input/Frontier/input_config.json":{"limit":4}}}]}"#,
            shelf + "Film.preset_catalog.json")
    let presets = PresetCatalog.scan(workspace)
    #expect(settings.applied(presets).map(\.id) == ["Street", "Film"])
    #expect(settings.resolved(module, standard: config, presets: presets).values["limit"].intValue == 4)
    try settings.setStack(["Film", "Street"])
    let patch = try JSON.parse(Data(contentsOf: root.appendingPathComponent(local)))
    #expect(patch == ["schema_version": 1, "presets": ["Film", "Street"]])
    let now = settings.resolved(module, standard: config, presets: presets)
    #expect(now.values["limit"].intValue == 3 && now.values["threshold"].intValue == 11)
    let remote = ProcessInfo.processInfo.environment["ORRA_REMOTE"] ?? ""
    #expect(workspace.launchEnvironment(LaunchOptions()) == ["ORRA_REMOTE": remote.hasPrefix("/") ? remote : "1"])
    try settings.setStack([])
    #expect(settings.stack().isEmpty && FileManager.default.fileExists(atPath: workspace.path(local)))
    #expect(settings.resolved(module, standard: config, presets: presets).values == config)
    try settings.setStack(["Street", "Film"])
    #expect(!FileManager.default.fileExists(atPath: workspace.path(local)))
    #expect(throws: (any Error).self) { try settings.setStack(["Street", "Street"]) }
    #expect(throws: (any Error).self) { try settings.setStack(["../Outside"]) }
    #expect(throws: (any Error).self) { try settings.setStack(["Street", "Film", "Third"]) }
    try put(#"{"presets":["Street",9]}"#, local)
    #expect(throws: (any Error).self) { try settings.setStack([]) }
    try FileManager.default.removeItem(atPath: workspace.path(selection))
    #expect(throws: (any Error).self) { try settings.readStack() }
}

// MARK: Parts of a system

@MainActor @Test func aPartIsNamedInsideItsSystem() {
    let frontier = SystemsStore.Area(layer: "Engine", directory: "Physics/Rigid/Frontier", count: 3, live: 0)
    #expect(frontier.title == "Rigid · Frontier")
    #expect(frontier.optional)
    #expect(frontier.ref == ObjectRef(.systems, "part", "Engine/Physics/Rigid/Frontier", title: "Rigid · Frontier"))
    // A cinema subsystem is opt-in as well; a part that sits beside one is not.
    #expect(SystemsStore.Area(layer: "Engine", directory: "Camera/CinemaFrontier", count: 3, live: 0).optional)
    #expect(!SystemsStore.Area(layer: "Engine", directory: "Physics/Rigid", count: 5, live: 3).optional)
    // The files at the top of a system are the part named after it.
    #expect(SystemsStore.Area(layer: "Engine", directory: "Physics", count: 2, live: 1).title == "Physics")
    #expect(SystemsStore.Area(layer: "Game", directory: "", count: 2, live: 1).title == "Game")
}

@MainActor @Test func aPartAndItsModulesStayOnTheirSystemsTab() {
    let system = ObjectRef(.systems, "system", "Engine/Physics", title: "Physics")
    #expect(StudioNavigator.document(of: ObjectRef(.systems, "part", "Engine/Physics/Rigid/Frontier", title: "Rigid · Frontier")) == system)
    #expect(StudioNavigator.document(of: ObjectRef(.systems, "module", "OrraMetal/Engine/Physics/Rigid/Joints.hpp", title: "Joints")) == system)
    // A part at the top of a layer has no directory of its own and stays with the layer.
    #expect(StudioNavigator.document(of: ObjectRef(.systems, "part", "Game/", title: "Game"))?.key == "Game/Game")
}

// MARK: What the guides draw

@Test func aGuidesOwnMarkdownIsUnderstood() {
    let text = """
        > [!WARNING]
        > Mind the **gap**.
        > - one
        > - two

        - [ ] to do
        - [x] done

        | A \\| B | C |
        | --- | --- |
        | `x` | 2 |

        $$E = mc^2$$

        $$
        a
        + b
        $$

        1. step
           ```sh
           run
             deeper
           ```
        """
    let read = GuideBlock.parse(text).map { block -> String in
        switch block {
        case .callout(let kind, let text, _): return "\(kind):\(text)"
        case .item(let text, _, let marker, _): return marker + text
        case .table(let rows, _): return "\(rows)"
        case .formula(let source, _): return source
        case .code(let source, let language, _): return language + ":" + source
        default: return "?"
        }
    }
    #expect(read == [
        "WARNING:Mind the **gap**.\n• one\n• two", "☐to do", "☑done", #"[["A | B", "C"], ["`x`", "2"]]"#, "E = mc^2", "a\n+ b", "1.step", "sh:run\n  deeper",
    ])
}

@Test func formulasAreToldFromMoneyAndCode() {
    let (text, found) = GuideBlock.formulas(in: #"costs $5 or $6, `$HOME$`, but $x_1$ and $$y$$ and \$z$"#)
    #expect(found == ["x_1", "y"])
    #expect(text.contains("$5 or $6") && text.contains("`$HOME$`"))
    #expect(String(GuideBlock.inline("so $a \\le \\frac{1}{2}$ holds").characters).contains("≤"))
}

@Test func aFlowchartIsReadAndLaidOutWithoutOverlaps() throws {
    let source = """
        flowchart TD
            A["One<br/>two"] --> B{"x <= 1?"}
            B -- Yes --> C & D
            B -->|No| E(("stop"))
            subgraph S1["A group"]
                C["see (this)"] --> D[plain (with) brackets]
            end
            A -.-> S1
            E ==> A
        """
    guard case .flow(let flow) = Diagram.parse(source) else {
        Issue.record("not read as a flowchart")
        return
    }
    #expect(flow.nodes.map(\.id) == ["A", "B", "C", "D", "E"])
    #expect(flow.nodes.map(\.title) == ["One\ntwo", "x <= 1?", "see (this)", "plain (with) brackets", "stop"])
    #expect(flow.nodes.map(\.shape) == [.box, .decision, .box, .box, .circle])
    #expect(flow.nodes.filter { $0.group == "S1" }.map(\.id) == ["C", "D"])
    #expect(flow.links.map { "\($0.from)>\($0.to):\($0.label)" } == ["A>B:", "B>C:Yes", "B>D:Yes", "B>E:No", "C>D:", "A>S1:", "E>A:"])
    #expect(flow.links[5].dashed && flow.links[6].thick && !flow.links[0].dashed)

    let plan = FlowFigure(flow).plan
    let frames = flow.nodes.compactMap { plan.nodes[$0.id] }
    #expect(frames.count == 5)
    for (index, first) in frames.enumerated() {
        for second in frames[(index + 1)...] { #expect(!first.insetBy(dx: 1, dy: 1).intersects(second)) }
        #expect(first.minX >= -1 && first.minY >= -1 && first.maxX <= plan.size.width + 1 && first.maxY <= plan.size.height + 1)
    }
    let group = try #require(plan.groups["S1"])
    for node in flow.nodes {
        let frame = try #require(plan.nodes[node.id])
        #expect(node.group == "S1" ? group.contains(frame) : !group.insetBy(dx: 1, dy: 1).intersects(frame))
    }
    #expect(plan.routes.count == flow.links.count && plan.routes.allSatisfy { $0.points.count >= 2 })
    // What is asked comes before what is answered.
    #expect(try #require(plan.nodes["A"]).maxY < #require(plan.nodes["B"]).minY)
}

@Test func theOtherDiagramsAreRead() {
    guard case .flow(let states) = Diagram.parse("stateDiagram-v2\n[*] --> Idle\nIdle --> Run : go\nRun --> Run : again\nstate Run {\n  [*] --> Fast\n}\nnote right of Idle\n  waits\nend note\nRun --> [*]")
    else {
        Issue.record("states")
        return
    }
    #expect(states.groups.map(\.id) == ["Run"])
    #expect(states.nodes.contains { $0.shape == .start && $0.group == nil } && states.nodes.contains { $0.shape == .start && $0.group == "Run" })
    #expect(states.nodes.contains { $0.shape == .note && $0.title == "waits" } && states.nodes.contains { $0.shape == .end })

    guard case .flow(let classes) = Diagram.parse("classDiagram\nclass Pool~Node~ {\n  -vector~int~ free_\n  +take() Node\n}\nPool \"1\" *-- \"many\" Node : owns\nNode ..> Pool") else {
        Issue.record("classes")
        return
    }
    #expect(classes.nodes.map(\.title) == ["Pool<Node>", "Node"])
    #expect(classes.nodes[0].rows == ["-vector<int> free_", "+take() Node"])
    #expect(classes.links[0].start == .diamond && classes.links[0].endText == "many" && classes.links[0].label == "owns" && classes.links[1].dashed)

    guard case .flow(let entities) = Diagram.parse("erDiagram\nA ||--o{ B : \"holds\"\nB {\n  int id PK\n}") else {
        Issue.record("entities")
        return
    }
    #expect(entities.links[0].startText == "1" && entities.links[0].endText == "0..n" && entities.nodes[1].rows == ["int id PK"])

    guard case .sequence(let sequence) = Diagram.parse(
        "sequenceDiagram\nparticipant G as \"The game\"\nloop each tick\nG->>S: \"ask\"\nS-->>G: answer\nend\nNote over G,S: both\nG--xS: lost\nG->>G: think")
    else {
        Issue.record("sequence")
        return
    }
    #expect(sequence.actors.map(\.title) == ["The game", "S"])
    #expect(sequence.steps == [
        .open(kind: "loop", title: "each tick"), .message(from: 0, to: 1, text: "ask", dashed: false, lost: false, both: false),
        .message(from: 1, to: 0, text: "answer", dashed: true, lost: false, both: false), .close, .note(from: 0, to: 1, side: .over, text: "both"),
        .message(from: 0, to: 1, text: "lost", dashed: true, lost: true, both: false), .message(from: 0, to: 0, text: "think", dashed: false, lost: false, both: false),
    ])
    let plan = SequencePlan(sequence)
    #expect(plan.lanes.count == 2 && plan.frames.count == 1 && plan.messages.count == 4 && plan.messages.map(\.y) == plan.messages.map(\.y).sorted())

    guard case .chart(let chart) = Diagram.parse("xychart-beta\ntitle \"Sizes\"\nx-axis \"Kind\" [\"a, b\", c]\ny-axis \"MiB\" 0 --> 20\nbar \"Before\" [12.50, 3]\nline [1, +2]") else {
        Issue.record("chart")
        return
    }
    #expect(chart.categories == ["a, b", "c"] && chart.across == "Kind" && chart.up == "MiB" && chart.high == 20)
    #expect(chart.series.map(\.name) == ["Before", ""] && chart.series[0].written == ["12.50", "3"] && chart.series[1].values == [1, 2])
}

@Test func texIsSet() {
    func words(_ tex: String) -> String { String(MathParser.parse(tex).inline(size: 14, colour: .white).characters).filter { !$0.isWhitespace } }
    #expect(words(#"\alpha_{ij} \le \frac{a+b}{2}"#) == "αij≤(a+b)/2")
    #expect(words(#"\mathbf{v} = \sqrt{x^2 + y^2}\,\text{ cm s}^{-1}"#) == "v=√(x2+y2)cms−1")
    #expect(words(#"\left\lfloor x \right\rfloor \in \mathbb{R}"#) == "⌊x⌋∈ℝ")
    let one = MathSetter.set(MathParser.parse("x"), size: 17)
    let built = MathSetter.set(MathParser.parse(#"\frac{x}{y}"#), size: 17)
    let cases = MathSetter.set(MathParser.parse(#"f = \begin{cases} 0 & x < 0 \\ 1 & \text{otherwise} \end{cases}"#), size: 17)
    #expect(one.width > 0 && built.above > one.above && built.below > one.below)
    #expect(cases.above + cases.below > (built.above + built.below) * 1.1 && cases.width > built.width * 3)
}

/// Every diagram and formula in the manual as it is now. New notation may appear there at any time,
/// so this asks for nearly all of them and names the ones it could not read.
@Test func nearlyEveryDiagramInTheManualIsRead() throws {
    guard let workspace = Workspace.discover(), FileManager.default.fileExists(atPath: workspace.path(GuideCatalog.root)) else { return }
    let library = GuideLibrary(workspace: workspace)
    var read = 0
    var missed: [String] = []
    var strange: [String: Int] = [:]
    for guide in library.guides() {
        for block in GuideBlock.parse(library.text(of: guide.path) ?? "") {
            switch block {
            case .diagram(let diagram, _, _):
                read += 1
                if case .flow(let flow) = diagram {
                    let plan = FlowFigure(flow).plan
                    #expect(plan.size.width.isFinite && plan.size.height.isFinite && plan.size.width < 20_000)
                }
                if case .sequence(let sequence) = diagram { #expect(SequencePlan(sequence).size.height > 0) }
            case .code(_, let language, let line) where language == "mermaid":
                missed.append("\(guide.path):\(line + 1)")
            case .formula(let source, _):
                for name in unknown(MathParser.parse(source)) { strange[name, default: 0] += 1 }
            default:
                continue
            }
        }
    }
    let shelves = library.guides().reduce(into: (manual: 0, notes: 0)) { if $1.isManual { $0.manual += 1 } else { $0.notes += 1 } }
    print("guides: \(shelves.manual) in the manual and \(shelves.notes) notes; diagrams read: \(read), not read: \(missed.count) \(missed.prefix(8)); TeX commands shown by name: \(strange)")
    #expect(shelves.manual > 0 && library.guides().first?.path == GuideCatalog.index)
    #expect(Double(read) >= Double(read + missed.count) * 0.95)
}

/// The commands a formula kept as names because they are not known.
private func unknown(_ node: MathNode) -> [String] {
    switch node {
    case .glyph(let text, _, .function):
        let known = ["max", "min", "exp", "log", "ln", "sin", "cos", "tan", "cot", "arcsin", "arccos", "arctan", "sinh", "cosh", "tanh", "det", "lim", "arg", "deg", "mod"]
        return known.contains(text) || text.contains(" ") ? [] : [text]
    case .row(let items): return items.flatMap(unknown)
    case .scripts(let base, let below, let above): return unknown(base) + (below.map(unknown) ?? []) + (above.map(unknown) ?? [])
    case .fraction(let over, let under): return unknown(over) + unknown(under)
    case .root(let inside, _), .accent(_, let inside), .fenced(_, let inside, _): return unknown(inside)
    case .table(let rows, _, _, _): return rows.flatMap { $0.flatMap(unknown) }
    default: return []
    }
}

@Test func aGameThatDoesNotAnswerIsStillOpen() throws {
    // Short, since a socket's path has room for little more than a hundred letters.
    let root = URL(fileURLWithPath: "/tmp/orra-\(UUID().uuidString.prefix(8))")
    defer { try? FileManager.default.removeItem(at: root) }
    let workspace = Workspace(root: root)
    try FileManager.default.createDirectory(atPath: (workspace.socketPath as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
    #expect(!RemoteClient.listens(at: workspace.socketPath))
    // A listener that never answers, as a game is while a device wakes.
    let door = socket(AF_UNIX, SOCK_STREAM, 0)
    _ = fcntl(door, F_SETFD, FD_CLOEXEC)
    var address = sockaddr_un()
    address.sun_family = sa_family_t(AF_UNIX)
    let bytes = Array(workspace.socketPath.utf8)
    try #require(bytes.count < MemoryLayout.size(ofValue: address.sun_path))
    withUnsafeMutableBytes(of: &address.sun_path) { $0.copyBytes(from: bytes) }
    let bound = withUnsafePointer(to: &address) { $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { bind(door, $0, socklen_t(MemoryLayout<sockaddr_un>.size)) } }
    #expect(bound == 0 && listen(door, 4) == 0)
    #expect(RemoteClient.listens(at: workspace.socketPath))
    // Another session is refused, and nothing is left waiting to open later.
    #expect(throws: JobError.self) { try JobStore(workspace: workspace).start(kind: "launch", title: "Saint Orra", script: "exit 0") }
    #expect(JobStore(workspace: workspace).active(kind: "launch") == nil)
    close(door)
    // Other tests start programs at the same time. Each holds everything of this one for the moment it takes to
    // begin, and the door with it.
    for _ in 0..<60 where RemoteClient.listens(at: workspace.socketPath) { usleep(50_000) }
    #expect(!RemoteClient.listens(at: workspace.socketPath))
}

// MARK: Searching and reading the manual

@Test func theManualIsSearchedBySectionAndReadInParts() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-guides-\(UUID().uuidString)")
    let docs = root.appendingPathComponent("OrraMetal/Engine/Docs/Combat")
    try FileManager.default.createDirectory(at: docs, withIntermediateDirectories: true)
    defer { try? FileManager.default.removeItem(at: root) }
    let long = (1...60).map { "Line \($0) about stagger." }.joined(separator: "\n")
    try "# Posture\n\nIntro.\n\n## Breaking a guard\n\nPosture falls when a **parry** is late.\n\n### Numbers\n\n\(long)\n\n## Other\n\nNothing here.\n"
        .write(to: docs.appendingPathComponent("Posture.md"), atomically: true, encoding: .utf8)
    try "# Sound\n\nA parry rings.\n".write(to: docs.deletingLastPathComponent().appendingPathComponent("Sound.md"), atomically: true, encoding: .utf8)
    let library = GuideLibrary(workspace: Workspace(root: root))

    #expect(library.guides().map(\.title) == ["Sound", "Posture"])
    let found = library.find("parry posture")
    #expect(found.first?.section == "Breaking a guard" && found.first?.text == "Posture falls when a parry is late.")
    #expect(library.find("PARRY").map(\.guide).sorted() == ["Posture", "Sound"])
    #expect(library.find("parry", within: "sound").count == 1 && library.find("no such words").isEmpty)

    let guide = try #require(library.guide(named: "Posture.md"))
    let whole = try #require(library.read(guide, section: "breaking a guard", limit: 400))
    #expect(whole.cut && whole.parts.map(\.text) == ["Numbers"] && whole.text.hasPrefix("## Breaking a guard"))
    let part = try #require(library.read(guide, line: whole.parts[0].line + 5, limit: 60_000))
    #expect(part.heading?.text == "Numbers" && !part.cut && part.text.hasSuffix("Line 60 about stagger."))
    let outline = try #require(library.read(guide))
    #expect(outline.heading == nil && outline.text.hasSuffix("Intro.") && outline.parts.map(\.text) == ["Breaking a guard", "Numbers", "Other"])
    #expect(library.read(guide, section: "absent") == nil)
}

// MARK: What the game makes of the settings

@Test func sessionsSayWhichSettingsTheGameReads() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-usage-\(UUID().uuidString)")
    let receipts = root.appendingPathComponent("Saved/OrraMetal/Shots")
    try FileManager.default.createDirectory(at: receipts, withIntermediateDirectories: true)
    defer { try? FileManager.default.removeItem(at: root) }
    let workspace = Workspace(root: root)
    #expect(UsageCatalog.read(workspace).reads("OrraMetal/Engine/Config/Core/jobs_config.json") == nil)

    try #"{"assets":{"OrraMetal/Engine/Config/Core/jobs_config.json":"a","OrraMetal/Engine/Config/Core/jobs_config.json#layer/1":"b","Art/x.orra":"c"}}"#
        .write(to: receipts.appendingPathComponent("1.json"), atomically: true, encoding: .utf8)
    try #"{"assets":{"OrraMetal/Game/Config/Audio/sound_config.json":"a"}}"#.write(to: receipts.appendingPathComponent("2.json"), atomically: true, encoding: .utf8)
    try "not json".write(to: receipts.appendingPathComponent("3.json"), atomically: true, encoding: .utf8)
    let usage = UsageCatalog.read(workspace)
    #expect(usage.configs == ["OrraMetal/Engine/Config/Core/jobs_config.json", "OrraMetal/Game/Config/Audio/sound_config.json"] && usage.sessions == 2)
    #expect(usage.reads("OrraMetal/Engine/Config/UI/ui_engine_config.json") == false && usage.reads(nil) == nil)
}

@Test func aReaderSaysWhatCannotChange() {
    let source = """
        cfg.side = r.requireInt( "side", 16, 256 );
        auto layout = [&]( bool matches, const char* key ) {
            if ( !matches )
                r.fail( ConfigErrorCode::RangeViolation, key,
                        "Field disagrees with the " "installed page layout" );
        };
        layout( cfg.side == City::side, "side" );
        const auto sill = City::window.sill;
        layout( cfg.sill.x == sill.x && cfg.sill.y == sill.y,
                "sill_cm" );
        relayout( cfg.other == 2, "other" );
        auto unrelated = [&]( bool on ) { return on; };
        """
    #expect(SettingsCatalog.fixed(in: source) == ["side": "Field disagrees with the installed page layout", "sill_cm": "Field disagrees with the installed page layout"])
    let rules = SettingsCatalog.rules(in: #"r.requireUint( "bytes", 64u << 10, 64u << 20 ); r.requireFloat( "gain", 0.f ); r.requireUint( "n", 1u, 4u * 1024u );"#)
    #expect(rules["bytes"] == SettingRule(kind: .whole, least: 65536, most: 67_108_864) && rules["n"]?.most == 4096)
}

@Test func aStackSaysWhoWinsAndWhereEachValueComesFrom() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-stack-\(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    let workspace = Workspace(root: root)
    func put(_ text: String, _ path: String) throws {
        let file = root.appendingPathComponent(path)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try text.write(to: file, atomically: true, encoding: .utf8)
    }
    let config = "OrraMetal/Engine/Config/Sky/sky_config.json"
    try put(#"{"schema_version":1,"default_presets_relative_dir":"Engine/Presets","manifest_filename":"preset_manifest.json","max_discovery_depth":8,"max_stack_depth":32}"#,
            "OrraMetal/Engine/Config/Core/preset_library_config.json")
    try put(#"{"schema_version":1,"presets":["Day","Dusk"]}"#, "OrraMetal/Game/Config/Runtime/studio_profiles_config.json")
    try put(#"{"schema_version":1,"haze":1,"sun":{"hour":9,"size":2},"stars":true}"#, config)
    for (id, body) in [("Day", #"{"haze":2,"sun":{"hour":12}}"#), ("Dusk", #"{"sun":{"hour":19},"stars":true}"#)] {
        try put(#"{"schema_version":1,"id":"\#(id)","category":"Look","domain":"Sky","title":"\#(id) light","summary":"","recommended_stack_layer":3,"overridden_modules":["Sky/sky_config.json"]}"#,
                "OrraMetal/Engine/Presets/\(id)/preset_manifest.json")
        try put(body, "OrraMetal/Engine/Presets/\(id)/Sky/sky_config.json")
    }
    try put(#"{"schema_version":1,"sun":{"size":3}}"#, "OrraMetal/Game/Overrides/Engine/Config/Sky/sky_config.json")

    let settings = ProjectSettings(workspace: workspace)
    let presets = PresetCatalog.scan(workspace)
    #expect(presets.map(\.id).sorted() == ["Day", "Dusk"] && settings.presetRoot() == "OrraMetal/Engine/Presets")
    let standard = try JSON.parse(Data(contentsOf: root.appendingPathComponent(config)))
    let sources = settings.sources(config, standard: standard, presets: presets)
    // What sets the value it already had has not changed it.
    #expect(sources == ["haze": .preset("Day light"), "sun/hour": .preset("Dusk light"), "sun/size": .project])
    let report = settings.report(settings.applied(presets)) { _ in config }
    #expect(report.files.map(\.values) == [4])
    #expect(report.overlaps.map(\.path) == [["sun", "hour"]] && report.overlaps[0].differs)
    #expect(report.overlaps[0].claims.map(\.preset) == ["Day", "Dusk"] && report.overlaps[0].claims.last?.value == 19)

    #expect(presets.allSatisfy { $0.refusal(library: "OrraMetal/Engine/Presets") == nil })
    try put(#"{"schema_version":1,"id":"odd.name","category":"Look","domain":"","title":"Odd","summary":"","overridden_modules":[]}"#, "OrraMetal/Engine/Presets/Odd/preset_manifest.json")
    let odd = try #require(PresetCatalog.scan(workspace).first { $0.id == "odd.name" })
    #expect(odd.refusal(library: "OrraMetal/Engine/Presets")?.contains("OrraMetal/Engine/Presets/odd.name") == true)
}

// MARK: Why a job failed, and what made a film

@Test func aFailedJobNamesItsCause() {
    let log = """
        [job] started 1797463512
        Saint Orra: [UnknownKey] /repo/OrraMetal/Game/Config/Runtime/runtime_config.json:19:3: key 'shadow_storm_size': unexpected/unknown config key
        Saint Orra: [UnknownKey] /repo/OrraMetal/Game/Config/Runtime/runtime_config.json:19:3: key 'shadow_storm_size': unexpected/unknown config key
        OrraMetal/Game/City/City.cpp:88:12: error: no member named 'sill' in 'City'
        /elsewhere/x.swift:3:1: error: expected '}'
        make: *** [Saved/OrraMetal/SaintOrra] Error 1
        """
    let found = JobProblem.find(in: log, root: "/repo")
    #expect(found == [
        JobProblem(kind: .setting, file: "OrraMetal/Game/Config/Runtime/runtime_config.json", line: 19, key: "shadow_storm_size", message: "unexpected/unknown config key"),
        JobProblem(kind: .source, file: "OrraMetal/Game/City/City.cpp", line: 88, key: nil, message: "no member named 'sill' in 'City'"),
        JobProblem(kind: .source, file: "/elsewhere/x.swift", line: 3, key: nil, message: "expected '}'"),
    ])
    // make's own line is only worth showing when nothing better was said.
    #expect(JobProblem.find(in: "cc x\nmake: *** [x] Error 2", root: "/repo").map(\.message) == ["make: *** [x] Error 2"])
    #expect(JobProblem.find(in: "Physics tick CPU n=1502 mean 0.5386 ms\nModuleNotFoundError: No module named 'Graph'", root: "/repo").map(\.message) == ["ModuleNotFoundError: No module named 'Graph'"])
    #expect(JobProblem.find(in: "all well [ok] done: 3:4", root: "/repo").isEmpty)
}

@Test func aFilmsRecordLeadsBackToItsLaunch() {
    let stored: [String: String] = [
        "Shots/s1": #"{"options":["--walk","--rays","hardware"],"ray_mode":"hardware"}"#,
        "Takes/t1": #"{"width":1920,"height":1080,"pictures":360,"input_ticks":720,"render":{"view":"beauty"}}"#,
    ]
    let load: (String, String) -> JSON? = { folder, name in stored[folder + "/" + name].flatMap { try? JSON.parse($0) } }
    let record = FilmCatalog.record("Saint Orra build b1 shot s1 take t1\n", load: load)
    #expect(record?.build == "b1" && record?.options == ["--walk", "--rays", "hardware"] && record?.seconds == 6 && record?.pictures == 360)
    #expect(record?.render.map(\.key) == ["view"] && record?.width == 1920)
    #expect(FilmCatalog.record("something else", load: load) == nil)
}

@Test func aMotionSequenceKeepsTheReviewToolsFormat() throws {
    let source = #"""
    {"title":"Reach","source":"Proposed pose","fps":30,"loop":false,"ground":true,"follow":"pelvis","marks":[0,2],
     "tracks":[{"group":"left","joints":["pelvis","knee","ankle"],"radii":[9,6,4]},{"group":"left","joints":["ankle","toe"],"radii":[3,1],"line":false}],
     "frames":[{"pelvis":[0,0,90],"knee":[0,0,50],"ankle":[0,0,10],"toe":[15,0,10]},
               {"pelvis":[10,0,90],"knee":[40,0,90],"ankle":[40,0,50],"toe":[55,0,50]},
               {"pelvis":[20,0,90],"knee":[20,0,50],"ankle":[20,0,10],"toe":[35,0,10]}]}
    """#
    let read = try #require(MotionSequence(json: JSON.parse(Data(source.utf8))))
    #expect(read.frames.count == 3 && read.fps == 30 && read.shownMarks == [0, 2] && read.tracks[1].line == false)
    // Written out and read again it is the same sequence, and every point is in every frame.
    #expect(MotionSequence(json: read.json) == read)
    let angles = read.angles(in: read.frames[0])
    #expect(angles.first { $0.joint == "knee" }.map { Int($0.degrees.rounded()) } == 180)
    #expect(angles.first { $0.joint == "ankle" }.map { Int($0.degrees.rounded()) } == 90)
    #expect(read.angles(in: read.frames[1]).first { $0.joint == "knee" }.map { Int($0.degrees.rounded()) } == 90)
    // A quarter turn about the vertical carries forward to the right, and leaves heights alone.
    let turned = MotionSequence.turned(["p": SIMD3(10, 0, 7)], by: .pi / 2, about: .zero)
    #expect(abs((turned["p"]?.y ?? 0) - 10) < 1e-9 && turned["p"]?.z == 7)
    #expect(MotionSequence(json: ["title": "Not one"]) == nil)
    // The review tool wants the point the camera follows in every frame, even when no chain has it.
    var alone = MotionSequence(
        title: "Stand", source: "", fps: 60, follow: "pelvis", tracks: [MotionSequence.Track(group: "left", joints: ["hip", "knee"], radii: [6, 5])],
        frames: [["hip": SIMD3(0, -9, 88), "knee": SIMD3(0, -9, 48), "pelvis": SIMD3(0, 0, 90)]])
    alone.marks = [0]
    #expect(alone.json["frames"].arrayValue?.first?["pelvis"].arrayValue?.count == 3 && alone.json["source"].stringValue?.isEmpty == false)
}

@Test func theCityComesInStripsAndKnowsWhatIsWhere() throws {
    // Two strips of a city three parcels wide: names join the list as they are met.
    let top = try JSON.parse(Data(#"""
    {"lowM":[-75,-50],"sizeM":[150,50],"cellM":[50,50],"parcelM":50,"columns":3,"rows":1,"districts":["Bell Street"],
     "landUses":["terrace","court","cemetery","quay"],"district":["000"],"landUse":["010"],"water":["000"]}
    """#.utf8))
    let foot = try JSON.parse(Data(#"""
    {"lowM":[-75,0],"sizeM":[150,50],"cellM":[50,50],"parcelM":50,"columns":3,"rows":1,"districts":["Bell Street","Lily Quay"],
     "landUses":["terrace","court","cemetery","quay"],"district":["011"],"landUse":["033"],"water":["011"]}
    """#.utf8))
    let plan = try #require(CityPlan(strips: [top, foot]))
    #expect(plan.columns == 3 && plan.rows == 2 && plan.size == SIMD2(150, 100) && plan.districts == ["Bell Street", "Lily Quay"])
    #expect(plan[SIMD2(0, -25)] == CityPlan.Cell(district: "Bell Street", use: "court", water: false))
    #expect(plan[SIMD2(60, 10)] == CityPlan.Cell(district: "Lily Quay", use: "quay", water: true))
    #expect(plan[SIMD2(-80, 0)] == nil && plan[SIMD2(0, 60)] == nil)
    // A name is written on a cell of the district it names.
    for label in plan.labels { #expect(plan[label.at]?.district == label.name) }
    #expect(CityPlan(strips: []) == nil && CityPlan(strips: [["columns": 3]]) == nil)
    var torn = try #require(foot.objectValue)
    torn["water"] = ["01"]
    #expect(CityPlan(strips: [top, .object(torn)]) == nil)
}

@Test func theDayStartsAtElevenAndStormsCrossIt() throws {
    #expect(CityClock.text(0) == "23:00" && CityClock.text(2340) == "12:00" && CityClock.text(4319) == "22:59")
    #expect(CityClock.seconds(hour: 23) == 0 && CityClock.seconds(hour: 12) == 2340 && CityClock.seconds(hour: 22) == 4140)
    let storm = try #require(StormTrack(JSON.parse(Data(#"""
    {"serial":24,"inSeconds":10,"startsSeconds":4300,"endsSeconds":80,"fromCm":[0,0],"toCm":[100000,0],"strikeSeconds":20,"strikeCm":[40000,0]}
    """#.utf8))))
    // It runs through midnight of the game's day: half way along it is half way over.
    #expect(storm.centre(at: 30) == SIMD2(500, 0) && storm.centre(at: 4300) == .zero)
    #expect(storm.centre(at: 200) == nil && storm.strikeAt == SIMD2(400, 0))
}

@Test func aShapesFootprintIsWhatItCoversFromAbove() throws {
    func shape(_ rotation: String) throws -> GroundShape {
        try #require(GroundShape(JSON.parse(Data(#"{"id":"7","kind":"static","shape":"box","positionCm":[100,200,50],"halfCm":[100,50,50],"rotation":\#(rotation)}"#.utf8))))
    }
    let flat = try shape("[0,0,0,1]").footprint
    #expect(flat.count == 4 && flat.map(\.x).max() == 2 && flat.map(\.x).min() == 0 && flat.map(\.y).max() == 2.5 && flat.map(\.y).min() == 1.5)
    // A quarter turn about the vertical swaps its length and width.
    let turned = try shape("[0,0,0.70710678,0.70710678]").footprint
    #expect(abs((turned.map(\.x).max() ?? 0) - 1.5) < 1e-6 && abs((turned.map(\.y).max() ?? 0) - 3) < 1e-6)
}

@Test func aJointIsNamedWithoutItsSide() {
    for name in ["LElbow", "Left Elbow", "elbow_l", "leftElbow", "L elbow"] { #expect(MotionSequence.bare(name, side: "left") == "Elbow", "\(name)") }
    #expect(MotionSequence.bare("RMidFoot", side: "right") == "Mid foot" && MotionSequence.bare("Lumbar", side: "spine") == "Lumbar" && MotionSequence.bare("Ribs", side: "") == "Ribs")
    #expect(MotionSequence.bare("LeftThumb1", side: "left") == "Thumb 1" && PerformanceCard.name("SaintOrra.DrawFrame") == "Draw frame" && PerformanceCard.name("Steering and rig") == "Steering and rig")
}

@Test func numbersAndUnitsReadAtAGlance() {
    #expect(Property.name("playerWinsPercent").label == "Player wins" && Property.name("playerWinsPercent").unit == "%")
    #expect(Property.name("dragForceN").label == "Drag force" && Property.name("dragForceN").unit == "N")
    #expect(Property.text(JSON(4_294_967_295)) == "none" && Property.text("4294967295") == "none" && Property.text(JSON(7)) == "7" && Property.text("7") == "7")
    #expect(Property.brief(42.743) == "42.7" && Property.brief(0.0371) == "0.04" && Property.brief(112.5) == "112")
    // Anywhere else a last N is only a letter.
    #expect(Property.name("maxN").unit.isEmpty && Property.name("clipN").unit.isEmpty)
    #expect(Property.name("linkLengthM").unit == "m" && Property.name("linkMassKg").label == "Link mass")
    #expect(Property.large(JSON(1_117_530)) == "1.1M" && Property.large(JSON(16_404)) == "16,404" && Property.large(JSON(999)) == nil && Property.large(JSON(-250_000)) == "-250,000")
}

@Test func aCurveKnowsItsAxes() throws {
    let told = try JSON.parse(Data(#"""
    {"title":"Contrast","x":"Line pairs","y":"Share","series":[{"name":"Middle","points":[[0,1],[50,0.6],[100,0.25]]},{"name":"Alone","points":[[1,2]]}]}
    """#.utf8))
    let curve = try #require(CurveData(told))
    // One point is not a line, and a share is measured from nothing.
    #expect(curve.series.count == 1 && curve.span.x == 0...100 && curve.span.y == 0...1)
    #expect(CurveData.ticks(0...1, about: 4) == [0, 0.25, 0.5, 0.75, 1])
    #expect(CurveData.ticks(0...137, about: 5) == [0, 50, 100])
    #expect(CurveData.ticks(-3...2, about: 5) == [-3, -2, -1, 0, 1, 2])
    #expect(CurveData(["title": "Nothing"]) == nil)
    #expect(!curve.pitch && !curve.filled && curve.series[0].tone.isEmpty)
    let wave = try #require(CurveData(try JSON.parse(Data(#"""
        {"title":"Wave","x":"Hertz","y":"Level","pitch":true,"filled":true,"series":[{"name":"High","tone":"red","points":[[-4,1],[4,2]]},{"name":"Low","points":[[-4,-1],[4,-2]]}]}
        """#.utf8))))
    #expect(wave.pitch && wave.filled && wave.series[0].tone == "red")
    // Marks along an axis never read the same, however small the steps between them.
    for step in [0.0005, 0.001, 0.0025, 0.25, 2.5, 50, 2000] {
        let marks = (0..<5).map { CurveData.mark(Double($0) * step, step: step) }
        #expect(Set(marks).count == 5, "\(marks)")
    }
    #expect(CurveData.mark(-0.0, step: 0.1) == "0.0" && CurveData.mark(7.5, step: 2.5) == "7.5" && CurveData.mark(100, step: 50) == "100")
    #expect([-5.0, -4, -3, 0, 1, 4].map(CurveData.pitch) == ["31", "63", "125", "1k", "2k", "16k"] && CurveData.pitch(-0.75) == "595")
    #expect(BenchLab(["owner": "lens", "title": "Optical bench"])?.module == "")
}

@Test func aPlannersDomainReadsAsSentences() throws {
    guard let workspace = Workspace.discover(), FileManager.default.fileExists(atPath: workspace.path(PlanCatalog.folder)) else { return }
    let found = try #require(PlanCatalog.scan(workspace).first { $0.domain.name == "OrraEncounter" })
    let domain = found.domain
    #expect(domain.tasks.count == 9 && domain.actions.count == 10 && domain.entries.map(\.task) == ["CoordinateHerd", "ActIndividual"])
    // Every step leads to another task or ends in an action, and every graph an action names is there.
    for step in domain.tasks.flatMap(\.methods).flatMap(\.steps) { #expect(domain.task(step.task) != nil || domain.action(step.task) != nil, "\(step.task)") }
    for graph in domain.actions.map(\.graph) where !graph.isEmpty { #expect(FileManager.default.fileExists(atPath: workspace.path("OrraMetal/Game/Graphs/\(graph).json")), "\(graph)") }
    let first = try #require(domain.task("CoordinateHerd")?.methods.first)
    #expect(first.needs[0].text == "Alert level: squad, alert combat" && first.needs[1].finds == ["vanguard"] && first.needs[4].text == "flanker ≠ vanguard")
    let weighed = try #require(domain.task("ExecuteVanguardEngagement"))
    #expect(weighed.weighed && weighed.methods[0].utility?.base == 50 && weighed.methods[0].needs[2].text == "stamina ≥ 30")
}

@MainActor @Test func anEntityIsFoundInTheListItsControlsName() throws {
    func method(_ access: String, _ about: String) -> MethodInfo {
        MethodInfo(name: "lighting.lamp.set", summary: "", access: access, params: ["properties": ["id": ["type": "string", "description": .string(about)], "valve": ["type": "number"]]])
    }
    #expect(EntityControls.source(of: method("write", "The lamp's id from lighting.lamps.")) == "lighting.lamps")
    #expect(EntityControls.source(of: method("read", "The lamp's id from lighting.lamps.")) == nil && EntityControls.source(of: method("write", "Any number.")) == nil)
    let records: [JSON] = [["id": "7:1", "positionCm": [100, 200, 300], "valve": 0.5], ["id": "7:2", "positionCm": [900, 200, 300], "valve": 1]]
    // By where it stands, to the centimetre, and never by being merely near.
    #expect(EntityControls.match(["position": [900.5, 200, 300], "components": []], in: records)?["id"].stringValue == "7:2")
    #expect(EntityControls.match(["position": [500, 200, 300], "components": []], in: records) == nil)
    // An id a component carries settles it, wherever it stands.
    #expect(EntityControls.match(["position": [900, 200, 300], "components": [["type": "Body", "fields": ["id": "7:1"]]]], in: records)?["valve"].doubleValue == 0.5)
}

// MARK: Stage

@Test func aStageEditChangesOnlyWhatItIsAbout() throws {
    var text = try JSONText(StageDocument.fresh)
    #expect(try StageEdit.apply(.add(StageItem(id: "zone", kind: "show.zone", name: "Arch")), to: &text) == [.perform, .select("zone")])
    _ = try StageEdit.apply(.set("zone", StageEdit.steps("radiusCm"), 120), to: &text)
    // An entry one past the end of a list is added to it, and the list is made when there is none.
    _ = try StageEdit.apply(.set("zone", [.key("targets"), .index(0)], ["param": "LightingCctKelvin", "targetValue": 2800]), to: &text)
    _ = try StageEdit.apply(.set("zone", [.key("targets"), .index(0), .key("targetValue")], 3200), to: &text)
    // The objects on the way to a nested value are made as needed.
    _ = try StageEdit.apply(.set("zone", StageEdit.steps("conditioner.attackTimeSec"), 0.5), to: &text)
    var read = StageDocument(text.value)
    #expect(read.items.count == 1 && read.items[0].values["radiusCm"].doubleValue == 120)
    #expect(read.items[0].values["targets"][0]["targetValue"].doubleValue == 3200 && read.items[0].values["targets"][0]["param"].stringValue == "LightingCctKelvin")
    #expect(read.items[0].values["conditioner"]["attackTimeSec"].doubleValue == 0.5)
    // Null takes a value away, which is how a field goes back to what the engine makes it.
    _ = try StageEdit.apply(.set("zone", StageEdit.steps("radiusCm"), .null), to: &text)
    _ = try StageEdit.apply(.set("zone", [.key("targets"), .index(0)], .null), to: &text)
    read = StageDocument(text.value)
    #expect(read.items[0].values["radiusCm"].isNull && read.items[0].values["targets"].arrayValue?.isEmpty == true)
    // Taking away what was never set changes nothing, and is no error.
    let before = text.text
    _ = try StageEdit.apply(.set("zone", StageEdit.steps("featherMarginCm"), .null), to: &text)
    _ = try StageEdit.apply(.set("zone", StageEdit.steps("never.was"), .null), to: &text)
    #expect(text.text == before)
    #expect(throws: StageEdit.Refused.self) { try StageEdit.apply(.add(StageItem(id: "zone", kind: "show.zone", name: "")), to: &text) }
    #expect(throws: StageEdit.Refused.self) { try StageEdit.apply(.remove("nobody"), to: &text) }
    #expect(throws: StageEdit.Refused.self) { try StageEdit.apply(.length(0), to: &text) }
    #expect(text.text == before)
    #expect(try StageEdit.apply(.rename("zone", to: "Archway"), to: &text).isEmpty)
    _ = try StageEdit.apply(.length(24), to: &text)
    read = StageDocument(text.value)
    #expect(read.seconds == 24 && read.items[0].name == "Archway" && text.value["stage"].intValue == 1)
    #expect(try StageEdit.apply(.remove("zone"), to: &text) == [.perform, .select(nil)])
    #expect(StageDocument(text.value).items.isEmpty)
}

@Test func thePointerIsDecidedInOnePlace() throws {
    // The rule is in Press.swift. This reads every view's source for the three ways it has been broken.
    let folder = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent().appendingPathComponent("Sources/OrraStudioUI")
    let files = try FileManager.default.contentsOfDirectory(atPath: folder.path).filter { $0.hasSuffix(".swift") }.sorted()
    #expect(files.count > 30)
    // Only a body of text a person reads through is selectable. Selectable words show the text bar.
    let read = ["GraphEditor.swift": 1, "GuideReader.swift": 3, "MethodRunner.swift": 1, "RunsEditor.swift": 1]
    let declares = [".slides()", ".grabbable(", ".clickable()", ".pointerStyle(", ".buttonStyle(.studio)"]
    let sites = [".gesture(", ".simultaneousGesture(", ".highPriorityGesture(", ".onTapGesture", ".draggable(", ".onDrag("]
    for file in files {
        let lines = try String(contentsOf: folder.appendingPathComponent(file), encoding: .utf8).components(separatedBy: "\n")
        let code = lines.map { line in line.range(of: "//").map { String(line[..<$0.lowerBound]) } ?? line }
        #expect(!code.contains { $0.contains("NSCursor.") }, "\(file) sets the pointer behind SwiftUI's back")
        #expect(code.filter { $0.contains(".textSelection(") }.count == read[file] ?? 0, "\(file) makes words selectable that are only read: give them .copyable()")
        for (index, line) in code.enumerated() where sites.contains(where: line.contains) {
            let near = code[max(0, index - 10)..<min(code.count, index + 30)].joined(separator: "\n")
            #expect(declares.contains(where: near.contains), "\(file):\(index + 1) takes the mouse and says nothing of the pointer")
        }
    }
}

@Test func aTurnIsThreeAnglesToAPerson() {
    #expect(StageEdit.angles([0, 0, 0, 1]) == [0, 0, 0])
    // Thirty degrees about the upright, as the example's crate is turned.
    let crate = StageEdit.angles([0, 0, 0.258819, 0.965926])
    #expect(abs(crate[0] - 30) < 0.01 && abs(crate[1]) < 0.01 && abs(crate[2]) < 0.01)
    for turn in [[30.0, 0, 0], [-120, 10, 0], [45, -20, 15], [0, 0, 90]] {
        let back = StageEdit.angles(StageEdit.quaternion(turn))
        #expect(zip(back, turn).allSatisfy { abs($0 - $1) < 0.01 }, "\(turn) came back as \(back)")
    }
    #expect(StageEdit.angles([0, 0, 0, 0]) == [0, 0, 0] && StageEdit.quaternion([0, 0, 0]) == [0, 0, 0, 1])
}

@Test func whoHasTheMachineIsNamedByWhatItRuns() {
    #expect(Workspace.brief("/usr/bin/clang++ -std=c++20 x.cpp") == "clang++")
    #expect(Workspace.brief("/bin/bash OrraMetal/build.sh --test") == "build.sh")
    #expect(Workspace.brief("/Users/x/Saved/OrraMetal/orra provenance --build") == "orra")
    #expect(Workspace.isLockWaiterCommand("/Users/x/Saved/OrraMetal/orra lock --class exclusive -- /bin/bash run.sh"))
    #expect(!Workspace.isLockWaiterCommand("/Users/x/Saved/OrraMetal/orra lock --status --json"))
    #expect(!Workspace.isLockWaiterCommand("/Users/x/Saved/OrraMetal/SaintOrra --review"))
    #expect(Workspace.brief("/Users/x/Saved/OrraMetal/SaintOrra --review") == "SaintOrra")
    // A shell that only holds a place for what it started has no name worth saying.
    #expect(Workspace.brief("/bin/bash -c set -eu; cd /x && exec make") == "" && Workspace.brief("") == "")
}

@Test func onlyAHelperOlderThanItsProgramIsReplaced() throws {
    // This very process is not a helper: whatever file is asked about, it is not the program at that path.
    #expect(!HelperProcess.isStale(pid: getpid(), binary: "/bin/ls"))
    // Asked about its own program, it is stale only once the file has been written after it began.
    let own = try #require(Bundle.main.executablePath ?? CommandLine.arguments.first)
    let written = try #require((try FileManager.default.attributesOfItem(atPath: own))[.modificationDate] as? Date)
    #expect(HelperProcess.isStale(pid: getpid(), binary: own) == (written > Date()))
    // A process that is not there is nobody's helper.
    #expect(!HelperProcess.isStale(pid: 0x7FFF_FFF0, binary: own))
}

@Test func aBuildRefusalNamesItsCauseAndItsCure() {
    func found(_ line: String) -> JobProblem? { JobProblem.find(in: line, root: "/repo").first }
    // The build's own guard, when somebody saved a file while it ran: the commonest failure on a shared tree.
    let changed = found("Saint Orra build rejected — compile input OrraMetal/Engine/Physics/Collision/QBVH4.hpp changed during build, retry")
    #expect(changed?.kind == .changed && changed?.file == "OrraMetal/Engine/Physics/Collision/QBVH4.hpp" && changed?.message.hasSuffix("changed during build") == true)
    // A tool that puts its own words in front of a compiler's, and its own bracket in front of a setting's.
    let glued = found("OrraDag Test FAILED: [ExecutionFailed] build_test:FooTest: /repo/OrraMetal/tests/FooTest.mm:12:3: error: use of undeclared identifier 'x'")
    #expect(glued?.kind == .source && glued?.file == "OrraMetal/tests/FooTest.mm" && glued?.line == 12 && glued?.message == "use of undeclared identifier 'x'")
    let nested = found("validate failed: [ValidationFailed] /repo/c/orra_dag_config.json: [UnknownKey] /repo/c/orra_dag_config.json:19:3: key 'foo': unexpected key")
    #expect(nested?.kind == .setting && nested?.key == "foo" && nested?.line == 19 && nested?.file == "c/orra_dag_config.json")
    #expect(found("build failed: [ProcessTimeout] /usr/bin/clang++: process timed out after 120000 ms (exit=-1)")?.kind == .other)
    #expect(found("Saint Orra package failed: Unstable build inputs for cook:SaintOrra")?.kind == .changed)
    #expect(found("ValueError: Game inputs changed during packaging")?.kind == .changed)
    #expect(found("Saint Orra package failed: the folder is there already")?.kind == .other)
    // What was found before is found still.
    #expect(found("/repo/OrraMetal/Game/City/City.cpp:12:3: error: use of undeclared identifier 'x'")?.file == "OrraMetal/Game/City/City.cpp")
    #expect(found("Saint Orra: [UnknownKey] /repo/y_config.json:19:3: key 'foo': unexpected key")?.kind == .setting)
}

@Test func twoBuildsDifferByWhatWentIntoThem() {
    let before = BuildRecord(
        id: "a", date: Date(timeIntervalSince1970: 0), inputs: ["x.hpp": "1", "y.hpp": "2", "old.hpp": "3", "glass.metal": "4"],
        units: ["A.cpp": ["x.hpp"], "B.cpp": ["y.hpp", "old.hpp"]], shaders: ["glass.metal"], compile: "c")
    let after = BuildRecord(
        id: "b", date: Date(timeIntervalSince1970: 10), inputs: ["x.hpp": "1", "y.hpp": "9", "new.hpp": "5", "glass.metal": "4"],
        units: ["A.cpp": ["x.hpp"], "B.cpp": ["y.hpp", "new.hpp"]], shaders: ["glass.metal"], compile: "c")
    let difference = after.difference(from: before)
    #expect(difference.changed == ["y.hpp"] && difference.added == ["new.hpp"] && difference.removed == ["old.hpp"])
    #expect(difference.units == ["B.cpp"] && !difference.shaders && !difference.compiler && difference.count == 3)
    #expect(after.difference(from: after).isEmpty)
    let shaded = BuildRecord(id: "c", date: Date(timeIntervalSince1970: 20), inputs: ["x.hpp": "1", "y.hpp": "9", "new.hpp": "5", "glass.metal": "7"], units: after.units, shaders: after.shaders, compile: "d")
    #expect(shaded.difference(from: after).shaders && shaded.difference(from: after).compiler && shaded.difference(from: after).units.isEmpty)
}

@Test func aSlotIsWhatItsKindMakesIt() throws {
    // One of the engine's catch-all structs: what a slot means goes by the kind beside it.
    let entry: JSON = [
        "kind": "people.rule", "owner": "people", "role": "rule", "type": "TriggerRuleDesc", "pillar": "when", "param": "", "single": false, "head": ["conditions"],
        "rules": ["type": "object", "properties": [
            "conditions": ["type": "array", "maxItems": 64, "items": ["type": "object", "properties": [
                "kind": ["type": "string", "enum": ["AfterDelaySec", "BlockingMarkReached", "SightSpotted", "Unwritten"], "default": "AfterDelaySec", "x-needs": ["SightSpotted": "senses"]],
                "param0": ["type": "number", "default": 0, "x-as": ["by": "kind", "known": ["AfterDelaySec", "BlockingMarkReached", "SightSpotted"], "roles": ["AfterDelaySec": ["title": "After", "unit": "s"], "SightSpotted": ["title": "Confidence"]]]],
                "targetHash": ["type": "integer", "default": 0, "x-as": ["by": "kind", "known": ["AfterDelaySec", "BlockingMarkReached", "SightSpotted"], "roles": ["BlockingMarkReached": ["title": "Mark", "names": ["people.mark"]]]]],
                "paramInt0": ["type": "integer", "default": 1, "x-as": ["by": "kind", "known": ["AfterDelaySec", "BlockingMarkReached", "SightSpotted"], "roles": ["BlockingMarkReached": ["title": "Gait", "enum": ["Sneak", "Walk", "Jog"]]]]],
                "sustainedDurationSec": ["type": "number", "default": 0],
                "volume": ["type": "object", "properties": ["shape": ["type": "string", "enum": ["Sphere", "Box"], "default": "Sphere"], "centerCm": ["type": "array", "items": ["type": "number"], "minItems": 3, "maxItems": 3, "default": [0, 0, 0], "x-point": true], "yawRad": ["type": "number", "default": 0, "x-when": ["volume.shape": ["Box"]]]]],
            ]]],
        ]],
    ]
    let kind = try #require(StageKind(entry))
    let members = try #require(kind.field("conditions")?.members)
    func member(_ name: String) throws -> StageField { try #require(members.first { $0.name == name }) }
    // An entry that says nothing is of the usual kind: a delay, whose one slot is a time.
    var beside = StageEdit.beside([:], members)
    #expect(try member("param0").applies(beside) && !member("targetHash").applies(beside) && !member("paramInt0").applies(beside) && member("sustainedDurationSec").applies(beside))
    #expect(try member("param0").seen(beside).rule["title"].stringValue == "After" && member("param0").seen(beside).rule["x-unit"].stringValue == "s")
    #expect(try member("kind").decides(members) && !member("param0").decides(members) && member("kind").needs("AfterDelaySec") == nil && member("kind").needs("SightSpotted") == "senses")
    // The same slots as a mark to reach: one names a mark, one is a gait shown by the name its usual number has.
    beside = StageEdit.beside(["kind": "BlockingMarkReached", "volume": ["shape": "Box"]], members)
    #expect(try !member("param0").applies(beside) && member("targetHash").seen(beside).form == .reference(["people.mark"]))
    #expect(try member("paramInt0").seen(beside).form == .choice(["Sneak", "Walk", "Jog"]) && member("paramInt0").seen(beside).usual.stringValue == "Walk")
    // What an entry groups is read through the group, with the usual value where the entry says nothing.
    #expect(beside("volume.shape").stringValue == "Box" && beside("volume.centerCm").arrayValue?.count == 3 && beside("volume.none").isNull)
    #expect(try member("volume").members.first { $0.key == "yawRad" }?.applies(beside) == true)
    // A kind nobody has written notes on shows every slot under the engine's own name.
    beside = StageEdit.beside(["kind": "Unwritten"], members)
    #expect(try member("param0").applies(beside) && member("targetHash").applies(beside) && member("param0").seen(beside).rule["title"].isNull)
}

@Test func aRunOfPlacesIsFoundByItsShape() throws {
    let entry: JSON = [
        "kind": "people.path", "owner": "people", "role": "path", "type": "NpcMovementPath", "pillar": "", "param": "", "single": false, "head": ["waypoints"],
        "rules": ["type": "object", "properties": [
            "mode": ["type": "string", "enum": ["Loop"], "default": "Loop"],
            "waypoints": ["type": "array", "maxItems": 64, "items": ["type": "object", "properties": [
                "dwellSec": ["type": "number", "default": 0],
                "posCm": ["type": "array", "items": ["type": "number"], "minItems": 3, "maxItems": 3, "default": [0, 0, 0], "x-point": true],
            ]]],
        ]],
    ]
    let kind = try #require(StageKind(entry))
    #expect(kind.place == nil && kind.trail?.list.name == "waypoints" && kind.trail?.place.name == "posCm")
}

@Test func aKindShowsOnlyWhatAppliesAndSaysWhatEachFieldIs() throws {
    let entry: JSON = [
        "kind": "show.zone", "owner": "show", "role": "zone", "type": "SpatialVolumeDesc", "pillar": "where", "param": "targets", "single": false,
        "head": ["shape", "targets"],
        "rules": ["type": "object", "properties": [
            "shape": ["type": "string", "enum": ["Sphere", "Box"], "default": "Sphere", "x-enum": "SpatialVolumeShape"],
            "enabled": ["type": "boolean", "default": true, "x-type": "uint8_t"],
            "centerCm": ["type": "array", "items": ["type": "number"], "minItems": 3, "maxItems": 3, "default": [0, 0, 0], "x-point": true],
            "radiusCm": ["type": "number", "default": 200, "x-when": ["shape": ["Sphere"]]],
            "rotation": ["type": "array", "items": ["type": "number"], "minItems": 4, "maxItems": 4, "x-when": ["shape": ["Box"]]],
            "sourceId": ["type": "string", "default": "", "x-ref": ["show.marker", "*"], "x-unless": ["shape": ["Box"]]],
            "targets": ["type": "array", "maxItems": 8, "items": ["type": "object", "properties": ["param": ["type": "string", "enum": ["A", "B"], "default": "A"], "targetValue": ["type": "number", "default": 0]]]],
            "keys": ["type": "array", "maxItems": 128, "x-curve": ["x": "domain", "y": "value", "shotWhen": ["shape": ["Sphere"]]], "items": ["type": "object", "properties": ["domain": ["type": "number", "default": 0], "value": ["type": "number", "default": 0]]]],
            "conditioner": ["type": "object", "properties": ["spring": ["type": "boolean", "default": false], "omega": ["type": "number", "default": 14, "x-when": ["conditioner.spring": ["true"]]]]],
        ]],
    ]
    let kind = try #require(StageKind(entry))
    #expect(kind.fields.map(\.name) == ["shape", "enabled", "centerCm", "radiusCm", "rotation", "sourceId", "targets", "keys", "conditioner"])
    #expect(kind.field("shape")?.form == .choice(["Sphere", "Box"]) && kind.field("enabled")?.form == .toggle && kind.field("centerCm")?.form == .vector(3))
    #expect(kind.field("rotation")?.form == .vector(4) && kind.field("sourceId")?.form == .reference(["show.marker", "*"]) && kind.field("targets")?.form == .list(most: 8))
    #expect(kind.place?.name == "centerCm" && kind.field("conditioner.omega")?.usual.doubleValue == 14 && kind.field("no.such") == nil)
    #expect(kind.field("targets")?.members.map(\.name) == ["param", "targetValue"] && kind.field("conditioner")?.members.map(\.name) == ["conditioner.spring", "conditioner.omega"])
    #expect(kind.field("keys")?.curve?.along == "domain" && kind.field("keys")?.curve?.amount == "value")
    // An item holds only what differs, so what a field is beside is read from the item or else from the kind.
    var item = StageItem(id: "arch", kind: "show.zone", name: "")
    func read(_ name: String) -> JSON { item.value(name, in: kind) }
    #expect(kind.field("radiusCm")?.applies(read) == true && kind.field("rotation")?.applies(read) == false && kind.field("sourceId")?.applies(read) == true)
    #expect(kind.field("conditioner.omega")?.applies(read) == false && kind.field("keys")?.runsOnShot(read) == true)
    item.values = ["shape": "Box", "conditioner": ["spring": true]]
    #expect(kind.field("radiusCm")?.applies(read) == false && kind.field("rotation")?.applies(read) == true && kind.field("sourceId")?.applies(read) == false)
    #expect(kind.field("conditioner.omega")?.applies(read) == true && kind.field("keys")?.runsOnShot(read) == false && read("radiusCm").doubleValue == 200)
    let catalog = StageCatalog(["kinds": [entry], "params": ["show": ["enum": "P", "groups": [["name": "Sky", "params": [["name": "CloudCoverage01", "least": 0, "most": 1, "usual": 0.4]]]]]], "inputs": [["name": "blastOverpressurePa", "usual": 0]]])
    #expect(catalog.kind("show.zone") == kind && catalog.param("show", "CloudCoverage01")?.usual == 0.4 && catalog.drivers(of: "show").map(\.kind) == ["show.zone"] && catalog.inputs.map(\.name) == ["blastOverpressurePa"])
    // Names the engine writes are read as a person would say them.
    #expect(StageWords.field("featherMarginCm").label == "Feather margin" && StageWords.field("featherMarginCm").unit == "cm")
    #expect(StageWords.field("enterHysteresis01").label == "Enter hysteresis" && StageWords.field("enterHysteresis01").unitInterval && StageWords.name("SplineCorridor") == "Spline corridor")
    var document = StageDocument()
    #expect(document.freshId(for: kind) == "zone")
    document.items = [StageItem(id: "zone", kind: "show.zone", name: ""), StageItem(id: "zone 2", kind: "show.zone", name: "")]
    #expect(document.freshId(for: kind) == "zone 3")
}

@Test func aPerformanceIsReadAsCurvesPlacesAndHappenings() throws {
    let reply: JSON = [
        "seconds": 2, "rate": 2, "frames": 5, "camera": "cam",
        "things": [
            "show": ["values": ["Kelvin": [5600, 5600, 2800, 2800, 5600], "Steady": 0.4]],
            "cam": ["values": ["positionCm.x": [0, 100, 200, 300, 400], "positionCm.y": 0, "positionCm.z": 150]],
            "arch": ["shapes": [["form": "segments", "tone": "first", "points": [[0, 0, 0], [1, 2, 3]]]]],
        ],
        "events": [["frame": 2, "kind": "enter", "thing": "arch"]],
        "faults": [["item": "bad", "path": "shape", "message": "is one of Sphere, Box"]],
    ]
    let read = try #require(StagePerformance(reply))
    #expect(read.frames == 5 && read.frame(at: 0.9) == 2 && read.frame(at: 99) == 4 && read.seconds(at: 2) == 1)
    #expect(read.value("show", "Kelvin", at: 2) == 2800 && read.value("show", "Steady", at: 3) == 0.4 && read.value("show", "Nothing", at: 0) == nil)
    #expect(read.values["show"]?["Kelvin"]?.span == 2800...5600 && read.values["show"]?["Steady"]?.moves == false)
    #expect(read.point("cam", "positionCm", at: 3) == SIMD3(300, 0, 150) && read.point("arch", "positionCm", at: 0) == nil)
    #expect(read.shapes["arch"]?.first?.points == [SIMD3(0, 0, 0), SIMD3(1, 2, 3)] && read.events.first?.kind == "enter" && read.faults(of: "bad").count == 1)
    #expect(StagePerformance(["frames": 0]) == nil)
}

@Test func testsAreAdmittedByWhatTheyDo() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("job-class-" + UUID().uuidString)
    let tests = root.appendingPathComponent("OrraMetal/tests")
    try FileManager.default.createDirectory(at: tests, withIntermediateDirectories: true)
    defer { try? FileManager.default.removeItem(at: root) }
    for (name, text) in [("PlainTest.cpp", "int main() { return 0; }"),
                         ("TimedTest.cpp", "#include <chrono>\nint main() { return 0; }"),
                         ("ScopedTest.cpp", "#include \"Engine/Telemetry/Profiler.hpp\"\nint main() { return 0; }"),
                         ("DrawnTest.mm", "int main() { return 0; }")] {
        try text.write(to: tests.appendingPathComponent(name), atomically: true, encoding: .utf8)
    }
    let workspace = Workspace(root: root)
    #expect(workspace.testJobClass(["PlainTest"]) == .shared)
    #expect(workspace.testJobClass(["PlainTest", "PlainTest"]) == .shared)
    // A clock, the profiler, the GPU, a missing source and an empty batch all mean the machine to itself.
    #expect(workspace.testJobClass(["TimedTest"]) == .exclusive)
    #expect(workspace.testJobClass(["ScopedTest"]) == .exclusive)
    #expect(workspace.testJobClass(["DrawnTest"]) == .exclusive)
    #expect(workspace.testJobClass(["PlainTest", "TimedTest"]) == .exclusive)
    #expect(workspace.testJobClass(["Missing"]) == .exclusive)
    #expect(workspace.testJobClass(["BootContact"]) == .exclusive)
    #expect(workspace.testJobClass(["../PlainTest"]) == .exclusive)
    #expect(workspace.testJobClass([]) == .exclusive)
}
