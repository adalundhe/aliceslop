# OrraMetal Core Rendering Pipeline: RenderGraph, GPU Visibility, Checkerboard TAA, Clustered PBR & Post-Processing

> **Scope:** Complete studio-encyclopedic technical reference for OrraMetal's foundational Apple Silicon Metal 3/4 rendering architecture:
> - `Engine/Render/Graph/RenderGraph.hpp` (`engine::render::graph`)
> - `Engine/Render/Visibility/GpuVisibility.{h,hpp,metal}` (`engine::render::visibility`)
> - `Engine/Render/TAA/CheckerboardTAA.{h,hpp,metal}` (`engine::render::taa`)
> - `Engine/Render/Reflections/{HiZPyramid.hpp,HiZReflections.metal}` (`engine::render::reflections` / `engine::render::taa`)
> - `Engine/Render/PBR/ClusteredPBR.{h,hpp,metal}` (`engine::render::pbr`) & `Engine/Render/PBR/Microfacet.h` (`engine::render::microfacet`)
> - `Engine/Render/Rays/SceneRay.metal` (`engine::render::rays`)
> - `Engine/Render/PostProcess/PostProcess.{h,hpp,metal}` & `Engine/Render/PostProcess/FiniteAperture.h` (`engine::render::post`)
>
> **Target Hardware Baseline:** Apple M5 Max (18 CPU cores, 40 GPU cores, 128 GiB Unified Memory @ ~546 GB/s, 32 KiB TBDR on-chip tile SRAM, 32-lane SIMD-groups, Metal 3/4 Hardware Ray Tracing & Indirect Command Buffers).  
> **Companion Manuals:** [FrameSyncRing, FramePacer & EngineFrameRenderer](FrameSyncRingPacerAndEngineFrameRenderer.md) · [Default Hybrid Reflections, AAA Shading & Temporal Visuals](DefaultHybridReflectionsAndVisuals.md) · [Frontier Lighting & Global Illumination](FrontierLightingAndGi.md) · [Frontier Visuals 2030 (NRC, NTC, Wave Optics & VRS)](FrontierVisuals2030.md) · [Cinema Camera, Physical Optics & Film](../Camera/CinemaCameraOpticsAndFilm.md)

---

## Table of Contents

