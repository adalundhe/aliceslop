import SwiftUI

/// Lays cards out in as many columns as the width has room for, each card under the column that is shortest so
/// far. Cards differ a great deal in height, and in a plain grid the tallest of a row leaves a hole under all
/// the others.
struct CardColumns: Layout {
    /// The least a column may be wide.
    var least: CGFloat = 230
    var spacing: CGFloat = 10

    /// How many columns fit in a width, and how wide each is.
    static func columns(in width: CGFloat, least: CGFloat, spacing: CGFloat) -> (count: Int, width: CGFloat) {
        let count = max(Int((width + spacing) / (least + spacing)), 1)
        return (count, max((width - spacing * CGFloat(count - 1)) / CGFloat(count), 0))
    }

    /// Where cards of these heights go, in their order, and how high they come to together.
    static func places(_ heights: [CGFloat], in width: CGFloat, least: CGFloat, spacing: CGFloat) -> (frames: [CGRect], height: CGFloat) {
        let columns = columns(in: width, least: least, spacing: spacing)
        var depths = [CGFloat](repeating: 0, count: columns.count)
        let frames = heights.map { height -> CGRect in
            let column = depths.indices.min { depths[$0] < depths[$1] } ?? 0
            let frame = CGRect(x: CGFloat(column) * (columns.width + spacing), y: depths[column], width: columns.width, height: height)
            depths[column] += height + spacing
            return frame
        }
        return (frames, max((depths.max() ?? 0) - spacing, 0))
    }

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let width = proposal.width.flatMap { $0.isFinite ? $0 : nil } ?? least
        return CGSize(width: width, height: arrange(width, subviews).height)
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        for (subview, frame) in zip(subviews, arrange(bounds.width, subviews).frames) {
            subview.place(at: CGPoint(x: bounds.minX + frame.minX, y: bounds.minY + frame.minY), proposal: ProposedViewSize(frame.size))
        }
    }

    private func arrange(_ width: CGFloat, _ subviews: Subviews) -> (frames: [CGRect], height: CGFloat) {
        let each = Self.columns(in: width, least: least, spacing: spacing).width
        return Self.places(subviews.map { $0.sizeThatFits(ProposedViewSize(width: each, height: nil)).height }, in: width, least: least, spacing: spacing)
    }
}
