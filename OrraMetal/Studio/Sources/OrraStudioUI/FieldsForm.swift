import OrraKit
import SwiftUI
import UniformTypeIdentifiers

/// What a form of fields is a form of: where a changed value goes, and what its owner can say of a field. A thing
/// on a stage is one, and so is what goes into a binding. The form itself knows neither.
struct FormTarget {
    /// Takes a value for the place the steps lead to. Null asks for the usual value again.
    let set: ([JSONText.Step], JSON) -> Void
    /// The colour of a field's name, for a field that plays a part where the form is shown, and a few words on
    /// that part for its tooltip.
    var tint: (StageField) -> Color? = { _ in nil }
    var hint: (StageField) -> String = { _ in "" }
    /// What pressing a field's name does. Nil for a name that is only read.
    var press: (StageField) -> (() -> Void)? = { _ in nil }
    /// For a field that names another thing: the things of these kinds it may name, each with what it is called,
    /// and whether a name of the person's own is taken as well. Nil where nothing can be named, and a name is typed.
    var named: (([String]) -> (offered: [(id: String, title: String)], free: Bool))?
    /// Shows a thing a field names.
    var open: (String) -> Void = { _ in }
    /// Where a file is looked for, and what is written for one that was chosen. Nil where a file's path is typed.
    var files: (folder: URL, kept: (URL) -> String)?

    init(set: @escaping ([JSONText.Step], JSON) -> Void) { self.set = set }
}

/// A form made from a description of fields: the ones to see at once, and the rest a step away. Nothing here knows
/// what a field is for. Each is shown by what its description says it is, and only while it applies.
struct FieldsForm: View {
    let first: [StageField]
    let rest: [StageField]
    let target: FormTarget
    /// Reads a value by its field's name.
    let read: (String) -> JSON
    @State private var more = false
    @State private var unfolded: Set<String> = []

    /// How many fields are shown as one list. More are laid out by their parts.
    private static let short = 14

    /// The engine names the settings that belong together alike: every setting of a gobo begins with "gobo".
    /// A long struct is laid out by those names, a few words each, so that it is a short list of parts and
    /// not a wall of numbers. What stands alone comes first.
    static func parts(_ fields: [StageField]) -> [(title: String, fields: [StageField])] {
        func word(_ field: StageField) -> String {
            if case .group = field.form { return field.key }
            var rest = Substring(field.key)
            if rest.hasPrefix("base"), rest.dropFirst(4).first?.isUppercase == true { rest = rest.dropFirst(4) }
            var out = ""
            for (index, character) in rest.enumerated() {
                if index > 0, character.isUppercase || character == "_" { break }
                out.append(character)
            }
            return out.lowercased()
        }
        var order: [String] = []
        var by: [String: [StageField]] = [:]
        for field in fields {
            let key = word(field)
            if by[key] == nil { order.append(key) }
            by[key, default: []].append(field)
        }
        var out: [(title: String, fields: [StageField])] = []
        var alone: [StageField] = []
        for key in order {
            let members = by[key] ?? []
            let group: Bool = { if case .group? = members.first?.form { return true } else { return false } }()
            if members.count >= 3 || group { out.append((StageWords.name(key), members)) } else { alone += members }
        }
        return (alone.isEmpty ? [] : [("", alone)]) + out
    }

    private func row(_ field: StageField) -> some View {
        FieldRow(target: target, field: field, steps: StageEdit.steps(field.name), read: read)
    }

