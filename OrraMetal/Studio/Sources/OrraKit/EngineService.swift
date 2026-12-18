import Foundation

/// A connection to the engine's own native C++20 authoring service: the graph compiler,
/// interpreter, compiled tracer, linked shader checker, publisher, and static resource table
/// compiler (`engine::graph::GraphAuthoringService` via `Saved/OrraMetal/orra graph serve` / `once`,
/// bootstrapped by `Tools/orra` when not yet built).
public final class EngineService: @unchecked Sendable {
    public typealias Completion = @Sendable (Result<JSON, RemoteError>) -> Void

    private struct Channel {
        let process: Process
        let input: FileHandle
    }

    private let workspace: Workspace
    private let lock = NSLock()
    private let writeLock = NSLock()
    private var channel: Channel?
    private var pending: [Int64: (owner: ObjectIdentifier, completion: Completion)] = [:]
    private var nextID: Int64 = 1

    public init(workspace: Workspace) {
        self.workspace = workspace
        // A tool that has gone away must not take this process with it when written to.
        signal(SIGPIPE, SIG_IGN)
    }

    deinit {
        stop()
    }

    /// Whether a command is handled natively by C++20 `engine::graph::GraphAuthoringService`
    /// (`Saved/OrraMetal/orra graph serve` / `once`).
    public static func supportsNativeGraphService(_ command: String, payload: JSONObject = JSONObject()) -> Bool {
        _ = payload
        switch command {
        case "graph.check",
             "graph.code",
             "graph.compile",
             "graph.interpret",
             "graph.preview",
             "graph.trace",
             "graph.inspect",
             "graph.diff",
             "graph.list",
             "graph.catalogue",
             "graph.open",
             "graph.save",
             "graph.publish",
             "graph.shader_check",
             "graph.check_shader",
             "resource.catalogue",
             "resource.check",
             "resource.save":
            return true
        default:
            return false
        }
    }

    private func serviceArguments(once: Bool) -> [String] {
        [
            "graph", once ? "once" : "serve",
            "--graphs-root", workspace.path("OrraMetal/Game/Graphs"),
            "--resources-root", workspace.path("OrraMetal/Resources"),
            "--repo-root", workspace.root.path,
            "--orra-root", workspace.path("OrraMetal"),
            "--lock", workspace.lockFile,
            "--orra-dag", workspace.path("Saved/OrraMetal/orra-dag"),
            "--protected", "OrraMetal/Resources/CoverGlass.json",
        ]
    }

    /// Sends one command. The completion runs once, on a background thread.
    public func request(_ command: String, _ payload: JSONObject = JSONObject(), completion: @escaping Completion) {
        writeLock.lock()
        lock.lock()
        guard let active = start() else {
            lock.unlock()
            writeLock.unlock()
            completion(.failure(RemoteError(code: RemoteError.unavailable, message: "Failed to start engine authoring service.")))
            return
        }
        let id = nextID
        nextID += 1
        pending[id] = (owner: ObjectIdentifier(active.process), completion: completion)
        lock.unlock()
        var message = payload
        message["id"] = .int(id)
        message["command"] = .string(command)
        var failed = false
        do {
            try active.input.write(contentsOf: Data((JSON.object(message).serialized() + "\n").utf8))
        } catch {
            failed = true
        }
        writeLock.unlock()
        if failed {
            finish(id, .failure(RemoteError(code: RemoteError.connectionLost, message: "Engine authoring service disconnected.")))
        }
    }

    public func request(_ command: String, _ payload: JSONObject = JSONObject()) async throws -> JSON {
        try await withCheckedThrowingContinuation { continuation in
            request(command, payload) { continuation.resume(with: $0) }
        }
    }

    /// Runs one command in a process of its own. For work that may wait a long time, such as a save
    /// that queues for the machine's build lock, so that it does not hold up everything else.
    public func once(_ command: String, _ payload: JSONObject, completion: @escaping Completion) {
        var message = payload
        message["id"] = 1
        message["command"] = .string(command)
        let launcher = workspace.orraLauncher
        let arguments = serviceArguments(once: true)
        let root = workspace.root.path
        let text = JSON.object(message).serialized() + "\n"
        DispatchQueue.global(qos: .userInitiated).async {
            let result = Shell.run(launcher, arguments, directory: root, input: Data(text.utf8))
            guard let line = result.output.split(separator: "\n").last(where: { $0.hasPrefix("{") }),
                  let reply = try? JSON.parse(String(line))
            else {
                completion(.failure(RemoteError(code: RemoteError.unavailable, message: String(result.output.suffix(600)))))
                return
            }
            completion(EngineService.outcome(reply))
        }
    }

    public func stop() {
        lock.lock()
        let current = channel?.process
        channel = nil
        let waiting = current.map { detachPending(for: $0) } ?? []
        lock.unlock()
        current?.terminate()
        for completion in waiting {
            completion(.failure(RemoteError(code: RemoteError.connectionLost, message: "Engine authoring service disconnected.")))
        }
    }

    // MARK: The process

    /// Starts the native C++20 `orra graph serve` worker if it is not running. Called with `lock` held.
    private func start() -> Channel? {
        if let channel, channel.process.isRunning { return channel }
        return spawn(executable: workspace.orraLauncher, arguments: serviceArguments(once: false), threadName: "orra.graph-service") {
            channel = $0
        }
    }

    private func spawn(
        executable: String,
        arguments: [String],
        threadName: String,
        assign: (Channel) -> Void
    ) -> Channel? {
        let child = Process()
        child.executableURL = URL(fileURLWithPath: executable)
        child.arguments = arguments
        child.currentDirectoryURL = workspace.root
        let toChild = Pipe()
        let fromChild = Pipe()
        child.standardInput = toChild
        child.standardOutput = fromChild
        child.standardError = FileHandle.nullDevice
        do {
            try child.run()
        } catch {
            return nil
        }
        let channel = Channel(process: child, input: toChild.fileHandleForWriting)
        assign(channel)
        let reading = fromChild.fileHandleForReading
        let reader = Thread { [weak self] in
            var lines = LineReader(descriptor: reading.fileDescriptor)
            while let line = lines.next() {
                guard let reply = try? JSON.parse(line), let id = reply["id"].intValue else { continue }
                self?.finish(id, EngineService.outcome(reply))
            }
            try? reading.close()
            self?.ended(child)
        }
        reader.name = threadName
        reader.start()
        return channel
    }

    private static func outcome(_ reply: JSON) -> Result<JSON, RemoteError> {
        if let problem = reply["error"].stringValue {
            let conflict = reply["conflict"].boolValue == true
            return .failure(RemoteError(code: conflict ? RemoteError.busy : RemoteError.invalidParams, message: problem))
        }
        return .success(reply["ok"])
    }

    /// Removes and returns pending completions owned by `child`. Called with `lock` held.
    private func detachPending(for child: Process) -> [Completion] {
        let owner = ObjectIdentifier(child)
        var waiting: [Completion] = []
        for (id, entry) in pending where entry.owner == owner {
            waiting.append(entry.completion)
            pending.removeValue(forKey: id)
        }
        return waiting
    }

    private func finish(_ id: Int64, _ result: Result<JSON, RemoteError>) {
        lock.lock()
        let entry = pending.removeValue(forKey: id)
        lock.unlock()
        entry?.completion(result)
    }

    private func ended(_ child: Process) {
        lock.lock()
        if channel?.process === child { channel = nil }
        let waiting = detachPending(for: child)
        lock.unlock()
        for completion in waiting {
            completion(.failure(RemoteError(code: RemoteError.connectionLost, message: "Engine authoring service disconnected.")))
        }
    }
}
