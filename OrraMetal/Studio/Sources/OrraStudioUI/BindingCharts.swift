import CoreGraphics
import Foundation
import OrraKit

// What a binding's answer looks like on a page: the words for its numbers, which of them share a chart, how an
// axis is laid out, and what else an answer holds besides numbers. All of it is worked out here from the rules
// the program gives with a binding, so the views decide nothing and the deciding can be tested without a window.

// MARK: - Words

/// The words for what goes into a binding and what comes out of it. The program says which part of a name is its
/// unit, so no unit is guessed here, and a name it gives none for has none.
enum BindingWords {
    /// A field's name as words, without its unit.
    static func label(_ key: String, _ rule: JSON) -> String {
        let stem = rule["x-stem"].stringValue ?? key
        let named = Property.name(stem)
        // What is left of a name may still end in letters that read as a unit elsewhere, such as the C of "phaseC".
        // Here it is known to be none, so the letters are put back.
        guard !named.unit.isEmpty else { return lettered(named.label, stem) }
        let last = stem.reversed().prefix { !$0.isUppercase && $0 != "_" }.count
        let word = stem.suffix(min(last + 1, stem.count)).trimmingCharacters(in: CharacterSet(charactersIn: "_"))
        return named.label + " " + (word.count > 1 ? word.lowercased() : word)
    }

    /// "Side a" is written "Side A": a letter that is a word of its own names one of several.
    private static func lettered(_ label: String, _ stem: String) -> String {
        let words = label.split(separator: " ", omittingEmptySubsequences: false)
        guard words.count > 1, let last = words.last, last.count == 1, let letter = stem.last, letter.isUppercase else { return label }
        return (words.dropLast().map(String.init) + [last.uppercased()]).joined(separator: " ")
    }

    /// A number of the answer by all of its names: "Phase · Kelvin".
    static func path(_ name: String, _ answers: JSON) -> String {
        var rule = answers, out: [String] = []
        for piece in name.split(separator: ".").map(String.init) {
            rule = rule["properties"][piece]
            out.append(label(piece, rule))
        }
        return out.joined(separator: " · ")
    }

    /// Something that goes in, by all of its names, as a chart's axis is called.
    static func input(_ name: String, _ card: BindingCard) -> String {
        let own = name.hasPrefix(BindingCard.config) ? String(name.dropFirst(BindingCard.config.count)) : name
        let pieces = own.split(separator: ".").map(String.init), lead = own == name ? "" : BindingCard.config
        var out: [String] = []
        for at in pieces.indices {
            let letter = at == pieces.count - 1 && at > 0 && ["x", "y", "z", "w"].contains(pieces[at])
            if letter { return out.joined(separator: " · ") + " " + pieces[at] }
            out.append(label(pieces[at], card.input(lead + pieces[...at].joined(separator: "."))?.rule ?? .null))
        }
        return out.joined(separator: " · ")
    }

    static func unit(_ rule: JSON) -> String {
        let unit = rule["x-unit"].stringValue ?? ""
        return StageUnit.follows(unit) ? unit : ""
    }

    /// A field with its words where a form's row looks for them.
    static func titled(_ field: StageField) -> StageField {
        StageField(name: field.name, rule: titled(field.rule, key: field.key))
    }

    private static func titled(_ rule: JSON, key: String) -> JSON {
        guard var changed = rule.objectValue else { return rule }
        changed["title"] = .string(label(key, rule))
        changed["x-unit"] = .string(unit(rule))
        for way in ["properties", "items"] {
            if way == "properties", let inner = rule["properties"].objectValue {
                changed["properties"] = .object(JSONObject(inner.members.map { JSONObject.Member(key: $0.key, value: titled($0.value, key: $0.key)) }))
            } else if way == "items", rule["items"]["properties"].objectValue != nil {
                changed["items"] = titled(rule["items"], key: key)
            }
        }
        return .object(changed)
    }

