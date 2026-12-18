import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

// The Runs and Resources editors: what the one field of the runs finds and in what order, what a kept build
// is called, how the tables are put under headings, and who the running game says uses a record.

/// Made-up times, on a calendar that does not depend on the machine the tests run on.
private enum EditorsFixture {
    static var calendar: Calendar {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = .gmt
        calendar.locale = Locale(identifier: "en_US_POSIX")
        return calendar
    }

    static func moment(_ year: Int, _ month: Int, _ day: Int, _ hour: Int, _ minute: Int) throws -> Date {
        try #require(calendar.date(from: DateComponents(year: year, month: month, day: day, hour: hour, minute: minute)))
    }
}

// MARK: Runs

@MainActor @Test func theFindFieldLooksThroughEveryRunAtOnce() throws {
    let now = try EditorsFixture.moment(2026, 12, 17, 9, 0)
    let jobs = [
        Job(id: "test-b", kind: "test", title: "RemoteProtocolTest", createdAt: Date(timeIntervalSince1970: 300), directory: "/tmp/b", pid: 2, state: .failed),
        Job(id: "build-a", kind: "build", title: "Build", createdAt: Date(timeIntervalSince1970: 200), directory: "/tmp/a", pid: 1, state: .succeeded),
    ]
    let batches = [TestSuiteGroup(id: "mcp", title: "Remote & MCP", description: "", suites: ["RemoteProtocolTest", "RemoteInspectTest"])]
    let films = [
        Film(path: "Previews/Remote/pace.mp4", bytes: 1, modified: Date(timeIntervalSince1970: 400)),
        Film(path: "Saved/OrraMetal/Course/street-again.mp4", bytes: 1, modified: Date(timeIntervalSince1970: 100)),
    ]
    let morning = try EditorsFixture.moment(2026, 12, 17, 7, 48)
    let eveningBefore = try EditorsFixture.moment(2026, 12, 16, 20, 35)
    let builds = [(id: "dcdd39bd4a", date: morning), (id: "21d4a82ab6", date: eveningBefore)]
    let entries = RunEntry.all(
        state: "stale", jobs: jobs, batches: batches, tests: ["ProtocolFuzzTest", "RemoteInspectTest", "RemoteProtocolTest", "WeatherTest"], films: films,
        builds: builds, now: now, calendar: EditorsFixture.calendar)
    func found(_ query: String) -> [RunsFinder.Found] { RunsFinder.find(query, in: entries) }
    func titles(_ query: String, _ part: RunEntry.Part) -> [String] { found(query).first { $0.part == part }?.entries.map(\.title) ?? [] }

    // One word is looked for in everything. Headings that answer equally well keep their usual order, and a
    // film that is only in a folder of that name comes after the things that are called by it.
    #expect(found("remote").map(\.part) == [.jobs, .batches, .tests, .films])
    #expect(titles("remote", .tests) == ["RemoteInspectTest", "RemoteProtocolTest"])
    #expect(titles("remote", .films) == ["pace"])
    // The heading with the best answer leads: a test that begins with the word, before a job that has it as its
    // second word, before a batch that only holds a test of that name.
    #expect(found("protocol").map(\.part) == [.tests, .jobs, .batches])
    #expect(titles("protocol", .tests) == ["ProtocolFuzzTest", "RemoteProtocolTest"])
    // What a thing is called decides before anything else known of it.
    #expect(found("build").map(\.part) == [.jobs, .builds])
    #expect(titles("build", .builds) == ["Now", "07:48", "16 Dec 20:35"])
    #expect(found("now").first?.entries.first?.ref == ObjectRef(.runs, "build", "now", title: "Build"))
    // A state finds what is in it: the job that failed and the test whose last run it was.
    #expect(found("failed").map(\.part) == [.jobs, .tests] && titles("failed", .tests) == ["RemoteProtocolTest"])
    // A heading's own word lists everything under it, in the order the list has it.
    #expect(found("films").map(\.part) == [.films] && titles("films", .films) == ["pace", "street-again"])
    // Every word typed must be there, in any order of capitals.
    #expect(titles("Street AGAIN", .films) == ["street-again"] && found("street protocol").isEmpty)
    // A kept build is still found by the digest it is known by, and opens under its time.
    let kept = try #require(found("dcdd").first?.entries.first)
    #expect(kept.ref.kind == "kept" && kept.ref.key == "dcdd39bd4a" && kept.title == "07:48" && kept.ref.title == "Build 17 Dec 07:48")
    #expect(found("   ").isEmpty && found("nothing-of-the-kind").isEmpty)
}

