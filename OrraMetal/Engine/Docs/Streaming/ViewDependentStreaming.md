# OrraMetal View-Dependent Streaming Manual (`ViewDependentStreamer`)

> **Domain:** `OrraMetal/Engine/Streaming/` · **Namespace:** `engine::streaming`  
> **Source Files:** `Engine/Streaming/ViewDependentStreamer.{h,hpp,metal}` · **Closed-Loop DAG Bridge:** `Engine/World/ClusterLodDag.{h,hpp,metal}`  
> **Mirrored Config:** `Engine/Config/Streaming/view_dependent_streamer_config.json` (Registry Key: `"Streaming/ViewDependentStreamer"`, `schema_version = 1`, `17` tunable keys)  
> **Curated Presets:** `Engine/Presets/Subsystems/Streaming/{ViewDependent_Lean128MiB, ViewDependent_CinemaTelephoto, ViewDependent_OpenWorldFastTraversal}/`  
> **Verification Suite:** `OrraMetal/tests/ViewDependentStreamingTest.mm` (9 end-to-end GPU/CPU proofs + regression contracts `(a)-(h)`)  
> **Companion Manuals:** [Texture & Asset Streaming](TextureAndAssetStreaming.md) · [Shader Pipeline & PSO Streaming](ShaderPipelineAndPsoStreaming.md) · [World Partition & Cluster-LOD DAG](../World/WorldPartitionAndClusterLodDag.md) · [Config & Partial Overrides](../Core/ConfigAndOverrideManual.md)

`ViewDependentStreamer` is OrraMetal's camera-driven, closed-loop page streaming engine for Apple Silicon UMA. Instead of loading isotropic radial distance rings around the player (wasting half or more of VRAM on geometry behind the camera or occluded behind walls), it scores every registered streaming page against up to **8 concurrent views** (primary camera, telephoto PiP, shadow cascades, reflections, and cinematic cut-prewarm cameras), fuses live GPU feedback from `ClusterLodDag` traversal (`buffer(12)` `pageDemandOut`) and Reversed-Z MIN Hi-Z occlusion tests, enforces topological **Parent-Before-Child** load and **Leaf-Before-Parent** eviction invariants, and backs resident pages inside a hard-budgeted `MTLHeapTypePlacement` pool (`128 MiB` default, `>= 15x` leaner than UE 5.9 Nanite + World Partition).

---

## Table of Contents

