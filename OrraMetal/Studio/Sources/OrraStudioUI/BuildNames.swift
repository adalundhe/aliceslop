import Foundation
import Observation
import OrraKit

/// What a kept build is called besides when it was made: what set it apart from the build before it. A build
/// is known to the project by a digest, which tells a person nothing; its record says what went into it.
struct BuildName: Equatable {
    /// A word or two for the list: "3 inputs · Nell".
    let apart: String
    /// The same at length, for the tooltip.
    let detail: String

    /// The record of a build that could not be read has nothing to say, and says so.
    static let unreadable = BuildName(apart: "unreadable", detail: "This build's record could not be read.")
    /// The record of the build before is what a build is held against. When that one cannot be read, what set
    /// this one apart is not known, and it is not called the oldest.
    static let unknown = BuildName(apart: "", detail: "The record of the build before it could not be read, so what set this one apart is not known.")

    init(apart: String, detail: String) {
        self.apart = apart
        self.detail = detail
    }

    /// From a build's record and how it differs from the build before it: how many inputs differ, and which
    /// products were made from them. One or two units are named, and more are counted; the tooltip names them all.
    /// With no difference to go by, it is the oldest build kept.
    init(_ record: BuildRecord, difference: BuildDifference?) {
        guard let difference else {
            self.init(apart: "earliest record", detail: "The oldest build kept, made from \(record.inputs.count) inputs.")
            return
        }
        guard !difference.isEmpty else {
            self.init(apart: "unchanged inputs", detail: "Made from the same inputs as the build before it.")
            return
        }
        let units = difference.units.map(BuildName.product)
        var short = difference.count == 0 ? "compiler settings" : difference.count == 1 ? "1 input" : "\(difference.count) inputs"
        switch units.count {
        case 0: if difference.shaders { short += " · shaders" }
        case 1, 2: short += " · " + units.joined(separator: ", ")
        case record.units.count: short += " · all units"
        default: short += " · \(units.count) units"
        }
        var lines: [String] = []
        if difference.count > 0 {
            let files = difference.changed.map { "modified  " + $0 } + difference.added.map { "added  " + $0 } + difference.removed.map { "removed  " + $0 }
            lines.append((difference.count == 1 ? "1 input differs" : "\(difference.count) inputs differ") + " from the build before it")
            lines += files.prefix(8)
            if files.count > 8 { lines.append("and \(files.count - 8) more") }
        }
        if !units.isEmpty {
            lines.append("Recompiled: " + units.prefix(16).joined(separator: ", ") + (units.count > 16 ? " and \(units.count - 16) more" : ""))
        }
        if difference.shaders { lines.append("The shaders are made from something that differs.") }
        if difference.compiler { lines.append("The compiler's settings differ.") }
        self.init(apart: short, detail: lines.joined(separator: "\n"))
    }

    /// A unit by the name of what it makes: "OrraMetal/Game/Characters/Nell/Groom.cpp" is "Groom".
    static func product(_ unit: String) -> String {
        ((unit as NSString).lastPathComponent as NSString).deletingPathExtension
    }
}

/// One kept build as its record gives it, held against the build before it.
struct KeptBuild {
    /// Nil when the record could not be read.
    let record: BuildRecord?
    /// The record of the build before it. Nil for the oldest kept, and when that one could not be read.
    let earlier: BuildRecord?
    /// How the two differ, when both were read.
    let difference: BuildDifference?
    let name: BuildName

    /// Reads a build's record and the one of the build before it, which is nil for the oldest kept. `read` gives
    /// a record by its digest, or nil when it cannot be read.
    init(_ id: String, before: String?, read: (String) -> BuildRecord?) {
        let record = read(id), earlier = before.flatMap(read)
        let difference = record.flatMap { own in earlier.map { own.difference(from: $0) } }
        self.record = record
        self.earlier = earlier
        self.difference = difference
        if let record {
            name = before != nil && earlier == nil ? .unknown : BuildName(record, difference: difference)
        } else {
            name = .unreadable
        }
    }
}

/// The builds the project kept: listed without reading any, and each named from its record only while its
/// row is on screen. A record is a third of a megabyte and there are hundreds, so the list never reads them
/// all: a row asks when it appears, takes its request back when it leaves, and one is read at a time.
@MainActor
@Observable
final class KeptBuilds {
    struct Listed: Identifiable, Equatable, Sendable {
        /// The record's digest, which is the name of its file.
        let id: String
        let date: Date
    }

    /// Newest first.
    private(set) var listed: [Listed] = []
    /// Whether the folder has been looked in, so that "none" is not said before it has.
    private(set) var looked = false
    /// What set each build apart, for those whose records have been read.
    private(set) var names: [String: BuildName] = [:]

    @ObservationIgnored private var workspace: Workspace?
    @ObservationIgnored private var listing = false
    @ObservationIgnored private var reading = false
    /// The rows on screen, and of them the ones still to be read, in the order they asked.
    @ObservationIgnored private var shown: Set<String> = []
    @ObservationIgnored private var wanted: [String] = []
    /// The records read last. The row below needs the older of them again, as the build it is held against.
    @ObservationIgnored private var recent: [BuildRecord] = []
    /// Raised whenever the names are thrown away, so that a record still being read then is not kept as a name.
    @ObservationIgnored private var era = 0

    /// Looks in the folder again, off the main thread. No record is opened.
    func list(from workspace: Workspace) {
        self.workspace = workspace
        guard !listing else { return }
        listing = true
        DispatchQueue.global(qos: .utility).async {
            let found = BuildRecord.list(workspace).map { Listed(id: $0.id, date: $0.date) }
            DispatchQueue.main.async {
                self.listing = false
                self.looked = true
                guard found != self.listed else { return }
                // A name says how a build differs from the one before it, so newer builds above leave every name
                // true. Any other change may have taken away the build a name was held against.
                let grown = found.count >= self.listed.count && Array(found.suffix(self.listed.count)) == self.listed
                self.listed = found
                if !grown {
                    self.era += 1
                    self.names = [:]
                    self.wanted = found.map(\.id).filter(self.shown.contains)
                    self.readNext()
                }
            }
        }
    }

    /// A build's row has come on screen: its record is read, after those that asked before it.
    func show(_ id: String) {
        shown.insert(id)
        if names[id] == nil, !wanted.contains(id) { wanted.append(id) }
        readNext()
    }

    /// A build's row has left the screen. If its record has not been read yet, it need not be.
    func hide(_ id: String) {
        shown.remove(id)
        wanted.removeAll { $0 == id }
    }

    private func readNext() {
        guard !reading, let workspace else { return }
        while let id = wanted.first {
            wanted.removeFirst()
            guard names[id] == nil, let at = listed.firstIndex(where: { $0.id == id }) else { continue }
            reading = true
            let before = listed.indices.contains(at + 1) ? listed[at + 1].id : nil
            let kept = recent, began = era
            DispatchQueue.global(qos: .utility).async {
                let build = KeptBuild(id, before: before) { wanted in kept.first { $0.id == wanted } ?? BuildRecord.read(workspace, id: wanted) }
                DispatchQueue.main.async {
                    self.reading = false
                    self.recent = [build.record, build.earlier].compactMap { $0 }
                    // The list may have changed while this was read. What it was held against then may be gone, so
                    // the build is read again if its row still shows.
                    if began == self.era {
                        self.names[id] = build.name
                    } else if self.shown.contains(id), !self.wanted.contains(id) {
                        self.wanted.append(id)
                    }
                    self.readNext()
                }
            }
            return
        }
    }
}
