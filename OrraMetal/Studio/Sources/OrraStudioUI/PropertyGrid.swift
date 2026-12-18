import OrraKit
import SwiftUI

/// One attribute of whatever is selected: a field of a component, a record, a node, a config file,
/// a method's parameter. The inspector is generated from these, so a new kind of object needs a
/// list of properties and nothing else.
public struct Property: Identifiable {
    public enum Kind: Equatable {
        case number(range: ClosedRange<Double>?, integer: Bool)
        case toggle
        case choice([String])
        case text
        case reference(ObjectRef)
        case readout
    }

    /// The path of keys to the value, joined by dots.
    public let id: String
    public var label: String
    public var value: JSON
    public var kind: Kind
    /// A document can keep unfinished text where its Save and Check actions can read it.
    var pendingText: Binding<String?>?
    public var unit = ""
    /// Shown on hover, never inline.
    public var help = ""
    public var group = ""
    public var editable = false
    /// How each option of a choice is shown, where that differs from how it is stored.
    public var titles: [String: String] = [:]
    /// A dot beside the label for a value that does not come from where values usually come from,
    /// such as a setting a preset or the project has changed. `origin` says which, on hover.
    public var mark: Color?
    public var origin = ""
    /// Whether the value can be put back to what it would be without the project's change.
    public var resettable = false
    /// Why the value cannot be changed, for one that looks as if it could.
    public var locked = ""
    /// What else there is to know of it, each a quiet word under the label with the rest on hover.
    public var notes: [(word: String, why: String)] = []

    public init(id: String, label: String, value: JSON, kind: Kind, unit: String = "", help: String = "", group: String = "", editable: Bool = false) {
        self.id = id
        self.label = label
        self.value = value
        self.kind = kind
        self.unit = unit
        self.help = help
        self.group = group
        self.editable = editable
    }

    var path: [String] { id.split(separator: ".").map(String.init) }
}

extension Property {
    /// Units carried in a field's name, as this engine writes them: `levelCm`, `medianMs`, `airC`.
    private static let suffixes: [(suffix: String, unit: String)] = [
        ("NewtonSeconds", "N·s"), ("Percent", "%"), ("Seconds", "s"), ("Millis", "ms"), ("Micros", "µs"), ("Bytes", "bytes"), ("KgM3", "kg/m³"), ("Jm2", "J/m²"),
        ("Kpa", "kPa"), ("KPa", "kPa"), ("Mps2", "m/s²"), ("Cmps", "cm/s"), ("Mps", "m/s"), ("Cm", "cm"), ("Mm", "mm"), ("Ms", "ms"),
        ("Hz", "Hz"), ("Rad", "rad"), ("Deg", "°"), ("Gkg", "g/kg"), ("Kg", "kg"), ("C", "°C"), ("Px", "px"), ("M3", "m³"), ("M2", "m²"),
        ("Um", "µm"), ("Pa", "Pa"), ("Db", "dB"), ("Ns", "N·s"), ("Kelvin", "K"), ("J", "J"), ("M", "m"),
    ]
    /// The same, as config files write them: `reach_cm`, `settle_sec`.
    private static let words: [String: String] = [
        "cm": "cm", "mm": "mm", "m": "m", "km": "km", "deg": "°", "rad": "rad", "hz": "Hz", "sec": "s", "s": "s", "seconds": "s",
        "ms": "ms", "us": "µs", "ns": "ns", "kg": "kg", "mps": "m/s", "cmps": "cm/s", "px": "px", "bytes": "bytes", "pct": "%",
        "m2": "m²", "m3": "m³", "um": "µm", "nm": "nm", "pa": "Pa", "kpa": "kPa", "db": "dB", "kelvin": "K", "mps2": "m/s²", "j": "J",
        "mpa": "MPa", "gpa": "GPa", "cm2": "cm²", "mm2": "mm²", "ml": "mL", "nms": "N·m·s", "nits": "nits", "lux": "lux", "ev": "EV", "bpm": "bpm", "fps": "fps",
        "kib": "KiB", "mib": "MiB", "gib": "GiB", "mb": "MB", "ohm": "Ω",
    ]
    /// What is a unit only beside the quantity it measures. `ambient_temp_k` is in kelvins, and
    /// `spring_stiffness_k` is a k of its own; `max_torque_nm` is in newton metres, and `wavelength_nm` is not.
    private static let measured: [(suffix: String, beside: Set<String>, unit: String)] = [
        ("k", ["temp", "temperature", "cct", "thermal", "boil", "freeze", "freezing", "ignition", "dew", "activation", "cooling", "heat", "incandescence"], "K"),
        ("c", ["temp", "temperature"], "°C"), ("c", ["charge"], "C"), ("n", ["force"], "N"), ("v", ["voltage"], "V"), ("a", ["current"], "A"), ("w", ["power"], "W"),
        ("l", ["volume"], "L"), ("nm", ["torque", "stiffness", "friction"], "N·m"), ("ns", ["impulse", "stumble"], "N·s"),
    ]
    /// What stands over or under the stroke of a unit such as `j_kg_k` or `m_per_s`. There a lone letter is a unit too.
    private static let parts = words.merging([
        "k": "K", "c": "°C", "n": "N", "v": "V", "g": "g", "w": "W", "l": "L", "nm": "N·m", "ns": "N·s", "ul": "µL", "kv": "kV", "mol": "mol", "mmol": "mmol", "mk": "(m·K)",
        "hr": "h", "hour": "h", "day": "day", "year": "year", "s2": "s²", "sec2": "s²",
    ]) { _, part in part }

