import OrraKit
import SwiftUI

/// A label and an exact value on one line, as in a details panel.
struct Readout: View {
    let label: String
    let value: String
    var body: some View {
        HStack(alignment: .firstTextBaseline) {
            Text(label).font(Theme.label(12)).foregroundStyle(Theme.muted)
            Spacer(minLength: 12)
            Text(value).font(Theme.mono(12)).foregroundStyle(Theme.ink).monospacedDigit().multilineTextAlignment(.trailing)
        }
    }
}

/// Takes the room it is offered without asking what is inside. A panel's size comes from the window, so a number
/// that changes in one has no bearing on the rest; without this, SwiftUI measures the whole window again to find
/// that out, some twenty milliseconds each time, on the thread that draws the game.
struct Steady: Layout {
    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize { proposal.replacingUnspecifiedDimensions(by: .zero) }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        for subview in subviews { subview.place(at: bounds.origin, proposal: ProposedViewSize(bounds.size)) }
    }

    // These would otherwise be put together from the children, which measures them after all.
    func explicitAlignment(of guide: HorizontalAlignment, in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGFloat? { nil }
    func explicitAlignment(of guide: VerticalAlignment, in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGFloat? { nil }
    func spacing(subviews: Subviews, cache: inout ()) -> ViewSpacing { ViewSpacing() }
}

extension View {
    /// Fills the room it is given, from the top left, and keeps what changes inside from being measured outside.
    func steady() -> some View { Steady { self } }
}

/// Shares a row among its children: each keeps the width its words need and the rest is divided evenly.
/// When they need more than there is, all give way in proportion, and their text is made smaller to match.
/// Each child is measured once, which matters: this is in every switcher, and a container that tries one
/// arrangement after another makes its children anew for every question it is asked.
struct ShareLayout: Layout {
    var spacing: CGFloat = 2

    func makeCache(subviews: Subviews) -> [CGSize] { subviews.map { $0.sizeThatFits(.unspecified) } }

    /// The width each child gets in a row this wide, or the one it needs when no width is given.
    static func widths(_ needed: [CGFloat], in width: CGFloat?, spacing: CGFloat) -> [CGFloat] {
        guard let width, width.isFinite, !needed.isEmpty else { return needed }
        let room = max(width - spacing * CGFloat(needed.count - 1), 0), whole = needed.reduce(0, +)
        guard whole > room else { return needed.map { $0 + (room - whole) / CGFloat(needed.count) } }
        return needed.map { $0 * room / max(whole, 1) }
    }

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout [CGSize]) -> CGSize {
        let widths = Self.widths(cache.map(\.width), in: proposal.width, spacing: spacing)
        return CGSize(width: widths.reduce(0, +) + spacing * CGFloat(max(widths.count - 1, 0)), height: cache.map(\.height).max() ?? 0)
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout [CGSize]) {
        var x = bounds.minX
        for (subview, width) in zip(subviews, Self.widths(cache.map(\.width), in: bounds.width, spacing: spacing)) {
            subview.place(at: CGPoint(x: x, y: bounds.midY), anchor: .leading, proposal: ProposedViewSize(width: width, height: bounds.height))
            x += width + spacing
        }
    }
}

/// Lays children out left to right and wraps to a new line when a row is full. Those that are less tall
/// than their row stand in the middle of it.
struct FlowLayout: Layout {
    var spacing: CGFloat = 6

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let rows = arrange(proposal.width ?? .infinity, subviews)
        return CGSize(width: proposal.width ?? rows.width, height: rows.height)
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        let rows = arrange(bounds.width, subviews)
        for (index, origin) in rows.origins.enumerated() {
            subviews[index].place(at: CGPoint(x: bounds.minX + origin.x, y: bounds.minY + origin.y), proposal: .unspecified)
        }
    }

    private func arrange(_ width: CGFloat, _ subviews: Subviews) -> (origins: [CGPoint], width: CGFloat, height: CGFloat) {
        var origins: [CGPoint] = []
        var row: [CGFloat] = []
        var x: CGFloat = 0
        var y: CGFloat = 0
        var widest: CGFloat = 0
        func settle() -> CGFloat {
            let tallest = row.max() ?? 0
            for (index, height) in row.enumerated() { origins[origins.count - row.count + index].y = y + (tallest - height) / 2 }
            row = []
            return tallest
        }
        for subview in subviews {
            let size = subview.sizeThatFits(.unspecified)
            if x > 0, x + size.width > width {
                y += settle() + spacing
                x = 0
            }
            origins.append(CGPoint(x: x, y: y))
            row.append(size.height)
            x += size.width + spacing
            widest = max(widest, x - spacing)
        }
        return (origins, widest, y + settle())
    }
}

