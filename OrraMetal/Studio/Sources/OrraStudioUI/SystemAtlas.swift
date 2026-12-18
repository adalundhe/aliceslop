import Foundation
import Observation
import OrraKit

/// The engine's atlas as one Studio window holds it: read once, off the main thread, the first time the
/// systems editor asks for it. With it, what the engine's auditor says of the field bus's wires.
@MainActor
@Observable
final class AtlasShelf {
    /// The atlas, once it has been read.
    private(set) var atlas: Atlas?
    /// The audit, or why there is none, once the server has been asked.
    private(set) var audit: Result<WiringAudit, RemoteError>?
    private(set) var reading = false
    /// Counts the readings, so that what is worked out from one is worked out again from the next.
    private(set) var readings = 0
    @ObservationIgnored private var kept: (readings: Int, modules: Int, view: SystemAtlas)?

    func load(_ workspace: Workspace) {
        guard atlas == nil, !reading else { return }
        reading = true
        DispatchQueue.global(qos: .utility).async {
            let answer = WiringAudit.ask(workspace)
            DispatchQueue.main.async {
                self.audit = answer
                self.readings += 1
            }
        }
        Task {
            let result = await AtlasScan.scan(workspace)
            atlas = result.atlas
            readings += 1
            reading = false
        }
    }

    /// The atlas as the systems editor asks it, over the modules the catalogue holds. Made again only when
    /// either has been read again.
    func view(over modules: [SystemModule]) -> SystemAtlas {
        if let kept, kept.readings == readings, kept.modules == modules.count { return kept.view }
        let made = SystemAtlas(atlas: atlas, modules: modules, audit: audit)
        kept = (readings, modules.count, made)
        return made
    }
}

extension Studio {
    /// The atlas as the systems editor asks it. This is the one place that says which atlas answers.
    var systemAtlas: SystemAtlas { atlasShelf.view(over: systems.modules) }
}

/// What the systems editor asks of the engine's atlas. This one type stands between the two: every name of
/// the atlas that the editor depends on is used in this file and in no other, so a change of name there is a
/// change here. The editor's modules come from its own catalogue; the atlas adds what they declare and whom
/// they talk to, and nothing is scanned a second time. With no atlas every answer is empty, and none is made up.
struct SystemAtlas {
    let atlas: Atlas?
    /// The wires of the field bus the engine's auditor calls dead, and its words when it could not say.
    private let deadWires: [WiringAudit.DeadWire]
    private let unaudited: String
    /// The catalogue's modules by every file of theirs, which is how a node of the atlas finds its module.
    private let byFile: [String: SystemModule]
    /// And by their names, which is how the auditor speaks of them.
    private let byName: [String: SystemModule]
    /// The nodes that declare a type of each name, by the name without its namespaces. More than one can.
    private let declarers: [String: Set<String>]

    init(atlas: Atlas?, modules: [SystemModule], audit: Result<WiringAudit, RemoteError>? = nil) {
        self.atlas = atlas
        switch audit {
        case .success(let found): (deadWires, unaudited) = (found.deadWires, "")
        case .failure(let why): (deadWires, unaudited) = ([], why.message)
        case nil: (deadWires, unaudited) = ([], "")
        }
        byName = Dictionary(modules.map { ($0.name, $0) }, uniquingKeysWith: { first, _ in first })
        var byFile: [String: SystemModule] = [:]
        for module in modules {
            for file in module.files where byFile[file] == nil { byFile[file] = module }
        }
        self.byFile = byFile
        var declarers: [String: Set<String>] = [:]
        for node in atlas?.nodes ?? [] {
            if let owner = node.attributes[Atlas.Attribute.owner] {
                declarers[node.name, default: []].insert(owner)
            } else if [AtlasKind.subsystem, .engineFile, .gameFile, .stageSystem, .benchLab].contains(node.kind) {
                // The types of a file that are no nodes of their own are the members of the node for the file.
                for type in node.members { declarers[type.name, default: []].insert(node.id) }
            }
        }
        self.declarers = declarers
    }

