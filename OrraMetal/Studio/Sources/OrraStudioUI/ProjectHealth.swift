import Foundation
import Observation
import OrraKit

/// One thing wrong with the project, in however many places. Findings that say the same and ask for the same are one
/// problem, so that what is wrong in a hundred lines of a file is read once.
struct HealthProblem: Identifiable, Equatable, Sendable {
    let severity: ProjectFinding.Severity
    let rule: String
    let message: String
    let fix: String
    /// Every place it was found, as the check lists them.
    fileprivate(set) var findings: [ProjectFinding]

    var id: String { message + "\n" + fix }

    /// The first place in each file, with how many the file has, the file with the most first.
    var files: [(first: ProjectFinding, count: Int)] {
        var order: [String] = []
        var held: [String: (first: ProjectFinding, count: Int)] = [:]
        for finding in findings {
            if held[finding.file] == nil { order.append(finding.file) }
            held[finding.file] = (held[finding.file]?.first ?? finding, (held[finding.file]?.count ?? 0) + 1)
        }
        let files = order.compactMap { held[$0] }
        return files.enumerated().sorted { ($1.element.count, $0.offset) < ($0.element.count, $1.offset) }.map(\.element)
    }

    /// What there is to copy of the fix: the command it gives, which a check writes between backticks, or else all of it.
    var remedy: String {
        let pieces = fix.split(separator: "`", omittingEmptySubsequences: false)
        return pieces.count == 3 ? String(pieces[1]) : fix
    }

    /// The problems that a check's findings come to: errors first, and of those alike the ones in most places first.
    static func grouped(_ findings: [ProjectFinding]) -> [HealthProblem] {
        var order: [String] = []
        var held: [String: HealthProblem] = [:]
        for finding in findings {
            let one = HealthProblem(severity: finding.severity, rule: finding.rule, message: finding.message, fix: finding.fix, findings: [finding])
            if held[one.id] == nil {
                order.append(one.id)
                held[one.id] = one
            } else {
                held[one.id]?.findings.append(finding)
            }
        }
        func rank(_ problem: HealthProblem) -> (Int, Int) { (problem.severity == .error ? 0 : problem.severity == .warning ? 1 : 2, -problem.findings.count) }
        return order.compactMap { held[$0] }.enumerated().sorted { first, second in
            let (one, other) = (rank(first.element), rank(second.element))
            return (one.0, one.1, first.offset) < (other.0, other.1, second.offset)
        }.map(\.element)
    }
}

/// What the project's own checks last said. They are asked while the page that shows it is on screen, off the main
/// thread, and the last answer stands until the next one is in.
@MainActor
@Observable
final class HealthStore {
    /// What each check found, or why it could not say. One that has not answered yet has no entry.
    private(set) var answers: [ProjectCheck: Result<[HealthProblem], RemoteError>] = [:]
    /// When the last of them answered.
    private(set) var checkedAt: Date?
    @ObservationIgnored private var asking: Set<ProjectCheck> = []

    /// The doctor's word that the machine's lock is held. It is true of the moment it was asked, and the page has the
    /// state of the lock as it is now, with who holds it.
    private static let lock = "doctor-serial-lock-held"

    /// Asks every check again, unless one is still being answered.
    func check(_ workspace: Workspace) {
        guard asking.isEmpty else { return }
        asking = Set(ProjectCheck.allCases)
        for check in ProjectCheck.allCases {
            DispatchQueue.global(qos: .utility).async {
                let answer = check.ask(workspace)
                DispatchQueue.main.async {
                    self.take(answer, of: check)
                    self.asking.remove(check)
                    if self.asking.isEmpty { self.checkedAt = Date() }
                }
            }
        }
    }

    /// Keeps what a check answered. The same answer again is not news to the page that shows it.
    func take(_ answer: Result<[ProjectFinding], RemoteError>, of check: ProjectCheck) {
        let told = answer.map { found in HealthProblem.grouped(found.filter { $0.rule != HealthStore.lock }) }
        if answers[check] != told { answers[check] = told }
    }

    /// What a check found, when it could say.
    func problems(_ check: ProjectCheck) -> [HealthProblem] { (try? answers[check]?.get()) ?? [] }

    /// The checks that could not answer, each with its own words for why.
    var silent: [(check: ProjectCheck, words: String)] {
        ProjectCheck.allCases.compactMap { check in
            guard case .failure(let why)? = answers[check] else { return nil }
            return (check, why.message)
        }
    }
}
