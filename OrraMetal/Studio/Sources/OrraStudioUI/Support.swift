import Foundation
import OrraKit
import SwiftUI

extension Notification.Name {
    /// Posted when a field in a panel has finished taking text. Inside the game's window the
    /// keyboard then goes back to the game, so the movement keys work again without a click.
    static let studioFieldDone = Notification.Name("OrraStudioFieldDone")
}

/// The rectangles of the overlay that take the mouse. Everything outside them belongs to the game.
/// Written from SwiftUI's layout pass and read from AppKit's hit testing, so it carries its own lock.
public final class RegionStore: @unchecked Sendable {
    private let lock = NSLock()
    private var rectangles: [CGRect] = []

    public init() {}

    func set(_ next: [CGRect]) {
        lock.lock()
        rectangles = next
        lock.unlock()
    }

    public func contains(_ point: CGPoint) -> Bool {
        lock.lock()
        defer { lock.unlock() }
        return rectangles.contains { $0.contains(point) }
    }
}

struct RegionKey: PreferenceKey {
    static let defaultValue: [CGRect] = []
    static func reduce(value: inout [CGRect], nextValue: () -> [CGRect]) {
        value += nextValue()
    }
}

extension View {
    /// Marks this view's frame as part of the overlay that takes the mouse.
    func takesMouse() -> some View {
        background {
            GeometryReader { proxy in
                Color.clear.preference(key: RegionKey.self, value: [proxy.frame(in: .named("studio"))])
            }
        }
    }
}
