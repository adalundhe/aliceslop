# OrraMetal Engine Documentation Hub

Welcome to **OrraMetal**, a modular pure-C++20 / Metal 3 & 4 game, physics, cinematography, and simulation engine built natively for **Apple Silicon Unified Memory Architecture (UMA)** — engineered for configurations like **Apple M5 Max (18 CPU cores, 40 GPU cores, 128 GiB UMA, multi-channel NVMe SSD)** with bit-exact `1T == 18T` deterministic simulation, zero-hitch streaming, and strict Engine/Game isolation.

This hub indexes all **95 grouped reference manuals and cookbooks across 32 domain directories** (plus `README.md` and [`BUGS.md`](BUGS.md), **97** Markdown files total) in a **Foundations-first** onboarding sequence. Live repository facts:
- **Pure-C++20 / Metal Core Engine (`OrraMetal/Engine/`):** **`640`** source files (`0` Python files) across **`377`** modules (`524` headers [`356` `.hpp` + `168` `.h`], `112` `.metal` shaders, `1` `.cpp`, `2` `.mm`, `1` `.inl`) · **`311`** mirrored Engine configs (`352` total with `41` Game configs) · **`10`** domain studio facades.
- **Presets, Cooker & Native CLI (`Tools/orra`):** **`3,643`** curated presets (`325` directory + `3,318` catalog across `12` bundles) validated by `Tools/orra presets validate` (`0` errors) · native C++20 cooker, validator (`18` CLI + `11` runtime omission canaries, `19` unique checks), DCC bridge, graph/HTN compilers, and governance linter (`Tools/orra lint`, `Tools/orra mirror --include-tests`).
- **Verification Inventory (`OrraMetal/tests/`):** **`613`** native test suites (`447` `.cpp` + `166` `.mm`), serialized via `Tools/orra lock` and `Tools/orra test`.

For the high-level repository map and measured Apple M5 Max telemetry, see [OrraMetal/ARCHITECTURE.md](../../ARCHITECTURE.md). For tracked engine defects, see [BUGS.md](BUGS.md).

---

## 1. Onboarding Reading-Order Roadmap

Start with the 6-chapter **Foundations** curriculum to learn OrraMetal's Decima mental model, then follow your discipline track into the grouped domain manuals and end-to-end **Cookbooks**:

```mermaid
flowchart TD
    F["1. Foundations (01..06)\nMental Model, Resources vs Instances,\nECS Traits, Typed Effects, NodeGraph, Config"] --> C["2. Core & API\nEntity/ECS, OCF1 CoreFile, EventBus,\n18C AllCoreRuntime, Lockless Concurrency,\nStrict Config & 3,643 Presets, Studio Facades"]

    C --> SW["3. Streaming & World\nViewDependentStreamer (128 MiB MTLHeap),\nTexture/MTLIO & PSO Streaming,\nWorldPartition, ClusterLodDag, Clouds & Destruction"]

    SW --> VIS["4. Visuals, Optics & Materials (Default-On)\nFrameSyncRing/FramePacer/EngineFrameRenderer,\nRenderGraph/Visibility/TAA, Hybrid Reflections,\nLightStudio & GI, Spectral Color & HDR,\nCinemaFrontier Optics/Sensor/Print, Substrate & VFX"]

    SW --> SIM["5. Physics, Rigging, Motion & Cinematics\nRigid/Featherstone, Collision/GPU LBVH, Ragdolls,\nTerrainIK, Fluids/VDB/Ocean, MPM/XPBD/Aero,\nDeformation, Rigging, Animation, Biomechanics & Sequencer"]

    SW --> GAME["6. AI, Combat, Gameplay, Audio, UI & Input\nHTN, A-Life, 5-Sense Cortex, Crowd/Psychology,\n3D Navigation, Biomechanical Combat & Abilities,\nSpatial/RT Audio, Flexbox/SDF UI & 8 kHz Input"]

    C --> OPS["7. Build, Network, Persistence, Graph & Studio Tooling\nC++20 OrraDag Build/Cook/Bake/Version/A-B,\nEncrypted Delta Netcode, Save/Replay/Desync,\nJSON-RPC Remote, NodeGraph Compiler & GPU IR,\nAsset Cooker/DCC Bridges, Profiler & Wireframe Studio"]

    VIS & SIM & GAME & OPS --> CB["8. Production Cookbooks (1..6)\nBoss Encounter, Hero Character Art-to-Runtime,\n8x8 km Open World, Cinematography & HDR,\nM5 Max Roofline Playbook & Troubleshooting"]
```

---

## 2. Core Engineering Principles

1. **Resources vs. Instances:** Immutable authored blobs (`OCF1` CoreFiles with ARM64 PMULL+EOR3 IEEE-802.3 CRC32 validation, cooked `ORCK` bundles, `.orrapak` / `.orst` / `.orgt` streams, `StaticTileBlob`) mount in-place with zero per-object `malloc`s, separate from compact mutable per-frame instances.
2. **Composition-First Entities:** `engine::ecs::Entity` is an 8-byte generational handle — no `AActor`/`UObject` inheritance trees. Attach sparse-set components, open traits (`TraitsList<...>`), and targeted open messages (`Entity::dispatch`).
3. **Typed Algebraic Effects & Multi-Rate Ticks:** Cross-domain logic composes via zero-allocation `engine::fx::Effect<A, E, R>`, lock-free `EventBus` rings, and independent rational tick clocks on `SystemScheduler` (`120 Hz` physics/combat, `60 Hz` animation/visibility/audio, `30 Hz` fluids, `20 Hz` HTN AI, `10 Hz` weather, `2 Hz` defrag, `0 Hz` event-driven fracture).
4. **Default-On Physical Visuals & Materials vs. Strictly Opt-In Simulation:** `Engine/Render/Visuals/` and `Engine/Materials/` ship active with physically calibrated defaults (`"enabled_by_default": true`). Every other domain (`ViewDependentStreamer`, AI, Combat, Audio, Networking, Rigging, Persistence, Tools) allocates **`0 B` heap** when unattached.
5. **Zero Arbitrary Hard Caps & Partial JSON Overrides:** Capacity fields scale upward cleanly (`0 = unbounded` or wide validated bounds) via minimal partial JSON overlays (`ORRA_CONFIG_OVERRIDES`, `addOverrideSearchRoot`, `setEngineOverrideJson`, or curated `PresetLibrary` stacks) — never copy whole config files or fork engine code.
6. **Strict Engine / Game Isolation:** `OrraMetal/Engine/` has zero `Game/` includes, zero `../` parent includes, and zero game-specific symbols — enforced continuously by `Tools/orra mirror --include-tests` (`Engine/Core/Diagnostics/EngineGovernance.hpp`).

