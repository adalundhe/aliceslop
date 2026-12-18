import Foundation

/// A curated domain batch of test suites that can be run together through `JobStore` (`Tools/orra lock`).
public struct TestSuiteGroup: Identifiable, Sendable, Equatable {
    public let id: String
    public let title: String
    public let description: String
    public let suites: [String]

    public init(id: String, title: String, description: String, suites: [String]) {
        self.id = id
        self.title = title
        self.description = description
        self.suites = suites
    }
}

/// What is on disk in the repository: the tests and the commands that build them.
/// Everything here works whether or not the game is running.
extension Workspace {
    // MARK: Commands

    private static let guardedBuild = "/bin/bash OrraMetal/build.sh"

    public func buildScript() -> String { "exec " + Self.guardedBuild }

    /// What the build's own record says of the game on disk. The record knows every input of every product,
    /// the compiled graphs and shaders among them, which make cannot answer for because the build makes those
    /// itself.
    public struct Freshness: Sendable, Equatable {
        /// Whether the game is what the tree would build now. Nil when the record could not say, such as while
        /// a file was being saved.
        public let current: Bool?
        /// Which product is behind which input, in the record's own words. Empty when current or not known.
        public let why: String

        public init(current: Bool?, why: String = "") {
            self.current = current
            self.why = why
        }

        /// Reads the record's answer: it ends with nothing wrong, or with one line that says what is.
        public init(status: Int32, output: String) {
            guard status != 0 else {
                self.init(current: true)
                return
            }
            let said = output.split(separator: "\n").last.map(String.init) ?? ""
            let reason = said.range(of: " — ").map { String(said[$0.upperBound...]) } ?? said
            // Its two words for a product that is not what its inputs would make. Anything else it says is
            // about the asking, not about the game: a file changed while it read, or it could not read at all.
            let behind = reason.hasPrefix("stale ") || reason.hasPrefix("unverified ")
            self.init(current: behind ? false : nil, why: behind ? reason : "")
        }
    }

    /// Asks the record. Nothing is built, and it takes a fraction of a second. A binary older than its sources
    /// may refuse a config file written for newer code, so this is worth knowing before a launch.
    public func gameFreshness() -> Freshness {
        guard FileManager.default.isExecutableFile(atPath: gameBinary) else { return Freshness(current: nil) }
        let result = Shell.run(orraLauncher, ["provenance", "--id"], directory: path(""), timeout: 30)
        return Freshness(status: result.status, output: result.output)
    }

    private static func isTestName(_ name: String) -> Bool {
        !name.isEmpty && name.allSatisfy { $0.isLetter || $0.isNumber || $0 == "_" }
    }

    /// Build the requested test through provenance. A failed build stops the entire sequence.
    public func testScript(_ name: String) -> String {
        guard Self.isTestName(name) else { return "echo 'Invalid test name' >&2 && exit 2" }
        if name == "BootContact" { return "python3 -B OrraMetal/tests/boot_contact.py" }
        let target = JobStore.quoted("Saved/OrraMetal/" + name)
        return "\(Self.guardedBuild) \(target) && \(target)"
    }

    /// The class Tools/orra lock admits these tests in. A test may run beside other light jobs when it is
    /// plain C++ and never reads a clock, so nothing it reports depends on what else the machine is doing.
    /// Anything that draws, or times itself, runs alone, and so does a batch that holds one such test.
    public func testJobClass(_ names: [String]) -> JobClass {
        let clocks = ["<chrono>", "steady_clock", "system_clock", "high_resolution_clock",
                      "mach_absolute_time", "clock_gettime", "Profiler"]
        for name in names {
            guard name != "BootContact", name.allSatisfy({ $0.isLetter || $0.isNumber || $0 == "_" }),
                  let source = try? String(contentsOfFile: path("OrraMetal/tests/" + name + ".cpp"), encoding: .utf8),
                  !clocks.contains(where: { source.contains($0) })
            else { return .exclusive }
        }
        return names.isEmpty ? .exclusive : .shared
    }

    public func testScript(_ names: [String]) -> String {
        names.map { "echo " + JobStore.quoted("[job] " + $0) + " && " + testScript($0) }.joined(separator: " && \\\n")
    }