    /// What the atlas could not read or found missing, in its own words. Empty when it read everything.
    var problems: [String] { atlas?.problems ?? [] }

    // MARK: Nodes and modules

    /// The nodes that stand for a module: the subsystem the engine index lists under its header, and any of
    /// its files the atlas holds as a file of the engine or of the game.
    private func containers(of module: SystemModule) -> [String] {
        guard let atlas else { return [] }
        var out: [String] = []
        let indexed = Atlas.id(.subsystem, (module.directory.isEmpty ? "" : module.directory + "/") + module.name)
        if let node = atlas.node(indexed), module.files.contains(node.attributes[Atlas.Attribute.header] ?? node.place.path) { out.append(indexed) }
        for file in module.files {
            for kind in [AtlasKind.engineFile, .gameFile] where atlas.node(Atlas.id(kind, file)) != nil { out.append(Atlas.id(kind, file)) }
        }
        return out
    }

    /// The catalogue's module for a node that holds declarations, when the catalogue has it.
    private func module(of node: AtlasNode) -> SystemModule? {
        byFile[node.attributes[Atlas.Attribute.header] ?? node.place.path] ?? byFile[node.place.path]
    }

    /// The module that declares a declaration.
    private func owner(of node: AtlasNode) -> SystemModule? {
        guard let atlas, let id = node.attributes[Atlas.Attribute.owner], let holder = atlas.node(id) else { return nil }
        return module(of: holder)
    }

    private static func page(_ module: SystemModule) -> ObjectRef { ObjectRef(.systems, "module", module.path, title: module.name) }

    /// A file's name without its folder and its ending, which is what a file that is not a module goes by.
    private static func stem(_ path: String) -> String { ((path as NSString).lastPathComponent as NSString).deletingPathExtension }

    /// What a node is called on a page: a module by its name, a file by its stem, a declaration by its own.
    private func title(of node: AtlasNode) -> String {
        if let module = module(of: node), !node.kind.isDeclaration { return module.name }
        switch node.kind {
        case .subsystem, .engineFile, .gameFile, .resourceTable, .stageSystem, .benchLab, .configFile, .test: return Self.stem(node.place.path.isEmpty ? node.name : node.place.path)
        default: return Self.bare(node.name)
        }
    }

    /// Where a node leads: a module's page, a guide, a test, or for a declaration its owner's page with the
    /// declaration picked out.
    private func ref(to node: AtlasNode) -> ObjectRef? {
        switch node.kind {
        case .subsystem, .engineFile, .gameFile:
            return module(of: node).map(Self.page)
        case .guide:
            return ObjectRef(.systems, "guide", node.place.path, title: node.name)
        case .test:
            let name = Self.stem(node.place.path.isEmpty ? node.name : node.place.path)
            return ObjectRef(.runs, "test", name, title: name)
        case .configFile:
            return byFile.values.first { $0.config == node.place.path }.map(Self.page)
        case .resourceTable, .stageSystem, .benchLab, .presets:
            return nil
        case .config, .description, .component, .trait, .message, .event, .fieldPort, .enumeration, .structure:
            return owner(of: node).map { SystemDetail.declaration(node.id).ref(on: Self.page($0), title: node.name) }
        }
    }

    // MARK: Anatomy