---

## 3. 30-Line "Hello OrraMetal" Quick-Start

```cpp
#include "Engine/Core/Engine.hpp"
using namespace engine;

struct Transform { float x = 0.f, y = 0.f, z = 0.f; };
struct Velocity  { float vx = 0.f, vy = 0.f, vz = 0.f; };
struct MovedEvent { ecs::Entity entity; float x; };

int main() {
    // 1. Load Engine/Config/Core/engine_config.json with a 1-key partial override:
    core::ConfigRegistry configs;
    configs.setEngineOverrideJson( "Core/Engine", R"({"physics_rigid_hz": 120})" );
    const auto& engineCfg = *core::requireConfigOrThrow( core::EngineConfig::loadDefaultConfig( configs ) );

    // 2. Boot modular host (CoreStreamer, Entity Registry, EventBus, SystemScheduler):
    core::DecimaEngineHost host( engineCfg );
    host.events().registerEvent<MovedEvent>();

    // 3. Spawn a composition-first entity (8-byte generational handle, zero inheritance):
    const ecs::Entity actor = host.entities().create();
    host.entities().attach( actor, Transform{ 0.f, 0.f, 0.f } );
    host.entities().attach( actor, Velocity{ 120.f, 0.f, 0.f } ); // 120 cm/s

    // 4. Register a 120 Hz effect-driven domain with explicit resource write mask:
    tick::DomainConfig physCfg{};
    physCfg.name = "RigidPhysics";
    physCfg.rate = tick::TickRate::hz( engineCfg.physicsRigidHz );
    physCfg.writes = tick::mask( tick::Resource::RigidBodies );
    host.registerDomain( tick::Domain::RigidPhysics, physCfg,
        fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>( [&]( const tick::TickEnv& env ) {
            const float dt = float( env.get<tick::TickClockView>().dtSeconds );
            host.entities().view<Transform, Velocity>( [&]( ecs::Entity e, const Transform&, const Velocity& v ) {
                host.entities().edit<Transform>( e, [&]( Transform& t ) { t.x += v.vx * dt; } );
                (void)events::emit( MovedEvent{ e, host.entities().get<Transform>( e )->x }, e )
                    .run( env.get<events::EventRuntime>() );
            } );
            return fx::Result<tick::TickOutcome, tick::TickError>::success( tick::TickOutcome::keepRunning() );
        } ) );

    // 5. Advance one 60 fps display frame (deterministically steps 120 Hz physics twice):
    const tick::AdvanceSummary summary = host.advanceFrame( 1.0 / 60.0 );
    return summary.totalTicks == 2u ? 0 : 1;
}
```

---

## 4. Complete Grouped Documentation Index (95 Manuals · 32 Domains)

### I. Foundations (`Foundations/`)

| Manual | Topics Covered |
| --- | --- |
| [**01. Mental Model & Decima Philosophy**](Foundations/01_MentalModelAndDecimaPhilosophy.md) | Apple Silicon UMA architecture, Resource/Instance split, default-on visuals vs. opt-in simulation, UE 5.9 comparison |
| [**02. Resources & Instances**](Foundations/02_ResourcesAndInstances.md) | `OCF1` in-place blobs, `GlobalUuidTable`, `OffsetPtr`, `StaticTileBlob`, immutable resource ownership vs. hot runtime state |
| [**03. Entities, Components & Traits**](Foundations/03_EntitiesComponentsAndTraits.md) | 8-byte generational `Entity`, paged sparse sets, open `ComponentTraits`, zero-virtual `Entity::dispatch` |
| [**04. Typed Effects, Messages & Independent Ticks**](Foundations/04_TypedEffectsMessagesAndIndependentTicks.md) | `fx::Effect<A, E, R>`, lock-free `EventBus`, exact rational `TickRate` clocks, conflict-free DAG waves on `SystemScheduler` |
| [**05. NodeGraph First Principles**](Foundations/05_NodeGraphFirstPrinciples.md) | Declarative ASG/SSA NodeGraphs, DCE/CSE/constant folding, AOT ARM64 NEON C++ & Metal emission, `.dylib` hot-reload |
| [**06. Config, Data-Driven Defaults & First Project**](Foundations/06_ConfigDataDrivenDefaultsAndFirstProject.md) | Strict RFC 8259 mirrored configs, 4-layer partial JSON overrides, zero arbitrary hard caps, bootstrapping your first scene |

---

### II. Core Runtime & Studio API (`Core/`, `API/`)

