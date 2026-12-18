import AppKit
import OrraKit
import SwiftUI

/// The modules a guide can name, and how to open one. A name written in code type or in a box of a
/// diagram takes the reader to the system it belongs to.
struct GuideNames: Sendable {
    /// Module path by name.
    var modules: [String: String] = [:]
    var open: @MainActor @Sendable (String) -> Void = { _ in }

    /// The module a piece of code names: `Console.hpp`, `GpuVfxPipeline::encode()`, `SaveJournal`.
    /// A plain word such as `Server` is taken for a module only when it is written as a file.
    func module(in text: String) -> String? {
        guard !modules.isEmpty else { return nil }
        for part in text.split(whereSeparator: { !($0.isLetter || $0.isNumber || $0 == "_" || $0 == "." || $0 == ":") }) {
            for piece in part.components(separatedBy: "::") {
                let name = piece.split(separator: ".").first.map(String.init) ?? ""
                let file = [".hpp", ".h", ".metal", ".mm", ".cpp"].contains { piece.hasSuffix($0) }
                let compound = name.filter { $0.isUppercase || $0.isNumber }.count > 1
                if file || compound, let path = modules[name] { return path }
            }
        }
        return nil
    }
}

private struct GuideNamesKey: EnvironmentKey {
    static let defaultValue = GuideNames()
}

extension EnvironmentValues {
    var guideNames: GuideNames {
        get { self[GuideNamesKey.self] }
        set { self[GuideNamesKey.self] = newValue }
    }
}

/// A diagram from a guide, drawn.
struct DiagramView: View {
    let diagram: Diagram
    /// The text it was read from, which its layout is remembered by.
    let source: String

    var body: some View {
        switch diagram {
        case .flow(let flow): FlowDiagramView(figure: DiagramShelf.flow(flow, source: source))
        case .sequence(let sequence): SequenceDiagramView(plan: DiagramShelf.sequence(sequence, source: source))
        case .chart(let chart): ChartDiagramView(chart: chart)
        }
    }
}

/// Layouts already worked out. A guide is scrolled through many times and its diagrams do not change.
@MainActor
enum DiagramShelf {
    private static var flows: [String: FlowFigure] = [:]
    private static var sequences: [String: SequencePlan] = [:]

    static func flow(_ diagram: FlowDiagram, source: String) -> FlowFigure {
        if let known = flows[source] { return known }
        let made = FlowFigure(diagram)
        flows[source] = made
        return made
    }

    static func sequence(_ diagram: SequenceDiagram, source: String) -> SequencePlan {
        if let known = sequences[source] { return known }
        let made = SequencePlan(diagram)
        sequences[source] = made
        return made
    }
}

/// The colours a figure is drawn in, on a surface of its own.
private enum Ink {
    static let surface = Color(hex: 0x0E1118)
    static let box = Color(hex: 0x1C212D)
    static let edge = Color.white.opacity(0.16)
    static let line = Color.white.opacity(0.42)
    static let group = Color.white.opacity(0.035)
}

extension GraphicsContext {
    /// Draws measured text with its middle at a point, or its left edge there when `leading`.
    func draw(_ text: DiagramText, at middle: CGPoint, colour: Color, leading: Bool = false) {
        let font = Font(text.font as CTFont)
        var y = middle.y - text.size.height / 2 + text.lineHeight / 2
        for line in text.lines {
            if !line.isEmpty {
                draw(Text(line).font(font).foregroundColor(colour), at: CGPoint(x: middle.x, y: y), anchor: leading ? .leading : .center)
            }
            y += text.lineHeight
        }
    }
}

/// Shows a figure at its own size, or smaller when the page is narrower. Past the point where its
/// words would be too small to read it keeps its size and scrolls sideways.
private struct FittedFigure<Content: View>: View {
    let size: CGSize
    @ViewBuilder let content: (CGFloat) -> Content
    @State private var width: CGFloat = 800

    var body: some View {
        let scale = min(1, max(width / max(size.width, 1), 0.66))
        ScrollView(.horizontal, showsIndicators: false) {
            content(scale).frame(width: size.width * scale, height: size.height * scale)
        }
        .frame(height: size.height * scale)
        .frame(maxWidth: size.width * scale, alignment: .leading)
        .frame(maxWidth: .infinity, alignment: .leading)
        .onGeometryChange(for: CGFloat.self) { $0.size.width } action: { width = $0 }
        .padding(16)
        .background(RoundedRectangle(cornerRadius: 14, style: .continuous).fill(Ink.surface))
        .overlay(RoundedRectangle(cornerRadius: 14, style: .continuous).strokeBorder(Theme.raisedEdge))
    }
}

// MARK: - Boxes joined by lines

