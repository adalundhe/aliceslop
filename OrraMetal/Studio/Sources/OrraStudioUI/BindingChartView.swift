import OrraKit
import SwiftUI

/// Numbers of an answer over what they run along: each a line, gaps where the engine gave no number, and the place
/// looked at marked on every line. The mark is taken hold of and moved along the lines, which sets the input they
/// run along, or the moment of a performance.
struct BindingChartView: View {
    /// What is written under the chart and beside what it says: the name of what it runs along, and its unit.
    struct Along: Equatable {
        let label: String
        let unit: String
    }

    let chart: BindingChart
    let x: [Double]
    var log = false
    let along: Along
    /// The same numbers in an answer that is held, over places of their own.
    var held: BindingCurves?
    /// The value looked at, and what moves it. A chart of a list has neither.
    var now: Double?
    var refusals: [BindingCurves.Refusal] = []
    var move: ((Double) -> Void)?
    var height: CGFloat = 170
    @State private var pointer: CGFloat?
    @State private var moving = false

    private static let margin = (left: CGFloat(52), right: CGFloat(14), top: CGFloat(8), foot: CGFloat(20))

    private func tint(_ index: Int) -> Color { CurveChart.tint(chart.lines[index].tone) ?? CurveChart.tints[index % CurveChart.tints.count] }

