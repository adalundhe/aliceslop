import AppKit
import Combine
import CryptoKit
import Foundation
import OrraKit
import SwiftUI

/// One JSON file open for editing: a graph, a resource table, a config file.
///
/// Edits change a working copy, never the file. The working copy is kept on disk as a draft beside
/// Studio's other state, so it survives the game stopping or the app closing, and it is written to
/// the real file only when the person saves. Each edit can be undone.
@MainActor
public final class Document: ObservableObject, Identifiable {
    public struct SavedDraft: Equatable {
        public let baseDigest: String
        public let text: String
    }

    /// Repository-relative path, which is also how the document is referred to.
    public let path: String
    public nonisolated var id: String { path }

    @Published public private(set) var working: JSONText
    @Published public private(set) var value: JSON
    @Published public private(set) var problem: String?
    /// The file changed on disk under an unsaved draft.
    @Published public private(set) var conflicted = false
    /// Unresolved draft recovered from disk whose original base differs from the current file.
    @Published public private(set) var recoveredDraft: SavedDraft?
    public private(set) var canUndo = false
    public private(set) var canRedo = false

    private let file: String
    private let draft: String
    private var base: String
    private var past: [String] = []
    private var future: [String] = []
    private var lastEdit = Date.distantPast
    private var draftWrite: DispatchWorkItem?
    private var stamp: Date?

    init?(path: String, workspace: Workspace) {
        self.path = path
        file = workspace.path(path)
        draft = workspace.studioHome + "/Drafts/" + path.replacingOccurrences(of: "/", with: "__") + ".draft"
        guard let text = try? String(contentsOfFile: file, encoding: .utf8), let parsed = try? JSONText(text) else { return nil }
        base = text
        working = parsed
        value = parsed.value
        stamp = Document.modified(file)
        // A draft is taken up automatically only if its original base matches the file on disk.
        // Otherwise retain the saved draft bytes and base digest until explicitly resolved.
        if let saved = FileManager.default.contents(atPath: draft), let record = try? JSON.parse(saved),
            let text = record["text"].stringValue
        {
            let savedBase = record["base"].stringValue ?? ""
            if savedBase == Document.digest(base), let kept = try? JSONText(text) {
                working = kept
                value = kept.value
            } else if savedBase != Document.digest(base) {
                recoveredDraft = SavedDraft(baseDigest: savedBase, text: text)
                conflicted = true
            }
        }
    }

    public var isDirty: Bool { working.text != base }
    public var baseRevision: String { Document.digest(base) }
    /// Compare a draft with its own revision even if the file has since changed.
    var savedValue: JSON? { try? JSON.parse(base) }

    /// Applies one edit. On failure nothing changes and the reason is kept in `problem`.
    @discardableResult
    public func edit(_ change: (inout JSONText) throws -> Void) -> Bool {
        var next = working
        do {
            try change(&next)
        } catch {
            problem = "\(error)"
            return false
        }
        guard next.text != working.text else { return true }
        // A value being dragged arrives as a stream of edits. Together they are one step to undo.
        let now = Date()
        if past.isEmpty || now.timeIntervalSince(lastEdit) > 0.3 {
            past.append(working.text)
            if past.count > 200 { past.removeFirst(past.count - 200) }
        }
        lastEdit = now
        future.removeAll()
        adopt(next)
        return true
    }

    public func undo() {
        guard let previous = past.popLast(), let restored = try? JSONText(previous) else { return }
        future.append(working.text)
        lastEdit = .distantPast
        adopt(restored)
    }

    public func redo() {
        guard let next = future.popLast(), let restored = try? JSONText(next) else { return }
        past.append(working.text)
        lastEdit = .distantPast
        adopt(restored)
    }

    /// Writes the working copy to the file. Refuses when the file has changed on disk since it was
    /// read, because someone else's edit would be lost.
    @discardableResult
    public func save() -> Bool {
        guard isDirty else { return true }
        guard let onDisk = try? String(contentsOfFile: file, encoding: .utf8) else {
            problem = "File not found on disk."
            return false
        }
        guard onDisk == base else {
            conflicted = true
            problem = "File was modified externally since opening."
            return false
        }
        do {
            try working.text.write(toFile: file, atomically: true, encoding: .utf8)
        } catch {
            problem = "\(error.localizedDescription)"
            return false
        }
        base = working.text
        stamp = Document.modified(file)
        draftWrite?.cancel()
        try? FileManager.default.removeItem(atPath: draft)
        recoveredDraft = nil
        problem = nil
        conflicted = false
        objectWillChange.send()
        return true
    }

