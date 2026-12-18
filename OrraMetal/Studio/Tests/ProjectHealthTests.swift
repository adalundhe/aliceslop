import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

// The project's health on the page where one builds it: what `Tools/orra` answers and how it is read, what it comes
// to, and the files that runs leave behind for finding a fault with. The answers here were recorded from the tools
// themselves and cut short.

private let doctorsAnswer = """
{
  "ok": true,
  "command": "doctor",
  "elapsed_ms": 2211.04,
  "checks": {
    "serial_lock": {
      "lock_path": "AliceSlop/Saved/UnrealJob.lock",
      "lock_held": true,
      "status": "warning"
    }
  },
  "summary": {
    "errors": 0,
    "warnings": 2
  },
  "diagnostics": [
    {
      "severity": "warning",
      "rule": "doctor-serial-lock-held",
      "file": "AliceSlop/Saved/UnrealJob.lock",
      "line": 0,
      "col": 0,
      "symbol": "serial-lock",
      "feature": "machine-care",
      "message": "Shared serial job lock 'AliceSlop/Saved/UnrealJob.lock' is currently held by another process",
      "fix_hint": "Wait for the active build/test/capture job to finish before launching another heavy job."
    },
    {
      "severity": "warning",
      "rule": "doctor-index-stale",
      "file": "OrraMetal/Engine/engine_index.json",
      "line": 0,
      "col": 0,
      "symbol": "engine_index.json",
      "feature": "index",
      "message": "engine_index.json is stale or oversized: 2 Engine source/config file(s) modified after engine_index.json",
      "fix_hint": "Run `Tools/orra index` to refresh OrraMetal/Engine/engine_index.json."
    }
  ]
}

"""

private let lintsAnswer = """
{
  "ok": false,
  "command": "lint",
  "elapsed_ms": 2168.71,
  "summary": {
    "errors": 4,
    "warnings": 1,
    "total": 5,
    "by_rule": {
      "doc-mermaid-syntax": 1,
      "msl-cpp17-namespace": 1,
      "objc-leak-in-cpp-header": 3
    }
  },
  "boundaries": null,
  "diagnostics": [
    {"severity": "warning", "rule": "doc-mermaid-syntax", "file": "OrraMetal/Engine/Docs/AI/FrontierInfluenceUtilityMctsAndNeural.md", "line": 172, "col": 59, "symbol": ";", "feature": "docs-mermaid", "message": "Unescaped semicolon ';' in Mermaid sequenceDiagram label", "fix_hint": "Escape semicolons as '#59;' or rephrase with a comma/dash to avoid Mermaid sequence parser breaks."},
    {"severity": "error", "rule": "msl-cpp17-namespace", "file": "OrraMetal/Engine/Physics/Collision/Frontier/GpuCollisionPipeline.h", "line": 22, "col": 11, "symbol": "engine::physics::collision::frontier", "feature": "metal-3.1-compat", "message": "C++17 nested namespace 'namespace engine::physics::collision::frontier' is visible to Metal 3.1 MSL", "fix_hint": "Replace with nested namespaces 'namespace engine { namespace physics { namespace collision { namespace frontier {' (and matching closing braces) for Metal 3.1 compatibility."},
    {"severity": "error", "rule": "objc-leak-in-cpp-header", "file": "OrraMetal/tests/SpecularProbe.hpp", "line": 2, "col": 1, "symbol": "#import", "feature": "tri-mode-headers", "message": "Unguarded Objective-C++ construct '#import' outside '#ifdef __OBJC__' in .hpp header", "fix_hint": "Wrap Objective-C++ imports and Metal/Foundation types inside '#ifdef __OBJC__ ... #endif'."},
    {"severity": "error", "rule": "objc-leak-in-cpp-header", "file": "OrraMetal/Engine/World/Placement/ProceduralPlacement.hpp", "line": 3, "col": 1, "symbol": "#import", "feature": "tri-mode-headers", "message": "Unguarded Objective-C++ construct '#import' outside '#ifdef __OBJC__' in .hpp header", "fix_hint": "Wrap Objective-C++ imports and Metal/Foundation types inside '#ifdef __OBJC__ ... #endif'."},
    {"severity": "error", "rule": "objc-leak-in-cpp-header", "file": "OrraMetal/Engine/World/Placement/ProceduralPlacement.hpp", "line": 4, "col": 1, "symbol": "#import", "feature": "tri-mode-headers", "message": "Unguarded Objective-C++ construct '#import' outside '#ifdef __OBJC__' in .hpp header", "fix_hint": "Wrap Objective-C++ imports and Metal/Foundation types inside '#ifdef __OBJC__ ... #endif'."}
  ]
}

"""

