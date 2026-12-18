import AppKit
import OrraKit
import SwiftUI
import simd

/// What the map shows of the running game, read only while the map is open.
@MainActor
@Observable
final class CityStore {
    private(set) var plan: CityPlan?
    /// The plan drawn twice: parcel by parcel for close by, and smoothed for the whole city, where single
    /// parcels would be only noise.
    private(set) var picture: (near: CGImage, far: CGImage)?
    private(set) var labels: [(name: String, at: SIMD2<Double>, cells: Int)] = []
    private(set) var storms: [StormTrack] = []
    /// How far a storm reaches from its centre, in metres.
    private(set) var reach = 0.0
    private(set) var strength = 0.0
    private(set) var clock = 0.0
    private(set) var parcels: [(x: Int, y: Int, detail: Int)] = []
    private(set) var shapes: [GroundShape] = []
    private(set) var contacts: [SIMD2<Double>] = []
    private(set) var remembered = false
    private(set) var missing = false
    @ObservationIgnored private var process: Int64?
    @ObservationIgnored private var lookedOnDisk = false

    private static func file(_ workspace: Workspace) -> String { workspace.path("Saved/OrraMetal/Studio/Map.json") }

    /// Reads the plan once for each launch. It is kept, so the map is still there when no game is.
    func readPlan(_ game: StudioModel, _ workspace: Workspace) async {
        if plan == nil, !lookedOnDisk, let kept = FileManager.default.contents(atPath: CityStore.file(workspace)).flatMap({ try? JSON.parse($0) })?.arrayValue, let read = CityPlan(strips: kept) {
            show(read)
            remembered = true
        }
        lookedOnDisk = true
        guard game.connected, process != game.about["pid"].intValue, !game.methods.isEmpty else { return }
        missing = !game.methods.contains { $0.name == "world.map" }
        guard !missing else { return }
        do {
            let whole = try await game.ask("world.map", ["columns": 1, "rows": 1])
            let size = (whole["sizeM"].arrayValue ?? []).compactMap(\.doubleValue), low = (whole["lowM"].arrayValue ?? []).compactMap(\.doubleValue)
            guard size.count == 2, low.count == 2, let parcel = whole["parcelM"].doubleValue, parcel > 0 else { return }
            let columns = Int(size[0] / parcel), rows = Int(size[1] / parcel)
            // One reply holds 19,200 cells, so the city comes in strips.
            let deep = max(19_200 / max(columns, 1), 1)
            var strips: [JSON] = []
            for from in stride(from: 0, to: rows, by: deep) {
                let count = min(deep, rows - from)
                strips.append(try await game.ask("world.map", JSON(pairs: [
                    "columns": JSON(columns), "rows": JSON(count), "yM": JSON(low[1] + Double(from) * parcel), "depthM": JSON(Double(count) * parcel),
                ])))
            }
            guard let read = CityPlan(strips: strips) else { return }
            show(read)
            remembered = false
            process = game.about["pid"].intValue
            try? JSON.array(strips).serialized().write(toFile: CityStore.file(workspace), atomically: true, encoding: .utf8)
        } catch {
            return
        }
    }

    private func show(_ read: CityPlan) {
        guard read != plan else { return }
        plan = read
        labels = read.labels
        if let near = CityStore.picture(of: read, close: true), let far = CityStore.picture(of: read, close: false) { picture = (near, far) }
    }

    func readWeather(_ game: StudioModel) async {
        if let told = try? await game.ask("weather.tracks") {
            storms = (told["tracks"].arrayValue ?? []).compactMap(StormTrack.init)
            reach = told["radiusM"].doubleValue ?? 0
            clock = told["clockSeconds"].doubleValue ?? clock
            strength = told["now"]["strength"].doubleValue ?? 0
        }
    }

    func readGround(_ game: StudioModel) async {
        if let told = try? await game.ask("world.parcels", ["limit": 256]) {
            parcels = (told["parcels"].arrayValue ?? []).compactMap { entry in
                guard let x = entry["x"].intValue, let y = entry["y"].intValue else { return nil }
                return (Int(x), Int(y), Int(entry["detail"].intValue ?? 3))
            }
        }
    }

    func readShapes(_ game: StudioModel) async {
        if let told = try? await game.ask("physics.shapes", ["limit": 256]) { shapes = (told["shapes"].arrayValue ?? []).compactMap(GroundShape.init) }
        if let told = try? await game.ask("physics.contacts", ["limit": 64]) {
            contacts = (told["contacts"].arrayValue ?? []).compactMap { entry in
                let at = (entry["pointCm"].arrayValue ?? []).compactMap(\.doubleValue)
                return at.count == 3 ? SIMD2(at[0], at[1]) / 100 : nil
            }
        }
    }

