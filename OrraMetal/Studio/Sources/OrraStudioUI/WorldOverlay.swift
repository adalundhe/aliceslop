import AppKit
import OrraKit
import SwiftUI
import simd

/// The tools that work in the game's own picture: a strip to choose one and to switch layers on, markers where
/// the things of a layer are, the ground in the shades of whatever is measured on it, a tag at the pointer that says
/// what is under it, and a card beside whatever is selected. It lies in the empty middle of the scene editor, inside
/// the game's window, where the picture shows through.
///
/// It is drawn over a running game, so it draws little: nothing at all while no tool is in hand and no layer is
/// on, nothing that moves by itself, and only what changed.
struct WorldOverlay: View {
    let world: WorldModel
    let game: StudioModel
    let navigator: StudioNavigator
    /// How high the strip is, which is more than one row where the window is narrow.
    @State private var strip: CGFloat = 38

    var body: some View {
        GeometryReader { proxy in
            // The picture fills the view Studio is drawn in, so this is where the overlay lies in the picture.
            let place = proxy.frame(in: .named("studio"))
            ZStack(alignment: .topLeading) {
                if world.busy, let camera = world.sighted {
                    WorldPicture(
                        world: world, game: game, navigator: navigator,
                        frame: PictureFrame(camera: camera, room: world.room, origin: place.origin, size: proxy.size), top: strip + 10)
                }
                WorldStrip(world: world)
                    .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { strip = $0 }
            }
            .frame(width: proxy.size.width, height: proxy.size.height, alignment: .topLeading)
        }
        .background(alignment: .topLeading) {
            HostSize { world.measured($0) }.frame(width: 1, height: 1).allowsHitTesting(false)
        }
        // The game is asked things only while this is on screen with something to show.
        .task(id: world.busy) {
            if world.busy { await world.watch() }
        }
        .onDisappear { world.use(.play) }
    }
}

/// Where the overlay lies in the picture, and so how a place in the one is a place in the other.
struct PictureFrame: Equatable {
    let camera: WorldCamera
    /// The whole picture, in points.
    let room: CGSize
    /// The overlay's top left corner in the picture, in points.
    let origin: CGPoint
    /// The overlay's own size.
    let size: CGSize

    /// The pixel of the picture under a place in the overlay.
    func pixel(_ local: CGPoint) -> SIMD2<Double> {
        camera.pixel(at: CGPoint(x: local.x + origin.x, y: local.y + origin.y), in: room)
    }

    /// The place in the overlay where a pixel of the picture shows.
    func local(_ pixel: SIMD2<Double>) -> CGPoint {
        let shown = camera.viewPoint(of: pixel, in: room)
        return CGPoint(x: shown.x - origin.x, y: shown.y - origin.y)
    }

    /// Where a place in the world is in the overlay. Nil when it is behind the camera, or further outside the
    /// picture than `margin` pictures.
    func place(_ world: SIMD3<Double>, margin: Double) -> CGPoint? {
        camera.project(world, margin: margin).map { local($0.pixel) }
    }

    /// How many pixels of the picture a length in points covers.
    func pixels(_ points: CGFloat) -> Double { Double(points) * camera.width / Double(room.width) }
}

/// Tells how large the view Studio is drawn in is. Inside the game's window that view lies exactly over the
/// picture, so its size is the picture's size in points, which no view inside a panel can otherwise know.
private struct HostSize: NSViewRepresentable {
    let tell: (CGSize) -> Void

    func makeNSView(context: Context) -> Measure { Measure() }

    func updateNSView(_ view: Measure, context: Context) {
        view.tell = tell
        view.report()
    }

    /// A view of no size of its own that finds the view Studio is hosted in and says how large that is,
    /// again whenever it changes.
    final class Measure: NSView {
        var tell: (CGSize) -> Void = { _ in }
        private weak var host: NSView?
        private var watching: NSObjectProtocol?

