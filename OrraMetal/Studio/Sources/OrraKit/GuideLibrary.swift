import Foundation

/// The text of the engine's manuals and the project's notes, kept so it can be searched and read a section
/// at a time. There are fifteen megabytes of them, so each file is read once and again only when it changes, and
/// a search runs over bytes: lower-case copies made when the file is read, scanned with memmem.
public final class GuideLibrary: @unchecked Sendable {
    /// A section that holds what was searched for.
    public struct Passage: Sendable, Equatable, Identifiable {
        /// Repository-relative path of the guide.
        public let path: String
        public let guide: String
        /// The section's heading, and the line it is on, which is how the place is linked to.
        public let section: String
        public let line: Int
        /// The line of the section that holds most of the words.
        public let text: String
        public let score: Int
        public var id: String { path + "#\(line)" }
    }

    /// Part of a guide: one section with everything under it, or the guide's opening and outline.
    public struct Reading: Sendable, Equatable {
        public let guide: Guide
        public let heading: Guide.Heading?
        public let text: String
        /// The text stops early because the section is longer than was asked for.
        public let cut: Bool
        /// The headings under this one, so a long section can be read in parts.
        public let parts: [Guide.Heading]
    }

    private struct Volume {
        let guide: Guide
        let modified: Date
        let bytes: [UInt8]
        let lower: [UInt8]
        /// Where each line starts, with one more entry for the end of the text.
        let lines: [Int]
    }

    private let workspace: Workspace
    private let lock = NSLock()
    private var volumes: [String: Volume] = [:]
    private var checked = Date.distantPast
    private var shelf: [Guide] = []

    public init(workspace: Workspace) {
        self.workspace = workspace
    }

    /// Every guide, the manual's index first and the project's notes last. The directory is looked at again at most every few
    /// seconds, and only files that changed are read again.
    public func guides() -> [Guide] {
        lock.lock()
        defer { lock.unlock() }
        refresh()
        return shelf
    }

    /// A guide's whole text.
    public func text(of path: String) -> String? {
        lock.lock()
        defer { lock.unlock() }
        refresh()
        return volumes[path].map { String(decoding: $0.bytes, as: UTF8.self) }
    }

    private func refresh() {
        guard Date().timeIntervalSince(checked) > 3 else { return }
        checked = Date()
        var found: [String: Volume] = [:]
        for path in ([GuideCatalog.root] + GuideCatalog.notes).flatMap(documents) {
            let file = workspace.path(path)
            let modified = ((try? FileManager.default.attributesOfItem(atPath: file))?[.modificationDate] as? Date) ?? .distantPast
            if let known = volumes[path], known.modified == modified {
                found[path] = known
            } else if let data = FileManager.default.contents(atPath: file) {
                found[path] = GuideLibrary.volume(path: path, bytes: [UInt8](data), modified: modified)
            }
        }
        shelf = GuideCatalog.ordered(found.values.map(\.guide), index: found[GuideCatalog.index].map { String(decoding: $0.bytes, as: UTF8.self) } ?? "")
        volumes = found
    }

    /// The documents in a folder, or the one document a place names.
    private func documents(at place: String) -> [String] {
        if place.hasSuffix(".md") { return FileManager.default.fileExists(atPath: workspace.path(place)) ? [place] : [] }
        guard let walker = FileManager.default.enumerator(atPath: workspace.path(place)) else { return [] }
        return walker.compactMap { $0 as? String }.filter { $0.hasSuffix(".md") }.map { place + "/" + $0 }
    }

    private static func volume(path: String, bytes: [UInt8], modified: Date) -> Volume {
        // Only the ASCII letters are folded, so every offset in one copy is the same in the other.
        let lower = bytes.map { $0 >= 0x41 && $0 <= 0x5a ? $0 + 0x20 : $0 }
        var lines = [0]
        for (index, byte) in bytes.enumerated() where byte == 0x0a { lines.append(index + 1) }
        lines.append(bytes.count)
        return Volume(
            guide: GuideCatalog.guide(path: path, text: String(decoding: bytes, as: UTF8.self)), modified: modified, bytes: bytes, lower: lower,
            lines: lines)
    }

