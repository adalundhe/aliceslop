import CryptoKit
import Foundation

/// What went into one build of the game: every input by name with the digest it had, and which inputs each
/// unit was compiled from. The project's own provenance step writes one for every build it verifies.
public struct BuildRecord: Identifiable, Equatable, Sendable {
    /// The record's own digest, which is the name of its file and the id the game is launched with.
    public let id: String
    public let date: Date
    public let inputs: [String: String]
    public let units: [String: [String]]
    public let shaders: [String]
    /// The digest of the compiler's own settings.
    public let compile: String

    /// The records there are, newest first, without reading any of them.
    public static func list(_ workspace: Workspace) -> [(id: String, date: Date)] {
        let folder = workspace.path("Saved/OrraMetal/Builds")
        let names = (try? FileManager.default.contentsOfDirectory(atPath: folder)) ?? []
        return names.compactMap { name -> (id: String, date: Date)? in
            guard name.hasSuffix(".json"), let made = (try? FileManager.default.attributesOfItem(atPath: folder + "/" + name))?[.modificationDate] as? Date else { return nil }
            return (String(name.dropLast(5)), made)
        }
        .sorted { $0.date > $1.date }
    }

    public static func read(_ workspace: Workspace, id: String) -> BuildRecord? {
        let path = workspace.path("Saved/OrraMetal/Builds/" + id + ".json")
        guard let data = FileManager.default.contents(atPath: path), let told = try? JSON.parse(data), let digests = told["sha256"].objectValue else { return nil }
        let made = (try? FileManager.default.attributesOfItem(atPath: path))?[.modificationDate] as? Date
        var inputs: [String: String] = [:]
        for member in digests.members { inputs[member.key] = member.value.stringValue ?? "" }
        var units: [String: [String]] = [:]
        for member in told["units"].objectValue?.members ?? [] { units[member.key] = member.value.arrayValue?.compactMap(\.stringValue) ?? [] }
        return BuildRecord(
            id: id, date: made ?? .distantPast, inputs: inputs, units: units, shaders: told["metal"].arrayValue?.compactMap(\.stringValue) ?? [],
            compile: told["compile_sha256"].stringValue ?? "")
    }

    public init(id: String, date: Date, inputs: [String: String], units: [String: [String]], shaders: [String], compile: String) {
        self.id = id
        self.date = date
        self.inputs = inputs
        self.units = units
        self.shaders = shaders
        self.compile = compile
    }

    /// What is different in this build from an earlier one.
    public func difference(from earlier: BuildRecord) -> BuildDifference {
        var out = BuildDifference()
        for (name, digest) in inputs {
            if let was = earlier.inputs[name] {
                if was != digest { out.changed.append(name) }
            } else {
                out.added.append(name)
            }
        }
        out.removed = earlier.inputs.keys.filter { inputs[$0] == nil }.sorted()
        out.changed.sort()
        out.added.sort()
        out.compiler = compile != earlier.compile
        out.touch(units: units, shaders: shaders)
        return out
    }

    /// The inputs that are not now what they were when this was built: those written since, read again to see
    /// whether they really differ. A file that is gone counts.
    public func changedSince(_ workspace: Workspace, limit: Int = 400) -> BuildDifference {
        var out = BuildDifference()
        for (name, digest) in inputs {
            let path = workspace.path(name)
            guard let made = (try? FileManager.default.attributesOfItem(atPath: path))?[.modificationDate] as? Date else {
                out.removed.append(name)
                continue
            }
            // A file not written since the build is what the build read.
            guard made > date.addingTimeInterval(-600), out.changed.count < limit, let data = FileManager.default.contents(atPath: path) else { continue }
            if SHA256.hash(data: data).map({ String(format: "%02x", $0) }).joined() != digest { out.changed.append(name) }
        }
        out.changed.sort()
        out.removed.sort()
        out.touch(units: units, shaders: shaders)
        return out
    }
}