    /// JobStore holds the machine lock. The project launcher validates and records the build
    /// before replacing itself with the game, retaining the lock until the game exits.
    public func launchScript(_ options: LaunchOptions) -> String {
        let command = ["Play Saint Orra Metal.command"] + options.arguments
        return "exec /bin/bash " + command.map(JobStore.quoted).joined(separator: " ")
    }

    public func launchEnvironment(_ options: LaunchOptions) -> [String: String] {
        var out = ["ORRA_REMOTE": "1"]
        if let socket = ProcessInfo.processInfo.environment["ORRA_REMOTE"], socket.hasPrefix("/") {
            out["ORRA_REMOTE"] = socket
        }
        if options.studio { out["ORRA_STUDIO"] = "1" }
        // projectRegistry owns the preset stack and project files. JobStore
        // inherits any higher-priority ORRA_CONFIG_OVERRIDES from the caller.
        return out
    }

    // MARK: Tests

    /// Every test program in OrraMetal/tests, by the name make builds it under. Whether a given one
    /// has a build rule is for make to say.
    public func testNames() -> [String] {
        let files = (try? FileManager.default.contentsOfDirectory(atPath: path("OrraMetal/tests"))) ?? []
        var names = Set<String>()
        for file in files where file.hasSuffix(".cpp") || file.hasSuffix(".mm") {
            let stem = String(file[..<file.lastIndex(of: ".")!])
            if Self.isTestName(stem) { names.insert(stem) }
        }
        return names.sorted()
    }