    func setClock(_ game: StudioModel, _ seconds: Double) {
        clock = seconds
        game.call("weather.set", ["clockSeconds": JSON(Int(seconds.rounded()))]) { [weak self] _ in
            Task { await self?.readWeather(game) }
        }
    }

    /// How much of the ground round each cell has one use, from 0 to 1.
    private static func share(of wanted: String, in plan: CityPlan, reach: Int) -> [Double] {
        guard let which = plan.uses.firstIndex(of: wanted).map(UInt8.init) else { return Array(repeating: 0, count: plan.use.count) }
        let (w, h) = (plan.columns, plan.rows)
        var sums = [Int](repeating: 0, count: (w + 1) * (h + 1))
        for y in 0..<h {
            for x in 0..<w { sums[(y + 1) * (w + 1) + x + 1] = (plan.use[y * w + x] == which ? 1 : 0) + sums[y * (w + 1) + x + 1] + sums[(y + 1) * (w + 1) + x] - sums[y * (w + 1) + x] }
        }
        return plan.use.indices.map { index in
            let x = index % w, y = index / w
            let (a, b, c, d) = (max(x - reach, 0), min(x + reach + 1, w), max(y - reach, 0), min(y + reach + 1, h))
            return Double(sums[d * (w + 1) + b] - sums[c * (w + 1) + b] - sums[d * (w + 1) + a] + sums[c * (w + 1) + a]) / Double((b - a) * (d - c))
        }
    }

    /// The ground in greys, so that what moves over it stands out. Districts differ by a step of
    /// grey and a line between them, and carry their names; water, burial ground and landmarks have
    /// colours of their own, and from close by the chapels too.
    private static func picture(of plan: CityPlan, close: Bool) -> CGImage? {
        let graves = close ? [] : share(of: "cemetery", in: plan, reach: 5)
        let greys: [(Double, Double, Double)] = [(27, 33, 44), (22, 27, 37), (33, 40, 53), (24, 30, 40), (37, 45, 59), (29, 36, 48), (20, 25, 34), (41, 49, 64)]
        var bytes = [UInt8](repeating: 255, count: plan.columns * plan.rows * 4)
        for index in plan.district.indices {
            var colour = greys[Int(plan.district[index]) % greys.count]
            let use = Int(plan.use[index]) < plan.uses.count ? plan.uses[Int(plan.use[index])] : ""
            switch use {
            case "court" where close: colour = (colour.0 * 1.14, colour.1 * 1.14, colour.2 * 1.14)
            case "cemetery" where close: colour = (46, 80, 64)
            case "chapel" where close: colour = (118, 100, 76)
            case "landmark": colour = (234, 197, 139)
            default:
                if !close {
                    let weight = min(graves[index] * 1.6, 0.8)
                    colour = (colour.0 + (40 - colour.0) * weight, colour.1 + (78 - colour.1) * weight, colour.2 + (62 - colour.2) * weight)
                }
            }
            if plan.water[index] { colour = (38, 104, 158) }
            let x = index % plan.columns
            let edge = (x + 1 < plan.columns && plan.district[index + 1] != plan.district[index])
                || (index + plan.columns < plan.district.count && plan.district[index + plan.columns] != plan.district[index])
            if edge, !plan.water[index] { colour = (78, 90, 112) }
            (bytes[index * 4], bytes[index * 4 + 1], bytes[index * 4 + 2]) = (UInt8(min(colour.0, 255)), UInt8(min(colour.1, 255)), UInt8(min(colour.2, 255)))
        }
        guard let data = CGDataProvider(data: Data(bytes) as CFData) else { return nil }
        return CGImage(
            width: plan.columns, height: plan.rows, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: plan.columns * 4, space: CGColorSpace(name: CGColorSpace.sRGB) ?? CGColorSpaceCreateDeviceRGB(),
            bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.noneSkipLast.rawValue), provider: data, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
    }
}

// MARK: - The page

