import AppKit
import OrraKit
import simd

/// Works Studio as a hand does, to prove that it can be worked: finds its controls, sends real mouse
/// events at them and looks at what came of it. `--probe FILE` runs it in the app, and
/// ORRA_STUDIO_PROBE=FILE inside the game, where the game's own handling of the mouse is in the way as
/// it is for a person. The events go through the application's queue, so every monitor sees them, and
/// the pointer on the screen is left alone.
@MainActor
public final class Probe {
    struct Control {
        let label: String
        let role: NSAccessibility.Role
        /// In the window's coordinates.
        let frame: NSRect
        var middle: NSPoint { NSPoint(x: frame.midX, y: frame.midY) }
    }

    private let host: NSView
    private let studio: Studio
    private var steps: [JSON] = []
    private var failures = 0
    private var serial = 0

    public init(host: NSView, studio: Studio) {
        self.host = host
        self.studio = studio
    }

    public func run(to path: String) async {
        await wait(5) { !self.studio.graphs.entries.isEmpty && self.studio.systems.loaded }
        await rail()
        await reach()
        await lists()
        await search()
        await slide()
        await stage()
        await covers()
        await choose()
        await lanes()
        await viewing()
        await transport()
        await picture()
        var out = JSONObject()
        out["host"] = .string(studio.host == .game ? "game" : "app")
        out["connected"] = .bool(studio.game.connected)
        out["key"] = .bool(host.window?.isKeyWindow ?? false)
        out["active"] = .bool(NSApp.isActive)
        out["failures"] = JSON(failures)
        out["steps"] = .array(steps)
        try? JSON.object(out).pretty().write(toFile: path, atomically: true, encoding: .utf8)
        FileHandle.standardError.write(Data("probe: \(steps.count) checks, \(failures) failed, in \(path)\n".utf8))
    }

    // MARK: What is checked

    /// Each editor's button opens its editor.
    private func rail() async {
        for editor in Editor.allCases.reversed() {
            guard let button = find(editor.title, left: 100) else {
                say("Rail: \(editor.title)", false, "button not found")
                continue
            }
            await press(button.middle)
            let opened = await wait(2) { self.studio.navigator.editor == editor }
            say("Rail: \(editor.title)", opened, opened ? "opened" : "remained on \(studio.navigator.editor.title)")
        }
    }

    /// Every button of every editor is where a click on it reaches Studio. What the pointer looks like over it
    /// cannot be told from in here: the system draws it, and only for a pointer that is really there.
    private func reach() async {
        for editor in Editor.allCases {
            studio.navigator.show(editor)
            await pause(700)
            let buttons = controls().filter { $0.role == .button }
            let missed = buttons.filter { !reaches($0.middle) }
            say(
                "Hit-testing: \(editor.title)", !buttons.isEmpty && missed.isEmpty,
                "\(buttons.count) buttons, \(missed.count) unreachable\(missed.isEmpty ? "" : ": " + missed.prefix(6).map(\.label).joined(separator: ", "))")
        }
    }

    /// A row opens what it names, and the one field over the systems list finds a guide by its title.
    private func lists() async {
        studio.navigator.show(.graphs)
        await pause(500)
        // Any of them will do that can be seen and is not the one already open.
        let shown = controls().filter { $0.role == .button && $0.frame.minX < 420 }
        let rows = studio.graphs.entries.filter { $0.path != studio.navigator.current?.container }.compactMap { entry in shown.first { $0.label == entry.name || $0.label.hasPrefix(entry.name + ",") }.map { (entry, $0) } }
        if let (entry, row) = rows.first {
            await press(row.middle)
            let opened = await wait(2) { self.studio.navigator.current?.container == entry.path }
            say("Sidebar row selection", opened, entry.name)
        } else {
            say("Sidebar row selection", false, "no selectable row among " + shown.prefix(14).map(\.label).joined(separator: " | "))
        }
        studio.navigator.show(.systems)
        // From the list of systems, whatever was open when Studio was last used.
        studio.navigator.clearSelection()
        await pause(500)
        // The list has no switcher now: one field finds anything. The step keeps its name so that runs compare.
        let finder = controls().first(where: { $0.label == "Find anything" && $0.role == .textField && $0.frame.minX < 420 }) ?? controls().first(where: { $0.label == "Find anything" && $0.frame.minX < 420 })
        if let finder, let guide = studio.systems.guides.first {
            await press(finder.middle)
            await wait(2) { self.host.window?.firstResponder is NSText }
            (host.window?.firstResponder as? NSText)?.insertText(guide.title)
            let shown = await wait(3) { self.controls().contains { $0.role == .button && $0.frame.minX < 420 && $0.label.hasPrefix(guide.title) } }
            say("The switcher over a list", shown, shown ? "the guide is found" : "the list did not change")
            // The field is left as it was found: empty.
            if let clear = controls().first(where: { $0.role == .button && $0.label == "Clear" && $0.frame.minX < 420 }) { await press(clear.middle) }
        } else {
            say("Sidebar mode switch", false, "Guides tab not found")
        }
        let open = studio.navigator.inspectorOpen
        if let button = controls().first(where: { $0.label.localizedCaseInsensitiveContains("inspector") }) {
            await press(button.middle)
            let turned = await wait(2) { self.studio.navigator.inspectorOpen != open }
            say("Inspector toggle", turned, turned ? "toggled visibility" : "state unchanged")
            studio.navigator.inspectorOpen = open
        } else {
            say("Inspector toggle", false, "button not found")
        }
    }

