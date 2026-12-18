import AppKit
import OrraStudioUI

/// The one entry the game looks up after loading this library. It is called on the main thread
/// with the game's window, its view, the path of its control socket and the repository root.
///
/// The panels become a subview of the game's view and talk to the game through the same socket
/// every other tool uses, so they see and can do exactly what an agent can.
@_cdecl("orra_studio_attach")
public func orraStudioAttach(
    _ window: UnsafeMutableRawPointer?, _ view: UnsafeMutableRawPointer?, _ socket: UnsafePointer<CChar>?, _ root: UnsafePointer<CChar>?
) {
    guard let view, let socket, let root else { return }
    let gameView = Unmanaged<NSView>.fromOpaque(view).takeUnretainedValue()
    let socketPath = String(cString: socket)
    let rootPath = String(cString: root)
    MainActor.assumeIsolated {
        Overlay.shared.attach(to: gameView, socket: socketPath, root: rootPath)
    }
}
