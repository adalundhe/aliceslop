import OrraKit
import SwiftUI
import simd

/// Lines over one pair of axes, with a line under the pointer that says what each is worth there.
struct CurveChart: View {
    let data: CurveData
    var height: CGFloat = 170
    /// Leaves room for names even when there are none, so that charts side by side line up.
    var namesRoom = false
    @State private var pointer: CGFloat?

    /// Checked for telling apart on this surface, also by people who see colour differently.
    static let tints = [Color(hex: 0x338CED), Color(hex: 0xE76624), Color(hex: 0x00A888), Color(hex: 0xD28E05), Color(hex: 0xE24D8B)]
    private static let margin = (left: CGFloat(44), foot: CGFloat(20))

    /// A colour by name. Red, green and blue are for lines about those colours, and were checked together.
    static func tint(_ tone: String) -> Color? {
        switch tone {
        case "red": return Color(hex: 0xE5484D)
        case "green", "third": return tints[2]
        case "blue", "first": return tints[0]
        case "second": return tints[1]
        case "fourth": return tints[3]
        case "fifth": return tints[4]
        default: return nil
        }
    }

    private func tint(_ index: Int) -> Color { CurveChart.tint(data.series[index].tone) ?? CurveChart.tints[index % CurveChart.tints.count] }

    /// Whether the lines need names to tell them apart: the two edges of one thing do not.
    static func named(_ data: CurveData) -> Bool { data.series.count > 1 && !data.filled }

