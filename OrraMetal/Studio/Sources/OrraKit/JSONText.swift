import Foundation

/// A JSON file held as text and edited in place.
///
/// The engine's data files are read by people, by generators and by other tools at the same time
/// as Studio. Rewriting a whole file to change one number would reflow it and bury the change in
/// its diff, so every edit here replaces, inserts or removes only the bytes of the value concerned
/// and writes new text in the style of what is around it.
public struct JSONText: Sendable {
    public enum Step: Hashable, Sendable {
        case key(String)
        case index(Int)
    }

    public struct Failure: Error, CustomStringConvertible, Sendable {
        public let description: String
    }

    private indirect enum Node: Sendable {
        case scalar(Range<Int>)
        case array(Range<Int>, [Node])
        case object(Range<Int>, [Member])

        var range: Range<Int> {
            switch self {
            case .scalar(let range), .array(let range, _), .object(let range, _): return range
            }
        }
    }

    private struct Member: Sendable {
        let key: String
        let keyRange: Range<Int>
        let value: Node
    }

    public private(set) var bytes: [UInt8]
    private var root: Node

    public init(_ text: String) throws {
        bytes = Array(text.utf8)
        _ = try JSON.parse(bytes)
        var scanner = Scanner(bytes: bytes)
        root = scanner.node()
    }

    public var text: String { String(decoding: bytes, as: UTF8.self) }

    /// The document as a value.
    public var value: JSON { (try? JSON.parse(bytes)) ?? .null }

    // MARK: Edits

    /// Replaces the value at `path`. A whole number written over an integer stays an integer.
    public mutating func set(_ path: [Step], _ value: JSON) throws {
        let node = try find(path)
        var written = value
        if case .number(let real) = value, real == real.rounded(), abs(real) < 9.0e15, case .scalar(let range) = node,
            !bytes[range].contains(where: { $0 == 0x2e || $0 == 0x65 || $0 == 0x45 })
        {
            written = .int(Int64(real))
        }
        let line = lineIndent(at: node.range.lowerBound)
        try replace(node.range, with: JSONText.render(written, indent: line, unit: unit))
    }

    /// Change just the key token. Removing and inserting a member would move it
    /// to the end and could also change the spelling of its value.
    public mutating func renameKey(_ path: [Step], to name: String) throws {
        guard case .key(let was) = path.last,
              case .object(_, let members) = try find(Array(path.dropLast())),
              let member = members.first(where: { $0.key == was })
        else { throw Failure(description: "The selected member no longer exists.") }
        guard name != was else { return }
        guard !name.isEmpty else { throw Failure(description: "Enter a name.") }
        guard !members.contains(where: { $0.key == name }) else {
            throw Failure(description: "The name ‘\(name)’ is already in use.")
        }
        try replace(member.keyRange, with: JSON.string(name).serialized())
    }

    /// Adds a member at the end of the object at `path`.
    public mutating func insert(_ path: [Step], key: String, _ value: JSON) throws {
        guard case .object(let range, let members) = try find(path) else { throw Failure(description: "not an object") }
        guard !members.contains(where: { $0.key == key }) else { throw Failure(description: "key '\(key)' already exists") }
        let name = JSON.string(key).serialized()
        let colon = members.first.map { String(decoding: bytes[$0.keyRange.upperBound..<$0.value.range.lowerBound], as: UTF8.self) } ?? ": "
        let unit = unit
        try add(to: range, children: members.map(\.value.range), firsts: members.map(\.keyRange.lowerBound)) { indent in
            name + colon + JSONText.render(value, indent: indent, unit: unit)
        }
    }

    /// Adds an element at the end of the array at `path`.
    public mutating func append(_ path: [Step], _ value: JSON) throws {
        guard case .array(let range, let items) = try find(path) else { throw Failure(description: "not an array") }
        let unit = unit
        try add(to: range, children: items.map(\.range), firsts: items.map(\.range.lowerBound)) { indent in
            JSONText.render(value, indent: indent, unit: unit)
        }
    }

    /// Removes the member or element at `path`, with its comma.
    public mutating func remove(_ path: [Step]) throws {
        guard let last = path.last else { throw Failure(description: "cannot remove document root") }
        let parent = try find(Array(path.dropLast()))
        var starts: [Int] = []
        var ends: [Int] = []
        let position: Int
        switch (parent, last) {
        case (.object(_, let members), .key(let key)):
            guard let found = members.firstIndex(where: { $0.key == key }) else { throw Failure(description: "member '\(key)' not found") }
            position = found
            starts = members.map(\.keyRange.lowerBound)
            ends = members.map(\.value.range.upperBound)
        case (.array(_, let items), .index(let index)):
            guard items.indices.contains(index) else { throw Failure(description: "index \(index) out of bounds") }
            position = index
            starts = items.map(\.range.lowerBound)
            ends = items.map(\.range.upperBound)
        default:
            throw Failure(description: "path does not match document structure")
        }
        let cut: Range<Int>
        if starts.count == 1 {
            // The only child: leave the container empty and closed up.
            cut = (parent.range.lowerBound + 1)..<(parent.range.upperBound - 1)
        } else if position + 1 < starts.count {
            // Not the last: take it and everything up to the next child.
            cut = starts[position]..<starts[position + 1]
        } else {
            // The last: take the comma before it too.
            cut = ends[position - 1]..<ends[position]
        }
        try replace(cut, with: "")
    }

    // MARK: Finding

    private func find(_ path: [Step]) throws -> Node {
        var node = root
        for step in path {
            switch (node, step) {
            case (.object(_, let members), .key(let key)):
                guard let member = members.first(where: { $0.key == key }) else { throw Failure(description: "member '\(key)' not found") }
                node = member.value
            case (.array(_, let items), .index(let index)):
                guard items.indices.contains(index) else { throw Failure(description: "index \(index) out of bounds") }
                node = items[index]
            default:
                throw Failure(description: "path does not match document structure")
            }
        }
        return node
    }

