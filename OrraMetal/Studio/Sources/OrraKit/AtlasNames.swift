import Foundation

/// Names: which node speaks for each file, what the names written in different files mean, and the units that
/// names end with. Everything the rest of the build ties together goes through here.
extension AtlasAssembly {
    // MARK: Names

    /// Which node speaks for each source file: the subsystem whose header shares its name, or the file itself.
    mutating func nameOwners() {
        var byStemPath: [String: String] = [:]
        for subsystem in subsystems { byStemPath[(subsystem.header as NSString).deletingPathExtension] = subsystem.nodeID }
        for (at, input) in inputs.enumerated() {
            guard case .source(let kind) = roles[at] else { continue }
            let stemPath = (input.path as NSString).deletingPathExtension
            filesByStem[stemPath, default: []].append(input.path)
            owner[input.path] = byStemPath[stemPath] ?? Atlas.id(kind, input.path)
        }
    }

    /// The input a quoted include means: from the include root, or beside the file that includes it.
    func included(_ written: String, from path: String) -> String? {
        let rooted = AtlasPlaces.includeRoot + "/" + written
        if inputAt[rooted] != nil { return rooted }
        let beside = GuideCatalog.resolve(written, from: path)
        return inputAt[beside] != nil ? beside : nil
    }

    /// A file included inside a namespace or a type is part of it: its names are qualified by where the
    /// first file that includes it stands.
    mutating func nameFragments() {
        for (at, input) in inputs.enumerated() where isSource(at) {
            for include in input.facts.includes where !include.namespace.isEmpty || !include.outer.isEmpty {
                guard let target = included(include.name, from: input.path), fragment[target] == nil else { continue }
                fragment[target] = AtlasAssembly.join(fragment[input.path] ?? "", include.namespace, include.outer)
            }
        }
    }

    mutating func nameTypes() {
        for (at, input) in inputs.enumerated() where isSource(at) {
            for (number, declaration) in input.facts.declarations.enumerated() {
                let name = qualifiedName(declaration, in: input.path)
                if !declaration.outer.isEmpty {
                    nestedNames[scope(input.path, declaration.namespace, declaration.outer), default: []].insert(declaration.name)
                }
                if types[name] == nil { bySimpleName[declaration.name, default: []].append(name) }
                types[name, default: []].append(Place(input: at, declaration: number))
            }
            let base = fragment[input.path] ?? ""
            for alias in input.facts.aliases {
                let name = AtlasAssembly.join(base, alias.name)
                if typeAliases[name] == nil { typeAliases[name] = (alias.role, AtlasAssembly.join(base, alias.namespace)) }
                if alias.role.contains("Instance") || alias.role.contains("Resource"), let last = alias.name.components(separatedBy: "::").last {
                    instanceAliases.insert(last)
                }
            }
            for alias in input.facts.namespaceAliases {
                let name = AtlasAssembly.join(base, alias.name)
                if namespaceAliases[name] == nil { namespaceAliases[name] = alias.role }
            }
        }
    }

    /// The name in a type as written: without `const`, references, pointers and a leading `::`. Nil when
    /// what is left is not a plain qualified name.
    static func plainName(_ written: String) -> String? {
        var parts = written.split(whereSeparator: { $0 == " " }).map(String.init)
        while let first = parts.first, ["const", "volatile", "typename", "struct", "class", "enum"].contains(first) { parts.removeFirst() }
        while let last = parts.last, ["const", "&", "*", "&&", "..."].contains(last) { parts.removeLast() }
        var name = parts.joined()
        while let last = name.last, last == "&" || last == "*" { name.removeLast() }
        if name.hasPrefix("::") { name.removeFirst(2) }
        guard !name.isEmpty, name.allSatisfy({ $0.isLetter || $0.isNumber || $0 == "_" || $0 == ":" }) else { return nil }
        return name
    }

    /// The declared type a written name means where it is written. The scopes around it are tried from
    /// the innermost out, as the language does, with namespace and type aliases; after that a qualified
    /// name is taken to be the one declared type whose full name ends with it. A bare name that is not
    /// found in scope is not guessed at.
    mutating func resolve(_ written: String, in scope: String, depth: Int = 0) -> String? {
        guard let name = AtlasAssembly.plainName(written) else { return nil }
        let key = name + "|" + scope
        if let known = resolved[key] { return known.isEmpty ? nil : known }
        let found = lookUp(name, in: scope, depth: depth)
        if depth == 0 { resolved[key] = found ?? "" }
        return found
    }

