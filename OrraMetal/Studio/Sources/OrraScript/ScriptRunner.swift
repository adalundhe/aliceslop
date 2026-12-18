import Foundation
import OrraKit

/// What a script produced.
public struct ScriptOutcome: Sendable {
    /// The value the script returned, when it finished normally.
    public var value: JSON?
    /// Why it did not finish, in words a script author can act on.
    public var error: String?
    public var logs: [String] = []
    /// How many API calls the script made, and how many of them the host carried out.
    public var calls = 0
    public var succeeded = 0
    public var seconds = 0.0
    /// How the worker was confined: "applied", "inherited" or "none".
    public var sandbox = ""
}

/// The host side of code mode. It starts a worker process for one script, answers the API calls the
/// script makes, and stops the worker when it runs too long or grows too large.
///
/// The worker is a separate process on purpose: a runaway loop or an allocation storm cannot be
/// interrupted inside JavaScriptCore through public API, but a process can always be killed.
public final class ScriptRunner: @unchecked Sendable {
    public typealias Host = (_ method: String, _ params: JSON) -> Result<JSON, RemoteError>

    public struct Limits: Sendable {
        public var seconds: TimeInterval = 30
        public var memoryBytes: UInt64 = 768 << 20
        public var logLines = 200
        /// Refuse to run a script whose worker could not enter the system sandbox.
        public var requireSandbox = true
        public init() {}
    }

    public struct Request: Sendable {
        public var code: String
        /// Dotted names bound under `apiName`, such as "camera.set". Each takes one object.
        public var api: [String] = []
        /// The global the API hangs from, or nil for a script with no API.
        public var apiName: String?
        /// Plain values installed as globals before the script runs.
        public var globals = JSONObject()
        /// Functions that only look things up, by the global they hang from: ["docs": ["find"]]
        /// gives the script `docs.find({ … })`. The host is asked for "docs.find". They change
        /// nothing, so they are not counted among the calls whose effect stays.
        public var libraries: [String: [String]] = [:]

        public init(code: String) {
            self.code = code
        }
    }

    private let executable: String
    private let arguments: [String]
    private static let registry = Registry()

    /// `executable` is a binary that calls `ScriptWorker.main()` when given `arguments`.
    public init(executable: String, arguments: [String] = ["--script-worker"]) {
        self.executable = executable
        self.arguments = arguments
    }

    /// Stops every worker this process started. For use when the process is about to exit.
    public static func stopAll() {
        registry.killAll()
    }

