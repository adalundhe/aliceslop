import Foundation

/// Reads the loaders, the guides and the config files of the tree and keeps what it read. Each file is read
/// once and again only when its size or its date has changed, across launches as well: the readings are kept
/// in a file beside Studio's other records. What is joined from them is made anew whenever any of them changed.
public final class ConfigLibrary: @unchecked Sendable {
    /// What tells one state of a file from another.
    struct Stamp: Codable, Equatable {
        var size: Int
        var date: Double
        /// A file that is not there. A reading that looked for one is out of date once there is.
        static let absent = Stamp(size: -1, date: 0)
    }

    /// A reading with the state of every file that went into it.
    private struct Kept<Reading: Codable>: Codable {
        var from: [String: Stamp]
        var reading: Reading
    }

    /// What a source file says of settings: the loaders in it, and the settings it reads.
    private struct Source: Codable {
        var loaders = ConfigLoaderReading()
        var uses = ConfigUses()
    }

    private struct Memory: Codable {
        /// The program that did the reading. Another build may read the same text differently.
        var program = ""
        /// The state of the header that declares the config reader, which every loader is read by.
        var forms = Stamp.absent
        var sources: [String: Kept<Source>] = [:]
        var guides: [String: Kept<GuideKeyReading>] = [:]
    }

    private let workspace: Workspace
    private let cache: String
    private let lock = NSLock()
    private var memory: Memory?
    private var configs: [String: (stamp: Stamp, holds: JSON)] = [:]
    private var seen: [String: Stamp] = [:]
    private var known: ConfigKnowledge?
    /// How many files the last look had to read, for a test to see.
    private(set) var filesRead = 0

    /// `cache` names the file the readings are kept in. Two programs that use one tree, the app and the panels
    /// inside the game, each keep their own.
    public init(workspace: Workspace, cache: String? = nil) {
        self.workspace = workspace
        self.cache = cache ?? workspace.studioHome + "/config-readings-" + (ConfigLibrary.image as NSString).lastPathComponent + ".plist"
    }

    /// Everything known of the settings as the files are now. Looks at every file's date and reads those that
    /// changed, so it must not be called on the main thread.
    public func current() -> ConfigKnowledge {
        lock.lock()
        defer { lock.unlock() }
        let now = look()
        if let known, now == seen { return known }
        filesRead = 0
        var memory = memory ?? ConfigLibrary.load(cache, program: ConfigLibrary.program)
        let wasEmpty = memory.sources.isEmpty
        let forms = now[ConfigReaderForms.home] ?? .absent
        if memory.forms != forms { (memory.forms, memory.sources) = (forms, [:]) }

        let sources = now.keys.filter { ConfigLibrary.isSource($0) }.sorted()
        let staleSources = sources.filter { path in !(memory.sources[path].map { current($0.from, now) } ?? false) }
        if !staleSources.isEmpty, let declaration = text(ConfigReaderForms.home) {
            let reader = ConfigReaderForms(declaration: declaration)
            for (path, kept) in readAll(staleSources, { self.source($0, reader, now) }) { memory.sources[path] = kept }
        }
        let guides = now.keys.filter { $0.hasSuffix(".md") }.sorted()
        let staleGuides = guides.filter { path in !(memory.guides[path].map { current($0.from, now) } ?? false) }
        for (path, kept) in readAll(staleGuides, { path in
            let text = self.text(path) ?? ""
            return Kept(from: [path: now[path] ?? .absent], reading: GuideKeys.read(text, title: GuideCatalog.guide(path: path, text: text).title))
        }) { memory.guides[path] = kept }

        let gone = memory.sources.keys.filter { now[$0] == nil } + memory.guides.keys.filter { now[$0] == nil }
        for path in gone {
            memory.sources[path] = nil
            memory.guides[path] = nil
        }
        for path in now.keys where path.hasSuffix("_config.json") && configs[path]?.stamp != now[path] {
            filesRead += 1
            configs[path] = (now[path]!, FileManager.default.contents(atPath: workspace.path(path)).flatMap { try? JSON.parse($0) } ?? .null)
        }
        for path in configs.keys where now[path] == nil { configs[path] = nil }

        if !staleSources.isEmpty || !staleGuides.isEmpty || !gone.isEmpty || wasEmpty { ConfigLibrary.save(memory, to: cache) }
        let joined = ConfigKnowledge(
            headers: memory.sources.mapValues(\.reading.loaders).filter { !$0.value.isEmpty }, uses: memory.sources.mapValues(\.reading.uses), guides: memory.guides.mapValues(\.reading),
            configs: configs.mapValues(\.holds), edition: (known?.edition ?? 0) + 1)
        self.memory = memory
        seen = now
        known = joined
        return joined
    }

    private func current(_ from: [String: Stamp], _ now: [String: Stamp]) -> Bool {
        from.allSatisfy { (now[$0.key] ?? .absent) == $0.value }
    }

    // MARK: Files

    private static let sourceKinds: Set<String> = ["hpp", "h", "inl", "mm", "cpp"]

