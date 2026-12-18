import AppKit
import CoreText
import OrraKit
import SwiftUI

/// Text broken into lines and measured once, so what is laid out and what is drawn cannot differ.
struct DiagramText: Equatable {
    let lines: [String]
    let widths: [CGFloat]
    let font: NSFont
    let lineHeight: CGFloat
    let size: CGSize

    init(_ text: String, font: NSFont, width: CGFloat) {
        var lines: [String] = []
        var widths: [CGFloat] = []
        for paragraph in text.split(separator: "\n", omittingEmptySubsequences: false).map(String.init) where !(paragraph.isEmpty && text.isEmpty) {
            let line = NSAttributedString(string: paragraph, attributes: [.font: font])
            let setter = CTTypesetterCreateWithAttributedString(line)
            let length = line.length
            var start = 0
            repeat {
                let count = length == 0 ? 0 : max(1, CTTypesetterSuggestLineBreak(setter, start, Double(width)))
                let part = (paragraph as NSString).substring(with: NSRange(location: start, length: count)).trimmingCharacters(in: .whitespaces)
                let measured = CTLineCreateWithAttributedString(NSAttributedString(string: part, attributes: [.font: font]))
                lines.append(part)
                widths.append(CGFloat(CTLineGetTypographicBounds(measured, nil, nil, nil)))
                start += count
            } while start < length
        }
        self.lines = lines
        self.widths = widths
        self.font = font
        lineHeight = ceil(font.ascender - font.descender + font.leading) + 1
        size = CGSize(width: ceil(widths.max() ?? 0), height: lineHeight * CGFloat(lines.count))
    }

    /// Studio's own typefaces at the sizes diagrams use, or the system's when they are not there.
    static func face(_ name: String, _ size: CGFloat) -> NSFont {
        NSFont(name: name, size: size) ?? .systemFont(ofSize: size, weight: name.hasSuffix("Bold") ? .bold : name.hasSuffix("Medium") ? .medium : .regular)
    }
}

// MARK: - Boxes joined by lines

/// Where everything in a flow diagram goes. Boxes are put in layers by what leads to what, ordered
/// inside each layer so that few lines cross, and lined up with what they are joined to. A group is
/// laid out on its own first and then takes part in its surroundings as one box, so nothing that is
/// outside a group is ever drawn over it.
struct FlowPlan: Equatable {
    struct Route: Equatable {
        let link: Int
        var points: [CGPoint]
        var label: CGRect?
    }

    private(set) var nodes: [String: CGRect] = [:]
    private(set) var groups: [String: CGRect] = [:]
    private(set) var routes: [Route] = []
    private(set) var size = CGSize.zero

    /// One group's inside, or the whole diagram, with its own corner as the origin.
    private struct Block {
        var size = CGSize.zero
        var nodes: [String: CGRect] = [:]
        var groups: [String: CGRect] = [:]
        var bends: [Int: [CGPoint]] = [:]
        var labels: [Int: CGRect] = [:]
        var reversed: Set<Int> = []

        mutating func take(_ other: Block, at origin: CGPoint) {
            for (id, frame) in other.nodes { nodes[id] = frame.offsetBy(dx: origin.x, dy: origin.y) }
            for (id, frame) in other.groups { groups[id] = frame.offsetBy(dx: origin.x, dy: origin.y) }
            for (id, points) in other.bends { bends[id] = points.map { CGPoint(x: $0.x + origin.x, y: $0.y + origin.y) } }
            for (id, frame) in other.labels { labels[id] = frame.offsetBy(dx: origin.x, dy: origin.y) }
            reversed.formUnion(other.reversed)
        }
    }

    static let groupInset: CGFloat = 16
    static let groupTitle: CGFloat = 30

    private let diagram: FlowDiagram
    private let sizes: [String: CGSize]
    private let labels: [Int: CGSize]
    private let titles: [String: CGFloat]
    /// For each thing, the groups it is inside of, the innermost first.
    private var inside: [String: [String]] = [:]

