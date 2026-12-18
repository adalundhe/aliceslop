import AppKit
import OrraKit
import SwiftUI

/// A planner's domain as the tree it is: each task, the ways of doing it in the order they are tried,
/// what each way needs, and what it leads to.
struct PlanPage: View {
    let studio: Studio
    let path: String
    let domain: PlanDomain
    let navigator: StudioNavigator
    @State private var issue: String?

    private var chosen: String? { navigator.current?.kind == "plan" ? navigator.current?.member : nil }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 10) {
                Text(PlanDomain.spaced(domain.name)).font(Theme.display(24)).foregroundStyle(Theme.ink).help(domain.about)
                Chip(text: "\(domain.tasks.count) tasks")
                Chip(text: "\(domain.actions.count) actions")
                if let issue { Chip(text: issue.isEmpty ? "valid" : "invalid", tint: issue.isEmpty ? Theme.green : Theme.red, dot: true).help(issue) }
                Spacer(minLength: 0)
                PillButton(symbol: "doc.text", title: "File") { NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: studio.workspace.path(path))]) }
            }
            if let issue, !issue.isEmpty { Text(issue).font(Theme.label(12, .medium)).foregroundStyle(Theme.red).lineLimit(3).copyable(issue) }
            ScrollViewReader { reader in
                ScrollView {
                    LazyVStack(alignment: .leading, spacing: 12) {
                        ForEach(ordered) { task in
                            TaskCard(task: task, domain: domain, selected: chosen == task.name, entry: domain.entries.first { $0.task == task.name }) { open($0) }.id(task.name)
                        }
                    }
                    .padding(.bottom, 12)
                }
                .scrollIndicators(.never)
                .onChange(of: chosen, initial: true) { _, next in if let next { withAnimation(.smooth(duration: 0.3)) { reader.scrollTo(next, anchor: .top) } } }
            }
        }
        .padding(16)
        .task(id: path) {
            let workspace = studio.workspace
            issue = await Task.detached(priority: .utility) { PlanCatalog.check(workspace) }.value
        }
    }

    /// Where plans begin, then each task under the first that leads to it.
    private var ordered: [PlanDomain.Task] {
        var out: [PlanDomain.Task] = []
        func add(_ name: String) {
            guard let task = domain.task(name), !out.contains(task) else { return }
            out.append(task)
            for step in task.methods.flatMap(\.steps) { add(step.task) }
        }
        domain.entries.forEach { add($0.task) }
        domain.tasks.forEach { add($0.name) }
        return out
    }

    /// A step leads to its task, or to the node graph that carries an action out.
    private func open(_ name: String) {
        if domain.task(name) != nil {
            navigator.open(ObjectRef(.graphs, "plan", path + "#" + name, title: PlanDomain.spaced(name)))
        } else if let graph = domain.action(name)?.graph, !graph.isEmpty, let entry = studio.graphs.entries.first(where: { $0.name == graph }) {
            navigator.open(ObjectRef(.graphs, "graph", entry.path, title: entry.name))
        }
    }
}

private struct TaskCard: View {
    let task: PlanDomain.Task
    let domain: PlanDomain
    let selected: Bool
    let entry: (name: String, task: String, note: String)?
    let open: (String) -> Void

