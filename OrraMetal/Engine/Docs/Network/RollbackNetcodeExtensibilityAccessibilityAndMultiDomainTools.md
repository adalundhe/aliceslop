# Rollback Netcode, Extensibility Core, Accessibility & Haptics, and Multi-Domain Tools Manual

**Navigation:** [Engine Docs Index](../README.md) · [Config & Overrides](../Core/ConfigAndOverrideManual.md) · [Encrypted Delta & Lag Comp](FrontierEncryptedDeltaAndLagComp.md) · [Persistence & Replay](../Persistence/PersistenceReplayAndNetSync.md) · [View-Dependent Streaming](../Streaming/ViewDependentStreaming.md) · [Vector SDF, Bidi & Diegetic UI](../UI/FrontierVectorSdfBidiAndDiegeticUi.md) · [Subframe Input & Adaptive Haptics](../Input/FrontierSubframeAndAdaptiveHaptics.md) · [NodeGraph Debugger & GPU IR](../Graph/FrontierNodeGraphDebuggerAndGpuIr.md) · [Profiler, Debug Draw & Console](../Telemetry/ProfilerDebugDrawAndConsole.md) · [Cooker Bridges & Validation](../Cooker/CookerBridgesAndValidation.md)

---

## 1. Architecture Overview

This manual documents the four **Breadth Tier 4 Networking, Extensibility, Accessibility/Haptics/Diegetic UI, and Multi-Domain Authoring & Telemetry** subsystems in OrraMetal. Every subsystem is header-only C++20 with zero Objective-C or `Game/` dependencies, strict mirrored JSON configuration validated through `engine::core::ConfigRegistry`, explicit error taxonomies, and zero-cost opt-in gating (`enabled = false`).

| Subsystem | Headers | Mirrored JSON Config | Load Key | Namespace |
| :--- | :--- | :--- | :--- | :--- |
| **Rollback Netcode, MMO AOI, CRDT Saves & CDN Portals** | `Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.{h,hpp}` | `Engine/Config/Network/Frontier/rollback_netcode_cloud_and_portal_streaming_config.json` | `"Network/Frontier/RollbackNetcodeCloudAndPortalStreaming"` | `engine::network::frontier` |
| **Cross-Platform Transcoding, `.orrapatch`, i18n, Reflection & VM** | `Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.{h,hpp}` | `Engine/Config/Core/Extensibility/cross_platform_i18n_reflection_and_scripting_config.json` | `"Core/Extensibility/CrossPlatformI18nReflectionAndScripting"` | `engine::core::extensibility` |
| **Accessibility, AHAP Haptics, Multi-Modal Input & Diegetic/Editor UI** | `Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.{h,hpp}` | `Engine/Config/UI/Frontier/accessibility_haptics_input_and_diegetic_ui_config.json` | `"UI/Frontier/AccessibilityHapticsInputAndDiegeticUi"` | `engine::ui::frontier` |
| **Multi-Domain Graphs, OpenUSD/glTF2/VDB, Fleet Telemetry & Genre Presets** | `Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.{h,hpp}` | `Engine/Config/Tools/Frontier/multi_domain_graphs_open_assets_and_telemetry_config.json` | `"Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry"` | `engine::tools::frontier` |

```mermaid
flowchart TB
    subgraph NET["Network & Streaming (engine::network::frontier)"]
        GGPO["GgpoRollbackEngine + DeterministicPacketChannel"]
        AOI["MmoSpatialAoiGrid + SnapshotInterpolator + RewindHistory"]
        CRDT["CrdtCloudSaveDocument + UgcModManifestVerifier"]
        CDN["CdnPortalWorldStreamer (Velocity Cone + Double-Buffered Portals)"]
    end

    subgraph EXT["Extensibility Core (engine::core::extensibility)"]
        PATCH["TargetProfile + TranscoderPlanner + OrraPatchEngine (.orrapatch)"]
        I18N["LocalizationEngine (BCP-47 / CLDR Plurals / UAX #9 Bidi)"]
        REFL["Zero-Macro C++20 Reflect + JSON/Binary + Structural Diff"]
        VM["SandboxedScriptVm (Gas-Metered 16-Reg Bytecode + Capabilities)"]
    end

    subgraph UI["Accessibility, Haptics, Input & UI (engine::ui::frontier)"]
        A11Y["AccessibilitySuite (WCAG 2.1 / VoiceOver Tree / Captions / Sound Radar)"]
        HAPT["HapticsAndTriggerSynth (AHAP JSON + DualSense Force Curves)"]
        INP["MultiModalInputEngine (KBM / Pad / Gyro / Touch / Wheel / HOTAS)"]
        DIEG["DiegeticUiWorld (3D Raycast) + Immediate Dock / Inspector / Graph UI"]
    end

    subgraph TOOLS["Multi-Domain Tools & Telemetry (engine::tools::frontier)"]
        GRAPH["6-Dialect NodeGraph Compiler (Shader / Audio / VFX / Anim / Quest / PCG)"]
        IO["OpenUSD (.usda) + glTF 2.0 (.glb) + SparseVdbGrid (.ovdb)"]
        TELEM["HdrLatencyHistogram + SpatialHeatmapAggregator + Regression Detector"]
        PRESET["10 Composable GenreStarterPreset Packs"]
    end

    INP -->|"InputT Frame Bundles"| GGPO
    I18N -->|"Localized Strings & Bidi Runs"| A11Y
    REFL -->|"Schema & PropertyMetadata"| DIEG
    CRDT -->|"Verified UGC Mod Scripts"| VM
    PATCH -->|"Delta Chunks (.orrapatch)"| CDN
    DIEG -->|"ImmediateNodeGraphCanvas Edits"| GRAPH
    PRESET -->|"Budgets & Targets"| TELEM
    PRESET -->|"Rollback / Streaming Params"| NET
```

---

## 2. Deterministic GGPO Rollback Netcode, MMO Spatial AOI, CRDT Persistence & CDN Portal Streaming

**Headers:** `Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.h`, `Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp`  
**Config:** `Engine/Config/Network/Frontier/rollback_netcode_cloud_and_portal_streaming_config.json`  
**Unit Test:** `tests/RollbackNetcodeAndStreamingTest.mm`

### 2.1 Zero-Dependency Crypto & Core POD Types

`RollbackNetcodeCloudAndPortalStreaming.h` embeds FIPS 180-4 `Sha256Hasher` / `sha256` / `sha256Pod`, RFC 2104 `hmacSha256`, and 64-bit `fnv1a64` / `fnv1a64Pod` in `namespace crypto_rs`, plus constant-time `Sha256Digest::constantTimeEquals` (`sizeof(Sha256Digest) == 32 B`, `sizeof(RsVec3f) == 12 B`). All fallible operations return `RollbackStreamResult<T>` (`engine::fx::Result<T, RollbackStreamingError>`, 28 explicit error codes from `None` to `RetryBudgetExhausted`).

### 2.2 Four Network & Streaming Pillars

1. **Deterministic GGPO Rollback (`GgpoRollbackEngine<StateT, InputT>` + `DeterministicPacketChannel`):**
   - Stores ring buffers of `StateT` (`state_ring_capacity >= max_rollback_frames + 2`), per-player `InputSlot` status (`Unreceived`, `Predicted`, `Confirmed`), and FNV-1a + SHA-256 `FrameChecksumRecord` history (`checksum_history_frames`).
   - Supports configurable `input_delay_frames`, custom prediction callbacks (`setCustomPredictor`), redundant multi-frame packets (`GgpoInputPacket<InputT, MaxBundle>` via `buildOutgoingPacket` / `ingestIncomingPacket`), frame-advantage stall pacing (`recommendedStallFrames`, `mustWaitForRemoteInput`), and exact rollback + resimulation (`resimulateIfNeeded`, `advanceFrame`) with `verifyConfirmedChecksum` desync detection.
   - `DeterministicPacketChannel<PayloadT>` simulates seeded packet loss, latency, and jitter for deterministic loopback testing.

