import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

// Every text here is an answer of the program's own, cut down to what a test is about.

private func parse(_ text: String) throws -> JSON { try JSON.parse(Data(text.utf8)) }

private enum Told {
    /// What the clash of two blades is made of.
    static let clash = """
        {"id":"Combat/PostureAndClash","input":{"type":"object","properties":{
        "sideA":{"type":"object","properties":{
        "weapon":{"x-enum":"Weapon","type":"string","enum":["Rapier","ArmingSword","Longsword","Warhammer"],"default":"Longsword","x-type":"Weapon"},
        "swingVelMps":{"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3,"default":[14,0,0],"x-type":"simd_float3","x-stem":"swingVel","x-unit":"m/s"},
        "bladeContactFraction":{"type":"number","default":0.3,"x-type":"float","minimum":0,"maximum":1,"x-span":[0,1]},
        "exertionLoad01":{"type":"number","default":0,"x-type":"float","x-stem":"exertionLoad","x-unit":"0..1","minimum":0,"maximum":1,"x-span":[0,1]}}},
        "clashPointCm":{"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3,"default":[50,0,120],"x-stem":"clashPoint","x-unit":"cm","x-place":"cm"},
        "rounds":{"type":"integer","default":3,"minimum":1,"maximum":9,"x-span":[1,9]}}},
        "answer":{"type":"object","properties":{
        "outcome":{"type":"string","enum":["None","MutualRebound","SideAWins","SideBWins"]},
        "momentumANs":{"type":"number","x-stem":"momentumA","x-unit":"N·s"},"momentumBNs":{"type":"number","x-stem":"momentumB","x-unit":"N·s"},
        "dominanceMarginNs":{"type":"number","x-stem":"dominanceMargin","x-unit":"N·s"},
        "postureDamageA":{"type":"number"},"postureDamageB":{"type":"number"},"sparkIntensity":{"type":"number"},
        "recoilB":{"type":"object","properties":{"worldImpulseNs":{"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3,"x-stem":"worldImpulse","x-unit":"N·s"},
        "applied":{"type":"boolean"},"staggered":{"type":"boolean"}}}}},
        "head":["sideA.swingVelMps","sideA.bladeContactFraction"],
        "config":{"type":"PostureAndClashConfig","file":"OrraMetal/Engine/Config/Combat/posture_and_clash_config.json","rules":{"type":"object","properties":{
        "default_max_posture":{"type":"number","minimum":10,"maximum":1000000,"default":100,"x-span":[10,370]},
        "stagger":{"type":"object","properties":{"guard_break_sec":{"type":"number","default":1.65,"x-stem":"guard_break","x-unit":"s"}}}}},
        "presets":[{"id":"Genre/Duel","title":"Duel"}]},
        "sweep":{"name":"sideA.swingVelMps.x","from":0,"to":20}}
        """

    /// The same, run along the speed of one of them.
    static let clashRun = """
        {"answer":{"outcome":"SideAWins","momentumANs":75.7344,"momentumBNs":16.32,"dominanceMarginNs":59.4144,"postureDamageA":8.448,"postureDamageB":80.52877,
        "sparkIntensity":1,"recoilB":{"worldImpulseNs":[49.227356,0,0],"applied":true,"staggered":false}},
        "curves":{"along":"sideA.swingVelMps.x","now":14,"x":[0,5,10,15,20],"values":{"outcome":[3,2,2,2,2],"momentumANs":[0,27.048,54.096,81.144005,108.192],"momentumBNs":16.32,
        "dominanceMarginNs":[-16.32,10.728001,37.776,64.824005,91.872],"postureDamageA":[37.7504,8.448,8.448,8.448,8.448],"postureDamageB":[6,45.47456,64.94912,84.42368,103.89825],
        "sparkIntensity":[0.72139996,0.839735,0.95807,1,1],"recoilB.worldImpulseNs.x":[6,17.5812,35.1624,52.743603,70.3248],"recoilB.worldImpulseNs.y":0,"recoilB.worldImpulseNs.z":0,
        "recoilB.applied":[0,1,1,1,1],"recoilB.staggered":[0,0,0,1,1]}},
        "config":{"schema_version":1,"default_max_posture":100,"stagger":{"guard_break_sec":1.65}}}
        """

    /// A critically damped spring over its first twentieth of a second.
    static let spring = """
        {"id":"Graph/Spring","input":{"type":"object","properties":{"target":{"type":"number","default":1,"x-type":"float","x-span":[0,2]},"held":{"type":"boolean","default":false},
        "mode":{"type":"string","enum":["Off","On","Loud"],"default":"Off"},"count":{"type":"integer","default":0}}},
        "answer":{"type":"object","properties":{"value":{"type":"number"},"vel":{"type":"number"},"settled":{"type":"boolean"},"mode":{"type":"string","enum":["Off","On","Loud"]}}},
        "head":["target"],"run":{"seconds":3,"rate":120},
        "over":{"target":[{"at":0,"value":1},{"at":1.5,"value":1},{"at":1.5,"value":-0.5}],"held":[{"at":1,"value":1}]}}
        """
    static let springRun = """
        {"curves":{"along":"seconds","x":[0.01,0.02,0.03,0.04],"values":{"value":[0.0046,0.0175,0.0369,0.0615],"vel":[1.08,1.96,2.66,3.21],"settled":[0,0,1,1],"mode":[0,1,1,2]}},
        "answer":{"value":0.0615,"vel":3.21,"settled":true,"mode":"Loud"}}
        """