        // It is only there to measure, and never takes the mouse.
        override func hitTest(_ point: NSPoint) -> NSView? { nil }

        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            if let watching { NotificationCenter.default.removeObserver(watching) }
            watching = nil
            var above = superview
            while let view = above, !(view is StudioHost) { above = view.superview }
            host = above
            guard let host else { return }
            watching = NotificationCenter.default.addObserver(forName: NSView.frameDidChangeNotification, object: host, queue: .main) { [weak self] _ in
                MainActor.assumeIsolated { self?.report() }
            }
            report()
        }

        /// Says the size once this pass is over: what hears it draws again, which cannot be asked for from
        /// inside a drawing or a layout.
        func report() {
            DispatchQueue.main.async { [weak self] in
                guard let self, let host = self.host else { return }
                self.tell(host.bounds.size)
            }
        }
    }
}

// MARK: - The strip

/// The tools and the layers, along the top left of the picture.
private struct WorldStrip: View {
    let world: WorldModel

    /// What Select does, which is less when the game publishes no method that casts a ray, and more when it has one
    /// that puts things elsewhere.
    private static func selecting(rays: Bool, moves: Bool) -> String {
        let how = rays ? "Point at the picture to see what is there, and click to select it." : "Click a marker to select its thing. This game publishes no method that casts a ray, so nothing else in the picture can be pointed at."
        return how + (moves ? " Drag a loose thing to put it elsewhere. Option moves it up and down." : "") + " Esc gives the mouse back to the game"
    }

    /// What a layer is, and how much of it is marked.
    private func about(_ list: WorldList) -> String {
        guard world.layers.contains(list.id), let count = world.counts[list.id] else { return list.method.summary }
        let all = count.total.flatMap { $0 > count.marked ? " of \($0)" : nil } ?? ""
        return list.method.summary + "\n\(count.marked)\(all) marked"
    }

    /// What a tool does, and how it is used.
    private func about(_ tool: WorldAction) -> String {
        let how = tool.kind == .place ? "Press on one and drag it to where it should go. Option moves it up and down." : "Press on one and drag: the further, the harder."
        return tool.method.summary + "\n" + how + " Esc gives the mouse back to the game"
    }

    private var line: some View { Rectangle().fill(Theme.hairline).frame(width: 1, height: 20).padding(.horizontal, 5) }

    var body: some View {
        let tools = world.tools, lists = world.lists, fields = world.ground.fields
        let names = WorldShapes.apart(tools.map { (WorldShapes.owner(of: $0.id), $0.title) })
        let layers = WorldShapes.apart(lists.map { ($0.owner, $0.title) } + fields.map { ($0.owner, $0.title) })
        StripLayout {
            StripButton(title: "Play", on: world.tool == .play, help: "The game has the mouse") { world.use(.play) }
            StripButton(title: "Select", on: world.tool == .select, help: WorldStrip.selecting(rays: world.picker != nil, moves: tools.contains { $0.kind == .place })) { world.use(.select) }
            ForEach(Array(zip(tools, names)), id: \.0.id) { tool, title in
                StripButton(title: title, on: world.tool == .act(tool.id), help: about(tool)) { world.use(.act(tool.id)) }
            }
            if !lists.isEmpty { line }
            ForEach(Array(zip(lists, layers).enumerated()), id: \.element.0.id) { index, named in
                StripButton(title: named.1, on: world.layers.contains(named.0.id), mark: WorldMarkers.tint(index), help: about(named.0)) { world.toggle(named.0) }
            }
            if !fields.isEmpty { line }
            ForEach(Array(zip(fields, layers.dropFirst(lists.count))), id: \.0.id) { field, title in
                StripButton(title: title, unit: field.unit, on: world.ground.shown == field.id, mark: StageFieldRamp.colour(0.5), help: field.method.summary + "\nLays \(field.key) over the ground, one field at a time") { world.ground.toggle(field) }
            }
            if world.busy, let blind = world.blind {
                Chip(text: blind.word, tint: Theme.amber, dot: true).padding(.horizontal, 6).help(blind.why)
            } else if world.busy, world.looking {
                Chip(text: "Looking").padding(.horizontal, 6).help("Asking each method that only reads, once, what it lists")
            }
        }
        .padding(4)
        .glass(radius: 20, strength: 0.8)
        .takesMouse()
    }
}