    private var before: [BindingSeries?] { chart.lines.map { line in held?.series.first { $0.name == line.id } } }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(alignment: .firstTextBaseline, spacing: 6) {
                Text(chart.title).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                if !chart.unit.isEmpty { Text(chart.unit).font(Theme.label(11)).foregroundStyle(Theme.muted) }
                Spacer(minLength: 0)
            }
            .help(chart.lines.map(\.id).joined(separator: "\n"))
            if chart.lines.count > 1, chart.form != .switches {
                FlowLayout(spacing: 12) {
                    ForEach(Array(chart.lines.enumerated()), id: \.element.id) { index, line in
                        HStack(spacing: 6) {
                            Capsule().fill(tint(index)).frame(width: 14, height: 3)
                            Text(line.label).font(Theme.label(11)).foregroundStyle(Theme.text).lineLimit(1)
                        }
                        .help(line.id)
                    }
                }
            }
            GeometryReader { proxy in plot(proxy.size) }.frame(height: chart.form == .switches ? CGFloat(chart.lines.count) * 24 + 28 : height)
            Text(along.unit.isEmpty ? along.label : along.label + ", " + along.unit).font(Theme.label(11)).foregroundStyle(Theme.muted).frame(maxWidth: .infinity, alignment: .center)
        }
        .padding(14)
        .card()
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(chart.title) by \(along.label)")
    }

    private func plot(_ size: CGSize) -> some View {
        let margin = BindingChartView.margin
        let wide = max(size.width - margin.left - margin.right, 1), high = max(size.height - margin.top - margin.foot, 1)
        let across = BindingAxis(places: x, log: log)
        let up = chart.axis(with: before.compactMap { $0 })
        func column(_ value: Double) -> CGFloat { margin.left + wide * CGFloat(across.share(value)) }
        let looked = moving || pointer == nil ? now : pointer.map { across.value(Double(($0 - margin.left) / wide)) }
        return ZStack(alignment: .topLeading) {
            Canvas { context, _ in
                grounds(context, across: across, up: up, column: column, wide: wide, high: high)
                for (index, line) in chart.lines.enumerated() {
                    if let old = before[index], let held {
                        draw(old, held.x, row: index, in: context, up: up, column: column, high: high, style: (Theme.ink.opacity(0.45), StrokeStyle(lineWidth: 1, dash: [3, 3])))
                    }
                    draw(line.series, x, row: index, in: context, up: up, column: column, high: high, style: (tint(index), StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round)))
                }
                if let looked { mark(looked, in: context, up: up, column: column, high: high, firm: pointer == nil || moving) }
            }
            if let pointer, !moving, let looked {
                reading(looked).fixedSize().alignmentGuide(.leading) { box in
                    // It steps to the other side of the line before it would leave the picture.
                    pointer + box.width + 16 > size.width ? box.width + 10 - pointer : -(pointer + 10)
                }
            }
        }
        .contentShape(Rectangle())
        .onContinuousHover { phase in
            if case .active(let at) = phase, at.x >= margin.left - 4, at.x <= margin.left + wide + 4 { pointer = at.x } else { pointer = nil }
        }
        .gesture(DragGesture(minimumDistance: 0).onChanged { drag in
            guard let move else { return }
            moving = true
            move(across.value(Double((drag.location.x - margin.left) / wide)))
        }.onEnded { _ in moving = false }, including: move == nil ? .subviews : .all)
        .pointerStyle(move == nil ? nil : .columnResize)
    }

    /// The marks of both axes, and the stretches where the engine would not answer.
    private func grounds(_ context: GraphicsContext, across: BindingAxis, up: BindingAxis, column: (Double) -> CGFloat, wide: CGFloat, high: CGFloat) {
        let margin = BindingChartView.margin
        for refusal in refusals {
            let from = column(refusal.from), to = max(column(refusal.to), from + 2)
            context.fill(Path(CGRect(x: from, y: margin.top, width: to - from, height: high)), with: .color(Theme.amber.opacity(0.10)))
        }
        func write(_ text: String, _ at: CGPoint, _ anchor: UnitPoint) { context.draw(Text(text).font(Theme.label(10)).foregroundStyle(Theme.muted), at: at, anchor: anchor) }
        switch chart.form {
        case .amounts:
            for tick in up.ticks(about: 4) {
                let y = margin.top + high * (1 - CGFloat(up.share(tick.value)))
                context.fill(Path(CGRect(x: margin.left, y: y, width: wide, height: 1)), with: .color(Color.white.opacity(abs(tick.value) < 1e-12 ? 0.22 : 0.07)))
                write(tick.text, CGPoint(x: margin.left - 6, y: y), .trailing)
            }
        case .choice(let names):
            // The names themselves are read over the line; on the axis there is room for a level each.
            for place in names.indices where names.count <= 12 {
                let y = margin.top + high * (1 - CGFloat(up.share(Double(place))))
                context.fill(Path(CGRect(x: margin.left, y: y, width: wide, height: 1)), with: .color(Color.white.opacity(0.07)))
                let name = StageWords.name(names[place])
                write(name.count > 8 ? name.prefix(7) + "…" : name, CGPoint(x: margin.left - 6, y: y), .trailing)
            }
        case .switches:
            for (index, line) in chart.lines.enumerated() {
                let y = margin.top + (CGFloat(index) + 0.5) * high / CGFloat(chart.lines.count)
                context.fill(Path(CGRect(x: margin.left, y: y + 8, width: wide, height: 1)), with: .color(Color.white.opacity(0.07)))
                context.draw(Text(line.label).font(Theme.label(10)).foregroundStyle(Theme.text), at: CGPoint(x: margin.left + 2, y: y - 6), anchor: .leading)
            }
        }
        // Marks under the chart that would run into each other are left out.
        var end = -CGFloat.infinity
        for tick in across.ticks(about: max(Int(wide / 62), 2)) {
            let at = column(tick.value), text = context.resolve(Text(tick.text).font(Theme.label(10)).foregroundStyle(Theme.muted))
            let width = text.measure(in: CGSize(width: 200, height: 40)).width
            guard at - width / 2 > end + 6 else { continue }
            context.draw(text, at: CGPoint(x: at, y: margin.top + high + 12), anchor: .center)
            end = at + width / 2
        }
    }

    /// One line. Amounts are joined place by place; a choice or a switch holds until the next place, since there is
    /// nothing between two of them.
    private func draw(
        _ series: BindingSeries, _ x: [Double], row: Int, in context: GraphicsContext, up: BindingAxis, column: (Double) -> CGFloat, high: CGFloat, style: (Color, StrokeStyle)
    ) {
        let top = BindingChartView.margin.top
        if chart.form == .switches {
            let each = high / CGFloat(chart.lines.count), y = top + (CGFloat(row) + 0.5) * each + 5
            var bars = Path()
            for place in x.indices where (series.at(place) ?? 0) >= 0.5 {
                let next = place + 1 < x.count ? column(x[place + 1]) : column(x[place])
                bars.addRect(CGRect(x: column(x[place]), y: y, width: max(next - column(x[place]), 1.5), height: 4))
            }
            context.fill(bars, with: .color(style.0))
            return
        }
        var path = Path(), before: CGPoint?
        for place in x.indices {
            guard let value = series.at(place) else {
                before = nil
                continue
            }
            let at = CGPoint(x: column(x[place]), y: top + high * (1 - CGFloat(min(max(up.share(value), -0.05), 1.05))))
            if let before {
                if case .choice = chart.form { path.addLine(to: CGPoint(x: at.x, y: before.y)) }
                path.addLine(to: at)
            } else {
                path.move(to: at)
                // A number with none on either side of it is a dot, and would otherwise not be seen.
                if place + 1 >= x.count || series.at(place + 1) == nil { path.addEllipse(in: CGRect(x: at.x - 1, y: at.y - 1, width: 2, height: 2)) }
            }
            before = at
        }
        context.stroke(path, with: .color(style.0), style: style.1)
    }

    /// The value of a line at a place between two of its own.
    private func value(_ series: BindingSeries, at wanted: Double) -> Double? {
        guard let after = x.firstIndex(where: { $0 >= wanted }) else { return series.at(x.count - 1) }
        guard after > 0, x[after] != wanted else { return series.at(after) }
        let before = after - 1, share = (wanted - x[before]) / (x[after] - x[before])
        guard chart.form == .amounts else { return series.at(share < 0.5 ? before : after) }
        guard let low = series.at(before), let high = series.at(after) else { return nil }
        return low + (high - low) * share
    }

    private func mark(_ wanted: Double, in context: GraphicsContext, up: BindingAxis, column: (Double) -> CGFloat, high: CGFloat, firm: Bool) {
        let top = BindingChartView.margin.top, at = column(min(max(wanted, x.first ?? wanted), x.last ?? wanted))
        context.fill(Path(CGRect(x: at - 0.5, y: top, width: 1, height: high)), with: .color(Color.white.opacity(firm ? 0.5 : 0.3)))
        guard chart.form != .switches else { return }
        for (index, line) in chart.lines.enumerated() {
            guard let value = value(line.series, at: wanted) else { continue }
            let spot = CGPoint(x: at, y: top + high * (1 - CGFloat(min(max(up.share(value), 0), 1))))
            context.fill(Path(ellipseIn: CGRect(x: spot.x - 5.5, y: spot.y - 5.5, width: 11, height: 11)), with: .color(Color(hex: 0x12151D)))
            context.fill(Path(ellipseIn: CGRect(x: spot.x - 4, y: spot.y - 4, width: 8, height: 8)), with: .color(firm && move != nil ? Theme.gold : tint(index)))
        }
    }

    private func said(_ value: Double?) -> String {
        guard let value else { return "–" }
        switch chart.form {
        case .amounts: return BindingWords.number(value)
        case .choice(let names): return names.indices.contains(Int(value)) ? StageWords.name(names[Int(value)]) : BindingWords.number(value)
        case .switches: return value >= 0.5 ? "yes" : "no"
        }
    }

    /// What the lines are worth where the pointer is, and why there is nothing where there is not.
    private func reading(_ looked: Double) -> some View {
        let refused = refusals.first { looked >= $0.from && looked <= $0.to }
        return VStack(alignment: .leading, spacing: 4) {
            Text(BindingWords.number(looked) + (along.unit.isEmpty ? "" : " " + along.unit)).font(Theme.label(11)).foregroundStyle(Theme.muted)
            ForEach(Array(chart.lines.enumerated()), id: \.element.id) { index, line in
                HStack(spacing: 6) {
                    Circle().fill(tint(index)).frame(width: 7, height: 7)
                    Text(said(value(line.series, at: looked))).font(Theme.label(12, .bold)).foregroundStyle(Theme.ink).monospacedDigit()
                    if chart.lines.count > 1 { Text(line.label).font(Theme.label(11)).foregroundStyle(Theme.text) }
                }
            }
            if let refused { Text(refused.message).font(Theme.label(11)).foregroundStyle(Theme.amber).lineLimit(2).frame(maxWidth: 260, alignment: .leading) }
        }
        .padding(.horizontal, 10).padding(.vertical, 8)
        .background(RoundedRectangle(cornerRadius: 9, style: .continuous).fill(Color(hex: 0x1A1E28)))
        .overlay(RoundedRectangle(cornerRadius: 9, style: .continuous).strokeBorder(Theme.hairline))
        .allowsHitTesting(false)
    }
}

