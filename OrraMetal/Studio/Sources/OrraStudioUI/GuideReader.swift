import AppKit
import OrraKit
import SwiftUI

/// One piece of a Markdown text: a heading, a paragraph, a block of code, a list item, a table, a
/// diagram, a formula, a picture. Each is identified by the line it starts on, which is also how a place in a
/// guide is linked to.
enum GuideBlock: Identifiable {
    case heading(level: Int, text: String, line: Int)
    case paragraph(String, line: Int)
    case code(String, language: String, line: Int)
    case diagram(Diagram, source: String, line: Int)
    case formula(String, line: Int)
    case item(text: String, depth: Int, marker: String, line: Int)
    case quote(String, line: Int)
    /// A quote that says what it is: NOTE, TIP, IMPORTANT, WARNING or CAUTION.
    case callout(kind: String, text: String, line: Int)
    case table([[String]], line: Int)
    /// A picture that has a line to itself, by the link the document gives.
    case picture(link: String, caption: String, line: Int)
    case rule(line: Int)

    var id: Int {
        switch self {
        case .heading(_, _, let line), .paragraph(_, let line), .code(_, _, let line), .diagram(_, _, let line), .formula(_, let line),
            .item(_, _, _, let line), .quote(_, let line), .callout(_, _, let line), .table(_, let line), .picture(_, _, let line), .rule(let line):
            return line
        }
    }

    /// The cells of a table row. A pipe with a backslash before it is part of its cell.
    static func cells(_ line: String) -> [String] {
        var out: [String] = []
        var cell = ""
        var escaped = false
        for character in line.trimmingCharacters(in: .whitespaces) {
            if escaped {
                if character != "|" { cell.append("\\") }
                cell.append(character)
                escaped = false
            } else if character == "\\" {
                escaped = true
            } else if character == "|" {
                out.append(cell.trimmingCharacters(in: .whitespaces))
                cell = ""
            } else {
                cell.append(character)
            }
        }
        if escaped { cell.append("\\") }
        out.append(cell.trimmingCharacters(in: .whitespaces))
        if out.first == "" { out.removeFirst() }
        if out.last == "" { out.removeLast() }
        return out
    }

    /// The link and caption of a line that is only a picture: "![A walk in profile](Walk.png)".
    static func picture(_ line: String) -> (link: String, caption: String)? {
        guard line.hasPrefix("!["), line.hasSuffix(")"), let middle = line.range(of: "](") else { return nil }
        let link = line[middle.upperBound...].dropLast()
        // A second picture on the line, or a title after the link, is more than this is for.
        guard !link.isEmpty, !link.contains("("), !link.contains(" ") else { return nil }
        return (String(link).removingPercentEncoding ?? String(link), String(line[line.index(line.startIndex, offsetBy: 2)..<middle.lowerBound]))
    }

