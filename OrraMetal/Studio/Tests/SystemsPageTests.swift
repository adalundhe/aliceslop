import AppKit
import Foundation
import SwiftUI
import Testing

@testable import OrraKit
@testable import OrraStudioUI

// MARK: Finding anything

/// A made-up catalogue: a domain, a part, three modules, a lab, a guide with a section, and a preset.
private let catalogue: [Findable] = {
    func thing(_ kind: Findable.Kind, _ title: String, more: String = "") -> Findable {
        Findable(kind, title, more: more, ref: ObjectRef(.systems, "\(kind)", title, title: title))
    }
    return [
        thing(.system, "Physics"),
        thing(.part, "Rigid · Frontier"),
        thing(.module, "ParallelSolver", more: "The general rigid solver for piles and props"),
        thing(.module, "TgsSoftCcdSolver", more: "Soft contact, stacks and fast shots"),
        thing(.module, "Joints", more: "Constraints between rigid bodies"),
        thing(.lab, "Rigid bodies", more: "the soft-contact solver: stacks and piles"),
        thing(.guide, "Rigid Body Dynamics"),
        thing(.section, "The parallel solver"),
        thing(.preset, "Precision 120 Hz Rigid & Featherstone Articulated Solver", more: "physics precision"),
    ]
}()

@Test func aNameIsReadAsItsWords() {
    #expect(SystemsFinder.words("TgsSoftCcdSolver") == ["tgs", "soft", "ccd", "solver"])
    #expect(SystemsFinder.words("Rigid · Frontier") == ["rigid", "frontier"])
    #expect(SystemsFinder.words("max_clients-2") == ["max", "clients", "2"])
    // What is typed is parted at spaces and underscores, and nothing typed asks for nothing.
    #expect(SystemsFinder.Query("Max_Clients  now").words == ["max", "clients", "now"])
    #expect(SystemsFinder.Query("   ").isEmpty)
}

@Test func whatAnswersBestComesFirstAndTheSortsFollowTheirBest() {
    let rigid = SystemsFinder.find("rigid", among: catalogue)
    // A name that starts with the word, then a name with a word that starts with it, then a mention.
    #expect(rigid.map(\.heading) == ["Systems", "Labs", "Guides", "Presets"])
    // In one sort the better answer leads, and of two mentions the shorter name.
    #expect(rigid[0].found.map(\.title) == ["Rigid · Frontier", "Joints", "ParallelSolver"])

    let solver = SystemsFinder.find("solver", among: catalogue)
    // The lab only mentions a solver, so its sort comes after those that are named for one.
    #expect(solver.map(\.heading) == ["Systems", "Guides", "Presets", "Labs"])
    #expect(solver[0].found.map(\.title) == ["ParallelSolver", "TgsSoftCcdSolver"])
}

@Test func aNameIsFoundHoweverItsWordsAreTyped() {
    func rank(_ typed: String) -> Int? { SystemsFinder.rank(catalogue[2], for: SystemsFinder.Query(typed)) }
    #expect(rank("ParallelSolver") == 0)
    #expect(rank("parallel solver") == 0)
    #expect(rank("parallel_sol") == 1)
    #expect(rank("sol par") == 2)
    #expect(rank("olver") == 3)
    #expect(rank("solver piles") == 4)
    #expect(rank("solver cloth") == nil)
    // Typed as one word it is that module and no section that only holds the two words apart.
    #expect(SystemsFinder.find("parallelsolver", among: catalogue).map(\.heading) == ["Systems"])
    #expect(SystemsFinder.find("parallel solver", among: catalogue).map(\.heading) == ["Systems", "Guides"])
}

@Test func whatIsNowhereIsNotFound() {
    #expect(SystemsFinder.find("nothing of the kind", among: catalogue).isEmpty)
    // Every word has to be there, and a space alone asks for nothing.
    #expect(SystemsFinder.find("rigid cloth", among: catalogue).isEmpty)
    #expect(SystemsFinder.find("  ", among: catalogue).isEmpty && SystemsFinder.find("", among: catalogue).isEmpty)
}

@Test func aPresetTypedInFullIsNotBehindOneThatOnlyMentionsIt() {
    func preset(_ title: String, more: String = "") -> Findable { Findable(.preset, title, more: more, ref: ObjectRef(.systems, "preset", title, title: title)) }
    let presets = [preset("Cloth Precision"), preset("Rigid 120 Hz Precise"), preset("Rigid 240 Hz"), preset("Snow", more: "rigid packs")]
    // Only the last two of these change anything the game reads.
    let reach = ["Rigid 240 Hz": 1, "Snow": 2]
    // The exact one leads although it changes nothing here.
    #expect(PresetOffers.find("rigid 120 hz precise", among: presets, reach: reach).map(\.title) == ["Rigid 120 Hz Precise"])
    // Of two that answer equally well the one that reaches the game leads, and a mention comes after both.
    #expect(PresetOffers.find("rigid", among: presets, reach: reach).map(\.title) == ["Rigid 240 Hz", "Rigid 120 Hz Precise", "Snow"])
    #expect(PresetOffers.find("precis", among: presets, reach: reach).map(\.title) == ["Cloth Precision", "Rigid 120 Hz Precise"])
    #expect(PresetOffers.find("", among: presets, reach: reach).isEmpty)
}

// MARK: A selection on a system's page