/// The whole city, from twenty kilometres across down to the stones round the player's feet, with the
/// day and its storms underneath.
struct MapPage: View {
    let studio: Studio
    let store: CityStore
    let game: StudioModel
    let navigator: StudioNavigator
    /// What is in the middle, in metres, and how many points a metre takes. No scale means the whole city.
    @State private var centre = SIMD2<Double>.zero
    @State private var scale: Double = 0
    @State private var held: SIMD2<Double>?
    @State private var following = false
    @State private var layers: Set<Layer> = [.places, .storms, .loaded, .shapes]
    @State private var chosen: Place?
    @State private var pointer: CGPoint?
    @State private var looked: Int?
    @State private var watch = ScrollWatch()
    /// The size of the picture, for what happens outside a drawing.
    @State private var area = CGSize.zero

    enum Layer: String, CaseIterable, Identifiable {
        case places
        case storms
        case loaded
        case shapes
        var id: String { rawValue }
        var title: String {
            switch self {
            case .places: return "Places"
            case .storms: return "Storms"
            case .loaded: return "Loaded"
            case .shapes: return "Collision"
            }
        }
        var help: String {
            switch self {
            case .places: return "Named places and encounters"
            case .storms: return "Active and selected storm tracks"
            case .loaded: return "Resident world parcels (opacity indicates LOD)"
            case .shapes: return "Physics collision geometry (visible when zoomed in)"
            }
        }
    }

