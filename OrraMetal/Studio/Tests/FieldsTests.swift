import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

/// The fields of the engine's bus as a stage shows them: what the host lists, the layers it answers with, the
/// value under a point, how a number reads beside its unit, and when the engine is asked again.

/// What `stage.kinds` answers with under `fields`, as the stage host gives it.
private let listed = """
    {"kinds": [], "fields": [
      {"port": "thermalPhase", "record": "ThermalSample", "members": [
        {"name": "temperatureK", "stem": "temperature", "unit": "K"},
        {"name": "relativeHumidity01", "stem": "relativeHumidity", "unit": "0..1"},
        {"name": "rainRateMmHr", "stem": "rainRate", "unit": "mm/hr"}]},
      {"port": "velocityPressure", "record": "VelocityPressureSample", "members": [
        {"name": "velX", "stem": "velX", "unit": ""},
        {"stem": "nameless", "unit": "K"}]},
      {"record": "Nameless", "members": []}]}
    """

/// A layer of a performance's answer: three places across and two up, on ground that rises to one side, with
/// a grid that is the same as the one before sent as nothing and one place the engine read no number at.
private let answered = """
    {"frames": 13, "rate": 30, "seconds": 0.4, "things": {"fields": {"values": {"thermalPhase.producerCount": 2, "velocityPressure.producerCount": 0}}},
     "layers": [
      {"port": "thermalPhase", "member": "temperatureK", "unit": "K", "fromCm": [0, 0], "toCm": [200, 100], "heightCm": 10,
       "columns": 3, "rows": 2, "every": 5, "least": 290, "most": 350, "groundCm": [0, 0, 40, 0, 0, 40],
       "grids": [[290, 300, 310, 290, 300, 350], null, [290, 300, null, 290, 300, 350]], "cut": "held to less"},
      {"port": "nowhere", "member": "x", "fault": "no port of the field bus has this name"},
      {"port": "thermalPhase", "member": "heatFluxWm2", "unit": "W/m²", "fromCm": [0, 0], "toCm": [100, 100], "heightCm": 0,
       "columns": 2, "rows": 2, "every": 1, "least": null, "most": null, "groundCm": 0, "grids": [[1, 2, 3]]},
      {"member": "portless"}]}
    """

@Test func theHostsListOfFieldsIsReadPortByPort() throws {
    let catalog = StageCatalog(try JSON.parse(listed))
    #expect(catalog.fields.map(\.name) == ["thermalPhase", "velocityPressure"])
    #expect(catalog.fields[0].record == "ThermalSample")
    #expect(catalog.fields[0].members.map(\.name) == ["temperatureK", "relativeHumidity01", "rainRateMmHr"])
    #expect(catalog.fields[0].members[0] == StageFieldMember(port: "thermalPhase", name: "temperatureK", stem: "temperature", unit: "K"))
    // What has no name is left out, and nothing is listed for it.
    #expect(catalog.fields[1].members.map(\.id) == ["velocityPressure.velX"])
    #expect(catalog.fields[1].members[0].request == StageLayerRequest(port: "velocityPressure", member: "velX"))
    #expect(StageCatalog.empty.fields.isEmpty)
}

@Test func aFieldIsNamedByWhatIsLeftOfItsNameWithoutTheUnit() throws {
    let catalog = StageCatalog(try JSON.parse(listed))
    #expect(StageFieldWords.title(catalog.fields[0].members[0]) == "Temperature")
    #expect(StageFieldWords.title(catalog.fields[0].members[2]) == "Rain rate")
    #expect(StageFieldWords.title(catalog, StageLayerRequest(port: "thermalPhase", member: "relativeHumidity01")) == "Relative humidity")
    // A field the host no longer lists goes by the engine's own name for it.
    #expect(StageFieldWords.title(catalog, StageLayerRequest(port: "thermalPhase", member: "gone")) == "Gone")
}

@Test func aNumberIsWrittenWithTheUnitTheHostGivesAndAShareWithNone() {
    #expect(StageUnit.follows("K") && StageUnit.follows("mm/hr") && !StageUnit.follows("") && !StageUnit.follows(StageUnit.share))
    #expect(StageFieldWords.written(312.24, unit: "K") == "312 K")
    #expect(StageFieldWords.written(21.56, unit: "m/s") == "21.6 m/s")
    #expect(StageFieldWords.written(0.456, unit: "0..1") == "0.46")
    // A name that says no unit is given none here either.
    #expect(StageFieldWords.written(3, unit: "") == "3.00")
}

