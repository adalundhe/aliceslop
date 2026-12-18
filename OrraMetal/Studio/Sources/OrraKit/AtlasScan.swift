import Foundation

/// Sources held in memory: each file's text by its path from the repository's root. The path says what
/// the file is, exactly as it does on disk, so a few strings are enough to make a small atlas.
public struct AtlasSources: Sendable {
    public var files: [String: String]

    public init(files: [String: String] = [:]) {
        self.files = files
    }
}

/// An atlas with how it was made: how many files were read, how many were taken from the cache, how
/// long it took and how large the cache is now.
public struct AtlasScanResult: Sendable {
    public let atlas: Atlas
    public let filesRead: Int
    public let filesReused: Int
    public let seconds: Double
    public let cacheBytes: Int
}

/// The facts of every file as they were last read, kept in one file so that a later start reads only
/// what changed. A file's facts are used again only while its path, size and modification time are the
/// same and the reader is the same; a cache that does not read back whole is ignored.
public struct AtlasCache: Sendable {
    public let path: String

    public init(path: String) {
        self.path = path
    }

    /// Where the cache is kept for a workspace: under Studio's own folder, which is not part of the tree.
    public static func standard(_ workspace: Workspace) -> AtlasCache {
        AtlasCache(path: workspace.studioHome + "/Atlas/facts.cache")
    }

    struct Entry: Sendable {
        let size: Int
        /// Nanoseconds since 1970, as the file system keeps them.
        let modified: Int
        let facts: AtlasFacts
    }

    func load(signature: String) -> [String: Entry] {
        guard let data = FileManager.default.contents(atPath: path) else { return [:] }
        var archive = AtlasUnarchive([UInt8](data))
        guard archive.string() == signature, !archive.failed else { return [:] }
        var out: [String: Entry] = [:]
        let entries = archive.list { archive -> (String, Entry) in
            let path = archive.string()
            let size = archive.int()
            let modified = archive.int()
            return (path, Entry(size: size, modified: modified, facts: AtlasFacts(from: &archive)))
        }
        guard !archive.failed, archive.atEnd else { return [:] }
        for (path, entry) in entries { out[path] = entry }
        return out
    }

    /// Writes the cache whole, beside its old self first, so a reader never sees half of it. Returns its size.
    @discardableResult
    func store(_ entries: [(path: String, entry: Entry)], signature: String) -> Int {
        var archive = AtlasArchive()
        archive.put(signature)
        archive.put(entries) { archive, item in
            archive.put(item.path)
            archive.put(item.entry.size)
            archive.put(item.entry.modified)
            item.entry.facts.write(to: &archive)
        }
        let folder = (path as NSString).deletingLastPathComponent
        do {
            try FileManager.default.createDirectory(atPath: folder, withIntermediateDirectories: true)
            try Data(archive.bytes).write(to: URL(fileURLWithPath: path), options: .atomic)
            return archive.bytes.count
        } catch {
            return 0
        }
    }
}

/// Makes the atlas. `build` is the plain function from texts to a value; `read` does the same from the
/// tree with a cache; `scan` runs `read` off the main thread.
public enum AtlasScan {
    /// The atlas of sources held in memory. Nothing is read from disk and nothing is kept.
    public static func build(_ sources: AtlasSources) -> Atlas {
        let index = sources.files[AtlasPlaces.index].flatMap { try? JSON.parse($0) }
        let hooks = hookNames(index)
        let manifest = manifestName(sources.files[AtlasPlaces.presetLibrary].map { Array($0.utf8) })
        let listed = listedTests(index)
        var inputs: [AtlasInput] = []
        for path in sources.files.keys.sorted() {
            guard let role = AtlasPlaces.role(of: path, manifestName: manifest), let text = sources.files[path] else { continue }
            if role == .test, !listed.contains(path) { continue }
            inputs.append(AtlasInput(path: path, facts: facts(of: Array(text.utf8), at: path, role, hooks: hooks)))
        }
        return AtlasBuilder.build(index: index, inputs: inputs, manifestName: manifest)
    }