@Test func aThingPickedOutOnAPageKeepsThePage() {
    let page = ObjectRef(.systems, "module", "OrraMetal/Engine/Audio/Foley.hpp", title: "Foley")
    // The page alone.
    let alone = SystemSelection.parts(of: page)
    #expect(alone?.kind == "module" && alone?.key == page.key && alone?.detail == nil)
    // A declaration, whose id has colons of its own, and a preset, whose id has slashes.
    let event = SystemDetail.declaration("event:engine::audio::FoleyEvent").ref(on: page, title: "FoleyEvent")
    let found = SystemSelection.parts(of: event)
    #expect(found?.kind == "module" && found?.key == page.key)
    #expect(found?.detail == .declaration("event:engine::audio::FoleyEvent"))
    #expect(event.title == "FoleyEvent" && event.kind == "detail")
    let preset = SystemDetail.preset("Subsystems/Physics/Rigid_120Hz").ref(on: ObjectRef(.systems, "part", "Engine/Physics/Rigid/Frontier", title: "Rigid · Frontier"), title: "Rigid 120 Hz")
    #expect(SystemSelection.parts(of: preset)?.kind == "part")
    #expect(SystemSelection.parts(of: preset)?.key == "Engine/Physics/Rigid/Frontier")
    #expect(SystemSelection.parts(of: preset)?.detail == .preset("Subsystems/Physics/Rigid_120Hz"))
    // What is not written that way is not read as one, and another editor's selection is not a system's.
    #expect(SystemDetail("declaration") == nil && SystemDetail("colour:red") == nil && SystemDetail("module:") == nil)
    #expect(SystemSelection.parts(of: ObjectRef(.systems, "detail", "module:x", title: "")) == nil)
    #expect(SystemSelection.parts(of: ObjectRef(.graphs, "graph", "x", title: "")) == nil)
}

@Test func aPageKnowsTheFolderItsFilesAreIn() {
    func domain(_ layer: String, _ name: String, _ directories: [String]) -> SystemSubject {
        .domain(SystemsStore.Group(layer: layer, name: name, areas: directories.map { SystemsStore.Area(layer: layer, directory: $0, count: 1, live: 0) }))
    }
    #expect(domain("Engine", "Physics", ["Physics", "Physics/Rigid"]).folder == "OrraMetal/Engine/Physics")
    // The files at the top of a layer are a domain named after it, and have no folder of that name.
    #expect(domain("Game", "Game", [""]).folder == "OrraMetal/Game")
}

@Test func aFrontierPartStandsBesideItsDefault() {
    let directories = ["Physics", "Physics/Rigid", "Physics/Rigid/Frontier", "Physics/Frontier", "Camera", "Camera/CinemaFrontier", "Audio", "World/Weather/Frontier"]
    let beside = SystemsStore.counterpart(of: "Physics/Rigid/Frontier", among: directories)
    #expect(beside?.directory == "Physics/Rigid" && beside?.frontier == false)
    let frontier = SystemsStore.counterpart(of: "Physics/Rigid", among: directories)
    #expect(frontier?.directory == "Physics/Rigid/Frontier" && frontier?.frontier == true)
    // Only the folder directly under it, and a folder whose name ends the same way counts.
    #expect(SystemsStore.counterpart(of: "Physics", among: directories)?.directory == "Physics/Frontier")
    #expect(SystemsStore.counterpart(of: "Camera", among: directories)?.directory == "Camera/CinemaFrontier")
    #expect(SystemsStore.counterpart(of: "Audio", among: directories) == nil)
    // A Frontier folder whose parent holds no modules of its own has nothing to stand beside.
    #expect(SystemsStore.counterpart(of: "World/Weather/Frontier", among: directories) == nil)
}

// MARK: Chips

@Test func aChipIsAWordOrTwoAndItsSentenceIsItsTooltip() {
    func words(_ state: SystemState) -> [String] { state.chips.map(\.text) }
    // A domain the game has some of, whose settings no recent session read.
    #expect(words(SystemState(count: 46, live: 14, configs: 33, read: 0, readingKnown: true)) == ["compiled", "config unused"])
    // An opt-in part that is not in the game and has no settings.
    #expect(words(SystemState(count: 3, optIn: true)) == ["opt-in", "not compiled"])
    // Settings the game reads, and settings nothing can speak for.
    #expect(words(SystemState(live: 1, configs: 1, read: 1, readingKnown: true)) == ["compiled", "config loaded"])
    #expect(words(SystemState(live: 1, configs: 1)) == ["compiled", "no record"])
    // A game that keeps its launch settings, and a change that was not written.
    let troubled = SystemState(live: 1, configs: 1, read: 1, readingKnown: true, keepsLaunchSettings: true, problem: "The disk is full.")
    #expect(words(troubled) == ["compiled", "config loaded", "relaunch", "save failed"])
    #expect(troubled.chips.last?.help == "The disk is full." && troubled.chips.last?.tone == .red)
    for state in [SystemState(count: 46, live: 14, configs: 33, readingKnown: true), SystemState(count: 3, optIn: true), troubled, SystemState(configs: 2, read: 1, readingKnown: true)] {
        for chip in state.chips {
            #expect(chip.text.split(separator: " ").count <= 3, "\(chip.text) is more than a word or two")
            #expect(chip.help.count > chip.text.count, "\(chip.text) explains nothing")
        }
    }
    // The count is in the sentence, never in the chip.
    #expect(SystemState(count: 46, live: 14).chips[0].help.contains("14 of 46"))
}

// MARK: The parts of a page, from the atlas and from what runs