    /// The cards of a page about these modules. A page of several modules names the systems it uses and is
    /// used by a domain at a time, with how many of each; one module's page names them one by one.
    func anatomy(of modules: [SystemModule]) -> SystemAnatomy {
        let own = modules.flatMap(containers)
        guard let atlas, !own.isEmpty else { return .none }
        let mine = Set(own)
        let declared = Self.once(own.flatMap { atlas.declared(by: $0).flatMap(\.nodes) })
        func of(_ kind: AtlasKind) -> [AtlasNode] { declared.filter { $0.kind == kind } }
        func ends(_ relation: AtlasRelation) -> [AtlasNode] { Self.once(own.flatMap { atlas.edges(from: $0, relation) }.compactMap { atlas.node($0.to) }) }
        func outside(_ parties: [AtlasParty]) -> Int { Set(parties.map(\.node.id)).subtracting(mine).count }
        var out = SystemAnatomy()

        let components = of(.component)
        out.rows[.components] = rows(components) { node in
            let traits = atlas.edges(from: node.id, .hasTrait).compactMap { atlas.node($0.to).map { Self.bare($0.name) } }
            return (Self.fields(node), nil, false, traits.isEmpty ? "" : "Traits: " + traits.joined(separator: ", "))
        }
        out.rows[.traits] = rows(of(.trait)) { node in
            let carriers = atlas.edges(to: node.id, .hasTrait).count
            return (Self.counted(carriers, "component"), nil, carriers == 0, "")
        }
        out.rows[.data] = rows(of(.description)) { node in (Self.fields(node), nil, false, "") }

        let received = components.flatMap { atlas.edges(from: $0.id, .answers) }.compactMap { atlas.node($0.to) }
        out.rows[.messages] = rows(Self.once(received + of(.message))) { node in
            let receivers = atlas.consumers(of: node.id).count
            return (Self.counted(receivers, "receiver"), nil, receivers == 0, receivers == 0 ? "No component in the sources receives it." : "")
        }

        let emitted = ends(.emits), consumed = ends(.drains)
        let puts = Set(emitted.map(\.id)), takes = Set(consumed.map(\.id))
        out.rows[.events] = rows(Self.once(emitted + consumed + of(.event))) { node in
            let emitters = atlas.producers(of: node.id), consumers = atlas.consumers(of: node.id)
            let gives = puts.contains(node.id), gets = takes.contains(node.id)
            let whole = "Emitted by \(Self.counted(emitters.count, "system")), consumed by \(Self.counted(consumers.count, "system")) in the sources."
            switch (gives, gets) {
            case (true, true): return (outside(consumers) > 0 ? Self.counted(outside(consumers), "other consumer") : "internal", .both, false, whole)
            case (true, false): return (Self.counted(consumers.count, "consumer"), .out, consumers.isEmpty, whole)
            case (false, true): return (Self.counted(emitters.count, "emitter"), .into, emitters.isEmpty, whole)
            case (false, false): return (emitters.isEmpty && consumers.isEmpty ? "unused" : Self.counted(consumers.count, "consumer"), nil, emitters.isEmpty || consumers.isEmpty, whole)
            }
        }

        // A dead wire stands on the row of its port, on the page of each system it names and of the one that has the
        // port, whose row leads the card. A system the sources do not show on that port gets the row for it.
        let dead = deadWires.compactMap { wire -> (port: AtlasNode, wire: WiringAudit.DeadWire)? in
            guard let port = busPort(wire.port) else { return nil }
            return declared.contains { $0.id == port.id } || wire.systems.contains { name in modules.contains { $0.name == name } } ? (port, wire) : nil
        }
        out.rows[.fields] = rows(Self.once(dead.map(\.port) + of(.fieldPort) + ends(.reaches))) { node in
            let reached = atlas.edges(to: node.id, .reaches)
            let calls = Self.once(reached.filter { mine.contains($0.from) }.map(\.detail).filter { !$0.isEmpty })
            let wires = dead.filter { $0.port.id == node.id }.map(\.wire)
            let through = calls.isEmpty ? "" : "Through " + calls.joined(separator: ", ")
            return (Self.counted(Set(reached.map(\.from)).count, "system"), nil, !wires.isEmpty, ([through] + wires.map(Self.said)).filter { !$0.isEmpty }.joined(separator: "\n"))
        }.map { row in
            // What the auditor finds wrong stands where the count would, in a word.
            var row = row
            row.fault = dead.first { $0.port.id == row.id }.map { Self.fault($0.wire.kind) } ?? ""
            return row
        }
        out.unaudited = unaudited.isEmpty ? deadWires.first { busPort($0.port) == nil }.map { "The auditor names a port the atlas does not have: " + $0.port } ?? "" : unaudited

        let used = Self.once(own.flatMap { atlas.edges(from: $0, .uses) }.filter { !mine.contains($0.to) }.compactMap { atlas.node($0.to) })
        let users = Self.once(own.flatMap { atlas.edges(to: $0, .uses) }.filter { !mine.contains($0.from) }.compactMap { atlas.node($0.from) })
        out.rows[.uses] = systems(used, one: modules.count == 1)
        out.rows[.usedBy] = systems(users, one: modules.count == 1)
        return out
    }