    var body: some View {
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 8) {
                Text(PlanDomain.spaced(task.name)).font(Theme.label(15, .bold)).foregroundStyle(Theme.ink)
                Text(task.takes.joined(separator: ", ")).font(Theme.label(12)).foregroundStyle(Theme.muted)
                if let entry { Chip(text: "entry point", tint: Theme.gold, dot: true).help(entry.note) }
                if task.weighed { Chip(text: "utility-ordered", tint: Theme.violet).help("Evaluated by highest utility score first, then declaration order.") }
                if task.repairable { Chip(text: "repairable").help("Replans this subtree incrementally on state change.") }
                Spacer(minLength: 0)
            }
            ForEach(Array(task.methods.enumerated()), id: \.offset) { index, method in
                HStack(alignment: .top, spacing: 12) {
                    Text("\(index + 1)").font(Theme.display(16)).foregroundStyle(Theme.gold).frame(width: 18, alignment: .trailing)
                    VStack(alignment: .leading, spacing: 6) {
                        Text(PlanDomain.spaced(method.name)).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
                        if !method.needs.isEmpty {
                            FlowLayout(spacing: 5) {
                                ForEach(Array(method.needs.enumerated()), id: \.offset) { _, need in
                                    Text(need.text).font(Theme.label(12)).foregroundStyle(need.finds.isEmpty ? Theme.text : Theme.ink)
                                        .padding(.horizontal, 8).padding(.vertical, 3)
                                        .background(RoundedRectangle(cornerRadius: 7, style: .continuous).fill(need.finds.isEmpty ? Color.white.opacity(0.05) : Theme.blue.opacity(0.16)))
                                        .help(need.finds.isEmpty ? "Precondition" : "Binds: " + need.finds.joined(separator: ", "))
                                }
                            }
                        }
                        if let utility = method.utility { score(utility) }
                        FlowLayout(spacing: 5) {
                            if method.steps.isEmpty { Text("No subtasks").font(Theme.label(12)).foregroundStyle(Theme.muted) }
                            ForEach(Array(method.steps.enumerated()), id: \.offset) { at, step in
                                let action = domain.action(step.task)
                                let leads = action == nil || action?.graph.isEmpty == false
                                Button { open(step.task) } label: {
                                    HStack(spacing: 5) {
                                        if at > 0 { Image(systemName: "arrow.right").font(.system(size: 9, weight: .bold)).foregroundStyle(Theme.muted) }
                                        Text(PlanDomain.spaced(step.task)).font(Theme.label(12, .medium)).foregroundStyle(action == nil ? Theme.gold : Theme.green)
                                        if let graph = action?.graph, !graph.isEmpty { Image(systemName: "point.3.connected.trianglepath.dotted").font(.system(size: 10)).foregroundStyle(Theme.muted) }
                                    }
                                    .padding(.horizontal, 8).padding(.vertical, 4)
                                    .background(RoundedRectangle(cornerRadius: 7, style: .continuous).strokeBorder((action == nil ? Theme.gold : Theme.green).opacity(0.35)))
                                    .contentShape(Rectangle())
                                }
                                .buttonStyle(.studio)
                                .disabled(!leads)
                                .help([step.with.isEmpty ? "" : "Args: \(step.with)", action.flatMap { $0.graph.isEmpty ? nil : "Graph: \($0.graph)" } ?? ""].filter { !$0.isEmpty }.joined(separator: " · "))
                            }
                        }
                    }
                }
            }
        }
        .padding(14)
        .frame(maxWidth: .infinity, alignment: .leading)
        .card()
        .overlay { if selected { RoundedRectangle(cornerRadius: Theme.cardRadius, style: .continuous).strokeBorder(Theme.gold, lineWidth: 1.5) } }
    }

    /// What raises and lowers a way's score.
    private func score(_ utility: PlanDomain.Utility) -> some View {
        HStack(spacing: 6) {
            Text("base \(Property.trimmed(utility.base))").font(Theme.label(12)).foregroundStyle(Theme.violet)
            ForEach(Array(utility.terms.enumerated()), id: \.offset) { _, term in
                Text("\(term.weight >= 0 ? "+" : "−")\(Property.trimmed(abs(term.weight))) \(term.feature)").font(Theme.label(12)).foregroundStyle(term.weight >= 0 ? Theme.text : Theme.amber)
            }
        }
        .help("Hysteresis margin: active method persists until another exceeds its score by \(Property.trimmed(utility.hysteresis)).")
    }
}

extension Studio {
    func inspectPlan(_ ref: ObjectRef) -> Inspection? {
        guard let domain = graphs.plans.first(where: { $0.path == ref.container })?.domain else { return nil }
        var found = Inspection(kind: "Plan", title: PlanDomain.spaced(ref.member ?? domain.name), subtitle: ref.container)
        if let name = ref.member, let task = domain.task(name) {
            // Everything that leads here.
            for other in domain.tasks where other.methods.contains(where: { $0.steps.contains { $0.task == name } }) {
                found.properties.append(Property(id: "from." + other.name, label: PlanDomain.spaced(other.name), value: .null, kind: .reference(ObjectRef(.graphs, "plan", ref.container + "#" + other.name, title: PlanDomain.spaced(other.name))), group: "Referenced by"))
            }
            found.properties.append(Property(id: "ways", label: "Methods", value: JSON(task.methods.count), kind: .readout))
            return found
        }
        for action in domain.actions {
            let graph = graphs.entries.first { $0.name == action.graph }
            found.properties.append(Property(
                id: "action." + action.name, label: PlanDomain.spaced(action.name), value: .string(action.graph), kind: graph.map { .reference(ObjectRef(.graphs, "graph", $0.path, title: $0.name)) } ?? .readout, group: "Actions"))
        }
        for fact in domain.facts {
            found.properties.append(Property(id: "fact." + fact.name, label: PlanDomain.spaced(fact.name), value: .string(fact.fields.joined(separator: ", ")), kind: .readout, group: "Queried relations"))
        }
        return found
    }
}