    /// The unit a config key ends in, and how many of its words say it: `viscosity_m2_s` is in m²/s,
    /// `drag_per_sec` in /s. Units written one after another are divided, but for the few that are multiplied.
    private static func trailing(_ key: String) -> (unit: String, count: Int)? {
        let pieces = key.split(separator: "_").map(String.init)
        guard pieces.count > 1, let last = pieces.last else { return nil }
        let all = Set(pieces)
        func beside(_ piece: String) -> String? { measured.first { $0.suffix == piece && !all.isDisjoint(with: $0.beside) }?.unit }
        func wrapped(_ unit: String) -> String { unit.contains("/") || unit.contains("·") ? "(" + unit + ")" : unit }
        if let per = pieces.lastIndex(of: "per"), per > 0 {
            let under = pieces[(per + 1)...]
            let units = under.compactMap { parts[$0] }
            if !units.isEmpty, units.count == under.count {
                // "per_mm_hr" is per (mm/h), and "per_kg_c" is per (kg·°C).
                let below = wrapped(units.joined(separator: ["hr", "m3"].contains(last) ? "/" : "·"))
                // A g or a c before it is as often the name of a colour or a constant.
                let above = per > 1 ? beside(pieces[per - 1]) ?? (["g", "c"].contains(pieces[per - 1]) ? nil : parts[pieces[per - 1]]) : nil
                return ((above.map { $0.contains("/") ? "(" + $0 + ")" : $0 } ?? "") + "/" + below, under.count + 1 + (above == nil ? 0 : 1))
            }
        }
        if pieces.count > 2, pieces[pieces.count - 2] == "inv" { return words[last].map { ("/" + $0, 2) } }
        if pieces.count > 2, pieces.suffix(2) == ["pa", "s"] { return ("Pa·s", 2) }
        if pieces.count > 2, pieces.suffix(2) == ["s", "m"] { return ("S/m", 2) }
        if pieces.count > 2, pieces.suffix(2) == ["kg", "m2"], !all.isDisjoint(with: ["inertia", "armature"]) { return ("kg·m²", 2) }
        for count in [4, 3, 2] where pieces.count > count {
            let run = Array(pieces.suffix(count))
            let units = run.compactMap { parts[$0] }
            let leads = run[0].count > 1 || ["m", "j", "w", "n"].contains(run[0]) || (run[0] == "g" && run[1] == "kg")
            if leads, units.count == count, ["s", "s2", "m", "m2", "m3", "cm2", "kg", "k", "rad", "hr", "l", "mk"].contains(run[1]) {
                return (units[0] + "/" + (count > 2 ? "(" + units[1...].joined(separator: "·") + ")" : units[1]), count)
            }
        }
        return (beside(last) ?? words[last]).map { ($0, 1) }
    }

