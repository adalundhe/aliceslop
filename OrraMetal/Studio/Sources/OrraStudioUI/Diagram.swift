import CoreGraphics
import Foundation

/// A diagram as the engine's guides write it, in the Mermaid notation, read into what it describes.
/// The guides use six kinds. Flowcharts, state machines, class and entity diagrams are all boxes
/// joined by lines; the other two are sequences and charts. A diagram that cannot be read is left
/// as the text it is.
enum Diagram: Equatable {
    case flow(FlowDiagram)
    case sequence(SequenceDiagram)
    case chart(ChartDiagram)

    static func parse(_ text: String) -> Diagram? {
        let lines = text.split(separator: "\n", omittingEmptySubsequences: false)
            .map { $0.trimmingCharacters(in: CharacterSet(charactersIn: " \t\r;")) }
            .filter { !$0.isEmpty && !$0.hasPrefix("%%") }
        guard let head = lines.first else { return nil }
        let words = head.split(separator: " ").map(String.init)
        let body = Array(lines.dropFirst())
        switch words[0] {
        case "flowchart", "graph":
            let flow = FlowDiagram.flowchart(body, direction: words.count > 1 ? words[1] : "TD")
            return flow.nodes.isEmpty ? nil : .flow(flow)
        case "stateDiagram", "stateDiagram-v2":
            let flow = FlowDiagram.states(body)
            return flow.nodes.isEmpty ? nil : .flow(flow)
        case "classDiagram", "classDiagram-v2":
            let flow = FlowDiagram.classes(body)
            return flow.nodes.isEmpty ? nil : .flow(flow)
        case "erDiagram":
            let flow = FlowDiagram.entities(body)
            return flow.nodes.isEmpty ? nil : .flow(flow)
        case "sequenceDiagram":
            let sequence = SequenceDiagram(body)
            return sequence.steps.isEmpty ? nil : .sequence(sequence)
        case "xychart-beta", "xychart":
            let chart = ChartDiagram(body, horizontal: words.contains("horizontal"))
            return chart.series.isEmpty ? nil : .chart(chart)
        default:
            return nil
        }
    }

    /// A label as it reads: without its quotes, with its line breaks, and with the few entities
    /// that stand for marks written as the marks.
    static func label(_ raw: String) -> String {
        var text = raw.trimmingCharacters(in: .whitespaces)
        if text.count >= 2, text.first == "\"", text.last == "\"" { text = String(text.dropFirst().dropLast()) }
        for (mark, sign) in [
            ("<br/>", "\n"), ("<br />", "\n"), ("<br>", "\n"), ("\\n", "\n"), ("&lt;", "<"), ("&gt;", ">"), ("&quot;", "\""), ("#quot;", "\""),
            ("#35;", "#"), ("&nbsp;", " "), ("&amp;", "&"), ("**", ""), ("`", ""),
        ] where text.contains(mark) {
            text = text.replacingOccurrences(of: mark, with: sign)
        }
        return text.split(separator: "\n", omittingEmptySubsequences: false).map { $0.trimmingCharacters(in: .whitespaces) }.joined(separator: "\n")
            .trimmingCharacters(in: .whitespacesAndNewlines)
    }
}

/// Reads one line of a diagram a piece at a time.
struct DiagramCursor {
    let text: [Character]
    var at = 0

    init(_ line: String) { text = Array(line) }

    var done: Bool { at >= text.count }
    var next: Character? { at < text.count ? text[at] : nil }
    var rest: String { String(text[min(at, text.count)...]) }

    func starts(with token: String) -> Bool {
        let wanted = Array(token)
        return at + wanted.count <= text.count && Array(text[at..<(at + wanted.count)]) == wanted
    }

    mutating func skipSpaces() {
        while let next, next == " " || next == "\t" { at += 1 }
    }

    /// Passes a token if it is next.
    mutating func take(_ token: String) -> Bool {
        guard starts(with: token) else { return false }
        at += token.count
        return true
    }

    mutating func take(while matches: (Character) -> Bool) -> String {
        let start = at
        while let next, matches(next) { at += 1 }
        return String(text[start..<at])
    }

