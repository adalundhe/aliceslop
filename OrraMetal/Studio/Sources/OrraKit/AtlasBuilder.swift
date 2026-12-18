import Foundation

/// The fixed places the atlas reads, and what a file in each of them is.
enum AtlasPlaces {
    static let engine = "OrraMetal/Engine"
    static let index = engine + "/engine_index.json"
    static let guides = GuideCatalog.root
    static let engineConfig = engine + "/Config"
    static let presets = engine + "/Presets"
    static let game = "OrraMetal/Game"
    static let gameConfig = game + "/Config"
    static let tests = "OrraMetal/tests"
    static let stage = "OrraMetal/Studio/Stage"
    static let bench = "OrraMetal/Studio/Bench"
    static let resources = "OrraMetal/Resources/Generated"
    /// Quoted includes are written from here.
    static let includeRoot = "OrraMetal"
    /// The config file that names the manifest a preset folder holds, and the name it has when that file says nothing.
    static let presetLibrary = engineConfig + "/Core/preset_library_config.json"
    static let manifestKey = "manifest_filename"
    static let manifestName = "preset_manifest.json"
    static let catalogSuffix = ".preset_catalog.json"
    static let configSuffix = "_config.json"
    /// A folder whose name holds this word holds the opt-in variants of its domain.
    static let variantWord = "Frontier"
    /// What a lab of the bench derives from, as the bench's own header declares it. A header in the bench's folder
    /// that declares no lab is what the bench is written with, and runs nothing.
    static let labBase = "Lab"
    static let sourceExtensions: Set<String> = ["hpp", "h", "inl", "mm", "cpp"]

    enum Role: Equatable {
        /// C++ the reader reads, and the kind of node that speaks for the file when no subsystem does.
        case source(AtlasKind)
        case guide, configFile, presetManifest, presetCatalog, presetOverlay, test
    }

    /// What a file is, from where it is. Nil for a file the atlas does not read.
    static func role(of path: String, manifestName: String = AtlasPlaces.manifestName) -> Role? {
        let name = (path as NSString).lastPathComponent
        let isSource = sourceExtensions.contains((name as NSString).pathExtension)
        func inside(_ folder: String) -> Bool { path.hasPrefix(folder + "/") }
        func directlyInside(_ folder: String) -> Bool { inside(folder) && !path.dropFirst(folder.count + 1).contains("/") }
        if inside(guides) { return name.hasSuffix(".md") ? .guide : nil }
        if inside(presets) {
            if name == manifestName { return .presetManifest }
            if name.hasSuffix(catalogSuffix) { return .presetCatalog }
            return name.hasSuffix(configSuffix) ? .presetOverlay : nil
        }
        if inside(engineConfig) || inside(gameConfig) { return name.hasSuffix(configSuffix) ? .configFile : nil }
        if inside(tests) { return isSource ? .test : nil }
        // A stage system or a bench lab is a header in the folder itself; what is under it is the host's own.
        if inside(stage) { return isSource && directlyInside(stage) && !name.hasSuffix(".cpp") ? .source(.stageSystem) : nil }
        if inside(bench) { return isSource && directlyInside(bench) && !name.hasSuffix(".cpp") ? .source(.benchLab) : nil }
        if inside(resources) { return isSource ? .source(.resourceTable) : nil }
        if inside(game) { return isSource ? .source(.gameFile) : nil }
        if inside(engine) { return isSource ? .source(.engineFile) : nil }
        return nil
    }
}

/// One file's facts with where the file is.
struct AtlasInput: Sendable {
    let path: String
    let facts: AtlasFacts
}

/// Makes the atlas from the index and the facts of every file: gives each declaration its qualified
/// name, ties written names to declarations, decides what each declaration is, and draws the edges.
enum AtlasBuilder {
    static func build(index: JSON?, inputs: [AtlasInput], manifestName: String = AtlasPlaces.manifestName) -> Atlas {
        var work = AtlasAssembly(index: index, inputs: inputs.sorted { $0.path < $1.path }, manifestName: manifestName)
        return work.run()
    }
}

