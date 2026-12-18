import OrraKit
import SwiftUI

extension Studio {
    /// The presets that reach a page's subject: those that change the settings of any of its modules, and for
    /// a whole domain those filed under its name, which come first.
    func presets(reaching subject: SystemSubject) -> [Preset] {
        let touching = systems.presets(touching: systems.members(of: subject))
        guard case .domain(let group) = subject else { return touching }
        let filed = systems.presets(for: group)
        let known = Set(filed.map(\.id))
        return filed + touching.filter { !known.contains($0.id) }
    }
}

/// Which presets are offered for what is typed on a system's page.
enum PresetOffers {
    /// The presets that answer, best first. How well one answers comes before everything else, so what a person
    /// typed in full is never behind a mention; of those that answer equally well, the ones that change
    /// something the game reads lead. `reach` says how many of a preset's files the game reads, by its id.
    static func find(_ text: String, among presets: [Findable], reach: [String: Int]) -> [Findable] {
        let query = SystemsFinder.Query(text)
        let ranked = presets.compactMap { preset in SystemsFinder.rank(preset, for: query).map { (preset: preset, rank: $0) } }
        return ranked.sorted { first, second in
            (first.rank, reach[first.preset.ref.key] == nil ? 1 : 0, first.preset.length, first.preset.title)
                < (second.rank, reach[second.preset.ref.key] == nil ? 1 : 0, second.preset.length, second.preset.title)
        }.map(\.preset)
    }
}

/// The presets that reach a system, in one line: how many there are, a field to find one, and the ones that
/// are on as chips that switch them off. Typing lists what answers, each with its switch. A preset that is
/// off is not listed until it is looked for, so there is never a wall of them.
struct SystemPresets: View {
    let subject: SystemSubject
    let reaching: [Preset]
    let detail: SystemDetail?
    let systems: SystemsStore
    let navigator: StudioNavigator
    @State private var query = ""

    /// How many answers are listed. Typing more narrows them.
    private static let most = 8

    var body: some View {
        let on = systems.active.compactMap { id in reaching.first { $0.id == id } }
        let effective = reaching.filter { systems.reach[$0.id] != nil }.count
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 14) {
                SectionTitle(title: "Presets", note: "\(reaching.count)").fixedSize().padding(.horizontal, -8)
                    .help(
                        (reaching.count == 1 ? "1 preset changes these settings" : "\(reaching.count) presets change these settings") + ", \(on.count) on. "
                            + (systems.usage.sessions > 0 ? "\(effective) change something the game reads." : "No session of the game has been recorded to say which of them matter here."))
                WellField(symbol: "line.3.horizontal.decrease", prompt: "Filter presets", text: $query).frame(width: 240)
                Spacer(minLength: 0)
            }
            if !on.isEmpty {
                FlowLayout(spacing: 6) {
                    ForEach(on) { preset in
                        PresetChip(
                            preset: preset, idle: systems.usage.sessions > 0 && systems.reach[preset.id] == nil, selected: detail == .preset(preset.id), pick: { pick(preset) },
                            off: { systems.toggle(preset) })
                    }
                }
            }
            if !SystemsFinder.Query(query).isEmpty {
                let offered = reaching.filter { !systems.active.contains($0.id) }
                let found = PresetOffers.find(query, among: offered.map { Findable($0) }, reach: systems.reach)
                ForEach(found.prefix(Self.most).compactMap { item in offered.first { $0.id == item.ref.key } }) { preset in
                    PresetOffer(
                        preset: preset, reach: systems.reach[preset.id] ?? 0, refused: systems.refused[preset.id], selected: detail == .preset(preset.id), pick: { pick(preset) },
                        on: { systems.toggle(preset) })
                }
                if found.isEmpty {
                    Text("No results").font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.horizontal, 10)
                } else if found.count > Self.most {
                    Text("\(found.count - Self.most) more").font(Theme.label(12)).foregroundStyle(Theme.muted).padding(.horizontal, 10).help("Filter to narrow results")
                }
            }
        }
    }

    /// Picks a preset out, so the inspector shows what it changes here, or lets go of the one that is.
    private func pick(_ preset: Preset) { navigator.pick(.preset(preset.id), on: subject, title: preset.title, now: detail) }
}

/// A preset that is on: its name, which picks it out, and a cross that switches it off.
private struct PresetChip: View {
    let preset: Preset
    /// Whether it is on and changes nothing the game reads.
    let idle: Bool
    let selected: Bool
    let pick: () -> Void
    let off: () -> Void
    @State private var hovering = false

    var body: some View {
        HStack(spacing: 2) {
            Button(action: pick) {
                HStack(spacing: 6) {
                    Circle().fill(idle ? Theme.amber : Theme.gold).frame(width: 6, height: 6)
                    Text(Self.cut(preset.title)).font(Theme.label(12, .bold)).lineLimit(1)
                }
                .padding(.leading, 10)
                .frame(height: 24)
                .contentShape(Rectangle())
            }
            .buttonStyle(.studio)
            .help(preset.title + ". " + (idle ? "On, and the game reads none of the settings it changes. " : "") + preset.summary)
            Button(action: off) {
                Image(systemName: "xmark").font(.system(size: 8, weight: .bold)).frame(width: 22, height: 24).contentShape(Rectangle())
            }
            .buttonStyle(.studio)
            .help("Switch off")
            .accessibilityLabel("Switch off " + preset.title)
        }
        .fixedSize()
        .foregroundStyle(idle ? Theme.amber : Theme.gold)
        .background(Capsule().fill((idle ? Theme.amber : Theme.gold).opacity(selected ? 0.3 : hovering ? 0.22 : 0.14)))
        .onHover { hovering = $0 }
    }

    /// A title short enough for a chip. Many are a sentence long, and the whole of it is in the tooltip.
    private static func cut(_ title: String) -> String {
        title.count > 56 ? title.prefix(55).trimmingCharacters(in: .whitespaces) + "…" : title
    }
}

/// A preset that answers what was typed: its name, which picks it out, and the switch that turns it on.
private struct PresetOffer: View {
    let preset: Preset
    /// How many of its files the game reads.
    let reach: Int
    /// Why the game would not start with it, when it would not.
    let refused: String?
    let selected: Bool
    let pick: () -> Void
    let on: () -> Void
    @State private var hovering = false

    var body: some View {
        HStack(spacing: 10) {
            Circle().fill(reach > 0 ? Theme.green : Color.white.opacity(0.14)).frame(width: 7, height: 7)
                .help(reach > 0 ? "The game reads \(reach) of the \(preset.modules.count) files it changes" : "The game reads none of the settings it changes")
            Button(action: pick) {
                Text(preset.title).font(Theme.label(13, selected ? .bold : .regular)).foregroundStyle(selected ? Theme.ink : Theme.text).lineLimit(1)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .contentShape(Rectangle())
            }
            .buttonStyle(.studio)
            .help(preset.summary)
            if let refused {
                Image(systemName: "nosign").font(.system(size: 13, weight: .bold)).foregroundStyle(Theme.red).frame(width: 36).help(refused)
            } else {
                Switch(on: false) { _ in on() }.accessibilityLabel("Switch on " + preset.title)
            }
        }
        .padding(.horizontal, 10)
        .frame(height: 30)
        .frame(maxWidth: 560, alignment: .leading)
        .background(RoundedRectangle(cornerRadius: Theme.rowRadius, style: .continuous).fill(selected ? Theme.selected : hovering ? Theme.hover : Color.clear))
        .onHover { hovering = $0 }
    }
}