    /// A number as it is read: to four figures, and a large one in thousands or millions.
    static func number(_ value: Double) -> String {
        guard value.isFinite else { return "–" }
        let size = abs(value)
        if size >= 10_000 { return Property.large(.number(value)) ?? Property.trimmed(value) }
        if size >= 1000 || value == value.rounded() { return Property.trimmed((value * 10).rounded() / 10) }
        if size >= 100 { return Property.trimmed((value * 10).rounded() / 10) }
        if size >= 10 { return Property.trimmed((value * 100).rounded() / 100) }
        if size >= 0.001 { return Property.trimmed((value * 1000).rounded() / 1000) }
        return String(format: "%.3g", value)
    }

    /// A value on an axis whose marks are so far apart, with no more places than tell one from the next.
    static func tick(_ value: Double, step: Double) -> String {
        // Nothing is nothing on any axis, and has no thousands or millions to say.
        if value == 0 { return "0" }
        let size = abs(value)
        for (large, name) in [(1e9, "B"), (1e6, "M")] where size >= large || (step >= large / 10 && size > 0) {
            return CurveData.mark(value / large, step: step / large) + name
        }
        return CurveData.mark(value, step: step)
    }

    /// Every digit of a value, with its unit, for a tooltip.
    static func exact(_ value: JSON, unit: String) -> String {
        let text = value.arrayValue.map { $0.map { $0.doubleValue.map { "\($0)" } ?? "–" }.joined(separator: ", ") } ?? value.doubleValue.map { "\($0)" } ?? Property.text(value)
        return unit.isEmpty ? text : text + " " + unit
    }
}

// MARK: - An axis

/// One axis of a chart: the values it spans, and whether equal lengths of it are equal steps or equal factors.
struct BindingAxis: Equatable {
    let range: ClosedRange<Double>
    let log: Bool

    init(range: ClosedRange<Double>, log: Bool) {
        // An axis needs some length, and one by factors can only lie above nothing.
        self.range = range.upperBound > range.lowerBound ? range : (range.lowerBound - 0.5)...(range.lowerBound + 0.5)
        self.log = log && self.range.lowerBound > 0
    }

    /// The axis a chart's places lie along.
    init(places: [Double], log: Bool) {
        let low = places.min() ?? 0, high = places.max() ?? 1
        self.init(range: low...max(high, low), log: log)
    }

    /// The axis for what is read off lines. A quantity is measured from nothing, so that twice as much is twice as
    /// high, unless all of it lies far from nothing and its changes would be lost. Above nothing and over more than
    /// three decades it is laid out by factors.
    init(values spans: [ClosedRange<Double>]) {
        let low = spans.map(\.lowerBound).min() ?? 0, high = spans.map(\.upperBound).max() ?? 1
        if low > 0, high / low >= 1000 {
            self.init(range: low...high, log: true)
        } else if low > 0, high - low < high / 2 {
            self.init(range: BindingAxis.roomier(low, high), log: false)
        } else if high < 0, high - low < -low / 2 {
            self.init(range: BindingAxis.roomier(low, high), log: false)
        } else {
            self.init(range: min(low, 0)...max(high, 0), log: false)
        }
    }

    private static func roomier(_ low: Double, _ high: Double) -> ClosedRange<Double> {
        let room = max((high - low) * 0.08, max(abs(low), abs(high)) * 1e-6)
        return (low - room)...(high + room)
    }

    /// Where a value lies, from nothing at the start to one at the end. Beyond the ends it is not held back.
    func share(_ value: Double) -> Double {
        if log {
            guard value > 0 else { return 0 }
            return Foundation.log(value / range.lowerBound) / Foundation.log(range.upperBound / range.lowerBound)
        }
        return (value - range.lowerBound) / (range.upperBound - range.lowerBound)
    }

    /// The value at a share of the way, held within the ends.
    func value(_ share: Double) -> Double {
        let at = min(max(share, 0), 1)
        return log ? range.lowerBound * pow(range.upperBound / range.lowerBound, at) : range.lowerBound + (range.upperBound - range.lowerBound) * at
    }