    /// Advances the document base after an external publisher succeeds while preserving any edits
    /// made since submission.
    public func acknowledgePublish(_ submitted: String, revision: String?) {
        let onDisk = try? String(contentsOfFile: file, encoding: .utf8)
        let persisted: String
        if let onDisk, revision == nil || Document.digest(onDisk) == revision {
            persisted = onDisk
            conflicted = false
            stamp = Document.modified(file)
        } else {
            persisted = submitted
            conflicted = onDisk != nil && onDisk != submitted
            if onDisk == submitted { stamp = Document.modified(file) }
        }
        base = persisted
        recoveredDraft = nil
        problem = nil
        if working.text == submitted, persisted != working.text, let parsed = try? JSONText(persisted) {
            working = parsed
            value = parsed.value
        }
        writeDraft()
        objectWillChange.send()
    }

    public func markConflicted(_ message: String? = nil) {
        conflicted = true
        if let message { problem = message }
        objectWillChange.send()
    }

    public func discardRecoveredDraft() {
        recoveredDraft = nil
        conflicted = false
        problem = nil
        writeDraft()
        objectWillChange.send()
    }

    /// Drops every unsaved edit and reads the file again.
    public func revert() {
        guard let text = try? String(contentsOfFile: file, encoding: .utf8), let parsed = try? JSONText(text) else { return }
        base = text
        stamp = Document.modified(file)
        past.removeAll()
        future.removeAll()
        recoveredDraft = nil
        conflicted = false
        problem = nil
        adopt(parsed)
        writeDraft()
    }

    /// Looks at the file again. A change on disk is taken up when there is nothing unsaved to
    /// lose, and flagged when there is.
    public func refresh() {
        let now = Document.modified(file)
        guard now != stamp else { return }
        stamp = now
        guard let text = try? String(contentsOfFile: file, encoding: .utf8), text != base else { return }
        if isDirty || recoveredDraft != nil {
            if !conflicted { conflicted = true }
        } else {
            revert()
        }
    }

    private func adopt(_ next: JSONText) {
        working = next
        value = next.value
        problem = nil
        canUndo = !past.isEmpty
        canRedo = !future.isEmpty
        // The draft is written once the edits pause, not once for each step of a drag.
        draftWrite?.cancel()
        let write = DispatchWorkItem { [weak self] in self?.writeDraft() }
        draftWrite = write
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.4, execute: write)
    }

    /// Puts the working copy on disk as a draft now, preserves any unresolved conflicted draft, or
    /// removes the draft when nothing is unsaved.
    public func writeDraft() {
        draftWrite?.cancel()
        draftWrite = nil
        if isDirty {
            let record: JSON = ["base": .string(baseRevision), "text": .string(working.text)]
            try? FileManager.default.createDirectory(atPath: (draft as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
            try? record.serialized().write(toFile: draft, atomically: true, encoding: .utf8)
        } else if let kept = recoveredDraft {
            let record: JSON = ["base": .string(kept.baseDigest), "text": .string(kept.text)]
            try? FileManager.default.createDirectory(atPath: (draft as NSString).deletingLastPathComponent, withIntermediateDirectories: true)
            try? record.serialized().write(toFile: draft, atomically: true, encoding: .utf8)
        } else {
            try? FileManager.default.removeItem(atPath: draft)
        }
    }

    private static func modified(_ file: String) -> Date? {
        (try? FileManager.default.attributesOfItem(atPath: file))?[.modificationDate] as? Date
    }

    private static func digest(_ text: String) -> String {
        SHA256.hash(data: Data(text.utf8)).map { String(format: "%02x", $0) }.joined()
    }
}

/// The documents that are open, by path.
@MainActor
public final class DocumentStore: ObservableObject {
    public let workspace: Workspace
    @Published public private(set) var open: [String: Document] = [:]
    private var watching: [AnyCancellable] = []
    /// Documents opened during the current pass of the view tree, before they are published.
    private var pending: [String: Document] = [:]

    public init(workspace: Workspace) {
        self.workspace = workspace
        NotificationCenter.default.addObserver(forName: NSApplication.willTerminateNotification, object: nil, queue: .main) { [weak self] _ in
            MainActor.assumeIsolated { self?.writeDrafts() }
        }
    }

    /// Looks at every open file again, for changes made outside Studio.
    public func refreshAll() {
        for document in open.values { document.refresh() }
    }

    /// Puts every unsaved draft on disk now, as when the app is about to quit.
    public func writeDrafts() {
        for document in open.values { document.writeDraft() }
    }

    /// Opens a JSON file for editing, or returns it if it is open already.
    public func document(_ path: String) -> Document? {
        if let known = open[path] ?? pending[path] {
            return known
        }
        guard let fresh = Document(path: path, workspace: workspace) else { return nil }
        // An edit to any open document is news to everything that shows documents: the tab's
        // unsaved dot, the Save button, the inspector.
        watching.append(fresh.objectWillChange.sink { [weak self] in self?.objectWillChange.send() })
        // Recorded after this pass of the view tree, because views ask for documents while drawing.
        DispatchQueue.main.async { self.open[path] = fresh }
        pending[path] = fresh
        return fresh
    }

    public var unsaved: [Document] {
        open.values.filter(\.isDirty).sorted { $0.path < $1.path }
    }

    public func saveAll() {
        for document in unsaved { document.save() }
        objectWillChange.send()
    }
}
