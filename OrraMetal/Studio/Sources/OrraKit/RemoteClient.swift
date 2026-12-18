import Foundation

/// An error from the engine, or from the connection to it.
public struct RemoteError: Error, CustomStringConvertible, Sendable, Equatable {
    public let code: Int
    public let message: String
    public let data: JSON

    public init(code: Int, message: String, data: JSON = .null) {
        self.code = code
        self.message = message
        self.data = data
    }

    public var description: String { message }

    // The engine's own codes (OrraMetal/Engine/Remote/Protocol.hpp).
    public static let methodNotFound = -32601
    public static let invalidParams = -32602
    public static let unavailable = -32001
    public static let busy = -32002
    public static let refused = -32003
    public static let cancelled = -32004

    // Codes for failures on this side of the socket.
    public static let notRunning = -1
    public static let timedOut = -2
    public static let connectionLost = -3

    public var isConnectionFailure: Bool { code == Self.notRunning || code == Self.connectionLost }
}

/// A client of the engine's remote protocol: JSON-RPC 2.0, one message per line, on a Unix socket.
///
/// Replies and events arrive on a private reader thread. Callers that touch UI hop to the main
/// thread themselves.
public final class RemoteClient: @unchecked Sendable {
    public let path: String

    /// Called on the reader thread for every notification the engine sends.
    public var onEvent: (@Sendable (_ topic: String, _ payload: JSON) -> Void)? {
        get {
            lock.lock()
            defer { lock.unlock() }
            return _onEvent
        }
        set {
            lock.lock()
            _onEvent = newValue
            lock.unlock()
        }
    }

    /// Called once on the reader thread when the connection ends for any reason.
    public var onClose: (@Sendable () -> Void)? {
        get {
            lock.lock()
            defer { lock.unlock() }
            return _onClose
        }
        set {
            lock.lock()
            _onClose = newValue
            lock.unlock()
        }
    }

    private let lock = NSLock()
    private let writeLock = NSLock()
    private var _onEvent: (@Sendable (_ topic: String, _ payload: JSON) -> Void)?
    private var _onClose: (@Sendable () -> Void)?
    private var fd: Int32 = -1
    private var connectionID: UInt64 = 0
    private var nextID: Int64 = 1
    private var pending: [Int64: (connection: UInt64, completion: @Sendable (Result<JSON, RemoteError>) -> Void)] = [:]

    public init(path: String) {
        self.path = path
    }

    deinit {
        close()
    }

    public var isConnected: Bool {
        lock.lock()
        defer { lock.unlock() }
        return fd >= 0
    }

    /// Connects, or throws `notRunning` when no engine is listening on the socket.
    /// Whether something holds this socket open, however long it takes to answer. A game stands still while it
    /// waits for a device or builds its first frame, and is no less running for that.
    public static func listens(at path: String) -> Bool {
        let probe = RemoteClient(path: path)
        defer { probe.close() }
        return (try? probe.connect()) != nil
    }

    public func connect() throws {
        lock.lock()
        if fd >= 0 {
            lock.unlock()
            return
        }
        lock.unlock()

        var address = sockaddr_un()
        address.sun_family = sa_family_t(AF_UNIX)
        let bytes = Array(path.utf8)
        let capacity = MemoryLayout.size(ofValue: address.sun_path)
        guard !bytes.isEmpty, bytes.count < capacity else {
            throw RemoteError(code: RemoteError.notRunning, message: "Unix socket path exceeds maximum length: \(path)")
        }
        withUnsafeMutableBytes(of: &address.sun_path) { raw in
            raw.copyBytes(from: bytes)
        }
        let descriptor = socket(AF_UNIX, SOCK_STREAM, 0)
        guard descriptor >= 0 else {
            throw RemoteError(code: RemoteError.notRunning, message: "Failed to create Unix socket: \(String(cString: strerror(errno)))")
        }
        // A program started from here has no business with this connection, and would keep it open.
        _ = fcntl(descriptor, F_SETFD, FD_CLOEXEC)
        var on: Int32 = 1
        setsockopt(descriptor, SOL_SOCKET, SO_NOSIGPIPE, &on, socklen_t(MemoryLayout<Int32>.size))
        let connected = withUnsafePointer(to: &address) { pointer in
            pointer.withMemoryRebound(to: sockaddr.self, capacity: 1) {
                Darwin.connect(descriptor, $0, socklen_t(MemoryLayout<sockaddr_un>.size))
            }
        }
        guard connected == 0 else {
            Darwin.close(descriptor)
            throw RemoteError(
                code: RemoteError.notRunning,
                message: "Engine is not running or remote control is disabled (no listener at \(path))."
            )
        }
        lock.lock()
        if fd >= 0 {
            lock.unlock()
            Darwin.close(descriptor)
            return
        }
        connectionID &+= 1
        let connection = connectionID
        fd = descriptor
        lock.unlock()
        let reader = Thread { [weak self] in self?.read(descriptor, connection: connection) }
        reader.name = "orra.remote.reader"
        reader.stackSize = 1 << 20
        reader.start()
    }

    public func close() {
        lock.lock()
        let descriptor = fd
        let connection = connectionID
        fd = -1
        let abandoned = detachPending(for: connection)
        lock.unlock()
        if descriptor >= 0 {
            // Shutting down wakes any in-flight send and the reader, which closes the descriptor.
            shutdown(descriptor, SHUT_RDWR)
        }
        for completion in abandoned {
            completion(.failure(RemoteError(code: RemoteError.connectionLost, message: "Connection to engine closed.")))
        }
    }

