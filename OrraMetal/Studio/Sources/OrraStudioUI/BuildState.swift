import Foundation
import OrraKit
import SwiftUI

/// What the build's record said when it found the game behind: which product, and after which input.
struct StaleReason: Equatable {
    /// The product that is behind, as the record names it: "Saved/OrraMetal/Nell.o".
    let product: String
    /// The input written after the product was made. Nil when the record names none, which is how it speaks of
    /// a product it has never verified.
    let input: String?

    /// Reads the record's sentence. It has two forms, both written by OrraMetal/Provenance.py:
    /// "stale <product> after <input>" and "unverified <product>, run OrraMetal/build.sh". Anything else is
    /// not a reason it gives, and nothing is made of it.
    init?(_ why: String) {
        if why.hasPrefix("stale ") {
            let rest = why.dropFirst("stale ".count)
            guard let split = rest.range(of: " after ") else { return nil }
            product = String(rest[..<split.lowerBound])
            input = String(rest[split.upperBound...])
        } else if why.hasPrefix("unverified ") {
            product = String(why.dropFirst("unverified ".count).prefix { $0 != "," })
            input = nil
        } else {
            return nil
        }
        if product.isEmpty || input?.isEmpty == true { return nil }
    }
}

/// The state of the game's build in one word, with its colour and, when the game is behind, why. The list of
/// runs and the build's own page both say it, so it is worked out here and nowhere else.
struct BuildState: Equatable {
    enum Kind: Equatable {
        case waiting
        case building
        case missing
        case stale
        case current
    }

    let kind: Kind
    /// How many jobs are in line for the machine while a build waits.
    let ahead: Int
    /// Whether the game on disk is behind the files, by the record's measure or by what has changed since the
    /// last verified build read them. It stays true while a build that will cure it waits or runs.
    let behind: Bool
    /// A sentence for the tooltip. For a stale game it says what left it behind.
    let why: String
    /// What the record names as the cause, when the game is stale by the record's own measure.
    let reason: StaleReason?

    /// The facts are the ones `RunsModel` keeps: the build in hand, the line for the machine, when the game was
    /// made, what the record says of it, and what has changed since the last verified build read its inputs.
    init(active: Job?, waiting: Int, built: Date?, outOfDate: Bool, staleWhy: String, changed: BuildDifference?) {
        let differs = !(changed?.isEmpty ?? true)
        ahead = waiting
        behind = outOfDate || differs
        if let active {
            kind = active.state == .queued ? .waiting : .building
            reason = nil
            why = kind == .waiting ? "Queued (waiting for build lock)" : "Build in progress"
        } else if built == nil {
            kind = .missing
            reason = nil
            why = "No binary built"
        } else if behind {
            kind = .stale
            reason = outOfDate ? StaleReason(staleWhy) : nil
            if let reason, let input = reason.input {
                why = BuildState.short(reason.product) + " is older than " + input
            } else if let reason {
                why = BuildState.short(reason.product) + " has not been verified by a build"
            } else if outOfDate, !staleWhy.isEmpty {
                // Words of the record's that are not understood are still its words.
                why = staleWhy
            } else if let changed, let first = (changed.changed + changed.removed).first {
                let others = changed.count - 1
                why = first + (others > 0 ? " and \(others) more are" : " is") + " not as the last build read " + (others > 0 ? "them" : "it")
            } else {
                why = "The game is behind, and nothing says why"
            }
        } else {
            kind = .current
            reason = nil
            why = "The game is what the files would build now"
        }
    }

    /// What has changed since the last build is kept up only while the build's page is on screen. At any other
    /// time it is what was true when the page was last looked at, so it is left out and the record alone decides.
    @MainActor init(_ runs: RunsModel) {
        self.init(
            active: runs.activeBuild, waiting: runs.waiting, built: runs.built, outOfDate: runs.outOfDate, staleWhy: runs.staleWhy,
            changed: runs.watchingBuild ? runs.changed : nil)
    }

    /// A product by its own name, without the folder the build puts it in.
    static func short(_ path: String) -> String { (path as NSString).lastPathComponent }

    var word: String {
        switch kind {
        case .waiting: return "waiting" + (ahead > 0 ? " · \(ahead) queued" : "")
        case .building: return "building"
        case .missing: return "not built"
        case .stale: return "stale"
        case .current: return "current"
        }
    }

    var tint: Color {
        switch kind {
        case .waiting: return Theme.amber
        case .building: return Theme.blue
        case .missing: return Theme.red
        case .stale: return Theme.gold
        case .current: return Theme.green
        }
    }
}