    var body: some View {
        let first = first.filter { $0.applies(read) }, rest = rest.filter { $0.applies(read) }
        VStack(alignment: .leading, spacing: 12) {
            if !first.isEmpty {
                VStack(alignment: .leading, spacing: 8) {
                    ForEach(first) { row($0) }
                }
                .padding(12)
                .card()
            }
            if !rest.isEmpty {
                // With nothing to see first, the rest is the form, and has no heading to open it by.
                if !first.isEmpty {
                    Button {
                        more.toggle()
                    } label: {
                        HStack(spacing: 6) {
                            Image(systemName: "chevron.right").font(.system(size: 9, weight: .bold)).rotationEffect(.degrees(more ? 90 : 0))
                            Text("More").font(Theme.label(12, .bold))
                            Text("\(rest.count)").font(Theme.label(11)).foregroundStyle(Theme.muted)
                            Spacer(minLength: 0)
                        }
                        .foregroundStyle(Theme.text)
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.studio)
                }
                if more || first.isEmpty {
                    // A short list is shown whole. A long one is shown as its parts, each a step away.
                    let parts = rest.count > FieldsForm.short ? FieldsForm.parts(rest) : [("", rest)]
                    VStack(alignment: .leading, spacing: 8) {
                        ForEach(parts, id: \.title) { part in
                            if part.title.isEmpty {
                                ForEach(part.fields) { row($0) }
                            } else {
                                Button {
                                    if !unfolded.insert(part.title).inserted { unfolded.remove(part.title) }
                                } label: {
                                    HStack(spacing: 6) {
                                        Image(systemName: "chevron.right").font(.system(size: 8, weight: .bold)).rotationEffect(.degrees(unfolded.contains(part.title) ? 90 : 0))
                                        Text(part.title).font(Theme.label(12, .bold))
                                        Spacer(minLength: 0)
                                        Text("\(part.fields.count)").font(Theme.label(11)).foregroundStyle(Theme.muted)
                                    }
                                    .foregroundStyle(Theme.text)
                                    .frame(height: 22)
                                    .contentShape(Rectangle())
                                }
                                .buttonStyle(.studio)
                                if unfolded.contains(part.title) {
                                    ForEach(part.fields) { field in
                                        // A part that is one group of the engine's is shown without the group's own heading.
                                        if case .group = field.form, part.fields.count == 1 {
                                            ForEach(field.members.filter { $0.applies(read) }) { row($0) }
                                        } else {
                                            row(field)
                                        }
                                    }
                                }
                            }
                        }
                    }
                    .padding(12)
                    .card()
                }
            }
        }
    }
}

/// One field of whatever a form is of, or of an entry in one of its lists.
struct FieldRow: View {
    let target: FormTarget
    /// The field as the engine declares it. What is shown is the field as it stands beside the values it goes
    /// by: see `field`.
    let declared: StageField
    /// The way to the value from what the form is of.
    let steps: [JSONText.Step]
    /// The way to what the field's name is counted from: the thing itself, or one entry of a list.
    var root: [JSONText.Step] = []
    /// Reads a value beside this one, by name: the thing's for a field of the thing, the entry's for a field of
    /// an entry.
    let read: (String) -> JSON
    @Environment(\.stageInHand) private var inHand

    init(target: FormTarget, field: StageField, steps: [JSONText.Step], root: [JSONText.Step] = [], read: @escaping (String) -> JSON) {
        self.target = target
        self.declared = field
        self.steps = steps
        self.root = root
        self.read = read
    }

    private var field: StageField { declared.seen(read) }

    private func set(_ value: JSON) { target.set(steps, value) }

    private var value: JSON {
        let own = read(field.name)
        // A slot that has been given a form keeps a name. Where nothing is written yet, its usual one.
        if own.stringValue == nil, case .choice = field.form { return field.usual }
        return own
    }

    /// The words for it: its part's, where it is a slot with a part to play, and the engine's name otherwise.
    private var words: (label: String, unit: String, unitInterval: Bool) {
        var words = StageWords.field(field.key)
        if let title = field.rule["title"].stringValue { words.label = title }
        if let unit = field.rule["x-unit"].stringValue { words.unit = unit }
        return words
    }

