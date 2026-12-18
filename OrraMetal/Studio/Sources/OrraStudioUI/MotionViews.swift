import OrraKit
import SwiftUI
import simd

/// How a figure is looked at.
enum MotionAngle: String, CaseIterable, Identifiable {
    case side
    case front
    case threeQuarter
    case top

    var id: String { rawValue }

    var title: String {
        switch self {
        case .side: return "Left side"
        case .front: return "Front"
        case .threeQuarter: return "Three-quarter"
        case .top: return "Top"
        }
    }

    /// Where a point falls in the picture, across and up, in centimetres, and how near it is. The
    /// angles and their directions are the review tool's: the side view is from the figure's left,
    /// where it faces left. From above it faces up the picture.
    func place(_ at: SIMD3<Double>, turn: Double = 0) -> (across: Double, up: Double, near: Double) {
        func round(_ angle: Double) -> (across: Double, near: Double) {
            (-(at.x * cos(angle) + at.y * sin(angle)), at.x * sin(angle) - at.y * cos(angle))
        }
        switch self {
        case .side: return (round(0).across, at.z, round(0).near)
        case .front: return (round(.pi / 2).across, at.z, round(.pi / 2).near)
        case .top: return (at.y, at.x, at.z)
        case .threeQuarter:
            let seen = round(38 * .pi / 180 + turn)
            let tilt = 0.2
            return (seen.across, at.z * cos(tilt) - seen.near * sin(tilt), seen.near * cos(tilt) + at.z * sin(tilt))
        }
    }
}

/// One view of one frame of a figure: its body as soft volumes, its bones as lines, and the floor.
struct MotionPane: View {
    let sequence: MotionSequence
    let frame: MotionSequence.Frame
    let angle: MotionAngle
    /// Whether the picture keeps the figure in the middle or stays where the first frame was.
    var following = true
    var turn = 0.0
    /// Other frames drawn faintly behind, such as the key poses either side.
    var ghosts: [MotionSequence.Frame] = []
    var labelled = true
    /// Room for this much height, in centimetres.
    var span = 205.0

    static func tint(_ group: String) -> Color {
        switch group {
        case "spine": return Theme.amber
        case "left": return Color(hex: 0x58E0A8)
        case "right": return Color(hex: 0x62A8FF)
        case "prop": return Theme.violet
        default: return Theme.text
        }
    }

