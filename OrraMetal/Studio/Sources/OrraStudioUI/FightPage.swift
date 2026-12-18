import OrraKit
import SwiftUI

/// What the fight is now, read many times a second while it is on screen.
@MainActor
@Observable
final class FightStore {
    struct Move: Identifiable, Equatable {
        struct Phase: Equatable {
            let name: String
            let from: Int
            let to: Int
        }
        let name: String
        let kind: String
        let input: String
        let ticks: Int
        let phases: [Phase]
        let prepare: Int
        let cost: Double
        let arms: Double
        let legs: Double?
        let afterMiss: [String]
        let afterHit: [String]
        var id: String { name }
        var title: String { Property.name(name).label }
    }

    /// One side as the page shows it. Its numbers are rounded to what can be seen, so one that drifts further
    /// down changes nothing on the page.
    struct Side: Equatable {
        struct Part: Equatable {
            let name: String
            let state: String
            let function: Int
            let integrity: Int
        }
        let name: String?
        let metres: Double?
        let life: Double
        let back: Double
        let lifeLeft: String
        let lifeFull: String
        let left: Bool
        let right: Bool
        let broken: Bool
        let phase: String
        let progress: Double
        let landed: Bool
        let ills: [String]
        let parts: [Part]

        init?(_ told: JSON) {
            guard !told.isNull else { return nil }
            let full = max(told["lifeFull"].doubleValue ?? 1, 0.001), held = told["guard"], move = told["move"]
            func percent(_ value: JSON, _ usual: Double) -> Int { Int(((value.doubleValue ?? usual) * 100).rounded()) }
            func share(_ value: JSON) -> Double { (min(max((value.doubleValue ?? 0) / full, 0), 1) * 500).rounded() / 500 }
            name = told["name"].stringValue
            metres = told["distanceCm"].doubleValue.map { ($0 / 10).rounded() / 10 }
            life = share(told["life"])
            back = share(told["recoverable"])
            lifeLeft = Property.trimmed(((told["life"].doubleValue ?? 0) * 10).rounded() / 10)
            lifeFull = Property.trimmed(full)
            left = held["left"].boolValue == true
            right = held["right"].boolValue == true
            broken = held["broken"].boolValue == true
            phase = move["phase"].stringValue ?? "rest"
            progress = (min(max(move["progress"].doubleValue ?? 0, 0), 1) * 200).rounded() / 200
            landed = move["landed"].boolValue == true
            ills = (told["afflictions"].arrayValue ?? []).compactMap { $0.stringValue ?? $0["name"].stringValue }
            parts = (told["parts"].arrayValue ?? []).compactMap { part in
                let state = part["state"].stringValue ?? "whole"
                return state == "whole" ? nil : Part(name: part["name"].stringValue ?? "", state: state, function: percent(part["function"], 1), integrity: percent(part["integrity"], 1))
            }
        }
    }

    /// What she attends to, rounded the same way.
    struct Senses: Equatable {
        let target: String?
        let lockedOn: Bool
        let answerable: Bool
        let interest: Double
        let warning: Double
        let contact: Double
        let side: Double

        init(_ told: JSON) {
            func level(_ key: String) -> Double { ((told[key].doubleValue ?? 0) * 200).rounded() / 200 }
            target = told["target"].stringValue
            lockedOn = told["lockedOn"].boolValue == true
            answerable = told["answerable"].boolValue == true
            interest = level("interest")
            warning = level("warning")
            contact = level("contact")
            side = min(max(level("side"), -1), 1)
        }
    }

    private(set) var moves: [Move] = []
    private(set) var rate = 120.0
    private(set) var player: Side?
    private(set) var opponent: Side?
    private(set) var senses = Senses(.null)
    /// The move she is in, and how many ticks into it. The second changes with every answer, so only the line
    /// that shows it reads it.
    private(set) var playing: String?
    private(set) var age: Double?
    private(set) var apparitions: [(type: Int, name: String)] = []
    private(set) var missing = false

