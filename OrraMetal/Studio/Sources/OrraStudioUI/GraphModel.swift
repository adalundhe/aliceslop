import Foundation
import OrraKit
import SwiftUI

/// How operators are named and grouped on screen. What an operator means, how many arguments it
/// takes and what types it accepts belong to the compiler and are read from it; an operator it
/// gains later still appears here, under its own name.
enum Operators {
    private static let names: [String: String] = [
        "sat": "Saturate", "abs": "Absolute", "neg": "Negate", "sqrt": "Square root", "exp": "Exponential", "log": "Logarithm",
        "sin": "Sine", "cos": "Cosine", "not": "Not", "x": "X", "y": "Y", "z": "Z", "floor": "Floor", "ceil": "Ceiling",
        "round": "Round", "add": "Add", "sub": "Subtract", "mul": "Multiply", "div": "Divide", "min": "Minimum", "max": "Maximum",
        "pow": "Power", "dot": "Dot", "lt": "Less", "le": "At most", "gt": "Greater", "ge": "At least", "eq": "Equal",
        "ne": "Unequal", "and": "And", "or": "Or", "mix": "Mix", "clamp": "Clamp", "smoothstep": "Smooth step",
        "select": "Select", "vec3": "Vector",
    ]
    private static let groups: [(name: String, ops: Set<String>, tint: Color)] = [
        ("Arithmetic", ["abs", "neg", "sqrt", "exp", "log", "add", "sub", "mul", "div", "min", "max", "pow"], Theme.blue),
        ("Trigonometry", ["sin", "cos"], Theme.violet),
        ("Rounding", ["sat", "floor", "ceil", "round", "clamp"], Color(hex: 0x1FE2C6)),
        ("Vector", ["x", "y", "z", "dot", "vec3"], Color(hex: 0xFFCA23)),
        ("Comparison", ["lt", "le", "gt", "ge", "eq", "ne"], Color(hex: 0xFF9A4D)),
        ("Logic", ["not", "and", "or", "select"], Theme.red),
        ("Interpolation", ["mix", "smoothstep"], Theme.green),
    ]
    private static let arguments: [String: [String]] = [
        "mix": ["From", "To", "Weight"], "clamp": ["Value", "Min", "Max"], "smoothstep": ["Low", "High", "Value"],
        "select": ["If", "True", "False"], "vec3": ["X", "Y", "Z"], "pow": ["Base", "Power"],
    ]

    private static let glyphs: [String: String] = [
        "add": "+", "sub": "−", "mul": "×", "div": "÷", "min": "min", "max": "max", "pow": "xʸ", "dot": "·", "lt": "<", "le": "≤",
        "gt": ">", "ge": "≥", "eq": "=", "ne": "≠", "and": "and", "or": "or", "not": "not", "abs": "|x|", "neg": "−x", "sqrt": "√",
        "exp": "eˣ", "log": "ln", "sin": "sin", "cos": "cos", "floor": "⌊x⌋", "ceil": "⌈x⌉", "round": "≈", "sat": "0–1",
        "mix": "mix", "clamp": "clamp", "smoothstep": "smooth", "select": "if", "vec3": "xyz", "x": ".x", "y": ".y", "z": ".z",
    ]

    /// The operator as it is written in arithmetic, for the badge on a box.
    static func glyph(_ op: String) -> String { glyphs[op] ?? op }
    static func label(_ op: String) -> String { names[op] ?? op.prefix(1).uppercased() + op.dropFirst() }
    static func group(_ op: String) -> String { groups.first { $0.ops.contains(op) }?.name ?? "Other" }
    static func tint(_ op: String) -> Color { groups.first { $0.ops.contains(op) }?.tint ?? Theme.muted }

    static func ports(_ op: String, _ count: Int) -> [String] {
        if let known = arguments[op], known.count == count { return known }
        if count == 1 { return ["Value"] }
        return (0..<count).map { String(UnicodeScalar(UInt8(65 + min($0, 25)))) }
    }

    /// The colour of a value of each type, after the Unreal convention people already read.
    static func colour(of type: String) -> Color {
        switch type {
        case "float": return Color(hex: 0x9DE86B)
        case "float3": return Color(hex: 0xFFCA23)
        case "uint": return Color(hex: 0x1FE2C6)
        case "bool": return Color(hex: 0xF0554E)
        default: return Theme.muted
        }
    }
}

/// Everything the canvas draws for one graph, worked out from its document.
struct GraphScene {
    enum Role {
        case input
        case node
        case state
        case spring
        case output
    }

    struct Port {
        let label: String
        let value: JSON
        /// The box this port is wired from, when its value is a reference.
        let source: String?
        let path: [JSONText.Step]
    }

    struct Box: Identifiable {
        let id: String
        let role: Role
        /// The name other nodes refer to it by.
        let name: String
        let op: String
        var ports: [Port]
        var type: String
        var position: CGPoint
        let path: [JSONText.Step]
        /// Whether its position is written in the file, or was worked out here.
        let placed: Bool
        var cardWidth = GraphLayout.cardWidth

