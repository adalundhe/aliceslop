import CoreGraphics
import Foundation
import Testing
import simd

@testable import OrraKit
@testable import OrraStudioUI

// MARK: The camera

/// A camera as a renderer makes one: a look from one place at another, then a perspective whose depth is 1 at the
/// near plane and falls to 0 at the far one, or at no end when there is none. The world has z up. `mirrored`
/// makes it a world of the other hand. The camera's own arithmetic must care about neither.
private struct Rig {
    let eye = SIMD3<Double>(812_345, -403_270, 180)
    let origin = SIMD3<Double>(812_300, -403_200, 0)
    let width = 1920.0
    let height = 1080.0
    let fieldOfView = 50.0 * Double.pi / 180
    let near = 10.0
    let forward: SIMD3<Double>
    let right: SIMD3<Double>
    let up: SIMD3<Double>
    let clip: simd_double4x4

    init(mirrored: Bool = false, far: Double? = nil) {
        forward = simd_normalize(SIMD3<Double>(812_600, -402_900, 120) - eye)
        let level = simd_normalize(simd_cross(forward, SIMD3<Double>(0, 0, 1)))
        right = mirrored ? -level : level
        up = simd_normalize(simd_cross(level, forward))
        let from = eye - origin
        let view = simd_double4x4(rows: [
            SIMD4<Double>(right.x, right.y, right.z, -simd_dot(right, from)), SIMD4<Double>(up.x, up.y, up.z, -simd_dot(up, from)),
            SIMD4<Double>(-forward.x, -forward.y, -forward.z, simd_dot(forward, from)), SIMD4<Double>(0, 0, 0, 1),
        ])
        let scale = 1 / tan(fieldOfView / 2)
        // Taken out of the rig, which a closure may not look into before all of it is there.
        let close = near
        let slope = far.map { close / ($0 - close) } ?? 0
        let lens = simd_double4x4(rows: [
            SIMD4<Double>(scale * height / width, 0, 0, 0), SIMD4<Double>(0, scale, 0, 0), SIMD4<Double>(0, 0, slope, far.map { $0 * slope } ?? close), SIMD4<Double>(0, 0, -1, 0),
        ])
        clip = lens * view
    }

    /// How many pixels one centimetre covers, one centimetre away.
    var focal: Double { height / 2 / tan(fieldOfView / 2) }

    /// What `camera.optics` answers for the last frame drawn.
    func optics() -> JSON {
        var told = JSONObject()
        told["eyeCm"] = place(eye)
        told["targetCm"] = place(eye + forward * 300)
        told["focalPx"] = JSON(focal)
        told["clip"] = .array([clip.columns.0, clip.columns.1, clip.columns.2, clip.columns.3].flatMap { [JSON($0.x), JSON($0.y), JSON($0.z), JSON($0.w)] })
        told["originCm"] = place(origin)
        told["width"] = JSON(width)
        told["height"] = JSON(height)
        told["frame"] = 4120
        return .object(told)
    }

    /// The members that are about the last frame.
    static let drawn = ["clip", "originCm", "width", "height", "frame"]

    /// What it answers before any frame has been drawn: the same members, with nothing in them.
    func undrawn() -> JSON {
        var told = optics().objectValue ?? JSONObject()
        for key in Rig.drawn { told[key] = JSON.null }
        return .object(told)
    }

    /// What a game answers that was built before it sent the matrix: it says only where the eye and its target are.
    func older() -> JSON {
        JSON.object(JSONObject((optics().objectValue?.members ?? []).filter { !Rig.drawn.contains($0.key) }))
    }
}

/// A place as the game writes one.
private func place(_ at: SIMD3<Double>) -> JSON { .array([JSON(at.x), JSON(at.y), JSON(at.z)]) }

@Test func aPlaceInTheWorldIsFoundAgainFromItsPixel() throws {
    for rig in [Rig(), Rig(mirrored: true), Rig(far: 500_000), Rig(mirrored: true, far: 500_000)] {
        let camera = try #require(WorldCamera(optics: rig.optics()))
        let there = rig.eye + rig.forward * 700 + rig.right * 150 - rig.up * 90
        let spot = try #require(camera.project(there))
        // To the camera's right and below the middle, whichever hand the world is of.
        #expect(spot.pixel.x > rig.width / 2 && spot.pixel.x < rig.width && spot.pixel.y > rig.height / 2 && spot.pixel.y < rig.height)
        let ray = try #require(camera.ray(through: spot.pixel))
        #expect(simd_distance(ray.origin, rig.eye) < 1e-6)
        #expect(abs(simd_length(ray.direction) - 1) < 1e-12)
        #expect(simd_length(simd_cross(there - ray.origin, ray.direction)) < 1e-6)
        #expect(simd_dot(there - ray.origin, ray.direction) > 700)
        let back = try #require(camera.point(through: spot.pixel, depth: spot.depth))
        #expect(simd_distance(back, there) < 1e-6)
        // Straight ahead is the middle of the picture.
        let ahead = try #require(camera.project(rig.eye + rig.forward * 700))
        #expect(simd_distance(ahead.pixel, SIMD2(rig.width / 2, rig.height / 2)) < 1e-6)
    }
}

@Test func depthRunsFromOneAtTheNearPlaneToNothingAtTheFarOne() throws {
    let rig = Rig(far: 500_000)
    let camera = try #require(WorldCamera(optics: rig.optics()))
    let near = try #require(camera.project(rig.eye + rig.forward * rig.near)), far = try #require(camera.project(rig.eye + rig.forward * 500_000))
    #expect(abs(near.depth - 1) < 1e-9 && abs(far.depth) < 1e-9)
    // And back: a pixel at either depth is on its plane.
    let middle = SIMD2<Double>(960, 540)
    let close = try #require(camera.point(through: middle, depth: 1)), distant = try #require(camera.point(through: middle, depth: 0))
    #expect(simd_distance(close, rig.eye + rig.forward * rig.near) < 1e-6 && simd_distance(distant, rig.eye + rig.forward * 500_000) < 0.01)
}

@Test func whatIsBehindTheCameraIsNowhereInThePicture() throws {
    let rig = Rig()
    let camera = try #require(WorldCamera(optics: rig.optics()))
    #expect(camera.project(rig.eye - rig.forward * 300) == nil)
    #expect(camera.pixelSteps(at: rig.eye - rig.forward * 300) == nil)
    // Half the picture's width, in centimetres, seven metres away.
    let half = 700 * rig.width / 2 / rig.focal
    let beside = rig.eye + rig.forward * 700 + rig.right * (half * 1.5)
    let kept = try #require(camera.project(beside))
    #expect(abs(kept.pixel.x - rig.width * 1.25) < 1e-6)
    #expect(camera.project(beside, margin: 0) == nil)
    #expect(camera.project(rig.eye + rig.forward * 700 + rig.right * (half * 2.5)) == nil)
    // With no far plane, a depth of less than nothing is behind the camera.
    #expect(camera.point(through: SIMD2(960, 540), depth: -0.01) == nil)
}

@Test func aPixelIsAsLargeAsItsDistanceSays() throws {
    for rig in [Rig(), Rig(mirrored: true), Rig(far: 500_000)] {
        let camera = try #require(WorldCamera(optics: rig.optics()))
        let steps = try #require(camera.pixelSteps(at: rig.eye + rig.forward * 700 + rig.right * 40))
        #expect(simd_distance(steps.right, rig.right * (700 / rig.focal)) < 1e-9)
        #expect(simd_distance(steps.up, rig.up * (700 / rig.focal)) < 1e-9)
    }
}

@Test func aCameraIsNeverGuessed() throws {
    let rig = Rig()
    #expect(WorldCamera(optics: rig.optics()) != nil)
    // A game built before it sent the matrix still says where the eye and its target are. That is no camera.
    #expect(rig.older()["eyeCm"].arrayValue?.count == 3 && WorldCamera(optics: rig.older()) == nil && WorldCamera(optics: .null) == nil)
    // Nor is it one before a frame has been drawn, when everything about the last frame is null.
    #expect(WorldCamera(optics: rig.undrawn()) == nil)
    func spoiled(_ change: (inout JSONObject) -> Void) throws -> WorldCamera? {
        var told = try #require(rig.optics().objectValue)
        change(&told)
        return WorldCamera(optics: .object(told))
    }
    let entries = try #require(rig.optics()["clip"].arrayValue)
    #expect(try spoiled { $0["clip"] = .array(Array(entries.dropLast())) } == nil)
    #expect(try spoiled { $0["clip"] = .array(entries.dropLast() + [.string("1")]) } == nil)
    #expect(try spoiled { $0["clip"] = .array(entries.dropLast() + [.number(.infinity)]) } == nil)
    #expect(try spoiled { $0["clip"] = .array(Array(repeating: JSON(0.0), count: 16)) } == nil)
    #expect(try spoiled { $0["width"] = 0 } == nil && spoiled { $0["height"] = -1080 } == nil && spoiled { $0["width"] = nil } == nil)
    #expect(try spoiled { $0["originCm"] = nil } == nil && spoiled { $0["originCm"] = [1, 2] } == nil)
    // A plan drawn without perspective has no one place to look from, and so no lines of sight.
    var plan = matrix_identity_double4x4
    plan.columns.0.x = 0.001
    plan.columns.1.y = 0.002
    plan.columns.2.z = 0.0001
    let flat = try #require(WorldCamera(clip: plan, originCm: .zero, width: 100, height: 100))
    #expect(flat.ray(through: SIMD2(50, 50)) == nil)
}

@Test func aViewShowsThePictureOnlyWhenItHasItsShape() throws {
    let camera = try #require(WorldCamera(optics: Rig().optics()))
    #expect(camera.fills(CGSize(width: 1280, height: 720)) && camera.fills(CGSize(width: 2200, height: 1238)))
    #expect(!camera.fills(CGSize(width: 1280, height: 800)) && !camera.fills(.zero))
    #expect(camera.pixel(at: CGPoint(x: 640, y: 180), in: CGSize(width: 1280, height: 720)) == SIMD2(960, 270))
    #expect(camera.viewPoint(of: SIMD2(960, 270), in: CGSize(width: 1280, height: 720)) == CGPoint(x: 640, y: 180))
    // The overlay is only a part of the view, and counts from its own corner.
    let frame = PictureFrame(camera: camera, room: CGSize(width: 1280, height: 720), origin: CGPoint(x: 100, y: 60), size: CGSize(width: 800, height: 500))
    #expect(frame.pixel(CGPoint(x: 0, y: 0)) == SIMD2(150, 90) && frame.local(SIMD2(150, 90)) == CGPoint(x: 0, y: 0) && frame.pixels(10) == 15)
}

// MARK: What the game publishes, told by its shape

private func method(_ name: String, access: String = "read", summary: String = "", takes fields: KeyValuePairs<String, JSON> = [:], required: [String] = []) -> MethodInfo {
    MethodInfo(name: name, summary: summary, access: access, params: JSON(pairs: ["type": "object", "properties": JSON(pairs: fields), "required": JSON(required)]))
}

private let anyNumber: JSON = ["type": "number", "minimum": -2_000_000, "maximum": 2_000_000]
private let ends = ["fromX", "fromY", "fromZ", "toX", "toY", "toZ"]
private let pick = method(
    "physics.pick", takes: ["fromX": anyNumber, "fromY": anyNumber, "fromZ": anyNumber, "toX": anyNumber, "toY": anyNumber, "toZ": anyNumber], required: ends)

