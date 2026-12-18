import AppKit
import CoreText
import SwiftUI

/// The mathematics in the engine's guides, which is written in TeX. A formula on a line of its own
/// is laid out properly, with built fractions, roots, limits and matrices; one inside a sentence is
/// written in running text. Only the commands the guides use are known; any other is shown by name.
indirect enum MathNode: Equatable {
    enum Face: Equatable {
        case italic
        case upright
        case bold
        case boldItalic
        case mono
    }

    /// What a mark is, which decides the space around it.
    enum Kind: Equatable {
        case ordinary
        case binary
        case relation
        case opening
        case closing
        case punctuation
        case function
        case large
    }

    case glyph(String, Face, Kind)
    case row([MathNode])
    case scripts(MathNode, below: MathNode?, above: MathNode?)
    case fraction(MathNode, MathNode)
    case root(MathNode, degree: MathNode?)
    case accent(String, MathNode)
    case fenced(String, MathNode, String)
    case table([[MathNode]], opening: String, closing: String, aligned: Bool)
    case space(CGFloat)
}

// MARK: - Reading TeX

struct MathParser {
    private let text: [Character]
    private var at = 0

    private init(_ source: String) { text = Array(source) }

    static func parse(_ source: String) -> MathNode {
        var parser = MathParser(source)
        return parser.row(until: nil)
    }

    private static let letters: [String: String] = [
        "alpha": "α", "beta": "β", "gamma": "γ", "delta": "δ", "epsilon": "ϵ", "varepsilon": "ε", "zeta": "ζ", "eta": "η", "theta": "θ", "vartheta": "ϑ",
        "iota": "ι", "kappa": "κ", "lambda": "λ", "mu": "μ", "nu": "ν", "xi": "ξ", "pi": "π", "rho": "ρ", "varrho": "ϱ", "sigma": "σ", "tau": "τ",
        "upsilon": "υ", "phi": "ϕ", "varphi": "φ", "chi": "χ", "psi": "ψ", "omega": "ω", "ell": "ℓ", "partial": "∂",
    ]
    private static let signs: [String: (String, MathNode.Kind)] = [
        "Gamma": ("Γ", .ordinary), "Delta": ("Δ", .ordinary), "Theta": ("Θ", .ordinary), "Lambda": ("Λ", .ordinary), "Xi": ("Ξ", .ordinary),
        "Pi": ("Π", .ordinary), "Sigma": ("Σ", .ordinary), "Phi": ("Φ", .ordinary), "Psi": ("Ψ", .ordinary), "Omega": ("Ω", .ordinary),
        "nabla": ("∇", .ordinary), "infty": ("∞", .ordinary), "circ": ("∘", .ordinary), "deg": ("deg", .function), "degree": ("°", .ordinary),
        "dots": ("…", .ordinary), "ldots": ("…", .ordinary), "cdots": ("⋯", .ordinary), "forall": ("∀", .ordinary), "exists": ("∃", .ordinary),
        "emptyset": ("∅", .ordinary), "top": ("⊤", .ordinary), "angle": ("∠", .ordinary), "prime": ("′", .ordinary), "hbar": ("ℏ", .ordinary),
        "Re": ("ℜ", .ordinary), "Im": ("ℑ", .ordinary),
        "cdot": ("·", .binary), "times": ("×", .binary), "pm": ("±", .binary), "mp": ("∓", .binary), "div": ("÷", .binary), "ast": ("∗", .binary),
        "star": ("⋆", .binary), "otimes": ("⊗", .binary), "oplus": ("⊕", .binary), "ominus": ("⊖", .binary), "odot": ("⊙", .binary), "oslash": ("⊘", .binary),
        "cap": ("∩", .binary), "cup": ("∪", .binary), "land": ("∧", .binary), "wedge": ("∧", .binary), "lor": ("∨", .binary), "vee": ("∨", .binary),
        "bmod": ("mod", .binary), "setminus": ("∖", .binary), "bullet": ("•", .binary),
        "le": ("≤", .relation), "leq": ("≤", .relation), "ge": ("≥", .relation), "geq": ("≥", .relation), "ne": ("≠", .relation), "neq": ("≠", .relation),
        "ll": ("≪", .relation), "gg": ("≫", .relation), "approx": ("≈", .relation), "equiv": ("≡", .relation), "sim": ("∼", .relation), "simeq": ("≃", .relation),
        "propto": ("∝", .relation), "in": ("∈", .relation), "notin": ("∉", .relation), "subset": ("⊂", .relation), "subseteq": ("⊆", .relation),
        "to": ("→", .relation), "rightarrow": ("→", .relation), "leftarrow": ("←", .relation), "gets": ("←", .relation), "leftrightarrow": ("↔", .relation),
        "Rightarrow": ("⇒", .relation), "implies": ("⟹", .relation), "Leftarrow": ("⇐", .relation), "iff": ("⟺", .relation), "mapsto": ("↦", .relation),
        "longmapsto": ("⟼", .relation), "longrightarrow": ("⟶", .relation), "xrightarrow": ("→", .relation), "uparrow": ("↑", .relation),
        "downarrow": ("↓", .relation), "parallel": ("∥", .relation), "perp": ("⊥", .relation), "mid": ("∣", .relation), "gtrless": ("≷", .relation),
        "coloneqq": ("≔", .relation), "triangleq": ("≜", .relation), "cong": ("≅", .relation),
        "langle": ("⟨", .opening), "rangle": ("⟩", .closing), "lfloor": ("⌊", .opening), "rfloor": ("⌋", .closing), "lceil": ("⌈", .opening),
        "rceil": ("⌉", .closing), "lvert": ("|", .opening), "rvert": ("|", .closing), "lVert": ("‖", .opening), "rVert": ("‖", .closing), "|": ("‖", .ordinary),
        "{": ("{", .opening), "}": ("}", .closing), "%": ("%", .ordinary), "_": ("_", .ordinary), "#": ("#", .ordinary), "&": ("&", .ordinary),
        "$": ("$", .ordinary), "vert": ("|", .ordinary), "Vert": ("‖", .ordinary), "backslash": ("\\", .ordinary),
        "sum": ("∑", .large), "prod": ("∏", .large), "int": ("∫", .large), "iint": ("∬", .large), "oint": ("∮", .large), "bigcup": ("⋃", .large),
        "bigcap": ("⋂", .large),
    ]
    private static let functions: Set<String> = [
        "max", "min", "exp", "log", "ln", "sin", "cos", "tan", "cot", "sec", "csc", "arcsin", "arccos", "arctan", "sinh", "cosh", "tanh", "det", "lim", "arg",
        "sup", "inf", "ker", "dim", "gcd", "Pr", "sgn",
    ]
    private static let accents: [String: String] = [
        "hat": "\u{0302}", "widehat": "\u{0302}", "tilde": "\u{0303}", "widetilde": "\u{0303}", "bar": "\u{0304}", "overline": "\u{0305}", "vec": "\u{20D7}",
        "dot": "\u{0307}", "ddot": "\u{0308}", "check": "\u{030C}", "breve": "\u{0306}",
    ]
    private static let spaces: [String: CGFloat] = [
        ",": 0.167, ":": 0.222, ">": 0.222, ";": 0.278, "!": -0.1, " ": 0.28, "quad": 1, "qquad": 1.8, "enspace": 0.5, "thinspace": 0.167,
    ]
    private static let blackboard: [Character: String] = [
        "R": "ℝ", "N": "ℕ", "Z": "ℤ", "C": "ℂ", "Q": "ℚ", "E": "𝔼", "P": "ℙ", "1": "𝟙", "S": "𝕊", "H": "ℍ", "B": "𝔹", "F": "𝔽", "I": "𝕀",
    ]