/// A flow diagram with its words measured and its boxes placed.
struct FlowFigure {
    struct Face {
        let title: DiagramText
        let rows: [DiagramText]
        let size: CGSize
    }

    let diagram: FlowDiagram
    let faces: [String: Face]
    let labels: [Int: DiagramText]
    let titles: [String: DiagramText]
    let plan: FlowPlan

    init(_ diagram: FlowDiagram) {
        self.diagram = diagram
        let medium = DiagramText.face("Roboto-Medium", 12)
        let bold = DiagramText.face("Roboto-Bold", 12)
        let regular = DiagramText.face("Roboto-Regular", 11)
        let mono = NSFont(name: "DroidSansMono", size: 10.5) ?? .monospacedSystemFont(ofSize: 10.5, weight: .regular)

        var faces: [String: Face] = [:]
        for node in diagram.nodes {
            switch node.shape {
            case .start, .end:
                faces[node.id] = Face(title: DiagramText("", font: regular, width: 10), rows: [], size: CGSize(width: 18, height: 18))
            case .note:
                let text = DiagramText(node.title, font: regular, width: 210)
                faces[node.id] = Face(title: text, rows: [], size: CGSize(width: text.size.width + 22, height: text.size.height + 14))
            case .record:
                let title = DiagramText(node.title, font: bold, width: 280)
                let rows = node.rows.map { DiagramText($0, font: mono, width: 340) }
                let width = max(title.size.width, rows.map(\.size.width).max() ?? 0) + 24
                let body = rows.isEmpty ? 0 : rows.reduce(0) { $0 + $1.size.height + 1 } + 11
                faces[node.id] = Face(title: title, rows: rows, size: CGSize(width: max(width, 90), height: title.size.height + 14 + body))
            case .decision:
                let title = DiagramText(node.title.isEmpty ? "?" : node.title, font: medium, width: 200)
                faces[node.id] = Face(title: title, rows: [], size: CGSize(width: title.size.width + 46, height: title.size.height + 20))
            case .circle:
                let title = DiagramText(node.title, font: medium, width: 120)
                let side = max(title.size.width, title.size.height) + 22
                faces[node.id] = Face(title: title, rows: [], size: CGSize(width: side, height: side))
            case .box, .round:
                let title = DiagramText(node.title, font: medium, width: 220)
                let rows = node.rows.map { DiagramText($0, font: regular, width: 230) }
                let width = max(title.size.width, rows.map(\.size.width).max() ?? 0) + 26
                let body = rows.isEmpty ? 0 : rows.reduce(0) { $0 + $1.size.height } + 4
                faces[node.id] = Face(title: title, rows: rows, size: CGSize(width: max(width, 56), height: title.size.height + 16 + body))
            }
        }
        self.faces = faces
        var labels: [Int: DiagramText] = [:]
        for (number, link) in diagram.links.enumerated() where !link.label.isEmpty {
            labels[number] = DiagramText(link.label, font: regular, width: diagram.horizontal ? 150 : 190)
        }
        self.labels = labels
        titles = Dictionary(diagram.groups.map { ($0.id, DiagramText($0.title, font: bold, width: 420)) }, uniquingKeysWith: { first, _ in first })
        plan = FlowPlan(diagram, sizes: faces.mapValues(\.size), labels: labels.mapValues(\.size), titles: titles.mapValues(\.size.width))
    }
}

private struct FlowDiagramView: View {
    let figure: FlowFigure
    @Environment(\.guideNames) private var names
    @State private var hovered: String?
    private let margin: CGFloat = 6

    var body: some View {
        let size = CGSize(width: figure.plan.size.width + margin * 2, height: figure.plan.size.height + margin * 2)
        FittedFigure(size: size) { scale in
            Canvas { context, _ in
                context.scaleBy(x: scale, y: scale)
                context.translateBy(x: margin, y: margin)
                draw(&context)
            }
            .onContinuousHover { phase in
                if case .active(let at) = phase {
                    hovered = box(at: CGPoint(x: at.x / scale - margin, y: at.y / scale - margin))
                } else {
                    hovered = nil
                }
            }
            .onTapGesture { at in
                let place = CGPoint(x: at.x / scale - margin, y: at.y / scale - margin)
                if let id = box(at: place), let path = module(id) { names.open(path) }
            }
            .pointerStyle(hovered.flatMap(module) == nil ? nil : .link)
        }
        .help(hovered.flatMap(module).map { "Open " + (($0 as NSString).lastPathComponent as NSString).deletingPathExtension } ?? "")
    }

    private func box(at place: CGPoint) -> String? {
        figure.diagram.nodes.first { figure.plan.nodes[$0.id]?.contains(place) == true }?.id
    }