    /// Words that are spelled out letter by letter, and so are written in capitals.
    private static let initialisms: Set<String> = [
        "cpu", "gpu", "id", "ik", "ui", "lod", "rgb", "rgba", "sdf", "ccd", "taa", "msaa", "hdr", "lut", "fov", "uv", "ai", "io", "fft", "pgs", "tgs",
        "mpm", "xpbd", "sss", "gtao", "ssr", "aces", "bvh", "lbvh", "htn", "mcts", "svo", "hrtf", "dsp", "msdf", "pso", "vfx", "nvme", "uuid", "api",
        "scm", "rt", "gi", "drs", "tsr", "pid", "vdb", "aba", "rk4", "toi", "pbr", "brdf", "ior", "ev", "iso",
        "cct", "dmx", "ies", "spl", "vrs", "facs", "lfo", "cvd", "tcb", "nrc", "hmi", "led", "af", "nd",
    ]

    /// `framesPerSecond` becomes "Frames per second"; a trailing unit is split off and returned.
    static func name(_ key: String) -> (label: String, unit: String) {
        var stem = key
        var unit = ""
        if key.contains("_"), let found = trailing(key) {
            stem = key.split(separator: "_").dropLast(found.count).joined(separator: "_")
            unit = found.unit
        }
        // A lone N counts things as often as it means newtons, and only after "force" is it sure to.
        if stem.hasSuffix("ForceN") {
            stem.removeLast()
            unit = "N"
        }
        for entry in suffixes where unit.isEmpty && stem.hasSuffix(entry.suffix) && stem.count > entry.suffix.count {
            let before = stem[stem.index(stem.endIndex, offsetBy: -entry.suffix.count - 1)]
            // An axis stands by itself between a name and its unit: `windXMps`.
            let axis = "XYZ".contains(before) && entry.suffix.count > 1 && stem.dropLast(entry.suffix.count + 1).last?.isLowercase == true
            if before.isLowercase || before.isNumber || axis {
                stem = String(stem.dropLast(entry.suffix.count))
                unit = entry.unit
                break
            }
        }
        var words: [String] = []
        var word = ""
        for character in stem {
            if character == "_" || character == "-" || character == "." {
                if !word.isEmpty { words.append(word) }
                word = ""
            } else if character.isUppercase, let last = word.last, last.isLowercase || last.isNumber {
                words.append(word)
                word = String(character)
            } else {
                word.append(character)
            }
        }
        if !word.isEmpty { words.append(word) }
        let text = words.enumerated().map { index, part -> String in
            if initialisms.contains(part.lowercased()) { return part.uppercased() }
            return part.count > 1 && part == part.uppercased() ? part : (index == 0 ? part.prefix(1).uppercased() + part.dropFirst() : part.lowercased())
        }.joined(separator: " ")
        return (text.isEmpty ? key : text, unit)
    }

    /// Properties for values with no schema: read-only, one group per nested object.
    public static func readouts(_ values: JSON, group: String = "", prefix: String = "") -> [Property] {
        var out: [Property] = []
        var nested: [(String, JSON)] = []
        for member in values.objectValue?.members ?? [] {
            if case .object = member.value {
                nested.append((member.key, member.value))
                continue
            }
            let named = name(member.key)
            out.append(Property(
                id: prefix + member.key, label: named.label, value: member.value, kind: .readout, unit: named.unit, group: group))
        }
        for (key, value) in nested {
            out += readouts(value, group: name(key).label, prefix: prefix + key + ".")
        }
        return out
    }

