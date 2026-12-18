import Foundation

/// The repository that holds the engine, and the fixed places inside it that tooling uses.
public struct Workspace: Sendable, Equatable {
    public let root: URL

    public init(root: URL) {
        self.root = root.standardizedFileURL
    }

    /// Finds the repository: `ORRA_ROOT`, then the Claude Code project directory, then upward from the
    /// starting directory and from the running executable.
    public static func discover(from start: URL? = nil) -> Workspace? {
        let environment = ProcessInfo.processInfo.environment
        var candidates: [URL] = []
        for name in ["ORRA_ROOT", "CLAUDE_PROJECT_DIR"] {
            if let value = environment[name], !value.isEmpty { candidates.append(URL(fileURLWithPath: value)) }
        }
        candidates.append(start ?? URL(fileURLWithPath: FileManager.default.currentDirectoryPath))
        if let executable = Bundle.main.executableURL { candidates.append(executable.resolvingSymlinksInPath()) }
        for candidate in candidates {
            var directory = candidate.standardizedFileURL
            for _ in 0..<16 {
                if isRoot(directory) { return Workspace(root: directory) }
                let parent = directory.deletingLastPathComponent()
                if parent.path == directory.path { break }
                directory = parent
            }
        }
        return nil
    }

    private static func isRoot(_ url: URL) -> Bool {
        let files = FileManager.default
        return files.fileExists(atPath: url.appendingPathComponent("OrraMetal/Makefile").path)
            && files.fileExists(atPath: url.appendingPathComponent("Tools/orra").path)
    }

    public func path(_ relative: String) -> String {
        root.appendingPathComponent(relative).path
    }

    public var outputDirectory: String { path("Saved/OrraMetal") }
    public var gameBinary: String { path("Saved/OrraMetal/SaintOrra") }
    /// Native C++20 unified engine CLI (`Saved/OrraMetal/orra`), falling back to the `Tools/orra` bootstrapper.
    public var orraBinary: String { path("Saved/OrraMetal/orra") }
    public var hasNativeOrra: Bool { FileManager.default.isExecutableFile(atPath: orraBinary) }
    public var orraLauncher: String { hasNativeOrra ? orraBinary : path("Tools/orra") }
    public var studioHome: String { path("Saved/OrraMetal/Studio") }
    public var jobsDirectory: String { path("Saved/OrraMetal/Studio/Jobs") }
    public var capturesDirectory: String { path("Saved/OrraMetal/Remote/Captures") }
    /// One of Studio's helper programs and the socket it answers on. `ORRA_STUDIO_HELPERS` may name a folder of
    /// others, with their sockets beside them, so that a helper being worked on is tried next to the installed one.
    public func helper(_ program: String, socket: String) -> (program: String, socket: String) {
        if let folder = ProcessInfo.processInfo.environment["ORRA_STUDIO_HELPERS"], folder.hasPrefix("/"),
            FileManager.default.isExecutableFile(atPath: folder + "/" + program)
        {
            return (folder + "/" + program, folder + "/" + socket)
        }
        return (studioHome + "/" + program, path("Saved/OrraMetal/Remote/" + socket))
    }
    public var fontsDirectory: String { path("OrraMetal/Studio/Resources/Fonts") }
    public var lockFile: String { path("Saved/OrraMetal/MachineJob.lock") }
    public var skillDirectories: [String] { [path("OrraMetal/Studio/Skills"), path("Tools/Skills")] }

    /// Where the running game listens. `ORRA_REMOTE` may name another socket; `1` means the default.
    public var socketPath: String {
        if let named = ProcessInfo.processInfo.environment["ORRA_REMOTE"], named.hasPrefix("/") { return named }
        return path("Saved/OrraMetal/Remote/engine.sock")
    }

    // MARK: The machine lock

    public enum LockState: String, Sendable {
        case free
        case held
        case unknown
    }

    /// Whether another project job holds the machine lock right now. The probe takes the lock for an
    /// instant when it is free and gives it straight back.
    public func lockState() -> LockState {
        let descriptor = open(lockFile, O_RDWR)
        guard descriptor >= 0 else { return errno == ENOENT ? .free : .unknown }
        defer { close(descriptor) }
        if flock(descriptor, LOCK_EX | LOCK_NB) == 0 {
            flock(descriptor, LOCK_UN)
            return .free
        }
        return errno == EWOULDBLOCK ? .held : .unknown
    }

    /// Whether a `ps` command line is an `orra lock` wrapper still waiting for the machine lock.
    /// Once it acquires the lock it replaces itself via `execvp` with the job's own command.
    static func isLockWaiterCommand(_ line: Substring) -> Bool {
        guard let program = line.split(separator: " ").first else { return false }
        let name = program.split(separator: "/").last.map { $0.lowercased() } ?? ""
        let isOrra = name == "orra" || ((name == "bash" || name == "sh") && line.contains("Tools/orra"))
        return isOrra && line.contains(" lock ") && !line.contains("--status")
    }

    /// How many jobs are waiting for the lock. A waiting job is still `orra lock` itself, blocked
    /// in flock; once a job holds the lock it has replaced itself with the job's own command.
    public func lockWaiters() -> Int {
        let listed = Shell.run("/bin/ps", ["-Ao", "command="], timeout: 5)
        return listed.output.split(separator: "\n").filter(Self.isLockWaiterCommand).count
    }
}