1. [Architecture & Closed-Loop Data Flow](#1-architecture--closed-loop-data-flow)
2. [Page Residency State Machine & Topological Invariants](#2-page-residency-state-machine--topological-invariants)
3. [View Classification Decision Tree & Priority Word Encoding](#3-view-classification-decision-tree--priority-word-encoding)
4. [Shared CPU / Metal ABI Reference](#4-shared-cpu--metal-abi-reference)
5. [Core Mechanics Deep Dive](#5-core-mechanics-deep-dive)
   - [5.1 Multi-Asset `RegisteredPageRange` & `baseOffset` Isolation](#51-multi-asset-registeredpagerange--baseoffset-isolation)
   - [5.2 GPU Hi-Z Occlusion Authority](#52-gpu-hi-z-occlusion-authority)
   - [5.3 Whip-Pan `> 90°` Swept Frustum & Linear Velocity Lookahead](#53-whip-pan--90-swept-frustum--linear-velocity-lookahead)
   - [5.4 Bottom-Up Ancestor Prerequisite Elevation](#54-bottom-up-ancestor-prerequisite-elevation)
   - [5.5 `MTLHeapTypePlacement` Budget Enforcement & Hysteresis](#55-mtlheaptypeplacement-budget-enforcement--hysteresis)
   - [5.6 Closed-Loop `ClusterLodDag` Demand Feedback (`b12=pageDemandOut`)](#56-closed-loop-clusterloddag-demand-feedback-b12pagedemandout)
   - [5.7 WorldPartition View-Dependent Cell Classification](#57-worldpartition-view-dependent-cell-classification)
6. [Mirrored Strict JSON Configuration & Curated Presets](#6-mirrored-strict-json-configuration--curated-presets)
7. [Copy-Pasteable C++20 / Objective-C++ / Metal Integration Recipes](#7-copy-pasteable-c20--objective-c--metal-integration-recipes)
8. [Opt-In Footprint, Determinism & Troubleshooting](#8-opt-in-footprint-determinism--troubleshooting)

---

## 1. Architecture & Closed-Loop Data Flow

`ViewDependentStreamer` strictly obeys OrraMetal's **0 B opt-in contract**: default-constructing `ViewDependentStreamer` allocates `0` heap bytes and `0` GPU resources until `initialize(...)` is called. Once initialized, `tick()` runs with **0 steady-state heap allocations** and bit-exact **`1T == 18T` determinism** across `engine::core::allCoreTeam()`.

```mermaid
flowchart LR
    subgraph Views["Active Camera & Prewarm Views (1..8 StreamingViewDesc)"]
        V0["Primary Camera\n(kViewKindPrimary)"]
        V1["Telephoto PiP / Zoom\n(kViewKindTelephotoPip)"]
        V2["Cinematic Cut Prewarm\n(kViewKindCinematicCutPrewarm)"]
        V3["Shadow / Reflection Views\n(kViewKindShadowCascade / Reflection)"]
    end

    subgraph GPU["40-Core Metal Compute Feedback"]
        HIZ["Reversed-Z MIN Hi-Z Pyramid\n(R32Float texture2d)"]
        VDK["evaluateViewDependentDemandKernel\n(ViewDependentStreamer.metal)"]
        DAG["traverseClusterDagKernel\n(ClusterLodDag.metal b12=pageDemandOut)"]
        DBUF["Double-Buffered Shared Demand Table\n(uint32_t per page, atomic_fetch_max)"]
    end

    subgraph CPU["18-Core Deterministic Scheduler (ViewDependentStreamer::tick)"]
        EVAL["1. NEON 4-Wide CPU View Eval\n(skips kViewFlagUseHiZ views if GPU demand ingested)"]
        FUSE["2. Fuse CPU + GPU Demand\n(max per page, latch cleared after consume)"]
        ELEV["3. Reverse-Topo Ancestor Elevation\n(requiredAncestor_ + component-wise max)"]
        EVICT["4. Phase A: Leaf-Before-Parent Eviction\n(hysteresis deadband + minResidencyFrames)"]
        ADMIT["5. Phase B: Parent-Before-Child Load Admission\n(hard vramBudgetBytes + PlacementFreeList + MTLHeap)"]
        HINTS["6. Zero-Alloc Resource Hints\n(ViewTextureHint + ViewPsoPrefetch)"]
    end

    subgraph Targets["Downstream Consumers"]
        DAGR["ClusterLodDagRuntime::syncResidency\n(L1-cached pageResidencyBits)"]
        TEX["TextureStreamPool\n(desiredMipBias hints)"]
        PSO["ShaderPipelineStreamer\n(PSO prefetch queue)"]
        HEAP["MTLHeapTypePlacement\n(MTLStorageModePrivate page buffers)"]
    end

    V0 & V1 & V2 & V3 --> VDK
    HIZ --> VDK
    HIZ --> DAG
    VDK --> DBUF
    DAG -->|"RequiredCutFallback (tier 5)\nPredictive Prefetch (tier 2)"| DBUF

    V0 & V1 & V2 & V3 --> EVAL
    DBUF -->|"ingestGpuPageDemand(span, range)"| FUSE
    EVAL --> FUSE
    FUSE --> ELEV
    ELEV --> EVICT
    EVICT --> ADMIT
    ADMIT --> HINTS

    ADMIT -->|"allocate / release offset"| HEAP
    ADMIT -->|"syncClusterDagResidency(rt, range)"| DAGR
    HINTS --> TEX
    HINTS --> PSO
```

### Closed-Loop Frame Sequence

```mermaid
sequenceDiagram
    participant App as "Game / Render Loop"
    participant DAG as "ClusterLodDagRuntime (GPU)"
    participant VDS as "ViewDependentStreamer (GPU + CPU)"
    participant Heap as "MTLHeapTypePlacement"

    App->>VDS: encodeGpuDemandEval(cmdBuf, views, hiZTex, clear=true)
    App->>DAG: encodeTraversalWithDemand(cmdBuf, uniforms, vds.activeGpuDemandBuffer(), cap, hiZTex, offset)
    Note over DAG: Missing cut children emit Tier 5 (RequiredCutFallback) - <br/>approaching cuts emit Tier 2 (Prefetch) into b12 pageDemandOut
    App->>App: [cmdBuf commit] & readback previous double-buffered slot
    App->>VDS: ingestGpuPageDemand(rangeDemand, range, replaceExisting)
    App->>VDS: tick(views, evaluateCpuViews=true)
    VDS->>VDS: Reverse-topo ancestor elevation + Phase A leaf evictions
    VDS->>Heap: Phase B placement alloc / emergency leaf reclaim (<= vramBudgetBytes)
    VDS->>DAG: syncClusterDagResidency(dagRt, range)
    App->>VDS: requestedTextureHints() / requestedPsoPrefetches()
    App->>VDS: advanceGpuDemandSlot()
```

---

## 2. Page Residency State Machine & Topological Invariants

Every registered page moves through one of four explicit `ViewPageState` values (`Engine/Streaming/ViewDependentStreamer.hpp:102-107`). State transitions are centralized in `transitionToPinned`, `transitionUnloadedToActive`, `completePageLoad`, and `transitionResidentToUnloaded` so `residentChildCount`, `residentBytes_`, and `PlacementFreeList` accounting cannot drift.

```mermaid
stateDiagram-v2
    [*] --> Pinned : "registerPage(kViewPagePinnedRoot) [parent Resident/Pinned & fits budget]"
    [*] --> Unloaded : "registerPage(non-pinned)"

    Unloaded --> Loading : "Phase B admit [asyncLoadMode=true, parent Resident/Pinned, fits I/O & VRAM]"
    Unloaded --> Resident : "Phase B admit [asyncLoadMode=false, parent Resident/Pinned, fits I/O & VRAM]"
    Loading --> Resident : "completePageLoad(pageId)"

    Resident --> Unloaded : "Phase A hysteresis eviction [residentChildCount == 0, age >= minResidencyFrames, tier == Background, err < evictThreshold]"
    Resident --> Unloaded : "Phase B emergency budget reclaim [residentChildCount == 0, strictly lower priority by hysteresisGap]"

    Pinned --> Pinned : "Never evicted (pinned roots / Page 0 stay resident)"
```

### Three Enforced Topological & Safety Invariants (`verifyInvariants()`)

1. **Pinned Roots Never Evict:** Any page flagged with `kViewPagePinnedRoot` (including Page `0` of every registered `ClusterDagAsset`) mounts immediately on `registerPage()` and stays `ViewPageState::Pinned` permanently. If mounting a pinned page fails (insufficient `vramBudgetBytes` or unloaded parent when `enableParentDependencyChain == true`), `registerPage()` rolls back all internal vectors cleanly and returns `ViewStreamerError::CapacityExceeded` or `ViewStreamerError::InvalidParentPage`.
2. **Parent-Before-Child Load:** When `enableParentDependencyChain == true`, a child page cannot transition out of `Unloaded` unless its `parentPageId` is `kViewInvalidParentPage` (`0xFFFFFFFF`) or currently `Resident`/`Pinned`. In `asyncLoadMode == true`, children wait while their parent is `Loading` and admit only after `completePageLoad(parent)` promotes the parent to `Resident`.
3. **Leaf-Before-Parent Evict:** A `Resident` page with `residentChildCount > 0` is strictly ineligible for both routine Phase A eviction and Phase B emergency budget reclamation. Phase A peels leaves iteratively in a loop (`while (peeledAny && evictionsThisFrame < cfg_.maxPageEvictionsPerFrame)`) so newly childless parents can peel cleanly on the same frame if needed.

---

## 3. View Classification Decision Tree & Priority Word Encoding

### 3.1 Sortable 32-Bit Priority Word Layout

Both `ViewDependentStreamer.h` (`viewPackPriorityWord`) and `ClusterLodDag.h` (`dagPackPageDemandWord`) pack demand into the exact same unsigned 32-bit sortable word so `atomic_fetch_max` on the GPU and `std::max` on the CPU automatically preserve the highest-urgency request:

| Bit Range | Width | Field | Constants / Encoding |
|---|---|---|---|
| `[31:29]` | 3 bits | `urgencyTier` (`PageUrgencyTier`) | `0` = `Background`, `1` = `RearSafetyShell`, `2` = `AngularSweepOrVelPrefetch`, `3` = `CutPrewarm`, `4` = `VisibleInFrustum`, `5` = `RequiredCutFallback` |
| `[28:8]` | 21 bits | `quantErrPx` | Fixed-point projected screen error in `1/256 px` units (`[0 .. 8191.996] px`, `kViewPriorityErrMask = 0x1FFFFFu`, `kViewErrFixedScale = 256u`) |
| `[7:0]` | 8 bits | `viewMask` | Bitmask of contributing views (`1u << v`, up to `kViewMaxActiveViews = 8u`) |

Helper functions in `ViewDependentStreamer.h`:
- `viewPackPriorityWord(urgencyTier, screenErrPx, viewMask)` / `viewPackPriorityWordQuantized(urgencyTier, quantErrPx, viewMask)`
- `viewPriorityTier(word)`, `viewPriorityQuantError(word)`, `viewPriorityErrorPx(word)`, `viewPriorityViewMask(word)`
- `viewFloatToHalf(float)` / `viewHalfToFloat(uint16_t)` — uses hardware ARM64 `__fp16` (`FCVT Hn, Sn`) with carry-propagating IEEE-754 software fallback.

### 3.2 Per-View Page Classification Decision Tree

```mermaid
flowchart TD
    START["Evaluate Page vs View v\n(viewWeight > 0)"] --> PIN{"kViewPagePinnedRoot?"}
    PIN -->|"Yes"| TIER5["Seed Tier 5 (RequiredCutFallback)\nquantErr = 0x1FFFFF, mask |= 1"]
    PIN -->|"No"| PROJ["Compute effDist = min(distNow, distPred)\nrawErrPx = projectErrorPx * viewWeight * errScale * teleBoost"]

    PROJ --> CUT{"viewKind ==\nkViewKindCinematicCutPrewarm?"}
    CUT -->|"Yes"| CUTFRUST{"inPrimaryFrustum ||\ninSweptFrustum?"}
    CUTFRUST -->|"Yes"| TIER3["Tier 3 (CutPrewarm)\neffErr = rawErrPx * (1 + saturate(1 - 0.5*cutLeadSec))"]
    CUTFRUST -->|"No"| CUTREAR{"surfaceDistCm <=\nbackShellRadiusCm?"}
    CUTREAR -->|"Yes"| TIER1C["Tier 1 (RearSafetyShell)\neffErr = rawErrPx * 0.5"]
    CUTREAR -->|"No"| TIER0C["Tier 0 (Background)\neffErr = 0"]

    CUT -->|"No"| PRIM{"inPrimaryFrustum\n(6-plane sphere test)?"}
    PRIM -->|"Yes"| HIZ{"kViewFlagUseHiZ &&\nhiZParams.z >= 1 (GPU)?"}
    HIZ -->|"Visible or CPU/off"| TIER4["Tier 4 (VisibleInFrustum)\neffErr = rawErrPx"]
    HIZ -->|"Occluded behind Hi-Z"| HIZREAR{"inRearShell?"}
    HIZREAR -->|"Yes"| TIER1H["Tier 1 (RearSafetyShell)\neffErr = rawErrPx * occludedPriorityScale"]
    HIZREAR -->|"No"| TIER0H["Tier 0 (Background)\neffErr = rawErrPx * occludedPriorityScale"]

    PRIM -->|"No"| SWEPT{"inSweptFrustum\n(sin/cos >90 deg sweep + vel path)?"}
    SWEPT -->|"Yes"| TIER2["Tier 2 (AngularSweepOrVelPrefetch)\neffErr = rawErrPx"]
    SWEPT -->|"No"| REAR{"surfaceDistCm <=\nbackShellRadiusCm?"}
    REAR -->|"Yes"| TIER1["Tier 1 (RearSafetyShell)\neffErr = max(rawErrPx * shellFactor, 1.1 * loadThreshold)"]
    REAR -->|"No"| TIER0["Tier 0 (Background)\nVistaImpostor ? 0.25*rawErrPx : 0"]
```

### 3.3 Load Eligibility Rules (`isDemandLoadWorthy`)

| `PageUrgencyTier` | Value | Load Admission Condition |
|---|---|---|
| `kUrgencyRequiredCutFallback` | `5` | Always load-worthy (resolves active `ClusterLodDag` fallback or pinned root) |
| `kUrgencyVisibleInFrustum` | `4` | `errPx >= loadPriorityThreshold` |
| `kUrgencyCutPrewarm` | `3` | `errPx >= loadPriorityThreshold * prefetchErrorRatio` |
| `kUrgencyAngularSweepOrVelPrefetch` | `2` | `errPx >= loadPriorityThreshold * prefetchErrorRatio` |
| `kUrgencyRearSafetyShell` | `1` | `errPx >= loadPriorityThreshold` |
| `kUrgencyBackground` | `0` | Never admitted for load; eligible for Phase A eviction when `errPx < evictPriorityThreshold` |

---

## 4. Shared CPU / Metal ABI Reference

All GPU-shared structs are verified with compile-time `static_assert` in `Engine/Streaming/ViewDependentStreamer.h` and `Engine/World/ClusterLodDag.h`. Coordinate convention across every struct: **Right-handed Z-up (`+Z` up, `+X` forward, centimetre units)** and **Reversed-Z Metal NDC `[0, 1]` (`near = 1.0`, `far = 0.0`)**.

### 4.1 `StreamingViewDesc` (`288 B`, `alignas(16)`)

| Offset | Size | Field | Type | Semantics |
|---|---|---|---|---|
| `0x000` (0) | 16 B | `positionAndNearCm` | `float4` | `xyz` = camera world position (cm), `w` = `nearPlaneCm` |
| `0x010` (16) | 16 B | `forwardAndProjP11` | `float4` | `xyz` = unit forward, `w` = `projP11` (`1 / tan(fovY / 2) = 2 * focalLengthMm / sensorHeightMm`) |
| `0x020` (32) | 16 B | `rightAndViewportH` | `float4` | `xyz` = unit right, `w` = `viewportHeightPx` |
| `0x030` (48) | 16 B | `upAndWeight` | `float4` | `xyz` = unit up, `w` = `viewWeight` (`<= 0` skips view) |
| `0x040` (64) | 16 B | `linearVelAndCutLead` | `float4` | `xyz` = camera linear velocity (cm/s), `w` = `cutLeadSec` (seconds until cinematic cut) |
| `0x050` (80) | 16 B | `angularVelAndAspect` | `float4` | `xyz` = `(yaw, pitch, roll)` angular velocity (rad/s), `w` = `aspectRatio` (`width / height`) |
| `0x060` (96) | 96 B | `frustumPlanes[6]` | `float4[6]` | Inward-facing world planes (`L, R, B, T, Near, Far`): `dot(p, n) + d + r >= 0` inside |
| `0x0C0` (192) | 64 B | `viewProj` | `float4x4` | World-to-clip Reversed-Z matrix for optional Hi-Z occlusion testing |
| `0x100` (256) | 16 B | `hiZParams` | `float4` | `xy` = Hi-Z dimensions `(w, h)`, `z` = `hiZMipCount`, `w` = `hiZDepthBias` (default `1e-4`) |
| `0x110` (272) | 4 B | `viewKind` | `uint32_t` | `ViewKind`: `0=Primary`, `1=TelephotoPip`, `2=ShadowCascade`, `3=Reflection`, `4=CinematicCutPrewarm` |
| `0x114` (276) | 4 B | `viewFlags` | `uint32_t` | `ViewFlag`: `UseHiZ (1<<0)`, `TelephotoBoost (1<<1)`, `EnableVelocityLead (1<<2)`, `EnableAngularSweep (1<<3)` |
| `0x118` (280) | 4 B | `viewId` | `uint32_t` | Caller-defined view identifier |
| `0x11C` (284) | 4 B | `errorScale` | `float` | Per-view geometric error multiplier (default `1.0`) |

### 4.2 `ViewPageDesc` (`48 B`, `alignas(16)`)

| Offset | Size | Field | Type | Semantics |
|---|---|---|---|---|
| `0x00` (0) | 16 B | `centerRadius` | `float4` | `xyz` = world bounding-sphere center (cm), `w` = radius (cm) |
| `0x10` (16) | 4 B | `parentPageId` | `uint32_t` | Parent global page ID, or `kViewInvalidParentPage` (`0xFFFFFFFF`) for root / Page `0` |
| `0x14` (20) | 4 B | `geometricErrorCm` | `float` | Geometric approximation error resolved by loading this page (cm) |
| `0x18` (24) | 4 B | `byteSize` | `uint32_t` | Resident GPU VRAM footprint in bytes (rounded up to Metal heap alignment on GPU) |
| `0x1C` (28) | 4 B | `zoneOrCellId` | `uint32_t` | `WorldPartition` cell index or streaming zone ID |
| `0x20` (32) | 2 B | `lodLevel` | `uint16_t` | `0` = finest detail; increases toward coarse HLOD / Vista |
| `0x22` (34) | 2 B | `flags` | `uint16_t` | `ViewPageFlag`: `PinnedRoot (1<<0)`, `VistaImpostor (1<<1)`, `CollisionCritical (1<<2)`, `StaticGeometry (1<<3)` |
| `0x24` (36) | 4 B | `firstTextureId` | `uint32_t` | Base texture ID for contiguous texture hint range |
| `0x28` (40) | 2 B | `textureCount` | `uint16_t` | Contiguous texture ID count emitted in `ViewTextureHint` |
| `0x2A` (42) | 2 B | `psoCount` | `uint16_t` | Contiguous PSO ID count emitted in `ViewPsoPrefetch` |
| `0x2C` (44) | 4 B | `firstPsoId` | `uint32_t` | Base PSO ID for contiguous PSO prefetch range |

### 4.3 `ViewDependentUniforms` (`64 B`, `alignas(16)`)

| Offset | Size | Field | Type | Semantics |
|---|---|---|---|---|
| `0x00` (0) | 4 B | `pageCount` | `uint32_t` | Number of registered pages (`pages_.size()`) |
| `0x04` (4) | 4 B | `activeViewCount` | `uint32_t` | Active view count clamped to `kViewMaxActiveViews` (`8`) |
| `0x08` (8) | 4 B | `frameIndex` | `uint32_t` | Monotonic streamer tick counter |
| `0x0C` (12) | 4 B | `flags` | `uint32_t` | Reserved uniform flags (`0`) |
| `0x10` (16) | 4 B | `linearLeadSec` | `float` | Linear camera trajectory lookahead (seconds) |
| `0x14` (20) | 4 B | `angularLeadSec` | `float` | Angular whip-pan sweep lookahead (seconds) |
| `0x18` (24) | 4 B | `guardBandAngleRad` | `float` | Frustum angular guard band (`guard_band_angle_deg * pi / 180`) |
| `0x1C` (28) | 4 B | `backShellRadiusCm` | `float` | Behind-camera safety shell radius (cm) |
| `0x20` (32) | 4 B | `telephotoErrorBoost` | `float` | Narrow-FOV / telephoto error priority boost (`>= 1.0`) |
| `0x24` (36) | 4 B | `telephotoFocalThresholdP11` | `float` | 50 mm full-frame reference `P11 = 2 * 50 / 24 = 4.1667` |
| `0x28` (40) | 4 B | `occludedPriorityScale` | `float` | Error multiplier for Hi-Z occluded pages (`[0.0, 1.0]`) |
| `0x2C` (44) | 4 B | `prefetchErrorRatio` | `float` | Predictive prefetch threshold multiplier (`[0.05, 0.99]`) |
| `0x30` (48) | 4 B | `loadPriorityThreshold` | `float` | Pixel error threshold for load admission |
| `0x34` (52) | 4 B | `evictPriorityThreshold` | `float` | Pixel error threshold for background eviction (`< loadPriorityThreshold`) |
| `0x38` (56) | 8 B | `pad0`, `pad1` | `uint32_t[2]` | 16-byte alignment padding |

### 4.4 `ViewDemandStats` (`32 B`, `alignas(16)`)

| Offset | Field | Meaning |
|---|---|---|
| `0x00` (0) | `evaluatedPages` | Total active page threads dispatched (`tid < u.pageCount`) |
| `0x04` (4) | `visibleFrustumPages` | Pages whose winning tier is `kUrgencyVisibleInFrustum` |
| `0x08` (8) | `cutPrewarmPages` | Pages whose winning tier is `kUrgencyCutPrewarm` |
| `0x0C` (12) | `sweepPrefetchPages` | Pages whose winning tier is `kUrgencyAngularSweepOrVelPrefetch` |
| `0x10` (16) | `rearSafetyShellPages` | Pages whose winning tier is `kUrgencyRearSafetyShell` |
| `0x14` (20) | `hiZAttenuatedPages` | Pages attenuated by GPU Reversed-Z MIN Hi-Z occlusion |
| `0x18` (24) | `pinnedRootPages` | Pages flagged `kViewPagePinnedRoot` |
| `0x1C` (28) | `nonZeroDemandPages` | Pages with `bestTier > Background || bestQuantErr > 0` |

### 4.5 `DagTraversalUniforms` (`320 B`, `alignas(16)`) & Compute Bindings

`ClusterLodDag` shares the demand feedback loop by extending `DagTraversalUniforms` from `304 B` to **`320 B`** with four page-demand fields at bytes `304..319`, enabling `kDagTraverseEmitPageDemand = 1u << 5u`, and binding `pageDemandOut` at compute **`buffer(12)`** in `traverseClusterDagKernel`:

| Offset | Size | Field | Type | Semantics |
|---|---|---|---|---|
| `0x000` (0) | 128 B | `dagToCamRel`, `viewProj` | `float4x4[2]` | DAG-local to camera-relative + Reversed-Z clip transforms |
| `0x080` (128) | 96 B | `frustumPlanes[6]` | `float4[6]` | Inward-facing camera-relative frustum planes |
| `0x0E0` (224) | 16 B | `hiZParams` | `float4` | `xy` = Hi-Z size, `z` = mip count, `w` = depth bias |
| `0x0F0` (240) | 64 B | `projP11` .. `passKind` | 8 `float` + 8 `uint32_t` | Projection, error thresholds, cross-fade, node/root/worklist/flags/passKind |
| `0x130` (304) | 4 B | `prefetchErrorMultiplier` | `float` | `< 1.0` (e.g. `0.65`): emits predictive Tier 2 demand before cut crosses `effThresholdPx` |
| `0x134` (308) | 4 B | `pageDemandCapacity` | `uint32_t` | Entry capacity (`uint32_t` count) of `pageDemandOut` bound at `buffer(12)` |
| `0x138` (312) | 4 B | `demandViewBit` | `uint32_t` | View bit index `[0..7]` stamped into `[7:0]` of packed priority word |
| `0x13C` (316) | 4 B | `demandPad0` | `uint32_t` | 16-byte alignment padding |

**Metal Compute Bindings (`ViewDependentStreamer.metal`):**
- `resetViewPageDemandKernel`: `buffer(0)` = `pageDemand`, `buffer(1)` = `stats`, `buffer(2)` = `pageCount`.
- `evaluateViewDependentDemandKernel`: `buffer(0)` = `ViewDependentUniforms` (`setBytes`), `buffer(1)` = `ViewPageDesc*` (`gpuPagesBuf_`), `buffer(2)` = `StreamingViewDesc*` (`setBytes`), `buffer(3)` = `atomic_uint* pageDemandOut`, `buffer(4)` = `ViewDemandStatsAtomic*`, `texture(0)` = `hiZTex`.
- `traverseClusterDagKernel` (`ClusterLodDag.metal`): `buffer(0..11)` = traversal uniforms/nodes/meshlets/impostors/residency/worklists/draws/stats, **`buffer(12)` = `device atomic_uint* pageDemandOut`**, `texture(0)` = `hiZTex`.

---

## 5. Core Mechanics Deep Dive

### 5.1 Multi-Asset `RegisteredPageRange` & `baseOffset` Isolation

Multiple `ClusterDagAsset` instances can share a single `ViewDependentStreamer` and `MTLHeapTypePlacement` without clobbering each other's page IDs, demand words, or residency bitsets:

```cpp
struct RegisteredPageRange {
    uint32_t baseOffset = 0u; // Starting global pageId in ViewDependentStreamer
    uint32_t pageCount  = 0u; // Asset's contiguous page count (max(asset.streamingPageCount, 1))
};
```

- **Registration:** Call `registerClusterDagRange(asset, defaultPageBytes, dagWorldOriginCm)`. Page `0` of each asset is mounted as `kViewPagePinnedRoot | kViewPageVistaImpostor` at `baseOffset`, and every child page's `parentPageId` is shifted by `+ baseOffset` (derived from BFS DAG parent edges so `pg < childPg`, preventing cycles).
- **Demand Ingestion:** Call `ingestGpuPageDemand(span, range, replaceExisting)` (or pass `baseOffset`). When `replaceExisting == true`, only `[range.baseOffset, range.baseOffset + range.pageCount)` is zeroed and replaced—never wiping other registered assets' latched demand!
- **Direct GPU Buffer Offset:** When encoding `ClusterLodDagRuntime::encodeTraversalWithDemand` directly into `streamer.activeGpuDemandBuffer()`, pass `externalDemandCapacity = range.pageCount` and `externalDemandByteOffset = range.baseOffset * sizeof(uint32_t)`, and clear only that asset's slice with `streamer.clearGpuDemandRange(range.baseOffset, range.pageCount)`.
- **Residency Sync:** Call `syncClusterDagResidency(dagRuntime, range)` so `dagRuntime`'s local page `p` resolves to global page `range.baseOffset + p`.

### 5.2 GPU Hi-Z Occlusion Authority

CPU view evaluation has no access to the GPU Reversed-Z MIN Hi-Z pyramid. If a view has `kViewFlagUseHiZ` set and GPU demand has already been ingested via `ingestGpuPageDemand(...)`:

1. `evaluateViewDependentDemandKernel` runs `testHiZWorldSphereVisible` against the tight 8-corner world AABB of the page's bounding sphere using 4-tap `hiZTex.read(..., mip)` at `mip = min(ceil(log2(max(rectPx.x, rectPx.y))), mipCount - 1)`. In Reversed-Z, a page is visible iff `(boxMaxZ + hiZDepthBias) >= occMinDepth`.
2. Occluded pages are downgraded to `kUrgencyRearSafetyShell` (if inside `backShellRadiusCm`) or `kUrgencyBackground` (otherwise), with `effErrPx = rawErrPx * occludedPriorityScale`, and counted in `ViewDemandStats::hiZAttenuatedPages`.
3. Inside `tick(views, /*evaluateCpuViews=*/true)`, `hasIngestedGpuDemand_` sets `skipHiZOnCpu = true`. `evaluatePageBlockCpu` **skips any view carrying `kViewFlagUseHiZ`**, preventing CPU evaluation from overwriting GPU occlusion attenuation with unoccluded `VisibleInFrustum` demand while still evaluating non-Hi-Z views (e.g., cut prewarm or reflection views) on the CPU.
4. `gpuDemandLatch_` is cleared and `hasIngestedGpuDemand_` resets to `false` at the end of `tick()` so stale GPU demand never persists across frames.

### 5.3 Whip-Pan `> 90°` Swept Frustum & Linear Velocity Lookahead

Classic swept-frustum tests using `tan(halfFov + yawSweep)` blow up at `90°` (`pi/2`). `viewTestSweptFrustumLocal` (shared bit-identically between C++ and Metal in `ViewDependentStreamer.h`) replaces `tan()` with exact `sin`/`cos` half-space inequalities:

- **Angular clamps:** `yawSweep = clamp(angularVel.x * angularLeadSec, -2.2, +2.2)` rad (`±126°`), `pitchSweep = clamp(angularVel.y * angularLeadSec, -1.4, +1.4)` rad (`±80°`), `rollMargin = min(|angularVel.z| * angularLeadSec, 1.2) * 0.25 * max(halfFovX, halfFovY)`, and each side angle is capped at `kMaxAngle = 2.95` rad (`169°`).
- **Convex vs. Reflex Sector Switching:** When `angR + angL < pi`, horizontal inclusion uses convex intersection (`dR >= -0.001 && dL >= -0.001`). When a violent whip-pan pushes `angR + angL >= pi`, it switches cleanly to reflex union (`dR >= -0.001 || dL >= -0.001`) using conservative rotated mid/endpoint depths (`zHoriz`, `zVert`) so targets at `+91°`, `+110°`, and `-110°` are accepted while strictly behind-camera spheres are still rejected.
- **Linear Velocity Lead:** When `kViewFlagEnableVelocityLead` is set and `linearLeadSec > 0`, `eyeOnPath` projects the page center onto the predicted trajectory segment `[camPos, camPos + linVel * linearLeadSec]`, using `effDist = min(distNow, distPred)` for screen-space error projection and testing `viewTestSweptFrustumLocal` from both `camPos` and `eyeOnPath`.

### 5.4 Bottom-Up Ancestor Prerequisite Elevation

Because of Parent-Before-Child loading, a high-error child page (e.g., a `10 px` `CutPrewarm` leaf) could otherwise stall behind a low-error parent (`0.125 px` `VisibleInFrustum`) whose own error falls below `loadPriorityThreshold`. Step 3 of `tick()` solves this in `O(N)` with zero allocations:

1. `finalizeHierarchy()` validates parent links with a 3-color iterative DFS (`uint32_t` depths — safe for `65,536+`-deep chains with no `uint16_t` overflow and explicit `CycleDetected` / `InvalidParentPage` errors) and builds `topoOrder_` (shallowest first) and `reverseTopoOrder_` (deepest first).
2. In `tick()`, iterating `reverseTopoOrder_` propagates `requiredAncestor_[parent] = 1` whenever a child is load-worthy or already marked `requiredAncestor_`, and elevates `effectiveDemand_[parent]` using **component-wise max** of `(tier, quantErrPx)` and bitwise OR of `viewMask`.
3. Phase B then sorts candidates by `(demandWord DESC, depth ASC, pageId ASC)` — which is simultaneously highest-priority AND topologically valid!

### 5.5 `MTLHeapTypePlacement` Budget Enforcement & Hysteresis

When `device != nil` and `enablePlacementHeapBacking == true`, `initialize()` creates a single private `MTLHeap` (`MTLHeapTypePlacement`, `MTLStorageModePrivate`, `MTLHazardTrackingModeUntracked`) sized to `vramBudgetBytes` rounded up to a `64 KiB` multiple, managed by a zero-allocation sorted-span coalescing `PlacementFreeList`.

- **Exact Alignment Accounting:** `computePageStorageMetrics` queries `[device heapBufferSizeAndAlignWithLength:byteSize options:MTLResourceStorageModePrivate]` so `residentBytes_` and `PlacementFreeList` reflect true GPU placement footprints.
- **Anti-Thrash Hysteresis:** Routine Phase A evictions require **all** of: `state == Resident`, `residentChildCount == 0`, `(frameIndex_ - lastPromotedFrame) >= minResidencyFrames`, `tier == kUrgencyBackground`, and `errPx < evictPriorityThreshold` (strictly below `loadPriorityThreshold`).
- **Hard Ceiling Reclamation (`reclaimBudgetForCandidate`):** When an urgent candidate (e.g., `24 mm -> 200 mm` telephoto zoom or cinematic cut) exceeds remaining `vramBudgetBytes` or placement contiguous space, the scheduler deterministically evicts lowest-priority eligible leaf victims that are strictly lower priority by at least `hysteresisGap = max(loadPriorityThreshold - evictPriorityThreshold, 0.01f)`. Recently promoted non-background pages stay protected during `minResidencyFrames`, while urgent `CutPrewarm`/`VisibleInFrustum`/`RequiredCutFallback` candidates can immediately reclaim `Background` leaves.
- **Multi-Encode Safety:** `encodeGpuDemandEval` encodes `ViewDependentUniforms` and `StreamingViewDesc[]` with inline `[enc setBytes:...]` so encoding multiple cameras into separate slots (`advanceGpuDemandSlot()`) of the **same** `MTLCommandBuffer` never aliases uniform memory, and `resetViewPageDemandKernel` always zeroes `gpuStatsBuf_` even when `clearDemandBeforeEval == false`.

### 5.6 Closed-Loop `ClusterLodDag` Demand Feedback (`b12=pageDemandOut`)

Inside `ClusterLodDag.metal`'s `traverseClusterDagKernel`:
- **Residency Fallback (`Tier 5`):** When a node wants to refine (`selfErrPx > effThresholdPx`) but `allChildrenResident(...)` returns false, the shader holds the resident parent proxy (guaranteeing **zero black holes**) and emits `dagPackPageDemandWord(5, max(selfErrPx, effThresholdPx), 1u << (demandViewBit & 7u))` for each missing child page via SIMD-group coalesced `simdEmitPageDemand` (collapsing duplicate sibling requests across all 32 lanes into a single `atomic_fetch_max` per unique page).
- **Predictive Lookahead Prefetch (`Tier 2`):** When a refinable node is not yet crossing `effThresholdPx` but `selfErrPx > effThresholdPx * prefetchErrorMultiplier`, it emits `Tier 2` demand for missing child pages before the LOD cut actually arrives, eliminating pop-in before it happens.

### 5.7 WorldPartition View-Dependent Cell Classification

`evaluateWorldPartitionCells(grid, views, hlod, cellFullBytesOverride)` classifies every `WorldPartitionGrid` cell into `CellResidencyTier` (`FullMeshlet`, `MidDetail`, `HlodFar`, `VistaImpostor`, `Evicted`) using exact AABB-vs-6-plane frustum tests (preventing bounding-sphere bleed behind the camera), swept-frustum prefetch, and `backShellRadiusCm` rear collision protection, returning exact `viewDependentBytes`, `isotropicRingBytes`, and `memorySavingsPercent` (verified `>= 50%` VRAM savings over isotropic rings on an `8×8 km` grid in `ViewDependentStreamingTest.mm`).

---

## 6. Mirrored Strict JSON Configuration & Curated Presets

**Base File:** `OrraMetal/Engine/Config/Streaming/view_dependent_streamer_config.json` (`schema_version: 1`, strict RFC 8259, zero arbitrary upper caps on capacities/budgets).

| Key | Type | Validator / Constraint | Default | Effect |
|---|---|---|---|---|
| `schema_version` | `uint` | `== 1` | `1` | Strict schema version guard |
| `max_pages` | `uint` | `>= 1` (unbounded upward) | `65536` | Pre-reserved page descriptor & scratch capacity |
| `vram_budget_bytes` | `size_t` | `>= 4096` (unbounded upward) | `134217728` (`128 MiB`) | Hard resident page + `MTLHeapTypePlacement` ceiling |
| `io_bytes_per_frame` | `size_t` | `>= 4096` | `16777216` (`16 MiB`) | Max bytes scheduled for admission per `tick()` |
| `max_page_loads_per_frame` | `uint` | `>= 1` | `64` | Max pages admitted per `tick()` |
| `max_page_evictions_per_frame` | `uint` | `>= 1` | `128` | Max pages evicted (Phase A + Phase B reclaim) per `tick()` |
| `linear_lead_sec` | `float` | `>= 0.0` | `0.45` | Linear camera motion prediction horizon (s) |
| `angular_lead_sec` | `float` | `>= 0.0` | `0.25` | Whip-pan angular sweep horizon (s) |
| `guard_band_angle_deg` | `float` | `[0.0, 80.0]` | `6.0` | Angular margin added around frustum half-FOV (deg) |
| `back_shell_radius_cm` | `float` | `>= 0.0` | `3500.0` (`35 m`) | Behind-camera collision & quick-turn safety shell radius |
| `load_priority_threshold` | `float` | `>= 0.001` | `0.85` | Projected screen error (px) required to admit a page |
| `evict_priority_threshold` | `float` | `>= 0.0`, strictly `< load_priority_threshold` | `0.45` | Background pixel error below which resident leaves evict |
| `min_residency_frames` | `uint` | `>= 0` | `24` | Grace frames before a newly promoted page can routinely evict |
| `prefetch_error_ratio` | `float` | `[0.05, 0.99]` | `0.65` | Ratio of `load_priority_threshold` triggering swept/cut/DAG prefetch |
| `telephoto_error_boost` | `float` | `>= 1.0` | `1.5` | Priority multiplier for telephoto PiP or `projP11 > 4.1667` (`> 50 mm`) |
| `occluded_priority_scale` | `float` | `[0.0, 1.0]` | `0.15` | Priority multiplier for GPU Hi-Z occluded pages |
| `enable_parent_dependency_chain` | `bool` | boolean | `true` | Enforces Parent-Before-Child load, Leaf-Before-Parent evict & ancestor elevation |
| `enable_placement_heap_backing` | `bool` | boolean | `true` | Allocates resident GPU page buffers from a single private `MTLHeapTypePlacement` |

### Curated Subsystem Presets (`Engine/Presets/Subsystems/Streaming/`)

| Parameter | Base Default | `ViewDependent_Lean128MiB` | `ViewDependent_CinemaTelephoto` | `ViewDependent_OpenWorldFastTraversal` |
|---|---|---|---|---|
| **Preset ID** | — | `Subsystems/Streaming/ViewDependent_Lean128MiB` | `Subsystems/Streaming/ViewDependent_CinemaTelephoto` | `Subsystems/Streaming/ViewDependent_OpenWorldFastTraversal` |
| **Stack Layer** | — | `1` (Memory / Platform) | `5` (Cinematics / Optics) | `5` (Open-World Traversal) |
| `vram_budget_bytes` | `128 MiB` | `128 MiB` | `256 MiB` | `192 MiB` |
| `io_bytes_per_frame` | `16 MiB` | `8 MiB` | `32 MiB` | `32 MiB` |
| `max_page_loads_per_frame` | `64` | `32` | `96` | `128` |
| `max_page_evictions_per_frame` | `128` | `96` | `160` | `192` |
| `linear_lead_sec` / `angular_lead_sec` | `0.45` / `0.25` | `0.40` / `0.20` | `0.35` / `0.20` | `0.85` / `0.40` |
| `guard_band_angle_deg` | `6.0°` | `5.0°` | `4.0°` | `12.0°` |
| `back_shell_radius_cm` | `35 m` | `25 m` | `25 m` | `50 m` |
| `load` / `evict` thresholds (px) | `0.85` / `0.45` | `1.00` / `0.55` | `0.65` / `0.30` | `0.80` / `0.40` |
| `min_residency_frames` | `24` | `24` | `30` | `16` |
| `prefetch_error_ratio` | `0.65` | `0.65` | `0.55` | `0.55` |
| `telephoto_error_boost` | `1.50×` | `1.40×` | `2.25×` | `1.35×` |
| `occluded_priority_scale` | `0.15` | `0.08` | `0.10` | `0.15` |

---

## 7. Copy-Pasteable C++20 / Objective-C++ / Metal Integration Recipes

### 7.1 Closed-Loop Multi-Asset GPU Streaming with `ClusterLodDag` + Hi-Z + Cut Prewarm

```objc++
#import <Metal/Metal.h>
#include "Engine/Core/Config.hpp"
#include "Engine/Streaming/ViewDependentStreamer.hpp"
#include "Engine/World/ClusterLodDag.hpp"

using namespace engine::streaming;
using namespace engine::world;

void runClosedLoopFrame( id<MTLDevice> gpu, id<MTLCommandQueue> queue,
                         const ClusterDagAsset& cityAsset, const ClusterDagAsset& harborAsset,
                         id<MTLTexture> hiZTexture ) {
    // 1. Load strict mirrored config (optionally apply a partial JSON preset overlay):
    engine::core::ConfigRegistry registry;
    const auto cfg = *engine::core::requireConfigOrThrow(
        ViewDependentStreamerConfig::loadDefaultConfig( registry ) );
    const ClusterLodDagConfig dagCfg{};

    // 2. Initialize GPU DAG runtimes and the unified 128 MiB placement-heap streamer:
    ClusterLodDagRuntime cityDag, harborDag;
    cityDag.initialize( gpu, cityAsset, dagCfg );
    harborDag.initialize( gpu, harborAsset, dagCfg );

    ViewDependentStreamer streamer;
    auto initRes = streamer.initialize( cfg, /*maxThreads=*/0u, gpu );
    if ( !initRes ) { return; }

    // 3. Register both DAGs into disjoint global page ranges (each asset's Page 0 auto-pins!):
    const RegisteredPageRange cityRange =
        streamer.registerClusterDagRange( cityAsset, 65536u, { 0.0f, 0.0f, 0.0f } ).value();
    const RegisteredPageRange harborRange =
        streamer.registerClusterDagRange( harborAsset, 65536u, { 80000.0f, 0.0f, 0.0f } ).value();

    streamer.syncClusterDagResidency( cityDag, cityRange );
    streamer.syncClusterDagResidency( harborDag, harborRange );

    // 4. Build primary camera (with Hi-Z + whip-pan velocity) + upcoming cinematic cut view:
    StreamingViewDesc primary = StreamingViewBuilder::makePerspectiveView(
        { 0.0f, 0.0f, 200.0f }, { 5000.0f, 0.0f, 200.0f },
        /*focalLengthMm=*/50.0f, /*sensorHeightMm=*/24.0f, 1920.0f, 1080.0f, 10.0f, 2000000.0f,
        kViewKindPrimary, 1.0f, /*linearVelCmPerSec=*/{ 800.0f, 0.0f, 0.0f },
        /*angularVelRadSec=*/{ 1.8f, 0.0f, 0.0f }, 0.0f, /*viewId=*/0u,
        kViewFlagDefault | kViewFlagUseHiZ );
    primary.hiZParams = simd_float4{ float( hiZTexture.width ), float( hiZTexture.height ),
                                     float( hiZTexture.mipmapLevelCount ), 1e-4f };

    const StreamingViewDesc cutPrewarm = StreamingViewBuilder::makePerspectiveView(
        { 75000.0f, -2000.0f, 600.0f }, { 80000.0f, 0.0f, 200.0f },
        /*focalLengthMm=*/85.0f, 24.0f, 1920.0f, 1080.0f, 10.0f, 2000000.0f,
        kViewKindCinematicCutPrewarm, 1.0f, { 0, 0, 0 }, { 0, 0, 0 }, /*cutLeadSec=*/0.25f, /*viewId=*/1u );
    const StreamingViewDesc views[2] = { primary, cutPrewarm };

    // 5. GPU pass: evaluate view demand + fuse DAG cut-fallback/prefetch demand directly into shared table:
    id<MTLCommandBuffer> cmd = [queue commandBuffer];
    streamer.encodeGpuDemandEval( cmd, std::span<const StreamingViewDesc>( views, 2u ), hiZTexture, true );

    const DagCameraParams dagCam = DagCameraParams::lookAt(
        { 0.0f, 0.0f, 200.0f }, { 5000.0f, 0.0f, 200.0f }, 50.0f, 1920.0f, 1080.0f );
    DagTraversalUniforms uCity = dagCam.makeTraversalUniforms(
        cityAsset, dagCfg, { 0.0f, 0.0f, 0.0f }, kDagPassMainCamera, 1.0f, 0u, kDagTraverseDefault );
    uCity.prefetchErrorMultiplier = cfg.prefetchErrorRatio;
    uCity.demandViewBit = 0u;

    cityDag.encodeTraversalWithDemand(
        cmd, uCity, streamer.activeGpuDemandBuffer(), cityRange.pageCount, hiZTexture,
        /*clearInternalDemand=*/false, cityRange.baseOffset * sizeof( uint32_t ) );

    [cmd commit];
    [cmd waitUntilCompleted];

    // 6. Fuse GPU demand (respecting GPU Hi-Z occlusion!), schedule loads/evictions, sync residency:
    streamer.ingestGpuPageDemand( streamer.readbackGpuDemand( cityRange ), cityRange, /*replace=*/true );
    streamer.ingestGpuPageDemand( streamer.readbackGpuDemand( harborRange ), harborRange, /*replace=*/true );

    const ViewStreamTickReport report = streamer.tick( std::span<const StreamingViewDesc>( views, 2u ) );
    streamer.syncClusterDagResidency( cityDag, cityRange );
    streamer.syncClusterDagResidency( harborDag, harborRange );

    // 7. Forward deduplicated, priority-sorted mip & PSO hints to TextureStreamPool / ShaderPipelineStreamer:
    const auto texHints = streamer.requestedTextureHints();
    const auto psoHints = streamer.requestedPsoPrefetches();
    (void)report; (void)texHints; (void)psoHints;

    streamer.advanceGpuDemandSlot();
}
```

### 7.2 Partial Config Override & Async I/O Completion Mode

```cpp
engine::core::ConfigRegistry registry;
// Lift capacity upward with a 2-key partial patch (zero arbitrary hard caps!):
registry.setEngineOverrideJson( "Streaming/ViewDependentStreamer", R"({
    "max_pages": 262144,
    "vram_budget_bytes": 536870912
})" );
const auto cfg = *engine::core::requireConfigOrThrow(
    ViewDependentStreamerConfig::loadDefaultConfig( registry ) );

ViewDependentStreamer streamer;
(void)streamer.initialize( cfg );
streamer.setAsyncLoadMode( true ); // Admitted pages enter Loading until MTLIO finishes

// On tick: inspect newly admitted pages and kick MTLIOCommandQueue reads:
const auto rep = streamer.tick( activeViews );
for ( uint32_t pageId : streamer.loadedPagesThisFrame() ) {
    scheduleAsyncPageRead( pageId );
}
// When MTLIO completion callback fires on host sync point:
streamer.completePageLoad( completedPageId ); // Loading -> Resident (unblocks children!)
```

---

## 8. Opt-In Footprint, Determinism & Troubleshooting

### Verified Guarantees (`tests/ViewDependentStreamingTest.mm`)
- **Opt-In 0 B Default:** Default-constructed `ViewDependentStreamer` allocates `0` host bytes and `0` GPU bytes (`hostWorkingSetBytes() == 0`, `totalGpuAllocatedBytes() == 0`).
- **Zero Steady-State Allocations:** `tick()` performs `0` heap allocations after `finalizeHierarchy()` (verified via global `operator new` hook over repeated ticks).
- **Bit-Exact `1T == 18T` Determinism:** `deterministicStateDigest()` matches bit-for-bit across `maxThreads = 1`, `18`, and default `AllCoreTeam` across `16,384` pages × `4` views.
- **VRAM Efficiency:** Default `128 MiB` `MTLHeapTypePlacement` + `~3.5 MiB` shared metadata achieves **`>= 15×` smaller GPU footprint** than UE 5.9's `~2,048 MiB` Nanite + Virtual Texture + World Partition baseline.

### Troubleshooting Matrix

| Symptom | Root Cause | Diagnostic | Fix |
|---|---|---|---|
| `registerPage()` returns `CycleDetected` or `InvalidParentPage` | `parentPageId == pageId`, forward reference (`parentPageId >= pageId`), or pinned child registered under an `Unloaded` parent | Inspect returned `ViewStreamerError` and parent's `pageState(parentPageId)` | Register parents before children (BFS order) and ensure any pinned child's parent is already `Pinned`/`Resident` |
| `report.budgetConstrained == true` and pages fail to stream in | Single page exceeds `vram_budget_bytes`, or all resident leaves are `Pinned`, inside `min_residency_frames`, or higher priority than candidate | Check `report.residentBytes`, `report.pinnedPageCount`, `report.budgetReclaimEvictions` | Raise `vram_budget_bytes` via partial JSON override, reduce `min_residency_frames`, or verify `max_page_evictions_per_frame` |
| Hi-Z occluded pages still stream in during `tick()` | Forgot `kViewFlagUseHiZ` on `StreamingViewDesc::viewFlags`, `hiZParams.z == 0`, or forgot `ingestGpuPageDemand(...)` before `tick()` | Read `readGpuDemandStats().hiZAttenuatedPages` | Set `viewFlags \|= kViewFlagUseHiZ`, populate `hiZParams = {w, h, mipCount, 1e-4f}`, and call `ingestGpuPageDemand` prior to `tick()` |
| Asset A's demand disappears after ingesting Asset B | Passed `baseOffset = 0` with `replaceExisting = true` instead of `RegisteredPageRange` | Inspect `rangeA.baseOffset` and `rangeB.baseOffset` | Always use `registerClusterDagRange()` and pass `RegisteredPageRange` to `ingestGpuPageDemand` and `syncClusterDagResidency` |
| `report.droppedTextureHints > 0` or `droppedPsoHints > 0` | Registered pages were added without re-running `finalizeHierarchy()` to size hint scratch buffers | Check `droppedTextureHints` / `droppedPsoHints` | Call `finalizeHierarchy()` after batch page registration (also auto-runs on next `tick()`) |
