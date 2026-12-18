import Foundation

/// The edges: every tie between two nodes, each with the place in the sources that shows it.
extension AtlasAssembly {
    /// A subsystem or file uses the subsystem whose header it includes, and the resource table whose generated
    /// header it includes. A Frontier subsystem builds on a
    /// default one of its own domain that it includes. A stage system or bench lab binds what it includes.
    mutating func drawIncludes() {
        let byNode = Dictionary(uniqueKeysWithValues: subsystems.map { ($0.nodeID, $0) })
        for (at, input) in inputs.enumerated() {
            guard case .source(let kind) = roles[at], let from = owner[input.path] else { continue }
            for include in input.facts.includes {
                guard let target = included(include.name, from: input.path), let to = owner[target], to != from else { continue }
                guard let used = byNode[to] else {
                    // The header made from a resource table speaks for the table, so whoever includes it uses the table.
                    if let at = inputAt[target], roles[at] == .source(.resourceTable) { add(.uses, from, to, input.path, include.line, include.name) }
                    continue
                }
                // A stage system binds what it includes, and so does a header of the bench that declares a lab. What
                // the bench is written with only uses what it includes: it runs nothing by itself.
                let lab = kind == .benchLab && input.facts.declarations.contains { $0.bases.contains { $0.components(separatedBy: "::").last == AtlasPlaces.labBase } }
                let binds = byNode[from] == nil && (kind == .stageSystem || lab)
                add(binds ? .binds : .uses, from, to, input.path, include.line, include.name)
                if let user = byNode[from], user.attributes[Atlas.Attribute.variant] != nil, used.attributes[Atlas.Attribute.variant] == nil,
                    user.domain == used.domain
                {
                    add(.buildsOn, from, to, input.path, include.line, include.name)
                }
            }
        }
    }

    /// What the forms show: who emits, drains and sends, which component has which trait and answers
    /// which message, and which resource a component is built on.
    mutating func drawForms() {
        for (at, input) in inputs.enumerated() {
            guard isSource(at), let container = owner[input.path] else { continue }
            for declaration in input.facts.declarations {
                let name = qualifiedName(declaration, in: input.path)
                guard let node = nodeOf[name], let kind = kinds[name] else { continue }
                let inside = scope(input.path, declaration.namespace, AtlasAssembly.join(declaration.outer, declaration.name))
                for alias in declaration.aliases {
                    let lists: [(String, String)] = [("Receivers", "Components"), ("Traits", "TraitsList"), ("Handles", "Messages")]
                    guard let form = lists.first(where: { $0.0 == alias.name })?.1 else { continue }
                    for written in AtlasAssembly.arguments(of: form, in: alias.type) ?? [] {
                        guard let target = resolve(written, in: inside), let other = nodeOf[target] else { continue }
                        if alias.name == "Receivers", kind == .message, kinds[target] == .component {
                            add(.answers, other, node, input.path, alias.line, "Receivers")
                        } else if alias.name == "Traits", kind == .component, kinds[target] == .trait {
                            add(.hasTrait, node, other, input.path, alias.line)
                        } else if alias.name == "Handles", kind == .component, kinds[target] == .message {
                            add(.answers, node, other, input.path, alias.line, "Handles")
                        }
                    }
                }
                guard kind == .component else { continue }
                for receive in declaration.receives {
                    if let message = resolve(receive.type, in: inside), kinds[message] == .message, let other = nodeOf[message] {
                        add(.answers, node, other, input.path, receive.line, "receive")
                    }
                }
                for field in declaration.members {
                    if let data = resourceData(of: field.type, in: inside), let other = nodeOf[data], kinds[data] == .description {
                        add(.builtOn, node, other, input.path, field.line, field.type)
                    }
                }
            }
            for use in input.facts.uses {
                let inside = scope(input.path, use.namespace, use.outer)
                let typed = !use.form.hasSuffix("()")
                let detail = typed ? use.form + "<T>" : use.form
                var shown: [(role: AtlasForms.Role, name: String)] = []
                for (number, written) in use.arguments.enumerated() {
                    guard let role = AtlasForms.role(of: use.form, argument: number) else { continue }
                    if !typed, written.contains(".") {
                        for name in typesOfField(written, in: inside) { shown.append((role, name)) }
                    } else if let name = resolve(written, in: inside) {
                        shown.append((role, name))
                    }
                }
                for item in shown {
                    guard let node = nodeOf[item.name] else { continue }
                    switch item.role {
                    case .eventOut where kinds[item.name] == .event: add(.emits, container, node, input.path, use.line, detail)
                    case .eventIn where kinds[item.name] == .event: add(.drains, container, node, input.path, use.line, detail)
                    case .message where kinds[item.name] == .message:
                        // `registerHandler<Component, Message>` says which component answers; every other form sends.
                        if let component = shown.first(where: { $0.role == .component }), let answering = nodeOf[component.name], kinds[component.name] == .component {
                            add(.answers, answering, node, input.path, use.line, use.form)
                        } else if use.form != "Messages" {
                            add(.sends, container, node, input.path, use.line, detail)
                        }
                    default: break
                    }
                }
            }
            // A function that hands back an event, or fills one, emits it; one that takes it to read drains it.
            for mention in input.facts.mentions where mention.role != "V" {
                guard let name = resolve(mention.name, in: scope(input.path, mention.namespace, mention.outer)), kinds[name] == .event, let node = nodeOf[name]
                else { continue }
                switch mention.role {
                case "R": add(.emits, container, node, input.path, mention.line, "returns")
                case "O": add(.emits, container, node, input.path, mention.line, "fills")
                default: add(.drains, container, node, input.path, mention.line, "takes")
                }
            }
        }
    }