    public func run(
        _ request: Request,
        limits: Limits = Limits(),
        cancelled: (@Sendable () -> Bool)? = nil,
        host: Host
    ) -> ScriptOutcome {
        var outcome = ScriptOutcome()
        let began = Date()
        defer { outcome.seconds = Date().timeIntervalSince(began) }
        // A worker that dies while being written to must not take this process with it.
        signal(SIGPIPE, SIG_IGN)

        var toWorker: [Int32] = [-1, -1]
        var fromWorker: [Int32] = [-1, -1]
        guard pipe(&toWorker) == 0 else {
            outcome.error = "The script worker could not be started: no pipe."
            return outcome
        }
        guard pipe(&fromWorker) == 0 else {
            close(toWorker[0])
            close(toWorker[1])
            outcome.error = "The script worker could not be started: no pipe."
            return outcome
        }
        for descriptor in toWorker + fromWorker { _ = fcntl(descriptor, F_SETFD, FD_CLOEXEC) }

        var actions: posix_spawn_file_actions_t?
        posix_spawn_file_actions_init(&actions)
        posix_spawn_file_actions_adddup2(&actions, toWorker[0], 0)
        posix_spawn_file_actions_adddup2(&actions, fromWorker[1], 1)
        posix_spawn_file_actions_addopen(&actions, 2, "/dev/null", O_WRONLY, 0)
        var attributes: posix_spawnattr_t?
        posix_spawnattr_init(&attributes)
        posix_spawnattr_setflags(&attributes, Int16(POSIX_SPAWN_CLOEXEC_DEFAULT))
        let argv: [UnsafeMutablePointer<CChar>?] = ([executable] + arguments).map { strdup($0) } + [nil]
        // The worker needs nothing from this process's environment.
        let envp: [UnsafeMutablePointer<CChar>?] = [strdup("PATH=/usr/bin:/bin"), nil]
        var pid: pid_t = 0
        let spawned = posix_spawn(&pid, executable, &actions, &attributes, argv, envp)
        posix_spawn_file_actions_destroy(&actions)
        posix_spawnattr_destroy(&attributes)
        for pointer in argv + envp where pointer != nil { free(pointer) }
        close(toWorker[0])
        close(fromWorker[1])
        let writer = toWorker[1]
        let reader = fromWorker[0]
        guard spawned == 0 else {
            close(writer)
            close(reader)
            outcome.error = "The script worker could not be started: \(String(cString: strerror(spawned)))."
            return outcome
        }
        ScriptRunner.registry.add(pid)

        let stopped = StopReason()
        let watch = DispatchQueue(label: "orra.script.watch")
        let watchdog = DispatchSource.makeTimerSource(queue: watch)
        watchdog.schedule(deadline: .now() + 0.1, repeating: 0.1)
        watchdog.setEventHandler {
            if Date().timeIntervalSince(began) > limits.seconds {
                stopped.set("The script ran longer than \(Int(limits.seconds)) s and was stopped. Calls it had already made stay made.")
            } else if ScriptRunner.footprint(of: pid) > limits.memoryBytes {
                stopped.set("The script used more than \(limits.memoryBytes >> 20) MiB of memory and was stopped.")
            } else if cancelled?() == true {
                stopped.set("The script was cancelled. Calls it had already made stay made.")
            } else {
                return
            }
            kill(pid, SIGKILL)
        }
        watchdog.resume()
        defer {
            // The process is not reaped until waitpid below, so its id cannot be reused while the
            // watchdog might still signal it; the sync drains a handler that is mid-flight.
            watchdog.cancel()
            watch.sync {}
            kill(pid, SIGKILL)
            close(writer)
            close(reader)
            var status: Int32 = 0
            while waitpid(pid, &status, 0) < 0 && errno == EINTR {}
            ScriptRunner.registry.remove(pid)
        }

        var message = JSONObject()
        message["code"] = .string(request.code)
        message["api"] = JSON(request.api)
        message["apiName"] = .string(request.apiName ?? "")
        message["globals"] = .object(request.globals)
        var libraries = JSONObject()
        for (name, functions) in request.libraries.sorted(by: { $0.key < $1.key }) { libraries[name] = JSON(functions) }
        message["libraries"] = .object(libraries)
        message["seconds"] = JSON(limits.seconds)
        guard ScriptRunner.write(writer, JSON.object(message).serialized()) else {
            outcome.error = stopped.get() ?? "The script worker ended before it read the script."
            return outcome
        }

        var lines = LineReader(descriptor: reader)
        while let line = lines.next() {
            guard let received = try? JSON.parse(line) else { continue }
            if let ready = received["ready"].objectValue {
                outcome.sandbox = ready["sandbox"]?.stringValue ?? "none"
                if outcome.sandbox == "none" && limits.requireSandbox {
                    let detail = ready["detail"]?.stringValue ?? ""
                    outcome.error = "The script worker could not enter the system sandbox (\(detail)), so the script was not run."
                    return outcome
                }
            } else if let text = received["log"].stringValue {
                if outcome.logs.count < limits.logLines {
                    outcome.logs.append(String(text.prefix(2000)))
                } else if outcome.logs.count == limits.logLines {
                    outcome.logs.append("(further output was dropped)")
                }
            } else if let call = received["call"].objectValue {
                let method = call["method"]?.stringValue ?? ""
                let looksUp = method.split(separator: ".").first.map { request.libraries[String($0)] != nil } ?? false
                if !looksUp { outcome.calls += 1 }
                var reply = JSONObject()
                reply["id"] = call["id"] ?? .null
                switch host(method, call["params"] ?? .object(JSONObject())) {
                case .success(let value):
                    if !looksUp { outcome.succeeded += 1 }
                    reply["ok"] = value
                case .failure(let problem):
                    var failure = JSONObject()
                    failure["code"] = JSON(problem.code)
                    failure["message"] = .string(problem.message)
                    reply["error"] = .object(failure)
                }
                var envelope = JSONObject()
                envelope["reply"] = .object(reply)
                if !ScriptRunner.write(writer, JSON.object(envelope).serialized()) { break }
            } else if let done = received["done"].objectValue {
                if let problem = done["error"]?.stringValue {
                    outcome.error = stopped.get() ?? problem
                } else {
                    outcome.value = done["ok"] ?? .null
                }
                return outcome
            }
        }
        outcome.error = stopped.get() ?? "The script worker ended without returning a value. It may have run out of memory."
        return outcome
    }

    private static func write(_ descriptor: Int32, _ line: String) -> Bool {
        let bytes = Array((line + "\n").utf8)
        var sent = 0
        while sent < bytes.count {
            let wrote = bytes[sent...].withUnsafeBytes { Darwin.write(descriptor, $0.baseAddress, $0.count) }
            if wrote > 0 {
                sent += wrote
            } else if errno != EINTR {
                return false
            }
        }
        return true
    }

    /// Memory the process is charged for, or zero when it cannot be read.
    private static func footprint(of pid: pid_t) -> UInt64 {
        var usage = rusage_info_v2()
        let status = withUnsafeMutablePointer(to: &usage) { pointer in
            pointer.withMemoryRebound(to: rusage_info_t?.self, capacity: 1) { proc_pid_rusage(pid, RUSAGE_INFO_V2, $0) }
        }
        return status == 0 ? usage.ri_phys_footprint : 0
    }
}

private final class Registry: @unchecked Sendable {
    private let lock = NSLock()
    private var workers = Set<pid_t>()

    func add(_ pid: pid_t) {
        lock.lock()
        workers.insert(pid)
        lock.unlock()
    }

    func remove(_ pid: pid_t) {
        lock.lock()
        workers.remove(pid)
        lock.unlock()
    }

    func killAll() {
        lock.lock()
        for pid in workers { kill(pid, SIGKILL) }
        lock.unlock()
    }
}

private final class StopReason: @unchecked Sendable {
    private let lock = NSLock()
    private var reason: String?

    func set(_ text: String) {
        lock.lock()
        if reason == nil { reason = text }
        lock.unlock()
    }

    func get() -> String? {
        lock.lock()
        defer { lock.unlock() }
        return reason
    }
}