private func module(_ id: String, purpose: String = "") -> SystemModule {
    let parts = id.split(separator: "/").map(String.init)
    let path = "OrraMetal/Engine/\(id).hpp"
    return SystemModule(
        path: path, layer: "Engine", directory: parts.dropLast().joined(separator: "/"), name: parts.last ?? id, files: [path], lines: 1, purpose: purpose, config: nil,
        tests: [], live: false, read: false)
}

private func subsystem(_ id: String) -> AtlasNode {
    let path = "OrraMetal/Engine/\(id).hpp"
    return AtlasNode(
        id: Atlas.id(.subsystem, id), kind: .subsystem, name: id, qualifiedName: path, summary: "", place: AtlasPlace(path: path, line: 1),
        attributes: [Atlas.Attribute.header: path, Atlas.Attribute.domain: String(id.split(separator: "/").first ?? "")])
}

private func declared(_ kind: AtlasKind, _ name: String, by owner: AtlasNode, summary: String = "", members: [AtlasMember] = []) -> AtlasNode {
    AtlasNode(
        id: Atlas.id(kind, "engine::" + name), kind: kind, name: name, qualifiedName: "engine::" + name, summary: summary, place: AtlasPlace(path: owner.place.path, line: 12),
        members: members, attributes: [Atlas.Attribute.owner: owner.id])
}

private func tie(_ relation: AtlasRelation, _ from: AtlasNode, _ to: AtlasNode, _ detail: String = "") -> AtlasEdge {
    AtlasEdge(relation: relation, from: from.id, to: to.id, evidence: AtlasPlace(path: from.place.path, line: 1), detail: detail)
}

/// A made-up engine of three subsystems. Show declares a description, a component, a config and an event it
/// emits; Mixer hears that event and includes Show; ShowFrontier builds on Show; and a stage system binds Show.
private struct MadeUp {
    let show = subsystem("Camera/Show"), mixer = subsystem("Audio/Mixer"), frontier = subsystem("Camera/Frontier/ShowFrontier")
    let zone: AtlasNode, marker: AtlasNode, entered: AtlasNode, config: AtlasNode
    let stage = AtlasNode(
        id: Atlas.id(.stageSystem, "OrraMetal/Studio/Stage/Show.hpp"), kind: .stageSystem, name: "Show", qualifiedName: "OrraMetal/Studio/Stage/Show.hpp", summary: "",
        place: AtlasPlace(path: "OrraMetal/Studio/Stage/Show.hpp", line: 1))
    let asked: SystemAtlas
    let showModule = module("Camera/Show", purpose: "Zones that drive a show."), mixerModule = module("Audio/Mixer"), frontierModule = module("Camera/Frontier/ShowFrontier")

    init() {
        zone = declared(.description, "ZoneDesc", by: show, members: [AtlasMember(name: "featherMarginCm", type: "float", defaultValue: "25.0f", unit: "Cm", comment: "How far the edge fades.", line: 14)])
        marker = declared(.component, "ShowMarker", by: show)
        entered = declared(.event, "ZoneEntered", by: show, summary: "Something crossed into a zone.")
        config = declared(.config, "ShowConfig", by: show, members: [AtlasMember(name: "featherMarginCm", type: "float", comment: "How far the edge fades.", line: 20, key: "feather_margin_cm", range: "[0, 500]")])
        let atlas = Atlas(
            nodes: [show, mixer, frontier, zone, marker, entered, config, stage],
            edges: [
                tie(.declares, show, zone), tie(.declares, show, marker), tie(.declares, show, entered), tie(.declares, show, config),
                tie(.emits, show, entered, "tryPublish<T>"), tie(.drains, mixer, entered, "EventCursor<T>"), tie(.uses, mixer, show), tie(.binds, stage, show),
                tie(.buildsOn, frontier, show),
            ])
        asked = SystemAtlas(atlas: atlas, modules: [showModule, mixerModule, frontierModule])
    }
}

@Test func theAtlasSaysWhatASystemIsMadeOfAndWhomItTalksTo() {
    let engine = MadeUp()
    let show = engine.asked.anatomy(of: [engine.showModule])
    #expect(show.cards == [.components, .data, .events, .usedBy])
    // Each with how much data it holds. A component without any is there for its type alone.
    #expect(show.rows[.components]?.map(\.name) == ["ShowMarker"] && show.rows[.components]?.first?.note == "tag")
    #expect(show.rows[.data]?.map(\.name) == ["ZoneDesc"] && show.rows[.data]?.first?.note == "1 field")
    #expect(show.rows[.data]?.first?.target == .declaration(engine.zone.id))
    // The event it emits, with how many consume it; and the one that uses it, as a link to that system.
    let event = show.rows[.events]?.first
    #expect(show.rows[.events]?.count == 1 && event?.name == "ZoneEntered" && event?.note == "1 consumer" && event?.way == .out && event?.alone == false)
    #expect(show.rows[.usedBy]?.first?.name == "Mixer")
    #expect(show.rows[.usedBy]?.first?.target == .system(ObjectRef(.systems, "module", engine.mixerModule.path, title: "Mixer")))
    // From the other end the same event is consumed, and the system that emits it is used.
    let mixer = engine.asked.anatomy(of: [engine.mixerModule])
    #expect(mixer.cards == [.events, .uses])
    #expect(mixer.rows[.events]?.first?.note == "1 emitter" && mixer.rows[.events]?.first?.way == .into && mixer.rows[.uses]?.first?.name == "Show")
    // A page that holds both names nobody outside it.
    let both = engine.asked.anatomy(of: [engine.showModule, engine.mixerModule])
    #expect(both.rows[.events]?.first?.note == "internal" && both.rows[.events]?.first?.way == .both && (both.rows[.uses] ?? []).isEmpty)
    // With no atlas nothing is said, and nothing is made up.
    let none = SystemAtlas(atlas: nil, modules: [engine.showModule])
    #expect(none.anatomy(of: [engine.showModule]) == SystemAnatomy.none && none.coverage(of: [engine.showModule]) == nil && none.problems.isEmpty)
}