    var body: some View {
        let words = words
        switch field.form {
        case .group:
            VStack(alignment: .leading, spacing: 8) {
                Text(words.label.uppercased()).font(Theme.display(11)).tracking(0.9).foregroundStyle(Theme.muted).padding(.top, 4)
                ForEach(field.members.filter { $0.applies(read) }) { member in
                    FieldRow(target: target, field: member, steps: root + StageEdit.steps(member.name), root: root, read: read)
                }
            }
        case .list(let most):
            FieldList(target: target, field: field, steps: steps, entries: value.arrayValue ?? [], most: most)
        case .vector(4) where field.isTurn:
            // A turn is three angles to a person, whatever the engine keeps it as.
            let angles = StageEdit.angles((0..<4).map { value[$0].doubleValue ?? ($0 == 3 ? 1 : 0) })
            VStack(alignment: .leading, spacing: 4) {
                label(words.label)
                HStack(spacing: 4) {
                    ForEach(0..<3, id: \.self) { part in
                        NumberField(value: angles[part], unit: "°", alignment: .trailing) { next in
                            var all = angles
                            all[part] = next
                            set(.array(StageEdit.quaternion(all).map { .number($0) }))
                        }
                        .help(["Yaw (Z)", "Pitch (Y)", "Roll (X)"][part])
                    }
                }
            }
        case .vector(let parts):
            VStack(alignment: .leading, spacing: 4) {
                label(words.label)
                HStack(spacing: 4) {
                    ForEach(0..<parts, id: \.self) { part in
                        NumberField(value: value[part].doubleValue ?? 0, unit: part == parts - 1 ? words.unit : "", alignment: .trailing) { next in
                            var all = (0..<parts).map { value[$0].doubleValue ?? 0 }
                            all[part] = next
                            set(.array(all.map { .number($0) }))
                        }
                    }
                }
            }
        default:
            VStack(alignment: .leading, spacing: 3) {
                HStack(spacing: 10) {
                    label(words.label)
                    Spacer(minLength: 6)
                    control(words)
                }
                if let needs = field.needs(value.stringValue ?? "") {
                    Text("Requires \(needs) (unavailable in offline Stage).").font(Theme.label(11)).foregroundStyle(Theme.amber)
                        .help("Live runtime input only (inactive in offline Stage).")
                }
            }
        }
    }

    /// The field's name. Where the form's owner gives the field a part to play, the name has that part's colour and
    /// says it in its tooltip, and where pressing it does something, it is pressed.
    private func label(_ text: String) -> some View {
        let tint = target.tint(declared), hint = target.hint(declared), press = target.press(declared)
        let named = field.type.isEmpty ? field.key : "\(field.key) · \(field.type)"
        let words = Text(text).font(Theme.label(12, tint == nil ? .regular : .bold)).foregroundStyle(tint ?? Theme.text).lineLimit(1)
        return HStack(spacing: 6) {
            Group {
                if let press {
                    Button(action: press) { words.contentShape(Rectangle()) }.buttonStyle(.studio)
                } else {
                    words
                }
            }
            .help(hint.isEmpty ? named : hint + "\n" + named)
            .contextMenu {
                Button("Reset to default") { set(.null) }
            }
            // The dot it is held by in the picture.
            if inHand.contains(steps.path) { Circle().fill(Theme.ink.opacity(0.8)).frame(width: 5, height: 5).help("Drag it in the picture") }
        }
    }