```mermaid
sequenceDiagram
    participant P0 as "Peer 0 (GgpoRollbackEngine)"
    participant Net as "DeterministicPacketChannel (Loss/Jitter)"
    participant P1 as "Peer 1 (GgpoRollbackEngine)"

    P0->>P0: submitLocalInput(in0) and advanceFrame(simStep)
    P0->>Net: buildOutgoingPacket() (redundant bundle + confirmed checksum)
    Net-->>P1: pollReady() delivers delayed remote input for frame F-k
    P1->>P1: ingestIncomingPacket() detects misprediction at F-k
    P1->>P1: resimulateIfNeeded(simStep) restores state[F-k] and replays F-k..F
    P1->>P1: verifyConfirmedChecksum(remote) confirms FNV-1a and SHA-256 match
```

2. **MMO Spatial AOI, Snapshot Interpolation & Rewind Lag Compensation:**
   - `MmoSpatialAoiGrid`: power-of-two spatial hash (`hash_table_buckets`, `cell_size_m`) classifying entities into `Near`, `Mid`, `Far`, and `Culled` tiers (`near_radius_m < mid_radius_m < far_radius_m`) with per-tier send cadences (`near <= mid <= far`), view-cone boost (`view_cone_cos_half_angle`, `view_cone_priority_boost`), starvation age weighting (`starvation_age_weight`), and strict per-tick byte packing (`bandwidth_budget_bytes_per_tick`).
   - `EntitySnapshotInterpolator`: fixed ring (`interpolation_buffer_snapshots`) rendering entities at `renderTimeSec - interpolation_delay_ms`.
   - `LagCompensatedRewindHistory`: stores timestamped `RewindHitboxSample` rings (`rewind_history_samples`) and validates server-authoritative ray hits up to `max_rewind_ms` (`validateRayHit` using analytical `RsAabb3f::rayIntersect`).

3. **Convergent CRDT Cloud Saves & UGC Mod-Pack Verifier:**
   - Strong eventual consistency (commutative, associative, idempotent `merge()`) across `LwwElementRegister<T>`, `PnCounter`, `OrSet` (add-wins observed-remove set with `CrdtDot` tags), unified in `CrdtCloudSaveDocument` with deterministic SHA-256 `stateDigest()`.
   - `UgcModManifestVerifier`: signs/verifies manifests with HMAC-SHA256 (`signManifest`, `computeManifestPayloadHash`), enforces `SemVerConstraint` dependency ranges, rejects missing dependencies, version mismatches, mod conflicts, and cycles, and outputs a deterministic topological `resolvedLoadOrder`.

4. **Predictive CDN Prefetch & Atomic Double-Buffered Portal Swap (`CdnPortalWorldStreamer`):**
   - `planPrefetch(viewerPos, viewerVel, outRequests)` prioritizes world chunks inside the forward velocity cone (`velocity_lookahead_sec`, `velocity_cone_cos_half_angle`, `velocity_cone_radius_m`) and destination chunks behind nearby portals (`portal_preload_distance_m`, `portal_priority_boost`).
   - `ingestHttpRangeResponse` validates `HttpByteRange` bounds, enforces LRU `cache_budget_bytes`, verifies chunk SHA-256 on completion, and tracks retries (`max_chunk_retries`).
   - `preparePortalSwap` -> `commitPortalSwapAtomic` flips the double-buffered active/staged world slot only when every required destination chunk is `VerifiedResident`, guaranteeing zero-hitch atomic swaps (or clean `abortPortalPreload`).

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Preloading : "preparePortalSwap() when chunks queued/fetching"
    Idle --> ReadyToCommit : "preparePortalSwap() when all destination chunks VerifiedResident"
    Preloading --> ReadyToCommit : "Final destination chunk passes SHA-256 verification"
    Preloading --> Aborted : "abortPortalPreload() or RetryBudgetExhausted"
    ReadyToCommit --> Swapped : "commitPortalSwapAtomic() flips activeBufferIndex"
    ReadyToCommit --> Aborted : "abortPortalPreload()"
    Swapped --> Idle : "Next portal transition"
    Aborted --> Idle : "Reset portal staging"
