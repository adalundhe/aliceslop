import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

// What the engine says of its own shape, taken from where it says it: the dead wires of the field bus from its own
// auditor, the studios that hand a module to a game from the engine index, and what is opt-in from the names of its
// folders.

// MARK: Dead wires

/// The MCP server's answer to `wiring`, recorded with the velocity port switched off in the bus's config and cut short.
private let wiringAnswer = """
    {
      "format": "json",
      "healthy": false,
      "audit": {
        "schema_version": 1,
        "auditor_enabled": true,
        "healthy": false,
        "nodes": [
          {"id": "OrraEngine", "label": "OrraEngine Aggregate Root", "kind": "Studio", "active": true, "has_explicit_arbiter": true, "healthy": true, "defect_kinds": []},
          {"id": "pfb.velocity_pressure", "label": "PhysicalFieldBus::VelocityAndPressure", "kind": "PhysicalFieldBusPort", "active": false, "has_explicit_arbiter": true, "healthy": false, "defect_kinds": ["OrphanedProducer", "StarvedConsumer"]},
          {"id": "PhysicsStudio", "label": "PhysicsStudio", "kind": "Studio", "active": true, "has_explicit_arbiter": true, "healthy": false, "defect_kinds": ["OrphanedProducer"]},
          {"id": "AudioStudio", "label": "AudioStudio", "kind": "Studio", "active": true, "has_explicit_arbiter": true, "healthy": false, "defect_kinds": ["StarvedConsumer"]}
        ],
        "edges": [],
        "defects": [
          {"kind": "OrphanedProducer", "severity": "Warning", "channel_name": "pfb.velocity_pressure", "node_ids": ["PhysicsStudio", "pfb.velocity_pressure"], "edge_indices": [4], "cycle_path": [], "measured_loop_gain": 0, "producer_unit": "m/s", "consumer_unit": "", "message": "Active producer 'PhysicsStudio' writes channel 'pfb.velocity_pressure' into inactive/unregistered sink 'pfb.velocity_pressure'", "remediation": "Activate target node 'pfb.velocity_pressure' or remove dead wire."},
          {"kind": "StarvedConsumer", "severity": "Error", "channel_name": "pfb.velocity_pressure", "node_ids": ["pfb.velocity_pressure", "AudioStudio"], "edge_indices": [7], "cycle_path": [], "measured_loop_gain": 0, "producer_unit": "", "consumer_unit": "m/s", "message": "Active consumer 'AudioStudio' reads channel 'pfb.velocity_pressure' from inactive/unregistered source 'pfb.velocity_pressure'", "remediation": "Activate source node 'pfb.velocity_pressure' or connect an active producer."}
        ]
      },
      "findings": []
    }
    """

@Test func theAuditorsReportSaysWhichWiresAreDead() throws {
    let wires = try WiringAudit.read(try JSON.parse(wiringAnswer)).get().deadWires
    #expect(wires.map(\.kind) == ["OrphanedProducer", "StarvedConsumer"] && wires.allSatisfy { $0.port == "pfb.velocity_pressure" })
    // The systems at the ends, without the port between them, whichever end it is.
    #expect(wires.map(\.systems) == [["PhysicsStudio"], ["AudioStudio"]])
    #expect(wires[0].message.hasPrefix("Active producer 'PhysicsStudio'") && wires[0].fix.hasPrefix("Activate target node"))
}

@Test func anAuditThatWasNotMadeIsNotACleanOne() throws {
    var answer = try JSON.parse(wiringAnswer)
    func words(_ answer: JSON) -> String? {
        guard case .failure(let why) = WiringAudit.read(answer) else { return nil }
        return why.message
    }
    #expect(words(answer) == nil)
    // One with nothing wrong is clean.
    answer["audit"]["defects"] = []
    #expect(try WiringAudit.read(answer).get().deadWires.isEmpty)
    // One that was switched off found nothing because it did not look.
    answer["audit"]["auditor_enabled"] = false
    #expect(words(answer)?.contains("switched off") == true)
    // The server's older answer had no audit in it, and one with a defect written another way is not half read.
    #expect(words(["format": "json", "studios": []])?.contains("form") == true)
    var changed = try JSON.parse(wiringAnswer)
    changed["audit"]["defects"] = [["kind": "OrphanedProducer", "channel": "pfb.velocity_pressure"]]
    #expect(words(changed)?.contains("form") == true)
}

