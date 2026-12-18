import OrraKit
import SwiftUI

/// The words for a field: the engine's own name for it, read as a person would say it, and the unit the
/// name ends in.
enum StageWords {
    static func field(_ key: String) -> (label: String, unit: String, unitInterval: Bool) {
        // A name ending in 01 is a share from nothing to all.
        if key.hasSuffix("01"), key.count > 2 {
            return (Property.name(String(key.dropLast(2))).label, "", true)
        }
        let named = Property.name(key)
        return (named.label, named.unit, false)
    }

    /// A recorded value as words, without the record it is in: "thermalPhase.temperatureK" is "Temperature", and
    /// one part of a vector keeps its letter: "wind.x" is "Wind x".
    static func measured(_ name: String) -> String {
        let pieces = name.split(separator: ".").map(String.init)
        guard let last = pieces.last else { return name }
        if pieces.count > 1, ["x", "y", "z", "w"].contains(last) { return field(pieces[pieces.count - 2]).label + " " + last }
        return field(last).label
    }

    /// An enumerator, a kind or a role as words: "SplineCorridor" is "Spline corridor".
    static func name(_ text: String) -> String { field(text).label }

    static func pillar(_ pillar: String) -> (title: String, symbol: String, tint: Color) {
        switch pillar {
        case "where": return ("Where", "mappin.and.ellipse", Theme.blue)
        case "when": return ("When", "bolt.fill", Theme.amber)
        case "time": return ("Over time", "waveform.path", Theme.green)
        case "from": return ("From", "dial.medium.fill", Theme.violet)
        case "keep": return ("Keep", "scope", Theme.gold)
        case "cue": return ("Cue", "flag.fill", Theme.red)
        default: return (name(pillar), "circle", Theme.muted)
        }
    }

    /// The mark for each sort of thing. The sorts are the helper's few words; which of them a kind is, is said by the
    /// kind, so nothing here names one. A kind that says nothing has the plain mark.
    static func symbol(sort: String) -> String {
        switch sort {
        case "spot": return "mappin"
        case "region": return "circle.dashed"
        case "path": return "point.topleft.down.to.point.bottomright.curvepath"
        case "moment": return "flag"
        case "cue": return "flag.fill"
        case "rule": return "bolt"
        case "curve": return "waveform.path"
        case "mapping": return "dial.medium"
        case "goal": return "scope"
        case "check": return "shield"
        case "clock": return "metronome"
        case "signal": return "waveform"
        case "camera": return "video"
        case "picture": return "camera.aperture"
        case "light": return "lightbulb"
        case "person": return "figure.walk"
        case "link": return "link"
        case "body": return "figure.stand"
        case "pose": return "figure.arms.open"
        case "object": return "cube"
        case "ground": return "mountain.2"
        case "weather": return "cloud.bolt.rain"
        case "water": return "water.waves"
        default: return "circle"
        }
    }
}

private struct StageInHandKey: EnvironmentKey {
    static let defaultValue: Set<String> = []
}

extension EnvironmentValues {
    /// Which values of the thing in the form can also be taken hold of in the picture, by the way to each.
    var stageInHand: Set<String> {
        get { self[StageInHandKey.self] }
        set { self[StageInHandKey.self] = newValue }
    }
}

/// The form of an item on a stage: the fields of its kind, written to the stage. The form itself is the one every
/// description of fields has, `FieldsForm`.
struct StageForm: View {
    let store: StageStore
    let item: StageItem
    let kind: StageKind
    /// Shows another item, for a field that names one.
    let open: (String) -> Void

    private func read(_ name: String) -> JSON { store.value(item, name) }

    /// What of the thing has a handle in the picture now. Which it has does not change as the shot runs, so the first
    /// frame is asked, and the form is not made again at every moment of the shot.
    private var inHand: Set<String> {
        let stance = store.stance(item, kind, frame: 0)
        return Set(stance.places.map(\.steps.path) + stance.grips.filter { !$0.handles(arm: 100).isEmpty }.map(\.steps.path))
    }

    var body: some View {
        let first = kind.head.compactMap { kind.field($0) }
        let rest = kind.fields.filter { field in !kind.head.contains { $0 == field.name || $0.hasPrefix(field.name + ".") } }
        FieldsForm(first: first, rest: rest, target: store.target(item, open: open), read: read)
            .environment(\.stageInHand, inHand)
    }
}

extension StageStore {
    /// A thing on the stage as what a form writes to: a value goes to the stage's text, a field that names another
    /// thing is offered the things of the stage, and a file is kept as the stage keeps files.
    func target(_ item: StageItem, open: @escaping (String) -> Void) -> FormTarget {
        var target = FormTarget { steps, value in self.send(.set(item.id, steps, value)) }
        target.named = { kinds in
            // A field that takes anything takes what stands somewhere.
            let free = kinds.contains("*")
            let offered = self.stage.items.filter { each in kinds.contains(each.kind) || (free && kinds.count == 1 && self.catalog.kind(each.kind)?.place != nil) }
            return (offered.map { ($0.id, $0.name.isEmpty ? $0.id : $0.name) }, free)
        }
        target.open = open
        target.files = (workspaceForKit.root, { self.kept($0.path) })
        return target
    }
}

/// A line of text that is taken when the person has finished with it.
struct StageText: View {
    let text: String
    var prompt = ""
    let change: (String) -> Void
    @State private var typed: String?
    @FocusState private var typing: Bool

    var body: some View {
        TextField("", text: Binding(get: { typed ?? text }, set: { typed = $0 }), prompt: Text(prompt).foregroundStyle(Theme.muted))
            .textFieldStyle(.plain)
            .font(Theme.label(12))
            .foregroundStyle(Theme.ink)
            .multilineTextAlignment(.trailing)
            .padding(.horizontal, 8)
            .frame(height: 24)
            .background(RoundedRectangle(cornerRadius: 7, style: .continuous).fill(Theme.well))
            .focused($typing)
            .onSubmit { commit() }
            .onChange(of: typing) { _, now in if !now { commit() } }
    }

    private func commit() {
        guard let next = typed else { return }
        typed = nil
        if next != text { change(next) }
    }
}