    /// Everything up to a token, which is passed as well. A token inside quotes does not count.
    mutating func through(_ token: String) -> String? {
        let start = at
        var quoted = false
        while at < text.count {
            if text[at] == "\"" { quoted.toggle() }
            if !quoted, starts(with: token) {
                let found = String(text[start..<at])
                at += token.count
                return found
            }
            at += 1
        }
        at = start
        return nil
    }
}

// MARK: - Boxes joined by lines

struct FlowDiagram: Equatable {
    enum Shape: Equatable {
        case box
        case round
        case decision
        case circle
        /// Where a state machine begins and ends.
        case start
        case end
        case note
        /// A box with a name and rows: a class or an entity.
        case record
    }

    struct Node: Equatable {
        let id: String
        var title: String
        var rows: [String] = []
        var shape = Shape.box
        var group: String?
    }

    enum Mark: Equatable {
        case none
        case arrow
        case triangle
        case diamond
        case hollow
        case cross
    }

    struct Link: Equatable {
        var from: String
        var to: String
        var label = ""
        var dashed = false
        var thick = false
        var start = Mark.none
        var end = Mark.arrow
        /// How many, at either end: "1", "0..n".
        var startText = ""
        var endText = ""
    }

    struct Group: Equatable {
        let id: String
        var title: String
        var parent: String?
    }

    var nodes: [Node] = []
    var links: [Link] = []
    var groups: [Group] = []
    var horizontal = false
    var backward = false

    // MARK: Building

    private mutating func direct(_ word: String) {
        horizontal = ["LR", "RL"].contains(word.uppercased())
        backward = ["RL", "BT"].contains(word.uppercased())
    }

    /// Finds or makes a node, and gives it what this mention says about it.
    private mutating func touch(_ id: String, title: String? = nil, shape: Shape? = nil, in group: String?) {
        if let index = nodes.firstIndex(where: { $0.id == id }) {
            if let title { nodes[index].title = title }
            if let shape, shape != .box || title != nil { nodes[index].shape = shape }
            if nodes[index].group == nil { nodes[index].group = group }
        } else {
            nodes.append(Node(id: id, title: title ?? id, shape: shape ?? .box, group: group))
        }
    }

    /// A line may join a group by its name, which first reads as a node of that name. A line from a
    /// thing to itself is written inside the box instead of drawn round it.
    private mutating func finish() {
        let named = Set(groups.map(\.id))
        nodes.removeAll { named.contains($0.id) }
        var kept: [Link] = []
        for link in links {
            if link.from == link.to, let index = nodes.firstIndex(where: { $0.id == link.from }) {
                nodes[index].rows.append("↻ " + (link.label.isEmpty ? "itself" : link.label.replacingOccurrences(of: "\n", with: " ")))
            } else {
                kept.append(link)
            }
        }
        links = kept
        let known = Set(nodes.map(\.id)).union(named)
        links.removeAll { !known.contains($0.from) || !known.contains($0.to) }
    }

    // MARK: Flowcharts

    static func flowchart(_ lines: [String], direction: String) -> FlowDiagram {
        var out = FlowDiagram()
        out.direct(direction)
        var open: [String] = []
        for line in lines {
            let word = line.prefix { !$0.isWhitespace }
            switch word {
            case "classDef", "class", "style", "linkStyle", "click", "accTitle:", "accDescr:":
                continue
            case "direction":
                // Only the whole diagram has one direction here.
                if open.isEmpty { out.direct(String(line.dropFirst(10)).trimmingCharacters(in: .whitespaces)) }
            case "end":
                if !open.isEmpty { open.removeLast() }
            case "subgraph":
                let name = line.dropFirst(8).trimmingCharacters(in: .whitespaces)
                var cursor = DiagramCursor(name)
                var id = name
                var title = Diagram.label(name)
                if !name.hasPrefix("\""), let node = FlowDiagram.node(&cursor) {
                    cursor.skipSpaces()
                    if cursor.done || node.title != nil { (id, title) = (node.id, node.title ?? node.id) }
                }
                if id.isEmpty { (id, title) = ("group\(out.groups.count)", "") }
                if !out.groups.contains(where: { $0.id == id }) { out.groups.append(Group(id: id, title: title, parent: open.last)) }
                open.append(id)
            default:
                out.statement(line, in: open.last)
            }
        }
        out.finish()
        return out
    }