    /// `sizes` are the boxes' sizes, `labels` the sizes of the words on the lines, `titles` the
    /// widths of the groups' names.
    init(_ diagram: FlowDiagram, sizes: [String: CGSize], labels: [Int: CGSize], titles: [String: CGFloat]) {
        self.diagram = diagram
        self.sizes = sizes
        self.labels = labels
        self.titles = titles
        let parents = Dictionary(diagram.groups.map { ($0.id, $0.parent) }, uniquingKeysWith: { first, _ in first })
        func chain(_ start: String?) -> [String] {
            var out: [String] = []
            var at = start
            while let group = at, !out.contains(group) {
                out.append(group)
                at = parents[group] ?? nil
            }
            return out
        }
        for node in diagram.nodes { inside[node.id] = chain(node.group) }
        for group in diagram.groups { inside[group.id] = chain(group.parent) }

        let whole = arrange(nil)
        nodes = whole.nodes
        groups = whole.groups
        size = whole.size
        routes = route(whole)
    }

    /// The thing directly inside `scope` that holds this one, or nil when it is not in there.
    private func holder(of id: String, in scope: String?) -> String? {
        let chain = inside[id] ?? []
        guard let scope else { return chain.last ?? id }
        guard let at = chain.firstIndex(of: scope) else { return nil }
        return at == 0 ? id : chain[at - 1]
    }

    private struct Vertex {
        var rank: Int
        /// Its extent across the layer, and along the flow.
        var across: CGFloat
        var along: CGFloat
        var item: Int?
        var link: Int?
    }

    private func arrange(_ scope: String?) -> Block {
        var block = Block()
        var ids: [String] = []
        var extents: [CGSize] = []
        var inner: [String: Block] = [:]
        for node in diagram.nodes where (node.group ?? nil) == scope {
            ids.append(node.id)
            extents.append(sizes[node.id] ?? CGSize(width: 60, height: 30))
        }
        for group in diagram.groups where group.parent == scope && group.id != scope {
            let content = arrange(group.id)
            inner[group.id] = content
            ids.append(group.id)
            extents.append(CGSize(
                width: max(content.size.width, titles[group.id] ?? 0) + FlowPlan.groupInset * 2,
                height: content.size.height + FlowPlan.groupTitle + FlowPlan.groupInset))
        }
        guard !ids.isEmpty else { return block }
        let index = Dictionary(ids.enumerated().map { ($0.element, $0.offset) }, uniquingKeysWith: { first, _ in first })

        // The lines whose ends are two different things in here.
        var edges: [(from: Int, to: Int, link: Int)] = []
        for (number, link) in diagram.links.enumerated() {
            guard let from = holder(of: link.from, in: scope).flatMap({ index[$0] }), let to = holder(of: link.to, in: scope).flatMap({ index[$0] }),
                from != to
            else { continue }
            edges.append((from, to, number))
        }

        var origins = Array(repeating: CGPoint.zero, count: ids.count)
        if edges.isEmpty {
            block.size = FlowPlan.wrapped(extents, into: &origins)
        } else {
            layered(extents, edges, &origins, &block)
        }
        for (at, id) in ids.enumerated() {
            let frame = CGRect(origin: origins[at], size: extents[at])
            if let content = inner[id] {
                let slack = (frame.width - FlowPlan.groupInset * 2 - content.size.width) / 2
                block.take(content, at: CGPoint(x: frame.minX + FlowPlan.groupInset + slack, y: frame.minY + FlowPlan.groupTitle))
                block.groups[id] = frame
            } else {
                block.nodes[id] = frame
            }
        }
        return block
    }

    /// Boxes that nothing joins, set in rows.
    private static func wrapped(_ extents: [CGSize], into origins: inout [CGPoint]) -> CGSize {
        let limit = max(640, extents.map(\.width).max() ?? 0)
        var at = CGPoint.zero
        var row: CGFloat = 0
        var size = CGSize.zero
        for (index, extent) in extents.enumerated() {
            if at.x > 0, at.x + extent.width > limit {
                at = CGPoint(x: 0, y: at.y + row + 14)
                row = 0
            }
            origins[index] = at
            size.width = max(size.width, at.x + extent.width)
            row = max(row, extent.height)
            at.x += extent.width + 16
            size.height = max(size.height, at.y + row)
        }
        return size
    }

