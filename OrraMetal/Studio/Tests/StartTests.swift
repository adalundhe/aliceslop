import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

/// Where and when the next session starts, as the map and the day under it say.

@MainActor private func runs() throws -> RunsModel {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-start-" + UUID().uuidString)
    try FileManager.default.createDirectory(at: root, withIntermediateDirectories: true)
    return RunsModel(workspace: Workspace(root: root))
}

@MainActor @Test func aPlaceOnTheMapIsWhereTheNextSessionStarts() throws {
    let runs = try runs()
    runs.play(review: false)
    runs.start(at: 12)
    // Only a review session can be started elsewhere, so a place asks for one.
    #expect(runs.options.site == 12 && runs.options.review && runs.options.problem() == nil)
    #expect(runs.options.arguments.contains("--site") && runs.options.arguments.contains("12") && runs.options.arguments.contains("--review"))
    runs.start(at: nil)
    #expect(runs.options.site == nil && !runs.options.arguments.contains("--site"))
    // It is kept, so the next window starts the same session.
    runs.start(at: 3)
    #expect(RunsModel(workspace: runs.workspace).options.site == 3)
}

@MainActor @Test func theDayUnderTheMapIsWhenItStarts() throws {
    let runs = try runs()
    runs.start(atSeconds: 2340.4)
    #expect(runs.options.climate == 2340 && runs.options.problem() == nil)
    // The end of the day is inside what the game takes, and the beginning of it is what the game does by itself.
    runs.start(atSeconds: CityClock.day + 40)
    #expect(runs.options.climate == Int(CityClock.day) - 1 && runs.options.problem() == nil)
    runs.start(atSeconds: 0.2)
    #expect(runs.options.climate == nil && !runs.options.arguments.contains("--climate"))
}

@MainActor @Test func aCampaignGoesOnFromWhereItWasSaved() throws {
    let runs = try runs()
    runs.start(at: 4)
    runs.start(atSeconds: 900)
    runs.options.inspect = "normals"
    runs.play(review: false)
    // The game refuses a campaign that is told where, when or what to look at.
    #expect(runs.options.site == nil && runs.options.climate == nil && runs.options.inspect == nil && runs.options.problem() == nil)
    #expect(!runs.options.arguments.contains("--review"))
}

@Test func placesAreReadAsTheGameTellsThem() {
    let told: JSON = ["current": "Bell Street", "places": [
        ["place": 0, "name": "Bell Street", "kind": "place", "position": [1200, -400, 10], "district": "Flower Station"],
        ["place": 11, "name": "The Rook", "kind": "encounter"], ["name": "No number"],
    ]]
    let places = Place.read(told)
    #expect(places.map(\.id) == [0, 11] && places[0].metres == SIMD2(12, -4) && places[0].district == "Flower Station")
    #expect(places[1].metres == nil && places[1].kind == "encounter")
    #expect(Place.read(.null).isEmpty)
}

@Test func theFoldSaysHowManyOptionsAreSet() {
    var options = LaunchOptions()
    options.studio = true
    #expect(options.set == 0)
    options.width = 1920
    options.rays = "off"
    // Where and when are not among them: they are on the page itself.
    options.site = 4
    options.climate = 900
    #expect(options.set == 2)
}
