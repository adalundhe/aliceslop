# OrraMetal GPU Timeline Sync, Frame Pacing & Master RenderGraph Pipeline (`FrameSyncRing`, `FramePacer`, `EngineFrameRenderer`)

> **Domain:** `OrraMetal/Engine/Render/` · **Namespace:** `engine::render`  
> **Source Files:** [`Engine/Render/FrameSyncRing.h`](../../Render/FrameSyncRing.h) · [`Engine/Render/FrameSyncRing.hpp`](../../Render/FrameSyncRing.hpp) · [`Engine/Render/FramePacer.hpp`](../../Render/FramePacer.hpp) · [`Engine/Render/EngineFrameRenderer.hpp`](../../Render/EngineFrameRenderer.hpp) · [`Engine/Render/EngineFrameRenderer.metal`](../../Render/EngineFrameRenderer.metal) · [`Engine/Render/MetalEncoding.hpp`](../../Render/MetalEncoding.hpp) · [`Engine/API/OrraEngine.hpp`](../../API/OrraEngine.hpp)  
> **AOT Shader Artifact:** `Saved/OrraMetal/Engine.metallib` (compiled from `EngineFrameRenderer.metal` via `OrraMetal/Makefile`)  
> **Mirrored Configs:**  
> - [`Engine/Config/Render/frame_sync_ring_config.json`](../../Config/Render/frame_sync_ring_config.json) (Registry Key: `"Render/FrameSyncRing"`, `schema_version = 1`, `8` keys)  
> - [`Engine/Config/Render/frame_pacer_config.json`](../../Config/Render/frame_pacer_config.json) (Registry Key: `"Render/FramePacer"`, `schema_version = 1`, `10` keys)  
> - [`Engine/Config/Render/engine_frame_renderer_config.json`](../../Config/Render/engine_frame_renderer_config.json) (Registry Key: `"Render/EngineFrameRenderer"`, `schema_version = 1`, `19` keys)  
> **Verification Suites:** [`OrraMetal/tests/FrameSyncAndPacerTest.mm`](../../../tests/FrameSyncAndPacerTest.mm) · [`OrraMetal/tests/EngineFrameRendererTest.mm`](../../../tests/EngineFrameRendererTest.mm)  
> **Companion Manuals:** [RenderGraph, Visibility & TAA](RenderGraphVisibilityAndTaa.md) · [Shader Pipeline & PSO Streaming](../Streaming/ShaderPipelineAndPsoStreaming.md) · [View-Dependent Streaming](../Streaming/ViewDependentStreaming.md) · [Units, Config Bootstrap & Studio Facades](../API/UnitsConfigBootstrapAndStudioFacades.md)

`FrameSyncRing`, `FramePacer`, and `EngineFrameRenderer` form OrraMetal's universal frame-execution backbone for Apple Silicon Unified Memory Architecture (UMA). Together they eliminate `waitUntilCompleted` CPU stalls, provide 18-core lock-free UMA upload/readback rings, pace live displays (`FixedLock` / `ProMotionAdaptive`) and bit-exact offline captures (`DeterministicCapture`), and orchestrate all 11 config-toggled visual pipeline stages (16 `EngineRenderStage` slots) over an untracked placement `MTLHeap` with automatic dead-pass culling and all-readers `MTLFence` synchronization.

---

## Table of Contents

