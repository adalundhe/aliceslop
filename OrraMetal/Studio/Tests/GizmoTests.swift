import AppKit
import Foundation
import SceneKit
import simd
import SwiftUI
import Testing

@testable import OrraKit
@testable import OrraStudioUI

// Shapes in the world: what a kind's notes say, where each shape stands and is held, and what a hand makes of it. The
// kinds here are made up and written as the helper sends them, so nothing depends on a struct of the engine's.

private let triple = #""type": "array", "items": {"type": "number"}, "minItems": 3, "maxItems": 3"#

/// A lamp that is a spot, a panel, a tube or a ball, with a field for each shape a light has.
private let lamp = """
    {"kind": "made.lamp", "owner": "made", "role": "lamp", "type": "LampDesc", "single": false, "head": [], "sort": "light", "tone": "fourth",
     "shine": {"beam": "outerDeg", "colour": "tintRgb", "strength": "level"},
     "rules": {"type": "object", "properties": {
       "shape": {"type": "string", "enum": ["Spot", "Panel", "Tube", "Ball"], "default": "Spot"},
       "standsCm": {\(triple), "default": [0, 0, 200], "x-point": true},
       "way": {\(triple), "default": [0, 0, -1], "x-aim": [{}], "x-unless": {"shape": ["Tube", "Ball"]}},
       "rangeCm": {"type": "number", "default": 300, "x-reach": [{"unit": "cm"}]},
       "softCm": {"type": "number", "default": 50, "x-reach": [{"unit": "cm", "past": "rangeCm"}]},
       "innerDeg": {"type": "number", "default": 20, "minimum": 0.5, "maximum": 89, "x-when": {"shape": ["Spot"]},
                    "x-cone": [{"unit": "deg", "about": "way", "outer": "outerDeg"}]},
       "outerDeg": {"type": "number", "default": 40, "minimum": 1, "maximum": 89.5, "x-when": {"shape": ["Spot"]}, "x-recorded": "openDeg",
                    "x-cone": [{"unit": "deg", "about": "way", "inner": "innerDeg"}]},
       "wideM": {"type": "number", "default": 1, "minimum": 0.01, "x-when": {"shape": ["Panel"]},
                 "x-size": [{"unit": "m", "side": "across", "beside": "highCm", "across": "acrossDir", "up": "upDir"}]},
       "highCm": {"type": "number", "default": 50, "x-when": {"shape": ["Panel"]},
                  "x-size": [{"unit": "cm", "side": "up", "beside": "wideM", "across": "acrossDir", "up": "upDir"}]},
       "endCm": {\(triple), "default": [100, 0, 200], "x-when": {"shape": ["Tube"]}, "x-end": [{"unit": "cm"}]},
       "thickCm": {"type": "number", "default": 4, "x-when": {"shape": ["Tube", "Ball"]},
                   "x-reach": [{"unit": "cm", "when": {"shape": ["Ball"]}}, {"unit": "cm", "about": "endCm", "when": {"shape": ["Tube"]}}]},
       "slice": {"type": "integer", "default": 65535},
       "fieldDeg": {"type": "number", "default": 60, "x-unless": {"slice": ["65535"]}, "x-cone": [{"unit": "deg", "about": "way", "whole": true}]}
     }}}
    """

/// A box that is turned and scaled, with heights about it, somebody who looks over part of a circle, and a list whose
/// entries have shapes of their own.
private let post = """
    {"kind": "made.post", "owner": "made", "role": "post", "type": "PostDesc", "single": false, "head": [],
     "rules": {"type": "object", "properties": {
       "atCm": {\(triple), "default": [0, 0, 0], "x-point": true},
       "halvesCm": {\(triple), "default": [100, 50, 25], "x-size": [{"unit": "cm", "about": "turn", "by": "scale"}]},
       "turn": {"type": "array", "items": {"type": "number"}, "minItems": 4, "maxItems": 4, "default": [0, 0, 0, 1], "x-turn": true},
       "scale": {\(triple), "default": [1, 1, 1]},
       "floorCm": {"type": "number", "default": 120, "x-level": [{"unit": "cm"}]},
       "deepM": {"type": "number", "default": 0.5, "x-level": [{"unit": "m", "from": "atCm", "down": true}]},
       "follows": {"type": "string", "default": "", "x-ref": ["*"]},
       "overCm": {"type": "number", "default": 150, "x-level": [{"unit": "cm", "from": "follows"}]},
       "yawRad": {"type": "number", "default": 0, "x-aim": [{"unit": "rad"}]},
       "overlooksDeg": {"type": "number", "default": 60, "x-cone": [{"unit": "deg", "about": "yawRad", "whole": true}]},
       "stops": {"type": "array", "maxItems": 8, "items": {"type": "object", "properties": {
         "posCm": {\(triple), "default": [0, 0, 0], "x-point": true},
         "lookCm": {\(triple), "default": [100, 0, 0], "x-point": true, "x-aim": [{"unit": "cm"}]},
         "nearCm": {"type": "number", "default": 35, "x-reach": [{"unit": "cm"}]},
         "room": {"type": "object", "properties": {
           "centreCm": {\(triple), "default": [0, 0, 0], "x-point": true},
           "radiusCm": {"type": "number", "default": 80, "x-reach": [{"unit": "cm", "from": "room.centreCm"}]}}}
       }}}
     }}}
    """