    /// Where the pointer is, in the words of the axis.
    private func said(_ x: Double) -> String { data.pitch ? CurveData.pitch(x) + " Hz" : "\(CurveChart.short(x)) \(data.x.lowercased())" }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text(data.title).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
            if CurveChart.named(data) || namesRoom {
                HStack(spacing: 14) {
                    if CurveChart.named(data) {
                        ForEach(Array(data.series.enumerated()), id: \.offset) { index, each in
                            HStack(spacing: 6) {
                                Capsule().fill(tint(index)).frame(width: 14, height: 3)
                                Text(each.name).font(Theme.label(11)).foregroundStyle(Theme.text).lineLimit(1)
                            }
                        }
                    }
                }
                .frame(height: 14)
            }
            GeometryReader { proxy in plot(proxy.size) }.frame(height: height)
            Text(data.x).font(Theme.label(11)).foregroundStyle(Theme.muted).frame(maxWidth: .infinity, alignment: .center)
        }
        .padding(14)
        .card()
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(data.title). \(data.y) by \(data.x)")
    }

    private func plot(_ size: CGSize) -> some View {
        let span = data.span
        let (left, foot) = CurveChart.margin
        let wide = max(size.width - left - 16, 1), high = max(size.height - foot - 6, 1)
        func place(_ at: SIMD2<Double>) -> CGPoint {
            CGPoint(
                x: left + wide * (at.x - span.x.lowerBound) / (span.x.upperBound - span.x.lowerBound),
                y: 6 + high * (1 - (at.y - span.y.lowerBound) / (span.y.upperBound - span.y.lowerBound)))
        }
        // What is nearest the pointer, taken from the first line: the others usually share its steps.
        let under: Double? = pointer.map { span.x.lowerBound + (span.x.upperBound - span.x.lowerBound) * Double(($0 - left) / wide) }
        let near = under.flatMap { wanted in data.series[0].points.min { abs($0.x - wanted) < abs($1.x - wanted) }?.x }
        return Canvas { context, _ in
            let rows = CurveData.ticks(span.y, about: 4)
            let columns = data.pitch ? CurveData.ticks(span.x, about: Int((span.x.upperBound - span.x.lowerBound).rounded(.up))).filter { $0 == $0.rounded() } : CurveData.ticks(span.x, about: 6)
            func step(_ ticks: [Double]) -> Double { ticks.count > 1 ? ticks[1] - ticks[0] : 1 }
            for tick in rows {
                let at = place(SIMD2(span.x.lowerBound, tick))
                context.fill(Path(CGRect(x: left, y: at.y, width: wide, height: 1)), with: .color(Color.white.opacity(abs(tick) < 1e-12 ? 0.22 : 0.07)))
                context.draw(Text(CurveData.mark(tick, step: step(rows))).font(Theme.label(10)).foregroundStyle(Theme.muted), at: CGPoint(x: left - 6, y: at.y), anchor: .trailing)
            }
            for tick in columns {
                let at = place(SIMD2(tick, span.y.lowerBound))
                context.draw(
                    Text(data.pitch ? CurveData.pitch(tick) : CurveData.mark(tick, step: step(columns))).font(Theme.label(10)).foregroundStyle(Theme.muted),
                    at: CGPoint(x: at.x, y: 6 + high + 12), anchor: .center)
            }
            if data.filled {
                var body = Path()
                body.addLines((data.series[0].points + data.series[1].points.reversed()).map(place))
                body.closeSubpath()
                context.fill(body, with: .color(tint(0).opacity(0.55)))
            }
            for (index, each) in data.series.enumerated() {
                var line = Path()
                line.addLines(each.points.map(place))
                context.stroke(line, with: .color(tint(index)), style: StrokeStyle(lineWidth: data.filled ? 1 : 2, lineCap: .round, lineJoin: .round))
            }
            if let near {
                let x = place(SIMD2(near, 0)).x
                context.fill(Path(CGRect(x: x, y: 6, width: 1, height: high)), with: .color(Color.white.opacity(0.35)))
                for (index, each) in data.series.enumerated() {
                    guard let point = each.points.min(by: { abs($0.x - near) < abs($1.x - near) }) else { continue }
                    let at = place(point)
                    context.fill(Path(ellipseIn: CGRect(x: at.x - 5, y: at.y - 5, width: 10, height: 10)), with: .color(Color(hex: 0x12151D)))
                    context.fill(Path(ellipseIn: CGRect(x: at.x - 4, y: at.y - 4, width: 8, height: 8)), with: .color(tint(index)))
                }
            }
        }
        .overlay(alignment: .topLeading) {
            if let near {
                let x = place(SIMD2(near, 0)).x
                reading(near).fixedSize().alignmentGuide(.leading) { box in
                    // It steps to the other side of the line before it would leave the picture.
                    x + box.width + 16 > size.width ? box.width + 10 - x : -(x + 10)
                }
            }
        }
        .contentShape(Rectangle())
        .onContinuousHover { phase in if case .active(let at) = phase { pointer = at.x } else { pointer = nil } }
    }

    private func reading(_ near: Double) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(said(near)).font(Theme.label(11)).foregroundStyle(Theme.muted)
            ForEach(Array(data.series.enumerated()), id: \.offset) { index, each in
                if let point = each.points.min(by: { abs($0.x - near) < abs($1.x - near) }) {
                    HStack(spacing: 6) {
                        Circle().fill(tint(index)).frame(width: 7, height: 7)
                        Text(CurveChart.short(point.y)).font(Theme.label(12, .bold)).foregroundStyle(Theme.ink).monospacedDigit()
                        if data.series.count > 1 { Text(each.name).font(Theme.label(11)).foregroundStyle(Theme.text) }
                    }
                }
            }
        }
        .padding(.horizontal, 10).padding(.vertical, 8)
        .background(RoundedRectangle(cornerRadius: 9, style: .continuous).fill(Color(hex: 0x1A1E28)))
        .overlay(RoundedRectangle(cornerRadius: 9, style: .continuous).strokeBorder(Theme.hairline))
        .allowsHitTesting(false)
    }

    static func short(_ value: Double) -> String {
        let size = abs(value)
        if size >= 1000 { return Property.trimmed((value / 100).rounded() / 10) + "k" }
        let places = size >= 100 ? 1.0 : size >= 1 ? 100.0 : 1000.0
        return Property.trimmed((value * places).rounded() / places)
    }
}