    // MARK: Writing

    private mutating func replace(_ range: Range<Int>, with text: String) throws {
        var next = bytes
        next.replaceSubrange(range, with: Array(text.utf8))
        guard (try? JSON.parse(next)) != nil else { throw Failure(description: "edit would produce invalid JSON") }
        bytes = next
        var scanner = Scanner(bytes: bytes)
        root = scanner.node()
    }

    /// Adds one child to a container, laid out the way its other children are.
    private mutating func add(to range: Range<Int>, children: [Range<Int>], firsts: [Int], text: (String) -> String) throws {
        let closing = range.upperBound - 1
        if let lastChild = children.last, let firstStart = firsts.first {
            let between = bytes[(range.lowerBound + 1)..<firstStart]
            if between.contains(0x0a) {
                // One child a line: the new one takes the indent of the first.
                let indent = lineIndent(at: firstStart)
                try replace(lastChild.upperBound..<lastChild.upperBound, with: ",\n" + indent + text(indent))
            } else {
                let separator = children.count > 1
                    ? String(decoding: bytes[children[children.count - 2].upperBound..<firsts[firsts.count - 1]], as: UTF8.self)
                    : ", "
                try replace(lastChild.upperBound..<lastChild.upperBound, with: separator + text(lineIndent(at: range.lowerBound)))
            }
            return
        }
        // An empty container opens onto its own lines, one unit deeper than the line it starts on.
        let outer = lineIndent(at: range.lowerBound)
        let inner = outer + unit
        try replace((range.lowerBound + 1)..<closing, with: "\n" + inner + text(inner) + "\n" + outer)
    }

    /// The whitespace that starts the line holding `offset`.
    private func lineIndent(at offset: Int) -> String {
        var start = offset
        while start > 0, bytes[start - 1] != 0x0a { start -= 1 }
        var end = start
        while end < bytes.count, bytes[end] == 0x20 || bytes[end] == 0x09 { end += 1 }
        return String(decoding: bytes[start..<end], as: UTF8.self)
    }

    /// One level of indentation as this file writes it: the indent of its first indented line.
    private var unit: String {
        var index = 0
        while index < bytes.count {
            if bytes[index] == 0x0a {
                var end = index + 1
                while end < bytes.count, bytes[end] == 0x20 || bytes[end] == 0x09 { end += 1 }
                if end > index + 1, end < bytes.count, bytes[end] != 0x0a, bytes[end] != 0x0d {
                    return String(decoding: bytes[(index + 1)..<end], as: UTF8.self)
                }
            }
            index += 1
        }
        return "  "
    }

    /// A value as text. Scalars and short flat collections stay on one line; anything else takes
    /// one line a child, indented from `indent`.
    private static func render(_ value: JSON, indent: String, unit: String) -> String {
        switch value {
        case .array(let items):
            if items.isEmpty { return "[]" }
            let flat = items.allSatisfy { $0.arrayValue == nil && $0.objectValue == nil }
            let inline = "[" + items.map { $0.serialized() }.joined(separator: ", ") + "]"
            if flat && inline.count <= 80 { return inline }
            let inner = indent + unit
            return "[\n" + items.map { inner + render($0, indent: inner, unit: unit) }.joined(separator: ",\n") + "\n" + indent + "]"
        case .object(let object):
            if object.isEmpty { return "{}" }
            let inner = indent + unit
            return "{\n"
                + object.members.map { inner + JSON.string($0.key).serialized() + ": " + render($0.value, indent: inner, unit: unit) }.joined(separator: ",\n")
                + "\n" + indent + "}"
        default:
            return value.serialized()
        }
    }

    // MARK: Scanning

    /// Walks text already known to be valid JSON and records where each value sits.
    private struct Scanner {
        let bytes: [UInt8]
        var at = 0

        mutating func skip() {
            while at < bytes.count, bytes[at] == 0x20 || bytes[at] == 0x09 || bytes[at] == 0x0a || bytes[at] == 0x0d { at += 1 }
        }

        mutating func node() -> Node {
            skip()
            let start = at
            switch bytes[at] {
            case 0x7b:
                at += 1
                var members: [Member] = []
                skip()
                if bytes[at] == 0x7d {
                    at += 1
                    return .object(start..<at, [])
                }
                while true {
                    skip()
                    let keyStart = at
                    skipString()
                    let keyRange = keyStart..<at
                    let key = (try? JSON.parse(Array(bytes[keyRange])))?.stringValue ?? ""
                    skip()
                    at += 1
                    let value = node()
                    members.append(Member(key: key, keyRange: keyRange, value: value))
                    skip()
                    let more = bytes[at] == 0x2c
                    at += 1
                    if !more { break }
                }
                return .object(start..<at, members)
            case 0x5b:
                at += 1
                var items: [Node] = []
                skip()
                if bytes[at] == 0x5d {
                    at += 1
                    return .array(start..<at, [])
                }
                while true {
                    items.append(node())
                    skip()
                    let more = bytes[at] == 0x2c
                    at += 1
                    if !more { break }
                }
                return .array(start..<at, items)
            case 0x22:
                skipString()
                return .scalar(start..<at)
            default:
                while at < bytes.count, ![0x2c, 0x5d, 0x7d, 0x20, 0x09, 0x0a, 0x0d].contains(bytes[at]) { at += 1 }
                return .scalar(start..<at)
            }
        }

        mutating func skipString() {
            at += 1
            while bytes[at] != 0x22 {
                at += bytes[at] == 0x5c ? 2 : 1
            }
            at += 1
        }
    }
}
