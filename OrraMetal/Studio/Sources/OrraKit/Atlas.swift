import Foundation

/// What a node of the atlas is. The first group holds declarations, the second is what the sources
/// declare, the third is what is written beside the sources.
public enum AtlasKind: String, Sendable, CaseIterable, Hashable {
    /// One entry of the engine index: a header with the files that share its name.
    case subsystem
    /// An engine source file the index does not list, so nothing in the index speaks for it.
    case engineFile
    /// A source file of the game.
    case gameFile
    /// A header generated from one of the game's resource tables.
    case resourceTable
    /// A header in the Stage folder of Studio: a system the stage host performs.
    case stageSystem
    /// A header in the Bench folder of Studio: a lab the bench host runs.
    case benchLab

    /// A struct that mirrors a config file.
    case config
    /// Authored data: the shape of a resource.
    case description
    /// A struct kept in the entity registry.
    case component
    /// A tag a component lists in its traits.
    case trait
    /// A typed request sent to one entity.
    case message
    /// A typed fact on the event bus, or one a system hands back.
    case event
    /// A port of the field bus.
    case fieldPort
    /// An enum a described struct uses; its cases are the choices.
    case enumeration
    /// A struct a described struct holds a value of.
    case structure

    /// A JSON file under a Config folder.
    case configFile
    /// A manual under the engine's Docs folder.
    case guide
    /// A test program the index lists.
    case test
    /// A catalogue file of presets, or a folder of preset folders.
    case presets

    /// Whether nodes of this kind are declared in a source file, as opposed to being a file.
    public var isDeclaration: Bool {
        switch self {
        case .config, .description, .component, .trait, .message, .event, .fieldPort, .enumeration, .structure: return true
        default: return false
        }
    }
}

/// A place in the repository: a path from its root and a line counted from one.
public struct AtlasPlace: Sendable, Hashable {
    public let path: String
    public let line: Int

    public init(path: String, line: Int) {
        self.path = path
        self.line = line
    }
}

/// One part of a node: a field of a struct, a case of an enum, a key of a config file, a heading of a
/// guide or a preset of a catalogue. Everything is as the source writes it.
public struct AtlasMember: Sendable, Equatable, Identifiable {
    /// The name as the source writes it. A config also lists the fields of the structs it holds that its
    /// file sets, each named by its path: "hitstop.maxDurationSec".
    public let name: String
    /// The type as written, such as "std::array<float, 5>" or "float[3]".
    public let type: String
    /// The default as written, or empty when the source gives none.
    public let defaultValue: String
    /// The unit the name ends with, as the name writes it ("Cm", "KgM3"), or the one the comment gives
    /// ("Hz"). Empty when neither gives one that can be told from the engine's own unit header.
    public let unit: String
    public let comment: String
    public let line: Int
    /// A static or constexpr member: a constant of the type, not a field of each value.
    public let isConstant: Bool
    /// For a field of a config struct, the JSON key its `fromConfig` reads into it. For a field of a struct
    /// the config holds, the key inside the object that struct is read from.
    public let key: String
    /// For a field of a config struct, the bounds `fromConfig` gives the key, as written.
    public let range: String

    public var id: String { "\(name)@\(line)" }

    public init(
        name: String, type: String = "", defaultValue: String = "", unit: String = "", comment: String = "", line: Int = 0,
        isConstant: Bool = false, key: String = "", range: String = ""
    ) {
        self.name = name
        self.type = type
        self.defaultValue = defaultValue
        self.unit = unit
        self.comment = comment
        self.line = line
        self.isConstant = isConstant
        self.key = key
        self.range = range
    }
}