    /// Splits a Markdown text into blocks. Only what the project's documents use is understood: headings,
    /// fenced code and diagrams, formulas, pictures, lists, quotes, pipe tables, rules, paragraphs.
    static func parse(_ text: String) -> [GuideBlock] {
        var out: [GuideBlock] = []
        var paragraph: [String] = []
        var start = 0
        let lines = text.split(separator: "\n", omittingEmptySubsequences: false).map(String.init)

        func flush() {
            if !paragraph.isEmpty { out.append(.paragraph(paragraph.joined(separator: " "), line: start)) }
            paragraph = []
        }
        func marker(_ line: String) -> (depth: Int, marker: String, text: String)? {
            let indent = line.prefix { $0 == " " }.count
            let rest = line.dropFirst(indent)
            for bullet in ["- ", "* ", "+ "] where rest.hasPrefix(bullet) {
                let body = String(rest.dropFirst(2))
                if body.hasPrefix("[ ] ") { return (indent / 2, "☐", String(body.dropFirst(4))) }
                if body.lowercased().hasPrefix("[x] ") { return (indent / 2, "☑", String(body.dropFirst(4))) }
                return (indent / 2, "•", body)
            }
            let digits = rest.prefix { $0.isNumber }
            if !digits.isEmpty, digits.count <= 3 {
                let after = rest.dropFirst(digits.count)
                if after.hasPrefix(". ") || after.hasPrefix(") ") { return (indent / 2, digits + ".", String(after.dropFirst(2))) }
            }
            return nil
        }

        var index = 0
        while index < lines.count {
            let line = lines[index]
            let trimmed = line.trimmingCharacters(in: .whitespaces)
            if trimmed.hasPrefix("```") || trimmed.hasPrefix("~~~") {
                flush()
                var body: [String] = []
                let first = index
                let indent = line.prefix { $0 == " " }.count
                let language = trimmed.drop { $0 == "`" || $0 == "~" }.split(separator: " ").first.map(String.init) ?? ""
                index += 1
                while index < lines.count, !lines[index].trimmingCharacters(in: .whitespaces).hasPrefix(String(trimmed.prefix(3))) {
                    // A block inside a list is indented with it; that much is not part of the code.
                    let lead = lines[index].prefix { $0 == " " }.count
                    body.append(String(lines[index].dropFirst(min(lead, indent))))
                    index += 1
                }
                let source = body.joined(separator: "\n")
                if language == "mermaid", let diagram = Diagram.parse(source) {
                    out.append(.diagram(diagram, source: source, line: first))
                } else {
                    out.append(.code(source, language: language, line: first))
                }
            } else if trimmed.isEmpty {
                flush()
            } else if trimmed.hasPrefix("$$") {
                flush()
                let first = index
                var body = String(trimmed.dropFirst(2))
                while !body.contains("$$"), index + 1 < lines.count {
                    index += 1
                    body += "\n" + lines[index].trimmingCharacters(in: .whitespaces)
                }
                let end = body.range(of: "$$")
                out.append(.formula((end.map { String(body[..<$0.lowerBound]) } ?? body).trimmingCharacters(in: .whitespacesAndNewlines), line: first))
                // What follows the formula on its line reads on as text.
                if let rest = end.map({ body[$0.upperBound...].trimmingCharacters(in: .whitespaces) }), rest.count > 1 {
                    start = index
                    paragraph = [rest]
                }
            } else if trimmed.hasPrefix("#"), trimmed.drop(while: { $0 == "#" }).hasPrefix(" "), trimmed.prefix(while: { $0 == "#" }).count <= 6 {
                flush()
                out.append(.heading(level: trimmed.prefix { $0 == "#" }.count, text: GuideCatalog.plain(String(trimmed.drop { $0 == "#" })), line: index))
            } else if let found = picture(trimmed) {
                flush()
                out.append(.picture(link: found.link, caption: found.caption, line: index))
            } else if trimmed.count >= 3, Set(trimmed).isSubset(of: ["-", "*", "_"]), Set(trimmed).count == 1 {
                flush()
                out.append(.rule(line: index))
            } else if trimmed.hasPrefix("|") {
                flush()
                var rows: [[String]] = []
                let first = index
                while index < lines.count, lines[index].trimmingCharacters(in: .whitespaces).hasPrefix("|") {
                    let cells = cells(lines[index])
                    // The row of dashes under the headings only says where the headings end.
                    if !cells.allSatisfy({ !$0.isEmpty && Set($0).isSubset(of: ["-", ":", " "]) }) { rows.append(cells) }
                    index += 1
                }
                out.append(.table(rows, line: first))
                continue
            } else if trimmed.hasPrefix(">") {
                flush()
                var body: [String] = []
                let first = index
                while index < lines.count, lines[index].trimmingCharacters(in: .whitespaces).hasPrefix(">") {
                    body.append(lines[index].trimmingCharacters(in: .whitespaces).dropFirst().trimmingCharacters(in: .whitespaces))
                    index += 1
                }
                var kind: String?
                if let opening = body.first, opening.hasPrefix("[!"), let close = opening.firstIndex(of: "]") {
                    kind = String(opening[opening.index(opening.startIndex, offsetBy: 2)..<close])
                    body[0] = String(opening[opening.index(after: close)...]).trimmingCharacters(in: .whitespaces)
                }
                // Paragraphs and list items keep their own lines.
                var joined = ""
                for piece in body {
                    if piece.isEmpty {
                        if !joined.isEmpty, !joined.hasSuffix("\n") { joined += "\n" }
                    } else if let item = marker(piece) {
                        joined += (joined.isEmpty || joined.hasSuffix("\n") ? "" : "\n") + item.marker + " " + item.text
                    } else {
                        joined += (joined.isEmpty || joined.hasSuffix("\n") ? "" : " ") + piece
                    }
                }
                joined = joined.trimmingCharacters(in: .whitespacesAndNewlines)
                out.append(kind.map { .callout(kind: $0, text: joined, line: first) } ?? .quote(joined, line: first))
                continue
            } else if let found = marker(line) {
                flush()
                var body = found.text
                let first = index
                // An indented line that is not itself something else carries the item on.
                while index + 1 < lines.count, lines[index + 1].hasPrefix("  "), marker(lines[index + 1]) == nil {
                    let next = lines[index + 1].trimmingCharacters(in: .whitespaces)
                    if next.isEmpty || ["```", "~~~", "$$", "|", ">", "#"].contains(where: next.hasPrefix) { break }
                    body += " " + next
                    index += 1
                }
                out.append(.item(text: body, depth: found.depth, marker: found.marker, line: first))
            } else {
                if paragraph.isEmpty { start = index }
                paragraph.append(trimmed)
            }
            index += 1
        }
        flush()
        return out
    }

