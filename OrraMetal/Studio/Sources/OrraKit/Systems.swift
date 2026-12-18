import Foundation

/// One system of the engine or the game, as found in the tree: the files in one directory that
/// share a name. `Profiler.h`, `Profiler.hpp` and `Profiler.metal` are one system.
public struct SystemModule: Identifiable, Sendable, Equatable {
    /// Repository-relative path of its main file, which identifies it.
    public let path: String
    /// "Engine" or "Game".
    public let layer: String
    /// The directory under the layer, such as "Physics/Rigid".
    public let directory: String
    public let name: String
    /// Every file of it, main file first.
    public let files: [String]
    public let lines: Int
    /// The comment that introduces it, as its author wrote it.
    public let purpose: String
    /// The config file that mirrors this module, if it has one.
    public let config: String?
    /// Test programs that include this module.
    public let tests: [String]
    /// Whether any of it is compiled into the game that is on disk now. That is no promise that it
    /// runs: a header can come in with another and be used by nothing.
    public let live: Bool
    /// Whether recent sessions of the game read its config file. False for a module without one.
    public let read: Bool
    /// The studios that hand it to a game: the headers under Engine/API that include it, by their paths, each of
    /// which is a module itself. One module can be in several, or in none. Nil when there is no engine index to say.
    public let studios: [String]?

    public var id: String { path }
    /// Whether the engine runs it only for a game that asks for it.
    public var isOptIn: Bool { SystemsCatalog.isOptIn(directory, of: layer) }

    public init(
        path: String,
        layer: String,
        directory: String,
        name: String,
        files: [String],
        lines: Int,
        purpose: String,
        config: String?,
        tests: [String],
        live: Bool,
        read: Bool,
        studios: [String]? = []
    ) {
        self.path = path
        self.layer = layer
        self.directory = directory
        self.name = name
        self.files = files
        self.lines = lines
        self.purpose = purpose
        self.config = config
        self.tests = tests
        self.live = live
        self.read = read
        self.studios = studios
    }
}

/// The engine and the game as a browsable catalog, read from the tree itself: nothing here is a
/// list someone has to keep up to date. Purposes come from each file's leading comment, configs
/// from the mirror rule the project's lint enforces, tests from what they include, and "live" from
/// the dependency files the last build of the game wrote.
public enum SystemsCatalog {
    private static let sources: Set<String> = ["hpp", "h", "inl", "mm", "cpp", "metal"]

    /// Which file speaks for a system that has several: the host code before the shared layout,
    /// before fragments and kernels.
    private static let rank = ["hpp", "h", "mm", "cpp", "inl", "metal"]

    /// The folder on a path that holds opt-in variants: the first whose name holds the engine's word for them, such
    /// as "Frontier" or "CinemaFrontier". Nil when none does. This is the engine's convention, read here and nowhere
    /// else: what is in such a folder runs only for a game that asks for it, and is a variant of what its parent holds.
    public static func variantFolder(in directory: String) -> String? {
        directory.split(separator: "/").first { $0.contains(AtlasPlaces.variantWord) }.map(String.init)
    }

    /// Whether the engine runs what is in a folder of a layer only for a game that asks for it. The game's own
    /// folders are the game asking, whatever they are called.
    public static func isOptIn(_ directory: String, of layer: String) -> Bool {
        layer == "Engine" && variantFolder(in: directory) != nil
    }

    /// The studios that hand each module to a game, by the module's place under the engine without its ending:
    /// "Physics/Rigid/ParallelSolver". They are what the engine index lists under `studios`, and a module is in one
    /// when its header is among that studio's `included_subsystems`. Nil when there is no index, or none in it.
    static func studios(in index: JSON?) -> [String: [String]]? {
        guard let listed = index?["studios"].arrayValue else { return nil }
        var out: [String: [String]] = [:]
        for studio in listed {
            guard let header = studio["header"].stringValue else { continue }
            let included = (studio["included_subsystems"].arrayValue ?? []).compactMap(\.stringValue)
            // A module is included by its header, its shared layout, or both.
            for module in Set(included.map { ($0 as NSString).deletingPathExtension }) { out[module, default: []].append(header) }
        }
        return out
    }