    private var next: Character? { at < text.count ? text[at] : nil }

    private mutating func command() -> String {
        // The backslash has been passed. A command is a run of letters, or one other character.
        guard let first = next else { return "" }
        at += 1
        guard first.isLetter else { return String(first) }
        var name = String(first)
        while let next, next.isLetter, next.isASCII {
            name.append(next)
            at += 1
        }
        while next == " " { at += 1 }
        return name
    }

    /// A braced group's text as it stands, or one character.
    private mutating func raw() -> String {
        while next == " " { at += 1 }
        guard next == "{" else {
            defer { at += 1 }
            return next.map { String($0) } ?? ""
        }
        at += 1
        var depth = 1
        var out = ""
        while let character = next {
            at += 1
            if character == "{" { depth += 1 }
            if character == "}" {
                depth -= 1
                if depth == 0 { break }
            }
            out.append(character)
        }
        return out
    }

    private mutating func group() -> MathNode {
        while next == " " { at += 1 }
        guard let character = next else { return .row([]) }
        if character == "{" {
            at += 1
            return row(until: "}")
        }
        return atom() ?? .row([])
    }

    private mutating func delimiter() -> String {
        while next == " " { at += 1 }
        guard let character = next else { return "" }
        at += 1
        if character == "\\" {
            let name = command()
            return MathParser.signs[name]?.0 ?? ""
        }
        return character == "." ? "" : String(character)
    }

    private mutating func row(until close: Character?) -> MathNode {
        var out: [MathNode] = []
        while let character = next {
            if let close, character == close {
                at += 1
                break
            }
            if character == "\\" {
                // `\right`, `\\` and `\end` belong to whoever opened the group.
                let start = at
                at += 1
                let name = command()
                at = start
                if close == nil, name == "right" || name == "end" || name == "\\" { break }
                if close == "\u{0}", name == "right" || name == "end" || name == "\\" { break }
            }
            if close == "\u{0}", character == "&" { break }
            if let node = atom() { out.append(node) }
        }
        return out.count == 1 ? out[0] : .row(out)
    }