| Domain | Manual | Topics Covered |
| --- | --- | --- |
| **Core** | [**Entity & Component Model**](Core/EntityAndComponentModel.md) | `Entity`, `Registry`, `Resource`, `FlatHashMap`, `FlatMap`, `SimulationTime`, `Deadlines`, `DecimaEngineHost` |
| **Core** | [**CoreFile, StaticTiles & Scene**](Core/CoreFileStaticTilesAndScene.md) | `OCF1` blobs, ARM64 PMULL+EOR3 IEEE-802.3 CRC32 validation, `__crc32cd` UUID hashing, `VTableRegistry`, `StaticTileBlob`, `Scene` |
| **Core** | [**Effects, EventBus & Scheduling**](Core/EffectsEventBusAndScheduling.md) | Algebraic `fx::Effect` / `SmallEffect`, causal wait-free `EventBus` rings, `SystemScheduler` multi-rate DAG execution |
| **Core** | [**Jobs, AllCore & Memory**](Core/JobsAllCoreAndMemory.md) | Persistent 18-core `AllCoreTeam`, Darwin `FutexBarrier`, Chase-Lev work-stealing `Jobs`, TLSF `RelocatableHeap`, `Arena`, `SlabPool` |
| **Core** | [**Lockless Concurrency & Deadlock Prevention**](Core/LocklessConcurrencyAndDeadlockPrevention.md) | ARM64 LSE memory ordering, wait-free ring contracts, `1T == 18T` determinism rules, deadlock-free barrier topology |
| **Core** | [**Config & Override Manual**](Core/ConfigAndOverrideManual.md) | Strict RFC 8259 parser, `schema_version: 1`, 4-layer partial JSON patches, `Tools/orra mirror --include-tests` |
| **Core** | [**Preset Library & Profiles**](Core/PresetLibraryAndProfiles.md) | `PresetLibrary`, `PresetStack` layer precedence, conflict validation, `Tools/orra presets` |
| **Core** | [**Preset Mega-Catalog Overview**](Core/PresetMegaCatalogOverview.md) | Architecture and taxonomy of all 3,643 validated presets across 12 bundles and 325 directory presets |
| **Core** | [**Subsystem Presets Catalog**](Core/SubsystemPresetsCatalog.md) | Complete index of subsystem-level preset manifests and module overlay keys |
| **Core** | [**Preset Pack: Visuals & Cinema**](Core/PresetPack_VisualsAndCinema.md) | Curated rendering, lighting, spectral color, HDR, camera optics, and look-dev presets |
| **Core** | [**Preset Pack: World, Materials & Physics**](Core/PresetPack_WorldMaterialsAndPhysics.md) | Curated open-world, weather, terrain, material thermodynamics, rigid/fluid/soft-body physics presets |
| **Core** | [**Preset Pack: Gameplay, Audio & Tech**](Core/PresetPack_GameplayAudioAndTech.md) | Curated AI, combat, animation, audio, UI, input, streaming, and performance presets |
| **Core** | [**4-Pillar Camera, Lighting & Universal Automation**](Core/FourPillarCameraLightingAndUniversalAutomation.md) | Location, Event/Trigger, Temporal & Effect-Based automation across `CameraTrackAutomationEngine` (Preston FIZ, occlusion AF, split-focus, Auto-Scheimpflug, Dolly-Zoom, EV lock), `LightingTrackAndAutomationEngine` (12 spatial rigs, yoke servo, tungsten lag, 12 Rosco/Lee gels, 4:1 Key-to-Fill lock, DMX-512, 128 B `AreaLightGpuRecord`), and 12-domain `UniversalAutomationDirector` (98 params, MasterCue, 0-drift musical clock, PID goal seekers, 2s look-ahead, non-bypassable WCAG/BT.1702 Safety Governor, GGPO rollback & remote/VM/take-capture) |
| **API** | [**Units, Config Bootstrap & Studio Facades**](API/UnitsConfigBootstrapAndStudioFacades.md) | Strong physical unit types, universal config bootstrap, HTN relation registry, `CoreStudio` / domain facades (`initNetworkSession(..., PeerRole)`) & `OrraEngine` lazy `0 B` opt-in orchestrators |

---

### III. Streaming & Open World (`Streaming/`, `World/`)

| Domain | Manual | Topics Covered |
| --- | --- | --- |
| **Streaming** | [**View-Dependent Streaming (`ViewDependentStreamer`)**](Streaming/ViewDependentStreaming.md) | Multi-view (`1..8`) camera/telephoto/cut-prewarm demand, closed-loop `ClusterLodDag` `b12=pageDemandOut`, GPU Reversed-Z Hi-Z authority, `> 90°` whip-pan swept frustum, ancestor elevation, `RegisteredPageRange`, `128 MiB` `MTLHeapTypePlacement` & 3 `ViewDependent_*` presets |
| **Streaming** | [**Texture & Asset Streaming**](Streaming/TextureAndAssetStreaming.md) | `.orrapak` transitive DAG packs, `MTLIOCommandQueue` direct NVMe→GPU, `.orst` 18-core UMA, `.orgt` 40-core GPU-direct RGBA8/ASTC 4×4, `ResourceStreamEngine` |
| **Streaming** | [**Shader Pipeline & PSO Streaming**](Streaming/ShaderPipelineAndPsoStreaming.md) | Metal 3 `MTLBinaryArchive` & Metal 4 `MTL4Archive` PSO hydration, Tier-0 zero-hitch fallbacks, `~68 B/PSO` Hot/Cold SoA, live shader hot-reload |
| **World** | [**World Partition & Cluster-LOD DAG**](World/WorldPartitionAndClusterLodDag.md) | `WorldPartitionGrid`, HLOD cells, 4-key-time GI `contentHash`, `ClusterLodDag` (`DagTraversalUniforms` 320 B + `b12=pageDemandOut`), octahedral Vista impostors, 16×16 SRAM `ProceduralPlacement` (`readbackTruncated`, `fillCandidateWindow`) |
| **World** | [**Volumetric Terrain, Clouds & Destruction**](World/VolumetricTerrainCloudsAndDestruction.md) | Skirtless `TerrainClipmap`, `VolumetricTerrainSdf` caves/overhangs, 64K² SVT, Nubis³ volumetric clouds & superstorms, split-instance anisotropic `DestructionSystem` |
| **World** | [**Vehicles, Cables/EM, Planetary Ecology & Architecture**](World/VehiclesCablesPlanetaryEcologyAndArchitecture.md) | `VehicleAndMachineryDynamics` (Pacejka MF6.2, Bekker-Wong, BEMT-VRS, Savitsky), `CosseratRopesAndElectromagnetism` (Cosserat rods, Kirchhoff MNA, Paschen arcs, pyrolysis), `PlanetaryAndLivingEcology` (64-bit WGS84, Yoshida4, trophic ecology), `LoadBearingArchitecture` (CGA split-grammar, Euler/Mohr-Coulomb structural cascade) |

---

### IV. Rendering, Shaders, Color, Camera, Materials & VFX (`Render/`, `Shaders/`, `Color/`, `Camera/`, `Materials/`, `VFX/`)

