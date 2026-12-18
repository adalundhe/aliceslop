import AppKit
import OrraKit
import SceneKit
import SwiftUI

/// What the stage's picture is made from at one moment of the shot. It is worked out from the file and the
/// engine's performance, and the picture knows nothing else.
struct StageScene: Equatable {
    struct Lens: Equatable {
        var forward: SIMD3<Double>
        var up: SIMD3<Double>
        var focalMm: Double
        var sensorMm: Double
        var focusCm: Double
    }

    struct Thing: Equatable, Identifiable {
        let id: String
        var title: String
        /// What sort of thing its kind says it is, and the tone it is drawn in.
        var sort: String
        var tone: String
        var at: SIMD3<Double>?
        /// Lines the engine gave it, in the world.
        var shapes: [StagePerformance.Shape] = []
        var selected = false
        var faulty = false
        /// How much it is in force now, for a thing that has a say only somewhere or sometimes.
        var weight = 0.0
        /// The way it faces or points now, for a thing that points one way.
        var facing: SIMD3<Double>?
        /// For a thing that has a model: the file the host wrote it to, and how it is turned and scaled where
        /// it stands. The turn is a quaternion, its real part last.
        var mesh: String?
        var turn = SIMD4<Double>(0, 0, 0, 1)
        var scale = SIMD3<Double>(1, 1, 1)
        var lens: Lens?
        /// The light it gives now.
        var beam: StageBeam?
        /// The shapes that are the whole of its look, for a thing the engine gave no lines.
        var look: [StageGrip] = []
        /// The way it goes over the whole shot, for the thing that is selected, and the way it went in the
        /// performance that is held.
        var trail: [SIMD3<Double>] = []
        var heldTrail: [SIMD3<Double>] = []
        /// Where it was at this moment in the performance that is held, when that is somewhere else.
        var ghost: SIMD3<Double>?
    }

    /// A place that can be taken hold of and moved.
    struct Handle: Equatable, Identifiable {
        let item: String
        let steps: [JSONText.Step]
        var at: SIMD3<Double>
        var id: String { item + steps.path }
    }

    var things: [Thing] = []
    var handles: [Handle] = []
    /// The shapes of the thing that is selected, which are taken hold of where they stand.
    var grips: [StageGrip] = []
    /// The stage's own camera now, when the picture is seen through it.
    var eye: Thing?
    /// Whether the next click puts something down.
    var armed = false
    /// Whether the thing selected is a run of places that can be given one more.
    var extends = false
    /// Changes when a different stage is shown, so the view is framed afresh.
    var stage = ""
    /// The number of the engine's field bus laid over the ground, when one is shown.
    var layer: StageLayerShown?
}

extension StageScene {
    /// The colour of each tone. The tones are the ones every figure in Studio uses. Which of them a kind is drawn in
    /// is said by the kind, so nothing here names one.
    static func tint(tone: String) -> Color {
        switch tone {
        case "first": return Theme.blue
        case "second": return Theme.gold
        case "third": return Theme.green
        case "fourth": return Theme.amber
        case "fifth": return Theme.violet
        case "solid": return Theme.text
        case "glass": return Theme.ink
        default: return Theme.muted
        }
    }
}

/// The stage in three dimensions: the ground, what stands on it, and the marks that show what cannot be seen,
/// such as a zone's edge or the way a camera will go. It is turned by dragging, and a thing is moved by
/// dragging its dot.
///
/// The picture is drawn by macOS and not by the game's renderer. Where things are, how they move and what
/// they do are the engine's.
struct StageViewport: NSViewRepresentable {
    let scene: StageScene
    let select: (String?) -> Void
    let move: (StageScene.Handle, SIMD3<Double>) -> Void
    /// A shape that is being dragged, and what its field becomes.
    var reshape: (StageGrip, JSON) -> Void = { _, _ in }
    /// One more place for the rail or path that is selected, where the ground was pressed twice.
    var extend: (SIMD3<Double>) -> Void = { _ in }
    let place: (SIMD3<Double>) -> Void
    /// Text dragged in from the shelf, or the path of a file from elsewhere, and where on the ground it landed.
    let drop: (String, SIMD3<Double>) -> Void
    /// What the pointer is over, whenever that changes. The picture never sets the pointer itself.
    var point: (StagePointer) -> Void = { _ in }

    func makeNSView(context: Context) -> StagePicture { StagePicture() }

    func updateNSView(_ view: StagePicture, context: Context) {
        view.select = select
        view.move = move
        view.reshape = reshape
        view.place = place
        view.extend = extend
        view.drop = drop
        view.point = point
        view.show(scene)
    }
}

/// What the pointer is over in the picture, which decides what it looks like there.
enum StagePointer: Equatable {
    /// Bare ground, or nothing.
    case ground
    /// A thing that a click selects.
    case thing
    /// A place that can be taken hold of.
    case handle
    /// A place that is being dragged.
    case holding
    /// The ground, with a kind in hand to put down on it.
    case placing

    var style: PointerStyle? {
        switch self {
        case .ground: return nil
        case .thing: return .link
        case .handle: return .grabIdle
        case .holding: return .grabActive
        case .placing: return .rectSelection
        }
    }
}

