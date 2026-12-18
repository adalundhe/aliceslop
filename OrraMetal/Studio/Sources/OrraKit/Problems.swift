import Foundation

/// Why a job failed, taken from its log: a file, a place in it and what is wrong there.
public struct JobProblem: Sendable, Equatable, Identifiable {
    public enum Kind: String, Sendable {
        /// The engine refused a setting.
        case setting
        /// A compiler refused a source file.
        case source
        /// Something the job read was written while it ran, so what it made could not be trusted. Running it
        /// again is the cure.
        case changed
        /// Anything else that ended the job and said so.
        case other
    }

    public let kind: Kind
    /// Repository-relative when the file is in the repository. Empty when no file is named.
    public let file: String
    public let line: Int?
    /// The setting's key, for one the engine refused.
    public let key: String?
    public let message: String
    public var id: String { "\(file):\(line ?? 0):\(message)" }

    public init(kind: Kind, file: String, line: Int?, key: String?, message: String) {
        self.kind = kind
        self.file = file
        self.line = line
        self.key = key
        self.message = message
    }

    public var json: JSON {
        var out = JSONObject()
        out["kind"] = .string(kind.rawValue)
        if !file.isEmpty { out["file"] = .string(file) }
        if let line { out["line"] = JSON(line) }
        if let key { out["key"] = .string(key) }
        out["message"] = .string(message)
        return .object(out)
    }

    /// The causes a log names, the first of them first. Lines that only repeat that something
    /// failed, such as make's own, are left out when a real cause was found.
    public static func find(in log: String, root: String, limit: Int = 12) -> [JobProblem] {
        var causes: [JobProblem] = []
        var echoes: [JobProblem] = []
        var seen = Set<String>()
        func relative(_ path: String) -> String {
            let top = root.hasSuffix("/") ? root : root + "/"
            return path.hasPrefix(top) ? String(path.dropFirst(top.count)) : path
        }
        func add(_ problem: JobProblem, echo: Bool = false) {
            guard seen.insert(problem.id).inserted else { return }
            if echo { echoes.append(problem) } else if causes.count < limit { causes.append(problem) }
        }
        for raw in log.split(whereSeparator: \.isNewline) {
            let line = raw.trimmingCharacters(in: .whitespaces)
            // "Saint Orra: [UnknownKey] /path/x_config.json:19:3: key 'shadow_storm_size': unexpected key". A tool
            // that passes another's refusal on puts its own bracket first, so every bracket in the line is tried.
            var setting: (file: String, line: Int, rest: String)?
            var from = line.startIndex
            while setting == nil, let open = line.range(of: "[", range: from..<line.endIndex), let close = line.range(of: "] ", range: open.upperBound..<line.endIndex) {
                if let place = place(line[close.upperBound...]), place.file.hasSuffix(".json") { setting = place }
                from = close.upperBound
            }
            // "…/Unit.cpp:12:3: error: …", which a tool may put its own words in front of.
            let mark = line.range(of: ": error: ") ?? line.range(of: ": fatal error: ")
            let source = mark.flatMap { mark in line[..<mark.lowerBound].split(separator: " ").last.flatMap { place($0 + ": ") } }
            if let place = setting {
                var key: String?
                if let start = place.rest.range(of: "key '"), let end = place.rest.range(of: "'", range: start.upperBound..<place.rest.endIndex) {
                    key = String(place.rest[start.upperBound..<end.lowerBound])
                }
                var message = place.rest
                if let key, message.hasPrefix("key '\(key)': ") { message = String(message.dropFirst("key '\(key)': ".count)) }
                add(JobProblem(kind: .setting, file: relative(place.file), line: place.line, key: key, message: message))
            } else if let mark, let place = source {
                add(JobProblem(kind: .source, file: relative(place.file), line: place.line, key: nil, message: String(line[mark.upperBound...])))
            } else if let refused = ["Saint Orra build rejected — ", "Saint Orra package failed: "].first(where: line.hasPrefix) {
                // The build's own guard: "compile input Engine/X.hpp changed during build, retry".
                var reason = String(line.dropFirst(refused.count))
                var file = ""
                if let start = reason.range(of: "input "), let end = reason.range(of: " changed", range: start.upperBound..<reason.endIndex) {
                    file = String(reason[start.upperBound..<end.lowerBound])
                }
                let again = reason.hasSuffix(", retry") || reason.contains("changed during") || reason.contains("Unstable build inputs")
                if reason.hasSuffix(", retry") { reason = String(reason.dropLast(", retry".count)) }
                add(JobProblem(kind: again ? .changed : .other, file: relative(file), line: nil, key: nil, message: String(reason.prefix(400))))
            } else if line.hasPrefix("ValueError: ") && line.contains("changed during") {
                add(JobProblem(kind: .changed, file: "", line: nil, key: nil, message: String(line.dropFirst("ValueError: ".count).prefix(400))))
            } else if ["OrraDag ", "build failed: ", "validate failed: ", "orra-dag config error", "shaders failed: ", "cook failed: ", "bake failed: "].contains(where: line.hasPrefix), line.contains("[") {
                // The engine's own build tool says one line when it fails: "[ProcessTimeout] clang++: …".
                add(JobProblem(kind: .other, file: "", line: nil, key: nil, message: String(line.prefix(400))))
            } else if line.hasPrefix("make: ***") || line.hasPrefix("make[") {
                add(JobProblem(kind: .other, file: "", line: nil, key: nil, message: line), echo: true)
            } else if ["ModuleNotFoundError:", "FileNotFoundError:", "RuntimeError:", "ValueError:", "AssertionError", "SystemExit:", "Refus", "ld: ", "Undefined symbols",
                "Assertion failed:", "libc++abi: "].contains(where: line.hasPrefix) || line.contains(": CHECK FAILED") || line.contains("Fatal error:")
            {
                add(JobProblem(kind: .other, file: "", line: nil, key: nil, message: String(line.prefix(400))))
            } else if line.hasPrefix("Saint Orra: ") {
                // The game says this much when it cannot start.
                add(JobProblem(kind: .other, file: "", line: nil, key: nil, message: String(line.dropFirst("Saint Orra: ".count).prefix(400))), echo: true)
            }
        }
        return causes.isEmpty ? Array(echoes.suffix(3)) : causes
    }

