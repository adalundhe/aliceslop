import Foundation

/// A file one of the project's programs left behind for finding a fault with.
public struct DiagnosticFile: Identifiable, Sendable, Equatable {
    /// What it is, which its name says: the engine's own writers give each kind an ending.
    public enum Kind: String, Sendable, CaseIterable {
        /// A repro capsule: what is needed to bring one state back.
        case capsule
        /// A crash bundle, which the engine's crash handler writes as the program goes down.
        case crash
        /// A timeline of the CPU and the GPU, for Perfetto.
        case trace

        var ending: String {
            switch self {
            case .capsule: return ".orrarepro"
            case .crash: return ".crash.txt"
            case .trace: return "trace.json"
            }
        }
    }

    /// The folder the MCP server's `repro` tool keeps capsules in, each a binary or a manifest in plain JSON. It is
    /// the one fixed place for any of these: a crash bundle or a trace goes wherever its writer was told to put it.
    static let folder = "Saved/OrraMetal/Repros"

    /// Repository-relative.
    public let path: String
    public let kind: Kind
    public let bytes: Int
    public let modified: Date
    public var id: String { path }

    /// Nil for a file that is none of these.
    init?(path: String, bytes: Int, modified: Date) {
        let manifest = (path as NSString).deletingLastPathComponent == DiagnosticFile.folder && path.hasSuffix(".json")
        guard let kind = manifest ? .capsule : Kind.allCases.first(where: { path.hasSuffix($0.ending) }) else { return nil }
        self.path = path
        self.kind = kind
        self.bytes = bytes
        self.modified = modified
    }

    /// What it is called without the ending that says what it is: "guards-0" for "guards-0.trace.json".
    public var name: String {
        let file = (path as NSString).lastPathComponent
        let stem = file.hasSuffix(kind.ending) ? String(file.dropLast(kind.ending.count)) : (file as NSString).deletingPathExtension
        let name = stem.trimmingCharacters(in: CharacterSet(charactersIn: "._- "))
        return name.isEmpty ? file : name
    }

    /// The ones in the server's folder. It is one small folder, so this may be asked at any time; the rest are found
    /// on the walk that looks for films.
    public static func kept(in workspace: Workspace) -> [DiagnosticFile] {
        let names = (try? FileManager.default.contentsOfDirectory(atPath: workspace.path(folder))) ?? []
        return names.compactMap { name in
            let path = folder + "/" + name
            guard let about = try? FileManager.default.attributesOfItem(atPath: workspace.path(path)) else { return nil }
            return DiagnosticFile(path: path, bytes: (about[.size] as? Int) ?? 0, modified: (about[.modificationDate] as? Date) ?? .distantPast)
        }
    }
}