    public static func scan(_ workspace: Workspace) -> [SystemModule] {
        struct File {
            let path: String
            let kind: String
            let lines: Int
            let purpose: String
            let tests: [String]
            let live: Bool
        }
        let live = compiledIn(workspace).union(UsageCatalog.shaders(workspace))
        let usage = UsageCatalog.read(workspace)
        let tests = testsByInclude(workspace)
        let configs = configsBySnake(workspace)
        let handedBy = studios(in: FileManager.default.contents(atPath: workspace.path(AtlasPlaces.index)).flatMap { try? JSON.parse($0) })
        var out: [SystemModule] = []
        for layer in ["Engine", "Game"] {
            let base = workspace.path("OrraMetal/" + layer)
            guard let walker = FileManager.default.enumerator(atPath: base) else { continue }
            var order: [String] = []
            var grouped: [String: [File]] = [:]
            for case let relative as String in walker {
                let parts = relative.split(separator: "/").map(String.init)
                guard let file = parts.last, sources.contains((file as NSString).pathExtension) else { continue }
                // Generated code, config mirrors, guides and compat shims are not systems.
                if parts.contains("Generated") || ["Config", "Compat", "Docs"].contains(parts.first ?? "") { continue }
                guard let text = try? String(contentsOfFile: base + "/" + relative, encoding: .utf8) else { continue }
                let key = (relative as NSString).deletingPathExtension
                if grouped[key] == nil { order.append(key) }
                let path = "OrraMetal/\(layer)/\(relative)"
                grouped[key, default: []].append(File(
                    path: path, kind: (file as NSString).pathExtension, lines: text.utf8.reduce(into: 0) { if $1 == 0x0a { $0 += 1 } },
                    purpose: purpose(of: text), tests: tests["\(layer)/\(relative)"] ?? [], live: live.contains(path)))
            }
            for key in order {
                let files = (grouped[key] ?? []).sorted { (rank.firstIndex(of: $0.kind) ?? 9) < (rank.firstIndex(of: $1.kind) ?? 9) }
                guard let main = files.first else { continue }
                let directory = (key as NSString).deletingLastPathComponent
                let name = (key as NSString).lastPathComponent
                var seen = Set<String>()
                let config = configs["\(layer)/\(directory.isEmpty ? "" : directory + "/")\(snake(name))"]
                out.append(SystemModule(
                    path: main.path, layer: layer, directory: directory, name: name, files: files.map(\.path),
                    lines: files.reduce(0) { $0 + $1.lines }, purpose: files.first { !$0.purpose.isEmpty }?.purpose ?? "",
                    config: config, tests: files.flatMap(\.tests).filter { seen.insert($0).inserted }, live: files.contains(where: \.live),
                    read: usage.reads(config) ?? false, studios: layer == "Engine" ? handedBy.map { $0[key] ?? [] } : []))
            }
        }
        return out.sorted { ($0.layer, $0.directory, $0.name) < ($1.layer, $1.directory, $1.name) }
    }

    /// `ParallelSolver` is mirrored by `parallel_solver_config.json`.
    public static func snake(_ name: String) -> String {
        var out = ""
        let characters = Array(name)
        for (index, character) in characters.enumerated() {
            if character.isUppercase, index > 0 {
                let before = characters[index - 1]
                let after = index + 1 < characters.count ? characters[index + 1] : " "
                if before.isLowercase || before.isNumber || (before.isUppercase && after.isLowercase) { out.append("_") }
            }
            out.append(contentsOf: character.lowercased())
        }
        return out
    }