/// The working state of one build.
struct AtlasAssembly {
    struct Subsystem {
        let id: String
        let stem: String
        let domain: String
        let header: String
        let shared: String
        let config: String
        let hooks: [String]
        let tests: [String]
        let attributes: [String: String]
        var nodeID: String { Atlas.id(.subsystem, id) }
    }

    /// A declaration: which input, which of its declarations.
    struct Place {
        let input: Int
        let declaration: Int
    }

    let index: JSON?
    let inputs: [AtlasInput]
    let manifestName: String

    var subsystems: [Subsystem] = []
    var roles: [AtlasPlaces.Role?] = []
    var inputAt: [String: Int] = [:]
    /// The node that speaks for each source file.
    var owner: [String: String] = [:]
    /// For a file that is included inside a namespace or a type: that namespace and type.
    var fragment: [String: String] = [:]
    var types: [String: [Place]] = [:]
    var bySimpleName: [String: [String]] = [:]
    var typeAliases: [String: (target: String, namespace: String)] = [:]
    var namespaceAliases: [String: String] = [:]
    var resolved: [String: String] = [:]
    var kinds: [String: AtlasKind] = [:]
    /// The method that hands each port of a hooked system out, by the port's type.
    var accessorOf: [String: String] = [:]
    var nodes: [AtlasNode] = []
    var nodeOf: [String: String] = [:]
    var edges: [AtlasEdge] = []
    var edgeIDs = Set<String>()
    var problems: [String] = []
    var unitWords = Set<String>()
    /// For a one-letter unit, the words that also stand before a longer unit of the same quantity.
    var measuredWords: [String: Set<String>] = [:]
    /// The names of the types defined directly inside each type.
    var nestedNames: [String: Set<String>] = [:]
    /// The source files that share each path without its extension.
    var filesByStem: [String: [String]] = [:]
    /// The last names of the aliases that stand for an instance of a resource.
    var instanceAliases = Set<String>()

    init(index: JSON?, inputs: [AtlasInput], manifestName: String) {
        self.index = index
        self.inputs = inputs
        self.manifestName = manifestName
    }

    mutating func run() -> Atlas {
        roles = inputs.map { AtlasPlaces.role(of: $0.path, manifestName: manifestName) }
        for (at, input) in inputs.enumerated() { inputAt[input.path] = at }
        readIndex()
        nameOwners()
        nameFragments()
        nameTypes()
        learnUnits()
        classify()
        makeDeclarationNodes()
        tellNamesApart()
        makeFileNodes()
        drawIncludes()
        drawForms()
        drawHooks()
        drawConfig()
        drawPresets()
        drawGuides()
        drawTests()
        var unread: [AtlasUnread] = []
        var files: [AtlasFileReport] = []
        for (at, input) in inputs.enumerated() {
            for item in input.facts.unread { unread.append(AtlasUnread(path: input.path, line: item.line, what: item.what, text: item.text)) }
            if isSource(at) || !input.facts.unread.isEmpty {
                files.append(AtlasFileReport(path: input.path, declarations: input.facts.read, unread: input.facts.unread.count))
            }
        }
        return Atlas(nodes: nodes, edges: edges, unread: unread, files: files, problems: problems)
    }

    // MARK: Small helpers

    func isSource(_ at: Int) -> Bool {
        if case .source = roles[at] { return true }
        return false
    }

    mutating func add(_ relation: AtlasRelation, _ from: String, _ to: String, _ path: String, _ line: Int, _ detail: String = "") {
        guard from != to else { return }
        let edge = AtlasEdge(relation: relation, from: from, to: to, evidence: AtlasPlace(path: path, line: max(line, 1)), detail: detail)
        if edgeIDs.insert(edge.id).inserted { edges.append(edge) }
    }

    static func stem(_ path: String) -> String { ((path as NSString).lastPathComponent as NSString).deletingPathExtension }