    /// `A["one"] --> B & C -- yes --> D`
    private mutating func statement(_ line: String, in group: String?) {
        var cursor = DiagramCursor(line)
        func several(_ out: inout FlowDiagram) -> [String] {
            var ids: [String] = []
            repeat {
                guard let node = FlowDiagram.node(&cursor) else { break }
                out.touch(node.id, title: node.title, shape: node.shape, in: group)
                ids.append(node.id)
                cursor.skipSpaces()
            } while cursor.take("&")
            return ids
        }
        var from = several(&self)
        while !from.isEmpty, let stroke = FlowDiagram.stroke(&cursor) {
            let to = several(&self)
            for source in from {
                for target in to {
                    var link = stroke
                    link.from = source
                    link.to = target
                    links.append(link)
                }
            }
            from = to
        }
    }

    private static let forms: [(open: String, close: String, shape: Shape)] = [
        ("(((", ")))", .circle), ("((", "))", .circle), ("([", "])", .round), ("[[", "]]", .box), ("[(", ")]", .round), ("{{", "}}", .decision),
        ("[/", "/]", .box), ("[\\", "\\]", .box), ("[", "]", .box), ("(", ")", .round), ("{", "}", .decision), (">", "]", .box),
    ]

    /// `ID`, or `ID` with a label in the brackets that give it its shape.
    private static func node(_ cursor: inout DiagramCursor) -> (id: String, title: String?, shape: Shape?)? {
        cursor.skipSpaces()
        var id = ""
        while let next = cursor.next {
            if next.isLetter || next.isNumber || next == "_" || next == "." {
                id.append(next)
                cursor.at += 1
            } else if next == "-", !id.isEmpty, cursor.at + 1 < cursor.text.count, cursor.text[cursor.at + 1].isLetter || cursor.text[cursor.at + 1].isNumber {
                // A dash inside a name, not the start of a line.
                id.append(next)
                cursor.at += 1
            } else {
                break
            }
        }
        guard !id.isEmpty else { return nil }
        defer { if cursor.take(":::") { _ = cursor.take { $0.isLetter || $0.isNumber || $0 == "_" || $0 == "-" } } }
        let start = cursor.at
        for form in forms where cursor.take(form.open) {
            if form.open.count == 1, !cursor.rest.trimmingCharacters(in: .whitespaces).hasPrefix("\""), form.open != ">" {
                // Without quotes the label may hold brackets of its own kind.
                if let inner = balanced(&cursor, open: Character(form.open), close: Character(form.close)) { return (id, Diagram.label(inner), form.shape) }
            } else if let inner = cursor.through(form.close) {
                return (id, Diagram.label(inner), form.shape)
            }
            cursor.at = start
        }
        return (id, nil, nil)
    }

    private static func balanced(_ cursor: inout DiagramCursor, open: Character, close: Character) -> String? {
        let start = cursor.at
        var depth = 1
        while let next = cursor.next {
            if next == open { depth += 1 }
            if next == close {
                depth -= 1
                if depth == 0 {
                    let inner = String(cursor.text[start..<cursor.at])
                    cursor.at += 1
                    return inner
                }
            }
            cursor.at += 1
        }
        cursor.at = start
        return nil
    }