/// A bus with two ports, the two studios the auditor names, and a wind that is on both ports and is named by nobody.
private struct Bus {
    let atlas = Atlas.ofHeaders([
        "Core/FieldBus": """
            namespace engine::fields {
            class VelocityAndPressurePort {};
            class ThermalPort {};
            class FieldBus {
            public:
                VelocityAndPressurePort& velocityPressure() noexcept { return velocity_; }
                ThermalPort& thermalPhase() noexcept { return thermal_; }
            };
            }
            """,
        "API/PhysicsStudio": "namespace engine::api { inline void join( fields::FieldBus& bus ) { bus.velocityPressure().registerProducer( nullptr ); } }\n",
        "API/AudioStudio": "namespace engine::api { class AudioStudio {}; }\n",
        "Physics/Wind": "namespace engine::physics { inline void blow( fields::FieldBus& bus ) { bus.velocityPressure().splat(); bus.thermalPhase().splat(); } }\n",
    ])
    let modules = ["Core/FieldBus", "API/PhysicsStudio", "API/AudioStudio", "Physics/Wind"].map { id -> SystemModule in
        let parts = id.split(separator: "/").map(String.init), path = "OrraMetal/Engine/\(id).hpp"
        return SystemModule(path: path, layer: "Engine", directory: parts[0], name: parts[1], files: [path], lines: 1, purpose: "", config: nil, tests: [], live: false, read: false)
    }

    func fields(of index: Int, _ audit: Result<WiringAudit, RemoteError>?) -> SystemAnatomy {
        SystemAtlas(atlas: atlas, modules: modules, audit: audit).anatomy(of: [modules[index]])
    }
}

private extension Atlas {
    /// The atlas of some headers, each of them a subsystem of an index that hooks every one to the field bus.
    static func ofHeaders(_ headers: [String: String]) -> Atlas {
        let subsystems = headers.keys.sorted().map { id in
            JSON(pairs: ["id": .string(id), "domain": .string(String(id.prefix { $0 != "/" })), "hpp": .string("OrraMetal/Engine/\(id).hpp"), "hooks": ["FieldBus"], "tests": []])
        }
        var files = ["OrraMetal/Engine/engine_index.json": JSON(pairs: ["subsystems": .array(subsystems)]).serialized()]
        for (id, text) in headers { files["OrraMetal/Engine/\(id).hpp"] = text }
        return AtlasScan.build(AtlasSources(files: files))
    }
}

@Test func aDeadWireStandsOnItsPortOnThePageOfEachSystemItNames() throws {
    let bus = Bus(), audit = WiringAudit.read(try JSON.parse(wiringAnswer))
    func faults(_ index: Int) -> [String: String] {
        Dictionary(uniqueKeysWithValues: (bus.fields(of: index, audit).rows[.fields] ?? []).map { ($0.name, $0.fault) })
    }
    // The one that feeds the port, and the one that reads it, which the sources do not show on it at all.
    #expect(faults(1) == ["VelocityAndPressurePort": "unread"] && faults(2) == ["VelocityAndPressurePort": "unfed"])
    let row = try #require(bus.fields(of: 2, audit).rows[.fields]?.first)
    #expect(row.summary.contains("Active consumer 'AudioStudio'") && row.summary.contains("Activate source node") && row.note == "2 systems")
    // The system that has the ports, with the one that is dead first.
    #expect(bus.fields(of: 0, audit).rows[.fields]?.map(\.fault) == ["unread", ""])
    #expect(bus.fields(of: 0, audit).rows[.fields]?.first?.name == "VelocityAndPressurePort")
    // One that is on the port and is not named has nothing said of it.
    #expect(faults(3) == ["VelocityAndPressurePort": "", "ThermalPort": ""])
    // With nothing wrong, and before anybody has answered, the card is as the sources show it.
    #expect(bus.fields(of: 2, nil).rows[.fields]?.isEmpty == true && bus.fields(of: 1, nil).rows[.fields]?.map(\.fault) == [""])
}