        var size: CGSize {
            switch role {
            case .input, .output: return CGSize(width: 168, height: 34)
            default: return CGSize(width: cardWidth, height: CGFloat(30 + 24 * max(ports.count, 1) + 6))
            }
        }

        var outlet: CGPoint { CGPoint(x: position.x + size.width, y: position.y + (role == .input ? 17 : 15)) }

        func inlet(_ port: Int) -> CGPoint {
            role == .output ? CGPoint(x: position.x, y: position.y + 17) : CGPoint(x: position.x, y: position.y + CGFloat(30 + 24 * port + 12))
        }
    }

    struct Wire: Identifiable {
        let id: String
        let from: String
        let to: String
        let port: Int
        let type: String
    }

    var boxes: [Box] = []
    var wires: [Wire] = []
    var bounds = CGRect.zero

    func box(_ id: String) -> Box? { boxes.first { $0.id == id } }

    /// Lays a graph out. Positions written in the file are kept. Boxes without one are placed in
    /// columns that follow the values from left to right, each column ordered and spaced so that
    /// wires run as straight as they can.
    static func build(_ graph: JSON, types: [String: String]) -> GraphScene {
        var scene = GraphScene()
        var owner: [String: String] = [:]
        let inputs = graph["inputs"].objectValue?.members ?? []
        let nodes = graph["nodes"].arrayValue ?? []
        let states = graph["states"].arrayValue ?? []
        let springs = graph["springs"].arrayValue ?? []
        for input in inputs { owner[input.key] = "input/" + input.key }
        for state in states { if let id = state["id"].stringValue { owner[id] = "state/" + id } }
        for spring in springs { if let id = spring["id"].stringValue { owner[id] = "spring/" + id } }
        for node in nodes { if let id = node["id"].stringValue { owner[id] = "node/" + id } }

        func port(_ label: String, _ value: JSON, _ path: [JSONText.Step]) -> Port {
            Port(label: label, value: value, source: value.stringValue.flatMap { owner[$0] }, path: path)
        }
        func point(_ value: JSON) -> CGPoint? {
            guard let pair = value.arrayValue, pair.count == 2, let x = pair[0].doubleValue, let y = pair[1].doubleValue else { return nil }
            return CGPoint(x: x, y: y)
        }

        for (index, node) in nodes.enumerated() {
            guard let id = node["id"].stringValue else { continue }
            let op = node["op"].stringValue ?? "?"
            let args = node["args"].arrayValue ?? []
            let labels = Operators.ports(op, args.count)
            let path: [JSONText.Step] = [.key("nodes"), .index(index)]
            let written = point(node["xy"])
            scene.boxes.append(Box(
                id: "node/" + id, role: .node, name: id, op: op,
                ports: args.enumerated().map { port(labels[$0.offset], $0.element, path + [.key("args"), .index($0.offset)]) },
                type: types[id] ?? "", position: written ?? .zero, path: path, placed: written != nil))
        }
        if scene.boxes.contains(where: { !$0.placed }) {
            let placed = GraphLayout.place(scene.boxes.map { box in
                GraphLayout.Item(id: box.id, sources: box.ports.compactMap(\.source).filter { $0.hasPrefix("node/") }, height: box.size.height)
            })
            for index in scene.boxes.indices where !scene.boxes[index].placed {
                scene.boxes[index].position = placed[scene.boxes[index].id] ?? .zero
            }
        }
        GraphLayout.fitPorts(&scene.boxes)
        let left = (scene.boxes.map(\.position.x).min() ?? 160) - GraphLayout.gap
        let right = (scene.boxes.map { $0.position.x + $0.size.width }.max() ?? 160) + GraphLayout.gap

        // Inputs, states and springs are where values come from, so they share the column on the
        // left, each beside what reads it. Outputs go down the right the same way.
        func readers(of name: String) -> [CGFloat] {
            scene.boxes.flatMap { box in box.ports.enumerated().filter { $0.element.value.stringValue == name }.map { box.inlet($0.offset).y } }
        }
        func mean(_ values: [CGFloat]) -> CGFloat? { values.isEmpty ? nil : values.reduce(0, +) / CGFloat(values.count) }

        var sources: [Box] = []
        for input in inputs {
            sources.append(Box(
                id: "input/" + input.key, role: .input, name: input.key, op: input.value.stringValue ?? "", ports: [],
                type: input.value.stringValue ?? "", position: .zero, path: [.key("inputs"), .key(input.key)], placed: false))
        }
        for (index, state) in states.enumerated() {
            guard let id = state["id"].stringValue else { continue }
            let path: [JSONText.Step] = [.key("states"), .index(index)]
            sources.append(Box(
                id: "state/" + id, role: .state, name: id, op: "state",
                ports: [port("Enter", state["enter"], path + [.key("enter")]), port("Exit", state["exit"], path + [.key("exit")])],
                type: "float", position: point(state["xy"]) ?? .zero, path: path, placed: point(state["xy"]) != nil))
        }
        for (index, spring) in springs.enumerated() {
            guard let id = spring["id"].stringValue else { continue }
            let path: [JSONText.Step] = [.key("springs"), .index(index)]
            sources.append(Box(
                id: "spring/" + id, role: .spring, name: id, op: "spring",
                ports: [port("Omega", spring["omega"], path + [.key("omega")]), port("Zeta", spring["zeta"], path + [.key("zeta")])],
                type: "float", position: point(spring["xy"]) ?? .zero, path: path, placed: point(spring["xy"]) != nil))
        }
        var fallback: CGFloat = 48
        let sourceTops = GraphLayout.stack(sources.filter { !$0.placed }.map { box in
            let wish = mean(readers(of: box.name)) ?? fallback + box.size.height / 2
            fallback += box.size.height + 10
            return (box.id, wish, box.size.height)
        }, gap: 10)
        for var box in sources {
            if !box.placed { box.position = CGPoint(x: left - box.size.width, y: sourceTops[box.id] ?? 48) }
            scene.boxes.append(box)
        }

        let outputs = graph["outputs"].objectValue?.members ?? []
        fallback = 48
        let outputTops = GraphLayout.stack(outputs.map { output in
            let source = output.value.stringValue.flatMap { owner[$0] }.flatMap { id in scene.boxes.first { $0.id == id } }
            let wish = source.map(\.outlet.y) ?? fallback + 17
            fallback += 44
            return (output.key, wish, CGFloat(34))
        }, gap: 10)
        for output in outputs {
            let path: [JSONText.Step] = [.key("outputs"), .key(output.key)]
            scene.boxes.append(Box(
                id: "output/" + output.key, role: .output, name: output.key, op: "output", ports: [port("", output.value, path)],
                type: types["@" + output.key] ?? output.value.stringValue.flatMap { types[$0] } ?? "",
                position: CGPoint(x: right, y: outputTops[output.key] ?? 48), path: path, placed: false))
        }

        // Types the compiler has not supplied yet are filled from sources, enough to colour a wire.
        for index in scene.boxes.indices where scene.boxes[index].type.isEmpty {
            if let first = scene.boxes[index].ports.first?.source, let source = scene.box(first) { scene.boxes[index].type = source.type }
        }
        for box in scene.boxes {
            for (index, port) in box.ports.enumerated() {
                guard let from = port.source, let source = scene.box(from) else { continue }
                scene.wires.append(Wire(id: from + ">" + box.id + "#\(index)", from: from, to: box.id, port: index, type: source.type))
            }
        }
        let all = scene.boxes.map { CGRect(origin: $0.position, size: $0.size) }
        scene.bounds = all.dropFirst().reduce(all.first ?? .zero) { $0.union($1) }
        return scene
    }
}