// MARK: What the checks answer

@Test func theDoctorsAnswerIsReadAsItIsWritten() throws {
    let found = try ProjectCheck.read(doctorsAnswer).get()
    #expect(found.map(\.rule) == ["doctor-serial-lock-held", "doctor-index-stale"])
    // The doctor writes line zero for a file as a whole.
    #expect(found[1] == ProjectFinding(
        severity: .warning, rule: "doctor-index-stale", file: "OrraMetal/Engine/engine_index.json", line: nil,
        message: "engine_index.json is stale or oversized: 2 Engine source/config file(s) modified after engine_index.json",
        fix: "Run `Tools/orra index` to refresh OrraMetal/Engine/engine_index.json."))
}

@Test func lintsAnswerIsReadWithItsPlaces() throws {
    let found = try ProjectCheck.read(lintsAnswer).get()
    #expect(found.count == 5 && found.filter { $0.severity == .error }.count == 4)
    #expect(found[0].line == 172 && found[0].file.hasSuffix("FrontierInfluenceUtilityMctsAndNeural.md") && found[0].fix.hasPrefix("Escape semicolons"))
    // Any leading non-JSON warning line emitted before the payload is ignored.
    #expect(try ProjectCheck.read("orra: warning: {old} is going away\n" + lintsAnswer).get() == found)
}

@Test func aToolThatCannotAnswerIsHeardInItsOwnWords() {
    func words(_ output: String) -> String? {
        guard case .failure(let why) = ProjectCheck.read(output) else { return nil }
        return why.message
    }
    // A command it does not know, whose usage has braces of its own.
    let usage = """
        usage: orra [-h] [--version] [--format {human,json}] [--json]
                    [--repo-root REPO_ROOT]
                    {index,lint,schema,new,explain,presets,doctor,check,shader} ...
        orra: error: unrecognized arguments: --bogus

        """
    #expect(words(usage) == "orra: error: unrecognized arguments: --bogus")
    #expect(words("error: could not locate OrraMetal/Engine under '/private/var/empty'\n") == "error: could not locate OrraMetal/Engine under '/private/var/empty'")
    #expect(words("") == "It ended without a word.")
    // An answer in another form is not taken for one that found nothing.
    #expect(words("{\n  \"ok\": true\n}\n")?.contains("form") == true)
    #expect(words(doctorsAnswer.replacingOccurrences(of: "\"fix_hint\"", with: "\"hint\""))?.contains("form") == true)
    #expect(words(doctorsAnswer) == nil)
}

// MARK: What they come to

@Test func findingsThatSayTheSameAreOneProblem() throws {
    let problems = HealthProblem.grouped(try ProjectCheck.read(lintsAnswer).get())
    // Errors before warnings, and of those the one in most places first.
    #expect(problems.map(\.rule) == ["objc-leak-in-cpp-header", "msl-cpp17-namespace", "doc-mermaid-syntax"])
    let leak = try #require(problems.first)
    #expect(leak.findings.count == 3 && leak.findings.map(\.line) == [2, 3, 4])
    // Each file once, by its first place, the one with most in it first.
    #expect(leak.files.map(\.count) == [2, 1])
    #expect(leak.files.map(\.first.file) == ["OrraMetal/Engine/World/Placement/ProceduralPlacement.hpp", "OrraMetal/tests/SpecularProbe.hpp"])
    #expect(leak.files.first?.first.line == 3)
    #expect(HealthProblem.grouped([]).isEmpty)
}

