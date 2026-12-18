import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

/// The host records numbers one by one. A person reads quantities, under the record each is of.
@Test func theNumbersOfAThingAreReadAsQuantities() {
    let measures = StageMeasures([
        "speedCmps": .samples([0, 120]), "wind.x": .steady(1), "wind.y": .samples([0, 2]), "wind.z": .steady(0),
        "thermalPhase.temperatureK": .samples([293, 350]), "thermalPhase.rainRateMmHr": .steady(0),
        "geometrySdf.normal.x": .steady(0), "geometrySdf.normal.y": .steady(0), "geometrySdf.normal.z": .steady(1),
        // Where it stands, how much it is in force and its bones are shown elsewhere.
        "positionCm.x": .steady(1), "positionCm.y": .steady(2), "weight": .steady(1), "j.hip.x": .steady(4),
    ])
    #expect(measures.groups.map(\.name) == ["", "geometrySdf", "thermalPhase"])
    #expect(measures.groups[0].rows.map(\.name) == ["speedCmps", "wind"])
    // A vector is one row, its parts in order, and moves when any of them does.
    #expect(measures.groups[0].rows[1].curves == ["wind.x", "wind.y", "wind.z"])
    #expect(measures.groups[0].rows[1].moves)
    #expect(measures.groups[1].rows.map(\.name) == ["geometrySdf.normal"])
    #expect(measures.groups[2].rows.map(\.short) == ["rainRateMmHr", "temperatureK"])
    #expect(measures.groups[2].rows.map(\.moves) == [false, true])
    #expect(measures.count == 5)
    #expect(StageMeasures([:]).count == 0)
}

@Test func aRecordedValueIsNamedWithoutItsRecord() {
    #expect(StageWords.measured("surfaceLiquid.filmThicknessMm") == StageWords.field("filmThicknessMm").label)
    #expect(StageWords.measured("wind.x") == "Wind x")
    #expect(StageWords.measured("speedCmps") == StageWords.field("speedCmps").label)
}

/// The way a thing goes is drawn from where the engine had it, frame by frame.
@Test func aTrailIsWhereAThingWentAndNothingForOneThatStayed() throws {
    let reply = try JSON.parse(Data("""
        {"frames": 5, "seconds": 0.2, "rate": 30, "events": [], "faults": [],
         "things": {"guard": {"values": {"positionCm.x": [0, 0, 100, 200, 200], "positionCm.y": 50, "positionCm.z": 0}},
                    "post": {"values": {"positionCm.x": 10, "positionCm.y": 20, "positionCm.z": 0}}}}
        """.utf8))
    let performance = try #require(StagePerformance(reply))
    // Standing still at either end says nothing twice.
    #expect(performance.trail("guard") == [SIMD3(0, 50, 0), SIMD3(100, 50, 0), SIMD3(200, 50, 0)])
    #expect(performance.trail("post").isEmpty)
    #expect(performance.trail("nobody").isEmpty)
    // Fewer places than frames still begin and end where the thing did.
    let few = performance.trail("guard", most: 2)
    #expect(few.first == SIMD3(0, 50, 0) && few.last == SIMD3(200, 50, 0))
}