    mutating func lookUp(_ name: String, in scope: String, depth: Int) -> String? {
        var parts = scope.components(separatedBy: "::").filter { !$0.isEmpty }
        let pieces = name.components(separatedBy: "::")
        while true {
            let prefix = parts.joined(separator: "::")
            let candidate = prefix.isEmpty ? name : prefix + "::" + name
            if types[candidate] != nil { return candidate }
            if pieces.count > 1, let target = namespaceAliases[prefix.isEmpty ? pieces[0] : prefix + "::" + pieces[0]] {
                let aliased = target + "::" + pieces.dropFirst().joined(separator: "::")
                if types[aliased] != nil { return aliased }
            }
            if depth < 4, let alias = typeAliases[candidate], let found = resolve(alias.target, in: alias.namespace, depth: depth + 1) {
                return found
            }
            if parts.isEmpty { break }
            parts.removeLast()
        }
        if pieces.count > 1, let last = pieces.last {
            let matches = (bySimpleName[last] ?? []).filter { $0 == name || $0.hasSuffix("::" + name) }
            if matches.count == 1 { return matches[0] }
        }
        return nil
    }

    /// The arguments of the first `form<...>` in a type as written.
    static func arguments(of form: String, in written: String) -> [String]? {
        guard let start = written.range(of: form + "<") ?? written.range(of: form + " <") else { return nil }
        if start.lowerBound > written.startIndex {
            let before = written[written.index(before: start.lowerBound)]
            if before.isLetter || before.isNumber || before == "_" { return nil }
        }
        var out: [String] = []
        var depth = 1
        var current = ""
        for character in written[start.upperBound...] {
            if "<([{".contains(character) { depth += 1 }
            if ">)]}".contains(character) {
                depth -= 1
                if depth == 0 { break }
            }
            if character == ",", depth == 1 {
                out.append(current.trimmingCharacters(in: .whitespaces))
                current = ""
            } else {
                current.append(character)
            }
        }
        if !current.trimmingCharacters(in: .whitespaces).isEmpty { out.append(current.trimmingCharacters(in: .whitespaces)) }
        return out
    }

    /// The declared types in the type of a field, given as "Type.field".
    mutating func typesOfField(_ written: String, in scope: String) -> [String] {
        let pieces = written.components(separatedBy: ".")
        guard pieces.count == 2, let holder = resolve(pieces[0], in: scope), let place = types[holder]?.first else { return [] }
        let input = inputs[place.input]
        let declaration = input.facts.declarations[place.declaration]
        guard let field = declaration.members.first(where: { $0.name == pieces[1] }) else { return [] }
        let inside = self.scope(input.path, declaration.namespace, AtlasAssembly.join(declaration.outer, declaration.name))
        return AtlasAssembly.typeNames(in: field.type).compactMap { resolve($0, in: inside) }
    }

    /// The data of the resource a type as written is an instance of: `Instance<Data, ...>`, or an alias of one.
    mutating func resourceData(of written: String, in scope: String, depth: Int = 0) -> String? {
        let direct = written.contains("Instance") || written.contains("Resource")
        if !direct {
            guard let last = AtlasAssembly.plainName(written)?.components(separatedBy: "::").last, instanceAliases.contains(last) else { return nil }
        }
        for form in ["Instance", "Resource"] where direct {
            if let first = AtlasAssembly.arguments(of: form, in: written)?.first, let data = resolve(first, in: scope) { return data }
        }
        guard depth < 3, let name = AtlasAssembly.plainName(written) else { return nil }
        var parts = scope.components(separatedBy: "::").filter { !$0.isEmpty }
        while true {
            let candidate = (parts + [name]).joined(separator: "::")
            if let alias = typeAliases[candidate] { return resourceData(of: alias.target, in: alias.namespace, depth: depth + 1) }
            if parts.isEmpty { return nil }
            parts.removeLast()
        }
    }

    // MARK: Units