    /// Takes the formulas out of a line of text, leaving for each a mark that Markdown passes over.
    /// A dollar sign inside code, or one that is only a dollar sign, stays as it is.
    static func formulas(in text: String) -> (text: String, found: [String]) {
        guard text.contains("$") else { return (text, []) }
        let all = Array(text)
        var out = ""
        var found: [String] = []
        var index = 0
        while index < all.count {
            let character = all[index]
            if character == "`" {
                let run = all[index...].prefix { $0 == "`" }.count
                var at = index + run
                var end = at
                while at < all.count {
                    if all[at] == "`" {
                        let other = all[at...].prefix { $0 == "`" }.count
                        at += other
                        if other == run {
                            end = at
                            break
                        }
                    } else {
                        at += 1
                    }
                }
                out += String(all[index..<end])
                index = end
                continue
            }
            if character == "\\", index + 1 < all.count {
                out += String(all[index...(index + 1)])
                index += 2
                continue
            }
            if character == "$", let mark = UnicodeScalar(0xE000 + found.count) {
                let width = index + 1 < all.count && all[index + 1] == "$" ? 2 : 1
                let first = index + width
                var at = first
                var close: Int?
                // A formula never runs into code, so a price before some code is not the start of one.
                while at < all.count, all[at] != "`" {
                    if all[at] == "\\" {
                        at += 2
                        continue
                    }
                    if all[at] == "$", width == 1 || (at + 1 < all.count && all[at + 1] == "$") {
                        close = at
                        break
                    }
                    at += 1
                }
                if let close, close > first, width == 2 || (!all[first].isWhitespace && !all[close - 1].isWhitespace
                    && !(close + 1 < all.count && all[close + 1].isNumber))
                {
                    out.unicodeScalars.append(mark)
                    found.append(String(all[first..<close]))
                    index = close + width
                    continue
                }
            }
            out.append(character)
            index += 1
        }
        return (out, found)
    }

    /// Emphasis, code, links and formulas inside a line, styled for the reader. Code that names a
    /// module of the engine is a link to it, and `sought` words are picked out.
    static func inline(_ text: String, size: CGFloat = 13.5, tint: Color = Theme.text, names: GuideNames = GuideNames(), sought: [String] = []) -> AttributedString {
        var source = text
        for tag in ["<br/>", "<br />", "<br>"] where source.contains(tag) { source = source.replacingOccurrences(of: tag, with: "\n") }
        let (marked, formulas) = formulas(in: source)
        let options = AttributedString.MarkdownParsingOptions(interpretedSyntax: .inlineOnlyPreservingWhitespace)
        var out = (try? AttributedString(markdown: marked, options: options)) ?? AttributedString(marked)
        out.font = Theme.label(size)
        out.foregroundColor = tint
        for run in out.runs {
            let intent = run.inlinePresentationIntent ?? []
            if intent.contains(.code) {
                out[run.range].font = Theme.mono(size - 1.5)
                out[run.range].foregroundColor = Theme.goldBright
                if run.link == nil, let path = names.module(in: String(out[run.range].characters)),
                    let link = URL(string: "orra-module:" + (path.addingPercentEncoding(withAllowedCharacters: .urlPathAllowed) ?? path))
                {
                    out[run.range].link = link
                    out[run.range].underlineStyle = Text.LineStyle(pattern: .dot, color: Theme.gold.opacity(0.7))
                }
            } else if intent.contains(.stronglyEmphasized) {
                out[run.range].font = Theme.label(size, .bold)
                out[run.range].foregroundColor = Theme.ink
            }
            if run.link != nil { out[run.range].foregroundColor = Theme.blue }
        }
        for word in sought where !word.isEmpty {
            var from = out.startIndex
            while from < out.endIndex, let found = out[from...].range(of: word, options: .caseInsensitive) {
                out[found].backgroundColor = Theme.gold.opacity(0.32)
                from = found.upperBound
            }
        }
        for (number, formula) in formulas.enumerated() {
            guard let mark = UnicodeScalar(0xE000 + number) else { continue }
            let piece = MathParser.parse(formula).inline(size: size + 1, colour: Theme.ink)
            while let at = out.characters.firstIndex(of: Character(mark)) { out.replaceSubrange(at..<out.characters.index(after: at), with: piece) }
        }
        return out
    }