    /// `-->`, `---`, `-.->`, `==>`, with a label inside it or after it in bars.
    private static func stroke(_ cursor: inout DiagramCursor) -> Link? {
        cursor.skipSpaces()
        let start = cursor.at
        var link = Link(from: "", to: "")
        link.end = .none
        if cursor.next == "<", cursor.at + 1 < cursor.text.count, "-=".contains(cursor.text[cursor.at + 1]) {
            link.start = .arrow
            cursor.at += 1
        }
        func head() {
            if cursor.take(">") {
                link.end = .arrow
            } else if let next = cursor.next, next == "x" || next == "o", cursor.at + 1 >= cursor.text.count || " |".contains(cursor.text[cursor.at + 1]) {
                cursor.at += 1
                link.end = next == "x" ? .cross : .hollow
            }
        }
        if cursor.take("-.") {
            link.dashed = true
            _ = cursor.take { $0 == "." }
            if !cursor.take("-") {
                guard let text = cursor.through(".-") else {
                    cursor.at = start
                    return nil
                }
                link.label = Diagram.label(text)
            }
            head()
        } else if cursor.starts(with: "--") || cursor.starts(with: "==") {
            let dash: Character = cursor.next == "=" ? "=" : "-"
            link.thick = dash == "="
            let run = cursor.take { $0 == dash }.count
            head()
            if run == 2, link.end == .none, !cursor.done, cursor.next != "|" {
                let after = cursor.at
                if let text = cursor.through(String(repeating: dash, count: 2)) {
                    link.label = Diagram.label(text)
                    _ = cursor.take { $0 == dash }
                    head()
                } else {
                    cursor.at = after
                }
            }
        } else {
            cursor.at = start
            return nil
        }
        cursor.skipSpaces()
        if cursor.take("|"), let text = cursor.through("|") { link.label = Diagram.label(text) }
        return link
    }

    // MARK: State machines

    static func states(_ lines: [String]) -> FlowDiagram {
        var out = FlowDiagram()
        var open: [String] = []
        var index = 0
        func place(_ name: String, starting: Bool, _ out: inout FlowDiagram) -> String {
            guard name == "[*]" else {
                out.touch(name, shape: .round, in: open.last)
                return name
            }
            let id = (starting ? "start/" : "end/") + (open.last ?? "")
            out.touch(id, title: "", shape: starting ? .start : .end, in: open.last)
            return id
        }
        func note(on target: String, _ text: String, _ out: inout FlowDiagram) {
            let id = "note/\(out.nodes.count)"
            out.touch(target, shape: .round, in: open.last)
            let group = out.nodes.first { $0.id == target }?.group ?? nil
            out.nodes.append(Node(id: id, title: Diagram.label(text), shape: .note, group: group))
            out.links.append(Link(from: target, to: id, dashed: true, end: .none))
        }
        while index < lines.count {
            let line = lines[index]
            index += 1
            if line == "}" {
                if !open.isEmpty { open.removeLast() }
            } else if line == "--" || line.hasPrefix("classDef") || line.hasPrefix("class ") {
                continue
            } else if line.hasPrefix("direction") {
                if open.isEmpty { out.direct(String(line.dropFirst(9)).trimmingCharacters(in: .whitespaces)) }
            } else if line.lowercased().hasPrefix("note ") {
                var words = line.split(separator: " ", maxSplits: 3).map(String.init)
                guard words.count >= 4 else { continue }
                if let colon = words[3].firstIndex(of: ":") {
                    let text = String(words[3][words[3].index(after: colon)...])
                    words[3] = String(words[3][..<colon]).trimmingCharacters(in: .whitespaces)
                    note(on: words[3], text, &out)
                } else {
                    var body: [String] = []
                    while index < lines.count, lines[index].lowercased() != "end note" {
                        body.append(lines[index])
                        index += 1
                    }
                    index += 1
                    note(on: words[3].trimmingCharacters(in: .whitespaces), body.joined(separator: "\n"), &out)
                }
            } else if line.hasPrefix("state ") {
                var rest = String(line.dropFirst(6)).trimmingCharacters(in: .whitespaces)
                let opens = rest.hasSuffix("{")
                if opens { rest = String(rest.dropLast()).trimmingCharacters(in: .whitespaces) }
                var shape = Shape.round
                if let stereotype = rest.range(of: "<<") {
                    if rest[stereotype.lowerBound...].contains("choice") { shape = .decision }
                    rest = String(rest[..<stereotype.lowerBound]).trimmingCharacters(in: .whitespaces)
                }
                var title: String?
                if rest.hasPrefix("\""), let middle = rest.range(of: "\" as ") {
                    title = Diagram.label(String(rest[...middle.lowerBound]))
                    rest = String(rest[middle.upperBound...]).trimmingCharacters(in: .whitespaces)
                }
                if opens {
                    if !out.groups.contains(where: { $0.id == rest }) { out.groups.append(Group(id: rest, title: title ?? rest, parent: open.last)) }
                    open.append(rest)
                } else {
                    out.touch(rest, title: title ?? (shape == .decision ? "" : nil), shape: shape, in: open.last)
                }
            } else if let arrow = line.range(of: "-->") {
                let left = line[..<arrow.lowerBound].trimmingCharacters(in: .whitespaces)
                let right = String(line[arrow.upperBound...])
                let colon = right.firstIndex(of: ":")
                let target = (colon.map { String(right[..<$0]) } ?? right).trimmingCharacters(in: .whitespaces)
                let text = colon.map { String(right[right.index(after: $0)...]) } ?? ""
                guard !left.isEmpty, !target.isEmpty else { continue }
                let from = place(left, starting: true, &out)
                let to = place(target, starting: false, &out)
                out.links.append(Link(from: from, to: to, label: Diagram.label(text)))
            } else if let colon = line.firstIndex(of: ":") {
                let name = line[..<colon].trimmingCharacters(in: .whitespaces)
                guard !name.isEmpty, !name.contains(" ") else { continue }
                out.touch(name, shape: .round, in: open.last)
                if let at = out.nodes.firstIndex(where: { $0.id == name }) { out.nodes[at].rows.append(Diagram.label(String(line[line.index(after: colon)...]))) }
            } else if !line.contains(" ") {
                _ = place(line, starting: true, &out)
            }
        }
        // A state nested in a group named after it is the group.
        out.finish()
        return out
    }