    // MARK: Searching

    /// The sections that hold every word, best first. A word may also be in a heading above the
    /// section or in the guide's title, as long as one of them is in the section itself.
    /// `within` keeps to guides whose path or title contains it.
    public func find(_ query: String, within: String? = nil, limit: Int = 12) -> [Passage] {
        let phrase = Array(query.lowercased().trimmingCharacters(in: .whitespaces).utf8)
        let words = query.lowercased().split(whereSeparator: \.isWhitespace).map { Array($0.utf8) }.filter { !$0.isEmpty }
        guard !words.isEmpty else { return [] }
        lock.lock()
        refresh()
        let wanted = within?.lowercased()
        let searched = shelf.compactMap { volumes[$0.path] }.filter { volume in
            wanted.map { volume.guide.path.lowercased().contains($0) || volume.guide.title.lowercased().contains($0) } ?? true
        }
        lock.unlock()

        let results = Collected()
        DispatchQueue.concurrentPerform(iterations: searched.count) { index in
            let found = GuideLibrary.passages(in: searched[index], words: words, phrase: words.count > 1 ? phrase : [])
            if !found.isEmpty { results.add(found.map { (index, $0) }) }
        }
        return results.sorted().prefix(max(limit, 0)).map { $0 }
    }

    private final class Collected: @unchecked Sendable {
        private let lock = NSLock()
        private var items: [(order: Int, passage: Passage)] = []
        func add(_ more: [(Int, Passage)]) {
            lock.lock()
            items += more
            lock.unlock()
        }
        func sorted() -> [Passage] {
            items.sorted { first, second in
                first.passage.score != second.passage.score
                    ? first.passage.score > second.passage.score : (first.order, first.passage.line) < (second.order, second.passage.line)
            }.map(\.passage)
        }
    }

    private static func passages(in volume: Volume, words: [[UInt8]], phrase: [UInt8]) -> [Passage] {
        let whole = 0..<volume.lower.count
        guard words.allSatisfy({ count($0, in: volume.lower, whole, most: 1) > 0 }) else { return [] }
        let headings = volume.guide.headings
        let title = Array(volume.guide.title.lowercased().utf8)
        var above: [(level: Int, text: [UInt8])] = []
        var out: [Passage] = []
        for (index, heading) in headings.enumerated() {
            above.removeAll { $0.level >= heading.level }
            let last = index + 1 < headings.count ? headings[index + 1].line : volume.lines.count - 1
            let range = volume.lines[heading.line]..<volume.lines[min(last, volume.lines.count - 1)]
            let own = Array(heading.text.lowercased().utf8)
            var score = 0
            var inside = 0
            var complete = true
            for word in words {
                let times = count(word, in: volume.lower, range, most: 6)
                if times > 0 {
                    inside += 1
                    score += times
                    if count(word, in: own, 0..<own.count, most: 1) > 0 { score += 12 }
                } else if count(word, in: title, 0..<title.count, most: 1) > 0 || above.contains(where: { count(word, in: $0.text, 0..<$0.text.count, most: 1) > 0 }) {
                    score += 3
                } else {
                    complete = false
                    break
                }
            }
            above.append((heading.level, own))
            guard complete, inside > 0 else { continue }
            if !phrase.isEmpty, count(phrase, in: volume.lower, range, most: 1) > 0 { score += 20 }
            out.append(Passage(
                path: volume.guide.path, guide: volume.guide.title, section: heading.text, line: heading.line,
                text: bestLine(in: volume, from: heading.line, to: last, words: words), score: score))
        }
        return out
    }

