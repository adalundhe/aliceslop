import Foundation

/// One long-running piece of work: a build, a test run, or the game itself.
///
/// A job runs in its own session, detached from whoever started it, with its state on disk. A tool
/// that restarts finds its jobs again, and a job that needs the machine waits for the shared lock.
public struct Job: Sendable, Equatable {
    public enum State: String, Sendable {
        /// Waiting for the machine lock.
        case queued
        case running
        case succeeded
        case failed
        case cancelled
    }

    public let id: String
    public let kind: String
    public let title: String
    public let createdAt: Date
    public let directory: String
    public let pid: Int32
    public var state: State
    public var exitCode: Int32?
    public var startedAt: Date?
    public var finishedAt: Date?

    public var logPath: String { directory + "/log.txt" }
    public var isFinished: Bool { state == .succeeded || state == .failed || state == .cancelled }

    public var json: JSON {
        var out = JSONObject()
        out["job"] = .string(id)
        out["kind"] = .string(kind)
        out["title"] = .string(title)
        out["state"] = .string(state.rawValue)
        if let exitCode { out["exitCode"] = JSON(Int(exitCode)) }
        out["createdAt"] = .string(Job.stamp(createdAt))
        if let startedAt { out["startedAt"] = .string(Job.stamp(startedAt)) }
        if let finishedAt { out["finishedAt"] = .string(Job.stamp(finishedAt)) }
        out["log"] = .string(logPath)
        return .object(out)
    }

    public static func stamp(_ date: Date) -> String {
        ISO8601DateFormatter().string(from: date)
    }
}

/// How Tools/orra lock admits a job.
public enum JobClass: String, Sendable {
    case exclusive, shared
}

public struct JobError: Error, CustomStringConvertible, Sendable {
    public let description: String

    public init(description: String) {
        self.description = description
    }
}

public final class JobStore: @unchecked Sendable {
    public let workspace: Workspace
    private let files = FileManager.default

    public init(workspace: Workspace) {
        self.workspace = workspace
    }

    /// All jobs run under Tools/orra lock from the repository root.
    /// A job is exclusive unless told otherwise: it has the machine to itself. A shared one runs beside other
    /// shared ones, never beside an exclusive one.
    public func start(kind: String, title: String, script: String, environment: [String: String] = [:],
                      jobClass: JobClass = .exclusive) throws -> Job {
        // Studio and MCP can launch together. Hold this short lock only while
        // checking and publishing the session record. The child waits for
        // the shared machine lock independently and keeps it through play.
        var session: Int32 = -1
        defer { if session >= 0 { close(session) } }
        if kind == "launch" {
            try files.createDirectory(atPath: workspace.jobsDirectory, withIntermediateDirectories: true)
            session = open(workspace.jobsDirectory + "/launch.lock", O_RDWR | O_CREAT | O_CLOEXEC, mode_t(0o600))
            guard session >= 0, flock(session, LOCK_EX) == 0 else {
                throw JobError(description: "Failed to acquire game session lock.")
            }
            if let existing = active(kind: "launch") { return existing }
            // One that something else started counts too. Asked for now, another would wait for the machine and open
            // whenever the first one ended, with nobody expecting it.
            guard !RemoteClient.listens(at: workspace.socketPath) else {
                throw JobError(description: "Game process is already running but not responding. Wait for startup to finish and try again.")
            }
        }
        let id = kind + "-" + String(UInt32(truncatingIfNeeded: Int(Date().timeIntervalSince1970)), radix: 16)
            + String(UInt16.random(in: 0...UInt16.max), radix: 16)
        let directory = workspace.jobsDirectory + "/" + id
        try files.createDirectory(atPath: directory, withIntermediateDirectories: true)
        let root = workspace.root.path
        let run = """
            #!/bin/bash
            cd \(Self.quoted(root)) || exit 2
            echo "[job] started $(date +%s)"
            \(script)
            """
        let wrap = """
            #!/bin/bash
            cd \(Self.quoted(root)) || exit 2
            echo "[job] queued $(date +%s)"
            Tools/orra lock --class \(jobClass.rawValue) -- /bin/bash \(Self.quoted(directory + "/run.sh"))
            code=$?
            echo "[job] exit $code $(date +%s)"
            echo $code > \(Self.quoted(directory + "/exit.tmp")) && mv \(Self.quoted(directory + "/exit.tmp")) \(Self.quoted(directory + "/exit"))
            """
        try run.write(toFile: directory + "/run.sh", atomically: true, encoding: .utf8)
        try wrap.write(toFile: directory + "/wrap.sh", atomically: true, encoding: .utf8)

        // The job must not inherit a lock some ancestor holds, so the marker for it is dropped and
        // every descriptor but the three standard ones is closed in the child.
        var variables = ProcessInfo.processInfo.environment
        if kind == "launch" { variables.removeValue(forKey: "ORRA_STUDIO") }
        for (key, value) in environment { variables[key] = value }
        variables.removeValue(forKey: "ORRA_JOB_FD")
        variables.removeValue(forKey: "ORRA_JOB_CLASS")
        variables.removeValue(forKey: "ORRA_COMPILE_HELD")
        let pid = try spawn(["/bin/bash", directory + "/wrap.sh"], environment: variables, log: directory + "/log.txt")

        let created = Date()
        let record: JSON = [
            "id": .string(id), "kind": .string(kind), "title": .string(title),
            "createdAt": .number(created.timeIntervalSince1970), "pid": JSON(Int(pid)),
        ]
        try record.serialized().write(toFile: directory + "/job.json", atomically: true, encoding: .utf8)
        prune(keep: 40)
        return Job(id: id, kind: kind, title: title, createdAt: created, directory: directory, pid: pid, state: .queued)
    }