    /// The marks on it, each with its text.
    func ticks(about count: Int) -> [(value: Double, text: String)] {
        guard log else {
            let found = CurveData.ticks(range, about: count)
            let step = found.count > 1 ? found[1] - found[0] : range.upperBound - range.lowerBound
            return found.map { ($0, BindingWords.tick($0, step: step)) }
        }
        // Whole decades, and where there are few of them their twos and fives as well.
        let first = Int(log10(range.lowerBound).rounded(.down)), last = Int(log10(range.upperBound).rounded(.up))
        let decades = last - first, every = max(Int((Double(decades) / Double(max(count, 1))).rounded(.up)), 1)
        var out: [Double] = []
        for decade in first...last {
            if decades > 3 {
                if (decade - first) % every == 0 { out.append(pow(10, Double(decade))) }
            } else {
                for part in [1.0, 2, 5] { out.append(part * pow(10, Double(decade))) }
            }
        }
        return out.filter { $0 >= range.lowerBound * (1 - 1e-9) && $0 <= range.upperBound * (1 + 1e-9) }.map { ($0, BindingWords.number($0)) }
    }
}

// MARK: - Which numbers share a chart

/// Numbers that are read against each other, over one pair of axes.
struct BindingChart: Identifiable, Equatable {
    struct Line: Identifiable, Equatable {
        let series: BindingSeries
        let label: String
        /// The colour it has for being about one, and nothing for a line that is told apart by its order.
        var tone = ""
        var id: String { series.name }
    }

    /// What its values are, which is how its lines are drawn.
    enum Form: Equatable {
        case amounts
        /// The place of a name in the list of them: a choice of the engine's.
        case choice([String])
        /// Nothing or one: a switch for each line, on a row of its own.
        case switches
    }

    let title: String
    let unit: String
    let form: Form
    let lines: [Line]
    var id: String { lines.map(\.id).joined(separator: "+") }

    /// No more lines than can be told apart at a glance.
    static let most = 4
    /// Numbers whose largest values differ by more than this would leave one of them a flat line.
    static let apart = 20.0

    /// The charts for every number that changes, in the order they came. The parts of a vector are one chart, and so
    /// are numbers that have their unit and their place in the answer in common and are of like size. A number
    /// without a unit is read against another only when their names say they are the same thing twice, as
    /// postureDamageA and postureDamageB do. What stays the same along the whole chart is a read-out and no line.
    static func group(_ curves: BindingCurves, _ card: BindingCard) -> [BindingChart] {
        struct Group {
            let key: String
            let unit: String
            let form: Form
            let parent: String
            var lines: [Line] = []
            var size = 0.0
        }
        var groups: [Group] = []
        for series in curves.series where !series.steady {
            guard let span = series.span, span.upperBound > span.lowerBound else { continue }
            let rule = card.answer(series.name)
            let pieces = series.name.split(separator: ".").map(String.init)
            let key = pieces.last ?? series.name
            let vector = pieces.count > 1 && ["x", "y", "z", "w"].contains(key) && rule["type"].stringValue == "array"
            let parent = pieces.dropLast().joined(separator: ".")
            let unit = BindingWords.unit(rule)
            let size = max(abs(span.lowerBound), abs(span.upperBound))
            if vector {
                let letters = rule["x-colour"].isNull ? ["x", "y", "z", "w"] : ["red", "green", "blue", "alpha"]
                let at = ["x", "y", "z", "w"].firstIndex(of: key) ?? 0
                let line = Line(series: series, label: letters[at], tone: rule["x-colour"].isNull ? "" : letters[at])
                if let found = groups.firstIndex(where: { $0.key == "vector:" + parent }) {
                    groups[found].lines.append(line)
                } else {
                    groups.append(Group(key: "vector:" + parent, unit: unit, form: .amounts, parent: parent, lines: [line], size: size))
                }
                continue
            }
            let line = Line(series: series, label: BindingWords.label(key, rule))
            if let names = rule["enum"].arrayValue?.compactMap(\.stringValue), !names.isEmpty {
                groups.append(Group(key: "choice:" + series.name, unit: "", form: .choice(names), parent: parent, lines: [line]))
                continue
            }
            if rule["type"].stringValue == "boolean" {
                if let found = groups.firstIndex(where: { $0.key == "switch:" + parent && $0.lines.count < most }) {
                    groups[found].lines.append(line)
                } else {
                    groups.append(Group(key: "switch:" + parent, unit: "", form: .switches, parent: parent, lines: [line]))
                }
                continue
            }
            // A share has a unit as far as this goes: two of them are measured on one scale.
            let measured = rule["x-unit"].stringValue ?? ""
            let own = measured.isEmpty ? "kin:" : "unit:" + measured + ":"
            let fits = groups.firstIndex { group in
                guard group.key == own + parent, group.lines.count < most, size <= group.size * apart, group.size <= size * apart else { return false }
                return !measured.isEmpty || group.lines.allSatisfy { kin($0.series.name, series.name) }
            }
            if let fits {
                groups[fits].lines.append(line)
                groups[fits].size = max(groups[fits].size, size)
            } else {
                groups.append(Group(key: own + parent, unit: unit, form: .amounts, parent: parent, lines: [line], size: size))
            }
        }
        return groups.map { group in
            BindingChart(title: title(group.lines.map(\.label), parent: group.parent, vector: group.key.hasPrefix("vector:"), card), unit: group.unit, form: group.form, lines: group.lines)
        }
    }