    /// Properties from a JSON Schema object and the current values: editable, with the schema's limits.
    public static func editable(schema: JSON, values: JSON, group: String = "", prefix: String = "") -> [Property] {
        var out: [Property] = []
        for member in schema["properties"].objectValue?.members ?? [] {
            let rule = member.value
            let named = name(member.key)
            let value = values[member.key]
            let help = rule["description"].stringValue ?? ""
            let kind: Kind
            switch rule["type"].stringValue {
            case "number", "integer":
                let integer = rule["type"].stringValue == "integer"
                if let least = rule["minimum"].doubleValue, let most = rule["maximum"].doubleValue, least < most, most - least < 1.0e6 {
                    kind = .number(range: least...most, integer: integer)
                } else {
                    kind = .number(range: nil, integer: integer)
                }
            case "boolean":
                kind = .toggle
            case "string":
                if let options = rule["enum"].arrayValue?.compactMap(\.stringValue), !options.isEmpty {
                    kind = .choice(options)
                } else if let listed = values[member.key + "s"].arrayValue?.compactMap(\.stringValue), listed.count > 1 {
                    // The system lists what the field may be beside it: `view` and `views`.
                    kind = .choice(listed)
                } else {
                    kind = .text
                }
            case "object":
                out += editable(schema: rule, values: value, group: named.label, prefix: prefix + member.key + ".")
                continue
            default:
                kind = .readout
            }
            out.append(Property(
                id: prefix + member.key, label: named.label, value: value, kind: kind, unit: named.unit, help: help, group: group,
                editable: kind != .readout))
        }
        return out
    }

    /// A value as a person reads it.
    static func text(_ value: JSON, unit: String = "") -> String {
        switch value {
        case .null: return "–"
        case .bool(let on): return on ? "yes" : "no"
        case .int(let whole):
            // The largest number a field holds is how the engine writes that it refers to nothing.
            if whole == Int64(UInt32.max) || whole == Int64.max { return "none" }
            if unit == "bytes" { return ByteCountFormatter.string(fromByteCount: whole, countStyle: .memory) }
            return String(whole)
        case .number(let real):
            if unit == "bytes" { return ByteCountFormatter.string(fromByteCount: Int64(real), countStyle: .memory) }
            return trimmed(real)
        case .string(let text): return text.isEmpty ? "–" : text == String(UInt32.max) || text == String(UInt64.max) ? "none" : text
        case .array(let items):
            if items.count <= 4, items.allSatisfy({ $0.doubleValue != nil }) {
                return items.map { trimmed($0.doubleValue ?? 0) }.joined(separator: "  ")
            }
            if items.count <= 6, items.allSatisfy({ $0.stringValue != nil }) {
                return items.isEmpty ? "–" : items.compactMap(\.stringValue).joined(separator: ", ")
            }
            return "\(items.count) items"
        case .object(let object): return "\(object.count) fields"
        }
    }

    /// A number too long to read at a glance, grouped or in millions. Nil for one that is not.
    static func large(_ value: JSON) -> String? {
        guard let number = value.doubleValue, abs(number) >= 10_000 else { return nil }
        for (size, name) in [(1e9, "B"), (1e6, "M")] where abs(number) >= size { return trimmed((number / size * 10).rounded() / 10) + name }
        var digits = String(Int64(abs(number).rounded()))
        var grouped = ""
        while digits.count > 3 {
            grouped = "," + digits.suffix(3) + grouped
            digits.removeLast(3)
        }
        return (number < 0 ? "-" : "") + digits + grouped
    }

    /// A measured time or size, with three figures and no more: 42.7, 3.21, 0.04.
    static func brief(_ value: Double) -> String {
        let size = abs(value)
        let places = size >= 100 ? 0 : size >= 10 ? 1 : 2
        return String(format: "%.\(places)f", value)
    }

    static func trimmed(_ value: Double) -> String {
        if value == value.rounded(), abs(value) < 1.0e9 { return String(Int64(value)) }
        // A litre of water in cubic metres, or what is left over in a ledger, is small and still not nothing.
        if abs(value) < 0.001 { return String(format: "%.2g", value) }
        var text = String(format: abs(value) >= 100 ? "%.1f" : "%.3f", value)
        while text.hasSuffix("0") { text.removeLast() }
        if text.hasSuffix(".") { text.removeLast() }
        return text
    }
}