private func told(_ answer: JSON) -> [String: WorldShapes.Told] {
    Dictionary(WorldShapes.lists(in: answer).map { ($0.key, $0.told) }, uniquingKeysWith: { first, _ in first })
}

@Test func aListOfThingsIsFoundByItsShape() {
    let lamp: JSON = ["id": "7:1", "positionCm": [100, 200, 300], "valve": 0.5]
    // One member down, with an id that is text and one that is a whole number.
    #expect(told(["total": 2, "lamps": [lamp, ["id": 9, "positionCm": [1, 2, 3.5]]]]) == ["lamps": .things])
    // The answer itself.
    #expect(told([lamp]) == ["": .things])
    #expect(told(["lamps": [lamp], "windows": [["id": 1, "positionCm": [0, 0, 0]]], "mode": "hybrid"]) == ["lamps": .things, "windows": .things])
    // Every record must have both, and a place is three numbers.
    #expect(told(["lamps": [lamp, ["positionCm": [1, 2, 3]]]]) == ["lamps": .other])
    #expect(told(["lamps": [["id": nil, "positionCm": [1, 2, 3]]]]) == ["lamps": .other] && told(["lamps": [["id": "", "positionCm": [1, 2, 3]]]]) == ["lamps": .other])
    #expect(told(["lamps": [["id": 1, "positionCm": [1, 2]]]]) == ["lamps": .other] && told(["lamps": [["id": 1, "positionCm": [1, 2, "3"]]]]) == ["lamps": .other])
    #expect(told(["entities": [["id": "4:1", "position": [1, 2, 3]]]]) == ["entities": .other] && told(["names": ["a", "b"]]) == ["names": .other])
    // An empty list says nothing yet.
    #expect(told(["bodies": []]) == ["bodies": .nothing])
    // Two members down is too far, and an answer with no list holds none.
    #expect(told(["near": ["lamps": [lamp]]]).isEmpty && told(["ticks": 4]).isEmpty && told(.null).isEmpty)
}

@Test func onlyAMethodThatReadsAndNeedsNothingIsAskedWhatItLists() {
    #expect(WorldShapes.mayList(method("physics.get")))
    #expect(WorldShapes.mayList(method("lighting.lamps", takes: ["limit": ["type": "integer"]])))
    #expect(!WorldShapes.mayList(method("sim.pause", access: "write")) && !WorldShapes.mayList(method("engine.quit", access: "destructive")))
    #expect(!WorldShapes.mayList(method("entity.get", takes: ["id": ["type": "string"]], required: ["id"])))
    // The camera is known already.
    #expect(!WorldShapes.mayList(method(WorldShapes.optics)))
    // Neither is one that only reads the world but leaves a file behind, which its access does not say.
    #expect(!WorldShapes.mayList(method("frame.capture", summary: "Saves the next drawn frame as a full-size PNG and returns its path.")))
    #expect(!WorldShapes.mayList(method("studio.picture", summary: "Asks the panels for a picture of the whole window. Returns the path it will be written to.")))
    #expect(!WorldShapes.mayList(method("frame.grab", summary: "Captures the frame.")))
    #expect(WorldShapes.mayList(method("physics.shapes", summary: "Lists the collision shapes round the player, for drawing over the picture.")))
    #expect(WorldShapes.mayList(method("render.pipelines", summary: "archiveUnsaved is true when the archive on disk lacks some of them.")))
}

@Test func aListIsNamedAndAskedForAsMuchAsItAllows() {
    let lamps = WorldList(method: method("lighting.lamps", takes: ["limit": ["type": "integer", "minimum": 1, "maximum": 256]]), key: "lamps")
    #expect(lamps.id == "lighting.lamps#lamps" && lamps.owner == "lighting" && lamps.title == "Lamps")
    #expect(lamps.question(most: 300)["limit"].intValue == 256 && lamps.question(most: 100)["limit"].intValue == 100)
    // A method named for something else is called by its system and what it lists.
    let lit = WorldList(method: method("lighting.get"), key: "lamps")
    #expect(lit.title == "Lighting lamps" && lit.question(most: 300).objectValue?.isEmpty == true)
    #expect(WorldList(method: method("physics.bodies"), key: "").title == "Bodies")
    // A limit that is not a whole number is not the limit that is meant.
    #expect(WorldList(method: method("fluid.pools", takes: ["limit": ["type": "number"]]), key: "pools").question(most: 300).objectValue?.isEmpty == true)
    // A list that will not give fewer than a great many is asked for those, and nothing breaks.
    let many = WorldList(method: method("stars.all", takes: ["limit": ["type": "integer", "minimum": 1e300, "maximum": 1e301]]), key: "all")
    #expect(many.question(most: 300)["limit"].doubleValue == 1e300)
}

@Test func thingsAreReadWithTheirIdsAndPlaces() {
    let bodies = WorldList(method: method("physics.bodies"), key: "bodies")
    let answer: JSON = ["editable": false, "bodies": [
        ["id": 12, "positionCm": [1, 2, 3], "massKg": 4], ["id": "13", "positionCm": [4, 5, 6]], ["positionCm": [7, 8, 9]], ["id": 14, "positionCm": [1, 2]], ["id": 15, "positionCm": [7, 8, 9]],
    ]]
    let things = WorldShapes.things(of: bodies, in: answer, most: 300)
    #expect(things.map(\.key) == ["12", "13", "15"] && things.map(\.id) == ["physics.bodies#bodies/12", "physics.bodies#bodies/13", "physics.bodies#bodies/15"])
    // The id goes back to the game as the game wrote it.
    #expect(things[0].target == .int(12) && things[1].target == .string("13") && things[0].at == SIMD3(1, 2, 3) && things[0].record["massKg"].intValue == 4)
    #expect(WorldShapes.things(of: bodies, in: answer, most: 1).map(\.key) == ["12"] && WorldShapes.things(of: bodies, in: ["bodies": 4], most: 300).isEmpty)
    #expect(WorldShapes.things(of: WorldList(method: bodies.method, key: ""), in: [["id": 1, "positionCm": [0, 0, 0]]], most: 300).count == 1)
    #expect(WorldShapes.closed(answer) && !WorldShapes.closed(["bodies": []]) && !WorldShapes.closed(["editable": true]))
    // An answer that holds only some says how many there are. One with two lists in it does not say of which.
    #expect(WorldShapes.total(["total": 1034, "omitted": 1032, "bodies": [["id": 1], ["id": 2]]]) == 1034 && WorldShapes.total(["bodies": []]) == nil)
    #expect(WorldShapes.total(["total": 9, "lamps": [], "windows": []]) == nil)
    #expect(things[0].owner == "physics" && things[0].entity == nil)
}

@Test func buttonsThatWouldReadTheSameSayWhoseTheyAre() {
    #expect(WorldShapes.apart([("lighting", "Lamps"), ("physics", "Bodies")]) == ["Lamps", "Bodies"])
    #expect(WorldShapes.apart([("physics", "Push"), ("fluid", "Push"), ("physics", "Throw")]) == ["Physics push", "Fluid push", "Throw"] && WorldShapes.apart([]).isEmpty)
}