/// Where boxes go when the file does not say.
enum GraphLayout {
    struct Item {
        let id: String
        /// The boxes this one reads.
        let sources: [String]
        let height: CGFloat
    }

    /// The room between two columns, which is where wires bend.
    static let gap: CGFloat = 84
    static let cardWidth: CGFloat = 190
    static let minCardWidth: CGFloat = 136
    static let socketGap: CGFloat = 24
    static let pitch: CGFloat = cardWidth + gap
    static let rowGap: CGFloat = 20

    /// Some graphs were placed with narrower cards. Leave both sockets usable
    /// without rewriting the author's xy. Only shift a displayed card when its
    /// neighbour cannot be narrowed any further without losing the labels.
    static func fitPorts(_ boxes: inout [GraphScene.Box]) {
        guard boxes.contains(where: { $0.placed }) else { return }
        let order = boxes.indices.sorted {
            let a = boxes[$0].position.x, b = boxes[$1].position.x
            return a == b ? $0 < $1 : a < b
        }
        var active: [Int] = []
        for i in order {
            let row = CGRect(origin: boxes[i].position, size: boxes[i].size)
            active.removeAll { boxes[$0].position.x + boxes[$0].cardWidth + socketGap <= row.minX }
            for j in active.reversed() {
                let previous = CGRect(origin: boxes[j].position, size: boxes[j].size)
                guard previous.maxY > row.minY, previous.minY < row.maxY else { continue }
                let available = boxes[i].position.x - previous.minX - socketGap
                guard available < previous.width else { continue }
                boxes[j].cardWidth = max(minCardWidth, available)
                boxes[i].position.x = previous.minX + boxes[j].cardWidth + socketGap
            }
            active.append(i)
        }
    }

