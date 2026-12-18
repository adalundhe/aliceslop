import AppKit
import Observation
import OrraKit
import SwiftUI
import simd

/// What a person is doing in the picture.
enum WorldTool: Hashable {
    /// The game has the mouse, and Studio only draws the layers that are switched on.
    case play
    /// Pointing says what is there, and a click selects it. A thing that can be put elsewhere is dragged there.
    case select
    /// As select, and dragging a thing does to it what the method of this name does: pushes it, or puts it elsewhere.
    case act(String)
}

/// What is selected in the picture: something a ray met, a thing of a list, or both.
struct WorldSelection: Equatable {
    /// What a ray met there, when it was pointed at and not picked by its marker.
    var hit: WorldHit?
    /// The thing of a list it is, and that list, once that is known.
    var thing: String?
    var list: String?
    /// The place in the world that was pointed at, in centimetres.
    var point: SIMD3<Double>
    /// Where the thing was when it was found in its list. The place pointed at is a place on the thing, and goes
    /// along with it as it moves from there.
    var from: SIMD3<Double>?
}

/// A push while it is being dragged out.
struct WorldPull: Equatable {
    let action: WorldAction
    /// What was taken hold of, and where.
    let held: WorldFound
    /// Where the pointer is, as a pixel of the picture.
    let to: SIMD2<Double>
    /// What would be sent if it were let go now, and how long that is. Nil until the pointer has left the place
    /// that was taken hold of.
    let vector: SIMD3<Double>?
    let length: Double
}

/// A thing on its way to another place, while it is being dragged there. The thing itself stays where it is until it
/// is let go of.
struct WorldMove: Equatable {
    let action: WorldAction
    /// What was taken hold of, and where.
    let held: WorldFound
    /// Where the thing stands, in world centimetres.
    let from: SIMD3<Double>
    /// Where it would go if it were let go now. Nil when nothing that is under the pointer could hold it.
    let to: SIMD3<Double>?
    /// Whether it is being raised or lowered, and not carried along.
    let upright: Bool
}

/// Where a thing was before it was put somewhere else, for one step back.
struct WorldBack: Equatable {
    let action: WorldAction
    let thing: WorldThing
    let place: SIMD3<Double>
}

/// Why nothing can be placed in the picture: in a word for the strip, and in a sentence for its tooltip.
struct WorldBlind: Equatable {
    let word: String
    let why: String
}

/// What a probe said about the selected place.
enum WorldProbed: Equatable {
    case told(JSON)
    case failed(String)
}

/// When something that changes fast may be sent to the game: one call at a time, and no closer together than
/// `least` seconds. The game answers every call between two of its frames, so calls that pile up cost it frames.
struct WorldPace: Equatable {
    let least: TimeInterval
    private(set) var flying = false
    private(set) var last: Date?

    /// How long until the next may go, once nothing is in flight.
    func wait(at time: Date) -> TimeInterval {
        last.map { max(least - time.timeIntervalSince($0), 0) } ?? 0
    }

    func allows(at time: Date) -> Bool { !flying && wait(at: time) <= 0 }

    mutating func sent(at time: Date) {
        flying = true
        last = time
    }

    mutating func answered() { flying = false }

    /// Lets the next go as soon as the one in flight is back, for a last value that must not be kept waiting.
    mutating func hurry() { last = nil }
}

/// Everything the tools in the picture know: the camera the last frame was drawn with, what the game publishes
/// that they can work with, what is switched on, what is under the pointer and what is selected.
///
/// Nothing here is waited for. Every question to the game is asked once and answered later, and while an answer
/// is outstanding the same question is not asked again. Nothing is asked at all unless a tool is in hand or a
/// layer is on: `watch` runs only for as long as the picture's overlay is on screen and has something to show.
@MainActor
@Observable
final class WorldModel {
    /// How a call reaches the game. The model is given the game's own; a test gives one it answers by hand.
    typealias Ask = (_ method: String, _ params: JSON, _ answer: @escaping (Result<JSON, RemoteError>) -> Void) -> Void
    /// How something is done a little later. A test gives one it runs when it chooses.
    typealias Later = (_ seconds: TimeInterval, _ run: @escaping @MainActor () -> Void) -> Void

    /// The most things of one list that are asked for and marked.
    static let mostMarkers = 300
    /// How far the pointer may travel between press and release, in points, and still have only clicked.
    static let still = 3.0
    /// How far the picture may slide under a resting pointer, in points, before what was found there is forgotten.
    static let drift = 6.0
    /// How many times in a row the game may fail to say what its camera is before the last one is let go of. It
    /// is asked ten times a second, and answers that it is busy when it has too much to do in one frame.
    static let patience = 3
    /// How long what a ray met may be taken for what is there still, in seconds, when something is clicked on.
    /// People and bodies move, and after this the game is asked again.
    static let fresh = 0.25
    /// The Escape key, as the keyboard numbers it.
    private static let escapeKey: UInt16 = 53

    let game: StudioModel
    /// The ground that is laid over the picture, when one is.
    let ground: WorldGround
    @ObservationIgnored private let ask: Ask
    @ObservationIgnored private let now: () -> Date
    @ObservationIgnored private let later: Later?

    // MARK: What a person has chosen

    private(set) var tool = WorldTool.play
    /// The lists that are drawn, by id.
    private(set) var layers: Set<String> = []
    private(set) var selection: WorldSelection?

    // MARK: What was found by its shape

    private(set) var lists: [WorldList] = []
    private(set) var actions: [WorldAction] = []
    private(set) var probes: [MethodInfo] = []
    private(set) var picker: MethodInfo?
    /// Whether the game's methods are still being asked, one by one, what they list.
    private(set) var looking = false

    // MARK: What the game says now

