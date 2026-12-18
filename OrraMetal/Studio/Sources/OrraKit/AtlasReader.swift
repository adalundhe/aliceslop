import Foundation

// The Atlas reads the engine's C++ by its words, not by its grammar: there is no compiler here, and the
// engine is written in a steady style that a careful lexical reader can follow. This is exactly what it
// understands. What it meets and does not understand it records as unread, with the line; it never guesses.
//
// Before anything else
//   - Comments (`//` and `/* */`) are taken out and kept for summaries. String, raw string and character
//     literals are single tokens, so a brace inside one is not a brace. A `'` inside a number separates digits.
//   - A directive line is not code. `#include "path"` is kept with the namespace and type it stands in.
//     Under `#ifdef __METAL_VERSION__` is the shader's side, which is not read; its `#else` is, and so is
//     `#ifndef __METAL_VERSION__`. Of any other conditional every branch is read, each starting from the
//     braces that were open at its `#if`.
//
// Declarations, at namespace level or inside a type (types defined inside a function body are not read)
//   - `namespace a::b {`, nested and inline namespaces, `namespace {`, `extern "C" {`, `namespace a = b;`.
//   - `struct`, `class` and `union` definitions: with `template <...>` before them, attributes and
//     `alignas(...)` after the key word, `final`, and base classes. A name is qualified by its namespaces and
//     the types it is nested in. A specialisation (`struct A<T> {`) is read through but not kept. A type
//     without a name gives its fields to the type around it, unless a name follows its closing brace: then
//     it is one field, and its own fields are recorded as unread.
//   - `enum` and `enum class` with their cases, each with its value as written and its comment.
//   - Fields: `Type name;`, `Type name = value;`, `Type name{ value };`, `Type a = 1, b = 2;`, arrays
//     (`float v[3]{}`), bit fields, pointers and references, template types, `static` and `constexpr`
//     constants, and names after a type's closing brace (`} limit = Limit::Free;`). Only public fields are
//     kept. A pointer to a function and a reference to an array are recorded as unread.
//   - `using Name = Type;` inside a type and at namespace level, and `using a::b::Name;` at namespace level.
//   - Function heads, for three things: `receive( const Message&, ... )` in a type; a method without
//     parameters that returns a reference that can be written through; and the type names a head returns,
//     takes by const reference, or takes to fill.
//   - The body of an Objective-C method is read like a function's. An `@interface` with fields is unread.
//
// Forms, wherever they are written. `T` is recorded as written and tied to a declaration later. The name of
// a parameter of a template in the same file is never tied to a declaration.
//   - Events out: `emit<T>`, `emitIf<T>`, `publish<T>`, `tryPublish<T>`, `publishImmediate<T>`, `Emits<T...>`,
//     and the same calls without `<T>` when their argument is `T{...}`, `T(...)`, a local or parameter
//     declared as `T name` in the same function, or a field of one (`result.event`, `result.events[i]`). An
//     `events::` call, a `tryPublish` or a `publishImmediate` whose type none of these show is unread.
//   - Events in: `subscribe<T>`, `drain<T>`, `tryDrain<T>`, `peek<T>`, `tryPeek<T>`, `drainEach<T>`,
//     `drainEffect<T>`, `forEachEvent<T>`, `wakeDomainOn<T>`, `wakeOnEvent<T>`, `EventCursor<T>`,
//     `EventEnvelope<T>`, `RingSlice<T, N>`, `Consumes<T...>`, `routeEventToEntityOpen<T, Message, Trait>`,
//     `routeEventToEntitySend<T, Request, Trait>`. `registerEvent<T>` and `wireEvent<T>` only say T is an event.
//   - Entities: `TraitsList<...>`, `Messages<...>`, `Components<...>`, `attach<T>`, `registerComponent<T>`,
//     `registerHandler<Component, Message>`, and `x.send( M{...} )`, `x.dispatch( m )`.
//   - Resources: `Instance<Data, ...>`, `Resource<Data>`.
//   - Config: `loadEngine<T>( "Module/Path" )`, `loadGame<T>( "Module/Path" )`, at namespace level
//     `ORRA_REGISTER_CONFIG_SCHEMA_TRAITS( T, "Module/Path" )`, and inside a type's functions
//     `x.field = r.requireKind( "key", bounds )` and `r.requireKindArray( "key", x.field, bounds )`, where
//     `x.part.field` is a field of a struct the config holds. A path that is not written at the call is unread.
//   - Units: `operator""_suffix` with the type it gives, and the words on either side of `Per` in the
//     constants of the file that declares such operators.
//   - Ports: `accessor().method(` in a file that names a system the index lists as a hook.