    public func job(_ id: String) -> Job? {
        guard !id.isEmpty, !id.contains("/"), !id.contains("..") else { return nil }
        let directory = workspace.jobsDirectory + "/" + id
        guard let text = try? String(contentsOfFile: directory + "/job.json", encoding: .utf8),
            let record = try? JSON.parse(text)
        else { return nil }
        var job = Job(
            id: id,
            kind: record["kind"].stringValue ?? "job",
            title: record["title"].stringValue ?? id,
            createdAt: Date(timeIntervalSince1970: record["createdAt"].doubleValue ?? 0),
            directory: directory,
            pid: Int32(record["pid"].intValue ?? 0),
            state: .queued
        )
        // The markers sit at the two ends of the log, so a long log is never read whole.
        let (head, end) = edges(of: job.logPath)
        job.startedAt = marker("[job] started ", in: head)
        if let code = (try? String(contentsOfFile: directory + "/exit", encoding: .utf8))
            .flatMap({ Int32($0.trimmingCharacters(in: .whitespacesAndNewlines)) })
        {
            job.exitCode = code
            job.finishedAt = marker("[job] exit \(code) ", in: end)
            job.state = files.fileExists(atPath: directory + "/cancelled") ? .cancelled : (code == 0 ? .succeeded : .failed)
        } else if job.pid > 0, kill(job.pid, 0) == 0 || errno == EPERM {
            job.state = job.startedAt == nil ? .queued : .running
        } else {
            // The process is gone without leaving an exit code: it was killed.
            job.state = files.fileExists(atPath: directory + "/cancelled") ? .cancelled : .failed
        }
        return job
    }

    /// Every job on disk, newest first.
    public func jobs() -> [Job] {
        let names = (try? files.contentsOfDirectory(atPath: workspace.jobsDirectory)) ?? []
        return names.compactMap { job($0) }.sorted { $0.createdAt > $1.createdAt }
    }

    /// The newest unfinished job of a kind, if any.
    public func active(kind: String) -> Job? {
        jobs().first { $0.kind == kind && !$0.isFinished }
    }