    private func module(_ id: String) -> String? {
        figure.diagram.nodes.first { $0.id == id }.flatMap { names.module(in: $0.title) ?? names.module(in: $0.id) }
    }

    /// What the pointed-at box is joined to, which stays bright while the rest steps back.
    private var near: Set<String>? {
        guard let hovered else { return nil }
        return figure.diagram.links.reduce(into: [hovered]) { out, link in
            if link.from == hovered { out.insert(link.to) }
            if link.to == hovered { out.insert(link.from) }
        }
    }

    private func draw(_ context: inout GraphicsContext) {
        let near = near
        for group in figure.diagram.groups {
            guard let frame = figure.plan.groups[group.id] else { continue }
            let shape = Path(roundedRect: frame, cornerRadius: 12, style: .continuous)
            context.fill(shape, with: .color(Ink.group))
            context.stroke(shape, with: .color(Theme.hairline), lineWidth: 1)
            if let title = figure.titles[group.id] {
                context.draw(title, at: CGPoint(x: frame.minX + 14, y: frame.minY + FlowPlan.groupTitle / 2 + 1), colour: Theme.muted, leading: true)
            }
        }
        for route in figure.plan.routes {
            let link = figure.diagram.links[route.link]
            let touched = hovered.map { link.from == $0 || link.to == $0 } ?? false
            let colour = touched ? Theme.gold : Ink.line.opacity(near == nil || touched ? 1 : 0.3)
            stroke(route, link, colour, touched, &context)
        }
        for route in figure.plan.routes {
            guard let text = figure.labels[route.link], let frame = route.label else { continue }
            let link = figure.diagram.links[route.link]
            let touched = hovered.map { link.from == $0 || link.to == $0 } ?? false
            context.fill(Path(roundedRect: frame.insetBy(dx: -4, dy: -1), cornerRadius: 5), with: .color(Ink.surface))
            context.draw(text, at: CGPoint(x: frame.midX, y: frame.midY), colour: touched ? Theme.goldBright : Theme.muted.opacity(near == nil || touched ? 1 : 0.35))
        }
        for node in figure.diagram.nodes {
            guard let frame = figure.plan.nodes[node.id], let face = figure.faces[node.id] else { continue }
            var layer = context
            if let near, !near.contains(node.id) { layer.opacity = 0.4 }
            draw(node, face, frame, &layer)
        }
    }

    private func draw(_ node: FlowDiagram.Node, _ face: FlowFigure.Face, _ frame: CGRect, _ context: inout GraphicsContext) {
        let lit = hovered == node.id
        let middle = CGPoint(x: frame.midX, y: frame.midY)
        switch node.shape {
        case .start:
            context.fill(Path(ellipseIn: frame.insetBy(dx: 2, dy: 2)), with: .color(Theme.gold))
        case .end:
            context.stroke(Path(ellipseIn: frame.insetBy(dx: 1.5, dy: 1.5)), with: .color(Theme.gold), lineWidth: 1.5)
            context.fill(Path(ellipseIn: frame.insetBy(dx: 5, dy: 5)), with: .color(Theme.gold))
        case .note:
            context.fill(Path(roundedRect: frame, cornerRadius: 6), with: .color(Theme.gold.opacity(0.12)))
            context.draw(face.title, at: middle, colour: Theme.text)
        case .decision:
            var shape = Path()
            let tip: CGFloat = min(16, frame.height / 2)
            shape.move(to: CGPoint(x: frame.minX, y: frame.midY))
            shape.addLine(to: CGPoint(x: frame.minX + tip, y: frame.minY))
            shape.addLine(to: CGPoint(x: frame.maxX - tip, y: frame.minY))
            shape.addLine(to: CGPoint(x: frame.maxX, y: frame.midY))
            shape.addLine(to: CGPoint(x: frame.maxX - tip, y: frame.maxY))
            shape.addLine(to: CGPoint(x: frame.minX + tip, y: frame.maxY))
            shape.closeSubpath()
            context.fill(shape, with: .color(Color(hex: 0x2A2419)))
            context.stroke(shape, with: .color(Theme.gold.opacity(lit ? 1 : 0.55)), lineWidth: lit ? 1.6 : 1)
            context.draw(face.title, at: middle, colour: Theme.ink)
        case .circle, .box, .round, .record:
            let radius: CGFloat = node.shape == .circle ? frame.width / 2 : node.shape == .round ? min(16, frame.height / 2) : 8
            let shape = Path(roundedRect: frame, cornerRadius: radius, style: .continuous)
            context.fill(shape, with: .color(Ink.box))
            context.stroke(shape, with: .color(lit ? Theme.gold : Ink.edge), lineWidth: lit ? 1.6 : 1)
            if node.shape == .record {
                let head = CGRect(x: frame.minX, y: frame.minY, width: frame.width, height: face.title.size.height + 14)
                context.draw(face.title, at: CGPoint(x: head.midX, y: head.midY), colour: Theme.ink)
                guard !face.rows.isEmpty else { break }
                context.fill(Path(CGRect(x: frame.minX, y: head.maxY - 0.5, width: frame.width, height: 1)), with: .color(Ink.edge))
                var y = head.maxY + 6
                for row in face.rows {
                    context.draw(row, at: CGPoint(x: frame.minX + 12, y: y + row.size.height / 2), colour: Theme.text, leading: true)
                    y += row.size.height + 1
                }
            } else if face.rows.isEmpty {
                context.draw(face.title, at: middle, colour: Theme.ink)
            } else {
                var y = frame.minY + 8
                context.draw(face.title, at: CGPoint(x: frame.midX, y: y + face.title.size.height / 2), colour: Theme.ink)
                y += face.title.size.height + 4
                for row in face.rows {
                    context.draw(row, at: CGPoint(x: frame.midX, y: y + row.size.height / 2), colour: Theme.muted)
                    y += row.size.height
                }
            }
            // A box that names a module of the engine opens it.
            if module(node.id) != nil { context.fill(Path(ellipseIn: CGRect(x: frame.maxX - 9, y: frame.minY + 4, width: 5, height: 5)), with: .color(Theme.gold)) }
        }
    }