    @ViewBuilder private func control(_ words: (label: String, unit: String, unitInterval: Bool)) -> some View {
        switch field.form {
        case .number(let integer):
            NumberField(
                value: value.doubleValue ?? 0, range: words.unitInterval ? 0...1 : nil, integer: integer, unit: words.unit, alignment: .trailing
            ) { set(integer ? .int(Int64($0.rounded())) : .number($0)) }
            .frame(width: 132)
        case .toggle:
            Switch(on: value.boolValue ?? false) { set(.bool($0)) }
        case .choice(let options):
            // A name the engine lists for it alone is chosen from them; one it only suggests can also be written.
            ChoiceField(options: options, selected: value.stringValue ?? "", titles: Dictionary(options.map { ($0, StageWords.name($0)) }, uniquingKeysWith: { first, _ in first }), custom: field.rule["enum"].isNull) {
                set(.string($0))
            }
        case .reference(let kinds):
            if let named = target.named {
                FieldLink(named: named(kinds), selected: value.stringValue ?? "", pick: { set(.string($0)) }, open: target.open)
            } else {
                StageText(text: value.stringValue ?? "") { set(.string($0)) }
            }
        case .text:
            if let types = field.files, let files = target.files {
                HStack(spacing: 6) {
                    StageText(text: value.stringValue ?? "", prompt: types.map { "." + $0 }.joined(separator: " ")) { set(.string($0)) }
                    Button {
                        let panel = NSOpenPanel()
                        panel.allowedContentTypes = types.compactMap { UTType(filenameExtension: $0) }
                        panel.allowsMultipleSelection = false
                        panel.directoryURL = files.folder
                        if panel.runModal() == .OK, let chosen = panel.url { set(.string(files.kept(chosen))) }
                    } label: {
                        Image(systemName: "folder").font(.system(size: 11, weight: .bold)).foregroundStyle(Theme.gold).frame(width: 24, height: 24)
                    }
                    .buttonStyle(.studio)
                    .help("Choose a file, or drag and drop onto the viewport.")
                }
            } else {
                StageText(text: value.stringValue ?? "") { set(.string($0)) }
            }
        default:
            Text(Property.text(value)).font(Theme.mono(12)).foregroundStyle(Theme.muted)
        }
    }
}

/// A field that names another thing: the ones it may name are offered, and a name of the person's own where
/// the engine takes any.
private struct FieldLink: View {
    let named: (offered: [(id: String, title: String)], free: Bool)
    let selected: String
    let pick: (String) -> Void
    let open: (String) -> Void

    var body: some View {
        let offered = named.offered, free = named.free
        let known = offered.contains { $0.id == selected }
        HStack(spacing: 6) {
            if !offered.isEmpty || !free {
                ChoiceField(
                    options: [""] + offered.map(\.id) + (known || selected.isEmpty ? [] : [selected]), selected: selected,
                    titles: Dictionary([("", free ? "Any" : "None")] + offered.map { ($0.id, $0.title) }, uniquingKeysWith: { first, _ in first }),
                    pick: pick)
            }
            if free, offered.isEmpty || !known {
                StageText(text: known ? "" : selected, prompt: "name", change: pick).frame(width: 96)
            }
            if known {
                Button { open(selected) } label: {
                    Image(systemName: "arrow.up.right").font(.system(size: 10, weight: .bold)).foregroundStyle(Theme.gold).frame(width: 22, height: 22)
                }
                .buttonStyle(.studio)
                .help("Select target")
            }
        }
    }
}

/// A list that is kept: the keys of a lane, what a zone sets, the knots of a rail. Each entry is a small form of
/// its own.
private struct FieldList: View {
    let target: FormTarget
    let field: StageField
    let steps: [JSONText.Step]
    let entries: [JSON]
    let most: Int?
    @State private var unfolded = false
    /// The entries whose every field is showing.
    @State private var whole: Set<Int> = []