    /// The camera the last frame was drawn with, whether or not the picture can be worked in.
    private(set) var camera: WorldCamera?
    private(set) var blind: WorldBlind?
    /// The size of the whole picture in points, as the overlay measured it.
    private(set) var room = CGSize.zero
    /// The things of each list that is in use, by the list's id.
    private(set) var things: [String: [WorldThing]] = [:]
    /// How many things each list that was read had marked, and how many it has.
    private(set) var counts: [String: WorldCount] = [:]
    /// The lists whose answer says this session may not change their things.
    private(set) var closed: Set<String> = []
    /// What is under the pointer. Nil when nothing is, and when the pointer is elsewhere.
    private(set) var hover: WorldFound?
    private(set) var pull: WorldPull?
    private(set) var move: WorldMove?
    /// Where the selected thing was before it was last put somewhere else, until it has been put back.
    private(set) var back: WorldBack?
    /// What each probe said about the selected place, by the probe's name.
    private(set) var probed: [String: WorldProbed] = [:]
    /// What a person has set each dial to, until the list says the same. By thing and method.
    private(set) var dialed: [String: Double] = [:]
    /// The game's own words when it last refused to change the selected thing.
    private(set) var refusal: String?

    // MARK: Bookkeeping, which no view reads

    /// What the lists of one method turned out to hold.
    private struct Verdict {
        /// The members that hold things, in the order they were found.
        var found: [String] = []
        /// The members that hold a list of something else.
        var other: Set<String> = []
        /// Whether a list was empty, or the method did not answer, so that it is worth asking again.
        var open = false
        var failures = 0
    }

    /// One dial of one thing while it is being turned.
    private struct Turn {
        var pace = WorldPace(least: 1.0 / 15)
        /// The newest value not yet sent, and what it is sent to.
        var wanted: (value: Double, action: WorldAction, target: JSON)?
        /// Whether a later look at it is already arranged.
        var timed = false
        /// When the game last took a value, counted together with the questions put to lists.
        var settled: Int?
    }

    /// The last place a ray was cast through, and what it met.
    private struct Seen {
        let pixel: SIMD2<Double>
        let camera: WorldCamera
        let found: WorldFound
        let time: Date
    }

    /// The mouse button while it is down in the picture.
    private struct Press {
        /// Tells this press from the one before, whose answer may still be on its way.
        let id: Int
        /// Where it went down, and where the pointer is now.
        let start: SIMD2<Double>
        var now: SIMD2<Double>
        /// What was under the pointer when it went down, once that is known.
        var found: WorldFound?
        /// How far the pointer is from where it went down, in points.
        var strayed = 0.0
        /// Whether the button has come up.
        var over = false
        /// While a thing is raised or lowered: the place it is moved up and down from, and how high over it the
        /// pointer was when that began.
        var lift: (from: SIMD3<Double>, shown: Double)?
        /// Where a thing that is carried along would go, and the pixel that was looked through to find out.
        var spot: (pixel: SIMD2<Double>, place: SIMD3<Double>?)?
    }

    /// What a ray is cast to find out.
    private enum Purpose: Equatable {
        /// What is under the pointer.
        case look
        /// What the press of this number is on.
        case press(Int)
        /// Where the thing held by the press of this number would go.
        case carry(Int)
    }

    @ObservationIgnored private var published: [MethodInfo] = []
    @ObservationIgnored private var methods: [MethodInfo] = []
    @ObservationIgnored private var candidates: [MethodInfo] = []
    @ObservationIgnored private var verdicts: [String: Verdict] = [:]
    @ObservationIgnored private var asking = false
    @ObservationIgnored private var sweeps = 0
    @ObservationIgnored private var watchers = 0
    @ObservationIgnored private var beats = 0
    @ObservationIgnored private var lens: WorldBlind?
    @ObservationIgnored private var lensFlying = false
    @ObservationIgnored private var lensMisses = 0
    @ObservationIgnored private var listsFlying: Set<String> = []
    @ObservationIgnored private var probesFlying: Set<String> = []
    /// The lists being read once to find which thing of a list is selected, and those of them not yet answered.
    @ObservationIgnored private var resolving: Set<String> = []
    @ObservationIgnored private var awaited: Set<String> = []
    /// Counts questions and answers, to tell which came first.
    @ObservationIgnored private var serial = 0
    /// Changes with every selection, so that an answer about the one before is known for what it is.
    @ObservationIgnored private var chosen = 0
    @ObservationIgnored private var pickPace = WorldPace(least: 0.125)
    @ObservationIgnored private var pickTimed = false
    @ObservationIgnored private var wantedLook: SIMD2<Double>?
    @ObservationIgnored private var wantedPress: SIMD2<Double>?
    @ObservationIgnored private var wantedSpot: SIMD2<Double>?
    /// The place the camera looks at, round which the ground is asked for.
    @ObservationIgnored private var target: SIMD3<Double>?
    /// The pixel a ray is being cast through now, to say what is under the pointer.
    @ObservationIgnored private var casting: SIMD2<Double>?
    @ObservationIgnored private var seen: Seen?
    @ObservationIgnored private var pointer: SIMD2<Double>?
    /// Where in the picture what is under the pointer was when it was found there.
    @ObservationIgnored private var hoverSpot: SIMD2<Double>?
    @ObservationIgnored private var pressing: Press?
    @ObservationIgnored private var presses = 0
    @ObservationIgnored private var turns: [String: Turn] = [:]
    @ObservationIgnored private var escape: Any?

    init(game: StudioModel, ask: Ask? = nil, now: @escaping () -> Date = { Date() }, later: Later? = nil) {
        let reach: Ask = ask ?? { [game] method, params, answer in game.request(method, params, completion: answer) }
        self.game = game
        self.ask = reach
        self.now = now
        self.later = later
        ground = WorldGround(ask: reach, now: now)
    }

    /// Sets a property only when that changes it, since setting one is news to whatever shows it.
    private func take<Value: Equatable>(_ property: ReferenceWritableKeyPath<WorldModel, Value>, _ value: Value) {
        if self[keyPath: property] != value { self[keyPath: property] = value }
    }

    private func wake(after seconds: TimeInterval, _ run: @escaping @MainActor () -> Void) {
        if let later {
            later(seconds, run)
        } else {
            Task { @MainActor in
                try? await Task.sleep(for: .seconds(seconds))
                run()
            }
        }
    }

    // MARK: Tools and layers

    /// Whether anything is shown or done in the picture. Only then is the game asked anything.
    var busy: Bool { tool != .play || !layers.isEmpty || ground.shown != nil }

