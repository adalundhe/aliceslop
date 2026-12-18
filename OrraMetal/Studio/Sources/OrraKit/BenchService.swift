import Foundation

/// The bench: a small program beside the game that runs parts of the engine no game uses yet, and
/// serves them over the protocol the game speaks. Whoever wants it starts it, and it ends by itself
/// some minutes after the last client has gone.
public enum BenchService {
    public static func socket(_ workspace: Workspace) -> String { workspace.helper("orra-bench", socket: "bench.sock").socket }
    public static func binary(_ workspace: Workspace) -> String { workspace.helper("orra-bench", socket: "bench.sock").program }
    public static func log(_ workspace: Workspace) -> String { workspace.path("Saved/OrraMetal/Studio/bench.log") }

    /// A connection to the bench, which is started first when it is not up. It can take a moment,
    /// so it is never called on the main thread.
    public static func attach(_ workspace: Workspace, name: String, kind: String) throws -> RemoteClient {
        try HelperProcess.attach(
            binary: binary(workspace), socket: socket(workspace), log: log(workspace), root: workspace.path(""), name: name, kind: kind, called: "Bench service")
    }
}

/// A small program of Studio's own that serves the engine's remote protocol on a socket: the bench, the
/// stage host. Whoever wants one starts it, and it ends by itself when nobody has used it for a while.
public enum HelperProcess {
    public static func attach(binary: String, socket: String, log: String, root: String, name: String, kind: String, called: String) throws -> RemoteClient {
        if let (client, pid) = connect(socket, name: name, kind: kind) {
            // One left running from before the last build would answer for an engine that is no longer the
            // one on disk. It is ours, so it is told to go and a new one is started.
            guard let pid, isStale(pid: pid, binary: binary) else { return client }
            client.close()
            kill(pid, SIGTERM)
            for _ in 0..<50 where kill(pid, 0) == 0 { usleep(40_000) }
        }
        guard FileManager.default.isExecutableFile(atPath: binary) else {
            throw RemoteError(code: RemoteError.notRunning, message: "\(called) binary is missing. Run OrraMetal/Studio/build.sh to build it.")
        }
        let process = Process()
        process.executableURL = URL(fileURLWithPath: binary)
        // Where it is to listen, which is where it is looked for. Each helper takes that as its one argument, and
        // without it listens at its own usual place, which is not this one for a helper of a copy being tried.
        process.arguments = [socket]
        process.currentDirectoryURL = URL(fileURLWithPath: root)
        var childEnv = ProcessInfo.processInfo.environment
        childEnv.removeValue(forKey: "ORRA_JOB_FD")
        process.environment = childEnv
        FileManager.default.createFile(atPath: log, contents: nil)
        let said = FileHandle(forWritingAtPath: log)
        process.standardInput = FileHandle.nullDevice
        process.standardOutput = said ?? FileHandle.nullDevice
        process.standardError = said ?? FileHandle.nullDevice
        try process.run()
        for _ in 0..<100 {
            usleep(60_000)
            if let (client, _) = connect(socket, name: name, kind: kind) { return client }
            if !process.isRunning { break }
        }
        let last = (try? String(contentsOfFile: log, encoding: .utf8))?.split(separator: "\n").last.map(String.init)
        throw RemoteError(code: RemoteError.notRunning, message: "\(called) failed to start" + (last.map { ": \($0)" } ?? "."))
    }

    /// Whether a running helper was started from a file that has since been replaced: it is the program at
    /// that path, and the file is newer than the process.
    static func isStale(pid: Int32, binary: String) -> Bool {
        var path = [CChar](repeating: 0, count: 4096)
        guard proc_pidpath(pid, &path, UInt32(path.count)) > 0,
            URL(fileURLWithPath: String(cString: path)).standardizedFileURL.path == URL(fileURLWithPath: binary).standardizedFileURL.path
        else { return false }
        var info = kinfo_proc()
        var size = MemoryLayout<kinfo_proc>.stride
        var name: [Int32] = [CTL_KERN, KERN_PROC, KERN_PROC_PID, pid]
        guard sysctl(&name, 4, &info, &size, nil, 0) == 0, size > 0 else { return false }
        let began = Date(timeIntervalSince1970: Double(info.kp_proc.p_starttime.tv_sec) + Double(info.kp_proc.p_starttime.tv_usec) / 1e6)
        guard let written = (try? FileManager.default.attributesOfItem(atPath: binary))?[.modificationDate] as? Date else { return false }
        return written > began.addingTimeInterval(1)
    }