    /// Closer than this the shapes round the player are drawn.
    private static let close = 3.0

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            header
            if store.missing { Notable(symbol: "info.circle.fill", tint: Theme.blue, text: "Rebuild game binary to enable City Map.") }
            GeometryReader { proxy in canvas(proxy.size) }
            if game.connected {
                DayStrip(clock: store.clock, storms: store.storms, editable: game.canRelocate, looked: $looked) { store.setClock(game, $0) }
            } else {
                // No session to move in time, so the day is the one the next session starts in.
                DayStrip(clock: Double(studio.runs.options.climate ?? 0), storms: [], editable: studio.runs.options.review, looked: $looked) { studio.runs.start(atSeconds: $0) }
            }
        }
        .padding(16)
        .task(id: game.about["pid"].intValue) {
            await store.readPlan(game, studio.workspace)
            var beat = 0
            while game.connected, !Task.isCancelled {
                if beat % 4 == 0 { await store.readWeather(game) }
                if beat % 8 == 0, layers.contains(.loaded) { await store.readGround(game) }
                if scale > MapPage.close, layers.contains(.shapes) { await store.readShapes(game) }
                // The game says what it can do a moment after it answers. Once read, this costs nothing.
                await store.readPlan(game, studio.workspace)
                beat += 1
                try? await Task.sleep(for: .milliseconds(500))
            }
        }
    }

    private var player: (at: SIMD2<Double>, yaw: Double)? {
        let at = (game.player["position"].arrayValue ?? []).compactMap(\.doubleValue)
        guard game.connected, at.count == 3 else { return nil }
        return (SIMD2(at[0], at[1]) / 100, game.player["yaw"].doubleValue ?? 0)
    }

    private var header: some View {
        HStack(spacing: 10) {
            Text("City").font(Theme.display(26)).foregroundStyle(Theme.ink)
            if let district = game.player["district"].stringValue, game.connected { Chip(text: district, tint: Theme.gold, dot: true) }
            if store.remembered, !game.connected { Chip(text: "cached from last session") }
            Spacer(minLength: 0)
            // With no game there is nothing to lay over the plan but its places.
            ForEach(game.connected ? Layer.allCases : []) { layer in
                let on = layers.contains(layer)
                Button {
                    if on { layers.remove(layer) } else { layers.insert(layer) }
                } label: {
                    Text(layer.title).font(Theme.label(12, on ? .bold : .regular)).foregroundStyle(on ? Theme.ink : Theme.muted)
                        .padding(.horizontal, 12).frame(height: 28)
                        .background(Capsule().fill(on ? Theme.selected : Color.white.opacity(0.04)))
                        .contentShape(Capsule())
                }
                .buttonStyle(.studio)
                .help(layer.help)
            }
            if game.connected {
                Segments(options: [(0, "City"), (1, "Street")], selection: following ? 1 : 0, compact: true) { pick in
                    withAnimation(.smooth(duration: 0.35)) {
                        following = pick == 1
                        if pick == 0 { scale = 0 } else if scale < 4 { scale = 6 }
                    }
                }
            }
        }
    }

    // MARK: Drawing

    /// What is shown now: the middle in metres and the points to a metre.
    private func view(in size: CGSize) -> (centre: SIMD2<Double>, scale: Double) {
        guard let plan = store.plan else { return (.zero, 1) }
        let fit = min(Double(size.width) / plan.size.x, Double(size.height) / plan.size.y)
        guard scale > 0 else { return (plan.low + plan.size / 2, fit) }
        return (following ? player?.at ?? centre : centre, scale)
    }

    private func canvas(_ size: CGSize) -> some View {
        // Only what a view reads while it is made brings it up to date, and not what a drawing reads later.
        _ = (store.parcels, store.storms, store.strength, store.clock, store.reach, store.shapes, store.contacts, store.labels)
        _ = (game.places, game.actors, game.player, studio.runs.options)
        let shown = view(in: size)
        func point(_ at: SIMD2<Double>) -> CGPoint {
            CGPoint(x: Double(size.width) / 2 + (at.x - shown.centre.x) * shown.scale, y: Double(size.height) / 2 + (at.y - shown.centre.y) * shown.scale)
        }
        func ground(_ at: CGPoint) -> SIMD2<Double> {
            shown.centre + SIMD2(Double(at.x - size.width / 2), Double(at.y - size.height / 2)) / shown.scale
        }
        return Canvas { context, _ in
            guard let plan = store.plan else { return }
            if let picture = store.picture {
                let corner = point(plan.low), far = point(plan.low + plan.size)
                let box = CGRect(x: corner.x, y: corner.y, width: far.x - corner.x, height: far.y - corner.y)
                // Single parcels come in as they grow from specks to squares.
                let near = min(max((shown.scale * plan.cell.x - 4) / 7, 0), 1)
                if near < 1 { context.draw(Image(decorative: picture.far, scale: 1).interpolation(.medium), in: box) }
                if near > 0 {
                    context.drawLayer { layer in
                        layer.opacity = near
                        layer.draw(Image(decorative: picture.near, scale: 1).interpolation(.none), in: box)
                    }
                }
            }
            if layers.contains(.loaded) { loaded(context, plan, shown.scale, point) }
            if layers.contains(.storms) { storms(context, shown.scale, point) }
            if layers.contains(.shapes), shown.scale > MapPage.close { solids(context, shown.scale, point) }
            var taken: [CGRect] = []
            if shown.scale * plan.cell.x < 30 { districts(context, plan, point, &taken) }
            if layers.contains(.places) { pins(context, shown.scale, point, &taken) }
            actors(context, point)
            arrow(context, point)
        }
        .background(Color(hex: 0x0A0D13))
        .overlay(alignment: .bottomLeading) { foot(size, shown.scale, ground) }
        .overlay(alignment: .bottomTrailing) { card }
        .overlay {
            if store.plan == nil { EmptyNote(symbol: "map", text: game.connected ? "Loading city map…" : "Game offline") }
        }
        .clipShape(RoundedRectangle(cornerRadius: 14, style: .continuous))
        .contentShape(Rectangle())
        .onContinuousHover { phase in
            switch phase {
            case .active(let at):
                pointer = at
                watch.active = true
            case .ended:
                pointer = nil
                watch.active = false
            }
        }
        .onChange(of: size, initial: true) { area = size }
        .onAppear {
            watch.start { pan, zoom in
                let now = view(in: area)
                if zoom != 0 { zoomed(by: 1 + Double(zoom) * 1.4, at: pointer, area) } else if pan != .zero {
                    following = false
                    scale = now.scale
                    centre = now.centre - SIMD2(Double(pan.width), Double(pan.height)) / now.scale
                }
            }
        }
        .onDisappear { watch.stop() }
        .gesture(
            DragGesture(minimumDistance: 3)
                .onChanged { drag in
                    let start = held ?? shown.centre
                    if held == nil { held = shown.centre }
                    following = false
                    scale = shown.scale
                    centre = start - SIMD2(Double(drag.translation.width), Double(drag.translation.height)) / shown.scale
                }
                .onEnded { _ in held = nil }
        )
        .grabbable(held != nil)
        .simultaneousGesture(SpatialTapGesture(count: 2).onEnded { tap in zoomed(by: 2.5, at: tap.location, size) })
        .simultaneousGesture(SpatialTapGesture().onEnded { tap in choose(at: tap.location, shown.scale, point, ground) })
    }

    private func zoomed(by factor: Double, at place: CGPoint?, _ size: CGSize) {
        guard let plan = store.plan else { return }
        let now = view(in: size)
        let fit = min(Double(size.width) / plan.size.x, Double(size.height) / plan.size.y)
        let next = min(max(now.scale * factor, fit), 90)
        // What is under the pointer stays under it, unless the player is being followed.
        let at = place.map { SIMD2(Double($0.x - size.width / 2), Double($0.y - size.height / 2)) } ?? .zero
        centre = now.centre + at / now.scale - at / next
        scale = next <= fit * 1.001 ? 0 : next
    }

    private func choose(at tap: CGPoint, _ scale: Double, _ point: (SIMD2<Double>) -> CGPoint, _ ground: (CGPoint) -> SIMD2<Double>) {
        let near = game.places.compactMap { place in place.metres.map { (place, hypot(point($0).x - tap.x, point($0).y - tap.y)) } }.min { $0.1 < $1.1 }
        if layers.contains(.places), let near, near.1 < 14 {
            if game.connected {
                chosen = near.0
            } else {
                // The place the next session starts at. A second click gives it back to the game.
                studio.runs.start(at: near.0.id == studio.runs.options.site ? nil : near.0.id)
            }
            return
        }
        chosen = nil
        // Close up, a shape leads to the entity it belongs to.
        guard scale > MapPage.close, layers.contains(.shapes) else { return }
        let at = ground(tap)
        let under = store.shapes.filter { shape in shape.entity != nil && simd_distance(SIMD2(shape.centre.x, shape.centre.y), at) < max(shape.half.x, shape.half.y, 0.25) }
        if let entity = under.min(by: { max($0.half.x, $0.half.y) < max($1.half.x, $1.half.y) })?.entity, let known = game.entities.first(where: { $0.id == entity }) {
            navigator.open(ObjectRef(.scene, "entity", known.id, title: known.name))
        }
    }

    private func loaded(_ context: GraphicsContext, _ plan: CityPlan, _ scale: Double, _ point: (SIMD2<Double>) -> CGPoint) {
        let side = plan.cell.x
        guard side * scale > 1.5 else {
            // Far out the parcels are specks, so the area they cover is outlined instead.
            guard let low = store.parcels.map(\.x).min(), let high = store.parcels.map(\.x).max(), let top = store.parcels.map(\.y).min(), let foot = store.parcels.map(\.y).max() else { return }
            let a = point(SIMD2(Double(low), Double(top)) * side), b = point(SIMD2(Double(high + 1), Double(foot + 1)) * side)
            context.stroke(Path(CGRect(x: a.x, y: a.y, width: b.x - a.x, height: b.y - a.y)), with: .color(Theme.blue.opacity(0.8)), lineWidth: 1)
            return
        }
        for parcel in store.parcels {
            let a = point(SIMD2(Double(parcel.x), Double(parcel.y)) * side)
            let box = CGRect(x: a.x, y: a.y, width: side * scale, height: side * scale).insetBy(dx: 0.5, dy: 0.5)
            let weight = [0.34, 0.2, 0.11, 0.05][min(max(parcel.detail, 0), 3)]
            context.fill(Path(box), with: .color(Theme.blue.opacity(weight * 0.6)))
            context.stroke(Path(box), with: .color(Theme.blue.opacity(weight)), lineWidth: 1)
        }
    }

    private func storms(_ context: GraphicsContext, _ scale: Double, _ point: (SIMD2<Double>) -> CGPoint) {
        let tint = Color(hex: 0x7FB8FF)
        for storm in store.storms {
            let now = store.strength > 0 ? storm.centre(at: store.clock) : nil
            guard now != nil || storm.id == looked else { continue }
            var line = Path()
            line.move(to: point(storm.from))
            line.addLine(to: point(storm.to))
            context.stroke(line, with: .color(tint.opacity(0.7)), style: StrokeStyle(lineWidth: 1.5, dash: [6, 5]))
            let strike = point(storm.strikeAt)
            var cross = Path()
            for (dx, dy) in [(-5.0, -5.0), (-5, 5)] {
                cross.move(to: CGPoint(x: strike.x + dx, y: strike.y + dy))
                cross.addLine(to: CGPoint(x: strike.x - dx, y: strike.y - dy))
            }
            context.stroke(cross, with: .color(Theme.amber), lineWidth: 2)
            let centre = point(now ?? storm.from), radius = store.reach * scale
            let circle = Path(ellipseIn: CGRect(x: centre.x - radius, y: centre.y - radius, width: 2 * radius, height: 2 * radius))
            context.fill(circle, with: .color(tint.opacity(now == nil ? 0.05 : 0.08 + 0.12 * store.strength)))
            context.stroke(circle, with: .color(tint.opacity(now == nil ? 0.4 : 0.9)), lineWidth: 1.5)
        }
    }

    private func solids(_ context: GraphicsContext, _ scale: Double, _ point: (SIMD2<Double>) -> CGPoint) {
        // The largest first, so that what stands on something is drawn over it.
        for shape in store.shapes.sorted(by: { $0.half.x * $0.half.y > $1.half.x * $1.half.y }) {
            var path = Path()
            if shape.shape == "sphere" {
                let at = point(SIMD2(shape.centre.x, shape.centre.y)), radius = shape.half.x * scale
                path.addEllipse(in: CGRect(x: at.x - radius, y: at.y - radius, width: 2 * radius, height: 2 * radius))
            } else {
                path.addLines(shape.footprint.map(point))
                path.closeSubpath()
            }
            let tint: Color
            switch shape.kind {
            case "body": tint = Theme.amber
            case "fixture": tint = Theme.green
            case "driven": tint = Theme.gold
            default: tint = Theme.text
            }
            let weight = shape.kind == "static" ? 0.35 : shape.asleep ? 0.45 : 0.95
            context.fill(path, with: .color(tint.opacity(weight * 0.14)))
            context.stroke(path, with: .color(tint.opacity(weight)), lineWidth: 1)
        }
        for contact in store.contacts {
            let at = point(contact)
            context.fill(Path(ellipseIn: CGRect(x: at.x - 2.5, y: at.y - 2.5, width: 5, height: 5)), with: .color(Theme.red))
        }
    }

    /// Writes a name where there is room for it, and says whether there was.
    @discardableResult
    private func write(_ context: GraphicsContext, _ text: Text, at place: CGPoint, anchor: UnitPoint, _ taken: inout [CGRect]) -> Bool {
        let resolved = context.resolve(text)
        let size = resolved.measure(in: CGSize(width: 400, height: 60))
        let box = CGRect(x: place.x - size.width * anchor.x, y: place.y - size.height * anchor.y, width: size.width, height: size.height)
        guard !taken.contains(where: { $0.intersects(box) }) else { return false }
        context.draw(resolved, in: box)
        taken.append(box.insetBy(dx: -4, dy: -2))
        return true
    }

    private func districts(_ context: GraphicsContext, _ plan: CityPlan, _ point: (SIMD2<Double>) -> CGPoint, _ taken: inout [CGRect]) {
        for label in store.labels.sorted(by: { $0.cells > $1.cells }) where label.cells > 200 {
            write(context, Text(label.name).font(Theme.display(17)).foregroundStyle(Theme.ink.opacity(0.75)), at: point(label.at), anchor: .center, &taken)
        }
    }

    private func pins(_ context: GraphicsContext, _ scale: Double, _ point: (SIMD2<Double>) -> CGPoint, _ taken: inout [CGRect]) {
        for place in game.places {
            guard let at = place.metres.map(point) else { continue }
            let begins = !game.connected && studio.runs.options.review && place.id == studio.runs.options.site
            let picked = place == chosen || begins
            let encounter = place.kind == "encounter"
            let side: CGFloat = picked ? 11 : 7
            var mark = Path()
            if encounter {
                mark.move(to: CGPoint(x: at.x, y: at.y - side * 0.7))
                mark.addLine(to: CGPoint(x: at.x + side * 0.7, y: at.y))
                mark.addLine(to: CGPoint(x: at.x, y: at.y + side * 0.7))
                mark.addLine(to: CGPoint(x: at.x - side * 0.7, y: at.y))
                mark.closeSubpath()
            } else {
                mark.addEllipse(in: CGRect(x: at.x - side / 2, y: at.y - side / 2, width: side, height: side))
            }
            if begins { context.fill(Path(ellipseIn: CGRect(x: at.x - 16, y: at.y - 16, width: 32, height: 32)), with: .color(Theme.gold.opacity(0.22))) }
            context.fill(mark, with: .color(begins ? Theme.gold : encounter ? Theme.red : Theme.ink))
            context.stroke(mark, with: .color(Color(hex: 0x0A0D13)), lineWidth: 1.5)
            let name = Text(place.name).font(Theme.label(11, picked ? .bold : .medium)).foregroundStyle(picked ? Theme.ink : Theme.text)
            write(context, name, at: CGPoint(x: at.x + 10, y: at.y), anchor: .leading, &taken)
        }
    }

    private func actors(_ context: GraphicsContext, _ point: (SIMD2<Double>) -> CGPoint) {
        for actor in game.actors where actor.family != "player" {
            let at = (actor.fields["position"].arrayValue ?? []).compactMap(\.doubleValue)
            guard at.count == 3 else { continue }
            let place = point(SIMD2(at[0], at[1]) / 100)
            context.stroke(Path(ellipseIn: CGRect(x: place.x - 5, y: place.y - 5, width: 10, height: 10)), with: .color(Theme.violet), lineWidth: 2)
        }
    }

    /// The player, pointing the way she faces.
    private func arrow(_ context: GraphicsContext, _ point: (SIMD2<Double>) -> CGPoint) {
        guard let player else { return }
        let at = point(player.at)
        var shape = Path()
        for (index, corner) in [(13.0, 0.0), (-8, 8), (-4, 0), (-8, -8)].enumerated() {
            let turned = CGPoint(x: at.x + corner.0 * cos(player.yaw) - corner.1 * sin(player.yaw), y: at.y + corner.0 * sin(player.yaw) + corner.1 * cos(player.yaw))
            if index == 0 { shape.move(to: turned) } else { shape.addLine(to: turned) }
        }
        shape.closeSubpath()
        context.fill(Path(ellipseIn: CGRect(x: at.x - 18, y: at.y - 18, width: 36, height: 36)), with: .color(Theme.gold.opacity(0.16)))
        context.fill(shape, with: .color(Theme.gold))
        context.stroke(shape, with: .color(Color(hex: 0x0A0D13)), lineWidth: 1.5)
    }

    // MARK: What is said over it

    /// A length that is round and takes a comfortable part of the picture, and what is under the pointer.
    private func foot(_ size: CGSize, _ scale: Double, _ ground: (CGPoint) -> SIMD2<Double>) -> some View {
        let lengths = [0.5, 1, 2, 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000]
        let length = lengths.last { $0 * scale <= 130 } ?? 0.5
        let at = pointer.map(ground)
        let cell = at.flatMap { store.plan?[$0] }
        return HStack(spacing: 14) {
            VStack(alignment: .leading, spacing: 3) {
                Text(length >= 1000 ? "\(Property.trimmed(length / 1000)) km" : "\(Property.trimmed(length)) m").font(Theme.label(11, .medium)).foregroundStyle(Theme.text)
                Rectangle().fill(Theme.text).frame(width: CGFloat(length * scale), height: 2)
            }
            if let at, let cell {
                Text([cell.district, cell.water ? "water" : cell.use, "\(Int(at.x)), \(Int(at.y)) m"].joined(separator: " · ")).font(Theme.label(12)).foregroundStyle(Theme.text).monospacedDigit()
            }
        }
        .padding(.horizontal, 12).padding(.vertical, 8)
        .background(RoundedRectangle(cornerRadius: 10, style: .continuous).fill(Color.black.opacity(0.55)))
        .padding(12)
        .allowsHitTesting(false)
    }

    @ViewBuilder private var card: some View {
        if let chosen {
            VStack(alignment: .leading, spacing: 10) {
                HStack(spacing: 8) {
                    Text(chosen.name).font(Theme.display(20)).foregroundStyle(Theme.ink)
                    Chip(text: chosen.kind, tint: chosen.kind == "encounter" ? Theme.red : Theme.text)
                }
                HStack(spacing: 6) {
                    if !chosen.district.isEmpty, chosen.district != chosen.name { Text(chosen.district) }
                    if let player, let there = chosen.metres {
                        let away = simd_distance(player.at, there)
                        Text(away < 1000 ? "\(Int(away)) m away" : "\(Property.trimmed((away / 100).rounded() / 10)) km away")
                    }
                }
                .font(Theme.label(12)).foregroundStyle(Theme.muted)
                if game.connected {
                    PillButton(symbol: "arrow.right.circle.fill", title: "Teleport", prominent: true) { game.go(to: chosen) }
                        .disabled(!game.canRelocate)
                        .opacity(game.canRelocate ? 1 : 0.45)
                        .help(game.canRelocate ? "Teleport player to this location." : "Relocation requires a Review session.")
                }
            }
            .padding(14)
            .background(RoundedRectangle(cornerRadius: 14, style: .continuous).fill(Color(hex: 0x12151D).opacity(0.94)))
            .overlay(RoundedRectangle(cornerRadius: 14, style: .continuous).strokeBorder(Theme.hairline))
            .padding(12)
        }
    }
}