/// The attribute editor: every property of the selected thing as one row, grouped under short
/// headings. Numbers are dragged, switches flipped, choices picked and references followed, all in
/// place.
public struct PropertyGrid: View {
    let properties: [Property]
    var change: (Property, JSON) -> Void = { _, _ in }
    var follow: (ObjectRef) -> Void = { _ in }
    var reset: (Property) -> Void = { _ in }

    public var body: some View {
        let groups = properties.reduce(into: [(name: String, rows: [Property])]()) { out, property in
            if let last = out.indices.last, out[last].name == property.group {
                out[last].rows.append(property)
            } else {
                out.append((property.group, [property]))
            }
        }
        VStack(alignment: .leading, spacing: 2) {
            ForEach(Array(groups.enumerated()), id: \.offset) { _, group in
                if !group.name.isEmpty { SectionTitle(title: group.name).padding(.horizontal, -8) }
                ForEach(group.rows) { property in
                    PropertyRow(property: property, change: { change(property, $0) }, follow: follow, reset: { reset(property) })
                }
            }
        }
    }
}

private struct PropertyRow: View {
    let property: Property
    let change: (JSON) -> Void
    let follow: (ObjectRef) -> Void
    var reset: () -> Void = {}
    @State private var draft: String?
    @FocusState private var editingText: Bool

    private func submitText() {
        if let value = (property.pendingText ?? $draft).wrappedValue { change(.string(value)) }
        draft = nil
    }

    var body: some View {
        HStack(alignment: .center, spacing: 10) {
            if !linkOnly, !property.label.isEmpty {
                VStack(alignment: .leading, spacing: 1) {
                    HStack(alignment: .firstTextBaseline, spacing: 5) {
                        if let mark = property.mark {
                            Circle().fill(mark).frame(width: 6, height: 6).offset(y: -1).help(property.origin)
                        }
                        Text(property.label)
                            .font(Theme.label(12))
                            .foregroundStyle(Theme.text)
                            .lineLimit(2)
                            .fixedSize(horizontal: false, vertical: true)
                            .help(property.help)
                    }
                    if !property.notes.isEmpty {
                        HStack(spacing: 8) {
                            ForEach(property.notes, id: \.word) { note in Text(note.word).font(Theme.label(10)).foregroundStyle(Theme.muted).help(note.why) }
                        }
                    }
                }
                .frame(width: wideLabel ? nil : 132, alignment: .leading)
                .frame(maxWidth: wideLabel ? .infinity : nil, alignment: .leading)
            }
            if wideLabel {
                control.fixedSize()
            } else {
                control.frame(maxWidth: .infinity, alignment: linkOnly || property.label.isEmpty ? .leading : .trailing)
            }
            if !property.locked.isEmpty {
                Image(systemName: "lock.fill").font(.system(size: 9, weight: .bold)).foregroundStyle(Theme.muted).frame(width: 18, height: 22).help(property.locked)
            }
            if property.resettable {
                Button(action: reset) {
                    Image(systemName: "arrow.uturn.backward").font(.system(size: 9, weight: .bold)).foregroundStyle(Theme.muted)
                        .frame(width: 18, height: 22).contentShape(Rectangle())
                }
                .buttonStyle(.studio)
                .help("Reset to default")
            }
        }
        .frame(minHeight: 26)
    }