    /// A subsystem hooks the system the index names, and reaches the ports whose accessors it calls.
    mutating func drawHooks() {
        var accessors: [String: [String]] = [:]
        for hook in Set(subsystems.flatMap(\.hooks)).sorted() {
            for accessor in hookAccessors(hook) {
                if let port = nodeOf[accessor.port] { accessors[accessor.name, default: []].append(port) }
            }
        }
        let byStem = Dictionary(subsystems.map { ($0.stem, $0) }, uniquingKeysWith: { first, _ in first })
        for subsystem in subsystems {
            for hook in subsystem.hooks {
                guard let hooked = byStem[hook] else { continue }
                let named = inputAt[subsystem.header].flatMap { at in inputs[at].facts.hookLines.first { $0.name == hook } }
                let detail = named.map { $0.role.isEmpty ? hook : hook + ", " + $0.role } ?? hook
                add(.hooks, subsystem.nodeID, hooked.nodeID, subsystem.header, named?.line ?? 1, detail)
            }
        }
        for (at, input) in inputs.enumerated() where isSource(at) {
            guard let from = owner[input.path] else { continue }
            for chain in input.facts.chains {
                for port in accessors[chain.name] ?? [] { add(.reaches, from, port, input.path, chain.line, chain.role) }
            }
        }
    }

    /// A node for every config file, and an edge to it from its subsystem and from each config struct that loads it.
    mutating func drawConfig() {
        for (at, input) in inputs.enumerated() where roles[at] == .configFile {
            let members = input.facts.members.map { AtlasMember(name: $0.name, type: $0.type, defaultValue: $0.value, line: $0.line) }
            nodes.append(AtlasNode(
                id: Atlas.id(.configFile, input.path), kind: .configFile, name: (input.path as NSString).lastPathComponent, qualifiedName: input.path,
                summary: "", place: AtlasPlace(path: input.path, line: 1), members: members))
        }
        // The index says which file is a subsystem's own, also when the struct that mirrors it is in another header.
        for subsystem in subsystems where inputAt[subsystem.config] != nil {
            add(.mirrors, subsystem.nodeID, Atlas.id(.configFile, subsystem.config), subsystem.config, 1, "the index")
        }
        // The struct's own call is the nearest place to look, so the engine's table of schemas only adds what no call shows.
        let roots = ["loadEngine": AtlasPlaces.engineConfig, "loadGame": AtlasPlaces.gameConfig, AtlasForms.schemaMacro: AtlasPlaces.engineConfig]
        var tied = Set<String>()
        for registered in [false, true] {
            for (at, input) in inputs.enumerated() where isSource(at) {
                for use in input.facts.uses where !use.text.isEmpty && (use.form == AtlasForms.schemaMacro) == registered {
                    guard let root = roots[use.form], let written = use.arguments.first,
                        let name = resolve(written, in: scope(input.path, use.namespace, use.outer)), kinds[name] == .config, let node = nodeOf[name]
                    else { continue }
                    // "AI/Senses/HearingSense" is mirrored by AI/Senses/hearing_sense_config.json.
                    let folder = (use.text as NSString).deletingLastPathComponent
                    let file = root + "/" + (folder.isEmpty ? "" : folder + "/") + SystemsCatalog.snake((use.text as NSString).lastPathComponent) + AtlasPlaces.configSuffix
                    guard inputAt[file] != nil, tied.insert(node + ">" + file).inserted else { continue }
                    let detail = registered ? "registered as \"\(use.text)\"" : "\(use.form)<T>(\"\(use.text)\")"
                    add(.mirrors, node, Atlas.id(.configFile, file), input.path, use.line, detail)
                }
            }
        }
    }

