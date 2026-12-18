# Cookbook 5: Apple Silicon M5 Max Performance Roofline, Memory Audit & Optimization Playbook

> **Scope:** The definitive studio performance engineering, memory budgeting, TBDR placement-heap aliasing, 18-core deterministic scaling, cold/warm NVMe & Metal PSO streaming, Perfetto / Xcode Metal Capture triage, and `ORRA_CONFIG_OVERRIDES` performance-tier manual for **OrraMetal** on **Apple Silicon M5 Max** (**18 CPU cores: 6 Super + 12 Performance; 40-core Apple GPU; 128 GiB UMA @ 546 GB/s; 8 TB NVMe SSD**).
>
> **Companion Reference Manuals:** [JobsAllCoreAndMemory.md](../Core/JobsAllCoreAndMemory.md) · [LocklessConcurrencyAndDeadlockPrevention.md](../Core/LocklessConcurrencyAndDeadlockPrevention.md) · [TextureAndAssetStreaming.md](../Streaming/TextureAndAssetStreaming.md) · [ViewDependentStreaming.md](../Streaming/ViewDependentStreaming.md) · [RenderGraphVisibilityAndTaa.md](../Render/RenderGraphVisibilityAndTaa.md) · [RigidSolverJointsAndArticulations.md](../Physics/Rigid/RigidSolverJointsAndArticulations.md) · [ProfilerDebugDrawAndConsole.md](../Telemetry/ProfilerDebugDrawAndConsole.md) · [ConfigAndOverrideManual.md](../Core/ConfigAndOverrideManual.md)

---

## Table of Contents