    @ViewBuilder private var control: some View {
        switch property.kind {
        case .number(let range, let integer) where property.editable:
            NumberField(
                value: property.value.doubleValue ?? 0, range: range, integer: integer, unit: property.unit.isEmpty ? "" : " " + property.unit
            ) { change(integer ? Int(exactly: $0.rounded()).map { JSON($0) } ?? JSON($0) : JSON($0)) }
            .accessibilityLabel(property.label)
        case .toggle where property.editable:
            Switch(on: property.value.boolValue ?? false) { change(.bool($0)) }
        case .choice(let options) where property.editable:
            ChoiceField(options: options, selected: property.value.stringValue ?? "", titles: property.titles) { change(.string($0)) }
        case .text where property.editable:
            let pending = property.pendingText ?? $draft
            TextField("", text: Binding(get: { pending.wrappedValue ?? property.value.stringValue ?? "" }, set: { pending.wrappedValue = $0 }))
                .focused($editingText)
                .textFieldStyle(.plain)
                .font(Theme.mono(12))
                .foregroundStyle(Theme.ink)
                .multilineTextAlignment(.trailing)
                .padding(.horizontal, 8)
                .frame(height: 24)
                .background(RoundedRectangle(cornerRadius: 7, style: .continuous).fill(Theme.well))
                .onSubmit { submitText() }
                .onChange(of: editingText) { _, active in
                    if !active && property.pendingText != nil { submitText() }
                }
        case .reference(let ref):
            Button {
                follow(ref)
            } label: {
                HStack(spacing: 4) {
                    Text(ref.title).font(Theme.label(12, .medium)).lineLimit(1)
                    Image(systemName: "arrow.up.right").font(.system(size: 9, weight: .bold))
                }
                .foregroundStyle(Theme.gold)
            }
            .buttonStyle(.studio)
        default:
            Text(Property.text(property.value, unit: property.unit) + (showsUnit ? " " + property.unit : ""))
                .font(Theme.mono(12))
                .foregroundStyle(Theme.ink)
                .monospacedDigit()
                .lineLimit(property.label.isEmpty ? 6 : 2)
                .multilineTextAlignment(property.label.isEmpty ? .leading : .trailing)
                .copyable(Property.text(property.value, unit: property.unit))
        }
    }

    /// A switch is small, so its label takes the room: a preset's name or a long flag reads whole. So it is with
    /// a place in three numbers, which stays on one line.
    private var wideLabel: Bool {
        if case .toggle = property.kind { return property.editable }
        if case .readout = property.kind, let each = property.value.arrayValue { return (2...4).contains(each.count) && each.allSatisfy { $0.doubleValue != nil } }
        return false
    }

    /// A link whose label would only repeat what it links to.
    private var linkOnly: Bool {
        if case .reference(let ref) = property.kind { return ref.title == property.label }
        return false
    }

    private var showsUnit: Bool {
        guard !property.unit.isEmpty, property.unit != "bytes" else { return false }
        if let each = property.value.arrayValue { return !each.isEmpty && each.count <= 4 && each.allSatisfy { $0.doubleValue != nil } }
        return property.value.doubleValue != nil
    }
}

/// A number: drag it sideways to change it, or click it and type. With limits it fills like a slider.
struct NumberField: View {
    let value: Double
    var range: ClosedRange<Double>?
    var integer = false
    var unit = ""
    var alignment: Alignment = .center
    let change: (Double) -> Void
    @State private var origin: Double?
    @State private var live: Double?
    @State private var hovering = false
    @State private var typed: String?
    @FocusState private var typing: Bool

    private func written(_ number: Double) -> String {
        integer ? Int(exactly: number.rounded()).map(String.init) ?? Property.trimmed(number) : Property.trimmed(number)
    }

    private func commit() {
        guard let text = typed else { return }
        typed = nil
        NotificationCenter.default.post(name: .studioFieldDone, object: nil)
        guard var next = Double(text.trimmingCharacters(in: .whitespaces).replacingOccurrences(of: ",", with: ".")), next.isFinite else { return }
        if let range { next = min(max(next, range.lowerBound), range.upperBound) }
        if integer { next = next.rounded() }
        if next != value { change(next) }
    }