/// One thing the atlas knows: a subsystem, something a source declares, or a file written beside the sources.
public struct AtlasNode: Sendable, Equatable, Identifiable {
    /// The kind and the name, which stay the same from one scan to the next: "config:engine::ai::PerceptionConfig".
    public let id: String
    public let kind: AtlasKind
    /// The short name: "PerceptionConfig", "AI/Perception", a guide's title.
    public let name: String
    /// The C++ name with its namespaces, or the repository-relative path of a file.
    public let qualifiedName: String
    /// The first sentence of the comment above the declaration, or of the file's opening comment.
    public let summary: String
    public let place: AtlasPlace
    public let members: [AtlasMember]
    /// Facts that only some kinds have, by name. `Atlas.Attribute` lists the names.
    public let attributes: [String: String]

    public init(
        id: String, kind: AtlasKind, name: String, qualifiedName: String, summary: String, place: AtlasPlace,
        members: [AtlasMember] = [], attributes: [String: String] = [:]
    ) {
        self.id = id
        self.kind = kind
        self.name = name
        self.qualifiedName = qualifiedName
        self.summary = summary
        self.place = place
        self.members = members
        self.attributes = attributes
    }

    /// The fields of each value, without the type's constants.
    public var fields: [AtlasMember] { members.filter { !$0.isConstant } }
}

/// How two nodes are tied. Each is written from the node that does it to the node it is done to.
public enum AtlasRelation: String, Sendable, CaseIterable, Hashable {
    /// A subsystem or file declares what its files define.
    case declares
    /// A subsystem or file includes a subsystem's header, or the header generated from a resource table.
    case uses
    /// A subsystem or file emits an event.
    case emits
    /// A subsystem or file drains an event.
    case drains
    /// A subsystem or file sends a message to an entity.
    case sends
    /// A component lists a trait.
    case hasTrait
    /// A component answers a message.
    case answers
    /// A component is an instance of a resource whose data is the description.
    case builtOn
    /// A declared struct has a field typed with an enumeration or a structure.
    case holds
    /// A subsystem names the system the index calls its hook.
    case hooks
    /// A subsystem calls a method of a field-bus port.
    case reaches
    /// A config struct mirrors a config file. A subsystem mirrors the file the index gives it.
    case mirrors
    /// A group of presets overrides a config file.
    case targets
    /// A guide names a subsystem's header or main type.
    case describes
    /// A test covers a subsystem.
    case covers
    /// A Frontier subsystem includes the default subsystem of its domain.
    case buildsOn
    /// A stage system or bench lab includes a subsystem's header.
    case binds
}

/// One tie between two nodes, with the place in the sources that shows it.
public struct AtlasEdge: Sendable, Equatable, Identifiable {
    public let id: String
    public let relation: AtlasRelation
    public let from: String
    public let to: String
    public let evidence: AtlasPlace
    /// The form that shows it, as written: "tryPublish<T>", "Receivers", a guide's heading, a port's method.
    public let detail: String

    public init(relation: AtlasRelation, from: String, to: String, evidence: AtlasPlace, detail: String = "") {
        self.id = "\(relation.rawValue):\(from)>\(to)#\(detail)"
        self.relation = relation
        self.from = from
        self.to = to
        self.evidence = evidence
        self.detail = detail
    }
}

/// Something the reader met and could not read, so that nothing is guessed in its place.
public struct AtlasUnread: Sendable, Equatable, Identifiable {
    public let path: String
    public let line: Int
    /// What kind of thing it was: "member", "type", "enum", "brace", "file".
    public let what: String
    /// The source there, shortened.
    public let text: String
    public var id: String { "\(path):\(line):\(what):\(text)" }
}

/// How one file read: how many declarations were read and how many were not.
public struct AtlasFileReport: Sendable, Equatable, Identifiable {
    public let path: String
    public let declarations: Int
    public let unread: Int
    public var id: String { path }
}

/// The nodes of one kind that something declares.
public struct AtlasGroup: Sendable, Identifiable {
    public let kind: AtlasKind
    public let nodes: [AtlasNode]
    public var id: String { kind.rawValue }
}

/// A node at the other end of an edge, with the edge that ties it.
public struct AtlasParty: Sendable, Identifiable {
    public let node: AtlasNode
    public let edge: AtlasEdge
    public var id: String { edge.id }
}