    static func join(_ parts: String...) -> String { parts.filter { !$0.isEmpty }.joined(separator: "::") }

    /// The qualified name a declaration of a file has.
    func qualifiedName(_ declaration: AtlasFacts.Declaration, in path: String) -> String {
        AtlasAssembly.join(fragment[path] ?? "", declaration.namespace, declaration.outer, declaration.name)
    }

    /// The namespace names written in a file stand in, with the fragment's own in front.
    func scope(_ path: String, _ namespace: String, _ outer: String = "") -> String {
        AtlasAssembly.join(fragment[path] ?? "", namespace, outer)
    }

    // MARK: The index

    mutating func readIndex() {
        guard let entries = index?["subsystems"].arrayValue else {
            problems.append("\(AtlasPlaces.index) is missing or has no subsystems: run Tools/orra index")
            return
        }
        for entry in entries {
            guard let id = entry["id"].stringValue, !id.isEmpty else { continue }
            let header = entry["hpp"].stringValue ?? "\(AtlasPlaces.engine)/\(id).hpp"
            var attributes: [String: String] = [Atlas.Attribute.header: header]
            let domain = entry["domain"].stringValue ?? ""
            attributes[Atlas.Attribute.domain] = domain
            attributes[Atlas.Attribute.variant] = SystemsCatalog.variantFolder(in: (id as NSString).deletingLastPathComponent)
            for (name, key) in [(Atlas.Attribute.shared, "h"), (Atlas.Attribute.metal, "metal"), (Atlas.Attribute.config, "config")] {
                if let value = entry[key].stringValue { attributes[name] = value }
            }
            for (name, key) in [(Atlas.Attribute.namespaces, "namespaces"), (Atlas.Attribute.frameworks, "frameworks"), (Atlas.Attribute.hooks, "hooks")] {
                let values = (entry[key].arrayValue ?? []).compactMap(\.stringValue)
                if !values.isEmpty { attributes[name] = values.joined(separator: ", ") }
            }
            subsystems.append(Subsystem(
                id: id, stem: AtlasAssembly.stem(id), domain: domain, header: header, shared: entry["h"].stringValue ?? "",
                config: entry["config"].stringValue ?? "",
                hooks: (entry["hooks"].arrayValue ?? []).compactMap(\.stringValue),
                tests: (entry["tests"].arrayValue ?? []).compactMap(\.stringValue), attributes: attributes))
        }
    }

    // MARK: What each declaration is