@Test func aNameIsFoundByTheWordsItIsMadeOf() {
    #expect(RunEntry.words(of: "RemoteProtocolTest") == ["remote", "protocol", "test"])
    #expect(RunEntry.words(of: "street-again") == ["street", "again"])
    #expect(RunEntry.words(of: "Core & Streaming") == ["core", "streaming"])
    #expect(RunEntry.words(of: "17 Dec 07:48") == ["17", "dec", "07", "48"] && RunEntry.words(of: "").isEmpty)
    let test = RunEntry(.tests, ObjectRef(.runs, "test", "RemoteProtocolTest", title: "RemoteProtocolTest"), title: "RemoteProtocolTest", also: "failed")
    #expect(RunsFinder.rank(test, ["remoteprotocoltest"]) == 0 && RunsFinder.rank(test, ["remote"]) == 1 && RunsFinder.rank(test, ["proto"]) == 2)
    #expect(RunsFinder.rank(test, ["otocol"]) == 3 && RunsFinder.rank(test, ["failed"]) == 4 && RunsFinder.rank(test, ["tests"]) == 4)
    #expect(RunsFinder.rank(test, ["remote", "weather"]) == nil && RunsFinder.rank(test, []) == nil)
}

@Test func aKeptBuildIsNamedByWhatSetItApart() {
    func name(_ record: BuildRecord, after earlier: BuildRecord?) -> BuildName { BuildName(record, difference: earlier.map { record.difference(from: $0) }) }
    let before = BuildRecord(
        id: "a", date: Date(timeIntervalSince1970: 0), inputs: ["x.hpp": "1", "y.hpp": "2", "old.hpp": "3", "glass.metal": "4"],
        units: ["Game/A.cpp": ["x.hpp"], "Game/Nell/Groom.cpp": ["y.hpp", "old.hpp"]], shaders: ["glass.metal"], compile: "c")
    let after = BuildRecord(
        id: "b", date: Date(timeIntervalSince1970: 10), inputs: ["x.hpp": "1", "y.hpp": "9", "new.hpp": "5", "glass.metal": "4"],
        units: ["Game/A.cpp": ["x.hpp"], "Game/Nell/Groom.cpp": ["y.hpp", "new.hpp"]], shaders: ["glass.metal"], compile: "c")
    // How many inputs differ from the build before, and the one product made from them, by its own name.
    let groom = name(after, after: before)
    #expect(groom.apart == "3 inputs · Groom")
    #expect(groom.detail == "3 inputs differ from the build before it\nmodified  y.hpp\nadded  new.hpp\nremoved  old.hpp\nRecompiled: Groom")
    // Two products are named.
    let both = BuildRecord(id: "c", date: Date(timeIntervalSince1970: 20), inputs: ["x.hpp": "8", "y.hpp": "10", "new.hpp": "5", "glass.metal": "4"], units: after.units, shaders: after.shaders, compile: "c")
    #expect(name(both, after: after).apart == "2 inputs · A, Groom" && name(both, after: after).detail.hasSuffix("Recompiled: A, Groom"))
    // More are counted, or said to be all of them, and the tooltip names them.
    let parts = ["P/One.cpp": ["shared.hpp"], "P/Two.cpp": ["shared.hpp"], "P/Three.cpp": ["shared.hpp"], "P/Four.cpp": ["own.hpp"]]
    let first = BuildRecord(id: "f", date: Date(timeIntervalSince1970: 50), inputs: ["shared.hpp": "1", "own.hpp": "1"], units: parts, shaders: [], compile: "c")
    let next = BuildRecord(id: "g", date: Date(timeIntervalSince1970: 60), inputs: ["shared.hpp": "2", "own.hpp": "1"], units: parts, shaders: [], compile: "c")
    let last = BuildRecord(id: "h", date: Date(timeIntervalSince1970: 70), inputs: ["shared.hpp": "3", "own.hpp": "2"], units: parts, shaders: [], compile: "c")
    #expect(name(next, after: first).apart == "1 input · 3 units" && name(next, after: first).detail.hasSuffix("Recompiled: One, Three, Two"))
    #expect(name(last, after: next).apart == "2 inputs · all units")
    // The shaders and the compiler's settings are products and causes of their own.
    let shaded = BuildRecord(id: "d", date: Date(timeIntervalSince1970: 30), inputs: ["x.hpp": "1", "y.hpp": "9", "new.hpp": "5", "glass.metal": "7"], units: after.units, shaders: after.shaders, compile: "d")
    #expect(name(shaded, after: after).apart == "1 input · shaders")
    #expect(name(shaded, after: after).detail.contains("The shaders are made from something that differs.") && name(shaded, after: after).detail.hasSuffix("The compiler's settings differ."))
    let retuned = BuildRecord(id: "e", date: Date(timeIntervalSince1970: 40), inputs: after.inputs, units: after.units, shaders: after.shaders, compile: "d")
    #expect(name(retuned, after: after).apart == "compiler settings")
    // Nothing set it apart, or there is nothing to hold it against.
    #expect(name(after, after: after).apart == "unchanged inputs")
    #expect(name(before, after: nil).apart == "earliest record" && name(before, after: nil).detail == "The oldest build kept, made from 4 inputs.")
    // A record that cannot be read is not given a name it has not earned.
    #expect(BuildName.unknown.apart.isEmpty && BuildName.unreadable.apart == "unreadable" && BuildName.product("OrraMetal/Game/Characters/Nell/Groom.cpp") == "Groom")
}