    /// The unit words are the ones the engine's own unit header declares: the suffixes of its literals,
    /// the types those give, and the words on either side of "Per" in its constants. A literal that only
    /// repeats the last word of its type's name ("gain" of LinearGain) names a quantity, not a unit.
    ///
    /// One letter alone ends many names that are not units ("conicK", "satLowN"). It is believed only after
    /// a word that the sources also put before a longer unit of the same quantity: "maxRangeM" is in metres
    /// because "Range" also stands before "Cm".
    mutating func learnUnits() {
        var constants = Set<String>()
        var typeOf: [String: String] = [:]
        for (at, input) in inputs.enumerated() where isSource(at) {
            for literal in input.facts.literals {
                let words = AtlasReader.words(literal.role)
                if words.count > 1, words.last?.lowercased() == literal.name.lowercased() { continue }
                typeOf[literal.name.lowercased()] = literal.role.lowercased()
                unitWords.insert(literal.name.lowercased())
                unitWords.insert(literal.role.lowercased())
                if words.count > 1 { typeOf[literal.name.lowercased()] = nil }
            }
            for word in input.facts.unitWords { constants.insert(word.lowercased()) }
        }
        unitWords.formUnion(constants)
        // The longer units of each one-letter unit: "cm" and "centimeters" for "m", whose type is Meters.
        var longer: [String: String] = [:]
        for (letter, type) in typeOf where letter.count == 1 {
            for (literal, other) in typeOf where other.hasSuffix(type) {
                if literal.count > 1 { longer[literal] = letter }
                longer[other] = letter
            }
            for word in constants where word.count > 1 && typeOf[word] == nil && type.hasPrefix(word) { longer[word] = letter }
        }
        guard !longer.isEmpty else { return }
        for (at, input) in inputs.enumerated() where isSource(at) {
            for declaration in input.facts.declarations where declaration.keyword != "enum" {
                for member in declaration.members {
                    let words = AtlasReader.words(member.name)
                    if words.count > 1, let letter = longer[words[words.count - 1].lowercased()] {
                        measuredWords[letter, default: []].insert(words[words.count - 2].lowercased())
                    }
                }
            }
        }
    }

    /// The unit a name ends with, as the name writes it: its last words when each is a unit word, "Per", or
    /// a number right after a unit word ("KgM3"). A unit after a number is part of a measure in the name
    /// ("At1mDb" is in decibels, at one metre).
    func unit(of name: String) -> String {
        guard !unitWords.isEmpty else { return "" }
        let words = AtlasReader.words(name)
        func isUnit(_ index: Int) -> Bool { unitWords.contains(words[index].lowercased()) }
        func isNumber(_ index: Int) -> Bool { words[index].first?.isNumber == true }
        var first = words.count
        var hasUnit = false
        while first > 1 {
            let at = first - 1
            if isUnit(at) {
                if isNumber(at - 1), at < 2 || !isUnit(at - 2) {
                    // Nothing after the measure: the measure itself is what the name ends with, as in "weight2Kg".
                    if !hasUnit { first -= 1 }
                    hasUnit = true
                    break
                }
                hasUnit = true
            } else if isNumber(at) {
                guard isUnit(at - 1) else { break }
            } else if words[at].lowercased() != "per" {
                break
            }
            first -= 1
        }
        let unit = words[first...].joined(separator: name.contains("_") ? "_" : "")
        guard hasUnit else { return "" }
        if unit.count > 1 { return unit }
        return first == words.count - 1 && measuredWords[unit.lowercased()]?.contains(words[first - 1].lowercased()) == true ? unit : ""
    }

    /// The unit a comment gives in so many words: "in cm", "(Hz)", "[seconds". Only when it gives one and no
    /// other, and is not the description of a packed vector, whose parts ("w = radius (cm)") differ.
    func unit(inComment comment: String) -> String {
        guard !unitWords.isEmpty, comment.contains("(") || comment.contains("[") || comment.contains("in "), !comment.contains("=") else { return "" }
        var found = Set<String>()
        let characters = Array(comment)
        for index in characters.indices {
            let opens = characters[index] == "(" || characters[index] == "["
            let follows = index >= 2 && characters[index] == " " && characters[index - 1] == "n" && characters[index - 2] == "i"
                && (index == 2 || characters[index - 3] == " ")
            guard opens || follows else { continue }
            var end = index + 1
            while end < characters.count, characters[end].isLetter { end += 1 }
            guard end - index > 2, end == characters.count || " )],.;".contains(characters[end]) else { continue }
            let word = String(characters[(index + 1)..<end])
            if unitWords.contains(word.lowercased()) { found.insert(word) }
        }
        return found.count == 1 ? found.first ?? "" : ""
    }
}
