import AppKit
import CoreText
import OrraKit
import SwiftUI

/// The look of Orra Studio: Unreal's editor typefaces and accent colours on dark glass, with the
/// Saint Orra gold as the one colour that means "act here".
public enum Theme {
    // Surfaces
    public static let backdrop = Color(hex: 0x07090F)
    public static let glassTint = Color(hex: 0x0D0F16)
    public static let hairline = Color.white.opacity(0.10)
    public static let well = Color.black.opacity(0.32)
    public static let raised = Color.white.opacity(0.055)
    public static let raisedEdge = Color.white.opacity(0.07)
    public static let hover = Color.white.opacity(0.08)
    public static let selected = Color.white.opacity(0.14)

    // Ink
    public static let ink = Color.white
    public static let text = Color(hex: 0xC9CEDA)
    public static let muted = Color(hex: 0xAAB3C5)

    // Signals. Blue, green, amber and red are the Unreal editor's own accent colours.
    public static let gold = Color(hex: 0xEAC58B)
    public static let goldBright = Color(hex: 0xFFE0AD)
    public static let onGold = Color(hex: 0x24180A)
    public static let blue = Color(hex: 0x26BBFF)
    public static let green = Color(hex: 0x5EE27A)
    public static let amber = Color(hex: 0xFFB800)
    public static let red = Color(hex: 0xFF6B78)
    public static let violet = Color(hex: 0xC99CFF)

    // Shape
    public static let panelRadius: CGFloat = 22
    public static let cardRadius: CGFloat = 16
    public static let rowRadius: CGFloat = 10
    public static let gap: CGFloat = 12

    private nonisolated(unsafe) static var monoName: String?

    /// Headings and big numerals: Roboto Bold Condensed, the Unreal editor's heading face.
    public static func display(_ size: CGFloat) -> Font {
        .custom("Roboto-BoldCondensed", fixedSize: size)
    }

    public enum Weight {
        case light
        case regular
        case medium
        case bold
    }

    public static func label(_ size: CGFloat = 13, _ weight: Weight = .regular) -> Font {
        switch weight {
        case .light: return .custom("Roboto-Light", fixedSize: size)
        case .regular: return .custom("Roboto-Regular", fixedSize: size)
        case .medium: return .custom("Roboto-Medium", fixedSize: size)
        case .bold: return .custom("Roboto-Bold", fixedSize: size)
        }
    }

    /// Code and exact values. Droid Sans Mono, the Unreal editor's own, when an Unreal install on
    /// this machine provides it; the system's monospaced face otherwise.
    public static func mono(_ size: CGFloat = 12) -> Font {
        if let monoName { return .custom(monoName, fixedSize: size) }
        return .system(size: size, design: .monospaced)
    }

    /// Makes the typefaces available to this process. Roboto ships with Studio under its Apache
    /// licence. Droid Sans Mono is read from an installed Unreal Engine rather than copied, because
    /// the copy Unreal ships carries a notice that forbids copying it.
    public static func registerFonts(in workspace: Workspace) {
        let directory = URL(fileURLWithPath: workspace.fontsDirectory)
        let bundled = ["Roboto-Regular", "Roboto-Medium", "Roboto-Bold", "Roboto-BoldCondensed", "Roboto-Light"]
        for name in bundled {
            CTFontManagerRegisterFontsForURL(directory.appendingPathComponent(name + ".ttf") as CFURL, .process, nil)
        }
        let epic = "/Users/Shared/Epic Games"
        let installs = ((try? FileManager.default.contentsOfDirectory(atPath: epic)) ?? []).filter { $0.hasPrefix("UE_") }.sorted().reversed()
        for install in installs {
            let font = URL(fileURLWithPath: "\(epic)/\(install)/Engine/Content/Slate/Fonts/DroidSansMono.ttf")
            guard FileManager.default.fileExists(atPath: font.path) else { continue }
            CTFontManagerRegisterFontsForURL(font as CFURL, .process, nil)
            if NSFont(name: "DroidSansMono", size: 12) != nil {
                monoName = "DroidSansMono"
                break
            }
        }
    }
}