    /// Declarations as rows, each with a few words on it, which way it goes, whether nobody is at its other end,
    /// and what its tooltip adds to its author's sentence.
    private func rows(_ nodes: [AtlasNode], _ told: (AtlasNode) -> (note: String, way: SystemAnatomy.Way?, alone: Bool, more: String)) -> [SystemAnatomy.Row] {
        // Two that share a name in different namespaces keep them, so that they can be told apart.
        var named: [String: Int] = [:]
        for node in nodes { named[Self.bare(node.name), default: 0] += 1 }
        return nodes.map { node in
            let bare = Self.bare(node.name), says = told(node)
            return SystemAnatomy.Row(
                id: node.id, name: (named[bare] ?? 0) > 1 ? node.name : bare, note: says.note, way: says.way, alone: says.alone,
                summary: [node.summary, says.more].filter { !$0.isEmpty }.joined(separator: "\n"), target: .declaration(node.id))
        }
    }

    /// Other systems as rows that lead to them: one by one, or a domain at a time with how many of each. What is
    /// no module of the catalogue, such as a resource table, has a row of its own either way.
    private func systems(_ nodes: [AtlasNode], one: Bool) -> [SystemAnatomy.Row] {
        func row(_ node: AtlasNode) -> SystemAnatomy.Row {
            let known = module(of: node)
            return SystemAnatomy.Row(
                id: node.id, name: title(of: node), summary: known.map(\.purpose) ?? node.summary, target: known.map { .system(Self.page($0)) } ?? .declaration(node.id))
        }
        if one { return nodes.map(row).sorted { $0.name < $1.name } }
        var order: [String] = []
        var held: [String: (layer: String, name: String, modules: [String])] = [:]
        for module in nodes.compactMap({ module(of: $0) }) {
            let name = SystemsStore.top(module.directory, in: module.layer)
            let id = module.layer + "/" + name
            if held[id] == nil { order.append(id) }
            held[id, default: (module.layer, name, [])].modules.append(module.name)
        }
        // The engine and the game can each have a domain of one name; each then carries its layer's.
        var named: [String: Int] = [:]
        for entry in held.values { named[entry.name, default: 0] += 1 }
        let domains = order.compactMap { id -> SystemAnatomy.Row? in
            guard let entry = held[id] else { return nil }
            return SystemAnatomy.Row(
                id: id, name: (named[entry.name] ?? 0) > 1 ? entry.layer + " · " + entry.name : entry.name, note: Self.counted(entry.modules.count, "module"),
                summary: entry.modules.sorted().joined(separator: ", "), target: .system(ObjectRef(.systems, "system", id, title: entry.name)))
        }
        return (domains + nodes.filter { module(of: $0) == nil }.map(row)).sorted { $0.name < $1.name }
    }

    /// "1 component", "3 components", "no components".
    private static func counted(_ count: Int, _ one: String) -> String { (count == 0 ? "no " : "\(count) ") + one + (count == 1 ? "" : "s") }

    /// How much data a struct holds. One that holds none is there for its type alone.
    private static func fields(_ node: AtlasNode) -> String { node.fields.isEmpty ? "tag" : counted(node.fields.count, "field") }

    /// A type's name without its namespaces, which the engine writes in lower case: "rigid::RigidContactEvent" is
    /// "RigidContactEvent", and "Show::Zone", a type inside a type, stays whole.
    static func bare(_ name: String) -> String {
        let parts = name.components(separatedBy: "::")
        let types = parts.drop { $0.first?.isLowercase ?? true }
        return types.isEmpty ? parts.last ?? name : types.joined(separator: "::")
    }