/// Reads one C++ source file into facts.
enum AtlasReader {
    /// `hooks` are the names of the systems the index lists as hooks; a file that names one has its
    /// `accessor().method(` calls kept, which is how a port is reached.
    static func read(_ bytes: [UInt8], hooks: [String] = []) -> AtlasFacts {
        bytes.withUnsafeBufferPointer { buffer in
            guard let pass = AtlasPass(buffer, hooks: hooks) else { return AtlasFacts() }
            pass.run()
            return pass.facts
        }
    }

    /// What a change to the reader must change, so that facts kept by an older reader are not used.
    static let version = 6
}

/// Declarations: what each brace at namespace or type level opens, and what each statement there declares.
extension AtlasPass {
    // MARK: Structure

    var typeScope: AtlasScope? { scopes.last.flatMap { $0.kind == .type ? $0 : nil } }

    var isStructural: Bool { scopes.last.map { $0.kind == .namespace || $0.kind == .type } ?? true }

    func renameScopes() {
        namespace = scopes.filter { $0.kind == .namespace && !$0.name.isEmpty }.map(\.name).joined(separator: "::")
        outer = scopes.filter { $0.kind == .type && !$0.name.isEmpty }.map(\.name).joined(separator: "::")
    }

    func push(_ scope: AtlasScope) {
        scopes.append(scope)
        if scope.kind == .namespace || scope.kind == .type { renameScopes() }
    }

    func structure() {
        let count = tokens.count
        var snapshots: [[AtlasScope]] = []
        var at = 0
        var statement = 0
        while at < count {
            let kind = tokens[at].kind
            if kind == .ifUnknown || kind == .otherwise || kind == .endIf || kind == .include {
                if kind == .ifUnknown {
                    snapshots.append(scopes)
                } else if kind == .otherwise {
                    if let saved = snapshots.last {
                        scopes = saved
                        renameScopes()
                        statement = at
                    }
                } else if kind == .endIf {
                    if !snapshots.isEmpty { snapshots.removeLast() }
                } else {
                    facts.includes.append(AtlasFacts.Mention(name: string(at), line: Int(tokens[at].line), namespace: namespace, outer: outer))
                }
                if statement == at { statement = at + 1 }
                at += 1
                continue
            }
            let code = mark(at)
            if !isStructural {
                if code == AtlasMark.openBrace {
                    scopes.append(AtlasScope(kind: .block))
                } else if code == AtlasMark.closeBrace {
                    if scopes.removeLast().kind == .function { locals.removeAll(keepingCapacity: true) }
                    statement = at + 1
                } else {
                    bodyToken(at)
                }
                at += 1
                continue
            }
            if code == AtlasMark.openParen || code == AtlasMark.openSquare || code == AtlasMark.openAttribute {
                guard let close = closing(at, count) else {
                    unread(tokens[at].line, "bracket", "no closing bracket")
                    break
                }
                scanUses(at, close)
                if code == AtlasMark.openParen { schemaRegistration(at, close) }
                at = close + 1
            } else if code == AtlasMark.openBrace {
                let opened = openBrace(at, statement)
                at = opened.next
                if opened.endsStatement { statement = at }
            } else if code == AtlasMark.closeBrace {
                if scopes.isEmpty {
                    unread(tokens[at].line, "brace", "closing brace with nothing open")
                } else {
                    let closed = scopes.removeLast()
                    renameScopes()
                    if closed.kind == .type {
                        let named = at + 1 < count && (isWord(at + 1) || mark(at + 1) == AtlasMark.star || mark(at + 1) == AtlasMark.amp)
                        afterType = (closed.name.isEmpty ? closed.keyword : closed.name, at + 1)
                        if named, closed.name.isEmpty, closed.declaration >= 0 {
                            // An unnamed struct with a name after it is one field; its fields are not the outer type's.
                            let kept = min(closed.membersAtOpen, facts.declarations[closed.declaration].members.count)
                            facts.declarations[closed.declaration].members.removeSubrange(kept...)
                            unread(tokens[at].line, "member", "the fields of an unnamed \(closed.keyword) named \(text(at + 1, min(count, at + 2)))")
                        }
                    }
                }
                at += 1
                statement = at
            } else if code == AtlasMark.semicolon {
                readStatement(statement, at)
                at += 1
                statement = at
            } else if code == AtlasMark.colon, at - statement == 1, typeScope != nil,
                word(statement, "public") || word(statement, "private") || word(statement, "protected")
            {
                scopes[scopes.count - 1].isPublic = word(statement, "public")
                at += 1
                statement = at
            } else {
                if kind == .word, at + 1 < count, mark(at + 1) == AtlasMark.less, isForm(at) { use(at) }
                at += 1
            }
        }
        if !scopes.isEmpty {
            unread(tokens.last?.line ?? 1, "file", "braces still open at the end of the file: \(scopes.count)")
        }
    }