    private func stroke(_ route: FlowPlan.Route, _ link: FlowDiagram.Link, _ colour: Color, _ lit: Bool, _ context: inout GraphicsContext) {
        let horizontal = figure.diagram.horizontal
        guard let first = route.points.first, let last = route.points.last, route.points.count > 1 else { return }
        var path = Path()
        path.move(to: first)
        for (from, to) in zip(route.points, route.points.dropFirst()) {
            let middle = horizontal ? (from.x + to.x) / 2 : (from.y + to.y) / 2
            path.addCurve(
                to: to, control1: horizontal ? CGPoint(x: middle, y: from.y) : CGPoint(x: from.x, y: middle),
                control2: horizontal ? CGPoint(x: middle, y: to.y) : CGPoint(x: to.x, y: middle))
        }
        let width: CGFloat = link.thick ? 2.4 : lit ? 1.8 : 1.3
        context.stroke(path, with: .color(colour), style: StrokeStyle(lineWidth: width, lineCap: .round, dash: link.dashed ? [4, 4] : []))
        func direction(_ from: CGPoint, _ to: CGPoint) -> CGVector {
            horizontal ? CGVector(dx: to.x >= from.x ? 1 : -1, dy: 0) : CGVector(dx: 0, dy: to.y >= from.y ? 1 : -1)
        }
        let before = route.points[route.points.count - 2]
        mark(link.end, at: last, toward: direction(before, last), colour, &context)
        mark(link.start, at: first, toward: direction(route.points[1], first), colour, &context)
        let small = DiagramText.face("Roboto-Bold", 10)
        for (text, at, from) in [(link.startText, first, route.points[1]), (link.endText, last, before)] where !text.isEmpty {
            let way = direction(from, at)
            context.draw(
                DiagramText(text, font: small, width: 60), at: CGPoint(x: at.x - way.dx * 18 + abs(way.dy) * 13, y: at.y - way.dy * 10 - abs(way.dx) * 8), colour: Theme.muted)
        }
    }

    /// What a line ends in, with its tip at a point and pointing along a direction.
    private func mark(_ mark: FlowDiagram.Mark, at tip: CGPoint, toward way: CGVector, _ colour: Color, _ context: inout GraphicsContext) {
        func point(_ back: CGFloat, _ aside: CGFloat) -> CGPoint {
            CGPoint(x: tip.x - way.dx * back - way.dy * aside, y: tip.y - way.dy * back + way.dx * aside)
        }
        var shape = Path()
        switch mark {
        case .none:
            return
        case .arrow:
            shape.addLines([tip, point(8, 4), point(8, -4)])
            shape.closeSubpath()
            context.fill(shape, with: .color(colour))
        case .triangle:
            shape.addLines([tip, point(11, 6.5), point(11, -6.5)])
            shape.closeSubpath()
            context.fill(shape, with: .color(Ink.surface))
            context.stroke(shape, with: .color(colour), lineWidth: 1.3)
        case .diamond, .hollow:
            shape.addLines([tip, point(7, 4.5), point(14, 0), point(7, -4.5)])
            shape.closeSubpath()
            context.fill(shape, with: .color(mark == .diamond ? colour : Ink.surface))
            context.stroke(shape, with: .color(colour), lineWidth: 1.2)
        case .cross:
            shape.move(to: point(10, 4))
            shape.addLine(to: point(2, -4))
            shape.move(to: point(10, -4))
            shape.addLine(to: point(2, 4))
            context.stroke(shape, with: .color(Theme.red), lineWidth: 1.8)
        }
    }
}