    /// The atlas of a workspace, read from its tree. Files are read on every core at once; with a cache,
    /// only the ones that changed since it was written are read. This blocks until it is done, which can
    /// be seconds: call it from a background queue, or call `scan`.
    public static func read(_ workspace: Workspace, cache: AtlasCache? = nil) -> AtlasScanResult {
        let started = Date()
        let root = workspace.root.path
        let index = FileManager.default.contents(atPath: workspace.path(AtlasPlaces.index)).flatMap { try? JSON.parse($0) }
        let hooks = hookNames(index)
        let manifest = manifestName(FileManager.default.contents(atPath: workspace.path(AtlasPlaces.presetLibrary)).map { [UInt8]($0) })
        let listed = listedTests(index)
        let signature = "atlas \(AtlasReader.version) hooks \(hooks.joined(separator: ",")) manifest \(manifest)"

        struct Found {
            let path: String
            let role: AtlasPlaces.Role
            let size: Int
            let modified: Int
        }
        var found: [Found] = []
        for folder in [AtlasPlaces.engine, AtlasPlaces.game, AtlasPlaces.tests, AtlasPlaces.stage, AtlasPlaces.bench, AtlasPlaces.resources] {
            // The paths come relative to the folder, so a root reached through a link reads the same.
            guard let walker = FileManager.default.enumerator(atPath: root + "/" + folder) else { continue }
            while let relative = walker.nextObject() as? String {
                if (relative as NSString).lastPathComponent.hasPrefix(".") {
                    walker.skipDescendants()
                    continue
                }
                let path = folder + "/" + relative
                guard let role = AtlasPlaces.role(of: path, manifestName: manifest) else { continue }
                if role == .test, !listed.contains(path) { continue }
                var status = stat()
                guard stat(root + "/" + path, &status) == 0, status.st_mode & S_IFMT == S_IFREG else { continue }
                let modified = Int(status.st_mtimespec.tv_sec) * 1_000_000_000 + Int(status.st_mtimespec.tv_nsec)
                found.append(Found(path: path, role: role, size: Int(status.st_size), modified: modified))
            }
        }
        found.sort { $0.path < $1.path }

        let kept = cache?.load(signature: signature) ?? [:]
        let slots = Slots(count: found.count)
        var stale: [Int] = []
        var reused = 0
        for (at, file) in found.enumerated() {
            if let entry = kept[file.path], entry.size == file.size, entry.modified == file.modified {
                slots.set(at, entry.facts)
                reused += 1
            } else if file.role == .presetOverlay {
                // Only where a preset's own config file is matters, not what it holds.
                slots.set(at, AtlasFacts())
            } else {
                stale.append(at)
            }
        }
        let wanted = stale
        let files = found
        DispatchQueue.concurrentPerform(iterations: wanted.count) { number in
            let at = wanted[number]
            guard let data = FileManager.default.contents(atPath: root + "/" + files[at].path) else { return }
            slots.set(at, facts(of: [UInt8](data), at: files[at].path, files[at].role, hooks: hooks))
        }

        let finished = slots.all()
        var inputs: [AtlasInput] = []
        var entries: [(path: String, entry: AtlasCache.Entry)] = []
        for (at, file) in found.enumerated() {
            guard let facts = finished[at] else { continue }
            inputs.append(AtlasInput(path: file.path, facts: facts))
            if file.role != .presetOverlay { entries.append((file.path, AtlasCache.Entry(size: file.size, modified: file.modified, facts: facts))) }
        }
        let atlas = AtlasBuilder.build(index: index, inputs: inputs, manifestName: manifest)
        var cacheBytes = 0
        if let cache {
            // The cache is written again only when something in it would differ.
            let unchanged = stale.isEmpty && kept.count == entries.count
            cacheBytes = unchanged ? (FileManager.default.contents(atPath: cache.path)?.count ?? 0) : cache.store(entries, signature: signature)
        }
        return AtlasScanResult(atlas: atlas, filesRead: stale.count, filesReused: reused, seconds: Date().timeIntervalSince(started), cacheBytes: cacheBytes)
    }

    /// The atlas of a workspace, made on a background queue with the workspace's own cache.
    public static func scan(_ workspace: Workspace) async -> AtlasScanResult {
        await withCheckedContinuation { continuation in
            DispatchQueue.global(qos: .userInitiated).async {
                continuation.resume(returning: read(workspace, cache: AtlasCache.standard(workspace)))
            }
        }
    }

    /// One file's facts, by the reader its place calls for.
    static func facts(of bytes: [UInt8], at path: String, _ role: AtlasPlaces.Role, hooks: [String]) -> AtlasFacts {
        switch role {
        case .source: return AtlasReader.read(bytes, hooks: hooks)
        case .guide: return AtlasPages.guide(path: path, bytes: bytes)
        case .configFile: return AtlasPages.configFile(bytes: bytes)
        case .presetManifest: return AtlasPages.presetManifest(bytes: bytes)
        case .presetCatalog: return AtlasPages.presetCatalog(bytes: bytes)
        case .presetOverlay: return AtlasFacts()
        case .test: return AtlasPages.test(bytes: bytes)
        }
    }

    /// The systems the index names as hooks, which the reader watches for.
    static func hookNames(_ index: JSON?) -> [String] {
        var names = Set<String>()
        for entry in index?["subsystems"].arrayValue ?? [] {
            for hook in entry["hooks"].arrayValue ?? [] {
                if let name = hook.stringValue { names.insert(name) }
            }
        }
        return names.sorted()
    }

    /// The tests the index lists, as paths. Only those are read.
    static func listedTests(_ index: JSON?) -> Set<String> {
        var paths = Set<String>()
        for entry in index?["subsystems"].arrayValue ?? [] {
            for test in entry["tests"].arrayValue ?? [] {
                if let name = test.stringValue { paths.insert(AtlasPlaces.tests + "/" + name) }
            }
        }
        return paths
    }

    /// The name of the manifest in a preset's folder, as the preset library's own config file gives it.
    static func manifestName(_ library: [UInt8]?) -> String {
        guard let library, let document = try? JSON.parse(library), let name = document[AtlasPlaces.manifestKey].stringValue, !name.isEmpty else {
            return AtlasPlaces.manifestName
        }
        return name
    }

    /// Where each file's facts are put as the cores finish them.
    private final class Slots: @unchecked Sendable {
        private let lock = NSLock()
        private var items: [AtlasFacts?]

        init(count: Int) {
            items = Array(repeating: nil, count: count)
        }

        func set(_ index: Int, _ facts: AtlasFacts) {
            lock.lock()
            items[index] = facts
            lock.unlock()
        }

        func all() -> [AtlasFacts?] {
            lock.lock()
            defer { lock.unlock() }
            return items
        }
    }
}
