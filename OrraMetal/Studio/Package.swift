// swift-tools-version:6.2
import PackageDescription

// Orra Studio GUI app and shared Swift libraries. The `orra-mcp` server lives in pure C++20
// under `OrraMetal/Studio/MCP/`. Both are clients of the engine's remote protocol
// (OrraMetal/Engine/Remote) and never include an engine header. Nothing here has a dependency
// outside the macOS SDK.
//
// Build with OrraMetal/Studio/build.sh, which takes the shared machine lock.
let package = Package(
    name: "OrraStudio",
    platforms: [.macOS(.v26)],
    products: [
        .executable(name: "OrraStudio", targets: ["OrraStudio"]),
        .library(name: "OrraStudioOverlay", type: .dynamic, targets: ["OrraStudioOverlay"]),
    ],
    targets: [
        .target(name: "OrraKit"),
        .target(name: "OrraScript", dependencies: ["OrraKit"]),
        .target(name: "OrraStudioUI", dependencies: ["OrraKit"]),
        .target(name: "OrraStudioOverlay", dependencies: ["OrraStudioUI"]),
        .executableTarget(name: "OrraStudio", dependencies: ["OrraStudioUI"]),
        .testTarget(
            name: "OrraStudioTests", dependencies: ["OrraKit", "OrraScript", "OrraStudioUI"], path: "Tests", exclude: ["mcp-check.py", "stage-check.py", "bind-check.py"]),
    ],
    swiftLanguageModes: [.v5]
)