@Test func aPortsOwnListHasTheDeadWiresAmongThoseOnIt() throws {
    let bus = Bus(), audit = WiringAudit.read(try JSON.parse(wiringAnswer))
    let port = "fieldPort:engine::fields::VelocityAndPressurePort"
    let reached = try #require(SystemAtlas(atlas: bus.atlas, modules: bus.modules, audit: audit).declaration(port)).parties.filter { $0.role == "Reached by" }
    // Those the sources show, each by the call that does, and then the two the auditor names, in the same list.
    #expect(Set(reached.map(\.how)) == ["registerProducer", "splat", "unread", "unfed"])
    let unfed = try #require(reached.first { $0.how == "unfed" })
    #expect(unfed.title == "AudioStudio" && unfed.ref?.key == bus.modules[2].path && unfed.fault.hasPrefix("Active consumer 'AudioStudio'"))
    #expect(reached.filter { $0.fault.isEmpty }.count == 2)
    let clean = try #require(SystemAtlas(atlas: bus.atlas, modules: bus.modules).declaration(port))
    #expect(clean.parties.allSatisfy { $0.fault.isEmpty })
}

@Test func anAuditNobodyMadeSaysWhyOnTheCard() throws {
    let bus = Bus()
    let silent = bus.fields(of: 1, .failure(RemoteError(code: RemoteError.notRunning, message: "orra-mcp is not built.")))
    #expect(silent.unaudited == "orra-mcp is not built." && silent.rows[.fields]?.map(\.fault) == [""])
    // A port the auditor knows and the atlas does not is not passed over in silence.
    let stranger = WiringAudit(deadWires: [WiringAudit.DeadWire(kind: "SiUnitMismatch", port: "pfb.tidal_pull", systems: ["PhysicsStudio"], message: "", fix: "")])
    #expect(bus.fields(of: 1, .success(stranger)).unaudited.contains("pfb.tidal_pull"))
    #expect(bus.fields(of: 1, .success(WiringAudit(deadWires: []))).unaudited.isEmpty)
    // What is neither unread nor unfed keeps the auditor's name for it.
    let units = WiringAudit(deadWires: [WiringAudit.DeadWire(kind: "SiUnitMismatch", port: "pfb.thermal_phase", systems: ["PhysicsStudio"], message: "K against C", fix: "")])
    #expect(bus.fields(of: 1, .success(units)).rows[.fields]?.first?.fault == "Si unit mismatch")
}

// MARK: The studios of a module

private let index: JSON = [
    "studios": [
        ["name": "AudioStudio", "header": "OrraMetal/Engine/API/AudioStudio.hpp", "included_subsystems": ["API/CoreStudio.hpp", "Audio/Reverb.hpp", "Audio/Reverb.h"]],
        ["name": "CoreStudio", "header": "OrraMetal/Engine/API/CoreStudio.hpp", "included_subsystems": ["Core/Clock.hpp"]],
        ["name": "PhysicsStudio", "header": "OrraMetal/Engine/API/PhysicsStudio.hpp", "included_subsystems": ["API/CoreStudio.hpp", "Audio/Reverb.hpp"]],
    ]
]

@Test func theIndexSaysWhichStudiosHandAModuleToAGame() throws {
    let studios = try #require(SystemsCatalog.studios(in: index))
    // One in two of them, and once in each, though one includes both its header and its shared layout.
    #expect(studios["Audio/Reverb"] == ["OrraMetal/Engine/API/AudioStudio.hpp", "OrraMetal/Engine/API/PhysicsStudio.hpp"])
    #expect(studios["Core/Clock"] == ["OrraMetal/Engine/API/CoreStudio.hpp"])
    // One in none, and a studio that others include.
    #expect(studios["Audio/Foley"] == nil && studios["API/CoreStudio"]?.count == 2)
    // With no index there is no saying, which is not the same as none.
    #expect(SystemsCatalog.studios(in: nil) == nil && SystemsCatalog.studios(in: ["subsystems": []]) == nil)
}

