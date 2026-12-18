import CoreGraphics
import Foundation
import simd

/// The camera the game drew its last frame with, as the one matrix the game publishes for it.
///
/// Everything here is worked out from that matrix and its inverse: where a point of the world falls in the
/// picture, the line of sight through a pixel, and how large a pixel is at some place. Nothing is assumed about
/// which way the world's axes run, where the near plane lies or how depth is written, so a renderer that changes
/// any of them is still read correctly. Places are world centimetres. Pixels count from the top left of the
/// picture, across and then down.
public struct WorldCamera: Equatable, Sendable {
    /// Takes a point in centimetres from `originCm` to clip space. After dividing by w, x runs from -1 at the
    /// left to 1 at the right and y from -1 at the foot to 1 at the top, and w is positive in front of the camera.
    public let clip: simd_double4x4
    /// The way back, from clip space to centimetres from `originCm`.
    public let unclip: simd_double4x4
    /// The place the matrix measures from. A renderer keeps its numbers small by measuring from near the player.
    public let originCm: SIMD3<Double>
    /// The picture in pixels.
    public let width: Double
    public let height: Double

    /// Nil for a matrix that cannot be turned back, since nothing could then be found from a pixel, and for a
    /// picture of no size.
    public init?(clip: simd_double4x4, originCm: SIMD3<Double>, width: Double, height: Double) {
        guard width > 0, height > 0, width.isFinite, height.isFinite, WorldCamera.finite(clip), WorldCamera.finite(originCm), clip.determinant != 0 else { return nil }
        let back = clip.inverse
        guard WorldCamera.finite(back) else { return nil }
        self.clip = clip
        unclip = back
        self.originCm = originCm
        self.width = width
        self.height = height
    }

    /// Reads what `camera.optics` answers: `clip` as sixteen numbers, column by column, `originCm`, `width` and
    /// `height`. Nil when any of them is missing or is not a number, as from a game built before it sent them.
    /// A camera is never guessed from anything else the answer holds.
    public init?(optics: JSON) {
        guard let entries = optics["clip"].arrayValue, entries.count == 16, let from = optics["originCm"].arrayValue, from.count == 3,
            let width = optics["width"].doubleValue, let height = optics["height"].doubleValue
        else { return nil }
        let numbers = entries.compactMap(\.doubleValue), origin = from.compactMap(\.doubleValue)
        guard numbers.count == 16, origin.count == 3 else { return nil }
        let columns = stride(from: 0, to: 16, by: 4).map { SIMD4(numbers[$0], numbers[$0 + 1], numbers[$0 + 2], numbers[$0 + 3]) }
        self.init(
            clip: simd_double4x4(columns: (columns[0], columns[1], columns[2], columns[3])), originCm: SIMD3(origin[0], origin[1], origin[2]),
            width: width, height: height)
    }

    private static func finite(_ vector: SIMD3<Double>) -> Bool { vector.x.isFinite && vector.y.isFinite && vector.z.isFinite }

    private static func finite(_ matrix: simd_double4x4) -> Bool {
        [matrix.columns.0, matrix.columns.1, matrix.columns.2, matrix.columns.3].allSatisfy { $0.x.isFinite && $0.y.isFinite && $0.z.isFinite && $0.w.isFinite }
    }

    // MARK: From the world to the picture

    /// Where a place in the world falls in the picture, and its depth as the matrix writes depth. Nil when it
    /// is behind the camera, or further outside the picture than `margin` pictures: half a picture by default,
    /// which keeps what has only just left the edge.
    public func project(_ world: SIMD3<Double>, margin: Double = 0.5) -> (pixel: SIMD2<Double>, depth: Double)? {
        let local = world - originCm
        let clipped = clip * SIMD4(local.x, local.y, local.z, 1)
        // Also false for a w that is not a number.
        guard clipped.w > 0 else { return nil }
        let across = clipped.x / clipped.w, up = clipped.y / clipped.w, depth = clipped.z / clipped.w
        guard across.isFinite, up.isFinite, depth.isFinite else { return nil }
        // The picture is two units wide and two high, so a picture's width beyond its edge is two more.
        let reach = 1 + 2 * max(margin, 0)
        guard abs(across) <= reach, abs(up) <= reach else { return nil }
        return (SIMD2((across + 1) / 2 * width, (1 - up) / 2 * height), depth)
    }

