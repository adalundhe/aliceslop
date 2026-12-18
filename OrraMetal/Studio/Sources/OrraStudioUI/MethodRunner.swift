import OrraKit
import SwiftUI

/// One engine method as something to fill in and run: its parameters as fields built from the
/// schema the game published, a Run button, and the answer underneath. Used wherever a method is
/// offered, so every method the game has can be called by hand.
struct MethodRunner: View {
    let game: StudioModel
    let method: MethodInfo
    /// Beside the thing it belongs to, where the owner's name and a description would only repeat it.
    var brief = false
    /// Parameters that whoever shows the form has filled in already, such as the id of the thing it is beside.
    var fixed = JSONObject()
    @State private var values: [String: String] = [:]
    @State private var output: String?
    @State private var failed = false

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack(alignment: .firstTextBaseline, spacing: 8) {
                if brief {
                    Text(Property.name(method.name.split(separator: ".").dropFirst().joined(separator: "_")).label).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).help(method.name + "\n" + method.summary)
                } else {
                    Text(method.name).font(Theme.mono(13)).foregroundStyle(Theme.ink).copyable(method.name)
                    Chip(text: method.access, tint: method.access == "read" ? nil : (method.access == "destructive" ? Theme.red : Theme.amber))
                }
                Spacer(minLength: 0)
                if game.connected {
                    Button(action: run) {
                        HStack(spacing: 5) {
                            Image(systemName: "play.fill").font(.system(size: 9, weight: .bold))
                            Text("Run").font(Theme.label(12, .bold))
                        }
                        .foregroundStyle(Theme.onGold)
                        .padding(.horizontal, 12)
                        .frame(height: 26)
                        .background(Capsule().fill(Theme.gold))
                    }
                    .buttonStyle(.studio)
                }
            }
            if !method.summary.isEmpty, !brief {
                Text(method.summary).font(Theme.label(12)).foregroundStyle(Theme.muted).lineLimit(2).fixedSize(horizontal: false, vertical: true).help(method.summary)
            }
            ForEach(method.properties.filter { fixed[$0.name] == nil }, id: \.name) { property in
                ParameterField(
                    name: property.name, label: brief ? Property.name(property.name).label : nil, schema: property.schema, required: method.required.contains(property.name),
                    text: Binding(get: { values[property.name] ?? "" }, set: { values[property.name] = $0 }), submit: run
                )
            }
            if let output {
                ScrollView {
                    Text(output)
                        .font(Theme.mono(11.5))
                        .foregroundStyle(failed ? Theme.red : Theme.text)
                        .textSelection(.enabled)
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(10)
                }
                .frame(maxHeight: 220)
                .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Theme.well))
            }
        }
        .padding(12)
        .card()
    }

    /// Calls the method with what the fields hold. The game checks every value and answers a wrong
    /// one with a sentence, which is shown as it came.
    private func run() {
        var params = fixed
        for property in method.properties where fixed[property.name] == nil {
            let text = (values[property.name] ?? "").trimmingCharacters(in: .whitespaces)
            if text.isEmpty { continue }
            switch property.schema["type"].stringValue {
            case "number": params[property.name] = Double(text).map { JSON($0) } ?? .string(text)
            case "integer": params[property.name] = Int(text).map { JSON($0) } ?? .string(text)
            case "boolean": params[property.name] = .bool(text == "true")
            default: params[property.name] = .string(text)
            }
        }
        game.request(method.name, .object(params)) { result in
            switch result {
            case .success(let value):
                failed = false
                output = value.pretty()
            case .failure(let problem):
                failed = true
                output = problem.message
            }
        }
    }
}

/// One parameter: a field for a number or text, chips for a choice.
struct ParameterField: View {
    let name: String
    /// What to call it, where that is not its own name.
    var label: String?
    let schema: JSON
    let required: Bool
    @Binding var text: String
    let submit: () -> Void

    private var choices: [String] {
        if schema["type"].stringValue == "boolean" { return ["true", "false"] }
        return (schema["enum"].arrayValue ?? []).compactMap(\.stringValue)
    }

    private var hint: String {
        if let least = schema["minimum"].doubleValue, let most = schema["maximum"].doubleValue {
            return "\(Property.trimmed(least)) – \(Property.trimmed(most))"
        }
        return required ? "required" : "optional"
    }

    var body: some View {
        HStack(alignment: .center, spacing: 10) {
            Text(label ?? name)
                .font(label == nil ? Theme.mono(12) : Theme.label(12))
                .foregroundStyle(required ? Theme.ink : Theme.text)
                .frame(width: 84, alignment: .leading)
                .help(schema["description"].stringValue ?? "")
            if choices.isEmpty {
                TextField("", text: $text, prompt: Text(hint).foregroundStyle(Theme.muted))
                    .textFieldStyle(.plain)
                    .font(Theme.mono(12))
                    .foregroundStyle(Theme.ink)
                    .padding(.horizontal, 8)
                    .frame(height: 26)
                    .background(RoundedRectangle(cornerRadius: 8, style: .continuous).fill(Theme.well))
                    .onSubmit(submit)
                    .accessibilityLabel(name)
            } else {
                ChoiceField(options: choices, selected: text) { text = text == $0 ? "" : $0 }
            }
        }
    }
}
