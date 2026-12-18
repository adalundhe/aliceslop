import OrraKit
import SwiftUI

/// A category heading in the Unreal manner: condensed capitals, with an optional count at the right.
struct SectionTitle: View {
    let title: String
    var note: String = ""

    var body: some View {
        HStack(alignment: .firstTextBaseline, spacing: 8) {
            Text(title.uppercased())
                .font(Theme.display(13))
                .tracking(1.1)
            Spacer(minLength: 0)
            if !note.isEmpty { Text(note).font(Theme.label(12)) }
        }
        .foregroundStyle(Theme.muted)
        .padding(.horizontal, 8)
        .padding(.top, 10)
        .padding(.bottom, 4)
    }
}

/// A category heading that folds what is under it away. One list can then hold several kinds of thing without a
/// switch between them at the top.
struct FoldTitle: View {
    let title: String
    var note: String = ""
    let open: Bool
    let toggle: () -> Void

    var body: some View {
        Button(action: toggle) {
            HStack(alignment: .firstTextBaseline, spacing: 6) {
                Image(systemName: "chevron.right").font(.system(size: 8, weight: .bold)).rotationEffect(.degrees(open ? 90 : 0))
                Text(title.uppercased())
                    .font(Theme.display(13))
                    .tracking(1.1)
                Spacer(minLength: 0)
                if !note.isEmpty { Text(note).font(Theme.label(12)) }
            }
            .foregroundStyle(Theme.muted)
            .padding(.horizontal, 8)
            .padding(.top, 10)
            .padding(.bottom, 4)
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .accessibilityLabel(title)
        .accessibilityValue(open ? "open" : "folded")
    }
}

/// One large figure with its unit and what it measures.
struct StatTile: View {
    let value: String
    var unit: String = ""
    let label: String
    var tint: Color = Theme.ink

    var body: some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack(alignment: .firstTextBaseline, spacing: 4) {
                Text(value).font(Theme.display(30)).foregroundStyle(tint).monospacedDigit()
                if !unit.isEmpty { Text(unit).font(Theme.label(13)).foregroundStyle(Theme.muted) }
            }
            Text(label).font(Theme.label(12)).foregroundStyle(Theme.muted)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(.horizontal, 14)
        .padding(.vertical, 12)
        .card()
    }
}

/// A small label, optionally led by a status dot.
struct Chip: View {
    let text: String
    var tint: Color? = nil
    var dot = false

    var body: some View {
        HStack(spacing: 6) {
            if dot { Circle().fill(tint ?? Theme.muted).frame(width: 6, height: 6) }
            Text(text).font(Theme.label(12, tint == nil ? .regular : .bold)).lineLimit(1)
        }
        // A word or two is never broken: where there is no room the row around it has to give.
        .fixedSize(horizontal: text.count < 34, vertical: false)
        .foregroundStyle(tint ?? Theme.text)
        .padding(.horizontal, 10)
        .padding(.vertical, 3)
        .background(Capsule().fill((tint ?? Color.white).opacity(tint == nil ? 0.08 : 0.14)))
    }
}

/// A level from 0 to 1.
struct Meter: View {
    let label: String
    let value: Double
    var tint: Color = Theme.blue

    var body: some View {
        HStack(spacing: 10) {
            Text(label).font(Theme.label(12)).foregroundStyle(Theme.text).frame(width: 64, alignment: .leading)
            GeometryReader { proxy in
                ZStack(alignment: .leading) {
                    Capsule().fill(Color.white.opacity(0.08))
                    Capsule().fill(tint).frame(width: max(4, proxy.size.width * min(max(value, 0), 1)))
                }
            }
            .frame(height: 6)
            Text(String(format: "%.0f", min(max(value, 0), 1) * 100))
                .font(Theme.mono(11)).foregroundStyle(Theme.muted).frame(width: 26, alignment: .trailing)
        }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(label)
        .accessibilityValue("\(Int(value * 100)) percent")
    }
}

/// A row of mutually exclusive choices, drawn as one control.
struct Segments<Value: Hashable>: View {
    let options: [(value: Value, title: String)]
    let selection: Value
    var compact = false
    let pick: (Value) -> Void

