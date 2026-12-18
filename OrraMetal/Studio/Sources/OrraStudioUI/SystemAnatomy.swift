import AppKit
import OrraKit
import SwiftUI

/// What the atlas knows of a system, as the cards of its page: its components and traits, the data it is authored
/// by, its messages, its events, its fields, and what it uses and is used by. A card that has no rows is not shown.
struct SystemAnatomy: Equatable {
    enum Card: String, CaseIterable, Identifiable {
        case components
        case traits
        /// The structs it is authored by.
        case data
        /// The typed messages it declares, or its components receive.
        case messages
        /// The typed events it declares, puts on the bus or takes from it.
        case events
        /// The ports of the field bus it feeds or reads.
        case fields
        /// The other systems it is built on, and the ones built on it.
        case uses
        case usedBy

        var id: String { rawValue }

        var title: String {
            switch self {
            case .components: return "Components"
            case .traits: return "Traits"
            case .data: return "Authored data"
            case .messages: return "Messages"
            case .events: return "Events"
            case .fields: return "Fields"
            case .uses: return "Uses"
            case .usedBy: return "Used by"
            }
        }

        /// What the card lists, in a sentence.
        var help: String {
            switch self {
            case .components: return "The components it declares, and how much data each holds."
            case .traits: return "The traits it declares. A system finds a component by its trait, without knowing its type."
            case .data: return "The structs a person authors it with."
            case .messages: return "The typed messages it declares or its components receive. A message folds through the receivers an entity has."
            case .events: return "The typed events it emits to the bus, consumes from it, or only declares."
            case .fields:
                return "The ports of the physical field bus it fills or samples. "
                    + "Unread and unfed are the engine's auditor's: a wire that is filled and nothing samples, or sampled and nothing fills."
            case .uses: return "The systems it is built on."
            case .usedBy: return "The systems built on it."
            }
        }
    }

    /// What a press on a row does.
    enum Target: Equatable {
        /// Picks a declaration out, so the inspector shows its members and where it is declared.
        case declaration(String)
        /// Goes to another system.
        case system(ObjectRef)
    }

    /// Which way an event passes between a system and the bus. One it only declares goes neither way.
    enum Way: Equatable {
        case out, into, both

        var symbol: String {
            switch self {
            case .out: return "arrow.up.right"
            case .into: return "arrow.down.left"
            case .both: return "arrow.left.arrow.right"
            }
        }
    }

    /// One row of a card: a name, and beside it what there is of it in a word or two. Its summary is its tooltip.
    struct Row: Identifiable, Equatable {
        let id: String
        let name: String
        /// "7 fields", "2 consumers", "no consumers".
        var note = ""
        var way: Way?
        /// Whether nobody is at the other end: an event emitted that nothing consumes, a message without receivers.
        var alone = false
        var summary = ""
        /// What the engine's auditor finds wrong there, in a word, which then stands where the count would.
        var fault = ""
        let target: Target
    }

    var rows: [Card: [Row]] = [:]
    /// Why nobody has audited the field bus's wires, when nobody has.
    var unaudited = ""

    /// The cards that have something, in the order they are shown.
    var cards: [Card] { Card.allCases.filter { !(rows[$0] ?? []).isEmpty } }

    static let none = SystemAnatomy()
}

/// Something the engine declares, as the atlas describes it: a component, a trait, a message, an event, a
/// field-bus port, an authored description.
struct SystemDeclaration: Identifiable, Equatable {
    /// One member of it. Whatever the atlas does not know of a member is empty.
    struct Member: Equatable {
        let name: String
        var type = ""
        var unit = ""
        /// Its default, as its declaration writes it.
        var usual = ""
        var comment = ""
    }