    // MARK: Classes and entities

    private static let relations: [(token: String, start: Mark, end: Mark, dashed: Bool)] = [
        ("<|--", .triangle, .none, false), ("--|>", .none, .triangle, false), ("<|..", .triangle, .none, true), ("..|>", .none, .triangle, true),
        ("*--", .diamond, .none, false), ("--*", .none, .diamond, false), ("o--", .hollow, .none, false), ("--o", .none, .hollow, false),
        ("<--", .arrow, .none, false), ("-->", .none, .arrow, false), ("<..", .arrow, .none, true), ("..>", .none, .arrow, true),
        ("--", .none, .none, false), ("..", .none, .none, true),
    ]

    /// A class's name as it reads: `Pool~Node~` is Pool<Node>.
    private static func generic(_ name: String) -> String {
        var out = ""
        var opened = false
        for character in name {
            if character == "~" {
                out.append(opened ? ">" : "<")
                opened.toggle()
            } else {
                out.append(character)
            }
        }
        return out
    }

    private static func key(_ name: String) -> String {
        String(name.prefix { $0 != "~" && $0 != "[" && $0 != ":" }).trimmingCharacters(in: .whitespaces)
    }

    static func classes(_ lines: [String]) -> FlowDiagram {
        var out = FlowDiagram()
        var open: [String] = []
        var inside: String?
        func add(_ name: String, _ rows: [String], _ out: inout FlowDiagram) {
            let id = key(name)
            var title = generic(name)
            if let bracket = name.firstIndex(of: "[") {
                title = Diagram.label(String(name[name.index(after: bracket)...]).replacingOccurrences(of: "]", with: ""))
            }
            let known = out.nodes.contains { $0.id == id }
            out.touch(id, title: known && title == id ? nil : title, shape: .record, in: open.last)
            if let index = out.nodes.firstIndex(where: { $0.id == id }) {
                out.nodes[index].shape = .record
                out.nodes[index].rows += rows.map { generic(Diagram.label($0)) }
            }
        }
        for line in lines {
            if let name = inside {
                if line == "}" { inside = nil } else { add(name, [line], &out) }
            } else if line == "}" {
                if !open.isEmpty { open.removeLast() }
            } else if line.hasPrefix("direction") {
                out.direct(String(line.dropFirst(9)).trimmingCharacters(in: .whitespaces))
            } else if line.hasPrefix("namespace ") {
                let name = line.dropFirst(10).replacingOccurrences(of: "{", with: "").trimmingCharacters(in: .whitespaces)
                out.groups.append(Group(id: "namespace/" + name, title: name, parent: open.last))
                open.append("namespace/" + name)
            } else if line.hasPrefix("class ") {
                var name = String(line.dropFirst(6)).trimmingCharacters(in: .whitespaces)
                let opens = name.hasSuffix("{")
                let empty = name.hasSuffix("{}")
                name = name.replacingOccurrences(of: "{", with: "").replacingOccurrences(of: "}", with: "").trimmingCharacters(in: .whitespaces)
                add(name, [], &out)
                if opens, !empty { inside = name }
            } else if line.hasPrefix("<<"), let close = line.range(of: ">>") {
                add(String(line[close.upperBound...]).trimmingCharacters(in: .whitespaces), [String(line[..<close.upperBound])], &out)
            } else if line.hasPrefix("note ") {
                let quoted = line.split(separator: "\"", omittingEmptySubsequences: false).map(String.init)
                guard quoted.count >= 2 else { continue }
                let id = "note/\(out.nodes.count)"
                out.nodes.append(Node(id: id, title: Diagram.label(quoted[1]), shape: .note, group: open.last))
                if line.hasPrefix("note for ") {
                    out.links.append(Link(from: key(String(quoted[0].dropFirst(9))), to: id, dashed: true, end: .none))
                }
            } else if let link = relation(line) {
                for name in [link.from, link.to] where !out.nodes.contains(where: { $0.id == key(name) }) { add(name, [], &out) }
                var kept = link
                kept.from = key(link.from)
                kept.to = key(link.to)
                out.links.append(kept)
            } else if let colon = line.firstIndex(of: ":") {
                add(line[..<colon].trimmingCharacters(in: .whitespaces), [line[line.index(after: colon)...].trimmingCharacters(in: .whitespaces)], &out)
            }
        }
        out.finish()
        return out
    }