    /// Decides what each declaration is, from what the sources show first and from its name second.
    /// A message has `Reply`, `Error` and `Services`, as aliases or as types defined inside it. A component
    /// declares `Traits` or `Handles`, answers a message with `receive`, is listed in a message's `Receivers`,
    /// is attached or registered, or is named `...Component`. A trait is listed in a `TraitsList`, or is an empty struct named
    /// `...Trait`. An event is named `...Event`, declares `kRingCapacity`, or is written in an event form.
    /// A config declares `fromConfig`, is loaded with `loadEngine`, or is named `...Config`. A description
    /// is the data of a `Resource` or an `Instance`, or is named `...Desc`. Where several hold, the first
    /// in that order decides, except that being a resource's data comes before being a config.
    mutating func classify() {
        var evidence: [String: Set<AtlasKind>] = [:]
        var named: [String: AtlasKind] = [:]
        var isData = Set<String>()
        let nested = nestedNames
        func isMessage(_ declaration: AtlasFacts.Declaration, _ name: String) -> Bool {
            let names = Set(declaration.aliases.map(\.name)).union(nested[name] ?? [])
            return names.isSuperset(of: ["Reply", "Error", "Services"]) && (!declaration.isTemplate || names.contains("Receivers"))
        }
        for (at, input) in inputs.enumerated() where isSource(at) {
            for declaration in input.facts.declarations where declaration.keyword != "enum" && declaration.isPublic {
                let name = qualifiedName(declaration, in: input.path)
                if isMessage(declaration, name) { evidence[name, default: []].insert(.message) }
                guard !declaration.isTemplate else { continue }
                let fields = declaration.members.filter { !$0.isConstant }
                if declaration.aliases.contains(where: { $0.name == "Traits" && $0.type.contains("TraitsList") })
                    || declaration.aliases.contains(where: { $0.name == "Handles" && $0.type.contains("Messages") })
                {
                    evidence[name, default: []].insert(.component)
                }
                if declaration.readsConfig { evidence[name, default: []].insert(.config) }
                if declaration.members.contains(where: { $0.name == "kRingCapacity" && $0.isConstant }) { evidence[name, default: []].insert(.event) }
                if declaration.name.hasSuffix("Config") { named[name] = .config }
                if declaration.name.hasSuffix("Event") { named[name] = .event }
                if declaration.name.hasSuffix("Component") { named[name] = .component }
                if declaration.name.hasSuffix("Trait"), fields.isEmpty { named[name] = .trait }
                if declaration.name.hasSuffix("Desc") || declaration.name.hasSuffix("Description") || declaration.name.hasSuffix("Descriptor") {
                    named[name] = .description
                }
            }
        }
        // What the forms show. A message is only ever what declares itself one, so the forms add components and traits.
        var messages = Set(evidence.filter { $0.value.contains(.message) }.keys)
        for (at, input) in inputs.enumerated() where isSource(at) {
            for declaration in input.facts.declarations {
                let inside = scope(input.path, declaration.namespace, AtlasAssembly.join(declaration.outer, declaration.name))
                let name = qualifiedName(declaration, in: input.path)
                for alias in declaration.aliases where alias.name == "Receivers" && messages.contains(name) {
                    for written in AtlasAssembly.arguments(of: "Components", in: alias.type) ?? [] {
                        if let component = resolve(written, in: inside) { evidence[component, default: []].insert(.component) }
                    }
                }
                for alias in declaration.aliases where alias.name == "Traits" {
                    for written in AtlasAssembly.arguments(of: "TraitsList", in: alias.type) ?? [] {
                        if let trait = resolve(written, in: inside) { evidence[trait, default: []].insert(.trait) }
                    }
                }
                for receive in declaration.receives {
                    if let message = resolve(receive.type, in: inside), messages.contains(message) { evidence[name, default: []].insert(.component) }
                }
                for field in declaration.members {
                    if let data = resourceData(of: field.type, in: inside) { isData.insert(data) }
                }
            }
            for use in input.facts.uses {
                let inside = scope(input.path, use.namespace, use.outer)
                for (number, written) in use.arguments.enumerated() {
                    guard let role = AtlasForms.role(of: use.form, argument: number), !use.form.hasSuffix("()"), let name = resolve(written, in: inside)
                    else { continue }
                    switch role {
                    case .eventOut, .eventIn, .eventNamed: evidence[name, default: []].insert(.event)
                    case .trait: evidence[name, default: []].insert(.trait)
                    case .component: evidence[name, default: []].insert(.component)
                    case .config: evidence[name, default: []].insert(.config)
                    case .data: isData.insert(name)
                    case .message: break
                    }
                }
            }
        }
        messages = messages.filter { types[$0] != nil }
        let order: [AtlasKind] = [.message, .component, .trait, .event]
        for name in Set(evidence.keys).union(named.keys).union(isData) {
            guard let place = types[name]?.first else { continue }
            let declaration = inputs[place.input].facts.declarations[place.declaration]
            guard declaration.keyword != "enum", !declaration.isTemplate || messages.contains(name) else { continue }
            let shown = evidence[name] ?? []
            if let kind = order.first(where: { shown.contains($0) }) {
                kinds[name] = kind
            } else if isData.contains(name) {
                kinds[name] = .description
            } else if shown.contains(.config) {
                kinds[name] = .config
            } else if let kind = named[name] {
                kinds[name] = kind
            }
        }
        // A port is a class the hooked system hands out by a reference that can be written through, from
        // a method without parameters, and that the hooked system's own header declares.
        for hook in Set(subsystems.flatMap(\.hooks)) {
            for accessor in hookAccessors(hook) {
                kinds[accessor.port] = .fieldPort
                accessorOf[accessor.port] = accessor.name
            }
        }
    }