    /// Something tied to it, under the word for how: a system that consumes an event, a trait a component has.
    struct Party: Identifiable, Equatable {
        /// The heading it is listed under: "Emitted by", "Consumed by", "Received by".
        let role: String
        /// The atlas's id for it, which tells two of one name apart.
        let key: String
        let title: String
        /// Where it leads, when it leads anywhere: a system's page, a guide, a test.
        var ref: ObjectRef?
        /// The form in the source that shows the tie, as written: "tryPublish<T>", "Receivers". For a dead wire, what
        /// is wrong with it in a word.
        var how = ""
        /// For a dead wire, what the engine's auditor says of it.
        var fault = ""
        var id: String { role + "/" + key }
    }

    let id: String
    /// The word for what it is, as the atlas names its kinds: "component", "event".
    let kind: String
    let name: String
    var summary = ""
    /// Where it is declared: a file from the repository's root, and a line counted from one. Empty and zero
    /// when the atlas does not say.
    var file = ""
    var line = 0
    var members: [Member] = []
    var parties: [Party] = []
}

// MARK: - The cards

/// A system's anatomy as a few compact cards in a grid that reflows with the width. A row is a name and a word
/// or two; pressing one picks it out for the inspector, or goes to the system it names.
struct SystemAnatomyGrid: View {
    let anatomy: SystemAnatomy
    let subject: SystemSubject
    let detail: SystemDetail?
    let navigator: StudioNavigator
    /// The cards that were opened to show every row.
    @State private var unfolded: Set<String> = []

    /// How many rows a card shows before it is opened.
    private static let brief = 7

    var body: some View {
        CardColumns {
            ForEach(anatomy.cards) { card in
                let rows = anatomy.rows[card] ?? []
                // One row more is shown rather than a line that says there is one more.
                let folds = rows.count > Self.brief + 1
                let open = !folds || unfolded.contains(card.id) || StudioFlags.unfolded
                VStack(alignment: .leading, spacing: 2) {
                    SectionTitle(title: card.title, note: "\(rows.count)").padding(.top, -6).help(card.help)
                    ForEach(open ? rows : Array(rows.prefix(Self.brief))) { row in
                        ListRow(title: row.name, note: row.fault.isEmpty ? row.note : row.fault, mark: mark(row), symbol: row.way?.symbol, selected: selected(row)) { press(row) }
                            .help(row.summary.isEmpty ? row.name : row.summary)
                    }
                    if card == .fields, !anatomy.unaudited.isEmpty {
                        ListRow(title: "Not audited", mark: Theme.amber).help(anatomy.unaudited).copyable(anatomy.unaudited)
                    }
                    if folds, !StudioFlags.unfolded {
                        ListRow(title: open ? "Show less" : "\(rows.count - Self.brief) more") { unfolded.formSymmetricDifference([card.id]) }
                    }
                }
                .padding(6)
                .frame(maxWidth: .infinity, alignment: .leading)
                .card()
            }
        }
    }

    private func selected(_ row: SystemAnatomy.Row) -> Bool {
        if case .declaration(let id) = row.target { return detail == .declaration(id) }
        return false
    }

    /// A row that leads to another system has a blue dot, as a link has a colour of its own. One with nobody at
    /// its other end is amber: it may be meant so, and it may be a wire that was never connected. One the engine's
    /// auditor finds wrong is amber too, and says what in place of its count.
    private func mark(_ row: SystemAnatomy.Row) -> Color? {
        if row.alone || !row.fault.isEmpty { return Theme.amber }
        if case .system = row.target { return Theme.blue.opacity(0.8) }
        return nil
    }

    /// Picks a declaration out, or lets go of the one that is; goes to a system.
    private func press(_ row: SystemAnatomy.Row) {
        switch row.target {
        case .declaration(let id):
            navigator.pick(.declaration(id), on: subject, title: row.name, now: detail)
        case .system(let ref):
            navigator.open(ref)
        }
    }
}

/// A small picture of whom a system talks with over the event bus, drawn by the guides' own diagram view from
/// a flowchart in the notation the guides write. A box that names a module opens it.
struct SystemWiringPicture: View {
    let wiring: SystemWiring
    let systems: SystemsStore
    let navigator: StudioNavigator