    /// Sends a call. The completion runs exactly once, on the reader thread or a timer queue.
    public func call(
        _ method: String,
        _ params: JSON = .object(JSONObject()),
        timeout: TimeInterval = 30,
        completion: @escaping @Sendable (Result<JSON, RemoteError>) -> Void
    ) {
        writeLock.lock()
        lock.lock()
        guard fd >= 0 else {
            lock.unlock()
            writeLock.unlock()
            completion(.failure(RemoteError(code: RemoteError.notRunning, message: "Engine is not running.")))
            return
        }
        let id = nextID
        nextID += 1
        let connection = connectionID
        let descriptor = fd
        pending[id] = (connection: connection, completion: completion)
        lock.unlock()

        let request: JSON = ["jsonrpc": "2.0", "id": .int(id), "method": .string(method), "params": params]
        let line = Array((request.serialized() + "\n").utf8)
        var sent = 0
        var sendFailed = false
        while sent < line.count {
            let wrote = line[sent...].withUnsafeBytes { Darwin.send(descriptor, $0.baseAddress, $0.count, 0) }
            if wrote > 0 {
                sent += wrote
            } else if errno != EINTR {
                sendFailed = true
                break
            }
        }
        writeLock.unlock()

        if sendFailed {
            finish(id, .failure(RemoteError(code: RemoteError.connectionLost, message: "Connection to engine lost.")))
            return
        }
        if timeout > 0 {
            DispatchQueue.global().asyncAfter(deadline: .now() + timeout) { [weak self] in
                self?.finish(
                    id,
                    .failure(RemoteError(
                        code: RemoteError.timedOut,
                        message: "\(method) timed out after \(Int(timeout)) s (engine main loop may be blocked or stopped)."
                    ))
                )
            }
        }
    }

    public func call(_ method: String, _ params: JSON = .object(JSONObject()), timeout: TimeInterval = 30) async throws -> JSON {
        try await withCheckedThrowingContinuation { continuation in
            call(method, params, timeout: timeout) { continuation.resume(with: $0) }
        }
    }

    /// Blocks the calling thread until the reply arrives. Never call it on the reader thread.
    public func callSync(_ method: String, _ params: JSON = .object(JSONObject()), timeout: TimeInterval = 30) throws -> JSON {
        let done = DispatchSemaphore(value: 0)
        let box = ResultBox()
        call(method, params, timeout: timeout) {
            box.set($0)
            done.signal()
        }
        done.wait()
        return try box.get().get()
    }

    /// Removes and returns pending completions belonging to `connection`. Called with `lock` held.
    private func detachPending(for connection: UInt64) -> [@Sendable (Result<JSON, RemoteError>) -> Void] {
        var abandoned: [@Sendable (Result<JSON, RemoteError>) -> Void] = []
        for (id, entry) in pending where entry.connection == connection {
            abandoned.append(entry.completion)
            pending.removeValue(forKey: id)
        }
        return abandoned
    }

    private func finish(_ id: Int64, _ result: Result<JSON, RemoteError>) {
        lock.lock()
        let entry = pending.removeValue(forKey: id)
        lock.unlock()
        entry?.completion(result)
    }

    private func read(_ descriptor: Int32, connection: UInt64) {
        var buffer: [UInt8] = []
        var chunk = [UInt8](repeating: 0, count: 65536)
        while true {
            let got = chunk.withUnsafeMutableBytes { recv(descriptor, $0.baseAddress, $0.count, 0) }
            if got > 0 {
                buffer.append(contentsOf: chunk[0..<got])
                while let end = buffer.firstIndex(of: 0x0a) {
                    let line = Array(buffer[0..<end])
                    buffer.removeSubrange(0...end)
                    if !line.isEmpty { receive(line) }
                }
            } else if got < 0 && errno == EINTR {
                continue
            } else {
                break
            }
        }
        // Detach fd and matching pending calls BEFORE closing the descriptor so no concurrent
        // call() can write into a closed or kernel-reassigned FD.
        lock.lock()
        if fd == descriptor && connectionID == connection { fd = -1 }
        let abandoned = detachPending(for: connection)
        let closeHandler = _onClose
        lock.unlock()
        shutdown(descriptor, SHUT_RDWR)
        writeLock.lock()
        writeLock.unlock()
        Darwin.close(descriptor)
        for completion in abandoned {
            completion(.failure(RemoteError(code: RemoteError.connectionLost, message: "Engine closed the connection.")))
        }
        closeHandler?()
    }

    private func receive(_ line: [UInt8]) {
        guard let message = try? JSON.parse(line) else { return }
        if let topic = message["method"].stringValue {
            let eventHandler = onEvent
            eventHandler?(topic, message["params"])
            return
        }
        guard let id = message["id"].intValue else { return }
        if let error = message["error"].objectValue {
            finish(id, .failure(RemoteError(
                code: Int(error["code"]?.intValue ?? -32603),
                message: error["message"]?.stringValue ?? "Engine returned an error.",
                data: error["data"] ?? .null
            )))
        } else {
            finish(id, .success(message["result"]))
        }
    }
}

private final class ResultBox: @unchecked Sendable {
    private let lock = NSLock()
    private var value: Result<JSON, RemoteError> = .failure(RemoteError(code: RemoteError.timedOut, message: "No response."))

    func set(_ result: Result<JSON, RemoteError>) {
        lock.lock()
        value = result
        lock.unlock()
    }

    func get() -> Result<JSON, RemoteError> {
        lock.lock()
        defer { lock.unlock() }
        return value
    }
}
