import Foundation

/// What the engine's own auditor finds wrong with the wires of the physical field bus. The MCP server runs it, as
/// its `wiring` tool, and nothing is worked out here.
public struct WiringAudit: Sendable, Equatable {
    /// A wire of the bus that carries nothing, or not what it should.
    public struct DeadWire: Sendable, Equatable {
        /// What is wrong, by the auditor's name for it: "OrphanedProducer", "StarvedConsumer".
        public let kind: String
        /// The port it goes through, by the port's channel: "pfb.velocity_pressure".
        public let port: String
        /// The systems at its ends, by name.
        public let systems: [String]
        /// What the auditor says of it, and what it suggests.
        public let message: String
        public let fix: String
    }

    public let deadWires: [DeadWire]

    /// Asks the installed server, which takes about a second. This blocks until it has answered: call it off the main thread.
    public static func ask(_ workspace: Workspace) -> Result<WiringAudit, RemoteError> {
        MCPSurface.callTool(workspace, name: "wiring").flatMap(read)
    }

    /// Reads the auditor's own report, which the server passes on under "audit": the nodes it knows, among them the
    /// bus's ports, and the defects it found. What it finds on other channels is not the field bus's and is left out.
    static func read(_ answer: JSON) -> Result<WiringAudit, RemoteError> {
        func refused(_ words: String) -> Result<WiringAudit, RemoteError> { .failure(RemoteError(code: RemoteError.unavailable, message: words)) }
        let audit = answer["audit"]
        guard let nodes = audit["nodes"].arrayValue, let defects = audit["defects"].arrayValue, let on = audit["auditor_enabled"].boolValue else {
            return refused("The server's answer is in a form Studio does not read.")
        }
        guard on else { return refused("The engine's wiring auditor is switched off in its config.") }
        let ports = Set(nodes.filter { $0["kind"].stringValue == "PhysicalFieldBusPort" }.compactMap { $0["id"].stringValue })
        var out: [DeadWire] = []
        for defect in defects {
            guard let kind = defect["kind"].stringValue, let channel = defect["channel_name"].stringValue, let ends = defect["node_ids"].arrayValue?.compactMap(\.stringValue),
                let message = defect["message"].stringValue, let fix = defect["remediation"].stringValue
            else { return refused("The server's answer is in a form Studio does not read.") }
            // A loop of wires has no channel of its own, and names its ports among its ends.
            guard let port = ([channel] + ends).first(where: ports.contains) else { continue }
            out.append(DeadWire(kind: kind, port: port, systems: ends.filter { !ports.contains($0) }, message: message, fix: fix))
        }
        return .success(WiringAudit(deadWires: out))
    }
}