@Test func whatIsCopiedOfAFixIsTheCommandItGives() throws {
    let stale = try #require(HealthProblem.grouped(try ProjectCheck.read(doctorsAnswer).get()).last)
    #expect(stale.remedy == "Tools/orra index")
    // A fix that gives no command is copied whole.
    let leak = try #require(HealthProblem.grouped(try ProjectCheck.read(lintsAnswer).get()).first)
    #expect(leak.remedy == leak.fix && leak.remedy.hasPrefix("Wrap Objective-C++"))
}

@MainActor @Test func aFileLeadsToTheSystemItBelongsTo() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra health \(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    for (path, text) in [
        "OrraMetal/Engine/Audio/Reverb.hpp": "// A room.\n", "OrraMetal/Engine/Audio/Reverb.h": "", "OrraMetal/Engine/Config/Audio/reverb_config.json": "{}",
        "OrraMetal/Game/Audio/Reverb.hpp": "// The same name in the game.\n", "OrraMetal/Game/Config/Audio/reverb_config.json": "{}",
    ] {
        let file = root.appendingPathComponent(path)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try text.write(to: file, atomically: true, encoding: .utf8)
    }
    let modules = SystemsCatalog.scan(Workspace(root: root))
    func layer(_ file: String) -> String? { SystemsStore.module(of: file, among: modules)?.layer }
    // Any file of its own, and its config file. The game's is the game's, though the engine has one of that name.
    #expect(layer("OrraMetal/Engine/Audio/Reverb.h") == "Engine" && layer("OrraMetal/Engine/Config/Audio/reverb_config.json") == "Engine")
    #expect(layer("OrraMetal/Game/Config/Audio/reverb_config.json") == "Game")
    // A file laid over a config file has its place under another folder.
    #expect(layer("OrraMetal/Engine/Presets/Genre/Opera/Audio/reverb_config.json") == "Engine")
    // What is no system's leads nowhere but to itself.
    #expect(layer("OrraMetal/tests/ReverbTest.cpp") == nil && layer("Tools/orra") == nil && layer("") == nil)
}

// MARK: What runs leave behind

@Test func aDiagnosticFileIsKnownByHowItsWriterNamesIt() {
    func file(_ path: String) -> DiagnosticFile? { DiagnosticFile(path: path, bytes: 1, modified: Date(timeIntervalSince1970: 0)) }
    let trace = file("Saved/OrraMetal/Combat/guards-0.trace.json")
    #expect(trace?.kind == .trace && trace?.name == "guards-0")
    #expect(file("Saved/OrraMetal/Diagnostics/perfetto_trace.json")?.name == "perfetto" && file("Saved/OrraMetal/trace.json")?.name == "trace.json")
    let crash = file("Saved/OrraMetal/orra_crash_4711.crash.txt")
    #expect(crash?.kind == .crash && crash?.name == "orra_crash_4711")
    #expect(file("Saved/OrraMetal/Repros/lamp.orrarepro")?.kind == .capsule && file("Saved/OrraMetal/Repros/lamp.orrarepro")?.name == "lamp")
    // The server writes a manifest in plain JSON too, which is a capsule in its own folder and nothing anywhere else.
    #expect(file("Saved/OrraMetal/Repros/lamp-trace.json")?.kind == .capsule && file("Saved/OrraMetal/Repros/lamp-trace.json")?.name == "lamp-trace")
    #expect(file("Saved/OrraMetal/lamp.json") == nil)
    // A source or a setting that only speaks of crashes and Perfetto is neither.
    #expect(file("OrraMetal/Engine/Config/Telemetry/Frontier/crash_memory_and_perfetto_diagnostics_config.json") == nil)
    #expect(file("OrraMetal/Engine/Config/AI/HTN/trace_config.json") == nil)
}