    private static func isSource(_ path: String) -> Bool { sourceKinds.contains((path as NSString).pathExtension) }

    /// The state of every file that says anything of a setting: the sources and the config files of both
    /// layers, and the guides.
    private func look() -> [String: Stamp] {
        var out: [String: Stamp] = [:]
        let wanted: Set<URLResourceKey> = [.isDirectoryKey, .fileSizeKey, .contentModificationDateKey]
        for layer in ["Engine", "Game"] {
            let base = URL(fileURLWithPath: workspace.path("OrraMetal/" + layer), isDirectory: true).resolvingSymlinksInPath()
            // Each path is asked for from this folder down. The way to the folder may be spelled differently in what
            // is found than it was asked for, with /private before /var.
            guard let walker = FileManager.default.enumerator(at: base, includingPropertiesForKeys: Array(wanted), options: [.skipsHiddenFiles, .producesRelativePathURLs]) else { continue }
            for case let file as URL in walker {
                guard let about = try? file.resourceValues(forKeys: wanted) else { continue }
                let parts = file.relativePath.split(separator: "/")
                if about.isDirectory == true {
                    // Presets and what is generated hold values and no meanings.
                    if parts.count == 1, parts.first == "Presets" { walker.skipDescendants() }
                    if parts.last == "Generated" { walker.skipDescendants() }
                    continue
                }
                let path = "OrraMetal/\(layer)/" + parts.joined(separator: "/")
                guard ConfigLibrary.isSource(path) || (path.hasSuffix("_config.json") && parts.first == "Config") || (path.hasSuffix(".md") && path.hasPrefix(GuideCatalog.root + "/")) else { continue }
                out[path] = Stamp(size: about.fileSize ?? 0, date: about.contentModificationDate?.timeIntervalSince1970 ?? 0)
            }
        }
        return out
    }

    private func text(_ path: String) -> String? {
        FileManager.default.contents(atPath: workspace.path(path)).map { String(decoding: $0, as: UTF8.self) }
    }

    private func source(_ path: String, _ forms: ConfigReaderForms, _ now: [String: Stamp]) -> Kept<Source> {
        var kept = Kept(from: [path: now[path] ?? .absent], reading: Source())
        guard let bytes = FileManager.default.contents(atPath: workspace.path(path)), ConfigUses.concerns(bytes) || ConfigLoaders.concerns(bytes, forms: forms) else { return kept }
        let own = String(decoding: bytes, as: UTF8.self)
        kept.reading.uses = ConfigUses.read(own, forms: forms)
        guard ConfigLoaders.concerns(bytes, forms: forms) else { return kept }
        kept.reading.loaders = ConfigLoaders.read(at: path, forms: forms) { asked in
            kept.from[asked] = now[asked] ?? .absent
            return asked == path ? own : now[asked] == nil ? nil : self.text(asked)
        }
        return kept
    }

    /// Reads files side by side.
    private func readAll<Reading>(_ paths: [String], _ read: @escaping (String) -> Kept<Reading>) -> [(String, Kept<Reading>)] {
        filesRead += paths.count
        let results = Results<Kept<Reading>>(count: paths.count)
        DispatchQueue.concurrentPerform(iterations: paths.count) { results.set($0, read(paths[$0])) }
        return zip(paths, results.all()).compactMap { path, kept in kept.map { (path, $0) } }
    }

    private final class Results<Item>: @unchecked Sendable {
        private let lock = NSLock()
        private var items: [Item?]
        init(count: Int) { items = Array(repeating: nil, count: count) }
        func set(_ at: Int, _ item: Item) {
            lock.lock()
            items[at] = item
            lock.unlock()
        }
        func all() -> [Item?] { items }
    }

    // MARK: Keeping

    private static func load(_ file: String, program: String) -> Memory {
        guard let data = FileManager.default.contents(atPath: file), let kept = try? PropertyListDecoder().decode(Memory.self, from: data), kept.program == program else {
            return Memory(program: program)
        }
        return kept
    }

    private static func save(_ memory: Memory, to file: String) {
        let encoder = PropertyListEncoder()
        encoder.outputFormat = .binary
        guard let data = try? encoder.encode(memory) else { return }
        try? FileManager.default.createDirectory(atPath: (file as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
        try? data.write(to: URL(fileURLWithPath: file), options: .atomic)
    }

    /// The file this code was loaded from: the app, or the library inside the game.
    private static let image: String = {
        var about = Dl_info()
        guard dladdr(#dsohandle, &about) != 0, let name = about.dli_fname else { return "studio" }
        return String(cString: name)
    }()

    /// The state of that file. A new build of Studio may read better than the last, so it does not take over
    /// what the last one read.
    private static let program: String = {
        let about = try? FileManager.default.attributesOfItem(atPath: image)
        return "\((about?[.size] as? Int) ?? 0) \(((about?[.modificationDate] as? Date) ?? .distantPast).timeIntervalSince1970)"
    }()
}