| Domain | Manual | Topics Covered |
| --- | --- | --- |
| **Render** | [**FrameSyncRing, FramePacer & EngineFrameRenderer**](Render/FrameSyncRingPacerAndEngineFrameRenderer.md) | 3-slot lock-free 64-bit `MTLSharedEvent` timelines, 18C CAS UMA upload/readback rings, 4-mode `FramePacer` (`FixedLock`/`Unlocked`/`ProMotionAdaptive`/`DeterministicCapture`), 11-stage/16-pass composable `EngineFrameRenderer` + standalone AOT `Engine.metallib` & lazy `OrraEngine` opt-in |
| **Render** | [**RenderGraph, Visibility & TAA**](Render/RenderGraphVisibilityAndTaa.md) | Transient `RenderGraph` heap aliasing (`66.7%` VRAM saved, wired `RenderGraphConfig`, `waitFenceIndices` 24 inline + `activeSyncCount_` spill retention, `wasSignaled()` auto fallback fence, compute/render/blit `beginSync`/`endSync`), 2-phase Hi-Z `GpuVisibility` (`max_icb_commands`, `ensureIcbCapacity`, `icbOverflowCount`), 45° 2× MSAA Checkerboard TAA, PID DRS, Clustered PBR & PostProcess |
| **Render** | [**Default Hybrid Reflections & Visuals**](Render/DefaultHybridReflectionsAndVisuals.md) | Default-ON `Engine/Render/Visuals/` stack: hybrid RT+Hi-Z reflections, AAA shading models, GTAO & temporal visuals, TBDR 64 B K-buffer Hair OIT |
| **Render** | [**Light Studio & Physical Sky**](Render/LightStudioAndPhysicalSky.md) | `LightStudio` gaffer workflows, analytic LTC area lights, IES LM-63 profiles, gobos, Hillaire physical sky ephemeris & live IBL, soft contact-hardening cached shadows |
| **Render** | [**Frontier Lighting & GI**](Render/FrontierLightingAndGi.md) | Radiance Cascades, ReSTIR GI, spectral caustics, neural radiance cache, cascaded sparse `VoxelIrradiance` 4-key-time GI |
| **Render** | [**Frontier Visuals 2030**](Render/FrontierVisuals2030.md) | Next-gen visibility/shading research modules, micro-geometry fidelity, temporal stability & Apple Silicon roofline scaling |
| **Render** | [**StageCraft, Gaffer Haze & Corneal Optics**](Render/StageCraftGafferHazeAndCornealOptics.md) | Virtual production LED volumes, gaffer light shaping, physically coupled Mie haze, and corneal/ocular optical transport |
| **Render** | [**Stylized/2D/Portal/XR/Sensor, Exotic Color & Procedural Geometry**](Render/Stylized2DPortalXrSensorExoticColorAndProceduralGeometry.md) | `Stylized2DPortalXrSensor` (6 live M5 Max modes: NPR, 2D, 48 B 3DGS, non-Euclidean Lengyel `[0,1]` portals/mirrors, stereo XR foveation, 5-mode LWIR/NVG/Sonar/LIDAR/X-Ray sensors — `43.53 MiB` @ `640×360`, `0 B` disabled, `0` allocs/NaN), `ExoticMaterialsAndSpecialtyColor` (7 exotic optical families, 7 historical film emulsions, Machado CVD), `RuntimeProceduralGeometry` (BSP CSG, Loop/Catmull-Clark, NURBS, Hermite Dual-Contouring, LSCM UV, QEM), `VolumetricBeamsAndFluidDecals` |
| **Shaders** | [**OrraShader System & Frontier Optical Transport**](Shaders/OrraShaderSystemAndOpticalTransport.md) | OrraShader Waves 1–4D: strongly-typed SSA `OrraShaderIR`, 5-layer `OrraMaterialComposer`, `FeatureShaderGraph`, multi-DCC `OrraShaderExchange` (hard recursive OSL ban), 64-cartridge `OrraCanonicalShaderLibrary`, 7-gate `OrraShaderChecker`, Click-Any-Pixel debugger & PSO governance, spectral/microfiber/neural/4DGS & TBDR SER optical transport, `Tools/orra shader` |
| **Color** | [**Spectral Color & HDR Mastering**](Color/SpectralColorAndHdrMastering.md) | Wide-gamut color management, spectral uplifting & metamerism, ACES 2.0 / AgX / Khronos PBR Neutral ODTs, `.cube` LUTs, Apple XDR 1,600-nit EDR & GPU scopes |
| **Camera** | [**Cinema Camera, Optics & Film**](Camera/CinemaCameraOpticsAndFilm.md) | `PhysicalLens`, 8-slot `OpticalFiltersAndFilm`, `CameraDirector` priority stack, trauma shake, 6.08 MiB `CameraOptics.metal` |
| **Camera** | [**Cinema Frontier: Lens, Sensor, Print & Rigs**](Camera/CinemaFrontierLensSensorPrintAndRigs.md) | Multi-element sequential raytraced 4D optics, ARRI dual-gain sensor + `needMicroContrast` Wave-1 gating, two-stage negative→print chemistry, HNCS, depth/Laplacian focus peaking, Scheimpflug rigs (`0.478 ms` p50, `7.44 MiB` 4K VRAM) |
| **Camera** | [**Optical Bench, Film/Filter Lab & Fluent Controller**](Camera/OpticalBenchFilmFilterLabAndFluentController.md) | MTF optical bench analyzer, photochemical film/filter lab, UV/IR presets, fluent `CinemaCameraController` |
| **Camera** | [**Tracks, Smart Follow & One-Shot Director**](Camera/TracksSmartFollowAndOneShotDirector.md) | Arc-length spline camera tracks, smart lock-on follow rigs, combat punch envelopes, one-shot director choreography |
| **Materials** | [**Material Registry & Thermodynamics**](Materials/MaterialRegistryAndThermodynamics.md) | 73+ physical `MaterialTraits` archetypes, `MaterialSynthesisConfig`/`MaterialSynthesisParams`-wired `washburnImbibition`, `evaluateFrostPhase`, `synthesizeAcousticFracture`, `synthesizeLocalMaterial` & `MaterialLibrary` |
| **Materials** | [**Substrate Materials & Graph Compiler**](Materials/SubstrateMaterialsAndGraphCompiler.md) | Default-ON 5-layer physical `SubstrateMaterial`, energy-conserving multi-lobe BRDF, native Metal material graph compiler (zero OSL) |
| **Materials** | [**Weathering & Frontier Materials 2030**](Materials/WeatheringAndFrontierMaterials2030.md) | `WeatheringField`, `MicrostructureDesc`, `StratifiedInterior` (explicit invalid-profile marker `f0MetalSatStratum.w == -1.0f`), 16 B `ThermoPhaseState` (28-bit `8.75 µK` temp + 12-bit stress/hardness/oil), `InverseBrdfFitter` |
| **VFX** | [**GPU VFX: Particles, Ribbons & Decals**](VFX/GpuVfxParticlesRibbonsDecals.md) | 256K GPU-driven indirect particles, Catmull-Rom ribbons, deferred wet OBB decals |
| **VFX** | [**Frontier Coupled OIT & RT GPU VFX**](VFX/FrontierCoupledOitAndRtGpuVfx.md) | Hardware-RT collided 262K–524K particles coupled to fluids/aero, Weighted Blended OIT & 4-layer Deep Opacity Maps (`0.074 ms` p50) |