/// The strip's buttons side by side, in as many rows as the room asks for, and no wider than what is in them so
/// that the panel behind them ends where they do.
private struct StripLayout: Layout {
    private let rows = FlowLayout(spacing: 2)

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        var whole = rows.sizeThatFits(proposal: .unspecified, subviews: subviews, cache: &cache)
        // A little to spare, so that rounding cannot send the last button to a row of its own.
        whole.width = (whole.width + 0.5).rounded(.up)
        guard let width = proposal.width, width < whole.width else { return whole }
        return rows.sizeThatFits(proposal: ProposedViewSize(width: width, height: nil), subviews: subviews, cache: &cache)
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        rows.placeSubviews(in: bounds, proposal: proposal, subviews: subviews, cache: &cache)
    }
}

/// One tool or one layer in the strip.
private struct StripButton: View {
    let title: String
    /// The unit of what it shows, where it shows a number.
    var unit = ""
    let on: Bool
    /// The colour of what a layer draws.
    var mark: Color? = nil
    let help: String
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            HStack(spacing: 6) {
                if let mark { Circle().fill(mark.opacity(on ? 1 : 0.4)).frame(width: 7, height: 7) }
                Text(title).font(Theme.label(13, on ? .bold : .regular)).foregroundStyle(on ? Theme.ink : Theme.muted).lineLimit(1)
                if !unit.isEmpty { Text(unit).font(Theme.label(11)).foregroundStyle(Theme.muted).lineLimit(1) }
            }
            .padding(.horizontal, 12)
            .frame(height: 30)
            .background {
                if on { RoundedRectangle(cornerRadius: 15, style: .continuous).fill(Theme.selected) }
            }
            .contentShape(Rectangle())
        }
        .buttonStyle(.studio)
        .help(help)
        .accessibilityAddTraits(on ? .isSelected : [])
    }
}

// MARK: - In the picture

/// Everything that is placed in the picture itself, while the picture can be worked in.
private struct WorldPicture: View {
    let world: WorldModel
    let game: StudioModel
    let navigator: StudioNavigator
    let frame: PictureFrame
    /// Where the strip ends, below which there is room for the card.
    let top: CGFloat

    var body: some View {
        ZStack(alignment: .topLeading) {
            // What lies on the ground is under everything else.
            if let field = world.ground.field, let grid = world.ground.grid { WorldPatches(grid: grid, field: field, frame: frame) }
            if !world.layers.isEmpty || world.selection != nil { WorldMarkers(world: world, frame: frame) }
            if world.tool != .play { WorldSurface(world: world, navigator: navigator, frame: frame) }
            if let field = world.ground.field {
                WorldLegend(field: field, grid: world.ground.grid, fault: world.ground.fault).frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .bottomLeading)
            }
            if world.tool != .play, world.selection != nil { WorldCardPlace(world: world, game: game, navigator: navigator, frame: frame, top: top) }
        }
        .frame(width: frame.size.width, height: frame.size.height, alignment: .topLeading)
    }
}

/// A small mark at each thing of the layers that are on, and a ring round what is selected.
struct WorldMarkers: View {
    let world: WorldModel
    let frame: PictureFrame

    /// One thing as it is drawn: where, in its layer's colour, and larger when it is selected or pointed at.
    private struct Mark {
        let at: CGPoint
        let tint: Color
        let lit: Bool
    }

    /// The colour of a layer's markers, by its place among the layers.
    static func tint(_ index: Int) -> Color {
        let tints = [Theme.blue, Theme.green, Theme.amber, Theme.violet, Theme.red]
        return tints[index % tints.count]
    }