@Test func whatASystemOnlyDeclaresGoesNeitherWay() {
    // Bus declares an event and a message. Speaker emits the event, Hearer consumes it, and Hearer's component receives the message.
    let bus = subsystem("Core/Bus"), speaker = subsystem("AI/Speaker"), hearer = subsystem("AI/Hearer")
    let alert = declared(.event, "Alert", by: bus), ask = declared(.message, "Ask", by: bus), ear = declared(.component, "Ear", by: hearer)
    let atlas = Atlas(
        nodes: [bus, speaker, hearer, alert, ask, ear],
        edges: [tie(.declares, bus, alert), tie(.declares, bus, ask), tie(.declares, hearer, ear), tie(.emits, speaker, alert), tie(.drains, hearer, alert), tie(.answers, ear, ask, "Receivers")])
    let modules = [module("Core/Bus"), module("AI/Speaker"), module("AI/Hearer")]
    let asked = SystemAtlas(atlas: atlas, modules: modules)
    // What it declares for others is its own to show, and no source shows it emitting, consuming or receiving any.
    let own = asked.anatomy(of: [modules[0]])
    #expect(own.cards == [.messages, .events] && own.rows[.messages]?.map(\.name) == ["Ask"] && own.rows[.messages]?.first?.note == "1 receiver")
    #expect(own.rows[.events]?.map(\.name) == ["Alert"] && own.rows[.events]?.first?.way == nil && own.rows[.events]?.first?.alone == false)
    #expect(own.rows[.events]?.first?.summary.contains("Emitted by 1 system, consumed by 1 system") == true)
    // The ones that do something with it say which way it goes.
    #expect(asked.anatomy(of: [modules[1]]).rows[.events]?.first?.way == .out)
    let listening = asked.anatomy(of: [modules[2]])
    #expect(listening.cards == [.components, .messages, .events] && listening.rows[.messages]?.map(\.name) == ["Ask"])
    #expect(listening.rows[.events]?.first?.way == .into)
    #expect(asked.wiring(of: [modules[0]], named: "Bus") == nil)
}

@Test func aStageKindBelongsToTheHeaderWithMoreOfItsOwnersKinds() {
    // Both declare a struct called Rule. Only Show declares the other kind the owner "show" has.
    let show = subsystem("Core/Show"), trigger = subsystem("AI/Trigger")
    let zone = declared(.description, "Zone", by: show), rule = declared(.description, "Rule", by: show)
    let other = AtlasNode(
        id: "description:ai::Rule", kind: .description, name: "Rule", qualifiedName: "ai::Rule", summary: "", place: AtlasPlace(path: trigger.place.path, line: 3),
        attributes: [Atlas.Attribute.owner: trigger.id])
    let modules = [module("Core/Show"), module("AI/Trigger")]
    let asked = SystemAtlas(atlas: Atlas(nodes: [show, trigger, zone, rule, other], edges: [tie(.declares, show, zone), tie(.declares, show, rule), tie(.declares, trigger, other)]), modules: modules)
    func kind(_ name: String, _ owner: String, _ type: String) -> StageKind? {
        StageKind(JSON(pairs: ["kind": .string(name), "owner": .string(owner), "role": "thing", "type": .string(type), "rules": .object(JSONObject())]))
    }
    let kinds = [kind("show.zone", "show", "Zone"), kind("show.rule", "show", "Rule"), kind("people.rule", "people", "Rule"), kind("world.ground", "world", "Ground")].compactMap { $0 }
    #expect(asked.kinds(kinds, addedBy: [modules[0]]).map(\.kind) == ["show.zone", "show.rule"])
    // Nothing settles whose the second rule is, and no engine header declares a Ground, so neither is claimed.
    #expect(asked.kinds(kinds, addedBy: [modules[1]]).isEmpty)
}

@Test func twoDomainsOfOneNameAreToldApart() {
    // The engine and the game both have a Physics, and both use Units.
    let units = subsystem("Core/Units"), solver = subsystem("Physics/Solver")
    let path = "OrraMetal/Game/Physics/Glass.hpp"
    let glass = AtlasNode(id: Atlas.id(.gameFile, path), kind: .gameFile, name: "Glass.hpp", qualifiedName: path, summary: "", place: AtlasPlace(path: path, line: 1))
    let game = SystemModule(path: path, layer: "Game", directory: "Physics", name: "Glass", files: [path], lines: 1, purpose: "", config: nil, tests: [], live: true, read: false)
    let modules = [module("Core/Units"), module("Core/Other"), module("Physics/Solver"), game]
    let asked = SystemAtlas(atlas: Atlas(nodes: [units, solver, glass], edges: [tie(.uses, solver, units), tie(.uses, glass, units)]), modules: modules)
    #expect(asked.anatomy(of: [modules[0], modules[1]]).rows[.usedBy]?.map(\.name) == ["Engine · Physics", "Game · Physics"])
    // One module's page names them one by one.
    #expect(asked.anatomy(of: [modules[0]]).rows[.usedBy]?.map(\.name) == ["Glass", "Solver"])
}