    /// Decides what a `{` at namespace or type level opens, and returns where reading goes on.
    func openBrace(_ at: Int, _ statement: Int) -> (next: Int, endsStatement: Bool) {
        let count = tokens.count
        var first = statement
        if first < at, word(first, "inline") { first += 1 }
        if first < at, word(first, "namespace") {
            var name = ""
            for index in (first + 1)..<at where isWord(index) || mark(index) == AtlasMark.scope { name += string(index) }
            push(AtlasScope(kind: .namespace, name: name))
            return (at + 1, true)
        }
        // An Objective-C method declares nothing the atlas keeps, but its body is read like a function's.
        if statement + 1 < at, mark(statement) == AtlasMark.minus || mark(statement) == AtlasMark.plus, mark(statement + 1) == AtlasMark.openParen {
            locals.removeAll(keepingCapacity: true)
            scopes.append(AtlasScope(kind: .function))
            return (at + 1, false)
        }
        // A parameter list follows a name. Other parentheses, such as those of a `requires`, are only taken
        // for one when no name is followed by any.
        var classAt = -1, enumAt = -1, parenAt = -1, otherParenAt = -1, equalAt = -1, colonAfterParen = -1
        var index = statement
        while index < at {
            let code = mark(index)
            if code == AtlasMark.less, index == statement || isWord(index - 1), let close = closingAngle(index, at) {
                index = close + 1
                continue
            }
            if code == AtlasMark.openParen || code == AtlasMark.openSquare || code == AtlasMark.openAttribute || code == AtlasMark.openBrace {
                guard let close = closing(index, at) else { break }
                if code == AtlasMark.openParen, parenAt < 0, !(index > statement && isNotFunction(index - 1)) {
                    if index > statement, isWord(index - 1) { parenAt = index } else if otherParenAt < 0 { otherParenAt = index }
                }
                index = close + 1
                continue
            }
            if parenAt < 0, equalAt < 0, isWord(index) {
                if isClassKey(index) { classAt = index } else if word(index, "enum") { enumAt = index }
            }
            if code == AtlasMark.equal, equalAt < 0 { equalAt = index }
            if code == AtlasMark.colon, parenAt >= 0, colonAfterParen < 0 { colonAfterParen = index }
            index += 1
        }
        if at - statement == 2, word(statement, "extern"), tokens[statement + 1].kind == .text {
            push(AtlasScope(kind: .namespace))
            return (at + 1, true)
        }
        if enumAt >= 0, parenAt < 0 { return (readEnum(at, statement, enumAt), true) }
        if classAt >= 0, parenAt < 0, readClassHead(at, statement, classAt) { return (at + 1, true) }
        if parenAt < 0 { parenAt = otherParenAt }
        let previous = at > statement ? mark(at - 1) : 0
        let afterName = at > statement && (isWord(at - 1) || previous == AtlasMark.greater)
        var isOperator = false
        if parenAt >= 0 {
            for index in statement..<parenAt where word(index, "operator") { isOperator = true }
        }
        if parenAt >= 0, equalAt < 0 || equalAt > parenAt || isOperator {
            // A function. In a constructor's initialiser list a brace after a name holds a field's value, and
            // the body is the brace after a ')' or a '}'.
            if colonAfterParen >= 0, afterName { return ((closing(at, count) ?? count - 1) + 1, false) }
            // A head that only looks like a function's is said to be unread, so that nothing is passed over in silence.
            if !isOperator, parenAt == statement || !isWord(parenAt - 1) { unread(tokens[statement].line, "block", text(statement, at)) }
            functionHead(statement, at, parenAt)
            scopes.append(AtlasScope(kind: .function))
            return (at + 1, false)
        }
        if equalAt >= 0 || afterName || previous == AtlasMark.closeSquare || previous == AtlasMark.closeParen || previous == AtlasMark.closeBrace
            || previous == AtlasMark.comma || previous == AtlasMark.closeAttribute
        {
            // A value in braces: passed over whole, and the statement goes on to its ';'.
            guard let close = closing(at, count) else {
                unread(tokens[at].line, "brace", "no closing brace")
                return (count, false)
            }
            scanUses(at, close)
            return (close + 1, false)
        }
        if statement < at { unread(tokens[statement].line, "block", text(statement, at)) }
        scopes.append(AtlasScope(kind: .block))
        return (at + 1, false)
    }