/// Everything tied to a node by one relation in one direction.
public struct AtlasNeighbours: Sendable, Identifiable {
    public let relation: AtlasRelation
    /// True when the node does it, false when it is done to the node.
    public let outgoing: Bool
    public let parties: [AtlasParty]
    public var id: String { relation.rawValue + (outgoing ? ">" : "<") }
}

/// One result of a search. A lower rank is a better match.
public struct AtlasMatch: Sendable, Identifiable {
    public let node: AtlasNode
    /// The member whose name matched, or empty when the node's own name or summary did.
    public let member: String
    public let rank: Int
    public var id: String { node.id }
}

/// What a subsystem has around it. Each answer is read off the edges and nothing else, so a column that
/// is false is something Studio cannot reach from the sources as they stand.
public struct AtlasCoverage: Sendable, Equatable, Identifiable {
    /// The subsystem's node id.
    public let id: String
    public let name: String
    public let domain: String
    public let hasGuide: Bool
    public let hasTests: Bool
    public let hasConfig: Bool
    public let hasPresets: Bool
    public let usedByGame: Bool
    public let boundByStage: Bool
    public let boundByBench: Bool
    public let hooksFieldBus: Bool
    public let declaresComponents: Bool
    public let declaresEvents: Bool
}

/// The engine as a graph: every subsystem the index lists, what its headers declare, and how they are
/// tied to each other, to the game, to Studio, and to the guides, tests, config files and presets written
/// beside them. It is a value made by `AtlasScan`; nothing in it is kept by hand.
public struct Atlas: Sendable {
    /// The names `AtlasNode.attributes` uses.
    public enum Attribute {
        /// A subsystem's domain in the index, such as "Physics".
        public static let domain = "domain"
        /// For a subsystem in a Frontier folder, that folder's name.
        public static let variant = "variant"
        /// A subsystem's header, shared layout and shader, as repository-relative paths.
        public static let header = "header"
        public static let shared = "shared"
        public static let metal = "metal"
        /// A subsystem's config file in the index.
        public static let config = "config"
        public static let namespaces = "namespaces"
        public static let frameworks = "frameworks"
        public static let hooks = "hooks"
        /// The node id of what declares a declaration.
        public static let owner = "owner"
        /// "struct", "class", "union" or "enum".
        public static let keyword = "keyword"
        /// "true" for a message that lists its receivers, so it is sent with `Entity::send`.
        public static let closed = "closed"
        public static let reply = "reply"
        public static let error = "error"
        public static let services = "services"
        /// An event's ring capacity, as written.
        public static let ring = "ring"
        /// The method of the field bus that hands a port out: "velocityPressure".
        public static let accessor = "accessor"
        /// How many presets a group holds.
        public static let presets = "presets"
        /// "true" for a catalogue file, absent for a folder of preset folders.
        public static let catalog = "catalog"
        /// A guide's folder under Docs.
        public static let group = "group"
    }

    public let nodes: [AtlasNode]
    public let edges: [AtlasEdge]
    public let unread: [AtlasUnread]
    public let files: [AtlasFileReport]
    /// Inputs that were missing or could not be used, in plain words.
    public let problems: [String]

    private let nodeAt: [String: Int]
    private let edgesFrom: [String: [Int]]
    private let edgesTo: [String: [Int]]
    private let nodesOfKind: [AtlasKind: [Int]]
    private let searchable: [Searchable]

    /// The lower-case bytes a search runs over, made once.
    private struct Searchable: Sendable {
        let name: [UInt8]
        /// The name as written, the same length as `name`, which still shows where its words start.
        let written: [UInt8]
        let qualified: [UInt8]
        let summary: [UInt8]
        /// The member names, each followed by a line break, so a match can be told from its neighbours.
        let members: [UInt8]
    }