---

### V. Physics, Rigging, Animation, Biomechanics & Cinematics (`Physics/`, `Rigging/`, `Animation/`, `Biomechanics/`, `Cinematics/`)

| Domain | Manual | Topics Covered |
| --- | --- | --- |
| **Physics / Rigid** | [**Rigid Solver, Joints & Articulations**](Physics/Rigid/RigidSolverJointsAndArticulations.md) | `ParallelPhysicsWorld` (`5.6×` Jolt, `1T == 18T`), fused NEON `ManifoldBatch4`, Featherstone articulations, TGS-Soft CCD, mesh SDF buoyancy |
| **Physics / Collision** | [**Collision Broadphase, SAT & GPU LBVH**](Physics/Collision/CollisionBroadphaseSatAndGpuLbvh.md) | `RigidGeometry` (`OrbitPath : Path`), lock-free `QBVH4` / `StaticQBVH4`, GJK/EPA, analytical SAT 4-point clipper, 40C `GpuCollisionPipeline` (`32 B` `GpuCollisionCounters`, generalized `[32, 1024]` scan TG, `gpuBroadphasePairs` / `gpuNarrowphasePairs`), Screw CCD & Scene Queries |
| **Physics / Ragdoll** | [**Articulated & Euphoria Ragdolls**](Physics/Ragdoll/ArticulatedAndEuphoriaRagdolls.md) | `ArticulatedRagdoll`, asymmetric anatomical joint envelopes, Euphoria active balance & neural delay reflexes, pose-matched get-up & 18-core `CrowdRagdollPool` |
| **Physics / IK** | [**Terrain IK**](Physics/IK/TerrainIK.md) | Biped, ballet *demi-pointe*/foot-roll, quadruped, and multi-segment aim torsion terrain-adaptive IK |
| **Physics / Fluids** | [**Fluids, Thermo & Sparse VDB**](Physics/Fluids/FluidsThermoAndSparseVdb.md) | GPU shallow-water equations, 3D multigrid Air NS, IAPWS-95 water thermodynamics, sparse `8³` VDB combustion, APIC/FLIP liquid, Stockham 2D FFT JONSWAP ocean |
| **Physics / Fluids** | [**Surface Liquid Seepage, Aging & Spectral Optics**](Physics/Fluids/SurfaceLiquidSeepageAgingAndSpectralOptics.md) | Unified `SpectralOptics.h` (Airy/Belcour/Beer–Lambert/Kubelka–Munk/Bremmer Soret spectrophotometry blood aging), 14 calibrated `LiquidSpecies`, 6-port zero-alloc `PhysicalFieldBus`, 32 B/cell 4-pass `SurfaceLiquidField` (`9.01 MiB` @ 256×256, `maxCellErr = 6.63e-07`, `maxOptErr = 1.19e-07`, `0` VRAM growth) & Wave B materials/visuals/lighting coupling (`112 B` `CausticUniforms`) |
| **Physics / Frontier** | [**Continuum Soft Body & Aerodynamics**](Physics/Frontier/ContinuumSoftBodyAndAero.md) | 40C GPU MLS-MPM continuum (snow/mud/sand), 18C sub-stepped XPBD cloth/rods/muscles, Lagrangian vortex-particle aerodynamics & Mach-343 shockwaves |
| **Physics / Frontier** | [**Pressure, Blast, Frontier Particles & 48-Mode Decay**](Physics/Frontier/PressureBlastParticlesAnd48ModeDecay.md) | `CompressibleBlastField` (positivity-preserving Einfeldt-Roe HLLC 3-wave Riemann 3D Euler shockwaves/Mach stems, `0.0000` CPU/GPU parity), 4-level matrix-free SPD W-cycle SRAM MGPCG (`ApicFlipLiquid` `16,328×` & `SparseFluidVdb` `104,267×` residual drop vs Jacobi) / Cut-Cell / Cavitation / Darcy, 32K union-AABB Barnes-Hut/FMM aero (`18.7×` speedup), pneumatic XPBD chambers (`1T == 18T`), 6 opt-in `CoupledOitGpuVfx` particle upgrades & 0-ULP CPU==GPU 48-mode 3D `DecayAndAgingDeformation` (`1.52 MiB` VRAM) |
| **Physics / FrontierNext** | [**Next-Gen Physics Depth & Breadth**](Physics/FrontierNext/NextGenPhysicsDepthAndBreadth.md) | IPC barrier contact solver, hyperelastic FEM & dynamic slicing, differentiable physics, exact island/symplectic solver, granular terramechanics, modal vibro-acoustics, naval hydrodynamics, flight & aero surfaces, fire/thermodynamics, electromechanics & multiphysics tribology coupling |
| **Physics / Deformation** | [**Multi-Scale Deformation Manual**](Physics/Deformation/MultiScaleDeformationManual.md) | Elastoplastic `DeformationField`, `NestedDeformationClipmap` (`1.5 cm` bootprints & persistent cache), `SurfaceDentGouge` |
| **Rigging** | [**Rigging, Geometry & Workbench**](Rigging/RiggingGeometryAndWorkbench.md) | `EditableMesh` & `MeshProcessor` (QEM/meshlets/Voronoi), `ColliderFitter` (`exportToJson`/`importFromJson` `"coordinate_space": "bone_local_cm"`), 400-bone `FullBodyIK`, `RbfCorrectiveSolver`, `AnimationRetargeter` (direct keyframe decode `retargetClip`), `CharacterWorkbench` |
| **Rigging** | [**Frontier Biomechanical Rigging**](Rigging/FrontierBiomechanicalRigging.md) | Single-pass 100K-vert GPU DQS/LBS + self-contact + RBF (`makeDispatchParams` with `rbfDeltaBufferLen`/`rbfWeightCount`), lazy `0 B` `FacialRigSystem` + `initialize()`, `NeuralTissueDeformer` (`validateForGpu` 32 KiB limit), `AnatomicalSkeletonRig`, `PoweredAnimationRig`, `AutoRigBuilder` |
| **Animation** | [**Animation Graph, Motion Matching & Warping**](Animation/AnimationGraphMotionMatchingAndWarping.md) | `PackedQuat48`, C1 inertialization, compiled zero-VM `AnimGraphCompiler`, `< 128 KiB` NEON `LearnedMotionMatching`, zero-skate `LocomotionWarping`, crowd VAT batching |
| **Biomechanics** | [**Musculotendon Physiology & GPU Tissue**](Biomechanics/MusculotendonPhysiologyAndGpuTissue.md) | 226-compartment `MusculotendonRig` (4-arg caller-scratch `computeGravitationalJointTorques`), unified `PhysiologyExertionSystem`, `GpuMuscleFasciaSkin` (`~27 KiB` strided `<= 256` fused TG kernel + SIMD `> 256` kernel) |
| **Cinematics** | [**Cinematic Sequencer Manual**](Cinematics/CinematicSequencerManual.md) | Exact 24M-tick rational timebase, `OSQ1` v3 binary, C1/C2 `CameraDirector` handoff (`kInvalidCameraLayer` guard), 64+ FACS/visemes/gaze, circular-midnight atmosphere, `registerEventChannels(bus, cfg)` / `registerEventChannelsForConfig(bus)` |