@Test func aResourceTableIsNotLostAmongTheDomains() {
    let units = subsystem("Core/Units"), street = subsystem("World/Street")
    let path = "OrraMetal/Resources/Generated/Lamps.h"
    let lamps = AtlasNode(id: Atlas.id(.resourceTable, path), kind: .resourceTable, name: "Lamps.h", qualifiedName: path, summary: "", place: AtlasPlace(path: path, line: 1))
    let modules = [module("World/Street"), module("World/Road"), module("Core/Units")]
    let asked = SystemAtlas(atlas: Atlas(nodes: [units, street, lamps], edges: [tie(.uses, street, units), tie(.uses, street, lamps)]), modules: modules)
    // It is no module, so it has a row of its own, on a page of several modules and on the page of one.
    let wide = asked.anatomy(of: [modules[0], modules[1]]).rows[.uses] ?? []
    #expect(wide.map(\.name) == ["Core", "Lamps"] && wide.map(\.note) == ["1 module", ""])
    #expect(wide.last?.target == .declaration(lamps.id))
    #expect(asked.anatomy(of: [modules[0]]).rows[.uses]?.map(\.name) == ["Lamps", "Units"])
}

@Test func aDeclarationHasItsMembersAndWhoeverIsAtTheOtherEnd() throws {
    let engine = MadeUp()
    let event = try #require(engine.asked.declaration(engine.entered.id))
    #expect(event.kind == "event" && event.name == "ZoneEntered" && event.file == engine.showModule.path && event.line == 12)
    #expect(event.parties.map(\.role) == ["Declared by", "Emitted by", "Consumed by"])
    let hearer = try #require(event.parties.last)
    #expect(hearer.title == "Mixer" && hearer.how == "EventCursor<T>")
    #expect(hearer.ref == ObjectRef(.systems, "module", engine.mixerModule.path, title: "Mixer"))
    // A member carries its type, its default as written, and its unit as Studio writes units.
    let zone = try #require(engine.asked.declaration(engine.zone.id))
    #expect(zone.members == [SystemDeclaration.Member(name: "featherMarginCm", type: "float", unit: "cm", usual: "25.0f", comment: "How far the edge fades.")])
    // A setting is explained by the declaration of the field its key is read into.
    #expect(engine.asked.notes(on: engine.showModule)["feather_margin_cm"] == SystemAtlas.Note(about: "How far the edge fades.  ·  float", range: "[0, 500]"))
    #expect(engine.asked.declaration("event:engine::Missing") == nil)
}

@Test func aSettingIsExplainedOnlyByItsOwnDeclaration() {
    let clash = subsystem("Combat/Clash")
    let config = declared(.config, "ClashConfig", by: clash, members: [
        AtlasMember(name: "enabled", type: "bool", comment: "Whether blades meet.", line: 1, key: "enabled"),
        AtlasMember(name: "hitstop.enabled", type: "bool", comment: "Whether time is held.", line: 2, key: "enabled"),
        AtlasMember(name: "sparks.enabled", type: "bool", comment: "Whether sparks fly.", line: 3, key: "enabled"),
        AtlasMember(name: "hitstop.maxDurationSec", type: "float", comment: "The longest hold.", line: 4, key: "max_duration_sec"),
    ])
    let asked = SystemAtlas(atlas: Atlas(nodes: [clash, config], edges: [tie(.declares, clash, config)]), modules: [module("Combat/Clash")])
    let notes = asked.notes(on: module("Combat/Clash"))
    #expect(notes["enabled"]?.about == "Whether blades meet.  ·  bool")
    #expect(notes["/max_duration_sec"]?.about == "The longest hold.  ·  float")
    // Two objects have an "enabled", and nothing says which comment is whose.
    #expect(notes["/enabled"] == nil && notes.count == 2)
}

@Test func theAtlasSaysWhatStudioBindsAndWhatStandsBeside() {
    let engine = MadeUp()
    let kind = StageKind(JSON(pairs: ["kind": "show.zone", "owner": "show", "role": "zone", "type": "ZoneDesc", "rules": .object(JSONObject())]))
    let other = StageKind(JSON(pairs: ["kind": "light.key", "owner": "light", "role": "light", "type": "StudioLightDesc", "rules": .object(JSONObject())]))
    let kinds = [kind, other].compactMap { $0 }
    // A kind is a system's when the system declares the struct the kind is, and a stage system binds it.
    #expect(engine.asked.kinds(kinds, addedBy: [engine.showModule]).map(\.kind) == ["show.zone"])
    #expect(engine.asked.kinds(kinds, addedBy: [engine.mixerModule]).isEmpty)
    #expect(engine.asked.stageSystems(binding: [engine.showModule]) == ["Show"] && engine.asked.stageSystems(binding: [engine.mixerModule]).isEmpty)
    #expect(!engine.asked.benchBinds([engine.showModule]))
    #expect(engine.asked.coverage(of: [engine.showModule, engine.mixerModule]) == SystemCoverage(count: 2, inGame: 0, labs: 0, staged: 1, guides: 0, tests: 0))
    // A Frontier subsystem builds on its default, and the default knows its Frontier.
    let beside = engine.asked.counterparts(of: engine.showModule)
    #expect(beside?.frontier == true && beside?.modules == [engine.frontierModule])
    let under = engine.asked.counterparts(of: engine.frontierModule)
    #expect(under?.frontier == false && under?.modules == [engine.showModule])
    #expect(engine.asked.counterparts(of: engine.mixerModule) == nil)
}