    /// Stacks boxes in one column as near the centres they wish for as their heights allow, and
    /// returns the top of each. Boxes that would overlap are pushed down in order; the column is
    /// then moved back up by the average push, so it stays centred on what it connects to.
    static func stack<Key: Hashable>(_ wishes: [(key: Key, centre: CGFloat, height: CGFloat)], gap: CGFloat) -> [Key: CGFloat] {
        let ordered = wishes.enumerated().sorted { $0.element.centre != $1.element.centre ? $0.element.centre < $1.element.centre : $0.offset < $1.offset }
        var tops: [Key: CGFloat] = [:]
        var next = -CGFloat.infinity
        var pushed: CGFloat = 0
        for (_, item) in ordered {
            let wish = item.centre - item.height / 2
            let top = max(wish, next)
            pushed += top - wish
            tops[item.key] = top
            next = top + item.height + gap
        }
        let back = pushed / CGFloat(max(ordered.count, 1))
        for key in tops.keys { tops[key]? -= back }
        return tops
    }

    static func place(_ items: [Item]) -> [String: CGPoint] {
        let index = Dictionary(items.enumerated().map { ($0.element.id, $0.offset) }, uniquingKeysWith: { first, _ in first })
        let sources: [[Int]] = items.map { item in
            var seen = Set<Int>()
            return item.sources.compactMap { index[$0] }.filter { seen.insert($0).inserted }
        }
        var readers: [[Int]] = Array(repeating: [], count: items.count)
        for (reader, list) in sources.enumerated() { for source in list { readers[source].append(reader) } }

        // A box's column is how many boxes a value passes through to reach it.
        var column = Array(repeating: 0, count: items.count)
        var visit = Array(repeating: 0, count: items.count)
        func depth(_ box: Int) -> Int {
            if visit[box] == 2 { return column[box] }
            // The compiler refuses a loop, but a half-edited graph can hold one and must still draw.
            if visit[box] == 1 { return 0 }
            visit[box] = 1
            var deepest = 0
            for source in sources[box] { deepest = max(deepest, depth(source) + 1) }
            column[box] = deepest
            visit[box] = 2
            return deepest
        }
        for box in items.indices { _ = depth(box) }
        // A box that reads only inputs and constants sits just before what reads it, not in a
        // crowd at the far left.
        for box in items.indices where sources[box].isEmpty && !readers[box].isEmpty {
            column[box] = max(0, (readers[box].map { column[$0] }.min() ?? 1) - 1)
        }

        var top = Array(repeating: CGFloat(0), count: items.count)
        let columns = Dictionary(grouping: items.indices, by: { column[$0] })
        for members in columns.values {
            var next: CGFloat = 0
            for box in members {
                top[box] = next
                next += items[box].height + rowGap
            }
        }
        func centre(_ box: Int) -> CGFloat { top[box] + items[box].height / 2 }
        func settle(_ members: [Int], toward neighbours: [[Int]]) {
            let tops = stack(members.map { box in
                let near = neighbours[box]
                let wish = near.isEmpty ? centre(box) : near.map(centre).reduce(0, +) / CGFloat(near.count)
                return (box, wish, items[box].height)
            }, gap: rowGap)
            for box in members { top[box] = tops[box] ?? top[box] }
        }
        let order = columns.keys.sorted()
        for _ in 0..<8 {
            for key in order.dropFirst() { settle(columns[key] ?? [], toward: sources) }
            for key in order.dropLast().reversed() { settle(columns[key] ?? [], toward: readers) }
        }
        for key in order.dropFirst() { settle(columns[key] ?? [], toward: sources) }

        let highest = top.min() ?? 0
        var placed: [String: CGPoint] = [:]
        for box in items.indices {
            placed[items[box].id] = CGPoint(x: 160 + pitch * CGFloat(column[box]), y: 48 + top[box] - highest)
        }
        return placed
    }
}

/// Changes to a graph document, each one undoable step.
@MainActor
enum GraphEdits {
    static func move(_ document: Document, _ box: GraphScene.Box, to point: CGPoint) {
        guard box.role == .node || box.role == .state || box.role == .spring else { return }
        let place: JSON = [JSON(Int(point.x.rounded())), JSON(Int(point.y.rounded()))]
        document.edit { text in
            if box.placed {
                try text.set(box.path + [.key("xy")], place)
            } else {
                try text.insert(box.path, key: "xy", place)
            }
        }
    }

    /// Wires `source` into a port.
    static func connect(_ document: Document, from source: GraphScene.Box, to box: GraphScene.Box, port: Int) {
        guard box.ports.indices.contains(port), source.role != .output, source.id != box.id else { return }
        document.edit { try $0.set(box.ports[port].path, .string(source.name)) }
    }

    /// Replaces a wire with a plain value of the same type.
    static func unlink(_ document: Document, _ box: GraphScene.Box, port: Int, type: String) {
        guard box.ports.indices.contains(port) else { return }
        document.edit { try $0.set(box.ports[port].path, rest(type)) }
    }

    static func set(_ document: Document, _ path: [JSONText.Step], _ value: JSON) {
        document.edit { try $0.set(path, value) }
    }

    /// The value a port holds when nothing is wired to it.
    static func rest(_ type: String) -> JSON {
        switch type {
        case "bool": return false
        case "uint": return ["uint": 0]
        default: return 0
        }
    }