    private func layered(_ extents: [CGSize], _ edges: [(from: Int, to: Int, link: Int)], _ origins: inout [CGPoint], _ block: inout Block) {
        let count = extents.count
        let horizontal = diagram.horizontal

        // A line that would close a loop is turned round while the layers are found.
        var readers: [[Int]] = Array(repeating: [], count: count)
        for (number, edge) in edges.enumerated() { readers[edge.from].append(number) }
        var state = Array(repeating: 0, count: count)
        var turned = Set<Int>()
        func visit(_ at: Int) {
            state[at] = 1
            for number in readers[at] {
                let next = edges[number].to
                if state[next] == 1 { turned.insert(number) } else if state[next] == 0 { visit(next) }
            }
            state[at] = 2
        }
        let entered = Set(edges.map(\.to))
        for at in 0..<count where !entered.contains(at) && state[at] == 0 { visit(at) }
        for at in 0..<count where state[at] == 0 { visit(at) }
        let down = edges.enumerated().map { number, edge in turned.contains(number) ? (from: edge.to, to: edge.from) : (from: edge.from, to: edge.to) }
        for number in turned { block.reversed.insert(edges[number].link) }

        // Words on a line get a layer of their own between the boxes, so they cover nothing.
        let span = edges.contains { labels[$0.link] != nil } ? 2 : 1
        var waiting = Array(repeating: 0, count: count)
        var leads: [[Int]] = Array(repeating: [], count: count)
        for (number, edge) in down.enumerated() {
            waiting[edge.to] += 1
            leads[edge.from].append(number)
        }
        var rank = Array(repeating: 0, count: count)
        var ready = (0..<count).filter { waiting[$0] == 0 }
        while let at = ready.first {
            ready.removeFirst()
            for number in leads[at] {
                let next = down[number].to
                rank[next] = max(rank[next], rank[at] + span)
                waiting[next] -= 1
                if waiting[next] == 0 { ready.append(next) }
            }
        }
        // What nothing leads to sits just before the first thing it leads to.
        let reached = Set(down.map(\.to))
        for at in 0..<count where !reached.contains(at) {
            if let first = leads[at].map({ rank[down[$0].to] }).min() { rank[at] = first - span }
        }

        var vertices = (0..<count).map { at in
            Vertex(rank: rank[at], across: horizontal ? extents[at].height : extents[at].width, along: horizontal ? extents[at].width : extents[at].height, item: at)
        }
        var after: [[Int]] = Array(repeating: [], count: count)
        var before: [[Int]] = Array(repeating: [], count: count)
        var strands: [Int: [Int]] = [:]
        func join(_ first: Int, _ second: Int) {
            after[first].append(second)
            before[second].append(first)
        }
        for (number, edge) in down.enumerated() {
            var last = edge.from
            let middle = (rank[edge.from] + rank[edge.to]) / 2
            for layer in (rank[edge.from] + 1)..<max(rank[edge.to], rank[edge.from] + 1) {
                let words = layer == middle ? labels[edges[number].link] : nil
                vertices.append(Vertex(
                    rank: layer, across: words.map { horizontal ? $0.height + 4 : $0.width + 8 } ?? 2, along: words.map { horizontal ? $0.width + 12 : $0.height + 4 } ?? 0,
                    link: number))
                after.append([])
                before.append([])
                let made = vertices.count - 1
                strands[number, default: []].append(made)
                join(last, made)
                last = made
            }
            join(last, edge.to)
        }

        let lowest = vertices.map(\.rank).min() ?? 0
        let layers = (vertices.map(\.rank).max() ?? 0) - lowest + 1
        var rows: [[Int]] = Array(repeating: [], count: layers)
        var seen = Array(repeating: false, count: vertices.count)
        func walk(_ at: Int) {
            guard !seen[at] else { return }
            seen[at] = true
            rows[vertices[at].rank - lowest].append(at)
            for next in after[at] { walk(next) }
        }
        for at in vertices.indices where before[at].isEmpty { walk(at) }
        for at in vertices.indices { walk(at) }
        rows = FlowPlan.ordered(rows, after: after, before: before)

        // Across the layers: each thing as near the middle of what it is joined to as its neighbours allow.
        func gap(_ first: Int, _ second: Int) -> CGFloat {
            vertices[first].item != nil && vertices[second].item != nil ? (horizontal ? 18 : 26) : 16
        }
        var centre = Array(repeating: CGFloat(0), count: vertices.count)
        for row in rows {
            var at: CGFloat = 0
            for (place, vertex) in row.enumerated() {
                if place > 0 { at += gap(row[place - 1], vertex) }
                centre[vertex] = at + vertices[vertex].across / 2
                at += vertices[vertex].across
            }
            for vertex in row { centre[vertex] -= at / 2 }
        }
        for sweep in 0..<24 {
            let forward = sweep % 2 == 0
            for layer in forward ? Array(rows.indices) : rows.indices.reversed() {
                let row = rows[layer]
                let wishes = row.map { vertex -> CGFloat in
                    let near = sweep > 18 ? before[vertex] + after[vertex] : (forward ? before[vertex] : after[vertex])
                    return near.isEmpty ? centre[vertex] : near.reduce(0) { $0 + centre[$1] } / CGFloat(near.count)
                }
                var distances: [CGFloat] = []
                for place in row.indices.dropFirst() {
                    distances.append((vertices[row[place - 1]].across + vertices[row[place]].across) / 2 + gap(row[place - 1], row[place]))
                }
                for (place, at) in FlowPlan.settled(wishes, apart: distances).enumerated() { centre[row[place]] = at }
            }
        }

        // Along the flow: each layer as deep as its deepest box.
        let between: CGFloat = span == 2 ? 17 : (horizontal ? 52 : 38)
        var tops: [CGFloat] = []
        var depths: [CGFloat] = []
        var at: CGFloat = 0
        for row in rows {
            let depth = row.map { vertices[$0].along }.max() ?? 0
            tops.append(at)
            depths.append(depth)
            at += depth + between
        }
        let length = max(at - between, 0)
        let least = vertices.indices.map { centre[$0] - vertices[$0].across / 2 }.min() ?? 0
        let most = vertices.indices.map { centre[$0] + vertices[$0].across / 2 }.max() ?? 0
        func point(_ vertex: Int) -> CGPoint {
            let layer = vertices[vertex].rank - lowest
            var along = tops[layer] + depths[layer] / 2
            if diagram.backward { along = length - along }
            let across = centre[vertex] - least
            return horizontal ? CGPoint(x: along, y: across) : CGPoint(x: across, y: along)
        }
        for item in 0..<count {
            let middle = point(item)
            origins[item] = CGPoint(x: middle.x - extents[item].width / 2, y: middle.y - extents[item].height / 2)
        }
        for (number, strand) in strands {
            let link = edges[number].link
            let points = strand.map(point)
            block.bends[link] = turned.contains(number) ? points.reversed() : points
            if let words = labels[link], let vertex = strand.first(where: { vertices[$0].along > 0 }) {
                let middle = point(vertex)
                block.labels[link] = CGRect(x: middle.x - words.width / 2, y: middle.y - words.height / 2, width: words.width, height: words.height)
            }
        }
        block.size = horizontal ? CGSize(width: length, height: most - least) : CGSize(width: most - least, height: length)
    }