    func readClassHead(_ at: Int, _ statement: Int, _ classAt: Int) -> Bool {
        let keyword = string(classAt)
        var index = classAt + 1
        while index < at, mark(index) == AtlasMark.openAttribute || word(index, "alignas") {
            guard let close = closing(word(index, "alignas") ? index + 1 : index, at) else { return false }
            index = close + 1
        }
        let fieldsArePublic = keyword != "class"
        let parent = typeScope
        if index >= at || mark(index) == AtlasMark.colon {
            // No name: its fields belong to the type around it.
            let owner = parent?.declaration ?? -1
            push(AtlasScope(
                kind: .type, declaration: owner, isPublic: owner >= 0 ? parent?.isPublic ?? true : fieldsArePublic, keyword: keyword,
                membersAtOpen: owner >= 0 ? facts.declarations[owner].members.count : 0))
            return true
        }
        guard isWord(index) else { return false }
        var name = string(index)
        index += 1
        while index + 1 < at, mark(index) == AtlasMark.scope, isWord(index + 1) {
            name += "::" + string(index + 1)
            index += 2
        }
        var isSpecialisation = false
        if index < at, mark(index) == AtlasMark.less {
            guard let close = closingAngle(index, at) else { return false }
            isSpecialisation = true
            index = close + 1
        }
        if index < at, word(index, "final") { index += 1 }
        // "struct Foo bar {" is a value of that type, not a definition.
        if index < at, mark(index) != AtlasMark.colon { return false }
        let bases = index < at ? readBases(index + 1, at) : []
        facts.read += 1
        if isSpecialisation {
            push(AtlasScope(kind: .type, isPublic: fieldsArePublic, keyword: keyword))
            return true
        }
        var declaration = AtlasFacts.Declaration()
        declaration.keyword = keyword
        declaration.name = name
        declaration.namespace = namespace
        declaration.outer = outer
        declaration.line = Int(tokens[classAt].line)
        declaration.comment = startsLine(statement) ? commentAbove(tokens[statement].line) : ""
        attachComment(before: statement, isConfig: name.hasSuffix("Config"))
        declaration.isTemplate = word(statement, "template")
        declaration.isPublic = parent?.isPublic ?? true
        declaration.bases = bases
        facts.declarations.append(declaration)
        push(AtlasScope(kind: .type, name: name, declaration: facts.declarations.count - 1, isPublic: fieldsArePublic, keyword: keyword))
        return true
    }