/// How wide and how high a person has made the panes, each under its own name. A pane nobody has touched has
/// the size its view asks for.
@Observable
public final class PaneSizes {
    public var sizes: [String: Double] = [:]
    /// Called when a person lets go of an edge, so that the sizes are kept.
    @ObservationIgnored var kept: () -> Void = {}
    /// How to close a pane that can be closed, by its name.
    @ObservationIgnored var shut: [String: () -> Void] = [:]

    public init() {}

    func size(_ name: String, usual: Double) -> Double { sizes[name] ?? usual }
}

/// The edge of a pane, taken hold of to make the pane larger or smaller. It lies in the gap beside the pane,
/// so it takes no room of its own. Twice on it puts the pane back to its usual size, and dragged well past
/// its smallest the pane closes, where it can be closed.
struct PaneEdge: View {
    enum Side {
        /// The right edge of a pane on the left: dragged right, the pane grows.
        case trailing
        /// The left edge of a pane on the right: dragged left, the pane grows.
        case leading
        /// The top edge of a pane at the bottom: dragged up, the pane grows.
        case top
    }

    let panes: PaneSizes
    let name: String
    let usual: Double
    let range: ClosedRange<Double>
    let side: Side
    @State private var began: Double?
    @State private var hovering = false

    var body: some View {
        let upright = side != .top
        Color.clear
            .frame(width: upright ? Theme.gap : nil, height: upright ? nil : Theme.gap)
            .contentShape(Rectangle())
            .overlay {
                Capsule().fill(Theme.gold.opacity(began != nil ? 0.9 : hovering ? 0.55 : 0))
                    .frame(width: upright ? 3 : 56, height: upright ? 56 : 3)
                    .animation(.easeOut(duration: 0.12), value: hovering)
            }
            .onHover { hovering = $0 }
            .gesture(
                DragGesture(minimumDistance: 1, coordinateSpace: .named("studio")).onChanged { drag in
                    let start = began ?? panes.size(name, usual: usual)
                    began = start
                    let moved = Double(upright ? drag.translation.width : drag.translation.height)
                    let wanted = start + (side == .trailing ? moved : -moved)
                    if let close = panes.shut[name], wanted < range.lowerBound - 70 {
                        began = nil
                        close()
                        return
                    }
                    let next = min(max(wanted, range.lowerBound), range.upperBound).rounded()
                    if next != panes.sizes[name] { panes.sizes[name] = next }
                }.onEnded { _ in
                    began = nil
                    panes.kept()
                }
            )
            .simultaneousGesture(TapGesture(count: 2).onEnded {
                panes.sizes[name] = nil
                panes.kept()
            })
            .pointerStyle(upright ? .columnResize : .rowResize)
            .takesMouse()
            .help("Drag to resize. Double-click to reset.")
            .accessibilityLabel("Resize " + name)
    }
}

extension View {
    /// Gives a pane at the side a width a person can change by the edge that faces the rest.
    func resizableWidth(_ panes: PaneSizes, _ name: String, usual: Double, range: ClosedRange<Double>, edge: PaneEdge.Side) -> some View {
        frame(width: CGFloat(min(max(panes.size(name, usual: usual), range.lowerBound), range.upperBound)))
            .overlay(alignment: edge == .trailing ? .trailing : .leading) {
                PaneEdge(panes: panes, name: name, usual: usual, range: range, side: edge).offset(x: edge == .trailing ? Theme.gap : -Theme.gap)
            }
    }

    /// Gives a pane at the bottom a height a person can change by its top edge.
    func resizableHeight(_ panes: PaneSizes, _ name: String, usual: Double, range: ClosedRange<Double>) -> some View {
        frame(height: CGFloat(min(max(panes.size(name, usual: usual), range.lowerBound), range.upperBound)))
            .overlay(alignment: .top) {
                PaneEdge(panes: panes, name: name, usual: usual, range: range, side: .top).offset(y: -Theme.gap)
            }
    }
}