    /// `A "1" *-- "many" B : owns`
    private static func relation(_ line: String) -> Link? {
        var cursor = DiagramCursor(line)
        let from = cursor.take { !$0.isWhitespace && $0 != "\"" }
        cursor.skipSpaces()
        var startText = ""
        if cursor.take("\"") { startText = cursor.take { $0 != "\"" }; cursor.at += 1 }
        cursor.skipSpaces()
        guard !from.isEmpty, let found = relations.first(where: { cursor.starts(with: $0.token) }) else { return nil }
        cursor.at += found.token.count
        cursor.skipSpaces()
        var endText = ""
        if cursor.take("\"") { endText = cursor.take { $0 != "\"" }; cursor.at += 1 }
        cursor.skipSpaces()
        let to = cursor.take { !$0.isWhitespace && $0 != ":" }
        cursor.skipSpaces()
        guard !to.isEmpty else { return nil }
        let label = cursor.take(":") ? Diagram.label(cursor.rest) : ""
        return Link(from: from, to: to, label: label, dashed: found.dashed, start: found.start, end: found.end, startText: startText, endText: endText)
    }

    static func entities(_ lines: [String]) -> FlowDiagram {
        var out = FlowDiagram()
        var inside: String?
        func add(_ name: String, _ out: inout FlowDiagram) {
            let id = key(name)
            var title: String?
            if let bracket = name.firstIndex(of: "[") {
                title = Diagram.label(String(name[name.index(after: bracket)...]).replacingOccurrences(of: "]", with: ""))
            }
            out.touch(id, title: title, in: nil)
            if let index = out.nodes.firstIndex(where: { $0.id == id }) { out.nodes[index].shape = .record }
        }
        func many(_ mark: String) -> String {
            let set = Set(mark)
            if set == ["|"] { return "1" }
            if set == ["|", "o"] { return "0..1" }
            return set.contains("o") ? "0..n" : "1..n"
        }
        for line in lines {
            if let name = inside {
                if line == "}" {
                    inside = nil
                } else if let index = out.nodes.firstIndex(where: { $0.id == key(name) }) {
                    out.nodes[index].rows.append(Diagram.label(line.replacingOccurrences(of: "\"", with: "")))
                }
                continue
            }
            var cursor = DiagramCursor(line)
            let from = cursor.take { !$0.isWhitespace && $0 != "{" }
            cursor.skipSpaces()
            let mark = cursor.take { "|}{o-.".contains($0) }
            if mark.count == 6 {
                cursor.skipSpaces()
                let to = cursor.take { !$0.isWhitespace && $0 != ":" }
                cursor.skipSpaces()
                let label = cursor.take(":") ? Diagram.label(cursor.rest) : ""
                guard !from.isEmpty, !to.isEmpty else { continue }
                add(from, &out)
                add(to, &out)
                out.links.append(Link(
                    from: key(from), to: key(to), label: label, dashed: mark.contains("."), end: .none, startText: many(String(mark.prefix(2))),
                    endText: many(String(mark.suffix(2)))))
            } else if line.hasSuffix("{") {
                let name = line.dropLast().trimmingCharacters(in: .whitespaces)
                add(name, &out)
                inside = name
            } else if !from.isEmpty, cursor.done {
                add(from, &out)
            }
        }
        out.finish()
        return out
    }
}

