import Foundation

/// Something written down about the project: one of the engine's manuals, or a note kept beside the source
/// it is about. Each is a Markdown file.
public struct Guide: Identifiable, Sendable, Equatable {
    public struct Heading: Identifiable, Sendable, Equatable {
        public let level: Int
        public let text: String
        /// The line the heading is on, counted from zero. A place in a guide is linked to by its line.
        public let line: Int
        public var id: Int { line }
    }

    /// Repository-relative path, which identifies it.
    public let path: String
    public let title: String
    /// For a manual, the folder under Docs it is filed in, or "Manual" for those at the top. For a note,
    /// the part of the project it is about.
    public let group: String
    public let headings: [Heading]

    public var id: String { path }
    /// Whether it belongs to the engine's manual.
    public var isManual: Bool { path.hasPrefix(GuideCatalog.root + "/") }

    public init(path: String, title: String, group: String, headings: [Heading]) {
        self.path = path
        self.title = title
        self.group = group
        self.headings = headings
    }
}

/// A place in a guide.
public struct GuideSpot: Sendable, Equatable {
    public let path: String
    public let line: Int
    /// The guide's title.
    public let guide: String
    /// The heading at that place.
    public let heading: String
}

/// The engine's manuals and the project's notes as a catalog, read from the tree. A guide is found by its
/// title or any of its headings, and a module is tied to the first heading that names its file.
public enum GuideCatalog {
    public static let root = "OrraMetal/Engine/Docs"
    /// Where the project keeps notes of its own: what the game does with the engine, and the research behind it.
    public static let notes = ["OrraMetal/ARCHITECTURE.md", "OrraMetal/Game", "OrraMetal/Lighting", "OrraMetal/Studio/README.md"]
    /// The manual's index, which links to the guides in the order they are meant to be read.
    public static let index = root + "/README.md"

    /// A guide from its text.
    public static func guide(path: String, text: String) -> Guide {
        let headings = headings(in: text)
        let stem = ((path as NSString).lastPathComponent as NSString).deletingPathExtension
        // Every second manual begins with the engine's own name, which tells none of them apart in a list of them.
        let name = "OrraMetal "
        var title = headings.first { $0.level == 1 }?.text ?? stem
        if title.hasPrefix(name), title.count > name.count { title = title.dropFirst(name.count).prefix(1).uppercased() + title.dropFirst(name.count + 1) }
        return Guide(path: path, title: title, group: group(of: path), headings: headings)
    }

    static func group(of path: String) -> String {
        let folders = path.split(separator: "/").dropLast().map(String.init)
        if path.hasPrefix(root + "/") {
            let inside = folders.dropFirst(root.split(separator: "/").count)
            return inside.isEmpty ? "Manual" : inside.joined(separator: "/")
        }
        // "Docs" and "Research" only say that there is writing in them.
        let about = folders.dropFirst().filter { $0 != "Docs" && $0 != "Research" }.prefix(2)
        return about.isEmpty ? "Project" : about.joined(separator: " · ")
    }

    /// The manual in the order its index gives, with what the index leaves out after it, and then the notes.
    public static func ordered(_ guides: [Guide], index text: String = "") -> [Guide] {
        var places: [String: Int] = [index: -1]
        for (at, path) in links(in: text, of: index).enumerated() where places[path] == nil { places[path] = at }
        // A folder stands where the first of its guides does, and stays together.
        var groups: [String: Int] = [:]
        for guide in guides { groups[guide.group] = min(groups[guide.group] ?? .max, places[guide.path] ?? .max) }
        func rank(_ guide: Guide) -> (Int, Int, String, Int, String) {
            let shelf = guide.path == index ? 0 : guide.isManual ? 1 : guide.group == "Project" ? 2 : 3
            return (shelf, guide.group == "Manual" ? -1 : groups[guide.group] ?? .max, guide.group, places[guide.path] ?? .max, guide.title)
        }
        return guides.map { (rank($0), $0) }.sorted { $0.0 < $1.0 }.map(\.1)
    }