    /// One thing with whatever is written above and below it.
    private mutating func atom() -> MathNode? {
        while next == " " || next == "\n" || next == "\t" || next == "~" { at += 1 }
        guard var base = primary() else { return nil }
        var below: MathNode?
        var above: MathNode?
        while true {
            while next == " " { at += 1 }
            if next == "_" {
                at += 1
                below = group()
            } else if next == "^" {
                at += 1
                above = group()
            } else if next == "'" {
                at += 1
                let prime = MathNode.glyph("′", .upright, .ordinary)
                above = above.map { .row([$0, prime]) } ?? prime
            } else if next == "\\" {
                let start = at
                at += 1
                let name = command()
                if name == "limits" || name == "nolimits" { continue }
                at = start
                break
            } else {
                break
            }
        }
        if below != nil || above != nil { base = .scripts(base, below: below, above: above) }
        return base
    }

    private mutating func primary() -> MathNode? {
        guard let character = next else { return nil }
        at += 1
        switch character {
        case "\\": return symbol(command())
        case "{": return row(until: "}")
        case "}", "$": return nil
        case "_", "^":
            // A script with nothing before it sits on an empty base.
            at -= 1
            return .row([])
        case "+": return .glyph("+", .upright, .binary)
        case "-": return .glyph("−", .upright, .binary)
        case "*": return .glyph("∗", .upright, .binary)
        case "=", "<", ">": return .glyph(String(character), .upright, .relation)
        case ":": return .glyph(":", .upright, .relation)
        case "(", "[": return .glyph(String(character), .upright, .opening)
        case ")", "]": return .glyph(String(character), .upright, .closing)
        case ",", ";": return .glyph(String(character), .upright, .punctuation)
        case "&": return .space(0)
        default:
            if character.isNumber || (character == "." && next?.isNumber == true) {
                var number = String(character)
                while let next, next.isNumber || (next == "." && at + 1 < text.count && text[at + 1].isNumber) {
                    number.append(next)
                    at += 1
                }
                return .glyph(number, .upright, .ordinary)
            }
            return .glyph(String(character), character.isLetter && character.isASCII ? .italic : .upright, .ordinary)
        }
    }

    private mutating func symbol(_ name: String) -> MathNode? {
        if let letter = MathParser.letters[name] { return .glyph(letter, .italic, .ordinary) }
        if let (sign, kind) = MathParser.signs[name] {
            if name == "xrightarrow" {
                let words = group()
                return .scripts(.glyph("⟶", .upright, .relation), below: nil, above: words)
            }
            return .glyph(sign, .upright, kind)
        }
        if let width = MathParser.spaces[name] { return .space(width) }
        if let mark = MathParser.accents[name] { return .accent(mark, group()) }
        if MathParser.functions.contains(name) { return .glyph(name, .upright, .function) }
        switch name {
        case "text", "mathrm", "textrm", "textnormal", "mbox":
            return .glyph(raw().replacingOccurrences(of: "\\_", with: "_").replacingOccurrences(of: "\\%", with: "%"), .upright, .ordinary)
        case "operatorname":
            if next == "*" { at += 1 }
            return .glyph(raw().replacingOccurrences(of: "\\_", with: "_"), .upright, .function)
        case "texttt", "mathtt":
            return .glyph(raw().replacingOccurrences(of: "\\_", with: "_"), .mono, .ordinary)
        case "textbf", "mathbf", "bm":
            return MathParser.faced(.bold, MathParser.parse(raw()))
        case "boldsymbol":
            return MathParser.faced(.boldItalic, MathParser.parse(raw()))
        case "textit", "mathit", "mathcal", "mathscr", "mathsf":
            return MathParser.parse(raw())
        case "mathbb":
            return .glyph(raw().map { MathParser.blackboard[$0] ?? String($0) }.joined(), .upright, .ordinary)
        case "frac", "dfrac", "tfrac", "cfrac":
            let over = group()
            return .fraction(over, group())
        case "binom":
            let over = group()
            return .table([[over], [group()]], opening: "(", closing: ")", aligned: false)
        case "sqrt":
            var degree: MathNode?
            if next == "[" {
                at += 1
                degree = row(until: "]")
            }
            return .root(group(), degree: degree)
        case "left":
            let open = delimiter()
            let inside = row(until: "\u{0}")
            var close = ""
            if next == "\\" {
                at += 1
                _ = command()
                close = delimiter()
            }
            return .fenced(open, inside, close)
        case "big", "Big", "bigg", "Bigg", "bigl", "bigr", "Bigl", "Bigr", "biggl", "biggr", "Biggl", "Biggr":
            let mark = delimiter()
            return .glyph(mark, .upright, "([{⟨⌊⌈".contains(mark) && !mark.isEmpty ? .opening : ")]}⟩⌋⌉".contains(mark) && !mark.isEmpty ? .closing : .ordinary)
        case "begin":
            return environment(raw())
        case "mathrel", "mathbin", "mathop", "mathord":
            return .row([.space(0.2), group(), .space(0.2)])
        case "underbrace", "overbrace", "underline", "boxed":
            return group()
        case "limits", "nolimits", "displaystyle", "textstyle", "scriptstyle", "right", "end", "\\", "nonumber":
            return nil
        default:
            return .glyph(name, .upright, .function)
        }
    }

