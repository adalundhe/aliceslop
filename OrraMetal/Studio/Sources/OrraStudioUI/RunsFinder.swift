import Foundation
import OrraKit

/// One thing the Runs list holds and can open: a job, a file a run left for finding a fault with, a batch of tests,
/// a test, a film or a build.
///
/// The list is made of these whatever they are, so that one field can look through all of them at once.
struct RunEntry: Identifiable, Equatable {
    /// The short heading a thing is found under. The order here is the order of headings that answer equally well.
    enum Part: String, CaseIterable {
        case jobs = "Jobs"
        case diagnostics = "Diagnostics"
        case batches = "Batches"
        case tests = "Tests"
        case films = "Films"
        case builds = "Builds"
    }

    let part: Part
    /// What opening it opens.
    let ref: ObjectRef
    let title: String
    /// A word or two beside the title, where the heading does not already say it: the folder a film is in.
    let note: String
    /// The title in lower case, and everything that finds the thing. Both are worked out once, because a find
    /// looks through every test and every film at each keystroke.
    let lower: String
    let match: String

    var id: String { ref.id }

    /// `also` is what finds the thing besides its title: a film's path, a batch's tests, a build's digest. The
    /// heading's own word is added, so that typing "films" lists the films.
    init(_ part: Part, _ ref: ObjectRef, title: String, note: String = "", also: String = "") {
        self.part = part
        self.ref = ref
        self.title = title
        self.note = note
        lower = title.lowercased()
        match = lower + " " + also.lowercased() + " " + part.rawValue.lowercased()
    }

    /// The words a name is made of, in lower case: "RemoteProtocolTest" is remote, protocol and test, and
    /// "street-again" is street and again.
    static func words(of name: String) -> [String] {
        var out: [String] = []
        var word = ""
        for character in name {
            if !(character.isLetter || character.isNumber) {
                if !word.isEmpty { out.append(word.lowercased()) }
                word = ""
            } else if character.isUppercase, let last = word.last, last.isLowercase || last.isNumber {
                out.append(word.lowercased())
                word = String(character)
            } else {
                word.append(character)
            }
        }
        if !word.isEmpty { out.append(word.lowercased()) }
        return out
    }

    /// Everything the list holds. Each part keeps the order it is given in, which is the order it is listed in:
    /// jobs, diagnostics, films and builds newest first, tests by name. A job's state is said in the Runs editor's own
    /// words.
    @MainActor static func all(
        state: String, jobs: [Job], diagnostics: [DiagnosticFile] = [], batches: [TestSuiteGroup], tests: [String], films: [Film], builds: [(id: String, date: Date)],
        now: Date = Date(), calendar: Calendar = .current
    ) -> [RunEntry] {
        // How the last run of each test and each batch ended, by the title the run was given. A test or a batch is
        // found by that too, so "failed" lists what failed.
        var ended: [String: String] = [:]
        for job in jobs.reversed() where job.kind == "test" { ended[job.title] = RunsEditor.word(job) }
        var out = jobs.map { job in
            RunEntry(.jobs, ObjectRef(.runs, "job", job.id, title: job.title), title: job.title, note: RunsEditor.word(job), also: job.kind + " " + RunsEditor.word(job))
        }
        out += diagnostics.map { file in
            RunEntry(.diagnostics, ObjectRef(.runs, "diagnostic", file.path, title: file.name), title: file.name, note: file.kind.rawValue, also: file.kind.rawValue + " " + file.path)
        }
        out += batches.map { batch in
            RunEntry(.batches, ObjectRef(.runs, "group", batch.id, title: batch.title), title: batch.title, also: ([batch.id, ended[batch.runTitle] ?? ""] + batch.suites).joined(separator: " "))
        }
        out += tests.map { name in RunEntry(.tests, ObjectRef(.runs, "test", name, title: name), title: name, also: ended[name] ?? "") }
        out += films.map { film in
            RunEntry(.films, ObjectRef(.runs, "film", film.path, title: film.name), title: film.name, note: (film.folder as NSString).lastPathComponent, also: film.path)
        }
        out.append(RunEntry(.builds, ObjectRef(.runs, "build", "now", title: "Build"), title: "Now", note: state, also: state))
        out += builds.map { build in
            RunEntry(
                .builds, ObjectRef(.runs, "kept", build.id, title: "Build " + RunTime.dated(build.date, now: now, calendar: calendar)),
                title: RunTime.brief(build.date, now: now, calendar: calendar), also: build.id)
        }
        return out
    }
}