    /// The same things without the repeats, in the order they were first met.
    private static func once(_ nodes: [AtlasNode]) -> [AtlasNode] {
        var seen = Set<String>()
        return nodes.filter { seen.insert($0.id).inserted }
    }

    private static func once(_ words: [String]) -> [String] {
        var seen = Set<String>()
        return words.filter { seen.insert($0).inserted }
    }

    // MARK: Dead wires

    /// The port a channel of the auditor's is. The auditor calls a port by the method that hands it out:
    /// "pfb.velocity_pressure" is `velocityPressure()`.
    private func busPort(_ channel: String) -> AtlasNode? {
        guard let name = channel.split(separator: ".").last else { return nil }
        return atlas?.nodes(.fieldPort).first { $0.attributes[Atlas.Attribute.accessor].map(SystemsCatalog.snake) == String(name) }
    }

    /// What is wrong with a wire in the words of the card it stands on, where a port is fed or read. What is neither
    /// keeps the auditor's own name.
    private static func fault(_ kind: String) -> String {
        switch kind {
        case "OrphanedProducer": return "unread"
        case "StarvedConsumer": return "unfed"
        default: return Property.name(kind).label
        }
    }

    /// What the auditor says of a wire, and what it suggests.
    private static func said(_ wire: WiringAudit.DeadWire) -> String { [wire.message, wire.fix].filter { !$0.isEmpty }.joined(separator: ". ") }

    // MARK: Finding

    /// Something the engine declares, found by name for the search at the top of the window.
    struct Found: Identifiable {
        let id: String
        let title: String
        /// What it is and which system declares it.
        let kind: String
        let ref: ObjectRef
        /// The atlas's own rank: 0 for the very name, and more for less.
        let rank: Int
    }

    /// The word for a kind of declaration.
    private static func word(_ kind: AtlasKind) -> String {
        switch kind {
        case .config: return "Config"
        case .description: return "Authored data"
        case .component: return "Component"
        case .trait: return "Trait"
        case .message: return "Message"
        case .event: return "Event"
        case .fieldPort: return "Field"
        case .enumeration: return "Enum"
        default: return "Struct"
        }
    }

    /// What the engine and the game declare that a text names: components, traits, messages, events, field ports
    /// and the structs behind them. Each leads to the page of the system that declares it, with the declaration
    /// picked out. The single settings of a config are left to the search of settings, which has their values.
    func found(_ text: String, limit: Int = 24) -> [Found] {
        guard let atlas else { return [] }
        return atlas.search(text, limit: limit * 3).lazy.compactMap { match -> Found? in
            let node = match.node
            guard node.kind.isDeclaration, !(node.kind == .config && !match.member.isEmpty), let owner = owner(of: node), let ref = ref(to: node) else { return nil }
            return Found(
                id: node.id + "#" + match.member, title: Self.bare(node.name) + (match.member.isEmpty ? "" : "." + match.member),
                kind: Self.word(node.kind) + " · " + owner.name, ref: ref, rank: match.rank)
        }.prefix(limit).map { $0 }
    }

    // MARK: A declaration

