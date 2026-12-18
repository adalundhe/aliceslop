import AppKit
import OrraKit
import SwiftUI

/// The project's health on the page where one builds it: what the doctor warns about and what lint found, there
/// without being asked for. One quiet line when nothing is wrong. It is asked for again whenever the page comes
/// into view, which coming back to Studio from an editor is, and when a build ends.
struct HealthCard: View {
    let studio: Studio
    private let health: HealthStore
    private let runs: RunsModel
    /// The problems whose every place is shown, and whether every problem of lint's is.
    @State private var unfolded: Set<String> = []
    @State private var whole = false
    /// What was copied last, which its line then says.
    @State private var copied = ""

    /// How many of lint's problems are shown, and how many files of each, before the rest is asked for. All of the
    /// doctor's are: it looks at a handful of things and says a word of each.
    private static let few = 3
    private static let files = 2
    /// How many places of one problem are ever listed. Fixing that many comes before reading on.
    private static let most = 200

    init(studio: Studio) {
        self.studio = studio
        health = studio.health
        runs = studio.runs
    }

    var body: some View {
        let doctor = health.problems(.doctor), lint = health.problems(.lint), silent = health.silent
        // One view around both states, so that going from one to the other is not taken for coming into view.
        VStack(alignment: .leading, spacing: 0) {
            if doctor.isEmpty, lint.isEmpty, silent.isEmpty {
                quiet
            } else {
                VStack(alignment: .leading, spacing: 12) {
                    heading(doctor + lint)
                    ForEach(silent, id: \.check) { Notable(symbol: "questionmark.circle.fill", tint: Theme.amber, text: $0.check.command + ": " + $0.words) }
                    ForEach(doctor) { problem($0) }
                    ForEach(lint.prefix(whole ? lint.count : Self.few)) { problem($0) }
                    if lint.count > Self.few { more(whole ? nil : lint.count - Self.few) { whole.toggle() } }
                }
                .padding(14)
                .card()
            }
        }
        .onAppear(perform: look)
        .onReceive(NotificationCenter.default.publisher(for: NSApplication.didBecomeActiveNotification)) { _ in look() }
        .onChange(of: building) { _, still in if !still { look() } }
    }

    /// Whether a build is being made now. One that only waits for the machine touches nothing yet.
    private var building: Bool { runs.activeBuild?.state == .running }

    /// Asks the checks again. While a build is being made the machine is its own, and the end of it asks.
    private func look() {
        if !building { health.check(studio.workspace) }
    }

    /// The one line when there is nothing to say, or nothing yet.
    private var quiet: some View {
        HStack(spacing: 8) {
            Circle().fill(health.checkedAt == nil ? Theme.muted.opacity(0.45) : Theme.green).frame(width: 7, height: 7)
            Text(health.checkedAt != nil ? "No problems" : building ? "Checked after the build" : "Checking").font(Theme.label(12)).foregroundStyle(Theme.muted)
            time
        }
        .padding(.horizontal, 14)
        .help("What Tools/orra doctor and Tools/orra lint find")
    }

    private func heading(_ problems: [HealthProblem]) -> some View {
        let found = problems.flatMap(\.findings), errors = found.filter { $0.severity == .error }.count
        let counts = [(errors, "error"), (found.count - errors, "warning")].filter { $0.0 > 0 }.map { "\($0.0) " + $0.1 + ($0.0 == 1 ? "" : "s") }
        return HStack(spacing: 8) {
            Text("Health").font(Theme.label(13, .bold)).foregroundStyle(Theme.ink)
            Text(counts.joined(separator: " · ")).font(Theme.label(12)).foregroundStyle(Theme.muted)
            Spacer(minLength: 0)
            time
        }
        .help("What Tools/orra doctor and Tools/orra lint find")
    }

    /// When the checks last answered, so that what they said is not taken for what is so now.
    @ViewBuilder private var time: some View {
        if let at = health.checkedAt { Text(RunTime.brief(at)).font(Theme.label(12)).foregroundStyle(Theme.muted).monospacedDigit().help("When the checks last answered") }
    }

    // MARK: One problem