    private mutating func environment(_ name: String) -> MathNode {
        var rows: [[MathNode]] = [[]]
        while at < text.count {
            let cell = row(until: "\u{0}")
            rows[rows.count - 1].append(cell)
            if next == "&" {
                at += 1
            } else if next == "\\" {
                at += 1
                let found = command()
                if found == "\\" {
                    // A row may say how far down the next one starts.
                    while next == " " || next == "\n" { at += 1 }
                    if next == "[" { while let character = next { at += 1; if character == "]" { break } } }
                    rows.append([])
                } else if found == "end" {
                    _ = raw()
                    break
                }
            } else {
                break
            }
        }
        rows.removeAll { row in row.allSatisfy { $0 == .row([]) } }
        let fences: [String: (String, String)] = [
            "pmatrix": ("(", ")"), "bmatrix": ("[", "]"), "vmatrix": ("|", "|"), "Vmatrix": ("‖", "‖"), "Bmatrix": ("{", "}"), "cases": ("{", ""),
        ]
        let (open, close) = fences[name] ?? ("", "")
        return .table(rows, opening: open, closing: close, aligned: name.hasPrefix("align") || name == "cases" || name == "split")
    }

    /// Gives a face to every letter and number inside.
    private static func faced(_ face: MathNode.Face, _ node: MathNode) -> MathNode {
        switch node {
        case .glyph(let text, _, let kind): return .glyph(text, kind == .ordinary || kind == .function ? face : .upright, kind)
        case .row(let items): return .row(items.map { faced(face, $0) })
        case .scripts(let base, let below, let above): return .scripts(faced(face, base), below: below, above: above)
        case .accent(let mark, let inside): return .accent(mark, faced(face, inside))
        default: return node
        }
    }
}

// MARK: - In a sentence

extension MathNode {
    /// The formula as running text: scripts raised and lowered, fractions on one line.
    func inline(size: CGFloat, colour: Color) -> AttributedString {
        var out = AttributedString()
        write(into: &out, size: size, shift: 0, colour: colour, after: nil)
        return out
    }

    private var isSimple: Bool {
        switch self {
        case .glyph, .accent: return true
        case .scripts(let base, _, _): return base.isSimple
        case .row(let items): return items.count == 1 ? items[0].isSimple : items.isEmpty
        case .fenced, .table: return true
        default: return false
        }
    }

    @discardableResult
    private func write(into out: inout AttributedString, size: CGFloat, shift: CGFloat, colour: Color, after: Kind?) -> Kind? {
        func put(_ text: String, _ face: Face = .upright) {
            var piece = AttributedString(text)
            piece.font = Font(MathSetter.font(face, size) as CTFont)
            piece.foregroundColor = colour
            if shift != 0 { piece.baselineOffset = shift }
            out += piece
        }
        func wrapped(_ node: MathNode) {
            let simple = node.isSimple
            if !simple { put("(") }
            node.write(into: &out, size: size, shift: shift, colour: colour, after: nil)
            if !simple { put(")") }
        }
        switch self {
        case .glyph(let text, let face, let kind):
            // A sign at the start or after another mark belongs to what follows it.
            let leading = kind == .binary && (after == nil || after == .binary || after == .relation || after == .opening || after == .punctuation)
            if kind == .relation, after != nil { put("\u{2005}") }
            if kind == .binary, !leading { put("\u{2006}") }
            if kind == .function, after == .ordinary || after == .closing { put("\u{2006}") }
            put(text, face)
            if kind == .relation { put("\u{2005}") }
            if kind == .binary, !leading { put("\u{2006}") }
            if kind == .punctuation { put("\u{2006}") }
            if kind == .function || kind == .large { put("\u{200A}") }
            return kind
        case .row(let items):
            var last = after
            for item in items { last = item.write(into: &out, size: size, shift: shift, colour: colour, after: last) }
            return last
        case .scripts(let base, let below, let above):
            let kind = base.write(into: &out, size: size, shift: shift, colour: colour, after: after)
            let small = max(size * 0.72, 8)
            below?.write(into: &out, size: small, shift: shift - size * 0.2, colour: colour, after: nil)
            above?.write(into: &out, size: small, shift: shift + size * 0.38, colour: colour, after: nil)
            return kind == .function || kind == .large ? kind : .ordinary
        case .fraction(let over, let under):
            wrapped(over)
            put("/")
            wrapped(under)
        case .root(let inside, let degree):
            degree?.write(into: &out, size: max(size * 0.65, 7), shift: shift + size * 0.4, colour: colour, after: nil)
            put("√")
            wrapped(inside)
        case .accent(let mark, let inside):
            if case .glyph(let text, let face, _) = inside, text.count == 1 { put(text + mark, face) } else { wrapped(inside) }
        case .fenced(let open, let inside, let close):
            put(open)
            inside.write(into: &out, size: size, shift: shift, colour: colour, after: .opening)
            put(close)
            return .closing
        case .table(let rows, let open, let close, _):
            put(open.isEmpty ? "[" : open)
            for (index, row) in rows.enumerated() {
                if index > 0 { put("; ") }
                for (column, cell) in row.enumerated() {
                    if column > 0 { put(", ") }
                    cell.write(into: &out, size: size, shift: shift, colour: colour, after: nil)
                }
            }
            put(close.isEmpty ? "]" : close)
            return .closing
        case .space(let width):
            if width > 0.1 { put(width >= 1 ? "\u{2003}" : "\u{2006}") }
            return after
        }
        return .ordinary
    }
}