    private static func connect(_ socket: String, name: String, kind: String) -> (RemoteClient, Int32?)? {
        let client = RemoteClient(path: socket)
        do {
            try client.connect()
            let told = try client.callSync("rpc.hello", JSON(pairs: ["name": .string(name), "kind": .string(kind), "version": "1"]), timeout: 5)
            return (client, told["about"]["pid"].intValue.map(Int32.init))
        } catch {
            client.close()
            return nil
        }
    }
}

/// One subsystem on the bench.
public struct BenchLab: Identifiable, Sendable, Equatable {
    /// Canonical Bench lab categories covering all 18 engine labs.
    public static let categories: [String] = [
        "Physics & Ballistics",
        "Weather & Open World",
        "Cinema & Optics",
        "Render & Groom",
        "Audio & AI",
        "Build & Multiplayer",
    ]

    /// The methods it answers to all start with this.
    public let owner: String
    public let title: String
    public let summary: String
    /// The engine module it runs, by path.
    public let module: String
    /// Curated domain category for grouping labs in Studio.
    public var category: String
    public var id: String { owner }

    public init(owner: String, title: String, summary: String = "", module: String = "", category: String? = nil) {
        self.owner = owner
        self.title = title
        self.summary = summary
        self.module = module
        self.category = Self.categorize(owner: owner, module: module, explicit: category)
    }

    public init?(_ entry: JSON) {
        guard let owner = entry["owner"].stringValue, let title = entry["title"].stringValue else { return nil }
        self.owner = owner
        self.title = title
        summary = entry["summary"].stringValue ?? ""
        module = entry["module"].stringValue ?? ""
        category = Self.categorize(owner: owner, module: module, explicit: entry["category"].stringValue)
    }

    /// Categorizes a Bench lab by explicit label, owner key, or module path across all 6 Bench domains.
    public static func categorize(owner: String, module: String = "", explicit: String? = nil) -> String {
        if let explicit, !explicit.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            return explicit
        }
        let key = owner.lowercased()
        let path = module.lowercased()

        let physicsOwners: Set<String> = [
            "rigid", "joints", "ballistics", "decay", "fluids", "cloth", "ragdoll",
            "vehicle", "vehicles", "cosserat", "blast", "pressure", "fracture",
            "deformation", "physics", "biomechanics", "muscle",
        ]
        if physicsOwners.contains(key) || path.contains("/physics/") || path.contains("/combat/ballistics/") || path.contains("/biomechanics/") {
            return "Physics & Ballistics"
        }

        let worldOwners: Set<String> = [
            "weather", "openworld", "foliage", "pcg", "biome", "water", "hydro",
            "hydrology", "terrain", "landscape", "storm", "lightning", "clouds",
            "planetary", "ecology", "world",
        ]
        if worldOwners.contains(key) || path.contains("/world/") {
            return "Weather & Open World"
        }

        let cinemaOwners: Set<String> = [
            "lens", "film", "waveoptics", "optics", "sensor", "gaffer", "di", "color",
            "director", "cinema", "camera", "vp", "livelink", "show", "automation",
            "spectral", "grading",
        ]
        if cinemaOwners.contains(key) || path.contains("/camera/") || path.contains("/cinematics/") || path.contains("/color/") || path.contains("/core/automation/") {
            return "Cinema & Optics"
        }

        let renderOwners: Set<String> = [
            "groom", "hair", "render", "denoiser", "denoising", "metalfx", "upscaling",
            "neural", "4dgs", "splat", "visbuffer", "bindless", "lighting", "reflections",
            "materials", "vfx", "shader", "rays", "gi", "taa", "postprocess", "substrate",
        ]
        if renderOwners.contains(key) || path.contains("/render/") || path.contains("/materials/") || path.contains("/rigging/") || path.contains("/animation/") || path.contains("/vfx/") {
            return "Render & Groom"
        }

        let audioAiOwners: Set<String> = [
            "room", "rooms", "foley", "audio", "sound", "acoustics", "routes", "arena",
            "ai", "crowd", "crowds", "nav", "navigation", "combat", "htn", "squad",
            "dialogue", "lipsync", "music",
        ]
        if audioAiOwners.contains(key) || path.contains("/audio/") || path.contains("/ai/") || path.contains("/navigation/") || path.contains("/combat/") || path.contains("/gameplay/") {
            return "Audio & AI"
        }