// MARK: - Sequences

private struct SequenceDiagramView: View {
    let plan: SequencePlan

    var body: some View {
        FittedFigure(size: plan.size) { scale in
            Canvas { context, _ in
                context.scaleBy(x: scale, y: scale)
                draw(&context)
            }
        }
    }

    private func draw(_ context: inout GraphicsContext) {
        for frame in plan.frames.reversed() {
            let shape = Path(roundedRect: frame.rect, cornerRadius: 8, style: .continuous)
            context.fill(shape, with: .color(Ink.group))
            context.stroke(shape, with: .color(Theme.blue.opacity(0.3)), lineWidth: 1)
        }
        for lane in plan.lanes {
            var line = Path()
            line.move(to: CGPoint(x: lane, y: plan.header))
            line.addLine(to: CGPoint(x: lane, y: plan.bottom))
            context.stroke(line, with: .color(Theme.hairline), lineWidth: 1)
        }
        for frame in plan.frames {
            let kind = DiagramText(frame.kind, font: DiagramText.face("Roboto-Bold", 10.5), width: 80)
            let tag = CGRect(x: frame.rect.minX + 6, y: frame.rect.minY + 5, width: kind.size.width + 14, height: 17)
            context.fill(Path(roundedRect: tag, cornerRadius: 5), with: .color(Theme.blue.opacity(0.2)))
            context.draw(kind, at: CGPoint(x: tag.midX, y: tag.midY), colour: Theme.blue)
            context.draw(frame.title, at: CGPoint(x: tag.maxX + 8, y: tag.minY + max(frame.title.size.height, 17) / 2), colour: Theme.muted, leading: true)
            for divide in frame.divides {
                var line = Path()
                line.move(to: CGPoint(x: frame.rect.minX, y: divide.y))
                line.addLine(to: CGPoint(x: frame.rect.maxX, y: divide.y))
                context.stroke(line, with: .color(Theme.blue.opacity(0.3)), style: StrokeStyle(lineWidth: 1, dash: [5, 4]))
                context.draw(divide.title, at: CGPoint(x: frame.rect.minX + 12, y: divide.y + 4 + divide.title.size.height / 2), colour: Theme.muted, leading: true)
            }
        }
        for note in plan.notes {
            context.fill(Path(roundedRect: note.frame, cornerRadius: 6), with: .color(Color(hex: 0x2A2419)))
            context.draw(note.text, at: CGPoint(x: note.frame.midX, y: note.frame.midY), colour: Theme.text)
        }
        for message in plan.messages { draw(message, &context) }
        heads(at: 0, &context)
        if plan.size.height > plan.bottom + plan.header { heads(at: plan.bottom, &context) }
    }

    private func heads(at y: CGFloat, _ context: inout GraphicsContext) {
        for (lane, title) in zip(plan.lanes, plan.titles) {
            let frame = CGRect(x: lane - title.size.width / 2 - 14, y: y, width: title.size.width + 28, height: plan.header)
            let shape = Path(roundedRect: frame, cornerRadius: 9, style: .continuous)
            context.fill(shape, with: .color(Ink.box))
            context.stroke(shape, with: .color(Ink.edge), lineWidth: 1)
            context.draw(title, at: CGPoint(x: frame.midX, y: frame.midY), colour: Theme.ink)
        }
    }