    /// Whether two names are the same thing said twice: every word but one is the same.
    static func kin(_ one: String, _ other: String) -> Bool {
        let first = SystemsFinder.words(one), second = SystemsFinder.words(other)
        guard first.count == second.count, first.count > 1 else { return false }
        return zip(first, second).filter { $0 != $1 }.count == 1
    }

    /// What a chart is called: its one line, the vector whose parts it shows, the words its lines begin with, the
    /// record they are in, or else their own names.
    private static func title(_ labels: [String], parent: String, vector: Bool, _ card: BindingCard) -> String {
        let record = parent.split(separator: ".").last.map { BindingWords.label(String($0), card.answer(parent)) } ?? ""
        if vector { return record }
        guard labels.count > 1 else { return labels.first ?? "" }
        let words = labels.map { $0.split(separator: " ") }
        var shared = 0
        while let word = words[0].indices.contains(shared) ? words[0][shared] : nil, words.allSatisfy({ $0.indices.contains(shared) && $0[shared].lowercased() == word.lowercased() }) { shared += 1 }
        if shared > 0 { return words[0].prefix(shared).joined(separator: " ") }
        if !record.isEmpty { return record }
        return labels.prefix(3).joined(separator: ", ") + (labels.count > 3 ? "…" : "")
    }

    /// The axis its values are read on, with another answer's lines of the same names when one is held against it.
    func axis(with held: [BindingSeries]) -> BindingAxis {
        switch form {
        case .choice(let names): return BindingAxis(range: 0...Double(max(names.count - 1, 1)), log: false)
        case .switches: return BindingAxis(range: 0...1, log: false)
        case .amounts: return BindingAxis(values: (lines.map(\.series) + held).compactMap(\.span))
        }
    }
}

// MARK: - What else an answer holds

/// An answer taken apart into what a page shows each in its own way. Nothing of it is left out: what fits none of
/// the ways is a read-out that says how much of it there is.
struct BindingContents: Equatable {
    /// One value that is read by itself.
    struct Reading: Identifiable, Equatable {
        let name: String
        let label: String
        /// The record it is in, as words, or nothing.
        let record: String
        let unit: String
        let value: JSON
        /// The names of a choice, for a value that is the place of one of them.
        let names: [String]
        /// Red, green and blue as a screen takes them, for a value that is a colour.
        let colour: SIMD3<Double>?
        var id: String { name }