    /// The accessors of the class a hook names, with the ports they hand out.
    mutating func hookAccessors(_ hook: String) -> [(name: String, port: String)] {
        guard let subsystem = subsystems.first(where: { $0.stem == hook }), let at = inputAt[subsystem.header],
            let declaration = inputs[at].facts.declarations.first(where: { $0.name == hook && $0.outer.isEmpty })
        else { return [] }
        let inside = scope(subsystem.header, declaration.namespace, declaration.name)
        var out: [(String, String)] = []
        for accessor in declaration.accessors {
            if let port = resolve(accessor.type, in: inside), types[port]?.contains(where: { $0.input == at }) == true {
                out.append((accessor.name, port))
            }
        }
        return out
    }

    // MARK: Nodes

    /// A field as the atlas shows it. The unit is the one its name ends with, or else the one its comment gives.
    func member(_ field: AtlasFacts.Member, isCase: Bool) -> AtlasMember {
        let named = isCase ? "" : unit(of: field.name)
        return AtlasMember(
            name: field.name, type: field.type, defaultValue: field.value, unit: named.isEmpty && !isCase ? unit(inComment: field.comment) : named,
            comment: field.comment, line: field.line, isConstant: field.isConstant, key: field.key, range: field.range)
    }

    func members(of declaration: AtlasFacts.Declaration) -> [AtlasMember] {
        declaration.members.map { member($0, isCase: declaration.keyword == "enum") }
    }

    /// The keys a config reads that are not one of its own fields, so that the whole file can be shown from
    /// one node. A field of a struct it holds is named by its path ("hitstop.maxDurationSec") and has that
    /// field's type, default, unit and comment. A key read into something else is named as the source does,
    /// or by the key itself, and has only its bounds. The line is where the key is read.
    mutating func heldKeys(of declaration: AtlasFacts.Declaration, in path: String) -> [AtlasMember] {
        var out: [AtlasMember] = []
        var seen = Set<String>()
        for key in declaration.looseKeys where !key.key.isEmpty {
            let name = key.name.isEmpty ? key.key : key.name
            guard seen.insert(name + "|" + key.key).inserted else { continue }
            var holder = declaration
            var holderPath = path
            var found: AtlasFacts.Member?
            let pieces = key.name.components(separatedBy: ".")
            for (number, piece) in pieces.enumerated() {
                guard let field = holder.members.first(where: { $0.name == piece }) else { break }
                if number == pieces.count - 1 {
                    found = field
                    break
                }
                let inside = scope(holderPath, holder.namespace, AtlasAssembly.join(holder.outer, holder.name))
                guard let type = resolve(field.type, in: inside), let place = types[type]?.first else { break }
                holder = inputs[place.input].facts.declarations[place.declaration]
                holderPath = inputs[place.input].path
            }
            let shown = found.map { member($0, isCase: false) }
            out.append(AtlasMember(
                name: name, type: shown?.type ?? "", defaultValue: shown?.defaultValue ?? "", unit: shown?.unit ?? unit(of: name),
                comment: shown?.comment ?? "", line: key.line, key: key.key, range: key.range))
        }
        return out
    }