    private func draw(_ message: SequencePlan.Message, _ context: inout GraphicsContext) {
        let colour = message.lost ? Theme.red : message.dashed ? Theme.muted : Theme.gold
        let style = StrokeStyle(lineWidth: 1.4, lineCap: .round, dash: message.dashed ? [5, 4] : [])
        let backing = CGRect(
            x: message.textCentre.x - message.text.size.width / 2 - 3, y: message.textCentre.y - message.text.size.height / 2, width: message.text.size.width + 6,
            height: message.text.size.height)
        var line = Path()
        let tip: CGPoint
        let way: CGFloat
        if message.from == message.to {
            let height = max(message.text.size.height, 22)
            line.move(to: CGPoint(x: message.from, y: message.y + 2))
            line.addLine(to: CGPoint(x: message.from + 20, y: message.y + 2))
            line.addQuadCurve(to: CGPoint(x: message.from + 26, y: message.y + 8), control: CGPoint(x: message.from + 26, y: message.y + 2))
            line.addLine(to: CGPoint(x: message.from + 26, y: message.y + height - 8))
            line.addQuadCurve(to: CGPoint(x: message.from + 20, y: message.y + height - 2), control: CGPoint(x: message.from + 26, y: message.y + height - 2))
            line.addLine(to: CGPoint(x: message.from + 4, y: message.y + height - 2))
            tip = CGPoint(x: message.from + 1, y: message.y + height - 2)
            way = -1
        } else {
            way = message.to > message.from ? 1 : -1
            line.move(to: CGPoint(x: message.from, y: message.y))
            line.addLine(to: CGPoint(x: message.to - way * 3, y: message.y))
            tip = CGPoint(x: message.to - way, y: message.y)
        }
        // The words cover the lifelines they cross.
        context.fill(Path(roundedRect: backing, cornerRadius: 4), with: .color(Ink.surface.opacity(0.88)))
        context.stroke(line, with: .color(colour), style: style)
        func head(_ at: CGPoint, _ way: CGFloat) {
            var shape = Path()
            if message.lost {
                shape.move(to: CGPoint(x: at.x - way * 9, y: at.y - 4))
                shape.addLine(to: CGPoint(x: at.x - way, y: at.y + 4))
                shape.move(to: CGPoint(x: at.x - way * 9, y: at.y + 4))
                shape.addLine(to: CGPoint(x: at.x - way, y: at.y - 4))
                context.stroke(shape, with: .color(colour), lineWidth: 1.8)
            } else {
                shape.addLines([at, CGPoint(x: at.x - way * 8, y: at.y - 4), CGPoint(x: at.x - way * 8, y: at.y + 4)])
                shape.closeSubpath()
                context.fill(shape, with: .color(colour))
            }
        }
        head(tip, way)
        if message.both, message.from != message.to { head(CGPoint(x: message.from + way, y: message.y), -way) }
        context.draw(message.text, at: message.textCentre, colour: Theme.text)
        if let number = message.number {
            let at = CGPoint(x: message.from, y: message.y)
            context.fill(Path(ellipseIn: CGRect(x: at.x - 8, y: at.y - 8, width: 16, height: 16)), with: .color(Theme.gold))
            context.draw(DiagramText("\(number)", font: DiagramText.face("Roboto-Bold", 9.5), width: 20), at: at, colour: Theme.onGold)
        }
    }
}

// MARK: - Charts

/// The series colours, in the order they are given out. Checked against the dark surface for
/// lightness, contrast and colour-blind separation; a sixth series would be a table.
private let seriesColours: [Color] = [Color(hex: 0x338CED), Color(hex: 0xE76624), Color(hex: 0x00A888), Color(hex: 0xD28E05), Color(hex: 0xE24D8B)]

/// A chart from a guide. Bars lie on their side, because their names are long, with the number at
/// the tip of each; a chart with a line in it stands up and is read by pointing at it. Either can
/// be shown as the table of numbers it was made from.
private struct ChartDiagramView: View {
    let chart: ChartDiagram
    @State private var asTable = false