    static let route = """
        {"input":{"type":"object","properties":{"goalM":{"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3,"default":[36,24,0],"x-stem":"goal","x-unit":"m"}}},
        "answer":{"type":"object","properties":{"totalCost":{"type":"number"},"found":{"type":"boolean"},
        "waypoints":{"type":"array","items":{"type":"object","properties":{
        "posM":{"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3,"x-stem":"pos","x-unit":"m","x-place":"m"},"linkKind":{"type":"string","enum":["None","Vault"]},
        "cost":{"type":"object","properties":{"gJ":{"type":"number","x-stem":"g","x-unit":"J"}}}}}},
        "reflectance01":{"type":"array","items":{"type":"number"},"x-stem":"reflectance","x-unit":"0..1"},"left":{"type":"array","items":{"type":"number"}},
        "right":{"type":"array","items":{"type":"number"}},"loud":{"type":"array","items":{"type":"number"}},"tintRgb":{"type":"array","items":{"type":"number"},"minItems":3,"maxItems":3,"x-colour":"light"},
        "digest":{"type":"string"},"words":{"type":"array","items":{"type":"string"}},"nothing":{"type":"array","items":{"type":"number"}},
        "sky":{"type":"object","x-picture":true}}},
        "head":[],"axes":{"reflectance01":{"along":"wavelengthNm","unit":"nm","stem":"wavelength","first":380,"last":780}}}
        """
    static let routeRun = """
        {"answer":{"totalCost":28.75,"found":true,"waypoints":[{"posM":[8,24,0],"linkKind":"None","cost":{"gJ":0}},{"posM":[18.5,24,0],"linkKind":"Vault","cost":{"gJ":2}},{"posM":[36,24,0],"linkKind":"None","cost":{"gJ":5}}],
        "reflectance01":[0.2,0.1,0.4],"left":[0,0.9,0],"right":[0,0.5,0],"loud":[0,900,0],"tintRgb":[1,0.5,-0.2],"digest":"0f2ab34a76a92934","words":["a","b"],"nothing":[],
        "sky":{"width":2,"height":1,"peak":7.25,"rgba":"/wAA/wD/AP8="}},"cut":{"waypoints":900}}
        """