    private func marks() -> [Mark] {
        // What is pointed at may be known from another list of its system than the one that marks it.
        let lit = [world.selectedThing, world.hover?.thing].compactMap { $0 }
        let bounds = CGRect(origin: .zero, size: frame.size).insetBy(dx: -8, dy: -8)
        var found: [Mark] = []
        for (index, list) in world.lists.enumerated() where world.layers.contains(list.id) {
            for thing in world.things[list.id] ?? [] {
                guard let at = frame.place(thing.at, margin: 0), bounds.contains(at) else { continue }
                found.append(Mark(at: at, tint: WorldMarkers.tint(index), lit: lit.contains { $0.key == thing.key && $0.owner == thing.owner }))
            }
        }
        return found
    }

    var body: some View {
        // Worked out here, where the view is made, so that it is drawn again when any of it changes.
        let marks = marks()
        let ring = world.anchor.flatMap { frame.place($0, margin: 0) }
        Canvas { context, _ in
            let dark = Theme.backdrop.opacity(0.9)
            for mark in marks {
                let side: CGFloat = mark.lit ? 11 : 7
                let dot = Path(ellipseIn: CGRect(x: mark.at.x - side / 2, y: mark.at.y - side / 2, width: side, height: side))
                context.fill(dot, with: .color(mark.tint))
                context.stroke(dot, with: .color(dark), lineWidth: 1.5)
            }
            if let ring {
                let circle = Path(ellipseIn: CGRect(x: ring.x - 9, y: ring.y - 9, width: 18, height: 18))
                context.stroke(circle, with: .color(dark), lineWidth: 4)
                context.stroke(circle, with: .color(Theme.gold), lineWidth: 2)
            }
        }
        .frame(width: frame.size.width, height: frame.size.height)
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }
}

/// The picture while a tool is in hand: it takes the mouse from the game, says where the pointer is, and tells the
/// model of every press, drag and release.
private struct WorldSurface: View {
    let world: WorldModel
    let navigator: StudioNavigator
    let frame: PictureFrame
    @State private var pointer: CGPoint?
    @State private var pressed = false

    /// How near a marker the pointer must be to mean it, in points.
    private static let reach: CGFloat = 10

    /// The pointing hand over what a click selects, and the open or closed hand over what can be taken hold of.
    private var hand: PointerStyle? {
        if world.pull != nil || world.move != nil { return .grabActive }
        guard let found = world.hover else { return nil }
        return world.handle(for: found) == nil ? .link : .grabIdle
    }

    private static func length(_ drag: DragGesture.Value) -> Double { Double(hypot(drag.translation.width, drag.translation.height)) }

    /// A press beside a field ends the typing in it, and the keys are the game's again. Without this the field
    /// would keep them after its card has gone. It is done once the press itself has been dealt with.
    private func endTyping() {
        guard NSApp.keyWindow?.firstResponder is NSText else { return }
        DispatchQueue.main.async { navigator.returnKeyboard() }
    }

    var body: some View {
        Color.clear
            .contentShape(Rectangle())
            .onContinuousHover(coordinateSpace: .local) { phase in
                switch phase {
                case .active(let at):
                    pointer = at
                    world.aim(at: frame.pixel(at), reach: frame.pixels(WorldSurface.reach))
                case .ended:
                    pointer = nil
                    world.aim(at: nil, reach: 0)
                }
            }
            .gesture(
                DragGesture(minimumDistance: 0, coordinateSpace: .local)
                    .onChanged { drag in
                        pointer = drag.location
                        if !pressed {
                            pressed = true
                            endTyping()
                            world.press(at: frame.pixel(drag.startLocation), reach: frame.pixels(WorldSurface.reach))
                        }
                        world.drag(to: frame.pixel(drag.location), strayed: WorldSurface.length(drag), upright: NSEvent.modifierFlags.contains(.option))
                    }
                    .onEnded { drag in
                        pressed = false
                        world.release(at: frame.pixel(drag.location), strayed: WorldSurface.length(drag))
                    }
            )
            .pointerStyle(hand)
            .takesMouse()
            .overlay(alignment: .topLeading) { WorldPointerNote(world: world, frame: frame, pointer: pointer) }
            .onDisappear { world.aim(at: nil, reach: 0) }
    }
}