    /// Adds an operator node with every argument at rest, and returns its id.
    @discardableResult
    static func add(_ document: Document, op: String, arity: Int, at point: CGPoint) -> String? {
        let taken = Set((document.value["nodes"].arrayValue ?? []).compactMap { $0["id"].stringValue })
            .union(document.value["inputs"].objectValue?.keys ?? [])
        var number = 1
        while taken.contains("\(op)\(number)") { number += 1 }
        let id = "\(op)\(number)"
        let rest: JSON = ["and", "or", "not"].contains(op) ? false : 0
        var args = Array(repeating: rest, count: arity)
        if op == "select", arity == 3 { args[0] = false }
        // A zero divisor and an empty smoothstep range are rejected, so those start at one.
        if ["mul", "div", "smoothstep"].contains(op), arity >= 2 { args[1] = 1 }
        let node = JSON(pairs: [
            "id": .string(id), "op": .string(op), "args": .array(args),
            "xy": [JSON(Int(point.x.rounded())), JSON(Int(point.y.rounded()))],
        ])
        return document.edit { try $0.append([.key("nodes")], node) } ? id : nil
    }

    /// A name nothing in the graph uses yet: `stem`, then `stem2`, `stem3`.
    static func free(_ stem: String, in document: Document) -> String {
        var taken = Set((document.value["nodes"].arrayValue ?? []).compactMap { $0["id"].stringValue })
        taken.formUnion(document.value["inputs"].objectValue?.keys ?? [])
        taken.formUnion(document.value["outputs"].objectValue?.keys ?? [])
        taken.formUnion((document.value["states"].arrayValue ?? []).compactMap { $0["id"].stringValue })
        taken.formUnion((document.value["springs"].arrayValue ?? []).compactMap { $0["id"].stringValue })
        if !taken.contains(stem) { return stem }
        var number = 2
        while taken.contains("\(stem)\(number)") { number += 1 }
        return "\(stem)\(number)"
    }

    /// Adds an input the graph's caller must supply, and returns its name.
    @discardableResult
    static func addInput(_ document: Document) -> String? {
        let name = free("input", in: document)
        return document.edit { try $0.insert([.key("inputs")], key: name, "float") } ? name : nil
    }

    /// Makes a box's value one of the graph's results, under the box's own name where that is free.
    @discardableResult
    static func expose(_ document: Document, _ box: GraphScene.Box) -> String? {
        guard box.role != .output else { return nil }
        let outputs = document.value["outputs"].objectValue?.keys ?? []
        var name = box.name
        var number = 2
        while outputs.contains(name) {
            name = "\(box.name)\(number)"
            number += 1
        }
        return document.edit { try $0.insert([.key("outputs")], key: name, .string(box.name)) } ? name : nil
    }

    /// Removes an input or an output. What read a removed input is left holding a plain value.
    static func removeEnd(_ document: Document, _ box: GraphScene.Box, in scene: GraphScene) {
        guard box.role == .input || box.role == .output else { return }
        document.edit { text in
            if box.role == .input {
                for other in scene.boxes {
                    for port in other.ports where port.source == box.id { try text.set(port.path, rest(box.type)) }
                }
            }
            try text.remove(box.path)
        }
    }

    /// Removes a node. Anything wired from it is left holding a plain value, so the graph stays whole.
    static func delete(_ document: Document, _ box: GraphScene.Box, in scene: GraphScene) {
        guard box.role == .node else { return }
        document.edit { text in
            for other in scene.boxes {
                for port in other.ports where port.source == box.id { try text.set(port.path, rest(box.type)) }
            }
            try text.remove(box.path)
        }
    }

    /// Renames a node everywhere it is referred to.
    @discardableResult
    static func rename(_ document: Document, _ box: GraphScene.Box, to name: String, in scene: GraphScene) -> Bool {
        guard box.role == .node, name != box.name else { return false }
        return document.edit { text in
            for other in scene.boxes {
                for port in other.ports where port.source == box.id { try text.set(port.path, .string(name)) }
            }
            try text.set(box.path + [.key("id")], .string(name))
        }
    }
}

/// What the engine's graph tools say about the graphs: the catalogue, and for the one being
/// edited, whether it is valid, the type of every value, its generated code and a trace.
@MainActor
@Observable
final class GraphStore {
    struct Entry: Identifiable, Equatable {
        let name: String
        let domain: String
        let nodes: Int
        let issue: String
        /// Why this graph cannot be published now: the compiler and its generated code disagree.
        let blocked: String
        var id: String { name }
        var path: String { "OrraMetal/Game/Graphs/\(name).json" }
    }

    struct Check: Equatable {
        var issue = ""
        var types: [String: String] = [:]
        var gpu = false
        var ok: Bool { issue.isEmpty }
    }