@Test func aKeptBuildIsHeldAgainstTheOneBeforeIt() {
    func record(_ id: String, _ digest: String) -> BuildRecord {
        BuildRecord(id: id, date: Date(timeIntervalSince1970: 0), inputs: ["x.hpp": digest], units: ["Game/A.cpp": ["x.hpp"]], shaders: [], compile: "c")
    }
    let kept = ["older": record("older", "1"), "newer": record("newer", "2")]
    let build = KeptBuild("newer", before: "older") { kept[$0] }
    #expect(build.record?.id == "newer" && build.earlier?.id == "older" && build.difference?.changed == ["x.hpp"] && build.name.apart == "1 input · A")
    let oldest = KeptBuild("older", before: nil) { kept[$0] }
    #expect(oldest.earlier == nil && oldest.difference == nil && oldest.name.apart == "earliest record")
    // The build before it is listed and its record cannot be read: what set this one apart is not known, and it
    // is not called the oldest.
    let orphan = KeptBuild("newer", before: "lost") { kept[$0] }
    #expect(orphan.record?.id == "newer" && orphan.difference == nil && orphan.name == BuildName.unknown)
    let lost = KeptBuild("lost", before: "older") { kept[$0] }
    #expect(lost.record == nil && lost.difference == nil && lost.name == BuildName.unreadable)
}

@Test func aRunIsTimedInAsFewFiguresAsPlaceIt() throws {
    let calendar = EditorsFixture.calendar
    let now = try EditorsFixture.moment(2026, 12, 17, 9, 0)
    let today = try EditorsFixture.moment(2026, 12, 17, 7, 48)
    let yesterday = try EditorsFixture.moment(2026, 12, 16, 20, 35)
    #expect(RunTime.brief(today, now: now, calendar: calendar) == "07:48" && RunTime.dated(today, now: now, calendar: calendar) == "17 Dec 07:48")
    #expect(RunTime.brief(yesterday, now: now, calendar: calendar) == "16 Dec 20:35")
    let early = try EditorsFixture.moment(2026, 12, 3, 5, 7)
    #expect(RunTime.brief(early, now: now, calendar: calendar) == "3 Dec 05:07")
    // A year that is not this one is said, and the clock is left out.
    let lastYear = try EditorsFixture.moment(2025, 12, 16, 20, 35)
    #expect(RunTime.dated(lastYear, now: now, calendar: calendar) == "16 Dec 2025" && RunTime.brief(lastYear, now: now, calendar: calendar) == "16 Dec 2025")
}