    /// The line of a section that holds most of the words, without its Markdown marks.
    private static func bestLine(in volume: Volume, from: Int, to: Int, words: [[UInt8]]) -> String {
        var best = from
        var most = -1
        for line in from..<max(to, from + 1) where line + 1 < volume.lines.count {
            let range = volume.lines[line]..<volume.lines[line + 1]
            // The heading is shown beside the line, so a line of the text is worth more than it.
            let held = words.reduce(0) { $0 + (count($1, in: volume.lower, range, most: 1) > 0 ? 2 : 0) } - (line == from ? 1 : 0)
            if held > most { (best, most) = (line, held) }
        }
        let raw = String(decoding: volume.bytes[volume.lines[best]..<volume.lines[best + 1]], as: UTF8.self)
        let plain = GuideCatalog.plain(raw.trimmingCharacters(in: CharacterSet(charactersIn: " \t\r\n#>-*|")))
        guard plain.count > 240 else { return plain }
        // Cut around the first word found, so what was searched for is in what is shown.
        let lowered = plain.lowercased()
        let found = words.compactMap { lowered.range(of: String(decoding: $0, as: UTF8.self)) }.map { lowered.distance(from: lowered.startIndex, to: $0.lowerBound) }.min() ?? 0
        let start = max(0, min(found - 60, plain.count - 240))
        return (start > 0 ? "…" : "") + String(plain.dropFirst(start).prefix(240)) + (start + 240 < plain.count ? "…" : "")
    }

    /// How often a run of bytes occurs, counting no further than `most`.
    private static func count(_ needle: [UInt8], in hay: [UInt8], _ range: Range<Int>, most: Int) -> Int {
        guard !needle.isEmpty, range.count >= needle.count else { return 0 }
        return hay.withUnsafeBytes { raw in
            guard let base = raw.baseAddress else { return 0 }
            var times = 0
            var at = range.lowerBound
            while times < most, let hit = memmem(base + at, range.upperBound - at, needle, needle.count) {
                times += 1
                at = base.distance(to: UnsafeRawPointer(hit)) + needle.count
            }
            return times
        }
    }

    // MARK: Reading

    /// The guide a name means: its path, the end of its path, its file name or its title.
    public func guide(named name: String) -> Guide? {
        let all = guides()
        let wanted = name.lowercased()
        if let exact = all.first(where: { $0.path.lowercased() == wanted }) { return exact }
        let tail = "/" + (wanted.hasSuffix(".md") ? wanted : wanted + ".md")
        return all.first { $0.path.lowercased().hasSuffix(tail) } ?? all.first { $0.title.lowercased() == wanted }
            ?? all.first { $0.title.lowercased().contains(wanted) }
    }

    /// One section, found by its heading or by the line its heading is on, with everything under
    /// it. With neither, the guide's opening; its parts are then the whole outline.
    public func read(_ guide: Guide, section: String? = nil, line: Int? = nil, limit: Int = 12_000) -> Reading? {
        lock.lock()
        refresh()
        let held = volumes[guide.path]
        lock.unlock()
        guard let volume = held else { return nil }
        let headings = volume.guide.headings
        var chosen: Int?
        if let line {
            // Any line inside a section finds that section.
            chosen = headings.lastIndex { $0.line <= line }
        } else if let section {
            let wanted = section.lowercased()
            chosen = headings.firstIndex { $0.text.lowercased() == wanted } ?? headings.firstIndex { GuideCatalog.anchor($0.text) == wanted }
                ?? headings.firstIndex { $0.text.lowercased().contains(wanted) }
            if chosen == nil { return nil }
        }
        let end: Int
        let start: Int
        let parts: [Guide.Heading]
        if let chosen {
            let heading = headings[chosen]
            let next = headings[(chosen + 1)...].firstIndex { $0.level <= heading.level }
            start = heading.line
            end = next.map { headings[$0].line } ?? volume.lines.count - 1
            parts = Array(headings[(chosen + 1)..<(next ?? headings.count)])
        } else {
            start = 0
            end = headings.first { $0.level == 2 }?.line ?? volume.lines.count - 1
            parts = headings.filter { $0.level == 2 || $0.level == 3 }
        }
        // Whole lines, up to the limit.
        var stop = start
        while stop < end, volume.lines[stop + 1] - volume.lines[start] <= limit { stop += 1 }
        if stop == start { stop = min(start + 1, end) }
        let text = String(decoding: volume.bytes[volume.lines[start]..<volume.lines[stop]], as: UTF8.self)
        return Reading(
            guide: volume.guide, heading: chosen.map { headings[$0] }, text: text.trimmingCharacters(in: .newlines), cut: stop < end, parts: parts)
    }
}