/// What is said at the pointer: the name of what is under it and what is measured there, or what letting go of the
/// thing that is held would do.
private struct WorldPointerNote: View {
    let world: WorldModel
    let frame: PictureFrame
    let pointer: CGPoint?

    /// What the field laid over the ground holds under the pointer. It is read as it is drawn and never kept, since
    /// the picture and the field may both change under a pointer that rests.
    private var reading: String {
        guard let pointer, let field = world.ground.field, let grid = world.ground.grid, let ray = frame.camera.ray(through: frame.pixel(pointer)),
            let index = grid.point(from: ray.origin, along: ray.direction), let value = grid.values[field.key]?[index]
        else { return "" }
        return field.title + " " + field.written(value)
    }

    /// How far a thing that is being dragged has come, and up or down where that is the way it goes.
    private static func far(_ move: WorldMove, to place: SIMD3<Double>) -> String {
        guard move.upright else { return WorldShapes.far(simd_distance(place, move.from)) }
        let rise = place.z - move.from.z
        return WorldShapes.far(abs(rise)) + (rise < 0 ? " down" : " up")
    }

    /// A line of gold with a dark edge, which can be made out over any picture.
    private static func stroke(_ path: Path, in context: GraphicsContext, dash: [CGFloat] = []) {
        context.stroke(path, with: .color(Theme.backdrop.opacity(0.9)), style: StrokeStyle(lineWidth: 5, lineCap: .round, lineJoin: .round))
        context.stroke(path, with: .color(Theme.gold), style: StrokeStyle(lineWidth: 2.5, lineCap: .round, lineJoin: .round, dash: dash))
    }

    var body: some View {
        ZStack(alignment: .topLeading) {
            if let pull = world.pull, let tail = pull.held.point.flatMap({ frame.place($0, margin: 4) }) {
                let head = frame.local(pull.to)
                Canvas { context, _ in
                    let across = head.x - tail.x, down = head.y - tail.y
                    let length = hypot(across, down)
                    guard length > 2 else { return }
                    var arrow = Path()
                    arrow.move(to: tail)
                    arrow.addLine(to: head)
                    // The two strokes of the head, a little back from the point and to either side.
                    for side: CGFloat in [-1, 1] {
                        arrow.move(to: head)
                        arrow.addLine(to: CGPoint(x: head.x - (across * 11 - down * 6 * side) / length, y: head.y - (down * 11 + across * 6 * side) / length))
                    }
                    WorldPointerNote.stroke(arrow, in: context)
                }
                .frame(width: frame.size.width, height: frame.size.height)
                if pull.vector != nil {
                    let much = Property.large(JSON(pull.length)) ?? Property.brief(pull.length)
                    WorldTag(name: pull.action.unit.isEmpty ? much : much + " " + pull.action.unit, notes: [world.words(for: pull.held).name])
                        .beside(head, in: frame.size)
                }
            } else if let move = world.move {
                if let to = move.to, let tail = frame.place(move.from, margin: 4), let head = frame.place(to, margin: 4) {
                    Canvas { context, _ in
                        var way = Path()
                        way.move(to: tail)
                        way.addLine(to: head)
                        WorldPointerNote.stroke(way, in: context, dash: [1, 7])
                        WorldPointerNote.stroke(Path(ellipseIn: CGRect(x: head.x - 10, y: head.y - 10, width: 20, height: 20)), in: context)
                    }
                    .frame(width: frame.size.width, height: frame.size.height)
                }
                if let pointer {
                    // With nothing under the pointer to put it on, it would go nowhere.
                    WorldTag(name: move.to.map { WorldPointerNote.far(move, to: $0) } ?? "Nowhere", notes: [world.words(for: move.held).name])
                        .beside(pointer, in: frame.size)
                }
            } else if let pointer {
                let reading = self.reading
                if let found = world.hover {
                    let words = world.words(for: found)
                    WorldTag(name: words.name, kind: words.kind, notes: [words.material.isEmpty ? "" : Property.name(words.material).label, reading])
                        .beside(pointer, in: frame.size)
                } else if !reading.isEmpty {
                    WorldTag(name: reading, notes: []).beside(pointer, in: frame.size)
                }
            }
        }
        .frame(width: frame.size.width, height: frame.size.height, alignment: .topLeading)
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }
}

