import AppKit
import OrraKit

extension Studio {
    /// Opens a file of the project where it is worked on, at a line when one is named. The app is the one this Mac
    /// opens such a file with. Xcode has a tool that takes it to the line; any other app is given the file alone. A
    /// folder opens in the Finder, and a file that can run is only shown there, since opening it would start it.
    func edit(_ path: String, line: Int? = nil) {
        let file = URL(fileURLWithPath: path.hasPrefix("/") ? path : workspace.path(path))
        var isFolder: ObjCBool = false
        guard FileManager.default.fileExists(atPath: file.path, isDirectory: &isFolder) else {
            runs.notice = Notice(text: "File not found: \(file.lastPathComponent)", tone: .bad, at: Date())
            return
        }
        if !isFolder.boolValue, FileManager.default.isExecutableFile(atPath: file.path) {
            NSWorkspace.shared.activateFileViewerSelecting([file])
        } else if let line, let app = NSWorkspace.shared.urlForApplication(toOpen: file), Bundle(url: app)?.bundleIdentifier == "com.apple.dt.Xcode" {
            DispatchQueue.global(qos: .userInitiated).async {
                let opened = Shell.run("/usr/bin/xed", ["--line", "\(line)", file.path], timeout: 20).succeeded
                if !opened { DispatchQueue.main.async { NSWorkspace.shared.open(file) } }
            }
        } else {
            NSWorkspace.shared.open(file)
        }
    }

    /// Shows a capsule, a crash bundle or a trace in the Finder. A trace is opened by its path, on Perfetto's page or
    /// in its app, so the path is put where it can be pasted.
    func reveal(_ file: DiagnosticFile) {
        let path = workspace.path(file.path)
        if file.kind == .trace {
            NSPasteboard.general.clearContents()
            NSPasteboard.general.setString(path, forType: .string)
        }
        NSWorkspace.shared.activateFileViewerSelecting([URL(fileURLWithPath: path)])
    }
}