    /// What is wrong, what the check suggests, and where.
    private func problem(_ problem: HealthProblem) -> some View {
        let open = unfolded.contains(problem.id), files = problem.files.filter { !$0.first.file.isEmpty }
        let folded = min(files.count, Self.files)
        return VStack(alignment: .leading, spacing: 0) {
            HStack(alignment: .firstTextBaseline, spacing: 8) {
                Circle().fill(problem.severity == .error ? Theme.red : problem.severity == .warning ? Theme.amber : Theme.blue).frame(width: 7, height: 7).offset(y: -1)
                Text(problem.message).font(Theme.label(12.5, .medium)).foregroundStyle(Theme.ink).fixedSize(horizontal: false, vertical: true)
                    .copyable(problem.message).help(problem.rule)
                Spacer(minLength: 8)
                if problem.findings.count > 1 { Text("\(problem.findings.count)").font(Theme.label(12)).foregroundStyle(Theme.muted).monospacedDigit() }
            }
            .padding(.bottom, 2)
            if !problem.fix.isEmpty { fix(problem) }
            if open {
                ForEach(Array(problem.findings.prefix(Self.most).enumerated()), id: \.offset) { place($0.element, 1) }
            } else {
                ForEach(Array(files.prefix(Self.files).enumerated()), id: \.offset) { place($0.element.first, $0.element.count) }
            }
            if open, problem.findings.count > Self.most {
                Text("\(problem.findings.count - Self.most) not listed").font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.leading, 15).frame(height: 22)
            }
            if folded > 0, problem.findings.count > folded {
                more(open ? nil : problem.findings.count - folded) { unfolded.formSymmetricDifference([problem.id]) }.padding(.leading, 15)
            }
        }
    }

    /// What the check suggests, as a line that copies itself when it is pressed.
    private func fix(_ problem: HealthProblem) -> some View {
        Button {
            NSPasteboard.general.clearContents()
            NSPasteboard.general.setString(problem.remedy, forType: .string)
            copied = problem.id
        } label: {
            HStack(alignment: .firstTextBaseline, spacing: 8) {
                Image(systemName: copied == problem.id ? "checkmark" : "doc.on.doc").font(.system(size: 9, weight: .bold)).frame(width: 12)
                Text(problem.fix).font(Theme.label(12)).multilineTextAlignment(.leading).fixedSize(horizontal: false, vertical: true)
                Spacer(minLength: 0)
            }
            .foregroundStyle(Theme.muted)
            .padding(.leading, 15)
            .padding(.vertical, 4)
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .help("Copy " + problem.remedy)
    }

    private func place(_ finding: ProjectFinding, _ count: Int) -> some View {
        let module = studio.systems.module(of: finding.file)
        return PlaceRow(finding: finding, count: count, module: module) {
            if let module {
                studio.navigator.open(ObjectRef(.systems, "module", module.path, title: module.name))
            } else {
                studio.edit(finding.file, line: finding.line)
            }
        } file: {
            studio.edit(finding.file, line: finding.line)
        }
    }

    /// The rest of a list, or with nil the way back to its beginning.
    private func more(_ count: Int?, toggle: @escaping () -> Void) -> some View {
        Button(action: toggle) {
            Text(count.map { "Show \($0) more" } ?? "Show less").font(Theme.label(11, .bold)).foregroundStyle(Theme.gold)
                .frame(maxWidth: .infinity, minHeight: 22, alignment: .leading).contentShape(Rectangle())
        }
        .buttonStyle(.studio)
    }
}

/// One place a problem was found. The row leads to the system whose source or settings the file holds, and to the
/// file itself when it is no system's; at its right end is the line, which always opens the file there.
private struct PlaceRow: View {
    let finding: ProjectFinding
    /// How many times the problem is in this file, when the row stands for all of them.
    let count: Int
    let module: SystemModule?
    let open: () -> Void
    let file: () -> Void
    @State private var hovering = false

    var body: some View {
        let path = finding.file as NSString
        HStack(spacing: 0) {
            Button(action: open) {
                HStack(spacing: 8) {
                    Text(module?.name ?? path.lastPathComponent).font(Theme.label(12, .medium)).foregroundStyle(Theme.text).lineLimit(1).layoutPriority(1)
                    if module != nil { Image(systemName: "arrow.up.right").font(.system(size: 8, weight: .bold)).foregroundStyle(Theme.blue) }
                    Text(path.deletingLastPathComponent).font(Theme.mono(11)).foregroundStyle(Theme.muted).lineLimit(1).truncationMode(.head)
                    Spacer(minLength: 8)
                    if count > 1 { Text("\(count)").font(Theme.label(11)).foregroundStyle(Theme.muted).monospacedDigit() }
                }
                .padding(.leading, 15)
                .frame(height: 24)
                .contentShape(Rectangle())
            }
            .buttonStyle(.studio)
            .help(finding.file)
            Button(action: file) {
                Text(finding.line.map { "line \($0)" } ?? "file").font(Theme.mono(11)).foregroundStyle(Theme.gold).lineLimit(1)
                    .frame(width: 84, height: 24, alignment: .trailing)
                    .padding(.trailing, 8)
                    .contentShape(Rectangle())
            }
            .buttonStyle(.studio)
            .help("Open " + finding.file + (finding.line.map { ":\($0)" } ?? ""))
        }
        .background(RoundedRectangle(cornerRadius: 7, style: .continuous).fill(hovering ? Theme.hover : Color.clear))
        .onHover { hovering = $0 }
    }
}