1. [Architecture & Composable Design](#1-architecture--composable-design)
2. [Synchronization, Pacing & Master Pipeline Diagrams](#2-synchronization-pacing--master-pipeline-diagrams)
   - [2.1 3-Slot Lock-Free `MTLSharedEvent` Timeline & Dual-Queue AsyncCompute Overlap](#21-3-slot-lock-free-mtlsharedevent-timeline--dual-queue-asynccompute-overlap)
   - [2.2 `FramePacer` 4-Mode State Machine & `ProMotionAdaptive` Control Loop](#22-framepacer-4-mode-state-machine--promotionadaptive-control-loop)
   - [2.3 11-Stage / 16-Pass `EngineFrameRenderer` RenderGraph DAG & Transient `MTLHeap` Aliasing](#23-11-stage--16-pass-engineframerenderer-rendergraph-dag--transient-mtlheap-aliasing)
3. [CPU / GPU Shared ABI & Memory Footprint Tables](#3-cpu--gpu-shared-abi--memory-footprint-tables)
   - [3.1 `FrameSyncRing.h` Shared C++20 / MSL ABI & ODR Hygiene](#31-framesyncringh-shared-c20--msl-abi--odr-hygiene)
   - [3.2 `EngineFrameUniforms` (64 B) & `EngineFrameGpuSummary` (32 B)](#32-engineframeuniforms-64-b--engineframegpusummary-32-b)
   - [3.3 Reserved Metal Binding Slot Hygiene](#33-reserved-metal-binding-slot-hygiene)
   - [3.4 1080p Transient `MTLHeap` Footprint Breakdown & Live M5 Max Telemetry](#34-1080p-transient-mtlheap-footprint-breakdown--live-m5-max-telemetry)
4. [Safety Invariants & Synchronization Contracts](#4-safety-invariants--synchronization-contracts)
5. [Complete C++20 / Objective-C++ Cookbooks](#5-complete-c20--objective-c-cookbooks)
6. [Complete Mirrored Config Reference Tables](#6-complete-mirrored-config-reference-tables)

---

## 1. Architecture & Composable Design

OrraMetal deliberately splits frame execution into three orthogonal, zero-allocation layers instead of coupling display pacing, GPU memory lifetimes, and shader passes into a monolith:

| Layer | Header(s) | Ownership & Responsibility | Steady-State Allocs | Opt-In Footprint (`OrraEngine`) |
| --- | --- | --- | --- | --- |
| **1. `FrameSyncRing`** | `FrameSyncRing.{h,hpp}` | 64-bit monotonic `MTLSharedEvent` GPU timelines (`sharedEvent_`, `computeEvent_`, `graphicsReadyEvent_`), `1..8`-slot UMA `MTLResourceStorageModeShared` lock-free CAS upload/readback rings, bounded overflow buffer retirement, dual Graphics + AsyncCompute queues | `0` C++ heap allocs | Owned by `EngineFrameRenderer` or standalone |
| **2. `FramePacer`** | `FramePacer.hpp` | Pure C++20 (no ObjC/Metal required) 4-mode frame timing (`FixedLock`, `Unlocked`, `ProMotionAdaptive`, `DeterministicCapture`), hybrid `sleep_until` + `yield`/`pause` spin tail, VSync phase grid lock, rolling `p50/p95/p99/jitter` ring telemetry | `0` C++ heap allocs | `0 B` (`nullptr`) until `OrraEngine::enableFramePacer()` |
| **3. `EngineFrameRenderer`** | `EngineFrameRenderer.{hpp,metal}` | Master composable RenderGraph pipeline combining `RenderGraph`, `FrameSyncRing`, `FramePacer`, and `ShaderPipelineStreamer` (AOT `Engine.metallib` + `MTLBinaryArchive`), 11 config-toggled visual stages (16 `EngineRenderStage` slots), `setStageCallback()` overrides, `addCustomPass()` injection, and `planEngineFrame()` offline C++20 planner | `0` C++ heap allocs | `0 B` (`nullptr`) until `OrraEngine::enableFrameRenderer(...)` |

### Mapping the 11 Config-Toggled Stages to the 16 `EngineRenderStage` Slots

`EngineFrameRendererConfig` exposes 11 stage toggle booleans (bitmask `EngineStageFlagBits` bits `0..10`), while `EngineRenderStage` enumerates all 16 concrete pipeline execution slots (`1` async compute pre-pass + `15` graphics `RenderGraph` passes):

| `EngineRenderStage` Enum | Queue | Config Toggle (`EngineFrameRendererConfig`) | Built-In Kernel (`EngineFrameRenderer.metal`) | Default Enabled |
| --- | --- | --- | --- | --- |
| `AsyncComputePrepass` (`0`) | Async Compute | `enable_async_compute_prepass` (bit 2) | `orraAsyncComputePrepass` | `true` |
| `ViewDependentStreaming` (`1`) | Graphics (RG) | `enable_view_dependent_streaming` (bit 0) | `orraViewStreamingPass` | `true` |
| `GpuVisibility` (`2`) | Graphics (RG) | `enable_gpu_visibility` (bit 1) | `orraGpuVisibilityPass` | `true` |
| `DepthAndGBuffer` (`3`) | Graphics (RG) | *(always live core pass)* | `orraDepthGBufferPass` | Always |
| `Shadows` (`4`) | Graphics (RG) | `enable_shadows` (bit 3) | `orraShadowsPass` | `true` |
| `DirectLighting` (`5`) | Graphics (RG) | *(always live core pass)* | `orraDirectLightingPass` (2×2 depth-bilateral half-res shadow upsample) | Always |
| `GiRadiance` (`6`) | Graphics (RG) | `enable_gi_and_reflections` (bit 4) | `orraGiRadiancePass` | `true` |
| `Reflections` (`7`) | Graphics (RG) | `enable_gi_and_reflections` (bit 4) | `orraReflectionsPass` | `true` |
| `AtmosphereAndClouds` (`8`) | Graphics (RG) | `enable_atmosphere_and_clouds` (bit 5) | `orraAtmospherePass` | `true` |
| `CoupledOitVfx` (`9`) | Graphics (RG) | `enable_coupled_oit_vfx` (bit 6) | `orraCoupledOitVfxPass` | `true` |
| `HdrCompose` (`10`) | Graphics (RG) | *(always live core pass)* | `orraHdrComposePass` | Always |
| `CinemaOptics` (`11`) | Graphics (RG) | `enable_cinema_optics` (bit 7) | `orraCinemaOpticsPass` | `true` |
| `TaaAndUpscale` (`12`) | Graphics (RG) | `enable_taa_and_upscale` (bit 8) | `orraTaaUpscalePass` | `true` |
| `HdrGradingAndScopes` (`13`) | Graphics (RG) | `enable_hdr_grading_and_scopes` (bit 9) | `orraHdrGradingPass` | `true` |
| `UiOverlay` (`14`) | Graphics (RG) | `enable_ui_overlay` (bit 10) | `orraUiOverlayPass` | `true` |
| `Present` (`15`) | Graphics (RG) | *(always live export pass)* | `orraPresentPass` | Always |

When any optional toggle is set to `false`, downstream passes stop declaring `b.read(...)` on its transient outputs, so `RenderGraph`'s reverse-reachability dead-pass culler automatically eliminates the stage (`0` GPU dispatches, `0` callback invocations, and `0 B` transient `MTLHeap` allocation).

---

## 2. Synchronization, Pacing & Master Pipeline Diagrams

### 2.1 3-Slot Lock-Free `MTLSharedEvent` Timeline & Dual-Queue AsyncCompute Overlap

```mermaid
sequenceDiagram
    participant Main as "Main CPU Thread"
    participant Workers as "18C AllCoreTeam Workers"
    participant Ring as "FrameSyncRing (3 Slots)"
    participant AsyncQ as "AsyncCompute Queue"
    participant GfxQ as "Graphics Queue"
    participant Events as "MTLSharedEvents (shared / compute / gfxReady)"

    Main->>Ring: beginFrame() -> ticket N, slot = (N - 1) % 3
    alt "slot.lastSubmittedTicket > 0 AND sharedEvent.signaledValue < slot.lastSubmittedTicket"
        Ring->>Events: [sharedEvent_ waitUntilSignaledValue:ticket timeoutMS:waitTimeoutMs]
        Note over Ring,Events: Zero CPU spin, zero block/heap alloc on macOS 12+
    end
    Ring->>Ring: reclaimSlotOverflows(slot) + reset upload/readback bump offsets to 0

    par "18-Core Lock-Free UMA Writes"
        Workers->>Ring: allocateUpload(bytes) [CAS bump -> slot.uploadBuffer]
        Main->>Ring: allocateReadback(bytes) [CAS bump -> slot.readbackBuffer]
    end

    Note over Main,AsyncQ: AsyncComputePrepass (Internal per-slot buffer overlaps immediately!)
    opt "External shared async buffer AND prevGraphicsReadyTicket > 0"
        Main->>AsyncQ: waitGraphicsOnCompute(computeCmd, prevGraphicsReadyTicket)
    end
    Main->>AsyncQ: Encode AsyncComputePrepass + signalComputeReady(computeCmd -> computeTicket)
    Main->>AsyncQ: [computeCmd commit]

    Main->>GfxQ: encodeWaitForEvent(sharedEvent_, prevSubmittedTicket) [Protects untracked MTLHeap]
    Main->>GfxQ: RenderGraph::execute(graphicsCmd) [Stages 1..14 overlap AsyncComputePrepass!]
    Note over GfxQ,Events: Wait for computeEvent_ lazily right before Present (or earlier via ctx.waitForAsyncCompute())
    Main->>GfxQ: waitComputeOnGraphics(graphicsCmd, computeTicket) -> Encode Present
    Main->>GfxQ: signalGraphicsReady(graphicsCmd) + endFrame(graphicsCmd -> signal sharedEvent_ = N)
    Main->>GfxQ: [graphicsCmd commit] -> update prevSubmittedTicket_ = N

    Note over Main,Ring: Zero-Stall Readback Query on Later Frame
    Main->>Ring: tryReadCompletedReadbackForTicket(N - 2)
    Ring-->>Main: CompletedReadback (cpuPtr, submittedReadbackBytes) if completedTicket() >= N - 2
```

### 2.2 `FramePacer` 4-Mode State Machine & `ProMotionAdaptive` Control Loop

```mermaid
stateDiagram-v2
    [*] --> Configured: "configure(FramePacerConfig) [strict isValid() boundary check]"
    Configured --> FixedLock: "mode == FixedLock"
    Configured --> Unlocked: "mode == Unlocked"
    Configured --> ProMotionAdaptive: "mode == ProMotionAdaptive"
    Configured --> DeterministicCapture: "mode == DeterministicCapture"

    state FixedLock {
        [*] --> FL_Advance: "advance()/advanceAt(nowNs) [clamp dt <= maxDtSec]"
        FL_Advance --> FL_Pace: "paceToNextFrame(): sleep_until(deadline - spinTailUs) + yield/pause spin"
        FL_Pace --> FL_Advance: "Phase-locked deadline += periodNs (or wakeNs + periodNs)"
    }

    state Unlocked {
        [*] --> UL_Advance: "advance()/advanceAt(nowNs) [targetFrameMs = 0, clamp dt <= maxDtSec]"
        UL_Advance --> UL_NoWait: "paceToNextFrame() returns 0 ns immediately"
        UL_NoWait --> UL_Advance
    }

    state ProMotionAdaptive {
        [*] --> PM_Advance: "advance(): activeSample = max(nonSleepWorkMs, optionalGpuMs)"
        PM_Advance --> PM_Eval: "updateAdaptiveTarget(activeSample, lastFrameStartNs_)"
        PM_Eval --> PM_Pace: "paceToNextFrame() at adaptiveTargetFps_ [minFps..maxFps]"
        PM_Pace --> PM_Advance: "Record non-sleep work from min(lastFrameStartNs_, lastPaceExitNs_)"
    }

    state DeterministicCapture {
        [*] --> DC_Step: "advance(): exact unclamped dt = 1.0 / captureFps (0 drift)"
        DC_Step --> DC_Drain: "requiresDeterministicDrain() == true -> syncRing.drainAll()"
        DC_Drain --> DC_NoSleep: "paceToNextFrame() returns 0 ns"
        DC_NoSleep --> DC_Step
    }
```

```mermaid
flowchart LR
    START["Active Frame Load Sample\nworkMs = max(nonSleepCpuAndGpuWaitMs, lastGpuWorkMs)"] --> OVER{"workMs > budgetMs + 0.001 ms?"}
    OVER -- "Yes (Over Budget)" --> DOWN["Reset adaptiveHeadroomStreak = 0\nsustainable = 1000 / workMs\nadaptiveFps = clamp(0.5 * (adaptiveFps + sustainable), minFps, maxFps)"]
    OVER -- "No" --> HEAD{"workMs < budgetMs * 0.80\nAND adaptiveFps < nominalTarget?"}
    HEAD -- "Yes (20% Headroom)" --> STREAK["++adaptiveHeadroomStreak\nrecoverFrames = max(4, frameHistoryWindow / 16)"]
    STREAK --> READY{"streak >= recoverFrames?"}
    READY -- "Yes" --> UP["streak = 0; step 50% toward nominalTarget\nSnap to nominalTarget if gap <= 0.25 Hz"]
    READY -- "No" --> HOLD["Hold adaptiveTargetFps_"]
    HEAD -- "No" --> RESET["Reset adaptiveHeadroomStreak = 0\nHold adaptiveTargetFps_"]

    DOWN --> REANCHOR["If adaptiveTargetFps_ changed:\nreanchorPhaseGrid(lastFrameStartNs_)"]
    UP --> REANCHOR
```

### 2.3 11-Stage / 16-Pass `EngineFrameRenderer` RenderGraph DAG & Transient `MTLHeap` Aliasing

```mermaid
flowchart TD
    subgraph AsyncQ["AsyncCompute Queue (3-Slot Ring internalAsyncBuffers_[0..2])"]
        S0["0. AsyncComputePrepass\n(orraAsyncComputePrepass -> 4096 uint32 words)"]
    end

    subgraph GfxRG["Graphics Queue — RenderGraph (Single Untracked MTLHeapTypePlacement)"]
        S1["1. ViewDependentStreaming\n(residency table 256 words)"] --> S2["2. GpuVisibility\nW: Motion [Q-Res RG16F, 0.50 MiB]"]
        S2 --> S3["3. DepthAndGBuffer\nR: Motion\nW: Depth [R16F], GBufferA [RGBA8], GBufferB [R16F]"]

        S3 --> S4["4. Shadows\nR: Depth -> W: ShadowMask [H-Res R16F]"]
        S3 --> S6["6. GiRadiance\nR: Depth, GBufferA, GBufferB\nW: GiRadiance [Q-Res RG11B10F]"]
        S3 --> S7["7. Reflections\nR: Depth, GBufferA, GBufferB\nW: Reflections [Q-Res RG11B10F]"]

        S4 --> S5["5. DirectLighting\nR: GBufferA, GBufferB, ShadowMask\nW: DirectLight [Full RG11B10F]"]

        S5 --> S8["8. AtmosphereAndClouds\nR: DirectLight -> W: Atmosphere [Q-Res]"]
        S5 --> S9["9. CoupledOitVfx\nR: DirectLight -> W: OitVfx [Q-Res]"]

        S5 & S6 & S7 & S8 & S9 --> S10["10. HdrCompose [All-Readers WAR Fences!]\nAliases Depth + GBufferA + ShadowMask bytes!\nW: HdrScene [Full RGBA16F / RG11B10F]"]
        S10 --> S11["11. CinemaOptics\nR: HdrScene -> W: OpticsHdr [Aliases DirectLight]"]
        S11 --> S12["12. TaaAndUpscale\nR: OpticsHdr, Motion -> W: TaaOutput [Aliases HdrScene low 7.91 MiB]"]
        S12 --> S13["13. HdrGradingAndScopes\nR: TaaOutput -> W: LdrPresent [Aliases HdrScene high 7.91 MiB]"]
        S13 -->|"dependsOn (Lazy Schedule!)"| S14["14. UiOverlay\nW: UiColor [Aliases TaaOutput / GBufferA -> Saves 7.91 MiB!]"]
        S13 & S14 --> S15["15. Present\nLazy waitComputeOnGraphics -> Composite + FNV-1a Summary Readback\nW: OutputTexture (Imported Export)"]
    end

    S0 -. "MTLSharedEvent (computeEvent_)\nWaited lazily right before Present\n(or earlier via ctx.waitForAsyncCompute())" .-> S15
```

---

## 3. CPU / GPU Shared ABI & Memory Footprint Tables

### 3.1 `FrameSyncRing.h` Shared C++20 / MSL ABI & ODR Hygiene

`Engine/Render/FrameSyncRing.h` is safely `#include`-able from pure C++20 (`.cpp`), Objective-C++ (`.mm`), and Metal Shading Language (`.metal`):
- Under `__METAL_VERSION__`, `ORRA_FS_CONST` expands to `static constant constexpr` and `ORRA_FS_INIT(x)` expands to empty (avoiding non-address-space constant errors in MSL).
- Under host C++20, `ORRA_FS_CONST` expands to `inline constexpr` and `ORRA_FS_INIT(x)` expands to `= x`.
- **Strict C++ ODR Separation:** Host-only `FrameSyncAllocation` (which stores an ARC `id<MTLBuffer> buffer`) is guarded strictly by `#if !defined(__METAL_VERSION__) && defined(__OBJC__)` so `.cpp` and `.mm` translation units never see divergent struct definitions. Only `FrameSyncSliceDesc` and `FrameSyncStats` cross the CPU↔GPU ABI boundary.

**Hardware-Derived Constants (`FrameSyncRing.h:29-39`):**
- `kFrameSyncUploadAlignment = 256u` (Metal macOS constant buffer offset alignment)
- `kFrameSyncCacheLineBytes = 128u` (Apple Silicon L1/L2 cache line alignment for per-slot atomics)
- `kFrameSyncMaxSlots = 8u`, `kFrameSyncMaxOverflowBuffers = 64u`, `kFrameSyncInvalidSlot = 0xffffffffu`
- `FrameSyncAllocationFlags`: `kFrameSyncFlagNone = 0`, `kFrameSyncFlagOverflow = 1 << 0`, `kFrameSyncFlagReadback = 1 << 1`

#### `FrameSyncSliceDesc` (`32 B`, `static_assert(sizeof == 32)`)

| Byte Offset | Size | Field | Type | Semantics |
| --- | --- | --- | --- | --- |
| `0x00` (0) | 4 B | `offsetBytes` | `uint32_t` | Byte offset within slot's upload or readback `MTLBuffer` |
| `0x04` (4) | 4 B | `sizeBytes` | `uint32_t` | Requested payload length in bytes |
| `0x08` (8) | 4 B | `slotIndex` | `uint32_t` | Ring slot `[0..maxFramesInFlight-1]` (`kFrameSyncInvalidSlot` if invalid) |
| `0x0C` (12) | 4 B | `flags` | `uint32_t` | Bitmask of `FrameSyncAllocationFlags` |
| `0x10` (16) | 8 B | `frameTicket` | `uint64_t` | Monotonic 64-bit frame ticket owning this slice |
| `0x18` (24) | 8 B | `userTag` | `uint64_t` | Caller-supplied subsystem/pass tag |

#### `FrameSyncStats` (`184 B`, `static_assert(sizeof == 184)`)

| Byte Offset | Size | Field(s) | Type | Semantics |
| --- | --- | --- | --- | --- |
| `0x00..0x27` (0..39) | 40 B | `currentFrameTicket`, `lastSubmittedTicket`, `completedFrameTicket`, `currentComputeTicket`, `currentGraphicsReadyTicket` | `5 × uint64_t` | Live monotonic timeline values across graphics, compute, and graphics-ready events |
| `0x28..0x57` (40..87) | 48 B | `totalFramesBegun`, `totalFramesEnded`, `totalGpuWaits`, `totalWaitTimeouts`, `totalWaitTimeNs`, `maxWaitTimeNs` | `6 × uint64_t` | Frame lifecycle and kernel event-wait stall counters |
| `0x58..0x87` (88..135) | 48 B | `totalUploadAllocations`, `totalUploadBytes`, `peakFrameUploadBytes`, `overflowCount`, `overflowRetiredCount`, `overflowRejectedCount` | `6 × uint64_t` | Upload arena throughput and bounded overflow lifecycle |
| `0x88..0xA7` (136..167) | 32 B | `totalReadbackAllocations`, `totalReadbackBytes`, `readbackHits`, `readbackPendingMisses` | `4 × uint64_t` | Async readback ring allocations and non-blocking hit/miss counters |
| `0xA8..0xB7` (168..183) | 16 B | `activeSlotIndex`, `maxFramesInFlight`, `inFlightCount`, `activeOverflowBuffers` | `4 × uint32_t` | Active ring slot, configured flight depth, in-flight delta, and live overflow buffers |

### 3.2 `EngineFrameUniforms` (64 B) & `EngineFrameGpuSummary` (32 B)

#### `EngineFrameUniforms` (`64 B`, uploaded per frame to `FrameSyncRing` upload arena, bound at `[[buffer(0)]]`)

| Byte Offset | Size | Fields | Type | Semantics |
| --- | --- | --- | --- | --- |
| `0x00..0x17` (0..23) | 24 B | `width`, `height`, `frameIndex`, `frameSeed`, `stageFlags`, `asyncWords` | `6 × uint32_t` | Render dimensions, pacer frame index, seed, `EngineStageFlagBits` mask, active async word count |
| `0x18..0x23` (24..35) | 12 B | `dtSec`, `elapsedSec`, `exposure` | `3 × float` | Clamped/capture timestep, elapsed seconds, camera exposure |
| `0x24..0x3B` (36..59) | 24 B | `cameraPos{X,Y,Z}`, `sunDir{X,Y,Z}` | `6 × float` | Camera position (metres) and sun direction vector |
| `0x3C..0x3F` (60..63) | 4 B | `uiAlpha` | `float` | HUD alpha blend weight `[0, 1]` |

#### `EngineFrameGpuSummary` (`32 B`, written by `orraPresentPass` into `FrameSyncRing` readback ring at `[[buffer(2)]]`)

| Byte Offset | Size | Fields | Type | Semantics |
| --- | --- | --- | --- | --- |
| `0x00..0x0F` (0..15) | 16 B | `magic`, `frameIndex`, `asyncChecksum`, `pixelDigest` | `4 × uint32_t` | `magic = 0x055A1080u` (`kEngineFrameSummaryMagic`), FNV-1a async buffer checksum, 16-sample quantized RGB pixel digest |
| `0x10..0x1F` (16..31) | 16 B | `centerR`, `centerG`, `centerB`, `centerA` | `4 × float` | Center-pixel composited RGBA output for fast oracle/readback inspection |

### 3.3 Reserved Metal Binding Slot Hygiene

All 16 built-in kernels in `EngineFrameRenderer.metal` execute inside isolated `MTLComputeCommandEncoder` instances using strictly compact local bindings (`buffer(0..2)` and `texture(0..5)`). Collaborator-reserved scene render slots remain **100% untouched**:
- Fragment buffers `buffer(15)` and `buffer(24)` — **untouched**.
- Vertex buffers `buffer(17)` and `buffer(18)` (`V17/18`) — **untouched**.
- Fragment/compute textures `texture(48)`..`texture(51)` — **untouched**.

### 3.4 1080p Transient `MTLHeap` Footprint Breakdown & Live M5 Max Telemetry

The table below lists every transient texture declared by `detail::declareStandardTargets()` (`EngineFrameRenderer.hpp:418-451`) at the default `1920×1080` (`hdr_format_fp16 = true`) configuration alongside its exact offline `planEngineFrame()` 4 KiB-aligned lifetime and greedy interval placement offset (`RenderGraph.hpp:1211-1276`):

| Transient Target | Dimensions | Format (`B/px`) | 4K-Aligned Size | Lifetime `[first..last]` | Offline Aliased Range (MiB) | Aliasing Note |
| --- | --- | --- | ---: | :---: | :---: | --- |
| `Depth` | `1920×1080` | `R16Float` (`2`) / opt-in `R32Float` (`4`) | `3.96 MiB` (`7.91 MiB` FP32) | `[2..6]` | `7.91..11.87` | Read concurrently by Shadows, DirectLighting (bilateral upsample), GiRadiance, Reflections; toggle via `setHighPrecisionDepthFp32(bool)` |
| `GBufferA` | `1920×1080` | `RGBA8Unorm` (`4`) | `7.91 MiB` | `[2..6]` | `0.00..7.91` | Aliased by `HdrScene` starting at pass 9 (WAR fenced) |
| `GBufferB` | `1920×1080` | `R16Float` (`2`) | `3.96 MiB` | `[2..6]` | `23.73..27.69` | Aliased by `Atmosphere` + `OitVfx` at passes 7–8 |
| `Motion` | `480×270` | `RG16Float` (`4`) | `0.50 MiB` | `[1..11]` | `27.69..28.18` | Quarter-res motion vector field (`GpuVisibility` -> `TaaAndUpscale`) |
| `ShadowMask` | `960×540` | `R16Float` (`2`) | `0.99 MiB` | `[3..4]` | `11.87..12.86` | Half-res shadow mask (`Shadows` -> `DirectLighting`) |
| `DirectLight` | `1920×1080` | `RG11B10Float` (`4`) | `7.91 MiB` | `[4..9]` | `15.82..23.73` | Aliased by `OpticsHdr` starting at pass 10 |
| `GiRadiance` | `480×270` | `RG11B10Float` (`4`) | `0.50 MiB` | `[5..9]` | `28.18..28.68` | Quarter-res GI radiance (`GiRadiance` -> `HdrCompose`) |
| `Reflections` | `480×270` | `RG11B10Float` (`4`) | `0.50 MiB` | `[6..9]` | `28.68..29.18` | Quarter-res reflections (`Reflections` -> `HdrCompose`) |
| `Atmosphere` | `480×270` | `RG11B10Float` (`4`) | `0.50 MiB` | `[7..9]` | `23.73..24.23` | Quarter-res sky/clouds (`AtmosphereAndClouds` -> `HdrCompose`) |
| `OitVfx` | `480×270` | `RG11B10Float` (`4`) | `0.50 MiB` | `[8..9]` | `24.23..24.72` | Quarter-res coupled OIT VFX (`CoupledOitVfx` -> `HdrCompose`) |
| `HdrScene` | `1920×1080` | `RGBA16Float` (`8`) | `15.82 MiB` | `[9..10]` | `0.00..15.82` | Reuses `GBufferA` + `Depth` + `ShadowMask` bytes after all-readers WAR fences |
| `OpticsHdr` | `1920×1080` | `RG11B10Float` (`4`) | `7.91 MiB` | `[10..11]` | `15.82..23.73` | Reuses `DirectLight` bytes |
| `TaaOutput` | `1920×1080` | `RG11B10Float` (`4`) | `7.91 MiB` | `[11..12]` | `0.00..7.91` | Reuses lower half of `HdrScene` |
| `LdrPresent` | `1920×1080` | `RGBA8Unorm` (`4`) | `7.91 MiB` | `[12..14]` | `7.91..15.82` | Reuses upper half of `HdrScene` |
| `UiColor` | `1920×1080` | `RGBA8Unorm` (`4`) | `7.91 MiB` | `[13..14]` | `0.00..7.91` | **Lazy `dependsOn(presentSrcPass)` saves `7.91 MiB`** by reusing `TaaOutput`/`GBufferA` instead of pinning across passes `0..14` |
| **Offline Total** | `15` live targets | — | **`74.67 MiB`** unaliased | `0..14` | **`29.19 MiB`** (64K-aligned) | **`2.56×` offline compression (`60.9%` saved)**; live Metal GPU driver tile-aligned heap telemetry reported below |

<!-- LIVE_M5_MAX_RENDERER_BENCHMARK_TABLE -->
### 3.3 Live Apple M5 Max Measured `EngineFrameRenderer` Scorecard (1920×1080, 11-Stage Pipeline)

*Measured live on Apple M5 Max (`18C CPU / 40C GPU / 128 GiB UMA`, `EngineFrameRendererTest.mm`, 11/11 suites PASS, shared `RenderTier2Test` 6/6 suites PASS):*

| Metric | Live Measured Apple M5 Max | Comparison / Gate |
| --- | --- | --- |
| Full 11-Stage Unaliased Transient Footprint | `77.16 MiB` | `15` live built-in + `1` custom pass (`0` culled) |
| **Live Aliased Placement `MTLHeap` (Best-Fit Multi-Strategy)** | **`27.50 MiB`** (`2.81×` aliasing savings) | **`13.82×` leaner than UE 5.9 (`380 MiB` 1080p baseline)** |
| Dead-Pass Culled Footprint (Minimal Mode: `15 -> 9` live passes) | **`26.00 MiB`** (`disabledTargets = 0 B`, `0` invocations) | `6` stages culled cleanly |
| CPU Graph Compile + Metal Encode Latency (`p50`) | **`91.54 µs`** (`compile = 42.88 µs`, `encode = 44.96 µs`) | `< 5000 µs` safety ceiling (`54.6×` headroom) |
| Steady-State C++ Heap Allocations (15 live 1080p frames) | **`0`** | Strict zero-alloc hot path verified |
| Dual-Queue AsyncCompute ↔ Graphics `MTLSharedEvent` | `6` pipelined frames × `4096` words bit-exact | `0 waitUntilCompleted` stalls |
| `DeterministicCapture` Replay (`10` frames @ `60 fps`) | Exact `dt = 1/60 s`, `0` drift | Bit-exact digest `0x6958b6a9ee5d6a25` |

---

## 4. Safety Invariants & Synchronization Contracts

### 4.1 CAS-Only Lock-Free Bump Allocation & Bounded Overflow (`FrameSyncRing`)
- **Zero Cursor Poisoning:** Both `allocateUpload()` and `allocateReadback()` validate capacity and alignment inside a lock-free `compare_exchange_weak` loop **before** committing `nextOff`. Oversized or failing requests never advance `uploadBumpOffset` or `readbackBumpOffset` and never inflate `submittedReadbackBytes`.
- **Bounded Overflow Retirement:** Upload requests that do not fit remaining primary arena space spill into `MTLResourceStorageModeShared` overflow buffers capped by `max_overflow_buffers_per_frame` (hard ceiling `kFrameSyncMaxOverflowBuffers = 64`), retired automatically in `reclaimSlotOverflows()` when that slot's `MTLSharedEvent` ticket completes in `beginFrame()`, `drainAll()`, or `shutdown()`.
- **Cache-Line Isolation:** Each `FrameSlot` and every atomic counter is `alignas(128)` (`kFrameSyncCacheLineBytes`), eliminating false sharing across 18 concurrent Apple Silicon CPU workers calling `allocateUpload()`.

### 4.2 Pre-Commit Rollback (`abortFrame`) & Deferred Ticket Commit
- If any pre-commit step in `EngineFrameRenderer::renderFrame()` fails (invalid output texture, out-of-bounds `externalAsyncBuffer`, `RenderGraph::compile()` error, `nil` graphics/compute command buffer, or upload/readback exhaustion), `EngineFrameRenderer` calls `syncRing_.abortFrame()` (reclaiming active-slot overflows, resetting cursors, and rolling back `frameTicket_` without advancing `lastSubmittedTicket_`) and never wedges the sync ring or advances `FramePacer` erroneously.
- If `computeCmd` was already committed before a downstream graphics failure, `EngineFrameRenderer` drains `[computeCmd waitUntilCompleted]` before calling `syncRing_.abortFrame()`.
- `prevSubmittedTicket_` and `prevGraphicsReadyTicket_` update **strictly after** `syncRing_.endFrame(graphicsCmd)` succeeds and `[graphicsCmd commit]` is issued.

### 4.3 Unconditional Cross-Frame Untracked `MTLHeap` Ordering & `setConfig()` Drain
- Because `RenderGraph` reuses a single `MTLHazardTrackingModeUntracked` placement `MTLHeap` and `MTLFence` pool across pipelined frames, `EngineFrameRenderer::renderFrame()` encodes `[graphicsCmd encodeWaitForEvent:syncRing_.sharedEvent() value:prevSubmittedTicket_]` **unconditionally** whenever `prevSubmittedTicket_ > 0` — even when `enable_async_compute_prepass == false`.
- Calling `EngineFrameRenderer::setConfig()` when any structural parameter changes (`renderWidth`, `renderHeight`, `enableTransientHeapAliasing`, `hdrFormatFp16`, or `enableAsyncComputePrepass`) automatically invokes `syncRing_.drainAll()` before reconfiguring `RenderGraph`, preventing mid-flight heap reallocation races. Lowering `maxCustomPasses` below `customPasses_.size()` is rejected with `EngineFrameRendererError::CustomPassLimitExceeded` without mutating live config.

### 4.4 CPU-Only Callback Fallback Fences, Blit Sync & Early Async Barrier
- **Watchdog-Hang Prevention (`PassResources::wasSignaled()`):** In `RenderGraph::execute(cmd)`, after invoking each pass callback, if `view.hasSignalFence() && !view.wasSignaled() && cmd != nil`, `RenderGraph` automatically opens a lightweight compute encoder and executes `view.beginSync(fb); view.endSync(fb); [fb endEncoding];`. Thus CPU-only custom passes or stage callbacks (e.g. telemetry hooks that read transient descriptors without opening a Metal encoder) never leave downstream `waitForFence` passes hanging until GPU watchdog timeout.
- **Full Encoder Sync Coverage (`RenderGraphExecutionContext` & `PassResources`):** `beginSync()` and `endSync()` provide overloads for `id<MTLComputeCommandEncoder>`, `id<MTLRenderCommandEncoder>` (with `waitStages` / `afterStages`), and `id<MTLBlitCommandEncoder>`.
- **All-Readers WAR Aliasing Fences:** `RenderGraph::compile()` fences **every live writer and every live concurrent fan-out reader** of an earlier aliased texture before the later texture's `firstPass` (e.g., `HdrCompose` waits on fences from `DirectLighting`, `GiRadiance`, and `Reflections` before overwriting `Depth`/`GBufferA` bytes).
- **Idempotent Early Async Compute Barrier (`ctx.waitForAsyncCompute()`):** By default, `EngineFrameRenderer` waits on `computeEvent_` right before `Present` so `AsyncComputePrepass` overlaps all earlier graphics stages. Any custom pass or stage override that reads `ctx.asyncComputeBuffer` earlier simply calls `ctx.waitForAsyncCompute()` — it encodes `waitComputeOnGraphics` once and zeroes `*pendingAsyncComputeTicket` so `Present` skips redundant waits.

### 4.5 Standalone AOT `Engine.metallib` Verification & Non-Clobbering External Binary Archives
- `compileBuiltinPipelines()` first tries `cfg_.aotMetallibPath` (`Saved/OrraMetal/Engine.metallib`) and verifies that **all 16 built-in kernel function names** exist in the archive before registering `"OrraEngineFrameAot"`. If any kernel is missing or the file is absent, it cleanly falls back to compiling `EngineFrameRenderer.metal` from disk (or the embedded `kEngineFrameBuiltinMsl` string).
- When a caller passes an already-initialized `externalShaderStreamer` (`externalShaderStreamer->archive() != nil`) to `EngineFrameRenderer::init()`, `EngineFrameRenderer` sets `ownsArchiveLifecycle = false` and **never clobbers or replaces** the caller's existing `MTLBinaryArchive`.

### 4.6 Exception-Safe Single-Pass Encoder Ownership (`OrraMetal/Engine/Render/MetalEncoding.hpp`)

In Objective-C++ Metal encoding code, throwing a C++ exception while a `MTLComputeCommandEncoder`, `MTLRenderCommandEncoder`, or `MTLBlitCommandEncoder` is open leaves the parent `MTLCommandBuffer` with an active unclosed encoder (triggering Metal validation aborts or command-buffer corruption), whereas committing inside a helper would illegally submit a partially recorded pass. `OrraMetal/Engine/Render/MetalEncoding.hpp` (`namespace engine::render`, guarded by `#if defined(__APPLE__) && defined(__OBJC__)`) solves this with a single minimal RAII primitive:

```objc++
template <class Encoder, class Record>
inline void withEncoder( Encoder encoder, Record&& record );
```

- **Fail-Loudly Availability Guard:** Checks `if (!encoder)` and throws `std::runtime_error("Metal command encoder unavailable")` before touching any pass state.
- **Deterministic Scope Closure Without Submission:** Constructs a stack-local RAII guard (`struct End { id<MTLCommandEncoder> encoder; ~End() noexcept { [encoder endEncoding]; } }`) and invokes `record(encoder)`. `[encoder endEncoding]` runs unconditionally on normal return or C++ stack unwinding, while command-buffer submission stays strictly with the caller so an aborted pass is never committed.
- **Verified Engine Integration:** Used across Metal compute passes in `Engine/Render/VFX/VolumetricBeamsAndFluidDecals.hpp`, `Engine/Physics/Fluids/Frontier/SparseFluidVdb.hpp`, `Engine/Physics/Fluids/Frontier/ApicFlipLiquid.hpp`, `Engine/Physics/Fluids/Frontier/SurfaceLiquidField.hpp`, and `Engine/Physics/Frontier/CompressibleBlastField.hpp`.

### 4.7 Bilateral Half-Res Shadow Upsampling & Opt-In FP32 Depth (`setHighPrecisionDepthFp32`)

- **Depth-Aware 2×2 Bilateral Shadow Upsampling (`orraDirectLightingPass`, `EngineFrameRenderer.metal:150–182`):** When `kFlagShadows` is active, `orraDirectLightingPass` reads full-resolution `depthTex` (`texture(4)`) alongside the half-resolution `shadowTex` (`960×540` at 1080p) and evaluates a 2×2 depth-guided bilateral filter weighted by `bw * max(exp(-((centerD - tapD) * 50.0f)^2), 1e-6f)` before lighting accumulation. This eliminates shadow silhouette bleeding across foreground-to-background depth discontinuities without inflating `ShadowMask` to full resolution.
- **Opt-In Full FP32 Depth Precision (`setHighPrecisionDepthFp32` / `highPrecisionDepthFp32`, `EngineFrameRenderer.hpp:2259–2264`):** `EngineFrameRenderer` defaults `depthFormat_` to `graph::TextureFormat::R16Float` (`3.96 MiB` at 1080p) for tight transient-heap parity, and exposes `setHighPrecisionDepthFp32(true)` to promote `Depth` cleanly to `graph::TextureFormat::R32Float` (`7.91 MiB` at 1080p) for long-sightline (`> 20 km`) open-world Reversed-Z scenes, shadow/DoF precision, and external stage callbacks (`SoftCachedShadows`, `HybridReflections`, `CameraOpticsPipeline`, `MetalFxUpscaling`, `SpatiotemporalDenoiser`).

---

## 5. Complete C++20 / Objective-C++ Cookbooks

### 5.1 Standalone `FrameSyncRing`: 18-Core Parallel Upload + Zero-Stall Async Readback

```objc++
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Render/FrameSyncRing.hpp"
#include <array>
#include <cstring>

using namespace engine::render;

void runParallelUploadAndAsyncReadback( id<MTLDevice> device, engine::core::ConfigRegistry& configs ) {
    const FrameSyncRingConfig syncCfg = *engine::core::requireConfigOrThrow(
        FrameSyncRingConfig::loadDefaultConfig( configs ) );

    FrameSyncRing ring;
    auto initRes = ring.init( device, syncCfg );
    if ( !initRes ) { return; }

    std::array<uint64_t, 6> submittedTickets{};
    std::array<uint64_t, 6> readbackOffsets{};

    for ( uint32_t frame = 0u; frame < 6u; ++frame ) {
        @autoreleasepool {
            // 1. Poll oldest completed readback with ZERO stall before slot wraps:
            if ( frame >= syncCfg.maxFramesInFlight ) {
                const uint32_t oldIdx = frame - syncCfg.maxFramesInFlight;
                if ( auto rb = ring.tryReadCompletedReadbackForTicket( submittedTickets[oldIdx] ); rb.valid() ) {
                    const uint32_t* gpuCounters = reinterpret_cast<const uint32_t*>(
                        static_cast<const uint8_t*>( rb.cpuPtr ) + readbackOffsets[oldIdx] );
                    (void)gpuCounters;
                }
            }

            // 2. Begin monotonic frame slot (kernel wait ONLY if target slot still in flight):
            auto ctxRes = ring.beginFrame();
            if ( !ctxRes ) { break; }

            // 3. 18-core lock-free parallel UMA uploads (0 locks, 0 heap allocs):
            constexpr size_t kEntityChunks = 64u;
            std::array<FrameSyncAllocation, kEntityChunks> slices{};
            engine::core::allCoreTeam().parallelForDeterministic( kEntityChunks, [&]( size_t i ) {
                slices[i] = ring.allocateUpload( 256u ); // 256 B aligned per chunk
                if ( slices[i].valid() ) {
                    std::memset( slices[i].cpuPtr, static_cast<int>( ( frame + i ) & 0xFFu ), 256u );
                }
            } );

            // 4. Reserve GPU->CPU readback slice for this frame:
            FrameSyncAllocation rbSlice = ring.allocateReadback( 64u );
            readbackOffsets[frame] = rbSlice.offsetBytes;

            // 5. Encode work, signal timeline, and commit (NEVER call waitUntilCompleted!):
            id<MTLCommandBuffer> cmd = ring.newGraphicsCommandBuffer();
            auto endRes = ring.endFrame( cmd );
            if ( !endRes ) {
                ring.abortFrame();
                break;
            }
            [cmd commit];
            submittedTickets[frame] = endRes.value();
        }
    }
    (void)ring.drainAll(); // Clean shutdown barrier across all 3 timelines
}
```

### 5.2 `FramePacer`: Live 120 Hz `ProMotionAdaptive` & Bit-Exact `DeterministicCapture`

```cpp
#include "Engine/Render/FramePacer.hpp"

using namespace engine::render;

// Example A: Live 120 Hz ProMotionAdaptive loop feeding external GPU command-buffer duration
void runProMotionLoop() {
    FramePacerConfig cfg{};
    cfg.mode = FramePacerMode::ProMotionAdaptive;
    cfg.targetFps = 120.0;
    cfg.minFps = 60.0;
    cfg.maxFps = 120.0;
    cfg.spinTailUs = 150.0;
    cfg.enableVsyncPhaseLock = true;

    FramePacer pacer( cfg );
    for ( int f = 0; f < 240; ++f ) {
        const FrameStep step = pacer.advance(); // Clamps dt <= maxDtSec, updates adaptiveTargetFps_
        // ... simulate using step.dt() and encode GPU work ...
        const double measuredGpuMs = 6.2; // From MTLCommandBuffer GPUEndTime - GPUStartTime
        pacer.recordGpuFrameTimeMs( measuredGpuMs );
        (void)pacer.paceToNextFrame(); // Hybrid sleep_until + 150 us ARM64 yield spin tail
    }
    const FramePacerStats stats = pacer.telemetry(); // 0 heap allocations (p50/p95/p99/jitterMs)
    (void)stats;
}

// Example B: Bit-exact 60 fps offline recording (exact dt = 1/60s, 0 sleep, requiresDeterministicDrain = true)
void runDeterministicCaptureLoop() {
    FramePacerConfig capCfg{};
    capCfg.mode = FramePacerMode::DeterministicCapture;
    capCfg.captureFps = 60.0;

    FramePacer pacer( capCfg );
    for ( uint32_t frame = 0u; frame < 600u; ++frame ) {
        const FrameStep step = pacer.advance();
        // step.dtSec == 1.0 / 60.0 exactly; step.elapsedSec == (frame + 1) / 60.0; step.requiresDeterministicDrain == true
        (void)step;
    }
}
```

### 5.3 `EngineFrameRenderer`: Stage Overrides, Custom Passes, Early Async Wait & `OrraEngine` Composition

```objc++
#include "Engine/API/OrraEngine.hpp"
#include "Engine/Render/EngineFrameRenderer.hpp"

using namespace engine::render;

void runComposableMasterFrame( id<MTLDevice> device, id<MTLTexture> swapchainTex ) {
    engine::core::ConfigRegistry configs;
    const auto rendererCfg = *engine::core::requireConfigOrThrow(
        EngineFrameRendererConfig::loadDefaultConfig( configs ) );
    const auto syncCfg = *engine::core::requireConfigOrThrow(
        FrameSyncRingConfig::loadDefaultConfig( configs ) );
    const auto pacerCfg = *engine::core::requireConfigOrThrow(
        FramePacerConfig::loadDefaultConfig( configs ) );

    EngineFrameRenderer renderer;
    auto initRes = renderer.init( device, rendererCfg, syncCfg, pacerCfg );
    if ( !initRes ) { return; }

    // 1. Override any built-in stage (e.g. GpuVisibility reading AsyncComputePrepass early):
    (void)renderer.setStageCallback( EngineRenderStage::GpuVisibility, []( const EngineFrameContext& ctx ) {
        // Wait for AsyncComputePrepass early (idempotent — Present won't re-wait!):
        if ( !ctx.waitForAsyncCompute() ) { return; }

        id<MTLComputeCommandEncoder> enc = [ctx.exec().commandBuffer computeCommandEncoder];
        ctx.exec().beginSync( enc );
        // ... bind ctx.asyncComputeBuffer, ctx.uniformAlloc, ctx.texture(ctx.hMotion) & dispatch ...
        ctx.exec().endSync( enc );
        [enc endEncoding];
    } );

    // 2. Inject a custom post-grading pass (supports compute, render, and blit sync helpers):
    (void)renderer.addCustomPass(
        "CustomBlitCopy",
        []( graph::PassBuilder& b, const EngineFrameTargets& t ) {
            b.read( t.hLdrPresent );
            b.hasSideEffects( true );
        },
        []( const EngineFrameContext& ctx ) {
            id<MTLBlitCommandEncoder> blit = [ctx.exec().commandBuffer blitCommandEncoder];
            ctx.exec().beginSync( blit );
            // ... blit from ctx.texture(ctx.hLdrPresent) ...
            ctx.exec().endSync( blit );
            [blit endEncoding];
        } );

    // 3. Render one full frame (zero steady-state C++ heap allocations):
    EngineFrameInput input{};
    input.frameSeed = 0x1080BEEFu;
    input.camera.exposure = 1.0f;
    input.camera.uiAlpha = 0.25f;
    input.paceToNextFrame = true;

    if ( auto stats = renderer.renderFrame( swapchainTex, input ); stats ) {
        (void)stats.value().aliasedSavingsRatio;
    }
    (void)renderer.drainAll();
}
```

#### Lazy Composition via `OrraEngine` (`Engine/API/OrraEngine.hpp`)
- **`OrraEngine::enableFramePacer()`** loads `"Render/FramePacer"` from `core_.configs()` and lazily constructs `framePacer_` (`0 B` when unused).
- **`OrraEngine::enableFrameRenderer(device, externalGraphicsQueue, externalShaderStreamer)`** lazily constructs and owns `frameRenderer_` (`0 B` when unused) and shuts it down cleanly on `OrraEngine` rebuild/destruction. *(Live header note: standalone callers can initialize directly via `EngineFrameRenderer::init(device, rendererCfg, syncCfg, pacerCfg, externalGraphicsQueue, externalShaderStreamer)` loaded from `ConfigRegistry`.)*

---

## 6. Complete Mirrored Config Reference Tables

### 6.1 `OrraMetal/Engine/Config/Render/frame_sync_ring_config.json` (`"Render/FrameSyncRing"`)

| JSON Key | C++ Field (`FrameSyncRingConfig`) | Type | Default | Valid Range | Runtime Effect |
| --- | --- | --- | --- | --- | --- |
| `schema_version` | *(checked)* | `uint32_t` | `1` | `1` | Strict schema check |
| `max_frames_in_flight` | `maxFramesInFlight` | `uint32_t` | `3` | `[1, 8]` | Ring slot count (`kFrameSyncMaxSlots = 8`); controls total pre-allocated upload/readback UMA arenas |
| `upload_arena_bytes_per_frame` | `uploadArenaBytesPerFrame` | `uint64_t` | `4194304` (`4 MiB`) | `[65536, 268435456]` | Per-slot `MTLResourceStorageModeShared` linear bump upload buffer size |
| `upload_alignment_bytes` | `uploadAlignmentBytes` | `uint32_t` | `256` | Power of 2 in `[16, 4096]` | Base alignment for upload and readback bump allocations (Metal constant buffer ABI = 256 B) |
| `max_overflow_buffers_per_frame` | `maxOverflowBuffersPerFrame` | `uint32_t` | `8` | `[0, 64]` | Max temporary shared overflow buffers per slot before `allocateUpload()` rejects (`kFrameSyncMaxOverflowBuffers = 64`) |
| `readback_arena_bytes_per_frame` | `readbackArenaBytesPerFrame` | `uint64_t` | `262144` (`256 KiB`) | `[4096, 67108864]` | Per-slot `MTLResourceStorageModeShared` GPU→CPU async readback ring buffer size |
| `wait_timeout_ms` | `waitTimeoutMs` | `uint32_t` | `5000` | `[10, 60000]` | Kernel `MTLSharedEvent` timeout before returning `FrameSyncError::WaitTimedOut` |
| `enable_async_compute_queue` | `enableAsyncComputeQueue` | `bool` | `true` | `bool` | Creates dedicated `asyncComputeQueue_` (`false` routes `effectiveComputeQueue()` onto `graphicsQueue_`) |

### 6.2 `OrraMetal/Engine/Config/Render/frame_pacer_config.json` (`"Render/FramePacer"`)

| JSON Key | C++ Field (`FramePacerConfig`) | Type | Default | Valid Range | Runtime Effect |
| --- | --- | --- | --- | --- | --- |
| `schema_version` | *(checked)* | `uint32_t` | `1` | `1` | Strict schema check |
| `mode` | `mode` (`FramePacerMode`) | `string` | `"FixedLock"` | `"FixedLock"` \| `"Unlocked"` \| `"ProMotionAdaptive"` \| `"DeterministicCapture"` | Selects pacing and timestep policy |
| `target_fps` | `targetFps` | `double` | `60.0` | `[15.0, 240.0]` | Nominal display target rate for `FixedLock` and `ProMotionAdaptive` |
| `min_fps` | `minFps` | `double` | `30.0` | `[15.0, 240.0]`, `<= max_fps` | Lower adaptive ProMotion clamp floor |
| `max_fps` | `maxFps` | `double` | `120.0` | `[15.0, 240.0]`, `>= min_fps` | Upper adaptive ProMotion clamp ceiling |
| `max_dt_sec` | `maxDtSec` | `double` | `0.05` (`50 ms`) | `[0.001, 1.0]` | Upper clamp on `FrameStep::dtSec` for non-capture modes (prevents spiral-of-death after pauses) |
| `spin_tail_us` | `spinTailUs` | `double` | `150.0` | `[0.0, 2000.0]` | Sub-millisecond final spin window using `yield`/`pause` after `sleep_until` |
| `enable_vsync_phase_lock` | `enableVsyncPhaseLock` | `bool` | `true` | `bool` | Locks deadlines to integer multiples of `periodNs` from `phaseOriginNs_` to prevent cumulative drift |
| `capture_fps` | `captureFps` | `double` | `60.0` | `[1.0, 240.0]` | Exact constant `1.0 / capture_fps` timestep emitted in `DeterministicCapture` mode (ignores `max_dt_sec`) |
| `frame_history_window` | `frameHistoryWindow` | `uint32_t` | `120` | `[8, 1024]` | Rolling ring window size for `p50/p95/p99/mean/jitter` telemetry and adaptive recovery streak |

### 6.3 `OrraMetal/Engine/Config/Render/engine_frame_renderer_config.json` (`"Render/EngineFrameRenderer"`)

| JSON Key | C++ Field (`EngineFrameRendererConfig`) | Type | Default | Valid Range | Runtime Effect |
| --- | --- | --- | --- | --- | --- |
| `schema_version` | *(checked)* | `uint32_t` | `1` | `1` | Strict schema check |
| `render_width` | `renderWidth` | `uint32_t` | `1920` | `[64, 7680]` | Primary internal render width (`half = max(1, w/2)`, `quarter = max(1, w/4)`) |
| `render_height` | `renderHeight` | `uint32_t` | `1080` | `[64, 7680]` | Primary internal render height (supports odd dimensions cleanly) |
| `hdr_format_fp16` | `hdrFormatFp16` | `bool` | `true` | `bool` | `true` = `RGBA16Float` (8 B/px) for `HdrScene`; `false` = `RG11B10Float` (4 B/px) |
| `enable_view_dependent_streaming` | `enableViewDependentStreaming` | `bool` | `true` | `bool` | Enables `ViewDependentStreaming` pass (`kStageFlagViewStreaming`) |
| `enable_gpu_visibility` | `enableGpuVisibility` | `bool` | `true` | `bool` | Enables `GpuVisibility` motion-vector pass (`kStageFlagGpuVisibility`) |
| `enable_async_compute_prepass` | `enableAsyncComputePrepass` | `bool` | `true` | `bool` | Enables dual-queue `AsyncComputePrepass` (`kStageFlagAsyncCompute`) |
| `enable_shadows` | `enableShadows` | `bool` | `true` | `bool` | Enables half-res `Shadows` pass (`kStageFlagShadows`) |
| `enable_gi_and_reflections` | `enableGiAndReflections` | `bool` | `true` | `bool` | Enables quarter-res `GiRadiance` + `Reflections` passes (`kStageFlagGiAndReflections`) |
| `enable_atmosphere_and_clouds` | `enableAtmosphereAndClouds` | `bool` | `true` | `bool` | Enables quarter-res `AtmosphereAndClouds` pass (`kStageFlagAtmosphereAndClouds`) |
| `enable_coupled_oit_vfx` | `enableCoupledOitVfx` | `bool` | `true` | `bool` | Enables quarter-res `CoupledOitVfx` pass (`kStageFlagCoupledOitVfx`) |
| `enable_cinema_optics` | `enableCinemaOptics` | `bool` | `true` | `bool` | Enables full-res `CinemaOptics` pass (`kStageFlagCinemaOptics`) |
| `enable_taa_and_upscale` | `enableTaaAndUpscale` | `bool` | `true` | `bool` | Enables full-res `TaaAndUpscale` pass (`kStageFlagTaaAndUpscale`) |
| `enable_hdr_grading_and_scopes` | `enableHdrGradingAndScopes` | `bool` | `true` | `bool` | Enables full-res `HdrGradingAndScopes` pass (`kStageFlagHdrGradingAndScopes`) |
| `enable_ui_overlay` | `enableUiOverlay` | `bool` | `true` | `bool` | Enables lazily scheduled `UiOverlay` pass (`kStageFlagUiOverlay`; saves `7.91 MiB` @ 1080p via aliasing) |
| `enable_transient_heap_aliasing` | `enableTransientHeapAliasing` | `bool` | `true` | `bool` | Enables `RenderGraph` interval placement aliasing onto the single private `MTLHeap` |
| `aot_metallib_path` | `aotMetallibPath` | `string` | `"Saved/OrraMetal/Engine.metallib"` | String (may be empty) | Path to standalone AOT `.metallib`; verified for all 16 kernels before use, falls back to source if incomplete/absent |
| `binary_archive_path` | `binaryArchivePath` | `string` | `"Saved/OrraMetal/EnginePso.metalarchive"` | String (may be empty) | Path to `MTLBinaryArchive` opened when `EngineFrameRenderer` owns archive lifecycle |
| `max_custom_passes` | `maxCustomPasses` | `uint32_t` | `32` | `[0, 128]` | Cap on `addCustomPass()` registrations (`kEngineFrameMaxCustomPasses = 128`) |