        /// Its value as text, without the unit.
        var text: String { Reading.text(value) }

        static func text(_ value: JSON) -> String {
            if let parts = value.arrayValue, !parts.isEmpty, parts.allSatisfy({ $0.doubleValue != nil || $0.isNull }) {
                return parts.map { $0.doubleValue.map(BindingWords.number) ?? "–" }.joined(separator: "  ")
            }
            if value.boolValue == nil, let number = value.doubleValue { return BindingWords.number(number) }
            if let words = value.stringValue, words.count < 40, !words.isEmpty, !words.contains(" ") { return words.allSatisfy(\.isHexDigit) ? words : StageWords.name(words) }
            return Property.text(value)
        }

        /// Whether a chart or a grid can be made of it.
        var isNumber: Bool { value.boolValue == nil && value.doubleValue != nil }

        /// Its value at a place of the curves. Words have no curve, and stay as they are.
        func at(_ place: Int, of curves: BindingCurves) -> JSON {
            func found(_ name: String) -> BindingSeries? { curves.series.first { $0.name == name } }
            func number(_ series: BindingSeries) -> JSON { series.at(place).map { .number($0) } ?? .null }
            if let parts = value.arrayValue {
                let letters = ["x", "y", "z", "w"].prefix(parts.count), each = letters.map { found(name + "." + $0) }
                return each.contains { $0 == nil } ? value : .array(each.compactMap { $0 }.map(number))
            }
            guard let series = found(name) else { return value }
            guard let amount = series.at(place) else { return .null }
            if value.boolValue != nil { return .bool(amount >= 0.5) }
            if !names.isEmpty { return names.indices.contains(Int(amount)) ? .string(names[Int(amount)]) : value }
            return .number(amount)
        }
    }

    /// A list of numbers, as a line along what the binding says it runs along, or along its own places.
    struct Line: Identifiable, Equatable {
        let name: String
        let label: String
        let unit: String
        let values: [Double?]
        let axis: BindingCard.Axis?
        var id: String { name }
    }

    struct Table: Identifiable, Equatable {
        struct Column: Identifiable, Equatable {
            let name: String
            let label: String
            let unit: String
            var id: String { name }
        }
        let name: String
        let label: String
        let columns: [Column]
        let rows: [JSON]
        /// How many there were, when the list was cut.
        let whole: Int
        var id: String { name }
    }

    /// Places in the world or on a plane, in the order they came.
    struct Places: Identifiable, Equatable {
        let name: String
        let label: String
        let unit: String
        let points: [SIMD3<Double>]
        /// Whether one follows the other, as the corners of a path do.
        let follows: Bool
        var id: String { name }
    }

    struct Picture: Identifiable, Equatable {
        let name: String
        let label: String
        let width: Int
        let height: Int
        /// The largest value in it, where one is white.
        let peak: Double
        let pixels: Data
        var id: String { name }
    }

    var readings: [Reading] = []
    var lines: [Line] = []
    var tables: [Table] = []
    var places: [Places] = []
    var pictures: [Picture] = []

    /// Whether any of it is of one moment alone, and has to be asked for again when a performance is looked at at
    /// another. The single numbers are in the curves.
    var isOfAMoment: Bool { !lines.isEmpty || !tables.isEmpty || !places.isEmpty || !pictures.isEmpty }

    init() {}

    init(_ answer: BindingAnswer, _ card: BindingCard) {
        for member in answer.values.objectValue?.members ?? [] {
            take(member.value, member.key, member.key, rule: card.answers["properties"][member.key], record: "", answer, card)
        }
    }

    /// Words that say the places of a list follow one another.
    private static let ways: Set<String> = ["path", "waypoints", "route", "trail", "trajectory", "curve", "spline", "corners", "knots", "samples", "streamline"]