    func learn(_ game: StudioModel) async {
        missing = !game.methods.isEmpty && !game.methods.contains { $0.name == "combat.moves" }
        guard moves.isEmpty, !missing else { return }
        if let told = try? await game.ask("combat.moves") {
            rate = told["ticksPerSecond"].doubleValue ?? 120
            moves = (told["moves"].arrayValue ?? []).compactMap { entry in
                guard let name = entry["name"].stringValue, let ticks = entry["ticks"].intValue else { return nil }
                func names(_ key: String) -> [String] { (entry[key].arrayValue ?? []).compactMap(\.stringValue) }
                return Move(
                    name: name, kind: entry["kind"].stringValue ?? "strike", input: entry["input"].stringValue ?? "", ticks: Int(ticks),
                    phases: (entry["phases"].arrayValue ?? []).map {
                        Move.Phase(name: $0["name"].stringValue ?? "", from: Int($0["fromTick"].intValue ?? 0), to: Int($0["toTick"].intValue ?? 0))
                    },
                    prepare: Int(entry["prepareTick"].intValue ?? 0), cost: entry["cost"].doubleValue ?? 0, arms: entry["armsAbove"].doubleValue ?? 0,
                    legs: entry["legsAbove"].doubleValue, afterMiss: names("afterMiss"), afterHit: names("afterHit"))
            }
        }
        if let told = try? await game.ask("world.apparitions") {
            apparitions = (told["apparitions"].arrayValue ?? []).compactMap { entry in
                guard let type = entry["type"].intValue, let name = entry["name"].stringValue else { return nil }
                return (Int(type), name)
            }
        }
    }

    func look(_ game: StudioModel) async {
        guard let told = try? await game.ask("combat.get") else { return }
        let mine = Side(told["player"]), other = Side(told["opponent"]), move = told["player"]["move"]
        if mine != player { player = mine }
        if other != opponent { opponent = other }
        if move["name"].stringValue != playing { playing = move["name"].stringValue }
        if move["ageTicks"].doubleValue != age { age = move["ageTicks"].doubleValue }
    }

    func lookAround(_ game: StudioModel) async {
        if let told = try? await game.ask("player.senses").asSenses, told != senses { senses = told }
    }
}

private extension JSON {
    var asSenses: FightStore.Senses { FightStore.Senses(self) }
}

/// The fight: both sides, every move on one line of time, and what she is attending to.
struct FightPage: View {
    let studio: Studio
    let store: FightStore
    let game: StudioModel

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 12) {
                HStack(spacing: 10) {
                    Text("Fight").font(Theme.display(26)).foregroundStyle(Theme.ink)
                    if game.connected { Chip(text: "live", tint: Theme.green, dot: true) }
                    Spacer(minLength: 0)
                    if game.connected, !store.apparitions.isEmpty { summon }
                }
                if store.missing {
                    Notable(symbol: "info.circle.fill", tint: Theme.blue, text: "Rebuild game binary to enable Combat inspector.")
                } else if !game.connected {
                    OfflineNote(studio: studio, symbol: "figure.fencing", text: "Game offline").padding(.top, 120)
                } else {
                    HStack(alignment: .top, spacing: 12) {
                        FighterCard(store: store, mine: true)
                        FighterCard(store: store, mine: false)
                    }
                    .fixedSize(horizontal: false, vertical: true)
                    AttentionCard(store: store)
                    MovesCard(store: store, game: game)
                }
            }
            .padding(16)
        }
        .scrollIndicators(.never)
        .task(id: game.about["pid"].intValue) {
            await store.learn(game)
            var beat = 0
            while game.connected, !Task.isCancelled {
                if store.moves.isEmpty, beat % 20 == 19 { await store.learn(game) }
                await store.look(game)
                if beat % 4 == 0 { await store.lookAround(game) }
                beat += 1
                try? await Task.sleep(for: .milliseconds(50))
            }
        }
    }

    private var summon: some View {
        HStack(spacing: 8) {
            Text("Summon").font(Theme.label(12)).foregroundStyle(Theme.muted)
            ChoiceField(
                options: ["-"] + store.apparitions.map { String($0.type) }, selected: "-",
                titles: Dictionary(store.apparitions.map { (String($0.type), $0.name) } + [("-", "Choose")], uniquingKeysWith: { first, _ in first })
            ) { pick in
                guard let type = Int(pick) else { return }
                game.call("world.summon", ["type": JSON(type)])
            }
        }
        .disabled(!game.canRelocate)
        .opacity(game.canRelocate ? 1 : 0.45)
        .help(game.canRelocate ? "Spawn selected adversary for combat testing." : "Spawning requires a Review session.")
    }
}