/// How the game is started. Each field is one of the binary's own launch flags.
public struct LaunchOptions: Equatable, Sendable {
    /// Review sessions do not save, have no audio, and allow moving between places.
    public var review = true
    public var width: Int?
    public var samples: Int?
    public var rays: String?
    public var lighting: String?
    public var site: Int?
    public var inspect: String?
    public var climate: Int?
    /// Load the Studio panels into the game window.
    public var studio = false

    public init() {}

    /// Check supplied values before decoding. A malformed argument must not
    /// disappear into the default for an omitted option.
    public static func malformedOption(in json: JSON) -> String? {
        guard let object = json.objectValue else { return "expected launch options" }
        for field in object.keys {
            switch field {
            case "session":
                if json[field] != "review" && json[field] != "campaign" { return "session must be review or campaign" }
            case "width", "samples", "site", "climate":
                if json[field].intValue == nil { return "\(field) must be an integer" }
            case "rays", "lighting", "inspect":
                if json[field].stringValue == nil { return "\(field) must be a name" }
            case "studio":
                if json[field].boolValue == nil { return "studio must be true or false" }
            case "wait_seconds": break  // Validated separately by the MCP server.
            default: return "unknown launch option \(field)"
            }
        }
        return nil
    }

    public init(json: JSON) {
        review = json["session"].stringValue.map { $0 != "campaign" } ?? true
        width = json["width"].intValue.map(Int.init)
        samples = json["samples"].intValue.map(Int.init)
        rays = json["rays"].stringValue
        lighting = json["lighting"].stringValue
        site = json["site"].intValue.map(Int.init)
        inspect = json["inspect"].stringValue
        climate = json["climate"].intValue.map(Int.init)
        studio = json["studio"].boolValue ?? false
    }

    public var json: JSON {
        var out = JSONObject()
        out["session"] = .string(review ? "review" : "campaign")
        if let width { out["width"] = JSON(width) }
        if let samples { out["samples"] = JSON(samples) }
        if let rays { out["rays"] = .string(rays) }
        if let lighting { out["lighting"] = .string(lighting) }
        if let site { out["site"] = JSON(site) }
        if let inspect { out["inspect"] = .string(inspect) }
        if let climate { out["climate"] = JSON(climate) }
        out["studio"] = .bool(studio)
        return .object(out)
    }

    public static let rayModes = ["auto", "off", "software", "hardware"]
    public static let lightingModes = ["hybrid", "dynamic"]
    public static let sampleCounts = [1, 2, 4, 8]

    /// The game resolves actual site and inspection names against its current catalog.
    public func problem() -> String? {
        if let width, !(320...8192).contains(width) { return "width must be 320 to 8192" }
        if let samples, !Self.sampleCounts.contains(samples) { return "samples must be 1, 2, 4 or 8" }
        if let rays, !Self.rayModes.contains(rays) { return "rays must be one of: " + Self.rayModes.joined(separator: ", ") }
        if let lighting, !Self.lightingModes.contains(lighting) {
            return "lighting must be one of: " + Self.lightingModes.joined(separator: ", ")
        }
        if let climate, !(0...4319).contains(climate) { return "climate must be 0 to 4319 seconds" }
        if let site, site < 0 || site > Int(Int32.max) { return "site must be a non-negative integer" }
        if let inspect, inspect.isEmpty || inspect.contains(where: { !($0.isLetter || $0 == "-") }) { return "inspect must be a view name" }
        if !review, site != nil || inspect != nil || climate != nil {
            return "site, inspect, and climate require a review session"
        }
        return nil
    }

    public var arguments: [String] {
        var out: [String] = []
        if review { out.append("--review") }
        if let width { out += ["--width", String(width)] }
        if let samples { out += ["--samples", String(samples)] }
        if let rays { out += ["--rays", rays] }
        if let lighting { out += ["--lighting", lighting] }
        if let site { out += ["--site", String(site)] }
        if let inspect { out += ["--inspect", inspect] }
        if let climate { out += ["--climate", String(climate)] }
        return out
    }
}

/// Runs a short command and collects what it printed.
public enum Shell {
    public struct Result: Sendable {
        public let status: Int32
        public let output: String
        public var succeeded: Bool { status == 0 }
    }

    public static func run(
        _ executable: String,
        _ arguments: [String],
        directory: String? = nil,
        environment: [String: String]? = nil,
        timeout: TimeInterval? = nil,
        input: Data? = nil
    ) -> Result {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: executable)
        process.arguments = arguments
        if let directory { process.currentDirectoryURL = URL(fileURLWithPath: directory) }
        var childEnv = environment ?? ProcessInfo.processInfo.environment
        childEnv.removeValue(forKey: "ORRA_JOB_FD")
        process.environment = childEnv
        let pipe = Pipe()
        process.standardOutput = pipe
        process.standardError = pipe
        let feed = input == nil ? nil : Pipe()
        process.standardInput = feed ?? FileHandle.nullDevice
        do {
            try process.run()
        } catch {
            return Result(status: 127, output: "failed to start \(executable): \(error.localizedDescription)")
        }
        if let feed, let input {
            // Written from another thread, so a child that prints before it has read everything cannot stall.
            DispatchQueue.global().async {
                try? feed.fileHandleForWriting.write(contentsOf: input)
                try? feed.fileHandleForWriting.close()
            }
        }
        if let timeout {
            DispatchQueue.global().asyncAfter(deadline: .now() + timeout) {
                if process.isRunning { process.terminate() }
            }
        }
        // Read before waiting, so a long output cannot fill the pipe and stall the child.
        let data = pipe.fileHandleForReading.readDataToEndOfFile()
        process.waitUntilExit()
        return Result(status: process.terminationStatus, output: String(decoding: data, as: UTF8.self))
    }
}