        let buildNetOwners: Set<String> = [
            "dag", "orradag", "build", "cooker", "cook", "net", "network", "netcode",
            "multiplayer", "voip", "rollback", "streaming", "platform", "codec", "media",
            "editor", "prefab", "telemetry", "diagnostics", "perfetto", "repro",
            "provenance", "persistence", "ui", "input", "haptics",
        ]
        if buildNetOwners.contains(key) || path.contains("/build/") || path.contains("/cooker/") || path.contains("/network/") || path.contains("/platform/") || path.contains("/streaming/") || path.contains("/telemetry/") || path.contains("/tools/") || path.contains("/persistence/") || path.contains("/ui/") || path.contains("/input/") {
            return "Build & Multiplayer"
        }

        return "Physics & Ballistics"
    }
}

/// Lines over one pair of axes, as an answer's `charts` gives them.
public struct CurveData: Sendable, Equatable {
    public struct Series: Sendable, Equatable {
        public let name: String
        public let points: [SIMD2<Double>]
        /// The colour it should have when it is about one, such as the red layer of a film. Empty otherwise.
        public let tone: String
    }
    public let title: String
    public let x: String
    public let y: String
    public let series: [Series]
    /// Whether x is in octaves from 1 kHz, to be written as the pitch it stands for.
    public let pitch: Bool
    /// Whether the first two lines are the edges of one thing, such as a wave, with the space between filled.
    public let filled: Bool

    public init?(_ entry: JSON) {
        let series = (entry["series"].arrayValue ?? []).compactMap { each -> Series? in
            let points = (each["points"].arrayValue ?? []).compactMap { point -> SIMD2<Double>? in
                guard let at = point.arrayValue?.compactMap(\.doubleValue), at.count == 2 else { return nil }
                return SIMD2(at[0], at[1])
            }
            return points.count > 1 ? Series(name: each["name"].stringValue ?? "", points: points, tone: each["tone"].stringValue ?? "") : nil
        }
        guard !series.isEmpty else { return nil }
        title = entry["title"].stringValue ?? ""
        x = entry["x"].stringValue ?? ""
        y = entry["y"].stringValue ?? ""
        self.series = series
        pitch = entry["pitch"].boolValue ?? false
        filled = entry["filled"].boolValue == true && series.count > 1
    }

    /// The values both axes must show. A quantity that is never negative is measured from nothing.
    public var span: (x: ClosedRange<Double>, y: ClosedRange<Double>) {
        let all = series.flatMap(\.points)
        let xs = all.map(\.x), ys = all.map(\.y)
        let low = min(ys.min() ?? 0, 0), high = max(ys.max() ?? 1, 0)
        let left = xs.min() ?? 0, right = xs.max() ?? 1
        return (left...(right > left ? right : left + 1), low...(high > low ? high : low + 1))
    }

    /// Round values across a range, about as many as asked for.
    public static func ticks(_ range: ClosedRange<Double>, about count: Int) -> [Double] {
        let length = range.upperBound - range.lowerBound
        guard length > 0, count > 0 else { return [range.lowerBound] }
        let rough = length / Double(count)
        let power = pow(10, floor(log10(rough)))
        let step = [1, 2, 2.5, 5, 10].map { $0 * power }.first { $0 >= rough } ?? power * 10
        var out: [Double] = []
        var index = (range.lowerBound / step - 1e-9).rounded(.up)
        while index * step <= range.upperBound + step * 1e-6 {
            out.append(index * step)
            index += 1
        }
        return out
    }

    /// A value on an axis, with as many places as its steps need, so that no two marks read the same.
    public static func mark(_ value: Double, step: Double) -> String {
        guard step > 0, step >= 1e-6 else { return String(format: "%.2g", value) }
        let near = abs(value) < step * 1e-6 ? 0 : value
        if abs(near) >= 10_000 || step >= 1000 { return whole(near / 1000) + "k" }
        var places = 0
        while places < 7, abs(step * pow(10, Double(places)) - (step * pow(10, Double(places))).rounded()) > 1e-6 { places += 1 }
        return String(format: "%.\(places)f", near)
    }

    /// The pitch that lies so many octaves from 1 kHz: 63, 500, 2k.
    public static func pitch(_ octaves: Double) -> String {
        let hertz = 1000 * exp2(octaves)
        return hertz >= 1000 ? whole(hertz / 1000) + "k" : whole(hertz.rounded())
    }

    private static func whole(_ value: Double) -> String {
        let near = (value * 10).rounded() / 10
        return near == near.rounded() ? String(Int(near)) : String(format: "%.1f", near)
    }
}