    /// The structural check and the linked Metal check answer different questions.
    struct ShaderCheck: Equatable {
        enum Status: Equatable {
            case idle, checking, previous
            case passed(Int64, Bool)
            case failed(String)
        }

        let text: String
        var result: Status = .checking

        func status(for draft: String) -> Status {
            if draft == text { return result }
            return result == .checking ? .previous : .idle
        }

        static func verdict(_ reply: Result<JSON, RemoteError>) -> Status {
            switch reply {
            case .failure(let failure):
                return .failed(failure.message)
            case .success(let receipt):
                guard let count = receipt["inputs"].intValue, count > 0,
                      let added = receipt["new"].boolValue,
                      receipt["library_sha256"].stringValue?.count == 64 else {
                    return .failed("The shader compiler did not return a complete result.")
                }
                return .passed(count, added)
            }
        }
    }

    struct Trace: Equatable {
        var columns: [String: [JSON]] = [:]
        var samples = 0
        var issue = ""
        /// The columns in the graph's own order, each after those it is worked out from.
        var wires: [String] = []
        /// Worked out without compiling, and how far its floats may then be from the compiled ones, in units in the
        /// last place. The interpreter says so itself.
        var interpreted = false
        var tolerance = 0
        var difference: TraceDifference?
    }

    private(set) var entries: [Entry] = []
    /// The planner's domains, which are authored beside the graphs and end in them.
    private(set) var plans: [(path: String, domain: PlanDomain)] = []
    private(set) var operators: [(name: String, arity: Int)] = []
    private(set) var domains: [String] = []
    private(set) var loaded = false
    private(set) var problem = ""
    private(set) var checks: [String: Check] = [:]
    private(set) var traces: [String: Trace] = [:]
    private(set) var code: [String: (cpp: String, metal: String)] = [:]
    private(set) var saving: [String: String] = [:]
    private(set) var shaderRecipe: String?
    private var shaders: [String: ShaderCheck] = [:]
    var inputs: [String: JSONObject] = [:]
    /// Which of a graph's own examples drives its trace.
    var example: [String: Int] = [:]
    var sample = 0

    private let service: EngineService
    /// Compiles traces. It can wait for the machine for an hour, so it is a process of its own.
    private let compiler: EngineService
    private let workspace: Workspace
    @ObservationIgnored private var examined: [String: String] = [:]
    @ObservationIgnored private var loading = false
    @ObservationIgnored private var tracing: [String: GraphTracing] = [:]
    /// The one draft the compiler is at, and the pause in the editing that the next one waits for.
    @ObservationIgnored private var compiling: (path: String, draft: Int)?
    @ObservationIgnored private var pause: Task<Void, Never>?

    init(workspace: Workspace, service: EngineService) {
        self.workspace = workspace
        self.service = service
        compiler = EngineService(workspace: workspace)
    }

    func load(force: Bool = false) {
        guard !loading, force || !loaded else { return }
        loading = true
        plans = PlanCatalog.scan(workspace)
        service.request("graph.catalogue") { result in
            Task { @MainActor in
                self.loading = false
                switch result {
                case .success(let found):
                    self.entries = (found["graphs"].arrayValue ?? []).map { entry in
                        Entry(
                            name: entry["name"].stringValue ?? "?", domain: entry["domain"].stringValue ?? "",
                            nodes: Int(entry["nodes"].intValue ?? 0), issue: entry["issue"].stringValue ?? "",
                            blocked: entry["out_of_step"].stringValue ?? "")
                    }
                    self.operators = (found["operators"].objectValue?.members ?? []).map { ($0.key, Int($0.value.intValue ?? 1)) }
                    self.domains = (found["domains"].arrayValue ?? []).compactMap(\.stringValue)
                    self.shaderRecipe = found["shaderRecipe"].stringValue
                    self.problem = ""
                    self.loaded = true
                case .failure(let failure):
                    self.problem = failure.message
                }
            }
        }
    }

    /// Asks the compiler about a document as it stands, and traces it. When nothing has changed, all that is still
    /// asked for is a compiled trace that has not come.
    func examine(_ document: Document) {
        let text = document.working.text
        let drive = self.drive(document)
        let key = text + "|" + JSON.object(drive.values).serialized() + JSON.array(drive.keys).serialized()
        guard examined[document.path] != key else { return compileAfterPause(document.path) }
        examined[document.path] = key
        if let previous = shaders[document.path], previous.status(for: text) == .idle {
            shaders[document.path] = nil
        }
        if let draft = tracing[document.path, default: GraphTracing()].change(text: text, values: drive.values, keys: drive.keys) {
            interpret(document.path, draft)
        }
    }

