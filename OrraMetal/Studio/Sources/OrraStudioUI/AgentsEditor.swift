import AppKit
import OrraKit
import SwiftUI

/// What the orra MCP server offers an agent, asked of the installed server.
@MainActor
@Observable
final class AgentSurfaceStore {
    private(set) var surface = MCPSurface()
    private(set) var loaded = false
    @ObservationIgnored private var loading = false
    @ObservationIgnored private var texts: [String: [GuideBlock]] = [:]

    func load(from workspace: Workspace, force: Bool = false) {
        guard !loading, force || !loaded else { return }
        loading = true
        DispatchQueue.global(qos: .userInitiated).async {
            let found = MCPSurface.ask(workspace)
            DispatchQueue.main.async {
                self.surface = found
                self.loaded = true
                self.loading = false
            }
        }
    }

    /// A skill's SKILL.md as the reader draws it, without the block of settings at its top.
    func blocks(of skill: MCPSkill, in workspace: Workspace) -> [GuideBlock] {
        guard let path = skill.path else { return [] }
        if let known = texts[path] { return known }
        var text = (try? String(contentsOfFile: workspace.path(path), encoding: .utf8)) ?? ""
        if text.hasPrefix("---"), let end = text.range(of: "\n---", range: text.index(text.startIndex, offsetBy: 3)..<text.endIndex) {
            text = String(text[end.upperBound...])
        }
        let parsed = GuideBlock.parse(text)
        texts[path] = parsed
        return parsed
    }
}

/// Agents and the game: who is attached and what they are calling, every method the game
/// publishes with a form to call it, and what the MCP server offers — its tools and its skills.
struct AgentsEditor: View {
    let studio: Studio
    private let navigator: StudioNavigator
    private let game: StudioModel
    private let agents: AgentSurfaceStore
    @State private var filter = ""

    init(studio: Studio) {
        self.studio = studio
        navigator = studio.navigator
        game = studio.game
        agents = studio.agents
    }

    private func shows(_ text: String) -> Bool {
        filter.isEmpty || text.localizedCaseInsensitiveContains(filter)
    }

    private func chosen(_ kind: String, _ key: String) -> Bool {
        navigator.current?.kind == kind && navigator.current?.key == key
    }