---

### VI. AI, Navigation, Combat, Gameplay, Audio, UI & Input (`AI/`, `Navigation/`, `Combat/`, `Gameplay/`, `Audio/`, `UI/`, `Input/`)

| Domain | Manual | Topics Covered |
| --- | --- | --- |
| **AI** | [**HTN Planner & Core Tactics**](AI/HtnPlannerAndCoreTactics.md) | AOT stack-only `goto` HTN planner (`HtnCompiler.hpp`, `Tools/orra htn`), incremental subtree repair, Byrd-box trace, EQS spatial queries, destructible cover |
| **AI** | [**Living World, A-Life & Arena**](AI/LivingWorldALifeAndArena.md) | Persistent A-Life population simulation, pacing director, smart objects & environmental affordances, headless AI Arena regression suite |
| **AI** | [**Frontier Influence, Utility, MCTS & Neural**](AI/FrontierInfluenceUtilityMctsAndNeural.md) | Tactical influence maps, hysteresis utility scoring, bounded MCTS tactical lookahead, compact NEON neural policies |
| **AI / Senses** | [**Composable Five Senses & Cortex**](AI/Senses/ComposableFiveSensesAndCortex.md) | Strict opt-in species composition across Sight, Hearing, Smell, Touch, Taste + optional Bayesian `SensoryCortex` belief fusion |
| **AI / Character** | [**Character Psychology, Drives, Beliefs & Nemesis**](AI/Character/CharacterPsychologyDrivesBeliefsAndNemesis.md) | Personality traits, combat quirks, homeostatic drives, fallible mental models, social memory & Nemesis continuity |
| **AI / Choreography** | [**Universal Triggers, Paths & Blocking**](AI/Choreography/UniversalTriggersPathsAndBlocking.md) | Designer-authored encounter triggers, NPC patrol/formation paths, theatrical staging/blocking & automated encounter auditing |
| **AI / Frontier** | [**GPU Massive Crowds, Dialogue & Bandit Director**](AI/Frontier/GpuMassiveCrowdsDialogueAndBandit.md) | 100K+ Metal GPU crowd simulation, emergent systemic dialogue selection, Thompson-sampling campaign pacing director |
| **Navigation** | [**Open-World & 3D Navigation**](Navigation/OpenWorldAnd3DNavigation.md) | Dynamic multi-tile `DynamicNavMesh` + HPA*, volumetric 3D octree flight/swim navigation, moving-platform links, 100-agent ORCA & flow fields |
| **Combat** | [**Combat Timeline, Posture, Part-Break & DamageModel**](Combat/CombatTimelinePostureAndPartBreak.md) | Frame-exact `ActionTimeline`, Sekiro-style `PostureAndClash` & contact-local hitstop, Horizon-style `PartBreakSystem`, `CombatInspector` frame-scrubber/auditor, 8-modality energy-conserving `DamageModel` (`damage_model_config.json`) |
| **Combat** | [**All-Era Ballistics, Firearms, Explosions & Fragmentation**](Combat/AllEraBallisticsFirearmsExplosionsAndFragmentation.md) | 6 eras & 34 calibrated firearms (bows/flintlocks/rifles/HMG/mortars/ATGM/railguns/lasers), 6-DOF spin/Coriolis/Magnus/Mach-crack, analytical swept CCD + stratified armor/ricochet/spall/blood, 12 explosive regimes (Kingery–Bulmash, Cole underwater, Gurney/Mott fragmentation) |
| **Gameplay** | [**Ability System Manual**](Gameplay/AbilitySystemManual.md) | Hierarchical `_gtag` `TagBitset`, composable `AttributeSet`, `AbilityCatalog`/`AbilityComponent`, elemental × material synergy matrix, `SpatialTriggerWorld` & prefabs |
| **Gameplay** | [**Non-Humanoid Anim, Broad Gameplay, Crowds, GenAudio & Genre Cameras**](Gameplay/NonHumanoidAnimBroadGameplayCrowdsGenerativeAudioAndGenreCameras.md) | `NonHumanoidRiggingAndAnim` (quadruped/arthropod/avian/serpentine/tentacle/VAT), `BroadGameplaySystems` (GAS, Tetris inventory, quests/dialogue, economy, puzzles), `CrowdsSwarmsAndMultiModalNav` (10K+ ORCA/Continuum, IDM/MOBIL traffic, theater director, 3D octree), `GenerativeMusicLipSyncAndMediumAudio` (vertical stems, 15-viseme FACS, multi-medium DSP), `GenreCamerasAndFrontierCinematics` |
| **Audio** | [**Spatial Audio & Acoustic Propagation**](Audio/SpatialAudioAndAcousticPropagation.md) | Zero-alloc RT `SpatialAudioEngine` (8-mode modal DSP, ITD/ILD/Doppler, FDN reverb), wave-aware QBVH4 acoustic diffraction & AI parity, resident-head `AudioStreamDecoder` |
| **Audio** | [**HRTF, Ambisonics, DSP, Foley & Mix**](Audio/HrtfAmbisonicsDspFoleyAndMix.md) | Higher-Order Ambisonics & minimum-phase binaural HRTF, flat-tape NEON `AudioDspGraph`, physics-coupled procedural foley, ITU-R BS.1770 LUFS HDR mix & adaptive music |
| **Audio / Frontier** | [**Hardware-RT Acoustics, Convolution & Vocal Synth**](Audio/Frontier/HardwareRtAcousticsConvolutionAndVocalSynth.md) | Metal Hardware-RT acoustic ray tracing, ARM64 NEON partitioned convolution reverb, biomechanical formant vocal synthesis |
| **UI** | [**UI Engine: Flexbox & MSDF**](UI/UiEngineFlexboxAndMsdf.md) | Zero-alloc retained Flexbox layout (`526` widgets in `4.69 µs`), single-draw multi-channel signed-distance-field (MSDF) text, decoupled native-4K UI compositing |
| **UI** | [**Frontier Vector SDF, Bidi & Diegetic UI**](UI/FrontierVectorSdfBidiAndDiegeticUi.md) | GPU vector SDF primitives, Unicode bidirectional text shaping, dynamic skyline glyph atlas, world-anchored diegetic 3D projection |
| **Input** | [**Input Action System Manual**](Input/InputActionSystemManual.md) | Analog response curves, priority context stack, 150 ms deterministic combat buffer, dual-motor procedural haptics |
| **Input** | [**Frontier Sub-Frame & Adaptive Haptics**](Input/FrontierSubframeAndAdaptiveHaptics.md) | 8 kHz sub-frame input timestamping, adaptive trigger force curves, audio-driven HD haptics, multi-device remapping |