/// One side of it: life, guard or approach, and whatever is hurt.
private struct FighterCard: View {
    let store: FightStore
    let mine: Bool

    var body: some View {
        let side = mine ? store.player : store.opponent
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 8) {
                Text(side?.name ?? (mine ? "Player" : "No opponent")).font(Theme.display(20)).foregroundStyle(side == nil ? Theme.muted : Theme.ink)
                if let metres = side?.metres { Chip(text: "\(Property.trimmed(metres)) m") }
                Spacer(minLength: 0)
                if mine, let side { guards(side) }
            }
            if let side {
                life(side)
                if !mine { approach(side) }
                hurt(side)
            }
        }
        .padding(14)
        .frame(maxWidth: .infinity, minHeight: 112, maxHeight: .infinity, alignment: .topLeading)
        .card()
    }

    private func guards(_ side: FightStore.Side) -> some View {
        HStack(spacing: 6) {
            if side.broken { Chip(text: "guard broken", tint: Theme.red, dot: true) }
            ForEach(["left", "right"], id: \.self) { hand in
                let up = hand == "left" ? side.left : side.right
                Text(hand == "left" ? "L" : "R").font(Theme.label(12, .bold)).foregroundStyle(up ? Theme.onGold : Theme.muted)
                    .frame(width: 24, height: 24).background(Circle().fill(up ? Theme.gold : Color.white.opacity(0.06)))
                    .help(up ? "\(hand.capitalized) guard active" : "\(hand.capitalized) guard inactive")
            }
        }
    }

    private func life(_ side: FightStore.Side) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            GeometryReader { proxy in
                ZStack(alignment: .leading) {
                    Capsule().fill(Theme.well)
                    Capsule().fill(Theme.green.opacity(0.3)).frame(width: proxy.size.width * min(side.life + side.back, 1))
                    Capsule().fill(side.life < 0.3 ? Theme.red : Theme.green).frame(width: max(proxy.size.width * side.life, 4))
                }
            }
            .frame(height: 8)
            HStack(spacing: 6) {
                Text(String(format: "%.0f%%", 100 * side.life)).foregroundStyle(Theme.text).monospacedDigit()
                    .help("\(side.lifeLeft) of \(side.lifeFull)")
                if side.back > 0.001 { Text(String(format: "· %.0f%% recoverable", 100 * side.back)).foregroundStyle(Theme.muted) }
            }
            .font(Theme.label(12)).monospacedDigit()
        }
    }

    private func approach(_ side: FightStore.Side) -> some View {
        let phase = side.phase
        let tint = phase == "call" ? Theme.amber : phase == "reply" ? Theme.green : Theme.muted
        return HStack(spacing: 10) {
            Text(phase == "call" ? "Attacking" : phase == "reply" ? "Counter window" : "Idle").font(Theme.label(12, .bold)).foregroundStyle(tint).frame(width: 96, alignment: .leading)
            GeometryReader { proxy in
                ZStack(alignment: .leading) {
                    Capsule().fill(Theme.well)
                    Capsule().fill(tint).frame(width: max(proxy.size.width * side.progress, 3))
                }
            }
            .frame(height: 6)
            if side.landed { Chip(text: "landed", tint: Theme.red, dot: true) }
        }
    }

    @ViewBuilder private func hurt(_ side: FightStore.Side) -> some View {
        if side.parts.isEmpty && side.ills.isEmpty {
            Text("No injuries").font(Theme.label(12)).foregroundStyle(Theme.muted)
        } else {
            FlowLayout(spacing: 6) {
                ForEach(side.ills, id: \.self) { Chip(text: Property.name($0).label, tint: Theme.violet, dot: true) }
                ForEach(Array(side.parts.enumerated()), id: \.offset) { _, part in
                    Chip(text: "\(Property.name(part.name).label) \(part.state)", tint: part.state == "hurt" ? Theme.amber : Theme.red)
                        .help("Function \(part.function)% · Integrity \(part.integrity)%")
                }
            }
        }
    }
}