@Test func oneWalkFindsTheFilmsAndWhatWasLeftBehind() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra walk \(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    let workspace = Workspace(root: root)
    for path in [
        "Previews/fight.mp4", "Saved/OrraMetal/Combat/guards.trace.json", "Saved/OrraMetal/Combat/trace_config.json", "Saved/OrraMetal/Builds/built.mp4",
        "Saved/OrraMetal/Study/OrraMetal/Game/Docs/own.mp4", "Saved/OrraMetal/Study/Saved/OrraMetal/made.mp4", "Saved/OrraMetal/Repros/lamp.orrarepro", "Saved/OrraMetal/Repros/door.json",
    ] {
        let file = root.appendingPathComponent(path)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try "x".write(to: file, atomically: true, encoding: .utf8)
    }
    try FileManager.default.createDirectory(atPath: workspace.studioHome, withIntermediateDirectories: true)
    let found = try #require(FilmCatalog.scan(workspace))
    // A film in a copy of the source tree is the project's own over again. What the copy made is not.
    #expect(Set(found.films.map(\.path)) == ["Previews/fight.mp4", "Saved/OrraMetal/Study/Saved/OrraMetal/made.mp4"])
    #expect(found.diagnostics.map(\.path) == ["Saved/OrraMetal/Combat/guards.trace.json"])
    // The next start has both at once, and the server's folder is looked in by itself.
    let remembered = FilmCatalog.remembered(workspace)
    #expect(Set(remembered.films.map(\.path)) == Set(found.films.map(\.path)) && remembered.diagnostics.map(\.kind) == [.trace])
    #expect(Set(DiagnosticFile.kept(in: workspace).map(\.name)) == ["lamp", "door"])
    #expect(DiagnosticFile.kept(in: Workspace(root: root.appendingPathComponent("nowhere"))).isEmpty)
}

@MainActor @Test func aTraceIsFoundAmongTheRuns() throws {
    let trace = try #require(DiagnosticFile(path: "Saved/OrraMetal/Combat/guards-0.trace.json", bytes: 1, modified: Date(timeIntervalSince1970: 0)))
    let crash = try #require(DiagnosticFile(path: "Saved/OrraMetal/orra_crash_4711.crash.txt", bytes: 1, modified: Date(timeIntervalSince1970: 0)))
    let entries = RunEntry.all(state: "current", jobs: [], diagnostics: [trace, crash], batches: [], tests: ["GuardsTest"], films: [], builds: [])
    func found(_ query: String) -> [String] { RunsFinder.find(query, in: entries).flatMap(\.entries).map(\.title) }
    // By what it is called, by what it is, and by the heading over both.
    #expect(found("guards") == ["guards-0", "GuardsTest"] && found("crash") == ["orra_crash_4711"] && found("trace") == ["guards-0"])
    #expect(found("diagnostics") == ["guards-0", "orra_crash_4711"])
}

// MARK: The tools as they are

private let here: Workspace? = Workspace.discover().flatMap { FileManager.default.fileExists(atPath: $0.path("Tools/orra")) ? $0 : nil }

/// The samples above are what the tools said once. This asks them, so that a change of form is found here and not on
/// the page.
@Test(.enabled(if: here != nil, "the project's tools are not here")) func theToolsStillAnswerInTheFormThatIsRead() throws {
    let workspace = try #require(here)
    for check in ProjectCheck.allCases { #expect(throws: Never.self, "\(check.command)") { try check.ask(workspace).get() } }
    guard FileManager.default.isExecutableFile(atPath: workspace.studioHome + "/orra-mcp") else { return }
    #expect(throws: Never.self, "wiring") { try WiringAudit.ask(workspace).get() }
    let offered = MCPSurface.ask(workspace)
    #expect(offered.problem.isEmpty && offered.tools.contains { $0.name == "wiring" } && !offered.version.isEmpty && !offered.skills.isEmpty)
}
