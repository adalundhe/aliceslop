import AppKit
import OrraKit
import SwiftUI

// Presets on pages of their own: one preset with everything it changes, and the stack of the ones that are on.
// The presets that reach a system are on that system's page.

/// The word for a layer, which is how general a preset is. A more particular one is applied later.
func layerName(_ layer: Int) -> String {
    [1: "Hardware", 2: "Genre", 3: "Look", 4: "Authoring", 5: "System"][layer] ?? "Layer \(layer)"
}

// MARK: - One preset

/// A preset: what it is for, what it costs, and exactly which settings it changes from what to what.
struct PresetPage: View {
    let preset: Preset
    let systems: SystemsStore
    let navigator: StudioNavigator

    var body: some View {
        let on = systems.active.contains(preset.id)
        let changes = systems.changes(of: preset)
        let reach = systems.reach[preset.id] ?? 0
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                HStack(alignment: .top, spacing: 12) {
                    VStack(alignment: .leading, spacing: 6) {
                        Text(preset.title).font(Theme.display(26)).foregroundStyle(Theme.ink).fixedSize(horizontal: false, vertical: true)
                        FlowLayout(spacing: 6) {
                            Chip(text: preset.shelf, tint: Theme.blue)
                            Chip(text: layerName(preset.layer)).help("Stack precedence layer. Later presets override earlier ones.")
                            ForEach(preset.tags, id: \.self) { Chip(text: $0) }
                        }
                    }
                    Spacer(minLength: 12)
                    if systems.refused[preset.id] == nil {
                        VStack(alignment: .trailing, spacing: 4) {
                            Switch(on: on, change: { _ in systems.toggle(preset) })
                            Text(on ? "On" : "Off").font(Theme.label(11, .medium)).foregroundStyle(on ? Theme.gold : Theme.muted)
                        }
                    }
                }
                if let why = systems.refused[preset.id] {
                    Notable(symbol: "nosign", tint: Theme.red, text: why)
                } else if reach == 0, systems.usage.sessions > 0 {
                    Notable(symbol: "circle.slash", tint: Theme.amber, text: "Inactive in current game configuration (no target configs loaded).")
                }
                Text(preset.summary).font(Theme.label(13)).foregroundStyle(Theme.text).lineSpacing(3).fixedSize(horizontal: false, vertical: true)
                if !preset.tradeoffs.isEmpty {
                    PropertyGrid(properties: preset.tradeoffs.map { member in
                        Property(id: "cost." + member.key, label: Property.name(member.key).label, value: member.value, kind: .readout)
                    })
                    .padding(12)
                    .card()
                }
                ForEach(changes) { change in
                    VStack(alignment: .leading, spacing: 6) {
                        HStack(spacing: 8) {
                            Text(change.module?.name ?? (change.config as NSString).lastPathComponent).font(Theme.label(14, .bold)).foregroundStyle(Theme.ink)
                            Text(ProjectSettings.module(of: change.config)).font(Theme.mono(11)).foregroundStyle(Theme.muted).lineLimit(1)
                            if systems.usage.configs.contains(change.config) { Chip(text: "loaded", tint: Theme.green, dot: true) }
                            Spacer(minLength: 0)
                            if let module = change.module {
                                PillButton(symbol: "arrow.up.right", title: "Open") {
                                    navigator.open(ObjectRef(.systems, "module", module.path, title: module.name))
                                }
                            }
                        }
                        ForEach(change.rows, id: \.path) { row in
                            let named = Property.name(row.path.last ?? "")
                            HStack(spacing: 10) {
                                Text((row.path.dropLast().map { Property.name($0).label } + [named.label]).joined(separator: " · "))
                                    .font(Theme.label(12)).foregroundStyle(Theme.text).frame(width: 260, alignment: .leading).lineLimit(1)
                                Text(Property.text(row.before, unit: named.unit)).font(Theme.mono(12)).foregroundStyle(Theme.muted).lineLimit(1)
                                Image(systemName: "arrow.right").font(.system(size: 9, weight: .bold)).foregroundStyle(Theme.muted)
                                Text(Property.text(row.after, unit: named.unit) + (named.unit.isEmpty || named.unit == "bytes" ? "" : " " + named.unit))
                                    .font(Theme.mono(12)).foregroundStyle(Theme.gold).lineLimit(1)
                                Spacer(minLength: 0)
                            }
                            .frame(minHeight: 22)
                            .help(row.path.joined(separator: "."))
                        }
                        if change.rows.isEmpty { Text("Matches default").font(Theme.label(12)).foregroundStyle(Theme.muted) }
                    }
                    .padding(12)
                    .card()
                }
            }
            .padding(20)
            .frame(maxWidth: 940, alignment: .leading)
        }
        .scrollIndicators(.never)
    }
}

