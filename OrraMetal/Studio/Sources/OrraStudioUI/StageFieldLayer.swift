import AppKit
import OrraKit
import SceneKit
import SwiftUI

/// The field shown over the stage at one moment: the engine's layer, and which of its grids stands now.
struct StageLayerShown: Equatable {
    /// Which performance the layer is of. A new performance is drawn afresh, and two moments of the same one
    /// are told apart by the grid alone, without any grid being compared number by number.
    let performed: Int
    let layer: StageLayer
    let index: Int

    static func == (one: StageLayerShown, other: StageLayerShown) -> Bool {
        one.performed == other.performed && one.index == other.index && one.layer.request == other.layer.request
    }
}

/// The colours a field is drawn in: one hue, its lightness alone saying how much there is. The picture is
/// dark, so the least is the dark end, which sinks into the ground, and the most is the light end.
enum StageFieldRamp {
    private static func components(_ colour: Color) -> SIMD3<Double> {
        let converted = NSColor(colour).usingColorSpace(.sRGB) ?? .black
        return SIMD3(Double(converted.redComponent), Double(converted.greenComponent), Double(converted.blueComponent))
    }

    private static func mix(_ from: SIMD3<Double>, _ to: SIMD3<Double>, _ share: Double) -> SIMD3<Double> { from + (to - from) * share }

    private static let middle = components(Theme.blue)
    private static let dark = mix(components(Theme.backdrop), middle, 0.3)
    private static let light = mix(middle, components(Theme.ink), 0.75)

    /// The colour for a share of the way from the least to the most, as red, green and blue.
    static func parts(_ share: Double) -> SIMD3<Double> {
        let at = min(max(share, 0), 1)
        return at < 0.5 ? mix(dark, middle, at * 2) : mix(middle, light, at * 2 - 1)
    }

    static func colour(_ share: Double) -> Color {
        let found = parts(share)
        return Color(.sRGB, red: found.x, green: found.y, blue: found.z)
    }

    /// The whole ramp, for a legend.
    static var colours: [Color] { (0...8).map { colour(Double($0) / 8) } }
}

/// How a number of a field reads on screen: to three figures, with the unit the host gives it.
enum StageFieldWords {
    static func written(_ value: Double, unit: String) -> String { StageUnit.written(Property.brief(value), unit) }

    /// A member's name as words, from what is left of it without its unit.
    static func title(_ member: StageFieldMember) -> String { StageWords.name(member.stem) }

    /// The same for a field that was asked for, by what the host lists it as. The engine's own name for the
    /// member where the host no longer lists it.
    static func title(_ catalog: StageCatalog, _ field: StageLayerRequest) -> String {
        let listed = catalog.fields.first { $0.name == field.port }?.members.first { $0.name == field.member }
        return listed.map(title) ?? StageWords.name(field.member)
    }
}

/// The field in the picture: a sheet laid on the ground where the engine sampled it, and the value under the
/// pointer. The stage's picture owns one, shows it each layer as the playhead moves, and tells it where the
/// pointer is.
final class StageFieldPicture {
    /// The sheet. It is drawn before everything else and leaves no depth behind it, so whatever stands on
    /// the ground is drawn over it.
    let node = SCNNode()
    private var shown: StageLayerShown?
    /// Where the pointer is in the picture, while it is over it.
    private var pointer: NSPoint?

    init() {
        node.renderingOrder = -1
        node.castsShadow = false
    }

    func show(_ next: StageLayerShown?) {
        guard next != shown else { return }
        shown = next
        node.geometry = next.flatMap(StageFieldPicture.sheet)
    }

    /// Tells it where the pointer is now, or that it has left. Says whether the picture has to be drawn again.
    func point(at pointer: NSPoint?) -> Bool {
        self.pointer = pointer
        return shown != nil
    }

    /// Writes the value under the pointer beside it. `sight` says where the line of sight through a point of the
    /// picture meets a level at some height. The value is read as it is drawn and never kept: the view may turn,
    /// the shot play and the stage change under a pointer that is still.
    func draw(in context: CGContext, sight: (NSPoint, Double) -> SIMD2<Double>?) {
        guard let shown, let pointer, let under = shown.layer.point(under: { sight(pointer, $0) }), let value = shown.layer.value(at: under, grid: shown.index) else { return }
        let text = NSAttributedString(string: StageFieldWords.written(value, unit: shown.layer.unit), attributes: [
            .font: NSFont(name: "Roboto-Medium", size: 11) ?? .systemFont(ofSize: 11, weight: .medium), .foregroundColor: NSColor(Theme.ink),
        ])
        let size = text.size()
        let box = NSRect(x: pointer.x + 14, y: pointer.y - size.height - 8, width: size.width + 14, height: size.height + 6)
        context.setFillColor(NSColor(Theme.backdrop).withAlphaComponent(0.9).cgColor)
        context.addPath(CGPath(roundedRect: box, cornerWidth: 7, cornerHeight: min(7, box.height / 2), transform: nil))
        context.fillPath()
        text.draw(at: NSPoint(x: box.minX + 7, y: box.minY + 3))
    }