```

### 2.3 Complete Mirrored Config Reference (`rollback_netcode_cloud_and_portal_streaming_config.json`)

| Object / JSON Key | Default | Validated Range & Invariants |
| :--- | :---: | :--- |
| `schema_version` / `enabled` | `1` / `true` | `schema_version == 1`; `enabled == false` skips all allocations. |
| `rollback.max_players` | `4` | `[1, 64]` |
| `rollback.max_rollback_frames` | `16` | `[1, 512]` |
| `rollback.state_ring_capacity` | `64` | `[4, 4096]` and `>= max_rollback_frames + 2` |
| `rollback.input_delay_frames` | `2` | `[0, 32]` |
| `rollback.max_frame_advantage` | `4` | `[1, 64]` |
| `rollback.checksum_history_frames` | `64` | `[4, 4096]` and `>= max_rollback_frames + 2` |
| `rollback.checksum_interval_frames` | `1` | `[1, 64]` |
| `rollback.tick_rate_hz` / `enable_sha256_checksum` | `60.0` / `true` | `[1.0, 1000.0]` / `bool` |
| `mmo_aoi.max_entities` / `hash_table_buckets` | `2048` / `4096` | `>= 1` / power-of-two in `[16, 16777216]` |
| `mmo_aoi.cell_size_m` | `32.0` | `>= 0.5` |
| `mmo_aoi.near_radius_m` / `mmo_aoi.mid_radius_m` / `mmo_aoi.far_radius_m` | `45.0 / 120.0 / 260.0` | `near >= 0.5`, `mid >= 1.0`, `far >= 1.5`, strictly `near < mid < far` |
| `mmo_aoi.near_interval_ticks` / `mmo_aoi.mid_interval_ticks` / `mmo_aoi.far_interval_ticks` | `1 / 3 / 8` | `>= 1` and `near <= mid <= far` |
| `mmo_aoi.bytes_per_entity_near` / `mmo_aoi.bytes_per_entity_mid` / `mmo_aoi.bytes_per_entity_far` | `48 / 32 / 16` | `[4, 65535]` and `near >= mid >= far` |
| `mmo_aoi.bandwidth_budget_bytes_per_tick` | `2048` | `>= 16` and `>= bytes_per_entity_far` |
| `mmo_aoi.view_cone_cos_half_angle` / `priority_boost` | `0.5` / `2.5` | `[-1.0, 1.0]` / `>= 1.0` |
| `mmo_aoi.starvation_age_weight` | `0.75` | `>= 0.0` |
| `mmo_aoi.interpolation_buffer_snapshots` / `delay_ms` | `16` / `60.0` | `[2, 512]` / `[0.0, 2000.0]` |
| `mmo_aoi.rewind_history_samples` / `max_rewind_ms` | `64` / `250.0` | `[2, 1024]` / `[0.0, 2000.0]` |
| `crdt_ugc.max_replicas` / `max_crdt_keys` / `max_or_set_tags_per_element` | `16` / `512` / `32` | `[1, 1024]` / `>= 1` / `>= 1` |
| `crdt_ugc.max_ugc_mods` / `max_dependencies_per_mod` / `max_conflicts_per_mod` | `256` / `32` / `32` | `>= 1` |
| `crdt_ugc.require_manifest_signature` / `enforce_strict_semver` | `true` / `true` | `bool` |
| `portal_streaming.max_chunks` / `max_portals` / `max_prefetch_queue` | `1024` / `64` / `128` | `>= 1` |
| `portal_streaming.http_chunk_range_bytes` | `65536` | `>= 256` |
| `portal_streaming.velocity_lookahead_sec` / `cone_cos_half_angle` / `cone_radius_m` | `3.0` / `0.7` / `96.0` | `>= 0.0` / `[-1.0, 1.0]` / `>= 1.0` |
| `portal_streaming.portal_preload_distance_m` / `portal_priority_boost` | `80.0` / `10.0` | `>= 1.0` / `>= 1.0` |
| `portal_streaming.max_concurrent_fetches` / `max_chunk_retries` | `8` / `3` | `>= 1` / `[0, 32]` |
| `portal_streaming.cache_budget_bytes` | `67108864` | `>= 1024` and `>= http_chunk_range_bytes` |

---

## 3. Cross-Platform Transcoding, `.orrapatch`, Unicode i18n, Zero-Macro Reflection & Gas-Metered Scripting VM

**Headers:** `Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.h`, `Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp`  
**Config:** `Engine/Config/Core/Extensibility/cross_platform_i18n_reflection_and_scripting_config.json`  
**Unit Test:** `tests/CrossPlatformI18nReflectionScriptingTest.mm`

### 3.1 Cross-Platform Target Profiles & `.orrapatch` Rolling-Hash Delta Engine

`getTargetProfile(TargetPlatform)` supplies deterministic compile-time cooking profiles consumed by `TranscoderPlanner::planAsset` / `planBatch`:

| `TargetPlatform` | `profileId` | Graphics / Shader IR | Albedo / Normal / HDR Texture | Music / SFX Audio | Max Tex Dim |
| :--- | :--- | :--- | :--- | :--- | :---: |
| `MacOsAppleSiliconMetal31` | `"macos-arm64-metal3.1"` | `Metal31` / `MetalAir31` | `Astc4x4` / `Astc4x4` / `Rgba16Float` | `Opus` (`192 kbps`) / `Pcm16` | `16384` |
| `IosAstc` | `"ios-arm64-astc"` | `Metal31` / `MetalAir31` | `Astc6x6` / `Astc4x4` / `Rgba16Float` | `AacLc` (`128 kbps`) / `Pcm16` | `4096` |
| `VisionOsAstc` | `"visionos-arm64-astc"` | `Metal31` / `MetalAir31` | `Astc4x4` / `Astc4x4` / `Rgba16Float` | `AacLc` (`160 kbps`) / `Pcm16` | `8192` |
| `LinuxVulkanBc7` | `"linux-x64-vulkan-bc7"` | `Vulkan13` / `SpirV16` | `Bc7` / `Bc5Normal` / `Bc6hHdr` | `Opus` (`192 kbps`) / `Pcm16` | `16384` |
| `WindowsDx12Bc7` | `"windows-x64-dx12-bc7"` | `DirectX12` / `Dxil67` | `Bc7` / `Bc5Normal` / `Bc6hHdr` | `Opus` (`192 kbps`) / `Pcm16` | `16384` |
| `ConsoleGen9` | `"console-gen9"` | `ConsoleProprietary` / `ConsoleShaderBinary` | `Bc7` / `Bc5Normal` / `Bc6hHdr` | `HardwareAdpcm` / `HardwareAdpcm` | `16384` |

**`.orrapatch` Binary Delta Format (`OrraPatchEngine`):**
- Wire layout: `OrraPatchHeader` (`104 B`, magic `'ORRP' = 0x5052524F`, version `1`, `windowBytes`, `opCount`, `sourceSize`, `targetSize`, `payloadBytes`, `sourceSha256`, `targetSha256`) + ULEB128-encoded stream of `CopyFromBase` (`1`) and `InsertLiteral` (`2`) ops + `32 B` patch SHA-256 trailer (`kOrraPatchWireTrailerBytes`).
- `generatePatch(base, target)` indexes rolling hashes (`rolling_window_bytes`, `min_match_bytes >= rolling_window_bytes`, `max_hash_chain_steps`). `applyPatch(base, patch)` verifies patch SHA-256, source SHA-256, copy bounds, and reconstructed target SHA-256.

### 3.2 Unicode i18n/L10n & UAX #9 Bidirectional Text Engine

- **BCP-47 Parsing & Fallback:** `LocaleTag::parse` canonicalizes language-script-region tags; `buildBcp47FallbackChain` strips subtags deterministically up to `max_fallback_chain_length` down to `fallback_locale` (`"en"`).
- **CLDR Plurals (`selectPluralCategory`):** Implements 7 rule sets (`OneFormCjk`, `TwoFormEnglish`, `French`, `SlavicEast`, `SlavicWestPolish`, `ArabicSixForm`, `SlavicSouth`) across all 6 `PluralCategory` forms (`Zero`, `One`, `Two`, `Few`, `Many`, `Other`).
- **Locale Formatting (`LocalizationEngine`):** `translate`, `translatePlural` (named `{placeholder}` interpolation capped by `max_interpolation_placeholders`), `formatInteger`, `formatDecimal`, `formatCurrency` (integer minor units + ISO currency symbols), and `formatDate` (`Iso8601`, `ShortNumeric`, `MediumAbbrev`).
- **UAX #9 Bidirectional Segmentation:** `segmentBidiParagraph(utf8Text, baseDir, maxNestingDepth)` classifies all 20 `BidiClass` categories (including `LRI`/`RLI`/`FSI`/`PDI` isolates and `LRE`/`RLE`/`LRO`/`RLO`/`PDF` overrides up to Unicode spec depth `125`) and outputs tightly packed `BidiRun` structs (`sizeof(BidiRun) == 20 B`).

### 3.3 Zero-Macro C++20 Compile-Time Reflection

Users specialize `template <> struct Reflect<MyType>` with `static constexpr std::string_view typeName` and `static constexpr auto fields()` returning a `std::tuple` of `field<&MyType::member>("name", PropertyMetadata::range(...))`. Zero preprocessor macros are required.

- `forEachField(obj, fn)`, `reflectedFieldCount<T>()`, `schemaHashOf<T>()` (compile-time 64-bit FNV-1a structural hash), `describeSchema<T>()` (`ReflectedTypeSchema` for editor inspectors).
- `toJson<T>` / `fromJson<T>` (respecting `reject_unknown_json_fields`, `max_nesting_depth`, `max_array_elements`, `PropertyMetadata` range checks).
- `toBinary<T>` / `fromBinary<T>` (header magic `'ORRF' = 0x4652524F`, version `1`, exact `schemaHashOf<T>()` validation, trailing-byte rejection).
- `diffReflected<T>(before, after)` producing `std::vector<FieldDiffEntry>` with dot/bracket paths.

### 3.4 Sandboxed Deterministic Gas-Metered Scripting VM

```mermaid
flowchart LR
    B["BytecodeBuilder (Labels / Fixups / 55 Opcodes)"] --> P["VmProgram (16-Byte VmInstruction Stream)"]
    P --> V["SandboxedScriptVm::validateProgram()"]
    V --> E["SandboxedScriptVm::execute(prog, gasLimitOverride)"]
    E -->|"Instruction / Memory / Syscall"| GAS["Gas Meter (OutOfGas Trap)"]
    E -->|"Load / Store"| MEM["Bounded Linear Memory (OutOfBounds Trap)"]
    E -->|"VmOpcode::Syscall"| CAP["VmCapability Bitmask Check (CapabilityDenied Trap)"]
    E -->|"Float ALU"| FIN["IEEE-754 Finite Check (NonFiniteFloat Trap)"]
    E --> RES["VmExecutionResult (Status + 16 Registers + Gas Used)"]