    static func card(_ text: String) throws -> BindingCard { try #require(BindingCard(try parse(text))) }
    static func answer(_ text: String) throws -> BindingAnswer { try #require(BindingAnswer(try parse(text))) }
    static func binding(_ id: String, moves: Bool = false, also: [String] = []) throws -> SystemBinding {
        let header = "OrraMetal/Engine/" + id.prefix { $0 != "#" } + ".hpp"
        let entry = JSON(pairs: [
            "id": .string(id), "header": .string(header), "about": "What it does", "state": .bool(moves), "part": .string(id.contains("#") ? "Part" : ""), "also": JSON(also),
        ])
        return try #require(SystemBinding(entry))
    }
}

// MARK: What there is

@Test func aBindingIsKnownByTheHeadersItRuns() throws {
    let told = try parse("""
        {"bindings":[{"id":"Geometry/MeshProcessor#Fracture","header":"OrraMetal/Engine/Geometry/MeshProcessor.hpp","about":"Voronoi fracture into watertight chunks","state":false,"part":"Fracture",
        "also":["OrraMetal/Engine/Geometry/Boxes.hpp"],"along":"seedCount","needs":"gpu"},{"about":"names nothing"}],
        "missing":[{"domain":"Physics","file":"Physics.Fluid.cpp","problem":"Physics.Fluid.cpp:12: no member named 'x'","headers":["OrraMetal/Engine/Physics/Fluid/Water.hpp"]}]}
        """)
    let bindings = (told["bindings"].arrayValue ?? []).compactMap(SystemBinding.init)
    #expect(bindings.count == 1)
    #expect(bindings[0].part == "Fracture" && !bindings[0].moves && bindings[0].needs == "gpu" && bindings[0].fault.isEmpty)
    #expect(bindings[0].headers == ["OrraMetal/Engine/Geometry/MeshProcessor.hpp", "OrraMetal/Engine/Geometry/Boxes.hpp"])
    let unbuilt = (told["missing"].arrayValue ?? []).compactMap(UnbuiltBindings.init)
    #expect(unbuilt.map(\.file) == ["Physics.Fluid.cpp"] && unbuilt[0].headers == ["OrraMetal/Engine/Physics/Fluid/Water.hpp"])
    #expect(BindingService.id(of: "OrraMetal/Engine/Physics/Thermo/Enthalpy.hpp") == "Physics/Thermo/Enthalpy")
}

@Test func theReasonsForHavingNoBindingAreReadFromEveryFileOfThem() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-unbound-\(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    let workspace = Workspace(root: root), folder = workspace.path(BindingService.folder)
    #expect(BindingService.unbound(workspace).isEmpty)
    try FileManager.default.createDirectory(atPath: folder, withIntermediateDirectories: true)
    try #"{"Core/Entity":"Entity handle type, no behaviour of its own","Core/Blank":""}"#.write(toFile: folder + "/Unbound.json", atomically: true, encoding: .utf8)
    try #"{"API/AudioStudio":"Facade: see the systems it gathers"}"#.write(toFile: folder + "/Unbound.core.json", atomically: true, encoding: .utf8)
    try "not json".write(toFile: folder + "/Unbound.broken.json", atomically: true, encoding: .utf8)
    try #"{"Not/Read":"another file"}"#.write(toFile: folder + "/Other.json", atomically: true, encoding: .utf8)
    #expect(BindingService.unbound(workspace) == ["Core/Entity": "Entity handle type, no behaviour of its own", "API/AudioStudio": "Facade: see the systems it gathers"])
}

// MARK: What it is made of

@Test func whatGoesInIsFoundByTheNameAChartGivesIt() throws {
    let card = try Told.card(Told.clash)
    #expect(card.inputs.map(\.name) == ["sideA", "clashPointCm", "rounds"] && card.sweep == BindingCard.Span(name: "sideA.swingVelMps.x", from: 0, to: 20))
    #expect(card.input("sideA.bladeContactFraction")?.usual == .number(0.3))
    #expect(card.input("sideA.swingVelMps")?.form == .vector(3))
    // One of a vector's numbers is a number of its own, and there is no fourth of three.
    #expect(card.input("sideA.swingVelMps.x")?.form == .number(integer: false))
    #expect(card.input("sideA.swingVelMps.w") == nil && card.input("clashPointCm.z") != nil)
    #expect(card.input("config.stagger.guard_break_sec")?.usual == .number(1.65) && card.input("stagger.guard_break_sec") == nil)
    #expect(card.input("nothing") == nil && card.input("") == nil && card.input("sideA.nothing.x") == nil)
    // What comes out, by its curve's name. A part of a vector has the vector's rule.
    #expect(card.answer("momentumANs")["x-unit"].stringValue == "N·s")
    #expect(card.answer("recoilB.worldImpulseNs.y")["x-stem"].stringValue == "worldImpulse" && card.answer("recoilB.x").isNull && card.answer("waypoints.count").isNull)
    #expect(BindingCard(try parse(#"{"id":"x"}"#)) == nil)
}

@Test func aNameIsReadWithTheUnitTheProgramGivesIt() throws {
    let card = try Told.card(Told.clash)
    #expect(BindingWords.input("sideA.swingVelMps.x", card) == "Side A · Swing vel x" && BindingWords.unit(card.input("sideA.swingVelMps")!.rule) == "m/s")
    #expect(BindingWords.input("config.stagger.guard_break_sec", card) == "Stagger · Guard break")
    #expect(BindingWords.path("recoilB.worldImpulseNs", card.answers) == "Recoil B · World impulse")
    // A share is a bare number. A name the program finds no unit in has none, whatever its end looks like.
    #expect(BindingWords.unit(card.input("sideA.exertionLoad01")!.rule).isEmpty)
    #expect(BindingWords.label("phaseC", .null) == "Phase C" && BindingWords.unit(.null).isEmpty)
    #expect(BindingWords.label("wavenumberPerM", JSON(pairs: ["x-stem": "wavenumber", "x-unit": "1/m"])) == "Wavenumber")
    let titled = BindingWords.titled(card.inputs[0])
    #expect(titled.members.map { $0.rule["title"].stringValue } == ["Weapon", "Swing vel", "Blade contact fraction", "Exertion load"])
    #expect(titled.members.last?.rule["x-unit"].stringValue == "" && titled.members[1].rule["x-unit"].stringValue == "m/s")
    for (value, text) in [(0.0, "0"), (28.75, "28.75"), (0.31269988, "0.313"), (604_037_632, "604M"), (0.00012345, "0.000123"), (-418_996.7, "-418,997"), (1234.5, "1234.5")] {
        #expect(BindingWords.number(value) == text)
    }
    #expect(BindingWords.number(.nan) == "–")
}

@Test func aNumberSlidesBetweenItsLimitsOnlyWhenTheyAreNear() throws {
    func slide(_ text: String) throws -> ClosedRange<Double>? { StageField(name: "a", rule: try parse(text)).slide }
    #expect(try slide(#"{"type":"number","minimum":253.15,"maximum":383.15,"x-span":[253.15,383.15]}"#) == 253.15...383.15)
    // Limits that only keep nonsense out would make every drag a leap.
    #expect(try slide(#"{"type":"number","minimum":0.01,"maximum":500,"x-span":[0.01,47.97]}"#) == nil)
    #expect(try slide(#"{"type":"number","minimum":1000,"maximum":10000000,"x-span":[1000,10000000]}"#) == nil)
    #expect(try slide(#"{"type":"number"}"#) == nil)
}

// MARK: Charts

@Test func numbersThatCanBeReadAgainstEachOtherShareAChart() throws {
    let card = try Told.card(Told.clash), curves = try #require(try Told.answer(Told.clashRun).curves)
    let charts = BindingChart.group(curves, card)
    #expect(charts.map { $0.lines.map(\.id) } == [
        ["outcome"],
        // One unit and like size. The other side's momentum stays the same along the chart, and is no line.
        ["momentumANs", "dominanceMarginNs"],
        // No unit, but the same thing said of both sides.
        ["postureDamageA", "postureDamageB"],
        // No unit and nothing like it: alone, and not a flat line under the damage.
        ["sparkIntensity"],
        ["recoilB.worldImpulseNs.x"],
        ["recoilB.applied", "recoilB.staggered"],
    ])
    #expect(charts[0].form == .choice(["None", "MutualRebound", "SideAWins", "SideBWins"]) && charts[5].form == .switches)
    #expect(charts[1].unit == "N·s" && charts[2].title == "Posture damage" && charts[4].title == "World impulse" && charts[4].lines[0].label == "x" && charts[5].title == "Recoil B")
    #expect(BindingChart.kin("postureDamageA", "postureDamageB") && !BindingChart.kin("sparkIntensity", "postureDamageA") && !BindingChart.kin("value", "vel"))
}