@Test func aStaleGameSaysWhatLeftItBehind() {
    // The record's two sentences, as Tools/orra provenance writes them.
    let behind = StaleReason("stale Saved/OrraMetal/Nell.o after OrraMetal/Engine/Core/Config.hpp")
    #expect(behind?.product == "Saved/OrraMetal/Nell.o" && behind?.input == "OrraMetal/Engine/Core/Config.hpp")
    #expect(StaleReason("stale Saved/OrraMetal/SaintOrra after Play Saint Orra Metal.command")?.input == "Play Saint Orra Metal.command")
    let unverified = StaleReason("unverified Runtime.o, run OrraMetal/build.sh")
    #expect(unverified?.product == "Runtime.o" && unverified?.input == nil && unverified != nil)
    #expect(StaleReason("changed during read OrraMetal/Makefile") == nil && StaleReason("stale after x") == nil && StaleReason("") == nil)

    let built = Date(timeIntervalSince1970: 0)
    let stale = BuildState(active: nil, waiting: 0, built: built, outOfDate: true, staleWhy: "stale Saved/OrraMetal/Nell.o after OrraMetal/Engine/Core/Config.hpp", changed: nil)
    #expect(stale.kind == .stale && stale.word == "stale" && stale.behind && stale.why == "Nell.o is older than OrraMetal/Engine/Core/Config.hpp")
    #expect(stale.reason?.input == "OrraMetal/Engine/Core/Config.hpp")
    // Stale by the other measure: files that are not what the last verified build read.
    var changed = BuildDifference()
    changed.changed = ["a.hpp", "b.hpp"]
    let differs = BuildState(active: nil, waiting: 0, built: built, outOfDate: false, staleWhy: "", changed: changed)
    #expect(differs.kind == .stale && differs.reason == nil && differs.why == "a.hpp and 1 more are not as the last build read them")
    changed.changed = ["a.hpp"]
    #expect(BuildState(active: nil, waiting: 0, built: built, outOfDate: false, staleWhy: "", changed: changed).why == "a.hpp is not as the last build read it")
    // Words of the record's that are not understood are passed on as they are.
    #expect(BuildState(active: nil, waiting: 0, built: built, outOfDate: true, staleWhy: "something new", changed: nil).why == "something new")
    #expect(BuildState(active: nil, waiting: 0, built: built, outOfDate: false, staleWhy: "", changed: BuildDifference()).word == "current")
    #expect(BuildState(active: nil, waiting: 0, built: nil, outOfDate: false, staleWhy: "", changed: nil).word == "not built")
    // A build in hand is what the word says, and the game is still behind until it is done.
    var job = Job(id: "build-1", kind: "build", title: "Build", createdAt: built, directory: "/tmp/x", pid: 1, state: .queued)
    let waiting = BuildState(active: job, waiting: 2, built: built, outOfDate: true, staleWhy: "stale x.o after x.hpp", changed: nil)
    #expect(waiting.word == "waiting · 2 queued" && waiting.behind && waiting.reason == nil)
    job.state = .running
    #expect(BuildState(active: job, waiting: 0, built: built, outOfDate: false, staleWhy: "", changed: nil).word == "building")
}

// MARK: Resources