    /// One declaration by the atlas's id for it: its members, and everything tied to it, under a word for how.
    func declaration(_ id: String) -> SystemDeclaration? {
        guard let atlas, let node = atlas.node(id) else { return nil }
        var out = SystemDeclaration(id: node.id, kind: node.kind.rawValue, name: Self.bare(node.name), summary: node.summary, file: node.place.path, line: node.place.line)
        out.members = node.members.map { member -> SystemDeclaration.Member in
            let shown = Property.name(member.name).unit
            return SystemDeclaration.Member(
                name: member.name, type: member.isConstant ? "constant " + member.type : member.type, unit: shown.isEmpty ? member.unit : shown,
                usual: member.defaultValue, comment: [member.comment, member.range.isEmpty ? "" : "Within " + member.range + "."].filter { !$0.isEmpty }.joined(separator: " "))
        }
        for group in atlas.neighbours(of: id) {
            let role = Self.heading(group.relation, outgoing: group.outgoing)
            var listed = Set<String>()
            for party in group.parties where listed.insert(party.node.id).inserted {
                out.parties.append(SystemDeclaration.Party(role: role, key: party.node.id, title: title(of: party.node), ref: ref(to: party.node), how: party.edge.detail))
            }
        }
        // The systems at the dead end of a wire through a port stand with the others that are on it.
        if node.kind == .fieldPort {
            for (index, wire) in deadWires.enumerated() where busPort(wire.port)?.id == id {
                for name in wire.systems {
                    out.parties.append(SystemDeclaration.Party(
                        role: Self.heading(.reaches, outgoing: false), key: "dead\(index)/" + name, title: name, ref: byName[name].map(Self.page), how: Self.fault(wire.kind),
                        fault: Self.said(wire)))
                }
            }
        }
        return out
    }

    /// The heading under which what is tied to a thing is listed, by how it is tied and which way.
    private static func heading(_ relation: AtlasRelation, outgoing: Bool) -> String {
        switch relation {
        case .declares: return outgoing ? "Declares" : "Declared by"
        case .uses: return outgoing ? "Uses" : "Used by"
        case .emits: return outgoing ? "Emits" : "Emitted by"
        case .drains: return outgoing ? "Consumes" : "Consumed by"
        case .sends: return outgoing ? "Sends" : "Sent by"
        case .hasTrait: return outgoing ? "Traits" : "Carried by"
        case .answers: return outgoing ? "Receives" : "Received by"
        case .builtOn: return outgoing ? "Built on" : "Instances"
        case .holds: return outgoing ? "Holds" : "Held by"
        case .hooks: return outgoing ? "Hooks" : "Hooked by"
        case .reaches: return outgoing ? "Reaches" : "Reached by"
        case .mirrors: return outgoing ? "Mirrors" : "Mirrored by"
        case .targets: return outgoing ? "Overrides" : "Presets"
        case .describes: return outgoing ? "Describes" : "Guides"
        case .covers: return outgoing ? "Covers" : "Tests"
        case .buildsOn: return outgoing ? "Builds on" : "Frontier"
        case .binds: return outgoing ? "Binds" : "Bound by"
        }
    }

    // MARK: Wiring

    /// Whom these modules talk with over the event bus: the systems that hear what they say and the systems
    /// they hear, each with the events that pass. Nil when no event has anyone at the other end.
    func wiring(of modules: [SystemModule], named name: String) -> SystemWiring? {
        let own = modules.flatMap(containers)
        guard let atlas, !own.isEmpty else { return nil }
        let mine = Set(own)
        /// The parties at the far end of the events one relation ties these modules to, most events first.
        func side(_ relation: AtlasRelation, far: (String) -> [AtlasParty]) -> [SystemWiring.Party] {
            var order: [String] = []
            var held: [String: SystemWiring.Party] = [:]
            for event in Self.once(own.flatMap { atlas.edges(from: $0, relation) }.compactMap { atlas.node($0.to) }) {
                for party in far(event.id) where !mine.contains(party.node.id) {
                    if held[party.node.id] == nil { order.append(party.node.id) }
                    var entry = held[party.node.id] ?? SystemWiring.Party(title: title(of: party.node), events: [])
                    if !entry.events.contains(Self.bare(event.name)) { entry.events.append(Self.bare(event.name)) }
                    held[party.node.id] = entry
                }
            }
            return order.compactMap { held[$0] }.sorted { ($1.events.count, $0.title) < ($0.events.count, $1.title) }
        }
        let wiring = SystemWiring(name: name, hearers: side(.emits) { atlas.consumers(of: $0) }, sources: side(.drains) { atlas.producers(of: $0) })
        return wiring.hearers.isEmpty && wiring.sources.isEmpty ? nil : wiring
    }

    // MARK: Coverage, bindings and counterparts