---

### VII. Build, Networking, Persistence, Remote, NodeGraph, Cooker, Telemetry & Tools (`Build/`, `Network/`, `Persistence/`, `Remote/`, `Graph/`, `Cooker/`, `Telemetry/`, `Tools/`)

| Domain | Manual | Topics Covered |
| --- | --- | --- |
| **Build** | [**OrraDag Incremental Build, Versioning & A/B Engine**](Build/OrraDagIncrementalBuildVersioningAndAB.md) | Pure C++20 Merkle DAG (`OrraDag.{h,hpp}`, `Saved/OrraMetal/orra-dag`), `getattrlistbulk(2)` StatCache v2, Buck2 output-digest early cutoff & negative header shadowing, APFS `clonefile(2)` CAS + 5 persistent `CacheVolume`s, immutable `RENAME_EXCL` version manifests, fail-closed GC, and interleaved `ABABAB` Welch + Mann-Whitney U comparator |
| **Network** | [**Frontier Encrypted Delta & Lag Compensation**](Network/FrontierEncryptedDeltaAndLagComp.md) | Zero-dependency RFC 8439 ChaCha20-Poly1305 AEAD with directional `PeerRole` (`Client`/`Server`) KDF & AAD reflection protection, `1.31 B/ent` bit-packed delta snapshots, spatial relevancy LOD, sub-tick `LagCompHitboxRing` |
| **Network** | [**Rollback Netcode, Extensibility, Accessibility & Multi-Domain Tools**](Network/RollbackNetcodeExtensibilityAccessibilityAndMultiDomainTools.md) | `RollbackNetcodeCloudAndPortalStreaming` (GGPO rollback, MMO AOI, CRDT cloud saves, CDN portal streaming), `CrossPlatformI18nReflectionAndScripting` (`.orrapatch`, BCP-47/UAX #9, zero-macro C++20 `Reflect<T>`, gas-metered VM), `AccessibilityHapticsInputAndDiegeticUi` (WCAG 2.1, CoreHaptics AHAP, diegetic UI, dock editor), `MultiDomainGraphsOpenAssetsAndTelemetry` (6 dialects, OpenUSD/glTF/VDB, HDR telemetry, 10 starter presets) |
| **Persistence** | [**Persistence, Replay & NetSync**](Persistence/PersistenceReplayAndNetSync.md) | `F_FULLFSYNC` `AtomicSaveJournal` + HW SHA-256/HMAC, `< 50 µs` CoW `StreamingWorldDeltaStore`, BFS schema migrations, `< 500 KiB` 1-hour replays + `O(log T)` `DesyncBisector`, `TimeScrubRing`, GGPO `RollbackSession` |
| **Remote** | [**Remote Server & Protocol**](Remote/RemoteServerAndProtocol.md) | Studio JSON-RPC 2.0 remote control server, live schema introspection, inspection & automation protocol |
| **Graph** | [**NodeGraph Compiler & Studio**](Graph/NodeGraphCompilerAndStudio.md) | Pure C++20 ASG/SSA IR compiler (`GraphCompiler.hpp`, `GraphAuthoringService.hpp`, `Tools/orra graph`), `Spring.hpp` (`expDecay`, `springMatrixExp`, `Dual3`), `Blend.hpp`, native `.dylib` hot-reload |
| **Graph** | [**Frontier NodeGraph Debugger & GPU IR**](Graph/FrontierNodeGraphDebuggerAndGpuIr.md) | Live step/breakpoint `GraphDebugSession`, zero-overhead watch inspection, GPU compute IR lowering |
| **Cooker** | [**Cooker, Bridges & Validation**](Cooker/CookerBridgesAndValidation.md) | Pure C++20 Blender 4.x+ & Maya DCC bridge (`DccBridgeEngine.hpp`, `liborra_bridge.dylib`, `Tools/orra bridge`), Z-up/Y-up parity, `AF_UNIX` live-sync, unconditional nested OSL rejection, `AssetCookerFrontends.hpp` (`Tools/orra cook`, `ORCK` v1 IEEE-802.3 CRC32), `AssetValidator` & 18 CLI + 11 runtime omission canaries (`Tools/orra validate --run-canaries`, `19` unique checks) |
| **Telemetry** | [**Profiler, DebugDraw & Console**](Telemetry/ProfilerDebugDrawAndConsole.md) | `2.32 ns/scope` ARM64 `cntvct_el0` `Profiler` + Perfetto JSON export, zero-alloc 3D `DebugDraw`, live CVar `Console` |
| **Tools** | [**Anatomical Wireframe & Animation Modeling**](Tools/AnatomicalWireframeAndAnimationModeling.md) | `AnatomicalWireframeStudio` Metal SDF viewport, CRC32 `ApprovedPoseVault`, `ModelingTrack` (`default_tcb_*` propagation), 7-detector biomechanical auditor, zero-URL HTML5/SVG review bundles (`"Audit not run"` / `"hasAudit": false` when unaudited) |

---

### VIII. End-to-End Production Cookbooks (`Cookbooks/`)

| Cookbook | End-to-End Studio Scenario |
| --- | --- |
| [**Cookbook 1: Boss Encounter End-to-End**](Cookbooks/BossEncounterEndToEnd.md) | Multi-part Sekiro/Decima boss combining HTN tactics, 5 senses, `ActionTimeline`, `PostureAndClash`, `PartBreakSystem`, active ragdolls, spatial audio & lock-on camera |
| [**Cookbook 2: Hero Character Art-to-Runtime**](Cookbooks/HeroCharacterArtToRuntime.md) | Blender 4.x+ / Maya export (`Tools/orra bridge`) → `ORCK` cook (`Tools/orra cook`) + 18 CLI / 11 runtime omission canaries (`Tools/orra validate --run-canaries`) → 8–12 bone skinning, RBF/Neural tissue, `FullBodyIK`, animation graph & 4K PBR rendering |
| [**Cookbook 3: Open-World Environment & Weather**](Cookbooks/OpenWorldEnvironmentAndWeather.md) | 8×8 km world inside 384 MiB: `WorldPartition`, `ClusterLodDag` + `ViewDependentStreamer`, volumetric terrain/SVT, `ProceduralPlacement`, Nubis³ storms, fluids & CoW delta saves |
| [**Cookbook 4: Cinematography, Lighting & HDR Mastering**](Cookbooks/CinematographyLightingAndHdrMastering.md) | `LightStudio`, physical sky, Radiance Cascades/ReSTIR GI, `CinemaFrontier` optics/sensor/print, spectral color, Apple XDR 1,600-nit EDR & `Sequencer` cutscenes |
| [**Cookbook 5: Performance Roofline & Memory Playbook**](Cookbooks/PerformanceRooflineAndMemoryPlaybook.md) | Apple Silicon M5 Max 18C/40C roofline tuning, UMA zero-copy verification, `ZeroAllocScope` audits & tight per-subsystem VRAM budgets |
| [**Cookbook 6: Troubleshooting & Failure Modes**](Cookbooks/TroubleshootingAndFailureModes.md) | Studio diagnostic encyclopedia: error codes, strict config failures, Metal validation errors, determinism bisection & triage decision trees |

---

## 5. Essential Studio Workflows

### Overriding Engine Defaults Without Touching Engine Files
Drop a minimal partial JSON file in your project's override folder (for example, `MyOverrides/Streaming/view_dependent_streamer_config.json` containing `{"vram_budget_bytes": 268435456}`) and set `ORRA_CONFIG_OVERRIDES=/path/to/MyOverrides` or call `registry.addOverrideSearchRoot("MyOverrides")`. See [Core/ConfigAndOverrideManual.md](Core/ConfigAndOverrideManual.md) and [Streaming/ViewDependentStreaming.md](Streaming/ViewDependentStreaming.md).

### Exporting, Cooking & Validating Characters via `Tools/orra`
```sh
# 1. Install thin Blender/Maya bridge plugin backed by liborra_bridge.dylib, or cook canonical interchange:
Tools/orra bridge install blender --dest Saved/OrraBridgePlugins
Tools/orra bridge cook Saved/OrraExports/hero_rig.orra_asset.json --out Saved/OrraExports/hero_rig.orck

# 2. Validate geometry, skin weights, recursive OSL rejection, ORCK CRC32, and all 18 omission canaries:
Tools/orra validate --input Saved/OrraExports/hero_rig.orck --run-canaries
```
See [Cooker/CookerBridgesAndValidation.md](Cooker/CookerBridgesAndValidation.md).

### Incremental Build, Shader, Cook, Version & Statistical A/B Workflows (`orra-dag`)
```sh
# 1. Inspect changed files and affected DAG waves via APFS getattrlistbulk(2) + StatCache v2:
Saved/OrraMetal/orra-dag plan --changed

# 2. Validate all Engine/Config JSONs + 3,643 presets in-process, then run affected Engine tests:
Saved/OrraMetal/orra-dag validate
Saved/OrraMetal/orra-dag test --changed

# 3. Compile Engine shaders into AOT Engine.metallib + verified MTLBinaryArchive:
Saved/OrraMetal/orra-dag shaders --files OrraMetal/Engine/Render/EngineFrameRenderer.metal \
  --out Saved/OrraMetal/Engine.metallib --archive Saved/OrraMetal/EnginePso.metalarchive
```
See [Build/OrraDagIncrementalBuildVersioningAndAB.md](Build/OrraDagIncrementalBuildVersioningAndAB.md).

### Verifying Config Mirroring, Presets, Lint & Engine/Game Isolation in CI
```sh
# 1. Checks all 352 Engine/Config & Game/Config JSON files (strict RFC 8259, 1-to-1 mirror, 0 orphans)
#    AND verifies zero Engine/ -> Game/ includes, parent "../" includes, or symbol leaks:
Tools/orra mirror --include-tests

# 2. Runs pre-flight C++/MSL/JSON/Markdown/Mermaid lint checks:
Tools/orra lint

# 3. Validates all 3,643 curated presets (325 directory + 3,318 catalog entries across 12 bundles):
Tools/orra presets validate
```
See [Core/ConfigAndOverrideManual.md](Core/ConfigAndOverrideManual.md) and [Core/PresetLibraryAndProfiles.md](Core/PresetLibraryAndProfiles.md).