extension TestSuiteGroup {
    /// The title a run of the whole batch has, which is how its last run is found again. `RunsModel.run(group:)`
    /// gives it.
    var runTitle: String { title + " suite" }
}

/// What the one field of the Runs list finds, and in what order.
enum RunsFinder {
    /// The things of one part that answer what was typed, the best first.
    struct Found: Identifiable, Equatable {
        let part: RunEntry.Part
        let entries: [RunEntry]
        var id: String { part.rawValue }
    }

    /// How well a thing answers the words typed, least first. Every word must be found in it somewhere; the
    /// first word decides the place, as it does in the search field at the top of the window.
    ///   0  its title is the word
    ///   1  its title begins with it
    ///   2  a word inside its title begins with it
    ///   3  its title holds it
    ///   4  only something else known of it holds it: its folder, its state, its heading
    /// Nil when it does not answer at all.
    static func rank(_ entry: RunEntry, _ words: [String]) -> Int? {
        guard let first = words.first, words.allSatisfy({ entry.match.contains($0) }) else { return nil }
        if entry.lower == first { return 0 }
        if entry.lower.hasPrefix(first) { return 1 }
        guard entry.lower.contains(first) else { return 4 }
        return RunEntry.words(of: entry.title).contains { $0.hasPrefix(first) } ? 2 : 3
    }

    /// Looks through everything at once. What is found comes under its heading, the heading with the best
    /// answer first; things that answer equally well keep the order their part lists them in.
    static func find(_ query: String, in entries: [RunEntry]) -> [Found] {
        let words = query.lowercased().split(whereSeparator: \.isWhitespace).map(String.init)
        guard !words.isEmpty else { return [] }
        var ranked: [RunEntry.Part: [(rank: Int, at: Int, entry: RunEntry)]] = [:]
        for (at, entry) in entries.enumerated() {
            if let rank = rank(entry, words) { ranked[entry.part, default: []].append((rank, at, entry)) }
        }
        let parts = RunEntry.Part.allCases.enumerated().compactMap { order, part -> (best: Int, order: Int, found: Found)? in
            guard let hits = ranked[part]?.sorted(by: { ($0.rank, $0.at) < ($1.rank, $1.at) }), let best = hits.first else { return nil }
            return (best.rank, order, Found(part: part, entries: hits.map(\.entry)))
        }
        return parts.sorted { ($0.best, $0.order) < ($1.best, $1.order) }.map(\.found)
    }
}

/// When a run was, in as few figures as place it. The day comes before the month and the clock has twenty-four
/// hours whatever the machine's region, so that the times in a list stand under one another.
enum RunTime {
    /// "07:48" for a moment of today, and otherwise as `dated` has it.
    static func brief(_ date: Date, now: Date = Date(), calendar: Calendar = .current) -> String {
        guard calendar.isDate(date, inSameDayAs: now) else { return dated(date, now: now, calendar: calendar) }
        let parts = calendar.dateComponents([.hour, .minute], from: date)
        return String(format: "%02d:%02d", parts.hour ?? 0, parts.minute ?? 0)
    }

    /// "16 Dec 20:35" for a moment of this year and "16 Dec 2025" for an older one: what a thing is called
    /// where the day cannot be left out, such as the path at the top of the window.
    static func dated(_ date: Date, now: Date = Date(), calendar: Calendar = .current) -> String {
        let parts = calendar.dateComponents([.year, .month, .day, .hour, .minute], from: date)
        let months = calendar.shortMonthSymbols
        let month = parts.month.flatMap { months.indices.contains($0 - 1) ? months[$0 - 1] : nil } ?? ""
        let day = "\(parts.day ?? 0) " + month
        guard parts.year == calendar.component(.year, from: now) else { return day + " \(parts.year ?? 0)" }
        return day + " " + String(format: "%02d:%02d", parts.hour ?? 0, parts.minute ?? 0)
    }
}