@Test func tablesStandUnderWhatUsesThem() {
    let names = ["Matter", "AirGrain", "ParticleOptics", "Follow", "Fabric", "LayerTransport", "Storm", "Yew"]
    // What the records say: which record holds the uuid of which other.
    let targets: [String: ResourceStore.Target] = [
        "u-glass": ResourceStore.Target(table: "Matter", record: "Glass", graph: ""),
        "u-silk": ResourceStore.Target(table: "Fabric", record: "Silk", graph: ""),
        "u-curve": ResourceStore.Target(table: "", record: "", graph: "EffortExpression"),
    ]
    let users: [String: [ResourceStore.Link]] = [
        "u-glass": [
            ResourceStore.Link(table: "AirGrain", record: "Soot", field: "matter"), ResourceStore.Link(table: "ParticleOptics", record: "Mist", field: "matter"),
            ResourceStore.Link(table: "Matter", record: "Sleet", field: "like"),
        ],
        "u-silk": [ResourceStore.Link(table: "LayerTransport", record: "Wine", field: "fabric")],
        "u-curve": [ResourceStore.Link(table: "Follow", record: "Dancer", field: "curve")],
        "u-nowhere": [ResourceStore.Link(table: "Yew", record: "Old", field: "stray")],
    ]
    // A table that refers to itself, to a graph or to nothing is tied to no other table.
    let links = TableGroups.links(targets: targets, users: users)
    #expect(links == ["AirGrain": ["Matter"], "ParticleOptics": ["Matter"], "LayerTransport": ["Fabric"]])

    // With nothing known of the code, the records decide: those that refer to one another stand under the
    // one most referred to, and the rest under one heading.
    let alone = TableGroups.grouped(names, areas: [:], links: links)
    #expect(alone.map(\.title) == ["Fabric", "Matter", "Other"])
    #expect(alone.map(\.tables) == [["Fabric", "LayerTransport"], ["AirGrain", "Matter", "ParticleOptics"], ["Follow", "Storm", "Yew"]])
    #expect(alone[2].why.contains("what uses them in the code is not known"))

    // With the parts of the code that name a table known, a table stands under the part that names it most.
    // Two parts of one name are told apart, and what no part names falls back on its records.
    let areas: [String: [TableArea]] = [
        "Matter": [TableArea(id: "Game/Physics"), TableArea(id: "Game/Lighting")], "AirGrain": [TableArea(id: "Game/Lighting")],
        "Follow": [TableArea(id: "Game/Characters")], "Storm": [TableArea(id: "Engine/Physics")], "NoSuchTable": [TableArea(id: "Game/City")],
    ]
    let placed = TableGroups.grouped(names, areas: areas, links: links)
    #expect(placed.map(\.title) == ["Characters", "Engine · Physics", "Game · Physics", "Lighting", "Fabric", "Other"])
    #expect(placed.map(\.tables) == [["Follow"], ["Storm"], ["Matter"], ["AirGrain"], ["Fabric", "LayerTransport"], ["ParticleOptics", "Yew"]])
    #expect(placed[2].why == "Named in the sources of Game/Physics" && placed[5].why.contains("Nothing that was read of the code names these"))
    // Every table is under exactly one heading, whatever is known.
    #expect(placed.flatMap(\.tables).sorted() == names.sorted() && alone.flatMap(\.tables).sorted() == names.sorted())
    #expect(TableGroups.grouped([], areas: areas, links: links).isEmpty)
}