    var body: some View {
        let row = compact ? AnyLayout(HStackLayout(spacing: 2)) : AnyLayout(ShareLayout(spacing: 2))
        row {
            ForEach(Array(options.enumerated()), id: \.offset) { _, option in
                let on = option.value == selection
                Button {
                    pick(option.value)
                } label: {
                    Text(option.title)
                        .font(Theme.label(13, on ? .bold : .regular))
                        .foregroundStyle(on ? Theme.ink : Theme.muted)
                        .lineLimit(1)
                        .minimumScaleFactor(compact ? 1 : 0.7)
                        .fixedSize(horizontal: compact, vertical: false)
                        .frame(maxWidth: compact ? nil : .infinity)
                        .padding(.horizontal, compact ? 14 : 4)
                        .frame(height: compact ? 32 : 30)
                        .background {
                            if on {
                                RoundedRectangle(cornerRadius: compact ? 16 : 10, style: .continuous)
                                    .fill(Theme.selected)
                                    .shadow(color: .black.opacity(0.3), radius: 4, y: 2)
                            }
                        }
                        .contentShape(Rectangle())
                }
                .buttonStyle(.studio)
            }
        }
        .padding(4)
        .background(RoundedRectangle(cornerRadius: compact ? 20 : 14, style: .continuous).fill(Color.white.opacity(0.06)))
    }
}

/// A round icon button. The prominent one is the single gold control in a group.
struct RoundButton: View {
    let symbol: String
    let label: String
    var size: CGFloat = 40
    var prominent = false
    var tint: Color = Theme.ink
    let action: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: action) {
            Image(systemName: symbol)
                .font(.system(size: size * 0.4, weight: .bold))
                .foregroundStyle(prominent ? Theme.onGold : tint)
                .frame(width: size, height: size)
                .background {
                    if prominent {
                        Circle()
                            .fill(LinearGradient(colors: [Theme.goldBright, Theme.gold], startPoint: .topLeading, endPoint: .bottomTrailing))
                            .shadow(color: Theme.gold.opacity(hovering ? 0.7 : 0.45), radius: hovering ? 18 : 12)
                    } else {
                        Circle().fill(Color.white.opacity(hovering ? 0.16 : 0.08))
                    }
                }
                .contentShape(Circle())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
        .help(label)
        .accessibilityLabel(label)
    }
}

/// A capsule button with a title.
struct PillButton: View {
    var symbol: String? = nil
    let title: String
    var tint: Color? = nil
    var prominent = false
    /// Smaller, for several side by side in a narrow pane.
    var compact = false
    let action: () -> Void
    @State private var hovering = false

    var body: some View {
        Button(action: action) {
            HStack(spacing: compact ? 6 : 8) {
                if let symbol { Image(systemName: symbol).font(.system(size: compact ? 11 : 13, weight: .bold)) }
                Text(title).font(Theme.label(compact ? 12 : 13, .bold)).lineLimit(1)
            }
            .fixedSize()
            .foregroundStyle(prominent ? Theme.onGold : (tint ?? Theme.ink))
            .padding(.horizontal, compact ? 11 : 16)
            .frame(height: compact ? 28 : 40)
            .background {
                if prominent {
                    Capsule().fill(LinearGradient(colors: [Theme.goldBright, Theme.gold], startPoint: .topLeading, endPoint: .bottomTrailing))
                } else {
                    Capsule().fill((tint ?? Color.white).opacity(hovering ? 0.2 : 0.1))
                }
            }
            .contentShape(Capsule())
        }
        .buttonStyle(.studio)
        .onHover { hovering = $0 }
    }
}

/// A numeric field that is dragged sideways to change, as in the Unreal details panel. With a
/// range it fills like a slider; without one each point of drag adds `step`.
struct ScrubField: View {
    let label: String
    let value: Double
    var range: ClosedRange<Double>? = nil
    var step = 0.01
    var format = "%.2f"
    var unit = ""
    let change: (Double) -> Void
    @State private var origin: Double?
    /// The value under the pointer while dragging, so the readout does not wait for the game's echo.
    @State private var live: Double?
    @State private var hovering = false