    /// Orders each layer by the average place of what it is joined to, back and forth, and keeps the
    /// order in which the fewest lines cross.
    private static func ordered(_ start: [[Int]], after: [[Int]], before: [[Int]]) -> [[Int]] {
        func crossings(_ rows: [[Int]]) -> Int {
            var total = 0
            for layer in rows.indices.dropLast() {
                let place = Dictionary(uniqueKeysWithValues: rows[layer + 1].enumerated().map { ($0.element, $0.offset) })
                let ends = rows[layer].flatMap { vertex in after[vertex].compactMap { place[$0] }.sorted() }
                for first in ends.indices { for second in ends.indices where second > first && ends[second] < ends[first] { total += 1 } }
            }
            return total
        }
        var rows = start
        var best = (rows: start, crossings: crossings(start))
        for sweep in 0..<10 where best.crossings > 0 {
            let forward = sweep % 2 == 0
            for layer in forward ? Array(rows.indices.dropFirst()) : rows.indices.dropLast().reversed() {
                let beside = rows[forward ? layer - 1 : layer + 1]
                let place = Dictionary(uniqueKeysWithValues: beside.enumerated().map { ($0.element, CGFloat($0.offset)) })
                let weighted = rows[layer].enumerated().map { offset, vertex -> (vertex: Int, weight: CGFloat, offset: Int) in
                    let near = (forward ? before[vertex] : after[vertex]).compactMap { place[$0] }
                    return (vertex, near.isEmpty ? CGFloat(offset) : near.reduce(0, +) / CGFloat(near.count), offset)
                }
                rows[layer] = weighted.sorted { ($0.weight, $0.offset) < ($1.weight, $1.offset) }.map(\.vertex)
            }
            let now = crossings(rows)
            if now < best.crossings { best = (rows, now) }
        }
        return best.rows
    }

