import Foundation
import Testing

@testable import OrraKit

/// The build's record answers whether the game on disk is what the tree would build now. These are its own
/// sentences, as Tools/orra provenance prints them.
@Test func theRecordSaysWhichInputLeftTheGameBehind() {
    let current = Workspace.Freshness(status: 0, output: "4be0c1\n")
    #expect(current.current == true)
    #expect(current.why.isEmpty)

    let stale = Workspace.Freshness(status: 1, output: "Saint Orra build rejected — stale Saved/OrraMetal/Nell.o after OrraMetal/Engine/Core/Config.hpp\n")
    #expect(stale.current == false)
    #expect(stale.why == "stale Saved/OrraMetal/Nell.o after OrraMetal/Engine/Core/Config.hpp")

    let unverified = Workspace.Freshness(status: 1, output: "Saint Orra build rejected — unverified Runtime.o, run OrraMetal/build.sh\n")
    #expect(unverified.current == false)
    #expect(unverified.why.hasPrefix("unverified Runtime.o"))
}

/// A file saved while the record was reading says nothing about the game, so nothing is claimed.
@Test func aQuestionThatCouldNotBeAskedIsNotAnAnswer() {
    let busy = Workspace.Freshness(status: 1, output: "Saint Orra build rejected — changed during read OrraMetal/Game/Runtime/Runtime.mm\n")
    #expect(busy.current == nil)
    #expect(busy.why.isEmpty)

    let unreadable = Workspace.Freshness(status: 1, output: "Saint Orra build rejected — unreadable input, malformed dependency or record failure\n")
    #expect(unreadable.current == nil)

    let silent = Workspace.Freshness(status: 127, output: "")
    #expect(silent.current == nil)
}