    private mutating func take(_ value: JSON, _ name: String, _ key: String, rule: JSON, record: String, _ answer: BindingAnswer, _ card: BindingCard) {
        let label = BindingWords.label(key, rule), unit = BindingWords.unit(rule)
        func read(_ value: JSON) {
            readings.append(Reading(
                name: name, label: label, record: record, unit: unit, value: value, names: rule["enum"].arrayValue?.compactMap(\.stringValue) ?? [],
                colour: BindingContents.colour(value, rule)))
        }
        if rule["x-picture"].boolValue == true {
            if let picture = BindingContents.picture(value, name, label) { pictures.append(picture) } else { read(.null) }
            return
        }
        switch value {
        case .object(let inner):
            for member in inner.members {
                take(member.value, name + "." + member.key, member.key, rule: rule["properties"][member.key], record: label, answer, card)
            }
        case .array(let items):
            let each = rule["items"]
            // Two to four numbers that the rule says are one quantity.
            if let parts = rule["minItems"].intValue, parts == rule["maxItems"].intValue, parts >= 2, parts <= 4, each["type"].stringValue == "number" { return read(value) }
            if items.isEmpty { return read(.string("none")) }
            if each["type"].stringValue == "object" {
                table(items, name, label, each, answer)
                return
            }
            if items.allSatisfy({ $0.arrayValue != nil }) {
                spots(items, name, label, unit: unit, key: key)
                return
            }
            if items.allSatisfy({ ($0.doubleValue != nil && $0.boolValue == nil) || $0.isNull }) {
                lines.append(Line(name: name, label: label, unit: unit, values: items.map(\.doubleValue), axis: card.axes[name]))
                return
            }
            // A list of words or switches.
            let said = items.prefix(12).map { Reading.text($0) }.joined(separator: ", ")
            read(.string(items.count > 12 ? said + ", and \(items.count - 12) more" : said))
        default:
            read(value)
        }
    }

    private mutating func table(_ rows: [JSON], _ name: String, _ label: String, _ rule: JSON, _ answer: BindingAnswer) {
        var columns: [Table.Column] = []
        func add(_ rules: JSON, _ lead: String) {
            for member in rules["properties"].objectValue?.members ?? [] {
                let full = lead.isEmpty ? member.key : lead + "." + member.key
                if member.value["type"].stringValue == "object" {
                    add(member.value, full)
                } else {
                    columns.append(Table.Column(name: full, label: BindingWords.label(member.key, member.value), unit: BindingWords.unit(member.value)))
                }
            }
        }
        add(rule, "")
        tables.append(Table(name: name, label: label, columns: columns, rows: rows, whole: answer.cut[name] ?? rows.count))
        // The first member of a record that is a place is where the record is.
        for column in columns {
            let place = BindingCard.rule(column.name, in: rule)
            guard !place["x-place"].isNull else { continue }
            let points = rows.compactMap { BindingContents.point(BindingContents.at($0, column.name)) }
            if points.count > 1 {
                places.append(Places(name: name + "." + column.name, label: label, unit: column.unit, points: points, follows: BindingContents.follows(name)))
            }
            return
        }
    }

    private mutating func spots(_ items: [JSON], _ name: String, _ label: String, unit: String, key: String) {
        let points = items.compactMap(BindingContents.point)
        guard points.count == items.count, points.count > 1 else {
            readings.append(Reading(name: name, label: label, record: "", unit: "", value: .string("\(items.count)"), names: [], colour: nil))
            return
        }
        places.append(Places(name: name, label: label, unit: unit, points: points, follows: BindingContents.follows(name)))
    }

    private static func follows(_ name: String) -> Bool { SystemsFinder.words(name).contains { ways.contains($0) } }

    static func at(_ record: JSON, _ name: String) -> JSON { name.split(separator: ".").reduce(record) { $0[String($1)] } }

    private static func point(_ value: JSON) -> SIMD3<Double>? {
        guard let parts = value.arrayValue?.compactMap(\.doubleValue), parts.count == value.arrayValue?.count, (2...3).contains(parts.count) else { return nil }
        return SIMD3(parts[0], parts[1], parts.count > 2 ? parts[2] : 0)
    }