    /// Places as near the wishes as they can be, in order and at least `apart` from one another:
    /// the least-squares answer, found by merging neighbours that would overlap.
    static func settled(_ wishes: [CGFloat], apart: [CGFloat]) -> [CGFloat] {
        guard !wishes.isEmpty else { return [] }
        var offsets: [CGFloat] = [0]
        for distance in apart { offsets.append(offsets[offsets.count - 1] + distance) }
        var runs: [(total: CGFloat, count: Int)] = []
        for (index, wish) in wishes.enumerated() {
            runs.append((wish - offsets[index], 1))
            while runs.count > 1, runs[runs.count - 2].total / CGFloat(runs[runs.count - 2].count) > runs[runs.count - 1].total / CGFloat(runs[runs.count - 1].count) {
                let last = runs.removeLast()
                runs[runs.count - 1].total += last.total
                runs[runs.count - 1].count += last.count
            }
        }
        var out: [CGFloat] = []
        for run in runs { for _ in 0..<run.count { out.append(run.total / CGFloat(run.count) + offsets[out.count]) } }
        return out
    }

    // MARK: Lines

    /// Where a line meets its box: on the side the flow leaves or enters by, with several lines
    /// spread along it in the order of where they go.
    private func route(_ whole: Block) -> [Route] {
        struct End: Hashable {
            let link: Int
            let first: Bool
        }
        let horizontal = diagram.horizontal
        func frame(_ id: String) -> CGRect? { whole.nodes[id] ?? whole.groups[id] }
        func across(_ point: CGPoint) -> CGFloat { horizontal ? point.y : point.x }

        var meeting: [String: [(end: End, toward: CGFloat)]] = [:]
        for (number, link) in diagram.links.enumerated() {
            guard let from = frame(link.from), let to = frame(link.to) else { continue }
            let bends = whole.bends[number] ?? []
            let onward = whole.reversed.contains(number) == diagram.backward
            meeting[link.from + (onward ? "|out" : "|in"), default: []].append(
                (End(link: number, first: true), across(bends.first ?? CGPoint(x: to.midX, y: to.midY))))
            meeting[link.to + (onward ? "|in" : "|out"), default: []].append(
                (End(link: number, first: false), across(bends.last ?? CGPoint(x: from.midX, y: from.midY))))
        }
        var shift: [End: CGFloat] = [:]
        for (key, ends) in meeting {
            let id = String(key[..<(key.lastIndex(of: "|") ?? key.endIndex)])
            guard let box = frame(id) else { continue }
            let shape = diagram.nodes.first { $0.id == id }?.shape
            // A pointed or round shape is met at its tip.
            if shape == .decision || shape == .circle || shape == .start || shape == .end { continue }
            let width = (horizontal ? box.height : box.width) * 0.7
            let step = ends.count > 1 ? min(22, width / CGFloat(ends.count - 1)) : 0
            for (place, entry) in ends.sorted(by: { $0.toward < $1.toward }).enumerated() {
                shift[entry.end] = (CGFloat(place) - CGFloat(ends.count - 1) / 2) * step
            }
        }
        return diagram.links.indices.compactMap { number in
            let link = diagram.links[number]
            guard let from = frame(link.from), let to = frame(link.to) else { return nil }
            let onward = whole.reversed.contains(number) == diagram.backward
            func meet(_ box: CGRect, leaving: Bool, _ end: End) -> CGPoint {
                let far = leaving == onward
                let aside = shift[end] ?? 0
                return horizontal
                    ? CGPoint(x: far ? box.maxX : box.minX, y: box.midY + aside) : CGPoint(x: box.midX + aside, y: far ? box.maxY : box.minY)
            }
            let points = [meet(from, leaving: true, End(link: number, first: true))] + (whole.bends[number] ?? [])
                + [meet(to, leaving: false, End(link: number, first: false))]
            return Route(link: number, points: points, label: whole.labels[number])
        }
    }

    static func == (first: FlowPlan, second: FlowPlan) -> Bool {
        first.nodes == second.nodes && first.groups == second.groups && first.routes == second.routes && first.size == second.size
    }
}

// MARK: - Sequences

/// Where everything in a sequence goes: the actors across, the steps down. The actors stand as far
/// apart as the words between them need.
struct SequencePlan: Equatable {
    struct Message: Equatable {
        let from: CGFloat
        let to: CGFloat
        let y: CGFloat
        let text: DiagramText
        let textCentre: CGPoint
        let dashed: Bool
        let lost: Bool
        let both: Bool
        let number: Int?
    }

