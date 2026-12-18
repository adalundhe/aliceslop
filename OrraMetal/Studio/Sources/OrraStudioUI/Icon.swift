import AppKit
import SwiftUI

extension Theme {
    /// The application icon, drawn from the gem so the Dock shows it without an icon file.
    @MainActor
    public static func applicationIcon(side: CGFloat = 512) -> NSImage {
        let view = ZStack {
            RoundedRectangle(cornerRadius: side * 0.225, style: .continuous)
                .fill(LinearGradient(colors: [Color(hex: 0x1B1F2B), Color(hex: 0x07090F)], startPoint: .top, endPoint: .bottom))
            GemMark(size: side * 0.56)
        }
        .frame(width: side, height: side)
        .padding(side * 0.06)
        let renderer = ImageRenderer(content: view)
        renderer.scale = 1
        return renderer.nsImage ?? NSImage(size: NSSize(width: side, height: side))
    }
}