// MARK: - On a line of its own

/// A formula measured and placed: text at baselines, rules and strokes, with the baseline as zero.
struct MathBox {
    enum Mark {
        case text(String, NSFont, CGPoint)
        case rule(CGRect)
        case stroke([CGPoint], CGFloat)
    }

    var width: CGFloat = 0
    /// How far it reaches above and below its baseline.
    var above: CGFloat = 0
    var below: CGFloat = 0
    var marks: [Mark] = []

    /// Adds another box with its baseline `rise` above this one's, at `x`.
    mutating func put(_ box: MathBox, x: CGFloat, rise: CGFloat = 0) {
        for mark in box.marks {
            switch mark {
            case .text(let text, let font, let at): marks.append(.text(text, font, CGPoint(x: at.x + x, y: at.y - rise)))
            case .rule(let rect): marks.append(.rule(rect.offsetBy(dx: x, dy: -rise)))
            case .stroke(let points, let width): marks.append(.stroke(points.map { CGPoint(x: $0.x + x, y: $0.y - rise) }, width))
            }
        }
        width = max(width, x + box.width)
        above = max(above, box.above + rise)
        below = max(below, box.below - rise)
    }
}

enum MathSetter {
    private nonisolated(unsafe) static var fonts: [String: NSFont] = [:]
    private static let lock = NSLock()

    /// STIX, the mathematical typeface that comes with macOS.
    static func font(_ face: MathNode.Face, _ size: CGFloat) -> NSFont {
        let key = "\(face)/\(size)"
        lock.lock()
        defer { lock.unlock() }
        if let known = fonts[key] { return known }
        let made: NSFont
        switch face {
        case .upright: made = NSFont(name: "STIXTwoText", size: size) ?? NSFont(name: "STIXTwoText-Regular", size: size) ?? NSFont(name: "TimesNewRomanPSMT", size: size) ?? .systemFont(ofSize: size)
        case .italic: made = NSFont(name: "STIXTwoText-Italic", size: size) ?? NSFont(name: "TimesNewRomanPS-ItalicMT", size: size) ?? .systemFont(ofSize: size)
        case .bold: made = NSFont(name: "STIXTwoText-Bold", size: size) ?? NSFont(name: "TimesNewRomanPS-BoldMT", size: size) ?? .boldSystemFont(ofSize: size)
        case .boldItalic: made = NSFont(name: "STIXTwoText-BoldItalic", size: size) ?? NSFont(name: "TimesNewRomanPS-BoldItalicMT", size: size) ?? .boldSystemFont(ofSize: size)
        case .mono: made = NSFont(name: "DroidSansMono", size: size * 0.86) ?? .monospacedSystemFont(ofSize: size * 0.86, weight: .regular)
        }
        fonts[key] = made
        return made
    }

    private static func glyph(_ text: String, _ font: NSFont) -> MathBox {
        guard !text.isEmpty else { return MathBox() }
        let line = CTLineCreateWithAttributedString(NSAttributedString(string: text, attributes: [.font: font]))
        let width = CGFloat(CTLineGetTypographicBounds(line, nil, nil, nil))
        let ink = CTLineGetBoundsWithOptions(line, .useGlyphPathBounds)
        // Every letter keeps at least the height of an x, so rows of them line up.
        let above = ink.isNull ? font.xHeight : max(ink.maxY, font.xHeight)
        return MathBox(width: max(width, ink.isNull ? 0 : ink.maxX), above: above, below: ink.isNull ? 0 : max(-ink.minY, 0), marks: [.text(text, font, .zero)])
    }