/// How two builds differ, or a build and the files as they are now.
public struct BuildDifference: Equatable, Sendable {
    public var changed: [String] = []
    public var added: [String] = []
    public var removed: [String] = []
    /// The units that were compiled from something that differs, by the unit's file.
    public var units: [String] = []
    /// Whether the shader library is made from something that differs.
    public var shaders = false
    public var compiler = false

    public init() {}

    public var isEmpty: Bool { changed.isEmpty && added.isEmpty && removed.isEmpty && !compiler }
    public var count: Int { changed.count + added.count + removed.count }

    mutating func touch(units all: [String: [String]], shaders listed: [String]) {
        let moved = Set(changed + removed)
        units = all.filter { unit, inputs in moved.contains(unit) || inputs.contains(where: moved.contains) }.keys.sorted()
        shaders = listed.contains(where: moved.contains)
    }
}

/// The steps of a build of the game as the Makefile lays them out, and how far one has come.
public struct BuildPlan: Equatable, Sendable {
    /// The objects the game is linked from, in the order make compiles them.
    public let objects: [String]
    public let folder: String

    /// Read from the Makefile: the folder it builds into and the objects it names.
    public init?(_ workspace: Workspace) {
        guard let text = try? String(contentsOfFile: workspace.path("OrraMetal/Makefile"), encoding: .utf8) else { return nil }
        let unwrapped = text.replacingOccurrences(of: "\\\r\n", with: " ").replacingOccurrences(of: "\\\n", with: " ")
        var folder = "Saved/OrraMetal"
        var objects: [String] = []
        for raw in unwrapped.split(separator: "\n") {
            let line = raw.trimmingCharacters(in: .whitespaces)
            if line.hasPrefix("OUT :=") {
                folder = line.dropFirst("OUT :=".count).trimmingCharacters(in: .whitespaces)
            } else if line.hasPrefix("OBJECTS :=") {
                objects = line.split { $0 == " " || $0 == "," || $0 == ")" || $0 == "(" }.map(String.init).filter { $0.hasSuffix(".o") }
            } else if line.hasPrefix("OBJECTS +=") {
                let extra = line.split { $0 == " " || $0 == "," || $0 == ")" || $0 == "(" }.map(String.init).filter { $0.hasSuffix(".o") }
                for item in extra where !objects.contains(item) { objects.append(item) }
            }
        }
        guard !objects.isEmpty else { return nil }
        self.objects = objects
        self.folder = folder
    }

    public struct Progress: Equatable, Sendable {
        /// The objects made since the build began, in the plan's order.
        public var made: [String] = []
        public var shaders = false
        public var linked = false

        public init(made: [String] = [], shaders: Bool = false, linked: Bool = false) {
            self.made = made
            self.shaders = shaders
            self.linked = linked
        }
    }

    /// What a build that began at a moment has made so far, by the dates of its products.
    public func progress(_ workspace: Workspace, since began: Date) -> Progress {
        func fresh(_ name: String) -> Bool {
            ((try? FileManager.default.attributesOfItem(atPath: workspace.path(folder + "/" + name)))?[.modificationDate] as? Date).map { $0 >= began } ?? false
        }
        return Progress(made: objects.filter(fresh), shaders: fresh("Glass.metallib"), linked: fresh("SaintOrra"))
    }
}

/// Who has the machine, when a job holds the project's lock.
public struct MachineHold: Equatable, Sendable {
    public let pid: Int
    /// What it is running, shortened to the program and what it was given.
    public let command: String
    public let since: Date

    public init(pid: Int, command: String, since: Date) {
        self.pid = pid
        self.command = command
        self.since = since
    }
}