@Test func aModuleCarriesItsStudiosToTheInspector() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra studios \(UUID().uuidString)")
    defer { try? FileManager.default.removeItem(at: root) }
    func write(_ path: String, _ text: String) throws {
        let file = root.appendingPathComponent(path)
        try FileManager.default.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true)
        try text.write(to: file, atomically: true, encoding: .utf8)
    }
    for id in ["Audio/Reverb", "Audio/Foley", "Core/Clock", "API/AudioStudio", "API/CoreStudio", "API/PhysicsStudio"] { try write("OrraMetal/Engine/\(id).hpp", "// \(id)\n") }
    try write("OrraMetal/Game/City/Street.hpp", "// A street.\n")
    func rows(_ name: String) throws -> [Property] {
        Studio.studios(of: try #require(SystemsCatalog.scan(Workspace(root: root)).first { $0.name == name }))
    }
    // Before the index is made, that is what is said, with the command that makes it.
    #expect(try rows("Reverb").map(\.value) == ["missing", "Tools/orra index"] && rows("Reverb").allSatisfy { $0.group == "Studios" })

    try write("OrraMetal/Engine/engine_index.json", index.serialized())
    let reverb = try rows("Reverb")
    #expect(reverb.map(\.label) == ["AudioStudio", "PhysicsStudio"])
    #expect(reverb[0].kind == .reference(ObjectRef(.systems, "module", "OrraMetal/Engine/API/AudioStudio.hpp", title: "AudioStudio")))
    #expect(try rows("Foley").map(\.value) == ["none"] && rows("Foley")[0].help.contains("Engine/API"))
    // The question is not asked of the game's own modules.
    #expect(try rows("Street").isEmpty)
}

// MARK: Opt-in

@Test func whatIsOptInIsWhatTheFolderSays() {
    #expect(SystemsCatalog.variantFolder(in: "Physics/Rigid/Frontier") == "Frontier")
    #expect(SystemsCatalog.variantFolder(in: "Camera/CinemaFrontier/Lenses") == "CinemaFrontier")
    // The word may stand anywhere in the name.
    #expect(SystemsCatalog.variantFolder(in: "Physics/Muscle/FrontierNext") == "FrontierNext")
    // Folders that sound optional are not, unless the engine says so.
    for plain in ["World/OpenWorld", "World/Foliage", "Rigging/Groom", "Tools/Editor", "Core/Diagnostics", "Platform", ""] { #expect(SystemsCatalog.variantFolder(in: plain) == nil, "\(plain)") }
    #expect(SystemsCatalog.isOptIn("Physics/Frontier", of: "Engine") && !SystemsCatalog.isOptIn("Physics", of: "Engine"))
    // The game's own folders are the game asking.
    #expect(!SystemsCatalog.isOptIn("Render/Frontier", of: "Game"))

    // A module, a part of a system and the atlas all go by it.
    func module(_ directory: String, _ layer: String = "Engine") -> SystemModule {
        SystemModule(path: "x", layer: layer, directory: directory, name: "X", files: ["x"], lines: 1, purpose: "", config: nil, tests: [], live: false, read: false)
    }
    #expect(module("Physics/Muscle/FrontierNext").isOptIn && !module("World/OpenWorld").isOptIn && !module("Render/Frontier", "Game").isOptIn)
    #expect(SystemsStore.Area(layer: "Engine", directory: "Physics/Muscle/FrontierNext", count: 1, live: 0).optional)
    #expect(!SystemsStore.Area(layer: "Engine", directory: "World/OpenWorld", count: 1, live: 0).optional)
    let atlas = Atlas.ofHeaders(["Physics/Muscle/FrontierNext/Fibre": "", "Physics/Muscle/Belly": "", "FrontierNotes": ""])
    #expect(atlas.node("subsystem:Physics/Muscle/FrontierNext/Fibre")?.attributes[Atlas.Attribute.variant] == "FrontierNext")
    // It is the folder that says so, and never the file's own name.
    #expect(atlas.node("subsystem:Physics/Muscle/Belly")?.attributes[Atlas.Attribute.variant] == nil && atlas.node("subsystem:FrontierNotes")?.attributes[Atlas.Attribute.variant] == nil)
    // And so does what stands beside what.
    let beside = SystemsStore.counterpart(of: "Physics/Muscle", among: ["Physics/Muscle", "Physics/Muscle/FrontierNext"])
    #expect(beside?.directory == "Physics/Muscle/FrontierNext" && beside?.frontier == true)
    #expect(SystemsStore.counterpart(of: "Physics/Muscle/FrontierNext", among: ["Physics/Muscle"])?.frontier == false)
}