    /// A colour as a screen takes it. One that is light which adds up is encoded first, as the engine's own pictures
    /// are, and what a screen cannot show is held at its edge.
    private static func colour(_ value: JSON, _ rule: JSON) -> SIMD3<Double>? {
        guard let kind = rule["x-colour"].stringValue, let parts = value.arrayValue?.compactMap(\.doubleValue), parts.count >= 3 else { return nil }
        let shown = parts.prefix(3).map { part -> Double in
            let held = min(max(part, 0), 1)
            // Full is full: the curve's own arithmetic lands a hair short of one there.
            if kind == "display" || held >= 1 { return held }
            return held <= 0.0031308 ? 12.92 * held : 1.055 * pow(held, 1 / 2.4) - 0.055
        }
        return SIMD3(shown[0], shown[1], shown[2])
    }

    private static func picture(_ value: JSON, _ name: String, _ label: String) -> Picture? {
        guard let width = value["width"].intValue.map(Int.init), let height = value["height"].intValue.map(Int.init), width > 0, height > 0, width <= 4096, height <= 4096,
            let text = value["rgba"].stringValue, let pixels = Data(base64Encoded: text), pixels.count == width * height * 4
        else { return nil }
        return Picture(name: name, label: label, width: width, height: height, peak: value["peak"].doubleValue ?? 0, pixels: pixels)
    }
}

/// What is done with charts that no one chart can do by itself.
enum BindingCharts {
    /// The lines of an answer as charts: those along the same thing, in the same unit and of like size, together.
    static func group(_ lines: [BindingContents.Line]) -> [(chart: BindingChart, curves: BindingCurves.Places)] {
        var out: [(chart: BindingChart, curves: BindingCurves.Places)] = []
        for line in lines {
            let count = line.values.count
            let series = BindingSeries(name: line.name, values: line.values)
            let size = series.span.map { max(abs($0.lowerBound), abs($0.upperBound)) } ?? 0
            let fits = out.firstIndex { each in
                guard each.chart.unit == line.unit, each.chart.lines.count < BindingChart.most, each.curves.count == count, each.curves.axis == line.axis else { return false }
                let other = each.chart.lines[0].series.span.map { max(abs($0.lowerBound), abs($0.upperBound)) } ?? 0
                return size <= other * BindingChart.apart && other <= size * BindingChart.apart
            }
            if let fits {
                let chart = out[fits].chart
                let labels = chart.lines.map(\.label) + [line.label]
                out[fits].chart = BindingChart(
                    title: labels.joined(separator: ", "), unit: chart.unit, form: .amounts, lines: chart.lines + [BindingChart.Line(series: series, label: line.label)])
            } else {
                out.append((BindingChart(title: line.label, unit: line.unit, form: .amounts, lines: [BindingChart.Line(series: series, label: line.label)]), BindingCurves.Places(count: count, axis: line.axis)))
            }
        }
        return out
    }
}

extension BindingCurves {
    /// Lines of an answer that is held, to be drawn behind the ones of now. Nothing when there are none.
    init?(lines: [BindingContents.Line], x: [Double]) {
        guard !lines.isEmpty else { return nil }
        self.init(x: x, series: lines.map { BindingSeries(name: $0.name, values: $0.values) })
    }

    /// The places of a list of numbers along what the binding says it runs along, or along their own order.
    struct Places: Equatable {
        let count: Int
        let axis: BindingCard.Axis?

        var x: [Double] {
            let first = axis?.first ?? 0, last = axis?.last ?? Double(max(count - 1, 0))
            return (0..<count).map { count > 1 ? first + (last - first) * Double($0) / Double(count - 1) : first }
        }
        /// What is written under the chart.
        var label: String {
            guard let axis else { return "Index" }
            return axis.unit.isEmpty ? StageWords.name(axis.stem) : StageWords.name(axis.stem) + ", " + axis.unit
        }
    }
}