    // MARK: From the picture to the world

    /// The place a pixel shows at one depth, in centimetres from `originCm`. Nil where that depth is at no
    /// distance at all, or behind the camera.
    private func local(through pixel: SIMD2<Double>, depth: Double) -> SIMD3<Double>? {
        let found = unclip * SIMD4(pixel.x / width * 2 - 1, 1 - pixel.y / height * 2, depth, 1)
        // The place's own w in clip space is one over this, so the two have the same sign.
        guard found.w > 0 else { return nil }
        let place = SIMD3(found.x, found.y, found.z) / found.w
        return WorldCamera.finite(place) ? place : nil
    }

    /// The place in the world that a pixel shows at a depth `project` gave. Nil for a depth that is nowhere in
    /// front of the camera.
    public func point(through pixel: SIMD2<Double>, depth: Double) -> SIMD3<Double>? {
        local(through: pixel, depth: depth).map { $0 + originCm }
    }

    /// The line of sight through a pixel: where the camera stands, and the way it looks there, one centimetre
    /// long. Nil for a matrix with no single place to look from, as a plan drawn without perspective has.
    ///
    /// Every place a pixel can show lies on one line, whatever its depth. All those lines meet where the camera
    /// stands, which is the one point the matrix sends to no pixel: the inverse of the depth axis itself. The
    /// way along the line is from there to any place on it that is in front.
    public func ray(through pixel: SIMD2<Double>) -> (origin: SIMD3<Double>, direction: SIMD3<Double>)? {
        let apex = unclip.columns.2
        // Further off than any picture is across, by a million million times, is nowhere: what is left of a
        // nought after the matrix was turned back.
        guard abs(apex.w) > 1e-12 * max(abs(apex.x), abs(apex.y), abs(apex.z)) else { return nil }
        let eye = SIMD3(apex.x, apex.y, apex.z) / apex.w
        let through = unclip * SIMD4(pixel.x / width * 2 - 1, 1 - pixel.y / height * 2, 0, 1)
        // A place on the line is (through + depth * apex) divided by its w, and it is in front where that w is
        // positive. Taking the eye from it leaves this, times a positive number.
        let way = SIMD3(through.x, through.y, through.z) - through.w * eye
        let length = simd_length(way)
        guard WorldCamera.finite(eye), length > 0, length.isFinite else { return nil }
        return (eye + originCm, way / length)
    }

    /// How far, and which way, a place in the world moves when what shows it moves one pixel to the right and
    /// one pixel up, staying as deep in the picture as it is. Something dragged across the picture is moved in
    /// the world by these. Nil for a place behind the camera.
    public func pixelSteps(at world: SIMD3<Double>) -> (right: SIMD3<Double>, up: SIMD3<Double>)? {
        let local = world - originCm
        let clipped = clip * SIMD4(local.x, local.y, local.z, 1)
        guard clipped.w > 0 else { return nil }
        let pixel = SIMD2((clipped.x / clipped.w + 1) / 2 * width, (1 - clipped.y / clipped.w) / 2 * height), depth = clipped.z / clipped.w
        guard let right = self.local(through: pixel + SIMD2(1, 0), depth: depth), let up = self.local(through: pixel - SIMD2(0, 1), depth: depth) else { return nil }
        return (right - local, up - local)
    }

    // MARK: Between a view and the picture

    /// Whether a view has the picture's shape, so that the picture fills it without being stretched one way.
    /// A view and a picture measured in whole points and pixels never agree exactly, and need not.
    public func fills(_ view: CGSize) -> Bool {
        guard view.width > 0, view.height > 0 else { return false }
        let across = width / Double(view.width), down = height / Double(view.height)
        return abs(across - down) <= 0.0025 * max(across, down)
    }

    /// The pixel under a place in a view the picture fills, both counted from the top left. Ask `fills` first.
    public func pixel(at place: CGPoint, in view: CGSize) -> SIMD2<Double> {
        SIMD2(Double(place.x) * width / Double(view.width), Double(place.y) * height / Double(view.height))
    }

    /// The place in a view the picture fills where a pixel is shown.
    public func viewPoint(of pixel: SIMD2<Double>, in view: CGSize) -> CGPoint {
        CGPoint(x: pixel.x * Double(view.width) / width, y: pixel.y * Double(view.height) / height)
    }
}