    /// Makes the node of a declared type, and returns its id.
    @discardableResult
    mutating func makeNode(_ name: String, _ kind: AtlasKind) -> String? {
        if let known = nodeOf[name] { return known }
        guard let place = types[name]?.first else { return nil }
        let input = inputs[place.input]
        let declaration = input.facts.declarations[place.declaration]
        var attributes = [Atlas.Attribute.keyword: declaration.keyword]
        if let owner = owner[input.path] { attributes[Atlas.Attribute.owner] = owner }
        if kind == .message {
            for (attribute, alias) in [(Atlas.Attribute.reply, "Reply"), (Atlas.Attribute.error, "Error"), (Atlas.Attribute.services, "Services")] {
                attributes[attribute] = declaration.aliases.first(where: { $0.name == alias })?.type ?? (nestedNames[name]?.contains(alias) == true ? alias : nil)
            }
            if declaration.aliases.contains(where: { $0.name == "Receivers" }) { attributes[Atlas.Attribute.closed] = "true" }
        }
        if kind == .fieldPort { attributes[Atlas.Attribute.accessor] = accessorOf[name] }
        if kind == .event, let ring = declaration.members.first(where: { $0.name == "kRingCapacity" })?.value { attributes[Atlas.Attribute.ring] = ring }
        let id = Atlas.id(kind, name)
        nodes.append(AtlasNode(
            id: id, kind: kind, name: declaration.name, qualifiedName: name, summary: AtlasReader.firstSentence(declaration.comment),
            place: AtlasPlace(path: input.path, line: declaration.line),
            members: members(of: declaration) + (kind == .config ? heldKeys(of: declaration, in: input.path) : []), attributes: attributes))
        nodeOf[name] = id
        if let owner = owner[input.path] { add(.declares, owner, id, input.path, declaration.line) }
        return id
    }

    /// A node for everything that was classified, and then for every enum and struct a node's fields are
    /// typed with, and theirs in turn, so that a described struct can be shown whole.
    mutating func makeDeclarationNodes() {
        for name in kinds.keys.sorted() {
            if let kind = kinds[name] { makeNode(name, kind) }
        }
        var waiting = kinds.keys.sorted()
        var seen = Set(waiting)
        while let name = waiting.popLast() {
            guard let place = types[name]?.first, let from = nodeOf[name] else { continue }
            let input = inputs[place.input]
            let declaration = input.facts.declarations[place.declaration]
            let inside = scope(input.path, declaration.namespace, AtlasAssembly.join(declaration.outer, declaration.name))
            var written: [(type: String, line: Int, detail: String)] = declaration.members.filter { !$0.isConstant }.map { ($0.type, $0.line, $0.name) }
            if kinds[name] == .message {
                for part in ["Reply", "Error", "Services"] {
                    if let alias = declaration.aliases.first(where: { $0.name == part }) {
                        written.append((alias.type, alias.line, part))
                    } else if nestedNames[name]?.contains(part) == true {
                        written.append((part, declaration.line, part))
                    }
                }
            }
            for item in written {
                for typeName in AtlasAssembly.typeNames(in: item.type) {
                    guard let target = resolve(typeName, in: inside), target != name, let held = types[target]?.first else { continue }
                    let other = inputs[held.input].facts.declarations[held.declaration]
                    if nodeOf[target] == nil {
                        guard !other.isTemplate else { continue }
                        makeNode(target, other.keyword == "enum" ? .enumeration : .structure)
                        if seen.insert(target).inserted { waiting.append(target) }
                    }
                    if let to = nodeOf[target] { add(.holds, from, to, input.path, item.line, item.detail) }
                }
            }
        }
    }

    /// Gives declarations that share a name the shortest one that tells them apart: the hundred resources
    /// whose data is called `Data` become "Afterglow::Data", "Bird::Data" and so on. Ids do not change.
    mutating func tellNamesApart() {
        var sharing: [String: [Int]] = [:]
        for (at, node) in nodes.enumerated() { sharing[node.name, default: []].append(at) }
        for (_, group) in sharing where group.count > 1 {
            var length = 2
            var names: [Int: String] = [:]
            let pieces = group.map { nodes[$0].qualifiedName.components(separatedBy: "::") }
            let longest = pieces.map(\.count).max() ?? 1
            while length <= longest {
                names = Dictionary(uniqueKeysWithValues: zip(group, pieces).map { ($0, $1.suffix(length).joined(separator: "::")) })
                if Set(names.values).count == group.count { break }
                length += 1
            }
            for at in group {
                let node = nodes[at]
                nodes[at] = AtlasNode(
                    id: node.id, kind: node.kind, name: names[at] ?? node.name, qualifiedName: node.qualifiedName, summary: node.summary,
                    place: node.place, members: node.members, attributes: node.attributes)
            }
        }
    }