    public init(nodes: [AtlasNode] = [], edges: [AtlasEdge] = [], unread: [AtlasUnread] = [], files: [AtlasFileReport] = [], problems: [String] = []) {
        self.nodes = nodes
        self.edges = edges
        self.unread = unread
        self.files = files
        self.problems = problems
        var at: [String: Int] = [:]
        var kinds: [AtlasKind: [Int]] = [:]
        var search: [Searchable] = []
        at.reserveCapacity(nodes.count)
        search.reserveCapacity(nodes.count)
        for (index, node) in nodes.enumerated() {
            at[node.id] = index
            kinds[node.kind, default: []].append(index)
            var members: [UInt8] = []
            for member in node.members {
                members.append(contentsOf: Atlas.folded(member.name))
                members.append(0x0a)
            }
            search.append(Searchable(
                name: Atlas.folded(node.name), written: Array(node.name.utf8), qualified: Atlas.folded(node.qualifiedName),
                summary: Atlas.folded(node.summary), members: members))
        }
        var from: [String: [Int]] = [:]
        var to: [String: [Int]] = [:]
        for (index, edge) in edges.enumerated() {
            from[edge.from, default: []].append(index)
            to[edge.to, default: []].append(index)
        }
        nodeAt = at
        nodesOfKind = kinds
        searchable = search
        edgesFrom = from
        edgesTo = to
    }

    /// The id a node of a kind and name has.
    public static func id(_ kind: AtlasKind, _ name: String) -> String { kind.rawValue + ":" + name }

    // MARK: Looking things up

    public func node(_ id: String) -> AtlasNode? { nodeAt[id].map { nodes[$0] } }

    public func nodes(_ kind: AtlasKind) -> [AtlasNode] { (nodesOfKind[kind] ?? []).map { nodes[$0] } }

    public func edges(from id: String, _ relation: AtlasRelation? = nil) -> [AtlasEdge] {
        (edgesFrom[id] ?? []).map { edges[$0] }.filter { relation == nil || $0.relation == relation }
    }

    public func edges(to id: String, _ relation: AtlasRelation? = nil) -> [AtlasEdge] {
        (edgesTo[id] ?? []).map { edges[$0] }.filter { relation == nil || $0.relation == relation }
    }

    /// Everything a subsystem or file declares, grouped by kind in the order the kinds are listed.
    public func declared(by id: String) -> [AtlasGroup] {
        var grouped: [AtlasKind: [AtlasNode]] = [:]
        for edge in edges(from: id, .declares) {
            if let node = node(edge.to) { grouped[node.kind, default: []].append(node) }
        }
        return AtlasKind.allCases.compactMap { kind in
            grouped[kind].map { AtlasGroup(kind: kind, nodes: $0.sorted { $0.place.line < $1.place.line }) }
        }
    }

    /// Everything that touches a node, by relation and direction, in the order the relations are listed.
    public func neighbours(of id: String) -> [AtlasNeighbours] {
        var out: [AtlasNeighbours] = []
        for relation in AtlasRelation.allCases {
            let leaving = edges(from: id, relation).compactMap { edge in node(edge.to).map { AtlasParty(node: $0, edge: edge) } }
            if !leaving.isEmpty { out.append(AtlasNeighbours(relation: relation, outgoing: true, parties: leaving)) }
            let arriving = edges(to: id, relation).compactMap { edge in node(edge.from).map { AtlasParty(node: $0, edge: edge) } }
            if !arriving.isEmpty { out.append(AtlasNeighbours(relation: relation, outgoing: false, parties: arriving)) }
        }
        return out
    }

    /// Who makes an event or a message: the subsystems and files that emit the event, or that send the message.
    public func producers(of id: String) -> [AtlasParty] {
        guard let kind = node(id)?.kind else { return [] }
        return parties(to: id, kind == .message ? .sends : .emits)
    }

    /// Who takes an event or a message: the subsystems and files that drain the event, or the components
    /// that answer the message.
    public func consumers(of id: String) -> [AtlasParty] {
        guard let kind = node(id)?.kind else { return [] }
        return parties(to: id, kind == .message ? .answers : .drains)
    }