    /// A heading's words, with any formula in it written out.
    static func title(_ text: String) -> String {
        let (marked, formulas) = formulas(in: text)
        guard !formulas.isEmpty else { return text }
        var out = marked
        for (number, formula) in formulas.enumerated() {
            guard let mark = UnicodeScalar(0xE000 + number) else { continue }
            out = out.replacingOccurrences(of: String(Character(mark)), with: String(MathParser.parse(formula).inline(size: 12, colour: .white).characters))
        }
        return out
    }
}

/// Code with its comments, strings, numbers and keywords told apart.
enum CodeInk {
    private static let keywords: Set<String> = [
        "alignas", "auto", "bool", "break", "case", "catch", "char", "class", "concept", "const", "constant", "consteval", "constexpr", "continue", "default",
        "delete", "device", "do", "double", "else", "enum", "explicit", "export", "extern", "false", "final", "float", "float2", "float3", "float4", "for",
        "fragment", "friend", "half", "half3", "half4", "if", "inline", "int", "kernel", "long", "mutable", "namespace", "new", "noexcept", "nullptr", "operator",
        "override", "private", "protected", "public", "requires", "return", "short", "signed", "sizeof", "static", "static_assert", "struct", "switch", "template",
        "this", "thread", "threadgroup", "throw", "true", "try", "typedef", "typename", "uint", "union", "unsigned", "using", "vertex", "virtual", "void",
        "volatile", "while", "co_await", "co_return", "self", "nil", "def", "import", "from", "lambda", "None", "True", "False", "async", "await", "function",
        "let", "var", "echo", "export", "then", "fi", "done",
    ]
    private static let comment = Color(hex: 0x8A93A6)
    private static let string = Color(hex: 0xB5D99C)
    private static let number = Color(hex: 0xE3B872)
    private static let keyword = Color(hex: 0x86BBFF)
    private static let type = Color(hex: 0x9ADBD2)
    private static let directive = Color(hex: 0xC9A9F5)

    static func coloured(_ text: String, language: String) -> AttributedString {
        let plain = ["", "text", "|", "dot", "mermaid", "makefile"].contains(language)
        var out = AttributedString()
        func put(_ piece: String, _ colour: Color) {
            guard !piece.isEmpty else { return }
            var part = AttributedString(piece)
            part.foregroundColor = colour
            out += part
        }
        if plain {
            put(text, Theme.text)
        } else {
            let hashes = ["bash", "sh", "python", "zsh", "yaml"].contains(language)
            let all = Array(text)
            var index = 0
            var pending = ""
            func flush() {
                put(pending, Theme.text)
                pending = ""
            }
            func span(_ end: Int, _ colour: Color) {
                flush()
                put(String(all[index..<end]), colour)
                index = end
            }
            while index < all.count {
                let character = all[index]
                let next = index + 1 < all.count ? all[index + 1] : " "
                if (character == "/" && next == "/") || (hashes && character == "#") {
                    span(all[index...].firstIndex(of: "\n") ?? all.count, comment)
                } else if character == "/", next == "*" {
                    var end = index + 2
                    while end + 1 < all.count, !(all[end] == "*" && all[end + 1] == "/") { end += 1 }
                    span(min(end + 2, all.count), comment)
                } else if character == "#", !hashes {
                    span(all[index...].firstIndex { $0 == " " || $0 == "\n" } ?? all.count, directive)
                } else if character == "\"" {
                    var end = index + 1
                    while end < all.count, all[end] != "\"", all[end] != "\n" { end += all[end] == "\\" ? 2 : 1 }
                    span(min(end + 1, all.count), string)
                } else if character.isNumber {
                    span(all[index...].firstIndex { !($0.isNumber || $0.isLetter || $0 == "." || $0 == "'") } ?? all.count, number)
                } else if character.isLetter || character == "_" {
                    let end = all[index...].firstIndex { !($0.isLetter || $0.isNumber || $0 == "_") } ?? all.count
                    let word = String(all[index..<end])
                    if keywords.contains(word) {
                        span(end, keyword)
                    } else if word.first?.isUppercase == true, word.contains(where: \.isLowercase) {
                        span(end, type)
                    } else {
                        pending += word
                        index = end
                    }
                } else {
                    pending.append(character)
                    index += 1
                }
            }
            flush()
        }
        out.font = Theme.mono(11.5)
        return out
    }
}

