import Foundation

/// A planner's domain: what a squad or one of its members can set out to do, the ways of doing each,
/// and what has to be so for each way. Read from the `*.htn.json` files the engine compiles.
public struct PlanDomain: Sendable, Equatable {
    /// One thing that must hold, in words a person can read.
    public struct Condition: Sendable, Equatable {
        public let text: String
        /// The names it finds and gives to what follows, such as who the flanker is.
        public let finds: [String]
    }

    public struct Step: Sendable, Equatable {
        public let task: String
        public let with: String
    }

    public struct Utility: Sendable, Equatable {
        public let base: Double
        public let hysteresis: Double
        public let terms: [(feature: String, weight: Double)]

        public static func == (a: Utility, b: Utility) -> Bool {
            a.base == b.base && a.hysteresis == b.hysteresis && a.terms.map(\.feature) == b.terms.map(\.feature) && a.terms.map(\.weight) == b.terms.map(\.weight)
        }
    }

    public struct Method: Sendable, Equatable {
        public let name: String
        public let needs: [Condition]
        public let steps: [Step]
        public let utility: Utility?
    }

    public struct Task: Sendable, Equatable, Identifiable {
        public let name: String
        public let takes: [String]
        /// Whether the likeliest way is tried first, and not the first written.
        public let weighed: Bool
        public let repairable: Bool
        public let methods: [Method]
        public var id: String { name }
    }

    /// Something a plan ends in: an action the game carries out.
    public struct Action: Sendable, Equatable, Identifiable {
        public let name: String
        public let takes: [String]
        /// The node graph that carries it out, when one does.
        public let graph: String
        public let message: String
        public var id: String { name }
    }

    public let name: String
    public let about: String
    public let tasks: [Task]
    public let actions: [Action]
    public let entries: [(name: String, task: String, note: String)]
    public let facts: [(name: String, fields: [String])]

    public static func == (a: PlanDomain, b: PlanDomain) -> Bool {
        a.name == b.name && a.tasks == b.tasks && a.actions == b.actions && a.entries.map(\.task) == b.entries.map(\.task)
    }

    public func task(_ name: String) -> Task? { tasks.first { $0.name == name } }
    public func action(_ name: String) -> Action? { actions.first { $0.name == name } }

    public init?(json: JSON) {
        guard let name = json["name"].stringValue, let tasks = json["tasks"].arrayValue else { return nil }
        let symbols = Set((json["symbols"].objectValue?.members ?? []).map(\.key))
        func words(_ value: JSON) -> String { PlanDomain.words(value, symbols: symbols) }
        self.name = name
        about = json["about"].stringValue ?? ""
        self.tasks = tasks.compactMap { entry in
            guard let name = entry["name"].stringValue else { return nil }
            return Task(
                name: name, takes: (entry["params"].arrayValue ?? []).compactMap(\.stringValue), weighed: entry["utility_ordered"].boolValue ?? false, repairable: entry["repairable"].boolValue ?? false,
                methods: (entry["methods"].arrayValue ?? []).map { method in
                    Method(
                        name: method["name"].stringValue ?? "",
                        needs: (method["preconditions"].arrayValue ?? []).map { need in
                            if need["op"].stringValue == "query" {
                                let given = need["args"].arrayValue ?? []
                                return Condition(
                                    text: PlanDomain.spaced(need["relation"].stringValue ?? "") + ": " + given.map(words).joined(separator: ", "),
                                    finds: given.compactMap(\.stringValue).filter { $0.hasPrefix("?") }.map { String($0.dropFirst()) })
                            }
                            return Condition(text: words(need["expr"].isNull ? need : need["expr"]), finds: [])
                        },
                        steps: (method["subtasks"].arrayValue ?? []).map { Step(task: $0["task"].stringValue ?? "", with: ($0["args"].arrayValue ?? []).map(words).joined(separator: ", ")) },
                        utility: method["utility"].objectValue == nil
                            ? nil
                            : Utility(
                                base: method["utility"]["base"].doubleValue ?? 0, hysteresis: method["utility"]["hysteresis"].doubleValue ?? 0,
                                terms: (method["utility"]["terms"].arrayValue ?? []).map { (PlanDomain.spaced($0["feature"].stringValue ?? "").lowercased(), $0["weight"].doubleValue ?? 0) }))
                })
        }
        actions = (json["primitives"].arrayValue ?? []).compactMap { entry in
            entry["name"].stringValue.map {
                Action(name: $0, takes: (entry["params"].arrayValue ?? []).compactMap(\.stringValue), graph: entry["graph"].stringValue ?? "", message: entry["message"].stringValue ?? "")
            }
        }
        entries = (json["entry_points"].arrayValue ?? []).compactMap { entry in
            entry["task"].stringValue.map { (entry["name"].stringValue ?? $0, $0, entry["note"].stringValue ?? "") }
        }
        facts = (json["relations"].arrayValue ?? []).compactMap { entry in entry["name"].stringValue.map { ($0, (entry["fields"].arrayValue ?? []).compactMap(\.stringValue)) } }
    }

