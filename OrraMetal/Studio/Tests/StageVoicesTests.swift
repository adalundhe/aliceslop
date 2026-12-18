import Foundation
import Testing

@testable import OrraKit

/// The helper names the system that made each thing happen, and times each system's steps.
@Test func whatHappenedIsPutDownToTheSystemThatRaisedIt() throws {
    let reply = try JSON.parse(Data("""
        {"frames": 3, "seconds": 0.1, "rate": 30,
         "things": {},
         "events": [{"frame": 1, "kind": "signal", "thing": "corner", "from": "People"},
                    {"frame": 1, "kind": "rule", "thing": "swell", "text": "Music", "from": "Show"},
                    {"frame": 2, "kind": "try", "thing": "clock"}],
         "systems": [{"name": "People", "micros": 120, "peakMicros": 60}, {"name": "Show", "micros": 4200, "peakMicros": 2000}, {"name": ""}],
         "faults": []}
        """.utf8))
    let performance = try #require(StagePerformance(reply))
    #expect(performance.events.map(\.from) == ["People", "Show", ""])
    #expect(performance.systems.map(\.name) == ["People", "Show"])
    #expect(performance.systems[1].micros == 4200)
    #expect(performance.systems[1].peakMicros == 2000)
    // Two events alike but for who raised them are two events.
    let first = StagePerformance.Happening(frame: 1, kind: "rule", thing: "a", text: "", from: "Show")
    let second = StagePerformance.Happening(frame: 1, kind: "rule", thing: "a", text: "", from: "Lights")
    #expect(first.id != second.id)
}

/// A host that says neither is still read: nothing is put down to anyone, and no system is listed.
@Test func anOlderHelperSaysNothingOfWhoSpoke() throws {
    let reply = try JSON.parse(Data(#"{"frames": 2, "seconds": 0.1, "rate": 30, "things": {}, "events": [{"frame": 0, "kind": "cue", "thing": "go"}], "faults": []}"#.utf8))
    let performance = try #require(StagePerformance(reply))
    #expect(performance.events.first?.from == "")
    #expect(performance.systems.isEmpty)
}

@Test func aStepsTimeIsSaidInTheUnitThatFitsIt() {
    #expect(StagePerformance.Voice.spoken(micros: 38) == "38 µs")
    #expect(StagePerformance.Voice.spoken(micros: 999.4) == "999 µs")
    #expect(StagePerformance.Voice.spoken(micros: 1_400) == "1.4 ms")
    #expect(StagePerformance.Voice.spoken(micros: 42_000) == "42 ms")
    #expect(StagePerformance.Voice.spoken(micros: 2_100_000) == "2.1 s")
}

/// A system says what the happenings it raises are, and the timeline words them from that alone.
@Test func aHappeningIsWordedByTheSystemThatRaisesIt() throws {
    let reply = try JSON.parse(Data("""
        {"frames": 2, "seconds": 0.1, "rate": 30, "things": {}, "events": [], "faults": [],
         "sayings": {"arrive": {"reads": "arrived at", "sort": "reach"}, "leave": {"reads": "left", "sort": "where", "ends": "enter"}}}
        """.utf8))
    let performance = try #require(StagePerformance(reply))
    #expect(performance.sayings["arrive"] == StagePerformance.Saying(reads: "arrived at", sort: "reach"))
    #expect(performance.sayings["leave"]?.ends == "enter")
    #expect(performance.sayings["cue"] == nil)
}