    /// The guides that name a subsystem, the ones most about it first: those that name it in a heading,
    /// then those that describe the fewest subsystems.
    public func guides(of id: String) -> [AtlasParty] {
        guard let subsystem = node(id) else { return [] }
        let names = [subsystem.name] + declared(by: id).flatMap(\.nodes).map(\.name)
        let ranked = parties(to: id, .describes).map { party -> (Int, Int, String, AtlasParty) in
            let inHeading = names.contains { party.edge.detail.contains($0) }
            return (inHeading ? 0 : 1, edges(from: party.node.id, .describes).count, party.node.name, party)
        }
        return ranked.sorted { ($0.0, $0.1, $0.2) < ($1.0, $1.1, $1.2) }.map(\.3)
    }

    private func parties(to id: String, _ relation: AtlasRelation) -> [AtlasParty] {
        edges(to: id, relation).compactMap { edge in node(edge.from).map { AtlasParty(node: $0, edge: edge) } }
    }

    public var countsByKind: [(kind: AtlasKind, count: Int)] {
        AtlasKind.allCases.compactMap { kind in nodesOfKind[kind].map { (kind, $0.count) } }
    }

    public var countsByRelation: [(relation: AtlasRelation, count: Int)] {
        var counts: [AtlasRelation: Int] = [:]
        for edge in edges { counts[edge.relation, default: 0] += 1 }
        return AtlasRelation.allCases.compactMap { relation in counts[relation].map { (relation, $0) } }
    }

    /// How many declarations were not read, over every file.
    public var unreadCount: Int { files.reduce(0) { $0 + $1.unread } }

    // MARK: Searching

    /// The nodes whose name, summary or a member's name holds every word of the text, best first: a name
    /// that is the text, then one that starts with it, then one with a word that starts with it, then one
    /// that holds it, then members in the same order, then summaries.
    public func search(_ text: String, limit: Int = 60) -> [AtlasMatch] {
        let words = text.lowercased().split(whereSeparator: { $0 == " " || $0 == "\t" }).map { Array($0.utf8) }
        guard let first = words.first, limit > 0 else { return [] }
        let whole = Array(text.lowercased().trimmingCharacters(in: .whitespaces).utf8)
        var found: [(rank: Int, length: Int, index: Int, member: String)] = []
        for (index, entry) in searchable.enumerated() {
            var rank = Int.max
            var member = ""
            // The whole text against the name decides the rank; the other words only have to be present.
            if let name = Atlas.nameRank(whole, in: entry.name, written: entry.written) {
                rank = name
            } else if words.count > 1, let name = Atlas.nameRank(first, in: entry.name, written: entry.written) {
                rank = name + 1
            } else if Atlas.find(whole, in: entry.qualified, from: 0) != nil {
                rank = 4
            } else if let at = Atlas.find(first, in: entry.members, from: 0) {
                let start = at == 0 || entry.members[at - 1] == 0x0a
                let end = at + first.count < entry.members.count && entry.members[at + first.count] == 0x0a
                rank = start && end ? 5 : start ? 6 : 7
                member = Atlas.line(of: entry.members, at: at, in: nodes[index].members)
            } else if Atlas.find(first, in: entry.summary, from: 0) != nil {
                rank = 8
            }
            guard rank != Int.max else { continue }
            let present = words.allSatisfy { word in
                Atlas.find(word, in: entry.name, from: 0) != nil || Atlas.find(word, in: entry.qualified, from: 0) != nil
                    || Atlas.find(word, in: entry.members, from: 0) != nil || Atlas.find(word, in: entry.summary, from: 0) != nil
            }
            if present { found.append((rank, entry.name.count, index, member)) }
        }
        found.sort { ($0.rank, $0.length, nodes[$0.index].name, $0.index) < ($1.rank, $1.length, nodes[$1.index].name, $1.index) }
        return found.prefix(limit).map { AtlasMatch(node: nodes[$0.index], member: $0.member, rank: $0.rank) }
    }