/// A name, the word for what it is, and quieter lines under them.
private struct WorldTag: View {
    let name: String
    var kind = ""
    let notes: [String]

    var body: some View {
        VStack(alignment: .leading, spacing: 2) {
            HStack(spacing: 6) {
                Text(name).font(Theme.label(13, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                // A thing with no name of its own is called by its kind, which is then not said twice.
                if !kind.isEmpty, kind.caseInsensitiveCompare(name) != .orderedSame { Chip(text: kind) }
            }
            ForEach(notes.filter { !$0.isEmpty }, id: \.self) { Text($0).font(Theme.label(11)).foregroundStyle(Theme.muted).lineLimit(1).monospacedDigit() }
        }
        .padding(.horizontal, 10)
        .padding(.vertical, 6)
        // Plain, with no shadow under it: it follows the pointer across the game's picture.
        .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Theme.glassTint.opacity(0.93)))
        .overlay(RoundedRectangle(cornerRadius: 10, style: .continuous).strokeBorder(Theme.hairline, lineWidth: 1))
    }
}

private extension View {
    /// Puts a small note beside a place, on the side of it that has room.
    func beside(_ place: CGPoint, in room: CGSize) -> some View {
        let left = place.x > room.width - 240, above = place.y > room.height - 72
        return fixedSize()
            // A frame of no size holds the note by one corner, and the note spreads away from it.
            .frame(width: 0, height: 0, alignment: Alignment(horizontal: left ? .trailing : .leading, vertical: above ? .bottom : .top))
            .offset(x: place.x + (left ? -14 : 14), y: place.y + (above ? -12 : 18))
    }
}

// MARK: - The card

/// Keeps the card beside what is selected, and inside the picture's empty space. It follows the place as the
/// picture moves, but holds still while the pointer is on it or one of its dials is being turned: nobody can work
/// what slides away from under the hand.
private struct WorldCardPlace: View {
    let world: WorldModel
    let game: StudioModel
    let navigator: StudioNavigator
    let frame: PictureFrame
    let top: CGFloat
    /// How high everything in the card is together.
    @State private var tall: CGFloat = 140
    @State private var hovering = false
    @State private var held: CGPoint?

    private static let width: CGFloat = 300
    /// More than this is scrolled, so that the card never hides the picture it is about.
    private static let most: CGFloat = 340
    private static let edge: CGFloat = 8

    /// The card's top left corner: to the right of the place, or to its left where the right has no room, and
    /// never off an edge or under the strip. With no place in view it waits under the strip.
    static func corner(beside place: CGPoint?, card: CGSize, in room: CGSize, below top: CGFloat) -> CGPoint {
        guard let place else { return CGPoint(x: edge, y: top) }
        var x = place.x + 22
        if x + card.width > room.width - edge { x = place.x - 22 - card.width }
        return CGPoint(
            x: min(max(x, edge), max(room.width - card.width - edge, edge)), y: min(max(place.y - 28, top), max(room.height - card.height - edge, top)))
    }