@MainActor @Test func theAtlasSaysWhereATableIsNamed() {
    let header = "OrraMetal/Resources/Generated/Matter.hpp"
    func node(_ kind: AtlasKind, _ name: String, _ path: String) -> AtlasNode {
        AtlasNode(id: Atlas.id(kind, name), kind: kind, name: name, qualifiedName: name, summary: "", place: AtlasPlace(path: path, line: 1))
    }
    let table = node(.resourceTable, header, header)
    let data = node(.description, "orra::resources::Matter::Data", header)
    let unused = node(.resourceTable, "OrraMetal/Resources/Generated/Follow.hpp", "OrraMetal/Resources/Generated/Follow.hpp")
    let component = node(.component, "orra::physics::Mechanical", "OrraMetal/Game/Physics/Member.hpp")
    let matter = node(.gameFile, "OrraMetal/Game/Physics/Matter.hpp", "OrraMetal/Game/Physics/Matter.hpp")
    let particles = node(.gameFile, "OrraMetal/Game/Lighting/ParticleTable.hpp", "OrraMetal/Game/Lighting/ParticleTable.hpp")
    let atlas = Atlas(
        nodes: [table, data, unused, component, matter, particles],
        edges: [
            AtlasEdge(relation: .declares, from: table.id, to: data.id, evidence: AtlasPlace(path: header, line: 6)),
            AtlasEdge(relation: .builtOn, from: component.id, to: data.id, evidence: AtlasPlace(path: "OrraMetal/Game/Physics/Member.hpp", line: 14), detail: "Instance"),
            AtlasEdge(relation: .uses, from: matter.id, to: table.id, evidence: AtlasPlace(path: "OrraMetal/Game/Physics/Matter.hpp", line: 5)),
            AtlasEdge(relation: .uses, from: particles.id, to: table.id, evidence: AtlasPlace(path: "OrraMetal/Game/Lighting/ParticleTable.hpp", line: 4)),
        ])
    let facts = TableUses.facts(in: atlas)
    // Every edge that ends at the header, or at what it declares, shows a file that names the table.
    #expect(facts["Matter"]?.sources == ["OrraMetal/Game/Lighting/ParticleTable.hpp", "OrraMetal/Game/Physics/Matter.hpp", "OrraMetal/Game/Physics/Member.hpp"])
    #expect(facts["Matter"]?.areas == [TableArea(id: "Game/Physics"), TableArea(id: "Game/Lighting")])
    #expect(facts["Matter"]?.components == ["orra::physics::Mechanical"])
    // A table nothing names is known, and has no place.
    #expect(facts["Follow"] == TableFacts())
    let uses = TableUses()
    uses.take(atlas)
    #expect(uses.areas["Matter"]?.first?.title == "Physics" && uses.areas["Follow"] == nil && uses.known.count == 2)
    #expect(TableUses.area(of: "OrraMetal/Game/Foo.hpp") == TableArea(id: "Game") && TableUses.area(of: "Makefile") == nil)
    #expect(TableUses.area(of: "AliceSlop/Source/AliceSlop/OrraResources/Fittings.h") == TableArea(id: "AliceSlop/Source"))
}