extension Workspace {
    /// The process that holds the machine lock: the one with the lock file open that is not still waiting
    /// for it. A waiting job is the lock script itself; a job that holds the lock has become its own command.
    public func lockHolder() -> MachineHold? {
        let open = Shell.run("/usr/sbin/lsof", ["-t", lockFile], timeout: 8)
        let pids = open.output.split(separator: "\n").compactMap { Int($0.trimmingCharacters(in: .whitespaces)) }
        guard !pids.isEmpty else { return nil }
        let listed = Shell.run("/bin/ps", ["-o", "pid=,lstart=,command=", "-p", pids.map(String.init).joined(separator: ",")], timeout: 5)
        let read = DateFormatter()
        read.locale = Locale(identifier: "en_US_POSIX")
        read.dateFormat = "EEE MMM d HH:mm:ss yyyy"
        var holding: [(pid: Int, began: Date, command: String)] = []
        for line in listed.output.split(separator: "\n") {
            let parts = line.split(separator: " ", omittingEmptySubsequences: true)
            guard parts.count > 6, let pid = Int(parts[0]), let began = read.date(from: parts[1...5].joined(separator: " ")) else { continue }
            let command = parts[6...].joined(separator: " ")
            if Workspace.isLockWaiterCommand(command[...]) { continue }
            holding.append((pid, began, command))
        }
        // The one that has had it longest is the job. Whatever it started holds the lock through it, and the
        // newest of those that has a name worth saying is what it is doing now.
        guard let job = holding.min(by: { $0.began < $1.began }) else { return nil }
        let doing = holding.sorted { $0.began > $1.began }.lazy.map { Workspace.brief($0.command) }.first { !$0.isEmpty } ?? ""
        return MachineHold(pid: job.pid, command: doing, since: job.began)
    }

    /// A command as a person would name it: the program, or for a shell or an interpreter the script it runs.
    /// Empty for a shell that is only holding a place for what it started.
    static func brief(_ command: String) -> String {
        let words = command.split(separator: " ").map(String.init)
        guard let program = words.first.map({ ($0 as NSString).lastPathComponent }) else { return "" }
        guard ["python3", "python", "Python", "bash", "sh", "zsh", "env", "caffeinate", "taskpolicy", "nice", "time"].contains(program) else { return program }
        let script = words.dropFirst().first { word in
            let end = (word as NSString).pathExtension
            return ["py", "sh", "command", "swift", "rb"].contains(end)
        }
        return script.map { ($0 as NSString).lastPathComponent } ?? ""
    }

    /// The command that packs the game into a folder under Saved, with the districts whose light is baked.
    public func packageScript(folder: String, districts: [(x: Int, y: Int)]) -> String {
        var parts = [
            "exec", "Tools/orra", "package", "publish",
            "--dir", JobStore.quoted("Saved/" + folder),
            "--artifact", JobStore.quoted("SaintOrra=Saved/OrraMetal/SaintOrra"),
            "--artifact", JobStore.quoted("Glass.metallib=Saved/OrraMetal/Glass.metallib"),
        ]
        for district in districts {
            parts += ["--district", "\(district.x)", "\(district.y)"]
        }
        return parts.joined(separator: " ")
    }

    /// What there is of the engine's own build tool: when it was built, and how much its store holds.
    public func orraDag() -> (built: Date?, storeBytes: Int, blobs: Int, tags: Int) {
        let built = (try? FileManager.default.attributesOfItem(atPath: path("Saved/OrraMetal/orra-dag")))?[.modificationDate] as? Date
        func count(_ folder: String) -> (files: Int, bytes: Int) {
            var files = 0, bytes = 0
            let walk = FileManager.default.enumerator(at: URL(fileURLWithPath: path(folder)), includingPropertiesForKeys: [.fileSizeKey, .isRegularFileKey])
            while let each = walk?.nextObject() as? URL {
                guard let told = try? each.resourceValues(forKeys: [.fileSizeKey, .isRegularFileKey]), told.isRegularFile == true else { continue }
                files += 1
                bytes += told.fileSize ?? 0
                if files > 200_000 { break }
            }
            return (files, bytes)
        }
        let store = count("Saved/OrraDag")
        return (built, store.bytes, count("Saved/OrraDag/cas/blobs").files, count("Saved/OrraDag/versions").files)
    }
}