    /// How well a name holds the text: 0 the same, 1 starts with it, 2 a word of it starts with it, 3 holds it.
    private static func nameRank(_ needle: [UInt8], in name: [UInt8], written: [UInt8]) -> Int? {
        guard !needle.isEmpty, var at = find(needle, in: name, from: 0) else { return nil }
        if at == 0 { return name.count == needle.count ? 0 : 1 }
        // A word starts after a separator, or at a capital that follows a small letter or a digit.
        while true {
            let before = written[at - 1]
            let capital = written[at] >= 0x41 && written[at] <= 0x5a
            if !isWordByte(before) || (capital && !(before >= 0x41 && before <= 0x5a)) { return 2 }
            guard let next = find(needle, in: name, from: at + 1) else { return 3 }
            at = next
        }
    }

    private static func isWordByte(_ byte: UInt8) -> Bool {
        (byte >= 0x30 && byte <= 0x39) || (byte >= 0x41 && byte <= 0x5a) || (byte >= 0x61 && byte <= 0x7a) || byte >= 0x80
    }

    /// The member whose name holds the byte at `at` of the joined names.
    private static func line(of joined: [UInt8], at: Int, in members: [AtlasMember]) -> String {
        var index = 0
        for byte in joined[..<at] where byte == 0x0a { index += 1 }
        return members.indices.contains(index) ? members[index].name : ""
    }

    /// Lower case, as UTF-8. Only the ASCII letters matter to names in source.
    static func folded(_ text: String) -> [UInt8] {
        text.utf8.map { $0 >= 0x41 && $0 <= 0x5a ? $0 + 0x20 : $0 }
    }

    /// Where a run of bytes first is at or after a place.
    static func find(_ needle: [UInt8], in hay: [UInt8], from: Int) -> Int? {
        guard !needle.isEmpty, from >= 0, hay.count - from >= needle.count else { return nil }
        return hay.withUnsafeBytes { raw -> Int? in
            guard let base = raw.baseAddress, let hit = memmem(base + from, hay.count - from, needle, needle.count) else { return nil }
            return base.distance(to: UnsafeRawPointer(hit))
        }
    }

    // MARK: Coverage

    /// What every subsystem has around it, in the order the index lists them.
    public func coverage() -> [AtlasCoverage] {
        nodes(.subsystem).map(coverage(for:))
    }

    public func coverage(of id: String) -> AtlasCoverage? {
        node(id).flatMap { $0.kind == .subsystem ? coverage(for: $0) : nil }
    }

    private func coverage(for subsystem: AtlasNode) -> AtlasCoverage {
        let id = subsystem.id
        let declared = edges(from: id, .declares).compactMap { node($0.to) }
        // Its own config file and those its config structs mirror, and whether a group of presets overrides one.
        let files = ([id] + declared.filter { $0.kind == .config }.map(\.id)).flatMap { edges(from: $0, .mirrors) }.map(\.to)
        func comesFrom(_ relation: AtlasRelation, _ kind: AtlasKind) -> Bool {
            edges(to: id, relation).contains { node($0.from)?.kind == kind }
        }
        // The field bus is the hooked system that declares ports; reaching one of its ports counts too.
        let hooksBus = edges(from: id, .hooks).contains { hook in
            edges(from: hook.to, .declares).contains { node($0.to)?.kind == .fieldPort }
        } || !edges(from: id, .reaches).isEmpty
        return AtlasCoverage(
            id: id, name: subsystem.name, domain: subsystem.attributes[Attribute.domain] ?? "",
            hasGuide: !edges(to: id, .describes).isEmpty,
            hasTests: !edges(to: id, .covers).isEmpty,
            hasConfig: !files.isEmpty,
            hasPresets: files.contains { !edges(to: $0, .targets).isEmpty },
            usedByGame: comesFrom(.uses, .gameFile),
            boundByStage: comesFrom(.binds, .stageSystem),
            boundByBench: comesFrom(.binds, .benchLab),
            hooksFieldBus: hooksBus,
            declaresComponents: declared.contains { $0.kind == .component },
            declaresEvents: declared.contains { $0.kind == .event })
    }
}