@Test func aRecordIsUsedByTheEntitiesBuiltOnIt() {
    // The game's own answers, in the form OrraMetal/Engine/Remote/Inspect.hpp gives them.
    func member(_ name: String, _ uuid: String?) -> JSON {
        var mechanical: JSON = ["type": "physics::Mechanical", "fields": [:]]
        if let uuid { mechanical["resource"] = ["uuid": .string(uuid), "family": "Matter"] }
        return ["alive": true, "kind": "member", "name": .string(name), "components": [["type": "Placement", "fields": [:]], mechanical]]
    }
    func row(_ id: String, _ name: String) -> JSON { ["id": .string(id), "kind": "member", "name": .string(name), "components": ["Placement", "physics::Mechanical"]] }
    let gone: JSON = ["alive": false, "kind": "", "name": "", "components": []]

    var use = ResourceUse()
    use.take(types: ["types": [["name": "physics::Mechanical", "count": 5], ["name": "Placement", "count": 9], ["name": "gas::Lantern", "count": 0]]])
    // A type nothing carries cannot be asked about, and one that has not been read is still to be sampled.
    #expect(use.unsampled == ["Placement", "physics::Mechanical"] && use.components(on: "Matter").isEmpty)
    // One entity says which table its type is built on, and is the sample for every type it carries.
    use.sample(member("Limestone member", "u-limestone"))
    #expect(use.unsampled.isEmpty && use.components(on: "Matter") == ["physics::Mechanical"] && use.components(on: "Follow").isEmpty)
    // A sample that died before it was read teaches nothing: the type is asked about again, and until then no
    // table is said to be unused.
    var unsure = ResourceUse()
    unsure.take(types: ["types": [["name": "gas::Lantern", "count": 2]]])
    unsure.sample(gone)
    #expect(unsure.unsampled == ["gas::Lantern"] && unsure.rows(.known, table: "Governor", uuid: "u-lamp").map(\.value) == ["asking"])
    #expect(use.carriers(of: "Matter") == 5)

    // Three of five carriers were read; one of those had gone by the time it was asked about.
    let read: [(summary: JSON, detail: JSON)] = [
        (summary: row("7:1", "Limestone member"), detail: member("Limestone member", "u-limestone")),
        (summary: row("8:1", "Iron member"), detail: member("Iron member", "u-iron")),
        (summary: row("9:2", "Glass member"), detail: gone),
        (summary: row("10:1", "Limestone member"), detail: member("Limestone member", "u-limestone")),
    ]
    use.take(carriers: 5, of: "physics::Mechanical", read: read)
    #expect(use.users(of: "u-limestone", table: "Matter").map(\.entity) == ["7:1", "10:1"])
    #expect(use.users(of: "u-iron", table: "Matter").map(\.name) == ["Iron member"])
    #expect(use.users(of: "u-nobody", table: "Matter").isEmpty && use.users(of: "", table: "Matter").isEmpty && use.users(of: "u-iron", table: "Follow").isEmpty)
    let covered = use.coverage(of: "Matter")
    #expect(covered.read == 3 && covered.carriers == 5)

    // With the game stopped, one word and nothing else.
    let stopped = use.rows(.stopped, table: "Matter", uuid: "u-limestone")
    #expect(stopped.count == 1 && stopped[0].label == "Game" && stopped[0].value == "offline" && stopped[0].group == "Used by")
    #expect(use.rows(.asking, table: "Matter", uuid: nil).map(\.value) == ["asking"] && use.rows(.unpublished, table: "Matter", uuid: nil).map(\.value) == ["not published"])
    // Running: the component built on the table, then the entities built on the record, each a link. What
    // was not read is said, and not counted as if it had been.
    let partly = use.rows(.known, table: "Matter", uuid: "u-limestone")
    #expect(partly.map(\.label) == ["Component", "Entities", "7:1", "10:1"])
    #expect(partly[0].kind == .reference(ObjectRef(.scene, "component", "physics::Mechanical", title: "Physics · Mechanical")))
    #expect(partly[1].value == "2 of the first 3" && partly[1].help.contains("5 entities carry the component"))
    #expect(partly[2].kind == .reference(ObjectRef(.scene, "entity", "7:1", title: "Limestone member")))
    // With every carrier read there is nothing to qualify, and a record nothing is built on says so.
    use.take(carriers: 3, of: "physics::Mechanical", read: read)
    #expect(use.rows(.known, table: "Matter", uuid: "u-limestone").map(\.label) == ["Component", "7:1", "10:1"])
    #expect(use.rows(.known, table: "Matter", uuid: "u-nobody").map(\.value) == [.null, "none"])
    // The table as a whole: its component and how many entities carry it.
    let whole = use.rows(.known, table: "Matter", uuid: nil)
    #expect(whole.map(\.label) == ["Component", "Entities"] && whole[1].value.intValue == 5)
    // A table no component is built on, as far as the game shows.
    #expect(use.rows(.known, table: "Follow", uuid: "u-dancer").map(\.value) == ["none"])
    // When there are many, their number, and the first of them by name.
    let crowd = (1...45).map { index in (summary: row("\(index):1", "Limestone member"), detail: member("Limestone member", "u-limestone")) }
    use.take(carriers: 45, of: "physics::Mechanical", read: crowd)
    let many = use.rows(.known, table: "Matter", uuid: "u-limestone")
    #expect(many.count == 2 + ResourceUse.listed && many[1].label == "Entities" && many[1].value.intValue == 45 && many[2].label == "1:1")
}