    var body: some View {
        Canvas { context, size in
            let scale = size.height / span
            let centre = (following ? frame[sequence.follow] : sequence.frames.first?[sequence.follow]) ?? .zero
            // Only the ground is followed; height is always shown as it is.
            let origin = SIMD3(centre.x, centre.y, sequence.floor)
            let base = angle == .top ? size.height / 2 : size.height - 14 * scale
            func point(_ at: SIMD3<Double>) -> CGPoint {
                let place = angle.place(at - origin, turn: turn)
                return CGPoint(x: size.width / 2 + place.across * scale, y: base - place.up * scale)
            }
            if sequence.ground { floor(&context, size, scale, base, origin) }
            for ghost in ghosts { figure(ghost, &context, point, scale, faint: true) }
            figure(frame, &context, point, scale, faint: false)
        }
        .overlay(alignment: .topLeading) {
            if labelled { Text(angle.title).font(Theme.label(11, .bold)).foregroundStyle(Theme.muted).padding(10) }
        }
        .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(Color(hex: 0x0C0F15)))
        .clipShape(RoundedRectangle(cornerRadius: 12, style: .continuous))
    }

    private func floor(_ context: inout GraphicsContext, _ size: CGSize, _ scale: CGFloat, _ base: CGFloat, _ origin: SIMD3<Double>) {
        switch angle {
        case .side, .front:
            context.fill(Path(CGRect(x: 0, y: base, width: size.width, height: 1)), with: .color(Color.white.opacity(0.22)))
            // Half-metre ticks that move past as the figure travels.
            let along = angle == .side ? origin.x : origin.y
            var mark = (along / 50).rounded(.down) * 50 - 1000
            while mark < along + 1000 {
                let x = size.width / 2 - (mark - along) * scale
                if x >= 0, x <= size.width { context.fill(Path(CGRect(x: x, y: base, width: 1, height: 5)), with: .color(Color.white.opacity(0.22))) }
                mark += 50
            }
        case .top, .threeQuarter:
            var lines = Path()
            let reach = 300.0
            let start = ((origin.x / 50).rounded(.down) * 50, (origin.y / 50).rounded(.down) * 50)
            func place(_ x: Double, _ y: Double) -> CGPoint {
                let at = angle.place(SIMD3(x - origin.x, y - origin.y, 0), turn: turn)
                return CGPoint(x: size.width / 2 + at.across * scale, y: base - at.up * scale)
            }
            for step in stride(from: -reach, through: reach, by: 50) {
                lines.move(to: place(start.0 + step, start.1 - reach))
                lines.addLine(to: place(start.0 + step, start.1 + reach))
                lines.move(to: place(start.0 - reach, start.1 + step))
                lines.addLine(to: place(start.0 + reach, start.1 + step))
            }
            context.stroke(lines, with: .color(Color.white.opacity(0.07)), lineWidth: 1)
        }
    }

    private func figure(_ frame: MotionSequence.Frame, _ context: inout GraphicsContext, _ point: (SIMD3<Double>) -> CGPoint, _ scale: CGFloat, faint: Bool) {
        // What is farther is drawn first.
        let ordered = sequence.tracks.map { track -> (track: MotionSequence.Track, near: Double) in
            let places = track.joints.compactMap { frame[$0] }.map { angle.place($0, turn: turn).near }
            return (track, places.isEmpty ? 0 : places.reduce(0, +) / Double(places.count))
        }.sorted { $0.near < $1.near }
        for (track, _) in ordered {
            let tint = MotionPane.tint(track.group)
            let places = track.joints.map { frame[$0].map(point) }
            if !faint {
                for index in places.indices.dropLast() {
                    guard let first = places[index], let second = places[index + 1] else { continue }
                    let width = CGFloat(track.radii[index] + track.radii[index + 1]) * scale
                    var limb = Path()
                    limb.move(to: first)
                    limb.addLine(to: second)
                    context.stroke(limb, with: .color(tint.opacity(0.16)), style: StrokeStyle(lineWidth: max(width, 1), lineCap: .round))
                }
            }
            guard track.line else { continue }
            var line = Path()
            line.addLines(places.compactMap { $0 })
            context.stroke(line, with: .color(tint.opacity(faint ? 0.22 : 0.95)), style: StrokeStyle(lineWidth: faint ? 1 : 1.8, lineCap: .round, lineJoin: .round))
            guard !faint else { continue }
            for place in places.compactMap({ $0 }) {
                context.fill(Path(ellipseIn: CGRect(x: place.x - 2.2, y: place.y - 2.2, width: 4.4, height: 4.4)), with: .color(tint))
            }
        }
    }
}

/// The four views of one frame.
struct MotionQuad: View {
    let sequence: MotionSequence
    let frame: MotionSequence.Frame
    var following = true
    var ghosts: [MotionSequence.Frame] = []
    @State private var turn = 0.0
    @State private var held: Double?

    var body: some View {
        VStack(spacing: 8) {
            HStack(spacing: 8) {
                pane(.side)
                pane(.front)
            }
            HStack(spacing: 8) {
                pane(.threeQuarter)
                    .gesture(
                        DragGesture()
                            .onChanged { drag in
                                let start = held ?? turn
                                if held == nil { held = turn }
                                turn = start + drag.translation.width / 120
                            }
                            .onEnded { _ in held = nil }
                    )
                    .grabbable(held != nil)
                    .help("Drag to orbit")
                pane(.top)
            }
        }
    }

    private func pane(_ angle: MotionAngle) -> some View {
        MotionPane(sequence: sequence, frame: frame, angle: angle, following: following, turn: angle == .threeQuarter ? turn : 0, ghosts: ghosts)
    }
}