    private func name(_ index: Int) -> String {
        chart.series[index].name.isEmpty ? "Series \(index + 1)" : chart.series[index].name
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(alignment: .firstTextBaseline, spacing: 10) {
                VStack(alignment: .leading, spacing: 3) {
                    Text(chart.title).font(Theme.label(14, .bold)).foregroundStyle(Theme.ink).fixedSize(horizontal: false, vertical: true)
                    if !chart.up.isEmpty { Text(chart.up).font(Theme.label(12)).foregroundStyle(Theme.muted) }
                }
                Spacer(minLength: 8)
                Button(asTable ? "Chart" : "Table") { asTable.toggle() }
                    .buttonStyle(.studio).font(Theme.label(12, .medium)).foregroundStyle(Theme.gold)
            }
            if chart.series.count > 1, !asTable {
                Flowing(spacing: 14) {
                    ForEach(chart.series.indices, id: \.self) { index in
                        HStack(spacing: 6) {
                            RoundedRectangle(cornerRadius: 2).fill(seriesColours[index % seriesColours.count])
                                .frame(width: chart.series[index].line ? 14 : 9, height: chart.series[index].line ? 3 : 9)
                            Text(name(index)).font(Theme.label(12)).foregroundStyle(Theme.text)
                        }
                    }
                }
            }
            if asTable {
                table
            } else if chart.series.contains(where: \.line) {
                StandingChart(chart: chart, name: name)
            } else {
                bars
            }
        }
        .padding(16)
        .background(RoundedRectangle(cornerRadius: 14, style: .continuous).fill(Ink.surface))
        .overlay(RoundedRectangle(cornerRadius: 14, style: .continuous).strokeBorder(Theme.raisedEdge))
    }

    private var bars: some View {
        let most = max(chart.series.flatMap(\.values).max() ?? 1, 0.000_001)
        let font = DiagramText.face("Roboto-Regular", 12)
        let names = chart.categories.map { DiagramText($0, font: font, width: 230) }
        let column = min(230, names.map(\.size.width).max() ?? 80) + 2
        let figures = chart.series.flatMap(\.written).map { DiagramText($0, font: font, width: 200).size.width }.max() ?? 40
        return VStack(alignment: .leading, spacing: chart.series.count > 1 ? 10 : 7) {
            ForEach(chart.categories.indices, id: \.self) { at in
                HStack(alignment: .center, spacing: 10) {
                    Text(chart.categories[at]).font(Theme.label(12)).foregroundStyle(Theme.text).multilineTextAlignment(.trailing)
                        .fixedSize(horizontal: false, vertical: true).frame(width: column, alignment: .trailing)
                    VStack(alignment: .leading, spacing: 2) {
                        ForEach(chart.series.indices, id: \.self) { index in
                            if chart.series[index].values.indices.contains(at) {
                                GeometryReader { proxy in
                                    let room = max(proxy.size.width - figures - 10, 20)
                                    let value = chart.series[index].values[at]
                                    HStack(spacing: 7) {
                                        UnevenRoundedRectangle(bottomTrailingRadius: 4, topTrailingRadius: 4)
                                            .fill(seriesColours[index % seriesColours.count])
                                            .frame(width: max(2, room * max(value, 0) / most))
                                        Text(chart.series[index].written[at]).font(Theme.label(12)).foregroundStyle(Theme.ink).monospacedDigit().fixedSize()
                                    }
                                    .frame(maxHeight: .infinity)
                                }
                                .frame(height: chart.series.count > 1 ? 13 : 18)
                                .help("\(chart.categories[at])  \(chart.series.count > 1 ? name(index) + "  " : "")\(chart.series[index].written[at])")
                            }
                        }
                    }
                    .overlay(alignment: .leading) { Rectangle().fill(Theme.hairline).frame(width: 1).offset(x: -1) }
                }
            }
        }
    }

    private var table: some View {
        Grid(alignment: .trailing, horizontalSpacing: 22, verticalSpacing: 7) {
            GridRow {
                Text(chart.across).gridColumnAlignment(.leading)
                ForEach(chart.series.indices, id: \.self) { index in
                    Text(chart.series.count > 1 || !chart.series[index].name.isEmpty ? name(index) : chart.up).multilineTextAlignment(.trailing)
                }
            }
            .font(Theme.label(12)).foregroundStyle(Theme.muted)
            ForEach(chart.categories.indices, id: \.self) { at in
                GridRow {
                    Text(chart.categories[at]).foregroundStyle(Theme.text)
                    ForEach(chart.series.indices, id: \.self) { index in
                        Text(chart.series[index].written.indices.contains(at) ? chart.series[index].written[at] : "").foregroundStyle(Theme.ink).monospacedDigit()
                    }
                }
                .font(Theme.label(12))
            }
        }
    }
}

/// A chart with lines: one scale, a few clean ticks, and the numbers at whatever is pointed at.
private struct StandingChart: View {
    let chart: ChartDiagram
    let name: (Int) -> String
    @State private var pointed: Int?

    /// Clean steps that cover the data: 0, 10, 20, 30.
    private var ticks: [Double] {
        let values = chart.series.flatMap(\.values)
        let low = min(values.min() ?? 0, chart.low ?? 0, 0)
        let high = max(values.max() ?? 1, low + 0.000_001)
        let rough = (high - low) / 4
        let scale = pow(10, floor(log10(rough)))
        let step = ([1, 2, 2.5, 5, 10].first { $0 * scale >= rough } ?? 10) * scale
        return Array(stride(from: (low / step).rounded(.down) * step, through: (high / step).rounded(.up) * step + step * 0.01, by: step))
    }