    var body: some View {
        let source = wiring.flowchart
        if let diagram = Diagram.parse(source) {
            DiagramView(diagram: diagram, source: source)
                .environment(\.guideNames, GuideNames(modules: systems.named) { path in navigator.open(ObjectRef.named(.systems, "module", path)) })
        }
    }
}

// MARK: - A declaration in the inspector

/// The members of a declaration: each with its name and default on one line, and its type and what its
/// author wrote of it under them. A grid row has no room for all five.
private struct DeclarationMembers: View {
    let members: [SystemDeclaration.Member]

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            SectionTitle(title: "Members", note: "\(members.count)").padding(.horizontal, -8).padding(.top, -8)
            // By its place in the list: two members can have one name, as the arms of a union do.
            ForEach(Array(members.enumerated()), id: \.offset) { _, member in
                VStack(alignment: .leading, spacing: 2) {
                    HStack(alignment: .firstTextBaseline, spacing: 8) {
                        Text(member.name).font(Theme.mono(12)).foregroundStyle(Theme.ink).copyable(member.name)
                        Spacer(minLength: 8)
                        if !member.usual.isEmpty {
                            Text(member.unit.isEmpty ? member.usual : member.usual + " " + member.unit).font(Theme.mono(12)).foregroundStyle(Theme.gold).lineLimit(1)
                                .help("Its default")
                        } else if !member.unit.isEmpty {
                            Text(member.unit).font(Theme.mono(12)).foregroundStyle(Theme.muted)
                        }
                    }
                    if !member.type.isEmpty { Text(member.type).font(Theme.mono(11)).foregroundStyle(Theme.muted).lineLimit(2).fixedSize(horizontal: false, vertical: true) }
                    if !member.comment.isEmpty {
                        Text(member.comment).font(Theme.label(12)).foregroundStyle(Theme.text).lineSpacing(2).fixedSize(horizontal: false, vertical: true)
                    }
                }
            }
        }
        .padding(12)
        .frame(maxWidth: .infinity, alignment: .leading)
        .card()
    }
}

extension Studio {
    /// A declaration picked out on a system's page: what it is, where it is declared, who else has to do with
    /// it, and its members.
    func inspectDeclaration(_ id: String, title: String) -> Inspection {
        guard let found = systemAtlas.declaration(id) else {
            var gone = Inspection(kind: "Declaration", title: title, subtitle: id)
            gone.note = "The atlas no longer has this."
            return gone
        }
        var out = Inspection(kind: Property.name(found.kind).label, title: found.name)
        if !found.file.isEmpty { out.subtitle = found.line > 0 ? "\(found.file):\(found.line)" : found.file }
        out.note = found.summary
        out.properties = found.parties.map { party -> Property in
            // What ties it stands before it as the source writes it, where the source writes anything.
            let label = party.how.isEmpty ? party.title : party.how
            let help = !party.fault.isEmpty ? party.fault : party.how.isEmpty ? "" : "How the source shows it"
            var row = Property(id: party.id, label: party.how, value: .string(party.title), kind: .readout, help: help, group: party.role)
            if let ref = party.ref {
                row = Property(
                    id: party.id, label: label, value: .null, kind: .reference(ObjectRef(ref.editor, ref.kind, ref.key, title: party.title)), help: help, group: party.role)
            }
            if !party.fault.isEmpty {
                row.mark = Theme.amber
                row.origin = party.fault
            }
            return row
        }
        if !found.members.isEmpty { out.extra = AnyView(DeclarationMembers(members: found.members)) }
        if !found.file.isEmpty {
            out.actions = [
                InspectionAction(id: "Source", symbol: "chevron.left.forwardslash.chevron.right") { [weak self] in
                    self?.edit(found.file, line: found.line > 0 ? found.line : nil)
                }
            ]
        }
        return out
    }
}
