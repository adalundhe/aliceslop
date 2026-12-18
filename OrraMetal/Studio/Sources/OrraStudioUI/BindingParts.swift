import AppKit
import OrraKit
import SwiftUI
import simd

// What an answer holds besides its curves, each shown in its own way: single values, tables, places and pictures.

/// The single values of an answer, each with its unit and its name. Where an answer is held, a value that is no
/// longer what it was then stands out, and says what it was. While there is a grid, pressing a number shows that
/// one in it.
struct BindingReadings: View {
    let bench: BindingBench
    @State private var all = StudioFlags.unfolded

    /// How many are shown before the rest have to be asked for.
    private static let most = 16

    var body: some View {
        let readings = bench.contents.readings
        let shown = all || readings.count <= BindingReadings.most + 2 ? readings : Array(readings.prefix(BindingReadings.most))
        FlowLayout(spacing: 8) {
            ForEach(shown) { tile($0) }
            if readings.count > shown.count || all && readings.count > BindingReadings.most + 2 {
                PillButton(title: all ? "Show less" : "Show all \(readings.count)", compact: true) { all.toggle() }
            }
        }
    }

    @ViewBuilder private func tile(_ reading: BindingContents.Reading) -> some View {
        let crossed = !bench.request.against.isEmpty && reading.isNumber
        if crossed {
            Button { bench.pick(reading.name) } label: { face(reading) }.buttonStyle(.studio).help("Show in the grid")
        } else {
            face(reading)
        }
    }

    private func face(_ reading: BindingContents.Reading) -> some View {
        let value = bench.now(reading), before = bench.before(reading)
        let moved = before.map { BindingContents.Reading.text($0) != BindingContents.Reading.text(value) } ?? false
        let chosen = !bench.request.against.isEmpty && bench.request.number == reading.name
        return VStack(alignment: .leading, spacing: 1) {
            HStack(alignment: .firstTextBaseline, spacing: 5) {
                if let colour = reading.colour {
                    RoundedRectangle(cornerRadius: 4, style: .continuous).fill(Color(.sRGB, red: colour.x, green: colour.y, blue: colour.z)).frame(width: 16, height: 16)
                        .alignmentGuide(.firstTextBaseline) { $0.height - 3 }
                }
                Text(BindingContents.Reading.text(value)).font(Theme.display(18)).foregroundStyle(moved ? Theme.gold : Theme.ink).monospacedDigit().lineLimit(1)
                if !reading.unit.isEmpty { Text(reading.unit).font(Theme.label(11)).foregroundStyle(Theme.muted) }
            }
            HStack(spacing: 6) {
                Text(reading.record.isEmpty ? reading.label : reading.record + " · " + reading.label).font(Theme.label(11)).foregroundStyle(Theme.muted).lineLimit(1)
                if moved, let before { Text(BindingContents.Reading.text(before)).font(Theme.mono(10)).foregroundStyle(Theme.text).lineLimit(1).help("Baseline") }
            }
        }
        .padding(.horizontal, 12).padding(.vertical, 8)
        .background(RoundedRectangle(cornerRadius: 11, style: .continuous).fill(Theme.raised))
        .overlay(RoundedRectangle(cornerRadius: 11, style: .continuous).strokeBorder(chosen ? Theme.gold : Color.clear, lineWidth: 1.5))
        .help(reading.name + "  " + BindingWords.exact(value, unit: reading.unit))
        .copyable(BindingWords.exact(value, unit: ""))
    }
}

/// A list of records as a table, with the units its columns have.
struct BindingTable: View {
    let table: BindingContents.Table

    /// A column with the width its widest text needs.
    private var columns: [(column: BindingContents.Table.Column, width: CGFloat)] {
        table.columns.map { column in
            var widest = max(column.label.count, column.unit.count)
            for row in table.rows.prefix(60) { widest = max(widest, text(row, column).count) }
            return (column, min(max(CGFloat(widest) * 7.2, 44), 260))
        }
    }

    private func text(_ row: JSON, _ column: BindingContents.Table.Column) -> String { BindingContents.Reading.text(BindingContents.at(row, column.name)) }