    /// What a type derives from, between the colon after its name and its opening brace: each name as written,
    /// without the words for how it is derived and without template arguments.
    func readBases(_ from: Int, _ at: Int) -> [String] {
        var bases: [String] = [], name = ""
        var index = from
        while index < at {
            if isWord(index) {
                if !(word(index, "public") || word(index, "protected") || word(index, "private") || word(index, "virtual")) { name += string(index) }
            } else if mark(index) == AtlasMark.scope {
                name += "::"
            } else if mark(index) == AtlasMark.less {
                guard let close = closingAngle(index, at) else { break }
                index = close
            } else if mark(index) == AtlasMark.comma {
                if !name.isEmpty { bases.append(name) }
                name = ""
            }
            index += 1
        }
        if !name.isEmpty { bases.append(name) }
        return bases
    }

    func readEnum(_ at: Int, _ statement: Int, _ enumAt: Int) -> Int {
        let count = tokens.count
        guard let close = closing(at, count) else {
            unread(tokens[at].line, "enum", "no closing brace")
            return count
        }
        var index = enumAt + 1
        if index < at, isClassKey(index) { index += 1 }
        // An enum without a name gives its cases to the scope around it.
        guard index < at, isWord(index) else { return close + 1 }
        var declaration = AtlasFacts.Declaration()
        declaration.keyword = "enum"
        declaration.name = string(index)
        declaration.namespace = namespace
        declaration.outer = outer
        declaration.line = Int(tokens[enumAt].line)
        declaration.comment = startsLine(statement) ? commentAbove(tokens[statement].line) : ""
        attachComment(before: statement, isConfig: false)
        declaration.isPublic = typeScope?.isPublic ?? true
        var each = at + 1
        while each < close {
            guard isWord(each) else {
                unread(tokens[each].line, "enum case", text(each, min(close, each + 6)))
                break
            }
            var end = each + 1
            var depth = 0
            while end < close, !(depth == 0 && mark(end) == AtlasMark.comma) {
                depth += depthChange(mark(end))
                end += 1
            }
            var item = AtlasFacts.Member(name: string(each), line: Int(tokens[each].line))
            if each + 1 < end, mark(each + 1) == AtlasMark.equal { item.value = text(each + 2, end) }
            item.comment = both(startsLine(each) ? commentAbove(tokens[each].line) : "", commentAfter(tokens[end - 1].line))
            declaration.members.append(item)
            each = end + 1
        }
        facts.declarations.append(declaration)
        facts.read += 1
        afterType = (declaration.name, close + 1)
        return close + 1
    }