1. [Apple M5 Max Hardware Roofline & 16.67 ms Parallel Frame Execution Timeline](#1-apple-m5-max-hardware-roofline--1667-ms-parallel-frame-execution-timeline)
2. [Visual Performance & Memory Comparison Charts (OrraMetal vs. UE 5.9 & Jolt)](#2-visual-performance--memory-comparison-charts-orrametal-vs-ue-59--jolt)
3. [Frame Budget Blowout Diagnostic Decision Tree](#3-frame-budget-blowout-diagnostic-decision-tree)
4. [Complete 19-Subsystem Memory & Latency Scorecard vs. Unreal Engine 5.9](#4-complete-19-subsystem-memory--latency-scorecard-vs-unreal-engine-59)
5. [Eight Architectural Rules for Achieving `>= 10×` Less Memory Than UE 5.9](#5-eight-architectural-rules-for-achieving--10-less-memory-than-ue-59)
6. [TBDR `RenderGraph` Placement-Heap Aliasing & Zero-DRAM Memoryless Targets](#6-tbdr-rendergraph-placement-heap-aliasing--zero-dram-memoryless-targets)
7. [18-Core `1T == 18T` Bitwise Determinism & Lock-Free Scaling Playbook](#7-18-core-1t--18t-bitwise-determinism--lock-free-scaling-playbook)
8. [Cold vs. Warm NVMe Streaming, GPU Clock Warmup & Metal 3/4 PSO Ceilings](#8-cold-vs-warm-nvme-streaming-gpu-clock-warmup--metal-34-pso-ceilings)
9. [Perfetto Chrome Trace (`Profiler.hpp`) & Xcode Metal Capture Triage Workflows](#9-perfetto-chrome-trace-profilerhpp--xcode-metal-capture-triage-workflows)
10. [Four Ready-to-Drop `ORRA_CONFIG_OVERRIDES` Performance-Tier JSON Packs](#10-four-ready-to-drop-orra_config_overrides-performance-tier-json-packs)
11. [Continuous Performance & Memory Regression Gate Commands](#11-continuous-performance--memory-regression-gate-commands)

---

## 1. Apple M5 Max Hardware Roofline & 16.67 ms Parallel Frame Execution Timeline

Optimizing for Apple Silicon requires abandoning discrete-GPU PCIe mental models. There is no host-to-device copy bus, no separate 16 GiB VRAM wall, and no reason to spill transient MSAA/GBuffer surfaces to DRAM when Apple's TBDR tile SRAM holds them on-chip at multi-TB/s bandwidth.

### 1.1 Apple M5 Max Hardware Specifications & Roofline Ridge Points (`Telemetry/Profiler.hpp`)

| Hardware Parameter | Apple M5 Max Measured Spec | `profiler_config.json` / Engine Constant | Engineering Consequence |
| --- | --- | --- | --- |
| **CPU Topology** | **18 cores** (`6 Super` + `12 Performance`) | `CpuTopology::detect()`, `max_team_threads: 32` | Run latency-critical tightly coupled tasks on `ExecutionTier::SuperCluster` (`6S`); fan throughput tasks across `AllCores` (`6S+12P`) |
| **L1D / L2 Cache Hierarchy** | `6 Super`: `128 KiB` L1D, shared `16 MiB` L2; `12 Perf`: `64 KiB` L1D, `2×8 MiB` L2 | `kCacheLineBytes = 128` (`alignas(128)`) | Pad all cross-thread hot slots & atomic rings to **128 B** (not x86 64 B!) to prevent silent false sharing |
| **Unified Memory Fabric (UMA)** | **128 GiB** @ **546 GB/s** DRAM | `hardware_spec.peak_memory_bandwidth_gbs: 546.0` | Zero-copy `newBufferWithBytesNoCopy:` (`64 KiB` aligned); CPU and GPU share pages directly without PCIe staging copies |
| **CPU Peak FP32 / Ridge Point** | **3,200 GFLOP/s** → **`5.86 FLOP/B`** | `peak_cpu_fp32_gflops: 3200.0` | Any CPU pass doing `< 5.86 FLOP/B` is **DRAM bandwidth-bound** — shrink struct stride (`SoA` / `PackedQuat48` / `16 B` thermo) before adding SIMD ALU |
| **GPU Peak FP32 / Ridge Point** | **30,000 GFLOP/s** (40 cores) → **`54.95 FLOP/B`** | `peak_gpu_fp32_gflops: 30000.0` | Nearly all raster/post/fluid passes are **memory-bound** on M5 Max — use `RG11B10F`/`R16F`/`RG8Snorm`, `MTLStorageModeMemoryless`, and TG SRAM tiling (`6–21.5 KiB`)! |
| **Storage Subsystem** | **8 TB Multi-Channel NVMe SSD** | `F_NOCACHE` + `F_FULLFSYNC` + `MTLIOCommandQueue` | True cold physical flash reads **`12.19 GB/s` raw** and **`21.17 GB/s` effective** with 18C LZ4 striping; warm `MTLIO` hits **`33.98 GB/s`** |

### 1.2 Full 16.67 ms (60 FPS) Apple M5 Max Parallel CPU (18C) + GPU (40C) Frame Timeline

The ASCII Gantt below maps a heavy 4K 60 FPS open-world combat frame across all three execution resources (`6 Super CPU Cores`, `12 Performance CPU Cores`, and `40-Core Apple GPU`), keeping total GPU time comfortably under `CheckerboardTAA`'s `13.5 ms` PID DRS target with `> 3 ms` thermal/headroom margin:

```text
Time (ms): 0.0   1.0   2.0   3.0   4.0   5.0   6.0   7.0   8.0   9.0   10.0  11.0  12.0  13.5    16.67
           |-----|-----|-----|-----|-----|-----|-----|-----|-----|-----|-----|-----|-----|-------|
CPU 6x SUPER (QOS_CLASS_USER_INTERACTIVE — Shared 16 MiB L2, ~20 us FutexBarrier):
[Sched+Input+Combat 120Hz x2: 0.12ms]
  [ParallelPhysics 120Hz x2 (1,240 dyn): 0.79ms]
        [Anim/IK/FACS/Cloth: 0.45ms]
            [AudioHaptics + SpatialAudio RT: 0.08ms]
              [CameraDirector + Encode Metal CmdBufs: 0.55ms] --------> Idle / Next Frame Prep

CPU 12x PERFORMANCE (QOS_CLASS_USER_INITIATED — 2x8 MiB L2, Throughput Pool):
[AiHtn + 4-Ply MCTS (16 roots): 0.18ms]
    [Streaming Tick + .orst LZ4 Stripe Decode / OCF1 Mounts: 0.35ms]
        [Weathering + ThermoPhase 18C Batch / CoW AutoSave LZ4: 0.40ms] --> Idle / Async PSO Bake

GPU 40-CORE APPLE SILICON (Frame N Encoded — Pipelined 1 Frame Behind CPU):
[GpuVis 0.064ms][ClusterDAG 0.25ms][PCG 0.101ms]
    [GpuSkin+NTD 0.25ms][ShadowVSM+Sky+VGI 0.45ms]
        [GBuffer + ClusteredPBR 4K (512L): 2.21ms]
                      [RC + ReSTIR + NRC + XeGTAO: 1.45ms]
                                [CheckerboardTAA + HiZ-SSR + 64B HairOIT 4K: 1.065ms]
                                        [Fluids/VDB/Deform/Vfx: 0.65ms]
                                            [CameraOptics 4K: 0.45ms]
                                                [Fused Grade+33^3 LUT+ACES2+XDR+Scopes: 0.45ms]
                                                    |<---- ~9.4 ms Active GPU ---->|<4.1ms DRS Margin>|
```

*(Note: When running the full standalone `PostProcessPipeline` (`2.406 ms` @ 4K with FroxelFog + 6-mip Bloom + AgX) instead of the fused `HdrMasteringAndScopesEngine` path (`< 0.45 ms`), total 4K GPU time sits around `~11.4 ms`, still `> 2.1 ms` below the `13.5 ms` DRS downscale trigger!)*

---

## 2. Visual Performance & Memory Comparison Charts (OrraMetal vs. UE 5.9 & Jolt)

### 2.1 Engine-Wide Memory Footprint Comparison: UE 5.9 vs. OrraMetal (`EngineMemoryAuditTest.mm`)

*Provenance note: UE 5.9 baselines (`424 MiB` CPU / `3,856 MiB` GPU / `4,280 MiB` Total) and OrraMetal's enforced `>= 10×` CI ceilings (`<= 42.4 MiB` CPU / `<= 385.6 MiB` GPU / `<= 428.0 MiB` Total) come directly from `tests/EngineMemoryAuditTest.mm`; individual verified OrraMetal GPU bars (`RenderGraph 32.1 MiB`, `4K TAA+SSR+Hair 166 MiB`, `4K PostProcess 18.5 MiB`, `GpuVisibility 26 MiB`, `High-Mip Texture Pool 256 MiB`) come verbatim from `ARCHITECTURE.md`, `RenderingAndVisuals.md`, and `StreamingGpuDirectBench.mm`.*

```mermaid
xychart-beta
    title "Memory Footprint: UE 5.9 Baseline vs OrraMetal Verified (MiB, Lower is Better)"
    x-axis ["Total CPU (10x Gate)", "4K RDG Pool", "4K TAA+SSR+Hair", "4K PostProcess", "GpuVis 64K", "Tex Stream Pool"]
    y-axis "Memory (MiB)" 0 --> 3200
    bar [424, 768, 2048, 320, 384, 3072]
    bar [42.4, 32.1, 166, 18.5, 26, 256]
```
*(Series 1 = UE 5.9 Reference MiB; Series 2 = OrraMetal Verified / 10× CI Gate MiB — achieving **10× to 23.9×** lower memory across every major bucket!)*

### 2.2 Apple M5 Max Streaming Bandwidth Across All 7 Paths (GB/s, Higher is Better)

```mermaid
xychart-beta
    title "64 MiB Texture Streaming Bandwidth on Apple M5 Max (GB/s)"
    x-axis ["UE 5.9 Blit", "Cold NVMe Raw", "Cold NVMe LZFSE", "Cold NVMe LZ4", "MTLIO Raw", "Warm .orst LZFSE", "Warm .orst LZ4", "GPU .orgt Gate"]
    y-axis "Throughput (GB/s)" 0 --> 110
    bar [0.60, 12.19, 20.66, 21.17, 33.98, 38.28, 49.04, 98.08]
```

### 2.3 Rigid Physics Scaling vs. JoltPhysics `Distribution` (`PyramidScene`, 1,240 Dynamic Boxes)

```mermaid
xychart-beta
    title "PyramidScene (1,240 Dynamic Boxes, 10 Vel Iters) Throughput (Steps/Sec)"
    x-axis ["Jolt 4T Peak", "OrraMetal 1T", "OrraMetal 6T (6S)", "OrraMetal 12T (6S+6P)"]
    y-axis "Steps / Second" 0 --> 2800
    bar [452.5, 733.7, 2429.8, 2532.3]
```
*(Every OrraMetal thread count `1T..18T` produces exact bitwise identical digest `0xa98547006500bd63` — **5.60× JoltPhysics `Distribution` peak** at `0.395 ms/step`!)*

---

## 3. Frame Budget Blowout Diagnostic Decision Tree

When a 60 FPS (`16.67 ms`) or 120 FPS (`8.33 ms`) capture blows its frame budget, **never guess or disable features blindly**. Follow this systematic roofline triage tree using `engine::telemetry::Profiler`, Perfetto (`ui.perfetto.dev`), and Xcode Metal System Trace:

```mermaid
flowchart TD
    BLOW["Frame Time Exceeds Target (16.67 ms @ 60Hz or 8.33 ms @ 120Hz)"] --> EXPORT["Export Perfetto Chrome Trace (Profiler::exportChromeTraceJson)"]
    EXPORT --> SPLIT{"Compare pid=1 (CPU) vs pid=2 (GPU) Timeline"}

    SPLIT -- "Single-Frame Spike (> 25 ms Hitch)" --> HITCH{"What Caused the Spike?"}
    HITCH -- "PSO Compile on Main Thread" --> FIX_PSO["Check ShaderPipelineStreamer: Require Tier-0 Fallback + Warm MTLBinaryArchive / MTL4Archive"]
    HITCH -- "Synchronous Texture/File Load" --> FIX_IO["Route Through MTLIOCommandQueue / .orst 18C / .orgt 40C; Verify 4 KiB & 64 KiB Align"]
    HITCH -- "Save / Auto-Save Stall" --> FIX_SAVE["Switch to StreamingWorldDeltaStore::beginAsyncAutoSave (<50 us CoW Handoff)"]
    HITCH -- "Heap Defrag / GC Allocation Spike" --> FIX_ALLOC["Audit operator new Counts (Target 0/frame); Cap defrag_copy_budget_bytes (64-256 KiB)"]

    SPLIT -- "Sustained CPU-Bound (pid=1 > Budget)" --> CPU_CHECK{"Inspect Per-Domain ScopeStats & Roofline"}
    CPU_CHECK -- "Physics Islands Scaling Poorly" --> FIX_PHY["Check ExecutionTier (SuperCluster 6S for Chaotic <1K, AllCores 18T for Large); Tune large_island_body_threshold (48)"]
    CPU_CHECK -- "High Cache Miss / < 5.86 FLOP/B" --> FIX_SOA["Verify 128 B Cache-Line Alignment (No False Sharing); Compact Struct Strides (SoA)"]
    CPU_CHECK -- "AI / Anim / Nav Spikes" --> FIX_AI["Verify SystemScheduler Multi-Rate Cadences (AI 20 Hz, Fluids 30 Hz, Weather 10 Hz, Destruction 0 Hz EventDriven)"]

    SPLIT -- "Sustained GPU-Bound (pid=2 > 13.5 ms @ 60Hz)" --> GPU_CHECK{"Inspect Xcode Metal Counters & Roofline (54.95 FLOP/B Ridge)"}
    GPU_CHECK -- "DRAM Bandwidth > 75% of 546 GB/s" --> FIX_BW["Audit RenderGraph: Promote Single-Pass RTs to MTLStorageModeMemoryless; Pack RG11B10F/R16F/RG8Snorm; Enable Half-Res GTAO & Reflections"]
    GPU_CHECK -- "High Pixel Overdraw / Fragment Time" --> FIX_FRAG["Verify GpuVisibility 2-Phase Hi-Z ICB & CheckerboardTAA PID DRS (target_frame_ms: 13.5 / 6.8); Enable DoF/Motion Metal VRS Rate Map"]
    GPU_CHECK -- "Shadow / GI Pass Dominating" --> FIX_GI["Check VsmPageCache (staticPagesRendered == 0 on Actor Move); Tune RadianceCascades Grid & ReSTIR Buffer/Candidates"]
    GPU_CHECK -- "GPU Stuck at 389 MHz Deep Idle (Bench Only)" --> FIX_CLK["Run Small Scratch Compute Ramp Dispatch Before Timing Blit/Streaming Benchmarks"]

    SPLIT -- "Low CPU & Low GPU (Pipeline Bubble)" --> BUBBLE["Audit MTLFence Wait Chains, waitUntilCompleted() Calls, & Double-Buffered Readbacks (ProceduralPlacement)"]
```

---

## 4. Complete 19-Subsystem Memory & Latency Scorecard vs. Unreal Engine 5.9

### 4.1 The 19-Subsystem Engine-Wide Memory Audit (`tests/EngineMemoryAuditTest.mm`)

`EngineMemoryAuditTest.mm` hooks global `operator new` / `operator delete` (`malloc_size(p)` + `sizeof(Object)`) for CPU heap accounting and `[gpuDevice currentAllocatedSize]` deltas (isolated via `@autoreleasepool` + `drainGpu()`) for exact Metal VRAM accounting. **Every single one of the 19 subsystems AND the engine-wide aggregate must pass `>= 10.0×` lower memory than UE 5.9** (`CPU <= 42.4 MiB`, `GPU <= 385.6 MiB`, `Total <= 428.0 MiB` vs. UE 5.9's **`4,280.0 MiB / 4.18 GiB`**):

| # | Subsystem (`EngineMemoryAuditTest.mm`) | Exact Audited Workload | UE 5.9 CPU | UE 5.9 GPU | UE 5.9 Total | OrraMetal 10× Gate Ceiling | Verified Footprint / Recorded M5 Max Latency |
| ---: | --- | --- | ---: | ---: | ---: | ---: | --- |
| 1 | `Core/ECS Registry` | 10,000 entities × 3 comps (40 B raw/entity) | 32.0 MiB | 0.0 MiB | 32.0 MiB | `<= 3.2 MiB` | `8 B` Entity handle; `each<Common>` **`0.20 ns/ent`**, `each<C,R>` **`0.72 ns/match`** |
| 2 | `Core/EventBus (8-ch)` | 8 channels + 64-ev sort + 100K empty flushes | 4.0 MiB | 0.0 MiB | 4.0 MiB | `<= 0.4 MiB` | Empty flush **`0.94 ns`**, publish+flush **`7.48 ns/ev`** (`133.7M ev/s`, 0 allocs) |
| 3 | `Core/Scheduler+Jobs+Heap` | 10 domains + 4W `JobSlabs` + 1 MiB `RelocatableHeap` + `StaticTileBlob` | 16.0 MiB | 0.0 MiB | 16.0 MiB | `<= 1.6 MiB` | 11 domains **`0.17 µs`** serial / **`1.04 µs`** parallel; `24 B` `Job` |
| 4 | `Physics/Rigid+QBVH4` | 2,048 rigid bodies + QBVH4 + 5 steps + 73-mat lib | 48.0 MiB | 0.0 MiB | 48.0 MiB | `<= 4.8 MiB` | `48 B` `CompactShape` (vs `2,208 B` `ConvexShape`); **`0.395 ms/step`** @ 12T (1,240 dyn) |
| 5 | `Physics/FluidGas+Deform` | 128² SWE + 64×64×16 FP16 Air NS + 512² Compact Deform | 8.0 MiB | 96.0 MiB | 104.0 MiB | `<= 0.8` / `<= 9.6 MiB` | Compact Deform **`5.0 MiB`**; SWE **`0.0467 ms`**, Air NS **`0.579 ms`**, Deform **`8.41 µs`** |
| 6 | `World/Destruction (16)` | 16 masonry pillars/archways + live fracture | 32.0 MiB | 0.0 MiB | 32.0 MiB | `<= 3.2 MiB` | `528 B` world + `< 1 KiB` active state; **`0.00 µs`** idle (`232.7 ns` on fracture) |
| 7 | `World/Terrain+Placement` | 6-ring 64² clipmap + 4-layer 65,536-inst GPU PCG | 24.0 MiB | 128.0 MiB | 152.0 MiB | `<= 2.4` / `<= 12.8 MiB` | `0 B` 2D masks (`grid_res<=32`); 16×16 SRAM mega-kernel **`101.2 µs` med / `94.5 µs` min** |
| 8 | `Render/Graph (4K RDG)` | 6× 4K `RG11B10F` passes + 1 memoryless Depth32F + 1 dead pass | 8.0 MiB | 768.0 MiB | 776.0 MiB | `<= 0.8` / `<= 76.8 MiB` | **Measured: `96.4 → 32.1 MiB` (`66.7%` peak VRAM saved)**; CI gate `>= 55%` saved |
| 9 | `Render/4K TAA+SSR+Hair` | 4K CB 2×MSAA + TAA + HiZ-SSR + TBDR 64 B K-Buffer Hair | 12.0 MiB | 2,048.0 MiB | 2,060.0 MiB | `<= 1.2` / `<= 204.8 MiB` | **`~166 MiB`** total (`99.6` pers + `66.4` aliased heap); **Measured: `1.065 ms`** @ 4K (`46.86 dB`) |
| 10 | `Render/4K PostProcess` | 4K FroxelFog (`7.37 MiB`) + Histogram + 6-mip Bloom + AgX | 4.0 MiB | 320.0 MiB | 324.0 MiB | `<= 0.4` / `<= 32.0 MiB` | **`~18.5 MiB`** total (`7.5` pers + `11.0` in-place bloom); **Measured: `2.406 ms`** @ 4K |
| 11 | `Render/GpuVisibility 64K` | 65,536 inst/objs + 4K dyn + dual Hi-Z + 16K ICB | 24.0 MiB | 384.0 MiB | 408.0 MiB | `<= 2.4` / `<= 38.4 MiB` | **`~26 MiB`** VRAM (single shared ICB saves `~76 MiB`); **Measured: `64.0 µs` med** (16K inst) |
| 12 | `VFX/GpuVfx (64K)` | 65,536 particles (`64 B`) + ribbons + OBB decals | 8.0 MiB | 96.0 MiB | 104.0 MiB | `<= 0.8` / `<= 9.6 MiB` | SIMD stream compaction (1 atomic/256); **Measured: `0.055 ms`** for 256K indirect particles |
| 13 | `UI/UiEngine (526w)` | 526 Flexbox widgets + single-draw MSDF Metal | 24.0 MiB | 16.0 MiB | 40.0 MiB | `<= 2.4` / `<= 1.6 MiB` | **Measured: `4.69 µs`** flex layout, native-4K decoupled UI composite |
| 14 | `Animation/MM16K+64Skel` | 16,384-frame MotionDB + 64×32-bone skeletons | 40.0 MiB | 0.0 MiB | 40.0 MiB | `<= 4.0 MiB` | `PackedQuat48` (`6 B`); **Measured: `3.04 µs/query`** (`93.0%` pruned, 0 allocs) |
| 15 | `Nav/NavMesh+100 ORCA` | 4×4 tiled NavMesh + 100 ORCA agents | 16.0 MiB | 0.0 MiB | 16.0 MiB | `<= 1.6 MiB` | **Measured: `48.3 µs/step`**, tile rebuild **`2.2 µs`** (0 allocs) |
| 16 | `Audio/SpatialAudio 64v` | 32 phys + 32 virt voices + 4-ch Hadamard FDN | 24.0 MiB | 0.0 MiB | 24.0 MiB | `<= 2.4 MiB` | **Measured: `13.00 µs`** / 256-sample 48 kHz block (`0.24%` RT budget, 0 allocs) |
| 17 | `Persistence/Replay 300t` | 1,024-tick `TimeScrubRing` + keyframes + CRC32 | 16.0 MiB | 0.0 MiB | 16.0 MiB | `<= 1.6 MiB` | 1-hour (216,000 ticks @ 60 Hz) `LongReplayArchive` **`< 500 KiB`** |
| 18 | `Runtime/Input+GP+Net+Gr` | Input, Tags, Attrs, Triggers, Prefabs, NetSync, Graph | 20.0 MiB | 0.0 MiB | 20.0 MiB | `<= 2.0 MiB` | NodeGraph `FibreProfile` **`0.475 ns/ent`**, `Spring<float>` **`1.934 ns`** |
| 19 | `Telemetry/Prof+DD+Con` | 100K Profiler scopes + DebugDraw + 64 CVars + Cooker | 64.0 MiB | 0.0 MiB | 64.0 MiB | `<= 6.4 MiB` | **`2.32 ns/scope`** (`0` allocs); demand-allocated `512 KiB/bound thread` |
| **TOTAL** | **ALL 19 SUBSYSTEMS** | **Full Shipping AAA Engine Footprint** | **424.0 MiB** | **3,856.0 MiB** | **4,280.0 MiB** | **`<= 42.4` / `<= 385.6` / `<= 428.0 MiB`** | **Hard CI Gate: `>= 10.0×` less on CPU, GPU, and Combined** |

### 4.2 Additional Per-Unit & Frontier Subsystem Memory Efficiency Table

| Subsystem | Verified OrraMetal Per-Unit / Working Footprint | UE 5.9 Equivalent | Efficiency Ratio |
| --- | --- | --- | --- |
| `ShaderPipelineStreamer` | **`~68 B / compute PSO`** (`ComputeHotSlot` 24 B + `ComputeColdMeta` 20 B) | ~960 B / PSO (`FShaderPipelineCache`) | **14.1× leaner** |
| `ResourceStreamEngine` | **`21 B / spatial zone`** hot NEON scan array | ~2,560 B / World Partition cell | **> 20× leaner** |
| `CoreStreamer` (`OCF1`) | **`56 B / mounted file`** (`0 B` heap for RO POD / CoW mmap) | ~3,200 B / `UObject` | **> 25× leaner** |
| `WorldPartitionGrid` (8×8 km) | **`128 B / WorldCell`** (`384 MiB` total 4-ring budget) | 4+ GiB UE World Partition | **~10× leaner** |
| `SubstrateMaterial` (65,536 mats) | **`64 B / GpuMaterialRecord`** (`4.00 MiB` @ 65K) | `1,024–1,632 B/mat` (`64–102 MiB`) | **16×–25.5× leaner** |
| `NeuralTissueDeformer` | **`< 128 KiB`** INT8 MLP + PCA (`256 KiB` cap) | `50–200 MiB` UE ML Deformer | **> 600× leaner** |
| `NeuralRadianceCache` | **`111.375 KiB`** exact (6-lvl hash + 32×32 FP16 MLP) | Multi-MiB radiance probes | **L2/SLC-resident** |
| `NtcCompressedTexture` (512²×12ch) | **`123.5 KiB`** (`~3.86 bpt` across all 12 PBR channels!) | `3.0 MiB` RGBA8 / `768 KiB` ASTC 4×4 | **24.9× / 6.2× leaner** |
| `FeatherstoneArticulation` / `TgsSoftCcd` | **`< 256 B/link`** / **`~204 B/body`** | `4,096 B/link` / `3,584 B/body` Chaos | **`>= 15×` leaner** |
| `CameraOpticsPipeline` (4K) | **`~6.39 MiB`** Wave-2 aliased `MTLHeap` (incl. CoC-gated bokeh pyramid) | `~160 MiB` 4K cinema buffers | **`25.0×` leaner** |
| `CinemaFrontierPipeline` (4K) | **`~9.98 MiB`** Wave-2 aliased `MTLHeap` (incl. 3-level bokeh pyramid) | `~160 MiB` 4K cinema optics | **`16.0×` leaner** |
| `HdrMasteringAndScopesEngine` | **`~1.51 MiB`** (`210.6 KiB` 33³ `.cube` + `1.25 MiB` scopes) | `41.18 MiB` OCIO + PP LUTs (`65³ RGBA32F`) | **`~27×` leaner** |

---

## 5. Eight Architectural Rules for Achieving `>= 10×` Less Memory Than UE 5.9

Every new gameplay or rendering feature added by a studio must preserve OrraMetal's `>= 10×` memory advantage. Enforce these eight rules in code review:

1. **Demand-Allocate Thread Buffers, Never Pre-Allocate Max-Thread Arrays:** `Profiler` allocates its `512 KiB` `ThreadRing` only when a thread calls `bindCurrentThread()` (avoiding eager `32 × 512 KiB = 16 MiB` waste). Apply the same discipline to worker scratch pools.
2. **Split Hot Traversal Fields from Cold Metadata (SoA):** `ShaderPipelineStreamer` puts only 24 B in `ComputeHotSlot` (`5.3` slots per 128 B cache line) and `ResourceStreamEngine` packs zone bounds into `21 B/zone` for Quad-NEON scanning. Never mix `std::string` debug names or error logs inside per-frame structs!
3. **Use `MTLStorageModeMemoryless` for Every Single-Pass MSAA / Depth Attachment:** `CheckerboardRenderer` places all four 2×MSAA attachments (`cbColorMSAA_`, `cbMotionMSAA_`, `cbDepthCopyMSAA_`, `cbDepthMSAA_`) in tile SRAM (**0 bytes DRAM**).
4. **Pack Pixel & Vertex Formats to Physical Precision Limits:**
   - `RG11B10Float` (4 B/px) instead of `RGBA16Float` (8 B/px) for HDR color, bloom mips, and Burley SSS intermediates.
   - `R16Float` for temporal history depth by default (saves **`33.2 MiB`** @ 4K and 50% bandwidth vs. `R32Float`), with explicit opt-in FP32 depth (`EngineFrameRenderer::setHighPrecisionDepthFp32(true)`) and opt-in `RGBA16Float` temporal history (`CheckerboardTAA` / `GtaoAndTemporalVisuals`) when extreme dynamic range or multi-kilometer depth ratios demand full precision.
   - `RG8Snorm` for hair motion vectors (saves **`49.8 MiB`** @ 4K) and Stokes `(q, u)` polarization (`2 B/px`).
   - `QuantizedSkinnedVertex` (`44 B` inline + `4 B` CSR overflow) and `CompactClusterVertex` (`16 B`).
5. **Alias Non-Overlapping Transients onto One `MTLHeapTypePlacement`:** Route all frame passes through `RenderGraph` (`66.7%` VRAM saved) and `CheckerboardRenderer`'s 3-group aliasing (`91.3 MiB` saved @ 4K).
6. **Eliminate Staging Buffer Duplication on UMA:** Use `.orst` zero-copy linear UMA mounts (`0.00 MiB` staging, `< 5 µs`) or `.orgt` 40-core GPU-direct decode (`0.00 MiB` staging) and call `releaseTransientStaging()` after burst loads (drops ASTC staging straight back to `0.00 MiB`).
7. **Reuse In-Place Buffers & External Output Overrides:** `PostProcessPipeline`'s Dual-Kawase bloom upsamples in-place (saving **`11.0 MiB`**), and passing `texOutputOverride` skips allocating lazy `displayOutTex_` (saving **`66.4 MiB`** @ 4K). `RestirGiEngine` reuses temporal reservoirs in-place across 2 buffers instead of 3 (saving `33%`).
8. **Defragment Incrementally With TLSF `RelocatableHeap`:** Avoid over-provisioning streaming heaps by `2×` to absorb fragmentation. `RelocatableHeap::defragmentStep(budgetBytes, onRelocate)` compacts live asset blocks incrementally at `64–256 KiB/frame` with zero frame hitches (`defrag_copy_budget_bytes`).

### 5.1 Engine-Wide Roofline & Zero-Drop GPU Engineering Rules (`relentless-ceiling`)

In addition to memory footprint discipline, every GPU pass in OrraMetal adheres to five `relentless-ceiling` roofline invariants designed for Apple Silicon unified memory, `32 KiB` threadgroup SRAM, and 32-lane SIMD execution:

| Roofline Pillar | Non-Negotiable Rule | Verified Engine Exemplars |
| --- | --- | --- |
| **1. Zero-Drop GPU Worklists** | Never silently discard live rays, pixels, constraints, or readback entries at an arbitrary fixed buffer ceiling. Drain overflow across multi-stripe windows or degrade deterministically to a conservative coarse fallback. | `HybridReflections` multi-stripe `HybridStripeWindow` + `HybridStripeCursorAtomic` zero-drop ray draining; `FluidGasCompute` `xpbdSolveGarmentKernel` 64-stripe `lam[64]` (up to `16,384` constraints with zero per-color truncation); `SoftCachedShadows` smooth coarse VSM border transition; `ProceduralPlacement` `readbackTruncated` despawn suppression. |
| **2. Threadgroup SRAM Coalescing** | Stage halos, neighbor reductions, and ray-coherence sorts inside on-chip `32 KiB` TG SRAM once per threadgroup to eliminate redundant DRAM/L2 traffic and scatter contention. | `HybridReflections` 2D Morton Z-order ray compaction (`morton4` / `tgMortonRank`); `FluidGasCompute` `21.8 KiB` 3D vorticity (`14×14×10` `sVelIn` + `11×11×7` `sOmegaMag`); `ApicFlipLiquid` `5.16 KiB` `22×22` separable 7×7 bilateral thickness; `VolumetricTerrainSdf` `26.71 KiB` `18³` SDF + 8-corner material halo; `RadianceCascades` exact spherical octahedral solid-angle LUT; `PostProcess` `16 B` full-tile `uniformDepthTile`. |
| **3. Placement-Heap Aliasing & Pre-Built Views** | Alias mutually exclusive wave transients onto a single `MTLHeapTypePlacement` and pre-create every mip/slice texture view once during target allocation (`ensureTargets()`), guaranteeing **zero steady-state VRAM or Objective-C object leaks**. | `CameraOpticsPipeline` (`~6.39 MiB` / `25.0×` leaner, Wave-2 aliased `texBokehHalfPyramid_` + pre-built `texBokehHalfViews_[0..1]`); `CinemaFrontierPipeline` (`~9.98 MiB` / `16.0×` leaner, Wave-2 aliased `texBokehPyramid_` + pre-built `texBokehPyramidViews_[0..2]`); `RenderGraph` (`66.7%` VRAM saved); `CheckerboardRenderer` (`91.3 MiB` saved). |
| **4. SIMD & L2-Cached Hardware `gather()`** | Prefer 4-lane hardware `gather()` for full-coverage downsampling and L2-cached coarse classification; guard global atomic appends behind `simd_any` + `simd_ballot`/`popcount` or `simd_prefix_exclusive_sum`. | `frontierLensPrefilter` & `cameraOpticsPrefilter` 16/16 color+depth `gather()` (zero quadrant skip, zero 1-of-16 depth snapping); single L2-cached quarter-CoC `gather()` replacing 4× 4K DRAM depth reads in DoF resolve; `NubisClouds` & `ClusterLodDag` guarded SIMD compaction (`32×` fewer atomics, `0` atomics in uniform warps). |
| **5. Low-VGPR Occupancy Preservation** | Keep full-res 4K inner loops free of indexed stack arrays, specialize out inactive shader features via `[[function_constant]]` PSOs, and execute native Apple GPU FP16 (`half4`) math wherever physical precision permits (using primary-surface-relative offsets where world coordinates grow large). | Zero-stack-array 4K DoF gathers (`sampleFullResSmallMediumBokeh`, `sampleQuarterBokehDepthBilateral`); function-constant PSOs in `CameraOptics.metal`, `MultiElementLensOptics.metal`, and `ProceduralPlacement.metal`; `RestirGi` primary-surface-relative FP16 secondary positions (eliminating 4–16 m quantization at 5–20 km without FP32 reservoir bloat). |

---

## 6. TBDR `RenderGraph` Placement-Heap Aliasing & Zero-DRAM Memoryless Targets

`engine::render::graph::RenderGraph` (`Engine/Render/Graph/RenderGraph.hpp`) executes an 11-step zero-allocation `compile()` pipeline every frame (inline `256 B` `SmallCallable` pass lambdas, `SmallList` inline read/write lists):

1. Validates handles and descriptors.
2. Builds RAW/WAW/WAR edges; rejects `RenderGraphError::ReadBeforeWrite` loudly.
3. Kahn topological sort; rejects `RenderGraphError::CyclicDependency` loudly.
4. **Dead-Pass Culling (`enable_dead_pass_culling: true`):** Reverse-reaches from exported textures and `hasSideEffects` passes, pruning unused debug/aux passes completely.
5. **Live-Range Interval Calculation (`[firstPass, lastPass]`):** Determines exact pass lifetimes per transient texture.
6. **Automatic TBDR Memoryless Promotion (`enable_memoryless_promotion: true`):** Promotes any transient texture satisfying `firstPass == lastPass && !isExported && allowMemoryless && (usage == kTexUsageRenderTarget only)` straight to **`MTLStorageModeMemoryless` (0 B DRAM)**!
7. **Greedy Largest-First First-Fit Placement Packing (`enable_heap_aliasing: true`):** Packs all remaining non-overlapping transient textures onto **ONE `MTLHeapTypePlacement`** (`MTLStorageModePrivate`, `MTLHazardTrackingModeUntracked`, aligned via `[device heapTextureSizeAndAlignWithDescriptor:]` and `min_heap_alignment_bytes: 65536`; auto-shrinks if `> 4 MiB` and `> 2×` needed).
8. **Minimal `MTLFence` Insertion:** Emits wait/signal fences covering both explicit data edges AND aliased byte-range reuse (`a.lastPass < b.firstPass` overlapping `[offset, offset+size)`).
9. **TBDR Load/Store Action Elimination:** `PassResources::recommendedLoadAction(h)` returns `DontCare`/`Clear` on first use and `recommendedStoreAction(h)` returns `DontCare` on memoryless or last-use non-exported transients, slashing tile DRAM reads/writes.

```objc++
#include "Engine/Render/Graph/RenderGraph.hpp"

using namespace engine::render::graph;

void buildAliased4kFrameGraph(RenderGraph& rg, id<MTLCommandBuffer> cmdBuf, id<MTLTexture> finalDrawable) {
    rg.reset(); // Retains scratch vectors -> 0 steady-state allocations

    // 1. Single-pass depth automatically promoted to MTLStorageModeMemoryless (0 B DRAM!):
    const ResourceHandle hDepth = rg.createTransientTexture(
        TextureDesc::renderTarget2D("Depth32F_Tile", 3840, 2160, MTLPixelFormatDepth32Float, /*allowMemoryless=*/true));

    // 2. Non-overlapping 4K RG11B10F transients alias onto the exact same 32.1 MiB MTLHeap slot:
    const ResourceHandle hHdrA = rg.createTransientTexture(
        TextureDesc::computeAndRT2D("SceneHdrA", 3840, 2160, MTLPixelFormatRG11B10Float));
    const ResourceHandle hHdrB = rg.createTransientTexture(
        TextureDesc::computeAndRT2D("OpticsOutB", 3840, 2160, MTLPixelFormatRG11B10Float));
    const ResourceHandle hOut  = rg.importExternalTexture("XdrDrawable", finalDrawable);

    rg.addPass("BaseShade", [&](PassBuilder& b) {
        b.write(hDepth);
        b.write(hHdrA);
    }, [=](id<MTLCommandBuffer> cb, const PassResources& res) {
        // Use res.recommendedLoadAction(hDepth) / res.recommendedStoreAction(hDepth) == DontCare!
        (void)cb; (void)res;
    });

    rg.addPass("CinemaOptics", [&](PassBuilder& b) {
        b.read(hHdrA);
        b.write(hHdrB);
    }, [=](id<MTLCommandBuffer> cb, const PassResources& res) { (void)cb; (void)res; });

    rg.addPass("FusedXdrMaster", [&](PassBuilder& b) {
        b.read(hHdrB);
        b.write(hOut);
    }, [=](id<MTLCommandBuffer> cb, const PassResources& res) { (void)cb; (void)res; });

    auto compileRes = rg.compile();
    if (compileRes) {
        const CompileReport& rep = compileRes.value();
        // Verified @ 4K: rep.peakVramSavedPercent >= 55% (66.7% on 6-pass RDG), rep.memorylessCount >= 1!
        rg.execute(cmdBuf);
        (void)rep;
    }
}
```

### 6.1 4K `CheckerboardTAA` + `PostProcess` + `GpuVisibility` Concrete VRAM Savings Ledger

Beyond `RenderGraph` itself, three core 4K render pipelines contribute the lion's share of OrraMetal's `> 12×` GPU VRAM reduction over UE 5.9:

| Optimization Technique | Owning Pipeline | Exact 4K (`3840×2160`) VRAM Saved | Resulting Resident Cost |
| --- | --- | ---: | --- |
| **4× 2×MSAA Attachments in `MTLStorageModeMemoryless`** | `CheckerboardRenderer` | `100%` of MSAA GBuffer DRAM | **`0.0 MiB`** (`cbColorMSAA_`, `cbMotionMSAA_`, `cbDepthCopyMSAA_`, `cbDepthMSAA_`) |
| **3-Group `MTLHeapTypePlacement` Aliasing (`aliasEvent_`)** | `CheckerboardRenderer` | **`91.3 MiB` saved** | Single **`~66.4 MiB`** aliased heap (Groups A/B/C at offset `0`) |
| **`R16Float` Temporal History Depth (vs. `R32Float`)** | `CheckerboardRenderer` | **`33.2 MiB` saved** (+50% BW saved) | `historyDepth_[2]` in 16-bit float |
| **`RG8Snorm` Hair Motion Vectors (vs. `RGBA16Float`)** | `CheckerboardRenderer` | **`49.8 MiB` saved** | `hairMotion_` + TBDR 64 B/sample imageblock K-buffer Hair OIT (`0.213 ms`) |
| **In-Place Dual-Kawase 6-Mip Bloom Upsample** | `PostProcessPipeline` | **`11.0 MiB` saved** | `~11.0 MiB` `RG11B10Float` chain (`~18.5 MiB` total w/ `7.37 MiB` FroxelFog) |
| **External `texOutputOverride` Direct Drawable Write** | `PostProcessPipeline` | **`66.4 MiB` saved** | Skips lazy internal `displayOutTex_` allocation |
| **Single Shared 16,384-Cmd ICB + 80 B `VisibleInstance`** | `GpuVisibilityPipeline` | **`~76.0 MiB` saved** | **`~26.0 MiB`** total VRAM for 65,536 instances + dual Hi-Z (`64.0 µs` med) |

### 6.2 Incremental Zero-Hitch TLSF Heap Compaction (`RelocatableHeap`) & Frame `Arena`

To avoid over-provisioning CPU/streaming heaps by `2×` just to survive fragmentation, OrraMetal runs `RelocatableHeap` (`Engine/Core/Memory.hpp`, 2-level O(1) TLSF allocator with `tlsf_exact_bin_probes: 4`) and compacts live allocations incrementally within a strict per-frame byte budget (`defrag_copy_budget_bytes: 65536` in `engine_config.json`, `262144` in `resource_stream_engine_config.json`):

```cpp
#include "Engine/Core/Memory.hpp"

using namespace engine::core;

void runIncrementalDefragAndFrameScratch(
    RelocatableHeap& assetHeap,
    Arena& frameScratchArena,
    size_t copyBudgetBytes) {

    // 1. O(1) frame-scratch bump reset (default 4 MiB, supports up to 16 KiB Apple Silicon page align):
    frameScratchArena.reset();
    void* alignedScratch = frameScratchArena.allocate(65536u, /*alignment=*/16384u);
    (void)alignedScratch;

    // 2. Resume TLSF incremental defragmentation cursor (0 frame hitches, <= copyBudgetBytes moved):
    const auto beforeStats = assetHeap.stats();
    if (beforeStats.fragmentationRatio > 0.15f) {
        assetHeap.defragmentStep(copyBudgetBytes, [](RelocatableHandle h, void* newPtr, size_t bytes) {
            // Update resident asset table pointer atomically for handle h:
            (void)h; (void)newPtr; (void)bytes;
        });
    }
}
```

---

## 7. 18-Core `1T == 18T` Bitwise Determinism & Lock-Free Scaling Playbook

Apple M5 Max gives you **6 Super cores** (shared 16 MiB L2, ultra-low barrier latency) and **12 Performance cores** (2×8 MiB L2, massive throughput). Naive `std::async` or mutex-guarded parallel loops thrash Darwin threads, ruin L2 locality, and destroy replay determinism (`1T != 18T`).

### 7.1 Selecting `ExecutionTier` in `engine::core::allCoreTeam()` (`AllCoreRuntime.hpp`)

| `ExecutionTier` (`all_core_runtime_config.json`) | Active Cores | Ideal Workload Profile | Measured M5 Max Result |
| --- | --- | --- | --- |
| `"super_cluster"` (`ExecutionTier::SuperCluster`) | `6` Super cores (`6S`) | Tightly coupled medium physics bursts (`ChaoticDynamicBurst` 1,040 bodies), low-latency frame-critical loops | **`2,917.8 steps/sec`** (`0.343 ms/step`, `3.11×` over 1T) |
| `"all_cores"` (`ExecutionTier::AllCores`) | All `18` cores (`6S+12P`) | Large uniform physics (`PyramidScene` 1,240+ bodies), `.orst` texture striping, `quickLoadArchive`, 65K `SubstrateMaterial` / `WeatheringField` / `ThermoPhase` batches, offline cooking | **`2,532.3 sps`** (`5.60×` Jolt @ 12T); **`72.0 µs`** (`12.48×` uniform scaling @ 18T, 0 allocs across 320 dispatches) |
| `"auto"` (`ExecutionTier::Auto`, default) | Adaptive `6S` vs. `18C` | General runtime calls — automatically avoids waking 12P cores on tiny batches | Optimal energy + latency |

### 7.2 The Five Non-Negotiable `1T == 18T` Bitwise Determinism Laws (`ParallelSolver.hpp`)

Every parallel simulation system in OrraMetal obeys five laws so `1T`, `4T`, `6T`, `12T`, and `18T` produce the **exact same 64-bit FNV-1a digest** (`0xa98547006500bd63` on `PyramidScene`, `0xfb11c65abf5bf1db` on `ChaoticDynamicBurst`):

1. **Deterministic Slot-Indexed Loops (`parallelForDeterministic`):** Workers write exclusively to disjoint logical indices (`out[taskIdx]`) — **never** `atomic_fetch_add` into shared floating-point accumulators whose summation order depends on OS thread scheduling!
2. **Min-Index Lock-Free Union-Find (`LockFreeIslandBuilder`):** Always merges the strictly **larger** body index under the **smaller** body index (`minBodyId` root), guaranteeing identical island IDs regardless of thread interleaving.
3. **4-Wave Spatial Subdomain Coloring (`SpatialSubdomainSplitter`):** Large islands exceeding `large_island_body_threshold` (`48`) or `large_island_constraint_threshold` (`64`) partition into shifted 2×2 spatial waves (`kNumSpatialWaves = 4`) separated by Darwin `ulock` `FutexBarrier` (`barrier_spin_us: 20`), ensuring zero concurrent writes to any body velocity.
4. **128-Byte Cache-Line Isolation & 4-Wide NEON `ManifoldBatch4`:** Permuted `SolverBodyVel` and 1,280 B (10 cache lines) `ManifoldBatch4` keep each worker's chunk >= 2 KiB and aligned on 128 B boundaries (zero false sharing).
5. **Canonical Floating-Point Ordering & Zero-Alloc Fast Path:** Sort contact pairs canonically `(min, max)`, sort contacts bottom-to-top, canonicalize `-0.0f → +0.0f` before hashing, and leverage `contactTopologyExactMatch` to bypass Union-Find rebuilds in O(1) when contact topology is unchanged.

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"

void runDeterministic18CoreBatch(std::span<const float> inputs, std::span<float> outputs) {
    auto& team = engine::core::allCoreTeam();
    // Guaranteed 1T == 6T == 12T == 18T bit-exact, 0 heap allocations, Darwin FutexBarrier sync:
    team.parallelForDeterministic(
        inputs.size(),
        [&](size_t idx) {
            outputs[idx] = inputs[idx] * 1.25f + 0.5f; // Strictly disjoint write slot
        },
        /*maxThreads=*/0u, // 0 = auto topology
        engine::core::ExecutionTier::AllCores);
}
```

---

## 8. Cold vs. Warm NVMe Streaming, GPU Clock Warmup & Metal 3/4 PSO Ceilings

### 8.1 Choosing the Right Apple Silicon Streaming Path (`TextureStreamPool.hpp` & `ResourceStreamEngine.hpp`)

| Streaming Path | Best Use Case | Measured M5 Max Speed | Staging Buffer Cost | Critical Alignment / Lifecycle Rule |
| --- | --- | --- | --- | --- |
| **Zero-Copy Linear UMA (`.orst` Raw)** | Ultra-fast UI atlases, LUTs, uncompressed world tiles | **`8.00 µs`** (64 MiB Round-1; Round-2 gate **`< 5.0 µs`**) | **`0.00 MiB`** | Must be **`64 KiB` aligned** (`kOrraPakDefaultPageAlign = 65536` = 4 × 16 KiB ARM64 pages) |
| **40C GPU-Direct `.orgt` (RGBA8 / ASTC 4×4)** | Primary warm open-world high-mip streaming (`16×16` tiled lossless; `ASTC 4×4` = **`16 MiB` VRAM** for 4×2K = `4×` smaller!) | Round-2 gate **`> 2.0×` `.orst` LZ4** (**`> 98+ GB/s`**) | **`0.00 MiB`** (`releaseTransientStaging()` → `0 B` for ASTC) | Compute decode requires `ShaderRead \| ShaderWrite` (disables lossless DCC); `Astc4x4Raw` keeps `ShaderRead` only |
| **18C Striped `.orst` LZ4 / LZFSE** | Warm UMA or Cold NVMe (`F_NOCACHE`) multi-stripe texture streaming | Warm: **`49.04 / 38.28 GB/s`** · Cold NVMe: **`21.17 / 20.66 GB/s`** | Reusable Shared UMA staging | Compressed stripes & `F_NOCACHE` `pread` chunks MUST be **`4 KiB` aligned** (`alignUp(bytes, 4096)`) |
| **`MTLIOCommandQueue` Direct NVMe→Private** | Hardware async background texture uploads | **`33.98 GB/s`** raw / **`6.72`** LZ4 / **`4.49`** LZFSE (**`11×–56.6×` UE 5.9**) | `0` CPU blit copy | Keep `MTLIOCompressionContext` buffers live until `MTLIOFlushAndDestroyCompressionContext()` |
| **In-Place `OCF1` CoreFile Mount** | Meshes, skeletons, `StaticTileBlob`s, animation clips | **`3.51 µs / 16 KiB`** (`10,917 MB/s` CRC32C, **`71.2×` UE 5.9**) | `56 B/file` | Call `mountMappedBatchZeroCopy` if reader will be destroyed; RO POD mount borrows reader mapping |

### 8.2 Three Real Apple Silicon Metal Driver Ceilings You Must Account For

1. **M5 Max 389 MHz Deep-Idle Compute Clock (`StreamingGpuDirectBench.mm:720-723`):** On Apple Silicon, `MTLBlitCommandEncoder` traffic alone does **not** ramp the 40-core GPU out of its 389 MHz deep-idle sleep state. Always issue a brief scratch compute dispatch before benchmarking `.orgt` GPU-direct decompression or GPU streaming bandwidth, or your first readings will under-report true throughput by 3×–4×!
2. **Metal 3 `MTLBinaryArchive` (`13.8 µs` p50) & Metal 4 `MTL4Compiler` XPC Service Boot (`StreamingEngineTest.mm:1838-1840, 1951`):**
   - Warm `MTLBinaryArchive` PSO lookup hits **`13.8 µs` p50 / `73.0 µs` p99** (vs. `~8,000 µs` on AIR compiler miss — **580× faster**).
   - On Metal 4 (`MTL4Archive` + per-Super-core `MTL4Compiler` pool), the very first PSO compile pays a **one-time process-wide XPC compiler service boot**. Pre-warm 1 unrelated dummy PSO variant during engine splash/init so steady-state `prewarmBatchComputeAsync` (64 PSOs across 6 Super cores) hits full speed with **`0.00 µs`** main-thread stalls (served via Tier-0 fallback until `PsoState::Resident`).
3. **`AGXMetal` Driver `operator new` Interposition (`ClusterLodDagTest.mm:984`):** Apple's `AGXMetal` driver internally routes Metal encoder setup (`[cmd computeCommandEncoder]`, `[enc setBuffer:]`) through global `operator new`. Place C++ zero-allocation assertions strictly around CPU simulation/culling/packing scopes — never around Objective-C Metal encoder calls!

### 8.3 Hardware-Adaptive Streaming Profile (`StreamHardwareProfile::detect(gpu)`)

OrraMetal automatically scales streaming pools to the host Mac without bloating low-memory laptops:
- **`< 64 GiB` Unified RAM:** `highMipPool = 128 MiB`, `expandedHighMip = 256 MiB`, `assetHeap = 64 MiB`, `frameIo = 32 MiB/frame`.
- **`≥ 64 GiB` UMA (e.g., 128 GiB M5 Max):** `highMipPool = 256 MiB`, `expandedHighMip = clamp(recommendedWorkingSet/32, 256 MiB, 2 GiB)`, `assetHeap = 128 MiB`, `frameIo = 64 MiB/frame`, `maxLoadsPerFrame = clamp(cores*2, 16, 64)`, `maxConcurrentCompiles = clamp(cores, 8, 32)`, `maxAssetMountsPerFrame = clamp(cores*4, 16, 128)`.

### 8.4 Proper Cold-NVMe + 40C GPU-Direct `.orgt` Warmup & Zero-Staging Benchmark Discipline

When benchmarking NVMe or Metal 4 PSO streaming on Apple M5 Max, follow the exact warmup & alignment discipline enforced by `tests/StreamingGpuDirectBench.mm` and `tests/StreamingEngineTest.mm`:

```objc++
#include "Engine/Streaming/TextureStreamPool.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"

using namespace engine::streaming;

void prepareM5MaxStreamingAndPsoWarmup(
    id<MTLDevice> device,
    id<MTLCommandQueue> queue,
    TextureStreamPool& texPool,
    ShaderPipelineStreamer& psoStreamer,
    id<MTLComputePipelineState> scratchRampPso) {

    // 1. Detect adaptive UMA budgets (<64 GiB vs >=64 GiB M5 Max):
    const StreamHardwareProfile hw = StreamHardwareProfile::detect(device);
    (void)hw;

    // 2. Attach macOS 15+ MTLResidencySet to queue so placement-heap textures never page-fault:
    texPool.attachResidencySetToQueue(queue);

    // 3. Wake M5 Max 40-core GPU out of 389 MHz deep idle (MTLBlit alone does NOT ramp clocks!):
    @autoreleasepool {
        id<MTLCommandBuffer> rampCmd = [queue commandBuffer];
        id<MTLComputeCommandEncoder> enc = [rampCmd computeCommandEncoder];
        [enc setComputePipelineState:scratchRampPso];
        [enc dispatchThreads:MTLSizeMake(65536, 1, 1) threadsPerThreadgroup:MTLSizeMake(256, 1, 1)];
        [enc endEncoding];
        [rampCmd commit];
        [rampCmd waitUntilCompleted];
    }

    // 4. Pay one-time Metal 4 MTL4Compiler XPC daemon boot with 1 unrelated dummy PSO variant
    //    before running steady-state prewarmBatchComputeAsync across 64 production PSOs:
    //    (After burst ASTC loads, call texPool.releaseTransientStaging() -> drops staging to 0.00 MiB!)
    (void)psoStreamer;
}
```

---

## 9. Perfetto Chrome Trace (`Profiler.hpp`) & Xcode Metal Capture Triage Workflows

### 9.1 Zero-Allocation ARM64 `cntvct_el0` Instrumentation & Perfetto Export (`ui.perfetto.dev`)

`engine::telemetry::Profiler` reads ARM64 `cntvct_el0` directly (`2.32 ns/scope`, 0 syscalls, 0 mutexes, 0 heap allocs) and exports unified multi-process Chrome Trace JSON ready to drag straight into `https://ui.perfetto.dev`:
- **`pid = 1` (`OrraMetal CPU`):** Per-thread slices (`ph: "X"`) labeled with `ScopedProfilerThread` names.
- **`pid = 2` (`OrraMetal GPU`):** Metal GPU pass timestamps (`recordGpuPass`) per command queue.
- **`pid = 3` (`Causal EffectBus`):** Cross-domain typed `fx::Effect` causal chains (`traceEffect`) showing exact tick, entity handle, and pass/fail status!

```cpp
#include "Engine/Telemetry/Profiler.hpp"

using namespace engine::telemetry;

void instrumentFrameAndExportPerfettoTrace(
    Profiler& profiler,
    uint64_t gpuStartNs,
    uint64_t gpuEndNs,
    double gpuPassDurationNs) {

    // 1. Bind worker thread once (demand-allocates 512 KiB alignas(128) ThreadRing):
    ScopedProfilerThread threadScope(profiler, "MainGameThread_Super0");

    {
        ORRA_PROFILE_SCOPE_CAT(profiler, "PhysicsStep120Hz", "Physics");
        // ... run ParallelPhysicsWorld::step() ...
    }

    // 2. Record Metal command-buffer GPU timestamps (GPUStartTime / GPUEndTime -> ns):
    profiler.recordGpuPass("CheckerboardTAA_HiZSSR_HairOIT", gpuStartNs, gpuEndNs, /*queueIndex=*/0u);

    // 3. Classify pass against M5 Max roofline (CPU ridge 5.86 FLOP/B, GPU ridge 54.95 FLOP/B):
    profiler.recordRoofline(
        "ClusteredPBR_4K_512Lights",
        /*flops=*/4.8e10,
        /*bytesMoved=*/1.12e9,  // 42.8 FLOP/B < 54.95 -> Classified MemoryBound!
        gpuPassDurationNs,
        /*isGpu=*/true);

    // 4. Compute p50/p95/p99 and % of 60 Hz (16.67 ms) / 120 Hz (8.33 ms) budget:
    const ScopeStats stats = profiler.computeScopeStats(/*beginTicks=*/0u, /*endTicks=*/UINT64_MAX);
    (void)stats;

    // 5. Export unified CPU + GPU + Causal EffectBus trace for https://ui.perfetto.dev:
    auto writeRes = profiler.exportChromeTraceJson("Saved/Traces/m5max_frame_capture.json");
    (void)writeRes;
}
```

### 9.2 Step-by-Step Xcode Metal Capture & Metal System Trace Checklist

1. **Serialize Heavy Captures on Mac:** Always launch unattended Metal profiling runs through `Tools/orra lock -- ...` so no competing build or editor instance pollutes GPU clocks or thermal headroom.
2. **Capture One Representative Frame in Xcode:** Run with `METAL_CAPTURE_ENABLED=1`, capture via Xcode GPU Frame Capture, and open **Counters → Apple M5 Max GPU**.
3. **Check the Three Roofline Ratios First:**
   - **DRAM Bandwidth Utilization (`> 75%` of 546 GB/s):** Inspect **Render Passes → Load/Store Actions** for any accidental `MTLLoadActionLoad` / `MTLStoreActionStore` on single-pass depth/MSAA targets that should be `MTLStorageModeMemoryless`, or `RGBA16F` targets convertible to `RG11B10F`/`R16F`/`RG8Snorm`.
   - **Shader Occupancy / Register Spilling (`> 0` bytes spilled):** Inspect threadgroup memory (`<= 32 KiB`) and ensure function constants specialize out unused shader branches (just like `CameraOptics.metal` and `ProceduralPlacement.metal`).
   - **GPU Timeline Bubbles (`> 5%` idle gaps between passes):** Inspect `RenderGraph` fence dependencies and eliminate CPU-side `[cmdBuf waitUntilCompleted]` syncs inside the render loop (keep `ProceduralPlacement` readbacks double-buffered!).

---

## 10. Four Ready-to-Drop `ORRA_CONFIG_OVERRIDES` Performance-Tier JSON Packs

Every key, value type, valid range, enum string, and cross-field constraint below (`probe_grid_x/y % 2^(num_cascades-1) == 0`, `vrs_tile_size_px == 16`, `4x >= 2x`, `min_scale <= max_scale`, `vsm_physical_pages_x * y < 65535`) is **100% verified against disk `fromConfig()` readers**. Drop any folder below into `ORRA_CONFIG_OVERRIDES=/path/to/Profiles/<TierName>` to switch tiers with zero code recompilation!

### Pack A: `Ultra4K60` — Flagship Apple M5 Max 4K 60 FPS + Apple XDR 1,600-Nit EDR

```jsonc
// Profiles/Ultra4K60/Core/engine_config.json
{
  "schema_version": 1,
  "streaming_heap_bytes": 33554432,
  "enable_parallel": true,
  "defrag_copy_budget_bytes": 131072,
  "physics_rigid_hz": 120,
  "combat_hz": 120,
  "animation_ik_hz": 60
}

// Profiles/Ultra4K60/Core/all_core_runtime_config.json
{
  "schema_version": 1,
  "default_execution_tier": "auto",
  "barrier_spin_us": 20,
  "join_spin_us": 40,
  "worker_spin_us": 200
}

// Profiles/Ultra4K60/Streaming/resource_stream_engine_config.json
{
  "schema_version": 1,
  "asset_heap_bytes": 134217728,
  "texture_pool": {
    "high_mip_pool_bytes": 268435456,
    "max_io_bytes_per_frame": 67108864,
    "max_loads_per_frame": 32
  },
  "shader_streamer": {
    "max_concurrent_compiles": 18,
    "max_submits_per_tick": 16,
    "auto_populate_archive": true
  },
  "frame_budget": {
    "max_asset_heap_bytes": 134217728,
    "max_texture_io_bytes_per_frame": 67108864,
    "max_texture_loads_per_frame": 16,
    "defrag_bytes_per_frame": 262144
  }
}

// Profiles/Ultra4K60/Render/TAA/checkerboard_taa_config.json
{
  "schema_version": 1,
  "drs": {
    "target_frame_ms": 13.5,
    "min_scale": 0.75,
    "max_scale": 1.0,
    "alignment_multiple": 16
  }
}

// Profiles/Ultra4K60/Render/Lighting/radiance_cascades_config.json
{
  "schema_version": 1,
  "probe_grid_x": 128,
  "probe_grid_y": 128,
  "num_cascades": 5,
  "enable_bilinear_fix": true,
  "enable_multi_bounce": true
}

// Profiles/Ultra4K60/Render/Lighting/restir_gi_config.json
{
  "schema_version": 1,
  "buffer_width": 640,
  "buffer_height": 360,
  "initial_candidates": 32,
  "spatial_neighbors": 4,
  "enable_visibility_pass": true,
  "enable_unbiased_mis": true
}

// Profiles/Ultra4K60/Render/Lighting/soft_cached_shadows_config.json
{
  "schema_version": 1,
  "vsm_physical_pages_x": 8,
  "vsm_physical_pages_y": 8,
  "pcss_blocker_samples": 16,
  "pcss_pcf_samples": 24,
  "fom_harmonics": 4
}

// Profiles/Ultra4K60/Render/Visuals/hybrid_reflections_config.json
{
  "schema_version": 1,
  "default_enabled": true,
  "half_res_mode": true,
  "enable_hardware_rt": true,
  "enable_virtual_hit_reprojection": true,
  "max_ssr_steps": 32,
  "atrous_iterations": 2
}

// Profiles/Ultra4K60/Render/WaveOptics/glint_polarized_vrs_config.json
{
  "schema_version": 1,
  "vrs_tile_size_px": 16,
  "vrs_coc_2x_threshold_px": 4.0,
  "vrs_coc_4x_threshold_px": 8.0,
  "vrs_motion_2x_threshold_px": 6.0,
  "vrs_motion_4x_threshold_px": 14.0,
  "vrs_enable_metal_rate_map": true
}

// Profiles/Ultra4K60/Color/hdr_display_and_grading_config.json
{
  "schema_version": 1,
  "default_display_target": "apple_xdr_edr",
  "default_tonemapper": "aces_2_0",
  "xdr_peak_nits": 1600.0,
  "enable_aces_rgc_pre_grade": true,
  "enable_3d_lut": true
}
```

### Pack B: `Competitive120Hz` — Locked 120 Hz Low-Latency Combat (`8.33 ms` Frame Ceiling)

```jsonc
// Profiles/Competitive120Hz/Core/all_core_runtime_config.json
{
  "schema_version": 1,
  "default_execution_tier": "super_cluster",
  "barrier_spin_us": 15,
  "join_spin_us": 25
}

// Profiles/Competitive120Hz/Physics/Rigid/parallel_solver_config.json
{
  "schema_version": 1,
  "velocity_iterations": 8,
  "enable_sleeping": true,
  "enable_parallel": true
}

// Profiles/Competitive120Hz/Render/TAA/checkerboard_taa_config.json
{
  "schema_version": 1,
  "drs": {
    "target_frame_ms": 6.8,
    "min_scale": 0.667,
    "max_scale": 1.0,
    "down_hysteresis_frames": 1,
    "up_hysteresis_frames": 12
  }
}

// Profiles/Competitive120Hz/Render/Lighting/radiance_cascades_config.json
{
  "schema_version": 1,
  "probe_grid_x": 64,
  "probe_grid_y": 64,
  "num_cascades": 4,
  "enable_bilinear_fix": true
}

// Profiles/Competitive120Hz/Render/Lighting/restir_gi_config.json
{
  "schema_version": 1,
  "buffer_width": 480,
  "buffer_height": 270,
  "initial_candidates": 16,
  "spatial_neighbors": 2
}

// Profiles/Competitive120Hz/Render/Lighting/soft_cached_shadows_config.json
{
  "schema_version": 1,
  "pcss_blocker_samples": 8,
  "pcss_pcf_samples": 12,
  "fom_harmonics": 2
}

// Profiles/Competitive120Hz/Render/Visuals/hybrid_reflections_config.json
{
  "schema_version": 1,
  "half_res_mode": true,
  "max_ssr_steps": 16,
  "atrous_iterations": 1,
  "roughness_cutoff": 0.40
}

// Profiles/Competitive120Hz/Render/Visuals/gtao_and_temporal_visuals_config.json
{
  "schema_version": 1,
  "half_res_gtao": true,
  "gtao_slices": 2,
  "gtao_steps_per_side": 2,
  "contact_shadow_steps": 3,
  "froxel_dim_x": 96,
  "froxel_dim_y": 54,
  "froxel_dim_z": 48
}

// Profiles/Competitive120Hz/Render/WaveOptics/glint_polarized_vrs_config.json
{
  "schema_version": 1,
  "vrs_tile_size_px": 16,
  "vrs_coc_2x_threshold_px": 2.5,
  "vrs_coc_4x_threshold_px": 5.5,
  "vrs_motion_2x_threshold_px": 4.0,
  "vrs_motion_4x_threshold_px": 9.0,
  "vrs_enable_metal_rate_map": true
}

// Profiles/Competitive120Hz/World/Clouds/nubis_clouds_config.json
{
  "schema_version": 1,
  "max_far_steps": 24,
  "enable_temporal": true
}

// Profiles/Competitive120Hz/World/cluster_lod_dag_config.json
{
  "schema_version": 1,
  "default_error_threshold_px": 1.5,
  "shadow_pass_error_bias": 3.5,
  "gi_pass_error_bias": 5.0
}
```

### Pack C: `LowMemory8GiB` — Entry 8 GiB Unified-Memory Apple Silicon Macs

```jsonc
// Profiles/LowMemory8GiB/Core/engine_config.json
{
  "schema_version": 1,
  "streaming_heap_bytes": 8388608,
  "defrag_copy_budget_bytes": 65536
}

// Profiles/LowMemory8GiB/Core/memory_config.json
{
  "schema_version": 1,
  "default_arena_capacity_bytes": 2097152,
  "default_relocatable_heap_bytes": 33554432
}

// Profiles/LowMemory8GiB/Streaming/texture_stream_pool_config.json
{
  "schema_version": 1,
  "tail_heap_bytes": 16777216,
  "high_mip_pool_bytes": 67108864,
  "max_io_bytes_per_frame": 16777216,
  "max_loads_per_frame": 8
}

// Profiles/LowMemory8GiB/Streaming/resource_stream_engine_config.json
{
  "schema_version": 1,
  "asset_heap_bytes": 33554432,
  "decode_scratch_bytes": 4194304,
  "texture_pool": {
    "tail_heap_bytes": 16777216,
    "high_mip_pool_bytes": 67108864,
    "max_io_bytes_per_frame": 16777216,
    "max_loads_per_frame": 8
  },
  "frame_budget": {
    "max_asset_heap_bytes": 33554432,
    "max_asset_bytes_per_frame": 4194304,
    "max_texture_io_bytes_per_frame": 16777216,
    "max_texture_loads_per_frame": 4
  }
}

// Profiles/LowMemory8GiB/Render/PBR/clustered_pbr_config.json
{
  "schema_version": 1,
  "max_lights": 512,
  "max_lights_per_cluster": 64
}

// Profiles/LowMemory8GiB/Render/Lighting/radiance_cascades_config.json
{
  "schema_version": 1,
  "probe_grid_x": 64,
  "probe_grid_y": 64,
  "num_cascades": 4
}

// Profiles/LowMemory8GiB/Render/Lighting/restir_gi_config.json
{
  "schema_version": 1,
  "buffer_width": 320,
  "buffer_height": 180,
  "max_lights": 16384,
  "initial_candidates": 16
}

// Profiles/LowMemory8GiB/Render/Lighting/soft_cached_shadows_config.json
{
  "schema_version": 1,
  "vsm_physical_pages_x": 4,
  "vsm_physical_pages_y": 4,
  "transmissive_map_dim": 128,
  "fom_map_dim": 128,
  "fom_harmonics": 2
}

// Profiles/LowMemory8GiB/Render/Visuals/hybrid_reflections_config.json
{
  "schema_version": 1,
  "half_res_mode": true,
  "max_missed_ray_fraction": 0.25,
  "max_ssr_steps": 16,
  "atrous_iterations": 1
}

// Profiles/LowMemory8GiB/World/cluster_lod_dag_config.json
{
  "schema_version": 1,
  "max_visible_draws": 16384,
  "max_worklist_capacity": 16384,
  "default_error_threshold_px": 1.75
}
```

### Pack D: `HeroCinematicCapture` — Uncompromised Native 4K Film / Trailer / Comparison Capture

```jsonc
// Profiles/HeroCinematicCapture/Streaming/resource_stream_engine_config.json
{
  "schema_version": 1,
  "asset_heap_bytes": 268435456,
  "texture_pool": {
    "high_mip_pool_bytes": 1073741824,
    "max_io_bytes_per_frame": 134217728,
    "max_loads_per_frame": 64
  },
  "frame_budget": {
    "max_asset_heap_bytes": 268435456,
    "max_texture_io_bytes_per_frame": 134217728,
    "max_texture_loads_per_frame": 32
  }
}

// Profiles/HeroCinematicCapture/Render/TAA/checkerboard_taa_config.json
{
  "schema_version": 1,
  "drs": {
    "target_frame_ms": 16.667,
    "min_scale": 1.0,
    "max_scale": 1.0
  },
  "film_grain_strength": 0.0
}

// Profiles/HeroCinematicCapture/Render/Lighting/radiance_cascades_config.json
{
  "schema_version": 1,
  "probe_grid_x": 256,
  "probe_grid_y": 256,
  "num_cascades": 5,
  "enable_bilinear_fix": true,
  "enable_multi_bounce": true
}

// Profiles/HeroCinematicCapture/Render/Lighting/restir_gi_config.json
{
  "schema_version": 1,
  "buffer_width": 1280,
  "buffer_height": 720,
  "initial_candidates": 64,
  "spatial_neighbors": 6,
  "enable_visibility_pass": true,
  "enable_unbiased_mis": true
}

// Profiles/HeroCinematicCapture/Render/Lighting/soft_cached_shadows_config.json
{
  "schema_version": 1,
  "vsm_physical_pages_x": 16,
  "vsm_physical_pages_y": 16,
  "pcss_blocker_samples": 32,
  "pcss_pcf_samples": 48,
  "transmissive_map_dim": 512,
  "fom_map_dim": 512,
  "fom_harmonics": 4
}

// Profiles/HeroCinematicCapture/Render/Visuals/hybrid_reflections_config.json
{
  "schema_version": 1,
  "half_res_mode": false,
  "enable_hardware_rt": true,
  "enable_virtual_hit_reprojection": true,
  "max_ssr_steps": 64,
  "atrous_iterations": 3
}

// Profiles/HeroCinematicCapture/Render/Visuals/gtao_and_temporal_visuals_config.json
{
  "schema_version": 1,
  "half_res_gtao": false,
  "gtao_slices": 4,
  "gtao_steps_per_side": 5,
  "contact_shadow_steps": 8
}

// Profiles/HeroCinematicCapture/Render/Visuals/aaa_shading_models_config.json
{
  "schema_version": 1,
  "sss_tap_radius": 11
}

// Profiles/HeroCinematicCapture/Render/WaveOptics/glint_polarized_vrs_config.json
{
  "schema_version": 1,
  "screen_width": 3840,
  "screen_height": 2160,
  "rt_width": 1920,
  "rt_height": 1080,
  "rt_max_bounces": 4,
  "vrs_tile_size_px": 16,
  "vrs_enable_metal_rate_map": false
}

// Profiles/HeroCinematicCapture/World/Clouds/nubis_clouds_config.json
{
  "schema_version": 1,
  "max_far_steps": 96,
  "force_full_eval": true
}

// Profiles/HeroCinematicCapture/World/cluster_lod_dag_config.json
{
  "schema_version": 1,
  "default_error_threshold_px": 0.5,
  "main_pass_error_bias": 0.5,
  "shadow_pass_error_bias": 1.0
}

// Profiles/HeroCinematicCapture/Camera/physical_lens_config.json
{
  "schema_version": 1,
  "sensor": { "format": "full_frame_36x24", "shutter_readout_mode": "global" },
  "optics": { "aperture_fstop": 2.0, "shutter_angle_deg": 180.0, "frame_rate_fps": 60.0 }
}

// Profiles/HeroCinematicCapture/Color/hdr_display_and_grading_config.json
{
  "schema_version": 1,
  "default_display_target": "apple_xdr_edr",
  "default_tonemapper": "aces_2_0",
  "xdr_peak_nits": 1600.0,
  "enable_aces_rgc_pre_grade": true,
  "enable_3d_lut": true
}
```

---

## 11. Continuous Performance & Memory Regression Gate Commands

Run heavy Metal benchmarks **serially** on macOS via `Tools/serial-unreal.py` (never concurrently across subagents or terminals — concurrent GPU jobs invalidate latency medians and trigger swap pressure):

```sh
# 1. Verify all 195 mirrored configs (157 Engine + 38 Game) & zero Engine->Game boundary leaks:
Tools/orra mirror --include-tests

# 2. Run the 19-subsystem >= 10x memory audit serially (CPU + Metal VRAM vs UE 5.9 4.18 GiB):
ORRA_FREE_GIB=8 Tools/orra lock -- ./Saved/OrraMetal/EngineMemoryAuditTest

# 3. Run the Apple M5 Max cold/warm NVMe + 40C GPU-Direct .orgt streaming benchmark serially:
ORRA_FREE_GIB=8 Tools/orra lock -- ./Saved/OrraMetal/StreamingGpuDirectBench

# 4. Run 1T..18T rigid physics scaling & bitwise determinism verification serially:
Tools/orra lock -- ./Saved/OrraMetal/JoltPhysicsUpgradeTest
```

---

## 12. Master 24-Config Performance & Memory Tuning Reference (Verified Bounds & Constraints)

Use this verified constraint table whenever crafting custom studio `ORRA_CONFIG_OVERRIDES` performance tiers (every key, range, and cross-field rule checked directly against `fromConfig()` readers on disk):

| Config Module (`Engine/Config/...`) | Critical Performance / Memory Keys | Default | Valid Range & Cross-Field Invariant |
| --- | --- | --- | --- |
| `Core/engine_config.json` | `streaming_heap_bytes`, `defrag_copy_budget_bytes`, `physics_rigid_hz` | `16 MiB`, `64 KiB`, `120` | `[64 KiB..4 GiB]`, `[0..64 MiB]`, `[1..1000]` |
| `Core/all_core_runtime_config.json` | `default_execution_tier`, `barrier_spin_us`, `join_spin_us`, `worker_spin_us` | `"auto"`, `20`, `40`, `200` | `"auto" \| "super_cluster" \| "all_cores"`; spin `>= 0` |
| `Core/memory_config.json` | `default_arena_capacity_bytes`, `default_relocatable_heap_bytes`, `max_allocation_alignment_bytes` | `4 MiB`, `64 MiB`, `16384` | Alignment **must be Power-of-Two** `>= 16` |
| `Streaming/texture_stream_pool_config.json` | `tail_heap_bytes`, `high_mip_pool_bytes`, `max_io_bytes_per_frame`, `hysteresis_frames`, `retire_delay_frames` | `32 MiB`, `128 MiB`, `32 MiB`, `24`, `2` | `retire_delay_frames [1..16]`; `eviction_hysteresis_margin [0..1]` |
| `Streaming/shader_pipeline_streamer_config.json` | `max_concurrent_compiles`, `max_submits_per_tick`, `auto_populate_archive` | `16`, `8`, `true` | `[1..128]`, `[1..128]` |
| `Streaming/resource_stream_engine_config.json` | `asset_heap_bytes`, `decode_scratch_bytes`, `frame_budget.defrag_bytes_per_frame` | `64 MiB`, `8 MiB`, `256 KiB` | Embeds nested `texture_pool`, `shader_streamer`, `frame_budget` |
| `Render/Graph/render_graph_config.json` | `enable_dead_pass_culling`, `enable_heap_aliasing`, `enable_memoryless_promotion`, `min_heap_alignment_bytes` | `true`, `true`, `true`, `65536` | `[256..16 MiB]` |
| `Render/TAA/checkerboard_taa_config.json` | `drs.target_frame_ms`, `drs.min_scale`, `drs.max_scale`, `drs.alignment_multiple` | `13.5`, `0.667`, `1.0`, `16` | **`min_scale <= max_scale`** (`[0.25..1.0]`); 120 Hz uses `6.8 ms` |
| `Render/PBR/clustered_pbr_config.json` | `cluster_dim_x/y/z`, `max_lights`, `max_lights_per_cluster` | `16/9/24`, `1024`, `128` | `max_lights [1..1024]`, `max_lights_per_cluster [1..128]` |
| `Render/PostProcess/post_process_config.json` | `composite.tone_mapper_mode`, `composite.color_space_mode`, `composite.edr_headroom` | `0` (`AgX`), `0` (`Rec709`), `1.0` | **Integer enum:** `0=AgX, 1=ACES2`; `color_space_mode [0..2]` |
| `Render/Lighting/radiance_cascades_config.json` | `probe_grid_x/y`, `num_cascades`, `multi_bounce_gain` | `128/128`, `5`, `0.85` | **`probe_grid_x/y % (1 << (num_cascades - 1)) == 0`**; gain `[0..0.98]` |
| `Render/Lighting/restir_gi_config.json` | `buffer_width/height`, `max_lights`, `initial_candidates`, `spatial_neighbors` | `640/360`, `100000`, `32`, `4` | `max_lights [1..131072]`, `candidates [1..128]`, `neighbors [0..8]` |
| `Render/Lighting/soft_cached_shadows_config.json` | `vsm_physical_pages_x/y`, `pcss_blocker/pcf_samples`, `fom_harmonics` | `8/8`, `16/24`, `4` | **`x * y < 65535`**; `fom_harmonics [2..4]` |
| `Render/Visuals/hybrid_reflections_config.json` | `half_res_mode`, `max_ssr_steps`, `atrous_iterations`, `max_missed_ray_fraction` | `true`, `32`, `2`, `0.5` | `steps [1..1024]`, `atrous [0..32]` |
| `Render/Visuals/gtao_and_temporal_visuals_config.json` | `half_res_gtao`, `gtao_slices`, `gtao_steps_per_side`, `froxel_dim_x/y/z` | `true`, `2`, `3`, `128/72/64` | `slices/steps [1..64]` |
| `Render/Visuals/aaa_shading_models_config.json` | `sss_tap_radius`, `enable_burley_sss`, `enable_marschner_hair` | `7`, `true`, `true` | `sss_tap_radius [1..64]` |
| `Render/WaveOptics/glint_polarized_vrs_config.json` | `vrs_tile_size_px`, `vrs_coc_2x/4x_threshold_px`, `vrs_motion_2x/4x_threshold_px` | `16`, `4.0/8.0`, `6.0/14.0` | **`vrs_tile_size_px` FIXED `16` ONLY!**; **`4x >= 2x`**; `min_trans < max_trans` |
| `World/Clouds/nubis_clouds_config.json` | `max_far_steps`, `enable_temporal`, `force_full_eval` | `48`, `true`, `false` | `max_far_steps [4..256]` |
| `World/cluster_lod_dag_config.json` | `default_error_threshold_px`, `main/shadow/gi_pass_error_bias`, `max_visible_draws` | `1.0`, `1.0/2.5/4.0`, `65536` | `min_monotonic_error_ratio [1.001..32]`, `group_min <= group_max` |
| `Camera/physical_lens_config.json` | `sensor.format`, `sensor.shutter_readout_mode`, `optics.frame_rate_fps` | `"full_frame_36x24"`, `"global"`, `60.0` | `shutter_readout_mode`: `"global" \| "rolling"` |
| `Color/hdr_display_and_grading_config.json` | `default_display_target`, `default_tonemapper`, `xdr_peak_nits`, `max_cube_lut_dim` | `"apple_xdr_edr"`, `"aces_2_0"`, `1600.0`, `256` | **String enum:** `"aces_2_0" \| "agx" \| "khronos_pbr_neutral" \| "none"` |
| `Physics/Rigid/parallel_solver_config.json` | `velocity_iterations`, `large_island_body_threshold`, `max_worker_threads`, `enable_sleeping` | `10`, `48`, `0` (`auto`), `true` | `velocity_iterations [1..128]`; `max_worker_threads [0..256]` |
| `Telemetry/profiler_config.json` | `per_thread_samples`, `gpu_ring_capacity`, `hardware_spec.peak_memory_bandwidth_gbs` | `16384`, `2048`, `546.0` | Demand-allocated `512 KiB/bound thread` |
| `Render/Visibility/gpu_visibility_config.json` | `max_instances`, `hiz_width/height`, `enable_icb` | `65536`, `512/256`, `true` | Single shared ICB saves `~76 MiB` vs dual 64K ICBs |

---

## 13. Worked Apple M5 Max Roofline Case Studies (Memory-Bound vs. Compute-Bound)

Use `Profiler::recordRoofline` against M5 Max's two hardware ridge points (**CPU `5.86 FLOP/B`**, **GPU `54.95 FLOP/B`**) to decide whether a hot pass needs **smaller data layouts** (memory-bound) or **fewer math ops / lower iteration counts** (compute-bound):

| Real OrraMetal Pass | Domain | Approx. Bytes Moved | Operational Intensity (`FLOP/B`) | Regime vs. M5 Max Ridge | Highest-Leverage Optimization Lever |
| --- | --- | ---: | ---: | --- | --- |
| **`SubstrateMaterial` 65K Batch** | 18C CPU / 40C GPU | `192 B/surf` (`12.6 MB`) | `~1.8 FLOP/B` | **Memory-Bound** (`< 5.86` / `< 54.95`) | Packing `GpuMaterialRecord` to **`64 B`** (16× smaller than UE 5.9) directly multiplied throughput by DRAM savings |
| **`ParallelPhysicsWorld` 12T (`PyramidScene`)** | 12C CPU (`6S+6P`) | `1,280 B` `ManifoldBatch4` (10 lines) | `~4.4 FLOP/B` | **L2 / Memory-Bound** | Isotropic fast path eliminated 42 128-bit vector loads/batch/iter; `128 B` alignment killed false sharing (`5.60×` Jolt!) |
| **`ProceduralPlacement` Mega-Kernel** | 40C GPU (`16×16` SRAM) | `~3.5 KiB` TG SRAM (0 B DRAM masks) | `~22 FLOP/B` | **Memory-Bound → SRAM-Resident** | Keeping exclusion & microclimate inside on-chip SRAM beat Decima's `250 µs` target in **`101.2 µs` median** |
| **`CheckerboardTAA` + HiZ-SSR + Hair OIT (4K)** | 40C GPU (TBDR) | `R16F` depth + `RG8Snorm` hair + `64 B` tile K-buf | `~18 FLOP/B` | **DRAM Bandwidth-Bound** | Cutting history depth `32→16b` & hair motion `64→16b` + `MTLStorageModeMemoryless` MSAA yielded **`1.065 ms` @ 4K** |
| **`ClusteredPBR` (4K, 512 Lights)** | 40C GPU | `~1.1 MiB` SLC-resident light grid | `~42–58 FLOP/B` | **Near Ridge (`54.95 FLOP/B`)** | Both compact `RG11B10F` output AND reduced froxel light overlap (`max_lights_per_cluster: 128`) pay off simultaneously |
| **`NeuralRadianceCache` (32×32 FP16 MLP)** | 40C GPU | `111.375 KiB` model (100% L2/SLC hit) | `> 75 FLOP/B` | **Compute / Tensor-Bound** | FP16 matrix multiply throughput governs speed (`< 0.25 ms` train, `< 0.30 ms` infer @ `640×360`) |

---

## 14. Side-by-Side Comparison Matrix Across All 4 `ORRA_CONFIG_OVERRIDES` Tiers

| Performance Dimension | Pack A: `Ultra4K60` | Pack B: `Competitive120Hz` | Pack C: `LowMemory8GiB` | Pack D: `HeroCinematicCapture` |
| --- | --- | --- | --- | --- |
| **Display Frame Target / DRS Budget** | `60 Hz` (`13.5 ms` DRS target) | `120 Hz` (`6.8 ms` DRS target) | `60 Hz` (`13.5 ms`, aggressive scale) | `60 / 24 Hz` (Locked `1.0×` Native 4K) |
| **DRS Min / Max Scale** | `0.75 – 1.00` | `0.667 – 1.00` | `0.667 – 1.00` | **`1.00 – 1.00` (Locked)** |
| **CPU `ExecutionTier`** | `"auto"` (6S / 18C) | `"super_cluster"` (Low-Latency 6S) | `"auto"` | `"auto"` / `"all_cores"` |
| **High-Mip Texture Pool / Asset Heap** | `256 MiB` / `128 MiB` | `128–256 MiB` / `64–128 MiB` | **`64 MiB` / `32 MiB`** | **`1,024 MiB` / `256 MiB`** |
| **RadianceCascades Grid / Cascades** | `128×128` / `5` (`128%16==0`) | `64×64` / `4` (`64%8==0`) | `64×64` / `4` (`64%8==0`) | **`256×256` / `5` (`256%16==0`)** |
| **ReSTIR GI Buffer / Candidates** | `640×360` / `32` (`4` spatial) | `480×270` / `16` (`2` spatial) | `320×180` / `16` (`16K` lights) | **`1280×720` / `64` (`6` spatial)** |
| **VSM Physical Pool / PCSS PCF** | `8×8` / `24` (`4`-harm FOM) | `8×8` / `12` (`2`-harm FOM) | `4×4` / `16` (`128²`, `2`-harm) | **`16×16` / `48` (`512²`, `4`-harm)** |
| **Reflections & XeGTAO Resolution** | Half-Res (`32` SSR, `2` à-trous) | Half-Res (`16` SSR, `1` à-trous) | Half-Res (`0.25` missed-ray cap) | **Full-Res (`64` SSR, `3` à-trous)** |
| **Hardware Metal VRS (`MTLRasterizationRateMap`)** | ON (`4/8 px` CoC, `6/14 px` mot) | ON Aggressive (`2.5/5.5`, `4/9`) | ON | **OFF (100% `1×1` Native Shading)** |
| **Nubis Clouds Far Steps / Temporal** | `48` steps, Temporal ON | `24` steps, Temporal ON | `32–48` steps, Temporal ON | **`96` steps, `force_full_eval: true`** |
| **ClusterLodDag Screen Error Bias** | `1.0 px` (`2.5×` Shad / `4.0×` GI) | `1.5 px` (`3.5×` Shad / `5.0×` GI) | `1.75 px` (`16K` max draws) | **`0.5 px` (`0.5×` Main / `1.0×` Shad)** |
| **Target Display ODT** | Apple XDR 1,600-nit EDR (`ACES 2.0`) | Apple XDR / Low-Latency SDR | Apple XDR / sRGB | Apple XDR 1,600-nit EDR (`ACES 2.0`) |

---

## 15. Reproducing the `EngineMemoryAuditTest` Methodology for Studio Subsystems

Every studio-authored gameplay or rendering module should ship with a matching automated CPU + Metal VRAM audit using the exact instrumentation pattern from `OrraMetal/tests/EngineMemoryAuditTest.mm` (global `operator new` `malloc_size(p)` tracking + macOS `task_vm_info::phys_footprint` + `[gpuDevice currentAllocatedSize]` scoped deltas):

```objc++
#import <Metal/Metal.h>
#include <mach/mach.h>
#include <malloc/malloc.h>
#include <atomic>
#include <cstdio>

namespace studio::audit {

// 1. Exact Metal GPU allocation delta isolated via @autoreleasepool + command-queue drain:
inline void drainMetalQueue(id<MTLCommandQueue> queue) {
    @autoreleasepool {
        id<MTLCommandBuffer> cb = [queue commandBuffer];
        [cb commit];
        [cb waitUntilCompleted];
    }
}

struct GpuVramScopeDelta {
    uint64_t beforeBytes = 0u;
    uint64_t afterBytes  = 0u;
    int64_t  deltaBytes  = 0;
};

template <class SetupAndRunFn>
GpuVramScopeDelta measureMetalVramDelta(
    id<MTLDevice> device,
    id<MTLCommandQueue> queue,
    SetupAndRunFn&& fn) {
    drainMetalQueue(queue);
    GpuVramScopeDelta out{};
    out.beforeBytes = uint64_t([device currentAllocatedSize]);
    @autoreleasepool {
        fn();
        drainMetalQueue(queue);
        out.afterBytes = uint64_t([device currentAllocatedSize]);
    }
    out.deltaBytes = int64_t(out.afterBytes) - int64_t(out.beforeBytes);
    return out;
}

// 2. Exact macOS physical memory footprint (matches Activity Monitor & Xcode Memory Gauge):
inline uint64_t queryProcessPhysFootprintBytes() noexcept {
    task_vm_info_data_t vmInfo{};
    mach_msg_type_number_t count = TASK_VM_INFO_COUNT;
    if (task_info(mach_task_self(), TASK_VM_INFO, reinterpret_cast<task_info_t>(&vmInfo), &count) == KERN_SUCCESS) {
        return uint64_t(vmInfo.phys_footprint);
    }
    return 0u;
}

// 3. Enforce >= 10x efficiency CI gate against a studio reference baseline:
inline bool enforceTenXMemoryGate(
    const char* subsystemName,
    uint64_t orraCpuBytes, uint64_t orraGpuBytes,
    uint64_t baselineCpuBytes, uint64_t baselineGpuBytes) {
    const bool cpuOk = (baselineCpuBytes == 0u) || (orraCpuBytes * 10u <= baselineCpuBytes);
    const bool gpuOk = (baselineGpuBytes == 0u) || (orraGpuBytes * 10u <= baselineGpuBytes);
    const bool totOk = ((orraCpuBytes + orraGpuBytes) * 10u <= (baselineCpuBytes + baselineGpuBytes));
    std::fprintf(stderr, "[Audit] %-24s CPU=%.2f MiB (ratio %.1fx) GPU=%.2f MiB (ratio %.1fx) -> %s\n",
                 subsystemName,
                 double(orraCpuBytes) / (1024.0 * 1024.0),
                 orraCpuBytes ? double(baselineCpuBytes) / double(orraCpuBytes) : 999.0,
                 double(orraGpuBytes) / (1024.0 * 1024.0),
                 orraGpuBytes ? double(baselineGpuBytes) / double(orraGpuBytes) : 999.0,
                 (cpuOk && gpuOk && totOk) ? "PASS" : "FAIL");
    return cpuOk && gpuOk && totOk;
}

} // namespace studio::audit
```

### 15.1 Zero-Allocation Hot-Path Guard Rule (Respecting `AGXMetal` Interposition)

When wrapping a CPU simulation step in a zero-allocation assertion (e.g., verifying `0` scalar `new` calls across all 12 locomotion phases, `SystemScheduler::stepFrame`, `AnimGraphInstance::evaluate`, `FullBodyIKSolver::solve`, or `SpatialAudioEngine::renderBlock`):
- **DO** assert `allocCountAfter - allocCountBefore == 0` around pure C++ simulation, ECS, physics, AI, animation, rigging, audio RT, and `CookBundleView::open` scopes.
- **DO NOT** assert zero global `operator new` calls around Metal Objective-C encoder calls (`[queue commandBuffer]`, `[cmd computeCommandEncoder]`, `[enc setBuffer:]`), because Apple's `AGXMetal` driver internally routes ObjC/C++ encoder bookkeeping through global `operator new` (`ClusterLodDagTest.mm:984`). Instead, verify GPU steady-state zero-allocations via `[device currentAllocatedSize]` staying flat (`deltaBytes == 0`) across frames `N..N+100`!

### 15.2 Quick-Triage Memory & Latency Target Cheatsheet (60 Hz vs. 120 Hz)

| Budget Metric | 60 FPS Target (`Ultra4K60`) | 120 FPS Target (`Competitive120Hz`) | Hard Red-Line Action Trigger |
| --- | ---: | ---: | --- |
| **Total Frame Wall Time** | `16.67 ms` | `8.33 ms` | Trigger Perfetto Chrome trace (`pid=1/2/3`) |
| **GPU DRS Target (`drs.target_frame_ms`)** | **`13.50 ms`** | **`6.80 ms`** | Inspect Xcode Metal DRAM BW & overdraw counters |
| **Total Main + Worker CPU Sim** | `<= 3.50 ms` | `<= 2.20 ms` | Audit domain rates (`AI 20 Hz`, `Fluids 30 Hz`, `Destruction 0 Hz`) |
| **RT Audio Block (`256` @ 48 kHz)** | `<= 0.10 ms` (`13 µs` typ.) | `<= 0.10 ms` | Verify `0` allocs & lock-free command ring in `SpatialAudioEngine` |
| **Per-Frame Heap Allocations (CPU)** | **`0` allocs** | **`0` allocs** | Move scratch buffers into `Arena` or pre-sized `Workspace` structs |
| **Streaming Main-Thread Tick** | `<= 0.50 µs` (`0.21 µs` typ.) | `<= 0.50 µs` | Verify O(1) safe-zone margin & avoid sync `MTLIO` waits |
| **Auto-Save Main-Thread Handoff** | `<= 50 µs` (`captureCowSnapshot`) | `<= 50 µs` | Never serialize/compress on game thread — use `beginAsyncAutoSave` |
| **Aggregate Engine Memory vs. UE 5.9** | **`<= 428 MiB`** (`>= 10×` less) | **`<= 428 MiB`** (`>= 10×` less) | Run `EngineMemoryAuditTest` serially via `Tools/serial-unreal.py` |

### 15.3 Automated Studio CI Roofline & RenderGraph Regression Gate Snippet

Drop this automated regression check into your nightly M5 Max soak test (launched serially via `Tools/serial-unreal.py`) to catch silent TBDR aliasing regressions, bandwidth blowouts, or frame-budget drift before they reach shipping builds:

```cpp
#include "Engine/Telemetry/Profiler.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"
#include <cstdio>

namespace studio::ci {

struct FramePerformanceGateThresholds {
    double maxCpuFrameP95Ms        = 3.50;   // 60 Hz CPU simulation ceiling
    double maxGpuFrameP95Ms        = 13.50;  // Matches CheckerboardTAA PID DRS target
    double minRdgVramSavedPct      = 55.0;   // Matches EngineMemoryAuditTest hard gate (66.7% measured)
    uint32_t minMemorylessTargets  = 1u;     // Ensures single-pass MSAA/depth stay on tile SRAM
    double maxCowAutoSaveHandoffUs = 50.0;   // Matches streaming_world_delta_store_config.json
};

inline bool validateFramePerformanceGates(
    const engine::telemetry::Profiler& profiler,
    const engine::render::graph::CompileReport& rdgReport,
    double measuredGpuP95Ms,
    double measuredCowHandoffUs,
    const FramePerformanceGateThresholds& gate = {}) {

    const auto cpuStats = profiler.computeScopeStats(/*beginTicks=*/0u, /*endTicks=*/UINT64_MAX);
    const double cpuP95Ms = double(cpuStats.p95Ns) / 1.0e6;

    const bool cpuOk  = cpuP95Ms <= gate.maxCpuFrameP95Ms;
    const bool gpuOk  = measuredGpuP95Ms <= gate.maxGpuFrameP95Ms;
    const bool rdgOk  = (rdgReport.peakVramSavedPercent >= gate.minRdgVramSavedPct) &&
                        (rdgReport.memorylessCount >= gate.minMemorylessTargets);
    const bool cowOk  = measuredCowHandoffUs <= gate.maxCowAutoSaveHandoffUs;

    std::fprintf(stderr,
        "[PerfGate] CPU_p95=%.3fms (%s) | GPU_p95=%.3fms (%s) | RDG_saved=%.1f%% memless=%u (%s) | CoW=%.2fus (%s)\n",
        cpuP95Ms, cpuOk ? "OK" : "FAIL",
        measuredGpuP95Ms, gpuOk ? "OK" : "FAIL",
        rdgReport.peakVramSavedPercent, rdgReport.memorylessCount, rdgOk ? "OK" : "FAIL",
        measuredCowHandoffUs, cowOk ? "OK" : "FAIL");

    return cpuOk && gpuOk && rdgOk && cowOk;
}

} // namespace studio::ci
```

### 15.4 Hardware Counter Signals in Xcode Metal System Trace

| Xcode Metal Counter | Healthy M5 Max Range | Red-Flag Diagnostic & Direct Cookbook Fix |
| --- | --- | --- |
| **Memory Bandwidth Read + Write** | `< 380 GB/s` (`< 70%` of 546 GB/s) | Above `420 GB/s`: audit `recommendedLoadAction`/`StoreAction`, convert `RGBA16F → RG11B10F`, enable half-res XeGTAO/Reflections (§6) |
| **ALU Utilization** | `45%–85%` on compute passes | `< 20%` with high BW: memory-bound — shrink struct stride (`64 B` material, `16 B` thermo, `32 B` APIC particle) |
| **Threadgroup Memory Usage** | `<= 24 KiB` / threadgroup | `> 24 KiB` throttles occupancy across 40 cores — keep SRAM tiles compact (`3.5–21.5 KiB`) |
| **Buffer/Texture Aliasing Wait Stalls** | `< 2%` GPU timeline | Excessive `MTLFence` serialization: review `RenderGraph` pass order so non-aliased compute passes overlap raster passes |
| **Shader Compiler Spills** | `0 B` spilled | Register pressure spilling to device memory: split uber-kernel via Metal `[[function_constant(N)]]` specialization |