@Test func aLabIsOnThePageOfEverythingItRuns() {
    // The weather lab names Weather, and its header includes Thunder as well. The bench's own header includes Protocol.
    let weather = subsystem("World/Weather"), thunder = subsystem("World/Thunder"), protocols = subsystem("Remote/Protocol"), lens = subsystem("Camera/Lens"), film = subsystem("Camera/Film")
    func header(_ name: String) -> AtlasNode {
        let path = "OrraMetal/Studio/Bench/\(name).hpp"
        return AtlasNode(id: Atlas.id(.benchLab, path), kind: .benchLab, name: name + ".hpp", qualifiedName: path, summary: "", place: AtlasPlace(path: path, line: 1))
    }
    let sky = header("Weather"), bench = header("Bench"), optics = header("Lens"), stock = header("Film")
    let atlas = Atlas(
        nodes: [weather, thunder, protocols, lens, film, sky, bench, optics, stock],
        edges: [tie(.binds, sky, weather), tie(.binds, sky, thunder), tie(.binds, bench, protocols), tie(.binds, optics, lens), tie(.binds, stock, lens), tie(.binds, stock, film)])
    let modules = ["World/Weather", "World/Thunder", "Remote/Protocol", "Camera/Lens", "Camera/Film"].map { module($0) }
    let labs = [
        BenchLab(owner: "weather", title: "Weather", module: modules[0].path), BenchLab(owner: "lens", title: "Optical bench", module: modules[3].path),
        BenchLab(owner: "cooker", title: "Cooker", module: "Cooker"),
    ]
    let asked = SystemAtlas(atlas: atlas, modules: modules)
    func running(_ module: SystemModule) -> [String] { asked.labs(labs, running: [module]).map(\.owner) }
    #expect(running(modules[0]) == ["weather"] && running(modules[1]) == ["weather"])
    // What the bench itself is built on is run by no lab, and a lab that names no module of the tree is tied to none.
    #expect(running(modules[2]).isEmpty)
    // Two headers include the lens, so which of them is the lens lab's cannot be told: it keeps the module it names and no more.
    #expect(running(modules[3]) == ["lens"] && running(modules[4]).isEmpty)
    // Before the atlas has been read a lab is still on the page of the module it names.
    #expect(SystemAtlas(atlas: nil, modules: modules).labs(labs, running: [modules[0]]).map(\.owner) == ["weather"])
    #expect(SystemAtlas(atlas: nil, modules: modules).labs(labs, running: [modules[1]]).isEmpty)
}

@MainActor @Test func aPagesPartsAreChosenFromWhatIsKnownOfTheSystem() {
    let engine = MadeUp()
    // Nothing reaches it: the page says so, and is one pane.
    let bare = SystemPageParts.choose(modules: 3, own: false, configs: 0, presets: 0, labs: [], owners: [], connected: false, kinds: [], anatomy: .none)
    #expect(bare.running.isEmpty && !bare.reachable && !bare.divided && bare.modules && !bare.dials && !bare.presets && bare.anatomy.isEmpty)

    // A bench lab runs one of its modules.
    let lab = BenchLab(owner: "rigid", title: "Rigid bodies", module: "OrraMetal/Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp")
    let onBench = SystemPageParts.choose(modules: 1, own: true, configs: 1, presets: 4, labs: [lab], owners: [], connected: false, kinds: [], anatomy: .none)
    #expect(onBench.running == [.lab] && onBench.divided && onBench.dials && onBench.presets)
    // One module's own page lists no modules.
    #expect(!onBench.modules)

    // The game publishes for it: live while it runs, and said to be stopped when it does not.
    let reads = LiveOwner(name: "physics", reads: [MethodInfo(name: "physics.get", summary: "", access: "read", params: .null)], setter: nil, actions: [])
    #expect(SystemPageParts.choose(modules: 2, own: false, configs: 0, presets: 0, labs: [], owners: [reads], connected: true, kinds: [], anatomy: .none).running == [.live])
    #expect(SystemPageParts.choose(modules: 2, own: false, configs: 0, presets: 0, labs: [], owners: [reads], connected: false, kinds: [], anatomy: .none).running == [.stopped])
    // One that only answers when it is told about what has nothing a page can show by itself.
    let told = MethodInfo(name: "debug.draw", summary: "", access: "write", params: JSON(pairs: ["properties": ["shape": ["type": "string"]], "required": ["shape"]]))
    let mute = LiveOwner(name: "debug", reads: [], setter: nil, actions: [told])
    #expect(!SystemPageParts.shows(mute))
    #expect(SystemPageParts.choose(modules: 2, own: false, configs: 0, presets: 0, labs: [], owners: [mute], connected: true, kinds: [], anatomy: .none).running.isEmpty)

    // A stage system binds it and the atlas knows what it declares: the stage, its anatomy and its wiring.
    let kinds = [StageKind(JSON(pairs: ["kind": "show.zone", "owner": "show", "role": "zone", "type": "ZoneDesc", "rules": .object(JSONObject())]))].compactMap { $0 }
    let staged = SystemPageParts.choose(
        modules: 1, own: true, configs: 0, presets: 0, labs: [], owners: [], connected: false, kinds: engine.asked.kinds(kinds, addedBy: [engine.showModule]),
        stageSystems: engine.asked.stageSystems(binding: [engine.showModule]), anatomy: engine.asked.anatomy(of: [engine.showModule]),
        wiring: engine.asked.wiring(of: [engine.showModule], named: "Show"))
    #expect(staged.running == [.stage] && staged.anatomy == [.components, .data, .events, .usedBy] && staged.wiring && staged.divided)
    // Bound by a stage system that adds no kind of its own, it is still within reach.
    #expect(SystemPageParts.choose(modules: 1, own: true, configs: 0, presets: 0, labs: [], owners: [], connected: false, kinds: [], stageSystems: ["Show"], anatomy: .none).reachable)
    // Everything at once, in the order it is shown.
    let all = SystemPageParts.choose(modules: 4, own: false, configs: 2, presets: 1, labs: [lab], owners: [reads], connected: true, kinds: kinds, anatomy: .none)
    #expect(all.running == [.lab, .live, .stage])
}