```

- **ISA & Sandbox:** 16 64-bit registers (`kVmRegisterCount = 16`), 55 opcodes (`VmOpcode::Nop` through `Syscall`), fixed `16 B` `VmInstruction`, bounded stack (`max_stack_depth`), bounded call stack (`max_call_depth`), aligned linear memory (`linear_memory_bytes`, multiple of 8 bytes), deterministic gas metering (`instruction_gas_cost`, `memory_op_gas_cost`, `syscall_gas_cost`, `default_gas_limit`), non-finite float trapping (`trap_on_non_finite_float`), and explicit `VmCapability` host-syscall gating (`DeterministicMath`, `ReadWorldQuery`, `EmitTelemetryLog`, `WriteEntityImpulse`, `ReadLocalization`).

### 3.5 Complete Mirrored Config Reference (`cross_platform_i18n_reflection_and_scripting_config.json`)

| Object / JSON Key | Default | Validated Range & Invariants |
| :--- | :---: | :--- |
| `schema_version` / `enabled` | `1` / `true` | `schema_version == 1`; master gate composes via `effective*Config()`. |
| `patcher.enabled` / `verify_sha256` | `true` / `true` | `bool` |
| `patcher.rolling_window_bytes` / `min_match_bytes` | `32` / `32` | `[4, 4096]` / `[4, 65536]` (`min_match_bytes >= rolling_window_bytes`) |
| `patcher.max_hash_chain_steps` / `max_patch_bytes` / `max_patch_target_bytes` | `16` / `67108864` / `268435456` | `[1, 1024]` / `>= 0` (`0` = unlimited) / `[1, 1073741824]` |
| `i18n.enabled` / `default_locale` / `fallback_locale` | `true` / `"en-US"` / `"en"` | Non-empty locale strings. |
| `i18n.max_fallback_chain_length` / `max_interpolation_placeholders` | `8` / `64` | `[1, 32]` / `[1, 1024]` |
| `i18n.bidi_max_nesting_depth` | `125` | `[1, 125]` (Unicode UAX #9 spec ceiling) |
| `reflection.enabled` / `pretty_print_json` / `reject_unknown_json_fields` | `true` / `false` / `true` | `bool` |
| `reflection.max_nesting_depth` / `max_array_elements` | `32` / `65536` | `[1, 128]` / `>= 1` |
| `scripting_vm.enabled` / `trap_on_non_finite_float` | `true` / `true` | `bool` |
| `scripting_vm.default_gas_limit` | `100000` | `>= 1` |
| `scripting_vm.{instruction,memory_op,syscall}_gas_cost` | `1 / 2 / 5` | `[1, 1000]`, `[1, 1000]`, `[1, 10000]` |
| `scripting_vm.linear_memory_bytes` | `65536` | `[64, 67108864]` and `(linear_memory_bytes % 8) == 0` |
| `scripting_vm.max_stack_depth` / `max_call_depth` | `1024` / `64` | `[8, 65536]` / `[1, 4096]` |

---

## 4. Accessibility (WCAG 2.1), CoreHaptics AHAP, Multi-Modal Input, 3D Diegetic UI & Immediate Editor Toolkit

**Headers:** `Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.h`, `Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.hpp`  
**Config:** `Engine/Config/UI/Frontier/accessibility_haptics_input_and_diegetic_ui_config.json`  
**Unit Test:** `tests/AccessibilityHapticsAndDiegeticUiTest.mm`

### 4.1 Shared C++20 / Metal 3.1 ABI POD Structs

`AccessibilityHapticsInputAndDiegeticUi.h` compiles cleanly under both C++20 and Metal 3.1 (`__METAL_VERSION__`) with verified POD sizes:

| POD Struct | `sizeof` (Bytes) | Role |
| :--- | :---: | :--- |
| `UiVec2` / `UiVec3` / `UiRect2D` / `UiRgba` | `8 / 12 / 16 / 16` | Shared UI coordinates, rects, and sRGB RGBA colors. |
| `SoundRadarArcGpu` | `32` | 360-degree directional audio radar arc (`azimuthRad`, `halfSpanRad`, `intensity01`, `distanceMeters`, `category`, `priority`, `speakerId`, `ttlSeconds`). |
| `AccessibilityMetricsSnapshot` | `32` | Live shader/layout accessibility uniforms (`uiScale`, typography spacing, contrast target, feature flags, WCAG level, active radar count). |
| `HapticEnvelopeParams` | `48` | CoreHaptics AHAP transient or ADSR continuous haptic event descriptor. |
| `AdaptiveTriggerProfile` | `48` | DualSense adaptive trigger force-curve spec (`Off`, `WeaponBreakWall`, `BowProgressiveTension`, `EngineVibration`). |
| `AdaptiveTriggerSample` | `16` | Evaluated trigger output (`forceNewtons`, `stiffnessNPerUnit`, `vibrationOffsetN`, `pastBreakWall`). |
| `DiegeticPanelSpec` | `96` | World-space planar or curved cylindrical UI surface (`center`, orthonormal basis, metric dimensions, `cylinderRadiusMeters`, `arcAngleRad`, pixel resolution, readability distance clamping). |
| `DiegeticRayHit` | `48` | Analytical ray-to-panel intersection (`hit`, `widgetId`, `rayT`, `u/v`, `pixelX/Y`, `worldX/Y/Z`, `distanceScale`, `frontFacing`). |

### 4.2 Five Unified UI/Input Subsystems in `AccessibilityHapticsInputAndDiegeticUiEngine`

```mermaid
flowchart LR
    ENG["AccessibilityHapticsInputAndDiegeticUiEngine"]
    A11Y["AccessibilitySuite (WCAG 2.1 / Semantic Tree / Captions & 360 Radar / Motor Assist)"]
    HAP["HapticsAndTriggerSynth (1 kHz Waveform + AHAP JSON + DualSense Curves)"]
    INP["MultiModalInputEngine (6 Device Kinds + Deadzones + Chords/Combos/Buffer)"]
    DIEG["DiegeticUiWorld (Planar & Curved Cylinder Raycast + Distance Readability)"]
    EDIT["Editor Toolkit (ImmediateDockLayout + ImmediatePropertyInspector + ImmediateNodeGraphCanvas)"]

    ENG --> A11Y
    ENG --> HAP
    ENG --> INP
    ENG --> DIEG
    ENG --> EDIT
    A11Y -->|"One-Handed Remap & Motor Assist"| INP
