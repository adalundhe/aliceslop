import AppKit
import OrraKit
import simd
import SwiftUI

extension StageStore {
    /// One thing as it stands at a frame of the performance, for whatever is drawn of it or held.
    func stance(_ item: StageItem, _ kind: StageKind, frame: Int) -> StageStance {
        let stage = stage, catalog = catalog, performance = performance
        return StageStance(item: item, kind: kind, performance: performance, frame: frame) { other in
            guard let named = stage.item(other), let kind = catalog.kind(named.kind) else { return nil }
            return StageStance(item: named, kind: kind, performance: performance, frame: frame).at
        }
    }
}

/// The shapes of a thing in the stage's picture: drawn where the thing stands, found under the pointer, and
/// followed while a hand moves them. It knows no kind and no field. What a shape is, where it can be held and what
/// its field becomes are the shape's own business (`StageGrip`); where it is on the screen is the picture's.
@MainActor
final class StageGrasp {
    /// How long a shape with no length of its own is drawn, on the screen, so that it is as easy to hold from far off.
    private static let arm: CGFloat = 92

    private struct Found {
        let grip: StageGrip
        let part: Int
        let at: SIMD3<Double>
        /// Where on the screen the shape itself is, nearest to the pointer.
        let on: NSPoint
    }

    private struct Held {
        let grip: StageGrip
        let part: Int
        let arm: Double
        /// How far beside the pointer the shape was when it was taken. It stays that far, and so does not leap.
        let beside: CGSize
        var path: StagePath
        var given: [Double]
    }

    private var held: Held?
    private var over: Found?
    /// Where the pointer is while something is held.
    private var pointer = NSPoint.zero

    // MARK: The pointer

    /// Takes hold of the shape under a point. Says whether there was one. `place` is how far off the nearest place that
    /// can be held is, when one is near enough to be meant.
    func take(at point: NSPoint, place: CGFloat?, in picture: StagePicture) -> Bool {
        guard let found = under(point, place, picture), let arm = picture.length(StageGrasp.arm, at: found.grip.middle), let sight = picture.sight(through: found.on),
            let way = found.grip.path(found.part, arm: arm)
        else { return false }
        held = Held(
            grip: found.grip, part: found.part, arm: arm, beside: CGSize(width: found.on.x - point.x, height: found.on.y - point.y),
            path: StagePath(way, held: found.at, sight: sight), given: found.grip.value)
        pointer = point
        return true
    }

    /// Moves what is held to a point. The answer is the shape and what its field becomes, when that is something new.
    func pull(to point: NSPoint, in picture: StagePicture) -> (grip: StageGrip, value: JSON)? {
        pointer = point
        guard var now = held, let sight = picture.sight(through: NSPoint(x: point.x + now.beside.width, y: point.y + now.beside.height)), let at = now.path.follow(sight)
        else { return nil }
        let value = now.grip.value(at: at, part: now.part, arm: now.arm)
        let fresh = value != now.given
        now.given = value
        held = now
        return fresh ? (now.grip, StageGrip.json(value)) : nil
    }

    /// Lets go. What the pointer is over is then found afresh, where the shape is now.
    func release() {
        held = nil
        over = nil
    }

    /// Notices which shape the pointer is over, if any. Says whether what is drawn has changed.
    func hover(_ point: NSPoint?, place: CGFloat? = nil, in picture: StagePicture) -> Bool {
        let found = point.flatMap { under($0, place, picture) }
        guard found?.grip.id != over?.grip.id || found?.part != over?.part else { return false }
        over = found
        return true
    }

    var isOver: Bool { over != nil }

    /// The shape under a point: the nearest dot, or else the nearest line that can be held by any part of it. Where a
    /// place can be held too, whichever dot is nearer is meant, and a line never is.
    private func under(_ point: NSPoint, _ place: CGFloat?, _ picture: StagePicture) -> Found? {
        let reach = min(place ?? 11, 11)
        var dot: (found: Found, away: CGFloat)?, line: (found: Found, away: CGFloat)?
        for grip in picture.scene.grips {
            guard let arm = picture.length(StageGrasp.arm, at: grip.middle) else { continue }
            for handle in grip.handles(arm: arm) {
                if let on = picture.screen(handle.dot) {
                    let away = hypot(on.x - point.x, on.y - point.y)
                    if away < reach, away < (dot?.away ?? .infinity) { dot = (Found(grip: grip, part: handle.part, at: handle.dot, on: on), away) }
                }
                guard place == nil else { continue }
                for index in handle.line.indices.dropLast() {
                    guard let (a, b) = picture.screen(handle.line[index], handle.line[index + 1]) else { continue }
                    let on = StageGrasp.nearest(point, a, b), away = hypot(on.x - point.x, on.y - point.y)
                    if away < 7, away < (line?.away ?? .infinity) { line = (Found(grip: grip, part: handle.part, at: handle.line[index], on: on), away) }
                }
            }
        }
        return dot?.found ?? line?.found
    }

    /// The point of a stretch of line that is nearest to another.
    private static func nearest(_ point: NSPoint, _ a: NSPoint, _ b: NSPoint) -> NSPoint {
        let dx = b.x - a.x, dy = b.y - a.y, length = dx * dx + dy * dy
        let along = length > 0 ? min(max(((point.x - a.x) * dx + (point.y - a.y) * dy) / length, 0), 1) : 0
        return NSPoint(x: a.x + dx * along, y: a.y + dy * along)
    }

