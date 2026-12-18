import Foundation
import Testing

@testable import OrraKit
@testable import OrraStudioUI

@Test @MainActor func shaderCheckBelongsToTheSubmittedDraft() {
    typealias Check = GraphStore.ShaderCheck
    var request = Check(text: "first draft")
    #expect(request.status(for: "first draft") == .checking)
    #expect(request.status(for: "second draft") == .previous)

    let receipt: JSON = [
        "inputs": 17, "new": true,
        "library_sha256": .string(String(repeating: "a", count: 64))
    ]
    request.result = Check.verdict(.success(receipt))
    #expect(request.status(for: "first draft") == .passed(17, true))
    #expect(request.status(for: "second draft") == .idle)

    let error = RemoteError(code: RemoteError.invalidParams, message: "Glass.metal:42:8: error: no member named 'gain'")
    request.result = Check.verdict(.failure(error))
    #expect(request.status(for: "first draft") == .failed(error.message))
    #expect(request.status(for: "second draft") == .idle)
}

@Test @MainActor func aStandaloneGraphCheckCannotApproveAGameShader() {
    typealias Check = GraphStore.ShaderCheck
    let incomplete: [JSON] = [
        ["name": "Cloth", "gpu": true, "outputs": ["sheen": "float"]],
        ["inputs": 12, "new": false],
        ["inputs": 0, "new": true, "library_sha256": .string(String(repeating: "c", count: 64))]
    ]
    for receipt in incomplete {
        guard case .failed = Check.verdict(.success(receipt)) else {
            Issue.record("Accepted an incomplete Metal check")
            continue
        }
    }
}

@Test @MainActor func anOutputCanBeRepairedWithoutRevertingItsGraph() throws {
    let root = FileManager.default.temporaryDirectory.appendingPathComponent("orra-outputs-\(UUID().uuidString)")
    let path = "OrraMetal/Game/Graphs/Paint.json"
    let url = root.appendingPathComponent(path)
    try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
    defer { try? FileManager.default.removeItem(at: root) }
    let source = """
        {"version":1,"name":"Paint","domain":"shader","inputs":{"tint":"float"},
        "nodes":[{"id":"paint","op":"mul","args":["tint",1.0]}],
        "outputs":{ "gain" : "paint", "other":1.2500e-2, "same":"paint" }}
        """
    try source.write(to: url, atomically: true, encoding: .utf8)
    let studio = Studio(workspace: Workspace(root: root), host: .app)
    studio.navigator.persists = false
    let document = try #require(studio.documents.document(path))
    #expect(document.edit { try $0.set([.key("nodes"), .index(0), .key("args"), .index(1)], .number(1.5)) })
    let edit = document.working.text
    func rename(_ current: String, to new: String) throws {
        let item = ObjectRef(.graphs, "node", path + "#output/" + current, title: current)
        studio.navigator.open(item)
        let inspector = try #require(studio.inspectGraph(item))
        let name = try #require(inspector.properties.first { $0.id == "outputName" && $0.editable })
        inspector.change(name, .string(new))
    }
    // A click or a command shortcut may precede Return and focus loss.
    let ref = ObjectRef(.graphs, "node", path + "#output/gain", title: "gain")
    studio.navigator.open(ref)
    let inspector = try #require(studio.inspectGraph(ref))
    let field = try #require(inspector.properties.first { $0.id == "outputName" }?.pendingText)
    field.wrappedValue = "other"
    #expect(studio.graphs.editingName(document))
    #expect(!studio.graphs.finishName(document))
    #expect(field.wrappedValue == "other")
    #expect(document.working.text == edit)
    var refused = false
    studio.graphs.publish(document) { result in refused = !result }
    #expect(refused)
    #expect(studio.graphs.saving[path] == nil)
    field.wrappedValue = "first"
    #expect(studio.graphs.finishName(document))
    #expect(field.wrappedValue == nil)
    #expect(!studio.graphs.editingName(document))
    #expect(document.working.text == edit.replacingOccurrences(of: "\"gain\"", with: "\"first\""))
    #expect(studio.navigator.current?.member == "output/first")
    let issue = "Glass.metal:10:8: error: no member named 'gain' in 'engine::charts::Paint::Outputs'"
    typealias Repair = GraphStore.OutputRepair
    #expect(Repair.match(issue, in: document) == Repair(before: "gain", after: "first"))
    #expect(Repair.match(issue.replacingOccurrences(of: "Paint::", with: "TopPaint::"), in: document) == nil)
    #expect(Repair.match(issue.replacingOccurrences(of: "Outputs", with: "Inputs"), in: document) == nil)
    // A second new output pointing at the same expression would make repair unsafe.
    try rename("same", to: "another")
    #expect(Repair.match(issue, in: document) == nil)
    try rename("another", to: "same")
    #expect(document.edit { try $0.set([.key("outputs"), .key("first")], .number(0.1)) })
    #expect(Repair.match(issue, in: document) == nil)
    #expect(document.edit { try $0.set([.key("outputs"), .key("first")], .string("paint")) })
    #expect(Repair.match(issue, in: document) != nil)
    try rename("first", to: "gain")
    #expect(document.working.text == edit)
    field.wrappedValue = "cancelMe"
    studio.graphs.cancelName(document)
    #expect(field.wrappedValue == nil)
    #expect(studio.graphs.finishName(document))
    #expect(document.working.text == edit)
    try rename("gain", to: "other")
    #expect(document.working.text == edit)
    #expect(document.problem != nil)
    #expect(studio.navigator.current?.member == "output/gain")
    try rename("gain", to: "newName")
    #expect(document.working.text == edit.replacingOccurrences(of: "\"gain\"", with: "\"newName\""))
    #expect(document.problem == nil)
    #expect(studio.navigator.current?.member == "output/newName")
    try rename("newName", to: "gain")
    #expect(document.working.text == edit)
    #expect(document.isDirty)
    #expect(try String(contentsOf: url, encoding: .utf8) == source)
    document.revert()
}

@Test func placedCardsLeaveRoomForBothSockets() throws {
    func scene(_ pitch: Int, onSecondRow: Bool = false) -> GraphScene {
        GraphScene.build(["nodes": [
            ["id": "a", "op": "mul", "args": [0.25, 2], "xy": [0, 0]],
            ["id": "b", "op": "sat", "args": ["a"], "xy": [JSON(pitch), JSON(onSecondRow ? 180 : 0)]],
            ["id": "c", "op": "abs", "args": ["b"], "xy": [JSON(2 * pitch), 0]]
        ]], types: [:])
    }
    for pitch in [81, 160, 168, 170, 190, 210, 274] {
        let graph = scene(pitch)
        for wire in graph.wires {
            let from = try #require(graph.box(wire.from))
            let to = try #require(graph.box(wire.to))
            #expect(to.inlet(wire.port).x - from.outlet.x >= GraphLayout.socketGap)
            #expect(from.size.width >= GraphLayout.minCardWidth)
        }
        #expect(graph.wires.count == 2)
        if CGFloat(pitch) >= GraphLayout.minCardWidth + GraphLayout.socketGap {
            #expect(graph.box("node/b")?.position.x == CGFloat(pitch))
            #expect(graph.box("node/c")?.position.x == CGFloat(2 * pitch))
        }
    }
    let separate = scene(170, onSecondRow: true)
    #expect(separate.box("node/a")?.size.width == GraphLayout.cardWidth)
    #expect(separate.box("node/b")?.position == CGPoint(x: 170, y: 180))
}