// MARK: Wiring

@Test func aWiringPictureIsSmallAndSaysHowManyMore() throws {
    let engine = MadeUp()
    let wiring = try #require(engine.asked.wiring(of: [engine.showModule], named: "Show"))
    #expect(wiring.hearers == [SystemWiring.Party(title: "Mixer", events: ["ZoneEntered"])] && wiring.sources.isEmpty && wiring.count == 1)
    #expect(engine.asked.wiring(of: [engine.mixerModule], named: "Mixer")?.sources.first?.title == "Show")
    // A system nobody hears, and that hears nobody, has no picture.
    #expect(engine.asked.wiring(of: [engine.frontierModule], named: "ShowFrontier") == nil)

    // Seven hear it and one is heard, with five events on its line: five are drawn and three named.
    let many = SystemWiring(
        name: "Solver \"A\"", hearers: (1...7).map { SystemWiring.Party(title: "Hearer\($0)", events: ["Contact"]) },
        sources: [SystemWiring.Party(title: "Input|Pad", events: ["A", "B", "C", "D", "E"])])
    let text = many.flowchart
    #expect(text.contains("2 more") && text.contains("+2 more") && !text.contains("Hearer6"))
    // It is a flowchart the guides' own diagram view reads: the system, one source, five hearers and the rest.
    guard case .flow(let flow)? = Diagram.parse(text) else {
        Issue.record("the wiring is not a flowchart the diagram view reads")
        return
    }
    #expect(flow.horizontal && flow.nodes.count == 8 && flow.links.count == 7)
    #expect(flow.nodes.first { $0.id == "me" }?.title == "Solver 'A'")
    #expect(flow.nodes.first { $0.id == "in0" }?.title == "Input/Pad")
    #expect(flow.links.first { $0.from == "in0" }?.label == "A\nB\nC\n+2 more")
    #expect(flow.links.filter { $0.from == "me" && $0.label == "Contact" }.count == 5)
}

// MARK: Cards

@Test func aCardGoesUnderTheShortestColumn() {
    // Two columns of 245 fit in 500. The tall card keeps the first to itself and the short ones share the second.
    let placed = CardColumns.places([270, 60, 90, 60], in: 500, least: 230, spacing: 10)
    #expect(placed.frames.map(\.minX) == [0, 255, 255, 255])
    #expect(placed.frames.map(\.minY) == [0, 0, 70, 170] && placed.frames.allSatisfy { $0.width == 245 })
    #expect(placed.height == 270)
    // A width with room for less than one card still has one column, and no cards come to nothing.
    #expect(CardColumns.columns(in: 120, least: 230, spacing: 10).count == 1)
    #expect(CardColumns.columns(in: 230, least: 230, spacing: 10).count == 1 && CardColumns.columns(in: 470, least: 230, spacing: 10).count == 2)
    #expect(CardColumns.places([], in: 500, least: 230, spacing: 10).height == 0)
}

// MARK: The front page

@Test func theManualIsFiledByTrackAndTheNotesByWhatTheyAreAbout() {
    func guide(_ path: String, _ group: String) -> Guide { Guide(path: path, title: (path as NSString).lastPathComponent, group: group, headings: []) }
    let guides = [
        guide(GuideCatalog.root + "/README.md", "Manual"), guide(GuideCatalog.root + "/Physics/Rigid/Rigid.md", "Physics/Rigid"),
        guide(GuideCatalog.root + "/Core/Config.md", "Core"), guide(GuideCatalog.root + "/Physics/Fluids/Fluids.md", "Physics/Fluids"),
        guide("OrraMetal/Game/City/Plan.md", "Game · City"), guide("OrraMetal/Game/City/Light.md", "Game · City"),
    ]
    let tracks = GuideTracks.of(guides)
    #expect(tracks.map(\.name) == ["Manual", "Physics", "Core"])
    #expect(tracks[1].guides.map(\.title) == ["Rigid.md", "Fluids.md"])
    let notes = GuideTracks.notes(guides)
    #expect(notes.map(\.name) == ["Game · City"] && notes[0].guides.count == 2)
}

// MARK: Found from the top of the window