    var body: some View {
        let room = max(frame.size.height - top - WorldCardPlace.edge, 80)
        let card = CGSize(width: WorldCardPlace.width, height: min(tall, WorldCardPlace.most, room))
        let place = world.anchor.flatMap { frame.place($0, margin: 0.5) }
        let corner = held ?? WorldCardPlace.corner(beside: place, card: card, in: frame.size, below: top)
        ScrollView {
            WorldCard(world: world, game: game, navigator: navigator)
                .onGeometryChange(for: CGFloat.self) { $0.size.height } action: { tall = $0 }
        }
        .scrollIndicators(.never)
        .frame(width: card.width, height: card.height)
        .glass(radius: 16, strength: 0.9)
        .onHover { hovering = $0 }
        .onChange(of: hovering || !world.dialed.isEmpty) { _, still in held = still ? corner : nil }
        .takesMouse()
        .offset(x: corner.x, y: corner.y)
        // A field that goes with the card leaves the keyboard with nobody. The game takes it back.
        .onDisappear { NotificationCenter.default.post(name: .studioFieldDone, object: nil) }
    }
}

/// What is selected: its name and kind, its dials, whatever else can be done to it, a way to its entity, and
/// what the game's probes say about where it is.
private struct WorldCard: View {
    let world: WorldModel
    let game: StudioModel
    let navigator: StudioNavigator

    /// A probe's answer as a few read-outs: what it says at the top, and each group it holds as one line with
    /// the whole of it in the tooltip.
    static func rows(_ probe: MethodInfo, _ said: WorldProbed) -> [Property] {
        let title = Property.name(WorldShapes.owner(of: probe.name)).label + " " + Property.name(WorldShapes.lastWord(of: probe.name)).label.lowercased()
        switch said {
        case .failed(let why):
            return [Property(id: probe.name, label: "No answer", value: .null, kind: .readout, help: why, group: title)]
        case .told(let answer):
            var rows = Property.readouts(answer, group: title, prefix: probe.name + "/").filter { $0.group == title }
            for member in answer.objectValue?.members ?? [] where member.value.objectValue != nil {
                rows.append(Property(id: probe.name + "/" + member.key, label: Property.name(member.key).label, value: member.value, kind: .readout, help: member.value.pretty(), group: title))
            }
            // An answer that is one value and no record is that value.
            if answer.objectValue == nil { rows = [Property(id: probe.name, label: "Answer", value: answer, kind: .readout, group: title)] }
            return Array(rows.prefix(12))
        }
    }

    var body: some View {
        let found = world.selected
        let thing = world.selectedThing
        let words = found.map { world.words(for: $0) }
        let lock: String? = found == nil ? nil : world.lock(on: thing, entity: world.selectedEntity)
        VStack(alignment: .leading, spacing: 8) {
            HStack(alignment: .center, spacing: 8) {
                Text(words?.name ?? "Gone").font(Theme.display(18)).foregroundStyle(Theme.ink).lineLimit(1).copyable(words?.name ?? "")
                if let words, !words.kind.isEmpty, words.kind.caseInsensitiveCompare(words.name) != .orderedSame { Chip(text: words.kind) }
                Spacer(minLength: 0)
                if let lock {
                    Image(systemName: "lock.fill").font(.system(size: 10, weight: .bold)).foregroundStyle(Theme.muted).frame(width: 18, height: 22).help(lock)
                }
            }
            if let material = words?.material, !material.isEmpty {
                Text(Property.name(material).label).font(Theme.label(11)).foregroundStyle(Theme.muted)
            }
            if let refusal = world.refusal {
                Chip(text: "Refused", tint: Theme.red, dot: true).help(refusal)
            }
            if let thing {
                ForEach(world.actions(on: thing)) { action in
                    WorldActionRow(world: world, game: game, action: action, thing: thing, lock: lock)
                }
            }
            let back = thing.flatMap { thing in lock == nil && world.back?.thing.id == thing.id ? world.back : nil }
            if world.selectedEntity != nil || back != nil {
                HStack(spacing: 6) {
                    if let entity = world.selectedEntity {
                        WorldCardButton(title: "Open", symbol: "arrow.up.right", help: "Show its entity in the inspector") {
                            navigator.inspectorOpen = true
                            navigator.open(ObjectRef(.scene, "entity", entity, title: game.entities.first { $0.id == entity }?.name ?? words?.name ?? entity))
                        }
                    }
                    if back != nil { WorldCardButton(title: "Back", symbol: "arrow.uturn.backward", help: "Put it back where it was") { world.stepBack() } }
                }
            }
            let rows = world.probes.flatMap { probe in world.probed[probe.name].map { WorldCard.rows(probe, $0) } ?? [] }
            if !rows.isEmpty { PropertyGrid(properties: rows) }
        }
        .padding(12)
        .frame(maxWidth: .infinity, alignment: .leading)
    }
}