```

1. **Comprehensive Accessibility (`AccessibilitySuite`):**
   - `WcagContrastEngine`: IEC 61966-2-1 sRGB linearization (`0.04045` threshold), alpha compositing (`compositeOver`), WCAG 2.1 relative luminance (`relativeLuminance`), contrast ratio (`verify`), and minimal-perturbation binary-search foreground/background fixer (`autoAdjust`).
   - `SemanticAccessibilityTree`: zero-alloc frame-rebuilt semantic node tree (`9` `SemanticRole`s), modal focus trapping (`setActiveModalDialog`), keyboard traversal (`focusNext`, `focusPrevious`), and polite/assertive VoiceOver live-region announcement ring (`pushAnnouncement` / `popAnnouncement`).
   - `ClosedCaptionAndSoundRadar`: priority-sorted visible caption queue (`caption_max_visible` / `caption_queue_capacity`) plus 360-degree `SoundRadarArcGpu` azimuth projection (`computeAzimuthRad`).
   - Typography/motion/motor accessibility: `setUiScale`, dyslexia spacing multipliers, reduced-motion duration/amplitude filters, left/right one-handed button remapping (`remapOneHandedCode`), debounced `HoldToToggle`, and `RapidTapToHold` pulse generation (`stepMotorAssist`).
2. **CoreHaptics AHAP & Adaptive Triggers (`HapticsAndTriggerSynth`):**
   - Composes transient and ADSR continuous events (`addTransient`, `addContinuous`), synthesizes continuous 1 kHz haptic PCM (`synthesizeWaveform`), exports zero-alloc RFC 8259 CoreHaptics AHAP JSON (`exportAhapJson` / `exportAhapJsonToScratch`), and evaluates DualSense adaptive trigger force curves (`makeWeaponBreakWallProfile`, `makeBowProgressiveTensionProfile`, `makeEngineVibrationProfile`, `evaluateTrigger`).
3. **Multi-Modal Input (`MultiModalInputEngine`):**
   - Ingests `KeyboardMouse`, `Gamepad`, `Gyro` (3D deg/s), `Touch` (`9` `TouchGestureKind`s), `SteeringWheel` (`steering_wheel_max_lock_deg`), and `Hotas` throttle with tactile detent (`hotas_throttle_detent_pos ± hotas_throttle_detent_half_width`).
   - Evaluates radial/axial/scaled-radial deadzones, Linear/Exponential/S-Curve responses, Pressed/Released/Held/Chord/Combo/DoubleTap triggers, combat action buffering (`peekBufferedAction` / `consumeBufferedAction`), conflict scanning (`detectBindingConflicts`), and runtime rebinding (`rebind`).
4. **3D Diegetic UI (`DiegeticUiWorld`):**
   - Analytically intersects world rays with planar quads or concave cylindrical cockpit/HUD panels (`raycastPanel`), computes physical angular-size compensation (`computeDistanceReadabilityScale`), and resolves panel-space pixel hits against registered `DiegeticWidgetRect` elements.
5. **Immediate-Mode Editor Toolkit:**
   - `ImmediateDockLayout`: binary split-tree docking (`kDockLeafTabs`, `kDockSplitHorizontal`, `kDockSplitVertical`) with minimum pane pixel enforcement (`dock_min_pane_size_px`).
   - `ImmediatePropertyInspector`: immediate float/vec3/RGBA/enum/curve field editor with piecewise curve evaluation (`evaluateCurveField`) and hit testing.
   - `ImmediateNodeGraphCanvas`: pan/zoom graph viewport (`zoomAtScreenPoint`, `canvasToScreen`, `screenToCanvas`) with pin and cubic-Bezier edge hit-testing (`hitTestScreen`).

### 4.3 Complete Mirrored Config Reference (`accessibility_haptics_input_and_diegetic_ui_config.json`)

| Group & JSON Keys | Defaults | Validated Ranges & Cross-Field Invariants |
| :--- | :--- | :--- |
| `schema_version`, `enabled` | `1`, `true` | `schema_version == 1` |
| `a11y_max_nodes`, `a11y_announcement_capacity` | `256`, `64` | `>= 4` |
| `wcag_aa_normal_ratio`, `wcag_aa_large_ratio`, `wcag_aaa_normal_ratio`, `wcag_aaa_large_ratio` | `4.5, 3.0, 7.0, 4.5` | `[1.0, 21.0]`; `wcag_aaa_normal_ratio >= wcag_aa_normal_ratio`; `wcag_aaa_large_ratio >= wcag_aa_large_ratio` |
| `ui_scale_min`, `ui_scale_max` | `0.75`, `2.5` | `[0.25, 4.0]` / `[0.5, 8.0]`; strictly `ui_scale_max > ui_scale_min` |
| `dyslexia_line_height_multiplier`, `dyslexia_letter_spacing_em`, `dyslexia_word_spacing_em` | `1.5`, `0.12`, `0.16` | `[1.0, 4.0]`, `[0.0, 1.0]`, `[0.0, 1.0]` |
| `caption_max_visible`, `caption_queue_capacity`, `caption_default_duration_sec`, `caption_min_duration_sec`, `caption_max_duration_sec` | `6, 32, 4.0, 1.0, 15.0` | `caption_max_visible <= caption_queue_capacity`; `min <= default <= max` |
| `sound_radar_max_arcs`, `sound_radar_arc_half_span_deg`, `sound_radar_default_ttl_sec`, `sound_radar_max_distance_m` | `16, 18.0, 1.25, 40.0` | `>= 1`, `[1, 90]`, `[0.05, 30]`, `[0.5, 10000]` |
| `hold_toggle_debounce_ms`, `rapid_tap_to_hold_pulse_hz` | `35.0`, `10.0` | `[0, 1000]`, `[1, 120]` |
| `haptic_sample_rate_hz`, `haptic_max_events`, `haptic_ahap_buffer_bytes` | `1000, 64, 16384` | `[60, 96000]`, `>= 1`, `>= 256` |
| `trigger_max_force_newtons`, `trigger_break_wall_drop_ratio`, `trigger_engine_default_hz` | `14.0, 0.25, 32.0` | `[0.5, 50]`, `[0, 0.95]`, `[1, 250]` |
| `input_max_actions`, `input_max_bindings`, `input_default_deadzone`, `input_hold_threshold_ms`, `input_double_tap_window_ms`, `input_chord_window_ms`, `input_combo_window_ms`, `input_combat_buffer_ms` | `64, 128, 0.15, 350.0, 280.0, 90.0, 400.0, 100.0` | Deadzone `[0, 0.9]`, combat buffer `[0, 1000]`, windows strictly positive. |
| `gyro_sensitivity_scale`, `steering_wheel_max_lock_deg`, `hotas_throttle_detent_pos`, `hotas_throttle_detent_half_width` | `1.0, 900.0, 0.8, 0.03` | `[0.01, 20]`, `[90, 1800]`, `[0.05, 0.95]`, `[0, 0.25]` |
| `diegetic_max_panels`, `diegetic_max_widgets_per_panel`, `diegetic_reference_distance_m`, `diegetic_min_readability_scale`, `diegetic_max_readability_scale` | `16, 64, 1.5, 0.65, 2.5` | `diegetic_max_readability_scale >= diegetic_min_readability_scale` |
| `dock_max_nodes`, `dock_min_pane_size_px`, `inspector_max_fields` | `64, 48.0, 128` | `>= 1`, `[1, 2048]`, `>= 1` |
| `node_graph_max_nodes`, `node_graph_max_edges`, `node_graph_pin_hit_radius_px`, `node_graph_edge_hit_threshold_px`, `node_graph_min_zoom`, `node_graph_max_zoom` | `128, 256, 8.0, 6.0, 0.25, 4.0` | Strictly `node_graph_max_zoom > node_graph_min_zoom` |

---

## 5. Multi-Domain NodeGraph Dialects, OpenUSD / glTF 2.0 / Sparse VDB I/O, Fleet Telemetry & 10 Genre Starter Presets

**Headers:** `Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.h`, `Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.hpp`  
**Config:** `Engine/Config/Tools/Frontier/multi_domain_graphs_open_assets_and_telemetry_config.json`  
**Unit Test:** `tests/MultiDomainGraphsAndTelemetryTest.mm`

### 5.1 Six Multi-Domain NodeGraph Compiler Dialects

`MultiDomainGraph` shares one typed DAG frontend (`compileGraphIr`) with strict pin-type checking (`10` `PinType`s: `Scalar`, `Vec2`, `Vec3`, `Vec4`, `AudioBuffer`, `ParticleStream`, `Pose`, `QuestFlow`, `SpatialField`, `Bool`), cycle detection (`CycleDetected`), and optional dead-node pruning (`enable_dead_node_pruning`), lowering into six domain-specific backends:

```mermaid
flowchart LR
    G["MultiDomainGraph (Typed Nodes & Edges)"] --> IR["compileGraphIr() (Type Check + Topo Sort + Dead-Node Prune)"]
    IR --> D1["compileShaderDialect() -> MSL Fragment Source"]
    IR --> D2["compileAudioDspDialect() -> 28 B AudioBytecodeOp + AudioDspVm"]
    IR --> D3["compileVfxDialect() -> CompiledVfxEmitterDescriptor + Preview Sim"]
    IR --> D4["compileAnimationDialect() -> 24 B AnimEvalStep + evaluateAnimSchedule()"]
    IR --> D5["compileQuestDialect() -> Reachability & Dead-End Trap Report"]
    IR --> D6["compilePcgDialect() -> CompiledPcgPipeline + executePcgScatter()"]