    static func set(_ node: MathNode, size: CGFloat) -> MathBox {
        switch node {
        case .glyph(let text, let face, let kind):
            if kind == .large {
                var box = glyph(text, font(.upright, size * 1.5))
                // A big operator is centred on the line's axis.
                let drop = (box.above - box.below) / 2 - axis(size)
                var out = MathBox()
                out.put(box, x: 0, rise: -drop)
                box = out
                return box
            }
            return glyph(text, font(face, size))
        case .row(let items):
            return row(items, size: size)
        case .scripts(let base, let below, let above):
            return scripts(base, below, above, size: size)
        case .fraction(let over, let under):
            let top = set(over, size: size * 0.92)
            let bottom = set(under, size: size * 0.92)
            let width = max(top.width, bottom.width) + size * 0.24
            let middle = axis(size)
            var out = MathBox()
            out.put(top, x: (width - top.width) / 2, rise: middle + size * 0.16 + top.below)
            out.put(bottom, x: (width - bottom.width) / 2, rise: middle - size * 0.16 - bottom.above)
            out.marks.append(.rule(CGRect(x: 0, y: -middle - 0.5, width: width, height: 1)))
            out.width = width + size * 0.08
            return out
        case .root(let inside, let degree):
            let box = set(inside, size: size)
            let top = box.above + size * 0.16
            let bottom = box.below + size * 0.04
            let lead = size * 0.62
            var out = MathBox()
            out.put(box, x: lead)
            out.marks.append(.stroke([
                CGPoint(x: size * 0.06, y: -size * 0.24), CGPoint(x: size * 0.18, y: -size * 0.32), CGPoint(x: size * 0.34, y: bottom), CGPoint(x: lead - size * 0.06, y: -top),
                CGPoint(x: lead + box.width + size * 0.06, y: -top),
            ], max(1, size * 0.06)))
            out.above = max(out.above, top + 1)
            out.below = max(out.below, bottom)
            out.width = lead + box.width + size * 0.12
            if let degree { out.put(set(degree, size: size * 0.6), x: 0, rise: size * 0.5) }
            return out
        case .accent(let mark, let inside):
            if case .glyph(let text, let face, _) = inside, text.count == 1 { return glyph(text + mark, font(face, size)) }
            var out = set(inside, size: size)
            out.marks.append(.rule(CGRect(x: 0, y: -out.above - size * 0.12, width: out.width, height: 1)))
            out.above += size * 0.16
            return out
        case .fenced(let open, let inside, let close):
            let box = set(inside, size: size)
            return fenced(open, box, close, size: size)
        case .table(let rows, let open, let close, let aligned):
            return table(rows, open, close, aligned: aligned, size: size)
        case .space(let width):
            return MathBox(width: width * size)
        }
    }

    /// The height minus signs and fraction bars sit at.
    private static func axis(_ size: CGFloat) -> CGFloat { size * 0.26 }

    private static func kind(of node: MathNode) -> MathNode.Kind? {
        switch node {
        case .glyph(_, _, let kind): return kind
        case .scripts(let base, _, _): return kind(of: base)
        case .fenced, .table: return .closing
        case .space: return nil
        case .row(let items): return items.last.flatMap { kind(of: $0) } ?? .ordinary
        default: return .ordinary
        }
    }

    private static func row(_ items: [MathNode], size: CGFloat) -> MathBox {
        var out = MathBox()
        var x: CGFloat = 0
        var last: MathNode.Kind?
        for item in items {
            let box = set(item, size: size)
            let now = kind(of: item)
            var before: CGFloat = 0
            var after: CGFloat = 0
            switch now {
            case .relation: (before, after) = (last == nil ? 0 : 0.28, 0.28)
            case .binary:
                let leading = last == nil || last == .binary || last == .relation || last == .opening || last == .punctuation
                if !leading { (before, after) = (0.22, 0.22) }
            case .punctuation: after = 0.2
            case .function: (before, after) = (last == .ordinary || last == .closing ? 0.17 : 0, 0.1)
            case .large: (before, after) = (last == nil ? 0 : 0.12, 0.14)
            default: break
            }
            x += before * size
            out.put(box, x: x)
            x += box.width + after * size
            if let now { last = now }
        }
        out.width = max(x, 0)
        return out
    }