    /// The end of a job's log, at most `bytes` long, starting on a line boundary.
    public func tail(_ id: String, bytes: Int = 4000) -> String {
        guard let job = job(id), let handle = FileHandle(forReadingAtPath: job.logPath) else { return "" }
        defer { try? handle.close() }
        let size = (try? handle.seekToEnd()) ?? 0
        let start = size > UInt64(bytes) ? size - UInt64(bytes) : 0
        try? handle.seek(toOffset: start)
        var text = String(decoding: (try? handle.readToEnd()) ?? Data(), as: UTF8.self)
        if start > 0, let newline = text.firstIndex(of: "\n") { text = String(text[text.index(after: newline)...]) }
        return text
    }

    /// Stops a job and everything it started. Returns false when it had already finished.
    @discardableResult
    public func cancel(_ id: String) -> Bool {
        guard let job = job(id), !job.isFinished, job.pid > 1 else { return false }
        files.createFile(atPath: job.directory + "/cancelled", contents: nil)
        // The job leads its own session, so its process group is its pid.
        kill(-job.pid, SIGTERM)
        return true
    }

    private func prune(keep: Int) {
        let finished = jobs().filter(\.isFinished)
        for old in finished.dropFirst(keep) { try? files.removeItem(atPath: old.directory) }
    }

    /// The first and last few hundred bytes of a file.
    private func edges(of path: String) -> (head: String, end: String) {
        guard let handle = FileHandle(forReadingAtPath: path) else { return ("", "") }
        defer { try? handle.close() }
        let head = String(decoding: (try? handle.read(upToCount: 1200)) ?? Data(), as: UTF8.self)
        let size = (try? handle.seekToEnd()) ?? 0
        guard size > 1200 else { return (head, head) }
        try? handle.seek(toOffset: size - 300)
        return (head, String(decoding: (try? handle.readToEnd()) ?? Data(), as: UTF8.self))
    }

    private func marker(_ prefix: String, in log: String) -> Date? {
        guard let range = log.range(of: prefix) else { return nil }
        let rest = log[range.upperBound...].prefix { $0.isNumber }
        return Double(rest).map { Date(timeIntervalSince1970: $0) }
    }

    static func quoted(_ text: String) -> String {
        "'" + text.replacingOccurrences(of: "'", with: "'\\''") + "'"
    }

    private func spawn(_ arguments: [String], environment: [String: String], log: String) throws -> Int32 {
        var attributes: posix_spawnattr_t?
        posix_spawnattr_init(&attributes)
        defer { posix_spawnattr_destroy(&attributes) }
        posix_spawnattr_setflags(&attributes, Int16(POSIX_SPAWN_SETSID | POSIX_SPAWN_CLOEXEC_DEFAULT))
        var actions: posix_spawn_file_actions_t?
        posix_spawn_file_actions_init(&actions)
        defer { posix_spawn_file_actions_destroy(&actions) }
        posix_spawn_file_actions_addopen(&actions, 0, "/dev/null", O_RDONLY, 0)
        posix_spawn_file_actions_addopen(&actions, 1, log, O_WRONLY | O_CREAT | O_APPEND, 0o644)
        posix_spawn_file_actions_adddup2(&actions, 1, 2)

        let argv: [UnsafeMutablePointer<CChar>?] = arguments.map { strdup($0) } + [nil]
        let envp: [UnsafeMutablePointer<CChar>?] = environment.map { strdup($0.key + "=" + $0.value) } + [nil]
        defer {
            for pointer in argv + envp where pointer != nil { free(pointer) }
        }
        var pid: pid_t = 0
        let code = posix_spawn(&pid, arguments[0], &actions, &attributes, argv, envp)
        guard code == 0 else {
            throw JobError(description: "Failed to start job: \(String(cString: strerror(code)))")
        }
        return pid
    }
}