    var body: some View {
        let ticks = ticks
        let low = ticks.first ?? 0
        let high = ticks.last ?? 1
        VStack(alignment: .leading, spacing: 6) {
            GeometryReader { proxy in
                let left: CGFloat = 46
                let plot = CGRect(x: left, y: 8, width: max(proxy.size.width - left - 14, 40), height: proxy.size.height - 44)
                let count = max(chart.categories.count, 1)
                let slot = plot.width / CGFloat(count)
                let place: (Int, Double) -> CGPoint = { at, value in
                    CGPoint(x: plot.minX + slot * (CGFloat(at) + 0.5), y: plot.maxY - plot.height * CGFloat((value - low) / (high - low)))
                }
                Canvas { context, _ in
                    let small = DiagramText.face("Roboto-Regular", 11)
                    for tick in ticks {
                        let y = place(0, tick).y
                        context.fill(Path(CGRect(x: plot.minX, y: y - 0.5, width: plot.width, height: 1)), with: .color(Color.white.opacity(tick == 0 ? 0.2 : 0.07)))
                        let text = DiagramText(Property.trimmed(tick), font: small, width: 60)
                        context.draw(text, at: CGPoint(x: plot.minX - 8 - text.size.width, y: y), colour: Theme.muted, leading: true)
                    }
                    // As many of the names as fit side by side.
                    let names = chart.categories.map { DiagramText($0, font: small, width: max(slot - 6, 44)) }
                    let every = max(1, Int((names.map(\.size.width).max() ?? 0) / slot) + 1)
                    for (at, text) in names.enumerated() where at % every == 0 {
                        context.draw(text, at: CGPoint(x: place(at, low).x, y: plot.maxY + 8 + text.size.height / 2), colour: Theme.muted)
                    }
                    if let pointed {
                        context.fill(Path(CGRect(x: place(pointed, low).x - 0.5, y: plot.minY, width: 1, height: plot.height)), with: .color(Color.white.opacity(0.3)))
                    }
                    let bars = chart.series.indices.filter { !chart.series[$0].line }
                    for (order, index) in bars.enumerated() {
                        let width = min(24, slot * 0.7 / CGFloat(bars.count))
                        for (at, value) in chart.series[index].values.enumerated() {
                            let top = place(at, value)
                            let x = top.x + (CGFloat(order) - CGFloat(bars.count) / 2) * (width + 2) + 1
                            let shape = UnevenRoundedRectangle(topLeadingRadius: 4, topTrailingRadius: 4)
                                .path(in: CGRect(x: x, y: top.y, width: width, height: max(1, place(at, max(low, 0)).y - top.y)))
                            context.fill(shape, with: .color(seriesColours[index % seriesColours.count]))
                        }
                    }
                    for index in chart.series.indices where chart.series[index].line {
                        var line = Path()
                        let points = chart.series[index].values.enumerated().map { place($0.offset, $0.element) }
                        line.addLines(points)
                        let colour = seriesColours[index % seriesColours.count]
                        context.stroke(line, with: .color(colour), style: StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round))
                        for (at, point) in points.enumerated() where at == pointed || points.count <= 12 {
                            context.fill(Path(ellipseIn: CGRect(x: point.x - 6, y: point.y - 6, width: 12, height: 12)), with: .color(Ink.surface))
                            context.fill(Path(ellipseIn: CGRect(x: point.x - 4, y: point.y - 4, width: 8, height: 8)), with: .color(colour))
                        }
                    }
                }
                .onContinuousHover { phase in
                    if case .active(let at) = phase, at.x >= plot.minX, at.x <= plot.maxX {
                        pointed = min(max(Int((at.x - plot.minX) / slot), 0), count - 1)
                    } else {
                        pointed = nil
                    }
                }
                .overlay(alignment: .topLeading) {
                    if let pointed {
                        VStack(alignment: .leading, spacing: 4) {
                            Text(chart.categories[pointed]).font(Theme.label(12, .bold)).foregroundStyle(Theme.ink)
                            ForEach(chart.series.indices, id: \.self) { index in
                                if chart.series[index].written.indices.contains(pointed) {
                                    HStack(spacing: 6) {
                                        Circle().fill(seriesColours[index % seriesColours.count]).frame(width: 7, height: 7)
                                        Text(chart.series[index].written[pointed]).font(Theme.label(12, .bold)).foregroundStyle(Theme.ink).monospacedDigit()
                                        Text(name(index)).font(Theme.label(12)).foregroundStyle(Theme.muted).lineLimit(1)
                                    }
                                }
                            }
                        }
                        .padding(10)
                        .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Color(hex: 0x1A1E28)))
                        .overlay(RoundedRectangle(cornerRadius: 10, style: .continuous).strokeBorder(Theme.hairline))
                        .frame(maxWidth: 300, alignment: .leading)
                        .fixedSize()
                        .offset(x: place(pointed, low).x > proxy.size.width * 0.6 ? place(pointed, low).x - 260 : place(pointed, low).x + 14, y: 10)
                        .allowsHitTesting(false)
                    }
                }
            }
            .frame(height: 260)
            if !chart.across.isEmpty { Text(chart.across).font(Theme.label(12)).foregroundStyle(Theme.muted).frame(maxWidth: .infinity) }
        }
    }
}

/// Things set in a line that goes on to the next when it is full.
private struct Flowing<Content: View>: View {
    let spacing: CGFloat
    @ViewBuilder let content: () -> Content
    var body: some View { FlowLayout(spacing: spacing) { content() } }
}