// MARK: - Sequences

struct SequenceDiagram: Equatable {
    struct Actor: Equatable {
        let id: String
        var title: String
    }

    enum Side: Equatable {
        case over
        case left
        case right
    }

    enum Step: Equatable {
        case message(from: Int, to: Int, text: String, dashed: Bool, lost: Bool, both: Bool)
        case note(from: Int, to: Int, side: Side, text: String)
        /// A frame round some of the steps: a loop, an option, alternatives, things at once.
        case open(kind: String, title: String)
        case divide(title: String)
        case close
    }

    var actors: [Actor] = []
    var steps: [Step] = []
    var numbered = false

    private static let arrows = ["<<-->>", "<<->>", "-->>", "->>", "--x", "-x", "--)", "-)", "-->", "->"]

    init(_ lines: [String]) {
        var silent = 0
        for line in lines {
            let word = String(line.prefix { !$0.isWhitespace })
            let rest = line.dropFirst(word.count).trimmingCharacters(in: .whitespaces)
            switch word.lowercased() {
            case "participant", "actor":
                if let middle = rest.range(of: " as ") {
                    let index = actor(String(rest[..<middle.lowerBound]).trimmingCharacters(in: .whitespaces))
                    actors[index].title = Diagram.label(String(rest[middle.upperBound...]))
                } else {
                    _ = actor(Diagram.label(rest))
                }
            case "autonumber":
                numbered = true
            case "activate", "deactivate", "create", "destroy", "title", "link", "links":
                continue
            case "loop", "alt", "opt", "par", "critical", "break":
                steps.append(.open(kind: word.lowercased(), title: Diagram.label(rest)))
            case "rect", "box":
                silent += 1
            case "else", "and", "option":
                steps.append(.divide(title: Diagram.label(rest)))
            case "end":
                if silent > 0 { silent -= 1 } else { steps.append(.close) }
            case "note":
                guard let colon = rest.firstIndex(of: ":") else { continue }
                let text = Diagram.label(String(rest[rest.index(after: colon)...]))
                var place = String(rest[..<colon])
                var side = Side.over
                for (prefix, value) in [("over ", Side.over), ("right of ", .right), ("left of ", .left)] where place.lowercased().hasPrefix(prefix) {
                    place = String(place.dropFirst(prefix.count))
                    side = value
                }
                let names = place.split(separator: ",").map { actor($0.trimmingCharacters(in: .whitespaces)) }
                guard let first = names.min(), let last = names.max() else { continue }
                steps.append(.note(from: first, to: last, side: side, text: text))
            default:
                message(line)
            }
        }
    }