```

### 5.2 Zero-Dependency Open Asset I/O (OpenUSD `.usda`, glTF 2.0 `.glb`, Sparse VDB `.ovdb`)

- **OpenUSD ASCII (`.usda`):** `exportUsda(scene, cfg)` and `parseUsda(usdaText, cfg)` round-trip hierarchical `UsdScene` prims (`Xform`, `Mesh`, `Material`) with transforms, normals, UVs, and PBR parameters under strict `assets.max_*` budgets.
- **Khronos glTF 2.0 (`.gltf` & `.glb`):** `exportGlb` / `parseGlb` and `exportGltfJson` / `parseGltfJson` follow glTF 2.0 Section 4.4 (`GlbFileHeader` `12 B`, magic `0x46546C67`, `GlbChunkHeader` `8 B`, JSON + BIN chunks, base64 data-URI support, bounds-checked accessors, `max_glb_bytes` enforcement).
- **Sparse VDB Volumetric Grid (`SparseVdbGrid`):** OpenVDB-compatible 3-level sparse tree (`8x8x8` `LeafNode` bitmask + packed active values; `4x4x4` `InternalNode` covering `32^3` voxels; constant tiles; `compact()`; `sampleWorldNearest` and `sampleWorldTrilinear`; `exportSparseVdbBinary` / `parseSparseVdbBinary` with `52 B` `SparseVdbBinaryHeader`, magic `"OVDB"`, and payload CRC32).

### 5.3 Fleet-Scale HDR Telemetry, Spatial Heatmaps & Build Regression Detection

- **`HdrLatencyHistogram`:** Log-linear sub-bucket histogram (`kMaxHdrBins = 1024`, configurable `hdr_min_us < hdr_max_us`, `hdr_sub_bucket_bits` in `[2, 5]`), zero-alloc `record(latencyUs)`, lossless fleet `merge(other)`, and `computeSummary()` (`min`, `mean`, `p50`, `p95`, `p99`, `p999`, `max`).
- **`SpatialHeatmapAggregator`:** Open-addressed 2D/3D spatial cell grid (`heatmap_cell_size_m`, `heatmap_max_cells`) tracking frame spikes, draw-call spikes, player death clusters, and stuck-player traps (`HotspotFlags`), outputting ranked `SpatialHotspot` reports plus `exportJson()` and `exportCsv()`.
- **`detectBuildRegression(baseline, candidate, cfg)`:** Compares `BuildTelemetrySnapshot` P95/P99 frame times, mean draw calls, and hotspot counts against `regression_{p95,p99,draw_call}_pct_threshold` once `sampleCount >= regression_min_samples`.

### 5.4 All 10 Composable Genre Starter Presets (`getGenreStarterPreset`, `composeGenrePreset`)

| `GenreId` | Target FPS / Budget | Fixed Sim Hz / Entities | Camera Mode / FOV | Rollback / Streaming |
| :--- | :---: | :---: | :--- | :--- |
| `ActionRpgSoulslike` | `60 fps` (`16.67 ms`) | `120 Hz` / `2,048` | `ThirdPersonOrbit` (`58 deg`) | Rollback off · `250 m` lookahead · RT GI + Vol Fog |
| `TacticalFpsBallistics` | `120 fps` (`8.33 ms`) | `128 Hz` / `4,096` | `FirstPerson` (`74 deg`) | `6`-frame rollback · Subframe ballistics · `16 ms` input buffer |
| `OpenWorldRacing` | `60 fps` (`16.67 ms`) | `240 Hz` / `4,096` | `ChaseCockpit` (`68 deg`) | Origin shift · `1,200 m` lookahead · `64 m` heatmap cell |
| `FlightSpaceSim` | `60 fps` (`16.67 ms`) | `120 Hz` / `8,192` | `SixDofCockpit` (`65 deg`) | Origin shift · `25,000 m` lookahead · `250 km` far plane |
| `CityBuilderRts` | `60 fps` (`16.67 ms`) | `30 Hz` / `131,072` | `TopDownRts` (`42 deg`) | `4,500` draw calls · `1,500 m` lookahead |
| `Cozy2dPlatformer` | `120 fps` (`8.33 ms`) | `120 Hz` / `1,024` | `Ortho2DSide` (`45 deg`) | `800` draw calls · `140 ms` coyote/jump buffer · TAA off |
| `SurvivalHorror` | `60 fps` (`16.67 ms`) | `60 Hz` / `1,024` | `OverShoulder` (`52 deg`) | RT GI + Vol Fog · `128` audio voices · Acoustic occlusion |
| `StylizedCelShadedAdventure` | `60 fps` (`16.67 ms`) | `60 Hz` / `4,096` | `ThirdPersonOrbit` (`60 deg`) | Cel-shading enabled · `4,000 m` view distance |
| `FightingRollbackCompetitive` | `60 fps` (`16.67 ms`) | `60 Hz` / `256` | `Side25DFighting` (`38 deg`) | `8`-frame rollback · `1` substep · TAA off |
| `XrArchitecturalShowcase` | `90 fps` (`11.11 ms`) | `90 Hz` / `2,048` | `StereoXr` (`96 deg`) | Stereo XR + RT GI · `11 ms` input buffer |

### 5.5 Complete Mirrored Config Reference (`multi_domain_graphs_open_assets_and_telemetry_config.json`)

| Object / JSON Key | Default | Validated Range & Invariants |
| :--- | :---: | :--- |
| `schema_version` / `enabled` | `1` / `true` | `schema_version == 1` |
| `graph.max_nodes` / `max_edges` / `max_bytecode_instructions` | `4096` / `8192` / `4096` | `[1, 1048576]`, `[1, 2097152]`, `[1, 1048576]` |
| `graph.max_shader_source_bytes` | `262144` | `>= 256` |
| `graph.enable_dead_node_pruning` / `strict_type_checking` | `true` / `true` | `bool` |
| `graph.audio_sample_rate_hz` / `pcg_default_cell_size_m` | `48000` / `4.0` | `[8000, 384000]` / `[0.05, 10000.0]` |
| `assets.max_vertices` / `max_indices` / `max_scene_nodes` / `max_materials` | `2M` / `6M` / `65536` / `4096` | `[3, 67M]`, `[3, 134M]`, `[1, 1M]`, `[1, 65536]` |
| `assets.max_glb_bytes` / `vdb_default_voxel_size_m` / `vdb_max_leaf_nodes` | `268435456` / `0.25` / `131072` | `>= 64`, `[0.0001, 1000]`, `[1, 16777216]` |
| `telemetry.hdr_min_us` / `hdr_max_us` / `hdr_sub_bucket_bits` | `10.0` / `1000000.0` / `4` | Strictly `hdr_max_us > hdr_min_us`; sub-bucket bits `[2, 5]` |
| `telemetry.heatmap_cell_size_m` / `heatmap_max_cells` | `16.0` / `65536` | `[0.1, 100000]`, `[1, 4194304]` |
| `telemetry.hotspot_frame_time_ms` / `telemetry.hotspot_draw_call_threshold` / `telemetry.hotspot_stuck_events_threshold` | `16.6667` / `2500` / `3` | `[0.1, 10000]`, `[1, 10M]`, `[1, 1M]` |
| `telemetry.regression_p95_pct_threshold` / `telemetry.regression_p99_pct_threshold` / `telemetry.regression_draw_call_pct_threshold` / `telemetry.regression_min_samples` | `5.0 / 8.0 / 10.0` / `32` | `[0.01, 500.0]` / `[1, 10M]` |
| `presets.enforce_strict_validation` / `default_target_fps` / `max_overlay_layers` | `true` / `60` / `16` | `bool` / `[15, 480]` / `[1, 128]` |

---

## 6. Copy-Paste C++20 End-to-End Integration Example

The following C++20 snippet loads all four Tier-4 mirrored configs and runs GGPO rollback + CRDT cloud merge, `.orrapatch` + sandboxed VM execution, WCAG contrast + DualSense trigger evaluation, and Multi-Domain NodeGraph compilation + fleet heatmap telemetry:

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Extensibility/CrossPlatformI18nReflectionAndScripting.hpp"
#include "Engine/Network/Frontier/RollbackNetcodeCloudAndPortalStreaming.hpp"
#include "Engine/Tools/Frontier/MultiDomainGraphsOpenAssetsAndTelemetry.hpp"
#include "Engine/UI/Frontier/AccessibilityHapticsInputAndDiegeticUi.hpp"

#include <array>
#include <span>

struct DemoMatchState { int32_t x = 0; int32_t score = 0; };
struct DemoInput { int8_t moveX = 0; uint8_t buttons = 0u; };

void runTier4SystemsBootstrap( const std::filesystem::path& orraMetalRoot = {} ) {
	engine::core::ConfigRegistry registry( orraMetalRoot );

	// 1. GGPO Rollback + CRDT Cloud Save Sync
	auto netCfg = engine::network::frontier::RollbackNetcodeCloudAndPortalStreamingConfig::loadDefaultConfig( registry );
	if ( !netCfg ) return;
	engine::network::frontier::GgpoRollbackEngine<DemoMatchState, DemoInput> rollback{};
	(void)rollback.initialize( *netCfg.value(), 0u, 2u, DemoMatchState{} );
	(void)rollback.submitLocalInput( DemoInput{ 1, 0u } );
	(void)rollback.advanceFrame( []( DemoMatchState& s, std::span<const DemoInput> inputs, int32_t ) {
		for ( const auto& in : inputs ) s.x += in.moveX;
	} );
	engine::network::frontier::CrdtCloudSaveDocument saveA{}, saveB{};
	saveA.initialize( *netCfg.value() );
	saveB.initialize( *netCfg.value() );
	(void)saveA.incrementCounter( "coins", 0u, 50ull );
	(void)saveB.incrementCounter( "coins", 1u, 25ull );
	saveA.merge( saveB ); // Convergent total = 75

	// 2. .orrapatch Binary Delta + Gas-Metered Sandboxed Scripting VM
	auto extCfg = engine::core::extensibility::CrossPlatformI18nReflectionAndScriptingConfig::loadDefaultConfig( registry );
	if ( !extCfg ) return;
	engine::core::extensibility::OrraPatchEngine patcher( extCfg.value()->effectivePatcherConfig() );
	const std::array<uint8_t, 40> baseBlob{};
	std::array<uint8_t, 40> targetBlob{};
	targetBlob[39] = 0x7Fu;
	auto patchRes = patcher.generatePatch( baseBlob, targetBlob );
	if ( patchRes ) {
		auto rebuilt = patcher.applyPatch( baseBlob, patchRes.value().patchBytes );
		(void)rebuilt;
	}
	engine::core::extensibility::BytecodeBuilder bc{};
	bc.emitLoadImmI64( 0u, 21 );
	bc.emitAlu( engine::core::extensibility::VmOpcode::AddI64, 0u, 0u, 0u );
	bc.emitHalt();
	if ( auto prog = bc.finish() ) {
		engine::core::extensibility::SandboxedScriptVm vm(
			extCfg.value()->effectiveScriptingVmConfig(),
			engine::core::extensibility::vmCapBits( engine::core::extensibility::VmCapability::DeterministicMath ) );
		auto execRes = vm.execute( *prog ); // r0 == 42
		(void)execRes;
	}

	// 3. WCAG 2.1 Auto-Contrast + DualSense Break-Wall Adaptive Trigger
	auto uiCfg = engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiConfig::loadDefaultConfig( registry );
	if ( !uiCfg ) return;
	engine::ui::frontier::AccessibilityHapticsInputAndDiegeticUiEngine uiEngine{};
	uiEngine.configure( *uiCfg.value() );
	const auto triggerProf = uiEngine.haptics().makeWeaponBreakWallProfile();
	const auto trigSample = engine::ui::frontier::HapticsAndTriggerSynth::evaluateTrigger( triggerProf, 0.58f );
	(void)trigSample;

	// 4. Multi-Domain Shader Dialect Compilation + Fleet Heatmap + Genre Preset
	auto toolsCfg = engine::tools::frontier::MultiDomainGraphsOpenAssetsAndTelemetryConfig::loadDefaultConfig( registry );
	if ( !toolsCfg ) return;
	engine::tools::frontier::MultiDomainGraph matGraph{};
	matGraph.dialect = engine::tools::frontier::GraphDialect::ShaderMaterial;
	matGraph.addNode( 1u, engine::tools::frontier::GraphOp::ConstVec3, { 0.8f, 0.2f, 0.1f } );
	matGraph.addNode( 2u, engine::tools::frontier::GraphOp::ConstScalar, { 0.35f } );
	matGraph.addNode( 3u, engine::tools::frontier::GraphOp::ShaderOutputPbr );
	matGraph.connect( 1u, 0u, 3u, 0u );
	matGraph.connect( 2u, 0u, 3u, 1u );
	auto shaderRes = engine::tools::frontier::compileShaderDialect( matGraph, *toolsCfg.value() );
	(void)shaderRes;

	engine::tools::frontier::SpatialHeatmapAggregator heatmap{};
	heatmap.init( *toolsCfg.value(), false );
	(void)heatmap.recordFrameSample( { 12.0f, 0.0f, -4.0f }, 8.2f, 1100u );
	const auto preset = engine::tools::frontier::getGenreStarterPreset(
		engine::tools::frontier::GenreId::FightingRollbackCompetitive );
	(void)engine::tools::frontier::validateGenrePreset( preset );
}
```