    private static func scripts(_ base: MathNode, _ below: MathNode?, _ above: MathNode?, size: CGFloat) -> MathBox {
        let box = set(base, size: size)
        let small = size * 0.7
        let low = below.map { set($0, size: small) }
        let high = above.map { set($0, size: small) }
        var limits = false
        if case .glyph(let text, _, let kind) = base {
            limits = (kind == .large && !"∫∬∮".contains(text)) || ["max", "min", "lim", "sup", "inf", "argmin", "argmax"].contains(text)
        }
        var out = MathBox()
        if limits {
            let width = max(box.width, low?.width ?? 0, high?.width ?? 0)
            out.put(box, x: (width - box.width) / 2)
            if let high { out.put(high, x: (width - high.width) / 2, rise: box.above + size * 0.14 + high.below) }
            if let low { out.put(low, x: (width - low.width) / 2, rise: -(box.below + size * 0.14 + low.above)) }
            out.width = width
            return out
        }
        out.put(box, x: 0)
        // Tall things carry their scripts at their corners; letters at the usual heights.
        var rise = max(size * 0.38, box.above - size * 0.34)
        var drop = max(size * 0.18, box.below + size * 0.06)
        if let low, let high {
            let gap = (rise - high.below) - (low.above - drop)
            if gap < size * 0.12 {
                rise += (size * 0.12 - gap) / 2
                drop += (size * 0.12 - gap) / 2
            }
        }
        let start = box.width + size * 0.04
        if let high { out.put(high, x: start, rise: rise) }
        if let low { out.put(low, x: start, rise: -drop) }
        out.width = start + max(low?.width ?? 0, high?.width ?? 0) + size * 0.03
        return out
    }

    /// A bracket as tall as what it goes round. Straight ones are drawn; curved ones are letters
    /// at a larger size, drawn narrower so they do not grow heavy.
    private static func fence(_ mark: String, above: CGFloat, below: CGFloat, size: CGFloat) -> MathBox {
        guard !mark.isEmpty else { return MathBox() }
        let plain = glyph(mark, font(.upright, size))
        if above <= plain.above + size * 0.12, below <= plain.below + size * 0.12 { return plain }
        let line = max(1, size * 0.065)
        let top = -(above + size * 0.08)
        let bottom = below + size * 0.08
        let width = size * 0.3
        var out = MathBox(width: width, above: -top, below: bottom)
        let lip = size * 0.2
        switch mark {
        case "|": out.marks = [.stroke([CGPoint(x: width / 2, y: top), CGPoint(x: width / 2, y: bottom)], line)]
        case "‖":
            out.marks = [0.35, 0.65].map { .stroke([CGPoint(x: width * $0, y: top), CGPoint(x: width * $0, y: bottom)], line) }
        case "[": out.marks = [.stroke([CGPoint(x: width * 0.3 + lip, y: top), CGPoint(x: width * 0.3, y: top), CGPoint(x: width * 0.3, y: bottom), CGPoint(x: width * 0.3 + lip, y: bottom)], line)]
        case "]": out.marks = [.stroke([CGPoint(x: width * 0.7 - lip, y: top), CGPoint(x: width * 0.7, y: top), CGPoint(x: width * 0.7, y: bottom), CGPoint(x: width * 0.7 - lip, y: bottom)], line)]
        case "⌊": out.marks = [.stroke([CGPoint(x: width * 0.3, y: top), CGPoint(x: width * 0.3, y: bottom), CGPoint(x: width * 0.3 + lip, y: bottom)], line)]
        case "⌋": out.marks = [.stroke([CGPoint(x: width * 0.7, y: top), CGPoint(x: width * 0.7, y: bottom), CGPoint(x: width * 0.7 - lip, y: bottom)], line)]
        case "⌈": out.marks = [.stroke([CGPoint(x: width * 0.3 + lip, y: top), CGPoint(x: width * 0.3, y: top), CGPoint(x: width * 0.3, y: bottom)], line)]
        case "⌉": out.marks = [.stroke([CGPoint(x: width * 0.7 - lip, y: top), CGPoint(x: width * 0.7, y: top), CGPoint(x: width * 0.7, y: bottom)], line)]
        case "(", ")", "⟨", "⟩", "{", "}":
            out.marks = [.stroke(curve(mark, width: width, top: top, bottom: bottom), line)]
        default:
            return plain
        }
        return out
    }

    private static func curve(_ mark: String, width: CGFloat, top: CGFloat, bottom: CGFloat) -> [CGPoint] {
        let flipped = ")⟩}".contains(mark)
        func point(_ across: CGFloat, _ down: CGFloat) -> CGPoint {
            CGPoint(x: width * (flipped ? 1 - across : across), y: top + (bottom - top) * down)
        }
        switch mark {
        case "⟨", "⟩": return [point(0.85, 0), point(0.2, 0.5), point(0.85, 1)]
        case "{", "}":
            // Two shallow curves that meet in a point half way.
            let reach = min(0.12, 8 / max(bottom - top, 1))
            return [point(0.95, 0), point(0.62, reach * 0.35), point(0.5, reach), point(0.5, 0.5 - reach), point(0.4, 0.5 - reach * 0.35), point(0.08, 0.5),
                    point(0.4, 0.5 + reach * 0.35), point(0.5, 0.5 + reach), point(0.5, 1 - reach), point(0.62, 1 - reach * 0.35), point(0.95, 1)]
        default:
            return (0...16).map { step in
                let t = CGFloat(step) / 16
                return point(0.9 - 0.7 * sin(.pi * t), t)
            }
        }
    }