    private mutating func actor(_ name: String) -> Int {
        if let index = actors.firstIndex(where: { $0.id == name }) { return index }
        actors.append(Actor(id: name, title: name))
        return actors.count - 1
    }

    private mutating func message(_ line: String) {
        guard let colon = line.firstIndex(of: ":") else { return }
        let head = String(line[..<colon])
        // The earliest arrow, and the longest of those that start at the same place.
        var found: (range: Range<String.Index>, token: String)?
        for token in SequenceDiagram.arrows {
            guard let range = head.range(of: token) else { continue }
            if found.map({ range.lowerBound < $0.range.lowerBound }) ?? true { found = (range, token) }
        }
        guard let found else { return }
        let left = head[..<found.range.lowerBound].trimmingCharacters(in: .whitespaces)
        let right = head[found.range.upperBound...].trimmingCharacters(in: CharacterSet(charactersIn: " +-"))
        guard !left.isEmpty, !right.isEmpty else { return }
        let from = actor(left)
        let to = actor(right)
        steps.append(.message(
            from: from, to: to, text: Diagram.label(String(line[line.index(after: colon)...])), dashed: found.token.contains("--"),
            lost: found.token.hasSuffix("x"), both: found.token.hasPrefix("<<")))
    }
}

// MARK: - Charts

struct ChartDiagram: Equatable {
    struct Series: Equatable {
        let name: String
        let line: Bool
        let values: [Double]
        /// The numbers as the author wrote them, which is how they are shown.
        let written: [String]
    }

    var title = ""
    var categories: [String] = []
    var across = ""
    var up = ""
    var low: Double?
    var high: Double?
    var series: [Series] = []

    init(_ lines: [String], horizontal: Bool) {
        for line in lines {
            let word = String(line.prefix { !$0.isWhitespace })
            let rest = line.dropFirst(word.count).trimmingCharacters(in: .whitespaces)
            switch word {
            case "title":
                title = Diagram.label(rest)
            case "x-axis":
                let (name, list) = ChartDiagram.split(rest)
                if let list {
                    across = name
                    categories = list
                } else {
                    across = ChartDiagram.range(rest).name
                }
            case "y-axis":
                let found = ChartDiagram.range(rest)
                (up, low, high) = (found.name, found.low, found.high)
            case "bar", "line":
                let (name, list) = ChartDiagram.split(rest)
                let written = list ?? []
                let values = written.map { Double($0.replacingOccurrences(of: "+", with: "")) ?? 0 }
                if !values.isEmpty { series.append(Series(name: name, line: word == "line", values: values, written: written)) }
            default:
                continue
            }
        }
        // Points without names of their own are numbered.
        let most = series.map(\.values.count).max() ?? 0
        while categories.count < most { categories.append("\(categories.count + 1)") }
    }

    /// `"Name" [a, b, c]`
    private static func split(_ text: String) -> (name: String, list: [String]?) {
        var cursor = DiagramCursor(text)
        guard let name = cursor.through("["), let close = cursor.rest.lastIndex(of: "]") else { return (Diagram.label(text), nil) }
        var items: [String] = []
        var item = ""
        var quoted = false
        for character in cursor.rest[..<close] {
            if character == "\"" { quoted.toggle() }
            if character == ",", !quoted {
                items.append(Diagram.label(item))
                item = ""
            } else {
                item.append(character)
            }
        }
        items.append(Diagram.label(item))
        return (Diagram.label(name), items.filter { !$0.isEmpty })
    }

    /// `"Name" 0 --> 100`
    private static func range(_ text: String) -> (name: String, low: Double?, high: Double?) {
        guard let arrow = text.range(of: "-->") else { return (Diagram.label(text), nil, nil) }
        let before = text[..<arrow.lowerBound].trimmingCharacters(in: .whitespaces)
        let low = before.split(separator: " ").last.flatMap { Double($0) }
        let name = low == nil ? before : String(before.dropLast(before.split(separator: " ").last?.count ?? 0))
        return (Diagram.label(name), low, Double(text[arrow.upperBound...].trimmingCharacters(in: .whitespaces)))
    }
}