    var body: some View {
        let columns = columns
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 8) {
                Text(table.label).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).lineLimit(1).help(table.name)
                Chip(text: table.whole > table.rows.count ? "\(table.rows.count) of \(table.whole)" : "\(table.rows.count)")
                Spacer(minLength: 0)
            }
            ScrollView([.horizontal, .vertical]) {
                LazyVStack(alignment: .leading, spacing: 0, pinnedViews: [.sectionHeaders]) {
                    Section {
                        ForEach(table.rows.indices, id: \.self) { index in
                            HStack(spacing: 0) {
                                ForEach(columns, id: \.column.id) { entry in
                                    let value = BindingContents.at(table.rows[index], entry.column.name)
                                    Text(text(table.rows[index], entry.column)).font(Theme.mono(11.5)).foregroundStyle(Theme.text).monospacedDigit().lineLimit(1)
                                        .frame(width: entry.width, alignment: value.doubleValue == nil || value.boolValue != nil ? .leading : .trailing)
                                        .padding(.horizontal, 8)
                                }
                            }
                            .frame(height: 24)
                        }
                    } header: {
                        HStack(spacing: 0) {
                            ForEach(columns, id: \.column.id) { entry in
                                VStack(alignment: .leading, spacing: 0) {
                                    Text(entry.column.label).foregroundStyle(Theme.text).lineLimit(1)
                                    if !entry.column.unit.isEmpty { Text(entry.column.unit).font(Theme.mono(10)).foregroundStyle(Theme.muted.opacity(0.75)) }
                                }
                                .frame(width: entry.width, alignment: .leading)
                                .padding(.horizontal, 8)
                                .help(entry.column.name)
                            }
                        }
                        .font(Theme.label(11, .medium))
                        .frame(height: 34)
                        .background(Color(hex: 0x13161E))
                    }
                }
                .frame(maxWidth: .infinity, alignment: .topLeading)
            }
            .frame(height: min(CGFloat(table.rows.count) * 24 + 36, 260))
            .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Color(hex: 0x0C0E14)))
            .clipShape(RoundedRectangle(cornerRadius: 10, style: .continuous))
        }
        .padding(14)
        .card()
    }
}

/// Places seen from one side, on axes that say where they are. The side is the one they spread most on, until
/// another is asked for.
struct BindingPlan: View {
    /// The two axes of a side, across and up.
    enum Side: String, CaseIterable {
        case top = "Top"
        case front = "Front"
        case side = "Side"

        var axes: (across: Int, up: Int) {
            switch self {
            case .top: return (0, 1)
            case .front: return (0, 2)
            case .side: return (1, 2)
            }
        }
        var next: Side { Side.allCases[(Side.allCases.firstIndex(of: self)! + 1) % Side.allCases.count] }
    }

    let places: BindingContents.Places
    @State private var side: Side?
    @State private var near: Int?

    /// The side that shows most of them: the one that leaves out the axis they differ least on.
    static func best(_ points: [SIMD3<Double>]) -> Side {
        guard let first = points.first else { return .top }
        let spread = points.reduce(first) { simd_max($0, $1) } - points.reduce(first) { simd_min($0, $1) }
        if spread.z <= min(spread.x, spread.y) { return .top }
        return spread.y <= spread.x ? .front : .side
    }