    /// Asks whether a draft is valid and what it computes. Neither compiles anything, so both answers are there in
    /// milliseconds, in this order.
    private func interpret(_ path: String, _ draft: GraphTracing.Draft) {
        var payload = JSONObject()
        payload["text"] = .string(draft.text)
        service.request("graph.check", payload) { result in
            Task { @MainActor in
                switch result {
                case .success(let found):
                    var types: [String: String] = [:]
                    for member in found["types"].objectValue?.members ?? [] { types[member.key] = member.value.stringValue ?? "" }
                    for member in found["outputs"].objectValue?.members ?? [] { types["@" + member.key] = member.value.stringValue ?? "" }
                    self.checks[path] = Check(issue: "", types: types, gpu: found["gpu"].boolValue ?? false)
                case .failure(let failure):
                    self.checks[path] = Check(issue: failure.message, types: self.checks[path]?.types ?? [:])
                }
            }
        }
        payload["values"] = .object(draft.values)
        payload["keys"] = .array(draft.keys)
        payload["quick"] = true
        service.request("graph.trace", payload) { result in
            Task { @MainActor in
                // A graph that is not valid keeps the values it had when it last was.
                let next = self.checks[path]?.ok == true
                    ? self.show(path) { $0.interpreted(Trace(result), for: draft.number) }
                    : self.show(path) { $0.interpreted(nil, for: draft.number) }
                if let next { self.interpret(path, next) } else { self.compileAfterPause(path) }
            }
        }
    }

    /// The examples a graph carries: named input values, with changes at chosen frames.
    func examples(_ document: Document) -> [String] {
        (document.value["examples"].arrayValue ?? []).map { $0["name"].stringValue ?? "Example" }
    }

    /// What the trace is run with: the chosen example, then anything set by hand over it.
    private func drive(_ document: Document) -> (values: JSONObject, keys: [JSON]) {
        let examples = document.value["examples"].arrayValue ?? []
        let chosen = example[document.path] ?? 0
        var values = JSONObject()
        var keys: [JSON] = []
        if examples.indices.contains(chosen) {
            values = examples[chosen]["values"].objectValue ?? JSONObject()
            keys = examples[chosen]["keys"].arrayValue ?? []
        }
        for member in inputs[document.path]?.members ?? [] {
            values[member.key] = member.value
            // A value set by hand holds for the whole trace.
            keys.removeAll { $0["port"].stringValue == member.key }
        }
        return (values, keys)
    }

    /// Has the newest draft compiled and run as well, once the editing pauses. The engine makes a small program for
    /// that, behind the machine's job lock. Only the draft last looked at waits there: one that has been edited since,
    /// or left for another graph, gives its place up.
    private func compileAfterPause(_ path: String) {
        pause?.cancel()
        pause = Task {
            try? await Task.sleep(for: .milliseconds(600))
            guard !Task.isCancelled, let draft = self.tracing[path]?.uncompiled else { return }
            if let current = self.compiling {
                if current == (path, draft.number) { return }
                self.compiler.stop()
            }
            self.compiling = (path, draft.number)
            var payload = JSONObject()
            payload["text"] = .string(draft.text)
            payload["values"] = .object(draft.values)
            payload["keys"] = .array(draft.keys)
            self.compiler.request("graph.trace", payload) { result in
                Task { @MainActor in
                    guard let current = self.compiling, current == (path, draft.number) else { return }
                    self.compiling = nil
                    self.show(path) { $0.compiled(Trace(result), for: draft.number) }
                }
            }
        }
    }

    /// Puts an answer to a graph's tracing, and what that then shows on screen.
    @discardableResult
    private func show<Answer>(_ path: String, _ take: (inout GraphTracing) -> Answer) -> Answer {
        let answer = take(&tracing[path, default: GraphTracing()])
        traces[path] = tracing[path]?.shown
        return answer
    }

    // A button or a keyboard shortcut may fire before the text field loses focus.
    // Keep the name with its document until the inspector or a command accepts it.
    private struct NameEdit {
        let id: String
        let text: String
        weak var navigator: StudioNavigator?
    }

    private var names: [String: NameEdit] = [:]

    func editingName(_ document: Document) -> Bool { names[document.path] != nil }

    func cancelName(_ document: Document) { names[document.path] = nil }

    func nameField(_ document: Document, _ box: GraphScene.Box, _ navigator: StudioNavigator) -> Binding<String?> {
        let path = document.path
        return Binding(
            get: { [weak self] in
                guard let field = self?.names[path], field.id == box.id else { return nil }
                return field.text
            },
            set: { [weak self, weak navigator] text in
                if let text, text != box.name {
                    self?.names[path] = NameEdit(id: box.id, text: text, navigator: navigator)
                } else if self?.names[path]?.id == box.id {
                    self?.names[path] = nil
                }
            })
    }

    @discardableResult
    func finishName(_ document: Document) -> Bool {
        let path = document.path
        guard let field = names[path] else { return true }
        let scene = GraphScene.build(document.value, types: checks[path]?.types ?? [:])
        guard let box = scene.box(field.id) else { cancelName(document); return false }
        let key = field.text.trimmingCharacters(in: .whitespacesAndNewlines)
        if key != box.name {
            if box.role == .output {
                guard document.edit({ try $0.renameKey(box.path, to: key) }) else { return false }
            } else if !GraphEdits.rename(document, box, to: key, in: scene) { return false }
            if let nav = field.navigator, nav.current?.key == path + "#" + box.id {
                let member = (box.role == .output ? "output/" : "node/") + key
                nav.open(ObjectRef(.graphs, "node", path + "#" + member, title: key))
            }
        }
        cancelName(document)
        return true
    }