    /// The camera, when the picture can be worked in.
    var sighted: WorldCamera? { blind == nil ? camera : nil }

    /// What can be done to a thing by dragging it in the picture: one tool each.
    var tools: [WorldAction] {
        actions.filter { action in
            switch action.kind {
            case .push: return action.reach != nil
            case .place: return true
            case .dial, .form: return false
            }
        }
    }

    /// What dragging does with the tool in hand. With Select it puts things elsewhere, where the game lets them be.
    private var handling: [WorldAction] {
        switch tool {
        case .play: return []
        case .select: return actions.filter { $0.kind == .place }
        case .act(let name): return tools.filter { $0.id == name }
        }
    }

    /// Takes a tool in hand. Play gives the mouse back to the game and lets go of everything.
    func use(_ next: WorldTool) {
        guard next != tool else { return }
        tool = next
        letGo()
        show(nil, through: nil)
        if next == .play {
            // What was last set on a dial is sent before the tools are put down, and not left waiting its turn.
            for key in Array(turns.keys) {
                turns[key]?.pace.hurry()
                send(key)
            }
            select(.nothing)
        } else {
            readThings()
        }
        guardEscape()
    }

    /// Forgets the press that is down and whatever a ray was still to be cast for.
    private func letGo() {
        pressing = nil
        wantedLook = nil
        wantedPress = nil
        wantedSpot = nil
        take(\.pull, nil)
        take(\.move, nil)
    }

    /// Switches a layer on or off.
    func toggle(_ list: WorldList) {
        if layers.contains(list.id) { layers.remove(list.id) } else { layers.insert(list.id) }
        readThings()
    }

    /// Takes the size of the whole picture in points, from the overlay that lies on it.
    func measured(_ size: CGSize) {
        guard size != room else { return }
        room = size
        judgeSight()
    }