    /// A statement that ended with ';' at namespace or type level.
    func readStatement(_ from: Int, _ to: Int) {
        guard from < to else { return }
        var first = from
        while first < to, mark(first) == AtlasMark.openAttribute || word(first, "alignas") {
            guard let close = closing(word(first, "alignas") ? first + 1 : first, to) else { return }
            first = close + 1
        }
        guard first < to else { return }
        let scope = typeScope
        let declaration = scope?.declaration ?? -1
        let line = Int(tokens[from].line)
        if word(first, "using") {
            if first + 1 < to, word(first + 1, "namespace") || word(first + 1, "enum") { return }
            if let equal = (first..<to).first(where: { mark($0) == AtlasMark.equal }), equal > first, isWord(equal - 1) {
                let name = string(equal - 1)
                let target = text(equal + 1, to)
                scanUses(equal, to)
                if declaration >= 0 {
                    facts.declarations[declaration].aliases.append(AtlasFacts.Member(name: name, type: target, line: line))
                } else if scope == nil {
                    facts.aliases.append(AtlasFacts.Mention(name: qualified(name), role: target, line: line, namespace: namespace))
                }
            } else if scope == nil, to - first >= 4, isWord(to - 1), mark(to - 2) == AtlasMark.scope {
                facts.aliases.append(AtlasFacts.Mention(name: qualified(string(to - 1)), role: text(first + 1, to), line: line, namespace: namespace))
            }
            return
        }
        if word(first, "namespace") {
            if let equal = (first..<to).first(where: { mark($0) == AtlasMark.equal }), equal > first, isWord(equal - 1) {
                var target = ""
                for index in (equal + 1)..<to where isWord(index) || (mark(index) == AtlasMark.scope && !target.isEmpty) { target += string(index) }
                facts.namespaceAliases.append(AtlasFacts.Mention(name: qualified(string(equal - 1)), role: target, line: line))
            }
            return
        }
        if word(first, "friend") || word(first, "template") || word(first, "typedef") || word(first, "static_assert") {
            scanUses(from, to)
            return
        }
        var parenAt = -1, equalAt = -1
        var isOperator = false, hasBrace = false
        var index = first
        while index < to {
            let code = mark(index)
            if code == AtlasMark.less, index > from, isWord(index - 1), let close = closingAngle(index, to) {
                index = close + 1
                continue
            }
            if code == AtlasMark.openParen || code == AtlasMark.openSquare || code == AtlasMark.openBrace || code == AtlasMark.openAttribute {
                if code == AtlasMark.openParen, parenAt < 0, !(index > from && isNotCall(index - 1)) { parenAt = index }
                if code == AtlasMark.openBrace { hasBrace = true }
                guard let close = closing(index, to) else { break }
                index = close + 1
                continue
            }
            if code == AtlasMark.equal, equalAt < 0 { equalAt = index }
            if word(index, "operator") { isOperator = true }
            index += 1
        }
        // A forward declaration.
        if isClassKey(first) || word(first, "enum"), parenAt < 0, equalAt < 0, !hasBrace { return }
        if isOperator { return }
        if parenAt >= 0, equalAt < 0 || equalAt > parenAt {
            if parenAt > first, isNotFunction(parenAt - 1) {
                scanUses(from, to)
            } else if parenAt + 1 < to, [AtlasMark.star, AtlasMark.amp, AtlasMark.caret].contains(mark(parenAt + 1)) {
                if declaration >= 0 { unread(tokens[from].line, "member", text(from, to)) }
            } else {
                functionHead(from, to, parenAt)
            }
            return
        }
        scanUses(from, to)
        guard let scope, declaration >= 0 else { return }
        readFields(first, to, statement: from, declaration, isPublic: scope.isPublic, given: afterType.at == from ? afterType.name : "")
    }

    func qualified(_ name: String) -> String { namespace.isEmpty ? name : namespace + "::" + name }