    var body: some View {
        let members = field.members
        let vector: Int? = { if case .vector(let parts) = StageField(name: "", rule: field.rule["items"]).form { return parts } else { return nil } }()
        let words = StageWords.field(field.key)
        // A long list shows its ends and a count, until asked for the rest.
        let shown = unfolded || entries.count <= 4 ? Array(entries.indices) : [0, 1, entries.count - 1]
        VStack(alignment: .leading, spacing: 6) {
            HStack(spacing: 8) {
                Text(words.label).font(Theme.label(12, .bold)).foregroundStyle(Theme.text)
                Text("\(entries.count)").font(Theme.label(11)).foregroundStyle(Theme.muted)
                Spacer(minLength: 0)
                if most.map({ entries.count < $0 }) ?? true {
                    Button {
                        target.set(steps + [.index(entries.count)], fresh(vector))
                    } label: {
                        Image(systemName: "plus").font(.system(size: 10, weight: .bold)).foregroundStyle(Theme.gold).frame(width: 22, height: 22)
                            .background(Circle().fill(Theme.gold.opacity(0.14)))
                    }
                    .buttonStyle(.studio)
                    .help("Add entry")
                }
            }
            ForEach(shown, id: \.self) { index in
                let entry = entries[index]
                HStack(alignment: .top, spacing: 6) {
                    if let vector {
                        HStack(spacing: 4) {
                            ForEach(0..<vector, id: \.self) { part in
                                NumberField(value: entry[part].doubleValue ?? 0, unit: part == vector - 1 ? words.unit : "", alignment: .trailing) { next in
                                    var all = (0..<vector).map { entry[$0].doubleValue ?? 0 }
                                    all[part] = next
                                    target.set(steps + [.index(index)], .array(all.map { .number($0) }))
                                }
                            }
                        }
                    } else {
                        let beside = StageEdit.beside(entry, members)
                        // An entry of many fields shows its places, whatever has been changed and what its kind
                        // is made of, and the rest on request: a knot is where it is, and seldom more.
                        let applying = members.filter { $0.applies(beside) }
                        // One of the engine's catch-all structs shows the slots its kind uses. What every kind
                        // has, such as how long a condition must hold, is a step away.
                        let slotted = members.contains { !$0.rule["x-as"].isNull }
                        let brief = (applying.count > 5 || slotted) && !whole.contains(index)
                        let shownMembers = brief ? applying.filter { $0.isPlace || !entry[$0.name].isNull || $0.part(beside) != nil || $0.decides(members) } : applying
                        VStack(alignment: .leading, spacing: 5) {
                            ForEach(shownMembers) { member in
                                FieldRow(target: target, field: member, steps: steps + [.index(index)] + StageEdit.steps(member.name), root: steps + [.index(index)], read: beside)
                            }
                            if applying.count > 5 || slotted, applying.count > shownMembers.count || !brief {
                                Button {
                                    if !whole.insert(index).inserted { whole.remove(index) }
                                } label: {
                                    Text(brief ? "\(applying.count - shownMembers.count) more" : "Less").font(Theme.label(11, .bold)).foregroundStyle(Theme.gold)
                                        .frame(height: 18).contentShape(Rectangle())
                                }
                                .buttonStyle(.studio)
                            }
                        }
                    }
                    Button {
                        target.set(steps + [.index(index)], .null)
                    } label: {
                        Image(systemName: "xmark").font(.system(size: 8, weight: .bold)).foregroundStyle(Theme.muted).frame(width: 18, height: 18)
                    }
                    .buttonStyle(.studio)
                    .help("Remove entry")
                }
                .padding(8)
                .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Color.white.opacity(0.035)))
                if !unfolded, entries.count > 4, index == 1 {
                    Button { unfolded = true } label: {
                        Text("\(entries.count - 3) more").font(Theme.label(11, .bold)).foregroundStyle(Theme.gold).frame(maxWidth: .infinity, minHeight: 20)
                    }
                    .buttonStyle(.studio)
                }
            }
        }
    }

    /// A new entry: an empty one, which the engine fills with its usual values, or for a place the last
    /// place moved on a metre so it can be seen and taken hold of.
    private func fresh(_ vector: Int?) -> JSON {
        // A new entry starts the way the engine's own way of adding one leaves it.
        guard let vector else { return field.rule["items"]["x-fresh"].objectValue.map { .object($0) } ?? .object(JSONObject()) }
        var last = (0..<vector).map { entries.last?[$0].doubleValue ?? 0 }
        if !last.isEmpty { last[0] += 100 }
        return .array(last.map { .number($0) })
    }
}