    /// While a tool is in hand, Escape puts it down. The keyboard is the game's while the scene shows, and the
    /// game ends its session on Escape, so the key is taken before the game sees it and only then.
    private func guardEscape() {
        if tool == .play {
            if let escape { NSEvent.removeMonitor(escape) }
            escape = nil
        } else if escape == nil {
            escape = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] event in
                let plain = event.modifierFlags.intersection([.command, .control, .option]).isEmpty
                // A field that is being typed in has the key for itself: there it means "leave this as it was".
                guard let self, event.keyCode == WorldModel.escapeKey, plain, self.tool != .play, !(event.window?.firstResponder is NSText) else { return event }
                // Once this key has been dealt with: putting the tool down stops the listening that is still at work here.
                Task { @MainActor in self.use(.play) }
                return nil
            }
        }
    }

    // MARK: Keeping current

    /// Keeps what the tools show up to date for as long as it is awaited: the camera ten times a second, the
    /// lists in use twice a second, the probes every two seconds. The overlay awaits it while it is on screen
    /// with something to show, and stops it by going away.
    func watch() async {
        begin()
        defer { end() }
        while !Task.isCancelled {
            beat()
            try? await Task.sleep(for: .milliseconds(100))
        }
    }

    /// Says that somebody is keeping the model current from now on, which is when it may go on asking the game
    /// what it lists. `watch` says so for itself.
    func begin() {
        watchers += 1
        beats = 0
    }

    /// Lets go of everything that was live once nobody is looking, so that none of it is shown as it was when
    /// somebody looks again.
    func end() {
        watchers -= 1
        guard watchers == 0 else { return }
        lensMisses = 0
        target = nil
        see(nil, nil)
        take(\.things, [:])
        ground.rest()
    }

    /// One tenth of a second of keeping current. Each part asks only when its last answer is back.
    func beat() {
        beats += 1
        if beats % 5 == 1 { adopt() }
        readCamera()
        if beats % 5 == 1 { readThings() }
        if beats % 20 == 1 { readProbes() }
        if beats % 50 == 0 { askAgain() }
        discover()
        // Ground that was read before the picture was lost is not shown again when there is one.
        if sighted == nil { ground.rest() } else { ground.beat(round: target) }
        forgetWhatSlidAway()
        sendPick()
    }

    // MARK: Finding what the game publishes

    /// Takes in the game's catalogue when it has changed. What a schema alone decides is worked out again; what
    /// was learnt by asking is kept for every method that is still there.
    private func adopt() {
        guard game.methods != published else { return }
        published = game.methods
        // The systems Studio shows are every owner of methods but the connection's own plumbing.
        let shown = Set(game.owners.map(\.name))
        methods = published.filter { shown.contains(WorldShapes.owner(of: $0.name)) }
        candidates = methods.filter(WorldShapes.mayList)
        verdicts = verdicts.filter { name, _ in candidates.contains { $0.name == name } }
        take(\.picker, WorldShapes.picker(in: methods))
        take(\.probes, WorldShapes.probes(in: methods))
        ground.adopt(methods)
        rebuild()
    }

    /// Puts together the lists and what acts on them from what is known so far.
    private func rebuild() {
        let found = candidates.flatMap { method in (verdicts[method.name]?.found ?? []).map { WorldList(method: method, key: $0) } }
        // One that is found later goes after those already shown, so that no button moves and no colour changes.
        let kept = lists.compactMap { known in found.first { $0.id == known.id } }
        take(\.lists, kept + found.filter { fresh in !kept.contains { $0.id == fresh.id } })
        take(\.actions, WorldShapes.actions(in: methods, on: found))
        take(\.looking, candidates.contains { verdicts[$0.name] == nil })
        // What was chosen from a list that is no longer published goes with it.
        take(\.layers, layers.intersection(found.map(\.id)))
        if case .act = tool, handling.isEmpty { use(.select) }
    }

    /// Asks the next method that has not been asked what it lists. One at a time: each answer asks the next.
    private func discover() {
        guard watchers > 0, !asking, let next = candidates.first(where: { verdicts[$0.name] == nil }) else { return }
        put(next)
    }

    /// Asks again one of the methods whose list was empty the last time, in turn. Every five seconds at most:
    /// a list fills when the player walks to where its things are, and nothing but asking shows it.
    private func askAgain() {
        let open = candidates.filter { verdicts[$0.name]?.open == true }
        guard watchers > 0, !asking, !open.isEmpty else { return }
        sweeps += 1
        put(open[sweeps % open.count])
    }

    private func put(_ method: MethodInfo) {
        asking = true
        ask(method.name, .object(JSONObject())) { [weak self] result in
            guard let self else { return }
            self.asking = false
            self.judge(method, result)
            self.discover()
        }
    }

    private func judge(_ method: MethodInfo, _ result: Result<JSON, RemoteError>) {
        var verdict = verdicts[method.name] ?? Verdict()
        switch result {
        case .failure:
            // It may only be unable to answer yet. Three refusals and it is left alone.
            verdict.failures += 1
            verdict.open = verdict.failures < 3
        case .success(let answer):
            verdict.open = false
            for entry in WorldShapes.lists(in: answer) {
                let known = verdict.found.contains(entry.key)
                switch entry.told {
                case .things:
                    if !known { verdict.found.append(entry.key) }
                    verdict.other.remove(entry.key)
                case .other:
                    if !known { verdict.other.insert(entry.key) }
                case .nothing:
                    if !known, !verdict.other.contains(entry.key) { verdict.open = true }
                }
            }
        }
        verdicts[method.name] = verdict
        rebuild()
    }

    // MARK: The camera

    private func readCamera() {
        // Before the game has said what it publishes there is nothing to tell.
        guard !lensFlying, !published.isEmpty else { return }
        guard published.contains(where: { $0.name == WorldShapes.optics }) else {
            see(nil, WorldBlind(word: "No camera", why: "The game publishes no \(WorldShapes.optics), so nothing can be placed in its picture."))
            return
        }
        lensFlying = true
        ask(WorldShapes.optics, .object(JSONObject())) { [weak self] result in
            guard let self else { return }
            self.lensFlying = false
            guard self.watchers > 0 else { return }
            switch result {
            case .success(let optics):
                self.lensMisses = 0
                self.target = WorldShapes.place(optics["targetCm"])
                if let fresh = WorldCamera(optics: optics) {
                    self.see(fresh, nil)
                } else {
                    self.see(nil, WorldModel.reason(in: optics))
                }
            case .failure(let problem):
                self.lensMisses += 1
                if self.camera == nil || self.lensMisses >= WorldModel.patience { self.see(nil, WorldBlind(word: "No camera", why: problem.message)) }
            }
        }
    }

    /// Why an answer about the camera holds none that can be used.
    private static func reason(in optics: JSON) -> WorldBlind {
        guard let matrix = optics.objectValue?["clip"] else {
            return WorldBlind(word: "No camera", why: "This game does not send clip, the matrix its picture is drawn with: it was built before these tools. Build it again. A camera is not guessed from where the eye and its target are.")
        }
        if matrix.isNull { return WorldBlind(word: "No frame", why: "The game has not drawn a frame yet, so there is no picture to work in.") }
        return WorldBlind(word: "No camera", why: "\(WorldShapes.optics) sent a matrix, an origin or a picture size that cannot be used.")
    }

    private func see(_ fresh: WorldCamera?, _ reason: WorldBlind?) {
        take(\.camera, fresh)
        lens = reason
        judgeSight()
    }

    /// Decides whether the picture can be worked in. A place in the window is matched to a pixel by the ratio
    /// of the picture's size to the window's, which holds only while the two have one shape.
    private func judgeSight() {
        var reason = lens
        if reason == nil, let camera {
            if room.width <= 0 || room.height <= 0 {
                reason = WorldBlind(word: "No picture", why: "Studio has not measured the view it is drawn in, so a place in it cannot be matched to the picture.")
            } else if !camera.fills(room) {
                reason = WorldBlind(
                    word: "Shape differs",
                    why: "The picture is \(Property.trimmed(camera.width)) by \(Property.trimmed(camera.height)) pixels and its window \(Property.trimmed(Double(room.width))) by \(Property.trimmed(Double(room.height))) points. Their shapes differ, so a place in the window cannot be matched to the picture. Give the window the picture's shape.")
            }
        }
        take(\.blind, reason)
        if sighted == nil {
            letGo()
            seen = nil
            show(nil, through: nil)
        }
    }

    // MARK: Things

    /// The lists whose things are wanted now: those drawn, those whose things the tool in hand drags, the selected
    /// thing's own, and any being read to find which thing is selected.
    private var needed: [WorldList] {
        var wanted = layers.union(resolving)
        for action in handling { wanted.formUnion(action.lists) }
        if let list = selection?.list { wanted.insert(list) }
        return lists.filter { wanted.contains($0.id) }
    }

    /// Forgets the things of every list that is no longer wanted, so that nothing stale can be drawn or acted on.
    private func forgetUnneeded() {
        let wanted = Set(needed.map(\.id))
        for id in Array(things.keys) where !wanted.contains(id) { things[id] = nil }
    }

    private func readThings() {
        forgetUnneeded()
        for list in needed where !listsFlying.contains(list.id) {
            listsFlying.insert(list.id)
            serial += 1
            let asked = serial
            ask(list.method.name, list.question(most: WorldModel.mostMarkers)) { [weak self] result in
                guard let self else { return }
                self.listsFlying.remove(list.id)
                guard self.watchers > 0 else { return }
                let wanted = self.needed.contains { $0.id == list.id }
                switch result {
                case .success(let answer): if wanted { self.took(list, answer, asked) }
                case .failure: if self.things[list.id] != nil { self.things[list.id] = nil }
                }
                if self.awaited.remove(list.id) != nil, self.awaited.isEmpty { self.resolve() }
            }
        }
    }

    private func took(_ list: WorldList, _ answer: JSON, _ asked: Int) {
        let last = anchor
        let fresh = WorldShapes.things(of: list, in: answer, most: WorldModel.mostMarkers)
        if things[list.id] != fresh { things[list.id] = fresh }
        let count = WorldCount(marked: fresh.count, total: WorldShapes.total(answer))
        if counts[list.id] != count { counts[list.id] = count }
        let shut = WorldShapes.closed(answer)
        if shut != closed.contains(list.id) {
            if shut { closed.insert(list.id) } else { closed.remove(list.id) }
        }
        // What a person set stands until the list was asked after the game had taken it. Then the list knows.
        for (key, turn) in turns where key.hasPrefix(list.id + "/") && turn.wanted == nil && !turn.pace.flying && (turn.settled ?? .max) < asked { drop(key) }
        // A selected thing that its list no longer holds has gone, or is further off than the list reaches. A
        // place a ray met stays selected, where it last was. A thing chosen by its marker has nothing to show.
        if let current = selection, current.list == list.id, selectedThing == nil {
            if current.hit == nil { select(.nothing) } else { selection = WorldSelection(hit: current.hit, point: last ?? current.point) }
        }
        grip()
    }

    /// Reads once the lists in which what has just been selected may be known better than it is: those of its
    /// system that something acts on, or all of its system while it is known as no thing of a list.
    private func seek(in owner: String, beyond known: WorldThing?) {
        if let known, WorldShapes.acted(known.list, by: actions) { return }
        resolving = Set(lists.filter { $0.owner == owner && (known == nil || WorldShapes.acted($0.id, by: actions)) }.map(\.id))
        awaited = resolving
    }

    /// Says which thing of a list the selection is, once every list that may hold it has been read.
    private func resolve() {
        if var current = selection {
            var known = selectedThing
            if let hit = current.hit, let picker { known = WorldShapes.thing(for: hit, pickedBy: picker, in: lists, things: things, actions: actions) ?? known }
            if let thing = known.map({ WorldShapes.twin(of: $0, in: lists, things: things, actions: actions) }), thing.id != current.thing {
                current.point = anchor ?? current.point
                current.thing = thing.id
                current.list = thing.list
                current.from = thing.at
                selection = current
            }
        }
        resolving = []
        forgetUnneeded()
    }

    /// The marked thing nearest a pixel, when one is within reach of it.
    private func marker(near pixel: SIMD2<Double>, within reach: Double) -> WorldThing? {
        guard let camera = sighted else { return nil }
        var best: (thing: WorldThing, away: Double)?
        for list in lists where layers.contains(list.id) {
            for thing in things[list.id] ?? [] {
                guard let spot = camera.project(thing.at, margin: 0) else { continue }
                let away = simd_distance(spot.pixel, pixel)
                if away <= reach, away < (best?.away ?? .infinity) { best = (thing, away) }
            }
        }
        return best.map { WorldShapes.twin(of: $0.thing, in: lists, things: things, actions: actions) }
    }

    // MARK: Pointing

    /// Shows what is under the pointer, and remembers where in the picture it was when it was found.
    private func show(_ met: WorldFound?, through camera: WorldCamera?) {
        hoverSpot = met?.point.flatMap { place in camera?.project(place, margin: .infinity)?.pixel }
        take(\.hover, met)
    }

    /// Says where the pointer is in the picture, as a pixel, or that it has left. `reach` is how near a marker
    /// it must be to mean it, in pixels. The game is asked what is there only when the pointer has moved.
    func aim(at pixel: SIMD2<Double>?, reach: Double) {
        pointer = pixel
        guard let pixel, tool != .play, let camera = sighted else {
            wantedLook = nil
            show(nil, through: nil)
            return
        }
        guard pressing == nil else { return }
        if let thing = marker(near: pixel, within: reach) {
            wantedLook = nil
            seen = nil
            show(.thing(thing), through: camera)
            return
        }
        guard picker != nil else {
            // Away from the markers nothing can be found.
            show(nil, through: nil)
            return
        }
        // Where the game has said what is there, or is being asked, it is not asked again.
        let known = seen.map { holds($0, at: pixel, through: camera) } ?? false
        let asked = casting.map { simd_distance($0, pixel) < 0.5 } ?? false
        if known || asked {
            wantedLook = nil
            return
        }
        wantedLook = pixel
        sendPick()
    }

    /// Whether what a ray met through a pixel is still what is there: the pointer is where it was, and the
    /// picture has not moved under it.
    private func holds(_ seen: Seen, at pixel: SIMD2<Double>, through camera: WorldCamera) -> Bool {
        guard simd_distance(seen.pixel, pixel) < 0.5 else { return false }
        if seen.camera == camera { return true }
        guard let place = seen.found.point, let spot = camera.project(place, margin: .infinity) else { return false }
        return simd_distance(spot.pixel, pixel) < 1
    }

    /// The ray that is waiting to be cast: first for what a press is on, then for where a thing that is carried
    /// would go, and last for what is under the pointer. Only the newest of each waits.
    private var waiting: (pixel: SIMD2<Double>, purpose: Purpose)? {
        if let wantedPress, let pressing { return (wantedPress, .press(pressing.id)) }
        if let wantedSpot, let pressing { return (wantedSpot, .carry(pressing.id)) }
        return wantedLook.map { ($0, .look) }
    }

    private func forgetWanted(_ purpose: Purpose) {
        switch purpose {
        case .look: wantedLook = nil
        case .press: wantedPress = nil
        case .carry: wantedSpot = nil
        }
    }

    /// Casts the ray that is waiting, when one is and none is in flight. No more than eight a second.
    private func sendPick() {
        guard !pickPace.flying, let next = waiting else { return }
        guard let picker, let camera = sighted else {
            // With nothing to cast a ray, only markers can be found.
            forgetWanted(next.purpose)
            met(nil, at: next.pixel, through: sighted, for: next.purpose)
            return
        }
        let time = now()
        let wait = pickPace.wait(at: time)
        if wait > 0 {
            if !pickTimed {
                pickTimed = true
                wake(after: wait) { [weak self] in
                    self?.pickTimed = false
                    self?.sendPick()
                }
            }
            return
        }
        forgetWanted(next.purpose)
        guard let ray = camera.ray(through: next.pixel), let ends = WorldShapes.span(from: ray.origin, along: ray.direction, for: picker) else {
            met(nil, at: next.pixel, through: camera, for: next.purpose)
            return
        }
        pickPace.sent(at: time)
        casting = next.purpose == .look ? next.pixel : nil
        ask(picker.name, WorldShapes.question(for: picker, from: ends.from, to: ends.to)) { [weak self] result in
            guard let self else { return }
            self.pickPace.answered()
            self.casting = nil
            var hit: WorldHit?
            if case .success(let answer) = result { hit = WorldHit(answer) }
            self.met(hit, at: next.pixel, through: camera, for: next.purpose)
            self.sendPick()
        }
    }

    /// Takes what a ray through a pixel met, for whatever it was cast to find out.
    private func met(_ hit: WorldHit?, at pixel: SIMD2<Double>, through camera: WorldCamera?, for purpose: Purpose) {
        var found = WorldFound.nothing
        if let hit, let picker { found = .hit(hit, WorldShapes.thing(for: hit, pickedBy: picker, in: lists, things: things, actions: actions)) }
        let looked = camera.map { Seen(pixel: pixel, camera: $0, found: found, time: now()) }
        if let looked { seen = looked }
        switch purpose {
        case .press(let id):
            // A press that has been let go of and made again is another press.
            if pressing?.id == id { land(on: found, through: camera) }
        case .carry(let id):
            guard let press = pressing, press.id == id, let held = press.found, let camera else { return }
            // The pointer may have rested here while the answer was on its way, and then it need not be asked again.
            if wantedSpot == pixel { wantedSpot = nil }
            let place = spot(for: hit, at: pixel, of: held, in: press, through: camera)
            pressing?.spot = (pixel, place)
            grip()
            settle()
        case .look:
            // A press made at this very place while the answer was on its way is on what was met, and need not ask.
            if let looked, let view = sighted, let waiting = wantedPress, let down = pressing, down.found == nil, holds(looked, at: waiting, through: view) {
                wantedPress = nil
                land(on: found, through: camera)
                return
            }
            if pointer != nil, pressing == nil, tool != .play { show(found == .nothing ? nil : found, through: camera) }
        }
    }

    /// Says what the press that is down is on, which is also what is under the pointer there.
    private func land(on found: WorldFound, through camera: WorldCamera?) {
        pressing?.found = found
        show(found == .nothing ? nil : found, through: camera)
        grip()
        settle()
    }

    /// Forgets what is under the pointer once the picture has moved under it: the camera turns while the
    /// pointer rests, and what was found is then somewhere else. It is asked for again when the pointer moves.
    private func forgetWhatSlidAway() {
        guard let camera = sighted, let place = hover?.point, let was = hoverSpot, pressing == nil, room.width > 0 else { return }
        let slack = WorldModel.drift * camera.width / Double(room.width)
        if let spot = camera.project(place, margin: .infinity), simd_distance(spot.pixel, was) <= slack { return }
        seen = nil
        show(nil, through: nil)
    }

    // MARK: Pressing, clicking and dragging

    /// The mouse button went down at a pixel of the picture.
    func press(at pixel: SIMD2<Double>, reach: Double) {
        guard tool != .play, let camera = sighted else { return }
        letGo()
        presses += 1
        pressing = Press(id: presses, start: pixel, now: pixel)
        if let thing = marker(near: pixel, within: reach) {
            pressing?.found = .thing(thing)
        } else if let seen, holds(seen, at: pixel, through: camera), now().timeIntervalSince(seen.time) < WorldModel.fresh {
            // The game has only just said what is here.
            pressing?.found = seen.found
        } else {
            wantedPress = pixel
            sendPick()
        }
        grip()
    }

    /// The pointer moved with the button down, `strayed` points from where it went down. `upright` is whether a
    /// thing that is being put elsewhere is now raised or lowered, and not carried along.
    func drag(to pixel: SIMD2<Double>, strayed: Double, upright: Bool) {
        guard var press = pressing else { return }
        pointer = pixel
        // Once away from where it went down it is a drag, however near it comes to there again.
        press.strayed = max(press.strayed, strayed)
        press.now = pixel
        if !upright {
            press.lift = nil
        } else if press.lift == nil, let thing = press.found?.thing, let ray = sighted?.ray(through: pixel) {
            // It goes up and down from where it would stand now, beginning at the height it has.
            let from = move?.to ?? thing.at
            press.lift = WorldShapes.height(over: from, from: ray.origin, along: ray.direction).map { (from, $0) }
        }
        pressing = press
        grip()
    }

    /// The button came up, `strayed` points from where it went down. A press that hardly moved is a click, which
    /// selects what it is on, or nothing. One that moved does what the tool in hand does to the thing it is on.
    func release(at pixel: SIMD2<Double>, strayed: Double) {
        guard var press = pressing else { return }
        press.now = pixel
        press.strayed = max(press.strayed, strayed)
        press.over = true
        pressing = press
        settle()
    }

    /// Why a thing, or whatever belongs to an entity, may only be read. Nil when it may be changed.
    func lock(on thing: WorldThing?, entity: String?) -> String? {
        if thing?.owner == WorldShapes.playerKind { return WorldShapes.authored }
        if let reason = WorldShapes.lock(entity: entity ?? thing?.entity, among: game.entities) { return reason }
        guard let thing else { return nil }
        if closed.contains(thing.list) { return "The game says this session may not change these." }
        if thing.record["adjustable"].boolValue == false { return "The game says this one cannot be changed." }
        return nil
    }

    /// What dragging would do to what was found. Nil when the tool in hand does nothing to it, and when it may only
    /// be read.
    func handle(for met: WorldFound) -> WorldAction? {
        guard let thing = met.thing, let action = handling.first(where: { $0.lists.contains(thing.list) }), lock(on: thing, entity: met.entity) == nil else { return nil }
        return action
    }

    /// Works out what letting go now would do to the thing that is held.
    private func grip() {
        guard let press = pressing, let held = press.found, let thing = held.thing, let camera = sighted, let action = handle(for: held) else {
            take(\.pull, nil)
            take(\.move, nil)
            return
        }
        if let reach = action.reach, let place = held.point {
            let made = WorldShapes.pull(from: place, to: press.now, through: camera, reach: reach)
            take(\.pull, WorldPull(action: action, held: held, to: press.now, vector: made?.vector, length: made?.length ?? 0))
        } else if action.kind == .place, press.strayed >= WorldModel.still {
            let upright = press.lift != nil
            if !upright, press.spot?.pixel != press.now {
                wantedSpot = press.now
                sendPick()
            }
            // Until the first answer is back there is nothing to show.
            guard upright || pressing?.spot != nil else { return }
            let to = upright ? raised(press, through: camera) : pressing?.spot?.place
            take(\.move, WorldMove(action: action, held: held, from: thing.at, to: to.map { limited($0, by: action) }, upright: upright))
        }
    }

    /// Where a thing that is raised or lowered would go: over the place it was at when that began, as much higher
    /// as the pointer is.
    private func raised(_ press: Press, through camera: WorldCamera) -> SIMD3<Double>? {
        guard let lift = press.lift, let ray = camera.ray(through: press.now) else { return nil }
        return WorldShapes.height(over: lift.from, from: ray.origin, along: ray.direction).map { SIMD3(lift.from.x, lift.from.y, lift.from.z + $0 - lift.shown) }
    }

    /// Where a thing that is carried along would go, from what a ray through the pointer met: onto that. Where it
    /// met the thing itself, or the player, the thing is slid along the level it was taken hold of at, as far as
    /// the pointer has gone along it, and so it is all the way when the game has no method that casts a ray. Where
    /// a ray met nothing there is nothing to put it on.
    private func spot(for hit: WorldHit?, at pixel: SIMD2<Double>, of held: WorldFound, in press: Press, through camera: WorldCamera) -> SIMD3<Double>? {
        guard let thing = held.thing else { return nil }
        if let picker {
            guard let hit else { return nil }
            let passed = WorldShapes.isItself(hit, held, pickedBy: picker) || WorldShapes.lock(entity: hit.entity, among: game.entities) != nil
            if !passed { return WorldShapes.seat(thing, on: hit) }
        }
        // From where the press went down to where the pointer is, both seen on that level as the camera stands now.
        guard let height = held.point?.z, let first = camera.ray(through: press.start), let ray = camera.ray(through: pixel),
            let there = WorldShapes.level(height, from: first.origin, along: first.direction), let here = WorldShapes.level(height, from: ray.origin, along: ray.direction)
        else { return press.spot?.place }
        return thing.at + SIMD3(here.x - there.x, here.y - there.y, 0)
    }

    /// A place brought inside the limits a method gives for it, so that what is shown is what is sent.
    private func limited(_ place: SIMD3<Double>, by action: WorldAction) -> SIMD3<Double> {
        var kept = place
        for (axis, name) in WorldShapes.coordinates.enumerated() { kept[axis] = action.limited(place[axis], name) }
        return kept
    }

    /// Acts on a press once the button is up and everything it waits for is known: what it was on, and for a thing
    /// that was carried, what is under the pointer where it was let go.
    private func settle() {
        guard let press = pressing, press.over, let held = press.found else { return }
        grip()
        let clicked = press.strayed < WorldModel.still
        if !clicked, handle(for: held)?.kind == .place, press.lift == nil, pressing?.spot?.pixel != press.now { return }
        let pulled = pull, moved = move
        letGo()
        // After a click the pointer is still on what was pressed. After a drag it is somewhere else, and says
        // what is there when it next moves.
        show(clicked && held != .nothing ? held : nil, through: sighted)
        if clicked {
            select(held)
        } else if let thing = held.thing, let pulled, let vector = pulled.vector {
            select(held)
            push(pulled.action, thing, vector)
        } else if let thing = held.thing, let moved, let to = moved.to, simd_distance(to, moved.from) >= 1 {
            // Brought back to within a centimetre of where it was, it was not to be moved after all.
            select(held)
            put(moved.action, thing, at: to, from: things[thing.list]?.first { $0.id == thing.id }?.at ?? thing.at)
        }
    }

    /// Puts a thing somewhere. `from` is where it was, to be gone back to once the game has put it there. Nil for
    /// the step back itself, which is only one.
    private func put(_ action: WorldAction, _ thing: WorldThing, at place: SIMD3<Double>, from: SIMD3<Double>?) {
        var sent = JSONObject()
        sent["id"] = thing.target
        for (axis, name) in WorldShapes.coordinates.enumerated() { sent[name] = JSON(action.limited(place[axis], name)) }
        let token = chosen
        ask(action.method.name, .object(sent)) { [weak self] result in
            guard let self, self.chosen == token else { return }
            switch result {
            case .success:
                self.take(\.refusal, nil)
                self.take(\.back, from.map { WorldBack(action: action, thing: thing, place: $0) })
                self.readThings()
            case .failure(let problem):
                self.take(\.refusal, problem.message)
            }
        }
    }

    /// Puts the selected thing back to where it was before it was last put somewhere else.
    func stepBack() {
        guard let back, selectedThing?.id == back.thing.id, lock(on: back.thing, entity: selectedEntity) == nil else { return }
        put(back.action, back.thing, at: back.place, from: nil)
    }

    private func push(_ action: WorldAction, _ thing: WorldThing, _ vector: SIMD3<Double>) {
        var sent = JSONObject()
        sent["id"] = thing.target
        for (axis, name) in action.axes.enumerated() { sent[name] = JSON(action.limited(vector[axis], name)) }
        let token = chosen
        ask(action.method.name, .object(sent)) { [weak self] result in
            guard let self, self.chosen == token else { return }
            if case .failure(let problem) = result { self.take(\.refusal, problem.message) } else { self.take(\.refusal, nil) }
        }
    }

    private func select(_ met: WorldFound) {
        chosen += 1
        resolving = []
        awaited = []
        take(\.refusal, nil)
        take(\.back, nil)
        take(\.probed, [:])
        // What was set on a thing chosen before has been taken by now, and its list may no longer be read.
        for (key, turn) in turns where turn.wanted == nil && !turn.pace.flying { drop(key) }
        switch met {
        case .nothing:
            take(\.selection, nil)
        case .thing(let thing):
            take(\.selection, WorldSelection(thing: thing.id, list: thing.list, point: thing.at, from: thing.at))
            seek(in: thing.owner, beyond: thing)
        case .hit(let hit, let thing):
            take(\.selection, WorldSelection(hit: hit, thing: thing?.id, list: thing?.list, point: hit.point, from: thing?.at))
            // Its id is one of the system that cast the ray.
            if hit.key != nil, let picker { seek(in: WorldShapes.owner(of: picker.name), beyond: thing) }
        }
        readThings()
        readProbes()
    }

    // MARK: The selected thing

    /// The selected thing as its list has it now. Nil when what is selected is no thing of a list, and when the
    /// list no longer holds it.
    var selectedThing: WorldThing? {
        guard let list = selection?.list, let id = selection?.thing else { return nil }
        return things[list]?.first { $0.id == id }
    }

    /// The entity the selection says it belongs to.
    var selectedEntity: String? { selection?.hit?.entity ?? selectedThing?.entity }

    /// The selected place as it is now: the one that was pointed at, gone along with the thing it is on.
    var anchor: SIMD3<Double>? {
        guard let selection else { return nil }
        guard let from = selection.from, let thing = selectedThing else { return selection.point }
        return selection.point + (thing.at - from)
    }

    /// What to call something found, the word that says what it is, and what it is made of. Its name is its
    /// own where it has one, then its entity's, then its id, and failing all of those its kind. Its kind is
    /// what the game calls it, or the list it is in.
    func words(for met: WorldFound) -> (name: String, kind: String, material: String) {
        let thing = met.thing, hit = met.hit
        let entity = met.entity.flatMap { id in game.entities.first { $0.id == id } }
        let list = thing.flatMap { thing in lists.first { $0.id == thing.list } }
        let told = (thing?.record["kind"].stringValue ?? hit?.kind).flatMap { $0.isEmpty ? nil : Property.name($0).label }
        let kind = told ?? list?.title ?? ""
        let own = thing?.record["name"].stringValue.flatMap { $0.isEmpty ? nil : $0 }
        let name = own ?? hit?.name ?? entity?.name ?? thing?.key ?? kind
        return (name, kind, hit?.material ?? thing?.record["material"].stringValue ?? "")
    }

    /// The selection as something found, for its name and for what may be done to it.
    var selected: WorldFound? {
        guard let selection else { return nil }
        if let hit = selection.hit { return .hit(hit, selectedThing) }
        return selectedThing.map { .thing($0) }
    }

    /// What can be done to a thing, in the order the game publishes the methods.
    func actions(on thing: WorldThing) -> [WorldAction] { actions.filter { $0.lists.contains(thing.list) } }

    private static func dialKey(_ action: WorldAction, _ thing: WorldThing) -> String { thing.id + "/" + action.id }

    /// What a dial stands at: what a person has just set it to, or else what the thing's record says under the
    /// parameter's own name. Nil when the record says nothing, and then there is nothing to drag from.
    func value(of action: WorldAction, for thing: WorldThing) -> Double? {
        guard case .dial(let parameter) = action.kind else { return nil }
        return dialed[WorldModel.dialKey(action, thing)] ?? thing.record[parameter].doubleValue
    }

    /// Turns a dial. The value shows at once and is sent no more than fifteen times a second, one call at a
    /// time; the last value is always sent.
    func turn(_ action: WorldAction, of thing: WorldThing, to value: Double) {
        guard case .dial = action.kind, lock(on: thing, entity: selectedEntity) == nil else { return }
        let key = WorldModel.dialKey(action, thing)
        if dialed[key] != value { dialed[key] = value }
        var turn = turns[key] ?? Turn()
        turn.wanted = (value, action, thing.target)
        turn.settled = nil
        turns[key] = turn
        send(key)
    }

    private func send(_ key: String) {
        guard var turn = turns[key], let wanted = turn.wanted, !turn.pace.flying, case .dial(let parameter) = wanted.action.kind else { return }
        let time = now()
        let wait = turn.pace.wait(at: time)
        if wait > 0 {
            if !turn.timed {
                turn.timed = true
                turns[key] = turn
                wake(after: wait) { [weak self] in
                    self?.turns[key]?.timed = false
                    self?.send(key)
                }
            }
            return
        }
        turn.wanted = nil
        turn.pace.sent(at: time)
        turns[key] = turn
        let whole = wanted.action.rule(parameter)["type"].stringValue == "integer"
        let token = chosen
        ask(wanted.action.method.name, JSON(pairs: ["id": wanted.target, parameter: JSON(whole ? wanted.value.rounded() : wanted.value)])) { [weak self] result in
            guard let self else { return }
            self.turns[key]?.pace.answered()
            self.serial += 1
            self.turns[key]?.settled = self.serial
            let last = self.turns[key]?.wanted == nil
            switch result {
            case .success(let answer):
                // The game may have rounded it or held it back, and says what it stands at now.
                if last, self.dialed[key] != nil, let stands = answer[parameter].doubleValue, self.dialed[key] != stands { self.dialed[key] = stands }
                if self.chosen == token { self.take(\.refusal, nil) }
            case .failure(let problem):
                // The dial stands where the game has it, unless a newer value has still to be tried.
                if last { self.drop(key) }
                if self.chosen == token { self.take(\.refusal, problem.message) }
            }
            // Nobody looks any more at the dial of something that is not selected now.
            if last, self.selection?.thing.map({ key.hasPrefix($0 + "/") }) != true { self.drop(key) }
            self.send(key)
        }
    }

    /// Lets go of what a person set a dial to: from here on it shows what the list says.
    private func drop(_ key: String) {
        turns[key] = nil
        if dialed[key] != nil { dialed[key] = nil }
    }

    // MARK: Probes

    /// Asks each probe about the selected place. One call for each at a time.
    private func readProbes() {
        guard let place = anchor else { return }
        let token = chosen
        for probe in probes where !probesFlying.contains(probe.name) {
            probesFlying.insert(probe.name)
            ask(probe.name, WorldShapes.question(for: probe, at: place)) { [weak self] result in
                guard let self else { return }
                self.probesFlying.remove(probe.name)
                // An answer about what was selected before says nothing of what is selected now.
                guard self.chosen == token else {
                    self.readProbes()
                    return
                }
                let said: WorldProbed
                switch result {
                case .success(let answer): said = .told(answer)
                case .failure(let problem): said = .failed(problem.message)
                }
                if self.probed[probe.name] != said { self.probed[probe.name] = said }
            }
        }
    }
}