    func shaderStatus(_ document: Document) -> ShaderCheck.Status {
        let state = shaders[document.path]?.status(for: document.working.text) ?? .idle
        if editingName(document) { return state == .checking || state == .previous ? .previous : .idle }
        return state
    }

    struct OutputRepair: Equatable {
        let before: String
        let after: String

        // A missing member might belong to a different graph, be a removal or
        // have multiple possible replacements. Only offer an unambiguous rename.
        @MainActor static func match(_ message: String, in document: Document) -> Self? {
            let error = #/: error: no member named '(\w+)' in '(?:\w+::)*(\w+)::Outputs'/#
            guard document.isDirty, !document.conflicted, let hit = message.firstMatch(of: error),
                  let name = document.value["name"].stringValue, hit.2 == name,
                  let saved = document.savedValue, saved["name"].stringValue == name,
                  let original = saved["outputs"].objectValue, let current = document.value["outputs"].objectValue
            else { return nil }
            let missing = String(hit.1)
            guard let source = original[missing], current[missing] == nil else { return nil }
            let matches = current.members.filter { original[$0.key] == nil && $0.value == source }
            guard matches.count == 1 else { return nil }
            return Self(before: missing, after: matches[0].key)
        }
    }

    @discardableResult
    func restoreOutput(_ repair: OutputRepair, in document: Document, navigator: StudioNavigator) -> Bool {
        guard case .failed(let message) = shaderStatus(document),
              OutputRepair.match(message, in: document) == repair, saving[document.path] == nil,
              let box = GraphScene.build(document.value, types: checks[document.path]?.types ?? [:]).box("output/" + repair.after)
        else { return false }
        nameField(document, box, navigator).wrappedValue = repair.before
        return finishName(document)
    }

    /// Keep the preview service available to the rest of the editor while Metal waits for the machine.
    func checkInGame(_ document: Document) {
        let path = document.path
        guard shaderRecipe != nil, let check = checks[path], check.ok, check.gpu,
              saving[path] == nil, shaders[path]?.result != .checking, finishName(document) else { return }
        let submitted = document.working.text
        var payload = JSONObject()
        payload["text"] = .string(submitted)
        shaders[path] = ShaderCheck(text: submitted)
        service.once("graph.check_shader", payload) { result in
            Task { @MainActor in
                guard self.shaders[path]?.text == submitted else { return }
                self.shaders[path] = document.working.text == submitted
                    ? ShaderCheck(text: submitted, result: ShaderCheck.verdict(result))
                    : nil
            }
        }
    }

    func generate(_ document: Document) {
        guard finishName(document) else { return }
        let submitted = document.working.text
        var payload = JSONObject()
        payload["text"] = .string(submitted)
        let path = document.path
        self.code[path] = nil
        service.request("graph.code", payload) { result in
            Task { @MainActor in
                guard document.working.text == submitted else { return }
                if case .success(let found) = result {
                    self.code[path] = (found["cpp"].stringValue ?? "", found["metal"].stringValue ?? "")
                } else if case .failure(let failure) = result {
                    self.code[path] = ("// " + failure.message, "")
                }
            }
        }
    }

    /// Publishes a graph the way the engine's own editor does: validated, traced, its generated
    /// code written with it, under the machine's build lock. That lock can be busy for a while, so
    /// this runs apart and reports back.
    func publish(_ document: Document, done: @escaping (Bool) -> Void) {
        let path = document.path
        guard saving[path] == nil, shaders[path]?.result != .checking, finishName(document) else { done(false); return }
        shaders[path] = nil
        let submitted = document.working.text
        var payload = JSONObject()
        payload["text"] = .string(submitted)
        payload["revision"] = .string(document.baseRevision)
        saving[path] = "Publishing"
        service.once("graph.save", payload) { result in
            Task { @MainActor in
                self.saving[path] = nil
                switch result {
                case .success(let reply):
                    document.acknowledgePublish(submitted, revision: reply["revision"].stringValue)
                    self.examined[path] = nil
                    self.load(force: true)
                    done(true)
                case .failure(let failure):
                    if document.working.text == submitted {
                        if failure.message.hasPrefix("Game shader check failed") {
                            self.shaders[path] = ShaderCheck(text: submitted, result: .failed(failure.message))
                        } else {
                            let old = self.checks[path] ?? Check()
                            self.checks[path] = Check(issue: failure.message, types: old.types, gpu: old.gpu)
                        }
                    }
                    if failure.code == RemoteError.busy {
                        document.markConflicted(failure.message)
                    }
                    done(false)
                }
            }
        }
    }
}