    var body: some View {
        let value = live ?? self.value
        HStack(spacing: 10) {
            Text(label).font(Theme.label(12)).foregroundStyle(Theme.text).frame(width: 64, alignment: .leading)
            GeometryReader { proxy in
                ZStack(alignment: .leading) {
                    RoundedRectangle(cornerRadius: 8, style: .continuous).fill(Theme.well)
                    if let range {
                        let fraction = (value - range.lowerBound) / (range.upperBound - range.lowerBound)
                        RoundedRectangle(cornerRadius: 8, style: .continuous)
                            .fill(Theme.blue.opacity(origin == nil ? 0.26 : 0.42))
                            .frame(width: max(0, proxy.size.width * min(max(fraction, 0), 1)))
                    }
                    Text(String(format: format, value) + unit)
                        .font(Theme.mono(12))
                        .foregroundStyle(Theme.ink)
                        .frame(maxWidth: .infinity)
                    RoundedRectangle(cornerRadius: 8, style: .continuous)
                        .strokeBorder(hovering || origin != nil ? Theme.blue.opacity(0.7) : Color.white.opacity(0.08), lineWidth: 1)
                }
                .contentShape(Rectangle())
                .gesture(
                    DragGesture(minimumDistance: 1)
                        .onChanged { drag in
                            let start = origin ?? self.value
                            if origin == nil { origin = self.value }
                            let moved: Double
                            if let range {
                                moved = Double(drag.translation.width / max(proxy.size.width, 1)) * (range.upperBound - range.lowerBound)
                            } else {
                                moved = Double(drag.translation.width) * step
                            }
                            var next = start + moved
                            if let range { next = min(max(next, range.lowerBound), range.upperBound) }
                            live = next
                            change(next)
                        }
                        .onEnded { _ in
                            origin = nil
                            live = nil
                        }
                )
                .onHover { hovering = $0 }
                .slides()
            }
            .frame(height: 26)
        }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(label)
        .accessibilityValue(String(format: format, value) + unit)
    }
}

/// A client's two letters in a circle.
struct Avatar: View {
    let text: String
    let tint: Color
    var body: some View {
        Text(text)
            .font(Theme.label(11, .bold))
            .foregroundStyle(Color.black.opacity(0.8))
            .frame(width: 28, height: 28)
            .background(Circle().fill(tint))
            .overlay(Circle().strokeBorder(Theme.glassTint, lineWidth: 2))
    }
}

/// Recent values as a line.
struct Sparkline: View {
    let values: [Double]
    var tint: Color = Theme.green

    var body: some View {
        Canvas { context, size in
            guard values.count > 1, let most = values.max(), most > 0 else { return }
            var path = Path()
            for (index, value) in values.enumerated() {
                let point = CGPoint(
                    x: size.width * CGFloat(index) / CGFloat(values.count - 1),
                    y: size.height - size.height * CGFloat(value / (most * 1.15))
                )
                if index == 0 { path.move(to: point) } else { path.addLine(to: point) }
            }
            context.stroke(path, with: .color(tint), style: StrokeStyle(lineWidth: 1.5, lineCap: .round, lineJoin: .round))
        }
        .accessibilityHidden(true)
    }
}

/// A keyboard shortcut, shown where it applies.
struct KeyCap: View {
    let text: String
    var body: some View {
        Text(text)
            .font(Theme.mono(11))
            .foregroundStyle(Theme.text)
            .padding(.horizontal, 7)
            .padding(.vertical, 3)
            .background(RoundedRectangle(cornerRadius: 7, style: .continuous).fill(Color.white.opacity(0.08)))
    }
}

/// A list row: a dot that says something about the item, its title, and a quiet note at the right.
struct ListRow: View {
    let title: String
    var note: String = ""
    /// The colour of the dot. A row with nothing to report has a faint one.
    var mark: Color? = nil
    /// What sort of thing the row is, as a symbol in the dot's place and colour.
    var symbol: String? = nil
    var selected = false
    var action: (() -> Void)? = nil
    @State private var hovering = false

