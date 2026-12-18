# OrraMetal API Manual: Physical Units, Universal Config Bootstrap, HTN Relation Registry & Studio Facades

> **Document Scope & 1-to-1 Engine Mirror**
> - **Physical Units:** `OrraMetal/Engine/Core/Units.hpp` (`namespace engine::units`, `engine::units::literals`)
> - **Universal Config Bootstrap & 4-Layer Overrides:** `OrraMetal/Engine/Core/ConfigBootstrap.hpp`, `OrraMetal/Engine/Core/Config.hpp`, `OrraMetal/Engine/Core/PresetLibrary.hpp` (`namespace engine::core`)
> - **Collision-Free HTN WorldState Registry:** `OrraMetal/Engine/AI/HtnRelationRegistry.hpp` (`namespace engine::ai`)
> - **Ergonomic Studio Facades & Unified Root:** `OrraMetal/Engine/API/CoreAndStreamingStudio.hpp`, `OrraMetal/Engine/API/AudioStudio.hpp`, `OrraMetal/Engine/API/VisualsAndMaterialsStudio.hpp`, `OrraMetal/Engine/API/PhysicsStudio.hpp`, `OrraMetal/Engine/API/CharacterMotionAndBioStudio.hpp`, `OrraMetal/Engine/API/AiAndGameplayStudio.hpp`, `OrraMetal/Engine/API/CharacterMindComposer.hpp`, `OrraMetal/Engine/API/OrraEngine.hpp` (`namespace engine::api`)
> - **Mirrored Studio Config Schemas (7):** `OrraMetal/Engine/Config/API/core_and_streaming_studio_config.json`, `OrraMetal/Engine/Config/API/audio_studio_config.json`, `OrraMetal/Engine/Config/API/visuals_and_materials_studio_config.json`, `OrraMetal/Engine/Config/API/orra_engine_config.json`, `OrraMetal/Engine/Config/API/physics_studio_config.json`, `OrraMetal/Engine/Config/API/character_motion_and_bio_studio_config.json`, `OrraMetal/Engine/Config/API/ai_and_gameplay_studio_config.json`
> - **Verification Suites:** `OrraMetal/tests/EngineApiErgonomicsTest.mm`, `OrraMetal/tests/FullEngineStudioApiTest.mm`

---

## 1. Executive Overview & First-Principles Ergonomics Architecture

OrraMetal exposes **292 mirrored C++20/Metal subsystem configs** and **3,643 curated presets** spanning rigid/soft/fluid/multiphysics solvers, clustered PBR, ReSTIR GI and OrraShader optical transport, spectral color management, modal and ray-traced acoustics, multi-rate ECS scheduling, predictive streaming, deterministic persistence, and hierarchical task network (HTN) AI. Left unmediated, integrating dozens of low-level headers directly into an application introduces four recurring classes of production defects:

1. **Silent Physical-Unit & Coordinate-Space Mismatches:** Mixing raw `float` values across meter-native gameplay code, centimeter-native Metal shaders and streaming radii, degree-vs-radian angles, decibel-vs-linear audio gains, signed-vs-unsigned gravity scalars, or backward-UV vs forward-pixel motion vectors compiles cleanly and fails subtly at runtime.
2. **Boilerplate Config Bootstrapping & Silent Fallback Drift:** Hand-writing per-subsystem `registry.loadEngine<T>("Subdir/Module")` calls with ad-hoc string paths invites typos, inconsistent handling of legacy vs modern schemas, and brittle startup code whenever config overrides or presets are layered.
3. **Silent Shared-Blackboard ID Collisions:** Independent AI subsystems sharing an HTN `WorldState` historically chose overlapping integer relation IDs (e.g., `SocialHtnRelations` `30..33` clobbering `UtilityHtnRelations` `30`, and `CortexHtnRelations` `20..24` clobbering `SquadHtnRelations` `20..22`).
4. **Cross-Subsystem Enum & Initialization Traps:** Inverted integer enum tables between post-processing and HDR grading (`AgX=0, ACES2=1` vs `ACES2=0, AgX=1`), hard 256-material caps unless three separate config flags are flipped simultaneously, and accidental heap allocations inside real-time audio callbacks when scratch buffers are sized lazily.

OrraMetal solves all four failure modes **structurally at compile time and construction time** via four interlocking architectural pillars:

| Architectural Pillar | Header(s) | Core Guarantee | Runtime Overhead |
| :--- | :--- | :--- | :--- |
| **1. Strongly Typed Physical Units** | `Engine/Core/Units.hpp` | 25 non-convertible 4-byte scalar types + 3D `Pos3Meters`/`Pos3Cm`, `Vel3Mps`/`Vel3Cmps`, `GravityVector`, IEEE-754 `strongOrder` | **Zero** (`sizeof(T) == sizeof(float)`, `trivially_copyable`, `constexpr`) |
| **2. Universal 1-Line Config Bootstrap** | `Engine/Core/ConfigBootstrap.hpp`, `Config.hpp`, `PresetLibrary.hpp` | Single `loadConfig<T>(reg)` & `loadConfigBundle<Ts...>(reg)` over 205 forward-declared traits + direct `loadDefaultConfig` across 292 mirrored configs & 3,643 presets; 4-layer deep JSON merge; fail-loudly RFC 8259 parser; lock-free atomic hot-reload | **O(1)** `tryGet<T>()` atomic load after startup; 128 B aligned immutable PODs |
| **3. Canonical HTN Relation Registry** | `Engine/AI/HtnRelationRegistry.hpp` | 11 `static_assert`-proven pairwise-disjoint relation bands `[0..1023]`; `UnifiedHtnWorldState` (512 relations) & Compact-64 layout; monotonic custom allocator `>= 256` | **Zero** (`constexpr` factory structs + zero-alloc `syncCortexToWorldState`) |
| **4. Composable Studio Facades** | `Engine/API/*Studio.hpp` | Unified `StudioResult<T>`, pre-reserved ECS/RT scratch pools (0 RT allocs), canonical `ToneMapperKind`, `DisplayTarget`, `MotionVectorAdapter`, unbounded `>256` materials, full raw escape hatches | **Zero steady-state heap allocs**; thin inline delegation to settled systems |

### Design Invariants Enforced Across Every Public Facade

- **Fail Loudly, Never Silently:** Every studio initialization and config bootstrap returns `StudioResult<T>` (`engine::fx::Result<T, StudioError>`) or `ConfigResult<T>`. Missing JSON keys, unknown JSON keys, out-of-range parameters, schema version mismatches, or invalid preset IDs abort initialization with `file:line:column` diagnostics rather than falling back to hardcoded constants.
- **No Hidden Engine Singletons for Config State:** Studios accept a caller-owned `engine::core::ConfigRegistry&` (while `CoreStudio` can also own the root registry for single-call startup), ensuring presets and programmatic overrides applied to one registry govern every attached studio consistently.
- **Dual-Tier Ergonomics (High-Level Verbs + Zero-Overhead Raw Escape Hatches):** Every studio provides concise, unit-safe 1-line operations (`spawnEntity().at(...).withVelocity(...)`, `playImpact(...)`, `setToneMapper(...)`, `addStudioLight(...)`) **without hiding** any underlying regular or frontier system. Every wrapped subsystem remains directly accessible by mutable and `const` reference (`core.scheduler()`, `audio.vocalSynth()`, `visuals.lightStudio()`, `visuals.substrateMaterials()`, etc.).
- **Pure C++20 Headless Compatibility + Opt-In Metal GPU Binding:** Every studio compiles and runs cleanly in pure C++20 headless mode (servers, CI, unit tests, deterministic replays). GPU-backed Metal subsystems (`ResourceStreamEngine`, `HardwareRtAcousticsEngine`) are cleanly fenced behind `#ifdef __OBJC__` and activated explicitly via `initializeStreaming(id<MTLDevice>)` and `initializeHardwareRtAcoustics(id<MTLDevice>, id<MTLCommandQueue>)`.

---

## 2. Default-ON vs Zero-Cost Opt-In Composition Architecture

OrraMetal separates engine capabilities into **Always-On Core Foundation**, **Default-ON Rendering/Visuals/Materials**, and **Zero-Cost Opt-In Domain Studios** (covering both settled regular subsystems and frontier subsystems). A headless simulation server or lighting look-dev tool never pays memory, thread, or GPU initialization cost for studios it does not instantiate.

### 2.1 Composition Decision Tree

```mermaid
flowchart TD
    Start["Application / Tool Entry Point"] --> Reg["Create or Share engine::core::ConfigRegistry"]
    Reg --> Core["Instantiate & Initialize CoreStudio (Always-On Foundation: ECS, EventBus, SystemScheduler, AllCoreTeam, RelocatableHeap, Arena, Presets)"]

    Core --> NeedsPreset{"Apply Curated Preset Stack?"}
    NeedsPreset -- "Yes" --> ApplyPreset["core.applyPresetStack({Performance, Genre, LookDev, Authoring})"]
    NeedsPreset -- "No" --> BaseDefaults["Use Mirrored Engine/Config/* Defaults + Env/Programmatic Overrides"]

    ApplyPreset --> ModeCheck{"Runtime Execution Profile?"}
    BaseDefaults --> ModeCheck

    ModeCheck -- "Interactive / Cinematic App (Default-ON Visuals)" --> Visuals["Instantiate VisualsAndMaterialsStudio (Default-ON: 25 Render/Lighting/Color/Camera/Materials/World Configs, ToneMapperKind, DisplayTarget, MotionVectorAdapter, Unbounded Materials)"]
    ModeCheck -- "Headless Server / Deterministic CI" --> SkipVisuals["Omit VisualsAndMaterialsStudio (0 Render/Color/Camera Memory & Config Cost)"]

    Visuals --> OptStream{"Need Predictive GPU Asset Streaming?"}
    OptStream -- "Yes (ObjC++ Metal)" --> InitStream["core.initializeStreaming(mtlDevice, feedbackLib)"]
    OptStream -- "No" --> OptAudio{"Need Spatial / Modal / Vocal / RT Audio?"}
    InitStream --> OptAudio
    SkipVisuals --> OptAudio

    OptAudio -- "Yes (Opt-In)" --> Audio["Instantiate AudioStudio (9 Regular + Frontier Audio Subsystems, Pre-Allocated 0-Alloc RT Scratch)"]
    OptAudio -- "No (Zero Cost)" --> OptPersist{"Need Frontier Persistence / Net / Graph Debug?"}

    Audio --> OptHwRt{"Need Metal Hardware RT Acoustics?"}
    OptHwRt -- "Yes (ObjC++ Metal)" --> InitHwRt["audio.initializeHardwareRtAcoustics(mtlDevice, mtlQueue)"]
    OptHwRt -- "No (CPU Modal + Vocal + FDN + Conv)" --> OptPersist
    InitHwRt --> OptPersist

    OptPersist -- "Save Journal / Delta Store / Replay / Encrypted Net / NodeGraph" --> UseCoreFrontier["Enable via CoreAndStreamingStudioConfig flags & initSaveJournal / initNetworkSession / attachGraphDebugger"]
    OptPersist -- "Not Needed" --> OptDomain["Optional Domain Extensions (Lane-2 Contract: PhysicsStudio, AiStudio, MotionStudio, CameraStudio, BiomechanicsStudio, or Unified OrraEngine Root)"]
    UseCoreFrontier --> OptDomain
```

### 2.2 Regular vs Frontier Subsystem Activation Contract

Each studio wraps **both** regular production subsystems and frontier research/AAA subsystems behind mirrored JSON feature toggles. Disabled frontier modules incur zero runtime tick cost and zero steady-state allocations:

