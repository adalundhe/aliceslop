import Foundation
import OrraKit

/// One thing the field over the systems list can find: a system, one of its parts, a module, a lab, a guide or a
/// section of one, a preset. Its words are kept in lower case, because every keystroke looks through all of them.
struct Findable: Identifiable, Equatable {
    /// What sort of thing it is. The order is the one sorts are listed in when they answer equally well.
    enum Kind: Int, CaseIterable {
        case system
        case part
        case module
        case lab
        case guide
        case section
        case preset

        /// The short heading its finds are listed under.
        var heading: String {
            switch self {
            case .system, .part, .module: return "Systems"
            case .lab: return "Labs"
            case .guide, .section: return "Guides"
            case .preset: return "Presets"
            }
        }

        var symbol: String {
            switch self {
            case .system, .part, .module: return Editor.systems.symbol
            case .lab: return "flask"
            case .guide, .section: return "book"
            case .preset: return "slider.horizontal.3"
            }
        }
    }

    let kind: Kind
    let title: String
    /// Said quietly beside it: where it belongs.
    let note: String
    /// What it is, in a sentence, for its tooltip.
    let help: String
    let ref: ObjectRef
    /// The title in lower case, as it is written and with its words apart, so "ParallelSolver" is found by
    /// "parallelsol" and by "parallel solver" alike.
    let written: String
    let spaced: String
    /// Both, and whatever else it is found by: a module's purpose, a lab's summary, a preset's tags. Kept as
    /// bytes, since most things are turned away here and that is done for every one of them at every keystroke.
    let all: [UInt8]
    /// How long the title is. Of two answers as good as each other the shorter comes first.
    let length: Int

    var id: String { ref.id }

    init(_ kind: Kind, _ title: String, note: String = "", more: String = "", help: String = "", ref: ObjectRef) {
        self.kind = kind
        self.title = title
        self.note = note
        self.help = help
        self.ref = ref
        written = title.lowercased()
        spaced = SystemsFinder.words(title).joined(separator: " ")
        all = Array((written + " " + spaced + " " + more.lowercased()).utf8)
        length = title.count
    }
}

extension Findable {
    /// A preset, found by its title, its tags and what it is filed under. Its reference's key is the preset's id.
    init(_ preset: Preset) {
        self.init(
            .preset, preset.title, note: preset.domain.isEmpty ? preset.category : preset.domain,
            more: preset.tags.joined(separator: " ") + " " + preset.domain + " " + preset.category, help: preset.summary,
            ref: ObjectRef(.systems, "preset", preset.id, title: preset.title))
    }
}

/// Finds things by what is typed, and says which answer best. The same ranking serves every sort of thing, so
/// one field can look through all of them at once.
enum SystemsFinder {
    /// What was found of one sort, all of it, best first.
    struct Section: Identifiable, Equatable {
        let heading: String
        let found: [Findable]
        var id: String { heading }
    }

    /// A name's words in lower case: "TgsSoftCcdSolver", "tgs_soft-ccd solver" and "Tgs · Soft CCD solver" are
    /// all tgs, soft, ccd, solver. Capitals are told apart the way the engine's own config mirror tells them.
    static func words(_ text: String) -> [String] {
        text.split(whereSeparator: { !($0.isLetter || $0.isNumber) }).flatMap { run in
            SystemsCatalog.snake(String(run)).split(separator: "_").map(String.init)
        }
    }

    /// What was typed, made ready to be looked for in a great many things.
    struct Query {
        /// The words typed, in lower case. A setting is written "max_clients" in its file, so an underscore parts
        /// words as a space does.
        let words: [String]
        fileprivate let bytes: [[UInt8]]
        fileprivate let phrase: String

        init(_ text: String) {
            words = text.lowercased().split(whereSeparator: { $0.isWhitespace || $0 == "_" }).map(String.init)
            bytes = words.map { Array($0.utf8) }
            phrase = words.joined(separator: " ")
        }

        /// Whether nothing was asked for: nothing typed, or only spaces.
        var isEmpty: Bool { words.isEmpty }
    }