    /// Curated domain test batches dynamically filtered against the targets declared in `OrraMetal/Makefile`.
    public func testSuiteGroups() -> [TestSuiteGroup] {
        let available = testsWithRules()
        func pick(_ preferred: [String], matching extra: ((String) -> Bool)? = nil) -> [String] {
            var seen = Set<String>()
            var out: [String] = []
            for name in preferred where available.contains(name) && seen.insert(name).inserted {
                out.append(name)
            }
            if let extra {
                for name in available.sorted() where extra(name) && seen.insert(name).inserted {
                    out.append(name)
                }
            }
            return out
        }

        return [
            TestSuiteGroup(
                id: "core",
                title: "Core & Streaming",
                description: "Core architecture, scheduler, config registry, presets, concurrency audits, memory, streaming, and OrraDag.",
                suites: pick([
                    "CoreArchitectureTest", "EventTickSchedulerTest", "ConfigSystemTest",
                    "RegistryLayersTest", "PresetLibraryTest", "PresetCatalogScaleTest",
                    "SubsystemPresetsValidationTest", "AllCoreScalingTest",
                    "ConcurrencyLocklessAuditTest", "PhysicsConcurrencyDeadlockAuditTest",
                    "SubsystemsConcurrencyAuditTest", "EngineMemoryAuditTest",
                    "ViewDependentStreamingTest", "ClusterLodDagTest", "FrameSyncAndPacerTest",
                    "OrraDagPipelineBenchTest", "OrraDagDaemonHotReloadRemoteCasAndBisectTest",
                ])
            ),
            TestSuiteGroup(
                id: "weather",
                title: "Weather & Atmosphere",
                description: "Atmospheric weather core, precipitation/snow/lens optics, lightning and thunder, and storm fixtures.",
                suites: pick([
                    "AtmosphericWeatherCoreTest", "PrecipitationSnowAndLensOpticsTest",
                    "AtmosphericElectricityAndThunderTest", "WeatherShelterTest",
                    "WeatherTest", "StormLightTest", "StormService", "PavementStormTest",
                ])
            ),
            TestSuiteGroup(
                id: "openworld",
                title: "Open World & Ecology",
                description: "Landscape layers, river hydraulics, OFPA data layers and desire paths, biomes, foliage, PCG, and planetary ecology.",
                suites: pick([
                    "LandscapeLayersAndTerrainMeshBlendTest", "HydrologicalWaterBodiesEngineTest",
                    "WorldDataLayersOfpaAndDesirePathsTest", "BiomeComposerVistaDirectorAndZoneVolumesTest",
                    "FoliageAndVegetationEngineTest", "WorldPcgAndSplineGraphTest",
                    "PlanetaryAndEcologyTest", "VolumetricTerrainDeformationTest",
                    "LoadBearingArchitectureTest", "WorldAndWeatherStudioTest",
                ])
            ),
            TestSuiteGroup(
                id: "render",
                title: "Render & Groom",
                description: "Frame renderer, async TBDR graph, bindless visibility buffer, MetalFX, spatiotemporal denoiser, 4DGS/neural, groom, and materials.",
                suites: pick([
                    "EngineFrameRendererTest", "AsyncRenderGraphTbdrAndProfilingTest",
                    "BindlessResidencyAndVisBufferTest", "MetalFxUpscalingOpticalFlowAndUnifiedTlasTest",
                    "SpatiotemporalDenoiserAndRayReconstructionTest", "Dynamic4DGSAndNeuralEngineRuntimeTest",
                    "GroomAndHairEngineTest", "FrontierRenderStudioTest",
                    "FrontierVisuals2030Test", "FrontierLightingTest", "FrontierGpuVfxTest",
                    "CheckerboardAndRenderTest", "RenderTier2Test", "DefaultVisualsReflectionsTest",
                    "VisualsLiquidOpticsLightingTest", "SubstrateMaterialsTest", "SpectralColorMasteringTest",
                ])
            ),
            TestSuiteGroup(
                id: "cinema",
                title: "Cinema & Automation",
                description: "Wave-optics lenses, photochemical sensor, master gaffer & DI finishing, autonomous director, STL predictive control, and virtual production.",
                suites: pick([
                    "WaveOpticsLensesAndPhotochemicalSensorTest", "MasterGafferGripAndDiColorFinishingTest",
                    "AutonomousDirectorAndMultiCamEditorialTest", "PredictiveControlStlConsoleAndIntentAutomationTest",
                    "CinemaCameraFrontierTest", "CinemaCameraOpticsTest", "CinemaLightingFrontierTest",
                    "CinemaLabAndControllerTest", "CinematicsPartitionTest", "CameraTrackAutomationTest",
                    "CameraTracksAndFollowTest", "LightingTrackAndAutomationTest",
                    "GenreCamerasAndCinematicsTest", "UniversalAutomationDirectorTest",
                    "LiveLinkAndVirtualProductionTest", "CinemaAndAutomationStudioTest",
                ])
            ),
            TestSuiteGroup(
                id: "studios",
                title: "10 Unified Studios",
                description: "End-to-end integration suites across all 10 unified Studio facades, OrraEngine orchestrator, and scene recipes.",
                suites: pick([
                    "EngineApiErgonomicsTest", "FullEngineStudioApiTest", "OrraEngineFullIntegrationTest",
                    "WorldAndWeatherStudioTest", "CinemaAndAutomationStudioTest",
                    "FrontierRenderStudioTest", "ProductionAndPlatformStudioTest",
                    "StudioProfilesTest", "SceneRecipeDslAndPresetExplorerTest",
                ])
            ),
            TestSuiteGroup(
                id: "dx",
                title: "Engine DX & Diagnostics",
                description: "Config provenance, wiring auditor, time-travel repro capsules, Perfetto/crash diagnostics, scene recipe DSL, editor core, and cooker.",
                suites: pick([
                    "ConfigProvenanceAndWiringAuditorTest", "AssetProvenanceAndTimeTravelReproTest",
                    "SceneRecipeDslAndPresetExplorerTest", "CrashMemoryAndPerfettoDiagnosticsTest",
                    "OrraDagDaemonHotReloadRemoteCasAndBisectTest", "SceneEditorAndPrefabCoreTest",
                    "NativeGpuAssetCookerTest", "MediaCodecAndPlatformServicesTest",
                    "MultiDomainGraphsOpenAssetsAndTelemetryTest", "NodeGraphDebuggerAndGpuBackendTest",
                    "EngineApiErgonomicsTest",
                ], matching: { name in
                    name.contains("Provenance") || name.contains("WiringAuditor") || name.contains("SceneRecipe") || name.contains("Perfetto")
                })
            ),
            TestSuiteGroup(
                id: "mcp",
                title: "Remote & MCP",
                description: "Remote JSON-RPC protocol, live inspection, pause/step control, startup services, studio profiles, and MCP server integration.",
                suites: pick([
                    "RemoteProtocolTest", "RemoteInspectTest", "RemotePauseTest",
                    "StudioProfilesTest", "StartupServiceTest", "AtomicOutputTest",
                    "ConfigSystemTest", "PresetLibraryTest",
                ], matching: { name in
                    name.localizedCaseInsensitiveContains("Mcp")
                })
            ),
        ]
    }
}