    var body: some View {
        let side = side ?? BindingPlan.best(places.points)
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 8) {
                Text(places.label).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).lineLimit(1).help(places.name)
                if !places.unit.isEmpty { Text(places.unit).font(Theme.label(11)).foregroundStyle(Theme.muted) }
                Spacer(minLength: 0)
                PillButton(symbol: "cube.transparent", title: side.rawValue, compact: true) { self.side = side.next }.help("View from another side")
            }
            GeometryReader { proxy in plot(proxy.size, side.axes) }.frame(height: 260)
        }
        .padding(14)
        .card()
    }

    private func plot(_ size: CGSize, _ axes: (across: Int, up: Int)) -> some View {
        let flat = places.points.map { SIMD2($0[axes.across], $0[axes.up]) }
        let first = flat.first ?? .zero
        let low = flat.reduce(first) { simd_min($0, $1) }, high = flat.reduce(first) { simd_max($0, $1) }
        let span = simd_max(high - low, SIMD2(repeating: max(simd_reduce_max(high - low), 1e-6) * 1e-3)), middle = (low + high) / 2
        let left = 52.0, foot = 20.0, pad = 14.0
        let wide = max(Double(size.width) - left - pad * 2, 1), tall = max(Double(size.height) - foot - pad * 2, 1)
        // One scale both ways, so that a square is a square.
        let scale = min(wide / span.x, tall / span.y)
        func spot(_ at: SIMD2<Double>) -> CGPoint {
            CGPoint(x: left + pad + wide / 2 + (at.x - middle.x) * scale, y: pad + tall / 2 - (at.y - middle.y) * scale)
        }
        let spots = flat.map(spot)
        return Canvas { context, _ in
            let reach = SIMD2(wide / scale, tall / scale) / 2
            let across = BindingAxis(range: (middle.x - reach.x)...(middle.x + reach.x), log: false), up = BindingAxis(range: (middle.y - reach.y)...(middle.y + reach.y), log: false)
            func write(_ text: String, _ at: CGPoint, _ anchor: UnitPoint) { context.draw(Text(text).font(Theme.label(10)).foregroundStyle(Theme.muted), at: at, anchor: anchor) }
            for tick in across.ticks(about: max(Int(wide / 80), 2)) {
                let x = spot(SIMD2(tick.value, middle.y)).x
                context.fill(Path(CGRect(x: x, y: pad, width: 1, height: tall)), with: .color(Color.white.opacity(0.06)))
                write(tick.text, CGPoint(x: x, y: Double(size.height) - foot / 2), .center)
            }
            for tick in up.ticks(about: 4) {
                let y = spot(SIMD2(middle.x, tick.value)).y
                context.fill(Path(CGRect(x: left + pad, y: y, width: wide, height: 1)), with: .color(Color.white.opacity(0.06)))
                write(tick.text, CGPoint(x: left + pad - 6, y: y), .trailing)
            }
            if places.follows, spots.count > 1 {
                var path = Path()
                path.addLines(spots)
                context.stroke(path, with: .color(CurveChart.tints[0]), style: StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round))
            }
            let dot = spots.count > 200 ? 2.0 : 4.0
            for (index, at) in spots.enumerated() {
                let lit = index == near
                context.fill(Path(ellipseIn: CGRect(x: at.x - dot - 1.5, y: at.y - dot - 1.5, width: 2 * dot + 3, height: 2 * dot + 3)), with: .color(Color(hex: 0x12151D)))
                context.fill(Path(ellipseIn: CGRect(x: at.x - dot, y: at.y - dot, width: 2 * dot, height: 2 * dot)), with: .color(lit ? Theme.gold : CurveChart.tints[0]))
            }
            if let near, spots.indices.contains(near) {
                let point = places.points[near]
                let text = context.resolve(Text("\(near + 1): " + [point.x, point.y, point.z].map(BindingWords.number).joined(separator: "  ")).font(Theme.label(11, .medium)).foregroundStyle(Theme.ink))
                let box = text.measure(in: size)
                let at = CGPoint(x: min(max(spots[near].x, box.width / 2 + 8), size.width - box.width / 2 - 8), y: max(spots[near].y - 18, box.height / 2 + 2))
                context.fill(Path(roundedRect: CGRect(x: at.x - box.width / 2 - 6, y: at.y - box.height / 2 - 2, width: box.width + 12, height: box.height + 4), cornerRadius: 5), with: .color(Color(hex: 0x1A1E28)))
                context.draw(text, at: at, anchor: .center)
            }
        }
        .contentShape(Rectangle())
        .onContinuousHover { phase in
            var found: Int?
            if case .active(let at) = phase {
                found = spots.indices.min { hypot(spots[$0].x - at.x, spots[$0].y - at.y) < hypot(spots[$1].x - at.x, spots[$1].y - at.y) }
                if let nearest = found, hypot(spots[nearest].x - at.x, spots[nearest].y - at.y) > 14 { found = nil }
            }
            if found != near { near = found }
        }
    }
}

/// A small picture the engine made, as large as fits.
struct BindingPictureView: View {
    let picture: BindingContents.Picture
    var height: CGFloat = 300

    private var image: CGImage? {
        guard let provider = CGDataProvider(data: picture.pixels as CFData), let space = CGColorSpace(name: CGColorSpace.sRGB) else { return nil }
        // What the engine keeps beside a colour is seldom how much of it there is, so the fourth number is passed over.
        return CGImage(
            width: picture.width, height: picture.height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: picture.width * 4, space: space,
            bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue), provider: provider, decode: nil, shouldInterpolate: true, intent: .defaultIntent)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 8) {
                Text(picture.label).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).lineLimit(1).help(picture.name)
                Text("\(picture.width) × \(picture.height)").font(Theme.label(11)).foregroundStyle(Theme.muted)
                Spacer(minLength: 0)
                if picture.peak > 1 { Chip(text: "peak " + BindingWords.number(picture.peak)).help("Its brightest value. What is above 1 is shown as 1") }
            }
            if let image {
                Image(decorative: image, scale: 1).resizable().interpolation(.medium).aspectRatio(contentMode: .fit)
                    .frame(maxWidth: .infinity, maxHeight: height)
                    .clipShape(RoundedRectangle(cornerRadius: 8, style: .continuous))
            } else {
                Text("No picture").font(Theme.label(12)).foregroundStyle(Theme.muted)
            }
        }
        .padding(14)
        .card()
    }
}