/// A view that takes a click made in a window that is not in front, as a button does.
protocol TakesFirstClick {}

final class StagePicture: NSView, TakesFirstClick {
    var select: (String?) -> Void = { _ in }
    var move: (StageScene.Handle, SIMD3<Double>) -> Void = { _, _ in }
    var reshape: (StageGrip, JSON) -> Void = { _, _ in }
    var place: (SIMD3<Double>) -> Void = { _ in }
    var extend: (SIMD3<Double>) -> Void = { _ in }
    var drop: (String, SIMD3<Double>) -> Void = { _, _ in }
    var point: (StagePointer) -> Void = { _ in }
    private var pointing = StagePointer.ground {
        didSet { if pointing != oldValue { point(pointing) } }
    }

    private let world = SCNView()
    private let marks = StageMarks()
    private let grasp = StageGrasp()
    private let eye = SCNNode()
    private let through = SCNNode()
    /// The field laid over the ground, and what it reads under the pointer.
    private let field = StageFieldPicture()
    private(set) var scene = StageScene()
    // The free view: what it looks at, from how far, and from which side.
    private var target = SIMD3<Float>(0, 100, 0)
    private var distance: Float = 1400
    private var turn: Float = -2.2
    private var tilt: Float = 0.5
    private var framed = ""
    // What the pointer is doing.
    private enum Hold {
        case nothing
        case view(pan: Bool)
        case handle(StageScene.Handle, height: Bool)
        case shape
    }
    private var hold = Hold.nothing
    /// How far the place that is held was from where the pointer took it, so that it does not leap there.
    private var grasped = SIMD3<Double>.zero
    private var pressed = NSPoint.zero
    /// Where the pointer was at its last event while a button is down.
    private var last = NSPoint.zero
    private var dragged = false
    private var hovered: String?

    override init(frame: NSRect) {
        super.init(frame: frame)
        let content = SCNScene()
        content.background.contents = NSColor.clear
        content.rootNode.addChildNode(StagePicture.ground())
        content.rootNode.addChildNode(field.node)
        let ambient = SCNNode()
        ambient.light = SCNLight()
        ambient.light?.type = .ambient
        ambient.light?.intensity = 420
        content.rootNode.addChildNode(ambient)
        let work = SCNNode()
        work.light = SCNLight()
        work.light?.type = .directional
        work.light?.intensity = 760
        work.simdEulerAngles = SIMD3(-0.9, 0.6, 0)
        content.rootNode.addChildNode(work)
        for (node, far) in [(eye, 400_000.0), (through, 400_000.0)] {
            node.camera = SCNCamera()
            node.camera?.zNear = 4
            node.camera?.zFar = far
            content.rootNode.addChildNode(node)
        }
        eye.camera?.fieldOfView = 42
        world.scene = content
        world.pointOfView = eye
        world.backgroundColor = .clear
        world.antialiasingMode = .multisampling4X
        world.allowsCameraControl = false
        world.rendersContinuously = false
        world.autoresizingMask = [.width, .height]
        marks.autoresizingMask = [.width, .height]
        marks.owner = self
        addSubview(world)
        addSubview(marks)
        registerForDraggedTypes([.fileURL, .string])
        aim()
    }

    @available(*, unavailable)
    required init?(coder: NSCoder) { fatalError("not used") }

    // Everything the pointer does here is this view's to answer, never the 3D view's own.
    override func hitTest(_ point: NSPoint) -> NSView? { frame.contains(point) ? self : nil }
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override var acceptsFirstResponder: Bool { true }

    override func layout() {
        super.layout()
        world.frame = bounds
        marks.frame = bounds
        marks.needsDisplay = true
    }