    /// `AssignVanguardBranch` and `stamina_ratio` as they are said.
    public static func spaced(_ name: String) -> String {
        var out = ""
        for character in name {
            if character == "_" { out.append(" ") } else if character.isUppercase, let last = out.last, last.isLowercase || last.isNumber { out += " " + character.lowercased() } else { out.append(character) }
        }
        return out.prefix(1).uppercased() + out.dropFirst()
    }

    private static let signs = ["eq": "=", "ne": "≠", "lt": "<", "le": "≤", "gt": ">", "ge": "≥", "and": "and", "or": "or", "add": "+", "sub_sat": "−", "mul": "×"]

    /// A value or an expression as a person reads it. A name with a dollar was found before, one with
    /// a question mark is being looked for, and a star is anything.
    private static func words(_ value: JSON, symbols: Set<String>) -> String {
        if let text = value.stringValue {
            if text == "*" { return "anything" }
            if text.hasPrefix("$") { return spaced(String(text.dropFirst())).lowercased() }
            if text.hasPrefix("?") { return "some " + spaced(String(text.dropFirst())).lowercased() }
            return symbols.contains(text) ? spaced(text).lowercased() : text
        }
        if let op = value["op"].stringValue {
            let parts = (value["args"].arrayValue ?? []).map { words($0, symbols: symbols) }
            if op == "not", let only = parts.first { return "not " + only }
            if let sign = signs[op] { return parts.joined(separator: " \(sign) ") }
            return "\(op)(" + parts.joined(separator: ", ") + ")"
        }
        if let whole = value.intValue { return String(whole) }
        return value.serialized()
    }
}

public enum PlanCatalog {
    public static let folder = "OrraMetal/Game/AI/Domains"

    public static func scan(_ workspace: Workspace) -> [(path: String, domain: PlanDomain)] {
        ((try? FileManager.default.contentsOfDirectory(atPath: workspace.path(folder))) ?? []).filter { $0.hasSuffix(".htn.json") }.sorted().compactMap { file in
            let path = folder + "/" + file
            return FileManager.default.contents(atPath: workspace.path(path)).flatMap { try? JSON.parse($0) }.flatMap { PlanDomain(json: $0) }.map { (path, $0) }
        }
    }

    /// Asks the engine's own planner compiler whether the domains hold together and match the code
    /// generated from them. Empty when they do.
    public static func check(_ workspace: Workspace) -> String {
        let generated = "OrraMetal/Game/AI/Generated"
        var arguments = [
            "htn", "check", "--domains-dir", workspace.path(folder), "--out-dir", workspace.path(generated),
        ]
        // The build chooses the namespace the code goes in, and the code it made says which that was.
        for (_, domain) in scan(workspace) {
            guard let text = try? String(contentsOfFile: workspace.path("\(generated)/\(domain.name)Htn.hpp"), encoding: .utf8),
                let line = text.split(separator: "\n").first(where: { $0.hasPrefix("namespace ") && $0.contains("::" + domain.name) })
            else { continue }
            arguments += ["--namespace", line.dropFirst("namespace ".count).components(separatedBy: "::" + domain.name)[0]]
            break
        }
        let result = Shell.run(workspace.orraLauncher, arguments, directory: workspace.path(""), timeout: 60)
        return result.succeeded ? "" : result.output.split(separator: "\n").last.map(String.init) ?? "HTN compiler check failed."
    }
}