/// What she watches, how close its blow is and which side it comes from.
private struct AttentionCard: View {
    let store: FightStore

    var body: some View {
        let senses = store.senses
        VStack(alignment: .leading, spacing: 10) {
            HStack(spacing: 8) {
                Text("Target").font(Theme.label(12)).foregroundStyle(Theme.muted)
                Text(senses.target ?? "None").font(Theme.label(15, .bold)).foregroundStyle(Theme.ink).lineLimit(1)
                if senses.lockedOn { Chip(text: "locked on", tint: Theme.gold, dot: true) }
                if senses.answerable { Chip(text: "parry window", tint: Theme.green, dot: true) }
                Spacer(minLength: 0)
            }
            HStack(spacing: 22) {
                Meter(label: "Interest", value: senses.interest, tint: Theme.blue)
                Meter(label: "Warning", value: senses.warning, tint: Theme.amber)
                Meter(label: "Contact", value: senses.contact, tint: Theme.red)
                HStack(spacing: 8) {
                    Text("L").font(Theme.label(11)).foregroundStyle(Theme.muted)
                    GeometryReader { proxy in
                        ZStack {
                            Capsule().fill(Theme.well).frame(height: 6)
                            Rectangle().fill(Theme.hairline).frame(width: 1, height: 12)
                            Circle().fill(senses.target == nil ? Theme.muted : Theme.ink).frame(width: 10, height: 10).offset(x: proxy.size.width / 2 * senses.side * 0.94)
                        }
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                    }
                    .frame(height: 12)
                    Text("R").font(Theme.label(11)).foregroundStyle(Theme.muted)
                }
                .frame(width: 120)
                .help("Incoming attack direction (left to right)")
            }
        }
        .padding(14)
        .card()
    }
}

/// How far into her move she is: the one thing on the page that moves with every answer.
private struct Playhead: View {
    let store: FightStore
    let longest: Double

    var body: some View {
        GeometryReader { proxy in
            if let age = store.age {
                Rectangle().fill(Theme.ink).frame(width: 2, height: 24).offset(x: proxy.size.width * min(age, longest) / longest - 1)
            }
        }
    }
}

/// Every move as a bar of its phases, all against one line of time.
private struct MovesCard: View {
    let store: FightStore
    let game: StudioModel
    @State private var looked: String?

    /// The phases in the order they come. The first three are the checked chart colours; recovery,
    /// when nothing can happen, steps back.
    private static let tints: [String: Color] = [
        "windup": Color(hex: 0x338CED), "active": Color(hex: 0xE76624), "followThrough": Color(hex: 0x00A888), "recovery": Color(hex: 0x4A5366),
    ]
    private static let names: [(key: String, title: String)] = [("windup", "Windup"), ("active", "Active"), ("followThrough", "Follow-through"), ("recovery", "Recovery")]
    private static let label: CGFloat = 148