@Test func aRecordIsTiedToTheRecordsItNamesAndThatNameIt() {
    let matter = ResourceStore.Table(
        name: "Matter", path: "OrraMetal/Resources/Matter.json", fields: [ResourceStore.Field(name: "densityKgM3", type: "float")], records: 2, about: "",
        protected: false, blocked: "", issue: "")
    let grain = ResourceStore.Table(
        name: "AirGrain", path: "OrraMetal/Resources/AirGrain.json",
        fields: [
            ResourceStore.Field(name: "matter", type: "uuid"), ResourceStore.Field(name: "curve", type: "uuid"), ResourceStore.Field(name: "stray", type: "uuid"),
            ResourceStore.Field(name: "radiusUm", type: "float"),
        ], records: 1, about: "", protected: false, blocked: "", issue: "")
    let tables = [matter, grain]
    let targets: [String: ResourceStore.Target] = [
        "u-glass": ResourceStore.Target(table: "Matter", record: "Glass", graph: ""), "u-curve": ResourceStore.Target(table: "", record: "", graph: "EffortExpression"),
        "u-lost": ResourceStore.Target(table: "Removed", record: "Thing", graph: ""),
    ]
    #expect(ResourceRelations.link(to: "u-glass", targets: targets, tables: tables) == ObjectRef(.resources, "record", "OrraMetal/Resources/Matter.json#Glass", title: "Matter.Glass"))
    #expect(ResourceRelations.link(to: "u-curve", targets: targets, tables: tables) == ObjectRef(.graphs, "graph", "OrraMetal/Game/Graphs/EffortExpression.json", title: "EffortExpression"))
    #expect(ResourceRelations.link(to: "u-lost", targets: targets, tables: tables) == nil && ResourceRelations.link(to: "u-gone", targets: targets, tables: tables) == nil)

    // What it refers to: only its uuid fields, each a link where the uuid leads somewhere. One that leads
    // nowhere is shown as written, to be typed over where the table may be changed.
    let soot: JSON = ["id": "Soot", "uuid": "u-soot", "values": ["matter": "u-glass", "curve": "u-curve", "stray": "u-gone", "radiusUm": 2.5]]
    let named = ResourceRelations.refersTo(soot, of: grain, targets: targets, tables: tables, editable: true)
    #expect(named.map(\.id) == ["values.matter", "values.curve", "values.stray"] && named.allSatisfy { $0.group == "Refers to" })
    #expect(named[0].kind == .reference(ObjectRef(.resources, "record", "OrraMetal/Resources/Matter.json#Glass", title: "Matter.Glass")) && !named[0].editable)
    #expect(named[2].kind == .text && named[2].editable && named[2].value == "u-gone")
    #expect(ResourceRelations.refersTo(soot, of: grain, targets: targets, tables: tables, editable: false)[2].editable == false)
    #expect(ResourceRelations.refersTo(soot, of: matter, targets: targets, tables: tables, editable: true).isEmpty)

    // What refers to it: each a link, with their number first when there are more than are listed. A record
    // of a table that is no longer there is left out.
    let users: [String: [ResourceStore.Link]] = [
        "u-glass": [
            ResourceStore.Link(table: "AirGrain", record: "Soot", field: "matter"), ResourceStore.Link(table: "Removed", record: "Thing", field: "of"),
            ResourceStore.Link(table: "AirGrain", record: "Ash", field: "matter"), ResourceStore.Link(table: "AirGrain", record: "Dust", field: "matter"),
        ]
    ]
    let naming = ResourceRelations.referredBy("u-glass", users: users, tables: tables)
    #expect(naming.map(\.label) == ["Matter", "Matter", "Matter"] && naming.allSatisfy { $0.group == "Referred to by" })
    #expect(naming[0].kind == .reference(ObjectRef(.resources, "record", "OrraMetal/Resources/AirGrain.json#Soot", title: "AirGrain.Soot")))
    let counted = ResourceRelations.referredBy("u-glass", users: users, tables: tables, limit: 2)
    #expect(counted.map(\.label) == ["Records", "Matter", "Matter"] && counted[0].value.intValue == 3)
    #expect(ResourceRelations.referredBy("u-nobody", users: users, tables: tables).isEmpty)

    // The same between whole tables.
    let links: [String: Set<String>] = ["AirGrain": ["Matter"]]
    let around = ResourceRelations.neighbours(of: "Matter", links: links, tables: tables)
    #expect(around.map(\.group) == ["Referred to by"] && around[0].kind == .reference(ObjectRef(.resources, "table", "OrraMetal/Resources/AirGrain.json", title: "AirGrain")))
    #expect(ResourceRelations.neighbours(of: "AirGrain", links: links, tables: tables).map(\.group) == ["Refers to"])
}
