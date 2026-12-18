import Foundation

/// A tool the MCP server offers, as it describes it to a client.
public struct MCPTool: Identifiable, Sendable, Equatable {
    public let name: String
    public let title: String
    public let description: String
    public var id: String { name }

    public init(name: String, title: String, description: String) {
        self.name = name
        self.title = title
        self.description = description
    }
}

/// A skill the MCP server serves.
public struct MCPSkill: Identifiable, Sendable, Equatable {
    public let name: String
    public let description: String
    /// How many files it carries, SKILL.md included.
    public let files: Int
    /// Repository-relative path of its SKILL.md, when it is found on disk.
    public let path: String?
    public var id: String { name }

    public init(name: String, description: String, files: Int, path: String?) {
        self.name = name
        self.description = description
        self.files = files
        self.path = path
    }
}

/// A reusable prompt template exposed by the MCP server via `prompts/list`.
public struct MCPPrompt: Identifiable, Sendable, Equatable {
    public let name: String
    public let description: String
    public let arguments: [String]
    public var id: String { name }

    public init(name: String, description: String, arguments: [String]) {
        self.name = name
        self.description = description
        self.arguments = arguments
    }
}

/// A parameterized resource template exposed by the MCP server via `resources/templates/list`.
public struct MCPResourceTemplate: Identifiable, Sendable, Equatable {
    public let uriTemplate: String
    public let name: String
    public let description: String
    public let mimeType: String
    public var id: String { uriTemplate }

    public init(uriTemplate: String, name: String, description: String, mimeType: String) {
        self.uriTemplate = uriTemplate
        self.name = name
        self.description = description
        self.mimeType = mimeType
    }
}

/// What an agent that starts the orra MCP server is offered: asked of the installed server itself,
/// over stdio, the way a client asks. Nothing here is a copy of the server's lists.
public struct MCPSurface: Sendable, Equatable {
    public var installed = false
    /// The repository's `.mcp.json` names the server, so Claude Code offers to enable it.
    public var registered = false
    public var version = ""
    public var revisions: [String] = []
    public var extensions: [String] = []
    public var tools: [MCPTool] = []
    public var skills: [MCPSkill] = []
    public var prompts: [MCPPrompt] = []
    public var resourceTemplates: [MCPResourceTemplate] = []
    public var supportsCompletions = false
    public var supportsLogging = false
    public var problem = ""

    public init() {}

    private static let protocolKey = "io.modelcontextprotocol/protocolVersion"

    private static var clientMeta: JSON {
        [
            protocolKey: "2026-07-28",
            "io.modelcontextprotocol/clientCapabilities": [:],
            "io.modelcontextprotocol/clientInfo": ["name": "orra-studio", "version": "1"],
        ]
    }