    /// The sheet for one grid: a corner at every place the engine sampled, coloured by the value there, and
    /// two triangles for every four places that all hold a number.
    static func sheet(_ shown: StageLayerShown) -> SCNGeometry? {
        let layer = shown.layer
        guard layer.grids.indices.contains(shown.index), layer.columns >= 2, layer.rows >= 2 else { return nil }
        let grid = layer.grids[shown.index]
        var corners: [SCNVector3] = []
        var colours: [Float] = []
        corners.reserveCapacity(grid.count)
        colours.reserveCapacity(grid.count * 4)
        for row in 0..<layer.rows {
            for column in 0..<layer.columns {
                corners.append(SCNVector3(StagePicture.world(layer.place(row: row, column: column))))
                let value = grid[row * layer.columns + column]
                let colour = value.isFinite ? StageFieldRamp.parts(layer.share(Double(value))) : SIMD3<Double>(repeating: 0)
                colours += [linear(colour.x), linear(colour.y), linear(colour.z), 1]
            }
        }
        var triangles: [Int32] = []
        for row in 0..<(layer.rows - 1) {
            for column in 0..<(layer.columns - 1) {
                let near = row * layer.columns + column, far = near + layer.columns
                guard grid[near].isFinite, grid[near + 1].isFinite, grid[far].isFinite, grid[far + 1].isFinite else { continue }
                triangles += [Int32(near), Int32(near + 1), Int32(far), Int32(near + 1), Int32(far + 1), Int32(far)]
            }
        }
        guard !triangles.isEmpty else { return nil }
        let coloured = SCNGeometrySource(
            data: colours.withUnsafeBufferPointer { Data(buffer: $0) }, semantic: .color, vectorCount: corners.count, usesFloatComponents: true,
            componentsPerVector: 4, bytesPerComponent: MemoryLayout<Float>.size, dataOffset: 0, dataStride: 4 * MemoryLayout<Float>.size)
        let geometry = SCNGeometry(sources: [SCNGeometrySource(vertices: corners), coloured], elements: [SCNGeometryElement(indices: triangles, primitiveType: .triangles)])
        let material = SCNMaterial()
        material.lightingModel = .constant
        material.diffuse.contents = NSColor.white
        material.isDoubleSided = true
        material.writesToDepthBuffer = false
        material.transparency = 0.85
        geometry.materials = [material]
        return geometry
    }

    /// The picture's renderer works in light as it adds up, and takes a corner's colour as that. The ramp is
    /// in the screen's colours, like everything else Studio draws, so each part is taken back.
    private static func linear(_ part: Double) -> Float {
        Float(part <= 0.04045 ? part / 12.92 : pow((part + 0.055) / 1.055, 2.4))
    }
}

/// What the colours of the field that is shown stand for: its name and unit, and the least and the most it
/// runs between. It sits in a corner of the picture.
struct StageLayerLegend: View {
    let layer: StageLayer
    /// The field's name as words.
    let title: String
    static let wide: CGFloat = 150

    private var about: String {
        if !layer.fault.isEmpty { return layer.fault }
        let read = "\(layer.port).\(layer.member), read on the ground every \(layer.every == 1 ? "frame" : "\(layer.every) frames") on a grid of \(layer.columns) by \(layer.rows). It shows what the systems that feed this port answer, and changes nothing"
        return layer.cut.isEmpty ? read : read + ". " + layer.cut
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 6) {
                Text(title).font(Theme.label(12, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                if !layer.unit.isEmpty { Text(layer.unit).font(Theme.label(11)).foregroundStyle(Theme.muted) }
            }
            if !layer.fault.isEmpty {
                Text("Not read").font(Theme.label(11)).foregroundStyle(Theme.red)
            } else if let span = layer.span {
                LinearGradient(colors: StageFieldRamp.colours, startPoint: .leading, endPoint: .trailing)
                    .frame(width: StageLayerLegend.wide, height: 8)
                    .clipShape(Capsule())
                HStack(spacing: 8) {
                    Text(Property.brief(span.lowerBound))
                    Spacer(minLength: 0)
                    Text(Property.brief(span.upperBound))
                }
                .font(Theme.mono(11))
                .foregroundStyle(Theme.text)
                .monospacedDigit()
                .frame(width: StageLayerLegend.wide)
            } else {
                Text("No values").font(Theme.label(11)).foregroundStyle(Theme.muted)
            }
        }
        .padding(10)
        .glass(radius: Theme.cardRadius, strength: 0.6)
        .help(about)
    }
}