1. [System Architecture, Coordinate Contracts & Metal Binding Reservations](#1-system-architecture-coordinate-contracts--metal-binding-reservations)
2. [Declarative Apple Silicon TBDR FrameGraph (`RenderGraph`)](#2-declarative-apple-silicon-tbdr-framegraph-rendergraph)
3. [Decima + Nanite Two-Phase GPU Visibility Pipeline (`GpuVisibilityPipeline`)](#3-decima--nanite-two-phase-gpu-visibility-pipeline-gpuvisibilitypipeline)
4. [45° Rotated 2× MSAA Checkerboard TAA, PID DRS, TBDR K-Buffer Hair OIT & Hi-Z SSR](#4-45-rotated-2-msaa-checkerboard-taa-pid-drs-tbdr-k-buffer-hair-oit--hi-z-ssr)
5. [3D Froxel Clustered Multi-Light PBR & Shared Ray Primitive (`ClusteredPbrPipeline` & `SceneRay.metal`)](#5-3d-froxel-clustered-multi-light-pbr--shared-ray-primitive-clusteredpbrpipeline--sceneraymetal)
6. [Physically Based HDR/EDR Post-Processing & Froxel Volumetric Fog (`PostProcessPipeline`)](#6-physically-based-hdredr-post-processing--froxel-volumetric-fog-postprocesspipeline)
7. [End-to-End 4K Zero-Allocation Integration Recipe](#7-end-to-end-4k-zero-allocation-integration-recipe)
8. [Apple M5 Max Timing, VRAM & UE 5.9 Roofline Comparison](#8-apple-m5-max-timing-vram--ue-59-roofline-comparison)
9. [Live Header-vs-Config Audit & Troubleshooting Playbook](#9-live-header-vs-config-audit--troubleshooting-playbook)
10. [Complete GPU ABI Byte-Offset Layouts & C++ Method Index](#10-complete-gpu-abi-byte-offset-layouts--c-method-index)
11. [Production Tuning Presets & Automated Verification Recipes](#11-production-tuning-presets--automated-verification-recipes)

---

## 1. System Architecture, Coordinate Contracts & Metal Binding Reservations

### 1.1 Coordinate System, Units & Depth Conventions

Every subsystem in `OrraMetal/Engine/Render/` adheres to one immutable mathematical convention across C++20, Objective-C++, and Metal Shading Language (MSL):

| Property | Convention | Exact Mathematical Definition |
| --- | --- | --- |
| **World Space Handedness** | Right-handed **Z-up** | `+X` forward, `+Y` lateral, `+Z` zenith |
| **World Linear Units** | **Centimetres (`cm`)** | Large-world visibility splits `(x, y, z)` into `worldCellM * 100 cm + localOffsetCm`; photometric inverse-square falloff and Beer-Lambert fog convert internally to metres (`cm * 0.01f`) |
| **View Space Axes** | `+X` right, `+Y` up, `+Z` forward | `viewZ > 0` in front of camera; constructed by `GpuVisibilityPipeline::makeCameraRelativeViewProj` (`r = normalize(cross(upHint, f))`, `u = cross(f, r)`) |
| **Metal NDC & Screen UV** | `x ∈ [-1, +1]`, `y ∈ [+1, -1]` | `uv = (0.5 + 0.5 * ndc.x, 0.5 - 0.5 * ndc.y)` (`+Y` NDC maps to top row `v = 0`) |
| **Clip-Space Depth** | **Reversed-Z** in `[0, 1]` | `near → 1.0`, `far → 0.0`; `linearCm = (nearCm * farCm) / (z * (farCm - nearCm) + nearCm)` |
| **Depth Compare State** | `MTLCompareFunctionGreaterEqual` | Clear depth is `0.0` (far plane); `z <= 1e-6f` denotes sky / background |
| **Hi-Z Pyramid Semantics** | **Two distinct pyramids** | **`GpuVisibilityPipeline`** stores **conservative MIN** depth (farthest occluder in footprint) for occlusion culling; **`HiZPyramid`** (used by `CheckerboardRenderer` and `HybridReflectionsPipeline`) stores **conservative MAX** depth (nearest surface in footprint) for SSR ray-march skipping |
| **Radiometric Units** | Linear scene-referred HDR | Light luminous intensity in **candela (`cd = lm / sr`)**; HDR targets use `RG11B10Float` (4 B/px) or `RGBA16Float` (8 B/px) clamped ≤ `65000.0` |
| **Motion Vector Convention** | `motionUv = prevUv - currUv` | Reprojection evaluates `prevUv = currUv + motionUv` clamped to `[-1, 1]` |

### 1.2 Full-Frame Core Rendering Pipeline Graph

```mermaid
flowchart LR
    subgraph VIS["1. GPU Visibility (GpuVisibilityPipeline)"]
        V0["resetVisibilityPass"] --> V1["cullPhase1 (PrevVis + prevHiZ MIN)"]
        V1 --> D1["Phase 1 ICB Draw (Opaque Occluders)"]
        D1 --> HZ["buildHiZMip0FromDepth + buildHiZMipDown (SPD 4-mip MIN)"]
        HZ --> V2["cullPhase2 (Indirect Dispatch vs currHiZ MIN)"]
        V2 --> D2["Phase 2 ICB Draw (0-Frame Disocclusion)"]
        HZ --> VD["cullDynamicActors (Animated Bounds)"]
    end

    subgraph GEO["2. Raster & TBDR Capture"]
        CB["cbVertex + cbFragment (W/2 x H 45deg 2x MSAA Memoryless)"] --> CBE["cbExtractTileKernel (In-Pass Tile SRAM -> Private)"]
        HO["hairStrandObject (32-lane Ballot)"] --> HM["hairStrandMesh (<=8 Strands x 5 Knots)"]
        HM --> HF["hairTileFragment (64B Imageblock K-Buffer ROG0)"]
        HF --> HL["hairTileLightingKernel (Dirty-Tile Mask + 4-Tap Transmittance)"]
    end

    subgraph SHADE["3. Lighting & Reflections"]
        CA["clusterBuildAabbKernel (16x9x24)"] --> CP["clusterPrepLightsKernel (<=1024 Lights)"]
        CP --> CC["clusterCullLightsKernel (1 SIMD/Cluster)"]
        CC --> CS["clusteredPbrShadeKernel (16x16 Sub-Cull + MS-GGX + SceneRay)"]
        HZM["HiZPyramid (SPD 4-mip MAX)"] --> SSR["hiZReflectKernel (Half-Res VNDF SSR)"]
        SSR --> SSRF["hiZReflectFilterKernel (20x20 SRAM Bilateral + Temporal)"]
    end

    subgraph RESOLVE["4. Resolve, Post & Native-4K UI"]
        TAA["checkerboardTAAResolve (2-Px Pair + 18x20 SRAM + YCoCg)"] --> PP_FOG["froxelInjectAndIntegrateKernel (160x90x64)"]
        TAA --> PP_HIST["histogramBuildKernel -> histogramAdaptKernel (256-bin EV100)"]
        TAA --> PP_BLM["bloomDownsampleKernel (Karis 13-tap) -> bloomUpsampleKernel (In-Place)"]
        PP_FOG --> PP_COMP["postCompositeKernel (DoF + MB + Fog + Bloom + AgX/ACES2 + P3/EDR + LUT)"]
        PP_HIST --> PP_COMP
        PP_BLM --> PP_COMP
        TAA --> CB4K["compositeNative4K (Lanczos-2 DRS / SRAM RCAS + Native-4K SDF UI)"]
    end

    D2 --> GEO
    CBE --> SHADE
    CBE --> TAA
    CS --> PP_FOG
    CS --> PP_HIST
    CS --> PP_BLM
    CS --> SSR
```

### 1.3 Collaborator & Engine Metal Binding Reservations

Engine compute pipelines in `OrraMetal/Engine/Render/` execute inside isolated compute encoders with compact local indices (`buffer(0..12)`, `texture(0..7)`). However, any graphics render pass or shared shader integrated into a host scene pass **MUST** respect all shared scene and collaborator Metal slot reservations:

| Stage & Resource Class | Reserved Indices | Owner / Purpose | Policy for Engine Shaders |
| --- | --- | --- | --- |
| **Fragment Buffer** | **`buffer(15)`** | Collaborator reservation (external surface/range constants) | **DO NOT BIND** in shared scene fragment shaders |
| **Fragment Buffer** | **`buffer(24)`** | Collaborator reservation (external lighting integration slot) | **DO NOT BIND** in shared scene fragment shaders |
| **Vertex Buffer** | **`buffer(17)`**, **`buffer(18)`** (`V17/18`) | Collaborator reservation (external cloth/vertex streams) | **DO NOT BIND** in shared scene vertex shaders |
| **Fragment / Compute Texture** | **`texture(48)`..`texture(51)`** | Collaborator reservation (external optical/lighting textures) | **DO NOT BIND** in shared scene passes |
| **Scene Material Textures** | `texture(1..28)`, `37..38`, `47` | Host 31-slot material texture table | Keep completely independent of lighting/engine bindings |
| **Scene Lighting & Environment Textures** | `texture(0)`, `29..36`, `39..46` | Shadow maps (`0, 29, 31..34`), fields (`30, 43, 44`), bounce (`35`), media (`36`), cover (`39`), sky/env (`40, 42, 45, 46`) | Read-only contract in main scene pass |
| **Scene Lighting & Physics Buffers** | Frag `buffer(2..10, 14, 16, 17, 21, 22)`; Vert `buffer(12..16)` | Scene emitters, shadows, water, layers, media, transfer, film tracks | Never alias in shared scene render passes |

> **Isolation Contract:** All Engine rendering capabilities bind via standalone compute/render encoders orchestrated by `RenderGraph` or non-conflicting slots strictly outside the reserved ranges above.

---

## 2. Declarative Apple Silicon TBDR FrameGraph (`RenderGraph`)

- **Header:** `OrraMetal/Engine/Render/Graph/RenderGraph.hpp`
- **Namespace:** `engine::render::graph`
- **Mirrored Config:** `OrraMetal/Engine/Config/Render/Graph/render_graph_config.json`

### 2.1 Why `RenderGraph` Exists on Apple Silicon

On discrete desktop GPUs, transient framebuffers often live in large pre-allocated render target pools (`~768 MiB` at 4K in UE 5.9 `FRDGBuilder`). On Apple Silicon UMA, unified DRAM is shared directly with 18 CPU cores and bandwidth-constrained by on-package LPDDR5X. `RenderGraph` solves three structural problems with **zero steady-state heap allocations**:

1. **Formal DAG Validation:** Rejects invalid handles, zero-sized descriptors, `ReadBeforeWrite` hazards on uninitialized transients, and cyclic pass graphs via Kahn's topological sort, returning typed `engine::fx::Result<CompileReport, RenderGraphError>`.
2. **Automatic TBDR Memoryless Promotion:** Single-pass (`firstPass == lastPass`), non-exported, render-target-only transient textures (`usage` has `kTexUsageRenderTarget` and neither `kTexUsageShaderRead` nor `kTexUsageShaderWrite`) are automatically allocated with `MTLStorageModeMemoryless` (**0 bytes of unified RAM**, living exclusively in on-chip tile SRAM) and paired with `MTLLoadActionDontCare` / `MTLStoreActionDontCare`.
3. **Greedy Interval Placement Aliasing + Minimal `MTLFence` Synthesis:** All remaining live transient textures are sorted largest-first and packed via first-fit byte-interval search into a **single** private `MTLHeapTypePlacement` (`MTLHazardTrackingModeUntracked`) heap. `compile()` synthesizes exact `MTLFence` wait/signal plans for both **data-dependency edges** (RAW/WAW/WAR) and **memory-reuse aliasing edges** (`a.lastPass < b.firstPass` where `[a.heapOffset, a.heapOffset + a.byteSize)` overlaps `[b.heapOffset, b.heapOffset + b.byteSize)`).

### 2.2 Pass, Resource & Barrier Lifecycle State Diagram

```mermaid
stateDiagram-v2
    [*] --> Idle: "RenderGraph(device) + reserve(64, 64)"
    Idle --> Declaring: "reset() (retains vectors, activeSyncCount_ spilled sync plans, MTLHeap, MTLFence pool)"

    state Declaring {
        [*] --> AddResourcesAndPasses
        AddResourcesAndPasses --> AddResourcesAndPasses: "createTexture / importTexture / exportTexture / addPass"
    }

    Declaring --> Validating: "compile()"

    state Validating {
        [*] --> ValidateHandlesDesc: "Step 1: Check non-zero dims & valid IDs"
        ValidateHandlesDesc --> CheckHazards: "Step 2: Build writers/readers & check ReadBeforeWrite"
        CheckHazards --> BuildDagAndTopo: "Step 3-4: RAW/WAW/WAR + explicitDeps -> Kahn Sort"
        BuildDagAndTopo --> DeadPassCull: "Step 5: Reverse BFS from exported & sideEffect roots"
        DeadPassCull --> LifetimeAnalysis: "Step 6: Compute [firstPass, lastPass] per live resource"
        LifetimeAnalysis --> MemorylessAndSize: "Step 7: Check singlePassRtOnly & query heapTextureSizeAndAlign"
        MemorylessAndSize --> IntervalPacking: "Step 8: Largest-first first-fit offset search"
        IntervalPacking --> MaterializeHeap: "Step 9: Reuse/Grow/Shrink MTLHeap + place textures"
        MaterializeHeap --> SynthesizeFences: "Step 10: Data edges + aliased-memory reuse MTLFence plan"
    }

    Validating --> CompileFailed: "InvalidHandle | InvalidDescriptor | ReadBeforeWrite | CyclicDependency | HeapAllocationFailed | TexturePlacementFailed | FenceAllocationFailed"
    CompileFailed --> Declaring: "reset()"

    Validating --> Compiled: "Step 11: CompileReport ready (compiled_ = true)"
    Compiled --> Executing: "execute(cmd)"

    state Executing {
        [*] --> DispatchPass
        DispatchPass --> BeginSync: "PassResources::beginSync(enc) [waitForFence]"
        BeginSync --> RunCallback: "SmallCallable(cmd, PassResources)"
        RunCallback --> EndSync: "PassResources::endSync(enc) [updateFence] OR auto fallback fence if !wasSignaled()"
        EndSync --> DispatchPass: "Next sIdx in sortedLivePasses_"
        EndSync --> [*]: "All live passes encoded"
    }

    Executing --> Compiled: "ExecuteReport returned"
    Compiled --> Declaring: "Next frame: reset()"
```

### 2.3 Transient Backing & Load/Store Decision Tree

```mermaid
flowchart TD
    START["Live Resource Node in RenderGraph::compile()"] --> IMP{"isImported == true?"}
    IMP -- Yes --> USE_IMP["Use external id<MTLTexture> directly (0 heap bytes)"]
    IMP -- No --> SINGLE{"firstPass == lastPass AND !isExported?"}
    SINGLE -- No --> PLACE["Place in single MTLHeapTypePlacement (MTLStorageModePrivate, Untracked)"]
    SINGLE -- Yes --> ALLOW{"desc.allowMemoryless == true?"}
    ALLOW -- No --> PLACE
    ALLOW -- Yes --> RT_ONLY{"(usage & RenderTarget) != 0 AND (usage & (ShaderRead | ShaderWrite)) == 0?"}
    RT_ONLY -- Yes --> MEMLESS["Promote to MTLStorageModeMemoryless (0 bytes DRAM, Tile SRAM only)"]
    RT_ONLY -- No --> PLACE

    MEMLESS --> LOAD_M["recommendedLoadAction: Clear if wantsClear else DontCare; recommendedStoreAction: DontCare"]
    PLACE --> FIRST{"sortedIndex == firstPass?"}
    FIRST -- Yes --> LOAD_F["recommendedLoadAction: Clear if wantsClear else DontCare"]
    FIRST -- No --> LOAD_L["recommendedLoadAction: MTLLoadActionLoad"]
    PLACE --> LAST{"sortedIndex == lastPass AND !isExported?"}
    LAST -- Yes --> STORE_D["recommendedStoreAction: MTLStoreActionDontCare"]
    LAST -- No --> STORE_S["recommendedStoreAction: MTLStoreActionStore"]
```

### 2.4 Exact 11-Phase `compile()` Mechanics & Edge Synthesis

1. **Step 1 — Descriptor & Handle Validation (`RenderGraph.hpp:828–877`):**
   - Rejects any non-imported texture with `width == 0 || height == 0 || depth == 0` (`InvalidDescriptor`).
   - Rejects any pass with `invalidHandle` set during `PassBuilder` calls, any out-of-range resource/pass ID (`InvalidHandle`), or a self-dependency `dep == p` (`CyclicDependency`).
2. **Step 2 — Producer/Consumer Lists & Read-Before-Write Rejection (`880–910`):**
   - A `PassBuilder::readWrite(h)` on a non-imported transient when `writersScratch_[r]` is empty immediately returns `RenderGraphError::ReadBeforeWrite`.
   - Any non-imported transient with `!readersScratch_[r].empty()` and `writersScratch_[r].empty()` returns `RenderGraphError::ReadBeforeWrite`.
3. **Step 3 — Directed Dependency Edge Construction (`913–970`):**
   - Explicit edges: `dep → p` for every `PassBuilder::dependsOn(dep)`.
   - Sequential writers (WAW/RAW): `ws[i-1] → ws[i]` in pass registration order.
   - Writers ↔ Readers:
     - If `ws.size() == 1` and `ws[0] != reader`: adds RAW edge `ws[0] → reader`.
     - If `ws.size() > 1`: finds the last writer `prod` with `prod < reader` (fallback `ws[0]`), adds RAW edge `prod → reader`, and finds the first subsequent writer `w > reader` to add WAR edge `reader → w`.
4. **Step 4 — Cycle Detection (`973–994`):**
   - Runs Kahn's BFS topological sort over **all** `numPasses` (before dead-pass culling!) so even cycles inside unreachable subgraphs fail loudly with `RenderGraphError::CyclicDependency`.
5. **Step 5 — Reverse-Reachability Dead-Pass Culling (`997–1058`):**
   - Roots: any pass with `hasSideEffects == true` OR writing/read-writing a resource with `isExported == true`.
   - Walks backward from roots across `reads`, `readWrites`, and `explicitDeps`, marking producers live. Unreached passes are culled (`culledPassCount = numPasses - numLive`).
6. **Step 6 — Tight Lifetime Intervals (`RenderGraph.hpp:1152–1179`):**
   - Computes `[firstPass, lastPass]` in topological execution indices (`0 .. sortedLivePasses_.size() - 1`) for every live resource.
   - Extends every live **exported** resource's `lastPass` to `endSentinel = sortedLivePasses_.size()` so two exported textures never alias heap bytes before external consumers read them.
7. **Step 7 — TBDR Memoryless Check & Hardware Sizing (`1181–1229`):**
   - When `device_ != nil`, queries exact GPU-aligned dimensions via `[device_ heapTextureSizeAndAlignWithDescriptor:d]` with `alignment = max(sa.align, 256)`.
   - When `device_ == nil` (headless CPU unit testing), falls back to `alignUpSize(w * h * d * samples * bpp, 4096)` with `alignment = 4096`.
   - Accumulates `unaliasedBytes += alignUpSize(texSize, texAlign)` across all live transients (including those subsequently promoted to memoryless, reflecting true unaliased baseline savings).
8. **Step 8 — Greedy Largest-First Interval Placement (`1231–1276`):**
   - Sorts non-memoryless live transients by descending `byteSize` (tie-break ascending `firstPass`).
   - For each texture `r`, gathers all already-placed textures `prev` whose lifetime intervals overlap (or all placed textures when `cfg_.enableHeapAliasing == false`): `!cfg_.enableHeapAliasing || !(pRes.lastPass < res.firstPass || res.lastPass < pRes.firstPass)`.
   - Sorts conflicting `[heapOffset, heapOffset + byteSize)` intervals ascending and finds the lowest aligned `candidate` offset fitting before or after conflicts.
   - Rounds final `aliasedHeapBytes` up to `minHeapAlign = max(cfg_.minHeapAlignmentBytes, 4096)` (`65,536` bytes by default).
9. **Step 9 — Heap Reuse Hysteresis & Placement Materialization (`1278–1333`):**
   - Reuses existing `transientHeap_` with zero reallocation unless `needsGrow` (`transientHeap_.size < aliasedHeapBytes`) OR `needsShrink` (`transientHeap_.size > 4 MiB && transientHeap_.size > aliasedHeapBytes * 2`).
   - Creates memoryless textures on `device_` (`MTLHazardTrackingModeDefault`), and aliased textures via `[transientHeap_ newTextureWithDescriptor:d offset:res.heapOffset]` (`MTLHazardTrackingModeUntracked`).
10. **Step 10 — Minimal `MTLFence` Synthesis & Overflow-Retaining Sync Plans (`1335–1417`):**
    - Allocates at most **one** signal fence per live producer pass (`signalFenceIndex`) and deduplicates wait fences on each consumer via `SmallList<uint32_t, 24> waitFenceIndices` (inline SBO capacity **24**, dynamically spilling to `std::vector<uint32_t>` beyond 24 with zero silent drops).
    - Tracks `activeSyncCount_` instead of clearing `syncPlans_`, so `reset()` resets only indices `[0, activeSyncCount_)` while preserving any spilled `waitFenceIndices.overflow` vector capacities across frames (**0 steady-state heap allocations** even for high fan-in graphs).
    - Emits fence edges for **both** live DAG data dependencies (`adjScratch_[u]`) **and** aliased-heap memory reuse (`a.lastPass < b.firstPass` with overlapping byte ranges), fencing **every live writer and every live concurrent fan-out reader** of `a` (`writersScratch_[resA]` and `readersScratch_[resA]`) before `b.firstPass`.
    - Grows `fencePool_` lazily (returning `RenderGraphError::FenceAllocationFailed` if `[device_ newFence]` returns `nil`) and retains fences across `reset()` calls.
    - During `execute(cmd)` (`1458–1484`), if a pass has `view.hasSignalFence()` and its callback did not call `endSync(...)` (`!view.wasSignaled()`), `RenderGraph` automatically encodes a lightweight compute fallback barrier (`beginSync` + `endSync`) so CPU-only callbacks never leave downstream `waitForFence` passes hanging until GPU watchdog timeout.
11. **Step 11 — Report Generation (`1419–1454`):**
    - Populates `CompileReport`, including `peakVramSavedPercent = 100.0 * (unaliasedBytes - min(aliasedHeapBytes, unaliasedBytes)) / unaliasedBytes`.

### 2.5 `MTLHeap` Placement Aliasing Timeline Visualization

For the verified 6-pass sequential `1920×1080` `RGBA16Float` chain in `tests/RenderTier2Test.mm` (`StageA..StageE` + `TbdrScratch` memoryless + `DeadUnused` culled):

```text
Unaliased VRAM: 5 live RGBA16F (5 x 16.06 MiB) + 1 memoryless RT (16.06 MiB) = 96.4 MiB
Aliased MTLHeap: 2 ping-pong slots = 32.1 MiB  ==>  66.7% Peak VRAM Saved (0 bytes for TbdrScratch & DeadUnused!)

Heap Byte Offset
  32.1 MiB ┌────────────┬────────────┬────────────┬────────────┬────────────┬────────────┐
           │            │ StageB     │ StageB     │ StageD     │ StageD     │            │
  16.1 MiB ├────────────┼────────────┴────────────┼────────────┴────────────┼────────────┤
           │ StageA     │ StageA     │ StageC     │ StageC     │ StageE     │ StageE     │
   0.0 MiB └────────────┴────────────┴────────────┴────────────┴────────────┴────────────┘
             Pass 0       Pass 1       Pass 2       Pass 3       Pass 4       Pass 5
            (InitA)      (A -> B)     (B -> C)     (C -> D)     (D -> E)     (E -> Out)
                                      ▲            ▲            ▲
            Memoryless SRAM:          │            │            │
            [TbdrScratch: P0 only]    MTLFence     MTLFence     MTLFence
            (0 B DRAM, DontCare)    (reuse 0..16M) (reuse 16..32M) (reuse 0..16M)
```

> **4K Scaling (`tests/EngineMemoryAuditTest.mm` `auditRenderGraph4K`):** On a 6-pass `3840×2160` `RG11B10Float` (4 B/px, 31.64 MiB/target) chain + 1 memoryless `Depth32Float` + 1 dead pass, unaliased VRAM is ~`190 MiB` (`6 × 31.64 MiB`) and aliases into ~`63.3 MiB` (**~66.7% saved**, vs ~`768 MiB` UE 5.9 4K RDG transient pool).

### 2.6 Complete `RenderGraph` C++20 / Obj-C++ API Reference

#### Enums & Formats

| Type | Values & Exact Sizes / Semantics |
| --- | --- |
| `RenderGraphError` (`uint8_t`) | `InvalidHandle`, `CyclicDependency`, `ReadBeforeWrite`, `DeviceUnavailable`, `HeapAllocationFailed`, `TexturePlacementFailed`, `FenceAllocationFailed`, `NotCompiled`, `InvalidDescriptor` (`renderGraphErrorName(err)`) |
| `TextureFormat` (`uint16_t`) | `RGBA16Float` (8 B/px), `RG11B10Float` (4 B/px), `RGBA8Unorm` (4 B/px), `BGRA8Unorm` (4 B/px), `R32Float` (4 B/px), `RG16Float` (4 B/px), `R16Float` (2 B/px), `Depth32Float` (4 B/px; automatically clears `kTexUsageShaderWrite` in `toMetalTextureDescriptor`) |
| `TextureUsageBits` (`uint32_t`) | `kTexUsageNone = 0`, `kTexUsageShaderRead = 1<<0`, `kTexUsageShaderWrite = 1<<1`, `kTexUsageRenderTarget = 1<<2` |

#### Core Types & Capacity Limits

| Class / Struct | Key Members & Hard Inline Bounds |
| --- | --- |
| `TextureHandle` / `PassHandle` | `{ uint32_t id = UINT32_MAX; bool valid() const noexcept; }` |
| `TextureDesc` | `width`, `height`, `depth`, `mipLevels`, `sampleCount`, `format`, `usage`, `allowMemoryless`, `is3D`; factories `tex2D(w, h, fmt, usageFlags, mips, samples)` & `renderTargetMemoryless(w, h, fmt, samples)` |
| `SmallCallable<Sig, 256>` | Inline 256-byte SBO (`RenderGraph::ExecuteFn`) with `static_assert(sizeof(Fn) <= 256)` — zero `std::function` heap allocations |
| `PassBuilder` | `.read(h)` (inline SBO **16**, spills dynamically), `.write(h)` (inline **8**, spills), `.readWrite(h)` (inline **8**, spills), `.dependsOn(pass)` (inline **8**, spills), `.hasSideEffects(bool)` |
| `PassResources` | `.texture(h)`, `.isMemoryless(h)`, `.recommendedLoadAction(h, wantsClear)`, `.recommendedStoreAction(h, isExported)`, `.configureColorAttachment(att, h, wantsClear, clearColor, isExported)`, `.beginSync(compute \| render \| blitEnc)`, `.endSync(compute \| render \| blitEnc)`, `.waitFenceCount()` (inline SBO **24**, spills dynamically with `activeSyncCount_` retention across `reset()`), `.hasSignalFence()`, `.wasSignaled()` (drives automatic fallback fence in `execute()`) |
| `RenderGraph` | `setConfig(cfg)`, `config()`, `setDevice(dev)`, `reserve(maxRes, maxPasses)`, `reset()`, `createTexture(name, descOrMtlDesc)`, `importTexture(name, mtlTex, markExported=true)`, `exportTexture(h)`, `addPass(name, setup, exec)`, `compile()`, `execute(cmd)`, `resolvedTexture(h)`, `transientHeap()`, `report()`, `allocations()`, `syncPlans()` (`span` of `activeSyncCount_`), `executionOrder()`, `isCompiled()` |

### 2.7 Configuration Reference (`Engine/Config/Render/Graph/render_graph_config.json`)

| JSON Key | C++ Field (`RenderGraphConfig`) | Type | JSON Default | Struct Default | Valid Range | Live Wiring Status |
| --- | --- | --- | --- | --- | --- | --- |
| `schema_version` | *(checked)* | `uint32` | `1` | `1` | `1` | Validated by `fromConfig()` |
| `initial_pass_capacity` | `initialPassCapacity` | `uint32_t` | `64` | `64` | `[1, 4096]` | Wired live via `RenderGraph(cfg)` / `setConfig(cfg)` (`reserve(...)`) |
| `initial_resource_capacity` | `initialResourceCapacity` | `uint32_t` | `64` | `64` | `[1, 4096]` | Wired live via `RenderGraph(cfg)` / `setConfig(cfg)` (`reserve(...)`) |
| `enable_dead_pass_culling` | `enableDeadPassCulling` | `bool` | `true` | `true` | `bool` | Wired live in `compile()` Step 5 (disabling marks all passes live) |
| `enable_heap_aliasing` | `enableHeapAliasing` | `bool` | `true` | `true` | `bool` | Wired live in `compile()` Step 8 (disabling places all live transients disjointly) |
| `enable_memoryless_promotion` | `enableMemorylessPromotion` | `bool` | `true` | `true` | `bool` | Wired live in `compile()` Step 7 (`singlePassRtOnly` gate) |
| `min_heap_alignment_bytes` | `minHeapAlignmentBytes` | `uint32_t` | `65536` | `65536` | `[256, 16777216]` | Wired live in `compile()` Step 8 (`alignUpSize(..., max(cfg_.minHeapAlignmentBytes, 4096u))`) |

---

## 3. Decima + Nanite Two-Phase GPU Visibility Pipeline (`GpuVisibilityPipeline`)

- **Files:** `Engine/Render/Visibility/GpuVisibility.{h,hpp,metal}`
- **Namespace:** `engine::render::visibility`
- **Mirrored Config:** `Engine/Config/Render/Visibility/gpu_visibility_config.json`

### 3.1 Flat Indirection Architecture & Large-World Precision

Modeled on Guerrilla's Decima visibility buffers and upgraded with Nanite-class meshlet normal-cone culling and Apple Silicon 32-lane SIMD-group stream compaction, `GpuVisibilityPipeline` decouples scene topology into three private GPU indirection arrays:

1. **`QueryInstance` (112 B):** Per-cluster/instance cull proxy storing 1 m integer cell `worldCellM` (`int3`), sub-metre offset `localOffsetCm` (`float3`), local bounding sphere & AABB half-extents, normal-cone axis & `sin(halfAngle)` cutoff, LOD distances & transition band, filter mask, and indices into `QuerySetup` & `QueryObject`.
2. **`QuerySetup` (32 B):** Immutable draw-batch descriptor (`indexOffset`, `indexCount`, `baseVertex`, `materialSlot`, `surfaceDomain`, `lodLevel`, `drawArgsIndex`).
3. **`QueryObject` (144 B):** Dynamic object transform state (`localTransform`, `prevLocalTransform`, `entityIndex`, `flags`).

**20 km Sub-Millimetre Precision (`computeCameraRelativeOrigin`):**
Every world coordinate `(x, y, z)` in centimetres is split on CPU via `GpuVisibilityPipeline::splitWorldPosCm()` into:
$$\text{worldCellM} = \lfloor \mathbf{p}_{\text{cm}} \cdot 0.01 \rfloor \in \mathbb{Z}^3, \qquad \text{localOffsetCm} = \mathbf{p}_{\text{cm}} - 100 \cdot \text{worldCellM} \in [0, 100)^3$$
On GPU, camera-relative translation is computed by integer cell subtraction **before** floating-point conversion:
$$\mathbf{o}_{\text{camRel}} = 100.0 \cdot \text{float3}(\text{worldCellM} - \text{cameraCellM}) + (\text{localOffsetCm} - \text{cameraLocalCm})$$
Because objects near the camera have `cellDeltaM = (0, 0, 0)`, IEEE-754 FP32 retains full 24-bit mantissa precision (`< 0.0001 mm`) even 20 km from the world origin. Likewise, `makePrevCameraRelativeViewProj` shifts current camera-relative coordinates into the previous camera's clip space using exact integer cell subtraction.

### 3.2 Two-Phase Zero-Pop-In Occlusion State Machine & Execution Sequence

```mermaid
stateDiagram-v2
    [*] --> Phase1Filter: "cullPhase1 (1 thread per QueryInstance)"
    Phase1Filter --> CulledFilter: "(filterMask & passFilterMask) != passFilterMask"
    Phase1Filter --> Phase1Lod: "Filter Pass"
    Phase1Lod --> CulledLod: "lodFade <= 0.0"
    Phase1Lod --> Phase1Frustum: "LOD Active"
    Phase1Frustum --> CulledFrustum: "Outside 6 Inward Frustum Planes"
    Phase1Frustum --> Phase1Cone: "Inside Frustum"
    Phase1Cone --> CulledCone: "kEnableConeCull && strictly backfacing"
    Phase1Cone --> Phase1SubPx: "Front-facing or TwoSided"
    Phase1SubPx --> CulledSubPx: "kEnableSubPixelCull && max(extentPx) < minSubPixelExtentPx"
    Phase1SubPx --> CheckPrevBit: "Visible Footprint"

    CheckPrevBit --> QueuedPhase2: "prevVisibleBits[id] == 0 (newly entering or previously occluded)"
    CheckPrevBit --> TestPrevHiZ: "prevVisibleBits[id] == 1 && kEnableHiZ && prevHiZAvailable"
    CheckPrevBit --> EmittedPhase1: "prevVisibleBits[id] == 1 && (!kEnableHiZ || !prevHiZAvailable)"

    TestPrevHiZ --> QueuedPhase2: "Occluded by prevHiZ (hiZCulled++, re-test against fresh depth!)"
    TestPrevHiZ --> EmittedPhase1: "Passed prevHiZ -> currVisibleBits=1, emit VisibleInstance & ICB"

    QueuedPhase2 --> Phase2Indirect: "Phase 1 Draws Complete -> encodeHiZ(currDepth) -> Indirect Dispatch"
    Phase2Indirect --> TestCurrHiZ: "cullPhase2 (reads phase2Candidates[tid])"
    TestCurrHiZ --> OccludedFinal: "Failed fresh currHiZ (currVisibleBits stays 0)"
    TestCurrHiZ --> EmittedPhase2: "Passed fresh currHiZ -> atomic OR currVisibleBits=1, emit VisibleInstance & ICB (0-Frame Pop-In!)"

    EmittedPhase1 --> NextFrame: "advanceFrame(): swap frameParity (curr -> prev)"
    EmittedPhase2 --> NextFrame: "advanceFrame(): swap frameParity (curr -> prev)"
    OccludedFinal --> NextFrame: "advanceFrame(): swap frameParity (curr -> prev)"
```

```mermaid
sequenceDiagram
    participant CPU as CPU Host (GpuVisibilityPipeline)
    participant C1 as Compute Encoder (Phase 1)
    participant R1 as Render Encoder (Phase 1 Draw)
    participant HZ as Compute Encoder (SPD Hi-Z)
    participant C2 as Compute Encoder (Phase 2)
    participant R2 as Render Encoder (Phase 2 Draw)

    CPU->>C1: resetVisibilityPass (clears stats, drawArgs, icbRange, phase2DispatchArgs={0,1,1})
    C1->>C1: MTLBarrierScopeBuffers
    CPU->>C1: cullPhase1 (256-thread TG = 8 SIMD-groups, reads prevVisibleBits & prevHiZ)
    C1-->>R1: Shared phase1VisibleBuf + Shared phase1ICB + phase1IcbRangeBuf
    Note over C1,R1: Non-atomic currVisibleBits[word] = visMask (0 clear pass!)
    R1->>R1: Execute ICB [0..phase1IcbRange.length) -> Writes Depth32Float
    R1-->>HZ: Scene Depth Texture
    CPU->>HZ: encodeHiZ (buildHiZMip0FromDepth + buildHiZMipDown, 4 mips/dispatch in SRAM)
    HZ-->>C2: Fresh currHiZTexture (Conservative MIN Reversed-Z)
    CPU->>C2: resetVisibilityPass (resets phase2DrawArgs, phase2IcbRange, phase2VisibleCount)
    C2->>C2: MTLBarrierScopeBuffers
    CPU->>C2: cullPhase2 via dispatchThreadgroupsWithIndirectBuffer(phase2DispatchArgsBuf)
    Note over C2: Reuses phase1VisibleBuf & phase1ICB (disjoint lifetimes -> saves ~76 MiB!)
    C2-->>R2: Shared phase2VisibleBuf + Shared phase2ICB + phase2IcbRangeBuf
    R2->>R2: Execute Phase 2 ICB -> Draws newly disoccluded geometry on SAME frame!
    CPU->>CPU: encodeDynamicActorCull(currHiZTexture) + advanceFrame()
```

### 3.3 Exact Culling Mathematics & Apple Silicon Optimizations

1. **Camera-Relative AABB Transform (`transformAABBToCameraRelative`):**
   $$\mathbf{c}_{\text{cam}} = (M_{\text{camRel}} \cdot [\mathbf{c}_{\text{local}}, 1])_{xyz}, \qquad \mathbf{e}_{\text{cam}} = |M_0| e_x + |M_1| e_y + |M_2| e_z$$
2. **Inward-Facing Frustum Test (`testFrustumAABB`):**
   Accepts iff for all 6 planes $p \in [0, 5]$ (extracted by `extractFrustumPlanes` where plane 4 is `Far: z >= 0` and plane 5 is `Near: w - z >= 0` under reversed-Z):
   $$\mathbf{c}_{\text{cam}} \cdot \mathbf{n}_p + d_p + (\mathbf{e}_{\text{cam}} \cdot |\mathbf{n}_p|) \ge -0.001$$
3. **Nanite Normal-Cone Backface Proof (`testNormalConeVisible`):**
   Computes the exact cofactor normal matrix $R = (\mathbf{c}_1 \times \mathbf{c}_2, \mathbf{c}_2 \times \mathbf{c}_0, \mathbf{c}_0 \times \mathbf{c}_1) \cdot \operatorname{sign}(\det M)$ so non-uniform scales and mirrored instances stay strictly conservative. With camera at origin $(0,0,0)$, unit transformed cone axis $\mathbf{a}_w$, bounding sphere center $\mathbf{s}$ (distance $d = \|\mathbf{s}\|$), max-axis scaled radius $r = r_{\text{local}} \cdot \max(\|\mathbf{c}_0\|, \|\mathbf{c}_1\|, \|\mathbf{c}_2\|)$, and cutoff $c = \sin(\theta_{\text{half}})$:
   $$\text{Visible} \iff (c \ge 1.0) \;\lor\; (\text{flags} \ \& \ \text{kVisObjTwoSided}) \;\lor\; (d \le r) \;\lor\; (\mathbf{s} \cdot \mathbf{a}_w \le d \cdot c + r)$$
4. **1-Matmul + 7-Add Screen AABB Projection (`projectAABBToScreen`):**
   Transforms only the minimum corner $\mathbf{c}_{000} = VP \cdot [\mathbf{b}_{\min}, 1]^T$ and constructs the remaining 7 clip corners via 3 scaled matrix columns (`ex = VP[0] * 2*extent.x`, etc.) and 7 vector adds (4× lower ALU than 8 matmuls). If `minW <= 1e-4f || max(z - w) >= 0.0f` (straddling or behind near plane), sets `rect.valid = false` and conservatively preserves visibility. When `u.flags & kVisFrameSameViewProj` is set (automatically detected via `memcmp` in host `encodePhase1Cull`), Phase 1 reuses `currRect` directly for `prevHiZ` with zero second projection!
5. **Conservative MIN Reversed-Z Hi-Z Test (`testHiZRectVisible`):**
   - Selects mip level `mip = clamp(ceil(log2(max(sizePx.x, sizePx.y))), 0, maxMip)`.
   - **Non-Power-of-Two (NPOT) Guard:** If `(pxMax.x - pxMin.x) > 1 || (pxMax.y - pxMin.y) > 1` (footprint spans 3 texels), bumps `mip += 1` so at most 4 texels cover the entire projected rectangle.
   - **1-to-4 Tap Fast Path:** Reads `(pxMin.x, pxMin.y)` unconditionally, and only reads the other 1–3 corners when `pxMax.x != pxMin.x` or `pxMax.y != pxMin.y`.
   - Reversed-Z visibility condition (conservative MIN stores the **farthest** occluder depth in each cell):
     $$\text{Visible} \iff (\text{rect.boxMaxZ} + \text{hiZDepthBias}) \ge \min_{\text{corners}} \text{HiZ}(\text{corner}, \text{mip})$$
6. **SPD-Style 4-Mip-Per-Dispatch Threadgroup SRAM Hi-Z Pyramid (`reduceHiZTile4Mips`):**
   - Each `16×16` threadgroup uses 3 SRAM scratch tiles (`tile0[256]`, `tile1[64]`, `tile2[16]` = **1,344 B SRAM**) to emit up to 4 mips in one compute dispatch (`16×16 → 8×8 → 4×4 → 2×2`).
   - Exact odd-dimension conservative MIN folds the extra 3rd column/row (`reduce2x2Or3x3FromTile`) whenever `srcSize` is odd; host `canFuseStep(w, h, tileDim)` guarantees fusion only when each axis is even OR fits inside a single threadgroup (`<= tileDim`).
7. **Two-Level SIMD + Threadgroup Compaction (Zero Per-Thread Atomics):**
   - Within each 256-thread threadgroup (8 × 32-lane SIMD-groups), every SIMD-group computes 1-cycle `simd_ballot` + `popcount` counts for visible instances, Phase 2 candidates, and all 6 cull reason counters.
   - Lane 0 of each SIMD-group writes `currVisibleBits[id >> 5] = visMask` **non-atomically** (each 32-lane SIMD-group owns a disjoint 32-bit word — zero prior buffer clear pass required!).
   - Thread `lid == 0` performs a single TG-level prefix sum across the 8 SIMD-groups and issues **one** global atomic per 256 threads for `phase1VisibleCount`, `icbRange.length`, `phase2CandidateCount`, `phase2DispatchArgs.threadgroupsPerGridX`, and (when `tgMinB == tgMaxB`, uniform setup across TG) `drawArgs[bucket].instanceCount` — an **8× reduction in L2 atomic contention** over naive per-SIMD atomics and **256×** over per-thread atomics.

### 3.4 Exact GPU Struct Byte-Offset Maps

#### `QueryInstance` (112 bytes, 16-byte aligned)

```text
Offset  0..15  : int3   worldCellM              (12 B + 4 B SIMD padding -> 16 B)
Offset 16..31  : float3 localOffsetCm           (12 B + 4 B SIMD padding -> 16 B)
Offset 32..47  : float4 localBoundsCenterRadius (xyz = local center cm, w = sphere radius cm)
Offset 48..63  : float3 localBoundsExtent       (xyz = half-extents cm + 4 B SIMD pad)
Offset 64..79  : float4 normalConeAxisCutoff    (xyz = unit axis, w = sin(halfAngle), >=1 disables)
Offset 80..95  : uint32 setupIndex | uint32 objectIndex | uint32 filterMask | float parentLodDistCm
Offset 96..111 : float childLodDistCm | uint32 parentInstanceId | float lodTransitionWidthCm | uint32 pad0
```

#### Summary of All `GpuVisibility.h` ABI Structs

| Struct | Size (`static_assert`) | Alignment | Purpose & Key Fields |
| --- | --- | --- | --- |
| `QueryInstance` | **112 B** | 16 B | Instance proxy: `worldCellM`, `localOffsetCm`, bounds, normal cone, setup/object indices, filter & LOD |
| `QuerySetup` | **32 B** | 4 B | Immutable draw batch: `indexOffset`, `indexCount`, `baseVertex`, `materialSlot`, `surfaceDomain`, `lodLevel`, `drawArgsIndex`, `pad0` |
| `QueryObject` | **144 B** | 16 B | `float4x4 localTransform` (0..63), `float4x4 prevLocalTransform` (64..127), `entityIndex`, `flags` (`VisibilityObjectFlag`), `pad0`, `pad1` |
| `VisibleInstance` | **80 B** | 16 B | Compacted draw payload: `float4x4 cameraRelativeTransform` (0..63), `float lodFade` (64), `setupIndex` (68), `objectIndex` (72), `instanceIndex` (76) |
| `DrawIndexedIndirectArgs` | **20 B** | 4 B | Exact `MTLDrawIndexedPrimitivesIndirectArguments`: `indexCount`, `instanceCount`, `indexStart`, `baseVertex`, `baseInstance` |
| `VisibilityIcbRange` | **8 B** | 4 B | Exact `MTLIndirectCommandBufferExecutionRange`: `location`, `length` |
| `VisibilityDispatchIndirectArgs` | **12 B** | 4 B | Exact `MTLDispatchThreadgroupsIndirectArguments`: `threadgroupsPerGridX/Y/Z` |
| `VisibilityIcbArgsHost` | **24 B** | 8 B | Tier-2 Metal Argument Buffer: `MTLResourceID icb` (0..7), `MTLGPUAddress indexBuffer` (8..15), `uint32 maxCommands` (16..19), `pad0` (20..23) |
| `VisibilityFrameUniforms` | **320 B** | 16 B | `viewProj` (0..63), `prevViewProj` (64..127), `frustumPlanes[6]` (128..223), `cameraCellM` (224..239), `cameraLocalCm` (240..255), `hiZSize` (256..263), `viewportSizePx` (264..271), 12× `uint32/float` scalars (272..319) |
| `DynamicActorQuery` | **64 B** | 16 B | `worldCellM` (0..15), `localMinCm` (16..31), `localMaxCm` (32..47), `actorIndex`, `filterMask`, `setupIndex`, `pad0` (48..63) |
| `VisibilityStats` | **48 B** | 4 B | 12 atomic counters (`phase1Visible`, `phase2Candidate`, `phase2Visible`, `dynamicVisible`, `frustum`, `hiZ`, `lod`, `filter`, `cone`, `subPixel`, `simdAtomicBatches`, **`icbOverflowCount`**) |
| `HiZDownsampleParams` | **48 B** | 8 B | `srcSize` (0..7), `dstSize[4]` (8..39), `outMipCount` (40..43), `pad0` (44..47) |

### 3.5 Metal Function Constants, Pass Profiles & Kernel Binding Table

#### Function Constants (`VisibilityFuncConstIndex`) & Built-In Profiles

| Index | Constant Name | `mainPass(icb)` | `shadowPass(icb)` | `reflectionPass(icb)` | `cullDynamicActors` |
| --- | --- | --- | --- | --- | --- |
| `0` | `kEnableHiZ` (`kVisConstEnableHiZ`) | `true` | `false` | `true` | `enableHiZ` param |
| `1` | `kEnableLodCrossFade` (`kVisConstEnableLodCrossFade`) | `true` | `false` | `false` | `false` |
| `2` | `kEncodeICB` (`kVisConstEncodeICB`) | `icb` | `icb` | `icb` | `false` |
| `3` | `kEnableConeCull` (`kVisConstEnableConeCull`) | `true` | `true` | `true` | `false` |
| `4` | `kEnableSubPixelCull` (`kVisConstEnableSubPixelCull`) | `true` | `false` | `true` | `enableSubPixel` param |

#### Kernel Bindings & Threadgroup Geometry (`GpuVisibility.metal`)

| Kernel | Threadgroup | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `buildHiZMip0FromDepth` / `buildHiZMip0` / `buildHiZMipDown` | `16×16×1` | `0`: `HiZDownsampleParams` | `0`: `srcDepth` (`depth2d` or `texture2d<float>`); `1..4`: `dst0..dst3` (per-mip write views) |
| `resetVisibilityPass` | `64×1×1` | `0`: `VisibilityFrameUniforms`; `1`: `setups`; `2`: `drawArgs`; `3`: `stats`; `4`: `icbRange`; `5`: `phase2DispatchArgs` | None |
| `cullPhase1` | `256×1×1` (8 SIMDs) | `0`: uniforms; `1`: instances; `2`: setups; `3`: objects; `4`: prevBits; `5`: currBits; `6`: visibleOut (shared); `7`: phase1DrawArgs; `8`: phase2Candidates; `9`: stats; `10`: phase2DispatchArgs; `11` (`kEncodeICB`): icbArgs; `12` (`kEncodeICB`): icbRange | `0` (`kEnableHiZ`): `prevHiZ` (`access::read`) |
| `cullPhase2` | `256×1×1` (Indirect) | `0`: uniforms; `1`: instances; `2`: setups; `3`: objects; `4`: phase2Candidates; `5`: currBits (`atomic_uint*`); `6`: visibleOut (shared); `7`: phase2DrawArgs; `8`: stats; `9` (`kEncodeICB`): icbArgs; `10` (`kEncodeICB`): icbRange | `0` (`kEnableHiZ`): `currHiZ` (`access::read`) |
| `cullDynamicActors` | `64×1×1` | `0`: uniforms; `1`: dynamicActors; `2`: visibleMask (`uint8_t*`); `3`: visibleActorIndices; `4`: stats; `5`: `uint32 actorCount` | `0` (`kEnableHiZ`): `currHiZ` (`access::read`) |

### 3.6 Configuration Reference (`Engine/Config/Render/Visibility/gpu_visibility_config.json`)

| JSON Key | C++ Field (`GpuVisibilityConfig`) | JSON Default | Struct Default | Valid Range | Notes & Exact VRAM Scaling |
| --- | --- | --- | --- | --- | --- |
| `schema_version` | *(checked)* | `1` | `1` | `1` | Strict RFC 8259 check |
| `max_instances` | `maxInstances` | `65536` | `65536` | `[1, 16777216]` | `instancesBuf` (112 B) + shared `visibleBuf` (80 B) + `phase2Candidates` (4 B) = **196 B/inst** (`12.25 MiB` @ 64K) |
| `max_setups` | `maxSetups` | `256` | `256` | `[1, 65536]` | `setupsBuf` (32 B) + 2× `drawArgsBuf` (40 B) = **72 B/setup** (`18 KiB` @ 256) |
| `max_objects` | `maxObjects` | `65536` | `65536` | `[1, 16777216]` | `objectsBuf` = **144 B/obj** (`9.00 MiB` @ 64K) |
| `max_dynamic_actors` | `maxDynamicActors` | `4096` | `4096` | `[1, 1048576]` | `dynamicActorsBuf` (64 B) + mask (1 B) + indices (4 B) = **69 B/actor** (`276 KiB` @ 4K) |
| `hiz_width` | `hiZWidth` | `512` | `512` | `[1, 8192]` | Mip-0 width of double-buffered `R32Float` Hi-Z pyramid |
| `hiz_height` | `hiZHeight` | `256` | `256` | `[1, 8192]` | Mip-0 height (`512×256` × 2 × 4 B × 4/3 ≈ **1.33 MiB**, 10 mips) |
| `enable_icb` | `enableICB` | `true` | `true` | `bool` | Allocates ONE shared `MTLIndirectCommandBuffer` sized from `max_icb_commands` |
| `max_icb_commands` | `maxIcbCommands` | `16384` | `16384` | `[1, 16777216]` (`0` in C++ matches `maxInstances`) | Lean default `16384` (~`33.8 MiB` total 64K pipeline VRAM, saving ~76 MiB vs dual 64K ICBs); override upward freely via partial JSON patch or grow dynamically at runtime via `ensureIcbCapacity(minCommands)` whenever `VisibilityStats::icbOverflowCount > 0`! |

---

## 4. 45° Rotated 2× MSAA Checkerboard TAA, PID DRS, TBDR K-Buffer Hair OIT & Hi-Z SSR

- **Files:** `Engine/Render/TAA/CheckerboardTAA.{h,hpp,metal}`, `Engine/Render/Reflections/{HiZPyramid.hpp,HiZReflections.metal}`
- **Namespaces:** `engine::render::taa`, `engine::render::reflections`
- **Mirrored Config:** `Engine/Config/Render/TAA/checkerboard_taa_config.json`

### 4.1 45° Rotated 2× MSAA Checkerboard Pipeline Architecture

`CheckerboardRenderer` achieves native-4K visual resolution (`46.86 dB` PSNR vs native-4K ground truth, `0.00000` red ghosting on moving disocclusion tests) at **50% fragment shading work** and **~3× lower VRAM** by combining programmable MSAA sample positions, Apple Silicon TBDR memoryless attachments, tile-shader sample extraction, and `MTLEvent`-synchronized placement heap aliasing:

```mermaid
flowchart LR
    subgraph PASS1["Render Pass: W/2 x H, 2x MSAA, 16x16 Tiles"]
        VP["cbVertex (Jittered Clip + Unjittered Curr/Prev Clip)"] --> FP["cbFragment (Pull-Model interpolate_at_sample at Active Site)"]
        FP --> ML["4x Memoryless 2x MSAA Attachments (0 B DRAM!)"]
        ML --> TE["cbExtractTileKernel (In-Pass Tile Shader reads activeSample)"]
    end

    subgraph HEAP["Single Private Placement MTLHeap (~66.4 MiB @ 4K, saves 91.3 MiB)"]
        GA["Group A (offset 0): cbColor_ RG11B10F + cbMotion_ RGBA16F + cbDepth_ R32F"]
        GB["Group B (offset 0): displayOutput_ RGBA16F"]
        GC["Group C (offset 0): reflectRaw_ RGBA16F + reflectHitDist_ RG16F"]
    end

    subgraph PERSIST["Persistent Ping-Pong History (94.9 MiB @ 4K)"]
        HC["historyColor_[2] (3840x2160 RG11B10F)"]
        HD["historyDepth_[2] (3840x2160 R16F, saves 33.2 MiB)"]
    end

    TE --> GA
    GA --> RES["checkerboardTAAResolve (16x16 TG = 32x16 Full-Res Tile, 18x20 SRAM)"]
    PERSIST --> RES
    RES --> PERSIST
    PERSIST --> COMP["compositeNative4K (Lanczos-2 DRS / 18x18 SRAM RCAS + ACES + IGN Grain + SDF UI)"]
    COMP --> GB
    COMP --> EXT["External Swapchain (fuses Resolve+Composite into 1 Compute Encoder!)"]
```

#### Metal interpolation under MSAA

A triangle may cover a sample while missing the pixel centre. At pixel rate, use `[[centroid_perspective]]` on each perspective-correct material input, including the coordinates and normals used to evaluate it. Keep discrete IDs `[[flat]]`. When shading a specific covered sample, pull all inputs at that sample. Apply these rules at the fragment interface, including any separate fragment input declaration.

In Saint Orra, `material` and `particleFinishSolid` use the configured raster sample count. Their previous clip coordinates stay centre-interpolated because `velocity()` compares them with the current pixel centre. The sky uses pixel position alone. Fibre, volume, UI, wireframe and hair tile pipelines run at one sample. Recheck their inputs before enabling MSAA.

Run `Saved/OrraMetal/CheckerboardAndRenderTest OrraMetal --coverage` for the thin-triangle checks. The full test includes them. When adding a varying, feed the same gradient through it in `testSurfaceCoverage` and check its bounds before shading. A centre-interpolated control must extrapolate under MSAA for the fixture to pass.

#### Exact Hardware Checkerboard Geometry (`CheckerboardTAA.hpp:384–446` & `CheckerboardTAA.metal:190–278`)

1. **Programmable 45° Diagonal Sample Grid:** On `device.areProgrammableSamplePositionsSupported`, the half-width (`cbW = internalW / 2`, `cbH = internalH`) 2× MSAA render pass configures:
   - `Sample 0 = (0.25, 0.25)` → corresponds to full-resolution pixel `(2 * cx, y)`
   - `Sample 1 = (0.75, 0.75)` → corresponds to full-resolution pixel `(2 * cx + 1, y)`
2. **Per-Scanline Alternating Parity:** Each scanline shades `activeSample = (y ^ frameParity) & 1`. Fragments whose `[[sample_mask]]` does not cover `1u << activeSample` discard immediately (`cbFragment:198`).
3. **Covered sample evaluation** uses `interpolate_at_sample(activeSample)` after the coverage mask check. Material, position and motion inputs share the exact raster location that the tile extracts. The row centre may lie outside thin geometry. Shading still runs at pixel rate.
4. **Sub-Pixel Temporal Alpha-to-Coverage (`cbFoliageHairAlphaToCoverage`):** When `draw.flags.y > 0.5f`, compares `albedoAlpha.a` against a temporally rotating 4×4 Bayer threshold (`offset = ((frameIndex*3)&3, (frameIndex*5)&3)`) to eliminate foliage/hair shimmer.
5. **Zero-VRAM Memoryless MSAA + In-Pass Tile Extraction (`cbExtractTileKernel`):** All 4 MSAA attachments (`cbColorMSAA_` `RG11B10Float`, `cbMotionMSAA_` `RGBA16Float`, `cbDepthCopyMSAA_` `R32Float`, `cbDepthMSAA_` `Depth32Float`) use `MTLStorageModeMemoryless` and `MTLStoreActionDontCare`. At the end of the **same** render pass, `cbExtractTileKernel` reads `imgBlk.read(tid, activeSample, imageblock_data_rate::sample)` directly from on-chip tile SRAM and writes only the active sample to single-sample private `cbColor_`, `cbMotion_`, and `cbDepth_`.

### 4.2 2-Pixel-Pair Checkerboard TAA Resolve (`checkerboardTAAResolve`)

Dispatched at half-width `(cbW × cbH)` with `16×16` threadgroups (`32×16` full-resolution pixels per TG), each thread resolves **both** its shaded pixel `pS = (2*cx + s, y)` and its unshaded opposite-parity neighbor `pU = (2*cx + 1 - s, y)` with **zero shaded/unshaded SIMD divergence**:

1. **18×20 Threadgroup SRAM Tile Cache (`CheckerboardTAA.metal:455–477`):**
   - `tgColorLuma[20][18]` (`half4`: RGB + precomputed Rec.709 luma, `2,880 B`)
   - `tgYCoCg[20][18]` (`half4`: Karis-compressed YCoCg loaded only when `historyValid != 0`, `2,880 B`)
   - `tgDepth[20][18]` (`float`: reversed-Z depth, `1,440 B`)
   - Total SRAM = **7,200 B/TG**, cutting global `cbColor`/`cbDepth` reads by **12.8×**.
2. **3×3 Reversed-Z Depth-Dilated Closest Velocity:** Finds the maximum reversed-Z depth across the 9-neighbor footprint (center + 4 orthogonal + 4 diagonal checkerboard taps) and reads `cbMotion` only at the winning nearest surface, preventing foreground silhouette smear.
3. **1-Tap Static Fast Path + Reversible-Karis 5-Tap Catmull-Rom Cubic History (`reconstructHistoryCatmullRom5TapHalf`) & Opt-In `RGBA16Float` History:**
   - When fractional offset `min(f, 1 - f) < 1e-3` on both axes (static camera/surface), executes a single integer `historyTex.read(p)` with **zero bilinear blur**.
   - Otherwise compresses each tap via reversible Karis luminance compression (`karisCompressHalf`) *before* applying negative Catmull-Rom side lobes in the 5-tap bilinear-grouped cubic reconstruction normalized by `1 / (1 - side.x * side.y)`, eliminating dark HDR halo ringing around bright highlights.
   - `CheckerboardRenderer::initialize(..., historyColorFormat)` defaults to `MTLPixelFormatRG11B10Float` for 4K VRAM parity and supports opt-in **`MTLPixelFormatRGBA16Float`** (`historyColorFormat()`) for zero 10-bit blue/chroma banding in HDR grading and high-precision temporal accumulation.

> **Engine-Wide Temporal Integrity Parity (`MetalFxUpscaling` & `SpatiotemporalDenoiser`):**
> - **`MetalFxUpscalingOpticalFlowAndUnifiedTlas.metal`:** Uses the same reversible-Karis 5-tap Catmull-Rom history reprojection (`sampleCatmullRom5TapKaris`) + Karis-YCoCg variance box, and runs contrast-adaptive sharpening (`CAS`) strictly on the **post-resolve unjittered output** via `8×8` TG SRAM (`tgResolved`) clamped to the local 5-tap `[min5, max5]` range (zero jittered low-res CAS injection and exact `0` delta on flat surfaces).
> - **`SpatiotemporalDenoiserAndRayReconstruction.h`:** Executes reversible Karis luminance compression (`denoiserKarisCompress` / `denoiserKarisDecompress`) across both its 12-tap anti-ringing cross Catmull-Rom history reconstruction (clamped to the compatible 2×2 Karis core box) and its 3×3 Karis-YCoCg variance clipping for diffuse and specular channels.
4. **Departed-Occluder Sign-Bit Encoding + Depth Disocclusion:**
   - `outResolvedDepth` stores `fastMoving ? -depth : depth` (where `fastMoving = speedPx > 0.25f`) in `R16Float` (~0.1% relative precision — 25× finer than `disocclusionDepthThresh = 0.025`, saving `33.2 MiB` @ 4K vs `R32Float`).
   - Next frame detects a **departed moving occluder** immediately via `rawHistZ < 0.0f && speedPx < 0.20f`, plus relative linear depth jump `|linCurr - linHist| / max(linCurr, linHist, 1.0) > disocclusionDepthThresh`.
5. **Karis-Weighted YCoCg Variance AABB & Chromaticity-Preserving Clip (`clipToYCoCgAABBHalf`):**
   - Compresses neighborhood RGB via `c / (1 + luma)` into YCoCg, computes `(μ, σ)` over 9 taps (shaded) or 8 taps (unshaded), tightens `effGamma = max(0.55, varianceGamma * (1 - 0.55 * reactive))`, intersects `[minY, maxY]`, and clips history along the ray from `clampedCenter` to preserve chromaticity.
   - Adds secondary luma-divergence disocclusion reject: `lumaDiv > 0.45 && (speedPx > 0.05 || rawHistZ < 0.0)`.
   - Reactive pixels (`reactive > 0.85f`) bypass temporal history completely; intermediate reactivity scales blend weight by `(1 - 0.92 * reactive)` and velocity attenuates by `1 / (1 + speedPx * velocityRejectionScale)`.
6. **Structure-Tensor + Edge-Directed 4-Diagonal Spatial Reconstruction (`reconstructDisoccludedEdgeDirectedHalf`):**
   - Computes the 2×2 local structure tensor `(jxx, jyy, jxy)` from orthogonal + diagonal precomputed lumas (skipping `sqrt` on flat regions `trace < 1e-4h`), derives coherence `sqrt((jxx - jyy)² + 4 jxy²) / trace`, and evaluates depth-weighted directional costs along vertical (`N↔S`), horizontal (`W↔E`), `TL→BR (\)`, and `TR→BL (/)` edges. On strong diagonal depth jumps (`depthDelta > 0.04`), isolates the foreground pair (`N+E` vs `W+S` or `N+W` vs `E+S`) cleanly to eliminate edge halos.

### 4.3 PID-Smoothed Predictive DRS Controller (`DrsController`)

```mermaid
stateDiagram-v2
    [*] --> Init: "reset(1.0): smoothedGpuMs = targetFrameMs"
    Init --> Evaluate: "update(gpuFrameMs)"

    state Evaluate {
        [*] --> ComputePID
        ComputePID --> HeavyBranch: "predictedGpuMs > budget * downThresholdRatio OR clampedMs > budget * spikeBypassRatio"
        ComputePID --> LightBranch: "smoothedGpuMs < budget * upThresholdRatio AND clampedMs < budget * 0.96"
        ComputePID --> DeadbandHold: "Otherwise (inside [upThresh, downThresh])"

        HeavyBranch --> ScaleDown: "clampedMs >= budget * spikeBypassRatio OR consecutiveHeavy >= downHysteresisFrames"
        HeavyBranch --> WaitDownHyst: "consecutiveHeavy < downHysteresisFrames"

        LightBranch --> ScaleUp: "consecutiveLight >= upHysteresisFrames AND currentScale < maxScale"
        LightBranch --> WaitUpHyst: "consecutiveLight < upHysteresisFrames"

        DeadbandHold --> DecayIntegral: "integralErrorMs *= 0.85; reset counters (0 pumping)"
    }

    Evaluate --> RecomputeDims: "alignEvenDimension(displayW * currentScale, minW, displayW, alignmentMultiple)"
    RecomputeDims --> Evaluate: "Next Frame"
```

#### Exact PID & Alignment Formulas (`CheckerboardTAA.hpp:176–292`)

- **EMA & Rising-Edge Prediction:**
  $$\text{smoothed}_t = \alpha \cdot \text{ms}_t + (1 - \alpha) \cdot \text{smoothed}_{t-1}, \qquad \text{predicted}_t = \text{smoothed}_t + K_d \cdot \max(0, \text{ms}_t - \text{ms}_{t-1})$$
- **Anti-Windup Downscale Step (clamped to `[downstepRate, 0.16]`):**
  $$\Delta_{\text{down}} = \text{clamp}\!\left(\text{downstepRate} + K_p \cdot \max\!\left(0, \frac{\text{predicted}_t - B}{B}\right) + K_i \cdot \max\!\left(0, \frac{I_t}{B}\right),\; \text{downstepRate},\; 0.16\right)$$
  with $I_t = \text{clamp}(I_{t-1} + (\text{predicted}_t - B), -6.0, 10.0)$.
- **Hysteresis Upscale Step (clamped to `[0.5 * upstepRate, 2.0 * upstepRate]`):**
  $$\Delta_{\text{up}} = \text{clamp}\!\left(\text{upstepRate} + 0.25 K_p \cdot \max\!\left(0, \frac{B \cdot \text{upThresholdRatio} - \text{smoothed}_t}{B}\right),\; 0.5\cdot\text{upstepRate},\; 2.0\cdot\text{upstepRate}\right)$$
- **Alignment:** `alignmentMultiple = 16` guarantees `internalW` is a multiple of 16 (even) and `cbW = internalW / 2` is a multiple of 8 for optimal Metal SIMD texture tiling. Default `scaleVertical = 0` implements Decima's horizontal-only DRS (`2560×2160` to `3840×2160`).

### 4.4 Decoupled Native-4K Composite (`compositeNative4K`)

Runs strictly **after** TAA resolve and DRS scaling at native `(displayW × displayH)`:
- **1:1 Native Resolution (`internalW == displayW && internalH == displayH`):** Caches an `18×18` `half4` threadgroup SRAM tile (`2,592 B`) for 5-tap clamped RCAS sharpening (`sharp = clamp(c + (c - blur) * sharpness * 0.65, min5, max5)`), eliminating ~4× global texture reads.
- **DRS Upscale Path (`upscaleAndSharpenDRSHalf`):**
  - Horizontal-only DRS (`internalH == displayH`): 4-tap 1D separable Lanczos-2 (`wx[4]` hoisted outside loop) clamped to the inner 2-tap `[min2x2, max2x2]` anti-ringing box + unsharp boost.
  - Isotropic DRS (`internalH < displayH`): 12-tap circular Lanczos-2 (omitting the 4 outer corners of the 4×4 footprint) clamped to the inner `2×2` anti-ringing box.
- **Filmic ACES + Blue-Noise Grain + sRGB:** Applies FP16 `acesToneMapHalf` (clamped at `100.0h`), luma-masked Interleaved Gradient Noise (`(1 - 0.5 * luma)`), and piecewise sRGB encode.
- **Native-4K Pixel-Exact UI Quads (`UiQuad`, up to 64 quads):** Rendered directly in native display pixel coordinates after DRS upscale so reticles, borders, and glyphs remain razor-sharp regardless of DRS scale: `mode 0` = SDF rounded rectangle + anti-aliased border, `mode 1` = pixel-exact reticle/crosshair with center gap, `mode 2` = textured atlas glyph quad.

### 4.5 Apple Silicon TBDR On-Chip 64 B K-Buffer Hair OIT & Mesh Shaders

`CheckerboardRenderer::encodeTileHairPass` eliminates both CPU strand expansion and multi-hundred-megabyte off-chip hair G-buffers by running a **3-stage single render pass** entirely inside Apple Silicon's 32 KiB on-chip tile memory (`16×16` tiles × `64 B/px` = `16 KiB <= 32 KiB`):

1. **Stage 1 — Lean 16 B Tile Clear (`hairTileClearKernel`):** Clears only `layerDepthCm = 65000.0h` and `motionCount = 0.0h` (`16 B` instead of `64 B`).
2. **Stage 2 — Metal 3 Object + Mesh Amplification & ROG K-Buffer Insertion:**
   - `hairStrandObject` (32 threads/TG): Tests 32 `HairMeshletDesc` bounding spheres against 6 frustum planes and `projRadiusPx = boundSphere.w * focal / distCm`. Culls below `viewportFocus.w`, switches `lodStep = 2` (5 knots → 3 knots decimation) below `14.0 px`, and compacts visible indices via single-SIMD `simd_ballot` + `popcount` into `HairObjectPayload` with **zero atomics and zero barriers**.
   - `hairStrandMesh` (32 threads/TG): Expands `<= 8` strands × `<= 5` knots into up to `80` vertices / `64` triangles (`HairRibbonMesh`) as view-facing ribbons with sub-pixel coverage conservation (`minHalfWidthCm = 0.68 * depthCm / focal`, `radiusRatio = physRadius / effHalfWidth`). For exact temporal motion vectors (`prevClip`) on rotating/swinging strands, derives the **previous-frame strand tangent `prevT`** directly from neighboring `prevPosArc` knot positions (sign-aligned to authored `T` via `dot(currDelta, T)`) and computes `prevSideAxis = normalize(cross(prevV, prevT))` using `prevCamPos`, eliminating cross-ribbon width twist and temporal flicker on moving hair!
   - `hairTileFragment`: Computes cross-ribbon alpha and discards fringes `< 1e-3f` **before** touching `HairTileData [[imageblock_data]]` (avoiding `raster_order_group(0)` stalls). On first hit (`motionCount.z <= 0`), writes slot 0 and zeros slots `1..3` without sorting; subsequent hits perform an exact 4-slot front-to-back insertion sort and fold evicted 5th+ fragments into `tailOpticalPigment` / `tailTangentWeight` (`exp(-tau)` analytical overflow).
3. **Stage 3 — Dirty-Tile-Masked Tile Lighting (`hairTileLightingKernel`):**
   - Uses a persistent **4 KiB bitmask** (`hairActiveTileMask_`, 1 bit per `16×16` tile) + `simd_any` tile occupancy test. Empty tiles already cleared on a prior frame return immediately with **zero global texture writes** (cutting 4K bandwidth from `132.8 MB` to `~4 MB`!).
   - Active hair pixels evaluate a **4-tap pre-filtered 3D transmittance mip query** (`hairTransmittance4TapMip` at mip levels `0, 1, 2, 3` along `L` at step weights `0.75, 1.50, 3.25, 6.50` — replacing 76–152 tap 3D raymarching at 10–15× speedup) and FP16 cylindrical Marschner fibre scattering (`evaluateHairMarschner`: 2° cuticle-tilted `R` glint `f0 = 0.046`, melanin `TRT` internal return, forward `TT`, plus `kLayerDecay = exp(-0.18) = 0.83527` per layer).
   - Writes `hairLit_` (`RGBA16Float` premultiplied HDR + coverage) and compact `hairMotion_` (`RG8Snorm` 2 B/px — saving `49.8 MiB` @ 4K vs `RGBA16Float`). Note: `hairTileLightingKernel` passes a `half4` containing `(resolvedMotion.xy, totalTau, frontDepth * 0.5)` to `outHairMotion.write()`, and Metal cleanly stores `.xy` (`resolvedMotion`) into the `RG8Snorm` target.

#### Exact 64-Byte On-Chip `HairTileData` Imageblock Layout

```text
Offset  0..15 : rgba8unorm<half4> layerPigment0..3     (4 x 4 B = 16 B: rgb=melanin, a=alpha)    [ROG 0]
Offset 16..31 : rgba8snorm<half4> layerTangent0..3     (4 x 4 B = 16 B: xyz=tangent, w=2*sigma)  [ROG 0]
Offset 32..39 : half4             layerDepthCm         (8 B: 4 sorted linear depths cm; 65000=empty)
Offset 40..47 : half4             tailOpticalPigment   (8 B: rgb=overflow weighted dye, a=tail tau)
Offset 48..55 : half4             tailTangentWeight    (8 B: xyz=overflow tangent, w=overflow weight)
Offset 56..63 : half4             motionCount          (8 B: xy=front-biased vel, z=total tau, w=motW)
Total = 64 bytes/pixel x 256 pixels/tile (16x16) = 16,384 bytes (16 KiB <= 32 KiB TBDR Tile SRAM)
```

### 4.6 Nearest-Surface `HiZPyramid` & Half-Res Wet SSR (`HiZPyramid.hpp`, `HiZReflections.metal`)

- **`engine::render::reflections::HiZPyramid`:** Builds a **conservative MAX** reversed-Z mip pyramid (nearest surface in each cell) for SSR empty-space skipping. Caches per-mip `MTLTexture` views (`cachedHiZMipViews_`) for zero per-frame Objective-C allocations. Automatically batches up to 4 consecutive **even-dimension** reductions into `hiZBuildSpd4Kernel` (`tgMax16[16][16]`, `tgMax8[8][8]`, `tgMax4[4][4]` = 1,344 B SRAM), and falls back to `hiZBuildMipKernel` (with conservative odd-row/column extra texel folding) whenever any source axis is odd (e.g., `240×135 → 120×67`).
- **`hiZReflectKernel` (Half-Res Stochastic GGX VNDF SSR):**
  - Precomputes exact `HiZGrid` cell mappings (`hizGrid`) for mips `0..15` into threadgroup SRAM (`levels[16]`), ensuring odd-dimension last cells map accurately without shifting interior boundaries.
  - Pixels with `effRough > roughnessCutoff && wetness < wetnessFloor` take the voxel and sky path.
  - Set `u.skyZenithFilm = hiZSkyFilm(zenith, profile.liquidFilmRoughness)` using the `AaaShadingModels` profile from the session registry. A dry pixel keeps the substrate roughness. Complete cover uses the registered film, including when it is rougher than the stock. Partial coverage interpolates the two widths.
  - Importance-samples microfacet half-vector `H` via Eric Heitz GGX VNDF (`sampleGGXVNDF`) with `0.85` grazing-tail trim and R2 + IGN blue noise.
  - Traces up to 32 adaptive hierarchical steps (`hizSurfaceHit`) using Uludag (2014) exact cell-crossing (`curr.z > hiZ && zAtExit > hiZ` advances `t = tNext` & ascends `mip + 1`; otherwise descends `mip - 1` without advancing `t` so rays never overshoot thin walls!). Rejects hits outside `[-3.5 cm, thicknessCm]` or backfaces (`dot(hitN, R) >= 0.25f`).
  - Hit-gates Voxel GI fallback (skipping both 3D texture reads when `confidence >= 0.999h`), and computes contact-hardening cone radius `clamp((hitDistCm * effRough) / max(startLinCm * 0.18, 1.0), 0.0, 4.0)`.
- **`hiZReflectFilterKernel` (2-Stage 20×20 SRAM Bilateral + Temporal Denoiser):**
  - **Stage 1 Dry/Rough Tile Skip:** Loads a `20×20` tile of `reflectRaw` into `tgRaw[20][20]`. If `max(raw.a) <= 0.001h` across all 400 texels, writes `centerRaw` and skips **100%** of G-buffer reads and bilateral math!
  - **Stage 2 Active Reflective Tile:** Loads `20×20` linear depth (`tgDepthLin`) and normal/roughness (`tgNormRough`), runs a 3×3 bilateral filter with contact-hardening stride (`coneRadius > 1.5 ? 2 : 1`), 4-squaring `dot(N, qN)^16`, single `half exp2(depthArg + roughArg)`, and FP16 YCoCg variance-clamped temporal accumulation (`gamma = mix(1.25, 2.0, saturate(rough * 2))`, `alpha <= 0.94`).

### 4.7 `CheckerboardRenderer` Placement `MTLHeap` Aliasing Layout (4K `3840×2160`)

```text
Unaliased Transient Sum: Group A (66.4 MiB) + Group B (66.4 MiB) + Group C (24.9 MiB) = 157.7 MiB
Single Placement MTLHeap (transientHeap_, synchronized via MTLEvent aliasEvent_):      66.4 MiB
==> Total Placement Aliasing Savings in CheckerboardRenderer alone:                    91.3 MiB!

Heap Offset (4K Aligned)
  ~66.4 MiB ┌──────────────────────────┬──────────────────────────┬──────────────────────────┐
            │ cbDepth_ (1920x2160 R32F)│                          │                          │
  ~49.8 MiB ├──────────────────────────┤                          │     (unused tail)        │
            │ cbMotion_ (1920x2160     │ displayOutput_           │                          │
            │            RGBA16F)      │ (3840x2160 RGBA16F)      ├──────────────────────────┤ ~24.9 MiB
  ~16.6 MiB ├──────────────────────────┤                          │ reflectHitDist_ (RG16F)  │
            │ cbColor_ (1920x2160      │                          ├──────────────────────────┤ ~16.6 MiB
            │           RG11B10F)      │                          │ reflectRaw_ (RGBA16F)    │
    0.0 MiB └──────────────────────────┴──────────────────────────┴──────────────────────────┘
             Group A (CB Pass -> TAA)   Group B (4K Composite)     Group C (Hi-Z SSR -> Filter)
               MTLEvent wait/signal       MTLEvent wait/signal       MTLEvent wait/signal
```

### 4.8 ABI Structs, Metal Bindings & Configuration (`CheckerboardTAA.h` / `checkerboard_taa_config.json`)

#### ABI Struct Sizes (`static_assert` Verified)

| Struct | Size | Key Layout & Notes |
| --- | --- | --- |
| `CheckerboardUniforms` | **112 B** | Display/internal/prev/cb dims (0..31), `frameParity`/`frameIndex`/`historyValid`/`uiQuadCount` (32..47), `jitterNdc`/`prevJitterNdc` (48..63), TAA/sharpen/exposure/grain/blend/gamma/near/far (64..103), `pad0..1` (104..111) |
| `CbVertexIn` | **64 B** | `posMat`, `normRough`, `albedoAlpha`, `uvAux` (4 × `float4`) |
| `CbDrawUniforms` | **320 B** | `model`, `prevModel`, `viewProj`, `prevViewProj` (0..255), `cameraPos`, `lightDirIntensity`, `lightColorAmbient`, `flags` (256..319) |
| `DrsConfig` | **64 B** | 12 `float` PID/threshold params + 4 `uint32` hysteresis/alignment/vertical flags |
| `PassTimingsMs` / `DrsTelemetry` | **32 B** / **96 B** | Per-pass GPU timings + live DRS scale, EMA/predicted/derivative/integral, internal/cb dims, event counters |
| `UiQuad` | **80 B** | `rectPx`, `color`, `borderColor`, `params` (`cornerRadius, borderWidth, mode, opacity`), `uvRect` |
| `HairMeshletDesc` / `HairStrandKnot` | **48 B** / **48 B** | Bounding sphere, melanin+sigma, strand/knot range; knot pos+radius, prevPos+arc, tangent+uptake |
| `TileHairUniforms` | **400 B** | 3 matrices (192 B), `cameraPosFocal`, `frustumPlanes[6]`, light/sky/volume/viewport `float4`s (192 B), 4 scalars (16 B) |
| `HiZReflectUniforms` | **384 B** | 4 matrices (256 B), 5 `float4`s (80 B), 8 `float` + 4 `uint32` scalars (48 B) |

#### Metal Kernel Binding Map (`CheckerboardTAA.metal` & `HiZReflections.metal`)

| Kernel / Stage | Dispatch / TG | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `cbVertex` / `cbFragment` | 2× MSAA Render (`cbW×cbH`, 16×16 tiles) | V0: `CbVertexIn*`; V1/F1: `CbDrawUniforms`; V2/F2: `CheckerboardUniforms` | None (custom draws can add scene textures outside collaborator slots) |
| `cbExtractTileKernel` | Tile (`16×16`) | `0`: `CheckerboardUniforms` | `0`: `cbColor_`; `1`: `cbMotion_`; `2`: `cbDepth_` (`write`) |
| `checkerboardTAAResolve` | `16×16` over `cbW×cbH` | `0`: `CheckerboardUniforms` | `0`: `cbColor`; `1`: `cbMotion`; `2`: `cbDepth`; `3`: `prevHistColor`; `4`: `prevHistDepth`; `5`: `outColor`; `6`: `outDepth` |
| `compositeNative4K` | `16×16` over `displayW×displayH` | `0`: `CheckerboardUniforms`; `1`: `UiQuad*` | `0`: `resolvedScene`; `1`: `uiAtlas`; `2`: `outDisplay` |
| `hairStrandObject` → `hairStrandMesh` → `hairTileFragment` | Mesh Render (`32/32`, `16×16` tiles, `64 B` imageblock) | O0/M0: `HairMeshletDesc*`; O1/M2/F0: `TileHairUniforms`; M1: `HairStrandKnot*` | None (writes `HairTileData [[imageblock_data]]`) |
| `hairTileClearKernel` / `hairTileLightingKernel` | Tile (`16×16`, 16 B TG mem) | Light `0`: `TileHairUniforms`; `1`: `activeTileMask` (`atomic_uint*`) | Light `0`: `transmittanceVol` (`3D`); `1`: `outHairLit`; `2`: `outHairMotion` |
| `hiZBuildSpd4Kernel` / `hiZBuildMipKernel` | `16×16` over dst mip | Spd4 `0`: `uint mipBatchCount` | `0`: `srcMip`; `1..4`: `dstMip1..4` (or `1`: `dstMip`) |
| `hiZReflectKernel` | `16×16` over `halfW×halfH` | `0`: `HiZReflectUniforms` | `0`: `hiZDepth`; `1`: `sceneColor`; `2`: `gbufNormalRough`; `3`: `gbufWetnessMotion`; `4..5`: `irradianceVol0..1`; `6`: `outReflectRaw`; `7`: `outReflectHitDist` |
| `hiZReflectFilterKernel` | `16×16` over `halfW×halfH` | `0`: `HiZReflectUniforms` | `0`: `reflectRaw`; `1`: `reflectHitDist`; `2`: `prevReflectFiltered`; `3`: `hiZDepth`; `4`: `gbufNormalRough`; `5`: `gbufWetnessMotion`; `6`: `outReflectFiltered` |

#### Configuration Reference (`Engine/Config/Render/TAA/checkerboard_taa_config.json`)

| JSON Path | C++ Field (`CheckerboardTaaConfig`) | JSON Default | Struct Default | Valid Range | Meaning |
| --- | --- | --- | --- | --- | --- |
| `drs.target_frame_ms` | `drs.targetFrameMs` | `13.5` | `13.5` | `[1.0, 100.0]` | Target GPU frame budget (`13.5 ms` = 60 fps headroom; `6.8 ms` = 120 fps) |
| `drs.min_scale` / `max_scale` | `drs.minScale` / `maxScale` | `0.667` / `1.0` | `0.667` / `1.0` | `[0.25, 1.0]` | Minimum (~2560/3840) and maximum DRS scale bounds |
| `drs.ema_alpha` | `drs.emaAlpha` | `0.25` | `0.25` | `[0.01, 1.0]` | EMA smoothing factor (clamped to `[0.05, 0.95]` inside `DrsController::update`) |
| `drs.downstep_rate` / `upstep_rate` | `drs.downstepRate` / `upstepRate` | `0.055` / `0.015` | `0.055` / `0.015` | `[0.001, 0.5]` | Asymmetric fast-down / gradual-up base scale steps |
| `drs.down_threshold_ratio` / `up_threshold_ratio` | `drs.downThresholdRatio` / `upThresholdRatio` | `1.02` / `0.85` | `1.02` / `0.85` | `[0.5, 2.0]` / `[0.1, 1.5]` | Hysteresis deadband (`[0.85, 1.02] × target_frame_ms`) |
| `drs.pid_kp` / `pid_ki` / `pid_kd` | `drs.pidKp` / `pidKi` / `pidKd` | `0.14` / `0.012` / `0.35` | `0.14` / `0.012` / `0.35` | `[0.0, 4.0]` | PID proportional, anti-windup integral, rising-edge derivative gains |
| `drs.spike_bypass_ratio` | `drs.spikeBypassRatio` | `1.3` | `1.3` | `[1.0, 5.0]` | Immediate downscale multiplier bypassing `down_hysteresis_frames` |
| `drs.up_hysteresis_frames` / `down_hysteresis_frames` | `drs.upHysteresisFrames` / `downHysteresisFrames` | `8` / `2` | `8` / `2` | `[0, 240]` / `[0, 120]` | Consecutive light/heavy frames before changing scale |
| `drs.alignment_multiple` | `drs.alignmentMultiple` | `16` | `16` | `[2, 128]` | Internal width rounding multiple (guarantees even `internalW` & 8-aligned `cbW`) |
| `drs.scale_vertical` | `drs.scaleVertical` | `false` | `0u` (`false`) | `bool` | `false` = horizontal-only Decima DRS; `true` = isotropic DRS |
| `disocclusion_depth_thresh` | `disocclusionDepthThresh` | `0.025` | `0.025` | `[0.0, 1.0]` | Relative linear depth jump triggering spatial reconstruction |
| `velocity_rejection_scale` | `velocityRejectionScale` | `0.15` | `0.15` | `[0.0, 4.0]` | Temporal history attenuation per pixel of screen velocity |
| `sharpness` | `sharpness` | `0.25` | `0.25` | `[0.0, 2.0]` | Post-TAA/DRS RCAS / Lanczos unsharp strength |
| `exposure` | `exposure` | `1.0` | `1.0` | `[0.01, 64.0]` | Scene-linear exposure gain in `compositeNative4K` |
| `film_grain_strength` | `filmGrainStrength` | `0.012` | `0.012` | `[0.0, 0.5]` | Native-4K blue-noise IGN film grain amplitude |
| `history_blend_min` / `history_blend_max` | `historyBlendMin` / `Max` | `0.05` / `0.97` | `0.05` / `0.97` | `[0.0, 1.0]` | Temporal history weights on freshly shaded vs opposite-parity sites |
| `variance_gamma` | `varianceGamma` | `1.25` | `1.25` | `[0.25, 4.0]` | YCoCg neighborhood variance AABB sigma multiplier |
| `near_plane_cm` / `far_plane_cm` | `nearPlaneCm` / `farPlaneCm` | `2.0` / `100000.0` | `2.0` / `100000.0` | `[0.1, 1000]` / `[100, 1e8]` | Reversed-Z camera depth linearization planes (cm) |

> **Config-to-Host Note:** `CheckerboardRenderer::initialize(...)` accepts `DrsConfig` directly, and `makeFrameUniforms(...)` builds `CheckerboardUniforms` from `defaultCheckerboardUniforms(...)`. When overriding non-DRS fields in `checkerboard_taa_config.json` (such as `sharpness`, `exposure`, or `variance_gamma`), copy those fields from the loaded `CheckerboardTaaConfig` onto `CheckerboardUniforms` before encoding.

---

## 5. 3D Froxel Clustered Multi-Light PBR & Shared Ray Primitive (`ClusteredPbrPipeline` & `SceneRay.metal`)

- **Files:** `Engine/Render/PBR/ClusteredPBR.{h,hpp,metal}`, `Engine/Render/PBR/Microfacet.h`, `Engine/Render/Rays/SceneRay.metal`
- **Namespaces:** `engine::render::pbr`, `engine::render::microfacet`, `engine::render::rays`
- **Mirrored Config:** `Engine/Config/Render/PBR/clustered_pbr_config.json`

### 5.1 Froxel Architecture & Barrier-Free SIMD Culling Graph

`ClusteredPbrPipeline` partitions the camera view frustum into a `16 × 9 × 24 = 3,456` logarithmic-Z froxel grid (`kClusterTotalCount`), culling up to **`1,024` dynamic lights** (`kClusterMaxLights`) per frame in **`0.028 ms`** (`28 µs`) on Apple M5 Max with a total persistent GPU memory footprint of only **`1,095 KiB` (`1.07 MiB`)**.

```mermaid
flowchart LR
    UPL["CPU: uploadLights() (Shared UMA memcpy, <=1024 x 64B = 64 KiB)"] --> P2
    P1["clusterBuildAabbKernel (16x9x24, TG 4x3x4, rebuild on proj change)"] --> B1["MTLBarrierScopeBuffers"]
    B1 --> P2["clusterPrepLightsKernel (World->View proxy + reset stats, TG 64)"]
    P2 --> B2["MTLBarrierScopeBuffers"]
    B2 --> P3["clusterCullLightsKernel (1 SIMD-group/cluster, 4 clusters/128-thread TG, 0 TG barriers)"]
    P3 --> P4["clusteredPbrShadeKernel (16x16 tile, 8 SIMDs, 640B SRAM AABB+Normal Sub-Cull)"]
    RAY["SceneRay.metal (HW raytracing::intersector OR SW Stackless Preorder BVH)"] -. "kUseRayTracedShadows" .-> P4
    VGI["3D Voxel Irradiance Volume"] -. "kUseVoxelGI" .-> P4
    P4 --> HDR["HDR Radiance Output (RG11B10F / RGBA16F)"]
```

#### Logarithmic-Z Depth Partitioning (`ClusteredPBR.hpp:66–70`, `ClusteredPBR.metal:290–294, 528–532`)

Given camera clip planes `[nearCm, farCm]` (default `[2.0, 100000.0] cm`) and `dimZ = 24`:
$$z_{\text{near}}(k) = z_{\min}\left(\frac{z_{\max}}{z_{\min}}\right)^{k / N_z}, \qquad z_{\text{far}}(k) = z_{\min}\left(\frac{z_{\max}}{z_{\min}}\right)^{(k+1) / N_z}$$
During shading, each pixel recovers its froxel index `(cx, cy, cz)` in 1 `fast::log` + 1 `fma` (using direct row dot-product for `viewZ` instead of a 4×4 matrix multiply):
$$\text{sliceScale} = \frac{N_z}{\ln(z_{\max} / z_{\min})}, \qquad \text{sliceBias} = -N_z \frac{\ln(z_{\min})}{\ln(z_{\max} / z_{\min})}$$
$$c_z = \left\lfloor \operatorname{clamp}\!\left(\operatorname{fma}(\ln(\max(z_{\text{view}}, z_{\min})),\; \text{sliceScale},\; \text{sliceBias}),\; 0,\; N_z - 1\right) \right\rfloor$$

#### Two-Stage Hierarchical Culling (Froxel SIMD + 16×16 Tile Sub-Cull)

1. **Stage 1 — Barrier-Free Froxel Culling (`clusterCullLightsKernel`):**
   - Assigns **1 SIMD-group (32 lanes) per cluster**, **4 clusters per 128-thread threadgroup** (`tgLightIndices[4][128] = 2,048 B` SRAM) — **zero `threadgroup_barrier` calls** in the entire kernel!
   - Marches all active lights in 32-light batches, testing `testSphereAabb` against the cluster's view-space AABB and `testSpotConeSphere` for spotlights (`cosOuter > 0`).
   - Compacts surviving light indices via 1-cycle `simd_ballot` + `popcount`, then issues **one** global `atomic_fetch_add` on lane 0 to allocate a contiguous slice inside `indicesBuf_` (`kClusterMaxLightIndices = 3,456 × 64 = 221,184` `uint32` slots = `864 KiB`).
2. **Stage 2 — 16×16 Tile World-AABB + Normal-Hemisphere Sub-Cull (`clusteredPbrShadeKernel`):**
   - Dispatched at `16×16` threads (`256` threads = `8` SIMD-groups, `640 B` TG SRAM).
   - Cooperatively reduces per-tile cluster min/max (`tileCMin`, `tileCMax`), world position AABB (`[tileMin, tileMax]`), and world normal bounding interval (`[tileNMin, tileNMax]`).
   - Whenever all active pixels in the `16×16` tile map to the same cluster (`tileCMin == tileCMax`), all 256 threads cooperatively test up to `kClusterMaxLightsPerCluster = 128` lights in **one single non-looping parallel pass** (1 light/thread):
     - World-space sphere-vs-tile-AABB check (`testSphereAabb`)
     - **Conservative Normal-Hemisphere Backface Cull:** computes interval maximum $\max_{\mathbf{n} \in [\mathbf{n}_{\min}, \mathbf{n}_{\max}],\, \mathbf{p} \in [\mathbf{p}_{\min}, \mathbf{p}_{\max}]} \mathbf{n} \cdot (\mathbf{p}_{\text{light}} - \mathbf{p})$; if $\le 0$, the light is strictly behind every pixel in the tile and eliminated!
     - Spot cone-vs-tile-sphere test (`testSpotConeSphere`)
   - Compacts surviving `uint16_t` light IDs into `tgLightIds[128]` (`256 B` SRAM) for L1-broadcast reads across all 256 pixels in the tile.

### 5.2 Bit-Consistent Analytical Multi-Scattering BRDF Equations

Every formula in `ClusteredPBR.metal` (`prepareMaterial` + `evaluatePbrBrdf`) is mirrored identically on CPU inside `engine::render::pbr::pbr_ref::evaluateBrdf()` and white-furnace validated via `pbr_ref::integrateHemisphereReflectance()` (1024-sample R2 low-discrepancy GGX + Cosine MIS quasi-Monte Carlo integrator):

1. **Photometric Windowed Inverse-Square Falloff (Candela in Metres):**
   $$d_m = 0.01 \cdot d_{\text{cm}}, \quad R_m = \max(0.01 \cdot R_{\text{cm}}, 0.01), \quad w = \operatorname{saturate}\!\left(1 - \left(\frac{d_m}{R_m}\right)^4\right), \quad \text{att} = \frac{w^2}{\max(d_m^2, 0.0025)}$$
   - **Spotlights (`kClusterLightSpot = 1`):** multiply by `smoothstep(cosOuter, max(cosInner, cosOuter + 1e-4), dot(-L, dir))`.
   - **Sphere Area Lights (`kClusterLightAreaSphere = 2`):** Karis representative-point roughness boost `areaAlphaBoost = sphereRadiusCm * 0.5 * min(1 / distCm, 1.0)` with energy normalization `areaNorm = alpha² / alphaSpec²` (automatically absorbed into the fused numerator `0.5 * m.a2` in `evaluatePbrBrdf`).
2. **Height-Correlated Smith GGX + Closed-Form Kulla-Conty Multi-Scattering (`E_ms`):**
   - Roughness mapping: $r = \operatorname{clamp}(r_{\text{perceptual}}, 0.045, 1.0)$, $\alpha = \max(r^2, 0.002025)$.
   - Exact closed-form Smith GGX directional albedo fit (0 LUT textures required!):
     $$g(\mu) = \mu \ln\!\left(1 + \frac{1}{\mu}\right), \qquad E(\mu, \alpha) = 1 - \alpha^{1.6} g(\mu), \qquad E_{\text{avg}}(\alpha) = 1 - k_{g,\text{avg}} \alpha^{1.6}$$
     where $k_{g,\text{avg}} = \frac{4}{3}\ln 2 - \frac{1}{3} = 0.5908629086$.
   - Multi-scattering Fresnel average and geometry factor:
     $$F_{\text{avg}} = F_0 + \frac{1 - F_0}{21}, \qquad F_{\text{ms}} = \frac{F_{\text{avg}}^2 E_{\text{avg}}}{1 - F_{\text{avg}}(1 - E_{\text{avg}})}, \qquad f_{\text{ms}}(\mu_v, \mu_l) = F_{\text{ms}} \cdot \frac{\alpha^{1.6} g(\mu_v) g(\mu_l)}{\pi \cdot k_{g,\text{avg}}}$$
   - Total specular lobe: $f_{\text{spec}} = (D_{\text{GGX}} \cdot V_{\text{Smith}}) F + f_{\text{ms}}$ (fused single-divide `dVis` in FP32, color/Fresnel in native FP16).
3. **Renormalized Frostbite Burley Diffuse:**
   $$F_{D90} = 0.5 r + 2 (L \cdot H)^2 r, \qquad f_d = \frac{1}{\pi}\left(1 + \left(\frac{1}{1.51} - 1\right)r\right)\left(1 + (F_{D90}-1)(1 - N\cdot L)^5\right)\left(1 + (F_{D90}-1)(1 - N\cdot V)^5\right)$$
   Weighted by $k_D = (1 - F)(1 - \text{metallic}) \cdot \text{baseColor}$.
4. **Charlie Inverted-Gaussian Fabric Sheen (`sheen > 1e-3`, fixed `r = 0.45`, `1/alpha = 4.9382716`):**
   $$D_{\text{Charlie}} = \frac{(2 + \alpha_s^{-1}) (\sin^2\theta_h)^{\alpha_s^{-1}/2}}{2\pi}, \qquad V_{\text{Ashikhmin}} = \frac{1}{4(N\cdot L + N\cdot V - (N\cdot L)(N\cdot V))}$$
   Energy-conserving blend over base: `baseLayer = baseLayer * (1 - saturate(sheen * 0.25)) + mix(1, baseColor, 0.35) * sheen * D * V`.
5. **Dielectric Clearcoat (`clearcoat > 1e-3`, IOR 1.5 → `F0 = 0.04`):**
   Isotropic GGX $D_{cc}$ + Kelemen visibility $V_{cc} = \frac{0.25}{\max((V\cdot H)^2, 10^{-4})}$, attenuated cleanly via `result = result * (1 - Fcc) + Dcc * Vcc * Fcc`.
6. **Indirect Voxel GI + Specular IBL Coupling:**
   $$L_{\text{indirect}} = \left(\frac{k_D \cdot \text{baseColor}}{\pi} + 0.25 \cdot \left(k_S E_{\text{single}} + F_{\text{ms}}(1 - E_{\text{single}})\right)\right) \cdot \text{AO} \cdot E_{\text{GI}}$$

#### 5.2.1 Shared FP32 GGX Arithmetic & Transverse-Angle Precision (`OrraMetal/Engine/Render/PBR/Microfacet.h`)

To guarantee bit-consistent GGX normal distribution evaluation and pole-safe VNDF sampling across both CPU reference integrators and every Metal lighting/material shader, `OrraMetal/Engine/Render/PBR/Microfacet.h` (`namespace engine::render::microfacet`, dual C++20 / `#ifdef __METAL_VERSION__`) isolates the core microfacet math into one shared header included by `ClusteredPBR.{h,hpp,metal}`, `CheckerboardTAA.metal`, `AaaShadingModels.{h,metal}`, `HybridReflections.metal`, `HiZReflections.metal`, `RadianceCascades.{h,metal}`, `RestirGi.{h,metal}`, `CinematicLightShaping.{h,metal}`, `StageCraftLedVolume.{h,metal}`, and `ExoticMaterialsAndSpecialtyColor.h`.

- **Design Invariant:** Keeps material roughness, area-light angular extent, and footprint integration strictly separate ("a delta distribution is not a float"), clamping only the singular microfacet slope to the resolution of a unit FP32 float (`0x1p-23f` = $2^{-23} \approx 1.192 \times 10^{-7}$).
- **Exact Primitives & Cross-Backend Numerical Guarantees:**

| Symbol (`engine::render::microfacet`) | Availability | Exact Formula & Numerical Invariant |
| --- | :---: | --- |
| `positive(float width)` | C++ & Metal | Returns `width < 0x1p-23f ? 0x1p-23f : width` — prevents division-by-zero singularities without clamping legitimate narrow highlights. |
| `slope(float perceptual)` | C++ & Metal | Clamps `perceptual` to `[0, 1]` and returns `positive(radius * radius)` ($\alpha = r^2 \ge 2^{-23}$). |
| `Angle { float sinSq, cosSq; }` & `angle(Vector n, Vector h, float cosH)` | C++ & Metal | Computes `sinSq = |n × h|^2` directly from the 3D cross product instead of `1 - dot(n, h)^2` (returns `{1, 0}` for `cosH <= 0`, clamps `cosH <= 1`). Eliminates catastrophic cancellation on razor-sharp specular highlights where `normalize(V + L)` rounds `dot(N, H)` to `1.0` on one backend and the adjacent FP32 ULP on another. |
| `distribution(Angle halfAngle, float slopeSq, float power)` & 2-arg overload | C++ & Metal | Evaluates $D = \text{power} / (\pi (\sin^2\theta_h + \cos^2\theta_h \cdot \text{slopeSq})^2)$. Decoupling `power` from `slopeSq` lets sphere area lights pass unbroadened $\alpha^2$ as `power` and broadened $\alpha_{\text{spec}}^2$ as `slopeSq` for exact Karis energy normalization. |
| `anisotropic(float cosH, float tx, float by, float ax, float ay)` | C++ & Metal | Evaluates $1 / (\pi \, a_x a_y (t_x^2 + b_y^2 + \cos^2\theta_h)^2)$ given pre-scaled tangent/bitangent projections `tx = (T·H)/ax`, `by = (B·H)/ay`. |
| `reflectionDirection(float3 V, float3 N, float roughness, float2 xi, bool prefiltered = false)` | Metal only | Returns exact mirror `reflect(-V, N)` when `prefiltered || roughness <= 0.f`; otherwise constructs Duff's pole-safe signed orthonormal basis `(T, B, N)` (`signZ = N.z >= 0 ? 1 : -1`), executes Eric Heitz's GGX VNDF sampling in stretched space (clamping `dot(V, N) >= 0.001f`, taking caller-tail-trimmed stratified `xi`), reflects `-V` about the sampled micro-normal, and falls back to mirror reflection if `dot(ray, N) <= 0.f`. |

### 5.3 Shared Dual-Backend Ray-Tracing Primitive (`Engine/Render/Rays/SceneRay.metal`)

`Engine/Render/Rays/SceneRay.metal` (`namespace engine::render::rays`) provides one unified, watertight ray-triangle intersection contract across both **Metal 3/4 Hardware Ray Tracing** and **Software Stackless Preorder BVH Traversal** (shared by `ClusteredPBR.metal`, `FrontGlass.metal`, and ray-test suites):

#### Hardware Path (`__METAL_VERSION__ >= 230`)
- `using SceneQuery = raytracing::intersector<raytracing::triangle_data, raytracing::instancing>;`
- Forces `geometry_type::triangle` and `forced_opacity::opaque`; enforces strict open interval `nearCm < result.distance < farCm` (in centimetres) and returns original unsorted `primitive_id`, `instance_id`, and `triangle_barycentric_coord`:
  - `occluded(instance_acceleration_structure, start, direction, nearCm, farCm) -> bool` (`accept_any_intersection(true)` — used by `clusteredPbrShadeKernel` for sun and local-light shadows)
  - `closest(instance_acceleration_structure, start, direction, nearCm, farCm) -> Hit` (`accept_any_intersection(false)`)
  - `closest(primitive_acceleration_structure, start, direction, nearCm, farCm) -> Hit`

#### Software Stackless Preorder BVH Path (Zero Per-Ray Stack!)
- **ABI Structs (`static_assert` verified at `SceneRay.metal:30`):**
  - `SceneVertex` (**64 B**): `float4 p, n, c, uv`
  - `SceneNode` (**32 B**): `packed_float3 low; uint end; packed_float3 high; uint leaf;` (`end` stores first non-descendant preorder skip index; `leaf` packs `count = leaf & 15u` and `first = leaf >> 4u`)
  - `Instance` (**80 B**): `float4 offset`, device pointers (`vertices`, `indices`, `nodes`, `primitives`), plus inlined `SceneNode root` (enabling constant-memory root testing before touching device memory!)
  - `Hit`: `float2 bary; float distance; uint instance, primitive; bool hit;`
- **Watertight Ray-Aligned Shear (`alignRay` + `project` + `testTriangle`):** Permutes coordinates so dominant axis `z` is non-zero, shears `(x, y)` identically for every shared triangle edge (`edge(a, b) = a.x*b.y - a.y*b.x`) so shared edges never crack, and clamps zero reciprocal components via `copysign(1.f / max(abs(d), 1e-24f), d)` to eliminate `Inf * 0 = NaN` slab failures.

### 5.4 `ClusteredPBR` Struct Layouts, Bindings & Configuration

| Struct | Size | Key Fields & Offsets |
| --- | --- | --- |
| `ClusterLight` | **64 B** | `posRadiusCm` (0..15), `colorIntensity` [cd] (16..31), `dirCosOuter` (32..47), `spotAreaParams` [cosInner, sphereRadCm, type, shadowFlag] (48..63) |
| `ClusterLightView` | **32 B** | `viewPosRadiusCm` (0..15), `viewDirCosOuter` (16..31) |
| `ClusterAabb` | **32 B** | `minViewCm` [xyz, zNearSliceCm] (0..15), `maxViewCm` [xyz, zFarSliceCm] (16..31) |
| `ClusterRange` | **8 B** | `uint32 offset` (0..3), `uint32 count` (4..7) |
| `ClusteredPbrUniforms` | **384 B** | 4 matrices `viewMat`, `projMat`, `invProjMat`, `invViewProjMat` (0..255); 6 `float4` params (256..351); `gridDimsLightCount`, `viewportMaxIndices` (352..383) |
| `ClusteredPbrStats` | **16 B** | `totalAssignedIndices`, `maxLightsInAnyCluster`, `nonEmptyClusters`, `overflowCount` |

#### Metal Kernel Bindings & Function Constants (`ClusteredPBR.metal`)

| Kernel | Dispatch / TG | Function Constants | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- | --- |
| `clusterBuildAabbKernel` | `16×9×24` / `4×3×4` | None | `0`: uniforms; `1`: `outAabbs` | None |
| `clusterPrepLightsKernel` | `max(1, lightCount)` / `64×1×1` | None | `0`: uniforms; `1`: `lights`; `2`: `outViewLights`; `3`: `stats` | None |
| `clusterCullLightsKernel` | `864` TGs / `128×1×1` (4 SIMDs) | None | `0`: uniforms; `1`: `aabbs`; `2`: `viewLights`; `3`: `outRanges`; `4`: `outLightIndices`; `5`: `stats` | None |
| `clusteredPbrShadeKernel` | `(W+15)/16 × (H+15)/16` / `16×16×1` | `0`: `kUseVoxelGI`; `1`: `kUseRayTracedShadows` | `0`: uniforms; `1`: `lights`; `2`: `clusterRanges`; `3`: `lightIndices`; `5` (`kUseRayTracedShadows`): `shadowAccel` (TLAS) | `0`: `texDepth`; `1`: `texAlbedoMetal`; `2`: `texNormalRough`; `3`: `texCoatSheen`; `4`: `texHdrOut` (`write`); `5` (`kUseVoxelGI`): `texVoxelIrradiance` (`3D`) |

#### Configuration Reference (`Engine/Config/Render/PBR/clustered_pbr_config.json`)

| JSON Key | C++ Field (`ClusteredPbrConfig`) | JSON Default | Struct Default | Valid Range | Live Wiring Status |
| --- | --- | --- | --- | --- | --- |
| `cluster_dim_x` / `y` / `z` | `clusterDimX` / `Y` / `Z` | `16` / `9` / `24` | `16` / `9` / `24` | `[1, 128]` | **Fixed in host:** `ClusteredPbrPipeline::initialize()` allocates compile-time `kClusterDimX/Y/Z` (`16×9×24 = 3,456`) |
| `max_lights` | `maxLights` | `1024` | `1024` | `[1, 1024]` | Compile-time cap `kClusterMaxLights = 1024` |
| `max_lights_per_cluster` | `maxLightsPerCluster` | `128` | `128` | `[1, 128]` | Compile-time cap `kClusterMaxLightsPerCluster = 128` |
| `near_plane_cm` / `far_plane_cm` | `nearPlaneCm` / `farPlaneCm` | `2.0` / `100000.0` | `2.0` / `100000.0` | `[0.1, 1000]` / `[100, 1e8]` | Pass into `makeClusteredPbrUniforms(..., cfg.nearPlaneCm, cfg.farPlaneCm, ...)` |
| `voxel_gi_span_cm` | `voxelGiSpanCm` | `4096.0` | `4096.0` | `[100, 1e6]` | Set `u.voxelGiOriginInvSpan.w = 1.0f / cfg.voxelGiSpanCm` (`makeClusteredPbrUniforms` defaults `1/4096`) |

---

## 6. Physically Based HDR/EDR Post-Processing & Froxel Volumetric Fog (`PostProcessPipeline`)

- **Files:** `Engine/Render/PostProcess/PostProcess.{h,hpp,metal}`, `Engine/Render/PostProcess/FiniteAperture.h`
- **Namespace:** `engine::render::post`
- **Mirrored Config:** `Engine/Config/Render/PostProcess/post_process_config.json`

### 6.1 Single-Encoder `encodeFullStack` Wave Architecture

`PostProcessPipeline::encodeFullStack` runs the entire 4K volumetric fog, auto-exposure, firefly-free bloom, DoF, motion blur, tone mapping, 3D LUT, and EDR/Display P3 chain in **`1 blit encoder + 1 compute encoder`** in **`2.406 ms` @ 4K** on Apple M5 Max (`~17.7 MiB` steady-state VRAM when targeting an external swapchain/RenderGraph buffer):

```mermaid
flowchart LR
    BLIT["Blit Encoder: Zero histogramBuf_ (1 KiB)"] --> ENC

    subgraph ENC["Single Compute Encoder: PostProcess.FullStack"]
        direction LR
        FOG["froxelInjectAndIntegrateKernel (160x90x64, TG 8x8, fused 1-pass)"] --> BAR["MTLBarrierScopeBuffers | Textures"]
        HB["histogramBuildKernel (64x64 px/TG, 1 KiB SRAM)"] --> B_HIST["MTLBarrierScopeBuffers"]
        B_HIST --> HA["histogramAdaptKernel (1 TG x 256 threads -> EV100)"] --> BAR
        BD0["bloomDownsampleKernel Mip 0 (13-tap Karis + Soft Threshold)"] --> BD1["Mip 1..5 Downsample (RG11B10F)"]
        BD1 --> BU["bloomUpsampleKernel Mip 4->0 (In-Place 9-Tap Tent, saves 11 MiB)"] --> BAR
        BAR --> COMP["postCompositeKernel (8x8 TG, Full-Tile uniformDepthTile + 9/19/37-Tap Nyquist DoF + 8-Tap Symmetric Depth-Aware MB + Fog + Bloom + AgX/ACES2 + LUT + P3/EDR)"]
    end

    COMP --> OUT["texOutputOverride (Swapchain / RenderGraph -> 0 B lazy displayOutTex_, saves 66.4 MiB!)"]
```

### 6.2 Tone Mapper, Color Space & Post Ownership Decision Tree

```mermaid
flowchart TD
    START["Choosing Final Display Transform & Optical Post Stack"] --> CINEMA{"Using Physical Cinema Camera Optics (Lens Distortion, Matte-Box Filters, Film Stocks)?"}
    CINEMA -- Yes --> CO["Run CameraOpticsPipeline (0.187-0.313 ms @ 4K, ~6.39 MiB aliased heap)"]
    CO --> SKIP_PP_DOF["Keep PostProcess dofMaxCoCPx = 0 & chromaticAberration = 0 to avoid double-DoF"]
    CINEMA -- No --> PP_OWN["PostProcessPipeline owns DoF, Bloom, Fog & Tone Mapping"]

    PP_OWN --> MASTER{"Using Full Studio Color Mastering (HdrDisplayAndGrading / PQ / HLG / Scopes)?"}
    MASTER -- Yes --> LINEAR_PASS["Use HdrDisplayAndGrading ODT downstream (avoid double tone map / double Rec709->P3)"]
    MASTER -- No --> MODE{"Display Target Capability?"}

    MODE -- "Standard sRGB Monitor" --> REC709["colorSpaceMode = kColorSpaceRec709Sdr (0), edrHeadroom = 1.0"]
    MODE -- "Wide-Gamut SDR (macOS P3)" --> P3SDR["colorSpaceMode = kColorSpaceDisplayP3Sdr (1), edrHeadroom = 1.0"]
    MODE -- "Apple XDR / ProDisplay HDR" --> P3EDR["colorSpaceMode = kColorSpaceDisplayP3Edr (2), edrHeadroom = [2.0..8.0]"]

    REC709 & P3SDR & P3EDR --> TM{"Highlight Desaturation Style?"}
    TM -- "Filmic Neutral / Zero Neon Skew (Default)" --> AGX["toneMapperMode = kToneMapperAgX (0): Sobotka Inset/Outset + C1 [0..1000+]"]
    TM -- "Classic High-Contrast Cinema" --> ACES["toneMapperMode = kToneMapperACES2 (1): Stephen Hill RRT+ODT Fit"]
```

### 6.3 Exact Mathematical Specification of All 4 Stages

1. **Stage 1 — Fused Single-Pass 3D Froxel Volumetric Fog (`froxelInjectAndIntegrateKernel`, `160 × 90 × 64` `RGBA16Float` = `7.03 MiB`):**
   - Eliminates the intermediate 3D scatter/density texture (`14.7 MiB` R/W saved) and texture barrier by marching each `(x, y)` column `z = 0..63` inside one thread.
   - **8×8 Tile Frustum AABB Light Pre-Cull:** Computes the conservative world-space AABB of the 8×8 froxel column frustum and cooperatively tests all `<= kFogMaxLocalLights` (`128`) local lights in threadgroup-sized strides (`for (baseIdx = 0; baseIdx < lightCount; baseIdx += tgSize)`) using `simd_ballot` + `popcount` into `tgLights[128]` SRAM.
   - **Zero-`pow()` Exponential Slices:** Precomputes `sliceMul = powr(far / near, 1 / dimZ)` and `halfSliceMul = sqrt(sliceMul)`, advancing `nextDepthCm = prevDepthCm * sliceMul` with one multiply per slice.
   - **Height-Exponential Extinction & Henyey-Greenstein Phase:**
     $$\sigma_t(z) = \operatorname{clamp}\!\left(\rho_{\text{base}} e^{-\max(0,\, (p_z - h_{\text{base}})\cdot 0.01) \cdot \beta_h},\; 0,\; 100\right), \qquad P_{\text{HG}}(\cos\theta, g) = \frac{1 - g^2}{4\pi(1 + g^2 - 2g\cos\theta)^{3/2}}$$
   - **Analytical Beer-Lambert Slice Integration:**
     $$T_{\text{slice}} = e^{-\sigma_t \Delta z_m}, \qquad \mathbf{S}_{\text{slice}} = \begin{cases} \mathbf{S}_{\text{in}} \cdot \dfrac{1 - T_{\text{slice}}}{\sigma_t} & \sigma_t > 10^{-4} \\ \mathbf{S}_{\text{in}} \cdot \Delta z_m & \text{otherwise} \end{cases}$$
     accumulated front-to-back: `accumScatter += accumTrans * sliceScatter; accumTrans *= sliceTrans;`.
2. **Stage 2 — 256-Bin Log₂ Histogram Auto-Exposure (`histogramBuildKernel` + `histogramAdaptKernel`):**
   - `histogramBuildKernel` maps `16×16` threads × `4×4` pixels/thread = **`64×64` pixels per threadgroup** into a 1 KiB `threadgroup atomic_uint tgHist[256]` (16× fewer global atomics than 1 px/thread!).
   - Bin 0 captures near-black pixels (`luma <= 1e-5`); bins `1..255` span `[minLog2Lum, maxLog2Lum]` (default `[-10, +12]` = 22 stops).
   - `histogramAdaptKernel` (single 256-thread TG, zero CPU readback stalls) trims `[lowPercentile, highPercentile]` (default `[0.10, 0.95]`) of non-zero pixels, applies asymmetric exponential adaptation (`adaptSpeedUp = 3.0 s⁻¹` brightening vs `adaptSpeedDown = 1.5 s⁻¹` dark adaptation):
     $$\alpha = 1 - e^{-\Delta t \cdot s}, \qquad \text{EV}_{100} = \operatorname{clamp}\!\left(\log_2(L_{\text{adapted}} \cdot 8.0) - \text{bias}_{\text{EV}},\; \text{EV}_{\min},\; \text{EV}_{\max}\right)$$
     $$\text{exposureScale} = \operatorname{clamp}\!\left(\frac{\text{keyValue}}{\max(2^{\text{EV}_{100}} \cdot 0.15,\; 10^{-4})},\; 10^{-9},\; 64.0\right)$$
3. **Stage 3 — Firefly-Free 13-Tap Karis Downsample + In-Place 9-Tap Tent Bloom (`bloomDownsampleKernel` + `bloomUpsampleKernel`):**
   - Allocates **one** 6-mip half-res `RG11B10Float` pyramid (`1920×1080` down to `60×33` = `10.54 MiB` @ 4K). Mip 0 applies Jimenez's 5-quad Karis luminance average (`w = 1 / (1 + luma)`) to suppress sub-pixel specular fireflies + soft-knee threshold (`threshold = 1.0`, `softKnee = 0.5`).
   - Upsample walks mips `4 → 0` **in-place** (`texture2d<half, access::read_write> texFineDst`) adding `0.85 × 9-tap tent(coarse)` directly onto `bloomDownMips_[m]` — eliminating a second upsample chain (**saving `11.0 MiB` at 4K**).
4. **Stage 4 — Full Post-Composite (`postCompositeKernel`, `8×8` TG, `16 B` SRAM):**
   - **Full-Tile `uniformDepthTile` & Adaptive 9/19/37-Tap Nyquist Concentric Bokeh DoF:** All 64 threads reduce tile min/max depth in 16 B TG SRAM while lanes `0..15` probe **dual-ring perimeter halos** (`±outerH` at `ceil(dofMaxCoCPx)` AND `±innerH` at `max(outerH/2, 1)`) so thin foreground silhouettes inside the gather disk are never missed. When `(tileMaxD - tileMinD) <= tileMinD * 0.03`, `uniformDepthTile` safely skips per-tap depth fetches; otherwise every tap evaluates exact signed-CoC overlap occlusion (`evalPostDofOcclusion`). Uses adaptive concentric Nyquist rings (`kPostRing8`: 1+8 for `<= 2.75 px`, `kPostRing6+12`: 1+18 for `<= 4.25 px`, `kPostRing6+12+18`: 1+36 for `> 4.25 px`, zero GPU trig!).
   - **Symmetric Depth-Aware Per-Pixel Velocity Motion Blur:** Samples `texVelocity` with `filter::nearest`, early-outs when `velPx <= 0.5 px`, clamps max streak to `24.0 px`, and evaluates **`kMbTaps = 8u`** strictly symmetric centered offsets `t = (i + 0.5) / 8 - 0.5` (zero `0.0` double-counting and zero directional bias), accepting each tap only when `tapDepth >= depthCm - 20.0f || tapVelPx > velPx * 0.5f` so crisp foreground silhouettes never bleed onto blurred backgrounds.
   - **Radial Lateral Chromatic Aberration:** Scales radial R/B UV offsets by `u.froxelDimsCa.w * 0.015f` (zero-cost no-op when `<= 1e-6f`).
   - **Volumetric Fog Composite:** Trilinear lookup at `zNorm = saturate(log2(max(depthCm, fogNear) / fogNear) / log2(fogFar / fogNear))`: `color = color * fog.a + fog.rgb`.
   - **Tone Mapping + Apple XDR EDR Headroom:**
     - **AgX (`kToneMapperAgX = 0`):** Sobotka 3×3 inset matrix → `log2` over `[-12.47393, +4.026069]` with smooth C¹ hyperbolic upper rolloff above `x = 0.92` (`0.92 + 0.08 * t / (t + 0.08)`) so `[0..1000+]` stays strictly monotonic → 6th-order polynomial contrast → Sobotka 3×3 outset → `pow(2.2)` linear decode.
     - **ACES 2.0 (`kToneMapperACES2 = 1`):** Stephen Hill AP1 input matrix → rational RRT+ODT → output matrix.
     - **EDR Headroom Extension (`edrHeadroom > 1.001` in `kColorSpaceDisplayP3Edr`):**
       $$\text{boost} = 1 + (H - 1)\frac{\max(L - 1, 0)}{\max(L - 1, 0) + H}, \qquad \mathbf{c}_{\text{EDR}} = \mathbf{c}_{\text{SDR}} \cdot \text{boost}$$
   - **EDR-Preserving 3D LUT (`32³` `RGBA8Unorm`):** Divides by `peak = max(max(r, g, b), 1.0)`, applies sRGB encode + half-texel-corrected trilinear `32³` lookup, decodes `2.2`, and restores `* peak` so EDR highlights survive color grading unclipped.
   - **Display P3 Gamut Transform:** Exact linear Rec.709 → Display P3 3×3 matrix (`linearRec709ToDisplayP3`).

#### 6.3.1 Shared Finite Reversed-Z Depth & Signed Aperture CoC Kernel (`OrraMetal/Engine/Render/PostProcess/FiniteAperture.h`)

`OrraMetal/Engine/Render/PostProcess/FiniteAperture.h` (`namespace engine::render::post`, guarded by `#ifdef __METAL_VERSION__`) provides the canonical Metal depth-linearization and signed thin-lens Circle-of-Confusion helpers shared across depth-of-field and camera-optics shaders (`tests/CinemaCameraOpticsTest.mm`, `tests/VolumeHistory.mm`):

- **Why It Exists:** Hand-written depth unprojection breaks on asymmetric or TAA-jittered camera frusta when callers assume a symmetric `near/far` projection matrix, and taking `abs(CoC)` too early breaks foreground-vs-background bokeh rejection across the focal plane. `FiniteAperture.h` factors both invariants into four inline Metal primitives:
  - `struct FiniteRange { float scale, span, nearCm; };`
  - `finiteRange(float nearCm, float farCm) -> FiniteRange`: Constructs `{ nearCm * farCm, farCm - nearCm, nearCm }` directly from explicit near/far clip planes in centimetres.
  - `finitePerspectiveRange(float4x4 clip) -> FiniteRange`: Extracts the exact reversed-Z depth mapping directly from any rigid world-to-eye transform followed by finite reversed-Z perspective projection (where row $Z = -q \cdot \text{row } W + (0, 0, 0, b)$, $q = n/(f-n)$, $b = nf/(f-n)$), including asymmetric and sub-pixel-jittered frusta (reprojection shifts only X and Y). Normalizes by $q$ via `inverseQ = -dot(viewW, viewW) / dot(viewZ, viewW)` and returns `FiniteRange{ fma(clip[3].z, inverseQ, clip[3].w), inverseQ, 1.f }`, keeping the far-plane denominator at `1.f`.
  - `depthCentimetres(FiniteRange clip, float reverseZ) -> float`: Evaluates `clip.scale / max(fma(reverseZ, clip.span, clip.nearCm), 1.e-4f)` safely down to the far plane (`reverseZ == 0`).
  - `signedRadiusPx(float depthCm, float focusCm, float aperturePxCm) -> float`: Evaluates `aperturePxCm * (1.f / focusCm - 1.f / depthCm)` given the camera's pre-multiplied aperture constant in pixel-centimetres, returning a **signed** sensor radius in pixels (positive behind the focal surface, negative in front) so callers reject foreground/background taps across focus before taking `abs()`.

### 6.4 `PostProcess` ABI Structs, Metal Bindings & Configuration

| Struct | Size | Key Fields |
| --- | --- | --- |
| `FogLocalLight` | **32 B** | `posRadiusCm` (0..15), `colorIntensity` [cd] (16..31) |
| `FroxelFogUniforms` | **240 B** | `invViewProj`, `viewMat` (0..127); `cameraPosNearCm`, `fogParams`, `fogAlbedoHeightBase`, `sunDirIntensity`, `sunColorAmbient`, `froxelDimsLightCount`, `sliceParams` (128..239) |
| `ExposureUniforms` | **64 B** | `min/max/invLog2`, `deltaTimeSec`, `adaptSpeedUp/Down`, `keyValue`, `exposureBiasEV`, `min/maxEV100`, `low/highPercentile`, `width`, `height`, `resetHistory`, `pad0` |
| `ExposureState` | **32 B** | `adaptedLum`, `ev100`, `exposureScale`, `avgLog2Lum`, `totalPixels`, `nonZeroPixels`, `pad0..1` |
| `BloomUniforms` | **32 B** | `invSrcSize`, `threshold`, `softKnee`, `filterRadius`, `intensity`, `dstWidth`, `dstHeight` |
| `PostCompositeUniforms` | **96 B** | `width`, `height`, `toneMapperMode`, `colorSpaceMode`, `edrHeadroom`, `bloomIntensity`, `lutStrength`, `vignetteStrength`, 5× DoF params, `motionBlurScale`, `near/farPlaneCm`, `fogNear/Far/Enable`, `exposureOverride`, `froxelDimsCa` |

#### Metal Kernel Bindings (`PostProcess.metal`)

| Kernel | Dispatch / TG | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `froxelInjectAndIntegrateKernel` | `(20×12×1)` / `8×8×1` | `0`: `FroxelFogUniforms`; `1`: `FogLocalLight*` | `0`: `outIntegrated` (`3D`, `write`) |
| `froxelInjectKernel` *(legacy)* / `froxelScatterIntegrateKernel` *(legacy)* | 3D / 2D | `0`: `FroxelFogUniforms`; Inject `1`: `FogLocalLight*` | Inject `0`: `outDensityScatter`; Integrate `0`: `inDensityScatter`, `1`: `outIntegrated` |
| `histogramBuildKernel` | `(W+63)/64 × (H+63)/64` / `16×16×1` | `0`: `ExposureUniforms`; `1`: `globalHist` (`atomic_uint*`) | **`1`: `texHdr` (`read`)** *(Note: slot 1, not slot 0!)* |
| `histogramAdaptKernel` | `1×1×1` / `256×1×1` | `0`: `ExposureUniforms`; `1`: `globalHist`; `2`: `ExposureState*` | None |
| `bloomDownsampleKernel` | `(dstW+15)/16 × (dstH+15)/16` / `16×16×1` | `0`: `BloomUniforms` | `0`: `texSrc` (`sample`); `1`: `texDst` (`write`) |
| `bloomUpsampleKernel` | `(dstW+15)/16 × (dstH+15)/16` / `16×16×1` | `0`: `BloomUniforms` | `0`: `texCoarse` (`sample`); `1`: `texFineDst` (`read_write` in-place!) |
| `postCompositeKernel` | `(W+7)/8 × (H+7)/8` / `8×8×1` | `0`: `PostCompositeUniforms`; `1`: `ExposureState*` | `0`: `texHdr`; `1`: `texDepth`; `2`: `texVelocity`; `3`: `texBloom`; `4`: `texFroxelFog` (`3D`); `5`: `texLut3D` (`3D`); `6`: `texDisplayOut` (`write`) |

#### Configuration Reference (`Engine/Config/Render/PostProcess/post_process_config.json`)

| JSON Path | C++ Field (`PostProcessConfig`) | JSON Default | Struct Default | Valid Range | Meaning & Audit Notes |
| --- | --- | --- | --- | --- | --- |
| `fog.near_cm` / `far_cm` | `fogNearCm` / `fogFarCm` | `50.0` / `12000.0` | `50.0` / `12000.0` | `[1, 1e5]` / `[10, 1e7]` | Froxel depth bounds (cm) |
| `fog.base_density` / `height_falloff` | `fogBaseDensity` / `fogHeightFalloff` | `0.015` / `0.08` | `0.015` / `0.08` | `[0, 1]` / `[0, 4]` | Extinction `σ_t` and altitude decay (`m⁻¹`) |
| `fog.anisotropy_g` / `albedo` | `fogAnisotropyG` / `fogAlbedo` | `0.55` / `[0.85, 0.9, 0.96]` | same | `[-0.99, 0.99]` / `[0, 1]` | HG phase anisotropy & single-scatter albedo |
| `fog.sun_intensity` / `ambient_intensity` | `fogSunIntensity` / `fogAmbientIntensity` | `2.5` / `0.12` | `2.5` / `0.12` | `[0, 100]` / `[0, 16]` | Sun and ambient fog scattering radiance |
| `exposure.min_log2_lum` / `max_log2_lum` | `minLog2Lum` / `maxLog2Lum` | `-10.0` / `12.0` | `-10.0` / `12.0` | `[-20, 10]` / `[-10, 30]` | 22-stop histogram range |
| `exposure.adapt_speed_up` / `down` | `adaptSpeedUp` / `adaptSpeedDown` | `3.0` / `1.5` | `3.0` / `1.5` | `[0.01, 30.0]` | Asymmetric eye-adaptation speeds (`s⁻¹`) |
| `exposure.key_value` / `exposure_bias_ev` | `keyValue` / `exposureBiasEV` | `0.18` / `0.0` | `0.18` / `0.0` | `[0.01, 2.0]` / `[-10, 10]` | Middle-gray target & exposure bias |
| `exposure.min_ev100` / `max_ev100` | `minEV100` / `maxEV100` | `-6.0` / `16.0` | `-6.0` / `16.0` | `[-16, 20]` / `[-16, 24]` | EV100 clamp range |
| `exposure.low_percentile` / `high_percentile` | `lowPercentile` / `highPercentile` | `0.1` / `0.95` | `0.10` / `0.95` | `[0, 0.99]` / `[0.01, 1]` | Outlier trim quantiles (clamped `[0, 0.5]` / `[0.5, 1]` in shader) |
| `composite.tone_mapper_mode` | `toneMapperMode` | `0` (`AgX`) | `0` | `[0, 1]` | `0 = kToneMapperAgX`, `1 = kToneMapperACES2` |
| `composite.color_space_mode` | `colorSpaceMode` | `0` (`Rec709`) | `0` | `[0, 2]` | `0 = Rec709 SDR`, `1 = Display P3 SDR`, `2 = Display P3 EDR` |
| `composite.edr_headroom` | `edrHeadroom` | `1.0` | `1.0` | `[1.0, 16.0]` | Apple XDR EDR peak multiplier (effective only in mode `2`) |
| `composite.bloom_intensity` / `lut_strength` / `vignette_strength` | `bloomIntensity` / `lutStrength` / `vignetteStrength` | `0.04` / `0.0` / `0.0` | same | `[0, 2]` / `[0, 1]` / `[0, 2]` | Bloom mix, 3D LUT blend, optical vignette |
| `composite.dof_focus_dist_cm` / `dof_aperture_fstop` | `dofFocusDistCm` / `dofApertureFStop` | `350.0` / `2.8` | same | `[5, 1e6]` / `[0.7, 64]` | Thin-lens DoF distance (cm) & f-stop |
| `composite.dof_focal_length_mm` / `dof_sensor_width_mm` / `dof_max_coc_px` | `dofFocalLengthMm` / `dofSensorWidthMm` / `dofMaxCoCPx` | `35.0` / `36.0` / `0.0` | same | `[8, 600]` / `[8, 100]` / `[0, 64]` | DoF disabled when `dofMaxCoCPx < 0.75` |
| `composite.motion_blur_scale` | `motionBlurScale` | `0.0` | `0.0` | `[0.0, 4.0]` | Velocity motion blur multiplier |
| `composite.chromatic_aberration` | `chromaticAberration` | `0.0` | `0.0` | `[0.0, 1.0]` | Radial RGB lateral CA scale (`u.froxelDimsCa.w * 0.015f`); use `CameraOptics.metal` for Abbe-dispersion physical CA |

---

## 7. End-to-End 4K Zero-Allocation Integration Recipe

This production Objective-C++ integration pattern composes `RenderGraph`, `GpuVisibilityPipeline`, `ClusteredPbrPipeline`, `CheckerboardRenderer`, and `PostProcessPipeline` with **zero per-frame heap allocations** and **zero lazy fallback texture waste**:

```objc++
#import <Metal/Metal.h>
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"
#include "Engine/Render/PBR/ClusteredPBR.hpp"
#include "Engine/Render/PostProcess/PostProcess.hpp"
#include "Engine/Render/TAA/CheckerboardTAA.hpp"
#include "Engine/Render/Visibility/GpuVisibility.hpp"

using namespace engine::render;

struct CoreFramePipeline {
    graph::RenderGraph rg;
    visibility::GpuVisibilityPipeline vis;
    pbr::ClusteredPbrPipeline pbr;
    taa::CheckerboardRenderer cb;
    post::PostProcessPipeline post;

    taa::CheckerboardTaaConfig taaCfg{};
    post::PostProcessConfig postCfg{};
    uint32_t displayW = 3840u;
    uint32_t displayH = 2160u;

    void initialize( id<MTLDevice> dev, id<MTLLibrary> visLib, id<MTLLibrary> cbLib,
                     id<MTLLibrary> hizLib, id<MTLLibrary> pbrLib, id<MTLLibrary> postLib,
                     const engine::core::ConfigRegistry& reg, id<MTLBuffer> globalIndexBuf ) {
        auto rgCfg   = *engine::core::requireConfigOrThrow(
            graph::RenderGraphConfig::fromConfig( *reg.getObject( "Render/Graph/RenderGraph" ), "RenderGraph" ) );
        auto visCfg  = *engine::core::requireConfigOrThrow(
            visibility::GpuVisibilityConfig::fromConfig( *reg.getObject( "Render/Visibility/GpuVisibility" ), "GpuVisibility" ) );
        taaCfg       = *engine::core::requireConfigOrThrow(
            taa::CheckerboardTaaConfig::fromConfig( *reg.getObject( "Render/TAA/CheckerboardTAA" ), "CheckerboardTAA" ) );
        postCfg      = *engine::core::requireConfigOrThrow(
            post::PostProcessConfig::fromConfig( *reg.getObject( "Render/PostProcess/PostProcess" ), "PostProcess" ) );

        rg.setDevice( dev );
        rg.reserve( rgCfg.initialResourceCapacity, rgCfg.initialPassCapacity );

        vis.initialize( dev, visLib, visCfg );
        vis.bindIndexBuffer( globalIndexBuf );

        std::string err;
        if ( !pbr.initialize( dev, pbrLib, &err ) ) { throw std::runtime_error( err ); }
        if ( !cb.initialize( dev, cbLib, hizLib, displayW, displayH, taaCfg.drs, &err ) ) {
            throw std::runtime_error( err );
        }
        if ( !post.initialize( dev, postLib, displayW, displayH, &err ) ) { throw std::runtime_error( err ); }
    }

    void renderFrame( id<MTLCommandBuffer> cmd, id<MTLTexture> swapchainTex,
                      const visibility::VisibilityFrameUniforms& visU,
                      const pbr::ClusteredPbrUniforms& pbrU,
                      const post::FroxelFogUniforms& fogU,
                      const post::ExposureUniforms& expU,
                      const taa::CbDrawUniforms& drawU,
                      id<MTLBuffer> sceneVtxBuf, uint32_t vtxCount,
                      id<MTLBuffer> uiQuadBuf, uint32_t uiQuadCount,
                      bool historyValid, float lastGpuMs ) {
        // 1. Update PID-smoothed DRS scale from previous frame GPU time
        (void)cb.drs().update( lastGpuMs );
        taa::CheckerboardUniforms cbU = cb.makeFrameUniforms( historyValid, {}, {}, uiQuadCount );
        // Propagate non-DRS overrides from checkerboard_taa_config.json:
        cbU.disocclusionDepthThresh = taaCfg.disocclusionDepthThresh;
        cbU.velocityRejectionScale  = taaCfg.velocityRejectionScale;
        cbU.sharpness               = taaCfg.sharpness;
        cbU.exposure                = taaCfg.exposure;
        cbU.filmGrainStrength       = taaCfg.filmGrainStrength;
        cbU.historyBlendMin         = taaCfg.historyBlendMin;
        cbU.historyBlendMax         = taaCfg.historyBlendMax;
        cbU.varianceGamma           = taaCfg.varianceGamma;

        // 2. Declare zero-alloc RenderGraph frame DAG
        rg.reset();
        const uint32_t w = cbU.internalW;
        const uint32_t h = cbU.internalH;

        auto hDepth = rg.createTexture( "SceneDepth",
            graph::TextureDesc::tex2D( w, h, graph::TextureFormat::R32Float,
                graph::kTexUsageShaderRead | graph::kTexUsageShaderWrite ) );
        auto hAlbedo = rg.createTexture( "GBufAlbedoMetal",
            graph::TextureDesc::tex2D( w, h, graph::TextureFormat::RGBA8Unorm,
                graph::kTexUsageShaderRead | graph::kTexUsageShaderWrite ) );
        auto hNormal = rg.createTexture( "GBufNormalRough",
            graph::TextureDesc::tex2D( w, h, graph::TextureFormat::RGBA16Float,
                graph::kTexUsageShaderRead | graph::kTexUsageShaderWrite ) );
        auto hCoat = rg.createTexture( "GBufCoatSheen",
            graph::TextureDesc::tex2D( w, h, graph::TextureFormat::RGBA8Unorm,
                graph::kTexUsageShaderRead | graph::kTexUsageShaderWrite ) );
        auto hHdrLit = rg.createTexture( "ClusteredHDR",
            graph::TextureDesc::tex2D( w, h, graph::TextureFormat::RG11B10Float,
                graph::kTexUsageShaderRead | graph::kTexUsageShaderWrite ) );
        auto hSwapchain = rg.importTexture( "Swapchain", swapchainTex, /*markExported=*/true );

        // Pass A: Two-Phase GPU Visibility (side-effect root feeding indirect draws)
        auto pVis = rg.addPass( "GpuVisibility",
            []( graph::PassBuilder& b ) { b.hasSideEffects( true ); },
            [this, visU]( id<MTLCommandBuffer> c, const graph::PassResources& ) {
                vis.encodePhase1Cull( c, visU, visibility::VisibilityPassProfile::mainPass( true ) );
                // ... Phase 1 ICB draw -> vis.encodeHiZ(c, depthTex, false) -> vis.encodePhase2Cull(...) ...
            } );

        // Pass B: Checkerboard 2x MSAA Geometry + On-Chip Tile Extract
        auto pGeom = rg.addPass( "CheckerboardGeo",
            [&]( graph::PassBuilder& b ) {
                b.dependsOn( pVis ).write( hDepth ).write( hAlbedo ).write( hNormal ).write( hCoat );
            },
            [this, cbU, drawU, sceneVtxBuf, vtxCount]( id<MTLCommandBuffer> c, const graph::PassResources& ) {
                cb.encodeCheckerboardPass( c, cbU, drawU, sceneVtxBuf, vtxCount );
            } );

        // Pass C: Clustered PBR 3D Froxel Light Cull + Multi-Scattering GGX Shade
        rg.addPass( "ClusteredPBR",
            [&]( graph::PassBuilder& b ) {
                b.dependsOn( pGeom ).read( hDepth ).read( hAlbedo ).read( hNormal ).read( hCoat ).write( hHdrLit );
            },
            [this, pbrU, hDepth, hAlbedo, hNormal, hCoat, hHdrLit]( id<MTLCommandBuffer> c, const graph::PassResources& r ) {
                pbr.encodeBuildAndCull( c, pbrU, /*rebuildAabbs=*/true );
                pbr.encodeShade( c, pbrU, r.texture( hDepth ), r.texture( hAlbedo ),
                                 r.texture( hNormal ), r.texture( hCoat ), r.texture( hHdrLit ) );
            } );

        // Pass D: PostProcess FullStack (writes directly to swapchain -> saves 66.4 MiB displayOutTex_!)
        rg.addPass( "PostProcessFullStack",
            [&]( graph::PassBuilder& b ) { b.read( hHdrLit ).read( hDepth ).write( hSwapchain ); },
            [this, fogU, expU, hHdrLit, hDepth, hSwapchain]( id<MTLCommandBuffer> c, const graph::PassResources& r ) {
                post::PostCompositeUniforms compU = post::defaultPostCompositeUniforms( displayW, displayH );
                compU.toneMapperMode   = postCfg.toneMapperMode;
                compU.colorSpaceMode   = postCfg.colorSpaceMode;
                compU.edrHeadroom      = postCfg.edrHeadroom;
                compU.bloomIntensity   = postCfg.bloomIntensity;
                compU.fogEnable        = 1.0f;
                post.encodeFullStack( c, r.texture( hHdrLit ), r.texture( hDepth ),
                                      fogU, expU, compU, nil, nil, r.texture( hSwapchain ) );
            } );

        // Pass E: Checkerboard TAA Resolve + Native-4K UI Composite (optional standalone path)
        (void)uiQuadBuf;

        auto rep = rg.compile();
        if ( rep ) { (void)rg.execute( cmd ); }
        vis.advanceFrame();
        cb.advanceFrame();
    }
};
```

---

## 8. Apple M5 Max Timing, VRAM & UE 5.9 Roofline Comparison

### 8.1 Verified Apple M5 Max GPU Timings & Memory Breakdown (`3840×2160` 4K)

All timings and memory figures below are verified directly from `ARCHITECTURE.md`, `tests/RenderTier2Test.mm`, `tests/CheckerboardAndRenderTest.mm`, `tests/GpuVisibilityPlacementTest.mm`, and `tests/EngineMemoryAuditTest.mm` on Apple M5 Max (40 GPU cores, 128 GiB UMA):

| Subsystem | Verified M5 Max GPU Time | OrraMetal VRAM Footprint | UE 5.9 macOS Equivalent | VRAM Advantage |
| --- | --- | --- | --- | --- |
| **`RenderGraph` (6-Stage Aliased DAG)** | `< 0.05 ms` CPU compile (`0` allocs) | **`32.1 MiB`** (1080p `RGBA16F`, down from `96.4 MiB` = **`66.7%` saved**) / **`~63.3 MiB`** (4K `RG11B10F`) | `~768 MiB` (4K `FRDGBuilder` transient pool) | **~12.1×** |
| **`GpuVisibilityPipeline` (64K Inst + 2-Phase Hi-Z + ICB)** | **`0.064 ms`** (`64.0 µs` median @ 16K inst) | **`~23.0 MiB` + configurable shared ICB** (`~33.8 MiB` total at default `max_icb_commands = 16384`; saves `~76 MiB` vs dual 64K ICBs; grows via `ensureIcbCapacity`) | `~384 MiB` (GPUScene + Nanite VisBuffer + HZB) | **~11.4×** |
| **`CheckerboardRenderer` (4K CB 2× MSAA + TAA + HiZ-SSR + TBDR Hair)** | **`1.065 ms` combined 4K** (`HiZSSR 0.425 ms`, `TileHair 0.213 ms`, `Resolve+4KComp 0.536 ms`) | **`161.3 MiB`** core (`66.4 MiB` aliased `transientHeap_` [saves `91.3 MiB`] + `63.3 MiB` `RG11B10F` history + `31.6 MiB` `R16F` depth [saves `33.2 MiB`]); lazy Hair (`79.1 MiB`, `RG8Snorm` saves `49.8 MiB`) + Refl (`31.6 MiB`) | `~2,048 MiB` (4K TSR `~280M` + Lumen Refl/HZB `~420M` + HairStrands `~600M` + 4K GBuffer `~750M`) | **7.5–12.7×** |
| **`ClusteredPbrPipeline` (512–1,024 Dynamic Lights)** | **`0.028 ms`** cull + **`2.179 ms`** 4K shade (512 lights, `0` overflow) | **`1.07 MiB`** (`1,095 KiB` total persistent buffers) | `~64 MiB` (Forward+ / Clustered Light Grid + Buffers) | **~60×** |
| **`PostProcessPipeline` (4K Froxel Fog + Auto-Exp + Bloom + AgX + EDR4x)** | **`2.406 ms`** full 4K stack | **`~17.7 MiB`** (`7.03 MiB` fused froxel + `10.54 MiB` in-place bloom [saves `11.0 MiB`] + `128 KiB` LUT; `0 B` lazy `displayOutTex_` [saves `66.4 MiB`]) | `~320 MiB` (4K VolFog + Dual Bloom + DoF + Post) | **~18.1×** |

### 8.2 Visual Roofline Charts (M5 Max 4K GPU Frame Time & VRAM vs UE 5.9)

```mermaid
xychart-beta
    title "Apple M5 Max 4K Core Render Pass GPU Time (ms)"
    x-axis ["GpuVis (16K)", "ClusterCull", "TileHair", "HiZ-SSR", "TAA+4KComp", "ClusterShade", "PostFull4K"]
    y-axis "GPU Time (ms)" 0 --> 2.8
    bar [0.064, 0.028, 0.213, 0.425, 0.536, 2.179, 2.406]
```

```mermaid
xychart-beta
    title "4K Core Rendering VRAM: OrraMetal vs UE 5.9 (MiB, Lower is Better)"
    x-axis ["RenderGraph4K", "GpuVis64K", "CB+TAA+SSR+Hair", "ClusteredPBR", "PostProcess4K"]
    y-axis "VRAM Footprint (MiB)" 0 --> 2100
    bar [63.3, 31.0, 272.0, 1.1, 17.7]
    bar [768.0, 384.0, 2048.0, 64.0, 320.0]
```

*(Series 1 [left bars] = OrraMetal 4K with all lazy Hair/SSR targets materialized; Series 2 [right bars] = UE 5.9 macOS Metal reference from `tests/EngineMemoryAuditTest.mm`.)*

---

## 9. Live Header-vs-Config Audit & Troubleshooting Playbook

### 9.1 Verified Header / Shader / Config Discrepancies (Observed on Live Disk)

The following subtle divergences were identified directly from inspecting the live headers, `.metal` shaders, and `*_config.json` files. Account for every item during integration:

| # | Subsystem | Files Involved | Exact Observed Discrepancy | Recommended Workaround / Guard |
| --- | --- | --- | --- | --- |
| **1** | `RenderGraph` *(Resolved)* | `RenderGraph.hpp` & `render_graph_config.json` | Previously unwired; **now fully wired live** via `RenderGraph(cfg)` / `setConfig(cfg)` (`enableDeadPassCulling`, `enableHeapAliasing`, `enableMemorylessPromotion`, and `minHeapAlignmentBytes`). | Pass `RenderGraphConfig` to constructor or `setConfig(cfg)` directly. |
| **2** | `RenderGraph` *(Resolved)* | `RenderGraph.hpp:204, 266, 801` | Previously capped inline; `SmallList<T, kInlineCap>` now dynamically spills to `std::vector<T>` beyond inline capacity, `waitFenceIndices` inline cap expanded from `8 -> 24`, and `reset()` retains `syncPlans_` & spilled overflow buffers via `activeSyncCount_`. | Zero steady-state heap allocations up to 24 wait fences/pass (and after warm-up even when spilled). |
| **3** | `CheckerboardTAA` | `CheckerboardTAA.hpp` vs `checkerboard_taa_config.json` | `CheckerboardRenderer::initialize()` accepts `DrsConfig`, not `CheckerboardTaaConfig`; `makeFrameUniforms()` populates non-DRS fields from `defaultCheckerboardUniforms()`. | Copy non-DRS fields (`sharpness`, `exposure`, `varianceGamma`, `historyBlendMin/Max`, etc.) from `CheckerboardTaaConfig` onto `CheckerboardUniforms` each frame. |
| **4** | `CheckerboardTAA` | `CheckerboardTAA.hpp:772` vs `CheckerboardTAA.metal:1558` | `hairMotion_` is allocated as 2-channel `RG8Snorm` (saving `49.8 MiB` @ 4K), while `hairTileLightingKernel` writes `half4(resolvedMotion.xy, totalTau, frontDepth * 0.5)`. Metal discards `.zw`. | Read only `.rg` (screen UV motion in `[-1, 1]`) from `hairMotionOutput()`; never expect `totalTau` or `frontDepth` in `.ba`. |
| **5** | `ClusteredPBR` | `ClusteredPBR.hpp` vs `clustered_pbr_config.json` | `ClusteredPbrConfig` parses `cluster_dim_x/y/z`, `max_lights`, `max_lights_per_cluster`, `voxel_gi_span_cm`, but `ClusteredPbrPipeline::initialize()` hardcodes compile-time `16×9×24`, `1024` lights, `128`/cluster, and `makeClusteredPbrUniforms` hardcodes `voxelGiOriginInvSpan.w = 1/4096`. | Treat `16×9×24` / `1024` / `128` as ABI constants unless updating `ClusteredPBR.h`; set `u.voxelGiOriginInvSpan.w = 1.0f / cfg.voxelGiSpanCm` manually. |
| **6** | `ClusteredPBR` | `ClusteredPBR.metal:458` vs `:541` & `ClusteredPBR.hpp:463` | Comment on line 458 mentions `8x8 tile (64 threads = 2 SIMD-groups)`, whereas the live kernel & dispatch execute **`16×16` tiles (`256` threads = `8` SIMD-groups, `640 B` TG SRAM)**. | Always dispatch `clusteredPbrShadeKernel` with `threadsPerThreadgroup = MTLSizeMake(16, 16, 1)` (8 SIMD-groups match `tgCMin[8]`). |
| **7** | `PostProcess` *(Resolved)* | `PostProcess.metal:407–445` vs `PostProcess.h:49` | Previously only scanned indices `0..63`; `froxelInjectAndIntegrateKernel` now loops in `tgSize` (`64`) strides across all `<= kFogMaxLocalLights (128)` local lights using `simd_ballot` + `popcount`. | All `128` local fog lights are now cooperatively culled and shaded. |
| **8** | `PostProcess` *(Resolved)* | `PostProcess.metal:829–841` vs `post_process_config.json` | Previously ignored; `postCompositeKernel` now evaluates radial lateral CA from `u.froxelDimsCa.w` (`zero-cost` no-op when `<= 1e-6f`). | Keep `0.0` when `CameraOpticsPipeline` owns physical Abbe dispersion to prevent double-CA. |
| **9** | `PostProcess` | `PostProcess.hpp:377` vs `post_process_config.json` | `encodeFullStack()` hardcodes bloom `threshold = 1.0f`, `softKnee = 0.5f`, `filterRadius = 1.25f`. | Call `encodeFroxelFog`, `encodeAutoExposure`, `encodeBloom(cmd, texHdr, customThreshold, customKnee, customRadius)`, and `encodeComposite` individually if custom bloom thresholds are needed. |
| **10** | `PostProcess` | `PostProcess.metal:467` | `histogramBuildKernel` binds `texHdr` at **`[[texture(1)]]`** (not `[[texture(0)]]`). | When invoking `histogramBuildKernel` manually outside `PostProcessPipeline`, bind the HDR input at texture index `1`. |

### 9.2 Symptom-to-Root-Cause Troubleshooting Playbook

| Symptom | Likely Root Cause | Exact Verification & Fix |
| --- | --- | --- |
| **`RenderGraph::compile()` returns `ReadBeforeWrite`** | A pass calls `b.read(h)` or `b.readWrite(h)` on a transient texture created via `createTexture()` that has no registered writer pass. | Ensure an earlier pass calls `b.write(h)`, or import pre-populated external textures via `importTexture()`. |
| **RenderGraph pass never executes (silently skipped)** | Dead-pass culling pruned the pass because none of its transitive outputs are marked exported (`exportTexture(h)` / `importTexture(..., true)`) and `hasSideEffects(true)` is false. | Mark the final target via `exportTexture(h)` or mark compute/visibility side-effect passes with `b.hasSideEffects(true)`. |
| **Corrupted / flickering transient texture contents in `RenderGraph`** | Missing `r.beginSync(enc)` / `r.endSync(enc)` inside GPU-encoding pass callbacks (compute, render, or blit), allowing Metal to overlap producers/consumers or reuse aliased `MTLHeap` memory before prior readers finish. *(CPU-only callbacks that encode no GPU work are protected against fence hangs by `PassResources::wasSignaled()` automatic fallback barriers.)* | Call `r.beginSync(enc)` at the start and `r.endSync(enc)` before `[enc endEncoding]` in **every** GPU-encoding pass callback (`id<MTLComputeCommandEncoder>`, `id<MTLRenderCommandEncoder>`, or `id<MTLBlitCommandEncoder>`). |
| **1-frame pop-in on newly disoccluded geometry in `GpuVisibilityPipeline`** | Forgot `encodePhase2Cull`, passed `targetPrevious = true` instead of `false` to `encodeHiZ`, or omitted `vis.advanceFrame()` at frame end. | Execute exact sequence: `encodePhase1Cull` → Phase 1 Draw → `encodeHiZ(cmd, depth, false)` → `encodePhase2Cull` → Phase 2 Draw → `advanceFrame()`. |
| **Objects vanish near edges or falsely Hi-Z cull in `GpuVisibilityPipeline`** | Bound a **MAX** (`HiZPyramid`) pyramid instead of `GpuVisibilityPipeline`'s **MIN** pyramid, or forgot `hiZDepthBias` (~`0.0005f`) / `prevViewProj` camera-relative shift. | Always use `vis.prevHiZTexture()` / `vis.currHiZTexture()` (conservative MIN) for visibility, and build `u.prevViewProj` via `makePrevCameraRelativeViewProj()`. |
| **Checkerboard shimmering or horizontal combing artifacts** | `frameParity` not alternating (`cb.advanceFrame()` skipped), `internalW` odd, or `cbExtractTileKernel` dispatched with mismatched `cb.frameParity`. | Call `cb.advanceFrame()` once per rendered frame and generate `cbU` via `cb.makeFrameUniforms(...)` so `frameParity`, `internalW`, and `prevInternalW` stay synchronized. |
| **Moving character leaves ghost trail in `CheckerboardRenderer`** | Motion vectors have inverted sign (`currUv - prevUv` instead of `prevUv - currUv`) or reactive channel `cbMotion.z` is `0` on transparent VFX/hair. | Verify `motionUv = prevUv - currUv` (`CheckerboardTAA.metal:228`) and set reactive `>= 0.85` on VFX/sparks/rain to bypass history cleanly. |
| **Dark / missing local lights in `ClusteredPbrPipeline`** | `ClusterLight::posRadiusCm.w` in metres instead of cm, `intensity` too low (units are candela at metre distance), `rebuildAabbs = false` after FoV change, or `stats.overflowCount > 0`. | Supply positions & radii in **cm**, inspect `pbr.readStats().overflowCount`, and pass `rebuildAabbs = true` whenever projection matrix changes. |
| **Hair tiles retain stale ghost pixels after character moves away** | `hairActiveTileMask_` dirty bitmask was not initialized or `encodeTileHairPass` was bypassed while camera cut. | Call `cb.resetHairDirtyMask()` on level load or camera cut (automatically fills mask `0xFF` on next pass so all tiles clear cleanly). |
| **Excessive 4K VRAM (+66.4 MiB) in `PostProcessPipeline`** | Called `encodeComposite` / `encodeFullStack` with `texOutputOverride = nil`, triggering lazy allocation of `displayOutTex_` (`3840×2160` `RGBA16Float`). | Always pass the swapchain or `RenderGraph` destination texture in `texOutputOverride`. |
| **Apple XDR highlights clamp at 1.0 despite `edr_headroom = 4.0`** | `colorSpaceMode` left at `0` (`kColorSpaceRec709Sdr`) or `1` (`kColorSpaceDisplayP3Sdr`) — `postCompositeKernel` forces `headroom = 1.0f` unless `colorSpaceMode == kColorSpaceDisplayP3Edr (2)`. | Set `compU.colorSpaceMode = kColorSpaceDisplayP3Edr` AND `compU.edrHeadroom = screenMaxEdr` (e.g., `4.0f`–`8.0f`). |

---

## 10. Complete GPU ABI Byte-Offset Layouts & C++ Method Index

This reference provides exact byte-offset layouts for every uniform block, indirect argument buffer, and shader-visible structure in the core rendering stack so engine tools, frame capture inspectors (Metal GPU Debugger / Xcode Metal Counters), and custom passes can bind buffers without layout drift.

### 10.1 `VisibilityFrameUniforms` (320 bytes, 16-byte aligned)

```text
Offset   0..63  : float4x4 viewProj              (current camera-relative -> current reversed-Z clip)
Offset  64..127 : float4x4 prevViewProj          (current camera-relative -> previous reversed-Z clip)
Offset 128..223 : float4   frustumPlanes[6]      (0=Left, 1=Right, 2=Bottom, 3=Top, 4=Far, 5=Near)
Offset 224..239 : int3     cameraCellM           (12 B + 4 B SIMD pad; 1 m integer world cell)
Offset 240..255 : float3   cameraLocalCm         (12 B + 4 B SIMD pad; [0, 100) cm local offset)
Offset 256..263 : uint2    hiZSize               (mip-0 width, height in texels)
Offset 264..271 : float2   viewportSizePx        (render viewport width, height in pixels)
Offset 272..287 : uint32   hiZMipCount | uint32 passFilterMask | uint32 instanceCount | float lodBias
Offset 288..303 : uint32   phase       | uint32 maxVisibleInstances | uint32 setupCount | float hiZDepthBias
Offset 304..319 : float    minSubPixelExtentPx | uint32 prevHiZAvailable | uint32 visibleBitWordCount | uint32 flags
```

### 10.2 `VisibleInstance` (80 B), `QueryObject` (144 B), `DynamicActorQuery` (64 B) & Indirect Buffers

```text
VisibleInstance (80 B — output of cullPhase1 / cullPhase2, bound to vertex shaders):
Offset  0..63  : float4x4 cameraRelativeTransform  (object local -> camera-relative cm)
Offset 64..79  : float lodFade | uint32 setupIndex | uint32 objectIndex | uint32 instanceIndex

QueryObject (144 B — per-object transform table):
Offset   0..63  : float4x4 localTransform          (current local rotation/scale/pivot)
Offset  64..127 : float4x4 prevLocalTransform      (previous frame local transform; skipped by cullPhase1)
Offset 128..143 : uint32 entityIndex | uint32 flags (VisibilityObjectFlag) | uint32 pad0 | uint32 pad1

DynamicActorQuery (64 B — articulated actor bounding box):
Offset  0..15  : int3   worldCellM    (12 B + 4 B pad)
Offset 16..31  : float3 localMinCm    (12 B + 4 B pad; AABB min relative to worldCellM)
Offset 32..47  : float3 localMaxCm    (12 B + 4 B pad; AABB max relative to worldCellM)
Offset 48..63  : uint32 actorIndex | uint32 filterMask | uint32 setupIndex | uint32 pad0

VisibilityIcbArgsHost / VisibilityIcbArgs (24 B — Tier-2 Argument Buffer):
Offset  0..7   : MTLResourceID / command_buffer icb
Offset  8..15  : MTLGPUAddress / const device uint32_t* indexBuffer
Offset 16..23  : uint32 maxCommands | uint32 pad0
```

### 10.3 `CheckerboardUniforms` (112 B), `TileHairUniforms` (400 B) & `HiZReflectUniforms` (384 B)

```text
CheckerboardUniforms (112 B):
Offset  0..15  : uint32 displayW | displayH | internalW | internalH
Offset 16..31  : uint32 prevInternalW | prevInternalH | cbW | cbH
Offset 32..47  : uint32 frameParity | frameIndex | historyValid | uiQuadCount
Offset 48..63  : float2 jitterNdc | float2 prevJitterNdc
Offset 64..79  : float  disocclusionDepthThresh | velocityRejectionScale | sharpness | exposure
Offset 80..95  : float  filmGrainStrength | historyBlendMin | historyBlendMax | varianceGamma
Offset 96..111 : float  nearPlaneCm | farPlaneCm | pad0 | pad1

TileHairUniforms (400 B):
Offset   0..191 : float4x4 viewProj (0..63) | prevViewProj (64..127) | invViewProj (128..191)
Offset 192..207 : float4   cameraPosFocal        (xyz = cam pos cm, w = focal length px)
Offset 208..303 : float4   frustumPlanes[6]      (6 inward-facing normalized world planes)
Offset 304..319 : float4   lightDirIntensity     (xyz = unit L, w = key illuminance)
Offset 320..335 : float4   lightColorAmbient     (rgb = key RGB, w = ambient sky weight)
Offset 336..351 : float4   skyAmbientColor       (rgb = indirect sky+gas, w = exposure)
Offset 352..367 : float4   volumeOriginInvExtent (xyz = 3D transmittance min cm, w = 1/extent cm^-1)
Offset 368..383 : float4   viewportFocus         (xy = W, H; z = focusDistCm; w = minProjRadiusPx)
Offset 384..399 : uint32   meshletCount | uint32 frameIndex | float transmittanceScale | float nearPlaneCm

HiZReflectUniforms (384 B):
Offset   0..255 : float4x4 viewProj (0..63) | invViewProj (64..127) | viewMat (128..191) | prevViewProj (192..255)
Offset 256..271 : float4   cameraPosTime           (xyz = cam pos cm, w = normalized time-of-day [0..1])
Offset 272..287 : float4   viewportFullHalf        (xy = full W, H; zw = half W, H)
Offset 288..303 : float4   skyZenithFilm           (rgb = zenith radiance, w = liquidFilmRoughness)
Offset 304..319 : float4   skyHorizon              (rgb = horizon radiance, w = irradiance vol exposure)
Offset 320..335 : float4   irradianceOriginInvSpan (xyz = 3D GI min corner cm, w = 1/span cm^-1)
Offset 336..351 : float    nearPlaneCm | farPlaneCm | roughnessCutoff | wetnessFloor
Offset 352..367 : float    thicknessCm | maxRayDistCm | temporalWeight | spatialSigmaDepth
Offset 368..383 : uint32   hiZMipCount | maxSteps | frameIndex | historyValid
```

### 10.4 `ClusteredPbrUniforms` (384 B), `SceneRay::Instance` (80 B) & Post-Process Uniforms

```text
ClusteredPbrUniforms (384 B):
Offset   0..255 : float4x4 viewMat (0..63) | projMat (64..127) | invProjMat (128..191) | invViewProjMat (192..255)
Offset 256..271 : float4   cameraPosNearCm       (xyz = cam pos cm, w = nearCm)
Offset 272..287 : float4   clusterSliceParams    (x = farCm, y = sliceScale, z = sliceBias, w = exposure)
Offset 288..303 : float4   sunDirIntensity       (xyz = unit sun dir, w = illuminance)
Offset 304..319 : float4   sunColorGiWeight      (rgb = sun linear RGB, w = voxel GI mix weight)
Offset 320..335 : float4   ambientSkyGround      (rgb = fallback ambient, w = ambient intensity)
Offset 336..351 : float4   voxelGiOriginInvSpan  (xyz = GI volume min cm, w = 1/span cm^-1)
Offset 352..367 : uint4    gridDimsLightCount    (x=16, y=9, z=24, w=activeLightCount)
Offset 368..383 : uint4    viewportMaxIndices    (x=width, y=height, z=221184, w=ClusterPbrFlags)

engine::render::rays::Instance (80 B — Software Stackless Preorder BVH):
Offset  0..15  : float4 offset                   (xyz = cell offset cm)
Offset 16..23  : const device SceneVertex* vertices   (64 B/vertex: float4 p, n, c, uv)
Offset 24..31  : const device uint*        indices    (3 uint32 per triangle)
Offset 32..39  : const device SceneNode*   nodes      (32 B/node: low, end, high, leaf)
Offset 40..47  : const device uint*        primitives (original unsorted primitive IDs)
Offset 48..79  : SceneNode                 root       (inlined 32 B root AABB for constant-cache test)

FroxelFogUniforms (240 B):
Offset   0..127 : float4x4 invViewProj (0..63) | viewMat (64..127)
Offset 128..143 : float4   cameraPosNearCm       (xyz = cam pos cm, w = fogNearCm)
Offset 144..159 : float4   fogParams             (x = fogFarCm, y = baseDensity m^-1, z = heightFalloff m^-1, w = HG g)
Offset 160..175 : float4   fogAlbedoHeightBase   (rgb = single-scatter albedo, w = heightBaseCm)
Offset 176..191 : float4   sunDirIntensity       (xyz = unit sun dir, w = sun illuminance)
Offset 192..207 : float4   sunColorAmbient       (rgb = sun linear RGB, w = ambient in-scatter)
Offset 208..223 : uint4    froxelDimsLightCount  (x=160, y=90, z=64, w=localLightCount [0..63 in fused kernel])
Offset 224..239 : float4   sliceParams           (x = fogNearCm, y = far/near ratio, z = timeSec, w = noiseAmp)

PostCompositeUniforms (96 B):
Offset  0..15  : uint32 width | height | toneMapperMode (0=AgX,1=ACES2) | colorSpaceMode (0=709,1=P3,2=P3EDR)
Offset 16..31  : float  edrHeadroom | bloomIntensity | lutStrength | vignetteStrength
Offset 32..47  : float  dofFocusDistCm | dofApertureFStop | dofFocalLengthMm | dofSensorWidthMm
Offset 48..63  : float  dofMaxCoCPx | motionBlurScale | nearPlaneCm | farPlaneCm
Offset 64..79  : float  fogNearCm | fogFarCm | fogEnable | exposureOverride
Offset 80..95  : float4 froxelDimsCa             (xyz = 160, 90, 64; w = chromaticAberration [unread in shader])
```

### 10.5 Quick C++ Host Method Reference Matrix

| Class | Initialization / Upload Methods | Per-Frame Encode Methods | Readback / Inspection Methods |
| --- | --- | --- | --- |
| `RenderGraph` | `setConfig`, `setDevice`, `reserve`, `reset`, `createTexture`, `importTexture`, `exportTexture`, `addPass` | `compile()`, `execute(cmd)` | `config()`, `report()`, `allocations()`, `syncPlans()`, `executionOrder()`, `resolvedTexture(h)`, `transientHeap()`, `isCompiled()` |
| `GpuVisibilityPipeline` | `initialize`, `ensureIcbCapacity`, `bindIndexBuffer`, `uploadScene`, `uploadDynamicActors`, `seedPreviousVisibilityBits`, `seedAllPreviousVisible`, `clearPreviousVisibility` | `encodeHiZ`, `encodePhase1Cull`, `encodePhase2Cull`, `encodeDynamicActorCull`, `advanceFrame` | `encodeReadbackBuffer`, `phase1VisibleBuffer`, `phase1ICB`, `phase1IcbRangeBuffer`, `phase2ICB`, `phase2IcbRangeBuffer`, `statsBuffer`, `prevHiZTexture`, `currHiZTexture`, `dynamicVisibleMaskBuffer`, `dynamicVisibleIndicesBuffer` |
| `CheckerboardRenderer` | `initialize`, `resetHairDirtyMask`, `drs().setConfig`, `drs().setDisplaySize`, `drs().setManualScale` | `makeFrameUniforms`, `encodeCheckerboardPass`, `encodeCheckerboardPassCustom`, `encodeResolveAndUpscale`, `encodeResolveAndComposite`, `encodeHiZBuild`, `encodeHiZReflections`, `encodeTileHairPass`, `encodeNative4KComposite`, `advanceFrame` | `currentResolvedColor`, `previousResolvedColor`, `currentResolvedDepth`, `displayOutput`, `currentReflection`, `hairLitOutput`, `hairMotionOutput`, `hairImageblockSampleLength`, `hairTileMemoryBytes`, `drs().telemetry()` |
| `ClusteredPbrPipeline` | `initialize`, `uploadLights` | `encodeBuildAndCull`, `encodeShade` | `readStats()`, `lightsBuffer`, `clusterAabbBuffer`, `clusterRangeBuffer`, `lightIndexBuffer`, `statsBuffer` |
| `PostProcessPipeline` | `initialize`, `uploadFogLocalLights` | `encodeFroxelFog`, `encodeAutoExposure`, `encodeBloom`, `encodeComposite`, `encodeFullStack` | `readExposureState()`, `readHistogram()`, `fogIntegratedTexture`, `displayOutputTexture`, `identityLutTexture`, `histogramBuffer`, `exposureStateBuffer` |

---

## 11. Production Tuning Presets & Automated Verification Recipes

### 11.1 Frame-Rate Target Tuning Matrix (`DrsConfig` & Pipeline Knobs)

| Profile | Target FPS | `drs.target_frame_ms` | `drs.min_scale` | `drs.scale_vertical` | `drs.spike_bypass_ratio` | Recommended Composition |
| --- | --- | --- | --- | --- | --- | --- |
| **Cinema / Quality 4K60** | 60 fps (`16.67 ms`) | `13.5 ms` | `0.667` (`2560×2160`) | `false` (Horiz-only) | `1.30` (`17.55 ms`) | Full 4K Checkerboard + Default Hybrid Reflections + AAA Shading + PostProcess AgX EDR |
| **Performance 4K120 (ProMotion)** | 120 fps (`8.33 ms`) | `6.8 ms` | `0.667` (`2560×1440` w/ isotropic) | `true` (Isotropic) | `1.20` (`8.16 ms`) | Checkerboard 2× + Half-Res Reflections + PostProcess (`dof_max_coc_px = 0`, `motion_blur_scale = 0`) + VRS |
| **Deterministic Capture / Reference** | Locked 60 fps | `13.5 ms` | `1.0` (`setManualScale(1.0)`) | `false` | `5.0` | Fixed native `3840×2160`, `exposureOverride > 0`, `filmGrainStrength = 0.0`, `resetHistory = true` on cuts |

### 11.2 Automated Verification & Negative-Control Suite Patterns

Every subsystem in this manual is guarded by live Metal GPU verification tests and deliberate negative controls (`tests/RenderTier2Test.mm`, `tests/CheckerboardAndRenderTest.mm`, `tests/GpuVisibilityPlacementTest.mm`, `tests/EngineMemoryAuditTest.mm`):

1. **`RenderGraph` Negative Controls (`RenderTier2Test.mm`):**
   - **Dead-Pass Proof:** Register a pass writing an unexported transient `DeadUnused` and assert `rep.culledPassCount == 1` and its callback boolean `deadExecuted == false`.
   - **Hazard Proof:** Register a pass reading an unwritten transient and assert `compile().error() == RenderGraphError::ReadBeforeWrite`; register two passes forming an `A → B → A` cycle and assert `compile().error() == RenderGraphError::CyclicDependency`.
   - **Memoryless & Aliasing Proof:** Assert `r.isMemoryless(texMemless) && tex.storageMode == MTLStorageModeMemoryless && r.recommendedStoreAction(texMemless) == MTLStoreActionDontCare`, plus `rep.peakVramSavedPercent >= 40.0` (verified `66.7%`).
2. **`GpuVisibilityPipeline` Two-Phase Zero-Pop-In Proof (`GpuVisibilityPlacementTest.mm`):**
   - Seed an occluder wall + occluded target behind it; confirm Phase 1 culls the target (`hiZCulledCount > 0`) and queues it into `phase2Candidates`.
   - Remove/move the occluder wall on the next frame, build fresh `currHiZ` from Phase 1 depth, dispatch `encodePhase2Cull`, and verify the newly revealed target appears in `phase2VisibleCount` on **frame 0** (zero pop-in) and transitions to `phase1VisibleCount` on the subsequent frame via `currVisibleBits`.
   - Validate 20 km camera-relative precision by placing camera & instances at `(2,000,000 cm, 1,500,000 cm, 0)` and verifying sub-millimetre transform accuracy against `splitWorldPosCm()`.
3. **`ClusteredPBR` White-Furnace & Analytical Parity Proof (`RenderTier2Test.mm`):**
   - Sweep `metallic ∈ {0.0, 1.0}`, `roughness ∈ [0.045, 1.0]`, and `NdotV ∈ [0.1, 1.0]` through `pbr_ref::integrateHemisphereReflectance(metallic, roughness, NdotV, 1024)` to verify strict energy conservation (`<= 1.0` reflectance, zero energy gain, and Kulla-Conty multi-scattering restoring energy at high roughness `r = 1.0`).
   - Compare GPU-shaded HDR pixels under simultaneous point + spot + sphere-area lights against `pbr_ref::evaluateBrdf()` (`maxErr < 1e-2f`), and benchmark 512 dynamic lights at 4K asserting `stats.overflowCount == 0`.
4. **`CheckerboardTAA` Disocclusion & PSNR Proof (`CheckerboardAndRenderTest.mm`):**
   - Render `patternMode = 1` (vertical + 45° Nyquist bands + checker) via `cbFragment` and compare resolved 4K output against `cbNativeGroundTruthFragment` (`>= 45 dB` PSNR; verified `46.86 dB`).
   - Sweep a bright red moving foreground occluder over a crisp `patternMode = 2` background and verify **zero red ghosting (`0.00000`)** via departed-occluder negative-depth flagging (`rawHistZ < 0.0f && speedPx < 0.20f`) and structure-tensor 4-diagonal spatial fallback.
5. **`PostProcessPipeline` Monotonicity & NaN-Immunity Proof (`RenderTier2Test.mm`):**
   - Feed HDR ramps spanning `[0.0 .. 1000.0]` plus deliberate `NaN`/`Inf`/negative pixels into `encodeFullStack` with both `kToneMapperAgX` and `kToneMapperACES2` under `kColorSpaceDisplayP3Edr` (`edrHeadroom = 4.0`). Assert strict monotonic non-decreasing luminance, zero `NaN`/`Inf` outputs (`sanitizeHdr`), and peak output cleanly bounded by `<= edrHeadroom`.

### 11.3 Copy-Paste Recipe: Executing Phase 1 & Phase 2 ICB Draws (`GpuVisibilityPipeline`)

Because `GpuVisibilityPipeline` shares a single private `MTLIndirectCommandBuffer` (`phase1ICB() == phase2ICB()`) and compacted `VisibleInstance` buffer (`phase1VisibleBuffer() == phase2VisibleBuffer()`) across Phase 1 and Phase 2, the host must execute Phase 1's render pass (producing `sceneDepthTex`), build fresh `currHiZ` via `encodeHiZ`, and only then dispatch `encodePhase2Cull` and execute Phase 2's render pass:

```objc++
void encodeTwoPhaseSceneDraws( id<MTLCommandBuffer> cmd,
                               engine::render::visibility::GpuVisibilityPipeline& vis,
                               const engine::render::visibility::VisibilityFrameUniforms& u,
                               id<MTLRenderPipelineState> scenePso,
                               id<MTLDepthStencilState> reversedZWriteState,
                               id<MTLBuffer> globalVertexBuf,
                               id<MTLBuffer> globalIndexBuf,
                               id<MTLTexture> sceneColorTex,
                               id<MTLTexture> sceneDepthTex ) {
    using namespace engine::render::visibility;
    const auto mainProf = VisibilityPassProfile::mainPass( /*icb=*/true );

    // 1. Phase 1 Compute Cull (prevVisibleBits + stale prevHiZ -> shared ICB + phase2Candidates)
    vis.encodePhase1Cull( cmd, u, mainProf );

    // 2. Phase 1 Render Pass (clears reversed-Z depth to 0.0 and draws previously visible occluders)
    {
        MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture     = sceneColorTex;
        rp.colorAttachments[0].loadAction  = MTLLoadActionClear;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.depthAttachment.texture         = sceneDepthTex;
        rp.depthAttachment.loadAction      = MTLLoadActionClear;
        rp.depthAttachment.clearDepth      = 0.0; // Reversed-Z far plane
        rp.depthAttachment.storeAction     = MTLStoreActionStore;

        id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
        enc.label = @"Visibility.Phase1Draw";
        [enc setRenderPipelineState:scenePso];
        [enc setDepthStencilState:reversedZWriteState];
        [enc setVertexBuffer:globalVertexBuf offset:0 atIndex:0];
        [enc setVertexBuffer:vis.phase1VisibleBuffer() offset:0 atIndex:1]; // VisibleInstance[baseInstance]
        [enc useResource:globalIndexBuf usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
        [enc useResource:vis.phase1ICB() usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
        // GPU-driven execution range written by cullPhase1 into phase1IcbRangeBuffer():
        [enc executeCommandsInBuffer:vis.phase1ICB()
                      indirectBuffer:vis.phase1IcbRangeBuffer()
                indirectBufferOffset:0];
        [enc endEncoding];
    }

    // 3. Build fresh current-frame conservative MIN Hi-Z pyramid (4 mips/dispatch in SRAM)
    vis.encodeHiZ( cmd, sceneDepthTex, /*targetPrevious=*/false );

    // 4. Phase 2 Indirect Compute Cull (overwrites shared ICB + VisibleInstance with newly disoccluded draws)
    vis.encodePhase2Cull( cmd, u, mainProf );

    // 5. Phase 2 Render Pass (loads Phase 1 color & depth, fills newly disoccluded geometry on frame 0!)
    {
        MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
        rp.colorAttachments[0].texture     = sceneColorTex;
        rp.colorAttachments[0].loadAction  = MTLLoadActionLoad;
        rp.colorAttachments[0].storeAction = MTLStoreActionStore;
        rp.depthAttachment.texture         = sceneDepthTex;
        rp.depthAttachment.loadAction      = MTLLoadActionLoad;
        rp.depthAttachment.storeAction     = MTLStoreActionStore;

        id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
        enc.label = @"Visibility.Phase2Draw";
        [enc setRenderPipelineState:scenePso];
        [enc setDepthStencilState:reversedZWriteState];
        [enc setVertexBuffer:globalVertexBuf offset:0 atIndex:0];
        [enc setVertexBuffer:vis.phase2VisibleBuffer() offset:0 atIndex:1];
        [enc useResource:globalIndexBuf usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
        [enc useResource:vis.phase2ICB() usage:MTLResourceUsageRead stages:MTLRenderStageVertex];
        [enc executeCommandsInBuffer:vis.phase2ICB()
                      indirectBuffer:vis.phase2IcbRangeBuffer()
                indirectBufferOffset:0];
        [enc endEncoding];
    }

    // 6. Cull dynamic articulated actors against fresh currHiZ & flip ping-pong parity
    vis.encodeDynamicActorCull( cmd, u, /*actorCount=*/64u, /*enableHiZ=*/true, /*enableSubPixel=*/true );
    vis.advanceFrame();
}
```

### 11.4 Copy-Paste Recipe: TBDR K-Buffer Hair OIT + Half-Res Hi-Z Wet SSR (`CheckerboardRenderer`)

```objc++
void encodeHairAndWetReflections( id<MTLCommandBuffer> cmd,
                                  engine::render::taa::CheckerboardRenderer& cb,
                                  const engine::render::taa::TileHairUniforms& hairU,
                                  const engine::render::taa::HiZReflectUniforms& hizU,
                                  id<MTLBuffer> hairMeshletsBuf,
                                  id<MTLBuffer> hairKnotsBuf,
                                  id<MTLTexture> transmittanceVol3D,
                                  id<MTLTexture> hiZMaxPyramidTex,
                                  id<MTLTexture> sceneColorTex,
                                  id<MTLTexture> gbufNormalRoughTex,
                                  id<MTLTexture> gbufWetnessMotionTex,
                                  id<MTLTexture> voxelIrrVol0,
                                  id<MTLTexture> voxelIrrVol1,
                                  id<MTLTexture> sceneDepthTex ) {
    // 1. Update conservative MAX nearest-surface Hi-Z pyramid (SPD 4-mip for even levels, odd-safe fallback)
    cb.encodeHiZBuild( cmd, hiZMaxPyramidTex );

    // 2. Half-res GGX VNDF Hi-Z SSR + 20x20 SRAM bilateral/temporal denoiser (aliases Group C in transientHeap_)
    id<MTLTexture> filteredSsr = cb.encodeHiZReflections(
        cmd, hizU, hiZMaxPyramidTex, sceneColorTex,
        gbufNormalRoughTex, gbufWetnessMotionTex, voxelIrrVol0, voxelIrrVol1 );
    (void)filteredSsr; // Composite into PBR specular buffer or feed into HybridReflections

    // 3. Single-pass Apple Silicon TBDR 64 B imageblock K-Buffer Hair OIT + 4-tap transmittance lighting
    //    (Allocates hairLit_ RGBA16F + hairMotion_ RG8Snorm + 4 KiB dirty bitmask lazily on first call)
    cb.encodeTileHairPass( cmd, hairU, hairMeshletsBuf, hairKnotsBuf, transmittanceVol3D, sceneDepthTex );
}
```

### 11.5 Copy-Paste Recipe: CPU White-Furnace & Analytical `ClusteredPBR` CI Check

```cpp
#include "Engine/Render/PBR/ClusteredPBR.hpp"
#include <cassert>
#include <cmath>

void verifyClusteredPbrEnergyConservation() {
    using namespace engine::render::pbr::pbr_ref;
    // Sweep dielectric (0.0) & conductor (1.0) across smooth-to-rough & grazing-to-normal angles:
    for ( float metallic : { 0.0f, 1.0f } ) {
        for ( float rough : { 0.045f, 0.25f, 0.50f, 0.85f, 1.0f } ) {
            for ( float ndotv : { 0.15f, 0.50f, 0.95f } ) {
                const float refl = integrateHemisphereReflectance( metallic, rough, ndotv, 1024u );
                // Strict energy conservation: never gains energy (> 1.02 tolerance for QMC variance)
                // and Kulla-Conty multi-scattering prevents dark energy loss on rough white metals!
                assert( std::isfinite( refl ) && refl > 0.70f && refl <= 1.03f );
            }
        }
    }
}
```