    /// A node for every catalogue of presets and for every folder of preset folders, with the config files they override.
    mutating func drawPresets() {
        let known = inputAt
        func configFile(_ module: String) -> String? {
            let path = AtlasPlaces.engineConfig + "/" + module
            return known[path] != nil ? Atlas.id(.configFile, path) : nil
        }
        /// A preset folder: the group it is in, and the config modules it overrides with the file that shows each.
        var presetGroup: [String: String] = [:]
        var presetModules: [String: [String: String]] = [:]
        var groupPresets: [String: [AtlasMember]] = [:]
        for (at, input) in inputs.enumerated() {
            if roles[at] == .presetCatalog {
                let id = Atlas.id(.presets, input.path)
                var attributes = [Atlas.Attribute.presets: String(input.facts.members.count), Atlas.Attribute.catalog: "true"]
                if let domain = input.facts.mentions.first(where: { $0.role == "domain" })?.name { attributes[Atlas.Attribute.domain] = domain }
                let presets = input.facts.members.map { AtlasMember(name: $0.name, type: $0.type, comment: $0.comment, line: $0.line) }
                let name = input.facts.title.isEmpty ? String((input.path as NSString).lastPathComponent.dropLast(AtlasPlaces.catalogSuffix.count)) : input.facts.title
                nodes.append(AtlasNode(
                    id: id, kind: .presets, name: name, qualifiedName: input.path, summary: "", place: AtlasPlace(path: input.path, line: 1),
                    members: presets, attributes: attributes))
                for module in input.facts.mentions where module.role == "module" {
                    if let file = configFile(module.name) { add(.targets, id, file, input.path, module.line, "\(module.weight) presets") }
                }
            } else if roles[at] == .presetManifest {
                // A preset is a folder with a manifest; the folder that holds such folders is the group.
                let preset = (input.path as NSString).deletingLastPathComponent
                let group = (preset as NSString).deletingLastPathComponent
                presetGroup[preset] = group
                let name = input.facts.title.isEmpty ? (preset as NSString).lastPathComponent : input.facts.title
                groupPresets[group, default: []].append(AtlasMember(name: name, comment: input.facts.summary, line: 1))
                for module in input.facts.mentions where module.role == "module" { presetModules[preset, default: [:]][module.name] = input.path }
            }
        }
        // A config file inside a preset's folder overrides the config file at the same path.
        for (at, input) in inputs.enumerated() where roles[at] == .presetOverlay {
            var folder = (input.path as NSString).deletingLastPathComponent
            while folder.count > AtlasPlaces.presets.count, presetGroup[folder] == nil { folder = (folder as NSString).deletingLastPathComponent }
            guard presetGroup[folder] != nil else { continue }
            presetModules[folder, default: [:]][AtlasPages.module(String(input.path.dropFirst(folder.count + 1)))] = input.path
        }
        var groupModules: [String: [String: (count: Int, path: String)]] = [:]
        for preset in presetModules.keys.sorted() {
            guard let group = presetGroup[preset], let modules = presetModules[preset] else { continue }
            for (module, path) in modules {
                if groupModules[group]?[module] == nil { groupModules[group, default: [:]][module] = (0, path) }
                groupModules[group]?[module]?.count += 1
            }
        }
        for group in groupPresets.keys.sorted() {
            let presets = groupPresets[group] ?? []
            let id = Atlas.id(.presets, group)
            nodes.append(AtlasNode(
                id: id, kind: .presets, name: String(group.dropFirst(AtlasPlaces.presets.count + 1)), qualifiedName: group, summary: "",
                place: AtlasPlace(path: group, line: 1), members: presets.sorted { $0.name < $1.name },
                attributes: [Atlas.Attribute.presets: String(presets.count)]))
            for module in (groupModules[group] ?? [:]).keys.sorted() {
                if let file = configFile(module), let found = groupModules[group]?[module] { add(.targets, id, file, found.path, 1, "\(found.count) presets") }
            }
        }
    }