### 6.1 Production Integration Notes & Cookbook Patterns

1. **GGPO Deterministic State & Stall Pacing:** Keep `StateT` strictly trivially copyable (`std::is_trivially_copyable_v<StateT>`) with zero raw pointers or non-deterministic hash maps so `sha256Pod` / `fnv1a64Pod` frame checksums remain bit-exact across peers. Before calling `advanceFrame()`, check `recommendedStallFrames()` and `mustWaitForRemoteInput()` to hold the faster peer at `rollback.max_frame_advantage` (`4` frames) instead of burning through the rollback window (`max_rollback_frames = 16`).
2. **Delta Patching + Zero-Hitch Portal Streaming:** Pair `OrraPatchEngine` (`.orrapatch` with `verify_sha256 = true`) with `CdnPortalWorldStreamer` for live content updates: pre-fetch chunks inside the forward velocity cone (`velocity_lookahead_sec = 3.0 s`), call `preparePortalSwap()`, and only commit `commitPortalSwapAtomic()` once the portal state reaches `ReadyToCommit` (all destination chunks `VerifiedResident`), guaranteeing `0` allocations during the double-buffered active world flip.
3. **Zero-Alloc Accessibility, AHAP Haptics & Combat Buffering:** Rebuild `SemanticAccessibilityTree` inside pre-allocated node storage (`a11y_max_nodes = 256`), call `setActiveModalDialog(dialogId)` while dialogs are open so `focusNext`/`focusPrevious` cannot escape behind the overlay, export CoreHaptics payloads with `exportAhapJsonToScratch()` (reusing `haptic_ahap_buffer_bytes = 16384` with `0` heap allocations), and query `peekBufferedAction()` / `consumeBufferedAction()` within `input_combat_buffer_ms` (`100 ms`) on recovery-to-active combat transitions.
4. **Sparse VDB Compaction, Fleet Telemetry Aggregation & Genre Overlays:** Call `SparseVdbGrid::compact()` after voxel writes to collapse uniform `8x8x8` leaf nodes into constant tiles before `exportSparseVdbBinary()`. Merge per-client `HdrLatencyHistogram` instances losslessly with `merge()` on the telemetry server before calling `detectBuildRegression()`, and compose hybrid genres (e.g., an open-world soulslike with rollback duel arenas) by passing a base `GenreStarterPreset` + partial overlay into `composeGenrePreset()` and asserting `validateGenrePreset()`.

---

## 7. Verification, Live Apple M5 Max Scorecard & Troubleshooting

| Subsystem | Test Target (`OrraMetal/tests/`) | Verified Invariants |
| :--- | :--- | :--- |
| **Rollback Netcode & Portal Streaming** | `RollbackNetcodeAndStreamingTest.mm` | Deterministic GGPO rollback under seeded packet loss/jitter, FNV-1a/SHA-256 desync detection, MMO AOI tier packing & byte budgets, rewind ray-AABB validation, CRDT commutativity/idempotence, HMAC-SHA256 UGC SemVer cycle/conflict rejection, velocity-cone CDN prefetch & atomic portal swap. |
| **Extensibility Core** | `CrossPlatformI18nReflectionScriptingTest.mm` | 6 target profiles & transcode planning, `.orrapatch` round-trip & SHA-256 tamper rejection, BCP-47 fallback chains, 6 CLDR plural sets, UAX #9 bidi runs, zero-macro reflection JSON/binary round-trip & structural diff, sandboxed VM gas/bounds/capability/NaN traps. |
| **Accessibility, Haptics & Diegetic UI** | `AccessibilityHapticsAndDiegeticUiTest.mm` | WCAG 2.1 AA/AAA luminance & auto-adjust, modal VoiceOver tree, caption priority & 360-deg sound radar, motor assist, AHAP JSON export & DualSense trigger profiles, 6-device input routing & conflict detection, planar/cylindrical diegetic raycast, dock/inspector/node-graph UI. |
| **Multi-Domain Graphs, Open Assets & Telemetry** | `MultiDomainGraphsAndTelemetryTest.mm` | All 6 NodeGraph dialects (MSL codegen, Audio DSP VM, VFX preview, Anim blend schedule, Quest dead-end detection, PCG scatter), `.usda`/`.glb`/`.ovdb` round-trips, HDR histogram merge accuracy, spatial hotspot & build regression alerts, all 10 genre presets & overlay composition. |