@Test func numbersOfVeryDifferentSizeHaveChartsOfTheirOwn() throws {
    let card = try #require(BindingCard(try parse("""
        {"input":{"type":"object","properties":{}},"answer":{"type":"object","properties":{"aMs":{"type":"number","x-stem":"a","x-unit":"ms"},"bMs":{"type":"number","x-stem":"b","x-unit":"ms"},"cMs":{"type":"number","x-stem":"c","x-unit":"ms"}}}}
        """)))
    let curves = try #require(BindingCurves(try parse(#"{"along":"x","x":[0,1],"values":{"aMs":[1,2],"bMs":[1000,4000],"cMs":[3,9],"dead":[null,null],"level":[5,5]}}"#)))
    let charts = BindingChart.group(curves, card)
    // What has no number anywhere, or is level to the last figure, is no chart.
    #expect(charts.map { $0.lines.map(\.id) } == [["aMs", "cMs"], ["bMs"]])
}

@Test func anAxisIsLaidOutSoThatWhatIsOnItCanBeSeen() {
    // From nothing, so that twice as much is twice as high.
    #expect(BindingAxis(values: [2...10]).range == 0...10 && BindingAxis(values: [-3...10]).range == -3...10)
    // Far from nothing its changes would be lost: a liquid between freezing and boiling.
    let kelvin = BindingAxis(values: [273.15...373.12])
    #expect(!kelvin.log && kelvin.range.lowerBound > 260 && kelvin.range.upperBound < 385)
    #expect(BindingAxis(values: [-373.0...(-273.0)]).range.upperBound < -260)
    // Over more than three decades it goes by factors, unless it reaches nothing.
    let wide = BindingAxis(values: [0.694...2167.6])
    #expect(wide.log && !BindingAxis(values: [0...2167.6]).log)
    #expect(abs(wide.share(wide.value(0.3)) - 0.3) < 1e-9 && abs(wide.value(0.5) - (0.694 * 2167.6).squareRoot()) < 1e-6)
    #expect(BindingAxis(range: 1...1000, log: true).ticks(about: 5).map(\.text).first == "1" && BindingAxis(range: 1...1e7, log: true).ticks(about: 5).map(\.value) == [1, 100, 1e4, 1e6])
    #expect(BindingAxis(range: 0...2_500_000, log: false).ticks(about: 4).map(\.text) == ["0", "1M", "2M"])
    // Something that is the same everywhere still has a place to be drawn at.
    let level = BindingAxis(places: [5, 5], log: true)
    #expect(level.range == 4.5...5.5 && abs(level.share(5) - 0.5) < 0.1 && BindingAxis(places: [], log: false).range == 0...1)
}

@Test func whereTheEngineWouldNotAnswerThereIsNoValue() throws {
    let curves = try #require(BindingCurves(try parse("""
        {"along":"kelvin","now":293.15,"x":[240,250,260,270,280,290,300],"values":{"vaporKg":[null,null,null,null,0.166,0.166,0.166],"saltKg":0.035},
        "faults":[{"message":"Invalid liquid parcel","from":240,"to":270}],"stopped":{"reached":7,"of":160}}
        """)))
    #expect(curves.series[0].at(0) == nil && curves.series[0].at(4) == 0.166 && curves.series[0].at(99) == nil)
    #expect(curves.series[1].steady && curves.series[1].at(0) == 0.035 && curves.series[1].at(6) == 0.035)
    #expect(curves.refusals == [BindingCurves.Refusal(message: "Invalid liquid parcel", from: 240, to: 270)] && curves.reached == 7 && curves.wanted == 160)
    #expect(curves.place(near: 284) == 4 && curves.place(near: 1000) == 6)
    // A place that is no number makes the whole of it unreadable, and nothing is drawn from half.
    #expect(BindingCurves(try parse(#"{"along":"a","x":[1,null],"values":{}}"#)) == nil)
}

@Test func aGridIsReadARowAfterARowFromTheLowest() throws {
    let text = """
        {"along":"heatJ","against":"massKg","number":"vaporKg","now":[1200000,1],"x":[-600000,950000,2500000],"y":[0.01,10],"values":[0,0.01,null,0,0,0.02],"logAgainst":true,"least":0,"most":0.02}
        """
    let grid = try #require(BindingGrid(try parse(text)))
    #expect(grid.value(column: 1, row: 0) == 0.01 && grid.value(column: 2, row: 0) == nil && grid.value(column: 2, row: 1) == 0.02 && grid.value(column: 3, row: 0) == nil)
    #expect(grid.logAgainst && !grid.logAlong && grid.now?.against == 1 && grid.share(0.01) == 0.5 && grid.share(9) == 1)
    #expect(BindingGrid(try parse(text.replacingOccurrences(of: "[0,0.01,null,0,0,0.02]", with: "[0,1]"))) == nil)
}

// MARK: What else comes out

@Test func anAnswerIsTakenApartIntoWhatEachPartIs() throws {
    let card = try Told.card(Told.route), answer = try Told.answer(Told.routeRun)
    let contents = BindingContents(answer, card)
    #expect(contents.readings.map(\.name) == ["totalCost", "found", "tintRgb", "digest", "words", "nothing"])
    // Words the engine answers are shown as it wrote them.
    #expect(contents.readings.map(\.text) == ["28.75", "yes", "1  0.5  -0.2", "0f2ab34a76a92934", "a, b", "None"])
    // A table has the records' own members as columns, those of a record inside a record as well, and says when it was cut.
    let table = try #require(contents.tables.first)
    #expect(table.columns.map(\.label) == ["Pos", "Link kind", "G"] && table.columns.map(\.unit) == ["m", "", "J"] && table.whole == 900 && table.rows.count == 3)
    #expect(BindingContents.at(table.rows[1], "cost.gJ").doubleValue == 2)
    // The records have a place, and the places of a path follow one another.
    let places = try #require(contents.places.first)
    #expect(places.name == "waypoints.posM" && places.points.count == 3 && places.points[1].x == 18.5 && places.follows && places.unit == "m")
    #expect(contents.lines.map(\.name) == ["reflectance01", "left", "right", "loud"] && contents.isOfAMoment)
}

@Test func linesAlongTheSameThingAreOneChart() throws {
    let contents = BindingContents(try Told.answer(Told.routeRun), try Told.card(Told.route))
    let charts = BindingCharts.group(contents.lines)
    // Both ears together; the loud one, a thousand times as large, by itself; and the spectrum along its own axis.
    #expect(charts.map { $0.chart.lines.map(\.id) } == [["reflectance01"], ["left", "right"], ["loud"]])
    #expect(charts[0].curves.x == [380, 580, 780] && charts[0].curves.label == "Wavelength, nm" && charts[1].curves.x == [0, 1, 2] && charts[1].curves.label == "Index")
}

@Test func aColourIsShownAsAScreenTakesItAndAPictureFromItsBytes() throws {
    let contents = BindingContents(try Told.answer(Told.routeRun), try Told.card(Told.route))
    let tint = try #require(contents.readings.first { $0.name == "tintRgb" }?.colour)
    #expect(tint.x == 1 && abs(tint.y - 0.735) < 0.001 && tint.z == 0)
    #expect(contents.readings.first { $0.name == "totalCost" }?.colour == nil)
    let picture = try #require(contents.pictures.first)
    #expect(picture.width == 2 && picture.height == 1 && picture.peak == 7.25 && Array(picture.pixels) == [255, 0, 0, 255, 0, 255, 0, 255])
    // Bytes that do not fill the picture are none, and it is said that there is no picture.
    let short = BindingContents(try Told.answer(Told.routeRun.replacingOccurrences(of: "\"width\":2", with: "\"width\":3")), try Told.card(Told.route))
    #expect(short.pictures.isEmpty && short.readings.last?.name == "sky" && short.readings.last?.text == "–")
}

@Test func aPlanLooksFromWhereMostIsSeen() {
    #expect(BindingPlan.best([SIMD3(0, 0, 0), SIMD3(9, 5, 0)]) == .top && BindingPlan.best([SIMD3(0, 0, 0), SIMD3(9, 1, 6)]) == .front && BindingPlan.best([SIMD3(0, 0, 0), SIMD3(1, 9, 6)]) == .side)
}

// MARK: What is set

@MainActor @Test func onlyWhatWasChangedIsSent() throws {
    let bench = BindingBench(try Told.binding("Combat/PostureAndClash"), store: nil)
    bench.take(try Told.card(Told.clash))
    #expect(bench.request.json == (try parse(#"{"id":"Combat/PostureAndClash","along":"sideA.swingVelMps.x"}"#)) && !bench.isChanged)
    #expect(bench.value("sideA.swingVelMps.x") == .number(14) || bench.value("sideA.swingVelMps.x") == .int(14))
    bench.set("sideA.weapon", .string("Rapier"))
    // A vector goes in whole, whichever of its numbers was moved.
    bench.set([("sideA.swingVelMps.x", 9.123456789)])
    bench.set("config.stagger.guard_break_sec", .number(2))
    #expect(bench.request.json["input"] == (try parse(#"{"sideA":{"weapon":"Rapier","swingVelMps":[9.12346,0,0]}}"#)))
    #expect(bench.request.json["config"] == (try parse(#"{"stagger":{"guard_break_sec":2.0}}"#)) && bench.isChanged)
    #expect(bench.value("sideA.swingVelMps.x").doubleValue == 9.12346 && bench.value("config.stagger.guard_break_sec").doubleValue == 2)
    // A mark that is dragged keeps within the limits, and a whole number whole.
    bench.set([("sideA.bladeContactFraction", 7), ("rounds", 4.6)])
    #expect(bench.value("sideA.bladeContactFraction").doubleValue == 1 && bench.value("rounds") == .int(5))
    // Put back, nothing of it is left to send.
    for name in ["sideA.weapon", "sideA.swingVelMps", "sideA.bladeContactFraction", "rounds", "config.stagger.guard_break_sec"] { bench.set(name, .null) }
    #expect(bench.request.json["input"].isNull && bench.request.json["config"].isNull && !bench.isChanged)
}

@MainActor @Test func aSecondInputMakesAGridOfTheNumberThatIsPicked() throws {
    let bench = BindingBench(try Told.binding("Combat/PostureAndClash"), store: nil)
    bench.take(try Told.card(Told.clash))
    bench.take(try parse(Told.clashRun))
    // The first number that changes, until one is picked.
    #expect(bench.request.number == "outcome")
    bench.run(against: "sideA.bladeContactFraction")
    bench.pick("momentumANs")
    #expect(bench.request.json["against"].stringValue == "sideA.bladeContactFraction" && bench.request.json["number"].stringValue == "momentumANs")
    // Charting along the one it runs against puts the grid away.
    bench.run(along: "sideA.bladeContactFraction")
    #expect(bench.request.json["against"].isNull && bench.request.along == "sideA.bladeContactFraction")
    // A press on a vector's name goes through its numbers.
    bench.chart("clashPointCm")
    #expect(bench.request.along == "clashPointCm.x")
    bench.chart("clashPointCm")
    #expect(bench.request.along == "clashPointCm.y")
    bench.chart("sideA.weapon")
    #expect(bench.request.along == "clashPointCm.y")
}

@MainActor @Test func anAnswerIsHeldAgainstTheNext() throws {
    let bench = BindingBench(try Told.binding("Combat/PostureAndClash"), store: nil)
    bench.take(try Told.card(Told.clash))
    bench.take(try parse(Told.clashRun))
    bench.hold()
    bench.take(try parse(Told.clashRun.replacingOccurrences(of: "\"momentumANs\":75.7344", with: "\"momentumANs\":60")))
    let reading = try #require(bench.contents.readings.first { $0.name == "momentumANs" })
    #expect(bench.now(reading).doubleValue == 60 && bench.before(reading)?.doubleValue == 75.7344 && bench.held?.curves?.x.count == 5)
    bench.hold()
    #expect(bench.held == nil && bench.before(reading) == nil)
    // An answer that cannot be read is said to be one, and what is shown is still the last that could.
    bench.take(.null)
    #expect(!bench.problem.isEmpty && bench.answer != nil)
}

@MainActor @Test func aPerformanceIsReadAtTheMomentThatIsLookedAt() throws {
    let bench = BindingBench(try Told.binding("Graph/Spring", moves: true), store: nil)
    bench.take(try Told.card(Told.spring))
    bench.take(try parse(Told.springRun))
    func now(_ name: String) throws -> JSON { bench.now(try #require(bench.contents.readings.first { $0.name == name })) }
    let atTheEnd = try now("value")
    #expect(bench.length == 3 && bench.place == 3 && atTheEnd == .number(0.0615))
    bench.seek(0.021)
    // The number, the switch and the choice of that moment, each as what it is.
    let value = try now("value"), settled = try now("settled"), mode = try now("mode")
    #expect(bench.place == 1 && value == .number(0.0175) && settled == .bool(false) && mode == .string("On"))
    #expect(!bench.canChart(try #require(bench.card?.input("target"))))
    bench.last(8)
    #expect(bench.length == 8 && bench.request.json["seconds"].doubleValue == 8)
    bench.last(3)
    #expect(bench.request.json["seconds"].isNull)
}

@MainActor @Test func anInputThatChangesOverTimeStaysAsItIsSet() throws {
    let bench = BindingBench(try Told.binding("Graph/Spring", moves: true), store: nil)
    bench.take(try Told.card(Told.spring))
    #expect(bench.lanes.map(\.name) == ["target", "held"] && bench.request.json["over"].isNull)
    bench.set("target", .number(0.25))
    #expect(bench.lanes.map(\.name) == ["held"] && bench.request.json["over"]["target"].isNull && bench.request.json["over"]["held"][0]["at"].doubleValue == 1 && bench.isChanged)
    bench.set("count", .int(2))
    #expect(bench.lanes.map(\.name) == ["held"])
    // Put back, it changes over time again, and the program is left to its own.
    bench.set("target", .null)
    #expect(bench.lanes.map(\.name) == ["target", "held"] && bench.request.json["over"].isNull)
    bench.seek(1.4)
    let held = try #require(bench.lanes.last), target = try #require(bench.lanes.first)
    #expect(bench.laneValue(held) == .bool(true) && bench.laneValue(target) == .number(1) && bench.glides(target) && !bench.glides(held))
}

@Test func aNumberGlidesBetweenItsKeysAndEverythingElseKeepsTheLast() throws {
    let keys = try #require(try parse(#"[{"at":1,"value":0},{"at":3,"value":4},{"at":3,"value":10},{"at":5,"value":10}]"#).arrayValue)
    #expect([0, 1, 2, 2.999, 3, 4, 9].map { (BindingLanes.value(keys, at: $0, glides: true) * 100).rounded() / 100 } == [0, 0, 2, 4, 10, 10, 10])
    #expect([0, 2, 3].map { BindingLanes.value(keys, at: $0, glides: false) } == [0, 0, 10])
    let words = try #require(try parse(#"[{"at":0,"value":"Off"},{"at":2,"value":"Loud"}]"#).arrayValue)
    #expect(BindingLanes.value(words, at: 3, glides: false, names: ["Off", "On", "Loud"]) == 2 && BindingLanes.value([], at: 1, glides: true) == 0)
}

@Test func anEntryOfAListIsChangedAndTheOthersStay() throws {
    let list = try parse(#"[{"x":1},{"x":2}]"#)
    #expect(BindingRequest.changed(list, [.index(1), .key("x")][...], to: .int(9)) == (try parse(#"[{"x":1},{"x":9}]"#)))
    #expect(BindingRequest.changed(list, [.index(2)][...], to: (try parse(#"{"x":3}"#))) == (try parse(#"[{"x":1},{"x":2},{"x":3}]"#)))
    #expect(BindingRequest.changed(list, [.index(0)][...], to: .null) == (try parse(#"[{"x":2}]"#)))
    // There is no fifth entry to set in a list of two.
    #expect(BindingRequest.changed(list, [.index(4)][...], to: .int(1)) == list)
}

@MainActor @Test func aLongFormStartsWithWhatTheBindingIsAbout() throws {
    let card = try Told.card(Told.clash)
    #expect(BindingForm.count(card.inputs) == 6)
    let head = card.head.compactMap(card.input)
    let lists = BindingForm.parted(card.inputs, head: head, whole: false)
    // The first say which side they are of, since they stand outside it.
    #expect(lists.first.map { $0.rule["title"].stringValue } == ["Side A · Swing vel", "Side A · Blade contact fraction"])
    // The rest of that side is still there to be set, and a group with nothing left is gone.
    #expect(lists.rest.map(\.name) == ["sideA", "clashPointCm", "rounds"] && lists.rest[0].members.map(\.name) == ["sideA.weapon", "sideA.exertionLoad01"])
    #expect(BindingForm.without(["sideA.weapon", "sideA.swingVelMps", "sideA.bladeContactFraction", "sideA.exertionLoad01"], card.inputs).map(\.name) == ["clashPointCm", "rounds"])
    #expect(BindingForm.parted(card.inputs, head: head, whole: true).rest.isEmpty)
}

// MARK: Keeping the settings

@Test func changedSettingsAreKeptAsAPresetLikeAnyOther() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-keep-\(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    let workspace = Workspace(root: root), settings = ProjectSettings(workspace: workspace)
    let config = "OrraMetal/Engine/Config/Graph/spring_config.json", library = workspace.path("OrraMetal/Engine/Config/Core/preset_library_config.json")
    try FileManager.default.createDirectory(atPath: (library as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
    try #"{"schema_version":1,"default_presets_relative_dir":"Engine/Presets","manifest_filename":"preset_manifest.json","max_discovery_depth":8,"max_stack_depth":32}"#
        .write(toFile: library, atomically: true, encoding: .utf8)
    let id = try settings.savePreset("  Très soft / landing ", changing: config, ["default_omega": JSON(4.5), "schema_version": JSON(9), "nested": ["a": JSON(1)]])
    #expect(id == "Project/Tres_soft_landing")
    let found = try PresetCatalog.load(workspace)
    #expect(found.map(\.id) == [id] && found[0].title == "Très soft / landing" && found[0].modules == ["Graph/spring_config.json"] && found[0].category == "Project")
    // What it lays over the config is the changed keys and nothing else.
    #expect(try settings.readPatch(of: found[0], for: config) == ["schema_version": JSON(1), "default_omega": JSON(4.5), "nested": ["a": JSON(1)]])
    // One of the same name takes its place whole.
    try settings.savePreset("Tres soft landing", changing: config, ["default_zeta": JSON(1)])
    #expect(try PresetCatalog.load(workspace).count == 1 && settings.readPatch(of: found[0], for: config)?["default_omega"].isNull == true)
    for (name, changes) in [("...", ["a": JSON(1)]), ("Fine", [:])] as [(String, JSONObject)] {
        #expect(throws: JobError.self) { try settings.savePreset(name, changing: config, changes) }
    }
    #expect(throws: JobError.self) { try settings.savePreset("Fine", changing: "OrraMetal/Game/Config/x_config.json", ["a": JSON(1)]) }
    // Only one of the project's own is ever taken away.
    #expect(throws: JobError.self) { try settings.removePreset("Genre/Duel") }
    #expect(throws: JobError.self) { try settings.removePreset("Project/../Genre/Duel") }
    try settings.removePreset(id)
    #expect(try PresetCatalog.load(workspace).isEmpty)
}

// MARK: On a system's page

@MainActor @Test func aSystemThatIsBoundIsAtWorkOnItsPage() throws {
    let bindings = [try Told.binding("Graph/Spring", moves: true)], lab = BenchLab(owner: "rigid", title: "Rigid bodies")
    func parts(_ labs: [BenchLab], _ bindings: [SystemBinding]) -> SystemPageParts {
        SystemPageParts.choose(modules: 1, own: true, configs: 1, presets: 0, labs: labs, bindings: bindings, owners: [], connected: false, kinds: [], anatomy: .none)
    }
    #expect(parts([], []).running.isEmpty && !parts([], []).reachable)
    #expect(parts([], bindings).running == [.binding] && parts([], bindings).divided && parts([lab], bindings).running == [.lab, .binding])
}

@Test func theArrowKeysGoThroughWhatCanBeRun() {
    let stops = ["a", "b", "c"]
    #expect(SystemsWalk.next(after: nil, by: 1, along: stops) == "a" && SystemsWalk.next(after: nil, by: -1, along: stops) == "c")
    #expect(SystemsWalk.next(after: "a", by: 1, along: stops) == "b" && SystemsWalk.next(after: "c", by: 1, along: stops) == "c" && SystemsWalk.next(after: "a", by: -1, along: stops) == "a")
    // One that is no longer there starts again, and with nothing to go through there is nowhere to go.
    #expect(SystemsWalk.next(after: "gone", by: 1, along: stops) == "a" && SystemsWalk.next(after: nil, by: 1, along: []) == nil)
}

@Test func whatTheBenchIsWrittenWithIsNoLab() {
    let index = #"{"subsystems":[{"id":"Core/Config","domain":"Core","hpp":"OrraMetal/Engine/Core/Config.hpp"},{"id":"AI/Mind","domain":"AI","hpp":"OrraMetal/Engine/AI/Mind.hpp"}]}"#
    let atlas = AtlasScan.build(AtlasSources(files: [
        "OrraMetal/Engine/engine_index.json": index,
        "OrraMetal/Engine/Core/Config.hpp": "namespace engine::core { struct Config { int a = 1; }; }\n",
        "OrraMetal/Engine/AI/Mind.hpp": "namespace engine::ai { struct Mind { int a = 1; }; }\n",
        "OrraMetal/Studio/Bench/Bind.hpp": "#include \"Engine/Core/Config.hpp\"\nnamespace orra::bench { class Binding { int a = 1; }; }\n",
        "OrraMetal/Studio/Bench/Minds.hpp": "#include \"Engine/AI/Mind.hpp\"\nnamespace orra::bench { class MindsLab final : public Lab { int a = 1; }; }\n",
    ]))
    #expect(atlas.coverage(of: "subsystem:AI/Mind")?.boundByBench == true && atlas.coverage(of: "subsystem:Core/Config")?.boundByBench == false)
    #expect(atlas.edges(to: "subsystem:Core/Config", .uses).count == 1 && atlas.edges(to: "subsystem:Core/Config", .binds).isEmpty)
}

@MainActor @Test func aDraggedNumberIsTheNumberItsFiguresWrite() {
    #expect(BindingBench.rounded(9.123456789) == 9.12346 && BindingBench.rounded(-0.000123456789) == -0.000123457)
    #expect(BindingBench.rounded(123_456_789) == 123_457_000 && BindingBench.rounded(0) == 0 && BindingBench.rounded(2) == 2)
}