/// One number of an answer over two of the things that go in, in one hue from little to much. The two inputs stand
/// where the mark is, and dragging over the grid sets both.
struct BindingGridView: View {
    let grid: BindingGrid
    /// What the number, and the two it is over, are called.
    let title: String
    let unit: String
    let along: BindingChartView.Along
    let against: BindingChartView.Along
    let move: (Double, Double) -> Void
    @State private var pointer: CGPoint?

    private static let margin = (left: CGFloat(52), right: CGFloat(14), top: CGFloat(8), foot: CGFloat(20))

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(alignment: .firstTextBaseline, spacing: 6) {
                Text(title).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                if !unit.isEmpty { Text(unit).font(Theme.label(11)).foregroundStyle(Theme.muted) }
                Spacer(minLength: 8)
                if let span = grid.span {
                    Text(BindingWords.number(span.lowerBound)).font(Theme.mono(11)).foregroundStyle(Theme.text)
                    LinearGradient(colors: StageFieldRamp.colours, startPoint: .leading, endPoint: .trailing).frame(width: 90, height: 8).clipShape(Capsule())
                    Text(BindingWords.number(span.upperBound)).font(Theme.mono(11)).foregroundStyle(Theme.text)
                } else {
                    Text("No values").font(Theme.label(11)).foregroundStyle(Theme.muted)
                }
            }
            GeometryReader { proxy in plot(proxy.size) }.frame(height: 280)
            HStack(spacing: 14) {
                Text("↑ " + name(against)).font(Theme.label(11)).foregroundStyle(Theme.muted)
                Spacer(minLength: 0)
                Text("→ " + name(along)).font(Theme.label(11)).foregroundStyle(Theme.muted)
            }
        }
        .padding(14)
        .card()
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(title) by \(along.label) and \(against.label)")
    }

    private func name(_ one: BindingChartView.Along) -> String { one.unit.isEmpty ? one.label : one.label + ", " + one.unit }

    private func plot(_ size: CGSize) -> some View {
        let margin = BindingGridView.margin
        let wide = max(size.width - margin.left - margin.right, 1), high = max(size.height - margin.top - margin.foot, 1)
        let across = BindingAxis(places: grid.x, log: grid.logAlong), up = BindingAxis(places: grid.y, log: grid.logAgainst)
        let cell = CGSize(width: wide / CGFloat(grid.x.count), height: high / CGFloat(grid.y.count))
        func spot(_ at: CGPoint) -> (column: Int, row: Int)? {
            let column = Int(((at.x - margin.left) / cell.width).rounded(.down)), row = grid.y.count - 1 - Int(((at.y - margin.top) / cell.height).rounded(.down))
            return grid.x.indices.contains(column) && grid.y.indices.contains(row) ? (column, row) : nil
        }
        let under = pointer.flatMap(spot)
        return ZStack(alignment: .topLeading) {
            Canvas { context, _ in
                for row in grid.y.indices {
                    for column in grid.x.indices {
                        guard let value = grid.value(column: column, row: row) else { continue }
                        // A hair wider than its place, so that no line of the ground shows between two.
                        let box = CGRect(x: margin.left + CGFloat(column) * cell.width, y: margin.top + high - CGFloat(row + 1) * cell.height, width: cell.width + 0.6, height: cell.height + 0.6)
                        context.fill(Path(box), with: .color(StageFieldRamp.colour(grid.share(value))))
                    }
                }
                func write(_ text: String, _ at: CGPoint, _ anchor: UnitPoint) { context.draw(Text(text).font(Theme.label(10)).foregroundStyle(Theme.muted), at: at, anchor: anchor) }
                for tick in up.ticks(about: 5) { write(tick.text, CGPoint(x: margin.left - 6, y: margin.top + high * (1 - CGFloat(up.share(tick.value)))), .trailing) }
                for tick in across.ticks(about: max(Int(wide / 80), 2)) { write(tick.text, CGPoint(x: margin.left + wide * CGFloat(across.share(tick.value)), y: margin.top + high + 12), .center) }
                if let now = grid.now, across.range.contains(now.along), up.range.contains(now.against) {
                    let at = CGPoint(x: margin.left + wide * CGFloat(across.share(now.along)), y: margin.top + high * (1 - CGFloat(up.share(now.against))))
                    context.stroke(Path(ellipseIn: CGRect(x: at.x - 6, y: at.y - 6, width: 12, height: 12)), with: .color(Theme.backdrop), lineWidth: 4)
                    context.stroke(Path(ellipseIn: CGRect(x: at.x - 6, y: at.y - 6, width: 12, height: 12)), with: .color(Theme.gold), lineWidth: 2)
                }
            }
            if let pointer, let under {
                VStack(alignment: .leading, spacing: 3) {
                    Text(grid.value(column: under.column, row: under.row).map(BindingWords.number) ?? "–").font(Theme.label(12, .bold)).foregroundStyle(Theme.ink).monospacedDigit()
                    Text(BindingWords.number(grid.x[under.column]) + " · " + BindingWords.number(grid.y[under.row])).font(Theme.label(11)).foregroundStyle(Theme.muted).monospacedDigit()
                }
                .padding(.horizontal, 10).padding(.vertical, 7)
                .background(RoundedRectangle(cornerRadius: 9, style: .continuous).fill(Color(hex: 0x1A1E28)))
                .fixedSize()
                .offset(x: min(pointer.x + 12, size.width - 130), y: max(pointer.y - 52, 0))
                .allowsHitTesting(false)
            }
        }
        .contentShape(Rectangle())
        .onContinuousHover { phase in if case .active(let at) = phase { pointer = at } else { pointer = nil } }
        .gesture(DragGesture(minimumDistance: 0).onChanged { drag in
            move(across.value(Double((drag.location.x - margin.left) / wide)), up.value(Double(1 - (drag.location.y - margin.top) / high)))
        })
        .grabbable()
    }
}