/// A small button on the card.
private struct WorldCardButton: View {
    let title: String
    let symbol: String
    let help: String
    let action: () -> Void

    var body: some View {
        Button(action: action) {
            HStack(spacing: 4) {
                Text(title).font(Theme.label(12, .bold))
                Image(systemName: symbol).font(.system(size: 9, weight: .bold))
            }
            .foregroundStyle(Theme.gold)
            .padding(.horizontal, 10)
            .frame(height: 24)
            .background(Capsule().fill(Theme.gold.opacity(0.14)))
            .contentShape(Capsule())
        }
        .buttonStyle(.studio)
        .help(help)
    }
}

/// One thing that can be done to the selected thing: a dial to drag, a value that is only read, or a form.
private struct WorldActionRow: View {
    let world: WorldModel
    let game: StudioModel
    let action: WorldAction
    let thing: WorldThing
    /// Why the thing may only be read, when it may.
    let lock: String?

    var body: some View {
        switch action.kind {
        case .dial(let parameter):
            let named = Property.name(parameter)
            if let value = world.value(of: action, for: thing) {
                HStack(spacing: 10) {
                    Text(named.label).font(Theme.label(12)).foregroundStyle(Theme.text).lineLimit(1).frame(width: 84, alignment: .leading)
                        .help([action.rule(parameter)["description"].stringValue ?? "", action.method.summary].filter { !$0.isEmpty }.joined(separator: "\n"))
                    if lock == nil {
                        NumberField(
                            value: value, range: action.range(parameter), integer: action.rule(parameter)["type"].stringValue == "integer",
                            unit: named.unit.isEmpty ? "" : " " + named.unit
                        ) { world.turn(action, of: thing, to: $0) }
                        .accessibilityLabel(named.label)
                    } else {
                        Text(Property.trimmed(value) + (named.unit.isEmpty ? "" : " " + named.unit)).font(Theme.mono(12)).foregroundStyle(Theme.ink).monospacedDigit()
                            .frame(maxWidth: .infinity, alignment: .trailing)
                    }
                }
            } else if thing.record.objectValue?[parameter] == nil {
                // The list does not say what it stands at, so there is nothing to drag from: it is typed in.
                if lock == nil {
                    MethodRunner(game: game, method: action.method, brief: true, fixed: ["id": thing.target]).id(thing.id + "/" + action.id)
                }
            } else {
                // The list says this one has none, as a lamp with no valve has.
                Readout(label: named.label, value: "none").help("The game says this one has no \(named.label.lowercased()).")
            }
        case .place:
            // It is dragged in the picture, and has nothing here.
            EmptyView()
        case .push:
            // A push with a length to measure a drag against is a tool in the strip, and has nothing here.
            if lock == nil, action.reach == nil {
                MethodRunner(game: game, method: action.method, brief: true, fixed: ["id": thing.target]).id(thing.id + "/" + action.id)
            }
        case .form:
            if lock == nil {
                MethodRunner(game: game, method: action.method, brief: true, fixed: ["id": thing.target]).id(thing.id + "/" + action.id)
            }
        }
    }
}