// MARK: - The day

/// The whole day as a line: the hours, the storms that will cross the city, and the time it is.
/// Dragging moves the time, and a click on a storm goes to where it begins.
private struct DayStrip: View {
    let clock: Double
    let storms: [StormTrack]
    let editable: Bool
    @Binding var looked: Int?
    let set: (Double) -> Void
    @State private var asked: Double?

    private static let hours = [23, 2, 5, 8, 11, 14, 17, 20]

    var body: some View {
        GeometryReader { proxy in
            let width = proxy.size.width
            let place: (Double) -> CGFloat = { width * CGFloat($0 / CityClock.day) }
            let time: (CGFloat) -> Double = { min(max(Double($0 / max(width, 1)), 0), 0.9998) * CityClock.day }
            let now = asked ?? clock
            ZStack(alignment: .topLeading) {
                RoundedRectangle(cornerRadius: 8, style: .continuous).fill(Theme.well).frame(height: 30)
                ForEach(0..<24, id: \.self) { hour in
                    Rectangle().fill(Color.white.opacity(hour % 3 == 2 ? 0.2 : 0.08)).frame(width: 1, height: 30).offset(x: place(CityClock.seconds(hour: hour)))
                }
                ForEach(storms) { storm in
                    ForEach(Array(DayStrip.parts(storm).enumerated()), id: \.offset) { _, part in
                        RoundedRectangle(cornerRadius: 4, style: .continuous).fill(Color(hex: 0x7FB8FF).opacity(storm.id == looked ? 0.95 : 0.5))
                            .frame(width: max(place(part.1 - part.0), 3), height: 14).offset(x: place(part.0), y: 8)
                    }
                    Rectangle().fill(Theme.amber).frame(width: 2, height: 20).offset(x: place(storm.strikes) - 1, y: 5)
                }
                ForEach(DayStrip.hours, id: \.self) { hour in
                    Text(String(format: "%02d:00", hour)).font(Theme.label(10)).foregroundStyle(Theme.muted).fixedSize().offset(x: place(CityClock.seconds(hour: hour)) + (hour == 23 ? 0 : -14), y: 34)
                }
                Rectangle().fill(Theme.gold).frame(width: 2, height: 34).offset(x: place(now) - 1, y: -2)
                Text(CityClock.text(now)).font(Theme.label(11, .bold)).foregroundStyle(Theme.onGold).monospacedDigit()
                    .padding(.horizontal, 7).frame(height: 18).background(Capsule().fill(Theme.gold)).fixedSize()
                    .offset(x: min(max(place(now) - 22, 0), width - 46), y: -20)
            }
            .contentShape(Rectangle().inset(by: -4))
            .gesture(
                DragGesture(minimumDistance: 0)
                    .onChanged { drag in if editable { asked = time(drag.location.x) } }
                    .onEnded { drag in
                        guard editable, let wanted = asked else { return }
                        asked = nil
                        let still = abs(drag.translation.width) < 3
                        let storm = still ? DayStrip.storm(at: wanted, in: storms) : nil
                        set(storm.map { max($0.starts - 4, 0) } ?? wanted)
                    }
            )
            .onContinuousHover { phase in
                if case .active(let at) = phase { looked = DayStrip.storm(at: time(at.x), in: storms)?.id } else { looked = nil }
            }
            .pointerStyle(editable ? (looked == nil ? .columnResize : .link) : nil)
        }
        .frame(height: 48)
        .padding(.top, 20)
        .help(editable ? "Drag to scrub time of day. Click a storm to jump to its start." : "Time-of-day control requires a Review session.")
    }

    /// A storm that runs past the end of the day comes in two parts.
    private static func parts(_ storm: StormTrack) -> [(Double, Double)] {
        storm.ends >= storm.starts ? [(storm.starts, storm.ends)] : [(storm.starts, CityClock.day), (0, storm.ends)]
    }

    private static func storm(at clock: Double, in storms: [StormTrack]) -> StormTrack? {
        storms.first { parts($0).contains { clock >= $0.0 - 8 && clock <= $0.1 + 8 } }
    }
}

extension Studio {
    /// Where the player is and what the sky does there.
    func inspectCity() -> Inspection {
        var found = Inspection(kind: "City", title: game.here["district"].stringValue ?? "City")
        guard game.connected else { return found }
        found.marks = [("live", Theme.green)]
        if let clock = game.here["clockSeconds"].doubleValue { found.properties.append(Property(id: "time", label: "Time", value: .string(CityClock.text(clock)), kind: .readout)) }
        // The clock in seconds, and the weather front's, are for tools.
        found.properties += Property.readouts(game.here).filter { !["district", "clockSeconds", "daySeconds", "loopPhaseSeconds", "loopSeconds"].contains($0.id) }
        return found
    }
}