    /// How far the game, Studio and the project's writing reach into these modules, counted over those of
    /// them the engine index lists. Nil when the atlas has not been read or the index lists none of them.
    func coverage(of modules: [SystemModule]) -> SystemCoverage? {
        guard let atlas else { return nil }
        let marks = modules.flatMap(containers).compactMap { atlas.coverage(of: $0) }
        guard !marks.isEmpty else { return nil }
        return SystemCoverage(
            count: marks.count, inGame: marks.filter(\.usedByGame).count, labs: marks.filter(\.boundByBench).count, staged: marks.filter(\.boundByStage).count,
            guides: marks.filter(\.hasGuide).count, tests: marks.filter(\.hasTests).count)
    }

    /// The headers of Studio's own hosts that include any of these modules, by kind of host: the stage
    /// systems that perform them, or the bench labs that run them. Each is named by its file.
    private func binders(of modules: [SystemModule], _ kind: AtlasKind) -> [String] {
        guard let atlas else { return [] }
        let hosts = modules.flatMap(containers).flatMap { atlas.edges(to: $0, .binds) }.compactMap { atlas.node($0.from) }.filter { $0.kind == kind }
        return Self.once(hosts).map { title(of: $0) }
    }

    /// The stage systems that bind any of these modules.
    func stageSystems(binding modules: [SystemModule]) -> [String] { binders(of: modules, .stageSystem) }

    /// The labs that run any of these modules. A lab names the one module it is about, and its header in the
    /// bench includes whatever else it drives: the weather lab names the weather and runs the thunder as well.
    /// A lab does not name its header, so that is found as the one header in the bench that includes the module
    /// the lab is about. When two do, only the module it names is taken for its.
    func labs(_ labs: [BenchLab], running modules: [SystemModule]) -> [BenchLab] {
        let files = Set(modules.flatMap(\.files)), own = Set(modules.flatMap(containers))
        return labs.filter { lab in
            if files.contains(lab.module) { return true }
            guard let atlas, let about = byFile[lab.module] else { return false }
            let headers = Set(containers(of: about).flatMap { atlas.edges(to: $0, .binds) }.map(\.from).filter { atlas.node($0)?.kind == .benchLab })
            guard headers.count == 1, let header = headers.first else { return false }
            return atlas.edges(from: header, .binds).contains { own.contains($0.to) }
        }
    }

    /// Whether a bench lab runs any of these modules, which is worth knowing before the bench has said what is on it.
    func benchBinds(_ modules: [SystemModule]) -> Bool { !binders(of: modules, .benchLab).isEmpty }

    /// Of the kinds of thing the stage host offers, the ones these modules add to a stage.
    func kinds(_ kinds: [StageKind], addedBy modules: [SystemModule]) -> [StageKind] {
        guard atlas != nil, !kinds.isEmpty else { return [] }
        let own = Set(modules.flatMap(containers))
        return kinds.filter { kind in source(of: kind, among: kinds).map(own.contains) ?? false }
    }

    /// The node that declares the struct a stage kind is. The host names the struct and not its header, so it
    /// is found by that name. Two headers can each have a struct of one name: the kind is then from the one
    /// that has more of the other kinds of the same owner, and when that does not settle it, it is not known.
    private func source(of kind: StageKind, among kinds: [StageKind]) -> String? {
        func declaring(_ type: String) -> Set<String> { declarers[type.components(separatedBy: "::").last ?? type] ?? [] }
        let found = declaring(kind.type)
        guard found.count > 1 else { return found.first }
        let siblings = kinds.filter { $0.owner == kind.owner && $0.kind != kind.kind }.map { declaring($0.type) }
        let shares = found.map { node in (node: node, count: siblings.filter { $0.contains(node) }.count) }.sorted { $0.count > $1.count }
        return shares[0].count > shares[1].count ? shares[0].node : nil
    }