    /// What a file says it is: the first comment written at the left margin, wherever it comes
    /// after the includes. A banner's first line is its title and the sentences after it describe
    /// it; a list of features is left for whoever opens the file. Licence notices are passed over.
    static func purpose(of text: String) -> String {
        var title: [String] = []
        var rest: [String] = []
        var collecting = false
        var inBlock = false
        var pastTitle = false
        var listed = false

        func add(_ raw: String) {
            let line = raw.trimmingCharacters(in: .whitespaces)
            if line.isEmpty {
                if !title.isEmpty { pastTitle = true }
            } else if !line.allSatisfy({ "=-*/#~".contains($0) }) {
                // A bullet, or a line that ends by announcing one, is where the description stops.
                let bullet = ["- ", "* ", "• ", "· "].contains { line.hasPrefix($0) } || (line.first?.isNumber == true && line.dropFirst().hasPrefix(". "))
                if bullet || listed {
                    listed = true
                } else if line.hasSuffix(":") {
                    listed = true
                } else if pastTitle {
                    rest.append(line)
                } else {
                    title.append(line)
                }
            }
        }
        func finished() -> String? {
            let all = (title + rest).joined(separator: " ")
            if all.isEmpty || all.contains("Copyright") || all.contains("SPDX-") || all.hasPrefix("NOLINT") || all.hasPrefix("clang-format") {
                title = []
                rest = []
                pastTitle = false
                listed = false
                return nil
            }
            var head = title.joined(separator: " ")
            let tail = rest.joined(separator: " ")
            if !tail.isEmpty { head += (head.last.map { ".:!?".contains($0) } ?? false) ? " " + tail : " — " + tail }
            guard head.count > 240 else { return head }
            // Cut at the end of a word, and say that there is more.
            let cut = head.prefix(240)
            return String(cut[..<(cut.lastIndex(of: " ") ?? cut.endIndex)]) + "…"
        }

        for raw in text.split(separator: "\n", omittingEmptySubsequences: false).prefix(220) {
            if inBlock {
                if let end = raw.range(of: "*/") {
                    add(String(raw[..<end.lowerBound]))
                    inBlock = false
                    collecting = false
                    if let found = finished() { return found }
                } else {
                    let line = raw.trimmingCharacters(in: .whitespaces)
                    add(line.hasPrefix("*") ? String(line.dropFirst()) : line)
                }
            } else if raw.hasPrefix("//") {
                collecting = true
                add(String(raw.drop { $0 == "/" || $0 == "!" || $0 == "<" }))
            } else if raw.hasPrefix("/*") {
                collecting = true
                let body = String(raw.dropFirst(2).drop { $0 == "*" || $0 == "!" })
                if let end = body.range(of: "*/") {
                    add(String(body[..<end.lowerBound]))
                    collecting = false
                    if let found = finished() { return found }
                } else {
                    add(body)
                    inBlock = true
                }
            } else if collecting {
                collecting = false
                if let found = finished() { return found }
            }
        }
        return finished() ?? ""
    }

    /// Every source file the game's objects were built from, read from make's dependency files.
    static func compiledIn(_ workspace: Workspace) -> Set<String> {
        var out = Set<String>()
        let output = workspace.outputDirectory
        let binary = workspace.gameBinary
        guard let built = (try? FileManager.default.attributesOfItem(atPath: binary))?[.modificationDate] as? Date else { return out }
        for file in (try? FileManager.default.contentsOfDirectory(atPath: output)) ?? [] where file.hasSuffix(".d") && !file.hasPrefix("tests-") {
            let path = output + "/" + file
            // An object's dependencies count only if that object could be in the binary: test
            // objects are named apart, and anything newer than the binary has not been linked yet.
            guard let written = (try? FileManager.default.attributesOfItem(atPath: path))?[.modificationDate] as? Date, written <= built.addingTimeInterval(60),
                let text = try? String(contentsOfFile: path, encoding: .utf8)
            else { continue }
            for token in text.split(whereSeparator: { $0 == " " || $0 == "\n" || $0 == "\\" || $0 == ":" }) where token.hasPrefix("OrraMetal/") {
                out.insert(String(token))
            }
        }
        return out
    }

    /// Which tests include which module, by the include lines in the tests' sources.
    static func testsByInclude(_ workspace: Workspace) -> [String: [String]] {
        var out: [String: [String]] = [:]
        let base = workspace.path("OrraMetal/tests")
        for file in ((try? FileManager.default.contentsOfDirectory(atPath: base)) ?? []).sorted() where file.hasSuffix(".cpp") || file.hasSuffix(".mm") {
            guard let text = try? String(contentsOfFile: base + "/" + file, encoding: .utf8) else { continue }
            let test = (file as NSString).deletingPathExtension
            for line in text.split(separator: "\n").prefix(200) where line.hasPrefix("#include \"") {
                let included = line.dropFirst(10).prefix { $0 != "\"" }
                if included.hasPrefix("Engine/") || included.hasPrefix("Game/") { out[String(included), default: []].append(test) }
            }
        }
        return out
    }

    /// Config files by "<Layer>/<Dir>/<snake name>", the key a module is looked up under.
    static func configsBySnake(_ workspace: Workspace) -> [String: String] {
        var out: [String: String] = [:]
        for layer in ["Engine", "Game"] {
            let base = workspace.path("OrraMetal/\(layer)/Config")
            guard let walker = FileManager.default.enumerator(atPath: base) else { continue }
            for case let relative as String in walker where relative.hasSuffix("_config.json") {
                out["\(layer)/\(String(relative.dropLast("_config.json".count)))"] = "OrraMetal/\(layer)/Config/\(relative)"
            }
        }
        return out
    }
}
