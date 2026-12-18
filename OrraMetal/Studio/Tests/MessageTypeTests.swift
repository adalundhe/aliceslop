import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

/// The game describes its typed messages; Studio reads who answers each and what an entity can be asked.
@Test func aMessageIsAnsweredByItsReceiversInTheirOrder() throws {
    let entry = try JSON.parse(Data("""
        {"name": "physics::Push", "summary": "Pushes a body.", "kind": "closed",
         "receivers": [{"name": "physics::Mechanical", "described": true}, {"name": "physics::Motion", "described": true}],
         "requireAll": true, "reply": "orra::physics::PushGrant", "error": "orra::physics::MotionFault",
         "services": "orra::physics::MechanicsSpace", "method": "physics.push"}
        """.utf8))
    let push = try #require(MessageType(entry))
    #expect(push.closed)
    #expect(push.receivers.map(\.name) == ["physics::Mechanical", "physics::Motion"])
    #expect(push.method == "physics.push")
    #expect(push.title == "Physics · Push")
    // It asks for every receiver: an entity with one of the two cannot answer.
    #expect(push.answered(by: ["physics::Mechanical", "physics::Motion", "Placement"]))
    #expect(!push.answered(by: ["physics::Mechanical"]))
    #expect(!push.answered(by: []))
}

@Test func oneReceiverIsEnoughUnlessAllAreAskedFor() throws {
    let entry = try JSON.parse(Data(#"{"name": "physics::Detach", "kind": "closed", "receivers": [{"name": "physics::Mechanical", "described": true}, {"name": "orra::fabric::Worn", "described": false}], "requireAll": false}"#.utf8))
    let detach = try #require(MessageType(entry))
    #expect(detach.answered(by: ["physics::Mechanical"]))
    #expect(!detach.answered(by: ["Placement"]))
    #expect(detach.receivers[1].described == false)
    #expect(detach.method.isEmpty)
}

@Test func aMessageWithoutANameIsNotOne() throws {
    #expect(MessageType(try JSON.parse(Data(#"{"summary": "nameless"}"#.utf8))) == nil)
}

@Test func aMessageMadeFromAPatternNamesWhatItWasMadeFor() {
    #expect(MessageType.title("physics::ObservePose<physics::WornFrame>") == "Physics · Observe pose · Worn frame")
    #expect(MessageType.title("Vary") == "Vary")
    #expect(MessageType.title("physics::light_transfer::Quench") == "Light transfer · Quench")
}