    /// The modules that stand beside one as its Frontier variants, or as the default a Frontier one builds on.
    func counterparts(of module: SystemModule) -> (frontier: Bool, modules: [SystemModule])? {
        guard let atlas else { return nil }
        let own = containers(of: module)
        let defaults = own.flatMap { atlas.edges(from: $0, .buildsOn) }.compactMap { atlas.node($0.to) }.compactMap { self.module(of: $0) }
        if !defaults.isEmpty { return (false, defaults) }
        let variants = own.flatMap { atlas.edges(to: $0, .buildsOn) }.compactMap { atlas.node($0.from) }.compactMap { self.module(of: $0) }
        return variants.isEmpty ? nil : (true, variants)
    }

    /// What the declaration of a setting says of it: its author's comment and its type, and apart from those
    /// the bounds its reader gives it as they are written, which can be names where the rule has no numbers.
    struct Note: Equatable {
        let about: String
        let range: String
    }

    /// What the declarations of a module's config structs say of each setting, by the key its file writes it
    /// under. A setting inside an object of the file is under a slash and its key: the atlas gives the key
    /// inside the object and not the object's own. Where two objects have a key in common nothing says whose a
    /// comment is, so neither has one.
    func notes(on module: SystemModule) -> [String: Note] {
        guard let atlas else { return [:] }
        var out: [String: Note] = [:]
        var shared: Set<String> = []
        for node in containers(of: module).flatMap({ atlas.declared(by: $0).flatMap(\.nodes) }) where node.kind == .config {
            for member in node.fields where !member.key.isEmpty {
                // A field of a struct the config holds is named by its path, "hitstop.maxDurationSec".
                let key = Self.noteKey(member.key, inside: member.name.contains("."))
                let note = Note(about: [member.comment, member.type].filter { !$0.isEmpty }.joined(separator: "  ·  "), range: member.range)
                if let known = out[key], known != note { shared.insert(key) }
                out[key] = note
            }
        }
        for key in shared { out[key] = nil }
        return out
    }

    /// What a setting's note is kept under: its key, with a slash before it for one inside an object.
    static func noteKey(_ key: String, inside: Bool) -> String { inside ? "/" + key : key }
}

// MARK: - Wiring

/// Whom a system talks with over the event bus, small enough to draw: the systems that hear what it says on
/// one side, the systems it hears on the other, and on each line the events that pass.
struct SystemWiring: Equatable {
    struct Party: Equatable {
        let title: String
        var events: [String]
    }

    let name: String
    /// Those that hear what it says, and those it hears, the ones with most events first.
    let hearers: [Party]
    let sources: [Party]

    /// How many parties are drawn on a side, and how many events are named on a line. The rest are counted.
    static let parties = 5
    static let events = 3

    /// How many systems it talks with, counting one that both hears and is heard once for each.
    var count: Int { hearers.count + sources.count }

    /// The picture as the guides' diagram view reads one: a flowchart from left to right, with the systems it
    /// hears on the left, itself in the middle and the systems that hear it on the right. A system on both
    /// sides is drawn on both, so the sides stay apart.
    var flowchart: String {
        func plain(_ text: String) -> String {
            text.replacingOccurrences(of: "\"", with: "'").replacingOccurrences(of: "|", with: "/").replacingOccurrences(of: "\n", with: " ")
        }
        func line(_ events: [String]) -> String {
            let named = events.prefix(Self.events).map(plain).joined(separator: "<br/>")
            return events.count > Self.events ? named + "<br/>+\(events.count - Self.events) more" : named
        }
        var out = ["flowchart LR", "    me[\"\(plain(name))\"]"]
        for (index, party) in sources.prefix(Self.parties).enumerated() {
            out.append("    in\(index)[\"\(plain(party.title))\"] -->|\"\(line(party.events))\"| me")
        }
        if sources.count > Self.parties { out.append("    inMore([\"\(sources.count - Self.parties) more\"]) -.-> me") }
        for (index, party) in hearers.prefix(Self.parties).enumerated() {
            out.append("    me -->|\"\(line(party.events))\"| out\(index)[\"\(plain(party.title))\"]")
        }
        if hearers.count > Self.parties { out.append("    me -.-> outMore([\"\(hearers.count - Self.parties) more\"])") }
        return out.joined(separator: "\n")
    }
}