/// A line a person should not miss, in its colour.
struct Notable: View {
    let symbol: String
    let tint: Color
    let text: String

    var body: some View {
        HStack(alignment: .firstTextBaseline, spacing: 10) {
            Image(systemName: symbol).font(.system(size: 13, weight: .bold)).foregroundStyle(tint)
            Text(text).font(Theme.label(13)).foregroundStyle(Theme.ink).fixedSize(horizontal: false, vertical: true)
        }
        .padding(12)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(tint.opacity(0.12)))
    }
}

// MARK: - The stack

/// The presets that are on, in the order the engine applies them: drag one to move it. Under them,
/// every value that more than one sets, with the one that wins, and what the stack changes in all.
struct StackPage: View {
    let systems: SystemsStore
    let navigator: StudioNavigator
    @State private var dragged: (id: String, by: CGFloat)?
    private let height: CGFloat = 58

    var body: some View {
        let chosen = systems.active.compactMap { id in systems.presets.first { $0.id == id } }
        let report = systems.stackReport()
        let conflicts = report.overlaps.filter(\.differs)
        let effective = chosen.filter { systems.reach[$0.id] != nil }.count
        let authored = systems.authoredStack()
        VStack(alignment: .leading, spacing: 12) {
            HStack(spacing: 10) {
                Text("Active presets").font(Theme.display(26)).foregroundStyle(Theme.ink)
                Chip(text: "\(chosen.count) of 32")
                if !conflicts.isEmpty { Chip(text: conflicts.count == 1 ? "1 overlap" : "\(conflicts.count) overlaps", tint: Theme.violet, dot: true) }
                if !chosen.isEmpty, effective < chosen.count, systems.usage.sessions > 0 {
                    Chip(text: effective == 0 ? "unused by game" : "\(chosen.count - effective) unused", tint: Theme.amber, dot: true)
                        .help("Target config files are not loaded by the game.")
                }
                if !systems.problem.isEmpty { Chip(text: "save failed", tint: Theme.red, dot: true).help(systems.problem) }
                Spacer(minLength: 0)
                if authored != systems.active { PillButton(symbol: "arrow.uturn.backward", title: "Reset to default") { systems.choose(authored) } }
            }
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 8) {
                    if !systems.problem.isEmpty { Notable(symbol: "exclamationmark.triangle.fill", tint: Theme.red, text: systems.problem) }
                    if chosen.isEmpty { EmptyNote(symbol: "slider.horizontal.3", text: "No active presets").frame(height: 220) }
                    VStack(spacing: 8) {
                        ForEach(Array(chosen.enumerated()), id: \.element.id) { index, preset in
                            row(preset, index, count: chosen.count, beaten: conflicts.filter { $0.claims.dropLast().contains { $0.preset == preset.id } && $0.claims.last?.preset != preset.id }.count)
                                .offset(y: dragged?.id == preset.id ? dragged?.by ?? 0 : 0)
                                .zIndex(dragged?.id == preset.id ? 1 : 0)
                        }
                    }
                    if !conflicts.isEmpty {
                        SectionTitle(title: "Overlaps", note: "\(conflicts.count)").padding(.horizontal, -8)
                        ForEach(conflicts) { overlap($0) }
                    }
                    if !report.files.isEmpty {
                        SectionTitle(title: "Changes", note: "\(report.files.reduce(0) { $0 + $1.values }) values in \(report.files.count) files").padding(.horizontal, -8)
                        ForEach(report.files, id: \.config) { file in
                            let module = systems.modules.first { $0.config == file.config }
                            HStack(spacing: 10) {
                                Text(module?.name ?? (file.config as NSString).lastPathComponent).font(Theme.label(13, .medium)).foregroundStyle(Theme.ink)
                                Text(module.map { $0.layer + "/" + $0.directory } ?? "").font(Theme.mono(11)).foregroundStyle(Theme.muted)
                                Spacer(minLength: 0)
                                if systems.usage.configs.contains(file.config) { Chip(text: "loaded", tint: Theme.green, dot: true) }
                                Text(file.values == 1 ? "1 value" : "\(file.values) values").font(Theme.label(12)).foregroundStyle(Theme.muted)
                            }
                            .padding(.horizontal, 12)
                            .frame(height: 34)
                            .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Theme.raised))
                            .contentShape(Rectangle())
                            .onTapGesture { if let module { navigator.open(ObjectRef(.systems, "module", module.path, title: module.name)) } }
                            .clickable()
                        }
                    }
                }
            }
            .scrollIndicators(.never)
        }
        .padding(16)
    }

    private func row(_ preset: Preset, _ index: Int, count: Int, beaten: Int) -> some View {
        HStack(spacing: 12) {
            Image(systemName: "line.3.horizontal").font(.system(size: 12, weight: .bold)).foregroundStyle(Theme.muted).frame(width: 26, height: 40).contentShape(Rectangle())
                .gesture(
                    DragGesture(coordinateSpace: .global)
                        .onChanged { dragged = (preset.id, $0.translation.height) }
                        .onEnded { drag in
                            let to = min(max(index + Int((drag.translation.height / (height + 8)).rounded()), 0), count - 1)
                            withAnimation(.snappy(duration: 0.2)) {
                                dragged = nil
                                if to != index {
                                    var ids = systems.active
                                    ids.insert(ids.remove(at: index), at: to)
                                    systems.choose(ids)
                                }
                            }
                        }
                )
                .grabbable(dragged != nil)
                .help("Drag to reorder (later presets take precedence).")
            Text("\(index + 1)").font(Theme.display(18)).foregroundStyle(Theme.muted).monospacedDigit().frame(width: 22)
            Button {
                navigator.open(ObjectRef(.systems, "preset", preset.id, title: preset.title))
            } label: {
                VStack(alignment: .leading, spacing: 2) {
                    Text(preset.title).font(Theme.label(14, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                    HStack(spacing: 8) {
                        Text(layerName(preset.layer) + " · " + preset.shelf)
                        if beaten > 0 { Text(beaten == 1 ? "1 overridden" : "\(beaten) overridden").foregroundStyle(Theme.violet) }
                    }
                    .font(Theme.label(12)).foregroundStyle(Theme.muted).lineLimit(1)
                }
                .frame(maxWidth: .infinity, alignment: .leading)
                .contentShape(Rectangle())
            }
            .buttonStyle(.studio)
            let reach = systems.reach[preset.id] ?? 0
            Text(reach == 0 ? "unused" : "\(reach)/\(preset.modules.count) files").font(Theme.label(11)).foregroundStyle(reach == 0 ? Theme.amber : Theme.green)
            Switch(on: true) { _ in systems.toggle(preset) }
        }
        .padding(.horizontal, 12)
        .frame(height: height)
        .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(dragged?.id == preset.id ? Color(hex: 0x2A2F3C) : Theme.raised))
    }

    private func overlap(_ overlap: SettingOverlap) -> some View {
        let module = systems.modules.first { $0.config == overlap.config }
        let named = Property.name(overlap.path.last ?? "")
        return VStack(alignment: .leading, spacing: 5) {
            HStack(spacing: 8) {
                Text((overlap.path.dropLast().map { Property.name($0).label } + [named.label]).joined(separator: " · ")).font(Theme.label(13, .medium)).foregroundStyle(Theme.ink)
                Text(module?.name ?? overlap.config).font(Theme.label(12)).foregroundStyle(Theme.muted)
            }
            ForEach(Array(overlap.claims.enumerated()), id: \.offset) { index, claim in
                let wins = index == overlap.claims.count - 1
                HStack(spacing: 8) {
                    Text(Property.text(claim.value, unit: named.unit)).font(Theme.mono(12)).foregroundStyle(wins ? Theme.gold : Theme.muted).strikethrough(!wins)
                        .frame(minWidth: 90, alignment: .leading)
                    Text(claim.preset.map { id in systems.presets.first { $0.id == id }?.title ?? id } ?? "Project override").font(Theme.label(12))
                        .foregroundStyle(wins ? Theme.text : Theme.muted).lineLimit(1)
                }
            }
        }
        .padding(12)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(Theme.raised))
    }
}

extension Studio {
    /// The stack as a whole, for the inspector.
    func inspectStack() -> Inspection? {
        let chosen = systems.active.compactMap { id in systems.presets.first { $0.id == id } }
        let report = systems.stackReport()
        var found = Inspection(kind: "Presets", title: "Active presets", subtitle: "Applied top to bottom")
        let reaching = chosen.filter { systems.reach[$0.id] != nil }
        found.marks = [chosen.isEmpty ? ("none active", Theme.muted) : reaching.isEmpty ? ("unused", Theme.amber) : ("\(reaching.count) active in game", Theme.green)]
        found.properties = [
            Property(id: "count", label: "Active", value: .string("\(chosen.count) / 32"), kind: .readout),
            Property(id: "values", label: "Values set", value: JSON(report.files.reduce(0) { $0 + $1.values }), kind: .readout),
            Property(id: "overlaps", label: "Overlaps", value: JSON(report.overlaps.filter(\.differs).count), kind: .readout),
        ] + chosen.map { preset in
            Property(
                id: "on." + preset.id, label: preset.title, value: .null, kind: .reference(ObjectRef(.systems, "preset", preset.id, title: preset.title)), group: "Stack order")
        }
        return found
    }
}