    /// The type names in a type as written that could be the engine's own: the ones that begin with a capital,
    /// each with the namespaces written before it.
    static func typeNames(in written: String) -> [String] {
        var out: [String] = []
        var current = ""
        func flush() {
            let pieces = current.components(separatedBy: "::").filter { !$0.isEmpty }
            if let last = pieces.last, last.first?.isUppercase == true { out.append(pieces.joined(separator: "::")) }
            current = ""
        }
        for character in written {
            if character.isLetter || character.isNumber || character == "_" || character == ":" {
                current.append(character)
            } else {
                flush()
            }
        }
        flush()
        return out
    }

    /// The declarations of a file that have no node of their own, as members of the node that speaks for the file.
    func otherTypes(in paths: [String]) -> [AtlasMember] {
        var out: [AtlasMember] = []
        for path in paths {
            guard let at = inputAt[path] else { continue }
            for declaration in inputs[at].facts.declarations where declaration.outer.isEmpty && declaration.isPublic {
                guard nodeOf[qualifiedName(declaration, in: path)] == nil else { continue }
                out.append(AtlasMember(
                    name: declaration.name, type: declaration.keyword, comment: AtlasReader.firstSentence(declaration.comment), line: declaration.line))
            }
        }
        return out
    }

    /// A node for every subsystem the index lists, in its order, and for every source file no subsystem speaks for.
    mutating func makeFileNodes() {
        var made: [AtlasNode] = []
        var indexed = Set<String>()
        for subsystem in subsystems {
            let files = filesByStem[(subsystem.header as NSString).deletingPathExtension] ?? []
            indexed.formUnion(files)
            if inputAt[subsystem.header] == nil { problems.append("The index lists \(subsystem.id) but \(subsystem.header) was not read") }
            let own = [subsystem.header, subsystem.shared].compactMap { inputAt[$0] }.map { inputs[$0].facts }
            // What the files say of themselves, or else what is said of the type named after the header.
            let summary = own.map(\.summary).first { !$0.isEmpty }
                ?? own.flatMap(\.declarations).filter { $0.outer.isEmpty && $0.name.hasPrefix(subsystem.stem) && !$0.name.hasSuffix("Config") }
                .map(\.comment).first { !$0.isEmpty } ?? ""
            made.append(AtlasNode(
                id: subsystem.nodeID, kind: .subsystem, name: subsystem.stem, qualifiedName: subsystem.id, summary: AtlasReader.firstSentence(summary),
                place: AtlasPlace(path: subsystem.header, line: 1), members: otherTypes(in: files), attributes: subsystem.attributes))
        }
        var unlisted = 0
        for (at, input) in inputs.enumerated() where !indexed.contains(input.path) {
            guard case .source(let kind) = roles[at] else { continue }
            if kind == .engineFile, input.path.hasSuffix(".hpp") { unlisted += 1 }
            made.append(AtlasNode(
                id: Atlas.id(kind, input.path), kind: kind, name: (input.path as NSString).lastPathComponent, qualifiedName: input.path,
                summary: AtlasReader.firstSentence(input.facts.summary), place: AtlasPlace(path: input.path, line: 1), members: otherTypes(in: [input.path])))
        }
        if unlisted > 0, !subsystems.isEmpty {
            problems.append("\(unlisted) engine headers are not in the index, so they are files and not subsystems: run Tools/orra index")
        }
        nodes = made + nodes.sorted { ($0.kind.rawValue, $0.qualifiedName) < ($1.kind.rawValue, $1.qualifiedName) }
    }
}