/// The search at the top reaches what the sources declare, and each result leads to the page of the system that
/// declares it, with the declaration picked out.
@Test func whatTheEngineDeclaresIsFoundByItsName() throws {
    let engine = MadeUp()
    let event = try #require(engine.asked.found("ZoneEntered").first)
    #expect(event.title == "ZoneEntered" && event.rank == 0)
    #expect(event.kind == "Event · Show")
    #expect(event.ref.kind == "detail" && event.ref.key.contains("ZoneEntered"))

    // A member of a struct is found by its own name and says whose it is.
    let member = try #require(engine.asked.found("featherMarginCm").first { $0.title.hasPrefix("ZoneDesc") })
    #expect(member.title == "ZoneDesc.featherMarginCm")
    // The same member of a config is a setting, which the search of settings finds with its value.
    #expect(!engine.asked.found("featherMarginCm").contains { $0.kind.hasPrefix("Config") })
    #expect(engine.asked.found("ShowConfig").first?.kind == "Config · Show")

    // Files and subsystems are found as pages, and not a second time here.
    #expect(engine.asked.found("Mixer").isEmpty)
    #expect(engine.asked.found("").isEmpty)
    #expect(SystemAtlas(atlas: nil, modules: []).found("ZoneEntered").isEmpty)
}

// MARK: Words

/// What nobody consumes, emits or receives is marked: it may be meant so, and it may be a wire never connected.
@Test func whatHasNobodyAtItsOtherEndIsMarked() {
    let bus = subsystem("Core/Bus"), speaker = subsystem("AI/Speaker")
    let shout = declared(.event, "Shout", by: speaker), idle = declared(.event, "Idle", by: bus), ask = declared(.message, "Ask", by: bus)
    let atlas = Atlas(nodes: [bus, speaker, shout, idle, ask], edges: [tie(.declares, speaker, shout), tie(.declares, bus, idle), tie(.declares, bus, ask), tie(.emits, speaker, shout)])
    let modules = [module("Core/Bus"), module("AI/Speaker")]
    let asked = SystemAtlas(atlas: atlas, modules: modules)
    let emitted = asked.anatomy(of: [modules[1]]).rows[.events]?.first
    #expect(emitted?.note == "no consumers" && emitted?.alone == true && emitted?.way == .out)
    let own = asked.anatomy(of: [modules[0]])
    #expect(own.rows[.events]?.first?.note == "unused" && own.rows[.events]?.first?.alone == true)
    #expect(own.rows[.messages]?.first?.note == "no receivers" && own.rows[.messages]?.first?.alone == true)
}

@Test func aTypeIsNamedWithoutItsNamespaces() {
    #expect(SystemAtlas.bare("rigid::RigidContactEvent") == "RigidContactEvent")
    #expect(SystemAtlas.bare("engine::ai::Senses") == "Senses")
    // A type inside a type keeps the outer one, which is half of what it is called.
    #expect(SystemAtlas.bare("engine::Show::Zone") == "Show::Zone")
    #expect(SystemAtlas.bare("ZoneEntered") == "ZoneEntered" && SystemAtlas.bare("lower::case") == "case")
    // Two of one name on one card are told apart by what would otherwise be left out.
    let show = subsystem("Core/Show")
    func event(_ space: String, _ name: String) -> AtlasNode {
        AtlasNode(id: "event:\(space)::\(name)", kind: .event, name: "\(space)::\(name)", qualifiedName: "engine::\(space)::\(name)", summary: "",
            place: AtlasPlace(path: show.place.path, line: 3), attributes: [Atlas.Attribute.owner: show.id])
    }
    let first = event("left", "Contact"), second = event("right", "Contact"), alone = event("left", "Ended")
    let asked = SystemAtlas(atlas: Atlas(nodes: [show, first, second, alone], edges: [tie(.declares, show, first), tie(.declares, show, second), tie(.declares, show, alone)]), modules: [module("Core/Show")])
    #expect(asked.anatomy(of: [module("Core/Show")]).rows[.events]?.map(\.name) == ["left::Contact", "right::Contact", "Ended"])
}

/// One entity the lists do not hold is still known by what the game tells of it alone.
@Test func anEntityOutsideTheListsIsKnownByItself() {
    let told: JSON = ["id": "812:3", "kind": "prop", "name": "Crate", "components": [["type": "physics::Mechanical"], ["type": "Motion"]]]
    let crate = EntitySummary(detail: told, id: "812:3")
    #expect(crate?.name == "Crate" && crate?.components == ["physics::Mechanical", "Motion"])
    #expect(EntitySummary(detail: told, id: "812:4") == nil && EntitySummary(detail: .null, id: "812:3") == nil)
}

/// AppKit says of every field by itself that Return ended the typing in it, which is what gives the keys back to the
/// game. This holds it to that for the fields SwiftUI makes.
@MainActor @Test func everyFieldSaysWhenReturnEndsTheTyping() throws {
    _ = NSApplication.shared
    var said: [Int] = []
    let watch = NotificationCenter.default.addObserver(forName: NSControl.textDidEndEditingNotification, object: nil, queue: nil) { note in
        said.append((note.userInfo?["NSTextMovement"] as? Int) ?? -1)
    }
    defer { NotificationCenter.default.removeObserver(watch) }
    let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 300, height: 60), styleMask: [.titled], backing: .buffered, defer: true)
    window.isReleasedWhenClosed = false
    window.contentView = NSHostingView(rootView: TextField("", text: .constant("12")).textFieldStyle(.plain).frame(width: 200, height: 24))
    window.contentView?.layoutSubtreeIfNeeded()
    func field(in view: NSView) -> NSTextField? { (view as? NSTextField) ?? view.subviews.lazy.compactMap(field(in:)).first }
    let text = try #require(window.contentView.flatMap(field(in:)))
    #expect(window.makeFirstResponder(text))
    let editor = try #require(text.currentEditor() as? NSTextView)
    editor.insertNewline(nil)
    #expect(said.contains(NSTextMovement.return.rawValue))
}