    /// `path:line:column: rest`
    private static func place(_ text: Substring) -> (file: String, line: Int, rest: String)? {
        let parts = text.split(separator: ":", maxSplits: 3, omittingEmptySubsequences: false)
        guard parts.count >= 3, parts[0].contains("."), let line = Int(parts[1]) else { return nil }
        if parts.count == 4, Int(parts[2]) != nil { return (String(parts[0]), line, parts[3].trimmingCharacters(in: .whitespaces)) }
        return (String(parts[0]), line, parts[2...].joined(separator: ":").trimmingCharacters(in: .whitespaces))
    }
}

extension Workspace {
    /// The names `--inspect` takes, read from the list the game declares them in.
    public func diagnosticViews() -> [String] {
        guard let text = try? String(contentsOfFile: path("OrraMetal/Game/Runtime/RenderSettings.hpp"), encoding: .utf8),
            let start = text.range(of: "viewNames{"), let end = text.range(of: "}", range: start.upperBound..<text.endIndex)
        else { return [] }
        let pieces = text[start.upperBound..<end.lowerBound].split(separator: "\"", omittingEmptySubsequences: false)
        return stride(from: 1, to: pieces.count, by: 2).map { String(pieces[$0]) }
    }

    /// The tests the Makefile can build, parsed accurately from `ENGINE_MM_TEST_NAMES`,
    /// `ENGINE_CPP_TEST_NAMES`, `TEST_NAMES` (including `+=` continuations), and explicit
    /// `$(OUT)/<Name>` / `Saved/OrraMetal/<Name>` targets.
    public func testsWithRules() -> Set<String> {
        guard let text = try? String(contentsOfFile: path("OrraMetal/Makefile"), encoding: .utf8) else { return [] }
        return Self.parseMakefileTestTargets(text)
    }