    var body: some View {
        let content = HStack(spacing: 9) {
            if let symbol {
                // It repeats what the note says in words, so it is not read out before the name.
                Image(systemName: symbol).font(.system(size: 11, weight: .semibold)).foregroundStyle(mark ?? Theme.muted).frame(width: 16).accessibilityHidden(true)
            } else {
                Circle().fill(mark ?? Color.white.opacity(0.14)).frame(width: 7, height: 7)
            }
            Text(title)
                .font(Theme.label(13, selected ? .bold : .regular))
                .foregroundStyle(selected ? Theme.ink : Theme.text)
                .lineLimit(1)
                .truncationMode(.tail)
            Spacer(minLength: 6)
            if !note.isEmpty { Text(note).font(Theme.label(12)).foregroundStyle(Theme.muted).lineLimit(1) }
        }
        .padding(.horizontal, 10)
        .frame(height: 30)
        .background(
            RoundedRectangle(cornerRadius: Theme.rowRadius, style: .continuous)
                .fill(selected ? Theme.selected : (hovering && action != nil ? Theme.hover : Color.clear))
        )
        .contentShape(Rectangle())
        .onHover { hovering = $0 }

        if let action {
            Button(action: action) { content }.buttonStyle(.studio)
        } else {
            content
        }
    }
}

/// A text field in a recessed well, with a leading symbol.
struct WellField: View {
    let symbol: String
    let prompt: String
    @Binding var text: String
    @FocusState private var typing: Bool

    var body: some View {
        HStack(spacing: 10) {
            Image(systemName: symbol).font(.system(size: 12, weight: .semibold)).foregroundStyle(Theme.muted)
            TextField("", text: $text, prompt: Text(prompt).foregroundStyle(Theme.muted))
                .textFieldStyle(.plain)
                .font(Theme.label(13))
                .foregroundStyle(Theme.ink)
                .focused($typing)
                .accessibilityLabel(prompt)
            if !text.isEmpty {
                Button { text = "" } label: {
                    Image(systemName: "xmark.circle.fill").font(.system(size: 12)).foregroundStyle(Theme.muted).frame(width: 20, height: 24)
                }
                .buttonStyle(.studio)
                .help("Clear")
                .accessibilityLabel("Clear")
            }
        }
        .padding(.horizontal, 12)
        .frame(height: 36)
        .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(Theme.well))
        .overlay(RoundedRectangle(cornerRadius: 12, style: .continuous).strokeBorder(typing ? Theme.blue.opacity(0.6) : Color.white.opacity(0.08), lineWidth: 1))
        // The whole well takes the click, and not only the line of text in it.
        .contentShape(Rectangle())
        .onTapGesture { typing = true }
        .pointerStyle(.horizontalText)
    }
}

extension JSON {
    /// A number formatted for a readout, or a dash when the value is missing.
    func shown(_ format: String = "%.2f", scale: Double = 1) -> String {
        guard let value = doubleValue else { return "–" }
        return String(format: format, value * scale)
    }
}

/// How long ago something was, kept current: "4 s ago", "25 h ago", "3 days ago". What a stretch of time is called
/// is decided here and nowhere else, so that every page says it the same way.
struct Ago: View {
    let date: Date

    var body: some View {
        // Once it is told in minutes or more, it need not be looked at every second.
        TimelineView(.periodic(from: .now, by: Date().timeIntervalSince(date) < 90 ? 1 : 30)) { context in
            let seconds = context.date.timeIntervalSince(date)
            Text(seconds < 2 ? "just now" : Ago.span(seconds) + " ago")
        }
    }

    /// A stretch of time in the largest unit that still says how long it was. Each unit is kept for a while past one of
    /// the next: "80 min" and "25 h" say more than "1 h" and "1 day".
    static func span(_ seconds: TimeInterval) -> String {
        let seconds = max(seconds, 0), day = 86_400.0
        if seconds < 90 { return "\(Int(seconds)) s" }
        if seconds < 90 * 60 { return "\(Int(seconds / 60)) min" }
        if seconds < 2 * day { return "\(Int(seconds / 3600)) h" }
        if seconds < 60 * day { return "\(Int(seconds / day)) days" }
        // A month and a year of the usual length, which at this distance is near enough.
        if seconds < 2 * 365.25 * day { return "\(Int(seconds / (30.44 * day))) months" }
        return "\(Int(seconds / (365.25 * day))) years"
    }

    static func span(since date: Date) -> String { span(Date().timeIntervalSince(date)) }
}