/// A block of code with its language and a way to take it.
private struct CodeBlock: View {
    let text: String
    let language: String
    @State private var hovering = false
    @State private var copied = false

    var body: some View {
        ScrollView(.horizontal, showsIndicators: false) {
            Text(CodeInk.coloured(text, language: language)).lineSpacing(2).textSelection(.enabled).padding(12)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(Theme.well))
        .overlay(alignment: .topTrailing) {
            HStack(spacing: 8) {
                if !language.isEmpty, language != "text", language != "|" { Text(language).font(Theme.label(11)).foregroundStyle(Theme.muted) }
                if hovering || copied {
                    Button {
                        NSPasteboard.general.clearContents()
                        NSPasteboard.general.setString(text, forType: .string)
                        copied = true
                        DispatchQueue.main.asyncAfter(deadline: .now() + 1.4) { copied = false }
                    } label: {
                        Image(systemName: copied ? "checkmark" : "doc.on.doc").font(.system(size: 11, weight: .semibold)).foregroundStyle(copied ? Theme.green : Theme.text)
                            .frame(width: 26, height: 22).background(RoundedRectangle(cornerRadius: 7).fill(Color(hex: 0x242936)))
                    }
                    .buttonStyle(.studio)
                    .help("Copy")
                }
            }
            .padding(8)
        }
        .onHover { hovering = $0 }
    }
}

/// A picture from a document, as large as it is or as fits.
private struct GuidePicture: View {
    let file: String
    let caption: String
    @State private var image: NSImage?
    @State private var missing = false

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            if let image {
                Image(nsImage: image).resizable().aspectRatio(contentMode: .fit)
                    .frame(maxWidth: min(image.size.width, 840), maxHeight: min(image.size.height, 560), alignment: .leading)
                    .clipShape(RoundedRectangle(cornerRadius: 12, style: .continuous))
                    .accessibilityLabel(caption)
            } else {
                RoundedRectangle(cornerRadius: 12, style: .continuous).fill(Theme.well).frame(height: missing ? 44 : 200)
                    .overlay { if missing { Text("Image not found").font(Theme.label(12)).foregroundStyle(Theme.muted).help(file) } }
            }
            if !caption.isEmpty { Text(caption).font(Theme.label(12)).foregroundStyle(Theme.muted) }
        }
        .padding(.vertical, 4)
        .task(id: file) {
            let read = await Task.detached(priority: .userInitiated) { [file] in FileManager.default.contents(atPath: file) }.value
            image = read.flatMap(NSImage.init(data:))
            missing = image == nil
        }
    }
}

/// A guide, drawn natively and scrolled to the place asked for.
struct GuideReader: View {
    let guide: Guide
    let blocks: [GuideBlock]
    /// The repository, which links and pictures are found from.
    let root: String
    /// The line to show at the top, when a heading was asked for.
    let target: Int?
    /// Words that led here, picked out in the text.
    var sought: [String] = []
    var names = GuideNames()
    /// Follows a link to another guide or any other file: its path from the repository's root, and a heading's
    /// anchor if one was given.
    let follow: (String, String?) -> Void