    struct Note: Equatable {
        let frame: CGRect
        let text: DiagramText
    }

    struct Frame: Equatable {
        var rect: CGRect
        let kind: String
        let title: DiagramText
        var divides: [(y: CGFloat, title: DiagramText)] = []

        static func == (first: Frame, second: Frame) -> Bool {
            first.rect == second.rect && first.kind == second.kind && first.title == second.title && first.divides.map(\.y) == second.divides.map(\.y)
        }
    }

    private(set) var lanes: [CGFloat] = []
    private(set) var titles: [DiagramText] = []
    private(set) var messages: [Message] = []
    private(set) var notes: [Note] = []
    private(set) var frames: [Frame] = []
    private(set) var header: CGFloat = 0
    private(set) var bottom: CGFloat = 0
    private(set) var size = CGSize.zero

    init(_ sequence: SequenceDiagram) {
        let small = DiagramText.face("Roboto-Regular", 11.5)
        let bold = DiagramText.face("Roboto-Bold", 12)
        titles = sequence.actors.map { DiagramText($0.title, font: bold, width: 150) }
        header = (titles.map(\.size.height).max() ?? 14) + 18
        let count = sequence.actors.count
        guard count > 0 else { return }

        // How far apart the lanes must be for the words between them.
        var gaps = (0..<max(count - 1, 0)).map { max((titles[$0].size.width + titles[$0 + 1].size.width) / 2 + 44, 120) }
        var left: CGFloat = titles[0].size.width / 2 + 18
        var right: CGFloat = titles[count - 1].size.width / 2 + 18
        var texts: [Int: DiagramText] = [:]
        func widen(_ first: Int, _ last: Int, to need: CGFloat) {
            guard first < last else { return }
            let have = gaps[first..<last].reduce(0, +)
            if need > have { for index in first..<last { gaps[index] += (need - have) / CGFloat(last - first) } }
        }
        func beside(_ lane: Int, need: CGFloat) {
            if lane < count - 1 { gaps[lane] = max(gaps[lane], need) } else { right = max(right, need) }
        }
        for (index, step) in sequence.steps.enumerated() {
            switch step {
            case .message(let from, let to, let text, _, _, _) where from == to:
                let words = DiagramText(text, font: small, width: 210)
                texts[index] = words
                beside(from, need: words.size.width + 52)
            case .message(let from, let to, let text, _, _, _):
                let words = DiagramText(text, font: small, width: min(440, 230 * CGFloat(abs(to - from))))
                texts[index] = words
                widen(min(from, to), max(from, to), to: words.size.width + 34)
            case .note(let from, let to, let side, let text):
                guard from == to else { continue }
                let words = DiagramText(text, font: small, width: 220)
                texts[index] = words
                switch side {
                case .over:
                    let half = words.size.width / 2 + 24
                    if from > 0 { gaps[from - 1] = max(gaps[from - 1], half + 20) } else { left = max(left, half) }
                    beside(from, need: half + (from < count - 1 ? 20 : 0))
                case .right: beside(from, need: words.size.width + 46)
                case .left: if from > 0 { gaps[from - 1] = max(gaps[from - 1], words.size.width + 46) } else { left = max(left, words.size.width + 46) }
                }
            case .open(_, let title):
                texts[index] = DiagramText(title, font: small, width: 420)
            case .divide(let title):
                texts[index] = DiagramText(title, font: small, width: 420)
            case .close:
                continue
            }
        }
        // Frames reach a little past the lanes they go round.
        let nested = sequence.steps.reduce(into: (depth: 0, most: 0)) { out, step in
            if case .open = step { out.depth += 1; out.most = max(out.most, out.depth) }
            if case .close = step { out.depth -= 1 }
        }.most
        let margin = CGFloat(nested) * 10 + 6
        var x = left + margin
        for index in 0..<count {
            lanes.append(x)
            if index < count - 1 { x += gaps[index] }
        }

        var y = header + 20
        var number = 0
        var open: [(frame: Frame, low: CGFloat, high: CGFloat)] = []
        func touch(_ low: CGFloat, _ high: CGFloat) {
            guard !open.isEmpty else { return }
            open[open.count - 1].low = min(open[open.count - 1].low, low)
            open[open.count - 1].high = max(open[open.count - 1].high, high)
        }
        func close() {
            guard var last = open.popLast() else { return }
            if last.low > last.high { (last.low, last.high) = (lanes[0], lanes[count - 1]) }
            let width = max(last.high - last.low + 28, last.frame.title.size.width + 80)
            last.frame.rect = CGRect(x: last.low - 14, y: last.frame.rect.minY, width: width, height: y + 4 - last.frame.rect.minY)
            frames.append(last.frame)
            touch(last.frame.rect.minX + 6, last.frame.rect.maxX - 6)
            y += 16
        }
        for (index, step) in sequence.steps.enumerated() {
            let words = texts[index]
            switch step {
            case .message(let from, let to, _, let dashed, let lost, let both):
                guard let words else { continue }
                number += 1
                if from == to {
                    let height = max(words.size.height, 22)
                    messages.append(Message(
                        from: lanes[from], to: lanes[from], y: y, text: words, textCentre: CGPoint(x: lanes[from] + 38 + words.size.width / 2, y: y + height / 2),
                        dashed: dashed, lost: lost, both: both, number: sequence.numbered ? number : nil))
                    touch(lanes[from] - 6, lanes[from] + 40 + words.size.width)
                    y += height + 14
                } else {
                    y += words.size.height + 3
                    messages.append(Message(
                        from: lanes[from], to: lanes[to], y: y, text: words,
                        textCentre: CGPoint(x: (lanes[from] + lanes[to]) / 2, y: y - 3 - words.size.height / 2), dashed: dashed, lost: lost, both: both,
                        number: sequence.numbered ? number : nil))
                    touch(min(lanes[from], lanes[to]), max(lanes[from], lanes[to]))
                    y += 15
                }
            case .note(let from, let to, let side, let text):
                let rect: CGRect
                let shown: DiagramText
                if from == to, let words {
                    shown = words
                    let width = words.size.width + 24
                    let start = side == .over ? lanes[from] - width / 2 : side == .right ? lanes[from] + 12 : lanes[from] - 12 - width
                    rect = CGRect(x: start, y: y, width: width, height: words.size.height + 14)
                } else {
                    let width = lanes[to] - lanes[from] + 80
                    shown = DiagramText(text, font: small, width: width - 24)
                    rect = CGRect(x: lanes[from] - 40, y: y, width: width, height: shown.size.height + 14)
                }
                notes.append(Note(frame: rect, text: shown))
                touch(rect.minX, rect.maxX)
                y = rect.maxY + 14
            case .open(let kind, _):
                guard let words else { continue }
                y += 2
                open.append((Frame(rect: CGRect(x: 0, y: y, width: 0, height: 0), kind: kind, title: words), .infinity, -.infinity))
                y += max(words.size.height, 14) + 14
            case .divide:
                guard let words, !open.isEmpty else { continue }
                y += 4
                open[open.count - 1].frame.divides.append((y, words))
                y += max(words.size.height, 14) + 12
            case .close:
                close()
            }
        }
        while !open.isEmpty { close() }
        bottom = y
        let widest = (messages.filter { $0.from == $0.to }.map { $0.textCentre.x + $0.text.size.width / 2 } + notes.map(\.frame.maxX) + frames.map(\.rect.maxX)).max() ?? 0
        size = CGSize(width: max(lanes[count - 1] + right + margin, widest + 8), height: bottom + (sequence.steps.count > 12 ? header + 6 : 4))
        // Nothing may start left of the edge.
        let first = ([0] + notes.map(\.frame.minX) + frames.map(\.rect.minX)).min() ?? 0
        if first < 0 { move(by: 4 - first) }
    }

    private mutating func move(by shift: CGFloat) {
        lanes = lanes.map { $0 + shift }
        messages = messages.map {
            Message(
                from: $0.from + shift, to: $0.to + shift, y: $0.y, text: $0.text, textCentre: CGPoint(x: $0.textCentre.x + shift, y: $0.textCentre.y),
                dashed: $0.dashed, lost: $0.lost, both: $0.both, number: $0.number)
        }
        notes = notes.map { Note(frame: $0.frame.offsetBy(dx: shift, dy: 0), text: $0.text) }
        for index in frames.indices { frames[index].rect = frames[index].rect.offsetBy(dx: shift, dy: 0) }
        size.width += shift
    }
}