### 7.1 Live Apple M5 Max Verification Scorecard (Batch 3)

All four Breadth Tier 4 suites were compiled and executed live on Apple M5 Max (macOS arm64, Metal 3.1, pure C++20 syntax checks with no `__OBJC__` and no `Game/` includes, and `0` config mirror / boundary violations). Every metric below is transcribed verbatim from the verification logs.

| Subsystem & Verification Log | Build / Syntax / Lint Gates | Suite Status | Verbatim Measured Metrics & Proofs |
| :--- | :--- | :--- | :--- |
| **Rollback Netcode, MMO AOI, CRDT & CDN Portals** (`batch3_verify/BreadthT4_NetcodeStreaming.log`) | `clang-format` PASS; Pure C++20 standalone & co-included with `EncryptedDeltaReplication.hpp` PASS; Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `RollbackNetcodeAndStreamingTest: 351 checks passed, 0 failed` | GGPO Rollback: `frames=240, p0_rollbacks=99 (maxDepth=4), p1_rollbacks=99 (maxDepth=3), dropped=43+33, reordered=80+85, allocs=0`. MMO AOI & LagComp: `active=120, sent120Ticks=1089, starved=0, allocs=0`. CRDT Cloud Sync & UGC Verifier: `commutativity/associativity/idempotency + 6 tamper/DAG guards`. CDN Prefetch & Atomic Portal Swap: `world 1 -> 2, gen=1, cachedBytes=140000, swapAllocs=0`. |
| **Cross-Platform Transcoding, `.orrapatch`, i18n, Reflection & VM** (`batch3_verify/BreadthT4_CrossPlatformI18nVm.log`) | Pure C++20 syntax PASS; Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `CrossPlatformI18nReflectionScriptingTest: all checks passed.` | `.orrapatch 256KiB+128B edit: patch=279 B (0.10643%), copyOps=2, litOps=1, literalBytes=128`. Reflection `AssetBlueprint wire size: binary=103 B vs compact JSON=306 B`. Verified all 6 target profiles, BCP-47/CLDR/UAX #9 bidi runs, structural diffs, and sandboxed VM gas/bounds/capability/NaN traps. |
| **Accessibility, AHAP Haptics, Multi-Modal Input & Diegetic/Editor UI** (`batch3_verify/BreadthT4_AccessibilityHapticsUi.log`) | Pure C++20 syntax PASS on `.h`, `.hpp`, and co-inclusion (`VectorSdfAndBidiUi.hpp + AccessibilityHapticsInputAndDiegeticUi.hpp`); Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `AccessibilityHapticsAndDiegeticUiTest PASSED (all 10 proof suites, 0 steady-state allocs, 0 NaN/Inf)` | All 10 proof suites verified with `0` steady-state heap allocations and `0 NaN/Inf` across WCAG 2.1 contrast/auto-adjust, modal VoiceOver tree, captions/360-deg radar, motor assist, AHAP JSON + DualSense trigger curves, 6-device input + combat buffer, planar/cylindrical diegetic raycast, and dock/inspector/node-graph UI. |
| **Multi-Domain Graphs, OpenUSD/glTF2/VDB, Fleet Telemetry & Genre Presets** (`batch3_verify/BreadthT4_MultiGraphOpenAssets.log`) | Pure C++20 `-fsyntax-only` PASS; Mirror `checked=272 (Engine=233, Game=39), violations=0`; Boundary `scanned=1978 (Engine=435), parent_includes=0, engine_to_game=0, symbol_leaks=0, hands_off_missing=0` | `ALL MultiDomainGraphsAndTelemetryTest CHECKS PASSED (0 failures).` | Mirrored JSON config, upward/negative overrides & zero-cost disabled path; all `6` Multi-Domain NodeGraph Dialects including live `xcrun metal -std=metal3.1 -Wall -Werror` MSL codegen validation; OpenUSD `.usda`, glTF 2.0 `.gltf/.glb` & Sparse VDB (`18492 B / 1048576 B = 1.76353% dense memory` for `2,621 / 262,144` = `1.00%` active voxels in a `64^3` volume); Fleet HDR latency histogram (`0 allocs`), 2D/3D spatial heatmap & regression detector; all `10` Composable Genre Starter Preset Packs validated & strict JSON verified. |

### 7.2 Troubleshooting & Failure Modes Runbook

| Subsystem & Error / Symptom | Likely Cause | Diagnostic & Remediation |
| :--- | :--- | :--- |
| **`RollbackStreamingError::FrameOutOfWindow` / `DesyncDetected`** | Remote input arrived older than `max_rollback_frames` (`16`), or `StateT` contains uninitialized padding / non-deterministic float order. | Enforce `recommendedStallFrames()` pacing, zero-initialize `StateT` before writing fields, and verify `state_ring_capacity >= max_rollback_frames + 2`. |
| **`RollbackStreamingError::PortalSwapNotReady` / `RangeValidationFailed` / `HashMismatch`** | `commitPortalSwapAtomic()` called while destination chunks are still `Preloading`, HTTP byte range exceeded chunk bounds, or CDN payload corrupted. | Poll portal readiness before commit, validate `HttpByteRange` alignment against `http_chunk_range_bytes`, and inspect `max_chunk_retries` before calling `abortPortalPreload()`. |
| **`PatchErrorCode::SourceHashMismatch` / `PatchHashMismatch` / config reject** | Base blob does not match the patch's `sourceSha256`, patch bytes were truncated/tampered, or config violated `min_match_bytes >= rolling_window_bytes`. | Verify `patcher.verify_sha256` and source build identity; keep `min_match_bytes >= rolling_window_bytes` (`32` default). |
| **`VmStatus::OutOfGas` / `CapabilityDenied` / `NonFiniteFloat` / `OutOfBounds`** | Unbounded script loop exhausted `default_gas_limit`, script invoked a host syscall missing from the VM's `VmCapability` bitmask, float math produced `NaN`/`Inf` with `trap_on_non_finite_float = true`, or memory access crossed `linear_memory_bytes`. | Audit script gas cost (`1`/`2`/`5` per instruction/memory/syscall), grant only the minimum `VmCapability` bits (`DeterministicMath`, `ReadWorldQuery`, `EmitTelemetryLog`, `WriteEntityImpulse`, `ReadLocalization`), and verify `linear_memory_bytes % 8 == 0`. |
| **VoiceOver / keyboard focus escapes an open modal dialog** | Modal node ID was not registered with `SemanticAccessibilityTree::setActiveModalDialog()`, or dialog children were not parented under the modal node. | Call `setActiveModalDialog(modalNodeId)` when opening overlays and clear it on dismissal; confirm all interactive dialog nodes link to the modal subtree. |
| **`DialectGraphError::CycleDetected` / `QuestDeadEndTrap` / `CodegenLimitExceeded`** | Feedback loop in DAG, reachable quest node has no path to any `QuestEnding`, or generated MSL exceeded `graph.max_shader_source_bytes` (`262144 B`). | Inspect the returned error `nodeId` to break graph cycles or wire missing quest endings; split oversized material graphs or raise `max_shader_source_bytes` via project override. |
| **`AssetIoError::ChecksumMismatch` / `InvalidHeader` / `BudgetExceeded`** | Corrupt `.ovdb` payload CRC32, invalid `.glb` magic (`0x46546C67`) / `.ovdb` magic (`"OVDB"`), or mesh/VDB exceeded `assets.max_*` / `vdb_max_leaf_nodes`. | Re-export via `exportGlb` / `exportSparseVdbBinary` (running `compact()` first to minimize leaf count) and check `assets.max_vertices`, `max_glb_bytes`, and `vdb_max_leaf_nodes`. |
| **`detectBuildRegression()` reports no alert despite visible spike** | Sample count in `BuildTelemetrySnapshot` is below `telemetry.regression_min_samples` (`32`), or delta is within `regression_{p95,p99,draw_call}_pct_threshold`. | Accumulate at least `regression_min_samples` frames (or merge fleet histograms via `HdrLatencyHistogram::merge()`) before invoking regression gating in CI. |