    private static func fenced(_ open: String, _ box: MathBox, _ close: String, size: CGFloat) -> MathBox {
        // Brackets are as tall above the axis as below it.
        let middle = axis(size)
        let half = max(box.above - middle, box.below + middle)
        let left = fence(open, above: half + middle, below: half - middle, size: size)
        let right = fence(close, above: half + middle, below: half - middle, size: size)
        var out = MathBox()
        out.put(left, x: 0)
        out.put(box, x: left.width + (open.isEmpty ? 0 : size * 0.04))
        out.put(right, x: left.width + box.width + size * 0.06)
        out.width = left.width + box.width + right.width + size * 0.08
        return out
    }

    private static func table(_ rows: [[MathNode]], _ open: String, _ close: String, aligned: Bool, size: CGFloat) -> MathBox {
        let cells = rows.map { $0.map { set($0, size: size * 0.96) } }
        let columns = cells.map(\.count).max() ?? 0
        guard columns > 0 else { return MathBox() }
        let widths = (0..<columns).map { column in cells.compactMap { $0.indices.contains(column) ? $0[column].width : nil }.max() ?? 0 }
        let heights = cells.map { row in (above: max(row.map(\.above).max() ?? 0, size * 0.5), below: max(row.map(\.below).max() ?? 0, size * 0.14)) }
        let between = size * 0.42
        let apart = aligned ? size * (open.isEmpty ? 0.28 : 0.9) : size * 0.85
        let total = heights.reduce(0) { $0 + $1.above + $1.below } + between * CGFloat(max(rows.count - 1, 0))
        var inside = MathBox()
        var y = axis(size) + total / 2
        for (index, row) in cells.enumerated() {
            y -= heights[index].above
            var x: CGFloat = 0
            for (column, cell) in row.enumerated() {
                // Alignment puts the first of each pair against the second.
                let slack = widths[column] - cell.width
                let shift = aligned ? (open.isEmpty && column % 2 == 0 ? slack : 0) : slack / 2
                inside.put(cell, x: x + shift, rise: y)
                x += widths[column] + apart
            }
            y -= heights[index].below + between
        }
        inside.width = widths.reduce(0, +) + apart * CGFloat(columns - 1)
        inside.above = max(inside.above, axis(size) + total / 2)
        inside.below = max(inside.below, total / 2 - axis(size))
        return open.isEmpty && close.isEmpty ? inside : fenced(open, inside, close, size: size)
    }
}

/// A formula set on a line of its own.
struct MathBlock: View {
    let source: String
    private let box: MathBox

    init(_ source: String) {
        self.source = source
        box = MathSetter.set(MathParser.parse(source), size: 17)
    }

    var body: some View {
        ScrollView(.horizontal, showsIndicators: false) {
            Canvas { context, _ in
                let origin = CGPoint(x: 4, y: box.above + 6)
                for mark in box.marks {
                    switch mark {
                    case .text(let text, let font, let at):
                        context.drawLayer { layer in
                            let resolved = layer.resolve(Text(text).font(Font(font as CTFont)).foregroundColor(Theme.ink))
                            let measured = resolved.measure(in: CGSize(width: 4000, height: 4000))
                            let baseline = resolved.firstBaseline(in: measured)
                            layer.draw(resolved, at: CGPoint(x: origin.x + at.x, y: origin.y + at.y - baseline), anchor: .topLeading)
                        }
                    case .rule(let rect):
                        context.fill(Path(rect.offsetBy(dx: origin.x, dy: origin.y)), with: .color(Theme.ink))
                    case .stroke(let points, let width):
                        var path = Path()
                        path.addLines(points.map { CGPoint(x: $0.x + origin.x, y: $0.y + origin.y) })
                        context.stroke(path, with: .color(Theme.ink), style: StrokeStyle(lineWidth: width, lineCap: .round, lineJoin: .round))
                    }
                }
            }
            .frame(width: box.width + 10, height: box.above + box.below + 12)
        }
        .frame(height: box.above + box.below + 12)
        .padding(.horizontal, 14)
        .padding(.vertical, 8)
        .frame(maxWidth: .infinity, alignment: .leading)
        .background(RoundedRectangle(cornerRadius: 12, style: .continuous).fill(Theme.well))
        .accessibilityLabel(source)
        .contextMenu { Button("Copy TeX") { NSPasteboard.general.clearContents(); NSPasteboard.general.setString(source, forType: .string) } }
    }
}