extension Color {
    public init(hex: UInt32) {
        self.init(
            .sRGB,
            red: Double((hex >> 16) & 0xFF) / 255,
            green: Double((hex >> 8) & 0xFF) / 255,
            blue: Double(hex & 0xFF) / 255,
            opacity: 1
        )
    }
}

// MARK: - Glass

private struct OverPictureKey: EnvironmentKey {
    static let defaultValue = false
}

extension EnvironmentValues {
    /// Whether the game's moving picture is behind the panels, and not a plain field.
    var overPicture: Bool {
        get { self[OverPictureKey.self] }
        set { self[OverPictureKey.self] = newValue }
    }
}

/// A floating panel: dark, a little of the picture behind it showing through, edged with a hairline and
/// lifted by a soft shadow. What is behind is not blurred. Blurring a moving picture is work for the GPU in
/// every frame: it took five of the game's thirty, and through a panel this dark it could hardly be seen.
struct Glass: ViewModifier {
    var radius: CGFloat = Theme.panelRadius
    var strength: Double = 0.74
    @Environment(\.overPicture) private var overPicture

    func body(content: Content) -> some View {
        let shape = RoundedRectangle(cornerRadius: radius, style: .continuous)
        // The content is clipped to the shape; the shadow belongs to the surface behind it and is not.
        content
            .clipShape(shape)
            .background {
                ZStack {
                    shape.fill(Theme.glassTint.opacity(overPicture ? 0.93 : 0.8 + strength * 0.2))
                    shape.strokeBorder(
                        LinearGradient(
                            colors: [Color.white.opacity(0.16), Color.white.opacity(0.06)], startPoint: .top, endPoint: .bottom
                        ),
                        lineWidth: 1
                    )
                }
                .shadow(color: .black.opacity(0.42), radius: 22, y: 14)
            }
            .contentShape(shape)
    }
}

extension View {
    func glass(radius: CGFloat = Theme.panelRadius, strength: Double = 0.74) -> some View {
        modifier(Glass(radius: radius, strength: strength))
    }

    /// A quieter surface inside a panel.
    func card(radius: CGFloat = Theme.cardRadius) -> some View {
        background {
            RoundedRectangle(cornerRadius: radius, style: .continuous)
                .fill(Theme.raised)
                .overlay { RoundedRectangle(cornerRadius: radius, style: .continuous).strokeBorder(Theme.raisedEdge, lineWidth: 1) }
        }
    }
}

// MARK: - The mark

/// The Saint Orra gem: a faceted hexagon.
struct GemMark: View {
    var size: CGFloat = 22

    var body: some View {
        Canvas { context, canvas in
            let centre = CGPoint(x: canvas.width / 2, y: canvas.height / 2)
            let radius = min(canvas.width, canvas.height) / 2
            let points = (0..<6).map { index -> CGPoint in
                let angle = Double(index) * .pi / 3 - .pi / 2
                return CGPoint(x: centre.x + radius * CGFloat(cos(angle)), y: centre.y + radius * CGFloat(sin(angle)))
            }
            var outline = Path()
            outline.addLines(points)
            outline.closeSubpath()
            context.fill(outline, with: .linearGradient(
                Gradient(colors: [Theme.goldBright, Theme.gold, Color(hex: 0xB98A4A)]),
                startPoint: CGPoint(x: 0, y: 0), endPoint: CGPoint(x: canvas.width, y: canvas.height)
            ))
            // Facets: the upper pair catch light, the lower pair fall into shade.
            for (index, opacity) in [(0, 0.34), (1, 0.14), (3, -0.22), (4, -0.12)] {
                var facet = Path()
                facet.move(to: centre)
                facet.addLine(to: points[index])
                facet.addLine(to: points[(index + 1) % 6])
                facet.closeSubpath()
                context.fill(facet, with: .color(opacity > 0 ? Color.white.opacity(opacity) : Color.black.opacity(-opacity)))
            }
        }
        .frame(width: size, height: size)
        .accessibilityHidden(true)
    }
}