    var body: some View {
        let longest = Double(store.moves.map(\.ticks).max() ?? 120)
        let playing = store.playing.flatMap { name in store.moves.first { $0.name == name } }
        let shown = store.moves.first { $0.name == looked } ?? playing
        VStack(alignment: .leading, spacing: 8) {
            HStack(spacing: 14) {
                Text("Moves").font(Theme.label(15, .bold)).foregroundStyle(Theme.ink)
                ForEach(MovesCard.names, id: \.key) { phase in
                    HStack(spacing: 5) {
                        RoundedRectangle(cornerRadius: 2).fill(MovesCard.tints[phase.key] ?? Theme.muted).frame(width: 10, height: 10)
                        Text(phase.title).font(Theme.label(11)).foregroundStyle(Theme.text)
                    }
                }
                Spacer(minLength: 0)
            }
            ruler(longest)
            ForEach(store.moves) { move in
                let follows = shown.map { ($0.afterHit.contains(move.name), $0.afterMiss.contains(move.name)) } ?? (false, false)
                HStack(spacing: 10) {
                    Button {
                        game.call("input.press", ["action": .string(move.input)])
                    } label: {
                        HStack(spacing: 6) {
                            Image(systemName: "play.fill").font(.system(size: 8)).foregroundStyle(Theme.gold)
                            Text(move.title).font(Theme.label(13, move == playing ? .bold : .medium)).foregroundStyle(move == playing ? Theme.gold : Theme.ink).lineLimit(1)
                            Spacer(minLength: 0)
                            if follows.0 || follows.1 {
                                Text(follows.0 && follows.1 ? "chain" : follows.0 ? "on hit" : "on miss").font(Theme.label(10)).foregroundStyle(Theme.green)
                            }
                        }
                        .frame(width: MovesCard.label, height: 24).contentShape(Rectangle())
                    }
                    .buttonStyle(.studio)
                    .help("Trigger move")
                    bar(move, longest, dimmed: store.playing != nil && move != playing)
                        .overlay { if move == playing { Playhead(store: store, longest: longest) } }
                    Text(Property.trimmed((Double(move.ticks) / store.rate * 100).rounded() / 100) + " s").font(Theme.mono(11.5)).foregroundStyle(Theme.text).monospacedDigit()
                        .frame(width: 52, alignment: .trailing)
                }
                .onHover { inside in if inside { looked = move.name } else if looked == move.name { looked = nil } }
            }
            if let shown { note(shown) }
        }
        .padding(14)
        .card()
    }

    private func ruler(_ longest: Double) -> some View {
        HStack(spacing: 10) {
            Color.clear.frame(width: MovesCard.label, height: 1)
            GeometryReader { proxy in
                let seconds = longest / store.rate
                let step = seconds > 2 ? 0.5 : 0.25
                ForEach(Array(stride(from: 0, through: seconds, by: step).enumerated()), id: \.offset) { _, at in
                    Text(Property.trimmed(at)).font(Theme.label(10)).foregroundStyle(Theme.muted).fixedSize().offset(x: proxy.size.width * at / seconds)
                }
            }
            .frame(height: 12)
            Color.clear.frame(width: 52, height: 1)
        }
    }

    private func bar(_ move: FightStore.Move, _ longest: Double, dimmed: Bool) -> some View {
        GeometryReader { proxy in
            let place: (Double) -> CGFloat = { proxy.size.width * CGFloat($0 / longest) }
            ZStack(alignment: .leading) {
                ForEach(Array(move.phases.enumerated()), id: \.offset) { _, phase in
                    // Both ends of a phase belong to it, so it is one tick longer than their difference.
                    RoundedRectangle(cornerRadius: 3, style: .continuous).fill(MovesCard.tints[phase.name] ?? Theme.muted)
                        .opacity(dimmed ? 0.45 : 1)
                        .frame(width: max(place(Double(phase.to - phase.from + 1)) - 2, 2), height: 16).offset(x: place(Double(phase.from)))
                        .help("\(MovesCard.names.first { $0.key == phase.name }?.title ?? phase.name): ticks \(phase.from) to \(phase.to), \(Int((Double(phase.to - phase.from + 1) / store.rate * 1000).rounded())) ms")
                }
            }
            .frame(maxHeight: .infinity)
        }
        .frame(height: 24)
    }

    /// What the move asks of her. What may follow it is marked on the moves themselves.
    private func note(_ move: FightStore.Move) -> some View {
        HStack(spacing: 6) {
            Text(move.title).font(Theme.label(12, .bold)).foregroundStyle(Theme.ink)
            Chip(text: "cost \(Property.trimmed(move.cost))").help("Exertion cost")
            Chip(text: "arms ≥ \(Property.trimmed(move.arms))").help("Minimum required arm capacity")
            if let legs = move.legs { Chip(text: "legs ≥ \(Property.trimmed(legs))").help("Minimum required leg capacity") }
        }
        .padding(.top, 4)
    }
}