    /// A node for every guide, and an edge to each subsystem whose header or main type it names. A main
    /// type is a class one subsystem alone declares at namespace level, or a type named after the header.
    /// A class called by one plain word ("Result", "Pool") could be anybody's, so only its header's own name
    /// is taken from one word, and only when the header declares a type by that name.
    mutating func drawGuides() {
        var byFile: [String: String] = [:]
        var byFileName: [String: [String]] = [:]
        var byName: [String: Set<String>] = [:]
        for subsystem in subsystems {
            if AtlasReader.words(subsystem.stem).count > 1 { byName[subsystem.stem, default: []].insert(subsystem.nodeID) }
            for path in [subsystem.header, subsystem.shared] where !path.isEmpty {
                byFile[path] = subsystem.nodeID
                byFileName[(path as NSString).lastPathComponent, default: []].append(subsystem.nodeID)
                guard let at = inputAt[path] else { continue }
                for declaration in inputs[at].facts.declarations where declaration.outer.isEmpty && declaration.isPublic {
                    let isItsOwn = declaration.name.hasPrefix(subsystem.stem)
                    let isSpecific = declaration.keyword == "class" && AtlasReader.words(declaration.name).count > 1
                    if isItsOwn || isSpecific { byName[declaration.name, default: []].insert(subsystem.nodeID) }
                }
            }
        }
        for (at, input) in inputs.enumerated() where roles[at] == .guide {
            let id = Atlas.id(.guide, input.path)
            let headings = input.facts.members
            nodes.append(AtlasNode(
                id: id, kind: .guide, name: input.facts.title, qualifiedName: input.path, summary: "", place: AtlasPlace(path: input.path, line: 1),
                members: headings.map { AtlasMember(name: $0.name, type: $0.type, line: $0.line) },
                attributes: [Atlas.Attribute.group: GuideCatalog.group(of: input.path)]))
            // The best place a guide names each subsystem: a heading that does, or else the first line that does.
            var best: [String: (line: Int, inHeading: Bool)] = [:]
            for mention in input.facts.mentions {
                var named: [String] = []
                switch mention.role {
                case "link": named = byFile[mention.name].map { [$0] } ?? []
                case "file":
                    let owners = Set(byFileName[(mention.name as NSString).lastPathComponent] ?? [])
                    named = owners.count <= 1 ? Array(owners) : byFile.filter { $0.key.hasSuffix("/" + mention.name) }.map(\.value)
                default:
                    if let owners = byName[mention.name], owners.count == 1 { named = Array(owners) }
                }
                for subsystem in named {
                    let inHeading = mention.role == "heading"
                    if let known = best[subsystem], known.inHeading || (!inHeading && known.line <= mention.line) { continue }
                    best[subsystem] = (mention.line, inHeading)
                }
            }
            for subsystem in best.keys.sorted() {
                guard let found = best[subsystem] else { continue }
                let heading = headings.last { $0.line <= found.line }?.name ?? ""
                add(.describes, id, subsystem, input.path, found.line, heading)
            }
        }
    }

    /// A node for every test the index lists, and an edge to each subsystem the index lists it for.
    mutating func drawTests() {
        var made = Set<String>()
        for subsystem in subsystems {
            for test in subsystem.tests {
                let path = AtlasPlaces.tests + "/" + test
                let id = Atlas.id(.test, path)
                let facts = inputAt[path].map { inputs[$0].facts }
                if made.insert(id).inserted {
                    nodes.append(AtlasNode(
                        id: id, kind: .test, name: AtlasAssembly.stem(test), qualifiedName: path, summary: AtlasReader.firstSentence(facts?.summary ?? ""),
                        place: AtlasPlace(path: path, line: 1)))
                }
                // Where the test includes one of the subsystem's files; a test the index ties by its name has no such line.
                let own = [subsystem.header, subsystem.shared].filter { !$0.isEmpty }.map { String($0.dropFirst(AtlasPlaces.includeRoot.count + 1)) }
                let include = facts?.includes.first { own.contains($0.name) }
                add(.covers, id, subsystem.nodeID, path, include?.line ?? 1, include?.name ?? (AtlasAssembly.stem(test) == subsystem.stem + "Test" ? "named after it" : ""))
            }
        }
    }
}