    var body: some View {
        let shown = live ?? value
        GeometryReader { proxy in
            ZStack(alignment: .leading) {
                RoundedRectangle(cornerRadius: 7, style: .continuous).fill(Theme.well)
                if let range, typed == nil {
                    let fraction = (shown - range.lowerBound) / (range.upperBound - range.lowerBound)
                    RoundedRectangle(cornerRadius: 7, style: .continuous)
                        .fill(Theme.blue.opacity(origin == nil ? 0.26 : 0.42))
                        .frame(width: max(0, proxy.size.width * min(max(fraction, 0), 1)))
                }
                if typed != nil {
                    TextField("", text: Binding(get: { typed ?? "" }, set: { typed = $0 }))
                        .textFieldStyle(.plain)
                        .font(Theme.mono(12))
                        .foregroundStyle(Theme.ink)
                        .multilineTextAlignment(alignment == .trailing ? .trailing : .center)
                        .padding(.horizontal, 6)
                        .focused($typing)
                        .onSubmit { commit() }
                        .onExitCommand {
                            typed = nil
                            NotificationCenter.default.post(name: .studioFieldDone, object: nil)
                        }
                        .onChange(of: typing) { _, focused in if !focused { commit() } }
                } else {
                    Text(written(shown) + unit)
                        .font(Theme.mono(12)).foregroundStyle(Theme.ink).monospacedDigit().lineLimit(1)
                        .padding(.horizontal, alignment == .center ? 0 : 6)
                        .frame(maxWidth: .infinity, alignment: alignment)
                }
                RoundedRectangle(cornerRadius: 7, style: .continuous)
                    .strokeBorder(hovering || origin != nil || typed != nil ? Theme.blue.opacity(0.7) : Color.clear, lineWidth: 1)
            }
            .contentShape(Rectangle())
            .onTapGesture {
                guard typed == nil else { return }
                typed = written(value)
                DispatchQueue.main.async { typing = true }
            }
            .gesture(
                DragGesture(minimumDistance: 2)
                    .onChanged { drag in
                        let start = origin ?? value
                        if origin == nil { origin = value }
                        let span = range.map { $0.upperBound - $0.lowerBound } ?? max(abs(start), 1) * 2
                        var next = start + Double(drag.translation.width / max(proxy.size.width, 1)) * span
                        if let range { next = min(max(next, range.lowerBound), range.upperBound) }
                        if integer { next = next.rounded() }
                        live = next
                        change(next)
                    }
                    .onEnded { _ in
                        origin = nil
                        live = nil
                    },
                including: typed == nil ? .all : .subviews
            )
            .onHover { hovering = $0 }
            .pointerStyle(typed == nil ? .columnResize : .horizontalText)
        }
        .frame(height: 24)
        .help("Drag to scrub, or click to edit.")
        .accessibilityElement(children: typed == nil ? .ignore : .contain)
        .accessibilityValue(written(shown) + unit)
        .accessibilityAdjustableAction { way in
            let step = range.map { ($0.upperBound - $0.lowerBound) / 20 } ?? max(abs(value) / 10, 1)
            var next = value + (way == .increment ? 1 : -1) * (integer ? max(step.rounded(), 1) : step)
            if let range { next = min(max(next, range.lowerBound), range.upperBound) }
            change(integer ? next.rounded() : next)
        }
    }
}

/// An on/off switch.
struct Switch: View {
    let on: Bool
    let change: (Bool) -> Void

    var body: some View {
        Button {
            change(!on)
        } label: {
            ZStack(alignment: on ? .trailing : .leading) {
                Capsule().fill(on ? Theme.gold : Color.white.opacity(0.14)).frame(width: 36, height: 20)
                Circle().fill(on ? Theme.onGold : Theme.ink).frame(width: 14, height: 14).padding(3)
            }
            .animation(.snappy(duration: 0.15), value: on)
        }
        .buttonStyle(.studio)
        .accessibilityValue(on ? "on" : "off")
    }
}

/// A choice among names. Up to three stand side by side. More open as a list under the field when it is pressed,
/// with a field to narrow them where there are many, and where a name of the person's own can be given, a field to
/// write it. The list floats over everything, so nothing around the field can cut it short or hide it.
struct ChoiceField: View {
    let options: [String]
    let selected: String
    var titles: [String: String] = [:]
    /// Whether a name besides those offered can be given.
    var custom = false
    let pick: (String) -> Void
    @State private var open = false