    /// The documents a text links to, in the order they appear, each from the repository's root.
    static func links(in text: String, of document: String) -> [String] {
        text.components(separatedBy: "](").dropFirst().compactMap { rest in
            let link = rest.prefix { $0 != ")" && $0 != "#" && $0 != " " && $0 != "\n" }
            return link.hasSuffix(".md") ? resolve(String(link), from: document) : nil
        }
    }

    /// Where a link in a document leads, from the repository's root: "../Combat/Stagger.md" in a guide of
    /// Docs/AI is in Docs/Combat.
    public static func resolve(_ link: String, from document: String) -> String {
        guard !link.hasPrefix("/") else { return link }
        var parts = document.split(separator: "/").dropLast().map(String.init)
        for part in link.split(separator: "/") where part != "." {
            if part == "..", !parts.isEmpty, parts.last != ".." { parts.removeLast() } else { parts.append(String(part)) }
        }
        return (document.hasPrefix("/") ? "/" : "") + parts.joined(separator: "/")
    }

    /// The headings of a Markdown text. Lines inside a fenced block are code, whatever they start with.
    public static func headings(in text: String) -> [Guide.Heading] {
        var out: [Guide.Heading] = []
        // The mark that opened the block being read, which is also what closes it. A block inside a
        // list item is indented.
        var fence: Substring?
        for (index, raw) in text.split(separator: "\n", omittingEmptySubsequences: false).enumerated() {
            let start = raw.drop { $0 == " " }
            if let open = fence {
                if start.hasPrefix(open) { fence = nil }
                continue
            }
            if start.hasPrefix("```") || start.hasPrefix("~~~") {
                fence = start.prefix(3)
                continue
            }
            guard raw.hasPrefix("#") else { continue }
            let level = raw.prefix { $0 == "#" }.count
            guard level <= 6, raw.dropFirst(level).hasPrefix(" ") else { continue }
            out.append(Guide.Heading(level: level, text: plain(String(raw.dropFirst(level))), line: index))
        }
        return out
    }

    /// A heading as it reads, without the marks Markdown puts around emphasis and code.
    public static func plain(_ text: String) -> String {
        var out = text.trimmingCharacters(in: .whitespaces)
        while out.hasSuffix("#") { out.removeLast() }
        for mark in ["**", "__", "`"] { out = out.replacingOccurrences(of: mark, with: "") }
        return out.trimmingCharacters(in: .whitespaces)
    }

    /// Where each module is written about: the first heading that names it in code type, such as
    /// "Typed CVars (`Console.hpp`)". Keyed by the module's name.
    public static func modules(in guides: [Guide], text: (Guide) -> String?) -> [String: GuideSpot] {
        var out: [String: GuideSpot] = [:]
        for guide in guides {
            guard let body = text(guide) else { continue }
            let lines = body.split(separator: "\n", omittingEmptySubsequences: false)
            for heading in guide.headings where lines.indices.contains(heading.line) {
                for name in named(in: String(lines[heading.line])) where out[name] == nil {
                    out[name] = GuideSpot(path: guide.path, line: heading.line, guide: guide.title, heading: heading.text)
                }
            }
        }
        return out
    }

    /// The identifiers a line puts in code type: "`GpuVfxPipeline::encodeParticleStep`" names
    /// GpuVfxPipeline, "`Console.hpp`" names Console.
    static func named(in line: String) -> [String] {
        var out: [String] = []
        let parts = line.split(separator: "`", omittingEmptySubsequences: false)
        // Every second part is inside a pair of backticks.
        for index in stride(from: 1, to: parts.count, by: 2) {
            var token = String(parts[index])
            if let scope = token.range(of: "::", options: .backwards), token.first?.isLowercase == true {
                token = String(token[scope.upperBound...])
            }
            let name = token.prefix { $0.isLetter || $0.isNumber || $0 == "_" }
            if name.count > 2, name.first?.isUppercase == true { out.append(String(name)) }
        }
        return out
    }

    /// The anchor GitHub gives a heading, which is how one guide links into another.
    public static func anchor(_ heading: String) -> String {
        var out = ""
        for character in heading.lowercased() {
            if character.isLetter || character.isNumber || character == "-" || character == "_" {
                out.append(character)
            } else if character == " " {
                out.append("-")
            }
        }
        return out
    }
}