    // MARK: Drawing

    /// The shapes of the thing that is selected, each with the dots it is held by.
    func draw(_ context: CGContext, in picture: StagePicture) {
        let grips = picture.scene.grips
        guard !grips.isEmpty else { return }
        let thing = picture.scene.things.first { $0.selected }
        let tint = NSColor(thing.map { $0.faulty ? Theme.red : StageScene.tint(tone: $0.tone) } ?? Theme.text)
        let chosen = held?.grip.id ?? over?.grip.id, part = held?.part ?? over?.part
        for grip in grips {
            guard let arm = picture.length(StageGrasp.arm, at: grip.middle) else { continue }
            let lit = grip.id == chosen
            stroke(context, grip.lines(arm: arm), tint.withAlphaComponent(lit ? 1 : 0.72), lit ? 2.4 : 1.3, in: picture)
            for handle in grip.handles(arm: arm) {
                guard let on = picture.screen(handle.dot) else { continue }
                let size: CGFloat = lit && handle.part == part ? 11 : 7
                let dot = NSRect(x: on.x - size / 2, y: on.y - size / 2, width: size, height: size)
                context.setFillColor(NSColor(Theme.ink).cgColor)
                context.fillEllipse(in: dot)
                context.setStrokeColor(NSColor(Theme.backdrop).withAlphaComponent(0.9).cgColor)
                context.setLineWidth(1.5)
                context.strokeEllipse(in: dot)
            }
        }
        // The number beside what is held, or what could be: as it is in the stage now, which is what the engine was given.
        guard let chosen, let part, let grip = grips.first(where: { $0.id == chosen }), let beside = held != nil ? pointer : over.flatMap({ picture.screen($0.at) }) else { return }
        picture.label(StageGrasp.words(grip, part), at: NSPoint(x: beside.x + 14, y: beside.y + 8), lit: true)
    }

    /// The shapes of a thing that is not selected, for one that has no look but these: faint, and not to be held.
    func outline(_ context: CGContext, _ look: [StageGrip], _ tint: NSColor, in picture: StagePicture) {
        for grip in look {
            guard let arm = picture.length(StageGrasp.arm, at: grip.middle) else { continue }
            stroke(context, grip.lines(arm: arm, toSize: true), tint.withAlphaComponent(0.4), 1.1, in: picture)
        }
    }

    /// A light's beam, as strong on the screen as the lamp is bright, and in the lamp's colour.
    func beam(_ context: CGContext, _ beam: StageBeam, _ tint: NSColor, lit: Bool, in picture: StagePicture) {
        guard let arm = picture.length(StageGrasp.arm, at: beam.apex) else { return }
        let glow = beam.colour.map { NSColor(red: min($0.x, 1), green: min($0.y, 1), blue: min($0.z, 1), alpha: 1) } ?? tint
        let strength = CGFloat(0.25 + 0.75 * min(max(beam.strength, 0), 1)) * (lit ? 1 : 0.8)
        stroke(context, beam.lines(arm: arm), glow.withAlphaComponent(strength), lit ? 1.8 : 1.2, in: picture)
    }

    private func stroke(_ context: CGContext, _ lines: [StageGrip.Line], _ colour: NSColor, _ width: CGFloat, in picture: StagePicture) {
        context.setStrokeColor(colour.cgColor)
        context.setLineWidth(width)
        for line in lines {
            context.setLineDash(phase: 0, lengths: line.broken ? [3, 4] : [])
            context.beginPath()
            // One stroke for as long as it goes on, so that a broken line is broken evenly, however short its pieces.
            var end: NSPoint?
            for index in line.points.indices.dropLast() {
                guard let (a, b) = picture.screen(line.points[index], line.points[index + 1]) else {
                    end = nil
                    continue
                }
                if end != a { context.move(to: a) }
                context.addLine(to: b)
                end = b
            }
            context.strokePath()
        }
        context.setLineDash(phase: 0, lengths: [])
    }

    // MARK: Words

    /// What a shape is and how much: "Outer cone 42°". A direction is said as a person would turn to it: how far round,
    /// and how far up.
    nonisolated static func words(_ grip: StageGrip, _ part: Int) -> String {
        let name = StageWords.field(grip.key).label
        if case .tip = grip.form, grip.value.count == 3 {
            let round = atan2(grip.value[1], grip.value[0]) * 180 / .pi
            let up = atan2(grip.value[2], hypot(grip.value[0], grip.value[1])) * 180 / .pi
            return "\(name) \(Property.trimmed(round.rounded()))° \(Property.trimmed(up.rounded()))°"
        }
        let number = grip.value.count == 3 ? grip.value[min(part / 2, 2)] : grip.value.first ?? 0
        return "\(name) \(Property.trimmed(number))\(grip.unit?.sign ?? "")"
    }

    /// A place, for one that is being moved.
    nonisolated static func words(_ place: SIMD3<Double>) -> String {
        [place.x, place.y, place.z].map { Property.trimmed($0) }.joined(separator: "  ") + " cm"
    }
}