    var body: some View {
        if options.count <= 3 && !custom {
            choices
        } else {
            Button {
                open.toggle()
            } label: {
                HStack(spacing: 5) {
                    Text(selected.isEmpty ? "choose" : titles[selected] ?? selected).font(Theme.label(11, .bold)).lineLimit(1)
                    Image(systemName: "chevron.down").font(.system(size: 8, weight: .bold))
                }
                .foregroundStyle(Theme.onGold)
                .padding(.horizontal, 9)
                .frame(height: 22)
                .background(Capsule().fill(Theme.gold))
            }
            .buttonStyle(.studio)
            .accessibilityLabel(selected.isEmpty ? "choose" : titles[selected] ?? selected)
            .popover(isPresented: $open, arrowEdge: .bottom) {
                ChoiceList(options: options, selected: selected, titles: titles, custom: custom) { chosen in
                    open = false
                    if chosen != selected { pick(chosen) }
                }
            }
        }
    }

    private var choices: some View {
        FlowLayout(spacing: 4) {
            ForEach(options, id: \.self) { option in
                let on = option == selected
                Button {
                    pick(option)
                } label: {
                    Text(titles[option] ?? option)
                        .font(Theme.label(11, on ? .bold : .regular))
                        .foregroundStyle(on ? Theme.onGold : Theme.text)
                        .padding(.horizontal, 9)
                        .frame(height: 22)
                        .background(Capsule().fill(on ? Theme.gold : Color.white.opacity(0.08)))
                }
                .buttonStyle(.studio)
            }
        }
    }
}

/// What a choice opens: every name, the chosen one marked, and what narrows or adds to them.
private struct ChoiceList: View {
    let options: [String]
    let selected: String
    let titles: [String: String]
    let custom: Bool
    let pick: (String) -> Void
    @State private var filter = ""
    @State private var own = ""
    private static let row: CGFloat = 27

    private var shown: [String] {
        let words = filter.lowercased().split(separator: " ")
        guard !words.isEmpty else { return options }
        return options.filter { option in
            let name = (titles[option] ?? option).lowercased() + " " + option.lowercased()
            return words.allSatisfy { name.contains($0) }
        }
    }

    var body: some View {
        let shown = shown
        VStack(alignment: .leading, spacing: 6) {
            if options.count > 10 {
                WellField(symbol: "line.3.horizontal.decrease", prompt: "Filter", text: $filter)
            }
            ScrollView {
                VStack(alignment: .leading, spacing: 1) {
                    ForEach(shown, id: \.self) { option in
                        let on = option == selected
                        Button {
                            pick(option)
                        } label: {
                            HStack(spacing: 8) {
                                Image(systemName: "checkmark").font(.system(size: 10, weight: .bold)).foregroundStyle(Theme.gold).opacity(on ? 1 : 0)
                                Text(titles[option] ?? option).font(Theme.label(12, on ? .bold : .regular)).foregroundStyle(Theme.ink).lineLimit(1)
                                Spacer(minLength: 0)
                            }
                            .padding(.horizontal, 8)
                            .frame(height: ChoiceList.row - 1)
                            .background(RoundedRectangle(cornerRadius: 7, style: .continuous).fill(on ? Theme.selected : Color.clear))
                            .contentShape(Rectangle())
                        }
                        .buttonStyle(.studio)
                        .accessibilityLabel(titles[option] ?? option)
                    }
                    if shown.isEmpty {
                        Text("Nothing matches").font(Theme.label(12)).foregroundStyle(Theme.muted).padding(8)
                    }
                }
            }
            .frame(height: min(CGFloat(max(shown.count, 1)) * ChoiceList.row, 320))
            if custom {
                HStack(spacing: 6) {
                    TextField("", text: $own, prompt: Text("Custom").foregroundStyle(Theme.muted))
                        .textFieldStyle(.plain)
                        .font(Theme.label(12))
                        .foregroundStyle(Theme.ink)
                        .padding(.horizontal, 8)
                        .frame(height: 26)
                        .background(RoundedRectangle(cornerRadius: 7, style: .continuous).fill(Theme.well))
                        .onSubmit(use)
                    StepButton(symbol: "plus", label: "Add", enabled: !own.trimmingCharacters(in: .whitespaces).isEmpty) { use() }
                }
            }
        }
        .padding(8)
        .frame(width: 240)
    }

    private func use() {
        let name = own.trimmingCharacters(in: .whitespaces)
        if !name.isEmpty { pick(name) }
    }
}
