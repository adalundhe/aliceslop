import AppKit
import ImageIO
import UniformTypeIdentifiers

/// Saves a picture of one of this process's own windows as the window server draws it, so the
/// game's picture and the panels over it come out together.
///
/// The system call for this was withdrawn from the SDK in favour of ScreenCaptureKit, which asks
/// the user for screen recording permission even for an app's own window. The older call still
/// exists in CoreGraphics and needs no permission for a window the process owns, so it is looked up
/// by name. When it is missing the picture is simply not taken.
public enum WindowPicture {
    private typealias Capture = @convention(c) (CGRect, UInt32, UInt32, UInt32) -> Unmanaged<CGImage>?

    @MainActor
    public static func save(_ window: NSWindow, to path: String) -> Bool {
        guard let symbol = dlsym(UnsafeMutableRawPointer(bitPattern: -2), "CGWindowListCreateImage") else { return false }
        let capture = unsafeBitCast(symbol, to: Capture.self)
        // Only this window (1 << 3), without its shadow (1 << 0), at the display's own resolution (1 << 3).
        guard let image = capture(.null, 1 << 3, UInt32(window.windowNumber), (1 << 0) | (1 << 3))?.takeRetainedValue() else {
            return false
        }
        return write(image, to: path)
    }

    /// Whether the window server is drawing nothing because the screen is locked.
    public static var screenIsLocked: Bool {
        (CGSessionCopyCurrentDictionary() as? [String: Any])?["CGSSessionScreenIsLocked"] as? Bool ?? false
    }

    /// Draws a window's own views into a picture without the window server, which is the only way to
    /// see one while the screen is locked. Glass comes out plain, as nothing is behind it to blur.
    @MainActor
    public static func draw(_ window: NSWindow, to path: String) -> Bool {
        guard let view = window.contentView else { return false }
        view.layoutSubtreeIfNeeded()
        guard let drawn = view.bitmapImageRepForCachingDisplay(in: view.bounds) else { return false }
        view.cacheDisplay(in: view.bounds, to: drawn)
        guard let front = drawn.cgImage,
            let sheet = CGContext(
                data: nil, width: front.width, height: front.height, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpace(name: CGColorSpace.sRGB) ?? CGColorSpaceCreateDeviceRGB(),
                bitmapInfo: CGImageAlphaInfo.noneSkipLast.rawValue)
        else { return false }
        let whole = CGRect(x: 0, y: 0, width: front.width, height: front.height)
        sheet.setFillColor(CGColor(srgbRed: 7 / 255, green: 9 / 255, blue: 15 / 255, alpha: 1))
        sheet.fill(whole)
        sheet.draw(front, in: whole)
        return sheet.makeImage().map { write($0, to: path) } ?? false
    }

    private static func write(_ image: CGImage, to path: String) -> Bool {
        let url = URL(fileURLWithPath: path)
        try? FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        let temporary = url.appendingPathExtension("writing")
        guard let destination = CGImageDestinationCreateWithURL(temporary as CFURL, UTType.png.identifier as CFString, 1, nil) else {
            return false
        }
        CGImageDestinationAddImage(destination, image, nil)
        guard CGImageDestinationFinalize(destination) else { return false }
        // Renamed into place, so a reader never sees half a file.
        _ = try? FileManager.default.replaceItemAt(url, withItemAt: temporary)
        if !FileManager.default.fileExists(atPath: path) { try? FileManager.default.moveItem(at: temporary, to: url) }
        prune(directory: url.deletingLastPathComponent(), keep: 12)
        return FileManager.default.fileExists(atPath: path)
    }

    /// Keeps the newest few window pictures, as the game does with its frame captures.
    private static func prune(directory: URL, keep: Int) {
        let files = ((try? FileManager.default.contentsOfDirectory(at: directory, includingPropertiesForKeys: [.contentModificationDateKey])) ?? [])
            .filter { $0.lastPathComponent.hasPrefix("window-") && $0.pathExtension == "png" }
            .sorted {
                let a = (try? $0.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate) ?? .distantPast
                let b = (try? $1.resourceValues(forKeys: [.contentModificationDateKey]).contentModificationDate) ?? .distantPast
                return a > b
            }
        for old in files.dropFirst(keep) { try? FileManager.default.removeItem(at: old) }
    }
}