    /// The fields one statement declares: a type, then one or more names, each with what it starts as.
    func readFields(_ from: Int, _ to: Int, statement: Int, _ declaration: Int, isPublic: Bool, given: String) {
        let statementLine = tokens[statement].line
        var first = from
        var isConstant = false
        while first < to, isSpecifier(first) {
            if word(first, "static") || word(first, "constexpr") { isConstant = true }
            first += 1
        }
        // The type runs up to the name: the last word before the first '=', '{', '[', ',' or ':' outside brackets.
        var stop = to
        var index = first
        while index < to {
            let code = mark(index)
            if code == AtlasMark.less, index > first, isWord(index - 1), let close = closingAngle(index, to) {
                index = close + 1
                continue
            }
            if code == AtlasMark.equal || code == AtlasMark.openBrace || code == AtlasMark.openSquare || code == AtlasMark.comma || code == AtlasMark.colon {
                stop = index
                break
            }
            if code == AtlasMark.openParen || code == AtlasMark.openAttribute {
                guard let close = closing(index, to) else { break }
                index = close + 1
                continue
            }
            index += 1
        }
        let typeWritten: String
        if !given.isEmpty {
            // The names after a type's closing brace are of that type.
            typeWritten = given
            index = first
        } else {
            guard stop - 1 > first, isWord(stop - 1) else {
                if to - first > 1 { unread(statementLine, "member", text(from, to)) }
                return
            }
            typeWritten = text(first, stop - 1)
            index = stop - 1
        }
        let comment = both(startsLine(statement) ? commentAbove(statementLine) : "", to < tokens.count ? commentAfter(tokens[to].line) : "")
        var found: [AtlasFacts.Member] = []
        while index < to {
            var written = typeWritten
            while index < to, [AtlasMark.star, AtlasMark.amp, AtlasMark.ampAmp].contains(mark(index)) {
                written += string(index)
                index += 1
            }
            guard index < to, isWord(index) else {
                unread(statementLine, "member", text(from, to))
                return
            }
            var field = AtlasFacts.Member(name: string(index), comment: comment, line: Int(tokens[index].line), isConstant: isConstant)
            index += 1
            while index < to, mark(index) == AtlasMark.openSquare {
                guard let close = closing(index, to) else { return }
                written += "[" + text(index + 1, close) + "]"
                index = close + 1
            }
            if index < to, mark(index) == AtlasMark.colon {
                var end = index + 1
                while end < to, ![AtlasMark.equal, AtlasMark.comma, AtlasMark.openBrace].contains(mark(end)) { end += 1 }
                written += " : " + text(index + 1, end)
                index = end
            }
            if index < to, mark(index) == AtlasMark.openBrace {
                guard let close = closing(index, to) else { return }
                field.value = text(index, close + 1)
                index = close + 1
            } else if index < to, mark(index) == AtlasMark.equal {
                var end = index + 1
                var depth = 0
                while end < to, !(depth == 0 && mark(end) == AtlasMark.comma) {
                    depth += depthChange(mark(end))
                    end += 1
                }
                field.value = text(index + 1, end)
                index = end
            }
            guard index >= to || mark(index) == AtlasMark.comma else {
                unread(statementLine, "member", text(from, to))
                return
            }
            field.type = written
            found.append(field)
            index += 1
        }
        if isPublic { facts.declarations[declaration].members.append(contentsOf: found) }
    }