    var body: some View {
        HStack(alignment: .top, spacing: Theme.gap) {
            if navigator.sidebarOpen {
                EditorSidebar(prompt: "Filter", filter: $filter) {
                    SectionTitle(title: "Attached", note: game.connected ? "\(game.peers.count)" : "")
                    if game.peers.isEmpty {
                        Text(game.connected ? "No external clients" : "Game offline").font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.horizontal, 10)
                    }
                    ForEach(game.peers) { peer in
                        ListRow(title: peer.name, note: peer.kind, mark: Theme.blue, selected: chosen("client", String(peer.id))) {
                            navigator.open(ObjectRef(.agents, "client", String(peer.id), title: peer.name))
                        }
                    }
                    SectionTitle(title: "MCP server", note: agents.surface.version)
                    ListRow(
                        title: "Tools", note: "\(agents.surface.tools.count)", mark: agents.surface.installed ? Theme.green : Theme.red,
                        selected: chosen("mcp", "tools")
                    ) { navigator.open(ObjectRef(.agents, "mcp", "tools", title: "Tools")) }
                    ListRow(
                        title: "Prompts", note: "\(agents.surface.prompts.count)",
                        mark: agents.surface.prompts.isEmpty ? nil : Theme.violet,
                        selected: chosen("mcp", "prompts")
                    ) { navigator.open(ObjectRef(.agents, "mcp", "prompts", title: "Prompts")) }
                    ListRow(
                        title: "Resource templates", note: "\(agents.surface.resourceTemplates.count)",
                        mark: agents.surface.resourceTemplates.isEmpty ? nil : Theme.blue,
                        selected: chosen("mcp", "templates")
                    ) { navigator.open(ObjectRef(.agents, "mcp", "templates", title: "Resource Templates")) }
                    ForEach(agents.surface.skills.filter { shows($0.name) }) { skill in
                        ListRow(title: skill.name, note: "skill", selected: chosen("skill", skill.name)) {
                            navigator.open(ObjectRef(.agents, "skill", skill.name, title: skill.name))
                        }
                    }
                    let owners = game.owners.filter { owner in
                        shows(owner.title) || (owner.reads + owner.actions).contains { shows($0.name) }
                    }
                    if !owners.isEmpty {
                        SectionTitle(title: "Game API", note: game.connected ? "\(game.methods.count)" : "last session")
                        ForEach(owners) { owner in
                            ListRow(
                                title: owner.title, note: "\(owner.reads.count + owner.actions.count + (owner.setter == nil ? 0 : 1))",
                                selected: chosen("api", owner.name)
                            ) { navigator.open(ObjectRef(.agents, "api", owner.name, title: owner.title)) }
                        }
                    }
                    let topics = game.topics.compactMap { $0["name"].stringValue }.filter(shows)
                    if !topics.isEmpty {
                        SectionTitle(title: "Topics", note: "\(topics.count)")
                        ForEach(topics, id: \.self) { topic in ListRow(title: topic) }
                    }
                }
            }
            EditorSurface { surface }
        }
        .onAppear { agents.load(from: studio.workspace) }
    }

    @ViewBuilder private var surface: some View {
        let ref = navigator.current
        if ref?.kind == "api", let owner = game.owners.first(where: { $0.name == ref?.key }) {
            ScrollView {
                VStack(alignment: .leading, spacing: 8) {
                    HStack(spacing: 10) {
                        Text(owner.title).font(Theme.display(24)).foregroundStyle(Theme.ink)
                        if !game.connected { Chip(text: "last session", tint: Theme.amber, dot: true).help("Game offline — showing last recorded schema.") }
                    }
                    ForEach(owner.reads + (owner.setter.map { [$0] } ?? []) + owner.actions) { method in
                        MethodRunner(game: game, method: method)
                    }
                }
                .padding(16)
            }
            .scrollIndicators(.never)
        } else if ref?.kind == "skill", let skill = agents.surface.skills.first(where: { $0.name == ref?.key }) {
            GuideReader(
                guide: Guide(path: skill.path ?? skill.name, title: skill.name, group: "Skills", headings: []),
                blocks: agents.blocks(of: skill, in: studio.workspace), root: studio.workspace.root.path, target: nil
            ) { path, anchor in studio.follow(path, anchor: anchor) }
            .id(skill.name)
        } else if ref?.kind == "mcp" || !game.connected {
            ScrollView {
                VStack(alignment: .leading, spacing: 10) {
                    HStack(spacing: 10) {
                        Text(AgentsEditor.heading(ref?.key)).font(Theme.display(24)).foregroundStyle(Theme.ink)
                        ServerChips(surface: agents.surface)
                        Spacer(minLength: 0)
                        PillButton(symbol: "arrow.clockwise", title: "Refresh") { agents.load(from: studio.workspace, force: true) }
                    }
                    if !agents.surface.problem.isEmpty {
                        Text(agents.surface.problem).font(Theme.label(12, .medium)).foregroundStyle(Theme.red)
                    }
                    if ref?.key == "prompts" {
                        promptsSection(standalone: true)
                    } else if ref?.key == "templates" {
                        resourceTemplatesSection(standalone: true)
                    } else {
                        toolsSection
                        if !agents.surface.prompts.isEmpty {
                            SectionTitle(title: "Prompts", note: "\(agents.surface.prompts.count)").padding(.horizontal, -8)
                            promptsSection(standalone: false)
                        }
                        if !agents.surface.resourceTemplates.isEmpty {
                            SectionTitle(title: "Resource Templates", note: "\(agents.surface.resourceTemplates.count)").padding(.horizontal, -8)
                            resourceTemplatesSection(standalone: false)
                        }
                        if game.connected {
                            Text("+ \(game.methods.count) live game methods")
                                .font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.top, 4)
                        }
                    }
                }
                .padding(16)
            }
            .scrollIndicators(.never)
        } else {
            VStack(alignment: .leading, spacing: 8) {
                Text("Activity").font(Theme.display(24)).foregroundStyle(Theme.ink)
                if game.activity.isEmpty {
                    EmptyNote(symbol: "person.2.wave.2", text: "No external RPC activity")
                } else {
                    ScrollView {
                        LazyVStack(alignment: .leading, spacing: 2) {
                            ForEach(game.activity) { entry in ActivityLine(entry: entry).padding(.horizontal, 8).frame(height: 28) }
                        }
                    }
                    .scrollIndicators(.never)
                }
            }
            .padding(16)
        }
    }

    /// What a page about the server is called, by the key of the selection that shows it.
    static func heading(_ key: String?) -> String {
        switch key {
        case "prompts": return "MCP prompts"
        case "templates": return "Resource templates"
        default: return "MCP server"
        }
    }

    @ViewBuilder private var toolsSection: some View {
        ForEach(agents.surface.tools.filter { shows($0.name) || shows($0.title) || shows($0.description) }) { tool in
            HStack(spacing: 12) {
                Text(tool.name).font(Theme.mono(13)).foregroundStyle(Theme.ink).copyable(tool.name).frame(minWidth: 112, alignment: .leading)
                Text(tool.title.isEmpty ? tool.description : tool.title).font(Theme.label(13)).foregroundStyle(Theme.text).lineLimit(1)
                Spacer(minLength: 0)
            }
            .frame(maxWidth: .infinity, alignment: .leading)
            .padding(.horizontal, 12)
            .frame(height: 40)
            .card()
            .help(tool.description)
        }
    }

    @ViewBuilder private func promptsSection(standalone: Bool) -> some View {
        let shown = agents.surface.prompts.filter { shows($0.name) || shows($0.description) }
        if shown.isEmpty, standalone {
            EmptyNote(symbol: "text.bubble", text: "No MCP prompts exposed yet")
        } else {
            ForEach(shown) { prompt in
                VStack(alignment: .leading, spacing: 4) {
                    HStack(spacing: 8) {
                        Text(prompt.name).font(Theme.mono(13)).foregroundStyle(Theme.ink).copyable(prompt.name)
                        Spacer(minLength: 0)
                        ForEach(prompt.arguments, id: \.self) { arg in
                            Chip(text: arg, tint: Theme.violet)
                        }
                    }
                    if !prompt.description.isEmpty {
                        Text(prompt.description).font(Theme.label(12)).foregroundStyle(Theme.muted).lineLimit(2)
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(.horizontal, 12)
                .padding(.vertical, 9)
                .card()
            }
        }
    }

    @ViewBuilder private func resourceTemplatesSection(standalone: Bool) -> some View {
        let shown = agents.surface.resourceTemplates.filter { shows($0.uriTemplate) || shows($0.name) || shows($0.description) }
        if shown.isEmpty, standalone {
            EmptyNote(symbol: "link", text: "No MCP resource templates exposed yet")
        } else {
            ForEach(shown) { template in
                VStack(alignment: .leading, spacing: 4) {
                    HStack(spacing: 8) {
                        Text(template.uriTemplate).font(Theme.mono(12.5)).foregroundStyle(Theme.blue).copyable(template.uriTemplate)
                        Spacer(minLength: 0)
                        if !template.mimeType.isEmpty {
                            Chip(text: template.mimeType)
                        }
                    }
                    HStack(spacing: 8) {
                        if !template.name.isEmpty, template.name != template.uriTemplate {
                            Text(template.name).font(Theme.label(12, .bold)).foregroundStyle(Theme.ink)
                        }
                        if !template.description.isEmpty {
                            Text(template.description).font(Theme.label(12)).foregroundStyle(Theme.muted).lineLimit(2)
                        }
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(.horizontal, 12)
                .padding(.vertical, 9)
                .card()
            }
        }
    }
}

/// The server's state in a few chips.
private struct ServerChips: View {
    let surface: MCPSurface
    var body: some View {
        if surface.installed {
            Chip(text: "installed", tint: Theme.green, dot: true)
        } else {
            Chip(text: "not built", tint: Theme.red, dot: true)
        }
        Chip(text: surface.registered ? "in .mcp.json" : "not registered", tint: surface.registered ? nil : Theme.amber)
            .help("Registered in repository .mcp.json for MCP clients.")
        ForEach(surface.revisions, id: \.self) { Chip(text: "MCP " + $0) }
        ForEach(surface.extensions, id: \.self) { Chip(text: $0) }
        if surface.supportsCompletions { Chip(text: "completions", tint: Theme.blue) }
        if surface.supportsLogging { Chip(text: "logging", tint: Theme.violet) }
    }
}

struct ActivityLine: View {
    let entry: Activity
    var body: some View {
        HStack(spacing: 10) {
            Circle().fill(entry.ok ? Theme.blue : Theme.red).frame(width: 8, height: 8)
            Text(entry.who).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
            Text(entry.method).font(Theme.mono(12)).foregroundStyle(entry.ok ? Theme.text : Theme.red).lineLimit(1)
            Spacer(minLength: 8)
            Ago(date: entry.at).font(Theme.label(12)).foregroundStyle(Theme.muted)
        }
    }
}

extension Studio {
    func inspectAgent(_ ref: ObjectRef) -> Inspection? {
        switch ref.kind {
        case "client":
            guard let peer = game.peers.first(where: { String($0.id) == ref.key }) else { return nil }
            var found = Inspection(kind: peer.kind.capitalized, title: peer.name, marks: [("attached", Theme.green)])
            let calls = game.activity.filter { $0.who == peer.name }
            found.properties = [
                Property(id: "id", label: "Client", value: JSON(Int(peer.id)), kind: .readout),
                Property(id: "calls", label: "RPC calls", value: JSON(calls.count), kind: .readout),
                Property(id: "last", label: "Last call", value: .string(calls.first?.method ?? ""), kind: .readout),
            ]
            return found
        case "api":
            guard let owner = game.owners.first(where: { $0.name == ref.key }) else { return nil }
            var found = inspect(owner: owner)
            found.extra = nil
            found.actions = []
            return found
        case "skill":
            guard let skill = agents.surface.skills.first(where: { $0.name == ref.key }) else { return nil }
            var found = Inspection(kind: "Skill", title: skill.name, subtitle: skill.path ?? "")
            found.note = skill.description
            found.properties = [Property(id: "files", label: "Files", value: JSON(skill.files), kind: .readout)]
            if let path = skill.path {
                found.actions = [
                    InspectionAction(id: "File", symbol: "doc.text") { [workspace] in
                        NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: workspace.path(path))])
                    }
                ]
            }
            return found
        case "mcp":
            let surface = agents.surface
            var found = Inspection(kind: "MCP server", title: "orra", subtitle: "Saved/OrraMetal/Studio/orra-mcp")
            found.marks = [surface.installed ? ("installed", Theme.green) : ("not built", Theme.red)]
            found.properties = [
                Property(id: "version", label: "Version", value: .string(surface.version), kind: .readout),
                Property(id: "revisions", label: "Protocol", value: .string(surface.revisions.joined(separator: ", ")), kind: .readout),
                Property(id: "extensions", label: "Extensions", value: .string(surface.extensions.joined(separator: ", ")), kind: .readout),
                Property(id: "registered", label: "In .mcp.json", value: .bool(surface.registered), kind: .readout),
                Property(id: "tools", label: "Tools", value: JSON(surface.tools.count), kind: .readout),
                Property(id: "prompts", label: "Prompts", value: JSON(surface.prompts.count), kind: .readout),
                Property(id: "templates", label: "Resource templates", value: JSON(surface.resourceTemplates.count), kind: .readout),
                Property(id: "skills", label: "Skills", value: JSON(surface.skills.count), kind: .readout),
                Property(id: "completions", label: "Completions", value: .bool(surface.supportsCompletions), kind: .readout),
                Property(id: "logging", label: "Logging", value: .bool(surface.supportsLogging), kind: .readout),
            ]
            found.actions = [
                InspectionAction(id: "Refresh", symbol: "arrow.clockwise") { [agents, workspace] in agents.load(from: workspace, force: true) }
            ]
            return found
        default:
            return nil
        }
    }
}