private func kind(_ text: String) throws -> StageKind { try #require(StageKind(try JSON.parse(text))) }

private func stands(_ kind: StageKind, _ values: JSON = [:], _ performance: JSON? = nil, frame: Int = 0, others: [String: SIMD3<Double>] = [:]) throws -> StageStance {
    let performed = try performance.map { things in
        try #require(StagePerformance(["frames": 2, "seconds": 1, "rate": 1, "events": [], "faults": [], "things": ["it": ["values": things]]]))
    }
    return StageStance(item: StageItem(id: "it", kind: kind.kind, name: "", values: values), kind: kind, performance: performed, frame: frame) { others[$0] }
}

private func grip(_ stance: StageStance, _ path: String) throws -> StageGrip { try #require(stance.grips.first { $0.steps.path == "/" + path }) }

private func near(_ a: SIMD3<Double>, _ b: SIMD3<Double>, _ slack: Double = 1e-6) -> Bool { simd_distance(a, b) < slack }

// MARK: What the notes say

@Test func aNoteSaysWhichShapeAFieldIs() throws {
    let lamp = try kind(lamp), post = try kind(post)
    func shapes(_ kind: StageKind, _ name: String) -> [StageShape] { kind.field(name)?.shapes ?? [] }
    #expect(shapes(lamp, "rangeCm").map(\.form) == [.reach] && shapes(lamp, "rangeCm").first?.unit == .centimetres && shapes(lamp, "rangeCm").first?.from == "")
    #expect(shapes(lamp, "softCm").first?.past == "rangeCm")
    #expect(shapes(lamp, "outerDeg").map(\.form) == [.cone(whole: false)] && shapes(lamp, "outerDeg").first?.about == "way" && shapes(lamp, "outerDeg").first?.inner == "innerDeg")
    #expect(shapes(lamp, "fieldDeg").map(\.form) == [.cone(whole: true)])
    #expect(shapes(lamp, "wideM").map(\.form) == [.side(up: false)] && shapes(lamp, "highCm").map(\.form) == [.side(up: true)] && shapes(lamp, "wideM").first?.unit == .metres)
    #expect(shapes(lamp, "way").map(\.form) == [.aim] && shapes(lamp, "way").first?.unit == nil && shapes(lamp, "endCm").map(\.form) == [.end])
    // One field may be laid two ways, each for a choice of its own.
    #expect(shapes(lamp, "thickCm").map(\.about) == ["", "endCm"])
    #expect(shapes(post, "halvesCm").map(\.form) == [.halves] && shapes(post, "halvesCm").first?.by == "scale")
    #expect(shapes(post, "floorCm").map(\.form) == [.level(down: false)] && shapes(post, "deepM").map(\.form) == [.level(down: true)] && shapes(post, "deepM").first?.from == "atCm")
    // What says nothing is no shape.
    #expect(shapes(lamp, "shape").isEmpty && shapes(lamp, "standsCm").isEmpty && lamp.fault.isEmpty && post.fault.isEmpty)
}

@Test func aKindWhoseNoteNamesNoFieldIsFaulty() throws {
    let lost = try kind(lamp.replacingOccurrences(of: #""past": "rangeCm""#, with: #""past": "reachCm""#))
    #expect(lost.fault == "LampDesc has no reachCm any more")
    // The one shape is not drawn. The rest of the thing is as it was, and the catalogue says what is wrong.
    let shown = try stands(lost).grips.map(\.key)
    #expect(!shown.contains("softCm") && shown.contains("rangeCm"))
    let entry = try JSON.parse(post.replacingOccurrences(of: #""from": "room.centreCm""#, with: #""from": "room.middleCm""#))
    #expect(StageCatalog(["kinds": [entry]]).faults == ["PostDesc has no room.middleCm any more"])
    // What the helper found wrong itself is said in the helper's words.
    let told = try kind(lamp.replacingOccurrences(of: #""sort": "light""#, with: #""fault": "LampDesc has no beam any more""#))
    #expect(told.fault == "LampDesc has no beam any more")
}

@Test func aShapeThatMeansNothingNowIsNotThere() throws {
    let lamp = try kind(lamp)
    func shown(_ shape: String) throws -> Set<String> { Set(try stands(lamp, ["shape": .string(shape)], ["acrossDir.x": 1, "acrossDir.y": 0, "acrossDir.z": 0, "upDir.x": 0, "upDir.y": 1, "upDir.z": 0]).grips.map(\.key)) }
    #expect(try shown("Spot") == ["way", "rangeCm", "softCm", "innerDeg", "outerDeg"])
    #expect(try shown("Panel") == ["way", "rangeCm", "softCm", "wideM", "highCm"])
    #expect(try shown("Tube") == ["rangeCm", "softCm", "endCm", "thickCm"])
    #expect(try shown("Ball") == ["rangeCm", "softCm", "thickCm"])
    // A condition may be on a number: the spread of a slide means something once there is a slide.
    #expect(lamp.field("fieldDeg")?.applies { StageItem(id: "", kind: "", name: "").value($0, in: lamp) } == false)
    #expect(try stands(lamp, ["slice": 3]).grips.contains { $0.key == "fieldDeg" })
}

// MARK: Where each is held, and what a hand makes of it

@Test func aRingIsHeldAnywhereAndGivesItsDistance() throws {
    let stance = try stands(try kind(lamp))
    let range = try grip(stance, "rangeCm"), soft = try grip(stance, "softCm")
    #expect(range.form == .ring(middle: SIMD3(0, 0, 200), facing: SIMD3(0, 0, 1), past: 0))
    let ring = try #require(range.handles(arm: 100).first).line
    #expect(ring.count == 65 && ring.allSatisfy { abs(simd_distance($0, SIMD3(0, 0, 200)) - 300) < 1e-6 && abs($0.z - 200) < 1e-9 })
    #expect(range.value(at: SIMD3(400, 0, 200)) == [400] && range.value(at: SIMD3(0, -123.4, 200)) == [123])
    #expect(range.lines(arm: 100).map(\.broken) == [false])
    // The soft edge goes on from the range, and can be drawn in to nothing and no further.
    #expect(soft.handles(arm: 100).first.map { abs(simd_distance($0.dot, SIMD3(0, 0, 200)) - 350) < 1e-6 } == true)
    #expect(soft.value(at: SIMD3(0, 420, 200)) == [120] && soft.value(at: SIMD3(10, 0, 200)) == [0])
}

@Test func aShapeOfNoSizeCanStillBeTaken() throws {
    // A range of nothing is how a light says it has no bound. A small broken ring stands for it, to be pulled out.
    let range = try grip(try stands(try kind(lamp), ["rangeCm": 0]), "rangeCm")
    let drawn = try #require(range.lines(arm: 100).first)
    #expect(drawn.broken && abs(simd_distance(drawn.points[0], SIMD3(0, 0, 200)) - 16) < 1e-6)
    #expect(range.value(at: SIMD3(0, 250, 200)) == [250])
    // A soft edge of nothing stands outside the ring it goes on from, and not on it, or neither could be held.
    let soft = try grip(try stands(try kind(lamp), ["softCm": 0]), "softCm"), outside = try #require(soft.lines(arm: 100).first)
    #expect(outside.broken && abs(simd_distance(outside.points[0], SIMD3(0, 0, 200)) - 316) < 1e-6)
    // One that is only looked at is as small as it is.
    let disk = try #require(try stands(try kind(lamp), ["shape": "Tube", "thickCm": 5]).look.first { $0.key == "thickCm" }?.lines(arm: 100, toSize: true).first)
    #expect(!disk.broken && abs(simd_distance(disk.points[0], SIMD3(0, 0, 200)) - 5) < 1e-6)
}

@Test func aHandleAtRestSaysWhatTheThingAlreadyHas() throws {
    // However small a shape is, and so however far outside its own edge it is held, touching it changes nothing.
    let lamp = try kind(lamp), post = try kind(post), panel: JSON = ["acrossDir.x": 1, "acrossDir.y": 0, "acrossDir.z": 0, "upDir.x": 0, "upDir.y": 1, "upDir.z": 0]
    var asked: Set<String> = []
    for size in [0.0, 3, 10, 40, 300] {
        let length = JSON.number(size), angle = JSON.number(min(max(size, 1), 80))
        var all = try stands(post, ["halvesCm": [length, 25, length], "scale": [0.5, 1, 2], "floorCm": length, "overlooksDeg": length, "yawRad": 0.4, "stops": [["nearCm": length]]]).grips
        for shape in ["Spot", "Panel", "Tube", "Ball"] {
            all += try stands(
                lamp, ["shape": .string(shape), "rangeCm": length, "softCm": length, "thickCm": length, "highCm": length, "wideM": .number(max(size, 1) / 100), "innerDeg": 1, "outerDeg": angle, "slice": 0, "fieldDeg": angle],
                panel).grips
        }
        for grip in all {
            for handle in grip.handles(arm: 100) {
                asked.insert(grip.key)
                let said = grip.value(at: handle.dot, part: handle.part, arm: 100)
                #expect(zip(said, grip.value).allSatisfy { abs($0 - $1) < 1e-9 }, "\(grip.key) at \(grip.value) says \(said)")
            }
        }
    }
    #expect(asked == ["rangeCm", "softCm", "thickCm", "wideM", "highCm", "innerDeg", "outerDeg", "fieldDeg", "way", "halvesCm", "floorCm", "deepM", "overlooksDeg", "yawRad", "nearCm", "radiusCm"])
}

@Test func aSmallShapeCatchesUpWithTheHand() throws {
    // Ten centimetres, held at sixteen. Pulled in it is smaller at once, at its middle it is nothing, and drawn out as
    // far again its edge is under the hand.
    let small = try grip(try stands(try kind(lamp), ["rangeCm": 10]), "rangeCm")
    func drawn(to out: Double) -> Double { small.value(at: SIMD3(out, 0, 200), arm: 100)[0] }
    #expect([0, 8, 16, 24, 32, 50].map(drawn) == [0, 5, 10, 21, 32, 50])
    let steps = stride(from: 0.0, through: 60, by: 0.5).map(drawn)
    #expect(zip(steps, steps.dropFirst()).allSatisfy { $0 <= $1 })
}

@Test func aConeOpensToWhereItsRimIsTaken() throws {
    let stance = try stands(try kind(lamp))
    let inner = try grip(stance, "innerDeg"), outer = try grip(stance, "outerDeg")
    // Pointed only down, it is as long as the arm the picture gives it, and its rim lies on the flat there.
    let rim = try #require(outer.handles(arm: 100).first).line, wide = 100 * tan(40 * Double.pi / 180)
    #expect(rim.allSatisfy { abs($0.z - 100) < 1e-6 && abs(hypot($0.x, $0.y) - wide) < 1e-6 })
    #expect(outer.value(at: SIMD3(100, 0, 100)) == [45] && outer.value(at: SIMD3(0, 100 * tan(30 * Double.pi / 180), 100)) == [30])
    // Neither passes the other, and neither passes what the engine takes.
    #expect(outer.value(at: SIMD3(1, 0, 100)) == [20] && inner.value(at: SIMD3(1000, 0, 100)) == [40] && outer.value(at: SIMD3(500, 0, 200)) == [89.5])
    #expect(inner.value(at: SIMD3(0, 0, 100)) == [0.5])
    // Past sixty degrees the rim keeps its length from the lamp, so it stays in sight.
    let open = try grip(try stands(try kind(lamp), ["outerDeg": 80]), "outerDeg")
    #expect(open.handles(arm: 100).first.map { $0.line.allSatisfy { abs(simd_distance($0, SIMD3(0, 0, 200)) - 200) < 1e-6 } } == true)
    // One kept from side to side is half as much from its middle.
    let field = try grip(try stands(try kind(lamp), ["slice": 3]), "fieldDeg")
    #expect(field.value(at: SIMD3(100, 0, 100)) == [90] && field.handles(arm: 100).first.map { abs(hypot($0.dot.x, $0.dot.y) - 100 * tan(30 * Double.pi / 180)) < 1e-6 } == true)
}

@Test func aPanelIsSizedByItsEdges() throws {
    let lamp = try kind(lamp), values: JSON = ["shape": "Panel", "way": [0, 1, 0]]
    let recorded: JSON = ["acrossDir.x": -1, "acrossDir.y": 0, "acrossDir.z": 0, "upDir.x": 0, "upDir.y": 0, "upDir.z": 1]
    let stance = try stands(lamp, values, recorded)
    let wide = try grip(stance, "wideM"), high = try grip(stance, "highCm")
    let edges = wide.handles(arm: 100)
    #expect(edges.count == 2 && near(edges[0].dot, SIMD3(-50, 0, 200)) && near(edges[1].dot, SIMD3(50, 0, 200)))
    #expect(near(edges[0].line[0], SIMD3(-50, 0, 175)) && near(edges[0].line[1], SIMD3(-50, 0, 225)))
    // It grows about its middle, in the field's own unit, and either edge does the same.
    #expect(wide.value(at: SIMD3(-80, 40, 190), part: 0) == [1.6] && wide.value(at: SIMD3(80, 0, 200), part: 1) == [1.6] && wide.value(at: SIMD3(0, 0, 200)) == [0.01])
    #expect(high.value(at: SIMD3(0, 0, 260)) == [120] && high.value(at: SIMD3(0, 0, 200)) == [0])
    // Only the engine knows how it turns a panel, so without its answer there is none to hold.
    #expect(try stands(lamp, values).grips.contains { $0.key == "wideM" } == false)
}

@Test func aVolumeIsSizedByItsFacesAndTurnsWithTheThing() throws {
    // A quarter turn about the upright: its first side runs along the second axis. It is twice as long that way.
    let stance = try stands(try kind(post), ["atCm": [10, 0, 0], "turn": [0, 0, 0.7071067811865476, 0.7071067811865476], "scale": [2, 1, 1]])
    let box = try grip(stance, "halvesCm"), faces = box.handles(arm: 100)
    #expect(faces.count == 6 && near(faces[0].dot, SIMD3(10, 200, 0)) && near(faces[1].dot, SIMD3(10, -200, 0)) && near(faces[2].dot, SIMD3(-40, 0, 0)) && near(faces[4].dot, SIMD3(10, 0, 25)))
    #expect(box.lines(arm: 100).count == 12)
    #expect(box.value(at: SIMD3(10, 300, 0), part: 0) == [150, 50, 25] && box.value(at: SIMD3(10, 0, -60), part: 5) == [100, 50, 60])
    #expect(box.value(at: SIMD3(10, 0, 0), part: 2) == [100, 0, 25])
}

@Test func aLevelIsCountedFromTheGroundOrFromAPlace() throws {
    let stance = try stands(try kind(post), ["atCm": [30, 40, 100], "follows": "guard"], others: ["guard": SIMD3(500, 0, 20)])
    let floor = try grip(stance, "floorCm"), deep = try grip(stance, "deepM"), over = try grip(stance, "overCm")
    #expect(floor.handles(arm: 100).first.map { near($0.dot, SIMD3(30, 40, 120)) } == true && floor.value(at: SIMD3(0, 0, -35)) == [-35])
    // Downwards, in metres, and never above the place it is counted from.
    #expect(deep.handles(arm: 100).first.map { near($0.dot, SIMD3(30, 40, 50)) } == true && deep.value(at: SIMD3(30, 40, 25)) == [0.75] && deep.value(at: SIMD3(30, 40, 160)) == [0])
    // Above somebody else, wherever they are.
    #expect(over.handles(arm: 100).first.map { near($0.dot, SIMD3(500, 0, 170)) } == true && over.value(at: SIMD3(500, 0, 200)) == [180])
    #expect(try stands(try kind(post)).grips.contains { $0.key == "overCm" } == false)
}

@Test func aFacingIsTurnedOnTheLevelAndWhatItOverlooksLiesFlat() throws {
    let stance = try stands(try kind(post), ["yawRad": 1.5707963])
    let yaw = try grip(stance, "yawRad"), over = try grip(stance, "overlooksDeg")
    #expect(yaw.handles(arm: 100).first.map { near($0.dot, SIMD3(0, 100, 0), 1e-4) } == true)
    #expect(yaw.value(at: SIMD3(-70, 0, 0)) == [3.14] && yaw.value(at: SIMD3(50, -50, 0)) == [-0.79])
    let ends = over.handles(arm: 100)
    #expect(ends.count == 2 && near(ends[0].dot, SIMD3(-50, 86.6025403, 0), 1e-4) && near(ends[1].dot, SIMD3(50, 86.6025403, 0), 1e-4))
    // Sixty degrees is thirty to each side of where it looks. Either side opens both.
    #expect(over.value(at: SIMD3(100, 100, 0)) == [90] && over.value(at: SIMD3(-100, 100, 0)) == [90] && over.value(at: SIMD3(0, -10, 0)) == [360])
}

@Test func anAimIsTurnedByItsTip() throws {
    let way = try grip(try stands(try kind(lamp)), "way")
    #expect(way.handles(arm: 100).first.map { near($0.dot, SIMD3(0, 0, 100)) } == true)
    #expect(way.value(at: SIMD3(0, 50, 150)) == [0, 0.7071, -0.7071] && way.value(at: SIMD3(0, 0, 200)) == [0, 0, -1])
    #expect(StageGrip.json([0, 0.7071, -0.7071]).arrayValue?.compactMap(\.doubleValue) == [0, 0.7071, -0.7071] && StageGrip.json([45]).doubleValue == 45)
}

@Test func aSecondPlaceAndAPlaceLookedAtAreHeldAsPlaces() throws {
    let tube = try stands(try kind(lamp), ["shape": "Tube", "endCm": [100, 100, 200]])
    #expect(tube.places.map(\.steps.path) == ["/standsCm", "/endCm"] && tube.places.last?.at == SIMD3(100, 100, 200))
    let line = try grip(tube, "endCm")
    #expect(line.form == .line(from: SIMD3(0, 0, 200), to: SIMD3(100, 100, 200), solid: true) && line.handles(arm: 100).isEmpty && line.path(0, arm: 100) == nil)
    // Its thickness is a ring square to the way it lies.
    let thick = try grip(tube, "thickCm")
    #expect(thick.handles(arm: 10).first?.line.allSatisfy { abs(simd_dot($0 - SIMD3(0, 0, 200), SIMD3(1, 1, 0))) < 1e-6 } == true)
}

@Test func aSlotThatIsAPlaceForSomeEntriesMakesNoTrail() throws {
    // What a rule does may happen somewhere. A rule is still no path: ground pressed twice gives it no more to do.
    func rule(_ slot: String) throws -> StageKind {
        try kind("""
            {"kind": "made.rule", "owner": "made", "role": "rule", "type": "RuleDesc", "rules": {"type": "object", "properties": {
              "does": {"type": "array", "maxItems": 4, "items": {"type": "object", "properties": {
                "kind": {"type": "string", "enum": ["Play", "Wait"], "default": "Play"},
                "atCm": {\(triple), "default": [0, 0, 0], "x-point": true\(slot)}}}}}}}
            """)
    }
    let path = try rule(""), slotted = try rule(#", "x-as": {"by": "kind", "known": ["Play", "Wait"], "roles": {"Play": {"title": "At"}}}"#)
    #expect(path.trail?.place.name == "atCm" && slotted.trail == nil)
    // Where it plays is held all the same, and an entry that only waits has nowhere to hold.
    #expect(try stands(slotted, ["does": [["kind": "Play"], ["kind": "Wait"]]]).places.map(\.steps.path) == ["/does/0/atCm"])
}

@Test func theShapesOfAnEntryAreTheEntrysOwn() throws {
    let stance = try stands(try kind(post), ["stops": [["posCm": [0, 0, 0]], ["posCm": [500, 0, 0], "lookCm": [500, 300, 0], "nearCm": 60, "room": ["centreCm": [500, 500, 0]]]]])
    let second = try grip(stance, "stops/1/nearCm"), room = try grip(stance, "stops/1/room/radiusCm")
    #expect(second.form == .ring(middle: SIMD3(500, 0, 0), facing: SIMD3(0, 0, 1), past: 0) && second.value == [60])
    #expect(room.form == .ring(middle: SIMD3(500, 500, 0), facing: SIMD3(0, 0, 1), past: 0) && room.value == [80])
    #expect(try grip(stance, "stops/1/lookCm").form == .line(from: SIMD3(500, 0, 0), to: SIMD3(500, 300, 0), solid: false))
    #expect(stance.places.map(\.steps.path).filter { $0.hasPrefix("/stops/1") } == ["/stops/1/posCm", "/stops/1/lookCm", "/stops/1/room/centreCm"])
}

// MARK: What was set, and what the engine makes of it

@Test func aHandleIsOfWhatWasSetAndTheLightIsOfWhatTheEngineDoes() throws {
    let recorded: JSON = [
        "positionCm.x": [0, 100], "positionCm.y": 0, "positionCm.z": 200, "way.x": 0, "way.y": 1, "way.z": 0, "openDeg": [40, 60], "level": [1, 0.25],
        "tintRgb.x": 1, "tintRgb.y": 0.5, "tintRgb.z": 0.25,
    ]
    let lamp = try kind(lamp), later = try stands(lamp, [:], recorded, frame: 1)
    // It has moved on, and its shapes have gone with it.
    #expect(try later.at == SIMD3(100, 0, 200) && grip(later, "rangeCm").middle == SIMD3(100, 0, 200))
    // The rim that is held is the angle that was set, about the way that was set.
    let rim = try grip(later, "outerDeg")
    #expect(rim.value == [40] && rim.form == .rim(apex: SIMD3(100, 0, 200), along: SIMD3(0, 0, -1), far: nil, whole: false, outermost: true))
    let beam = try #require(later.beam)
    #expect(beam.along == SIMD3(0, 1, 0) && abs(beam.angle - .pi / 3) < 1e-9 && beam.strength == 0.25 && beam.colour == SIMD3(1, 0.5, 0.25) && beam.far == nil)
    #expect(later.facing == SIMD3(0, 1, 0) && beam.lines(arm: 100).count == 5)
    // A light the engine has not performed gives none, and one that is no spot has no beam.
    #expect(try stands(lamp).beam == nil && stands(lamp, ["shape": "Ball"], recorded).beam == nil)
}

@Test func onlyWhatIsAThingsWholeLookIsShownWhenItIsNotChosen() throws {
    let lamp = try kind(lamp), axes: JSON = ["acrossDir.x": 1, "acrossDir.y": 0, "acrossDir.z": 0, "upDir.x": 0, "upDir.y": 1, "upDir.z": 0]
    #expect(try stands(lamp, [:], axes).look.isEmpty && stands(lamp, ["shape": "Ball"], axes).look.isEmpty)
    #expect(try stands(lamp, ["shape": "Panel"], axes).look.map(\.key) == ["wideM", "highCm"])
    #expect(try stands(lamp, ["shape": "Tube"], axes).look.map(\.key) == ["endCm", "thickCm"])
    #expect(try stands(try kind(post)).look.map(\.key) == ["halvesCm"])
}

@Test func aDragIsTheEditAFormWouldMake() throws {
    var text = try JSONText(#"{"stage": 1, "seconds": 4, "rate": 30, "items": [{"id": "it", "kind": "made.post", "name": "", "values": {"stops": [{"posCm": [0, 0, 0]}]}}]}"#)
    let near = try grip(try stands(try kind(post), ["stops": [["posCm": [0, 0, 0]]]]), "stops/0/nearCm")
    #expect(try StageEdit.apply(.set("it", near.steps, StageGrip.json(near.value(at: SIMD3(0, 90, 0)))), to: &text) == [.perform])
    let box = try grip(try stands(try kind(post)), "halvesCm")
    _ = try StageEdit.apply(.set("it", box.steps, StageGrip.json(box.value(at: SIMD3(130, 0, 0), part: 0))), to: &text)
    let values = StageDocument(text.value).items[0].values
    #expect(values["stops"][0]["nearCm"].doubleValue == 90 && values["halvesCm"].arrayValue?.compactMap(\.doubleValue) == [130, 50, 25])
}

// MARK: Following a hand

/// The line of sight from an eye through a place.
private func sight(_ eye: SIMD3<Double>, _ place: SIMD3<Double>) throws -> StageSight { try #require(StageSight(from: eye, through: place)) }

@Test func whatIsHeldKeepsToItsPathUnderThePointer() throws {
    let eye = SIMD3<Double>(0, -1000, 500)
    // Over level ground: where the line of sight meets it, and nowhere above the horizon.
    var flat = StagePath(.flat(through: .zero, facing: SIMD3(0, 0, 1)), held: .zero, sight: try sight(eye, .zero))
    let met = flat.follow(try sight(eye, SIMD3(120, 80, 0))), above = flat.follow(try sight(eye, SIMD3(0, 0, 600)))
    #expect(met.map { near($0, SIMD3(120, 80, 0)) } == true && above == nil)
    // Along a line: the place of it nearest to the line of sight, though the pointer has strayed above it. Looked at
    // along its own length it says nothing.
    var line = StagePath(.line(through: .zero, along: SIMD3(1, 0, 0)), held: .zero, sight: try sight(eye, .zero))
    let strayed = line.follow(try sight(SIMD3(75, -1000, 500), SIMD3(75, 0, 40))), along = line.follow(try sight(SIMD3(-1000, 0, 0), SIMD3(0, 1, 0)))
    #expect(strayed.map { near($0, SIMD3(75, 0, 0)) } == true && along == nil)
    // Seen from its edge a ring is a line, and its distance is still the pointer's from the middle.
    var edge = StagePath(.flat(through: .zero, facing: SIMD3(0, 0, 1)), held: .zero, sight: try sight(SIMD3(0, -1000, 0), .zero))
    let aside = edge.follow(try sight(SIMD3(250, -1000, 0), SIMD3(250, 0, 0)))
    #expect(aside.map { abs(simd_length($0) - 250) < 1e-6 } == true)
}

@Test func anAimGoesRoundToTheOtherSideOverTheEdge() throws {
    let eye = SIMD3<Double>(0, -1000, 0), on = try sight(eye, SIMD3(50, 0, 0)), past = try sight(eye, SIMD3(300, 0, 0))
    var aim = StagePath(.ball(middle: .zero, radius: 100), held: SIMD3(0, 100, 0), sight: try sight(eye, .zero))
    // It points away from the eye, and goes on doing so while the pointer is on it.
    let away = aim.follow(on) ?? .zero, edge = aim.follow(past) ?? .zero, round = aim.follow(on) ?? .zero
    #expect(away.y > 0 && abs(simd_length(away) - 100) < 1e-6)
    #expect(abs(simd_length(edge) - 100) < 1e-6 && edge.x > 95)
    #expect(round.y < 0 && abs(simd_length(round) - 100) < 1e-6)
}

@Test func aConeIsFollowedPastTheFlatItsAimEndsOn() throws {
    let over = StagePath.Over.cone(apex: .zero, along: SIMD3(1, 0, 0), far: 100)
    func angle(_ place: SIMD3<Double>) -> Double { StageGrip.angle(place, SIMD3(1, 0, 0)) * 180 / .pi }
    let ahead = try sight(SIMD3(-1000, 100, 0), SIMD3(0, 100, 0)), behind = try sight(SIMD3(-90, 160, -1000), SIMD3(-90, 160, 0))
    var path = StagePath(over, held: SIMD3(100, 0, 0), sight: ahead)
    // On the flat a hundred along: as far out as it is along is forty-five degrees.
    let flat = path.follow(ahead) ?? .zero
    #expect(near(flat, SIMD3(100, 100, 0)) && abs(angle(flat) - 45) < 1e-6)
    // Behind the lamp: on the ball its rim sweeps, twice as far off.
    let wide = path.follow(behind) ?? .zero
    #expect(abs(simd_length(wide) - 200) < 1e-6 && abs(angle(wide) - 116.7437) < 1e-3)
}

// MARK: In the picture

/// The lamp alone in a picture that is drawn nowhere, with its places and its shapes to be held.
@MainActor private func picture(_ values: JSON) throws -> (StagePicture, StageStance) {
    let stance = try stands(try kind(lamp), values)
    var thing = StageScene.Thing(id: "it", title: "Lamp", sort: "light", tone: "fourth", at: stance.at)
    thing.selected = true
    var scene = StageScene()
    scene.stage = "made"
    scene.things = [thing]
    scene.handles = stance.places.map { StageScene.Handle(item: "it", steps: $0.steps, at: $0.at) }
    scene.grips = stance.grips
    let picture = StagePicture(frame: NSRect(x: 0, y: 0, width: 900, height: 600))
    picture.layout()
    picture.show(scene)
    // What the picture is seen from is set in steps, and nothing is drawn here to bring them in.
    SCNTransaction.flush()
    return (picture, stance)
}

/// Presses at one place of the picture, goes to another and lets go.
@MainActor private func drag(_ picture: StagePicture, _ from: NSPoint, _ to: NSPoint) throws {
    func event(_ type: NSEvent.EventType, _ at: NSPoint) throws -> NSEvent {
        try #require(NSEvent.mouseEvent(with: type, location: at, modifierFlags: [], timestamp: 0, windowNumber: 0, context: nil, eventNumber: 0, clickCount: 1, pressure: 1))
    }
    picture.mouseMoved(with: try event(.mouseMoved, from))
    picture.mouseDown(with: try event(.leftMouseDown, from))
    for step in 1...5 {
        let along = CGFloat(step) / 5
        picture.mouseDragged(with: try event(.leftMouseDragged, NSPoint(x: from.x + (to.x - from.x) * along, y: from.y + (to.y - from.y) * along)))
    }
    picture.mouseUp(with: try event(.leftMouseUp, to))
}

@MainActor @Test func aShapeIsTakenAndDrawnOutInThePicture() throws {
    let (picture, stance) = try picture(["rangeCm": 120, "softCm": 0])
    var made: [(path: String, value: Double)] = [], moved = 0, chosen = 0, pointers: [StagePointer] = []
    picture.reshape = { made.append(($0.steps.path, $1.doubleValue ?? -1)) }
    picture.move = { _, _ in moved += 1 }
    picture.select = { _ in chosen += 1 }
    picture.point = { pointers.append($0) }
    // The ring of its range, taken by its dot and drawn out to half as far again. The pointer is an open hand over
    // it and a closed one while it is held.
    let middle = SIMD3<Double>(0, 0, 200), dot = SIMD3<Double>(120, 0, 200)
    try drag(picture, try #require(picture.screen(dot)), try #require(picture.screen(SIMD3(180, 0, 200))))
    #expect(Set(made.map(\.path)) == ["/rangeCm"] && abs((made.last?.value ?? 0) - 180) <= 2 && moved == 0 && chosen == 0)
    #expect(pointers.prefix(2) == [.handle, .holding])
    // It is held by any part of it, not only by the dot.
    made = []
    let side = try #require(picture.screen(SIMD3(0, -120, 200)))
    try drag(picture, side, try #require(picture.screen(SIMD3(0, -90, 200))))
    #expect(made.last?.path == "/rangeCm" && abs((made.last?.value ?? 0) - 90) <= 2)
    // Taken a little inside its line, it stays that far from the pointer and does not leap to it.
    made = []
    let from = try #require(picture.screen(middle)), out = hypot(side.x - from.x, side.y - from.y)
    let off = CGSize(width: (from.x - side.x) / out * 5, height: (from.y - side.y) / out * 5), inner = try #require(picture.screen(SIMD3(0, -90, 200)))
    try drag(picture, NSPoint(x: side.x + off.width, y: side.y + off.height), NSPoint(x: inner.x + off.width, y: inner.y + off.height))
    #expect(made.last?.path == "/rangeCm" && abs((made.last?.value ?? 0) - 90) <= 3)
    // The lamp itself is still what is moved when it is taken by its own dot.
    made = []
    try drag(picture, try #require(picture.screen(middle)), try #require(picture.screen(SIMD3(60, 60, 200))))
    #expect(made.isEmpty && moved > 0 && stance.places.count == 1)
}

@MainActor @Test func aRangeOfNothingIsPulledOutFromBesideTheLamp() throws {
    let (picture, stance) = try picture(["rangeCm": 0, "softCm": 0, "shape": "Ball", "thickCm": 60])
    var made: [(path: String, value: Double)] = [], moved = 0
    picture.reshape = { made.append(($0.steps.path, $1.doubleValue ?? -1)) }
    picture.move = { _, _ in moved += 1 }
    // Its small ring stands close to the lamp's own dot. The nearer of the two dots is the one that is meant.
    let range = try grip(stance, "rangeCm"), arm = try #require(picture.length(92, at: range.middle))
    let dot = try #require(range.handles(arm: arm).first).dot
    try drag(picture, try #require(picture.screen(dot)), try #require(picture.screen(SIMD3(200, 0, 200))))
    #expect(made.last?.path == "/rangeCm" && abs((made.last?.value ?? 0) - 200) <= 3 && moved == 0)
}

// MARK: What a kind looks like

@Test func aKindSaysWhatItLooksLike() throws {
    let lamp = try kind(lamp), post = try kind(post)
    #expect(lamp.sort == "light" && lamp.tone == "fourth" && lamp.shine == StageShine(["beam": "outerDeg", "colour": "tintRgb", "strength": "level"]))
    #expect(StageWords.symbol(sort: lamp.sort) == "lightbulb" && StageScene.tint(tone: lamp.tone) == Theme.amber)
    // One that says nothing has the plain mark and the quiet tone, and gives no light.
    #expect(post.sort.isEmpty && post.shine == nil && StageWords.symbol(sort: post.sort) == "circle" && StageScene.tint(tone: post.tone) == Theme.muted)
}

@Test func everySortOfThingHasAMarkOfItsOwn() {
    // The helper's words, as Kind::looks in Stage.hpp lists them.
    let sorts = [
        "spot", "region", "path", "moment", "cue", "rule", "curve", "mapping", "goal", "check", "clock", "signal", "camera", "picture", "light", "person", "link", "body",
        "pose", "object", "ground", "weather", "water",
    ]
    let marks = sorts.map { StageWords.symbol(sort: $0) }
    #expect(Set(marks).count == sorts.count && !marks.contains("circle"))
    for mark in marks { #expect(NSImage(systemSymbolName: mark, accessibilityDescription: nil) != nil, "\(mark) is no symbol this system has") }
    let tones = ["first", "second", "third", "fourth", "fifth", "solid", "glass", "quiet"].map { StageScene.tint(tone: $0) }
    #expect(Set(tones).count == tones.count)
}

@Test func whatIsHeldSaysWhatItIsAndHowMuch() throws {
    let stance = try stands(try kind(lamp))
    #expect(try StageGrasp.words(grip(stance, "rangeCm"), 0) == "Range 300 cm" && StageGrasp.words(grip(stance, "outerDeg"), 0) == "Outer 40°")
    #expect(try StageGrasp.words(grip(stance, "way"), 0) == "Way 0° -90°")
    #expect(try StageGrasp.words(grip(stands(kind(post)), "halvesCm"), 3) == "Halves 50 cm" && StageGrasp.words(SIMD3(300, 0, 12.5)) == "300  0  12.5 cm")
}