    /// A function's head: its name, what it returns and what it takes.
    func functionHead(_ from: Int, _ to: Int, _ parenAt: Int) {
        guard parenAt > from, isWord(parenAt - 1), !isNotFunction(parenAt - 1), let close = closing(parenAt, to) else { return }
        for index in from..<parenAt where word(index, "operator") { return }
        let nameAt = parenAt - 1
        locals.removeAll(keepingCapacity: true)
        let scope = typeScope
        let declaration = scope?.declaration ?? -1
        if let scope, !scope.name.isEmpty {
            // A constructor or a destructor.
            let own = scope.name.split(separator: ":").last.map(String.init) ?? scope.name
            if string(nameAt) == own || (parenAt >= from + 2 && mark(parenAt - 2) == AtlasMark.tilde) { return }
        }
        // What it returns: the words before the name that are not specifiers, attributes or a template's head.
        var first = from
        while first < nameAt {
            if word(first, "template"), first + 1 < nameAt, mark(first + 1) == AtlasMark.less {
                guard let end = closingAngle(first + 1, nameAt) else { break }
                first = end + 1
            } else if mark(first) == AtlasMark.openAttribute || word(first, "alignas") {
                guard let end = closing(word(first, "alignas") ? first + 1 : first, nameAt) else { break }
                first = end + 1
            } else if isSpecifier(first) || word(first, "friend") {
                first += 1
            } else {
                break
            }
        }
        let line = Int(tokens[nameAt].line)
        var parameters: [(from: Int, to: Int)] = []
        var start = parenAt + 1
        var index = start
        var depth = 0
        while index <= close {
            let code = mark(index)
            if index == close || (depth == 0 && code == AtlasMark.comma) {
                if index > start { parameters.append((start, index)) }
                start = index + 1
            } else if code == AtlasMark.less, index > start, isWord(index - 1), let end = closingAngle(index, close) {
                index = end
            } else {
                depth += depthChange(code)
            }
            index += 1
        }
        var types: [(from: Int, to: Int)] = []
        for parameter in parameters {
            // Without a default value, then without a name.
            var end = parameter.to
            index = parameter.from
            while index < parameter.to {
                let code = mark(index)
                if code == AtlasMark.less, index > parameter.from, isWord(index - 1), let angle = closingAngle(index, parameter.to) {
                    index = angle + 1
                } else if depthChange(code) > 0, let bracket = closing(index, parameter.to) {
                    index = bracket + 1
                } else if code == AtlasMark.equal {
                    end = index
                    break
                } else {
                    index += 1
                }
            }
            if end - parameter.from >= 2, isWord(end - 1), !isPartOfType(end - 2) {
                locals.append((end - 1, parameter.from, end - 1))
                end -= 1
            }
            types.append((parameter.from, end))
        }
        if declaration >= 0 {
            if word(nameAt, "receive"), let message = types.first {
                facts.declarations[declaration].receives.append(AtlasFacts.Member(type: text(message.from, message.to), line: line))
            }
            if word(nameAt, "fromConfig") || word(nameAt, "loadDefaultConfig") { facts.declarations[declaration].readsConfig = true }
            if types.isEmpty, nameAt - first >= 2, mark(nameAt - 1) == AtlasMark.amp, !word(first, "const") {
                facts.declarations[declaration].accessors.append(AtlasFacts.Member(name: string(nameAt), type: text(first, nameAt), line: line))
            }
        }
        mention(first, nameAt, "R", line)
        for type in types {
            var takesToRead = false
            for index in type.from..<type.to where word(index, "const") { takesToRead = true }
            let last = type.to > type.from ? mark(type.to - 1) : 0
            mention(type.from, type.to, takesToRead ? "I" : last == AtlasMark.amp || last == AtlasMark.star ? "O" : "V", line)
        }
        scanUses(from, to)
    }

    /// Whether the token before a parameter's last word shows that word to be part of the type, not a name.
    func isPartOfType(_ index: Int) -> Bool {
        mark(index) == AtlasMark.scope || word(index, "const") || word(index, "volatile") || word(index, "unsigned") || word(index, "signed")
            || word(index, "struct") || word(index, "class") || word(index, "typename") || word(index, "long") || word(index, "short")
    }

    /// Keeps the type names in part of a function's head: the ones that begin with a capital, as the
    /// engine's own types do, each with the namespaces written before it. The types inside a form are left
    /// to the form, which says what is done with them: a function that takes `EventCursor<T>&` drains T. A
    /// type's own function that returns the type makes a value of it, and says nothing about who uses it.
    func mention(_ from: Int, _ to: Int, _ role: String, _ line: Int) {
        var index = from
        while index < to {
            guard isWord(index), !(index > from && [AtlasMark.scope, AtlasMark.dot, AtlasMark.arrow].contains(mark(index - 1))) else {
                index += 1
                continue
            }
            var end = index
            var lastCapital = startsUpper(index) ? index : -1
            while end + 2 < to, mark(end + 1) == AtlasMark.scope, isWord(end + 2) {
                end += 2
                if startsUpper(end) { lastCapital = end }
            }
            if end + 1 < to, mark(end + 1) == AtlasMark.less, isForm(end), let close = closingAngle(end + 1, to) {
                index = close + 1
                continue
            }
            if lastCapital >= 0, tokens[lastCapital].end - tokens[lastCapital].start >= 4 {
                let name = (index...lastCapital).filter { isWord($0) }.map { string($0) }.joined(separator: "::")
                let own = role == "R" && outer.components(separatedBy: "::").last == string(lastCapital)
                if !own, seenMentions.insert(role + "|" + name + "|" + namespace + "|" + outer).inserted {
                    facts.mentions.append(AtlasFacts.Mention(name: name, role: role, line: line, namespace: namespace, outer: outer))
                }
            }
            index = end + 1
        }
    }
}