@Test func aLayerIsReadWithItsGridsItsGroundAndItsSpan() throws {
    let performance = try #require(StagePerformance(try JSON.parse(answered)))
    #expect(performance.layers.count == 3)
    let layer = try #require(performance.layer(StageLayerRequest(port: "thermalPhase", member: "temperatureK")))
    #expect(layer.unit == "K" && layer.columns == 3 && layer.rows == 2 && layer.every == 5 && layer.heightCm == 10)
    #expect(layer.low == SIMD2(0, 0) && layer.high == SIMD2(200, 100) && layer.span == 290...350 && layer.cut == "held to less" && layer.fault.isEmpty)
    // A grid sent as nothing is the one before it.
    #expect(layer.grids.count == 3 && layer.grids[1] == layer.grids[0])
    // A place the engine read no number at holds none.
    #expect(layer.grids[2][2].isNaN && layer.grids[2][5] == 350)
    #expect(layer.ground == [0, 0, 40, 0, 0, 40])
    // Each place of the grid is on the ground, as far above it as the layer was read.
    #expect(layer.place(row: 0, column: 0) == SIMD3(0, 0, 10) && layer.place(row: 1, column: 2) == SIMD3(200, 100, 50) && layer.place(row: 1, column: 1) == SIMD3(100, 100, 10))
    #expect(performance.layer(StageLayerRequest(port: "thermalPhase", member: "rainRateMmHr")) == nil)
    #expect(performance.producers(of: "thermalPhase", at: 0) == 2 && performance.producers(of: "velocityPressure", at: 4) == 0 && performance.producers(of: "porousSubstrate", at: 0) == nil)
}

@Test func aLayerTheEngineCouldNotMakeSaysWhyAndHoldsNothing() throws {
    let layers = StageLayer.read(try JSON.parse(answered)["layers"])
    #expect(layers[1].fault == "no port of the field bus has this name" && layers[1].grids.isEmpty && layers[1].index(at: 0) == nil)
    // A grid that is not as long as its columns and rows say is not drawn from: the whole layer is refused.
    #expect(!layers[2].fault.isEmpty && layers[2].grids.isEmpty && layers[2].span == nil)
    #expect(layers[2].value(at: SIMD2(50, 50), frame: 0) == nil)
    // What names no port is no layer at all.
    #expect(layers.count == 3)
    #expect(StageLayer.read(.null).isEmpty)
}

@Test func theLayerFollowsThePlayheadByTheGridLastSampled() throws {
    let layer = try #require(StageLayer.read(try JSON.parse(answered)["layers"]).first)
    #expect(layer.index(at: 0) == 0 && layer.index(at: 4) == 0 && layer.index(at: 5) == 1 && layer.index(at: 10) == 2)
    // Past the last grid, and before the first frame, the nearest one stands.
    #expect(layer.index(at: 12) == 2 && layer.index(at: 400) == 2 && layer.index(at: -3) == 0)
}

@Test func theValueUnderAPointLiesBetweenTheFourPlacesRoundIt() throws {
    let layer = try #require(StageLayer.read(try JSON.parse(answered)["layers"]).first)
    // On a place of the grid it is that place's value.
    #expect(layer.value(at: SIMD2(0, 0), frame: 0) == 290 && layer.value(at: SIMD2(200, 100), frame: 0) == 350 && layer.value(at: SIMD2(100, 100), frame: 0) == 300)
    // Half way between two it is half way between them.
    #expect(layer.value(at: SIMD2(50, 0), frame: 0) == 295 && layer.value(at: SIMD2(200, 50), frame: 0) == 330)
    // In the middle of four it is the mean of the four: 300, 310, 300 and 350.
    #expect(layer.value(at: SIMD2(150, 50), frame: 0) == 315)
    // Outside the grid there is nothing to read, and nothing is read next to a place that holds no number.
    #expect(layer.value(at: SIMD2(-1, 50), frame: 0) == nil && layer.value(at: SIMD2(100, 100.5), frame: 0) == nil)
    #expect(layer.value(at: SIMD2(150, 50), frame: 10) == nil && layer.value(at: SIMD2(50, 50), frame: 10) == 295)
    // How high the layer lies at a point: the ground there, and how far above it the layer was read.
    #expect(layer.height(at: SIMD2(100, 50)) == 10 && layer.height(at: SIMD2(150, 50)) == 30 && layer.height(at: SIMD2(200, 0)) == 50)
}