| Studio Facade | Activation Tier | Regular Subsystems Wrapped | Frontier Subsystems Wrapped | Opt-In Toggle Mechanism |
| :--- | :--- | :--- | :--- | :--- |
| **`CoreStudio`** (`CoreAndStreamingStudio.hpp`) | **Foundation (Always-On)** | `ConfigRegistry`, `PresetLibrary`, `ecs::Registry`, `EventBus`, `SystemScheduler`, `AllCoreTeam`, `RelocatableHeap`, `Arena`, `ResourceStreamEngine` (`#ifdef __OBJC__`) | `AtomicSaveJournal`, `StreamingWorldDeltaStore`, `LongReplayRecorder`, `AuthenticatedTransport`, `DeltaSnapshotQuantizer`, `GraphDebugSession`, `GraphDebugStepper` | `core_and_streaming_studio_config.json` booleans (`enable_delta_store`, `enable_replay_recorder`, `enable_encrypted_transport`, `enable_graph_debugger`, etc.) + lazy `initSaveJournal()` / `initNetworkSession()` / `initializeStreaming()` |
| **`VisualsAndMaterialsStudio`** (`VisualsAndMaterialsStudio.hpp`) | **Default-ON (Interactive / LookDev)** | `HybridReflections`, `AaaShadingModels`, `GtaoAndTemporalVisuals`, `PostProcess`, `LightStudio`, `PhysicalSkyAtmosphere`, `SoftCachedShadows`, `RadianceCascades`, `RestirGi`, `SpectralCaustics`, `ColorManagement`, `SpectralEngineCpu`, `HdrDisplayAndGrading`, `PhysicalLens`, `OpticalFiltersAndFilm`, `CameraDirector`, `MaterialLibrary`, `SubstrateMaterialTable`, `WeatheringField`, `WorldPartitionGrid`, `ClusterLodDag`, `VolumetricTerrainSdfSystem`, `NubisCloudSystem` | `ThermomechanicalPhaseConfig`, exotic/microstructure/stratified materials, `AreaIesGoboLights`, and **12 opt-in OrraShader Waves 1–4D subsystems** (`OrraShaderIR`, `OrraMaterialComposer`, `OrraShaderExchange`, `OrraCanonicalShaderLibrary`, `OrraShaderChecker`, `OrraPixelDebugger`, `TransactionalShaderHotReloader`, `OrraPsoGovernance`, plus Waves 4A–4D optical transport, glints, neural BRDF/4DGS, and TBDR SER) | Default-ON for base visual client; all 12 OrraShader Wave 1–4D booleans default `false` (`0 B` allocated until enabled via config or lazy CPU/GPU `enable*()` methods; see [OrraShaderSystemAndOpticalTransport.md](../Shaders/OrraShaderSystemAndOpticalTransport.md#62-visualsandmaterialsstudio-zero-overhead-opt-in-wiring)) |
| **`AudioStudio`** (`AudioStudio.hpp`) | **Zero-Cost Opt-In** | `SpatialAudioEngine`, `AcousticPropagationEngine`, `HrtfAmbisonicsDecoder`, `DynamicHoaSoundfieldBus`, `AudioDspGraphInstance`, `ScrapeRollSynthesizer`, `AeroacousticWhooshSynth`, `RaindropSurfaceSynth`, `DynamicMixGraph`, `AdaptiveMusicDirector`, `AudioStreamPool` | `HardwareRtAcousticsEngine` (`#ifdef __OBJC__`), `PartitionedConvolutionEngine`, `VocalTractSynthesizer` | Omit `AudioStudio` completely for 0 cost; when present, toggle individually via `audio_studio_config.json` (`enable_convolution_reverb`, `enable_vocal_synth`, `enable_hrtf_ambisonics`, `enable_dynamic_mix`, `enable_procedural_foley`, `enable_music_director`) + explicit `initializeHardwareRtAcoustics()` |

### 2.3 API Extension Contract: Unified `OrraEngine` Root & Wave-2 Domain Studios

> **Shipped Implementation Note (API Lanes 1 + 2):** All eight studio headers now live in `OrraMetal/Engine/API/` — Lane 1 (`CoreAndStreamingStudio.hpp`, `AudioStudio.hpp`, `VisualsAndMaterialsStudio.hpp`) and Lane 2 (`CharacterMindComposer.hpp`, `PhysicsStudio.hpp`, `AiAndGameplayStudio.hpp`, `CharacterMotionAndBioStudio.hpp`, and the unified `OrraEngine.hpp` aggregate root) — backed by strict mirrored JSON configs in `OrraMetal/Engine/Config/API/`, registered in `ConfigBootstrap.hpp`, and verified in `OrraMetal/tests/EngineApiErgonomicsTest.mm` and `OrraMetal/tests/FullEngineStudioApiTest.mm`. Every studio adheres to the six non-negotiable architectural rules below:

Every new studio facade or unified `OrraEngine` root **MUST** adhere to six non-negotiable architectural rules:

1. **Strict Mirrored Config Schema:** Define `<Domain>StudioConfig` with `schemaVersion`, `fromConfig(obj, filePath)` ending in `r.finishStrict()`, and `loadDefaultConfig(registry)` loading `"API/<Domain>Studio"` from `Engine/Config/API/<domain>_studio_config.json`. Register it in `ConfigBootstrap.hpp` via `ORRA_REGISTER_CONFIG_SCHEMA_TRAITS`.
2. **Shared `ConfigRegistry&` Injection:** Implement `[[nodiscard]] StudioResult<engine::fx::Unit> initialize(engine::core::ConfigRegistry& registry)` (and optionally `initialize(CoreStudio& core)` delegating to `core.configs()`). Load all subordinate subsystem configs atomically via `engine::core::loadConfigBundle<...>(registry)`.
3. **Zero-Cost Opt-In Storage inside `OrraEngine` Root:** An aggregate `OrraEngine` root owns `CoreStudio` unconditionally, enables `VisualsAndMaterialsStudio` by default (`OrraEngineInitDesc::enableVisuals = true`), and stores opt-in studios (`AudioStudio`, `PhysicsStudio`, `AiStudio`, `MotionStudio`) in `std::unique_ptr<StudioT>` initialized **only** when the caller opts in via descriptor flags or explicit `enableAudio()` / `enablePhysics()` / `enableAi()` / `enableMotion()` calls.
4. **Unit-Safe Public Signatures Only:** Every spatial, temporal, kinematic, acoustic, photometric, or mechanical parameter on a studio boundary uses strong types from `Engine/Core/Units.hpp` (`Pos3Meters`, `Vel3Mps`, `Seconds`, `Meters`, `Kilograms`, `Newtons`, `Joules`, `GravityVector`, `Degrees`, `Decibels`, `Kelvin`, `Nits`). Internal meter-to-centimeter or signed-gravity conversions stay strictly inside the facade.
5. **Compile-Time Collision & Trap Prevention:** Any cross-subsystem mapping table (like `ToneMapperKind`, `MotionVectorAdapter`, or `UnifiedHtnRelationSet`) MUST encode its invariants as `constexpr` adapters backed by `static_assert` proofs.
6. **Direct Raw Escape Hatches & Zero Steady-State Allocations:** Pre-reserve pools and scratch buffers during `initialize()`, return `StudioResult<T>` on fallible operations, and expose `&` / `const&` accessors to every underlying regular and frontier subsystem.

### 2.4 Unified Class & Dependency Architecture

```mermaid
classDiagram
    class ConfigRegistry {
        +loadEngine~T~(modulePath) ConfigResult~const T*~
        +tryGet~T~() const T*
        +addOverrideSearchRoot(dir) void
        +setEngineOverrideJson(modulePath, json) void
        +reloadIfModified(key) ConfigResult~bool~
        +reloadAllModified() ConfigResult~size_t~
    }

    class ConfigBootstrap {
        <<header utility>>
        +loadConfig~T~(registry) ConfigResult~T~
        +loadConfigPtr~T~(registry) ConfigResult~const T*~
        +loadConfigOrThrow~T~(registry) T
        +getOrLoadConfigPtr~T~(registry) ConfigResult~const T*~
        +configModulePath~T~() string_view
        +setEngineOverrideJsonFor~T~(registry, json) void
        +loadConfigBundle~Ts...~(registry) ConfigResult~tuple~
    }

    class PresetLibrary {
        +apply(registry, presetId) ConfigResult~PresetManifest~
        +applyStack(registry, presetIds) ConfigResult~size_t~
        +resetToDefaults(registry) ConfigResult~size_t~
        +activePresetStack() vector~string~
    }

    class QuantityBase {
        <<CRTP sizeof==4>>
        +raw() Rep
        +strongOrder(rhs) strong_ordering
        +approxEqual(rhs, eps) bool
        +clamped(lo, hi) Derived
    }

    class Pos3Meters {
        +rawVec simd_float3
        +toCm() Pos3Cm
        +fromCm(cm) Pos3Meters
    }

    class GravityVector {
        +earthStandard() GravityVector
        +engineStandard() GravityVector
        +signedMps2() float
        +positiveMagnitudeMps2() float
        +vectorCmPerSec2() simd_float3
    }

    class HtnRelationRegistry {
        +kAllRanges array~11~
        +allRangesValidAndDisjoint() bool
        +ownerOf(relationId) string_view
        +fitsDefaultWorldState(id) bool
    }

    class CoreStudio {
        -ownedConfigRegistry_ unique_ptr~ConfigRegistry~
        -ecsRegistry_ ecs::Registry
        -eventBus_ unique_ptr~EventBus~
        -scheduler_ unique_ptr~SystemScheduler~
        -heap_ unique_ptr~RelocatableHeap~
        -frameArena_ unique_ptr~Arena~
        +initialize(registry) StudioResult~Unit~
        +applyPresetStack(ids) StudioResult~size_t~
        +spawnEntity() EntityComposer
        +advance(Seconds) AdvanceSummary
        +parallelFor(count, fn) void
        +tickStreaming(Pos3Meters, Vel3Mps) StudioResult~StreamTickReport~
    }

    class EntityComposer {
        +named(instanceId) EntityComposer&
        +at(Pos3Meters) EntityComposer&
        +withVelocity(Vel3Mps) EntityComposer&
        +withStreamingAnchor(uuid, Meters, Meters) EntityComposer&
        +with~Comp~(value) EntityComposer&
        +finish() ecs::Entity
    }

    class AudioStudio {
        -spatialEngine_ unique_ptr~SpatialAudioEngine~
        -mixGraph_ DynamicMixGraph
        -convReverb_ PartitionedConvolutionEngine
        -vocalSynth_ VocalTractSynthesizer
        +initialize(registry) StudioResult~Unit~
        +setListener(Pos3Meters, fwd, up, Vel3Mps) StudioResult~Unit~
        +playImpact(Pos3Meters, StockKind, Joules) StudioResult~VoiceHandle~
        +triggerExertionBreath(id, ex, fat, phase) uint32_t
        +setMixSnapshot(MixSnapshot) void
        +processRtBlock(outL, outR, frames) AudioRtBlockReport
    }

    class VisualsAndMaterialsStudio {
        -lightStudio_ LightStudio
        -spectralEngine_ SpectralEngineCpu
        -cameraDirector_ CameraDirector
        -materialLibrary_ MaterialLibrary
        -substrateTable_ SubstrateMaterialTable
        +initialize(registry) StudioResult~Unit~
        +setToneMapper(ToneMapperKind) void
        +setMasteringTarget(DisplayTarget, edr) void
        +buildPostCompositeUniforms(w, h) PostCompositeUniforms
        +buildHdrGradingUniforms(w, h, lut) HdrGradingUniforms
        +motionVectorAdapter(w, h) MotionVectorAdapter
        +addStudioLight(LightPreset, Pos3Meters, Pos3Meters) StudioLightHandle
        +registerCustomMaterial(CustomMaterialDesc) StudioResult~MaterialId~
    }

    ConfigBootstrap ..> ConfigRegistry : dispatches concepts
    PresetLibrary ..> ConfigRegistry : layers overrides
    CoreStudio o-- ConfigRegistry : owns or borrows
    CoreStudio ..> EntityComposer : spawns
    CoreStudio ..> PresetLibrary : orchestrates
    CoreStudio ..> Pos3Meters : unit-safe ECS & streaming
    AudioStudio ..> ConfigRegistry : borrows
    AudioStudio ..> QuantityBase : Joules, Newtons, Decibels, Seconds
    VisualsAndMaterialsStudio ..> ConfigRegistry : borrows
    VisualsAndMaterialsStudio ..> QuantityBase : Degrees, Millimeters, Nits
    CoreStudio ..> ConfigBootstrap : loads 12 configs
    AudioStudio ..> ConfigBootstrap : loads 10 configs
    VisualsAndMaterialsStudio ..> ConfigBootstrap : loads 25 configs
```

---

## 3. Strongly Typed Physical Units (`Engine/Core/Units.hpp`)

`OrraMetal/Engine/Core/Units.hpp` defines a zero-overhead, header-only C++20 physical unit library in `namespace engine::units` with user-defined literals in `namespace engine::units::literals`. Every scalar quantity occupies **exactly 4 bytes (`sizeof(float)`)**, satisfies `std::is_trivially_copyable_v`, evaluates in `constexpr` contexts, and **forbids implicit conversion** to or from `float` or any other unit type.

### 3.1 CRTP Core (`QuantityBase<Derived, Rep = float>`) & Compile-Time Proofs

Every scalar unit inherits from `QuantityBase<Derived, float>`:

- **Value Access:** `.raw()` and `.value()` return the underlying `Rep` (`float`) explicitly when crossing into Metal shader uniform structs or legacy SIMD math.
- **Same-Unit Algebra:** Unary `+`/`-`, binary `+`/`-`, compound `+=`/`-=`, scalar multiplication/division (`q * s`, `s * q`, `q / s`, `*=`, `/=`), and dimensionless ratio `Derived / Derived -> Rep`.
- **Safe Ordering & Tolerance:**
  - `operator==` and `operator<=>` delegate to IEEE-754 floating-point comparison (`std::partial_ordering`).
  - `strongOrder(Derived rhs) -> std::strong_ordering` and free helper `strongCompare(Q a, Q b)` map IEEE-754 bit patterns into a monotonic unsigned integer key via `detail::totalOrderKey`:
    ```cpp
    constexpr uint32_t totalOrderKey(float v) noexcept {
        const uint32_t bits = std::bit_cast<uint32_t>(v);
        const uint32_t signMask = static_cast<uint32_t>(-static_cast<int32_t>(bits >> 31u)) | 0x80000000u;
        return bits ^ signMask;
    }
    ```
    Negative floats flip all 32 bits (reversing magnitude order so `-inf < -1.0 < -0.0`); positive floats flip only bit 31 (so `+0.0 < +1.0 < +inf`). This guarantees a **strict total order** suitable for deterministic `std::sort`, spatial radix keys, and replay verification even when `-0.0f` or NaN encodings appear.
  - `approxEqual(rhs, eps = 1e-5f)`, `abs()`, `clamped(lo, hi)`, and free `lerp(a, b, t)`.
- **Explicit Double-Precision Intermediate Conversions:** All scaling conversions (`toMeters()`, `toCentimeters()`, `toRadians()`, `toMilliseconds()`, `weightOnEarth()`, etc.) promote `value_` to `double`, apply the exact SI constant (`kCmPerM = 100.0`, `kPiDouble / 180.0`, `kStandardGravityMps2 = 9.80665`), and cast back to `float` to avoid cumulative FP32 rounding drift.

#### Compile-Time Guarantees Verified Directly in `Units.hpp`

```cpp
// Exact ABI parity with raw float:
static_assert(sizeof(Meters) == sizeof(float));          // True for all 25 scalar types!
static_assert(std::is_trivially_copyable_v<Meters>);
static_assert(std::is_trivially_copyable_v<Pos3Meters>);
static_assert(std::is_trivially_copyable_v<Pos3Cm>);
static_assert(std::is_trivially_copyable_v<GravityVector>);

// Impossible to mix dimensions or raw floats implicitly:
static_assert(!std::is_convertible_v<Meters, Centimeters>);
static_assert(!std::is_convertible_v<Centimeters, Meters>);
static_assert(!std::is_convertible_v<Meters, float>);
static_assert(!std::is_convertible_v<float, Meters>);
static_assert(!std::is_convertible_v<Degrees, Radians>);
static_assert(!std::is_convertible_v<Seconds, Milliseconds>);
static_assert(!std::is_convertible_v<Pos3Meters, Pos3Cm>);
static_assert(!std::is_convertible_v<Pos3Cm, Pos3Meters>);
static_assert(!std::is_convertible_v<Decibels, LinearGain>);
```

### 3.2 Complete 25-Type Scalar Unit & Literal Reference

| Dimension | C++ Type (`engine::units::`) | UDL(s) (`literals::`) | `sizeof` | Conversions & Specialized Methods | Cross-Unit `==` / `<=>` |
| :--- | :--- | :--- | :---: | :--- | :--- |
| **Length** | `Meters` | `_m` | 4 B | `toMeters()`, `toCentimeters()`, `toMillimeters()`, `toKilometers()` | With `Centimeters`, `Millimeters`, `Kilometers` (via `double`) |
| **Length** | `Centimeters` | `_cm` | 4 B | `toMeters()`, `toCentimeters()`, `toMillimeters()`, `toKilometers()` | With `Meters`, `Millimeters`, `Kilometers` |
| **Length** | `Millimeters` | `_mm` | 4 B | `toMeters()`, `toCentimeters()`, `toMillimeters()`, `toKilometers()` | With `Meters`, `Centimeters`, `Kilometers` |
| **Length** | `Kilometers` | `_km` | 4 B | `toMeters()`, `toCentimeters()`, `toMillimeters()`, `toKilometers()` | With `Meters`, `Centimeters`, `Millimeters` |
| **Angle** | `Degrees` | `_deg` | 4 B | `toDegrees()`, `toRadians()`, `wrap180()` (`[-180, 180)`), `wrap360()` (`[0, 360)`) | With `Radians` (converts `Degrees` to `Radians`) |
| **Angle** | `Radians` | `_rad` | 4 B | `toRadians()`, `toDegrees()`, `wrapPi()` (`[-pi, pi)`), `wrapTwoPi()` (`[0, 2pi)`), `sin()`, `cos()`, `tan()` | With `Degrees`; constants `pi_rad`, `kPiRad`, `kTwoPiRad`, `kHalfPiRad` |
| **Time** | `Seconds` | `_s` | 4 B | `toSeconds()`, `toMilliseconds()`, `toMicroseconds()`, `toNanoseconds() -> uint64_t`, `toHz() -> Hertz` | With `Milliseconds`, `Microseconds` (via `double`) |
| **Time** | `Milliseconds` | `_ms` | 4 B | `toSeconds()`, `toMilliseconds()`, `toMicroseconds()`, `toNanoseconds() -> uint64_t` | With `Seconds`, `Microseconds` |
| **Time** | `Microseconds` | `_us` | 4 B | `toSeconds()`, `toMilliseconds()`, `toMicroseconds()`, `toNanoseconds() -> uint64_t` | With `Seconds`, `Milliseconds` |
| **Frequency** | `Hertz` | `_Hz` | 4 B | `dt() -> Seconds`, `toSeconds() -> Seconds`, `period() -> Seconds`, `periodMs() -> Milliseconds` (0-safe for `<= 0 Hz`) | Same-unit only |
| **Mass** | `Kilograms` | `_kg` | 4 B | `weightOnEarth() -> Newtons` (`value * kStandardGravityMps2`) | Same-unit only |
| **Force** | `Newtons` | `_N` | 4 B | Dimensional ops with `Meters` (`* -> Joules`, `torqueAt -> NewtonMeters`) | Same-unit only |
| **Torque** | `NewtonMeters` | `_Nm` | 4 B | Produced explicitly by `torqueAt(Newtons, Meters)` | Same-unit only |
| **Energy / Work** | `Joules` | `_J` | 4 B | Produced by `Newtons * Meters` or `Meters * Newtons` | Same-unit only |
| **Speed** | `MetersPerSecond` | `_mps` | 4 B | `toMetersPerSecond()`, `toCentimetersPerSecond()` | With `CentimetersPerSecond` (via `double`) |
| **Speed** | `CentimetersPerSecond` | `_cmps` | 4 B | `toMetersPerSecond()`, `toCentimetersPerSecond()` | With `MetersPerSecond` |
| **Pressure / Stress** | `Pascals` | `_Pa` | 4 B | `kilopascals() -> float`, `megapascals() -> float` | Same-unit only |
| **Temperature** | `Kelvin` | `_K` | 4 B | `celsius() -> float` (`v - 273.15f`), `static fromCelsius(float)` (`c + 273.15f`) | Same-unit only |
| **Illuminance** | `Lux` | `_lx` | 4 B | Direct photometric scalar (`lm / m^2`) | Same-unit only |
| **Luminous Intensity** | `Candelas` | `_cd` | 4 B | Direct photometric scalar (`lm / sr`) | Same-unit only |
| **Luminous Flux** | `Lumens` | `_lm` | 4 B | Direct photometric scalar | Same-unit only |
| **Luminance** | `Nits` | `_nit`, `_nits` | 4 B | Direct display/emitter luminance (`cd / m^2`); both singular `_nit` and plural `_nits` UDLs | Same-unit only |
| **Exposure** | `Ev100` | `_EV` | 4 B | `exposureScale() -> float` (`exp2(v)`), `maxLuminanceNits() -> float` (`1.2f * exp2(v)`) | Same-unit only |
| **Audio Level** | `Decibels` | `_dB` | 4 B | `toLinearGain() -> LinearGain` (`10^(dB / 20)`) | Same-unit only |
| **Audio Gain** | `LinearGain` | `_gain` | 4 B | `toDecibels(float floorDb = -144.0f) -> Decibels` (`max(floorDb, 20 * log10(v))`; returns `floorDb` when `<= 0`) | Same-unit only |

> **Important Note on Negative Time to Nanoseconds:** `Seconds::toNanoseconds()`, `Milliseconds::toNanoseconds()`, and `Microseconds::toNanoseconds()` clamp `value_ <= 0.0f` to `0ull` and round positive values to the nearest integer nanosecond (`+ 0.5`), preventing unsigned wraparound when bridging to `engine::events::SimTimeNs`.

### 3.3 Dimensional Mechanics Algebra & Work-vs-Torque Separation

`Units.hpp` encodes exact SI dimensional operators while deliberately separating **work/energy (`Joules`)** from **torque (`NewtonMeters`)** even though both have SI base units $\text{N}\cdot\text{m}$:

```cpp
using namespace engine::units;
using namespace engine::units::literals;

constexpr MetersPerSecond speed = 15.0_m / 3.0_s;         // 5.0_mps
constexpr Meters          dist  = speed * 2.0_s;          // 10.0_m  (also 2.0_s * speed)
constexpr CentimetersPerSecond cmSpeed = 250.0_cm / 0.5_s;// 500.0_cmps
constexpr Centimeters     cmDist = cmSpeed * 0.2_s;       // 100.0_cm

constexpr Joules          work   = 40.0_N * 2.5_m;        // 100.0_J (also 2.5_m * 40.0_N)
constexpr NewtonMeters    torque = torqueAt(40.0_N, 0.5_m);// 20.0_Nm (explicit cross-product intent!)
```

Requiring `torqueAt(Newtons, Meters)` prevents passing a linear kinetic energy (`Joules`) into a joint-motor torque limit (`NewtonMeters`) or vice versa.

### 3.4 3D Spatial/Velocity Bridges (`Pos3Meters` / `Pos3Cm`, `Vel3Mps` / `Vel3Cmps`)

OrraMetal's gameplay, AI, and Studio API layers operate in **SI meters (`Pos3Meters`, `Vel3Mps`)**, whereas several low-level rendering, streaming, and spatial-audio subsystems operate in **centimeters (`Pos3Cm`, `Vel3Cmps`)** for FP32 sub-millimeter precision near origin. Both vector wrappers hold a single `simd_float3 rawVec` (16 bytes, trivially copyable) and are **mutually non-convertible** without explicit `.toCm()` / `.toMeters()` / `.toCmPerSec()` / `.toMps()` calls:

```cpp
Pos3Meters worldPos(12.5_m, -4.0_m, 1.75_m);
Pos3Cm     shaderPos = worldPos.toCm();                 // {1250.0f, -400.0f, 175.0f}
Meters     sepM      = distance(worldPos, Pos3Meters::origin());
Centimeters sepCm    = distance(shaderPos, Pos3Cm::origin());

Vel3Mps    vel(3.2_mps, 0.0_mps, -1.5_mps);
Vel3Cmps   streamVel = vel.toCmPerSec();                // {320.0f, 0.0f, -150.0f}
MetersPerSecond spd  = vel.speed();
```

### 3.5 Eliminating Signed-vs-Magnitude Gravity Bugs (`GravityVector`)

A notoriously persistent bug in multi-solver physics engines occurs when one subsystem expects gravity as a **signed Z acceleration** (`-9.81 m/s^2` or `-981.0 cm/s^2`) while another expects a **positive scalar magnitude** (`+9.81 m/s^2`) and negates it internally — producing upward anti-gravity or double-negated trajectories.

`GravityVector` stores `double magnitudeMps2_` (always $\ge 0$) and `simd_float3 downDir_` (default `{0, 0, -1}` in OrraMetal's right-handed Z-up coordinate system) separately and exposes unambiguous accessors:

| Factory / Accessor | Return Value (Earth Standard) | Use Case |
| :--- | :--- | :--- |
| `GravityVector::earthStandard()` | `magnitude = 9.80665`, `downDir = {0, 0, -1}` | ISO/NIST standard physical calibration (`kStandardGravityMps2`) |
| `GravityVector::engineStandard()` | `magnitude = 9.81`, `downDir = {0, 0, -1}` | Canonical game-physics baseline (`kEngineGravityMps2`) |
| `GravityVector::zero()` | `magnitude = 0.0`, `downDir = {0, 0, -1}` | Zero-G / orbital simulation |
| `GravityVector::fromMagnitudeMps2(g)` | `magnitude = abs(g)`, `downDir = {0, 0, -1}` | Importing positive scalar gravity configs |
| `GravityVector::fromSignedZAccelMps2(gz)` | `magnitude = abs(gz)`, `downDir.z = (gz <= 0 ? -1 : +1)` | Importing signed Z-axis gravity configs (even inverted gravity!) |
| `.signedMps2()` / `.signedMps2Double()` | `-9.80665f` / `-9.80665` | Signed scalar Z-acceleration consumers (rigid/TGS solvers) |
| `.signedCmPerSec2()` / `.signedCmPerSec2Double()` | `-980.665f` / `-980.665` | Centimeter-space signed Z solvers |
| `.positiveMagnitudeMps2()` | `+9.80665f` | Unsigned magnitude consumers (jump arcs, ballistic predictors) |
| `.positiveMagnitudeCmPerSec2()` | `+980.665f` | Centimeter-space magnitude consumers |
| `.vectorMps2()` / `.vectorCmPerSec2()` | `{0, 0, -9.80665f}` / `{0, 0, -980.665f}` | Arbitrary 3D gravity fields (curved worlds, tilted ships) |

---

## 4. Universal Config Bootstrap, 4-Layer Overrides & Transactional Preset Stacking

Every tunable parameter in OrraMetal is externalized into a strict, mirrored JSON file under `OrraMetal/Engine/Config/<Subdir>/<snake_case>_config.json` (**292 mirrored Engine config files on disk** across all regular and frontier domains, with **205 schemas** forward-declared and traits-registered in `ConfigBootstrap.hpp` and the remaining schemas exposing `T::loadDefaultConfig(reg)` directly).

### 4.1 The 4-Layer Deep JSON Merge & Atomic Hot-Reload Pipeline

When `ConfigRegistry::loadEngine<T>(modulePath)` (invoked via `loadConfig<T>`) loads a config, it resolves the relative path `<Subdir>/<snake_case>_config.json` through a strict **4-layer recursive object merge** (higher layers overwrite leaf keys while preserving sibling keys inside nested JSON objects; arrays and scalars replace cleanly):

| Precedence | Layer Name | Source | Resolution Rules | Typical Owner |
| :---: | :--- | :--- | :--- | :--- |
| **Layer 4** *(Lowest)* | **Base Mirrored Defaults** | `Engine/Config/<rel>` (or application-provided base config root) + optional `applicationOverrides` root passed to `ConfigRegistry` constructor | Must exist on disk unless overridden; defines the canonical complete schema | Engine subsystem authors |
| **Layer 3** | **Environment Override Roots** | `ORRA_CONFIG_OVERRIDES` environment variable (`:`-separated directory list, applied left-to-right so later dirs win) | Within each dir checks in order: `<dir>/<rel>`, `<dir>/<Domain>/<rel>`, `<dir>/<Domain>/Config/<rel>` | CI harnesses, QA builds, local dev tuning |
| **Layer 2** | **Registered Override Search Roots** | `ConfigRegistry::addOverrideSearchRoot(dir)` (applied in registration order; later-added wins) | Same 3 candidate relative paths per dir; **used by directory-backed `PresetLibrary` presets** | `PresetLibrary` (`Engine/Presets/<Category>/<Name>`) & game modes |
| **Layer 1** *(Highest)* | **Programmatic JSON Patch** | `setEngineOverrideJsonFor<T>(reg, jsonPatch)` / `setEngineOverrideJson` / `setGameOverrideJson` | In-memory UTF-8 JSON object deep-merged last; **also used by `.preset_catalog.json` presets** | Runtime settings menus, unit tests, studio scripts |

```mermaid
sequenceDiagram
    autonumber
    participant Caller as "Application / Studio"
    participant Boot as "ConfigBootstrap (loadConfig / Bundle)"
    participant Preset as "PresetLibrary::applyStack"
    participant Reg as "ConfigRegistry"
    participant Parser as "RFC 8259 Parser & ConfigReader"
    participant Slot as "128B AlignedBox Atomic Slot"

    Caller->>Preset: "applyStack(reg, {Perf, LookDev, Authoring})"
    Preset->>Reg: "addOverrideSearchRoot(dirPreset) (Layer 2)"
    Preset->>Reg: "setEngineOverrideJson(mod, catalogPatch) (Layer 1)"
    Preset->>Reg: "reloadAllModified() + auditSchemaOnApply"
    Note over Preset,Reg: "If ANY schema fails validation and rollbackOnReloadError==true, restore previous roots & patches atomically!"

    Caller->>Boot: "loadConfig<T>(reg) or loadConfigBundle<Ts...>(reg)"
    Boot->>Boot: "C++20 Concept Dispatch (HasLoadDefaultConfigValue / Ptr / Traits)"
    Boot->>Reg: "loadEngine<T>(ConfigSchemaTraits<T>::kModulePath)"
    Reg->>Reg: "Merge Layer 4 (Base) -> Layer 3 (Env) -> Layer 2 (SearchRoots) -> Layer 1 (Programmatic)"
    Reg->>Parser: "Parse merged UTF-8 JSON -> T::fromConfig(obj, path)"
    Parser->>Parser: "Validate schema_version, decimalEndpoint(float) bounds, finishStrict() unknown keys"
    alt "Validation Fails (ConfigError with file:line:col)"
        Parser-->>Reg: "ConfigError(code, path, key, line, col)"
        Reg-->>Boot: "ConfigResult::failure (prior Slot untouched!)"
        Boot-->>Caller: "Fail Loudly (StudioError wrapping ConfigError)"
    else "100% Valid"
        Parser-->>Reg: "Validated POD T"
        Reg->>Slot: "Allocate alignas(128) AlignedBox<T>, currentPtr.exchange(rawNew, acq_rel)"
        Note over Slot: "Old AlignedBox pushed to retiredBoxes_ (pointers from prior loadConfigPtr remain valid!)"
        Reg-->>Boot: "ConfigResult<const T*> (or value copy)"
        Boot-->>Caller: "Ready immutable config"
    end

    Note over Caller,Slot: "Live Hot-Reload Tick: reloadIfModified(key) checks FileStamp(mtimeSec, mtimeNsec, size, inode) + overlayStamps + overrideRevision_"
```

### 4.2 Why `ConfigBootstrap.hpp` Exists: Header Hygiene + C++20 Concept Dispatch

Prior to `ConfigBootstrap.hpp`, callers faced two painful inconsistencies:
- Newer/frontier config structs defined `static ConfigResult<const T*> T::loadDefaultConfig(ConfigRegistry&)` (or value-returning `ConfigResult<T>`), whereas earlier configs only implemented `fromConfig(obj, filePath)` and required callers to remember exact string paths like `"Physics/Collision/QBVH4"` or `"Core/StaticTileBlob"`.
- Registering all 167 configs in a central header by `#include`-ing 167 subsystem headers would destroy incremental compile times.

`ConfigBootstrap.hpp` solves both cleanly:
1. It **forward-declares all 167 config structs** in their exact namespaces and specializes `ConfigSchemaTraits<T>` via `ORRA_REGISTER_CONFIG_SCHEMA_TRAITS(ConfigType, ModulePathLiteral)`. Callers only `#include` the specific subsystem headers they actually use!
2. It defines four C++20 concepts to route every config struct automatically through one universal entry point:

```cpp
template <class T>
concept HasLoadDefaultConfigPtr = requires(ConfigRegistry& reg) {
    { T::loadDefaultConfig(reg) } -> std::same_as<ConfigResult<const T*>>;
};

template <class T>
concept HasLoadDefaultConfigValue = requires(ConfigRegistry& reg) {
    { T::loadDefaultConfig(reg) } -> std::same_as<ConfigResult<T>>;
};

template <class T>
concept HasRegisteredConfigTraits =
    ConfigSchemaTraits<T>::kRegistered && !ConfigSchemaTraits<T>::kModulePath.empty();

template <class T>
concept BootstrappableConfig =
    ConfigSchema<T> &&
    (HasLoadDefaultConfigPtr<T> || HasLoadDefaultConfigValue<T> || HasRegisteredConfigTraits<T>);
```

#### Universal `engine::core` Bootstrap API Reference

| Function | Signature / Return Type | Behavior & Performance Characteristics |
| :--- | :--- | :--- |
| **`loadConfig<T>`** | `ConfigResult<T> loadConfig<T>(ConfigRegistry&)` | Universal 1-liner for **both** legacy (traits-only) and modern/frontier (`T::loadDefaultConfig`) schemas. Returns value copy on success; fails loudly with `ConfigError` (never returns default-constructed junk on parse/schema failure). |
| **`loadConfigPtr<T>`** | `ConfigResult<const T*> loadConfigPtr<T>(ConfigRegistry&)` | Zero-copy loader returning an immutable `const T*` pointing to `alignas(128)` `AlignedBox<T>` inside `ConfigRegistry`. Pointer stays memory-safe across hot-reloads (`retiredBoxes_` retention). |
| **`loadConfigOrThrow<T>`** | `T loadConfigOrThrow<T>(ConfigRegistry&)` | Startup-boundary unwrap helper; calls `requireConfigOrThrow(loadConfig<T>(reg))` throwing `ConfigException` with full `file:line:col` diagnostics. |
| **`getOrLoadConfigPtr<T>`** | `ConfigResult<const T*> getOrLoadConfigPtr<T>(ConfigRegistry&)` | **O(1) lock-free fast path:** checks `registry.tryGet<T>()` (single acquire atomic load) and only hits disk/parser lazily on first access. |
| **`configModulePath<T>`** | `constexpr std::string_view configModulePath<T>() noexcept` | Compile-time query of the mirrored module path (e.g., `configModulePath<SpatialRingConfig>() == "Core/StaticTileBlob"`). Requires `HasRegisteredConfigTraits<T>`. |
| **`setEngineOverrideJsonFor<T>`** | `void setEngineOverrideJsonFor<T>(ConfigRegistry&, std::string jsonPatch)` | Type-safe Layer-1 programmatic partial JSON override. **Eliminates string-path typos at compile time.** Increments `overrideRevision_` so subsequent loads or `reloadAllModified()` pick up the patch immediately. |
| **`loadConfigBundle<Ts...>`** | `ConfigResult<std::tuple<Ts...>> loadConfigBundle<Ts...>(ConfigRegistry&)` | Atomic multi-config loader: sequentially loads `Ts...` into a tuple, short-circuiting immediately on the first `ConfigError` so callers can unpack cleanly with `std::tie(...) = std::move(bundle).value()`. |

### 4.3 Strict Validation Guarantees & Decimal Boundary Exactness

OrraMetal's `Config.hpp` parser enforces strict RFC 8259 JSON compliance and mathematical exactness:
- **Zero Unknown Keys (`ConfigReader::finishStrict()`):** Every key in the merged JSON object must be consumed by `require*` / `optional*`. A misspelled override key like `"default_tonemaper": "aces2"` fails immediately with `ConfigErrorCode::UnknownKey` rather than being silently ignored!
- **IEEE-754 Binary32 Decimal Endpoint Exactness (`decimalEndpoint(float)`):** Writing `"roughness_min": 0.1` in JSON parses into IEEE-754 `double` `0.10000000000000000555...`, whereas a C++ `float` lower bound `0.1f` widens to `0.10000000149011611938...` — which is *larger* than `double(0.1)`! Without endpoint quantization, valid decimal values like `0.1` would spuriously fail `val >= 0.1f`. `ConfigReader::requireFloat` quantizes bounds via `decimalEndpoint(float)` so authored decimal boundaries never reject their own exact values.
- **Hot-Reload Atomicity & Pointer Stability:** `reloadIfModified(key)` and `reloadAllModified()` check the base file's `FileStamp` (`mtimeSec`, `mtimeNsec`, `sizeBytes`, `inode`), all active overlay file stamps, and the registry's monotonic `overrideRevision_`. If anything changed, the new merged JSON is fully parsed and validated into a fresh `alignas(128)` `AlignedBox<T>`. Only after 100% validation succeeds does `slot.currentPtr.exchange(rawNew, std::memory_order_acq_rel)` publish the new snapshot while retiring the old pointer into `retiredBoxes_` (guaranteeing live readers holding `const T*` never observe torn fields or dangling memory). If validation fails, the prior snapshot remains completely untouched and the error is returned cleanly.

### 4.4 Curated `PresetLibrary` 5-Layer Stacking (`Engine/Core/PresetLibrary.hpp`)

`PresetLibrary` sits cleanly atop `ConfigRegistry` Layers 2 and 1, indexing **3,643 curated presets** across both **directory-backed presets** (`Engine/Presets/<Category>/<Name>/...`) and **compact catalog bundles** (`.preset_catalog.json` under `Engine/Presets/Catalogs/` and `Engine/Presets/Subsystems/`).

Recommended 5-layer stack order (later entries in `applyStack` override earlier ones):

| Stack Order | Preset Category | Example Preset IDs | Primary Purpose |
| :---: | :--- | :--- | :--- |
| **1 (Base)** | **Hardware / Performance Tier** | `Performance/M5Max_4K60_Ultra`, `Performance/M4Pro_1440p60_Balanced`, `Performance/ThermalQuiet_1080p60` | Resolution, ray counts, GI cascade budgets, worker counts, streaming budgets |
| **2** | **Genre / Gameplay Mechanics** | `Genre/PrecisionAction_60Hz`, `Genre/LargeOpenWorld_Streaming` | Solver substeps, tick rates, streaming lookahead, combat frame timing |
| **3** | **LookDev / Art Direction** | `LookDev/GoldenHour_Cinema_Vision3`, `LookDev/Noir_HighContrast_AgX` | Sky ephemeris, film stock, tone mapper, HDR mastering, bloom/grading |
| **4** | **Authoring / Studio Workflow** | `Authoring/Deterministic_CI_And_Replay`, `Authoring/ShaderDebug_Wireframe` | Deterministic RNG seeds, lockstep physics, verbose traces, replay capture |
| **5 (Top)** | **Subsystem Micro-Override** | `Subsystems/Audio_LowLatency_128`, `Subsystems/Materials_Unbounded_4K` | Surgical single-subsystem overrides from catalog packs |

When `PresetLibraryConfig::auditSchemaOnApply` and `rollbackOnReloadError` are enabled (shipped default), `PresetLibrary::applyStack(registry, ids)` is **transactional**: if preset #3 introduces an invalid key or out-of-range float, `PresetLibrary` rolls back all Layer-2 search roots and Layer-1 catalog patches to the exact pre-call state and returns the offending `ConfigError`.

### 4.5 Domain Coverage of All 167 Traits-Registered Schemas (`ConfigBootstrap.hpp`)

| Domain Group | Registered Count | Representative Config Schemas & Mirrored Module Paths |
| :--- | :---: | :--- |
| **AI & Senses** | 23 | `PerceptionConfig` (`"AI/Perception"`), `SquadDirectorConfig`, `UtilityAdaptiveAiConfig`, `SocialMemoryConfig`, `htn::WorldStateConfig`, `senses::SensoryCortexConfig` + 6 sense configs |
| **Animation (Reg + Frontier)** | 7 | `AnimationRuntimeConfig`, `AnimGraphCompilerConfig`, `CrowdAnimBatcherConfig`, `LearnedMotionMatchingConfig`, `LocomotionWarpingConfig`, `ProceduralAnimationModifiersConfig`, `SyncedInteractionWarpConfig` |
| **API Studios** | 7 | `OrraEngineConfig` (`"API/OrraEngine"`), `CoreAndStreamingStudioConfig` (`"API/CoreAndStreamingStudio"`), `AudioStudioConfig` (`"API/AudioStudio"`), `VisualsAndMaterialsStudioConfig` (`"API/VisualsAndMaterialsStudio"`), `PhysicsStudioConfig` (`"API/PhysicsStudio"`), `CharacterMotionAndBioStudioConfig` (`"API/CharacterMotionAndBioStudio"`), `AiAndGameplayStudioConfig` (`"API/AiAndGameplayStudio"`) |
| **Audio (Reg + Frontier)** | 9 | `SpatialAudioEngineConfig`, `AcousticPropagationConfig`, `HrtfAmbisonicsConfig`, `AudioDspGraphConfig`, `ProceduralFoleyConfig`, `DynamicMixAndMusicConfig`, `AudioStreamDecoderConfig`, `HardwareRtAcousticsConfig`, `PartitionedConvolutionAndVocalSynthConfig` |
| **Camera, Cinematics & Color** | 7 | `CameraDirectorConfig`, `PhysicalLensConfig`, `OpticalFiltersAndFilmConfig`, `SequencerConfig`, `ColorManagementConfig`, `SpectralEngineConfig`, `HdrDisplayAndGradingConfig` |
| **Combat & Cooker** | 7 | `ActionTimelineConfig`, `CombatInspectorConfig`, `DamageModelConfig`, `PartBreakSystemConfig`, `PostureAndClashConfig`, `AssetCookerConfig`, `AssetValidatorConfig` |
| **Core, ECS, Events, Jobs & Tick** | 10 | `AllCoreRuntimeConfig`, `EngineConfig`, `MemoryConfig`, `PresetLibraryConfig`, `SceneConfig`, `SpatialRingConfig` (`"Core/StaticTileBlob"`), `EntityConfig`, `EventBusConfig`, `JobsConfig`, `SystemSchedulerConfig` |
| **Gameplay, Geometry, Graph & Input** | 10 | `AbilitySystemConfig`, `GameplayFrameworkConfig`, `DeterministicNetSyncConfig`, `ColliderFitterConfig`, `MeshProcessorConfig`, `BlendConfig`, `SpringConfig`, `NodeGraphDebuggerAndGpuBackendConfig`, `InputActionSystemConfig`, `AdaptiveHapticsAndSubframeInputConfig` |
| **Materials (Reg + Frontier)** | 7 | `MaterialTraitsConfig`, `SubstrateMaterialConfig`, `WeatheringFieldConfig`, `InverseBrdfFitterConfig`, `ProceduralMicrostructureConfig`, `StratifiedInteriorConfig`, `ThermomechanicalPhaseConfig` |
| **Navigation, Network & Persistence** | 9 | `DynamicNavMeshConfig`, `MovingPlatformAndFlowFieldConfig`, `MultiRadiusHpaNavConfig`, `VolumetricNavOctreeConfig`, `EncryptedDeltaReplicationConfig`, `SaveReplaySystemConfig`, `AtomicSaveJournalConfig`, `LongReplayDesyncBisectorConfig`, `StreamingWorldDeltaStoreConfig` |
| **Physics (Reg + Frontier)** | 24 | `GjkEpaConfig`, `Qbvh4Config`, `DeformationFieldConfig`, `NestedDeformationClipmapConfig`, `SurfaceDentGougeConfig`, `FluidGasComputeConfig`, `ApicFlipLiquidConfig`, `OceanSpectrumCouplerConfig`, `SparseFluidVdbConfig`, `AeroVortexFieldConfig`, `MpmContinuumConfig`, `XpbdSoftBodyClothConfig`, `TerrainIkConfig`, `ArticulatedRagdollConfig`, `AnatomicalRagdollConstraintsConfig`, `EuphoriaBalanceControllerConfig`, `PoseMatchedGetUpAndCrowdConfig`, `JointsConfig`, `ParallelSolverConfig`, `FeatherstoneArticulationConfig`, `MeshSdfBuoyancyColliderConfig`, `TgsSoftCcdSolverConfig`, `CondensationConfig`, `LiquidPropertiesConfig` |
| **Remote & Rendering** | 19 | `ServerConfig`, `RenderGraphConfig`, `AreaIesGoboLightsConfig`, `LightStudioConfig`, `PhysicalSkyAtmosphereConfig`, `RadianceCascadesConfig`, `RestirGiConfig`, `SoftCachedShadowsConfig`, `SpectralCausticsConfig`, `NeuralRadianceCacheConfig`, `NeuralTextureCompressionConfig`, `ClusteredPbrConfig`, `PostProcessConfig`, `CheckerboardTaaConfig`, `GpuVisibilityConfig`, `AaaShadingModelsConfig`, `GtaoAndTemporalVisualsConfig`, `HybridReflectionsConfig`, `GlintPolarizedVrsConfig` |
| **Rigging (Reg + Frontier)** | 10 | `ControlRigConfig`, `FullBodyIKConfig`, `RbfCorrectivesConfig`, `RetargeterConfig`, `AnatomicalSkeletonRigConfig`, `AutoRigBuilderConfig`, `FacialRigSystemConfig`, `GpuSkinningAndMicroDeformConfig`, `NeuralTissueDeformerConfig`, `PoweredAnimationRigConfig` |
| **Streaming, Telemetry, Tools, UI, VFX & World** | 22 | `ResourceStreamEngineConfig`, `ShaderStreamerConfig`, `TextureStreamPoolConfig`, `ConsoleConfig`, `DebugDrawConfig`, `ProfilerConfig`, `CharacterWorkbenchConfig`, `AnatomicalWireframeStudioConfig`, `AnimationModelingGraphConfig`, `UiEngineConfig`, `VectorSdfAndBidiUiConfig`, `GpuVfxConfig`, `CoupledOitGpuVfxConfig`, `ClusterLodDagConfig`, `WorldPartitionConfig`, `NubisCloudConfig`, `DestructionSystemConfig`, `VoxelIrradianceConfig`, `ProceduralPlacementConfig`, `TerrainClipmapConfig`, `TerrainSvtAndErosionConfig`, `VolumetricTerrainSdfConfig` |
| **Total Registered in `ConfigBootstrap.hpp`** | **205** *(167 baseline + 38 Wave-2/Frontier)* | *(Note: `OrraMetal/Engine/Config/` holds **292 mirrored `*_config.json` files** total spanning OrraShader Waves 1–4, Physics FrontierNext Waves A–C, AI Character/Choreography/Frontier, and World/Studio domains; schemas beyond the 205 traits entries expose `T::loadDefaultConfig(reg)` directly and also satisfy `BootstrappableConfig<T>`!)* |

---

## 5. Collision-Free HTN Relation Registry (`Engine/AI/HtnRelationRegistry.hpp`)

OrraMetal's Hierarchical Task Network (`engine::ai::htn::WorldStateBase<MaxFacts, MaxRelations, MaxAtoms>`) represents world facts as compact integer tuples `(relationId, arity, arg0..argN)`. When six independent AI subsystems (`Perception`, `SquadDirector`, `UtilityAdaptiveAI`, `EnvironmentalAffordances`, `SocialMemory`, and `SensoryCortex`) write facts into one shared `WorldState`, raw integer relation IDs are a silent correctness hazard.

### 5.1 Post-Mortem of the Historical Multi-Subsystem Collision Bug

Before `HtnRelationRegistry.hpp` existed, each AI header picked convenient round defaults in isolation:
- `SquadHtnRelations` defaulted to **`20, 21, 22`** (`hasRole`, `hasAttackToken`, `squadState`).
- `senses::CortexHtnRelations` **also** defaulted to **`20, 21, 22, 23, 24`** (`perceivesSource`, `fusedHypothesis`, `attentionBearing`, `sensoryOverload`, `avoidsChemical`). Calling `syncCortexToWorldState` retracted every fact with relation `20..22` — silently erasing squad attack tokens and tactical roles every tick!
- `UtilityHtnRelations` defaulted to **`30`** (`activeGoal`).
- `SocialHtnRelations` **also** defaulted to **`30, 31, 32, 33`** (`moraleState`, `knownRumor`, `rumorResponse`, `simLodTier`). Updating morale retracted `activeGoal` and injected morale enums where the HTN planner expected utility goal IDs!

### 5.2 Canonical Non-Overlapping Relation-ID Map (`[0 .. 1023]`)

`HtnRelationRegistry` partitions the 1,024-ID space into **11 compile-time-verified disjoint `HtnRelationRange` bands** (`kAllRanges`):

```text
HTN WorldState Relation-ID Space [0 .. 1023]
=======================================================================================
[  0 ..   9]  kCoreReserved     ( 10 IDs) : Engine HTN core invariants & planner control
[ 10 ..  19]  kPerception       ( 10 IDs) : 10=seesTarget, 11=heardStimulus,
                                            12=lastKnownPos, 13=alertState
[ 20 ..  29]  kSquad            ( 10 IDs) : 20=hasRole, 21=hasAttackToken, 22=squadState
[ 30 ..  39]  kUtility          ( 10 IDs) : 30=activeGoal
[ 40 ..  49]  kAffordances      ( 10 IDs) : 40=bestAffordance, 41=affordanceAction,
                                            42=hazardWarning, 43=worldAffordanceAt
[ 50 ..  59]  kSocial           ( 10 IDs) : 50=moraleState, 51=knownRumor,
                                            52=rumorResponse, 53=simLodTier
                                            (59 = Compact-64 tail borrow for avoidsChemical)
[ 60 ..  69]  kSensoryCortex    ( 10 IDs) : 60=perceivesSource, 61=fusedHypothesis,
                                            62=attentionBearing, 63=sensoryOverload,
                                            64=avoidsChemical  <-- exceeds default 64!
----------------------------------- Default htn::WorldState Limit (64) ----------------
[ 70 ..  89]  kCharacter        ( 20 IDs) : Character locomotion / posture / state facts
[ 90 .. 109]  kChoreography     ( 20 IDs) : Paired / group animation choreography facts
[110 .. 255]  kEngineExtension  (146 IDs) : Reserved for future Wave-2+ engine AI systems
[256 .. 511]  kGameCustom (lo)  (256 IDs) : Fits UnifiedHtnWorldState (max 512 relations)
----------------------------------- UnifiedHtnWorldState Limit (512) ------------------
[512 ..1023]  kGameCustom (hi)  (512 IDs) : Available to custom WorldStateBase<...,1024,...>
=======================================================================================
```

### 5.3 `UnifiedHtnWorldState` (512 Relations) vs Compact-64 Layout

Because `SensoryCortex`'s 5th relation (`avoidsChemical = 64`) sits at index 64 (one past the legacy 64-relation default `htn::WorldState`), `HtnRelationRegistry.hpp` provides two verified configurations:

1. **Recommended Production Path — `UnifiedHtnWorldState` + `makeUnifiedHtnRelationSet()`:**
   - `using UnifiedHtnWorldState = htn::WorldStateBase<2048u, 512u, 2048u>;` (`kUnifiedWorldStateMaxRelations = 512u`).
   - All 21 engine relations live strictly inside their owning bands (`10..13`, `20..22`, `30`, `40..43`, `50..53`, `60..64`), leaving `256` custom game slots (`[256..511]`) ready out of the box.
2. **Legacy 64-Relation Compatibility Path — `htn::WorldState` + `makeCompact64HtnRelationSet()`:**
   - Reuses `makeCompact64CortexHtnRelations()`, which maps `perceivesSource..sensoryOverload` to `60..63` and relocates `avoidsChemical` to `HtnRelationRegistry::kSocial.at(9u)` (**slot `59`**, an unused tail slot of `kSocial` strictly `< 64`).
   - Still **100% pairwise disjoint** from all other 20 engine relations (proven by `static_assert`).

### 5.4 Zero-Allocation `syncCortexToWorldState<WorldStateT>` & Custom Allocator

`syncCortexToWorldState(registry, ws, rels)` is templated over any `WorldStateBase` instantiation so it works identically for `UnifiedHtnWorldState` and compact 64-relation `htn::WorldState`. On every sync tick it retracts stale cortex facts by relation/arity and asserts fresh facts from `SensoryCortexComponent` and `TasteSenseComponent` with **zero heap allocations**:

| Relation Field | Unified ID | Compact-64 ID | Arity | Fact Arguments Encoded | Emission Gate |
| :--- | :---: | :---: | :---: | :--- | :--- |
| `perceivesSource` | `60` | `60` | `4` | `(eid, b.sourceEntity.index, b.modalityMask, confPermille)` | `b.isActive() && bool(b.sourceEntity)` |
| `fusedHypothesis` | `61` | `61` | `4` | `(eid, emergentHypothesisTag, confPermille, uncertaintyCm)` | `cx.hasEmergentHypothesis()` |
| `attentionBearing` | `62` | `62` | `4` | `(eid, encodeHtnCoordM(dir[0]), encodeHtnCoordM(dir[1]), encodeHtnCoordM(dir[2]))` | `cx.attentionSalience01 > 0.10f` |
| `sensoryOverload` | `63` | `63` | `2` | `(eid, lround(overloadLevel01 * 1000.0f))` | `cx.overloadLevel01 > 0.10f` |
| `avoidsChemical` | `64` | `59` | `2` | `(eid, av.chemicalSignatureId)` | `av.chemicalSignatureId != 0 && av.aversion01() >= 0.35f` |

For application-defined HTN predicates, **`HtnCustomRelationAllocator`** hands out monotonic IDs starting at `HtnRelationRegistry::kGameCustomStart` (`256`) up to `maxRelationCapacity - 1` (default `512`), returning `std::nullopt` cleanly if exhausted instead of wrapping or colliding with engine bands.

#### Compile-Time Disjointness Proofs (`HtnRelationRegistry.hpp` Lines 387–394)

```cpp
static_assert(HtnRelationRegistry::allRangesValidAndDisjoint(),
              "All canonical HTN relation ranges must be valid and pairwise disjoint");
static_assert(detail::verifyAllIdsDisjoint(makeUnifiedHtnRelationSet()),
              "Unified HTN relation IDs across all 6 AI systems must be pairwise unique");
static_assert(detail::verifyUnifiedRangeOwnership(),
              "Every unified HTN relation ID must reside strictly inside its owning range");
static_assert(detail::verifyCompact64FitsDefaultWorldState(),
              "Compact-64 HTN relation set must be disjoint and strictly < 64");
```

---

## 6. Studio Facades Deep Dive (`Engine/API/*`)

All studio facades reside in `namespace engine::api` and share the unified error contract defined in `Engine/API/CoreAndStreamingStudio.hpp`:

```cpp
enum class StudioErrorCode : uint8_t {
    NotInitialized     = 0u,
    InvalidArgument    = 1u,
    ConfigFailure      = 2u,
    PresetFailure      = 3u,
    StreamingFailure   = 4u,
    PersistenceFailure = 5u,
    NetworkFailure     = 6u,
    GraphFailure       = 7u,
    AudioFailure       = 8u,
    MaterialFailure    = 9u,
    VisualsFailure     = 10u,
};

struct StudioError {
    StudioErrorCode                          code = StudioErrorCode::InvalidArgument;
    std::string                              subsystem{};
    std::string                              message{};
    std::optional<engine::core::ConfigError> configError{};
    [[nodiscard]] std::string format() const;
};

template <class T> using StudioResult = engine::fx::Result<T, StudioError>;
```

When a config load or preset application fails inside any studio, `studioConfigErr<T>(subsystem, cfgErr)` preserves the full nested `ConfigError` (`filePath`, `keyPath`, `line`, `column`, `code`) so `err.format()` emits exact actionable diagnostics: `"[CoreStudio.PresetLibrary] unknown key 'default_tonemaper' (.../override.json:4:5)"`.

---

### 6.1 `CoreStudio` & `EntityComposer` (`Engine/API/CoreAndStreamingStudio.hpp`)

`CoreStudio` is the **always-on engine foundation facade** covering config bootstrapping, preset stack orchestration, unit-safe ECS composition, multi-rate deterministic scheduling, lock-free all-core parallelism, pooled scratch memory, GPU-backed predictive streaming, frontier persistence, authenticated delta networking, and live node-graph debugging.

#### Mirrored Configs Loaded Atomically in `CoreStudio::initialize()` (12 Schemas)

| # | Config Type | Mirrored Module Path | Governed Runtime Instance |
| :---: | :--- | :--- | :--- |
| 1 | `CoreAndStreamingStudioConfig` | `"API/CoreAndStreamingStudio"` | Pool reserves, feature enable toggles, default streaming budget & world seed |
| 2 | `AllCoreRuntimeConfig` | `"Core/AllCoreRuntime"` | Lock-free Super/Perf `AllCoreTeam` worker pool parameters |
| 3 | `MemoryConfig` | `"Core/Memory"` | `RelocatableHeap` defragmentation & handle-table sizing |
| 4 | `EntityConfig` | `"Core/Entity"` | `ecs::Registry` generational handle & sparse-set bounds |
| 5 | `EventBusConfig` | `"Core/EventBus"` | Lock-free 256-lane causal `EventBus` chunk & spill config |
| 6 | `SystemSchedulerConfig` | `"Core/SystemScheduler"` | Multi-rate domain DAG & parallel wave execution (`allowParallel && enableParallelScheduler`) |
| 7 | `ResourceStreamEngineConfig` | `"Streaming/ResourceStreamEngine"` | Metal GPU feedback + predictive streaming budget & eviction |
| 8 | `AtomicSaveJournalConfig` | `"Persistence/Frontier/AtomicSaveJournal"` | Crash-safe atomic save envelopes & HMAC/CRC verification |
| 9 | `StreamingWorldDeltaStoreConfig` | `"Persistence/Frontier/StreamingWorldDeltaStore"` | Copy-on-Write async world delta persistence (when `enableDeltaStore`) |
| 10 | `LongReplayDesyncBisectorConfig` | `"Persistence/Frontier/LongReplayDesyncBisector"` | Deterministic long-session replay capture & hash bisection (when `enableReplayRecorder`) |
| 11 | `EncryptedDeltaReplicationConfig` | `"Network/Frontier/EncryptedDeltaReplication"` | ChaCha20-Poly1305 `AuthenticatedTransport` & `DeltaSnapshotQuantizer` (when `enableEncryptedTransport`) |
| 12 | `NodeGraphDebuggerAndGpuBackendConfig` | `"Graph/Frontier/NodeGraphDebuggerAndGpuBackend"` | Live `GraphDebugSession` & `GraphDebugStepper` (when `enableGraphDebugger`) |

#### Standard Unit-Safe ECS Components & Fluent `EntityComposer`

To ensure zero-allocation steady-state ECS ticks, `CoreStudio::initialize()` immediately reserves `studioCfg_.defaultEntityReserve` slots for `ecsRegistry_`, `WorldTransformComponent`, and `WorldVelocityComponent`. All three standard spatial components are verified `std::is_trivially_copyable_v` for direct memcpy, delta-quantization, and SIMD iteration:

- **`WorldTransformComponent`:** `Pos3Meters positionM`, `simd_quatf rotation` (identity), `simd_float3 scale` (`{1,1,1}`), with `constexpr Pos3Cm positionCm() const noexcept`.
- **`WorldVelocityComponent`:** `Vel3Mps linearMps`, `simd_float3 angularRadPerSec`, with `constexpr Vel3Cmps linearCmPerSec() const noexcept`.
- **`StreamingAnchorComponent`:** `engine::core::Uuid zoneUuid`, `Meters loadRadiusM`, `Meters evictRadiusM`.

`EntityComposer` (`core.spawnEntity()` or `core.editEntity(e)`) chains cleanly without allocating temporary heap state:
- `.named(uint32_t instanceId)` — binds deterministic instance ID via `registry.bind(...)`.
- `.at(Pos3Meters, rot, scale)` / `.at(Pos3Cm, rot, scale)` — attaches or replaces `WorldTransformComponent` (automatically normalizing `Pos3Cm` to SI `Pos3Meters`).
- `.withVelocity(Vel3Mps, angVel)` / `.withVelocity(Vel3Cmps, angVel)` — attaches or replaces `WorldVelocityComponent`.
- `.withStreamingAnchor(zoneUuid, Meters loadRadius, Meters evictRadius)` — attaches or replaces `StreamingAnchorComponent`.
- `.with<Component>(value)` — attaches or replaces any custom user ECS component.
- `.valid()`, `.entity()`, `.finish()`, and implicit `operator engine::ecs::Entity()`.

#### Overflow-Safe Scratch Memory, Scheduling, Streaming & Frontier Services

| Capability Group | Ergonomic `CoreStudio` Methods | Safety & Unit Guarantees |
| :--- | :--- | :--- |
| **Config & Presets** | `loadConfig<T>()`, `loadConfigPtr<T>()`, `setOverrideJson<T>(patch)`, `applyPreset(id)`, `applyPresetStack(ids)`, `resetPresets()`, `activePresets()` | Routes through one shared `ConfigRegistry`; fails loudly with `StudioErrorCode::NotInitialized` or `ConfigFailure`. |
| **Time & Events** | `publishEvent<Payload>(ev, domain)`, `advance(Seconds dt)`, `stepFrame(Seconds dt)` | Converts `Seconds` via `dt.toNanoseconds()` into exact `SimTimeNs`; auto-registers event type on first publish. |
| **Parallelism** | `parallelFor(itemCount, fn, requestedThreads = 0)`, `allCoreTeam()` | Uses `AllCoreTeam::parallelForDeterministic`; automatically executes serially if `!enableAllCoreTeam || itemCount <= 1`. |
| **Zero-Alloc Memory** | `heap()` (`RelocatableHeap`), `frameArena()` (`Arena`), `allocFrameScratch<T>(count)`, `resetFrameArena()` | `allocFrameScratch<T>` enforces `max(alignof(T), 16)` alignment AND checks multiplication overflow (`count > SIZE_MAX / sizeof(T)`) + remaining capacity before bumping, returning `nullptr` cleanly on exhaustion. |
| **Predictive Metal Streaming** (`#ifdef __OBJC__`) | `initializeStreaming(id<MTLDevice>, feedbackLib)`, `tickStreaming(Pos3Meters, Vel3Mps, frustumPlanes)` | Converts `cameraPosM.toCm()` and `cameraVelMps.toCmPerSec()` automatically; applies `defaultStreamingBudgetMs * 1000.0` microsecond CPU cap. |
| **Frontier Persistence** | `initSaveJournal(dir, authKey)`, `sealSaveEnvelope(payload, meta)`, `verifySaveEnvelope(image)`, `worldDeltaStore()`, `replayRecorder()` | Explicit `NotInitialized` guard if `sealSaveEnvelope`/`verifySaveEnvelope` is called before `initSaveJournal`. |
| **Frontier Networking** | `initNetworkSession(key32, salt4, channelModes = {}, localRole = PeerRole::Client)`, `netTransport()`, `netQuantizer()`, `isNetworkSessionReady()` | Derives directional ChaCha20-Poly1305 TX/RX keys + AAD reflection guard from `localRole` (`PeerRole::Client` / `PeerRole::Server`); defaults to `ReliableOrdered` channels with last channel `UnreliableUnsequenced` when `channelModes` is empty. |
| **NodeGraph Debugger** | `attachGraphDebugger()`, `detachGraphDebugger()`, `graphDebugger()`, `graphStepper()` | Guarded by `initialized_ && studioCfg_.enableGraphDebugger`. |

---

### 6.2 `AudioStudio`, `MixSnapshot` & Strictly Zero-Allocation RT Audio (`Engine/API/AudioStudio.hpp`)

`AudioStudio` is a **zero-cost opt-in studio** uniting all **9 regular and frontier audio subsystems** behind unit-safe spatial, modal-impact, biomechanical vocal, procedural foley, convolution reverb, and HDR dynamic-mixing APIs.

#### The Strict Zero-RT-Allocation Guarantee

Real-time CoreAudio / AUHAL render callbacks on macOS run on hard real-time threads where even a single `malloc`/`operator new`, mutex wait, or page fault causes audible dropouts. `AudioStudio::initialize(registry)` loads all 10 configs (`AudioStudioConfig` + 9 subsystem configs), aligns `maxBlockSize` and `sampleRateHz` across `SpatialAudioEngine`, `HrtfAmbisonicsDecoder`, `DynamicMixGraph`, `ProceduralFoley`, and `PartitionedConvolutionAndVocalSynth`, and **allocates all 8 scratch buffers once up front**:

```text
AudioStudio Pre-Allocated Scratch Footprint (for maxBlockFrames = 512, 48 kHz = 10.67 ms):
  spatialInterleavedScratch_ : 512 * 2 * 4 B =  4,096 B   (stereo interleaved spatial output)
  busLScratch_ / busRScratch_: 512 * 2 * 4 B =  4,096 B   (deinterleaved bus & whoosh/DSP work)
  vocalMonoScratch_          : 512 * 1 * 4 B =  2,048 B   (biomechanical vocal tract mono)
  convMonoScratch_           : 512 * 1 * 4 B =  2,048 B   (partitioned FFT convolution wet/mix)
  foleyMonoScratch_          : 512 * 1 * 4 B =  2,048 B   (scrape/roll + aeroacoustic whoosh)
  musicLScratch_ / RScratch_ : 512 * 2 * 4 B =  4,096 B   (adaptive music director stems)
  -----------------------------------------------------------------------------------------
  Total Pre-Allocated RT Scratch             = 20,480 B (~20 KiB, fits inside Apple Silicon L1D!)
  Heap Allocations inside processRtBlock()   = STRICTLY 0 (enforced by global operator new test!)
```

#### 6-Stage Real-Time Signal Flow Inside `AudioStudio::processRtBlock(outL, outR, frames)`

```text
  [1. SpatialAudioEngine] ──► deinterleave ──────────────────────► MixBusId::Combat   (defaultImpactSplDb = 92 dB)
   (Modal Impacts + ITD/ILD + FDN Reverb)

  [2. VocalTractSynthesizer] ──► (optional PartitionedConvolutionEngine if n == convReverb_.blockSize())
   (0 WAV bytes, biomechanical breath/effort) ───────────────────► MixBusId::Dialogue (defaultVocalSplDb  = 74 dB)

  [3. ProceduralFoley] ──► ScrapeRollSynthesizer + AeroacousticWhooshSynth
   (Normal force N, slip/roll m/s, vortex) ──────────────────────► MixBusId::Foley    (76.0 dB SPL)

  [4. AdaptiveMusicDirector] (if enableMusicDirector) ───────────► MixBusId::Music    (72.0 dB SPL)

  [5. AudioDspGraphInstance] (if dspGraphBound_) ────────────────► MixBusId::Ambient  (68.0 dB SPL)
                                                                          │
                                                                          ▼
  [6. DynamicMixGraph::processMixBlock(outL, outR, n)] ──────────► Master Stereo Out (L/R)
   (HDR Loudness Windowing + Bus Sidechaining + ITU-R BS.1770-4 LUFS + -1.0 dBTP True-Peak Limiter)
```

*(When `studioCfg_.enableDynamicMix == false`, each active stage sums directly into `outL`/`outR` without HDR ducking.)*

#### Physics-Driven Modal Impacts, Biomechanical Vocals & Declarative `MixSnapshot`

- **`playImpact(Pos3Meters, StockKind | ModalMaterialClass, Joules energy, Meters characteristicDim, float wetness01, Vel3Mps vel)`:**
  - Maps kinetic impact energy $E$ (in `Joules`) to representative contact impulse via $p = \text{clamp}(\sqrt{2 \cdot 2.5 \cdot \max(0.05, E)},\; 1.0,\; 500.0)\;\text{N}\cdot\text{s}$ (`impactImpulseNsFromEnergy`).
  - Synthesizes a physically tuned modal bank from the material library (`modalProfileFromStock` or `modalProfileFromClass`) and converts `posM.toCm()` into `VoiceSpatialParams`.
  - Automatically alerts `mixGraph_.notifyHdrEvent(MixBusId::Combat, min(135, defaultImpactSplDb + 4 * log2(E)))` for high-energy impacts (`energy > 25 J`), triggering physical HDR ducking of ambient/music beds!
- **`triggerExertionBreath(voiceId, exertion01, fatigue01, breathPhase01, tractLengthScale)` & `triggerVocalGesture(kind, exertion01, fatigue01, breathPhase01, Seconds, LinearGain)`:**
  - Zero WAV assets required — drives `VocalTractSynthesizer` biomechanically (`exertion01`, `fatigue01`, `breathPhase01`, `tractLengthScale` clamped to `[0.45, 3.5]`). If `voiceId != 0` is still active, updates its biomechanical state smoothly in-place without retrigger clicks; otherwise spawns a fresh voice and returns its handle.
- **`configureScrapeMaterial(...)`, `setScrapeContact(Newtons, MetersPerSecond, ...)` & `setAeroacousticWhoosh(MetersPerSecond, Millimeters, ...)`:**
  - Automatically converts `characteristicDimMm.toMeters()` and arms/disarms `scrapeActive_` (`normalForceN > 0 && (|slip| > 0.001 || |roll| > 0.001)`) and `whooshActive_` (`relativeSpeedMps > 0.25`) so idle foley synthesizers consume zero CPU cycles inside `processRtBlock()`.
- **`MixSnapshot` Declarative Bus Trims (in `Decibels`):**

| Preset Factory | `dialogueDb` | `combatDb` | `foleyDb` | `ambientDb` | `musicDb` | Music State Update |
| :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| `MixSnapshot::neutral()` | `0.0 dB` | `0.0 dB` | `0.0 dB` | `0.0 dB` | `0.0 dB` | `updateMusicState = false` |
| `MixSnapshot::combatFocus()` | `0.0 dB` | `+1.5 dB` | `+0.5 dB` | `-4.5 dB` | `-1.5 dB` | `Combat`, intensity `0.85`, NextBar |
| `MixSnapshot::dialogueFocus()` | `+2.0 dB` | `-4.0 dB` | `0.0 dB` | `-6.0 dB` | `-7.5 dB` | `updateMusicState = false` |
| `MixSnapshot::stealthFocus()` | `0.0 dB` | `0.0 dB` | `+2.5 dB` | `-2.0 dB` | `-9.0 dB` | `Tension`, intensity `0.25`, NextBar |

Every trim calls `Decibels::toLinearGain().raw()` before updating `mixGraph_.setBusTrim(...)`, and `muteMask` controls bit-indexed muting across all `kMixBusCount` buses (`Master`, `Dialogue`, `Combat`, `Foley`, `Ambient`, `Music`, `Weather`, `Reverb`).

---

### 6.3 `VisualsAndMaterialsStudio` (`Engine/API/VisualsAndMaterialsStudio.hpp`)

`VisualsAndMaterialsStudio` is the **default-ON interactive rendering, lighting, color, camera, material, and world studio**. During `initialize(registry)`, it atomically loads **25 mirrored configs** (`VisualsAndMaterialsStudioConfig` plus two `loadConfigBundle` calls covering 16 Render/Lighting/Color/Camera schemas and 8 Materials/World schemas) and eliminates three high-severity cross-subsystem bugs permanently.

#### Trap #1 Eliminated: The Inverted Tone-Mapper Enum

Two settled Metal/C++ subsystems historically defined opposite integer codes for AgX and ACES 2.0:
- `Engine/Render/PostProcess/PostProcess.h` (`ToneMapperMode`): **`kToneMapperAgX = 0`**, **`kToneMapperACES2 = 1`**
- `Engine/Color/HdrDisplayAndGrading.h` (`ToneMapperId`): **`kToneMapperAces2_0 = 0`**, **`kToneMapperAgX = 1`**, **`kToneMapperKhronosPbrNeutral = 2`**, **`kToneMapperNone = 3`**

Passing a raw integer `0` into both uniform builders silently rendered **AgX** in `PostProcess` while grading as **ACES 2.0** in `HdrDisplayAndGrading`! `VisualsAndMaterialsStudio` replaces both with one canonical `ToneMapperKind` enum and `constexpr` translation adapters backed by `static_assert` proofs:

| Canonical `ToneMapperKind` | JSON String Aliases (`parseToneMapperKind`) | `toPostProcessToneMapper()` | `tryToExactPostProcessToneMapper()` | `toHdrGradingToneMapper()` |
| :--- | :--- | :--- | :--- | :--- |
| `ToneMapperKind::AgX` (`0`) | `"agx"`, `"AgX"` | `kToneMapperAgX` (`0`) | `kToneMapperAgX` | `kToneMapperAgX` (`1`) |
| `ToneMapperKind::Aces2` (`1`) | `"aces2"`, `"aces2_0"`, `"ACES2"` | `kToneMapperACES2` (`1`) | `kToneMapperACES2` | `kToneMapperAces2_0` (`0`) |
| `ToneMapperKind::KhronosPbrNeutral` (`2`) | `"khronos_pbr_neutral"`, `"pbr_neutral"` | `kToneMapperAgX` *(fallback)* | `std::nullopt` | `kToneMapperKhronosPbrNeutral` (`2`) |
| `ToneMapperKind::LinearNone` (`3`) | `"none"`, `"linear"` | `kToneMapperAgX` *(fallback)* | `std::nullopt` | `kToneMapperNone` (`3`) |

Calling `visuals.setToneMapper(ToneMapperKind::Aces2)` synchronizes **both** `buildPostCompositeUniforms()` (`postU.toneMapperMode == 1`) and `buildHdrGradingUniforms()` (`hdrU.dimsAndModes.w == 0`) from one source of truth.

#### Trap #2 Eliminated: Synchronized `DisplayTarget` HDR/SDR Mastering

| Canonical `DisplayTarget` | JSON String (`parseDisplayTarget`) | `toHdrDisplayTargetId()` | `toPostOutputColorSpace()` | `targetPeakNits()` | Post `edrHeadroom` |
| :--- | :--- | :--- | :--- | :---: | :---: |
| `AppleXDR_1600Nit` | `"apple_xdr_1600nit"`, `"apple_xdr_edr"` | `kDisplayAppleXdrEdr` | `kColorSpaceDisplayP3Edr` | `1600_nits` | `liveEdrHeadroom_` (default `4.0f`) |
| `Hdr10_1000Nit` | `"hdr10_1000nit"` | `kDisplayHdr10PqRec2020` | `kColorSpaceDisplayP3Edr` | `1000_nits` | `liveEdrHeadroom_` |
| `Hdr10_4000Nit` | `"hdr10_4000nit"` | `kDisplayHdr10PqRec2020` | `kColorSpaceDisplayP3Edr` | `4000_nits` | `liveEdrHeadroom_` |
| `Hlg_Rec2020` | `"hlg_rec2020"` | `kDisplayHlgRec2020` | `kColorSpaceDisplayP3Edr` | `1000_nits` | `liveEdrHeadroom_` |
| `DciP3_Theater` | `"dci_p3_theater"` | `kDisplayDciP3Theater` | `kColorSpaceDisplayP3Sdr` | `48_nits` | `1.0f` (clamped SDR) |
| `Rec709_Bt1886` | `"rec709_bt1886"` | `kDisplayRec709Bt1886` | `kColorSpaceRec709Sdr` | `100_nits` | `1.0f` (clamped SDR) |
| `Srgb_Iec` | `"srgb_iec"` | `kDisplaySrgbIec` | `kColorSpaceRec709Sdr` | `100_nits` | `1.0f` (clamped SDR) |

#### Trap #3 Eliminated: Motion Vector Scale & Sign Mismatch (`MotionVectorAdapter`)

Two core Metal shaders use opposite sign **and** unit conventions for screen-space reprojection:
- **`GtaoAndTemporalVisuals.metal` (TSR / GTAO):** backward normalized UV delta — `prevUv = currUv + motionUv`, so $\mathbf{m}_{\text{GTAO}} = \mathbf{uv}_{\text{prev}} - \mathbf{uv}_{\text{curr}} = \left(\frac{x_{\text{prev}} - x_{\text{curr}}}{W},\;\frac{y_{\text{prev}} - y_{\text{curr}}}{H}\right)$.
- **`RestirGi.metal` (Temporal Reservoir Reuse):** forward pixel velocity — `prevPx = currPx - motionPx`, so $\mathbf{m}_{\text{ReSTIR}} = \mathbf{px}_{\text{curr}} - \mathbf{px}_{\text{prev}} = (-m_{\text{GTAO},x} \cdot W,\;-m_{\text{GTAO},y} \cdot H)$.

Feeding GTAO motion vectors into ReSTIR GI without negating AND scaling by `(width, height)` reprojects reservoirs in the **wrong direction** at $1/W$ scale, causing severe GI ghosting on camera pans! `MotionVectorAdapter` (constructed via `visuals.motionVectorAdapter(width, height)`) handles both scale and sign algebraically, plus direct packed 16-bit `RestirSurface::motionPx16` conversions:

| Method | Formula | Purpose |
| :--- | :--- | :--- |
| `gtaoUvFromPixels(currPx, prevPx)` | `{ (prevPx.x - currPx.x) / W, (prevPx.y - currPx.y) / H }` | Authoring canonical GTAO/TSR backward UV delta from pixel coordinates |
| `restirPxFromPixels(currPx, prevPx)` | `{ currPx.x - prevPx.x, currPx.y - prevPx.y }` | Authoring canonical ReSTIR GI forward pixel velocity |
| `gtaoUvToRestirPx(gtaoMotionUv)` | `{ -gtaoMotionUv.x * W, -gtaoMotionUv.y * H }` | Converting GTAO/TSR motion texture into ReSTIR GI pixel velocity |
| `restirPxToGtaoUv(restirMotionPx)` | `{ -restirMotionPx.x / W, -restirMotionPx.y / H }` | Converting ReSTIR GI velocity back to GTAO/TSR UV delta |
| `gtaoUvToRestirPackedPx16(gtaoMotionUv)` | `restirPackMotionPx(gtaoUvToRestirPx(uv))` | Packing directly into `RestirSurface::motionPx16` (`uint32_t`) |
| `restirPackedPx16ToGtaoUv(motionPx16)` | `restirPxToGtaoUv(restirUnpackMotionPx(p))` | Unpacking `RestirSurface::motionPx16` back into GTAO UV space |

#### Unbounded (`>256`) Custom Material Registration

By default, legacy material/substrate configs cap table counts at 256 records. When `studioCfg_.allowUnboundedMaterials == true` (the shipped default in `visuals_and_materials_studio_config.json`), `VisualsAndMaterialsStudio::initialize()` configures all three limits atomically before constructing `MaterialLibrary` and `SubstrateMaterialTable`:
- `materialTraitsCfg_.registry.maxMaterials = 0u` (unbounded)
- `substrateCfg_.allowUnboundedTableGrowth = true`
- `substrateCfg_.maxBindlessRecords = 0u` (unbounded)

Calling `registerCustomMaterial(CustomMaterialDesc)` then:
1. Uses `desc.uuid` if non-empty, or deterministically synthesizes a collision-free 128-bit UUID from `(desc.name, seq)` via FNV-1a/SplitMix64 mixing (`synthesizeDeterministicUuid`).
2. Computes physically consistent `BulkTrait` (`bulkPa = max(1e5, E * 0.65)`, `soundSpeed = sqrt(bulkPa / rho)`, acoustic impedance `rho * soundSpeed`), `MechanicalTrait` (static/dynamic/rolling friction, restitution, compliance), `ThermalTrait` (metal-vs-dielectric specific heat & conductivity split at `rho > 5000 kg/m^3`), and `OpticalTrait` (linear albedo, clamped roughness `[0.02, 1.0]`, IOR `[1.0, 4.0]`, metallic `[0, 1]`).
3. Registers into `materialLibrary_` AND (when `desc.registerSubstrateGpuRecord == true`) appends a matching `SubstrateStack` GPU record to `substrateTable_`. Verified in `EngineApiErgonomicsTest.mm` by registering **320 custom materials** beyond the 256 threshold with zero failures.

#### One-Line Studio Lighting Presets, Astronomical Sky & Camera Optics

| `LightPreset` | Underlying `LightStudio` Primitive | Geometry / Cone (cm / deg) | Photometry | Color Temp | Shadows |
| :--- | :--- | :--- | :--- | :---: | :---: |
| `WarmKeySun` | `addDirectionalLight` | `direction = aimCm - posCm` | `18,000 lx` | `3800 K` | `true` |
| `SoftboxKey` | `addRectLight` | `140 x 100 cm` | `650 nits` | `5600 K` | `true` |
| `RimBacklight` | `addSpotLight` | `cone(18 deg, 34 deg)` | `2,200 lm` | `6500 K` | `true` |
| `CandlePoint` | `addPointLight` | `radius 2 cm`, `range 600 cm` | `14 lm` | `1900 K` | `true` |
| `StreetlampSpot` | `addSpotLight` | `cone(28 deg, 52 deg)`, `range 1800 cm` | `9,500 lm` | `2700 K` | `true` |
| `SkyPortalWindow` | `addSkyPortal` | `160 x 220 cm` | Environment portal | Sky | — |
| `BounceCardFill` | `addBounceCard` | `180 x 120 cm` | `40 nits` | Neutral | — |
| `NegativeFillFlag` | `addNegativeFillFlag` | `180 x 180 cm` | Light absorber | — | — |

Additional ergonomic helpers:
- `applyLightingPreset(LightingPreset)` — applies full multi-light studio rigs from `LightStudio`.
- `setSkyTimeOfDay(float solarHour, Degrees latitudeDeg, float dayOfYear = 172.0f)` — configures astronomical ephemeris (`useEphemeris = true`) and produces `SkyAtmosphereUniforms` directly.
- `setCameraLens(LensPresetId)` / `setCameraLens(Millimeters focalLength, float fStop, Meters focusDist)` — clamps to `[kLensMinFocalMm, kLensMaxFocalMm]`, f-stop `[0.7, 64.0]`, focus distance `>= 0.1 m`, and propagates automatically into `buildPostCompositeUniforms()` (`dofFocusDistCm = focusDistanceM * 100.0f`).
- `setFilmStock(FilmStockId, float blendWeight = 1.0f)` — configures photochemical film emulation on `CameraDirector`.

#### Zero-Overhead Opt-In OrraShader Waves 1–4D Wiring (`VisualsAndMaterialsStudio.hpp:389-469`)

All **12 OrraShader Wave 1–4D** flags in `VisualsAndMaterialsStudioConfig` default to `false` (`0 B` CPU heap and `0 B` GPU VRAM allocated until enabled declaratively via config override or lazily at runtime):
- **Wave 1 (IR & 5-Layer Composer):** `enable_orra_shader_ir` (`enableOrraShaderIr()` → `OrraShaderIrRuntime*`), `enable_orra_material_composer` (`enableOrraMaterialComposer()` → `OrraMaterialComposer*`).
- **Wave 2 (Multi-DCC Exchange & 64-Cartridge Library):** `enable_orra_shader_exchange` (`enableOrraShaderExchange()` → `OrraShaderExchangeHub*`), `enable_canonical_shader_library` (`enableCanonicalShaderLibrary()` / `enableCanonicalShaderLibraryGpu(dev, lib, ...)`).
- **Wave 3 (7-Gate Checker, Click-Any-Pixel Debugger, Transactional Hot Reload & PSO Governance):** `enable_orra_shader_checker` (`enableOrraShaderChecker()`), `enable_orra_pixel_debugger` (`enableOrraPixelDebugger()`), `enable_orra_hot_reloader` (`enableOrraHotReloader()`), `enable_orra_pso_governance` (`enableOrraPsoGovernance()`).
- **Wave 4A–4D (Frontier Optical Transport, Micro-Fiber Glints/Volumetrics, Neural BRDF/4DGS & TBDR SER):** `enable_spectral_polarized_transport`, `enable_micro_fiber_glints_volumetrics`, `enable_simdgroup_neural_brdf_4dgs`, and `enable_tbdr_wave_compaction_ser` — each exposing paired lazy CPU and `#ifdef __OBJC__` Metal GPU enablers. See [OrraShaderSystemAndOpticalTransport.md](../Shaders/OrraShaderSystemAndOpticalTransport.md#62-visualsandmaterialsstudio-zero-overhead-opt-in-wiring) for the complete Wave 1–4D wiring table.

---

### 6.4 Unified `OrraEngine` Root, Wave-2 Domain Studios & Four Lazy Zero-Cost Orchestrators (`Engine/API/OrraEngine.hpp`)

`OrraMetal/Engine/API/OrraEngine.hpp` unifies all six domain studios (`CoreStudio` always-on, `VisualsAndMaterialsStudio` default-ON, plus opt-in `AudioStudio`, `PhysicsStudio`, `AiAndGameplayStudio`, and `CharacterMotionAndBioStudio`) together with six optional runtime orchestrators inside one zero-steady-state-allocation aggregate root.

#### Composition, Override Precedence & Frame Stepping
- **Configuration & Declarative Feature Overrides:** `OrraEngine::initialize(configRootOrRegistry, OrraEngineFeatures)` (or `OrraEngine::builder()`) loads `OrraEngineConfig` (`"API/OrraEngine"` from `OrraMetal/Engine/Config/API/orra_engine_config.json`), then resolves each studio gate via `overrides.enable*.value_or(engineCfg_.enable*)`. Preset factories on `OrraEngineFeatures` cover all three standard profiles:
  - `OrraEngineFeatures::configDefaults()` — leaves all `std::optional<bool>` slots disengaged so `orra_engine_config.json` (plus any Layer 1–3 config overrides or `PresetLibrary` stack) governs studio activation (`enable_visuals: true`, all other studios `false`).
  - `OrraEngineFeatures::headlessServer()` — explicitly forces all five optional studios (`Visuals`, `Audio`, `Physics`, `Ai`, `MotionAndBio`) to `false` (`0 B` allocated, `0` tick cycles).
  - `OrraEngineFeatures::fullStudio()` — explicitly forces all five optional studios to `true`.
- **Fluent `OrraEngine::Builder`:** Chains `withConfigRoot(path)` / `withConfigRegistry(reg)`, `withPreset(id)` (applied via `CoreStudio::initializeWithPresets`), `headless()`, `fullStudio()`, `withVisuals(bool)`, `withAudio(bool)`, `withPhysics(bool)`, `withAi(bool)`, `withAiMind(MindFeatures)` (sets `enableAi = true` and forwards `mindFeatures` directly to `AiAndGameplayStudio::initialize`), and `withMotionAndBio(bool)`, finalizing via `build(OrraEngine&)`.
- **Runtime Lazy Studio Activation & Escape Hatches:** Any disabled studio remains a `nullptr` `std::unique_ptr` (`0 B`, `0` cycles) and can be activated later against the shared `core_.configs()` via `enableVisuals()`, `enableAudio()`, `enablePhysics()`, `enableAi(std::optional<MindFeatures>)` (which also registers `SensoryCortexSystem` events on `core_.events()`), `enableMotionAndBio()`, `enableFramePacer()`, and (under `#ifdef __OBJC__`) `enableFrameRenderer(device, externalGraphicsQueue, externalShaderStreamer)`.
- **Zero-Allocation Frame Orchestration (`stepFrame`):** When `initialized_ == true`, `stepFrame(engine::units::Seconds dt, const MindTickContext& aiCtx = {}) -> OrraFrameSummary` optionally resets the frame arena (`if (engineCfg_.resetFrameArenaEachTick) core_.resetFrameArena()`), steps `core_.stepFrame(dt)`, steps `physics_->step(dt)` when non-null, and ticks `ai_->tick(core_.registry(), dt, ctx)` (auto-binding `core_.events()` and `core_.scheduler().nowNs()` when unset).

#### Four Lazy Zero-Cost Opt-In Orchestrators (`OrraEngine.hpp:125-154, 434-518, 604-634`)

Alongside `enableFramePacer()` and `#ifdef __OBJC__ enableFrameRenderer(...)`, `OrraEngine` owns four cross-cutting simulation/cinematography orchestrator slots stored strictly as `std::unique_ptr` members (`nullptr` until opted in):

| Lazy Enable Helper | Owned `std::unique_ptr` Type | Mirrored Config Loaded (`core_.configs()`) | Init Method | Failure Subsystem Tag | Non-Owning Accessors (`T*` / `const T*`) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **`enablePhysicalFieldBus()`** | `engine::core::fields::PhysicalFieldBus` | `PhysicalFieldBusConfig` (`"Core/PhysicalFieldBus"`) | `bus->initialize(cfg)` | `"OrraEngine.PhysicalFieldBus"` | `physicalFieldBus()` |
| **`enableCameraTrackAutomation()`** | `engine::camera::tracks::CameraTrackAutomationEngine` | `CameraTrackAutomationConfig` (`"Camera/TracksAndFollow/CameraTrackAutomation"`) | `eng->configure(cfg)` | `"OrraEngine.CameraTrackAutomation"` | `cameraTrackAutomation()` |
| **`enableLightingTrackAutomation()`** | `engine::render::lighting::tracks::LightingTrackAndAutomationEngine` | `LightingTrackAndAutomationConfig` (`"Render/Lighting/TracksAndAutomation/LightingTrackAndAutomation"`) | `eng->configure(cfg)` | `"OrraEngine.LightingTrackAutomation"` | `lightingTrackAutomation()` |
| **`enableUniversalAutomation()`** | `engine::core::automation::UniversalAutomationDirector` | `UniversalAutomationDirectorConfig` (`"Core/Automation/UniversalAutomationDirector"`) | `dir->initialize(cfg)` | `"OrraEngine.UniversalAutomation"` | `universalAutomation()` |

**Exact Accessor & Lifecycle Invariants (Verified in `OrraEngine.hpp`):**
1. **Zero-Cost Default State:** Before its `enable*()` method is called, each `std::unique_ptr` is `nullptr`, allocating `0 B` and executing `0` cycles during `initialize()` and `stepFrame()`. Calling the corresponding escape-hatch accessor (`physicalFieldBus()`, `cameraTrackAutomation()`, `lightingTrackAutomation()`, `universalAutomation()`) returns `nullptr` safely (`noexcept`).
2. **Initialization Precondition:** Calling any `enable*()` helper when `!initialized_` fails immediately with `StudioError{ StudioErrorCode::NotInitialized, "OrraEngine", "OrraEngine is not initialized" }` without allocating or reading config files.
3. **Transactional First-Call Activation & Idempotency:** When the slot is `nullptr`, the helper loads its mirrored config via `engine::core::loadConfig<ConfigT>(core_.configs())`. If config loading or strict validation fails, it returns `studioConfigErr` tagged with the subsystem name above and leaves the `std::unique_ptr` as `nullptr`. On success, it allocates, initializes/configures, commits ownership, and returns `studioOk(ptr)`. Subsequent calls short-circuit `if (slot_ == nullptr)` and return the existing live pointer idempotently without reloading config or mutating runtime state.
4. **Clean Teardown on Rebuild (`invalidateForRebuild()`):** Every entry into `Builder::build()`, `initialize(...)`, or `initializeStudios(...)` calls `invalidateForRebuild()`, which sets `initialized_ = false`, calls `frameRenderer_->shutdown()` (under `__OBJC__`), and `.reset()`s all five opt-in studio slots, `framePacer_`, `frameRenderer_`, and all four orchestrator pointers (`physicalFieldBus_`, `cameraTrackAutomation_`, `lightingTrackAutomation_`, `universalAutomation_`) so a rebuilt `OrraEngine` never leaks stale state across registry or preset switches.

#### Wave-2 Domain Studio Facade Bindings (`PhysicsStudio`, `CharacterMotionAndBioStudio`, `AiAndGameplayStudio`)
- **`PhysicsStudio` (`Engine/API/PhysicsStudio.hpp`):** Atomically loads `PhysicsStudioConfig` (`"API/PhysicsStudio"`) bundled with `ParallelSolverConfig`, `JointsConfig`, `Qbvh4Config`, and `GjkEpaConfig`, converts `defaultGravityMps2` through `GravityVector::fromSignedZAccelMps2`, reserves `defaultBodyReserve`, and allocates each optional solver strictly when opted in (`0 B` when `false`):
  - **Core & Fluid/Deformation/Ballistics Solvers:** `ParallelPhysicsWorld`, `TgsSoftCcdSolver` (primary default in `RigidBodyBuilder::finish()`), `FeatherstoneArticulationWorld`, `XpbdSoftBodyClothSolver`, `MpmParticleBatch`, `SceneQueryWorld`/`CharacterMoveWorkspace`, `GpuCollisionPipelineConfig`, `ArticulatedRigSystem`, `TerrainIkSolver`/`TerrainProbeScene`, `FluidGasCompute` + `ApicFlipLiquid`, `SurfaceLiquidField`, `DecayAndAging`, `NestedDeformationClipmap`, `SurfaceDentGouge`, `CompressibleBlastField`, `AeroVortexField`, `OceanSpectrumCoupler`, `SparseFluidVdb`, `CosseratRopesAndEm`, `VehiclesAndMachinery`, `BallisticsAndFirearms`, `ExplosionsAndFragmentation`, `AnatomicalRagdoll`, `EuphoriaBalance`, `CrowdRagdollPool`, and `MeshSdfBuoyancy`.
  - **14 Zero-Cost Opt-In Multiphysics Waves A–C (`PhysicsStudio.hpp:102-115, 1645-2065`):**
    - *Wave A (Contact, Coupling, Symplectic & Large-World):* `enable_ipc_barrier_contact` (A1), `enable_unified_multiphysics_coupler` (A2), `enable_exact_island_symplectic` (A3), `enable_deterministic_large_world` (A4).
    - *Wave B (FEM, Differentiable, Modal, Granular, Flight & Naval):* `enable_hyperelastic_fem_slicing` (B1), `enable_differentiable_physics` (B2), `enable_modal_vibro_acoustics` (B3), `enable_granular_terramechanics` (B4), `enable_flight_aero_surface` (B5), `enable_naval_hydrodynamics` (B6).
    - *Wave C (Fire/Thermo, Electromechanics, Bio-Slicing & Non-Euclidean):* `enable_thermodynamics_fire` (C1), `enable_electromechanics_circuit` (C2), `enable_interactive_bio_slicing` (C3), `enable_non_euclidean_multi_frame` (C4).
  - **8 Lazy `#ifdef __OBJC__` Metal GPU Runners (`PhysicsStudio.hpp:2067-2232`):** All default to `nullptr` (`0 B` VRAM) until activated via `enableIpcBarrierGpu` (`IpcBarrierGpuDispatcher*`), `enableUnifiedTribologyGpu` (`UnifiedTribologyGpuDispatcher*`), `enableDeterministicLargeWorldGpu` (`DeterministicLargeWorldGpuRunner*`), `enableHyperelasticFemGpu` (`HyperelasticFemGpuRunner*`), `enableModalVibroAcousticsGpu` (`ModalVibroAcousticsGpuRunner*`), `enableGranularTerramechanicsGpu` (`GranularAndTerramechanicsGpuEngine*`), `enableNavalHydrodynamicsGpu` (`NavalAndSubmergedHydrodynamicsGpuEngine*`), and `enableThermodynamicsFireGpu` (`ThermodynamicsFireGpuRunner*`), each auto-enabling its companion CPU state on first call.
- **`CharacterMotionAndBioStudio` (`Engine/API/CharacterMotionAndBioStudio.hpp`):** Atomically loads `CharacterMotionAndBioStudioConfig` (`"API/CharacterMotionAndBioStudio"`) bundled with `AnimationRuntimeConfig`, pre-reserves `PoseInertializer` to `defaultBoneReserve`, and lazily allocates each enabled animation, rigging, biomechanics, physiology, and wireframe subsystem. When both `enable_musculotendon_bio` and `enable_physiology_exertion` are `true`, `PhysiologyExertionSystem` binds directly to the musculotendon rig via `attachToMusculotendonRig(physiologyCfg_, atlas_->rig, defaultBodyMassKg)` rather than standalone `defaultPhysiologyCompartments`.
- **`AiAndGameplayStudio` (`Engine/API/AiAndGameplayStudio.hpp`):** Loads `AiAndGameplayStudioConfig` (`"API/AiAndGameplayStudio"`), initializes `CharacterMindComposer` from `mindOverride.value_or(studioCfg_.toMindFeatures())`, owns a collision-free `UnifiedHtnWorldState` + `UnifiedHtnRelationSet` + `HtnCustomRelationAllocator`, and conditionally initializes `SquadDirector`, `SocialMemoryWorld`, `EmergentDialogueSystem`, `CampaignAdaptationDirector`, `EncounterChoreographer`, `NavMeshWorld`/`NavQueryContext`/`CrowdManager` (applying `defaultNavTilesX/Y`, `defaultNavTileExtentM`, and `defaultAgentReserve`), `PostureAndClashSolver`+`DamageModelConfig`, `GameplayTagRegistry`, and `AbilityCatalog`.

### 6.5 Studio Authoring Ecosystem: Pure C++20 `orra-mcp`, `orra-bench`, `orra-stage` & `Orra Studio.app`

Alongside the C++20 Studio Facades (10 domain studio headers under `Engine/API/`), OrraMetal ships a native authoring and automation stack under `OrraMetal/Studio/` that speaks directly to real engine subsystems with zero proxy approximations:

| Tool / App | Source Directory | Capabilities & Verified Scope |
| :--- | :--- | :--- |
| **Pure C++20 `orra-mcp`** | `OrraMetal/Studio/MCP/` | Native JSON-RPC MCP server exposing **25 static tools** (`13` core: `status`, `search`, `execute`, `capture`, `build`, `test`, `launch`, `stop`, `job`, `settings`, `graph`, `bench`, `stage`; `12` Engine DX: `shaders`, `lint`, `doctor`, `presets`, `recipe`, `config_explain`, `wiring`, `assets`, `repro`, `scaffold`, `dag`, `suite`) and **27 skills** served with pure C++20 FIPS 180-4 SHA-256 digests (`Skills.hpp`). The `shaders` tool runs **6 sub-millisecond in-process C++20 actions** (`canonical_list`, `canonical_inspect`, `exchange_import`, `exchange_export`, `compose`, `check_source` in `EngineDXInProcess.hpp`, zero Python subprocess overhead) alongside 6 workspace/FeatureShaderGraph actions (`list`, `check`, `cartridges`, `resolve`, `remap`, `canaries`); see [OrraShaderSystemAndOpticalTransport.md](../Shaders/OrraShaderSystemAndOpticalTransport.md#64-pure-c20-orra-mcp-in-process-shaders-tool). |
| **18-Lab `orra-bench`** | `OrraMetal/Studio/Bench/` | Headless remote-protocol workbench (`<lab>.get`, `<lab>.set`, `<lab>.<action>`) running **18 live engine subsystem labs** directly through engine interfaces: `RigidLab`, `JointsLab`, `RoutesLab`, `LensLab`, `FilmLab`, `RoomsLab`, `FoleyLab`, `ArenaLab`, `WeatherLab`, `OpenWorldLab`, `DecayLab`, `BallisticsLab`, `GroomLab`, `FoliageLab`, `CinemaLab`, `RenderLab`, `CookerLab`, and `MultiplayerLab`. |
| **59-Kind `orra-stage`** | `OrraMetal/Studio/Stage/` | Live shot & blocking host exposing **59 compiler-reflected stage kinds** (`stage.kinds`) mapped directly from engine structs; evaluates every edit live through real automation directors, camera rails, light rigs, encounter choreographers, rig/IK/pose solvers, physical field buses, and model readers. |
| **`Orra Studio.app`** | `OrraMetal/Studio/Sources/OrraStudio*` | Native macOS Swift/AppKit desktop application uniting live **Scene**, **Stage**, **Graphs**, and **Bench** workspaces with automated headless CLI inspection (`--probe <json>` and `--editor <view> --picture <png>`). |

---

## 7. Side-by-Side: Raw Low-Level Engine vs Ergonomic Studio API

### Comparison 1: Config Bootstrap, Override Patching & Preset Stacking

| Raw Low-Level Engine Code | Ergonomic `ConfigBootstrap` + `CoreStudio` API |
| :--- | :--- |
| ```cpp
engine::core::ConfigRegistry reg;
// Must remember exact string path for every legacy schema!
reg.setEngineOverrideJson("Core/StaticTileBlob",
    R"({"ring_radius_tiles": 4})");
auto r1 = reg.loadEngine<engine::core::SpatialRingConfig>(
    "Core/StaticTileBlob");
auto r2 = engine::core::MemoryConfig::loadDefaultConfig(reg);
auto r3 = reg.loadEngine<engine::ecs::EntityConfig>("Core/Entity");
if (!r1 || !r2 || !r3) { /* manual unwrap x3 */ }
auto p1 = engine::core::PresetLibrary::apply(
    reg, "Performance/M5Max_4K60_Ultra");
auto p2 = engine::core::PresetLibrary::apply(
    reg, "LookDev/GoldenHour_Cinema_Vision3");
// No atomic rollback if p2 fails unless manually configured!
``` | ```cpp
engine::api::CoreStudio core;
auto initRes = core.initialize();
if (!initRes) return initRes.error().format();

// Compile-time checked module path (impossible to typo!):
core.setOverrideJson<engine::core::SpatialRingConfig>(
    R"({"ring_radius_tiles": 4})");

// Atomic transactional preset stack (rolls back on any error):
auto st = core.applyPresetStack({
    "Performance/M5Max_4K60_Ultra",
    "LookDev/GoldenHour_Cinema_Vision3",
});

// Single 1-line atomic bundle for any mix of legacy + frontier configs:
auto bundle = engine::core::loadConfigBundle<
    engine::core::SpatialRingConfig,
    engine::core::MemoryConfig,
    engine::ecs::EntityConfig>(core.configs());
``` |

### Comparison 2: Unit-Safe Entity Spawning & Predictive Streaming (Meters vs Centimeters)

| Raw Low-Level Engine Code | Ergonomic `Units` + `EntityComposer` + `CoreStudio` API |
| :--- | :--- |
| ```cpp
// Danger: raw floats — is pos in meters or cm?
auto e = ecs.create();
ecs.bind(42u, e);
// Easy to forget *100.0f when calling ResourceStreamEngine::tick!
simd_float3 camPosM  = {10.0f, -5.0f, 1.7f};
simd_float3 camVelMps = {4.0f, 0.0f, 0.0f};
// BUG: passing meters directly into cm-native streaming!
streamEngine.tick(camPosM, camVelMps, nullptr, budget, nowNs);
``` | ```cpp
using namespace engine::units;
using namespace engine::units::literals;

auto e = core.spawnEntity()
    .named(42u)
    .at(Pos3Meters(10.0_m, -5.0_m, 1.7_m))
    .withVelocity(Vel3Mps(4.0_mps, 0.0_mps, 0.0_mps))
    .withStreamingAnchor(zoneUuid, 120.0_m, 180.0_m)
    .finish();

// CoreStudio::tickStreaming converts Pos3Meters -> cm & Vel3Mps -> cm/s!
auto tick = core.tickStreaming(
    Pos3Meters(10.0_m, -5.0_m, 1.7_m),
    Vel3Mps(4.0_mps, 0.0_mps, 0.0_mps));
``` |

### Comparison 3: Modal Impact + Biomechanical Vocal + 0-Alloc RT Audio Render

| Raw Low-Level Engine Code | Ergonomic `AudioStudio` API |
| :--- | :--- |
| ```cpp
// Must load 9 configs, align sampleRate & maxBlockSize across all 9,
// allocate 8 scratch buffers manually, convert m->cm, compute impulse
// p = sqrt(2*m*E), trigger HDR Combat event, deinterleave, mix, limit:
engine::audio::VoiceSpatialParams sp{};
sp.posCm = {250.0f, 0.0f, 120.0f}; // raw cm
auto prof = engine::audio::modalProfileFromStock(
    StockKind::TemperedSteel, 0.45f, 15.8f, 0.29f, 0.1f);
spatial.playModalImpact(prof, sp, seed++);
// Easy to accidentally allocate std::vector inside RT callback!
``` | ```cpp
using namespace engine::units;
using namespace engine::units::literals;

engine::api::AudioStudio audio;
(void)audio.initialize(core.configs());
(void)audio.setListener(Pos3Meters::origin(), {0,1,0}, {0,0,1});
(void)audio.playImpact(Pos3Meters(2.5_m, 0.0_m, 1.2_m),
    engine::materials::StockKind::TemperedSteel, 50.0_J, 0.45_m, 0.1f);
uint32_t v = audio.triggerExertionBreath(0u, 0.72f, 0.20f, 0.35f);
audio.setMixSnapshot(engine::api::MixSnapshot::combatFocus());
// Guaranteed 0 heap allocations inside processRtBlock():
auto rep = audio.processRtBlock(outL, outR, 256u);
``` |

### Comparison 4: Synchronized Tone-Mapper + HDR Mastering + GTAO↔ReSTIR Motion Vectors

| Raw Low-Level Engine Code | Ergonomic `VisualsAndMaterialsStudio` API |
| :--- | :--- |
| ```cpp
// TRAP 1: Inverted enum values!
postUniforms.toneMapperMode = 0u;    // PostProcess: AgX!
hdrUniforms.dimsAndModes.w  = 0u;    // HdrGrading:  ACES 2.0!! (MISMATCH)

// TRAP 2: Motion vector sign & scale mismatch!
// Passing GTAO uv delta directly into ReSTIR pixel velocity ghosts GI:
uint32_t packed = restirPackMotionPx(gtaoUv.x, gtaoUv.y); // WRONG SIGN & SCALE!
``` | ```cpp
engine::api::VisualsAndMaterialsStudio visuals;
(void)visuals.initialize(core.configs());
visuals.setToneMapper(engine::api::ToneMapperKind::Aces2);
visuals.setMasteringTarget(engine::api::DisplayTarget::AppleXDR_1600Nit, 4.0f);

// Guaranteed synchronized: post.toneMapperMode == 1 (ACES2) AND hdr.dimsAndModes.w == 0 (ACES2)!
auto postU = visuals.buildPostCompositeUniforms(3840u, 2160u);
auto hdrU  = visuals.buildHdrGradingUniforms(3840u, 2160u);

// Exact sign negation + pixel scale + 16-bit packing:
auto mv = visuals.motionVectorAdapter(3840u, 2160u);
uint32_t packed = mv.gtaoUvToRestirPackedPx16(gtaoMotionUv);
``` |

### Comparison 5: Multi-Subsystem HTN `WorldState` Integration

| Raw Low-Level Engine Code | Ergonomic `HtnRelationRegistry` API |
| :--- | :--- |
| ```cpp
// SILENT DATA CORRUPTION BUG:
engine::ai::htn::WorldState ws; // Max 64 relations
engine::ai::SquadHtnRelations   squadRels{};  // Defaults 20..22
engine::ai::senses::CortexHtnRelations cx{};  // Defaults 20..24 -> CLOBBERS SQUAD!
engine::ai::UtilityHtnRelations utilRels{};   // Default  30
engine::ai::SocialHtnRelations  socRels{};    // Defaults 30..33 -> CLOBBERS UTILITY!
``` | ```cpp
// Compile-time static_assert-proven disjoint IDs across all 6 AI systems:
engine::ai::UnifiedHtnWorldState ws; // 512 relations
constexpr auto rels = engine::ai::makeUnifiedHtnRelationSet();
// Perception 10..13 | Squad 20..22 | Utility 30 | Affordances 40..43 | Social 50..53 | Cortex 60..64

engine::ai::syncCortexToWorldState(ecsRegistry, ws, rels.cortex);

engine::ai::HtnCustomRelationAllocator customIds;
const uint16_t kHasKeycard = *customIds.allocate(); // 256 (guaranteed >= kGameCustomStart)
``` |

---

## 8. Compilable End-to-End C++20 Production Examples

### 8.1 Example A: Unified Headless Simulation Bootstrap (`CoreStudio` + `VisualsAndMaterialsStudio` + Opt-In `AudioStudio`)

```cpp
#include "Engine/API/AudioStudio.hpp"
#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/API/VisualsAndMaterialsStudio.hpp"
#include "Engine/Core/Units.hpp"

#include <array>
#include <cassert>
#include <iostream>

struct PropTagComponent {
    uint32_t archetypeId = 0u;
    engine::units::Kilograms mass{ 12.5f };
};
static_assert(std::is_trivially_copyable_v<PropTagComponent>);

int runStudioFrameExample() {
    using namespace engine::api;
    using namespace engine::units;
    using namespace engine::units::literals;

    // 1. Initialize CoreStudio (owns root ConfigRegistry & loads 12 core/frontier configs).
    CoreStudio core;
    if (auto res = core.initialize(); !res) {
        std::cerr << res.error().format() << '\n';
        return 1;
    }

    // 2. Apply curated preset stack transactionally across the shared ConfigRegistry.
    if (auto st = core.applyPresetStack({
            "Performance/M5Max_4K60_Ultra",
            "Authoring/Deterministic_CI_And_Replay",
        }); !st) {
        std::cerr << st.error().format() << '\n';
        return 2;
    }

    // 3. Initialize Default-ON VisualsAndMaterialsStudio + Opt-In AudioStudio on the SAME ConfigRegistry.
    VisualsAndMaterialsStudio visuals;
    if (auto res = visuals.initialize(core.configs()); !res) {
        std::cerr << res.error().format() << '\n';
        return 3;
    }

    AudioStudio audio;
    if (auto res = audio.initialize(core.configs()); !res) {
        std::cerr << res.error().format() << '\n';
        return 4;
    }

    // 4. Spawn a unit-safe entity with fluent EntityComposer (no raw float meter/cm ambiguity).
    const auto actor = core.spawnEntity()
        .named(1001u)
        .at(Pos3Meters(4.5_m, -1.25_m, 0.0_m))
        .withVelocity(Vel3Mps(1.8_mps, 0.0_mps, 0.0_mps))
        .with(PropTagComponent{ 7u, 65.0_kg })
        .finish();
    assert(core.registry().alive(actor));

    // 5. Configure synchronized HDR mastering, camera optics, sky ephemeris, and >256 custom materials.
    visuals.setToneMapper(ToneMapperKind::AgX);
    visuals.setMasteringTarget(DisplayTarget::AppleXDR_1600Nit, 4.0f);
    visuals.setCameraLens(50.0_mm, 2.0f, 3.5_m);
    (void)visuals.setSkyTimeOfDay(16.5f, 51.5_deg, 172.0f);
    (void)visuals.addStudioLight(LightPreset::SoftboxKey,
                                 Pos3Meters(2.2_m, -1.8_m, 2.4_m),
                                 Pos3Meters(0.0_m, 0.0_m, 1.5_m));

    for (uint32_t i = 0u; i < 320u; ++i) {
        CustomMaterialDesc desc{};
        desc.name = "AlloyBatch_" + std::to_string(i);
        desc.densityKgM3 = 7850.0f;
        desc.youngsModulusPa = 2.0e11f;
        desc.roughness = 0.25f;
        desc.metallic = 1.0f;
        auto matRes = visuals.registerCustomMaterial(desc);
        assert(matRes.ok());
    }

    // Verify synchronized tone-mapper uniforms (AgX == 0 in PostProcess, AgX == 1 in HdrGrading).
    const auto postU = visuals.buildPostCompositeUniforms(3840u, 2160u);
    const auto hdrU  = visuals.buildHdrGradingUniforms(3840u, 2160u);
    assert(postU.toneMapperMode == 0u && hdrU.dimsAndModes.w == 1u);

    // 6. Trigger unit-safe modal impact, biomechanical breath & 0-alloc RT audio render block.
    (void)audio.setListener(Pos3Meters::origin(), simd_float3{ 0.0f, 1.0f, 0.0f },
                            simd_float3{ 0.0f, 0.0f, 1.0f });
    (void)audio.playImpact(Pos3Meters(2.0_m, 1.0_m, 0.8_m),
                           engine::materials::StockKind::TemperedSteel, 42.0_J, 0.40_m, 0.05f);
    const uint32_t breathVoice = audio.triggerExertionBreath(0u, 0.65f, 0.15f, 0.40f);
    assert(breathVoice != 0u);
    audio.setMixSnapshot(MixSnapshot::combatFocus());

    std::array<float, 256u> outL{};
    std::array<float, 256u> outR{};
    const AudioRtBlockReport rt = audio.processRtBlock(outL.data(), outR.data(), 256u);
    assert(rt.framesRendered == 256u);

    // 7. Advance deterministic simulation step using strong Seconds & clear per-frame scratch arena.
    const Seconds frameDt = 60.0_Hz.dt();
    (void)core.stepFrame(frameDt);
    core.resetFrameArena();
    return 0;
}
```

### 8.2 Example B: Collision-Free Multi-Subsystem HTN Blackboard Synchronization

```cpp
#include "Engine/AI/HtnRelationRegistry.hpp"
#include "Engine/Core/Entity.hpp"

#include <cassert>

void syncAiBlackboardFrame(const engine::ecs::Registry& ecs) {
    using namespace engine::ai;

    // 512-relation UnifiedHtnWorldState covers all 11 canonical bands [0..511].
    UnifiedHtnWorldState ws;
    constexpr UnifiedHtnRelationSet rels = makeUnifiedHtnRelationSet();

    // Runtime allocator for game-specific HTN predicates (>= 256).
    HtnCustomRelationAllocator customAlloc;
    const uint16_t kRelDoorLocked = *customAlloc.allocate(); // 256
    const uint16_t kRelAlarmArmed = *customAlloc.allocate(); // 257
    assert(HtnRelationRegistry::ownerOf(kRelDoorLocked) == "GameCustom");

    // Populate squad (20..22), utility (30), and social (50..53) without any overlap.
    (void)ws.assertFact(rels.squad.hasAttackToken, 2u, 10u, 1u);
    (void)ws.assertFact(rels.utility.activeGoal, 2u, 10u, 7u);
    (void)ws.assertFact(rels.social.moraleState, 2u, 10u, 850u);
    (void)ws.assertFact(kRelDoorLocked, 2u, 42u, 1u);

    // Zero-alloc SensoryCortex sync writes 60..64 and NEVER touches Squad 20..22 or Utility 30!
    syncCortexToWorldState(ecs, ws, rels.cortex);

    assert(ws.hasFact(rels.squad.hasAttackToken, 2u, 10u, 1u));
    assert(ws.hasFact(rels.utility.activeGoal, 2u, 10u, 7u));
    assert(ws.hasFact(rels.social.moraleState, 2u, 10u, 850u));
    assert(ws.hasFact(kRelDoorLocked, 2u, 42u, 1u));
}
```

### 8.3 Example C: Authoring a Wave-2 Opt-In Domain Studio & Unified `OrraEngine` Root (API Extension Contract)

This blueprint demonstrates the exact contract Wave-2 domain studios (Physics, AI, Motion, Camera, Biomechanics) and a unified `OrraEngine` root follow so every studio remains 100% composable, unit-safe, and zero-cost when omitted:

```cpp
#include "Engine/API/AudioStudio.hpp"
#include "Engine/API/CoreAndStreamingStudio.hpp"
#include "Engine/API/VisualsAndMaterialsStudio.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Units.hpp"

#include <memory>

namespace engine::api {

// 1. Every new opt-in studio pairs a strict mirrored JSON config + shared ConfigRegistry injection.
struct DomainStudioExtensionExample {
    engine::units::GravityVector gravity_ = engine::units::GravityVector::engineStandard();
    bool initialized_ = false;

    [[nodiscard]] StudioResult<engine::fx::Unit> initialize(engine::core::ConfigRegistry& registry) {
        // Atomic multi-config load using ConfigBootstrap:
        auto bundle = engine::core::loadConfigBundle<
            engine::physics::rigid::ParallelSolverConfig,
            engine::physics::collision::Qbvh4Config>(registry);
        if (!bundle) {
            return studioConfigErr<engine::fx::Unit>("PhysicsStudio", std::move(bundle).error());
        }
        initialized_ = true;
        return studioOk<engine::fx::Unit>(engine::fx::Unit{});
    }

    void setGravity(engine::units::GravityVector g) noexcept { gravity_ = g; }
    [[nodiscard]] engine::units::GravityVector gravity() const noexcept { return gravity_; }
};

// 2. Unified OrraEngine Root Composition Contract:
//    - CoreStudio: Always-ON foundation
//    - VisualsAndMaterialsStudio: Default-ON (opt-out for headless servers)
//    - AudioStudio & Wave-2 Domain Studios: Zero-Cost Opt-In (std::unique_ptr = nullptr unless enabled!)
struct OrraEngineFeatures {
    bool enableVisuals = true;   // Default-ON
    bool enableAudio   = false;  // Zero-Cost Opt-In
    bool enablePhysics = false;  // Zero-Cost Opt-In (Wave-2 contract)
};

class OrraEngineRootExample {
    CoreStudio core_{};
    std::unique_ptr<VisualsAndMaterialsStudio> visuals_{};
    std::unique_ptr<AudioStudio>               audio_{};
    std::unique_ptr<DomainStudioExtensionExample> physics_{};

public:
    [[nodiscard]] StudioResult<engine::fx::Unit> initialize(const OrraEngineFeatures& features = {}) {
        if (auto res = core_.initialize(); !res) return res;
        if (features.enableVisuals) {
            visuals_ = std::make_unique<VisualsAndMaterialsStudio>();
            if (auto res = visuals_->initialize(core_.configs()); !res) return res;
        }
        if (features.enableAudio) {
            audio_ = std::make_unique<AudioStudio>();
            if (auto res = audio_->initialize(core_.configs()); !res) return res;
        }
        if (features.enablePhysics) {
            physics_ = std::make_unique<DomainStudioExtensionExample>();
            if (auto res = physics_->initialize(core_.configs()); !res) return res;
        }
        return studioOk<engine::fx::Unit>(engine::fx::Unit{});
    }

    [[nodiscard]] CoreStudio& core() noexcept { return core_; }
    [[nodiscard]] VisualsAndMaterialsStudio* visuals() noexcept { return visuals_.get(); }
    [[nodiscard]] AudioStudio* audio() noexcept { return audio_.get(); }
    [[nodiscard]] DomainStudioExtensionExample* physics() noexcept { return physics_.get(); }
};

} // namespace engine::api
```

---

## 9. Complete Mirrored JSON Schema Reference & Diagnostic Runbook

### 9.1 `Engine/Config/API/core_and_streaming_studio_config.json`

| JSON Key | C++ Field (`CoreAndStreamingStudioConfig`) | Type | Valid Range | Shipped Default |
| :--- | :--- | :---: | :--- | :---: |
| `schema_version` | `schemaVersion` | `uint32_t` | `== 1` | `1` |
| `default_entity_reserve` | `defaultEntityReserve` | `uint32_t` | `[1, 16777216]` | `1024` |
| `default_relocatable_heap_mib` | `defaultRelocatableHeapMiB` | `uint32_t` | `[1, 16384]` | `16` |
| `default_frame_arena_kib` | `defaultFrameArenaKiB` | `uint32_t` | `[16, 1048576]` | `256` |
| `enable_parallel_scheduler` | `enableParallelScheduler` | `bool` | `true \| false` | `true` |
| `enable_all_core_team` | `enableAllCoreTeam` | `bool` | `true \| false` | `true` |
| `enable_streaming_engine` | `enableStreamingEngine` | `bool` | `true \| false` | `true` |
| `enable_save_journal` | `enableSaveJournal` | `bool` | `true \| false` | `true` |
| `enable_delta_store` | `enableDeltaStore` | `bool` | `true \| false` | `true` |
| `enable_replay_recorder` | `enableReplayRecorder` | `bool` | `true \| false` | `true` |
| `enable_encrypted_transport` | `enableEncryptedTransport` | `bool` | `true \| false` | `true` |
| `enable_graph_debugger` | `enableGraphDebugger` | `bool` | `true \| false` | `true` |
| `default_streaming_budget_ms` | `defaultStreamingBudgetMs` | `float` | `[0.05, 100.0]` | `1.5` |
| `default_world_seed` | `defaultWorldSeed` | `uint64_t` | `[0, UINT64_MAX]` | `1337` |

### 9.2 `Engine/Config/API/audio_studio_config.json`

| JSON Key | C++ Field (`AudioStudioConfig`) | Type | Valid Range | Shipped Default |
| :--- | :--- | :---: | :--- | :---: |
| `schema_version` | `schemaVersion` | `uint32_t` | `== 1` | `1` |
| `sample_rate_hz` | `sampleRateHz` | `uint32_t` | `[8000, 192000]` | `48000` |
| `max_rt_block_frames` | `maxRtBlockFrames` | `uint32_t` | `[32, 4096]` | `512` |
| `default_impact_ref_distance_m` | `defaultImpactRefDistanceM` | `float` | `[0.05, 100.0]` | `1.5` |
| `default_impact_max_distance_m` | `defaultImpactMaxDistanceM` | `float` | `[1.0, 5000.0]` | `60.0` |
| `default_impact_rolloff` | `defaultImpactRolloff` | `float` | `[0.0, 10.0]` | `1.0` |
| `default_impact_reverb_send` | `defaultImpactReverbSend` | `float` | `[0.0, 1.0]` | `0.28` |
| `default_impact_characteristic_dim_m` | `defaultImpactCharacteristicDimM` | `float` | `[0.02, 20.0]` | `0.38` |
| `impact_energy_to_volume_scale` | `impactEnergyToVolumeScale` | `float` | `[0.0001, 10.0]` | `0.012` |
| `impact_min_volume` | `impactMinVolume` | `float` | `[0.0, 1.0]` | `0.12` |
| `impact_max_volume` | `impactMaxVolume` | `float` | `[0.05, 4.0]` | `1.0` |
| `default_vocal_duration_sec` | `defaultVocalDurationSec` | `float` | `[0.05, 10.0]` | `0.4` |
| `default_vocal_gain` | `defaultVocalGain` | `float` | `[0.0, 4.0]` | `0.85` |
| `default_vocal_spl_db` | `defaultVocalSplDb` | `float` | `[20.0, 140.0]` | `74.0` |
| `default_impact_spl_db` | `defaultImpactSplDb` | `float` | `[20.0, 150.0]` | `92.0` |
| `enable_convolution_reverb` | `enableConvolutionReverb` | `bool` | `true \| false` | `true` |
| `enable_vocal_synth` | `enableVocalSynth` | `bool` | `true \| false` | `true` |
| `enable_hrtf_ambisonics` | `enableHrtfAmbisonics` | `bool` | `true \| false` | `true` |
| `enable_dynamic_mix` | `enableDynamicMix` | `bool` | `true \| false` | `true` |
| `enable_procedural_foley` | `enableProceduralFoley` | `bool` | `true \| false` | `true` |
| `enable_music_director` | `enableMusicDirector` | `bool` | `true \| false` | `false` |

### 9.3 `Engine/Config/API/visuals_and_materials_studio_config.json`

| JSON Key | C++ Field (`VisualsAndMaterialsStudioConfig`) | Type | Valid Range | Shipped Default |
| :--- | :--- | :---: | :--- | :---: |
| `schema_version` | `schemaVersion` | `uint32_t` | `== 1` | `1` |
| `default_width` | `defaultWidth` | `uint32_t` | `[64, 16384]` | `3840` |
| `default_height` | `defaultHeight` | `uint32_t` | `[64, 16384]` | `2160` |
| `default_tonemapper` | `defaultToneMapper` | `string` | `"agx"`, `"aces2"`, `"aces2_0"`, `"khronos_pbr_neutral"`, `"pbr_neutral"`, `"none"`, `"linear"` | `"agx"` |
| `default_display_target` | `defaultDisplayTarget` | `string` | `"apple_xdr_1600nit"`, `"apple_xdr_edr"`, `"hdr10_1000nit"`, `"hdr10_4000nit"`, `"hlg_rec2020"`, `"dci_p3_theater"`, `"rec709_bt1886"`, `"srgb_iec"` | `"apple_xdr_1600nit"` |
| `default_edr_headroom` | `defaultEdrHeadroom` | `float` | `[1.0, 16.0]` | `4.0` |
| `default_latitude_deg` | `defaultLatitudeDeg` | `float` | `[-90.0, 90.0]` | `51.5` |
| `default_day_of_year` | `defaultDayOfYear` | `float` | `[1.0, 366.0]` | `172.0` |
| `default_solar_hour` | `defaultSolarHour` | `float` | `[0.0, 24.0]` | `16.5` |
| `default_camera_focal_mm` | `defaultCameraFocalMm` | `float` | `[8.0, 1200.0]` | `50.0` |
| `default_camera_fstop` | `defaultCameraFStop` | `float` | `[0.7, 64.0]` | `2.0` |
| `allow_unbounded_materials` | `allowUnboundedMaterials` | `bool` | `true \| false` | `true` |
| `initial_material_reserve` | `initialMaterialReserve` | `uint32_t` | `[16, 1048576]` | `512` |
| `enable_exotic_materials` .. `enable_area_ies_gobo_lights` *(5 optional keys)* | `enableExoticMaterials` .. `enableAreaIesGoboLights` | `bool` | `true \| false` | `false` |
| `enable_orra_shader_ir` .. `enable_tbdr_wave_compaction_ser` *(12 optional OrraShader Waves 1–4D keys)* | `enableOrraShaderIr` .. `enableTbdrWaveCompactionSer` | `bool` | `true \| false` | `false` |

### 9.4 `StudioErrorCode` & `ConfigErrorCode` Diagnostic Runbook

| Error Code | Trigger Condition | Exact Diagnostic Signal & Remediation |
| :--- | :--- | :--- |
| `StudioErrorCode::NotInitialized` | Calling `applyPreset`, `tickStreaming`, `sealSaveEnvelope`, `verifySaveEnvelope`, `initNetworkSession`, `setListener`, `playImpact`, `initializeHardwareRtAcoustics`, or `registerCustomMaterial` prior to `initialize()` / GPU sub-init | Check `isInitialized()`, `isStreamingReady()`, `isHardwareRtAcousticsReady()`, or `saveJournal() != nullptr`. Always check the `StudioResult` returned by `initialize()`. |
| `StudioErrorCode::ConfigFailure` | Any `loadConfig` / `loadConfigBundle` / `PresetLibrary` failure inside studio bootstrap | Inspect `err.configError` (`filePath`, `keyPath`, `line`, `column`) via `err.format()`. Cross-reference the nested `ConfigErrorCode` below. |
| `ConfigErrorCode::FileNotFound` | Mirrored `Engine/Config/<Subdir>/<snake>_config.json` missing or custom root path misconfigured | Verify working directory or pass explicit `configRootOverride` to `CoreStudio::initialize(path)` / `ConfigRegistry(path)`. |
| `ConfigErrorCode::ParseError` | Trailing commas, comments, invalid UTF-8, or malformed RFC 8259 JSON in base or override layer | Fix syntax at reported `line:col` in the layer file or Layer-1 programmatic patch string. |
| `ConfigErrorCode::MissingRequiredKey` | Base JSON omits a required schema field | Restore key from mirrored `Engine/Config/` reference schema. |
| `ConfigErrorCode::UnknownKey` | Base or override JSON contains an unconsumed or misspelled key (`finishStrict()`) | Remove typo or update `fromConfig()` reader if adding a new schema field. |
| `ConfigErrorCode::TypeMismatch` | Passing string/bool where number/uint/object is required (e.g., `"48000"` instead of `48000`) | Match exact JSON scalar type in schema table above. |
| `ConfigErrorCode::RangeViolation` | Numeric value outside `[min, max]` or unrecognized enum string (`default_tonemapper`, `default_display_target`) | Clamp override to documented valid range or exact accepted string alias. |
| `ConfigErrorCode::SchemaVersionMismatch` | `schema_version` does not match `requireSchemaVersion(1u)` | Migrate JSON file to current schema version before deploying override/preset. |
| `StudioErrorCode::AudioFailure` | `SpatialAudioEngine` SPSC command ring full (`setListener` / `playImpact`) or Metal `HardwareRtAcousticsEngine::init` threw | Drain audio blocks via `processRtBlock()` or increase `SpatialAudioEngineConfig` command ring capacity; inspect `MTLDevice` RT support for hardware acoustics. |
| `StudioErrorCode::MaterialFailure` | `registerCustomMaterial` threw (e.g., `allow_unbounded_materials: false` exceeded 256 materials or duplicate UUID) | Keep `"allow_unbounded_materials": true` in `visuals_and_materials_studio_config.json` and leave `CustomMaterialDesc::uuid` empty for deterministic auto-UUID synthesis. |
| `StudioErrorCode::StreamingFailure` / `PersistenceFailure` / `NetworkFailure` | GPU feedback pipeline error, tampered save envelope CRC/HMAC, or invalid ChaCha20 session setup | Verify Metal shader library passed to `initializeStreaming`, match `authKey` between `sealSaveEnvelope` and `verifySaveEnvelope`, and supply 32-byte key + 4-byte salt to `initNetworkSession`. |

### 9.5 `OrraMetal/Engine/Config/API/orra_engine_config.json`

Logical registry path: `"API/OrraEngine"` (`OrraEngineConfig::loadDefaultConfig`, bound by `OrraEngine::initializeStudios()` in `OrraMetal/Engine/API/OrraEngine.hpp`).

| JSON Key | C++ Field (`OrraEngineConfig`) | Type | Valid Range | Shipped Default | Studio Binding & Override Behavior |
| :--- | :--- | :---: | :--- | :---: | :--- |
| `schema_version` | `schemaVersion` | `uint32_t` | `== 1` | `1` | Strict schema check (`requireSchemaVersion(1u)`). |
| `enable_visuals` | `enableVisuals` | `bool` | `true \| false` | `true` | Default-ON gate for `VisualsAndMaterialsStudio`; overridden by `OrraEngineFeatures::enableVisuals` / `Builder::withVisuals()` / `headless()`. |
| `enable_audio` | `enableAudio` | `bool` | `true \| false` | `false` | Zero-cost opt-in gate for `AudioStudio`; overridden by `OrraEngineFeatures::enableAudio` or lazy `enableAudio()`. |
| `enable_physics` | `enablePhysics` | `bool` | `true \| false` | `false` | Zero-cost opt-in gate for `PhysicsStudio`; overridden by `OrraEngineFeatures::enablePhysics` or lazy `enablePhysics()`. |
| `enable_ai` | `enableAi` | `bool` | `true \| false` | `false` | Zero-cost opt-in gate for `AiAndGameplayStudio` (also registers `SensoryCortexSystem` events); overridden by `OrraEngineFeatures::enableAi` or lazy `enableAi()`. |
| `enable_motion_and_bio` | `enableMotionAndBio` | `bool` | `true \| false` | `false` | Zero-cost opt-in gate for `CharacterMotionAndBioStudio`; overridden by `OrraEngineFeatures::enableMotionAndBio` or lazy `enableMotionAndBio()`. |
| `default_fixed_dt_hz` | `defaultFixedDtHz` | `float` | `[1.0, 1000.0]` | `60.0` | Exposed unit-safely via `OrraEngine::defaultFixedDt()` (`Hertz(defaultFixedDtHz).dt()`). |
| `reset_frame_arena_each_tick` | `resetFrameArenaEachTick` | `bool` | `true \| false` | `true` | Automatically invokes `core_.resetFrameArena()` at the start of `OrraEngine::stepFrame()`. |

### 9.6 `OrraMetal/Engine/Config/API/physics_studio_config.json`

Logical registry path: `"API/PhysicsStudio"` (`PhysicsStudioConfig::loadDefaultConfig`, bound by `PhysicsStudio::initialize()` in `OrraMetal/Engine/API/PhysicsStudio.hpp`).

| JSON Key | C++ Field (`PhysicsStudioConfig`) | Type | Valid Range | Shipped Default | Studio Binding & Subsystem Allocation |
| :--- | :--- | :---: | :--- | :---: | :--- |
| `schema_version` | `schemaVersion` | `uint32_t` | `== 1` | `1` | Strict schema check (`requireSchemaVersion(1u)`). |
| `default_body_reserve` | `defaultBodyReserve` | `uint32_t` | `[1, 1000000]` | `256` | Reserves `ParallelPhysicsWorld` and floors `TgsSoftCcdSolverConfig::initialBodyCapacity` + `tgsBodyMeta_` for 0-alloc steady-state stepping. |
| `default_gravity_mps2` | `defaultGravityMps2` | `float` | `[-1000.0, 1000.0]` | `-9.80665` | Converted via `GravityVector::fromSignedZAccelMps2` and propagated to `TgsSoftCcdSolver`, `FeatherstoneArticulationWorld`, `XpbdSoftBodyClothSolver`, `MpmContinuumConfig`, and `ApicFlipLiquidConfig`. |
| `default_substeps` | `defaultSubsteps` | `uint32_t` | `[1, 64]` | `2` | Sets `TgsSoftCcdSolverConfig::substepsPerFrame = max(1u, defaultSubsteps)`. |
| `use_tgs_soft_as_primary` | `useTgsSoftAsPrimary` | `bool` | `true \| false` | `true` | Default solver target in `RigidBodyBuilder::finish()` when neither `.inTgsSolver()` nor `.inParallelSolver()` is specified. |
| `enable_parallel_solver` | `enableParallelSolver` | `bool` | `true \| false` | `true` | Allocates `ParallelPhysicsWorld` (using bundled `Qbvh4Config`) and reserves `defaultBodyReserve`. |
| `enable_tgs_soft_ccd` | `enableTgsSoftCcd` | `bool` | `true \| false` | `true` | Loads `"Physics/Rigid/Frontier/TgsSoftCcdSolver"` and allocates `TgsSoftCcdSolver`. |
| `enable_featherstone` | `enableFeatherstone` | `bool` | `true \| false` | `false` | Loads `"Physics/Rigid/Frontier/FeatherstoneArticulation"` and allocates `FeatherstoneArticulationWorld`. |
| `enable_xpbd_soft_body` | `enableXpbdSoftBody` | `bool` | `true \| false` | `false` | Loads `"Physics/Frontier/XpbdSoftBodyCloth"` and allocates `XpbdSoftBodyClothSolver`. |
| `enable_mpm_continuum` | `enableMpmContinuum` | `bool` | `true \| false` | `false` | Loads `"Physics/Frontier/MpmContinuum"` and allocates `MpmParticleBatch`. |
| `enable_scene_queries` | `enableSceneQueries` | `bool` | `true \| false` | `true` | Loads `"Physics/Collision/Frontier/ScrewCcdAndSceneQueries"` and allocates `SceneQueryWorld` + `CharacterMoveWorkspace`. |
| `enable_gpu_collision` | `enableGpuCollision` | `bool` | `true \| false` | `false` | Loads `"Physics/Collision/Frontier/GpuCollisionPipeline"` into `gpuCollisionCfg_`. |
| `enable_ragdoll` | `enableRagdoll` | `bool` | `true \| false` | `false` | Loads `"Physics/Ragdoll/ArticulatedRagdoll"` and allocates `ArticulatedRigSystem`. |
| `enable_terrain_ik` | `enableTerrainIk` | `bool` | `true \| false` | `false` | Loads `"Physics/IK/TerrainIK"` and allocates `TerrainIkSolver` + `TerrainProbeScene`. |
| `enable_apic_fluids` | `enableApicFluids` | `bool` | `true \| false` | `false` | Loads `"Physics/Fluids/FluidGasCompute"` + `"Physics/Fluids/Frontier/ApicFlipLiquid"` (and binds gravity for GPU runner setup). |
| `enable_surface_liquid_field` .. `enable_mesh_sdf_buoyancy` *(16 additional Frontier keys)* | `enableSurfaceLiquidField` .. `enableMeshSdfBuoyancy` | `bool` | `true \| false` | `false` | Opt-in surface liquid, decay/aging, nested deformation, dents, blast/aero, FFT ocean, sparse VDB, Cosserat/EM, vehicles, ballistics/explosions, anatomical/Euphoria/crowd ragdolls, and polyhedral ship buoyancy. |
| `enable_ipc_barrier_contact` .. `enable_non_euclidean_multi_frame` *(14 optional Waves A–C keys)* | `enableIpcBarrierContact` .. `enableNonEuclideanMultiFrame` | `bool` | `true \| false` | `false` | Zero-cost opt-in FrontierNext Waves A1–A4, B1–B6, and C1–C4 solvers (paired with 8 lazy `#ifdef __OBJC__` Metal GPU runners). |

### 9.7 `OrraMetal/Engine/Config/API/character_motion_and_bio_studio_config.json`

Logical registry path: `"API/CharacterMotionAndBioStudio"` (`CharacterMotionAndBioStudioConfig::loadDefaultConfig`, bound by `CharacterMotionAndBioStudio::initialize()` in `OrraMetal/Engine/API/CharacterMotionAndBioStudio.hpp`).

| JSON Key | C++ Field (`CharacterMotionAndBioStudioConfig`) | Type | Valid Range | Shipped Default | Studio Binding & Subsystem Allocation |
| :--- | :--- | :---: | :--- | :---: | :--- |
| `schema_version` | `schemaVersion` | `uint32_t` | `== 1` | `1` | Strict schema check (`requireSchemaVersion(1u)`). |
| `default_bone_reserve` | `defaultBoneReserve` | `uint32_t` | `[1, 16384]` | `128` | Pre-reserves `poseInertializer_` (`PoseInertializer::reserve`) for 0-alloc pose inertialization. |
| `default_body_mass_kg` | `defaultBodyMassKg` | `float` | `[5.0, 2000.0]` | `54.0` | Passed to `buildHumanAthleticAtlas()` and `PhysiologyExertionSystem::attachToMusculotendonRig()` / `initialize()`. |
| `default_carried_mass_kg` | `defaultCarriedMassKg` | `float` | `[0.0, 500.0]` | `5.0` | Passed to `buildHumanAthleticAtlas()` as carried load separate from body mass. |
| `default_physiology_compartments` | `defaultPhysiologyCompartments` | `uint32_t` | `[1, 4096]` | `48` | Standalone compartment count used by `PhysiologyExertionSystem::initialize()` when `enable_musculotendon_bio == false`. |
| `enable_learned_motion_matching` | `enableLearnedMotionMatching` | `bool` | `true \| false` | `false` | Loads `"Animation/Frontier/LearnedMotionMatching"` and allocates `LearnedMotionNetwork`. |
| `enable_locomotion_warping` | `enableLocomotionWarping` | `bool` | `true \| false` | `true` | Loads `"Animation/Frontier/LocomotionWarping"` and allocates `FootContactLocker`. |
| `enable_crowd_anim_batcher` | `enableCrowdAnimBatcher` | `bool` | `true \| false` | `false` | Loads `"Animation/Frontier/CrowdAnimBatcher"` and allocates `CrowdAnimBatcher`. |
| `enable_control_rig` | `enableControlRig` | `bool` | `true \| false` | `false` | Loads `"Rigging/ControlRig"` and allocates `ControlRigInstance`. |
| `enable_full_body_ik` | `enableFullBodyIk` | `bool` | `true \| false` | `true` | Loads `"Rigging/FullBodyIK"` and allocates `FullBodyIKSolver` + `FullBodyIKWorkspace`. |
| `enable_anatomical_skeleton_rig` | `enableAnatomicalSkeletonRig` | `bool` | `true \| false` | `true` | Loads `"Rigging/Frontier/AnatomicalSkeletonRig"` and allocates `AnatomicalSkeletonRig`. |
| `enable_facial_rig` | `enableFacialRig` | `bool` | `true \| false` | `true` | Loads `"Rigging/Frontier/FacialRigSystem"` and allocates `FacialRigSystem` + pre-sized `FacialControlInput`/`FacialRigOutput` scratch buffers. |
| `enable_musculotendon_bio` | `enableMusculotendonBio` | `bool` | `true \| false` | `true` | Loads `"Biomechanics/MusculotendonAnatomy"` and builds `BuiltAtlasPose` via `buildHumanAthleticAtlas()`. |
| `enable_physiology_exertion` | `enablePhysiologyExertion` | `bool` | `true \| false` | `true` | Loads `"Biomechanics/PhysiologyExertion"` and allocates `PhysiologyExertionSystem` (attached to `atlas_->rig` when enabled). |
| `enable_wireframe_studio` | `enableWireframeStudio` | `bool` | `true \| false` | `false` | Loads `"Tools/AnatomicalWireframeStudio"` and allocates `AnatomicalWireframeStudio`. |

### 9.8 `OrraMetal/Engine/Config/API/ai_and_gameplay_studio_config.json`

Logical registry path: `"API/AiAndGameplayStudio"` (`AiAndGameplayStudioConfig::loadDefaultConfig`, bound by `AiAndGameplayStudio::initialize()` in `OrraMetal/Engine/API/AiAndGameplayStudio.hpp`).

| JSON Key | C++ Field (`AiAndGameplayStudioConfig`) | Type | Valid Range | Shipped Default | Studio Binding & Subsystem Allocation |
| :--- | :--- | :---: | :--- | :---: | :--- |
| `schema_version` | `schemaVersion` | `uint32_t` | `== 1` | `1` | Strict schema check (`requireSchemaVersion(1u)`). |
| `default_agent_reserve` | `defaultAgentReserve` | `uint32_t` | `[1, 1000000]` | `64` | Mapped to `MindFeatures::agentReserve` and used to pre-reserve `CrowdManager`. |
| `default_nav_tiles_x` | `defaultNavTilesX` | `uint32_t` | `[1, 1024]` | `4` | Overrides `DynamicNavMeshConfig::tilesX` when `enable_nav_mesh` or `enable_crowd_steering` is `true`. |
| `default_nav_tiles_y` | `defaultNavTilesY` | `uint32_t` | `[1, 1024]` | `4` | Overrides `DynamicNavMeshConfig::tilesY` when `enable_nav_mesh` or `enable_crowd_steering` is `true`. |
| `default_nav_tile_extent_m` | `defaultNavTileExtentM` | `float` | `[1.0, 1024.0]` | `16.0` | Overrides `DynamicNavMeshConfig::tileExtentM` (metres per tile). |
| `enable_sight` | `enableSight` | `bool` | `true \| false` | `true` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_hearing` | `enableHearing` | `bool` | `true \| false` | `true` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_touch` | `enableTouch` | `bool` | `true \| false` | `false` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_smell` | `enableSmell` | `bool` | `true \| false` | `false` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_taste` | `enableTaste` | `bool` | `true \| false` | `false` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_sensory_cortex` | `enableSensoryCortex` | `bool` | `true \| false` | `true` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_personality` | `enablePersonality` | `bool` | `true \| false` | `true` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_beliefs` | `enableBeliefs` | `bool` | `true \| false` | `false` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_drives` | `enableDrives` | `bool` | `true \| false` | `false` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_relationships` | `enableRelationships` | `bool` | `true \| false` | `false` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_combat_style` | `enableCombatStyle` | `bool` | `true \| false` | `false` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_micro_presence` | `enableMicroPresence` | `bool` | `true \| false` | `false` | Forwarded via `toMindFeatures()` to `CharacterMindComposer`. |
| `enable_squad_director` | `enableSquadDirector` | `bool` | `true \| false` | `false` | Loads `"AI/SquadDirector"` and allocates `SquadDirector`. |
| `enable_social_memory` | `enableSocialMemory` | `bool` | `true \| false` | `false` | Loads `"AI/SocialMemory"` and allocates `SocialMemoryWorld`. |
| `enable_emergent_dialogue` | `enableEmergentDialogue` | `bool` | `true \| false` | `false` | Loads `"AI/Frontier/EmergentDialogueAndCampaignAdaptation"` and allocates `EmergentDialogueSystem`. |
| `enable_campaign_director` | `enableCampaignDirector` | `bool` | `true \| false` | `false` | Shares the dialogue/campaign config load and allocates `CampaignAdaptationDirector`. |
| `enable_choreography` | `enableChoreography` | `bool` | `true \| false` | `false` | Calls `ChoreographyBundleConfig::loadAllFromRegistry` and allocates `EncounterChoreographer`. |
| `enable_nav_mesh` | `enableNavMesh` | `bool` | `true \| false` | `false` | Loads `"Navigation/DynamicNavMesh"`, initializes `NavMeshWorld`, and prepares `NavQueryContext`. |
| `enable_crowd_steering` | `enableCrowdSteering` | `bool` | `true \| false` | `false` | Shares `"Navigation/DynamicNavMesh"` load and allocates/reserves `CrowdManager`. |
| `enable_combat_posture` | `enableCombatPosture` | `bool` | `true \| false` | `true` | Atomically bundles `"Combat/PostureAndClash"` + `"Combat/DamageModel"` and allocates `PostureAndClashSolver`. |
| `enable_gameplay_framework` | `enableGameplayFramework` | `bool` | `true \| false` | `true` | Loads `"Gameplay/GameplayFramework"` and allocates `GameplayTagRegistry`. |
| `enable_ability_system` | `enableAbilitySystem` | `bool` | `true \| false` | `false` | Loads `"Gameplay/AbilitySystem"` and allocates `AbilityCatalog`. |

#### Partial JSON & Programmatic Override Patterns Across All 4 API Configs

All four configs participate in the standard 4-layer `ConfigRegistry` deep-merge pipeline (base mirrored JSON $\to$ `ORRA_CONFIG_OVERRIDES` $\to$ `PresetLibrary` / search roots $\to$ Layer-1 programmatic JSON patch) plus in-code override hooks:

```cpp
// 1. Layer-1 compile-time-checked partial JSON overrides (never duplicate full JSON files!):
engine::core::ConfigRegistry reg;
engine::core::setEngineOverrideJsonFor<engine::api::OrraEngineConfig>(
    reg, R"({"enable_physics": true, "default_fixed_dt_hz": 120.0})" );
engine::core::setEngineOverrideJsonFor<engine::api::PhysicsStudioConfig>(
    reg, R"({"default_body_reserve": 1024, "enable_featherstone": true})" );
engine::core::setEngineOverrideJsonFor<engine::api::CharacterMotionAndBioStudioConfig>(
    reg, R"({"default_body_mass_kg": 58.0, "enable_control_rig": true})" );
engine::core::setEngineOverrideJsonFor<engine::api::AiAndGameplayStudioConfig>(
    reg, R"({"default_agent_reserve": 256, "enable_squad_director": true, "enable_nav_mesh": true})" );

// 2. Fluent Builder overrides (takes precedence over orra_engine_config.json toggles) + lazy orchestrators:
engine::api::OrraEngine eng;
auto ok = engine::api::OrraEngine::builder()
              .withConfigRegistry( reg )
              .fullStudio()
              .build( eng );
if ( ok ) {
    auto fields = eng.enablePhysicalFieldBus();
    auto camTrk = eng.enableCameraTrackAutomation();
    auto lgtTrk = eng.enableLightingTrackAutomation();
    auto dir    = eng.enableUniversalAutomation();
    (void)fields; (void)camTrk; (void)lgtTrk; (void)dir;
}
```

---

## 10. Direct Subsystem Escape Hatches & Thread-Affinity Architecture

A core principle of OrraMetal's Studio Facade design is **zero lock-in**: high-level methods eliminate boilerplate and unit/enum traps, while every underlying regular and frontier system remains reachable via zero-overhead reference accessors for advanced custom pipelines, tooling, or GPU encoding.

### 10.1 Studio Execution & Thread-Affinity Flow

```mermaid
flowchart LR
    subgraph Startup["Startup / Config Reload Thread (Serialized)"]
        CfgInit["ConfigRegistry + PresetLibrary::applyStack"]
        StudioInit["CoreStudio / VisualsStudio / AudioStudio initialize()"]
        MatReg["VisualsAndMaterialsStudio::registerCustomMaterial (>256)"]
        CfgInit --> StudioInit --> MatReg
    end

    subgraph SimMain["Simulation / Frame Thread (Multi-Rate SystemScheduler)"]
        ECS["CoreStudio::spawnEntity / registry() / advance(Seconds)"]
        HTN["UnifiedHtnWorldState + syncCortexToWorldState()"]
        AudioCmd["AudioStudio::setListener / playImpact / setMixSnapshot (Lock-Free SPSC Push)"]
        VisUniforms["VisualsStudio::buildPostCompositeUniforms / buildHdrGradingUniforms / MotionVectorAdapter"]
        StreamTick["CoreStudio::tickStreaming(Pos3Meters, Vel3Mps) (ObjC++ Metal)"]
        ECS --> HTN --> AudioCmd --> VisUniforms --> StreamTick
    end

    subgraph ParallelCPU["AllCoreTeam Worker Pool (6 Super + 12 Perf Cores)"]
        ParFor["CoreStudio::parallelFor (parallelForDeterministic)"]
        Waves["SystemScheduler Conflict-Free Parallel Waves"]
        ECS --> ParFor
        ECS --> Waves
    end

    subgraph HardRT["CoreAudio / AUHAL Real-Time Thread (0 Locks, 0 Heap Allocs)"]
        RTBlock["AudioStudio::processRtBlock(outL, outR, frames)"]
        AudioCmd -. "Lock-Free SPSC Ring (Acquire/Release)" .-> RTBlock
    end
```

### 10.2 Complete Direct Accessor Matrix Across All Three Lane-1 Studios

| Studio | Direct Runtime Accessor | Returned Underlying Type | Thread Safety / Calling Context |
| :--- | :--- | :--- | :--- |
| **`CoreStudio`** | `configs()` | `engine::core::ConfigRegistry&` | Startup / main thread (`tryGet<T>()` lock-free anywhere) |
| **`CoreStudio`** | `registry()` | `engine::ecs::Registry&` | Simulation thread / read-only views in parallel waves |
| **`CoreStudio`** | `events()` | `engine::events::EventBus&` | Lock-free concurrent `publish()` from up to 256 producer threads |
| **`CoreStudio`** | `scheduler()` | `engine::tick::SystemScheduler&` | Simulation thread; fans out conflict-free waves across `AllCoreTeam` |
| **`CoreStudio`** | `allCoreTeam()` | `engine::core::AllCoreTeam&` | Lock-free sub-team leasing safe from any thread / nested call |
| **`CoreStudio`** | `heap()` | `engine::core::RelocatableHeap&` | Main / streaming defragmentation domain |
| **`CoreStudio`** | `frameArena()` | `engine::core::Arena&` | Single-frame bump scratch; call `resetFrameArena()` at frame boundary |
| **`CoreStudio`** | `streaming()` *(`#ifdef __OBJC__`)* | `engine::streaming::ResourceStreamEngine&` | Main / render encoding thread after `initializeStreaming()` |
| **`CoreStudio`** | `saveJournal()` | `engine::persistence::frontier::AtomicSaveJournal*` | Nullable until `initSaveJournal()` succeeds |
| **`CoreStudio`** | `worldDeltaStore()` | `engine::persistence::frontier::StreamingWorldDeltaStore&` | CoW foreground snapshot + async FIFO ticket worker |
| **`CoreStudio`** | `replayRecorder()` | `engine::persistence::frontier::LongReplayRecorder&` | Deterministic simulation thread |
| **`CoreStudio`** | `netTransport()` / `netQuantizer()` | `AuthenticatedTransport&` / `DeltaSnapshotQuantizer&` | Network / replication tick after `initNetworkSession()` |
| **`CoreStudio`** | `graphDebugger()` / `graphStepper()` | `GraphDebugSession&` / `GraphDebugStepper&` | Authoring / live debugger thread after `attachGraphDebugger()` |
| **`AudioStudio`** | `spatial()` | `engine::audio::SpatialAudioEngine&` | Commands via lock-free SPSC; render via RT audio thread |
| **`AudioStudio`** | `propagation()` | `engine::audio::AcousticPropagationEngine&` | Geometry / occlusion update thread |
| **`AudioStudio`** | `hrtf()` / `hoaBus()` | `HrtfAmbisonicsDecoder&` / `DynamicHoaSoundfieldBus&` | RT audio thread / initialization |
| **`AudioStudio`** | `dspGraph()` | `engine::audio::AudioDspGraphInstance&` | Bind compiled graph off-RT; `processBlock` on RT thread |
| **`AudioStudio`** | `scrapeFoley()` / `whooshFoley()` / `rainFoley()` | `ScrapeRollSynthesizer&` / `AeroacousticWhooshSynth&` / `RaindropSurfaceSynth&` | Parameter update from physics; audio render on RT thread |
| **`AudioStudio`** | `mixGraph()` / `musicDirector()` | `DynamicMixGraph&` / `AdaptiveMusicDirector&` | Lock-free parameter trims / RT mix output |
| **`AudioStudio`** | `streamPool()` | `engine::audio::AudioStreamPool&` | Generation-tagged 3-thread-safe streaming decoder pool |
| **`AudioStudio`** | `convolutionReverb()` / `vocalSynth()` | `PartitionedConvolutionEngine&` / `VocalTractSynthesizer&` | Lock-free 3-bank IR swap & biomechanical voice synthesis |
| **`AudioStudio`** | `hardwareRtAcoustics()` *(`#ifdef __OBJC__`)* | `HardwareRtAcousticsEngine&` | Metal RT GPU dispatch after `initializeHardwareRtAcoustics()` |
| **`VisualsAndMaterialsStudio`** | `lightStudio()` | `engine::render::lighting::LightStudio&` | Scene / look-dev thread |
| **`VisualsAndMaterialsStudio`** | `spectralEngine()` | `engine::color::SpectralEngineCpu&` | Spectral material / illuminant evaluation |
| **`VisualsAndMaterialsStudio`** | `cameraDirector()` | `engine::camera::CameraDirector&` | Camera / lens / film stock state |
| **`VisualsAndMaterialsStudio`** | `materials()` / `substrateMaterials()` | `MaterialLibrary&` / `SubstrateMaterialTable&` | Unbounded (`>256`) physical & GPU substrate material tables |
| **`VisualsAndMaterialsStudio`** | `worldPartition()` / `terrainSdf()` / `clouds()` | `WorldPartitionGrid&` / `VolumetricTerrainSdfSystem&` / `NubisCloudSystem&` | World streaming, volumetric terrain SDF & cloud volumes |
| **`VisualsAndMaterialsStudio`** | `*Config()` getters (14 accessors) | `const <Subsystem>Config&` | Immutable loaded snapshots: `hybridReflectionsConfig()`, `aaaShadingConfig()`, `gtaoTemporalConfig()`, `postProcessConfig()`, `skyConfig()`, `softShadowsConfig()`, `radianceCascadesConfig()`, `restirGiConfig()`, `spectralCausticsConfig()`, `colorManagementConfig()`, `hdrGradingConfig()`, `weatheringConfig()`, `thermoPhaseConfig()`, `clusterLodConfig()` |

### 10.3 Default Multi-Rate `EngineFramePlan` (`Engine/Core/Engine.hpp`)

When registering domains into `CoreStudio::scheduler()`, OrraMetal's canonical multi-rate cadence (`EngineFramePlan` mirrored in `Engine/Config/Core/engine_config.json`) provides balanced deterministic rates across Apple Silicon cores:

| Engine Domain | Canonical Rate (`EngineFramePlan`) | Equivalent Period (`Units.hpp`) | `EngineConfig` JSON Key |
| :--- | :---: | :---: | :--- |
| **Rigid Physics** | `120 Hz` | `8.333_ms` (`120.0_Hz.dt()`) | `physics_rigid_hz` |
| **Biomechanical Combat** | `120 Hz` | `8.333_ms` | `combat_hz` |
| **Animation & Terrain IK** | `120 Hz` | `8.333_ms` | `animation_ik_hz` |
| **Visibility & Placement** | `60 Hz` | `16.667_ms` (`60.0_Hz.dt()`) | `visibility_placement_hz` |
| **Fluid & Gas Simulation** | `30 Hz` | `33.333_ms` | `fluid_gas_hz` |
| **HTN & Tactical AI** | `20 Hz` | `50.0_ms` | `htn_ai_hz` |
| **Environment & Weather** | `10 Hz` | `100.0_ms` | `environment_weather_hz` |
| **Streaming & Heap Defrag** | `2 Hz` | `500.0_ms` | `streaming_defrag_hz` |

---

## 11. Verification Contract & Ergonomics Test Suite (`tests/EngineApiErgonomicsTest.mm`)

Every invariant documented in this manual is continuously enforced by `OrraMetal/tests/EngineApiErgonomicsTest.mm`, which runs six comprehensive verification stages with zero mocks or silent fallbacks:

| Test Stage | Exact Contracts Verified |
| :--- | :--- |
| **1. `testUnits()`** | `sizeof == 4` and non-convertibility `static_assert`s; cross-unit `double`-widened comparisons (`1.5_m == 150.0_cm == 1500.0_mm`, `1.0_km == 1000.0_m`, `180.0_deg == pi_rad`); `Seconds::toNanoseconds()`, `60.0_Hz.dt()`; dimensional algebra (`Meters / Seconds -> MetersPerSecond`, `Newtons * Meters -> Joules`, `torqueAt -> NewtonMeters`); `Decibels <-> LinearGain` round-trip; `Pos3Meters <-> Pos3Cm`, `Vel3Mps <-> Vel3Cmps`; `GravityVector::earthStandard()` (`signedMps2() == -9.80665f`, `positiveMagnitudeMps2() == +9.80665f`, `signedCmPerSec2() == -980.665f`); IEEE-754 `strongOrder` (`-0.0_m < +0.0_m`). |
| **2. `testConfigBootstrap()`** | Universal `loadConfig<T>` across both legacy traits-only schemas (`SpatialRingConfig`, `EntityConfig`, `Qbvh4Config`) and modern `T::loadDefaultConfig` schemas (`MemoryConfig`, `AllCoreRuntimeConfig`, `AudioStudioConfig`); `loadConfigPtr<T>` & `getOrLoadConfigPtr<T>` pointer identity; `setEngineOverrideJsonFor<T>` Layer-1 deep merge; `loadConfigBundle<Ts...>` atomic success AND fail-loudly propagation on malformed JSON or `UnknownKey`. |
| **3. `testHtnRelationRegistry()`** | All 4 `static_assert` proofs (`allRangesValidAndDisjoint`, `verifyAllIdsDisjoint`, `verifyUnifiedRangeOwnership`, `verifyCompact64FitsDefaultWorldState`); `UnifiedHtnWorldState` (512 relations) simultaneous facts from Squad (`20..22`), Utility (`30`), Social (`50..53`), and SensoryCortex (`60..64`) via `syncCortexToWorldState` with **zero overwrites**; Compact-64 layout keeping all 21 IDs `< 64` (tail slot `59`); `HtnCustomRelationAllocator` monotonic allocation from `256` to `511` and clean `std::nullopt` on exhaustion. |
| **4. `testCoreAndStreamingStudio()`** | Single-call `CoreStudio::initialize()` loading all 12 core/frontier configs; transactional `applyPresetStack` + `resetPresets()`; fluent `EntityComposer` (`named`, `at(Pos3Meters)` and `at(Pos3Cm)`, `withVelocity`, `withStreamingAnchor`, custom components); `advance(Seconds)` / `stepFrame(Seconds)`; `parallelFor` deterministic summation; `allocFrameScratch<T>` alignment + overflow protection; `AtomicSaveJournal` seal + verify + tamper detection; `AuthenticatedTransport` session setup; `GraphDebugSession` attach/detach. |
| **5. `testAudioStudio()`** | `AudioStudio::initialize()` on shared `ConfigRegistry`; `setListener(Pos3Meters, ...)`, `playImpact(Pos3Meters, StockKind, Joules, ...)`, `triggerExertionBreath`, `setScrapeContact`, `setAeroacousticWhoosh`, `setMixSnapshot(combatFocus / dialogueFocus / stealthFocus)`; **global `operator new` instrumentation proving strictly 0 heap allocations during `processRtBlock()`** with finite non-zero stereo output. |
| **6. `testVisualsAndMaterialsStudio()`** | `VisualsAndMaterialsStudio::initialize()` loading all 25 render/color/camera/material/world configs; synchronized `ToneMapperKind::AgX` (`post.toneMapperMode == 0`, `hdr.dimsAndModes.w == 1`) and `ToneMapperKind::Aces2` (`post.toneMapperMode == 1`, `hdr.dimsAndModes.w == 0`); `DisplayTarget::AppleXDR_1600Nit` propagation (`edrHeadroom == 4.0f` in both uniforms); `MotionVectorAdapter` exact scale & opposite-sign verification (`prevUv = currUv + gtaoUv`, `prevPx = currPx - restirPx`) plus `motionPx16` round-trip; `addStudioLight`, `setSkyTimeOfDay`, `setCameraLens`; registering **320 custom materials** proving unbounded `>256` growth in both `MaterialLibrary` and `SubstrateMaterialTable`. |

### 11.2 Live Apple M5 Max Verification Summary (`tests/FullEngineStudioApiTest.mm`)

Verified live on Apple M5 Max (`-std=c++20 -O3 -Wall -Wextra -Werror`, Foundation + Metal + Accelerate; artifact log `FullEngineStudioApiTest.log`, **6/6 PASS, 0 failures**):

| Suite | Verified Live Result | Covered Contracts |
| :---: | :---: | :--- |
| **1** | **PASS** | Mirrored API Studio configs (`orra_engine_config.json`, `physics_studio_config.json`, `character_motion_and_bio_studio_config.json`, `ai_and_gameplay_studio_config.json`) — bootstrap, partial overrides & negative controls |
| **2** | **PASS** | `OrraEngine` default-ON visuals, headless server opt-out & lazy opt-in studio/orchestrator activation |
| **3** | **PASS** | `PhysicsStudio` opt-in isolation, gravity ballistics, raycasts & 0-alloc steady-state step |
| **4** | **PASS** | `CharacterMindComposer` & `AiAndGameplayStudio` selective senses, collision-free HTN & 0-alloc tick |
| **5** | **PASS** | `CharacterMotionAndBioStudio` biomechanics, facial/shoulder rigs & 0-alloc step |
| **6** | **PASS** | Full `OrraEngine` 6-studio composition & 0-alloc steady-state `stepFrame()` |

---

## 12. Complete 1-to-1 `ConfigBootstrap.hpp` Traits Reference Catalog (All 167 Registered Schemas)

Every schema listed below is forward-declared in `Engine/Core/ConfigBootstrap.hpp` and usable directly with `engine::core::loadConfig<T>(reg)`, `loadConfigPtr<T>(reg)`, `loadConfigBundle<Ts...>(reg)`, `configModulePath<T>()`, and `setEngineOverrideJsonFor<T>(reg, jsonPatch)` after including only that subsystem's header:

| Domain | C++ Config Type (`namespace ::engine::...`) | `ConfigSchemaTraits<T>::kModulePath` |
| :--- | :--- | :--- |
| **AI (23)** | `ai::AiArenaHarnessConfig` | `"AI/AiArenaHarness"` |
| | `ai::ArchetypeBuilderConfig` | `"AI/ArchetypeBuilder"` |
| | `ai::CrowdSteeringConfig` | `"AI/CrowdSteering"` |
| | `ai::EnvironmentalAffordancesConfig` | `"AI/EnvironmentalAffordances"` |
| | `ai::InfluenceMapConfig` | `"AI/InfluenceMap"` |
| | `ai::PacingAndResponseConfig` | `"AI/PacingAndResponse"` |
| | `ai::PerceptionConfig` | `"AI/Perception"` |
| | `ai::SmartObjectsConfig` | `"AI/SmartObjects"` |
| | `ai::SocialMemoryConfig` | `"AI/SocialMemory"` |
| | `ai::SquadDirectorConfig` | `"AI/SquadDirector"` |
| | `ai::TacticalLookaheadConfig` | `"AI/TacticalLookahead"` |
| | `ai::TacticalQueryConfig` | `"AI/TacticalQuery"` |
| | `ai::TinyNeuralAiConfig` | `"AI/TinyNeuralAI"` |
| | `ai::UtilityAdaptiveAiConfig` | `"AI/UtilityAdaptiveAI"` |
| | `ai::htn::TraceConfig` | `"AI/HTN/Trace"` |
| | `ai::htn::WorldStateConfig` | `"AI/HTN/WorldState"` |
| | `ai::senses::HearingSenseConfig` | `"AI/Senses/HearingSense"` |
| | `ai::senses::SensoryCommonConfig` | `"AI/Senses/SensoryCommon"` |
| | `ai::senses::SensoryCortexConfig` | `"AI/Senses/SensoryCortex"` |
| | `ai::senses::SightSenseConfig` | `"AI/Senses/SightSense"` |
| | `ai::senses::SmellSenseConfig` | `"AI/Senses/SmellSense"` |
| | `ai::senses::TasteSenseConfig` | `"AI/Senses/TasteSense"` |
| | `ai::senses::TouchSenseConfig` | `"AI/Senses/TouchSense"` |
| **Animation (7)** | `animation::AnimationRuntimeConfig` | `"Animation/AnimationRuntime"` |
| | `animation::frontier::AnimGraphCompilerConfig` | `"Animation/Frontier/AnimGraphCompiler"` |
| | `animation::frontier::CrowdAnimBatcherConfig` | `"Animation/Frontier/CrowdAnimBatcher"` |
| | `animation::frontier::LearnedMotionMatchingConfig` | `"Animation/Frontier/LearnedMotionMatching"` |
| | `animation::frontier::LocomotionWarpingConfig` | `"Animation/Frontier/LocomotionWarping"` |
| | `animation::frontier::ProceduralAnimationModifiersConfig` | `"Animation/Frontier/ProceduralAnimationModifiers"` |
| | `animation::frontier::SyncedInteractionWarpConfig` | `"Animation/Frontier/SyncedInteractionWarp"` |
| **API (7)** | `api::AiAndGameplayStudioConfig` | `"API/AiAndGameplayStudio"` |
| | `api::AudioStudioConfig` | `"API/AudioStudio"` |
| | `api::CharacterMotionAndBioStudioConfig` | `"API/CharacterMotionAndBioStudio"` |
| | `api::CoreAndStreamingStudioConfig` | `"API/CoreAndStreamingStudio"` |
| | `api::OrraEngineConfig` | `"API/OrraEngine"` |
| | `api::PhysicsStudioConfig` | `"API/PhysicsStudio"` |
| | `api::VisualsAndMaterialsStudioConfig` | `"API/VisualsAndMaterialsStudio"` |
| **Audio (9)** | `audio::AcousticPropagationConfig` | `"Audio/AcousticPropagation"` |
| | `audio::AudioDspGraphConfig` | `"Audio/AudioDspGraph"` |
| | `audio::AudioStreamDecoderConfig` | `"Audio/AudioStreamDecoder"` |
| | `audio::DynamicMixAndMusicConfig` | `"Audio/DynamicMixAndMusic"` |
| | `audio::HrtfAmbisonicsConfig` | `"Audio/HrtfAmbisonics"` |
| | `audio::ProceduralFoleyConfig` | `"Audio/ProceduralFoley"` |
| | `audio::SpatialAudioEngineConfig` | `"Audio/SpatialAudioEngine"` |
| | `audio::frontier::HardwareRtAcousticsConfig` | `"Audio/Frontier/HardwareRtAcoustics"` |
| | `audio::frontier::PartitionedConvolutionAndVocalSynthConfig` | `"Audio/Frontier/PartitionedConvolutionAndVocalSynth"` |
| **Camera / Cinematics / Color (7)** | `camera::CameraDirectorConfig` | `"Camera/CameraDirector"` |
| | `camera::OpticalFiltersAndFilmConfig` | `"Camera/OpticalFiltersAndFilm"` |
| | `camera::PhysicalLensConfig` | `"Camera/PhysicalLens"` |
| | `cinematics::SequencerConfig` | `"Cinematics/Sequencer"` |
| | `color::ColorManagementConfig` | `"Color/ColorManagement"` |
| | `color::HdrDisplayAndGradingConfig` | `"Color/HdrDisplayAndGrading"` |
| | `color::SpectralEngineConfig` | `"Color/SpectralEngine"` |
| **Combat / Cooker (7)** | `combat::ActionTimelineConfig` | `"Combat/ActionTimeline"` |
| | `combat::CombatInspectorConfig` | `"Combat/CombatInspector"` |
| | `combat::DamageModelConfig` | `"Combat/DamageModel"` |
| | `combat::PartBreakSystemConfig` | `"Combat/PartBreakSystem"` |
| | `combat::PostureAndClashConfig` | `"Combat/PostureAndClash"` |
| | `cooker::AssetCookerConfig` | `"Cooker/AssetCooker"` |
| | `cooker::AssetValidatorConfig` | `"Cooker/AssetValidator"` |
| **Core / ECS / Events / Jobs / Tick (10)** | `core::AllCoreRuntimeConfig` | `"Core/AllCoreRuntime"` |
| | `core::EngineConfig` | `"Core/Engine"` |
| | `core::MemoryConfig` | `"Core/Memory"` |
| | `core::PresetLibraryConfig` | `"Core/PresetLibrary"` |
| | `core::SceneConfig` | `"Core/Scene"` |
| | `core::SpatialRingConfig` | `"Core/StaticTileBlob"` |
| | `ecs::EntityConfig` | `"Core/Entity"` |
| | `events::EventBusConfig` | `"Core/EventBus"` |
| | `jobs::JobsConfig` | `"Core/Jobs"` |
| | `tick::SystemSchedulerConfig` | `"Core/SystemScheduler"` |
| **Gameplay / Geometry / Graph / Input (10)** | `gameplay::AbilitySystemConfig` | `"Gameplay/AbilitySystem"` |
| | `gameplay::GameplayFrameworkConfig` | `"Gameplay/GameplayFramework"` |
| | `netsync::DeterministicNetSyncConfig` | `"Gameplay/DeterministicNetSync"` |
| | `geometry::ColliderFitterConfig` | `"Geometry/ColliderFitter"` |
| | `geometry::MeshProcessorConfig` | `"Geometry/MeshProcessor"` |
| | `graph::BlendConfig` | `"Graph/Blend"` |
| | `graph::SpringConfig` | `"Graph/Spring"` |
| | `graph::frontier::NodeGraphDebuggerAndGpuBackendConfig` | `"Graph/Frontier/NodeGraphDebuggerAndGpuBackend"` |
| | `input::InputActionSystemConfig` | `"Input/InputActionSystem"` |
| | `input::frontier::AdaptiveHapticsAndSubframeInputConfig` | `"Input/Frontier/AdaptiveHapticsAndSubframeInput"` |
| **Materials (7)** | `materials::MaterialTraitsConfig` | `"Materials/MaterialTraits"` |
| | `materials::SubstrateMaterialConfig` | `"Materials/SubstrateMaterial"` |
| | `materials::WeatheringFieldConfig` | `"Materials/WeatheringField"` |
| | `materials::frontier::InverseBrdfFitterConfig` | `"Materials/Frontier/InverseBrdfFitter"` |
| | `materials::frontier::ProceduralMicrostructureConfig` | `"Materials/Frontier/ProceduralMicrostructure"` |
| | `materials::frontier::StratifiedInteriorConfig` | `"Materials/Frontier/StratifiedInterior"` |
| | `materials::frontier::ThermomechanicalPhaseConfig` | `"Materials/Frontier/ThermomechanicalPhase"` |
| **Navigation / Network / Persistence (9)** | `navigation::DynamicNavMeshConfig` | `"Navigation/DynamicNavMesh"` |
| | `navigation::frontier::MovingPlatformAndFlowFieldConfig` | `"Navigation/Frontier/MovingPlatformAndFlowField"` |
| | `navigation::frontier::MultiRadiusHpaNavConfig` | `"Navigation/Frontier/MultiRadiusHpaNav"` |
| | `navigation::frontier::VolumetricNavOctreeConfig` | `"Navigation/Frontier/VolumetricNavOctree"` |
| | `network::frontier::EncryptedDeltaReplicationConfig` | `"Network/Frontier/EncryptedDeltaReplication"` |
| | `persistence::SaveReplaySystemConfig` | `"Persistence/SaveReplaySystem"` |
| | `persistence::frontier::AtomicSaveJournalConfig` | `"Persistence/Frontier/AtomicSaveJournal"` |
| | `persistence::frontier::LongReplayDesyncBisectorConfig` | `"Persistence/Frontier/LongReplayDesyncBisector"` |
| | `persistence::frontier::StreamingWorldDeltaStoreConfig` | `"Persistence/Frontier/StreamingWorldDeltaStore"` |
| **Physics (24)** | `physics::collision::GjkEpaConfig` | `"Physics/Collision/GjkEpa"` |
| | `physics::collision::Qbvh4Config` | `"Physics/Collision/QBVH4"` |
| | `physics::deformation::DeformationFieldConfig` | `"Physics/Deformation/DeformationField"` |
| | `physics::deformation::multiscale::NestedDeformationClipmapConfig` | `"Physics/Deformation/MultiScale/NestedDeformationClipmap"` |
| | `physics::deformation::multiscale::SurfaceDentGougeConfig` | `"Physics/Deformation/MultiScale/SurfaceDentGouge"` |
| | `physics::fluids::FluidGasComputeConfig` | `"Physics/Fluids/FluidGasCompute"` |
| | `physics::fluids::frontier::ApicFlipLiquidConfig` | `"Physics/Fluids/Frontier/ApicFlipLiquid"` |
| | `physics::fluids::frontier::OceanSpectrumCouplerConfig` | `"Physics/Fluids/Frontier/OceanSpectrumCoupler"` |
| | `physics::fluids::frontier::SparseFluidVdbConfig` | `"Physics/Fluids/Frontier/SparseFluidVdb"` |
| | `physics::frontier::AeroVortexFieldConfig` | `"Physics/Frontier/AeroVortexField"` |
| | `physics::frontier::MpmContinuumConfig` | `"Physics/Frontier/MpmContinuum"` |
| | `physics::frontier::XpbdSoftBodyClothConfig` | `"Physics/Frontier/XpbdSoftBodyCloth"` |
| | `physics::ik::TerrainIkConfig` | `"Physics/IK/TerrainIK"` |
| | `physics::ragdoll::ArticulatedRagdollConfig` | `"Physics/Ragdoll/ArticulatedRagdoll"` |
| | `physics::ragdoll::frontier::AnatomicalRagdollConstraintsConfig` | `"Physics/Ragdoll/Frontier/AnatomicalRagdollConstraints"` |
| | `physics::ragdoll::frontier::EuphoriaBalanceControllerConfig` | `"Physics/Ragdoll/Frontier/EuphoriaBalanceController"` |
| | `physics::ragdoll::frontier::PoseMatchedGetUpAndCrowdConfig` | `"Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd"` |
| | `physics::rigid::JointsConfig` | `"Physics/Rigid/Joints"` |
| | `physics::rigid::ParallelSolverConfig` | `"Physics/Rigid/ParallelSolver"` |
| | `physics::rigid::frontier::FeatherstoneArticulationConfig` | `"Physics/Rigid/Frontier/FeatherstoneArticulation"` |
| | `physics::rigid::frontier::MeshSdfBuoyancyColliderConfig` | `"Physics/Rigid/Frontier/MeshSdfBuoyancyCollider"` |
| | `physics::rigid::frontier::TgsSoftCcdSolverConfig` | `"Physics/Rigid/Frontier/TgsSoftCcdSolver"` |
| | `physics::thermo::CondensationConfig` | `"Physics/Thermo/Condensation"` |
| | `physics::thermo::LiquidPropertiesConfig` | `"Physics/Thermo/LiquidProperties"` |
| **Remote & Rendering (19)** | `remote::ServerConfig` | `"Remote/Server"` |
| | `render::graph::RenderGraphConfig` | `"Render/Graph/RenderGraph"` |
| | `render::lighting::AreaIesGoboLightsConfig` | `"Render/Lighting/AreaIesGoboLights"` |
| | `render::lighting::LightStudioConfig` | `"Render/Lighting/LightStudio"` |
| | `render::lighting::PhysicalSkyAtmosphereConfig` | `"Render/Lighting/PhysicalSkyAtmosphere"` |
| | `render::lighting::RadianceCascadesConfig` | `"Render/Lighting/RadianceCascades"` |
| | `render::lighting::RestirGiConfig` | `"Render/Lighting/RestirGi"` |
| | `render::lighting::SoftCachedShadowsConfig` | `"Render/Lighting/SoftCachedShadows"` |
| | `render::lighting::SpectralCausticsConfig` | `"Render/Lighting/SpectralCaustics"` |
| | `render::neural::NeuralRadianceCacheConfig` | `"Render/Neural/NeuralRadianceCache"` |
| | `render::neural::NeuralTextureCompressionConfig` | `"Render/Neural/NeuralTextureCompression"` |
| | `render::pbr::ClusteredPbrConfig` | `"Render/PBR/ClusteredPBR"` |
| | `render::post::PostProcessConfig` | `"Render/PostProcess/PostProcess"` |
| | `render::taa::CheckerboardTaaConfig` | `"Render/TAA/CheckerboardTAA"` |
| | `render::visibility::GpuVisibilityConfig` | `"Render/Visibility/GpuVisibility"` |
| | `render::visuals::AaaShadingModelsConfig` | `"Render/Visuals/AaaShadingModels"` |
| | `render::visuals::GtaoAndTemporalVisualsConfig` | `"Render/Visuals/GtaoAndTemporalVisuals"` |
| | `render::visuals::HybridReflectionsConfig` | `"Render/Visuals/HybridReflections"` |
| | `render::wave_optics::GlintPolarizedVrsConfig` | `"Render/WaveOptics/GlintPolarizedVrs"` |
| **Rigging (10)** | `rigging::ControlRigConfig` | `"Rigging/ControlRig"` |
| | `rigging::FullBodyIKConfig` | `"Rigging/FullBodyIK"` |
| | `rigging::RbfCorrectivesConfig` | `"Rigging/RbfCorrectives"` |
| | `rigging::RetargeterConfig` | `"Rigging/Retargeter"` |
| | `rigging::frontier::AnatomicalSkeletonRigConfig` | `"Rigging/Frontier/AnatomicalSkeletonRig"` |
| | `rigging::frontier::AutoRigBuilderConfig` | `"Rigging/Frontier/AutoRigBuilder"` |
| | `rigging::frontier::FacialRigSystemConfig` | `"Rigging/Frontier/FacialRigSystem"` |
| | `rigging::frontier::GpuSkinningAndMicroDeformConfig` | `"Rigging/Frontier/GpuSkinningAndMicroDeform"` |
| | `rigging::frontier::NeuralTissueDeformerConfig` | `"Rigging/Frontier/NeuralTissueDeformer"` |
| | `rigging::frontier::PoweredAnimationRigConfig` | `"Rigging/Frontier/PoweredAnimationRig"` |
| **Streaming / Telemetry / Tools / UI / VFX / World (22)** | `streaming::ResourceStreamEngineConfig` | `"Streaming/ResourceStreamEngine"` |
| | `streaming::ShaderStreamerConfig` | `"Streaming/ShaderPipelineStreamer"` |
| | `streaming::TextureStreamPoolConfig` | `"Streaming/TextureStreamPool"` |
| | `telemetry::ConsoleConfig` | `"Telemetry/Console"` |
| | `telemetry::DebugDrawConfig` | `"Telemetry/DebugDraw"` |
| | `telemetry::ProfilerConfig` | `"Telemetry/Profiler"` |
| | `tools::CharacterWorkbenchConfig` | `"Tools/CharacterWorkbench"` |
| | `tools::modeling::AnatomicalWireframeStudioConfig` | `"Tools/AnatomicalWireframeStudio"` |
| | `tools::modeling::AnimationModelingGraphConfig` | `"Tools/AnimationModelingGraph"` |
| | `ui::UiEngineConfig` | `"UI/UiEngine"` |
| | `ui::frontier::VectorSdfAndBidiUiConfig` | `"UI/Frontier/VectorSdfAndBidiUi"` |
| | `vfx::GpuVfxConfig` | `"VFX/GpuVfx"` |
| | `vfx::frontier::CoupledOitGpuVfxConfig` | `"VFX/Frontier/CoupledOitGpuVfx"` |
| | `world::ClusterLodDagConfig` | `"World/ClusterLodDag"` |
| | `world::WorldPartitionConfig` | `"World/WorldPartition"` |
| | `world::clouds::NubisCloudConfig` | `"World/Clouds/NubisClouds"` |
| | `world::destruction::DestructionSystemConfig` | `"World/Destruction/DestructionSystem"` |
| | `world::gi::VoxelIrradianceConfig` | `"World/GI/VoxelIrradiance"` |
| | `world::placement::ProceduralPlacementConfig` | `"World/Placement/ProceduralPlacement"` |
| | `world::terrain::TerrainClipmapConfig` | `"World/Terrain/TerrainClipmap"` |
| | `world::terrain::volumetric::TerrainSvtAndErosionConfig` | `"World/Terrain/Volumetric/TerrainSvtAndErosion"` |
| | `world::terrain::volumetric::VolumetricTerrainSdfConfig` | `"World/Terrain/Volumetric/VolumetricTerrainSdf"` |