    static func parseMakefileTestTargets(_ text: String) -> Set<String> {
        let unwrapped = text.replacingOccurrences(of: "\\\r\n", with: " ").replacingOccurrences(of: "\\\n", with: " ")
        var outDir = "Saved/OrraMetal"
        var tests = Set<String>()
        let nonTestBinaries: Set<String> = ["SaintOrra", "orra-dag"]
        let ignoredExtensions = [".o", ".d", ".air", ".metallib", ".metal", ".cpp", ".mm", ".hpp", ".h"]

        func isIdentifier(_ token: String) -> Bool {
            !token.isEmpty && token.allSatisfy { $0.isLetter || $0.isNumber || $0 == "_" }
        }

        func stripTargetPrefix(_ token: String) -> String? {
            for prefix in ["$(OUT)/", "${OUT}/", "Saved/OrraMetal/", outDir + "/"] {
                if token.hasPrefix(prefix) {
                    return String(token.dropFirst(prefix.count))
                }
            }
            return nil
        }

        func addTarget(_ raw: String) {
            guard isIdentifier(raw), !nonTestBinaries.contains(raw) else { return }
            tests.insert(raw)
        }

        for rawLine in unwrapped.split(separator: "\n", omittingEmptySubsequences: false) {
            if rawLine.hasPrefix("\t") { continue }
            let uncommented = rawLine.split(separator: "#", maxSplits: 1, omittingEmptySubsequences: false).first.map(String.init) ?? ""
            let line = uncommented.trimmingCharacters(in: .whitespaces)
            if line.isEmpty || line.hasPrefix("-include") || line.hasPrefix("include ") || line.hasPrefix(".PHONY") || line.hasPrefix("vpath ") {
                continue
            }

            // Variable assignment: NAME := value | NAME += value | NAME = value
            if let assignment = parseAssignment(line) {
                if assignment.name == "OUT", !assignment.value.isEmpty {
                    outDir = assignment.value
                } else if ["ENGINE_MM_TEST_NAMES", "ENGINE_CPP_TEST_NAMES", "TEST_NAMES"].contains(assignment.name) {
                    for token in assignment.value.split(whereSeparator: \.isWhitespace) {
                        addTarget(String(token))
                    }
                } else if ["ENGINE_CORE_CI_BINS", "ENGINE_LEGACY_SUITE_BINS"].contains(assignment.name) {
                    if let comma = assignment.value.firstIndex(of: ","),
                        let close = assignment.value[comma...].firstIndex(of: ")")
                    {
                        let inner = assignment.value[assignment.value.index(after: comma)..<close]
                        for token in inner.split(whereSeparator: \.isWhitespace) {
                            addTarget(String(token))
                        }
                    } else {
                        for token in assignment.value.split(whereSeparator: \.isWhitespace) {
                            let s = String(token)
                            addTarget(stripTargetPrefix(s) ?? s)
                        }
                    }
                }
                continue
            }

            // Explicit rule or target-specific override: `<targets>: <prereqs or var>`
            guard let colon = line.firstIndex(of: ":") else { continue }
            let lhs = line[..<colon]
            for token in lhs.split(whereSeparator: \.isWhitespace) {
                let word = String(token)
                guard let name = stripTargetPrefix(word) else { continue }
                if name.contains("%") || name.contains("$") || name.contains("/") { continue }
                if ignoredExtensions.contains(where: { name.hasSuffix($0) }) { continue }
                addTarget(name)
            }
        }
        return tests
    }

    private static func parseAssignment(_ line: String) -> (name: String, op: String, value: String)? {
        for op in [":=", "+=", "?=", "="] {
            guard let range = line.range(of: op) else { continue }
            let lhs = line[..<range.lowerBound].trimmingCharacters(in: .whitespaces)
            // Exclude target-specific assignments (`$(OUT)/Foo: VAR := ...`) which contain a colon on the LHS.
            guard !lhs.isEmpty, lhs.allSatisfy({ $0.isLetter || $0.isNumber || $0 == "_" }) else { continue }
            let rhs = line[range.upperBound...].trimmingCharacters(in: .whitespaces)
            return (lhs, op, rhs)
        }
        return nil
    }
}
