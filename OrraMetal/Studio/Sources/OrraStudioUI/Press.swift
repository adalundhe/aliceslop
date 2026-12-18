import AppKit
import SwiftUI

/// How every button in Studio behaves: the pointing hand over all of it, and a give under the press.
/// Its look is its own label's.
struct StudioButtonStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View { Pressed(configuration: configuration) }

    private struct Pressed: View {
        let configuration: Configuration
        @Environment(\.isEnabled) private var enabled

        var body: some View {
            configuration.label
                .contentShape(Rectangle())
                .opacity(configuration.isPressed ? 0.7 : 1)
                .scaleEffect(configuration.isPressed ? 0.975 : 1)
                .animation(.snappy(duration: 0.12), value: configuration.isPressed)
                .pointerStyle(enabled ? .link : nil)
        }
    }
}

extension ButtonStyle where Self == StudioButtonStyle {
    static var studio: StudioButtonStyle { StudioButtonStyle() }
}

// What the pointer looks like is decided here and nowhere else:
//   a button or a row that is pressed       the pointing hand      .buttonStyle(.studio) or .clickable()
//   a value or a moment dragged along       the two-way arrow      .slides()
//   a thing taken hold of and moved         the open or closed hand .grabbable()
//   a field that is typed into              the text bar           the field's own
//   everything else                         the arrow
// Words that are only read are never made selectable, because selectable words show the text bar over what
// is no field. They are given .copyable() instead. Only a body of text a person reads through, such as a log,
// a guide or generated code, is selectable. Nothing calls NSCursor: one system decides, so two cannot disagree.
extension View {
    /// For what is clicked without being a button, such as a row of a table.
    func clickable() -> some View { pointerStyle(.link) }

    /// For words a person may want to take away, such as a name, an id or a path: a menu to copy them.
    func copyable(_ text: String) -> some View {
        contextMenu {
            Button("Copy") {
                NSPasteboard.general.clearContents()
                NSPasteboard.general.setString(text, forType: .string)
            }
        }
    }

    /// For what is dragged along one line: a value, a moment on a strip of time.
    func slides() -> some View { pointerStyle(.columnResize) }

    /// For what is taken hold of and moved or turned.
    func grabbable(_ held: Bool = false) -> some View { pointerStyle(held ? .grabActive : .grabIdle) }
}

/// The view that carries Studio in a window. The first click on a window that is not in front does what it
/// says, and does not only bring the window forward: someone going between the game and its panels would
/// otherwise have to click everything twice.
public class StudioHost: NSHostingView<AnyView> {
    public convenience init(studio: Studio) {
        self.init(rootView: AnyView(StudioShell(studio: studio)))
        // The window has limits of its own. Left to itself this view measures everything in it at its least, its
        // best and its most each time anything changes, to offer the window limits that nobody reads.
        sizingOptions = []
    }

    public override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    /// It takes the keyboard itself when nothing in it has asked for it, so that no field gets it unbidden.
    public override var acceptsFirstResponder: Bool { true }

    /// What is in a scroll view belongs to a view of AppKit's own, which turns the first click down, and with it
    /// every tap and drag that is not a button. So that click is taken here: the controls are all drawn by this
    /// view, and it knows which of them it was for. Text fields are AppKit's and handle it themselves.
    public override func hitTest(_ point: NSPoint) -> NSView? {
        let hit = super.hitTest(point)
        guard let hit, hit !== self, let window, !window.isKeyWindow, NSApp.currentEvent?.type == .leftMouseDown, !(hit is NSControl), !(hit is NSText), !(hit is TakesFirstClick) else { return hit }
        return self
    }
}
