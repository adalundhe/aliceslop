import Foundation

/// One thing a check of the project found, as the engine's own native C++20 tool writes it:
/// `GovernanceDiagnostic` in `OrraMetal/Engine/Core/Diagnostics/EngineGovernance.hpp` (`Tools/orra`).
public struct ProjectFinding: Sendable, Equatable {
    public enum Severity: String, Sendable {
        case error
        case warning
        case info
    }

    public let severity: Severity
    /// The rule that found it, by its name: "objc-leak-in-cpp-header".
    public let rule: String
    /// The file it is about, from the repository's root. Empty for one that is about no file, such as the machine's memory.
    public let file: String
    /// Counted from one. Nil when it is about the file as a whole.
    public let line: Int?
    public let message: String
    /// What the tool suggests doing about it.
    public let fix: String
}

extension ProjectFinding {
    /// Nil for anything that is not written as the tool writes one.
    init?(_ told: JSON) {
        guard let severity = told["severity"].stringValue.flatMap(Severity.init(rawValue:)), let rule = told["rule"].stringValue, let file = told["file"].stringValue,
            let line = told["line"].intValue, let message = told["message"].stringValue, let fix = told["fix_hint"].stringValue
        else { return nil }
        self.init(severity: severity, rule: rule, file: file, line: line > 0 ? Int(line) : nil, message: message, fix: fix)
    }
}

/// A check of the project that the engine's own tool makes. Nothing is checked here: what the tool finds is passed
/// on as it says it, and when it cannot answer, so is what it said instead.
public enum ProjectCheck: String, CaseIterable, Sendable {
    /// The workspace: its config mirror, presets, engine index and diagrams, and the machine it is on.
    case doctor
    /// The sources, by the linter's rules.
    case lint

    /// The command, as a person types it.
    public var command: String { "Tools/orra " + rawValue }

    /// Asks the native C++20 tool, which reads the tree and writes nothing. This blocks until it has
    /// answered: call it off the main thread. Uses `Saved/OrraMetal/orra` when built, falling back to
    /// `Tools/orra` to bootstrap it automatically.
    public func ask(_ workspace: Workspace) -> Result<[ProjectFinding], RemoteError> {
        let result = Shell.run(workspace.orraLauncher, [rawValue, "--format=json"], directory: workspace.path(""), timeout: 60)
        return Self.read(result.output)
    }

    /// Reads an answer: one JSON document, which begins on a line of its own, with what was found under
    /// "diagnostics". When there is none, what was printed is why, and its last line says it best.
    static func read(_ output: String) -> Result<[ProjectFinding], RemoteError> {
        func refused(_ words: String) -> Result<[ProjectFinding], RemoteError> { .failure(RemoteError(code: RemoteError.unavailable, message: words)) }
        let jsonStart: String.Index? =
            output.range(of: "{\n")?.lowerBound
            ?? (output.hasPrefix("{\"") ? output.startIndex : output.range(of: "\n{\"").map { output.index(after: $0.lowerBound) })
        guard let start = jsonStart, let told = try? JSON.parse(String(output[start...])) else {
            let last = output.split(whereSeparator: \.isNewline).last { !$0.allSatisfy(\.isWhitespace) }
            return refused(last.map { String($0.prefix(300)).trimmingCharacters(in: .whitespaces) } ?? "It ended without a word.")
        }
        // A finding that cannot be read is written in a form Studio does not know. Left out, it would pass for none.
        let listed = told["diagnostics"].arrayValue, found = (listed ?? []).compactMap(ProjectFinding.init)
        guard found.count == listed?.count else { return refused("Its answer is in a form Studio does not read.") }
        return .success(found)
    }
}