    /// Starts the installed server, sends it requests, and gives back what it says to each, in their order: null for
    /// one it never answered. Starting it takes a few milliseconds and nothing heavy runs.
    private static func talk(_ workspace: Workspace, _ requests: [(method: String, params: JSON)], timeout: TimeInterval) -> Result<[JSON], RemoteError> {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: workspace.studioHome + "/orra-mcp")
        process.currentDirectoryURL = workspace.root
        let input = Pipe()
        let output = Pipe()
        process.standardInput = input
        process.standardOutput = output
        process.standardError = FileHandle.nullDevice
        do {
            try process.run()
        } catch {
            return .failure(RemoteError(code: RemoteError.notRunning, message: error.localizedDescription))
        }
        // The server stops reading when its input closes, so the input stays open until every
        // answer is in. If it never answers it is stopped after a while.
        let guardian = DispatchWorkItem { if process.isRunning { process.terminate() } }
        DispatchQueue.global().asyncAfter(deadline: .now() + timeout, execute: guardian)
        for (index, request) in requests.enumerated() {
            var params = request.params
            params["_meta"] = Self.clientMeta
            let message: JSON = ["jsonrpc": "2.0", "id": JSON(index + 1), "method": .string(request.method), "params": params]
            try? input.fileHandleForWriting.write(contentsOf: Data((message.serialized() + "\n").utf8))
        }
        var lines = LineReader(descriptor: output.fileHandleForReading.fileDescriptor)
        var answers = [JSON](repeating: .null, count: requests.count)
        var waiting = Set(requests.indices)
        while !waiting.isEmpty, let line = lines.next() {
            guard let message = try? JSON.parse(line), let index = message["id"].intValue.map({ Int($0) - 1 }), waiting.remove(index) != nil else { continue }
            answers[index] = message
        }
        try? input.fileHandleForWriting.close()
        guardian.cancel()
        process.waitUntilExit()
        return .success(answers)
    }

    /// Asks the installed server what it offers.
    public static func ask(_ workspace: Workspace) -> MCPSurface {
        var out = MCPSurface()
        let binary = workspace.studioHome + "/orra-mcp"
        out.installed = FileManager.default.isExecutableFile(atPath: binary)
        if let data = FileManager.default.contents(atPath: workspace.path(".mcp.json")), let parsed = try? JSON.parse(data) {
            out.registered = !parsed["mcpServers"]["orra"].isNull
        }
        guard out.installed else {
            out.problem = "Not built"
            return out
        }

        let methods = ["server/discover", "tools/list", "skills/list", "prompts/list", "resources/templates/list"]
        let answers: [JSON]
        switch talk(workspace, methods.map { ($0, .object(JSONObject())) }, timeout: 6) {
        case .success(let said): answers = said
        case .failure(let why):
            out.problem = why.message
            return out
        }
        for (index, message) in answers.enumerated() where !message.isNull {
            let result = message["result"]
            if result.isNull {
                // Servers that do not yet implement prompts/list or resources/templates/list should
                // degrade cleanly without surfacing a failure banner.
                if index == 3 || index == 4 { continue }
                out.problem = message["error"]["message"].stringValue ?? "Server rejected \(methods[index])"
                continue
            }
            switch index {
            case 0:
                out.revisions = (result["supportedVersions"].arrayValue ?? []).compactMap(\.stringValue)
                out.version = result["_meta"]["io.modelcontextprotocol/serverInfo"]["version"].stringValue
                    ?? result["serverInfo"]["version"].stringValue
                    ?? ""
                let capabilities = result["capabilities"]
                out.extensions = (capabilities["extensions"].objectValue?.keys ?? []).map { $0.split(separator: "/").last.map(String.init) ?? $0 }
                out.supportsCompletions = !capabilities["completions"].isNull && capabilities["completions"].boolValue != false
                out.supportsLogging = !capabilities["logging"].isNull && capabilities["logging"].boolValue != false
            case 1:
                out.tools = (result["tools"].arrayValue ?? []).map { tool in
                    MCPTool(
                        name: tool["name"].stringValue ?? "?", title: tool["title"].stringValue ?? "",
                        description: tool["description"].stringValue ?? "")
                }
            case 2:
                out.skills = (result["skills"].arrayValue ?? []).map { skill in
                    let name = skill["frontmatter"]["name"].stringValue ?? skill["name"].stringValue ?? "?"
                    let found = workspace.skillDirectories.map { $0 + "/" + name + "/SKILL.md" }.first { FileManager.default.fileExists(atPath: $0) }
                    return MCPSkill(
                        name: name, description: skill["frontmatter"]["description"].stringValue ?? skill["description"].stringValue ?? "",
                        files: skill["resources"].arrayValue?.count ?? 1,
                        path: found.map { String($0.dropFirst(workspace.path("").count)).trimmingCharacters(in: CharacterSet(charactersIn: "/")) })
                }
            case 3:
                out.prompts = (result["prompts"].arrayValue ?? []).compactMap { prompt in
                    guard let name = prompt["name"].stringValue, !name.isEmpty else { return nil }
                    let args = (prompt["arguments"].arrayValue ?? []).compactMap { arg in
                        arg["name"].stringValue ?? arg.stringValue
                    }
                    return MCPPrompt(name: name, description: prompt["description"].stringValue ?? "", arguments: args)
                }
            case 4:
                out.resourceTemplates = (result["resourceTemplates"].arrayValue ?? []).compactMap { template in
                    guard let uriTemplate = template["uriTemplate"].stringValue, !uriTemplate.isEmpty else { return nil }
                    return MCPResourceTemplate(
                        uriTemplate: uriTemplate,
                        name: template["name"].stringValue ?? uriTemplate,
                        description: template["description"].stringValue ?? "",
                        mimeType: template["mimeType"].stringValue ?? ""
                    )
                }
            default:
                break
            }
        }
        if answers.contains(where: \.isNull), out.problem.isEmpty { out.problem = "MCP server did not respond" }
        return out
    }

    /// Calls a tool of the installed server, as a client does, and gives back its answer, or its own words for why
    /// there is none. This blocks until then: call it off the main thread.
    public static func callTool(_ workspace: Workspace, name: String, arguments: JSON = .object(JSONObject()), timeout: TimeInterval = 15) -> Result<JSON, RemoteError> {
        guard FileManager.default.isExecutableFile(atPath: workspace.studioHome + "/orra-mcp") else {
            return .failure(RemoteError(code: RemoteError.notRunning, message: "orra-mcp is not built. OrraMetal/Studio/build.sh builds it."))
        }
        return talk(workspace, [("tools/call", ["name": .string(name), "arguments": arguments])], timeout: timeout).flatMap { answers in
            let refusal = answers[0]["error"], result = answers[0]["result"]
            if let words = refusal["message"].stringValue { return .failure(RemoteError(code: Int(refusal["code"].intValue ?? 0), message: words)) }
            // A tool answers in structured content. One that cannot says why in text.
            if result["isError"].boolValue != true, !result["structuredContent"].isNull { return .success(result["structuredContent"]) }
            return .failure(RemoteError(code: RemoteError.refused, message: result["content"][0]["text"].stringValue ?? "orra-mcp did not answer \(name)."))
        }
    }
}