@Test func aValueIsPlacedBetweenTheLeastAndTheMost() throws {
    let layer = try #require(StageLayer.read(try JSON.parse(answered)["layers"]).first)
    #expect(layer.share(290) == 0 && layer.share(350) == 1 && layer.share(320) == 0.5)
    // What lies outside the span is held to its ends.
    #expect(layer.share(1000) == 1 && layer.share(-5) == 0)
    // A field that is the same everywhere is neither little nor much.
    let even = try #require(StageLayer(try JSON.parse("""
        {"port": "p", "member": "m", "fromCm": [0, 0], "toCm": [1, 1], "columns": 2, "rows": 2, "every": 1, "least": 7, "most": 7, "groundCm": 0, "grids": [[7, 7, 7, 7]]}
        """)))
    #expect(even.share(7) == 0.5 && even.span == 7...7 && even.ground == [0, 0, 0, 0])
}

@Test func thePointLookedAtIsFoundOnGroundThatRises() throws {
    let layer = try #require(StageLayer.read(try JSON.parse(answered)["layers"]).first)
    // A line of sight that comes down at a slant: it meets a level at height h where x is 200 less two for
    // every centimetre of h. The layer rises from 10 to 50 cm between x 100 and x 200, so the two meet
    // where 10 + 0.4 (x - 100) = (200 - x) / 2, which is at x 144.4.
    var asked: [Double] = []
    let found = try #require(layer.point(under: { height in
        asked.append(height)
        return SIMD2(200 - 2 * height, 50)
    }))
    #expect(asked.first == 10)
    #expect(abs(found.x - 1300.0 / 9) < 0.5 && found.y == 50 && asked.count <= 4)
    // On level ground the first try is the answer, and nothing is asked twice.
    var tries = 0
    let level = try #require(layer.point(under: { _ in
        tries += 1
        return SIMD2(50, 50)
    }))
    #expect(level == SIMD2(50, 50) && tries == 1)
    // A sight that meets no level looks at nothing.
    #expect(layer.point(under: { _ in nil }) == nil)
}

@Test func aFieldIsAskedForOnceAndNotAgainWhileNothingHasChanged() throws {
    let held = StageLayer.read(try JSON.parse(answered)["layers"])
    let temperature = StageLayerRequest(port: "thermalPhase", member: "temperatureK"), wind = StageLayerRequest(port: "thermalPhase", member: "ambientWindMps")
    // A field no performance holds is asked for.
    #expect(StageLayers.mustAsk(for: temperature, held: [], asking: nil))
    // One the engine is already being asked for is not asked for again.
    #expect(!StageLayers.mustAsk(for: temperature, held: [], asking: temperature))
    // One the last performance holds is shown from it: hiding it and showing it again asks nothing.
    #expect(!StageLayers.mustAsk(for: temperature, held: held, asking: nil))
    #expect(!StageLayers.mustAsk(for: nil, held: held, asking: nil))
    // Another field is another question, whatever is held or under way.
    #expect(StageLayers.mustAsk(for: wind, held: held, asking: temperature))
    #expect(temperature.json == JSON(pairs: ["port": .string("thermalPhase"), "member": .string("temperatureK")]))
}

@Test func aFieldIsDrawnInOneHueFromDarkToLight() {
    // How light a colour is to the eye, near enough to say which of two is lighter.
    func lightness(_ parts: SIMD3<Double>) -> Double { 0.2126 * parts.x + 0.7152 * parts.y + 0.0722 * parts.z }
    let steps = (0...20).map { StageFieldRamp.parts(Double($0) / 20) }
    for (before, after) in zip(steps, steps.dropFirst()) { #expect(lightness(after) > lightness(before)) }
    // One hue: blue leads all the way, and red is never more than green.
    for step in steps { #expect(step.z >= step.y && step.y >= step.x) }
    // Beyond the least and the most the ends stand.
    #expect(StageFieldRamp.parts(-1) == steps[0] && StageFieldRamp.parts(2) == steps[20])
}

@Test func twoMomentsOfOneLayerAreToldApartByTheGridAlone() throws {
    let layer = try #require(StageLayer.read(try JSON.parse(answered)["layers"]).first)
    #expect(StageLayerShown(performed: 4, layer: layer, index: 1) == StageLayerShown(performed: 4, layer: layer, index: 1))
    #expect(StageLayerShown(performed: 4, layer: layer, index: 1) != StageLayerShown(performed: 4, layer: layer, index: 2))
    // Another performance is drawn afresh, whatever it holds.
    #expect(StageLayerShown(performed: 4, layer: layer, index: 1) != StageLayerShown(performed: 5, layer: layer, index: 1))
}