    /// How well a thing answers what was typed, lower being better, or nil when a typed word is nowhere in it:
    /// 0 its name is what was typed, 1 its name starts with it, 2 every typed word starts one of its name's
    /// words, 3 every typed word is in its name, 4 every typed word is in its name or in what else it is
    /// found by.
    static func rank(_ item: Findable, for query: Query) -> Int? {
        guard !query.isEmpty, query.bytes.allSatisfy({ holds(item.all, $0) }) else { return nil }
        if item.written == query.phrase || item.spaced == query.phrase { return 0 }
        if item.written.hasPrefix(query.phrase) || item.spaced.hasPrefix(query.phrase) { return 1 }
        let words = item.spaced.split(separator: " ")
        if query.words.allSatisfy({ typed in words.contains { $0.hasPrefix(typed) } }) { return 2 }
        return query.words.allSatisfy { item.written.contains($0) || item.spaced.contains($0) } ? 3 : 4
    }

    /// Whether a run of bytes is somewhere in another.
    private static func holds(_ hay: [UInt8], _ needle: [UInt8]) -> Bool {
        hay.withUnsafeBytes { raw in raw.baseAddress.map { memmem($0, raw.count, needle, needle.count) != nil } ?? false }
    }

    /// Everything that answers what was typed, under the heading of its sort. The sorts stand in the order of
    /// their best answer, and within one the better answer, the wider sort and the shorter name come first.
    static func find<Items: Sequence>(_ text: String, among items: Items) -> [Section] where Items.Element == Findable {
        let query = Query(text)
        guard !query.isEmpty else { return [] }
        var ranked: [(item: Findable, rank: Int)] = []
        for item in items {
            if let rank = rank(item, for: query) { ranked.append((item, rank)) }
        }
        ranked.sort { first, second in
            (first.rank, first.item.kind.rawValue, first.item.length, first.item.title) < (second.rank, second.item.kind.rawValue, second.item.length, second.item.title)
        }
        var order: [String] = []
        var held: [String: [Findable]] = [:]
        for entry in ranked {
            let heading = entry.item.kind.heading
            if held[heading] == nil { order.append(heading) }
            held[heading, default: []].append(entry.item)
        }
        return order.map { Section(heading: $0, found: held[$0] ?? []) }
    }
}

extension Studio {
    /// What tells one reading of the tree from the next, for whatever is made once from all of it.
    private var readStamp: String {
        "\(systems.groups.count)/\(systems.modules.count)/\(systems.areas.count)/\(systems.presets.count)/\(systems.guides.count)"
    }

    /// Everything of the engine's and the game's that is found by name: the systems, their parts and modules,
    /// the presets, and the guides with their sections. Several thousand entries that change only when the tree
    /// is read again, so they are made once, for the field over the systems list and for the search at the top.
    func findables() -> [Findable] {
        let stamp = readStamp
        if let known = systems.found, known.stamp == stamp { return known.items }
        var out = systems.groups.map { group in
            Findable(.system, group.name, note: group.layer, ref: ObjectRef(.systems, "system", group.id, title: group.name))
        }
        // A part with a name of its own; the one at the top of a system is found as the system.
        for area in systems.areas where area.directory.contains("/") {
            out.append(Findable(.part, area.title, note: SystemsStore.top(area.directory, in: area.layer), ref: area.ref))
        }
        for module in systems.modules {
            out.append(Findable(
                .module, module.name, note: module.directory.isEmpty ? module.layer : module.directory, more: module.purpose, help: module.purpose,
                ref: ObjectRef(.systems, "module", module.path, title: module.name)))
        }
        out += systems.presets.map { Findable($0) }
        for guide in systems.guides {
            out.append(Findable(.guide, guide.title, note: guide.group, ref: ObjectRef(.systems, "guide", guide.path, title: guide.title)))
            for heading in guide.headings where heading.level == 2 || heading.level == 3 {
                out.append(Findable(
                    .section, heading.text, note: guide.title, help: guide.title, ref: ObjectRef(.systems, "guide", guide.path + "#\(heading.line)", title: guide.title)))
            }
        }
        systems.found = (stamp, out)
        return out
    }

    /// The same things, as the search at the top of the window lists them.
    func searchSystems() -> [SearchResult] {
        let stamp = readStamp
        if let known = systems.searched, known.stamp == stamp { return known.results }
        let out = findables().map { item -> SearchResult in
            let kind: String
            switch item.kind {
            case .system: kind = "System · " + item.note
            case .part: kind = "Part · " + item.note
            case .module, .lab: kind = item.note
            case .preset: kind = "Preset · " + item.note
            case .guide: kind = "Guide"
            case .section: kind = "Guide · " + item.note
            }
            return SearchResult(id: "found-" + item.id, title: item.title, kind: kind, symbol: item.kind.symbol) { [navigator] in navigator.open(item.ref) }
        }
        systems.searched = (stamp, out)
        return out
    }
}