    var body: some View {
        ScrollViewReader { reader in
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 10) {
                    ForEach(blocks) { block in
                        view(block).id(block.id)
                    }
                }
                .padding(.horizontal, 30)
                .padding(.vertical, 22)
                .frame(maxWidth: 900, alignment: .leading)
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .onChange(of: target) { _, line in
                if let line { reader.scrollTo(line, anchor: .top) }
            }
            .onAppear {
                if let target { reader.scrollTo(target, anchor: .top) }
            }
            .environment(\.guideNames, names)
            .environment(\.openURL, OpenURLAction { url in
                if url.scheme == "orra-module" {
                    let path = String(url.absoluteString.dropFirst("orra-module:".count))
                    MainActor.assumeIsolated { names.open(path.removingPercentEncoding ?? path) }
                    return .handled
                }
                // A link without a scheme is to another file, or to a heading of this one.
                guard url.scheme == nil || url.scheme == "file" else { return .systemAction }
                let link = url.path.removingPercentEncoding ?? url.path
                if link.isEmpty, let fragment = url.fragment {
                    if let heading = guide.headings.first(where: { GuideCatalog.anchor($0.text) == fragment }) {
                        reader.scrollTo(heading.line, anchor: .top)
                    }
                } else if !link.isEmpty {
                    let whole = GuideCatalog.resolve(link, from: guide.path)
                    follow(whole.hasPrefix(root + "/") ? String(whole.dropFirst(root.count + 1)) : whole, url.fragment)
                }
                return .handled
            })
        }
    }

    private func text(_ source: String, size: CGFloat = 13.5, tint: Color = Theme.text) -> some View {
        Text(GuideBlock.inline(source, size: size, tint: tint, names: names, sought: sought)).lineSpacing(3).textSelection(.enabled)
            .fixedSize(horizontal: false, vertical: true)
    }

    private static func callout(_ kind: String) -> (symbol: String, tint: Color) {
        switch kind.uppercased() {
        case "WARNING": return ("exclamationmark.triangle.fill", Theme.amber)
        case "CAUTION": return ("exclamationmark.octagon.fill", Theme.red)
        case "IMPORTANT": return ("exclamationmark.circle.fill", Theme.violet)
        case "TIP": return ("lightbulb.fill", Theme.green)
        default: return ("info.circle.fill", Theme.blue)
        }
    }

    @ViewBuilder private func view(_ block: GuideBlock) -> some View {
        switch block {
        case .heading(let level, let text, _):
            Text(GuideBlock.title(text))
                .font(Theme.display(level == 1 ? 30 : level == 2 ? 22 : level == 3 ? 17 : 14))
                .foregroundStyle(level <= 2 ? Theme.ink : Theme.goldBright)
                .padding(.top, level == 1 ? 0 : level == 2 ? 18 : 8)
                .textSelection(.enabled)
        case .paragraph(let source, _):
            text(source)
        case .code(let source, let language, _):
            CodeBlock(text: source, language: language)
        case .diagram(let diagram, let source, _):
            DiagramView(diagram: diagram, source: source).padding(.vertical, 4)
        case .formula(let source, _):
            MathBlock(source)
        case .item(let source, let depth, let marker, _):
            HStack(alignment: .firstTextBaseline, spacing: 8) {
                Text(marker).font(Theme.label(13, .bold)).foregroundStyle(Theme.gold).frame(minWidth: 14, alignment: .trailing)
                text(source)
            }
            .padding(.leading, CGFloat(depth) * 18)
        case .quote(let source, _):
            HStack(alignment: .top, spacing: 10) {
                RoundedRectangle(cornerRadius: 2).fill(Theme.gold).frame(width: 3)
                text(source, tint: Theme.ink)
            }
            .padding(.vertical, 4)
        case .callout(let kind, let source, _):
            let look = GuideReader.callout(kind)
            HStack(alignment: .firstTextBaseline, spacing: 10) {
                Image(systemName: look.symbol).font(.system(size: 13, weight: .bold)).foregroundStyle(look.tint)
                text(source, tint: Theme.ink)
            }
            .padding(12)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(look.tint.opacity(0.1)))
            .accessibilityLabel(kind.capitalized)
        case .table(let rows, _):
            Grid(alignment: .topLeading, horizontalSpacing: 18, verticalSpacing: 9) {
                ForEach(Array(rows.enumerated()), id: \.offset) { index, row in
                    GridRow {
                        ForEach(Array(row.enumerated()), id: \.offset) { _, cell in
                            text(cell, size: 12.5, tint: index == 0 ? Theme.muted : Theme.text)
                        }
                    }
                    if index == 0 { Divider().overlay(Theme.hairline) }
                }
            }
            .padding(14)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(Theme.raised))
        case .picture(let link, let caption, _):
            let place = GuideCatalog.resolve(link, from: guide.path)
            GuidePicture(file: place.hasPrefix("/") ? place : root + "/" + place, caption: caption)
        case .rule:
            Rectangle().fill(Theme.hairline).frame(height: 1).padding(.vertical, 6)
        }
    }
}