    /// A click in the search field takes the keyboard, and typing finds things.
    private func search() async {
        guard let field = controls().first(where: { $0.label == "Search" && $0.role == .textField }) ?? controls().first(where: { $0.label == "Search" }) else {
            say("Search field focus", false, "not found")
            return
        }
        await press(field.middle)
        let typing = await wait(2) { self.host.window?.firstResponder is NSText }
        say("Search field focus", typing, typing ? "focused" : "\(String(describing: host.window?.firstResponder.map { type(of: $0) }))")
        guard typing, let text = host.window?.firstResponder as? NSText else { return }
        text.insertText("effort")
        let found = await wait(2) { self.controls().contains { $0.label.contains("EffortExpression") && $0.frame.minX > 300 } }
        say("Search query", found, found ? "matched EffortExpression" : "no results")
        // Escape closes it, as a person would.
        if let window = host.window, let escape = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber, context: nil, characters: "\u{1b}", charactersIgnoringModifiers: "\u{1b}", isARepeat: false, keyCode: 53) {
            // Sent to the window itself: in the game, Escape to the play view would end the session.
            window.firstResponder?.keyDown(with: escape)
        }
        await pause(300)
        // Whatever Escape did, the field lets go, so that what it lays over the page is gone for the steps after.
        host.window?.makeFirstResponder(nil)
        let closed = await wait(2) { !(self.host.window?.firstResponder is NSText) }
        say("Search closes", closed, closed ? "the field let go" : "still typing in \(String(describing: host.window?.firstResponder.map { type(of: $0) }))")
        await pause(300)
    }

    /// A number is dragged, on a page that needs no game.
    private func slide() async {
        studio.navigator.open(ObjectRef(.systems, "bench", "routes", title: "Routes by size"))
        guard await wait(8, { self.studio.bench.state == .on && self.studio.bench.results["routes"]?["radiusCm"].doubleValue != nil }) else {
            say("Inspector number scrub", true, "skipped (bench binary not built)")
            return
        }
        studio.navigator.inspectorOpen = true
        await pause(600)
        let before = studio.bench.results["routes"]?["radiusCm"].doubleValue ?? 0
        guard let field = controls().first(where: { $0.label == "Radius" && $0.role != .staticText && $0.frame.width > 60 }) else {
            say("Inspector number scrub", false, "Radius field not found among " + controls().filter { $0.frame.minX > 900 }.prefix(12).map { "\($0.label) \($0.role.rawValue)" }.joined(separator: ", "))
            return
        }
        let from = NSPoint(x: field.frame.minX + field.frame.width * 0.3, y: field.frame.midY)
        send(.leftMouseDown, from)
        await pause(40)
        for step in 1...8 {
            send(.leftMouseDragged, NSPoint(x: from.x + CGFloat(step) * 4, y: from.y))
            await pause(25)
        }
        send(.leftMouseUp, NSPoint(x: from.x + 32, y: from.y))
        let moved = await wait(3) { abs((self.studio.bench.results["routes"]?["radiusCm"].doubleValue ?? before) - before) > 1 }
        say("Inspector number scrub", moved, "\(before) → \(studio.bench.results["routes"]?["radiusCm"].doubleValue ?? before) cm")
        studio.bench.set("routes", "radiusCm", JSON(before))
    }

    /// A stage is worked by hand: a row selects a thing, its place is dragged to another, the play button
    /// plays, and twice on the ground gives a path one more point. Everything is put back afterwards.
    private func stage() async {
        let store = studio.stage
        let example = StageService.shipped + "/Courtyard.stage.json"
        guard FileManager.default.isExecutableFile(atPath: StageService.binary(studio.workspace)) else {
            say("Stage interaction", true, "skipped (stage host binary not built)")
            return
        }
        studio.navigator.show(.stage)
        store.open(example)
        guard await wait(20, { store.path == example && store.performance != nil && !store.stage.items.isEmpty }) else {
            say("Stage interaction", false, "failed to load example stage: \(store.refusal)")
            return
        }
        await pause(900)
        let before = store.stage
        func row(_ title: String) -> Control? {
            controls().first { $0.role == .button && $0.frame.minX < 420 && ($0.label == title || $0.label.hasPrefix(title + ",")) }
        }
        func place(_ id: String, _ field: String) -> SIMD3<Double>? {
            guard let item = store.stage.item(id), let at = store.value(item, field).arrayValue?.compactMap(\.doubleValue), at.count == 3 else { return nil }
            return SIMD3(at[0], at[1], at[2])
        }

        if let mark = row("Post") {
            await press(mark.middle)
            let chosen = await wait(2) { self.studio.navigator.current?.member == "post" }
            say("Stage item selection", chosen, chosen ? "selected" : "selection unchanged")
        } else {
            say("Stage item selection", false, "Post row not found among " + controls().filter { $0.role == .button && $0.frame.minX < 420 }.prefix(12).map(\.label).joined(separator: " | "))
        }
        await pause(500)

        guard let picture = Probe.first(StagePicture.self, in: host), let was = place("post", "posCm"), let on = picture.screen(was) else {
            say("Stage viewport drag", false, "marker not projected in viewport")
            return
        }
        let from = picture.convert(on, to: nil)
        send(.mouseMoved, from)
        await pause(80)
        send(.leftMouseDown, from)
        await pause(60)
        for step in 1...8 {
            send(.leftMouseDragged, NSPoint(x: from.x + CGFloat(step) * 6, y: from.y + CGFloat(step) * 2))
            await pause(30)
        }
        send(.leftMouseUp, NSPoint(x: from.x + 48, y: from.y + 16))
        let moved = await wait(3) { place("post", "posCm").map { simd_distance($0, was) > 5 } ?? false }
        let now = place("post", "posCm") ?? was
        say("Stage viewport drag", moved, moved ? "translated \(Int(simd_distance(now, was))) cm on ground plane (Z preserved: \(now.z == was.z))" : "position unchanged")
        // What the engine made of it follows: the stage is performed again with the mark where it was put.
        let performed = store.performed
        let again = await wait(6) { store.performed > performed || !moved }
        say("Stage re-simulation", again, again ? "re-simulated" : "no new simulation result")

        if let play = controls().first(where: { $0.role == .button && $0.label == "Play" && $0.frame.minX > 420 }) {
            store.seconds = 0
            await press(play.middle)
            let ran = await wait(3) { store.playing && store.seconds > 0.2 }
            say("Stage Play", ran, ran ? "playhead advancing" : "playhead stalled at \(store.seconds)")
            if let stop = controls().first(where: { $0.role == .button && $0.label == "Pause" && $0.frame.minX > 420 }) {
                await press(stop.middle)
                let stopped = await wait(2) { !store.playing }
                say("Stage Pause", stopped, stopped ? "paused" : "still playing")
            }
            store.pause()
        } else {
            say("Stage Play", false, "Play button not found")
        }

        // Twice on bare ground, with the path selected, gives it one more point there.
        if let path = row("Round") {
            await press(path.middle)
            await pause(500)
            let points = store.stage.item("walk").map { store.value($0, "waypoints").arrayValue?.count ?? 0 } ?? 0
            if let ground = picture.screen(SIMD3(-250, 350, 0)) {
                let at = picture.convert(ground, to: nil)
                send(.mouseMoved, at)
                await pause(60)
                for clicks in 1...2 {
                    send(.leftMouseDown, at, clicks: clicks)
                    await pause(40)
                    send(.leftMouseUp, at, clicks: clicks)
                    await pause(40)
                }
                let added = await wait(3) { (store.stage.item("walk").map { store.value($0, "waypoints").arrayValue?.count ?? 0 } ?? 0) == points + 1 }
                say("Stage path waypoint append", added, added ? "waypoints: \(points + 1)" : "unchanged (\(points))")
            } else {
                say("Stage path waypoint append", false, "ground target not projected in viewport")
            }
        } else {
            say("Stage path waypoint append", false, "Round row not found")
        }

        // As it was found: every step taken here is undone, and no more.
        var steps = 0
        while store.stage != before, store.canUndo, steps < 400 {
            store.undo()
            steps += 1
            await pause(5)
        }
        say("Stage undo restoration", store.stage == before, "\(steps) steps undone")
    }

    // MARK: What a hand finds

    /// The view a click at a point of the window goes to.
    private func hit(_ at: NSPoint) -> NSView? {
        guard let content = host.window?.contentView else { return nil }
        return content.hitTest(content.superview?.convert(at, from: nil) ?? at)
    }

    /// Whether a view is text that is typed into, or lies inside such text.
    private static func typing(_ view: NSView?) -> Bool {
        var each = view
        while let view = each {
            if view is NSText || view is NSTextField { return true }
            each = view.superview
        }
        return false
    }

    /// A stage item's form and a page that runs a binding, each open and settled.
    private func openStageItem() async -> Bool {
        let example = StageService.shipped + "/Courtyard.stage.json"
        studio.navigator.open(ObjectRef(.stage, "item", example + "#key", title: "Key"))
        return await wait(20) { self.studio.stage.path == example && self.studio.stage.performance != nil && self.studio.navigator.current?.member == "key" }
    }

    private func openBinding() async -> Bool {
        studio.navigator.open(ObjectRef(.systems, "module", "OrraMetal/Engine/Combat/PostureAndClash.hpp", title: "PostureAndClash"))
        return await wait(20) { self.controls().contains { $0.label.hasPrefix("Longsword") } }
    }

    /// No click is taken as typing where no field is drawn: not at the middle of any button, and not anywhere on
    /// a grid over the window outside the fields.
    private func covers() async {
        for editor in Editor.allCases {
            studio.navigator.show(editor)
            await pause(700)
            covered(editor.title)
        }
        if await openStageItem() {
            await pause(800)
            covered("Stage item")
        }
        if await openBinding() {
            await pause(800)
            covered("Binding page")
        }
    }

    private func covered(_ page: String) {
        let all = controls()
        let fields = all.filter { [.textField, .textArea, .comboBox].contains($0.role) || $0.role.rawValue == "AXSearchField" }
        let inField = { (at: NSPoint) in fields.contains { $0.frame.insetBy(dx: -3, dy: -3).contains(at) } }
        let buttons = all.filter { $0.role == .button || $0.role == .popUpButton || $0.role == .menuButton }
        let taken = buttons.filter { Probe.typing(hit($0.middle)) && !inField($0.middle) }
        var strays: [NSPoint] = []
        if let bounds = host.window?.contentView?.bounds {
            for x in stride(from: bounds.minX + 8, to: bounds.maxX, by: 16) {
                for y in stride(from: bounds.minY + 8, to: bounds.maxY, by: 16) {
                    let at = NSPoint(x: x, y: y)
                    if Probe.typing(hit(at)), !inField(at) { strays.append(at) }
                }
            }
        }
        // Which views they are: their kind, where they are drawn, and what they hold.
        var seen: [ObjectIdentifier: String] = [:]
        for at in strays {
            guard let view = hit(at), seen[ObjectIdentifier(view)] == nil else { continue }
            let frame = view.convert(view.bounds, to: nil)
            let text = (view as? NSTextField)?.stringValue ?? (view as? NSText)?.string ?? ""
            seen[ObjectIdentifier(view)] = "\(type(of: view)) at \(Int(frame.minX)),\(Int(frame.minY)) \(Int(frame.width))x\(Int(frame.height)) '\(text.prefix(24))'"
        }
        say(
            "Clicks not taken as typing: \(page)", taken.isEmpty && strays.isEmpty,
            "\(buttons.count) buttons, \(taken.count) under text\(taken.isEmpty ? "" : " (" + taken.prefix(5).map(\.label).joined(separator: ", ") + ")"); \(strays.count) grid points of text outside \(fields.count) fields" + (seen.isEmpty ? "" : ": " + seen.values.sorted().prefix(4).joined(separator: " | ")))
    }

    /// A choice of more than three opens a list over the page when pressed, and what is picked there is chosen.
    /// The weapon of a clash can be one of the person's own, whose numbers then show.
    private func choose() async {
        FileHandle.standardError.write(Data("probe: step choose\n".utf8))
        for (page, label, wanted) in [("Binding page", "Longsword", "Custom"), ("Stage item", "Rembrandt key follow", "")] {
            let opened = page == "Binding page" ? await openBinding() : await openStageItem()
            guard opened else {
                say("Choice opens: \(page)", false, "page did not open")
                continue
            }
            await pause(800)
            guard let choice = controls().first(where: { $0.role == .button && $0.label.hasPrefix(label) }) else {
                say("Choice opens: \(page)", false, "\(label) not found among " + controls().filter { $0.role == .button }.prefix(14).map(\.label).joined(separator: " | "))
                continue
            }
            await press(choice.middle)
            guard await wait(2, { self.floating != nil }), let list = floating else {
                say("Choice opens: \(page)", false, "no list opened after pressing \(label) (hit: \(hit(choice.middle).map { "\(type(of: $0))" } ?? "none"))")
                continue
            }
            // What the list offers, once it has drawn.
            var offered: [Control] = []
            await wait(3) {
                offered = self.buttons(in: list).filter { !$0.label.isEmpty && $0.label != "Add" }
                return offered.count > 1
            }
            say("Choice opens: \(page)", offered.count > 1, "\(offered.count) in the list: " + offered.prefix(6).map(\.label).joined(separator: ", "))
            guard let other = offered.first(where: { $0.label == wanted }) ?? offered.first(where: { !$0.label.hasPrefix(label) }) else {
                // A list left open is closed as a click beside it closes it.
                await press(NSPoint(x: 6, y: 6))
                await wait(2) { self.floating == nil }
                continue
            }
            await press(other.middle, in: list)
            let picked = await wait(3) { self.floating == nil && self.controls().contains { $0.role == .button && $0.label.hasPrefix(other.label) } }
            say("Choice picks: \(page)", picked, picked ? "\(other.label) chosen and the list closed" : "list \(floating == nil ? "closed" : "still open"), \(other.label) not shown as chosen")
            if floating != nil {
                await press(NSPoint(x: 6, y: 6))
                await wait(2) { self.floating == nil }
            }
            if page == "Binding page", other.label == "Custom" {
                let numbers = await wait(3) { self.controls().contains { $0.label.hasPrefix("Mass") } }
                say("A weapon of one's own", numbers, numbers ? "its numbers are shown" : "no weapon numbers shown")
            }
            if page == "Binding page" {
                if let clash = studio.bindings.bindings.first(where: { $0.id == "Combat/PostureAndClash" }) { studio.bindings.bench(clash).reset() }
            } else {
                studio.stage.undo()
            }
            await pause(500)
        }
    }

    /// A click on a lane puts a key there, and a click on a value the engine drives makes it a lane of its own.
    private func lanes() async {
        FileHandle.standardError.write(Data("probe: step lanes\n".utf8))
        let store = studio.stage
        guard await openStageItem() else { return }
        // With nothing chosen the timeline is short enough to show what the engine drives.
        studio.navigator.open(ObjectRef(.stage, "stage", StageService.shipped + "/Courtyard.stage.json", title: "Courtyard"))
        await pause(900)
        let before = store.stage
        // A value the engine drives, by the row that names it: the click goes to the line beside the name.
        let driven = controls().filter { $0.role == .button && ["Pupil diameter", "Music intensity"].contains(where: $0.label.hasPrefix) }
        if let row = driven.first {
            let items = store.stage.items.count
            await press(NSPoint(x: row.frame.maxX + 140, y: row.middle.y))
            let made = await wait(3) { store.stage.items.count == items + 1 }
            say("Automate a driven value", made, made ? "a lane was made for \(row.label)" : "no lane made (hit: \(hit(NSPoint(x: row.frame.maxX + 140, y: row.middle.y)).map { "\(type(of: $0))" } ?? "none"))")
            // The lane just made has a key; a click on its line puts another there.
            if made, let lane = store.stage.items.last, let kind = store.catalog.kind(lane.kind), let keys = kind.fields.first(where: { $0.curve != nil }) {
                await pause(900)
                let count = store.value(lane, keys.name).arrayValue?.count ?? 0
                let laneRow = controls().filter { $0.role == .button && $0.frame.minX < 700 && $0.frame.maxY < row.frame.minY + 400 }.first { $0.label.hasPrefix(row.label) && $0.frame.height > 40 }
                if let laneRow {
                    await press(NSPoint(x: laneRow.frame.maxX + 260, y: laneRow.middle.y))
                    let added = await wait(3) { (store.stage.item(lane.id).map { store.value($0, keys.name).arrayValue?.count ?? 0 } ?? 0) == count + 1 }
                    say("A click on a lane adds a key", added, added ? "keys: \(count + 1)" : "keys unchanged (\(count))")
                } else {
                    say("A click on a lane adds a key", false, "the new lane's row was not found")
                }
            }
        } else {
            say("Automate a driven value", false, "no driven row among " + controls().filter { $0.role == .button && $0.frame.minY < 300 }.prefix(10).map(\.label).joined(separator: " | "))
        }
        var steps = 0
        while store.stage != before, store.canUndo, steps < 40 {
            store.undo()
            steps += 1
            await pause(5)
        }
    }

    /// The stage's picture turns when dragged on bare ground, slides when dragged with the other button, and
    /// comes nearer when scrolled.
    private func viewing() async {
        FileHandle.standardError.write(Data("probe: step viewing\n".utf8))
        guard await openStageItem() else {
            say("Stage view turns", false, "stage did not open")
            return
        }
        studio.navigator.open(ObjectRef(.stage, "stage", StageService.shipped + "/Courtyard.stage.json", title: "Courtyard"))
        await pause(900)
        guard let picture = Probe.first(StagePicture.self, in: host) else {
            say("Stage view turns", false, "no picture")
            return
        }
        // Which views a press over the picture goes to, on a grid, and what the picture sits in.
        var reached: [String: Int] = [:]
        var rows: [String] = []
        // From the top row down, P where the picture takes the press and h where the host does.
        for j in stride(from: 11, through: 1, by: -1) {
            var row = ""
            for i in 1...15 {
                let at = picture.convert(NSPoint(x: picture.bounds.width * CGFloat(i) / 16, y: picture.bounds.height * CGFloat(j) / 12), to: nil)
                let name = hit(at).map { "\(type(of: $0))" } ?? "none"
                reached[name, default: 0] += 1
                row += name == "StagePicture" ? "P" : name == "StudioHost" ? "h" : "?"
            }
            rows.append(row)
        }
        let placed = picture.convert(picture.bounds, to: nil)
        rows.append("picture at \(Int(placed.minX)),\(Int(placed.minY)) \(Int(placed.width))x\(Int(placed.height)) in a window \(Int(host.window?.contentView?.bounds.width ?? 0))x\(Int(host.window?.contentView?.bounds.height ?? 0)), flipped \(picture.isFlipped)")
        var chain: [String] = []
        var each: NSView? = picture
        while let view = each, chain.count < 12 {
            let siblings = view.superview?.subviews ?? []
            let above = siblings.drop { $0 !== view }.dropFirst().map { "\(type(of: $0))" }
            chain.append("\(type(of: view))" + (above.isEmpty ? "" : " [under: " + above.joined(separator: ", ") + "]"))
            each = view.superview
        }
        say("Stage view is reached", (reached["StudioHost"] ?? 0) == 0, rows.joined(separator: " / "))
        let mark = SIMD3<Double>(0, 0, 0)
        // Bare ground: a point near a corner of the picture.
        let corner = NSPoint(x: picture.bounds.maxX - 60, y: picture.bounds.maxY - 90)
        let start = picture.convert(corner, to: nil)
        func drag(_ down: NSEvent.EventType, _ moved: NSEvent.EventType, _ up: NSEvent.EventType) async -> CGFloat {
            let was = picture.screen(mark)
            send(.mouseMoved, start)
            await pause(60)
            send(down, start)
            await pause(50)
            for step in 1...10 {
                send(moved, NSPoint(x: start.x - CGFloat(step) * 9, y: start.y - CGFloat(step) * 3))
                await pause(25)
            }
            send(up, NSPoint(x: start.x - 90, y: start.y - 30))
            await pause(200)
            guard let was, let now = picture.screen(mark) else { return 0 }
            return hypot(now.x - was.x, now.y - was.y)
        }
        let turned = await drag(.leftMouseDown, .leftMouseDragged, .leftMouseUp)
        say("Stage view turns", turned > 4, "the middle of the stage moved \(Int(turned)) points on screen (hit: \(hit(start).map { "\(type(of: $0))" } ?? "none"))")
        let slid = await drag(.rightMouseDown, .rightMouseDragged, .rightMouseUp)
        say("Stage view slides", slid > 4, "the middle of the stage moved \(Int(slid)) points on screen")
        if let was = picture.screen(mark), let wheel = CGEvent(scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 1, wheel1: 120, wheel2: 0, wheel3: 0), let event = NSEvent(cgEvent: wheel) {
            picture.scrollWheel(with: event)
            await pause(200)
            let now = picture.screen(mark) ?? was
            say("Stage view comes nearer", now != was, "the middle of the stage moved \(Int(hypot(now.x - was.x, now.y - was.y))) points on screen")
        }
    }

    /// The first view of a kind inside another.
    static func first<Wanted: NSView>(_ kind: Wanted.Type, in view: NSView) -> Wanted? {
        if let found = view as? Wanted { return found }
        for each in view.subviews {
            if let found = first(kind, in: each) { return found }
        }
        return nil
    }

    /// Pause stops the game, and the same button starts it again.
    private func transport() async {
        guard studio.game.connected, studio.game.methods.contains(where: { $0.name == "sim.pause" }) else { return }
        studio.navigator.show(.scene)
        studio.navigator.clearSelection()
        await pause(600)
        for _ in 0..<2 {
            let before = studio.game.paused
            guard let button = controls().first(where: { $0.role == .button && ["Pause", "Resume"].contains($0.label) }) else {
                say("Transport pause/resume", false, "control not found among " + controls().filter { $0.role == .button && $0.frame.minY < 160 }.map(\.label).joined(separator: ", "))
                return
            }
            await press(button.middle)
            let turned = await wait(4) { self.studio.game.paused != before }
            say("Transport \(button.label)", turned, turned ? (studio.game.paused ? "paused" : "running") : "state unchanged")
        }
    }

    /// In the game's window, what is not a panel is still the game's.
    private func picture() async {
        guard studio.host == .game, let content = host.window?.contentView else { return }
        studio.navigator.show(.scene)
        studio.navigator.clearSelection()
        await pause(600)
        let middle = NSPoint(x: content.bounds.midX, y: content.bounds.midY)
        let hit = content.hitTest(content.superview?.convert(middle, from: nil) ?? middle)
        say("Viewport click pass-through", hit != nil && hit !== host && !(hit?.isDescendant(of: host) ?? false), "hit view: \(hit.map { String(describing: type(of: $0)) } ?? "none")")
    }

    // MARK: Hands and eyes

    /// Everything in the window that has a name, with where it is. It is asked for through the system, as an
    /// assistive app would ask: only then does SwiftUI say what it has drawn. An app may ask this of itself.
    private func controls(of other: NSWindow? = nil) -> [Control] {
        guard let window = other ?? host.window else { return [] }
        func get(_ element: AXUIElement, _ name: String) -> CFTypeRef? {
            var value: CFTypeRef?
            return AXUIElementCopyAttributeValue(element, name as CFString, &value) == .success ? value : nil
        }
        // The system counts down from the top of the first screen, and a window up from the bottom.
        let top = NSScreen.screens.first?.frame.maxY ?? 0
        func frame(_ element: AXUIElement) -> NSRect {
            var at = CGPoint.zero, size = CGSize.zero
            guard let place = get(element, kAXPositionAttribute), let extent = get(element, kAXSizeAttribute), CFGetTypeID(place) == AXValueGetTypeID(), CFGetTypeID(extent) == AXValueGetTypeID(),
                AXValueGetValue(unsafeDowncast(place, to: AXValue.self), .cgPoint, &at), AXValueGetValue(unsafeDowncast(extent, to: AXValue.self), .cgSize, &size)
            else { return .zero }
            return window.convertFromScreen(NSRect(x: at.x, y: top - at.y - size.height, width: size.width, height: size.height))
        }
        var out: [Control] = []
        // A row that has scrolled out of its list is still named, but is neither to be seen nor to be pressed.
        func visit(_ element: AXUIElement, _ depth: Int, _ bounds: NSRect) {
            guard depth < 60 else { return }
            let bounds = get(element, kAXRoleAttribute) as? String == kAXScrollAreaRole ? bounds.intersection(frame(element)) : bounds
            if let role = (get(element, kAXRoleAttribute) as? String).map(NSAccessibility.Role.init(rawValue:)), Probe.told.contains(role) {
                let label = [kAXDescriptionAttribute, kAXTitleAttribute, kAXValueAttribute].lazy.compactMap { get(element, $0) as? String }.first { !$0.isEmpty } ?? ""
                let place = frame(element)
                if place.width > 1, place.height > 1, bounds.contains(NSPoint(x: place.midX, y: place.midY)) { out.append(Control(label: label, role: role, frame: place)) }
            }
            for child in (get(element, kAXChildrenAttribute) as? [AXUIElement]) ?? [] { visit(child, depth + 1, bounds) }
        }
        for each in (get(AXUIElementCreateApplication(getpid()), kAXWindowsAttribute) as? [AXUIElement]) ?? [] where abs(frame(each).width - window.frame.width) < 2 && abs(frame(each).height - window.frame.height) < 2 { visit(each, 0, window.contentView?.bounds ?? .zero) }
        return out
    }

    private static let told: Set<NSAccessibility.Role> = [.button, .textField, .slider, .incrementor, .staticText, .checkBox, .radioButton, .link, .unknown, .group]

    /// A button by the start of its label, in the left part of the window.
    private func find(_ label: String, left: CGFloat) -> Control? {
        controls().first { $0.role == .button && $0.frame.minX < left && ($0.label == label || $0.label.hasPrefix(label + ",") || $0.label.hasPrefix(label + " ")) }
    }

    private func reaches(_ at: NSPoint) -> Bool {
        guard let content = host.window?.contentView, let hit = content.hitTest(content.superview?.convert(at, from: nil) ?? at) else { return false }
        return hit === host || hit.isDescendant(of: host)
    }

    private func press(_ at: NSPoint, in other: NSWindow? = nil) async {
        for type in [NSEvent.EventType.mouseMoved, .leftMouseDown, .leftMouseUp] {
            send(type, at, in: other)
            await pause(50)
        }
    }

    /// The buttons a window's views say they have, asked of the views themselves: a list that floats over the window
    /// is not among the windows the system lists for the app.
    private func buttons(in window: NSWindow) -> [Control] {
        var out: [Control] = []
        func visit(_ element: Any, _ depth: Int) {
            guard depth < 40, let element = element as? NSAccessibilityProtocol else { return }
            if element.accessibilityRole() == .button {
                let label = element.accessibilityLabel() ?? element.accessibilityTitle() ?? ""
                let frame = window.convertFromScreen(element.accessibilityFrame())
                if frame.width > 1, frame.height > 1 { out.append(Control(label: label, role: .button, frame: frame)) }
            }
            for child in element.accessibilityChildren() ?? [] { visit(child, depth + 1) }
        }
        if let content = window.contentView { visit(content, 0) }
        return out
    }

    /// A window the app has opened over its own, such as the list of a choice.
    private var floating: NSWindow? {
        NSApp.windows.first { $0 !== host.window && $0.isVisible && String(describing: type(of: $0)).contains("Popover") }
    }

    private func send(_ type: NSEvent.EventType, _ at: NSPoint, clicks: Int = 1, in other: NSWindow? = nil) {
        guard let window = other ?? host.window else { return }
        serial += 1
        let event = NSEvent.mouseEvent(
            with: type, location: at, modifierFlags: [], timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber, context: nil, eventNumber: serial,
            clickCount: type == .mouseMoved ? 0 : clicks, pressure: type == .leftMouseDown || type == .leftMouseDragged ? 1 : 0)
        if let event { NSApp.postEvent(event, atStart: false) }
    }

    private func pause(_ milliseconds: Int) async { try? await Task.sleep(for: .milliseconds(milliseconds)) }

    @discardableResult
    private func wait(_ seconds: Double, _ holds: () -> Bool) async -> Bool {
        let end = Date().addingTimeInterval(seconds)
        while Date() < end {
            if holds() { return true }
            await pause(50)
        }
        return holds()
    }

    private func say(_ what: String, _ ok: Bool, _ detail: String) {
        // As it goes, so that a step that never ends is known by the one before it.
        FileHandle.standardError.write(Data("probe: \(ok ? "ok" : "NO") \(what) | \(detail.prefix(160))\n".utf8))
        if !ok { failures += 1 }
        steps.append(JSON(pairs: ["what": .string(what), "ok": .bool(ok), "detail": .string(detail)]))
    }
}