@MainActor @Test func whatActsOnAThingIsToldByWhatItRequires() throws {
    let lamps = WorldList(method: method("lighting.lamps"), key: "lamps")
    let bodies = WorldList(method: method("physics.bodies"), key: "bodies"), shapes = WorldList(method: method("physics.shapes"), key: "shapes")
    let set = method(
        "lighting.lamp.set", access: "write",
        takes: ["id": ["type": "string", "description": "The lamp's id from lighting.lamps."], "valve": ["type": "number", "minimum": 0, "maximum": 1], "note": ["type": "string"]],
        required: ["id", "valve"])
    func axis(_ name: String, _ most: Double) -> JSON { ["type": "number", "minimum": .number(-most), "maximum": .number(most), "description": .string("Newton-seconds along world \(name).")] }
    let push = method(
        "physics.push", access: "write",
        takes: ["id": ["type": "string", "description": "The body's id from physics.bodies."], "impulseX": axis("X", 1000), "impulseY": axis("Y", 500), "impulseZ": axis("Z, which is up", 2000)],
        required: ["id", "impulseX", "impulseY", "impulseZ"])
    let anyId: JSON = ["type": "string"]
    let wake = method("physics.wake", access: "write", takes: ["id": anyId], required: ["id"])
    let rename = method("physics.rename", access: "destructive", takes: ["id": anyId, "name": ["type": "string"]], required: ["id", "name"])
    let scattered = method("physics.throw", access: "write", takes: ["id": anyId, "forceX": anyNumber, "torqueY": anyNumber, "liftZ": anyNumber], required: ["id", "forceX", "torqueY", "liftZ"])
    let move = method("physics.move", access: "write", takes: ["id": anyId, "x": anyNumber, "y": anyNumber, "z": anyNumber], required: ["id", "x", "y", "z"])
    // These act on no thing: one only reads, one needs no id, and one belongs to a system with no list.
    let read = method("physics.body", takes: ["id": anyId], required: ["id"])
    let loose = method("physics.set", access: "write", takes: ["gravityMps2": anyNumber])
    let stray = method("weather.storm.set", access: "write", takes: ["id": anyId, "strength": anyNumber], required: ["id", "strength"])
    let all = [lamps.method, set, read, bodies.method, move, push, rename, loose, shapes.method, scattered, wake, stray]
    let actions = WorldShapes.actions(in: all, on: [lamps, bodies, shapes])
    #expect(actions.map(\.id) == ["lighting.lamp.set", "physics.move", "physics.push", "physics.rename", "physics.throw", "physics.wake"])
    func action(_ name: String) throws -> WorldAction { try #require(actions.first { $0.id == name }) }

    // One number besides the id is a dial, whatever else may be given.
    let dial = try action("lighting.lamp.set")
    #expect(dial.kind == .dial("valve") && dial.lists == [lamps.id] && dial.range("valve") == 0...1 && dial.limited(3, "valve") == 1 && dial.limited(-3, "valve") == 0)
    #expect(dial.range("note") == nil && dial.reach == nil && dial.axes.isEmpty)

    // Three numbers of one stem are a push. Its id is said to come from the bodies, so it is no business of the shapes.
    let pushed = try action("physics.push")
    #expect(pushed.kind == .push("impulse") && pushed.lists == [bodies.id] && pushed.title == "Push")
    #expect(pushed.axes == ["impulseX", "impulseY", "impulseZ"] && pushed.reach == 500 && pushed.unit == "N·s" && pushed.limited(900, "impulseY") == 500)
    // It reaches as far as its nearest limit on either side, and with no limit there is nothing to measure a drag by.
    func strike(_ x: JSON) -> WorldAction {
        let rules: KeyValuePairs<String, JSON> = ["id": ["type": "string"], "forceNsX": x, "forceNsY": ["type": "number", "minimum": -900, "maximum": 900], "forceNsZ": ["type": "number", "minimum": 0, "maximum": 900]]
        return WorldAction(method: method("physics.strike", access: "write", takes: rules, required: ["id", "forceNsX", "forceNsY", "forceNsZ"]), kind: .push("forceNs"), lists: [bodies.id])
    }
    #expect(strike(["type": "number", "minimum": -300, "maximum": 900]).reach == 300 && strike(["type": "number"]).reach == nil)
    // A unit in the name is enough, whatever the descriptions say.
    #expect(strike(["type": "number"]).unit == "N·s")

    // Somewhere to put it, in x, y and z and nothing besides, is a place.
    #expect(try action("physics.move").kind == .place && action("physics.move").reach == nil)
    func moved(_ fields: KeyValuePairs<String, JSON>) -> WorldAction.Kind? {
        WorldShapes.actions(in: [bodies.method, method("physics.move", access: "write", takes: fields, required: fields.map(\.key))], on: [bodies]).first?.kind
    }
    #expect(moved(["id": anyId, "z": anyNumber, "y": anyNumber, "x": anyNumber]) == .place && moved(["id": anyId, "x": anyNumber, "y": anyNumber]) == .form)
    #expect(moved(["id": anyId, "x": anyNumber, "y": anyNumber, "z": anyNumber, "yaw": anyNumber]) == .form && moved(["id": anyId, "x": anyId, "y": anyId, "z": anyId]) == .form)

    // Anything else is a form, on every list of its system when its id is not said to come from one.
    #expect(try action("physics.wake").kind == .form && action("physics.wake").lists == [bodies.id, shapes.id])
    #expect(try action("physics.rename").kind == .form && action("physics.throw").kind == .form)

    // Until the bodies have been found, what is theirs alone acts on nothing. A source that is no method is no source.
    #expect(!WorldShapes.actions(in: all, on: [lamps, shapes]).contains { $0.id == "physics.push" })
    let vague = method("physics.nudge", access: "write", takes: ["id": ["type": "string", "description": "An id from physics.things."], "amount": anyNumber], required: ["id", "amount"])
    #expect(WorldShapes.actions(in: all + [vague], on: [bodies, shapes]).last?.lists == [bodies.id, shapes.id])

    #expect(WorldShapes.vectorStem(["impulseZ", "impulseX", "impulseY"]) == "impulse" && WorldShapes.vectorStem(["X", "Y", "Z"]) == nil && WorldShapes.vectorStem(["aX", "aY"]) == nil)
    #expect(WorldShapes.unit(opening: "Newton-seconds along world X.") == "N·s" && WorldShapes.unit(opening: "Where the ray starts, along world X.") == "" && WorldShapes.unit(opening: "") == "")
}

@Test func aProbeAnswersAboutOnePoint() {
    let high = method("world.probe", takes: ["x": anyNumber, "y": anyNumber, "z": anyNumber], required: ["x", "y", "z"])
    let level = method("world.district", takes: ["x": anyNumber, "y": anyNumber, "detail": ["type": "string"]], required: ["y", "x"])
    let grid = method("world.grid", takes: ["x": anyNumber, "y": anyNumber, "z": anyNumber, "stepCm": anyNumber], required: ["x", "y", "z", "stepCm"])
    let mover = method("world.goto", access: "write", takes: ["x": anyNumber, "y": anyNumber, "z": anyNumber], required: ["x", "y", "z"])
    let worded = method("world.named", takes: ["x": ["type": "string"], "y": ["type": "string"]], required: ["x", "y"])
    let spare = method("world.sample", takes: ["x": anyNumber, "y": anyNumber, "z": anyNumber], required: ["x"])
    #expect(WorldShapes.probes(in: [high, level, grid, mover, worded, spare, pick]).map(\.name) == ["world.probe", "world.district"])
    let asked = WorldShapes.question(for: high, at: SIMD3(1.5, -2, 30)), flat = WorldShapes.question(for: level, at: SIMD3(1.5, -2, 30))
    #expect(asked["x"].doubleValue == 1.5 && asked["y"].doubleValue == -2 && asked["z"].doubleValue == 30 && asked.objectValue?.count == 3)
    #expect(flat["x"].doubleValue == 1.5 && flat["y"].doubleValue == -2 && flat.objectValue?.count == 2)
}

@Test func theMethodThatCastsARayIsFoundAndGivenARayItAccepts() throws {
    let five = method("physics.sweep", takes: ["fromX": anyNumber, "fromY": anyNumber, "fromZ": anyNumber, "toX": anyNumber, "toY": anyNumber], required: Array(ends.dropLast()))
    let seven = method("physics.cast", takes: ["fromX": anyNumber, "fromY": anyNumber, "fromZ": anyNumber, "toX": anyNumber, "toY": anyNumber, "toZ": anyNumber, "radiusCm": anyNumber], required: ends + ["radiusCm"])
    let strike = method("physics.strike", access: "write", takes: pickFields, required: ends)
    #expect(WorldShapes.picker(in: [five, seven, strike, pick])?.name == "physics.pick" && WorldShapes.picker(in: [five, seven, strike]) == nil)

    // The far end goes as far as the method's own limits allow, and a little short of them.
    let along = try #require(WorldShapes.span(from: SIMD3(0, 0, 100), along: SIMD3(1, 0, 0), for: pick))
    #expect(along.from == SIMD3(0, 0, 100) && abs(along.to.x - 1_998_000) < 1e-6 && along.to.y == 0 && along.to.z == 100)
    let down = try #require(WorldShapes.span(from: SIMD3(0, 0, 100), along: SIMD3(0, 0, -1), for: pick))
    #expect(down.to.z > -2_000_000 && down.to.z < -1_990_000)
    // A camera outside the limits casts nothing, and a method that gives none has no ray that is not a guess.
    #expect(WorldShapes.span(from: SIMD3(3_000_000, 0, 0), along: SIMD3(-1, 0, 0), for: pick) == nil)
    let unbounded = method("physics.pick", takes: ["fromX": ["type": "number"], "fromY": ["type": "number"], "fromZ": ["type": "number"], "toX": ["type": "number"], "toY": ["type": "number"], "toZ": ["type": "number"]], required: ends)
    #expect(WorldShapes.span(from: .zero, along: SIMD3(1, 0, 0), for: unbounded) == nil)
    let asked = WorldShapes.question(for: pick, from: SIMD3(1, 2, 3), to: SIMD3(4, 5, 6))
    #expect(ends.map { asked[$0].doubleValue } == [1, 2, 3, 4, 5, 6])
}

private let pickFields: KeyValuePairs<String, JSON> = ["fromX": anyNumber, "fromY": anyNumber, "fromZ": anyNumber, "toX": anyNumber, "toY": anyNumber, "toZ": anyNumber]

@MainActor @Test func whatARayMeetsIsReadAndMatchedToItsThing() throws {
    #expect(WorldHit(["hit": false]) == nil && WorldHit(["hit": true, "kind": "static"]) == nil && WorldHit(.null) == nil)
    let hit = try #require(WorldHit(["hit": true, "kind": "body", "id": "12", "entity": "40:1", "name": "Crate", "material": "Wood", "pointCm": [10, 20, 30], "normal": [0, 0, 1], "distanceCm": 680]))
    #expect(hit.kind == "body" && hit.key == "12" && hit.entity == "40:1" && hit.name == "Crate" && hit.material == "Wood" && hit.point == SIMD3(10, 20, 30))
    // The city's own surfaces belong to no entity and have no name.
    let wall = try #require(WorldHit(["hit": true, "kind": "static", "id": 7, "entity": nil, "name": nil, "material": "Stone", "pointCm": [1, 2, 3]]))
    #expect(wall.key == "7" && wall.entity == nil && wall.name == nil)

    let bodies = WorldList(method: method("physics.bodies"), key: "bodies"), shapes = WorldList(method: method("physics.shapes"), key: "shapes")
    let lamps = WorldList(method: method("lighting.lamps"), key: "lamps")
    func things(_ list: WorldList) -> [WorldThing] { WorldShapes.things(of: list, in: JSON(pairs: [list.key: [["id": 12, "positionCm": [10, 20, 0]]]]), most: 300) }
    let push = method("physics.push", access: "write", takes: ["id": ["type": "string"], "impulseX": anyNumber, "impulseY": anyNumber, "impulseZ": anyNumber], required: ["id", "impulseX", "impulseY", "impulseZ"])
    let acts = [WorldAction(method: push, kind: .push("impulse"), lists: [bodies.id])]
    let all = [lamps, shapes, bodies]
    let held = [lamps.id: things(lamps), shapes.id: things(shapes), bodies.id: things(bodies)]
    // Its id is looked for in the lists of the system that cast the ray, and where two hold it, in the one something acts on.
    #expect(WorldShapes.thing(for: hit, pickedBy: pick, in: all, things: held, actions: acts)?.list == bodies.id)
    #expect(WorldShapes.thing(for: hit, pickedBy: pick, in: all, things: held, actions: [])?.list == shapes.id)
    #expect(WorldShapes.thing(for: hit, pickedBy: pick, in: [lamps], things: held, actions: acts) == nil)
    #expect(WorldShapes.thing(for: wall, pickedBy: pick, in: all, things: held, actions: acts) == nil)

    // What is found is called by its own name, then its entity's, then its id, then its kind.
    #expect(WorldFound.hit(hit, nil).point == SIMD3(10, 20, 30) && WorldFound.hit(hit, nil).entity == "40:1" && WorldFound.thing(things(bodies)[0]).point == SIMD3(10, 20, 0))
    #expect(WorldFound.nothing.point == nil && WorldFound.nothing.thing == nil && WorldFound.thing(things(bodies)[0]).entity == nil)
}

@MainActor @Test func oneThingIsKnownAcrossTheListsOfItsSystem() {
    let bodies = WorldList(method: method("physics.bodies"), key: "bodies"), shapes = WorldList(method: method("physics.shapes"), key: "shapes")
    let lamps = WorldList(method: method("lighting.lamps"), key: "lamps")
    func thing(_ list: WorldList, _ key: String, _ x: Double) -> WorldThing { WorldThing(list: list.id, key: key, target: .string(key), at: SIMD3(x, 0, 0), record: .null) }
    let wake = method("physics.wake", access: "write", takes: ["id": ["type": "string"]], required: ["id"])
    let acts = [WorldAction(method: wake, kind: .form, lists: [bodies.id])]
    let held = [bodies.id: [thing(bodies, "12", 100), thing(bodies, "13", 200)], lamps.id: [thing(lamps, "14", 300)]]
    func twin(_ known: WorldThing) -> WorldThing { WorldShapes.twin(of: known, in: [lamps, shapes, bodies], things: held, actions: acts) }
    // A shape that is a loose body is that body, where the body can be acted on.
    #expect(twin(thing(shapes, "12", 100.01)).list == bodies.id)
    // One with the same id somewhere else is something else, and so is one with no such id, or of another system.
    #expect(twin(thing(shapes, "12", 900)).list == shapes.id && twin(thing(shapes, "77", 100)).list == shapes.id && twin(thing(shapes, "14", 300)).list == shapes.id)
    // What is already in a list that something acts on stays as it is.
    #expect(twin(thing(bodies, "13", 900)).at.x == 900)
}

@Test func aDragMultipliesSoThatALightThingCanBePushedGently() {
    // The limit the game publishes is for the heaviest thing it holds: a million. Half a drag is the thousand in
    // the middle of it, a tenth about three, and the whole of it the limit and no more.
    #expect(abs(WorldShapes.strength(0.5, of: 1_000_000) - 999.0005) < 0.001 && abs(WorldShapes.strength(0.1, of: 1_000_000) - 2.98107) < 0.0001)
    #expect(WorldShapes.strength(1, of: 1_000_000) == 1_000_000 && WorldShapes.strength(7, of: 1_000_000) == 1_000_000 && WorldShapes.strength(0, of: 1_000_000) == 0)
    // With a limit of one it is nearly straight.
    #expect(abs(WorldShapes.strength(0.5, of: 1) - 0.41421) < 0.0001 && WorldShapes.strength(1, of: 1) == 1)
    let rising = stride(from: 0.0, through: 1.0, by: 0.05).map { WorldShapes.strength($0, of: 2500) }
    #expect(zip(rising, rising.dropFirst()).allSatisfy { $0 < $1 } && WorldShapes.strength(0.5, of: 0) == 0)
}

@Test func aPullLiesInThePictureAndGrowsWithTheDrag() throws {
    let rig = Rig()
    let camera = try #require(WorldCamera(optics: rig.optics()))
    let body = rig.eye + rig.forward * 700
    let middle = SIMD2<Double>(960, 540)
    // To the right in the picture is along the camera's right. A tenth of the picture's height is a tenth of a drag.
    let across = try #require(WorldShapes.pull(from: body, to: middle + SIMD2(108, 0), through: camera, reach: 500))
    let tenth = WorldShapes.strength(0.1, of: 500), half = WorldShapes.strength(0.5, of: 500)
    #expect(abs(across.length - tenth) < 1e-9 && simd_distance(across.vector, rig.right * tenth) < 1e-6)
    // Up the picture is up in it, though pixels count downwards.
    let raised = try #require(WorldShapes.pull(from: body, to: middle - SIMD2(0, 540), through: camera, reach: 500))
    #expect(abs(raised.length - half) < 1e-9 && simd_distance(raised.vector, rig.up * half) < 1e-6)
    // A drag longer than the picture is high is the whole of it and no more.
    let most = try #require(WorldShapes.pull(from: body, to: middle + SIMD2(0, 4000), through: camera, reach: 500))
    #expect(abs(most.length - 500) < 1e-9 && simd_distance(most.vector, rig.up * -500) < 1e-6)
    #expect(WorldShapes.pull(from: body, to: middle, through: camera, reach: 500) == nil)
    #expect(WorldShapes.pull(from: rig.eye - rig.forward * 300, to: middle, through: camera, reach: 500) == nil)
}

@Test func aThingStandsOnWhatItIsPutOnAndIsNotSunkIntoIt() throws {
    func met(_ normal: JSON) -> WorldHit? { WorldHit(["hit": true, "kind": "static", "id": 7, "pointCm": [100, 200, 30], "normal": normal]) }
    func seat(_ thing: WorldThing, _ normal: JSON) -> SIMD3<Double>? { met(normal).map { WorldShapes.seat(thing, on: $0) } }
    func thing(_ half: JSON) -> WorldThing { WorldThing(list: "physics.bodies#bodies", key: "12", target: 12, at: .zero, record: ["halfCm": half]) }
    let crate = thing([40, 20, 10])
    // On a floor it is half its height above it, against a wall half its length off it, and under a ceiling half its height below.
    #expect(seat(crate, [0, 0, 1]) == SIMD3(100, 200, 40) && seat(crate, [-1, 0, 0]) == SIMD3(60, 200, 30) && seat(crate, [0, 0, -2]) == SIMD3(100, 200, 20))
    // With no size its own place is put on the surface, and a surface that does not say how it faces is a floor.
    #expect(seat(thing(.null), [0, 0, 1]) == SIMD3(100, 200, 30) && seat(crate, .null) == SIMD3(100, 200, 40))
    // The thing itself is known by its id in its own system, and by its entity.
    let other = WorldThing(list: "lighting.lamps#lamps", key: "7", target: 7, at: .zero, record: ["entity": "40:1"])
    let wall = try #require(met([1, 0, 0]))
    #expect(!WorldShapes.isItself(wall, .thing(crate), pickedBy: pick) && !WorldShapes.isItself(wall, .thing(other), pickedBy: pick))
    let body = try #require(WorldHit(["hit": true, "id": "12", "pointCm": [0, 0, 0]])), part = try #require(WorldHit(["hit": true, "id": 99, "entity": "40:1", "pointCm": [0, 0, 0]]))
    #expect(WorldShapes.isItself(body, .thing(crate), pickedBy: pick) && WorldShapes.isItself(part, .thing(other), pickedBy: pick) && !WorldShapes.isItself(part, .thing(crate), pickedBy: pick))
}

@Test func aLineOfSightMeetsALevelAndPassesAnUpright() throws {
    let eye = SIMD3<Double>(0, 0, 200), down = simd_normalize(SIMD3<Double>(1, 0, -1))
    let ground = try #require(WorldShapes.level(0, from: eye, along: down))
    #expect(simd_distance(ground, SIMD3(200, 0, 0)) < 1e-9)
    // Not a level that is looked away from, nor one that is looked along.
    #expect(WorldShapes.level(300, from: eye, along: down) == nil && WorldShapes.level(0, from: eye, along: simd_normalize(SIMD3(1, 0, -0.01))) == nil)
    // Halfway to where it meets the ground it is halfway down.
    let halfway = try #require(WorldShapes.height(over: SIMD3(100, 0, 0), from: eye, along: down))
    #expect(abs(halfway - 100) < 1e-9)
    // From straight above there is no telling, nor over what lies behind.
    #expect(WorldShapes.height(over: .zero, from: eye, along: down) == nil && WorldShapes.height(over: SIMD3(-100, 0, 0), from: eye, along: down) == nil)
    #expect(WorldShapes.far(0) == "0 cm" && WorldShapes.far(42.4) == "42 cm" && WorldShapes.far(142) == "1.42 m" && WorldShapes.far(1234) == "12.3 m")
}

@Test func aUnitIsReadBehindAnAxis() {
    #expect(Property.name("windXMps") == ("Wind x", "m/s") && Property.name("altitudeMinZCm") == ("Altitude min z", "cm"))
    // Other capitals before a unit are no axis, and what was read before is read still.
    #expect(Property.name("shearKPa") == ("Shear", "kPa") && Property.name("usesGPU") == ("Uses GPU", "") && Property.name("positionX").unit.isEmpty)
}

// MARK: The ground

private let whole: JSON = ["type": "integer", "minimum": 1, "maximum": 256]
private func sampler(_ access: String = "read", side: JSON = whole, step: JSON = ["type": "number", "minimum": 1, "maximum": 2500], required: [String] = ["x", "y", "z", "stepCm", "columns", "rows"]) -> MethodInfo {
    method("world.grid", access: access, takes: ["x": anyNumber, "y": anyNumber, "z": anyNumber, "stepCm": step, "columns": side, "rows": side], required: required)
}

@Test func theGroundIsSampledByAMethodOfItsShape() {
    #expect(WorldShapes.samples(sampler()) && WorldShapes.samples(sampler(required: ["z", "y", "x"])))
    // One that only may be told its grid is no probe for all that: its answer is a field of numbers.
    #expect(WorldShapes.probes(in: [sampler(), sampler(required: ["x", "y", "z"])]).isEmpty)
    #expect(!WorldShapes.samples(sampler("write")) && !WorldShapes.samples(sampler(side: ["type": "string"])) && !WorldShapes.samples(sampler(required: ["x", "y"])))
    #expect(!WorldShapes.samples(method("world.probe", takes: ["x": anyNumber, "y": anyNumber, "z": anyNumber], required: ["x", "y", "z"])))
    let picky = method("world.survey", takes: ["x": anyNumber, "y": anyNumber, "z": anyNumber, "stepCm": anyNumber, "columns": whole, "rows": whole, "season": ["type": "string"]], required: ["x", "y", "z", "season"])
    #expect(!WorldShapes.samples(picky))
    #expect(WorldShapes.isFloor("floorCm") && !WorldShapes.isFloor("floor") && !WorldShapes.isFloor("ceilingCm") && !WorldShapes.isFloor("floorTopCm"))
}

@Test func aFieldIsEveryNumberGivenForEachPoint() throws {
    let answer: JSON = [
        "lowCm": [100, 200], "stepCm": 50, "columns": 2, "rows": 3, "detail": ["00", "0-", "11"], "standable": ["11", "1?", "01"],
        "floorCm": [[0, 1], [2, 3], [4, nil]], "ceilingCm": [[300, nil], [nil, nil], [310, 320]], "airC": [11, 12, 13, 14, 15, 16.5], "windXMps": [[0, 0], [0, 0], [0, 0]],
        "torn": [[1, 2], [3]], "hidden": [[nil, nil], [nil, nil], [nil, nil]],
    ]
    let grid = try #require(WorldGrid(answer))
    // Row by row or in one run, with null where there is none. Letters for each point are not numbers, and neither is a list of another size.
    #expect(grid.keys == ["floorCm", "ceilingCm", "airC", "windXMps"] && grid.columns == 2 && grid.rows == 3)
    #expect(grid.place(1) == SIMD3(150, 200, 1) && grid.place(4) == SIMD3(100, 300, 4) && grid.place(0) == SIMD3(100, 200, 0) && grid.place(5) == nil)
    #expect(grid.span("ceilingCm") == 300...320 && grid.values["ceilingCm"]?[1] == .some(nil) && grid.span("airC") == 11...16.5 && grid.span("nothing") == nil)
    let field = WorldField(method: sampler(), key: "airC")
    #expect(field.title == "Air" && field.unit == "°C" && field.written(16.54) == "16.5 °C" && WorldField(method: sampler(), key: "windXMps").title == "Wind x")
    // With no floor there is no telling how high to lay it, and with no first point no telling where.
    func without(_ key: String) throws -> WorldGrid? {
        var told = try #require(answer.objectValue)
        told[key] = Optional<JSON>.none
        return WorldGrid(.object(told))
    }
    #expect(try without("floorCm") == nil && without("lowCm") == nil && without("stepCm") == nil && without("airC")?.keys.count == 3)
}

/// What the game would answer a question about its ground: a level street, warmer by a degree for every ten metres east.
private func street(_ asked: JSON) -> JSON {
    let columns = Int(asked["columns"].intValue ?? 0), rows = Int(asked["rows"].intValue ?? 0), step = asked["stepCm"].doubleValue ?? 0
    let low = SIMD2((asked["x"].doubleValue ?? 0) - 0.5 * step * Double(columns - 1), (asked["y"].doubleValue ?? 0) - 0.5 * step * Double(rows - 1))
    func table(_ number: (Int) -> Double) -> JSON { .array((0..<rows).map { _ in .array((0..<columns).map { JSON(number($0)) }) }) }
    return [
        "lowCm": [JSON(low.x), JSON(low.y)], "stepCm": JSON(step), "columns": JSON(columns), "rows": JSON(rows),
        "floorCm": table { _ in 0 }, "airC": table { (low.x + step * Double($0)) / 1000 },
    ]
}

@Test func theGroundIsAskedForInAsManyStripsAsTheGameNeeds() throws {
    let place = SIMD3<Double>(812_345, -403_270, 120)
    // The game answers 256 points at a time, so forty by forty takes seven strips of six rows and less.
    let plan = try #require(WorldGridPlan(sampler(), round: place))
    #expect(plan.columns == 40 && plan.rows == 40 && plan.each == 6 && plan.strips == 7 && plan.step == 50)
    let asked = (0..<plan.strips).map(plan.question)
    #expect(asked.allSatisfy { ($0["columns"].intValue ?? 0) * ($0["rows"].intValue ?? 0) <= 256 } && asked.reduce(0) { $0 + ($1["rows"].intValue ?? 0) } == 40)
    let strips = asked.compactMap { WorldGrid(street($0)) }
    let square = try #require(WorldGrid(strips: strips))
    #expect(square.columns == 40 && square.rows == 40 && square.low == SIMD2(plan.low.x, plan.low.y) && square.values["airC"]?.count == 1600)
    // The place asked about is in the middle of it, and the points stay where they are as it moves by less than a step.
    #expect(abs(square.low.x + 1000 - place.x) <= 25 && abs(square.low.y + 1000 - place.y) <= 25)
    #expect(WorldGridPlan(sampler(), round: place + SIMD3(12, 12, 0))?.low.x == plan.low.x)
    // Strips that do not follow on each other are no square.
    #expect(WorldGrid(strips: [strips[0], strips[2]]) == nil && WorldGrid(strips: []) == nil)
    // What one strip has none of stands for none there.
    var bare = try #require(street(asked[1]).objectValue)
    bare["airC"] = Optional<JSON>.none
    let second = try #require(WorldGrid(.object(bare)))
    let patchy = try #require(WorldGrid(strips: [strips[0], second]))
    #expect(patchy.values["airC"]?[239] != .some(nil) && patchy.values["airC"]?[240] == .some(nil) && patchy.values["airC"]?.count == 480)

    // A game that says more at once is asked once, one that says less has a smaller square, and one that says hardly anything none.
    let free: JSON = ["type": "integer"]
    #expect(WorldGridPlan(sampler(side: free), round: place)?.strips == 1 && WorldGridPlan(sampler(side: ["type": "integer", "maximum": 1600]), round: place)?.strips == 1)
    let small = try #require(WorldGridPlan(sampler(side: ["type": "integer", "maximum": 64]), round: place))
    #expect(small.columns == 21 && small.columns * small.each <= 64 && small.strips <= WorldGridPlan.mostStrips)
    #expect(WorldGridPlan(sampler(side: ["type": "integer", "maximum": 1]), round: place) == nil)
    #expect(WorldGridPlan(sampler(step: ["type": "number", "maximum": 25]), round: place)?.step == 25)
}

@MainActor @Test func theValueIsReadWhereTheLineOfSightMeetsTheFloor() throws {
    func grid(_ floor: [JSON]) throws -> WorldGrid {
        try #require(WorldGrid(["lowCm": [0, 0], "stepCm": 100, "columns": 3, "rows": 3, "floorCm": .array(floor)]))
    }
    let level = try grid(Array(repeating: 0, count: 9)), straight = SIMD3<Double>(0, 0, -1)
    #expect(level.point(from: SIMD3(100, 100, 500), along: straight) == 4 && level.point(from: SIMD3(149, 100, 500), along: straight) == 4 && level.point(from: SIMD3(151, 100, 500), along: straight) == 5)
    #expect(level.point(from: SIMD3(400, 100, 500), along: straight) == nil && level.point(from: SIMD3(100, 100, 500), along: -straight) == nil)
    // A kerb in the way is met before the street behind it, and where there is no floor nothing is met.
    let slanted = simd_normalize(SIMD3<Double>(1, 0, -1)), eye = SIMD3<Double>(-400, 100, 500)
    #expect(level.point(from: eye, along: slanted) == 4)
    #expect(try grid([0, 0, 0, 100, 0, 0, 0, 0, 0]).point(from: eye, along: slanted) == 3 && grid([0, 0, 0, 0, nil, 0, 0, 0, 0]).point(from: eye, along: slanted) == nil)
    // Sixteen shades from the least to the most, and the middle one where there is no difference.
    #expect(WorldPatches.shade(0, in: 0...8) == 0 && WorldPatches.shade(8, in: 0...8) == 15 && WorldPatches.shade(4, in: 0...8) == 8 && WorldPatches.shade(3, in: 3...3) == 8)
}

@MainActor @Test func patchesOutOfSightAreLeftOut() throws {
    let rig = Rig()
    let camera = try #require(WorldCamera(optics: rig.optics()))
    let frame = PictureFrame(camera: camera, room: CGSize(width: 1280, height: 720), origin: .zero, size: CGSize(width: 1280, height: 720))
    /// The square round a place, and how many of its patches are drawn.
    func drawn(round place: SIMD3<Double>) throws -> (patches: Int, points: Int, shades: Int) {
        let plan = try #require(WorldGridPlan(sampler(), round: place))
        let square = try #require(WorldGrid(strips: (0..<plan.strips).compactMap { WorldGrid(street(plan.question($0))) }))
        let paths = WorldPatches.patches("airC", of: square, in: frame)
        var count = 0
        for path in paths { path.forEach { if case .closeSubpath = $0 { count += 1 } } }
        return (count, square.columns * square.rows, paths.filter { !$0.isEmpty }.count)
    }
    // Round what the camera looks at much of the square is behind it or beside the picture. Sixty metres on all of it is in view.
    let near = try drawn(round: rig.eye + rig.forward * 300), far = try drawn(round: rig.eye + rig.forward * 6000), behind = try drawn(round: rig.eye - rig.forward * 6000)
    #expect(near.patches > 100 && near.patches < near.points && far.patches == far.points && far.points == 1600 && behind.patches == 0)
    // In front of the camera and well to the side of what it shows.
    let beside = try drawn(round: rig.eye + rig.forward * 3000 + rig.right * 5200)
    #expect(beside.patches == 0 && beside.points == 1600)
    #expect(far.shades == WorldPatches.shades)
}

@Test func thePlayerIsOnlyRead() {
    let listed = [
        EntitySummary(id: "1:1", kind: "player", name: "Nell", components: []), EntitySummary(id: "2:1", kind: "camera", name: "Camera", components: []),
        EntitySummary(id: "40:1", kind: "physics member", name: "Crate", components: []),
    ]
    #expect(WorldShapes.lock(entity: "1:1", among: listed) != nil)
    // Told by what the game says each entity is, and never by what it is called.
    #expect(WorldShapes.lock(entity: "40:1", among: listed) == nil && WorldShapes.lock(entity: "2:1", among: listed) == nil)
    #expect(WorldShapes.lock(entity: "9:9", among: listed + [EntitySummary(id: "9:9", kind: "lamp", name: "Nell", components: [])]) == nil)
    // What belongs to no entity is not hers.
    #expect(WorldShapes.lock(entity: nil, among: listed) == nil && WorldShapes.lock(entity: nil, among: []) == nil)
    // Until the game has listed its player, nothing that belongs to an entity can be told from her.
    #expect(WorldShapes.lock(entity: "40:1", among: []) != nil && WorldShapes.lock(entity: "40:1", among: Array(listed.dropFirst())) != nil)
}

@Test func callsGoOneAtATimeAndNoFasterThanTheirPace() {
    var pace = WorldPace(least: 0.125)
    let start = Date(timeIntervalSinceReferenceDate: 1000)
    #expect(pace.allows(at: start) && pace.wait(at: start) == 0)
    pace.sent(at: start)
    // Not while one is in flight, however long it takes.
    #expect(!pace.allows(at: start.addingTimeInterval(10)))
    pace.answered()
    #expect(!pace.allows(at: start.addingTimeInterval(0.0625)) && pace.wait(at: start.addingTimeInterval(0.0625)) == 0.0625)
    #expect(pace.allows(at: start.addingTimeInterval(0.125)))
    // A last value is not kept waiting.
    pace.sent(at: start.addingTimeInterval(0.125))
    pace.hurry()
    #expect(!pace.allows(at: start.addingTimeInterval(0.125)))
    pace.answered()
    #expect(pace.allows(at: start.addingTimeInterval(0.125)))
}

// MARK: The model, with a game that is answered by hand

/// Stands where the game would: it keeps every call it is asked and answers one when told to. The clock and
/// whatever is put off until later are in the test's hands too, so nothing here waits for real time.
@MainActor
private final class Wire {
    private(set) var asked: [(method: String, params: JSON)] = []
    private var unanswered: [(call: Int, answer: (Result<JSON, RemoteError>) -> Void)] = []
    private var later: [@MainActor () -> Void] = []
    var time = Date(timeIntervalSinceReferenceDate: 10_000)
    private let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-world-\(UUID().uuidString)")

    /// A model whose game publishes these methods, as the catalogue the game last left on disk.
    func model(_ methods: [MethodInfo]) throws -> WorldModel {
        let workspace = Workspace(root: root)
        try FileManager.default.createDirectory(atPath: workspace.studioHome, withIntermediateDirectories: true)
        let listed = methods.map { JSON(pairs: ["name": .string($0.name), "summary": .string($0.summary), "access": .string($0.access), "params": $0.params]) }
        let saved = JSON(pairs: ["catalog": JSON(pairs: ["methods": .array(listed)])])
        try saved.serialized().write(toFile: workspace.studioHome + "/catalog.json", atomically: true, encoding: .utf8)
        return WorldModel(
            game: StudioModel(workspace: workspace),
            ask: { [unowned self] method, params, answer in
                self.asked.append((method, params))
                self.unanswered.append((self.asked.count - 1, answer))
            },
            now: { [unowned self] in self.time },
            later: { [unowned self] _, run in self.later.append(run) })
    }

    func clean() { try? FileManager.default.removeItem(at: root) }

    func calls(to method: String) -> [JSON] { asked.filter { $0.method == method }.map { $0.params } }

    /// Answers the oldest call to a method that is still waiting.
    func answer(_ method: String, _ value: JSON) throws {
        let at = try #require(unanswered.firstIndex { asked[$0.call].method == method }, "nothing is waiting for \(method)")
        unanswered.remove(at: at).answer(.success(value))
    }

    func refuse(_ method: String, _ words: String) throws {
        let at = try #require(unanswered.firstIndex { asked[$0.call].method == method }, "nothing is waiting for \(method)")
        unanswered.remove(at: at).answer(.failure(RemoteError(code: RemoteError.refused, message: words)))
    }

    /// Lets time pass, and does whatever was put off until later.
    func pass(_ seconds: TimeInterval) {
        time = time.addingTimeInterval(seconds)
        let due = later
        later = []
        for run in due { run() }
    }

    var putOff: Int { later.count }
}

private let lampsMethod = method("lighting.lamps", summary: "Lists the gas lamps.", takes: ["limit": ["type": "integer", "minimum": 1, "maximum": 256]])
private let valveMethod = method(
    "lighting.lamp.set", access: "write", summary: "Turns one lamp's valve.",
    takes: ["id": ["type": "string", "description": "The lamp's id from lighting.lamps."], "valve": ["type": "number", "minimum": 0, "maximum": 1]], required: ["id", "valve"])

@MainActor @Test func theGameIsAskedWhatItListsOneMethodAtATime() throws {
    let wire = Wire()
    defer { wire.clean() }
    let model = try wire.model([
        method(WorldShapes.optics), method("engine.status"), method("frame.capture", summary: "Saves the next drawn frame as a PNG and returns its path."),
        method("physics.bodies"), valveMethod, lampsMethod, method("rpc.describe"),
    ])
    // Nothing is asked until a tool is taken in hand and the overlay starts to keep the model current.
    #expect(wire.asked.isEmpty && !model.busy)
    model.use(.select)
    model.begin()
    model.beat()
    #expect(model.busy && model.looking && wire.asked.map { $0.method } == [WorldShapes.optics, "engine.status"])
    try wire.answer("engine.status", ["ticks": 4, "place": "Bell Street"])
    #expect(wire.asked.map { $0.method } == [WorldShapes.optics, "engine.status", "physics.bodies"] && model.lists.isEmpty)
    // It is asked with nothing, as anybody might ask it. An empty list says nothing yet.
    #expect(wire.calls(to: "physics.bodies").last?.objectValue?.isEmpty == true)
    try wire.answer("physics.bodies", ["total": 0, "bodies": []])
    #expect(model.lists.isEmpty && model.looking)
    try wire.answer("lighting.lamps", ["total": 1, "lamps": [["id": "7:1", "positionCm": [100, 200, 300], "valve": 0.5]]])
    #expect(model.lists.map(\.id) == ["lighting.lamps#lamps"] && model.lists.first?.title == "Lamps" && !model.looking)
    #expect(model.actions.map(\.id) == ["lighting.lamp.set"] && model.actions.first?.kind == .dial("valve") && model.tools.isEmpty)
    // The method that saves a picture, and the connection's own, are never asked.
    #expect(wire.asked.map { $0.method } == [WorldShapes.optics, "engine.status", "physics.bodies", "lighting.lamps"])
    // Five seconds on it is asked again, and by then the player has walked to where the bodies are.
    for _ in 0..<49 { model.beat() }
    #expect(wire.calls(to: "physics.bodies").count == 2 && wire.calls(to: "lighting.lamps").count == 1 && wire.calls(to: "engine.status").count == 1)
    try wire.answer("physics.bodies", ["total": 1, "bodies": [["id": 12, "positionCm": [1, 2, 3]]]])
    // It goes after the one already shown, though the game publishes it first: no button moves under the pointer.
    #expect(model.lists.map(\.title) == ["Lamps", "Bodies"])
    model.end()
    model.use(.play)
    #expect(!model.busy)
}

@MainActor @Test func aDialSendsItsLastValueAndNeverTwoCallsAtOnce() throws {
    let wire = Wire()
    defer { wire.clean() }
    let rig = Rig()
    let model = try wire.model([method(WorldShapes.optics), lampsMethod, valveMethod])
    func lamps(valve: Double) -> JSON {
        ["editable": true, "lamps": [["id": "7:1", "positionCm": place(rig.eye + rig.forward * 700), "adjustable": true, "valve": .number(valve)]]]
    }
    model.measured(CGSize(width: 1280, height: 720))
    model.use(.select)
    model.begin()
    model.beat()
    try wire.answer(WorldShapes.optics, rig.optics())
    try wire.answer("lighting.lamps", lamps(valve: 0.25))
    #expect(model.sighted != nil && model.blind == nil)

    // Its layer is switched on, and it is asked for as many lamps as it allows.
    let list = try #require(model.lists.first)
    model.toggle(list)
    #expect(wire.calls(to: "lighting.lamps").last?["limit"].intValue == 256)
    try wire.answer("lighting.lamps", lamps(valve: 0.25))
    #expect(model.things[list.id]?.map(\.key) == ["7:1"])

    // The lamp is straight ahead, so its marker is in the middle of the picture. Pointing finds it without asking the game.
    let middle = SIMD2<Double>(960, 540)
    model.aim(at: middle + SIMD2(4, 3), reach: 9)
    #expect(model.hover?.thing?.key == "7:1")
    model.press(at: middle + SIMD2(4, 3), reach: 9)
    model.release(at: middle + SIMD2(4, 3), strayed: 0)
    let lamp = try #require(model.selectedThing)
    let dial = try #require(model.actions(on: lamp).first)
    #expect(model.selection?.thing == lamp.id && model.anchor == lamp.at && model.lock(on: lamp, entity: model.selectedEntity) == nil)
    #expect(model.value(of: dial, for: lamp) == 0.25 && model.words(for: .thing(lamp)).name == "7:1" && model.words(for: .thing(lamp)).kind == "Lamps")

    // Three values in quick succession: the first goes at once, and the others wait for its answer.
    model.turn(dial, of: lamp, to: 0.5)
    model.turn(dial, of: lamp, to: 0.625)
    model.turn(dial, of: lamp, to: 0.75)
    #expect(wire.calls(to: "lighting.lamp.set").map { $0["valve"].doubleValue } == [0.5] && wire.calls(to: "lighting.lamp.set").first?["id"].stringValue == "7:1")
    #expect(model.value(of: dial, for: lamp) == 0.75)
    // The answer is back within the pace, so the last value waits out the rest of it. The one between is never sent.
    try wire.answer("lighting.lamp.set", ["id": "7:1", "valve": 0.5])
    #expect(wire.calls(to: "lighting.lamp.set").count == 1 && wire.putOff == 1 && model.value(of: dial, for: lamp) == 0.75)
    wire.pass(0.1)
    #expect(wire.calls(to: "lighting.lamp.set").map { $0["valve"].doubleValue } == [0.5, 0.75])
    try wire.answer("lighting.lamp.set", ["id": "7:1", "valve": 0.75])

    // A list that was asked before the game took the value still says the old one, and is not believed.
    try wire.answer("lighting.lamps", lamps(valve: 0.25))
    #expect(model.value(of: dial, for: lamp) == 0.75 && !model.dialed.isEmpty)
    // One asked afterwards is.
    for _ in 0..<5 { model.beat() }
    try wire.answer("lighting.lamps", lamps(valve: 0.75))
    let turned = try #require(model.selectedThing)
    #expect(model.dialed.isEmpty && model.value(of: dial, for: turned) == 0.75)

    // What the game refuses is said in its own words, and the dial stands where the game has it.
    wire.pass(1)
    model.turn(dial, of: turned, to: 1)
    #expect(model.value(of: dial, for: turned) == 1)
    try wire.refuse("lighting.lamp.set", "A recording is running.")
    #expect(model.refusal == "A recording is running." && model.value(of: dial, for: turned) == 0.75)

    // A value refused on the way does not take the newest with it: that one is still sent.
    wire.pass(1)
    model.turn(dial, of: turned, to: 0.125)
    model.turn(dial, of: turned, to: 0.375)
    try wire.refuse("lighting.lamp.set", "Too much is queued.")
    #expect(model.value(of: dial, for: turned) == 0.375)
    wire.pass(1)
    #expect(wire.calls(to: "lighting.lamp.set").last?["valve"].doubleValue == 0.375 && wire.calls(to: "lighting.lamp.set").count == 5)
    try wire.answer("lighting.lamp.set", ["id": "7:1", "valve": 0.375])
    #expect(model.refusal == nil && model.value(of: dial, for: turned) == 0.375)

    // A session that may not change its lamps has them only read.
    for _ in 0..<5 { model.beat() }
    try wire.answer("lighting.lamps", ["editable": false, "lamps": [["id": "7:1", "positionCm": place(rig.eye + rig.forward * 700), "valve": 0.375]]])
    let shut = try #require(model.selectedThing)
    #expect(model.dialed.isEmpty && model.lock(on: shut, entity: nil) != nil)
    model.turn(dial, of: shut, to: 0)
    #expect(wire.calls(to: "lighting.lamp.set").count == 5 && model.value(of: dial, for: shut) == 0.375)

    // Put away with a value still on its way, the dial leaves nothing behind that a later one would show.
    for _ in 0..<5 { model.beat() }
    try wire.answer("lighting.lamps", lamps(valve: 0.375))
    let open = try #require(model.selectedThing)
    model.turn(dial, of: open, to: 0.5)
    model.use(.play)
    #expect(model.selection == nil && model.hover == nil && model.tool == .play && wire.calls(to: "lighting.lamp.set").last?["valve"].doubleValue == 0.5)
    try wire.answer("lighting.lamp.set", ["id": "7:1", "valve": 0.5])
    #expect(model.dialed.isEmpty)
    // Nothing that was live outlasts those who look at it.
    model.end()
    #expect(model.things.isEmpty && model.camera == nil)
}

@MainActor @Test func aThingMarkedInOneListIsWorkedThroughTheListThatActsOnIt() throws {
    let wire = Wire()
    defer { wire.clean() }
    let rig = Rig()
    let there = place(rig.eye + rig.forward * 700)
    let model = try wire.model([method(WorldShapes.optics), method("lighting.get"), lampsMethod, valveMethod])
    model.measured(CGSize(width: 1280, height: 720))
    model.use(.select)
    model.begin()
    model.beat()
    try wire.answer(WorldShapes.optics, rig.optics())
    // The lamps that light the player are a list of their own, which says nothing of their valves.
    let lit: JSON = ["mode": "hybrid", "lamps": [["id": "7:1", "positionCm": there, "weight": 0.8]]]
    try wire.answer("lighting.get", lit)
    try wire.answer("lighting.lamps", ["total": 1034, "lamps": [["id": "7:1", "positionCm": there, "valve": 0.25]]])
    #expect(model.lists.map(\.title) == ["Lighting lamps", "Lamps"])
    model.toggle(try #require(model.lists.first))
    try wire.answer("lighting.get", lit)
    model.press(at: SIMD2(960, 540), reach: 9)
    model.release(at: SIMD2(960, 540), strayed: 0)
    let marked = try #require(model.selectedThing)
    #expect(marked.list == "lighting.get#lamps" && model.actions(on: marked).isEmpty)
    // Selected, it is looked for in the list that its valve is set by, and found there.
    try wire.answer("lighting.lamps", ["total": 1034, "lamps": [["id": "7:1", "positionCm": there, "valve": 0.25]]])
    let lamp = try #require(model.selectedThing)
    #expect(lamp.list == "lighting.lamps#lamps" && model.actions(on: lamp).map(\.id) == ["lighting.lamp.set"])
    #expect(model.counts["lighting.lamps#lamps"] == WorldCount(marked: 1, total: 1034) && model.counts["lighting.get#lamps"] == WorldCount(marked: 1, total: nil))
    model.end()
    model.use(.play)
}

@MainActor @Test func aClickAsksWhatIsThereAndADragPushesIt() throws {
    let wire = Wire()
    defer { wire.clean() }
    let rig = Rig()
    func axis(_ name: String) -> JSON { ["type": "number", "minimum": -600, "maximum": 600, "description": .string("Newton-seconds along world \(name).")] }
    let push = method(
        "physics.push", access: "write", summary: "Strikes one free body.",
        takes: ["id": ["type": "string", "description": "The body's id from physics.bodies."], "impulseX": axis("X"), "impulseY": axis("Y"), "impulseZ": axis("Z")],
        required: ["id", "impulseX", "impulseY", "impulseZ"])
    let model = try wire.model([method(WorldShapes.optics), method("physics.bodies"), pick, push])
    let crate = rig.eye + rig.forward * 700
    let bodies: JSON = ["total": 1, "bodies": [["id": 12, "positionCm": place(crate), "massKg": 8]]]
    model.measured(CGSize(width: 1280, height: 720))
    model.use(.select)
    model.begin()
    model.beat()
    try wire.answer(WorldShapes.optics, rig.optics())
    try wire.answer("physics.bodies", bodies)
    let list = try #require(model.lists.first)
    #expect(model.picker?.name == "physics.pick" && model.tools.map(\.id) == ["physics.push"] && model.tools.first?.lists == [list.id])

    // Pointing casts one ray from where the camera stands through the pixel, as far as the method allows.
    let middle = SIMD2<Double>(960, 540)
    model.aim(at: middle, reach: 9)
    model.aim(at: middle, reach: 9)
    let cast = try #require(wire.calls(to: "physics.pick").first)
    let from = SIMD3(cast["fromX"].doubleValue ?? 0, cast["fromY"].doubleValue ?? 0, cast["fromZ"].doubleValue ?? 0)
    let to = SIMD3(cast["toX"].doubleValue ?? 0, cast["toY"].doubleValue ?? 0, cast["toZ"].doubleValue ?? 0)
    #expect(wire.calls(to: "physics.pick").count == 1 && simd_distance(from, rig.eye) < 1e-6 && simd_distance(simd_normalize(to - from), rig.forward) < 1e-9)
    #expect(simd_distance(from, to) > 100_000 && abs(to.x) < 2_000_000 && abs(to.y) < 2_000_000 && abs(to.z) < 2_000_000)
    // The pointer moves on before the answer is back: the next ray waits for it, and then for its turn.
    model.aim(at: middle + SIMD2(1, 0), reach: 9)
    #expect(wire.calls(to: "physics.pick").count == 1)
    let met: JSON = ["hit": true, "kind": "body", "id": "12", "entity": "40:1", "name": "Crate", "material": "Wood", "pointCm": place(crate - rig.forward * 20), "normal": [0, 0, 1], "distanceCm": 680]
    try wire.answer("physics.pick", met)
    #expect(model.hover?.hit?.name == "Crate" && wire.calls(to: "physics.pick").count == 1 && wire.putOff == 1)
    wire.pass(0.2)
    #expect(wire.calls(to: "physics.pick").count == 2)
    try wire.answer("physics.pick", met)
    let named = try #require(model.hover.map { model.words(for: $0) })
    #expect(named.name == "Crate" && named.kind == "Body" && named.material == "Wood")

    // A click where the game has just said what is there selects it without asking again. Which thing of a
    // list it is comes from reading the lists of the system that cast the ray, once.
    model.press(at: middle + SIMD2(1, 0), reach: 9)
    model.release(at: middle + SIMD2(1, 0), strayed: 1)
    #expect(wire.calls(to: "physics.pick").count == 2 && model.selection?.hit?.entity == "40:1" && model.selectedThing == nil)
    try wire.answer("physics.bodies", bodies)
    #expect(model.selectedThing?.key == "12" && model.selection?.list == list.id && model.selectedEntity == "40:1")
    // It belongs to an entity, and the game has not listed its player, so it cannot be told from her.
    #expect(model.lock(on: model.selectedThing, entity: model.selectedEntity) != nil)
    // The place that was clicked goes along with the body.
    let clicked = crate - rig.forward * 20, lift = SIMD3<Double>(0, 0, 50)
    #expect(simd_distance(model.anchor ?? .zero, clicked) < 1e-6)
    for _ in 0..<5 { model.beat() }
    try wire.answer("physics.bodies", ["total": 1, "bodies": [["id": 12, "positionCm": place(crate + lift), "massKg": 8]]])
    #expect(simd_distance(model.anchor ?? .zero, clicked + lift) < 1e-6)
    // Out of its list's reach it is still what was clicked, where it last was, and a thing of no list.
    for _ in 0..<5 { model.beat() }
    try wire.answer("physics.bodies", ["total": 0, "bodies": []])
    #expect(model.selection?.hit?.name == "Crate" && model.selectedThing == nil && simd_distance(model.anchor ?? .zero, clicked + lift) < 1e-6)

    // What was found a while ago may have walked away since, so a click there asks again.
    wire.pass(1)
    model.press(at: middle + SIMD2(1, 0), reach: 9)
    model.release(at: middle + SIMD2(1, 0), strayed: 0)
    #expect(wire.calls(to: "physics.pick").count == 3)
    try wire.answer("physics.pick", met)

    // A click on nothing clears the selection.
    wire.pass(1)
    model.aim(at: SIMD2(300, 200), reach: 9)
    model.press(at: SIMD2(300, 200), reach: 9)
    model.release(at: SIMD2(300, 200), strayed: 0)
    #expect(model.selection != nil)
    try wire.answer("physics.pick", ["hit": false])
    #expect(model.selection == nil && model.hover == nil)

    // With the push in hand and the bodies marked, a press on one takes hold of it and a drag pulls.
    model.toggle(list)
    model.use(.act("physics.push"))
    try wire.answer("physics.bodies", bodies)
    model.aim(at: middle, reach: 9)
    let marked = try #require(model.hover)
    #expect(marked.thing?.key == "12" && model.handle(for: marked)?.id == "physics.push")
    model.press(at: middle, reach: 9)
    #expect(model.pull != nil && model.pull?.vector == nil)
    model.drag(to: middle + SIMD2(108, 0), strayed: 72, upright: false)
    let pull = try #require(model.pull), tenth = WorldShapes.strength(0.1, of: 600)
    #expect(abs(pull.length - tenth) < 1e-9 && simd_distance(pull.vector ?? .zero, rig.right * tenth) < 1e-6 && pull.action.unit == "N·s")
    #expect(wire.calls(to: "physics.push").isEmpty)
    model.release(at: middle + SIMD2(108, 0), strayed: 72)
    // Once, on letting go, with the id as the list wrote it.
    let sent = try #require(wire.calls(to: "physics.push").first)
    let impulse = SIMD3(sent["impulseX"].doubleValue ?? 0, sent["impulseY"].doubleValue ?? 0, sent["impulseZ"].doubleValue ?? 0)
    #expect(wire.calls(to: "physics.push").count == 1 && sent["id"] == .int(12) && simd_distance(impulse, rig.right * tenth) < 1e-6)
    #expect(model.pull == nil && model.selectedThing?.key == "12")
    try wire.refuse("physics.push", "That push would leave the body faster than 50 metres per second.")
    #expect(model.refusal == "That push would leave the body faster than 50 metres per second.")

    model.end()
    model.use(.play)
}

/// A model with a crate seven metres ahead that can be put elsewhere, and Select in hand.
@MainActor private func yard(_ wire: Wire, _ rig: Rig, most: Double = 2_000_000) throws -> (model: WorldModel, crate: SIMD3<Double>) {
    let high: JSON = ["type": "number", "minimum": -2_000_000, "maximum": .number(most)]
    let move = method(
        "physics.body.place", access: "write", takes: ["id": ["type": "string", "description": "The body's id from physics.bodies."], "x": anyNumber, "y": anyNumber, "z": high],
        required: ["id", "x", "y", "z"])
    let model = try wire.model([method(WorldShapes.optics), method("physics.bodies"), pick, move])
    let crate = rig.eye + rig.forward * 700
    let bodies: JSON = ["bodies": [["id": 12, "positionCm": place(crate), "halfCm": [40, 40, 25]]]]
    model.measured(CGSize(width: 1280, height: 720))
    model.use(.select)
    model.begin()
    model.beat()
    try wire.answer(WorldShapes.optics, rig.optics())
    try wire.answer("physics.bodies", bodies)
    // With Select in hand what can be dragged is kept up to date, whether or not it is marked.
    for _ in 0..<5 { model.beat() }
    try wire.answer("physics.bodies", bodies)
    return (model, crate)
}

/// What a ray meets on the crate, on the street and on a ledge.
private func onCrate(_ at: SIMD3<Double>) -> JSON { ["hit": true, "kind": "body", "id": "12", "pointCm": place(at), "normal": [0, 0, 1]] }
private func onStone(_ at: SIMD3<Double>, _ normal: JSON = [0, 0, 1]) -> JSON { ["hit": true, "kind": "static", "id": "7", "pointCm": place(at), "normal": normal] }

@MainActor @Test func aThingIsDraggedOntoWhatIsUnderThePointer() throws {
    let wire = Wire()
    defer { wire.clean() }
    let rig = Rig()
    let (model, crate) = try yard(wire, rig)
    let middle = SIMD2<Double>(960, 540)
    #expect(model.tools.map(\.id) == ["physics.body.place"] && model.tools.first?.title == "Place")
    model.press(at: middle, reach: 9)
    try wire.answer("physics.pick", onCrate(crate - rig.forward * 40))
    let held = try #require(model.hover)
    #expect(model.handle(for: held)?.id == "physics.body.place")
    // A hand that shakes moves nothing, and asks nothing.
    wire.pass(1)
    model.drag(to: middle + SIMD2(1, 1), strayed: 1, upright: false)
    #expect(model.move == nil && wire.calls(to: "physics.pick").count == 1)
    // Dragged away, it would go onto the street under the pointer, and stand on it.
    model.drag(to: middle + SIMD2(240, 120), strayed: 180, upright: false)
    let kerb = SIMD3<Double>(812_700, -402_950, 0)
    try wire.answer("physics.pick", onStone(kerb))
    let move = try #require(model.move)
    #expect(move.to == kerb + SIMD3(0, 0, 25) && move.from == crate && !move.upright)
    // The pointer resting there asks no more, and nothing is sent while the button is down.
    wire.pass(1)
    model.drag(to: middle + SIMD2(240, 120), strayed: 180, upright: false)
    #expect(wire.calls(to: "physics.pick").count == 2 && wire.calls(to: "physics.body.place").isEmpty)
    // Let go over a ledge that no ray has been cast to yet, it waits for that answer and goes onto the ledge.
    model.drag(to: middle + SIMD2(300, -60), strayed: 205, upright: false)
    model.release(at: middle + SIMD2(330, -90), strayed: 230)
    let ledge = SIMD3<Double>(812_720, -402_900, 140)
    try wire.answer("physics.pick", onStone(SIMD3(812_710, -402_910, 60)))
    #expect(wire.calls(to: "physics.body.place").isEmpty)
    wire.pass(1)
    try wire.answer("physics.pick", onStone(ledge))
    let sent = try #require(wire.calls(to: "physics.body.place").first)
    #expect(sent["id"] == .int(12) && sent["x"].doubleValue == ledge.x && sent["y"].doubleValue == ledge.y && sent["z"].doubleValue == ledge.z + 25)
    #expect(model.move == nil && model.selectedThing?.key == "12" && model.back == nil)

    // Once the game has put it there its list says where it is, and it can be put back, once.
    try wire.answer("physics.body.place", ["id": 12])
    #expect(model.back?.place == crate)
    for _ in 0..<5 { model.beat() }
    try wire.answer("physics.bodies", ["bodies": [["id": 12, "positionCm": place(ledge + SIMD3(0, 0, 25)), "halfCm": [40, 40, 25]]]])
    #expect(model.selectedThing?.at == ledge + SIMD3(0, 0, 25))
    model.stepBack()
    let back = try #require(wire.calls(to: "physics.body.place").last)
    #expect(wire.calls(to: "physics.body.place").count == 2 && [back["x"], back["y"], back["z"]].map(\.doubleValue) == [crate.x, crate.y, crate.z])
    try wire.answer("physics.body.place", ["id": 12])
    #expect(model.back == nil)
    model.stepBack()
    #expect(wire.calls(to: "physics.body.place").count == 2)
    model.end()
    model.use(.play)
}

@MainActor @Test func aThingSlidesWhileThePointerIsStillOnItAndIsLeftWhereItCannotGo() throws {
    let wire = Wire()
    defer { wire.clean() }
    let rig = Rig()
    let (model, crate) = try yard(wire, rig)
    let middle = SIMD2<Double>(960, 540), face = crate - rig.forward * 40
    /// Where the sight through a pixel meets the level the crate was taken hold of at, worked out from the rig alone.
    func level(_ pixel: SIMD2<Double>) -> SIMD3<Double> {
        let way = rig.forward * rig.focal + rig.right * (pixel.x - 960) + rig.up * (540 - pixel.y)
        return rig.eye + way * ((face.z - rig.eye.z) / way.z)
    }
    model.press(at: middle, reach: 9)
    try wire.answer("physics.pick", onCrate(face))
    wire.pass(1)
    let near = middle + SIMD2(30, 12)
    model.drag(to: near, strayed: 21, upright: false)
    // The ray meets the crate itself, so it goes along its own level, as far as the pointer has gone.
    try wire.answer("physics.pick", onCrate(face + rig.right * 18))
    let slid = try #require(model.move?.to), gone = level(near) - level(middle)
    #expect(abs(slid.z - crate.z) < 1e-9 && simd_distance(slid, crate + SIMD3(gone.x, gone.y, 0)) < 1e-6 && simd_length(gone) > 10)
    // Nor is it put on somebody: nobody's player has been listed here, so no entity can be told from her.
    wire.pass(1)
    model.drag(to: middle + SIMD2(60, 12), strayed: 40, upright: false)
    try wire.answer("physics.pick", ["hit": true, "kind": "driven", "id": "3", "entity": "1:1", "pointCm": place(crate + rig.forward * 90), "normal": [0, 0, 1]])
    #expect(model.move?.to.map { abs($0.z - crate.z) < 1e-9 } == true)
    // Over the sky there is nothing to put it on, and let go there it stays where it is.
    wire.pass(1)
    model.drag(to: middle - SIMD2(0, 500), strayed: 330, upright: false)
    try wire.answer("physics.pick", ["hit": false])
    #expect(model.move != nil && model.move?.to == nil)
    model.release(at: middle - SIMD2(0, 500), strayed: 330)
    #expect(model.move == nil && wire.calls(to: "physics.body.place").isEmpty)
    // Brought back to where it was taken hold of it has gone nowhere, and nothing is sent.
    wire.pass(1)
    model.press(at: middle, reach: 9)
    try wire.answer("physics.pick", onCrate(face))
    wire.pass(1)
    model.drag(to: near, strayed: 21, upright: false)
    try wire.answer("physics.pick", onCrate(face + rig.right * 18))
    wire.pass(1)
    model.drag(to: middle, strayed: 0, upright: false)
    try wire.answer("physics.pick", onCrate(face))
    model.release(at: middle, strayed: 0)
    #expect(wire.calls(to: "physics.body.place").isEmpty && model.move == nil)
    model.end()
    model.use(.play)
}

@MainActor @Test func withOptionAThingGoesUpAndDown() throws {
    let wire = Wire()
    defer { wire.clean() }
    let rig = Rig()
    let camera = try #require(WorldCamera(optics: rig.optics()))
    let (model, crate) = try yard(wire, rig, most: rig.eye.z + 40)
    let middle = SIMD2<Double>(960, 540)
    model.press(at: middle, reach: 9)
    try wire.answer("physics.pick", onCrate(crate - rig.forward * 40))
    let rays = wire.calls(to: "physics.pick").count
    model.drag(to: middle, strayed: 0, upright: true)
    model.drag(to: middle - SIMD2(0, 60), strayed: 40, upright: true)
    // Straight over where it stood, and as high as the pointer shows. No ray is needed for that.
    let up = try #require(model.move?.to)
    #expect(model.move?.upright == true && up.x == crate.x && up.y == crate.y && up.z > crate.z && wire.calls(to: "physics.pick").count == rays)
    let shown = try #require(camera.project(up))
    #expect(simd_distance(shown.pixel, middle - SIMD2(0, 60)) < 1e-6)
    // No higher than the game allows, and what is shown is what is sent.
    model.drag(to: middle - SIMD2(0, 400), strayed: 266, upright: true)
    #expect(model.move?.to?.z == rig.eye.z + 40)
    model.release(at: middle - SIMD2(0, 400), strayed: 266)
    let sent = try #require(wire.calls(to: "physics.body.place").first)
    #expect(sent["z"].doubleValue == rig.eye.z + 40 && sent["x"].doubleValue == crate.x)

    // Taken up from where it has been carried to, it goes up from there.
    wire.pass(1)
    model.press(at: middle, reach: 9)
    try wire.answer("physics.pick", onCrate(crate - rig.forward * 40))
    wire.pass(1)
    let there = middle + SIMD2(200, 80), kerb = SIMD3<Double>(812_700, -402_950, 0)
    model.drag(to: there, strayed: 143, upright: false)
    try wire.answer("physics.pick", onStone(kerb))
    model.drag(to: there, strayed: 143, upright: true)
    #expect(simd_distance(model.move?.to ?? .zero, kerb + SIMD3(0, 0, 25)) < 1e-6)
    model.drag(to: there - SIMD2(0, 50), strayed: 130, upright: true)
    let raised = try #require(model.move?.to)
    #expect(raised.x == kerb.x && raised.y == kerb.y && raised.z > 40)
    model.end()
    model.use(.play)
    #expect(model.move == nil)
}

@MainActor @Test func theGroundIsAskedForOnlyWhileAFieldIsOn() throws {
    let wire = Wire()
    defer { wire.clean() }
    let rig = Rig()
    let model = try wire.model([method(WorldShapes.optics), sampler()])
    model.measured(CGSize(width: 1280, height: 720))
    model.use(.select)
    model.begin()
    model.beat()
    #expect(wire.calls(to: "world.grid").isEmpty)
    try wire.answer(WorldShapes.optics, rig.optics())
    // Once, for a few points, to see what it gives.
    model.beat()
    let first = try #require(wire.calls(to: "world.grid").first)
    #expect(first["columns"].intValue == 2 && first["rows"].intValue == 3 && model.ground.fields.isEmpty)
    try wire.answer("world.grid", street(first))
    #expect(model.ground.fields.map(\.key) == ["floorCm", "airC"] && model.ground.shown == nil)
    wire.pass(5)
    for _ in 0..<30 { model.beat() }
    #expect(wire.calls(to: "world.grid").count == 1)

    // Switched on it is asked for strip by strip, and shown once all of it is there.
    let air = try #require(model.ground.fields.last), floor = try #require(model.ground.fields.first)
    func answerLast() throws {
        let asked = try #require(wire.calls(to: "world.grid").last)
        try wire.answer("world.grid", street(asked))
    }
    model.ground.toggle(air)
    model.beat()
    #expect(wire.calls(to: "world.grid").count == 2 && model.ground.grid == nil)
    for _ in 0..<7 { try answerLast() }
    let grid = try #require(model.ground.grid)
    #expect(wire.calls(to: "world.grid").count == 8 && grid.columns == 40 && grid.rows == 40 && model.ground.field == air)
    // It lies round the place the camera looks at.
    let target = rig.eye + rig.forward * 300
    #expect(abs(grid.low.x + 1000 - target.x) <= 25 && abs(grid.low.y + 1000 - target.y) <= 25)
    // No sooner again than a second later.
    for _ in 0..<5 { model.beat() }
    #expect(wire.calls(to: "world.grid").count == 8)
    wire.pass(1)
    model.beat()
    #expect(wire.calls(to: "world.grid").count == 9)
    // One at a time: the other takes its place, and what was on its way for the first is let go of.
    model.ground.toggle(floor)
    #expect(model.ground.shown == floor.id && model.ground.grid == nil)
    try answerLast()
    #expect(wire.calls(to: "world.grid").count == 9 && model.ground.grid == nil)
    model.beat()
    try wire.refuse("world.grid", "Ask for fewer columns or rows.")
    #expect(model.ground.fault == "Ask for fewer columns or rows." && model.ground.grid == nil)
    // What was read before the picture was lost is not what is there when it comes back.
    model.ground.toggle(air)
    model.beat()
    for _ in 0..<7 { try answerLast() }
    #expect(model.ground.grid != nil && wire.calls(to: "world.grid").count == 17)
    model.measured(CGSize(width: 1280, height: 800))
    model.beat()
    #expect(model.ground.grid == nil && model.ground.shown == air.id && wire.calls(to: "world.grid").count == 17)
    model.measured(CGSize(width: 1280, height: 720))
    model.beat()
    #expect(wire.calls(to: "world.grid").count == 18)
    for _ in 0..<7 { try answerLast() }
    model.ground.toggle(floor)
    // Off it costs nothing, and the tools are put down with nothing left to keep up.
    model.ground.toggle(floor)
    wire.pass(5)
    for _ in 0..<30 { model.beat() }
    #expect(model.ground.shown == nil && model.ground.fault == nil && wire.calls(to: "world.grid").count == 24)
    model.use(.play)
    #expect(!model.busy)
    model.ground.toggle(air)
    #expect(model.busy)
    model.end()
    #expect(model.ground.shown == air.id && model.ground.grid == nil)
}

@MainActor @Test func withoutTheMatrixOrInAWindowOfAnotherShapeTheToolsSaySoAndDoNothing() throws {
    let wire = Wire()
    defer { wire.clean() }
    let rig = Rig()
    let model = try wire.model([method(WorldShapes.optics), pick])
    model.measured(CGSize(width: 1280, height: 720))
    model.use(.select)
    model.begin()
    model.beat()
    // A game built before it sent the matrix.
    try wire.answer(WorldShapes.optics, rig.older())
    #expect(model.blind?.word == "No camera" && model.camera == nil && model.sighted == nil)
    model.aim(at: SIMD2(960, 540), reach: 9)
    model.press(at: SIMD2(960, 540), reach: 9)
    model.release(at: SIMD2(960, 540), strayed: 0)
    #expect(wire.calls(to: "physics.pick").isEmpty && model.hover == nil && model.selection == nil)
    // One that sends it, but has drawn nothing yet.
    model.beat()
    try wire.answer(WorldShapes.optics, rig.undrawn())
    #expect(model.blind?.word == "No frame" && model.sighted == nil)
    // And one that has.
    model.beat()
    try wire.answer(WorldShapes.optics, rig.optics())
    #expect(model.blind == nil && model.sighted != nil)
    // The window is pulled to another shape: the picture no longer lies in it the way the tools take it to.
    model.measured(CGSize(width: 1280, height: 800))
    #expect(model.blind?.word == "Shape differs" && model.camera != nil && model.sighted == nil)
    model.aim(at: SIMD2(960, 540), reach: 9)
    #expect(wire.calls(to: "physics.pick").isEmpty)
    model.measured(CGSize(width: 1280, height: 720))
    #expect(model.blind == nil)
    // One answer that does not come is nothing: the game may only have had too much to do.
    for _ in 0..<2 {
        model.beat()
        try wire.refuse(WorldShapes.optics, "Too much is queued.")
        #expect(model.blind == nil && model.sighted != nil)
    }
    // At the third in a row the camera is let go of, and the game's own words say why.
    model.beat()
    try wire.refuse(WorldShapes.optics, "No solved camera pose")
    #expect(model.blind == WorldBlind(word: "No camera", why: "No solved camera pose") && model.sighted == nil)
    model.end()
    model.use(.play)
}