    override func updateTrackingAreas() {
        super.updateTrackingAreas()
        trackingAreas.forEach(removeTrackingArea)
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.mouseMoved, .mouseEnteredAndExited, .activeAlways, .inVisibleRect], owner: self))
    }

    // MARK: What is shown

    func show(_ next: StageScene) {
        guard next != scene else { return }
        scene = next
        field.show(next.layer)
        model(next.things)
        if framed != next.stage, !next.things.isEmpty {
            framed = next.stage
            frameAll()
        }
        if let lens = next.eye?.lens, let at = next.eye?.at {
            through.simdPosition = StagePicture.world(at)
            through.simdLook(at: StagePicture.world(at + lens.forward * 100), up: StagePicture.direction(lens.up), localFront: SIMD3(0, 0, -1))
            through.camera?.projectionDirection = .horizontal
            through.camera?.fieldOfView = CGFloat(2 * atan(lens.sensorMm / (2 * max(lens.focalMm, 1))) * 180 / .pi)
            world.pointOfView = through
        } else {
            world.pointOfView = eye
        }
        marks.needsDisplay = true
    }

    // MARK: Models

    /// The models on the stage, each under the id of its thing.
    private var models: [String: (file: String, node: SCNNode)] = [:]

    /// Puts each thing's model where the thing stands, takes away those of things that are gone, and reads a
    /// model again only when the host has written another.
    private func model(_ things: [StageScene.Thing]) {
        var kept: Set<String> = []
        for thing in things {
            guard let file = thing.mesh, let at = thing.at, let content = world.scene else { continue }
            kept.insert(thing.id)
            if models[thing.id]?.file != file {
                models[thing.id]?.node.removeFromParentNode()
                guard let geometry = StagePicture.geometry(file) else {
                    models[thing.id] = nil
                    continue
                }
                let node = SCNNode(geometry: geometry)
                content.rootNode.addChildNode(node)
                models[thing.id] = (file, node)
            }
            guard let node = models[thing.id]?.node else { continue }
            // The model is in the engine's own space: the thing's scale, turn and place, and then the turn onto
            // its side that takes the engine's world to the picture's.
            let turn = simd_quatf(ix: Float(thing.turn.x), iy: Float(thing.turn.y), iz: Float(thing.turn.z), r: Float(thing.turn.w))
            var placed = simd_matrix4x4(simd_length(turn.vector) > 1e-6 ? simd_normalize(turn) : simd_quatf(ix: 0, iy: 0, iz: 0, r: 1))
            placed.columns.0 *= Float(thing.scale.x)
            placed.columns.1 *= Float(thing.scale.y)
            placed.columns.2 *= Float(thing.scale.z)
            placed.columns.3 = SIMD4(Float(at.x), Float(at.y), Float(at.z), 1)
            let side = simd_float4x4(columns: (SIMD4(1, 0, 0, 0), SIMD4(0, 0, -1, 0), SIMD4(0, 1, 0, 0), SIMD4(0, 0, 0, 1)))
            node.simdTransform = side * placed
            node.opacity = thing.faulty ? 0.4 : 1
        }
        for (id, model) in models where !kept.contains(id) {
            model.node.removeFromParentNode()
            models[id] = nil
        }
    }

    /// A model as the host wrote it: counts, then corners, the way each faces, triangles, and the parts of one
    /// material with the colour of each.
    static func geometry(_ file: String) -> SCNGeometry? {
        guard let data = FileManager.default.contents(atPath: file), data.count >= 20 else { return nil }
        func whole(_ at: Int) -> Int { Int(data.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: at, as: UInt32.self) }) }
        func real(_ at: Int) -> CGFloat { CGFloat(data.withUnsafeBytes { $0.loadUnaligned(fromByteOffset: at, as: Float32.self) }) }
        let corners = whole(8), indices = whole(12), parts = whole(16)
        let normals = 20 + corners * 12, triangles = normals + corners * 12, looks = triangles + indices * 4
        guard whole(0) == 0x4D53_524F, whole(4) == 1, corners > 0, data.count == looks + parts * 32 else { return nil }
        func source(_ semantic: SCNGeometrySource.Semantic, _ offset: Int) -> SCNGeometrySource {
            SCNGeometrySource(
                data: data, semantic: semantic, vectorCount: corners, usesFloatComponents: true, componentsPerVector: 3, bytesPerComponent: 4,
                dataOffset: offset, dataStride: 12)
        }
        var elements: [SCNGeometryElement] = []
        var materials: [SCNMaterial] = []
        for part in 0..<parts {
            let at = looks + part * 32
            let first = whole(at), count = whole(at + 4)
            guard first + count <= indices, count >= 3 else { continue }
            elements.append(SCNGeometryElement(
                data: data.subdata(in: (triangles + first * 4)..<(triangles + (first + count) * 4)), primitiveType: .triangles, primitiveCount: count / 3,
                bytesPerIndex: 4))
            let material = SCNMaterial()
            material.lightingModel = .blinn
            material.diffuse.contents = NSColor(srgbRed: real(at + 8), green: real(at + 12), blue: real(at + 16), alpha: 1)
            // A rougher surface has a wider, duller light on it.
            material.specular.contents = NSColor(white: 0.25 * (1 - min(max(real(at + 28), 0), 1)), alpha: 1)
            material.transparency = max(real(at + 20), 0.15)
            material.isDoubleSided = true
            materials.append(material)
        }
        guard !elements.isEmpty else { return nil }
        let geometry = SCNGeometry(sources: [source(.vertex, 20), source(.normal, normals)], elements: elements)
        geometry.materials = materials
        return geometry
    }

    /// The engine's world has z up and y to the left. The picture's has y up, so a point is turned on its side.
    static func world(_ at: SIMD3<Double>) -> SIMD3<Float> { SIMD3(Float(at.x), Float(at.z), Float(-at.y)) }
    static func direction(_ way: SIMD3<Double>) -> SIMD3<Float> { SIMD3(Float(way.x), Float(way.z), Float(-way.y)) }
    static func stage(_ at: SIMD3<Float>) -> SIMD3<Double> { SIMD3(Double(at.x), Double(-at.z), Double(at.y)) }

    private func aim() {
        tilt = min(max(tilt, 0.05), 1.5)
        distance = min(max(distance, 60), 150_000)
        eye.simdPosition = target + distance * SIMD3(cos(tilt) * cos(turn), sin(tilt), cos(tilt) * sin(turn))
        eye.simdLook(at: target, up: SIMD3(0, 1, 0), localFront: SIMD3(0, 0, -1))
        marks.needsDisplay = true
    }

    /// Turns the view to hold everything on the stage.
    private func frameAll() {
        guard let (low, high) = StagePicture.extent(of: scene.things) else { return }
        let middle = (low + high) / 2
        target = StagePicture.world(SIMD3(middle.x, middle.y, max(middle.z, 0)))
        distance = Float(max(simd_length(high - low) * 1.25, 700))
        aim()
    }

    /// The box the picture is framed on: every place a thing stands at, and the lines drawn for things as far as
    /// they stay near those. An outline can span a kilometre, as a band of altitude's does, and framed whole it
    /// would make a speck of everything else.
    static func extent(of things: [StageScene.Thing]) -> (low: SIMD3<Double>, high: SIMD3<Double>)? {
        func box(_ points: [SIMD3<Double>]) -> (low: SIMD3<Double>, high: SIMD3<Double>)? {
            guard let first = points.first else { return nil }
            return points.reduce((first, first)) { (simd_min($0.0, $1), simd_max($0.1, $1)) }
        }
        let places = things.compactMap(\.at), lines = things.flatMap { $0.shapes.flatMap(\.points) }
        guard let stands = box(places) else { return box(lines) }
        let middle = (stands.low + stands.high) / 2, near = max(simd_length(stands.high - stands.low), 1000) * 1.5
        return box(places + lines.filter { simd_length($0 - middle) <= near })
    }

    /// Lines every metre and heavier ones every five, with the two level axes marked.
    private static func ground() -> SCNNode {
        let out = SCNNode()
        func lines(_ step: Float, _ reach: Float, _ alpha: CGFloat, skip: Float?) -> SCNNode {
            var points: [SCNVector3] = []
            var at = -reach
            while at <= reach {
                let heavy = skip.map { abs(at.truncatingRemainder(dividingBy: $0)) < 0.5 } ?? false
                if !heavy {
                    points += [SCNVector3(at, 0, -reach), SCNVector3(at, 0, reach), SCNVector3(-reach, 0, at), SCNVector3(reach, 0, at)]
                }
                at += step
            }
            let geometry = SCNGeometry(
                sources: [SCNGeometrySource(vertices: points)],
                elements: [SCNGeometryElement(indices: Array(0..<Int32(points.count)), primitiveType: .line)])
            geometry.firstMaterial?.lightingModel = .constant
            geometry.firstMaterial?.diffuse.contents = NSColor.white.withAlphaComponent(alpha)
            return SCNNode(geometry: geometry)
        }
        out.addChildNode(lines(100, 6000, 0.05, skip: 500))
        out.addChildNode(lines(500, 6000, 0.11, skip: nil))
        return out
    }

    // MARK: Between the world and the screen

    private var looksFrom: (at: SIMD3<Float>, forward: SIMD3<Float>) {
        let node = world.pointOfView ?? eye
        return (node.simdWorldPosition, node.simdWorldFront)
    }

    /// Where a point of the stage is on the screen, or nil when it is behind the eye.
    func screen(_ at: SIMD3<Double>) -> NSPoint? {
        let point = StagePicture.world(at), view = looksFrom
        guard simd_dot(point - view.at, view.forward) > 4 else { return nil }
        let found = world.projectPoint(SCNVector3(point))
        return NSPoint(x: found.x, y: found.y)
    }

    /// A line of the stage on the screen, cut where it passes behind the eye.
    func screen(_ from: SIMD3<Double>, _ to: SIMD3<Double>) -> (NSPoint, NSPoint)? {
        var a = StagePicture.world(from), b = StagePicture.world(to)
        let view = looksFrom
        let da = simd_dot(a - view.at, view.forward) - 4, db = simd_dot(b - view.at, view.forward) - 4
        if da <= 0, db <= 0 { return nil }
        if da < 0 { a += (b - a) * (-da / (db - da)) }
        if db < 0 { b += (a - b) * (-db / (da - db)) }
        let first = world.projectPoint(SCNVector3(a)), second = world.projectPoint(SCNVector3(b))
        return (NSPoint(x: first.x, y: first.y), NSPoint(x: second.x, y: second.y))
    }

    /// The line of sight through a point on the screen, in the stage.
    func sight(through point: NSPoint) -> StageSight? {
        let near = SIMD3<Float>(world.unprojectPoint(SCNVector3(point.x, point.y, 0)))
        let far = SIMD3<Float>(world.unprojectPoint(SCNVector3(point.x, point.y, 1)))
        return StageSight(from: StagePicture.stage(near), through: StagePicture.stage(far))
    }

    /// How long something at a place is, in the stage, when it is so many points long on the screen.
    func length(_ points: CGFloat, at place: SIMD3<Double>) -> Double? {
        let right = StagePicture.stage((world.pointOfView ?? eye).simdWorldRight)
        guard let a = screen(place), let b = screen(place + right * 10) else { return nil }
        let apart = hypot(b.x - a.x, b.y - a.y)
        return apart > 1e-6 ? Double(points / apart) * 10 : nil
    }

    /// Where the line of sight through a point on the screen meets a level at some height, in the stage.
    private func level(_ point: NSPoint, height: Double) -> SIMD3<Double>? {
        let near = SIMD3<Float>(world.unprojectPoint(SCNVector3(point.x, point.y, 0)))
        let far = SIMD3<Float>(world.unprojectPoint(SCNVector3(point.x, point.y, 1)))
        let way = far - near
        guard abs(way.y) > 1e-6 else { return nil }
        let along = (Float(height) - near.y) / way.y
        guard along > 0, along < 1.5 else { return nil }
        return StagePicture.stage(near + way * along)
    }

    /// How high a point is when it is slid up or down under the pointer: where the line of sight meets the
    /// upright through it that faces the eye.
    private func height(_ point: NSPoint, over at: SIMD3<Double>) -> Double? {
        let near = SIMD3<Float>(world.unprojectPoint(SCNVector3(point.x, point.y, 0)))
        let far = SIMD3<Float>(world.unprojectPoint(SCNVector3(point.x, point.y, 1)))
        let way = far - near, base = StagePicture.world(at)
        var facing = looksFrom.forward
        facing.y = 0
        guard simd_length(facing) > 1e-4, abs(simd_dot(way, facing)) > 1e-6 else { return nil }
        let along = simd_dot(base - near, facing) / simd_dot(way, facing)
        return Double((near + way * along).y)
    }

    private func handle(at point: NSPoint) -> StageScene.Handle? {
        var best: (StageScene.Handle, CGFloat)?
        for handle in scene.handles {
            guard let on = screen(handle.at) else { continue }
            let away = hypot(on.x - point.x, on.y - point.y)
            if away < 12, away < (best?.1 ?? .infinity) { best = (handle, away) }
        }
        return best?.0
    }

    /// The thing under the pointer: the one whose dot or line is nearest, within reach.
    private func thing(at point: NSPoint) -> String? {
        var best: (String, CGFloat)?
        func offer(_ id: String, _ away: CGFloat, reach: CGFloat) {
            if away < reach, away < (best?.1 ?? .infinity) { best = (id, away) }
        }
        for thing in scene.things {
            if let at = thing.at, let on = screen(at) { offer(thing.id, hypot(on.x - point.x, on.y - point.y), reach: 13) }
            for shape in thing.shapes {
                let pairs = shape.form == "segments"
                var index = 0
                while index + 1 < shape.points.count {
                    if let (a, b) = screen(shape.points[index], shape.points[index + 1]) {
                        offer(thing.id, StagePicture.away(point, a, b), reach: 6)
                    }
                    index += pairs ? 2 : 1
                }
            }
        }
        return best?.0
    }

    /// How far a point is from the dot of a place, on the screen.
    private func away(_ point: NSPoint, _ place: StageScene.Handle) -> CGFloat? {
        screen(place.at).map { hypot($0.x - point.x, $0.y - point.y) }
    }

    /// Whether the pointer is on the dot of a thing other than the one selected. A ring may pass over it, and a click
    /// there is meant for the thing.
    private func onAnother(_ point: NSPoint) -> Bool {
        scene.things.contains { thing in
            guard !thing.selected, let at = thing.at, let on = screen(at) else { return false }
            return hypot(on.x - point.x, on.y - point.y) < 9
        }
    }

    private static func away(_ point: NSPoint, _ a: NSPoint, _ b: NSPoint) -> CGFloat {
        let dx = b.x - a.x, dy = b.y - a.y
        let length = dx * dx + dy * dy
        let along = length > 0 ? min(max(((point.x - a.x) * dx + (point.y - a.y) * dy) / length, 0), 1) : 0
        return hypot(point.x - (a.x + dx * along), point.y - (a.y + dy * along))
    }

    // MARK: The pointer

    override func mouseDown(with event: NSEvent) {
        window?.makeFirstResponder(self)
        pressed = convert(event.locationInWindow, from: nil)
        last = pressed
        dragged = false
        if event.modifierFlags.contains(.option), !scene.armed {
            // Option turns the view wherever it is pressed, over a thing or a shape as much as over the ground.
            hold = .view(pan: false)
            pointing = .holding
            return
        }
        let found = scene.armed ? nil : handle(at: pressed)
        if !scene.armed, !onAnother(pressed), grasp.take(at: pressed, place: found.flatMap { away(pressed, $0) }, in: self) {
            hold = .shape
            pointing = .holding
        } else if let found {
            // A place is raised or lowered with Control held, and moved over the ground without.
            let height = event.modifierFlags.contains(.control)
            hold = .handle(found, height: height)
            if height {
                grasped = SIMD3(0, 0, self.height(pressed, over: found.at).map { found.at.z - $0 } ?? 0)
            } else {
                grasped = level(pressed, height: found.at.z).map { found.at - $0 } ?? .zero
            }
            pointing = .holding
        } else {
            hold = .view(pan: event.modifierFlags.contains(.shift))
            pointing = .holding
        }
    }

    override func rightMouseDown(with event: NSEvent) {
        window?.makeFirstResponder(self)
        pressed = convert(event.locationInWindow, from: nil)
        last = pressed
        dragged = true
        hold = .view(pan: true)
    }

    override func rightMouseDragged(with event: NSEvent) { mouseDragged(with: event) }
    override func rightMouseUp(with event: NSEvent) { mouseUp(with: event) }

    // The middle button slides the view, as the right one does.
    override func otherMouseDown(with event: NSEvent) { rightMouseDown(with: event) }
    override func otherMouseDragged(with event: NSEvent) { mouseDragged(with: event) }
    override func otherMouseUp(with event: NSEvent) { mouseUp(with: event) }

    override func mouseDragged(with event: NSEvent) {
        let now = convert(event.locationInWindow, from: nil)
        if field.point(at: now) { marks.needsDisplay = true }
        if !dragged, hypot(now.x - pressed.x, now.y - pressed.y) < 3 { return }
        dragged = true
        // Right and down are positive, as the screen counts them.
        let across = Float(now.x - last.x), down = Float(last.y - now.y)
        last = now
        switch hold {
        case .nothing:
            break
        case .handle(let handle, let height):
            if height {
                if let up = self.height(now, over: handle.at) { move(handle, SIMD3(handle.at.x, handle.at.y, (up + grasped.z).rounded())) }
            } else if let on = level(now, height: handle.at.z) {
                move(handle, SIMD3((on.x + grasped.x).rounded(), (on.y + grasped.y).rounded(), handle.at.z))
            }
        case .shape:
            if let (grip, value) = grasp.pull(to: now, in: self) { reshape(grip, value) }
            // The number goes with the pointer, also where the value has come to its limit and stays.
            marks.needsDisplay = true
        case .view(let pan):
            guard scene.eye == nil else { return }
            if pan {
                // The ground follows the pointer: what was under it stays under it.
                slide(across: across, down: down)
            } else {
                turn += across * 0.008
                tilt += down * 0.008
            }
            aim()
        }
    }

    override func mouseUp(with event: NSEvent) {
        let shaped: Bool = { if case .shape = hold { return true } else { return false } }()
        defer {
            hold = .nothing
            grasp.release()
            marks.needsDisplay = true
            mouseMoved(with: event)
        }
        // A shape that was pressed and not moved is of the thing that is selected already.
        guard !dragged, !shaped else { return }
        let at = convert(event.locationInWindow, from: nil)
        if scene.armed {
            if let on = level(at, height: 0) { place(SIMD3(on.x.rounded(), on.y.rounded(), 0)) }
        } else if event.clickCount == 2, scene.extends, handle(at: at) == nil, let on = level(at, height: 0) {
            // Twice on the ground gives the rail or the path that is selected one more place, there.
            extend(SIMD3(on.x.rounded(), on.y.rounded(), 0))
        } else {
            select(handle(at: at)?.item ?? thing(at: at))
        }
    }

    override func mouseMoved(with event: NSEvent) {
        let at = convert(event.locationInWindow, from: nil)
        guard bounds.contains(at) else { return }
        let over = scene.armed ? nil : (handle(at: at)?.item ?? thing(at: at))
        let found = scene.armed ? nil : handle(at: at)
        if grasp.hover(scene.armed || onAnother(at) ? nil : at, place: found.flatMap { away(at, $0) }, in: self) { marks.needsDisplay = true }
        pointing = scene.armed ? .placing : found != nil || grasp.isOver ? .handle : over != nil ? .thing : .ground
        if over != hovered {
            hovered = over
            marks.needsDisplay = true
        }
        if field.point(at: at) { marks.needsDisplay = true }
    }

    override func mouseExited(with event: NSEvent) {
        pointing = .ground
        if field.point(at: nil) { marks.needsDisplay = true }
        if grasp.hover(nil, in: self) { marks.needsDisplay = true }
        if hovered != nil {
            hovered = nil
            marks.needsDisplay = true
        }
    }

    /// A wheel comes nearer and goes further. Two fingers on a trackpad slide the view, as they do in every 3D view
    /// of the system's own, and turn it with Option held; pinching comes nearer.
    override func scrollWheel(with event: NSEvent) {
        guard scene.eye == nil else { return }
        let flags = event.modifierFlags
        if event.hasPreciseScrollingDeltas, !flags.contains(.command), !flags.contains(.control) {
            let across = Float(-event.scrollingDeltaX), down = Float(-event.scrollingDeltaY)
            if flags.contains(.option) {
                turn += across * 0.006
                tilt += down * 0.006
            } else {
                slide(across: across, down: down)
            }
        } else {
            distance *= exp(Float(-event.scrollingDeltaY) * (event.hasPreciseScrollingDeltas ? 0.004 : 0.05))
        }
        aim()
    }

    /// Two fingers turning on a trackpad turn the view about the point it looks at.
    override func rotate(with event: NSEvent) {
        guard scene.eye == nil else { return }
        turn -= Float(event.rotation) * .pi / 180
        aim()
    }

    /// Moves what the view looks at over the ground, so that what was under the pointer stays under it.
    private func slide(across: Float, down: Float) {
        let right = eye.simdWorldRight
        var ahead = eye.simdWorldFront
        ahead.y = 0
        ahead = simd_length(ahead) > 1e-4 ? simd_normalize(ahead) : SIMD3(0, 0, -1)
        let scale = distance / 900
        target -= right * across * scale
        target += ahead * down * scale * -1
    }

    override func magnify(with event: NSEvent) {
        guard scene.eye == nil else { return }
        distance *= exp(Float(-event.magnification))
        aim()
    }

    // MARK: Things dragged in

    override func draggingEntered(_ sender: NSDraggingInfo) -> NSDragOperation { .copy }
    override func draggingUpdated(_ sender: NSDraggingInfo) -> NSDragOperation { .copy }

    override func performDragOperation(_ sender: NSDraggingInfo) -> Bool {
        let at = convert(sender.draggingLocation, from: nil)
        guard let on = level(at, height: 0) else { return false }
        let ground = SIMD3(on.x.rounded(), on.y.rounded(), 0)
        let board = sender.draggingPasteboard
        if let files = board.readObjects(forClasses: [NSURL.self], options: [.urlReadingFileURLsOnly: true]) as? [URL], let file = files.first {
            drop(file.path, ground)
            return true
        }
        if let text = board.string(forType: .string) {
            drop(text, ground)
            return true
        }
        return false
    }

    // MARK: The marks

    /// A thin line through places in the world, in order.
    private func way(_ context: CGContext, _ places: [SIMD3<Double>], _ colour: NSColor, dashed: Bool) {
        guard places.count > 1 else { return }
        context.setStrokeColor(colour.cgColor)
        context.setLineWidth(1.4)
        context.setLineDash(phase: 0, lengths: dashed ? [4, 4] : [])
        context.beginPath()
        for index in 1..<places.count {
            guard let (a, b) = screen(places[index - 1], places[index]) else { continue }
            context.move(to: a)
            context.addLine(to: b)
        }
        context.strokePath()
        context.setLineDash(phase: 0, lengths: [])
    }

    fileprivate func draw(in rect: NSRect) {
        guard let context = NSGraphicsContext.current?.cgContext else { return }
        context.setLineCap(.round)
        context.setLineJoin(.round)
        for thing in scene.things {
            let lit = thing.selected || thing.id == hovered
            let tint = NSColor(thing.faulty ? Theme.red : StageScene.tint(tone: thing.tone))
            for shape in thing.shapes {
                let quiet = shape.tone == "quiet", limbs = shape.tone == "limbs"
                let alpha: CGFloat = (lit ? 1 : 0.78) * (quiet ? 0.5 : 1)
                context.setStrokeColor(tint.withAlphaComponent(alpha).cgColor)
                context.setFillColor(tint.withAlphaComponent(alpha).cgColor)
                // A body's limbs are heavier than a line drawn on the ground, and round at the joints.
                context.setLineWidth(limbs ? (lit ? 4 : 3) : (lit ? 2.4 : 1.6))
                context.setLineCap(limbs ? .round : .butt)
                context.setLineDash(phase: 0, lengths: quiet ? [3, 5] : [])
                if shape.form == "dots" {
                    for point in shape.points {
                        guard let on = screen(point) else { continue }
                        context.fillEllipse(in: NSRect(x: on.x - 3, y: on.y - 3, width: 6, height: 6))
                    }
                    continue
                }
                let pairs = shape.form == "segments"
                var index = 0
                context.beginPath()
                while index + 1 < shape.points.count {
                    if let (a, b) = screen(shape.points[index], shape.points[index + 1]) {
                        context.move(to: a)
                        context.addLine(to: b)
                    }
                    index += pairs ? 2 : 1
                }
                context.strokePath()
            }
            context.setLineDash(phase: 0, lengths: [])
            if let lens = thing.lens, let at = thing.at, scene.eye?.id != thing.id { sight(context, from: at, lens, tint, lit) }
            if let beam = thing.beam { grasp.beam(context, beam, tint, lit: lit, in: self) }
            grasp.outline(context, thing.look, tint, in: self)
        }
        // The way the selected thing goes, over the way it went before the change, and where each thing that is
        // now elsewhere was at this moment.
        for thing in scene.things {
            let tint = NSColor(StageScene.tint(tone: thing.tone))
            way(context, thing.heldTrail, NSColor(Theme.ink).withAlphaComponent(0.4), dashed: true)
            way(context, thing.trail, tint.withAlphaComponent(0.55), dashed: false)
            guard let ghost = thing.ghost, let on = screen(ghost) else { continue }
            if let at = thing.at { way(context, [ghost, at], NSColor(Theme.ink).withAlphaComponent(0.3), dashed: true) }
            context.setStrokeColor(NSColor(Theme.ink).withAlphaComponent(0.6).cgColor)
            context.setLineWidth(1.5)
            context.strokeEllipse(in: NSRect(x: on.x - 5, y: on.y - 5, width: 10, height: 10))
        }
        // The dots: one for each thing that stands somewhere, and one for each place of the selected thing.
        for thing in scene.things {
            guard let at = thing.at, let on = screen(at), scene.eye?.id != thing.id else { continue }
            let lit = thing.selected || thing.id == hovered
            let tint = NSColor(thing.faulty ? Theme.red : StageScene.tint(tone: thing.tone))
            let size: CGFloat = lit ? 13 : 10
            // In force now: a ring that fills as the thing takes hold.
            if thing.weight > 0.01 {
                context.setStrokeColor(tint.withAlphaComponent(0.25 + 0.6 * thing.weight).cgColor)
                context.setLineWidth(2)
                context.strokeEllipse(in: NSRect(x: on.x - size, y: on.y - size, width: size * 2, height: size * 2))
            }
            context.setFillColor(NSColor(Theme.backdrop).withAlphaComponent(0.9).cgColor)
            context.fillEllipse(in: NSRect(x: on.x - size / 2 - 1.5, y: on.y - size / 2 - 1.5, width: size + 3, height: size + 3))
            // A thing that faces a way: a short line that way, from where it stands. A beam says as much and more.
            if let facing = thing.facing, thing.beam == nil, let (a, b) = screen(at, at + facing * 70) {
                context.setStrokeColor(tint.withAlphaComponent(lit ? 1 : 0.85).cgColor)
                context.setLineWidth(lit ? 3 : 2.2)
                context.setLineCap(.round)
                context.beginPath()
                context.move(to: a)
                context.addLine(to: b)
                context.strokePath()
                context.setLineCap(.butt)
            }
            context.setFillColor(tint.withAlphaComponent(lit ? 1 : 0.85).cgColor)
            if thing.sort == "spot" {
                // A spot is a place and not somebody: a square, as tape on a floor.
                context.fill(NSRect(x: on.x - size / 2, y: on.y - size / 2, width: size, height: size))
            } else {
                context.fillEllipse(in: NSRect(x: on.x - size / 2, y: on.y - size / 2, width: size, height: size))
            }
            if lit || scene.things.count <= 14 { label(thing.title, at: NSPoint(x: on.x + size / 2 + 6, y: on.y - 7), lit: lit) }
        }
        grasp.draw(context, in: self)
        for handle in scene.handles {
            guard let on = screen(handle.at) else { continue }
            if dragged, case .handle(let held, _) = hold, held.id == handle.id {
                label(StageGrasp.words(handle.at), at: NSPoint(x: on.x + 14, y: on.y + 8), lit: true)
            }
            context.setFillColor(NSColor(Theme.ink).cgColor)
            context.fillEllipse(in: NSRect(x: on.x - 4.5, y: on.y - 4.5, width: 9, height: 9))
            context.setStrokeColor(NSColor(Theme.backdrop).withAlphaComponent(0.9).cgColor)
            context.setLineWidth(1.5)
            context.strokeEllipse(in: NSRect(x: on.x - 4.5, y: on.y - 4.5, width: 9, height: 9))
            // A thin line down to the ground says how high the place is.
            if abs(handle.at.z) > 1, let (a, b) = screen(handle.at, SIMD3(handle.at.x, handle.at.y, 0)) {
                context.setStrokeColor(NSColor(Theme.ink).withAlphaComponent(0.28).cgColor)
                context.setLineWidth(1)
                context.setLineDash(phase: 0, lengths: [2, 3])
                context.beginPath()
                context.move(to: a)
                context.addLine(to: b)
                context.strokePath()
                context.setLineDash(phase: 0, lengths: [])
            }
        }
        field.draw(in: context) { point, height in level(point, height: height).map { SIMD2($0.x, $0.y) } }
    }

    /// What a camera takes in: the edges of its view out to where it is focused.
    private func sight(_ context: CGContext, from at: SIMD3<Double>, _ lens: StageScene.Lens, _ tint: NSColor, _ lit: Bool) {
        let right = simd_cross(lens.forward, lens.up)
        let wide = lens.sensorMm / (2 * max(lens.focalMm, 1)), tall = wide * 9 / 16
        let reach = min(max(lens.focusCm, 120), 900)
        let sides: [(side: Double, rise: Double)] = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
        let corners: [SIMD3<Double>] = sides.map { each in
            let across: SIMD3<Double> = right * (wide * each.side)
            let upward: SIMD3<Double> = lens.up * (tall * each.rise)
            let way: SIMD3<Double> = lens.forward + across + upward
            return at + way * reach
        }
        context.setStrokeColor(tint.withAlphaComponent(lit ? 0.9 : 0.5).cgColor)
        context.setLineWidth(lit ? 1.6 : 1.1)
        context.beginPath()
        for (index, corner) in corners.enumerated() {
            if let (a, b) = screen(at, corner) {
                context.move(to: a)
                context.addLine(to: b)
            }
            if let (a, b) = screen(corner, corners[(index + 1) % 4]) {
                context.move(to: a)
                context.addLine(to: b)
            }
        }
        context.strokePath()
    }

    func label(_ text: String, at point: NSPoint, lit: Bool) {
        guard !text.isEmpty else { return }
        let font = NSFont(name: "Roboto-Medium", size: 11) ?? .systemFont(ofSize: 11, weight: .medium)
        let shadow = NSShadow()
        shadow.shadowColor = NSColor.black.withAlphaComponent(0.85)
        shadow.shadowBlurRadius = 3
        NSAttributedString(string: text, attributes: [
            .font: font, .foregroundColor: NSColor(lit ? Theme.ink : Theme.text).withAlphaComponent(lit ? 1 : 0.8), .shadow: shadow,
        ]).draw(at: point)
    }
}

/// The layer the marks are drawn on, over the picture.
private final class StageMarks: NSView {
    weak var owner: StagePicture?
    override var isOpaque: Bool { false }
    override func draw(_ dirtyRect: NSRect) { owner?.draw(in: dirtyRect) }
}
