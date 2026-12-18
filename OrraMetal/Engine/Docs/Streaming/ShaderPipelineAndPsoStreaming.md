# OrraMetal Shader Pipeline & PSO Streaming Reference Manual

> **Primary Headers:** [`Engine/Streaming/ShaderPipelineStreamer.hpp`](../../Streaming/ShaderPipelineStreamer.hpp) (`2,119` lines — deterministic 128-bit `PsoKey`, 68 B/PSO Hot/Cold SoA cache, Metal 3 `MTLBinaryArchive`, Metal 4 `MTL4Archive` + multi-compiler pool, zero-hitch Tier-0 → Tier-1 async compilation, live `.metallib` hot-reload) · [`Engine/Streaming/ResidentPrograms.hpp`](../../Streaming/ResidentPrograms.hpp) (`66` lines — synchronous Tier-0 resident compute-pipeline setup wrapper)
>
> **Error & Orchestrator Integration:**
> - [`Engine/Streaming/AssetBundlePack.hpp`](../../Streaming/AssetBundlePack.hpp) (`StreamError` taxonomy)
> - [`Engine/Streaming/ResourceStreamEngine.hpp`](../../Streaming/ResourceStreamEngine.hpp) (spatial zone PSO manifests, `ShaderBundleReadyEvent`, `tick()` pump)
>
> **Mirrored Config:** [`Engine/Config/Streaming/shader_pipeline_streamer_config.json`](../../Config/Streaming/shader_pipeline_streamer_config.json) (`Streaming/ShaderPipelineStreamer`, `schema_version = 1`)
>
> **Verification & M5 Max Roofline Suite:** [`tests/StreamingEngineTest.mm`](../../../tests/StreamingEngineTest.mm) (Suite 3 lines `751–971` + Suite 5 Bench 3 lines `1787–1963`)
>
> **Namespace:** `engine::streaming`

---

## Table of Contents

1. [Architecture Overview & Zero-Hitch Invariants](#1-architecture-overview--zero-hitch-invariants)
2. [Deterministic 128-Bit `PsoKey`, Hardware Hashing & Canonical Specialization](#2-deterministic-128-bit-psokey-hardware-hashing--canonical-specialization)
3. [Hot/Cold SoA Memory Layout (`68 B/PSO`) & Lock-Free Hot Lookups (`4.0 ns` / `15.4 ns`)](#3-hotcold-soa-memory-layout-68-bpso--lock-free-hot-lookups-40-ns--154-ns)
4. [Tier-0 Fallback → Tier-1 Async Promotion Lifecycle (`0.00 µs` Main-Thread Stall)](#4-tier-0-fallback--tier-1-async-promotion-lifecycle-000-s-main-thread-stall)
5. [Metal 3 `MTLBinaryArchive` Harvesting, Strict Verification & Atomic Serialization](#5-metal-3-mtlbinaryarchive-harvesting-strict-verification--atomic-serialization)
6. [Metal 4 `MTL4Archive`, `MTL4PipelineDataSetSerializer` & 6-Compiler Pool (macOS 26+)](#6-metal-4-mtl4archive-mtl4pipelinedatasetserializer--6-compiler-pool-macos-26)
7. [Apple `AGXMetalG17X` Kernel Mach-IPC `~10.4 µs` Floor & Production Batching](#7-apple-agxmetalg17x-kernel-mach-ipc-104-s-floor--production-batching)
8. [Zero-Hitch `.metallib` Hot-Reload & Spatial Zone Manifests](#8-zero-hitch-metallib-hot-reload--spatial-zone-manifests)
9. [Function-Constant Specialization Engineering Patterns](#9-function-constant-specialization-engineering-patterns)
10. [Configuration Reference, Telemetry & Complete API Surface](#10-configuration-reference-telemetry--complete-api-surface)
11. [Production Metal 3 & Metal 4 Warm-Up & Hot-Reload Recipes](#11-production-metal-3--metal-4-warm-up--hot-reload-recipes)
12. [Apple M5 Max Benchmarks, Charts & Troubleshooting Playbook](#12-apple-m5-max-benchmarks-charts--troubleshooting-playbook)

---

## 1. Architecture Overview & Zero-Hitch Invariants

Runtime GPU Pipeline State Object (PSO) compilation is the leading cause of 5–45 ms frame-time hitches in modern titles. `ShaderPipelineStreamer` eliminates gameplay shader hitches on Apple Silicon (M5 Max: 18 CPU cores, 6 Super cores, Metal 3 & Metal 4) while cutting per-PSO metadata overhead to **`68 bytes/PSO` (`14.1×` leaner than Unreal Engine 5.9's `~960 B/PSO` `FShaderPipelineCache`)**.

Five foundational invariants define `ShaderPipelineStreamer`:

1. **`0.00 µs` Main-Thread Stall for Tier-1 Variants:** Material and spatial-zone PSO specializations compile off-thread across all available CPU cores (`device.shouldMaximizeConcurrentCompilation = YES`), while `resolveCompute()` / `resolveRender()` transparently serves a pre-warmed **Tier-0 fallback PSO** (`PsoState::Fallback`) until atomic promotion to `PsoState::Resident`.
2. **Deterministic 128-Bit Deduplication:** Identical descriptors — even when `FunctionConstantSpec` entries are passed in arbitrary order — hash to the identical 128-bit `PsoKey` with zero heap allocations (`<= 32` constants) and deduplicate in O(1) via `engine::core::FlatHashMap<PsoKey, PsoHandle, PsoKeyHash>`.
3. **Zero-Allocation Hot Lookup & Zero-Atomic Idle Pump:**
   - Precomputed key lookup (`findResidentComputeByKey`) executes in **`4.0 ns`** (1 `FlatHashMap` probe + 1 `24 B` `ComputeHotSlot` read, zero locks, zero ObjC calls).
   - Full descriptor lookup (`getOrRequestComputePso`) executes in **`15.4 ns`**.
   - Idle per-frame pump (`tick()`) short-circuits in **`< 1 ns`** with **zero atomic loads and zero mutex acquisitions** (`asyncSubmittedCount == asyncDrainedCount && pendingQueue.empty() && unnotifiedZoneCount == 0u`).
4. **Strict Binary Archive Discipline (Metal 3 & Metal 4):** Supports offline harvesting (`addComputeToArchive` / `addRenderToArchive` / `bakeAndSaveMtl4Archive`), strict verification (`MTLPipelineOptionFailOnBinaryArchiveMiss` returning `StreamError::BinaryArchiveMiss`), deferred runtime auto-population (`kHotFlagNeedsArchiveBake` flushed off gameplay frames during `saveBinaryArchive`), and crash-safe `.tmp` + `std::rename()` serialization.
5. **Non-Disruptive Studio Hot-Reload:** `reloadLibrary()` swaps the `MTLLibrary`, replaces the binary archive with a fresh `OrraHotReloadBinaryArchive` to prevent stale `gpuarchiver` collisions, keeps every live PSO rendering valid pixels while recompiling asynchronously, and atomically swaps in the updated machine code without hitching a single frame.

```mermaid
flowchart LR
    subgraph Offline["Offline / Cook-Time Binary Harvesting"]
        AIR[".metallib / Metal Source\n(AIR Bitcode)"]
        M3Bake["Metal 3 Baker\naddCompute/RenderToArchive()\nsaveBinaryArchive(.binarchive)"]
        M4Bake["Metal 4 Baker (macOS 26+)\nbakeAndSaveMtl4Archive()\n18C MTL4PipelineDataSetSerializer"]
    end

    subgraph Streamer["ShaderPipelineStreamer (engine::streaming)"]
        Key["KeyHasher128 + Stack Sort\nDeterministic 128-bit PsoKey\n(0 allocs <= 32 constants)"]
        Map["FlatHashMap<PsoKey, PsoHandle>\nARM64 __crc32cd Hash"]
        Hot["ComputeHotSlot[] (24 B/slot)\n5.33 slots / 128 B Cache Line"]
        Cold["ComputeColdMeta[] (20 B)\n+ Packed Const Pool (12 B/const)\n+ Interned NSString*"]
        Queue["Priority Pending Queue\n+ AsyncMailbox (Shared Ptr)"]
        M4Pool["Persistent MTL4Compiler Pool\n(2..6 Super-Core Compilers)"]
    end

    subgraph Runtime["Frame Render & Compute Paths"]
        T0["Tier-0 Uber / Fallback PSOs\n(Boot Synchronous Archive Hit)"]
        T1["Tier-1 Specialized PSOs\n(Async Off-Thread Promotion)"]
        Enc["MTLCompute / MTLRender Encoder\nresolveCompute() < 2 ns\n0.00 us Main-Thread Stall"]
    end

    AIR --> M3Bake --> Streamer
    AIR --> M4Bake --> M4Pool
    Key --> Map --> Hot
    Hot -. "Cold rebuild / hot-reload only" .-> Cold
    Cold --> Queue --> T1
    M4Pool --> T1
    M3Bake --> T0
    T0 --> Enc
    T1 --> Enc
```

---

## 2. Deterministic 128-Bit `PsoKey`, Hardware Hashing & Canonical Specialization

### 2.1 `PsoKey` & Hardware ARM64 `PsoKeyHash`

Defined in `ShaderPipelineStreamer.hpp:39-58`, every compute and render pipeline descriptor maps to an exact 128-bit digest (`PsoKey{ uint64_t lo, uint64_t hi }`):

- **Hash Table Probe (`PsoKeyHash`):** On Apple Silicon (`__ARM_FEATURE_CRC32 && __ARM_ACLE`), `PsoKeyHash` folds `k.lo` and `k.hi` in **two single-cycle ARMv8 hardware CRC32C instructions**:
  ```cpp
  uint32_t h = __crc32cd( 0x9e3779b9u, k.lo );
  h = __crc32cd( h, k.hi );
  return size_t( h );
  ```
  Non-ARM platforms fall back to a 64-bit SplitMix64 avalanche mixer.
- **`KeyHasher128` Mixing Engine (`ShaderPipelineStreamer.hpp:250-349`):**
  - Seeds: `lo = 0x9e3779b97f4a7c15ULL`, `hi = 0xbf58476d1ce4e5b9ULL`.
  - Each `mixU64(v)` executes a 128-bit integer multiply (`__uint128_t(lo ^ v) * 0x9e3779b97f4a7c15ULL`) cross-folding low and high 64-bit lanes.
  - `mixBytes(p, n)` hashes length `n`, consumes 8-byte aligned words via `memcpy`, and uses **inline constant-size 4/2/1-byte tail loads** specifically engineered to generate **zero `_memcpy` PLT stub calls** on short shader function names.
  - `finish()` performs two final independent 128-bit multiplies (`0x27d4eb2f165667c5ULL` / `0xd3a2646cfd7046c5ULL`) and cross-XORs both halves to guarantee full 128-bit avalanche.

### 2.2 Canonical Zero-Allocation Constant Sorting (`mixConstants`)

Metal function constants are identified by `[[function_constant(index)]]`, so `{ (0, true), (1, 42u) }` and `{ (1, 42u), (0, true) }` compile to the exact same GPU shader binary. `KeyHasher128::mixConstants()` canonicalizes constant order by ascending `c.index`:

| Constant Count `n` | Sorting Strategy | Heap Allocations |
| :---: | --- | :---: |
| `0` | Mix `0`, return immediately | `0` |
| `1` | Mix `specs[0]` directly | `0` |
| `2` | Single branch compare `specs[0].index <= specs[1].index` (fast path for 2-constant variants!) | `0` |
| `3 .. 32` | Stack-allocated `uint8_t order[32]` insertion sort — **zero `malloc`, zero `memset`** | `0` |
| `> 32` | `std::vector<uint32_t> order(n)` + `std::sort` | `1` (rare) |

Each constant mixes two 64-bit words: `((uint64_t(c.index) << 32) | (uint64_t(uint16_t(c.dataType)) << 16) | uint64_t(c.byteSize & 0xFFFFu))` and `c.rawValue`.

### 2.3 Exact Key Inputs (`computeKey` vs `renderKey`)

| Descriptor | Domain Tag | Hashed Fields (Exact Order) |
| --- | :---: | --- |
| `ComputePsoDesc` (`computeKey`) | `0xC04907E1u` | `libraryName`, `functionName`, canonical `constants`, `maxTotalThreadsPerThreadgroup`, bitfield `(supportIndirectCommandBuffers << 0) \| (threadGroupSizeIsMultipleOfExecutionWidth << 1)`. |
| `RenderPsoDesc` (`renderKey`) | `0x2E4DE201u` | `libraryName`, `vertexFunction`, `fragmentFunction`, canonical `vertexConstants`, canonical `fragmentConstants`, `colorAttachments.size()`, per-attachment `{pixelFormat, packed(blendingEnabled, srcRgb, dstRgb, rgbOp, srcAlpha, dstAlpha, alphaOp, writeMask)}`, `depthPixelFormat`, `stencilPixelFormat`, `rasterSampleCount \| (supportIndirectCommandBuffers << 32)`. |

### 2.4 `FunctionConstantSpec` Helpers (`ShaderPipelineStreamer.hpp:78-120`)

All values are stored type-punning-safe via `std::memcpy(&s.rawValue, &v, sizeof(v))` inside a 64-bit little-endian lane:

| Factory Method | `MTLDataType` | `byteSize` | C++ Input Type |
| --- | --- | :---: | --- |
| `FunctionConstantSpec::makeBool(idx, v)` | `MTLDataTypeBool` | `1` | `bool` (`uint8_t` `0` or `1`) |
| `FunctionConstantSpec::makeUInt(idx, v)` | `MTLDataTypeUInt` | `4` | `uint32_t` |
| `FunctionConstantSpec::makeInt(idx, v)` | `MTLDataTypeInt` | `4` | `int32_t` |
| `FunctionConstantSpec::makeFloat(idx, v)` | `MTLDataTypeFloat` | `4` | `float` |

*(Note: `constPoolMeta` packs `(c.index << 16) | uint16_t(c.dataType)` into `uint32_t`, supporting constant indices `0..65535` and any `MTLDataType` whose value fits in `<= 8` bytes via `constPoolValues`.)*

---

## 3. Hot/Cold SoA Memory Layout (`68 B/PSO`) & Lock-Free Hot Lookups (`4.0 ns` / `15.4 ns`)

Unreal Engine 5.9's `FShaderPipelineCache` stores ~960 bytes per cached pipeline across scattered heap strings, descriptors, and `TMap` nodes (`~250 ns` lookup). OrraMetal splits compute PSO storage into **cache-line-aligned Hot and Cold SoA arrays** with a packed constant pool and interned `NSString*` table (`ShaderPipelineStreamer.hpp:357-455`).

### 3.1 Exact Memory Byte Layout (`24 B` Hot + `20 B` Cold + `12 B/const` = `68 B/PSO`)

```text
ComputeHotSlot (sizeof == 24 bytes — 5.33 slots per 128-byte Apple Silicon L1 cache line!)
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x00: id<MTLComputePipelineState> pipeline (8-byte ARC ptr)    |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x08: uint32_t fallbackIdx (UINT32_MAX if none)                |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x0C: uint32_t generation (bumped on reloadLibrary!)           |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x10: uint16_t libraryGen      |0x12: PsoState |0x13: flags    |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x14: [4 bytes tail struct padding to 8-byte pointer align]    |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+

ComputeColdMeta (sizeof == 20 bytes — untouched during frame draw/dispatch resolution!)
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x00: uint32_t constOffset (start index in constPool arrays)   |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x04: uint32_t maxThreads (maxTotalThreadsPerThreadgroup)      |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x08: float priority                                           |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x0C: uint16_t constCount      |0x0E: uint16_t libId           |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x10: uint16_t fnNameId        |0x12: descFlags|0x13: reserved |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+

Packed SoA Constant Pool (12 bytes per FunctionConstantSpec — 2.7x leaner than 32 B struct!)
  constPoolValues[constOffset + k] : uint64_t rawValue  (8 bytes)
  constPoolMeta[constOffset + k]   : uint32_t (index << 16) | uint16_t(MTLDataType)  (4 bytes)

Total Per-Compute-PSO Metadata Budget (computeHot + computeCold + constPool):
  0 constants: 24 + 20 +  0 = 44 bytes/PSO
  1 constant : 24 + 20 + 12 = 56 bytes/PSO
  2 constants: 24 + 20 + 24 = 68 bytes/PSO   <-- Measured benchmark case (14.1x < UE 5.9 960 B!)
  4 constants: 24 + 20 + 48 = 92 bytes/PSO
```

**Additional Zero-Churn Structures:**
- **String Interning (`internedNames` + `nameToId`):** Each unique Metal kernel function name is interned once into `InternedName{ std::string utf8, NSString* nsStr }`. Worker threads during Metal 3/4 batch hydration call `lookupCachedName()` and perform **zero `NSString` allocations**.
- **Reusable Main-Thread ObjC Descriptors:** `initialize()` allocates one `scratchConstantValues` (`MTLFunctionConstantValues`) and one `scratchComputeDesc` (`MTLComputePipelineDescriptor`), reset via `[cv reset]` / `[cpd reset]` on every synchronous Tier-0 compile, archive add, and async submission — eliminating Objective-C autorelease pool churn on hot main-thread paths.
- **Bitflags:**
  - `ComputeHotSlot::flags`: `kHotFlagNeedsArchiveBake = 1u << 0` (marks an async-compiled or unaffected hot-reload PSO for deferred `addComputePipelineFunctionsWithDescriptor:` during `saveBinaryArchive()`).
  - `ComputeColdMeta::descFlags`: `kComputeDescIndirect = 1u << 0` (`supportIndirectCommandBuffers`), `kComputeDescMultExecWidth = 1u << 1` (`threadGroupSizeIsMultipleOfExecutionWidth`).
- **Render Pipeline Storage (`RenderSlot`):** Render pipelines currently store an AoS `RenderSlot` containing `PsoKey`, `RenderPsoDesc` (inline strings + attachment vectors), `PsoHandle fallback`, `id<MTLRenderPipelineState> pipeline`, `PsoState`, `generation`, `libraryGeneration`, `priority`, and `needsArchiveBake` (tracked separately in `ShaderMemoryFootprint::totalMetaBytes` while `bytesPerComputePso` measures the SoA compute pool).

### 3.2 Lock-Free Hot Lookup Paths (`4.0 ns` Key / `15.4 ns` Desc / `< 2 ns` Handle)

| Lookup Method | Signature | Measured M5 Max Latency | Work Performed | Mutates State? |
| --- | --- | :---: | --- | :---: |
| **Handle Resolve** | `resolveCompute(PsoHandle h)` | **`< 2.0 ns`** | Bounds check + single 24 B `computeHot[h.index]` read (returns Resident, prior hot-reload PSO, or Tier-0 fallback). | Increments `fallbackServeCount` on fallback only |
| **Precomputed Key Lookup** | `findResidentComputeByKey(const PsoKey& k) const` | **`4.0 ns`** | 2-instruction ARM64 `__crc32cd` hash → 1 `FlatHashMap` probe → 1 `ComputeHotSlot` read. Returns `{pipeline, Resident}` or `{nil, state}`. | **`const noexcept`** (strictly read-only!) |
| **Full Descriptor Lookup / Auto-Queue** | `getOrRequestComputePso(const ComputePsoDesc& d, PsoHandle fallback = {}, float prio = 1.0f)` | **`15.4 ns`** (cache hit) | Zero-alloc `computeKey(d)` → `FlatHashMap` probe → `resolveCompute(*existing)`; if missing, calls `requestAsyncCompute(..., deferUntilPrefetch=false)` and serves fallback immediately! | Increments `dedupHitCount` or enqueues async miss |
| **Idle Frame Check** | `isIdleFast() const noexcept` | **`< 1.0 ns`** | Compares 3 main-thread integers/size (`asyncSubmittedCount == asyncDrainedCount && pendingQueue.empty() && unnotifiedZoneCount == 0u`). Zero atomics, zero mutexes! | `const noexcept` |

> **Thread-Safety Contract:** `ShaderPipelineStreamer` is designed for **single-owner main-thread orchestration** (`tick`, `registerLibrary`, `requestAsync*`, `compileTier0*`, `resolve*`, `reloadLibrary`), with **internal thread safety** between the main thread and Metal/GCD background compilation workers via the `std::shared_ptr<AsyncMailbox>` mutex + atomic counters (`completedCount`, `inFlight`, `alive`) and `prewarmBatchCompute*`'s internal `allCoreTeam()` fan-out. Do not call mutating methods concurrently from multiple game threads without external synchronization.

---

## 4. Tier-0 Fallback → Tier-1 Async Promotion Lifecycle (`0.00 µs` Main-Thread Stall)

### 4.1 Complete `PsoState` State Machine

```mermaid
stateDiagram-v2
    [*] --> Resident: compileTier0Compute/Render()\nSync Archive Hit (MTLPipelineOptionFailOnBinaryArchiveMiss)\nor Boot Cold Compile
    [*] --> Unloaded: requestAsyncCompute/Render(deferUntilPrefetch=true)\nSlot allocated with tier0Fallback; not yet queued
    [*] --> Fallback: requestAsyncCompute/Render(deferUntilPrefetch=false)\nPushed to pendingQueue; resolve() serves tier0Fallback immediately
    Unloaded --> Fallback: prefetchZone(zoneUuid, priority)\nor duplicate requestAsync(deferUntilPrefetch=false)\nPushed to pendingQueue
    Fallback --> Compiling: tick() pops highest priority job\n(inFlight < maxConcurrentCompiles && submitted < maxSubmits)\nsubmitAsyncCompile() launches Metal completionHandler
    Compiling --> Resident: tick() drains AsyncMailbox (generation matches)\nSwaps hot.pipeline = res.computePso\nSets kHotFlagNeedsArchiveBake if autoPopulateArchive
    Compiling --> Failed: Metal completionHandler returns nil\nor missing library/function in submitAsyncCompile()
    Compiling --> Compiling: Superseded by reloadLibrary()?\nStale completion (res.generation != hot.generation) silently discarded!
    Resident --> Fallback: reloadLibrary(name, newLib)\nBumps hot.generation, keeps OLD hot.pipeline live!\nPushes priority+100 job to pendingQueue
    Fallback --> Resident: Hot-reload async rebuild completes\nAtomically swaps to V2 pipeline!
    Resident --> [*]: shutdown()
    Failed --> [*]: shutdown()
```

### 4.2 Exact Resolution Semantics (`resolveCompute` & `resolveRender`)

Every draw or compute pass calls `resolveCompute(handle)` or `resolveRender(handle)` without ever blocking (`ShaderPipelineStreamer.hpp:1830-1864`):

1. **Invalid Handle Guard:** If `!handle`, wrong kind (`isRender` mismatch), or `index >= slots.size()`, returns `{ nil, PsoState::Failed }`.
2. **Fast Resident Hit:** If `s.state == PsoState::Resident && s.pipeline != nil`, returns `{ s.pipeline, PsoState::Resident }`.
3. **Hot-Reload Preservation Fallback:** If `s.pipeline != nil` (even though `s.state` is `Fallback` or `Compiling` because `reloadLibrary()` bumped generation and queued a rebuild), increments `stats.fallbackServeCount` and returns **`{ s.pipeline, PsoState::Fallback }`** — the previous compiled version of **that exact specialized shader** keeps running seamlessly!
4. **Tier-0 Uber Fallback:** Otherwise, if `s.fallbackIdx < computeHot.size()` (or `s.fallback` for render) has a non-nil `pipeline`, increments `stats.fallbackServeCount` and returns `{ fallbackSlot.pipeline, PsoState::Fallback }`.
5. **No Fallback Available:** Returns `{ nil, s.state }`. (Always pass a valid pre-warmed Tier-0 handle to `requestAsync*()` so production shaders never return `nil`.)

### 4.3 Priority Scheduling & Concurrency Pacing Inside `tick()`

`ShaderPipelineStreamer::tick(uint32_t overrideMaxSubmits = 0)` (`ShaderPipelineStreamer.hpp:1952-2058`) executes in four non-blocking phases:

1. **Zero-Atomic Idle Short-Circuit (`< 1 ns`):** Returns immediately if `asyncSubmittedCount == asyncDrainedCount && pendingQueue.empty() && unnotifiedZoneCount == 0u`.
2. **Wait-Free Check & Mailbox Drain:** Loads `pendingCompleted = mailbox->completedCount.load(acquire)`. Acquires `mailbox->mutex` **only** when `pendingCompleted > 0`, swaps `mailbox->completed` into pre-reserved `completedScratch`, zeroes `completedCount`, and applies completions whose `res.handle.generation == slot.generation`.
   - **Deferred Archive Baking Optimization:** Completed async PSOs are **NOT** added to `MTLBinaryArchive` inside `tick()` (which would invoke Apple's archiver on the gameplay frame!). Instead, `tick()` sets `kHotFlagNeedsArchiveBake` (compute) or `needsArchiveBake = true` (render), deferring the archive write until `saveBinaryArchive()` runs at a loading screen, zone pause, or shutdown!
3. **Priority-Sorted Submission:** Sorts `pendingQueue` ascending by `priority` (so the highest-priority job sits at `.back()` for O(1) `pop_back()`), and submits jobs via `submitAsyncCompile()` while `report.submittedThisTick < maxSubmits` (default `8`) and `mailbox->inFlight.load(acquire) < cfg.maxConcurrentCompiles` (default `16`).
4. **Zone Manifest Readiness Notification:** When `unnotifiedZoneCount > 0`, scans `zoneManifests` for manifests whose handles are all `PsoState::Resident`, flips `notifiedReady = true`, decrements `unnotifiedZoneCount`, and appends `zm.zoneUuid` to `report.newlyReadyZones` (which `ResourceStreamEngine` publishes as `ShaderBundleReadyEvent`).
5. **Stall Watermark:** Measures `tickUs` via `core::readHardwareCounter()` and updates `stats.maxMainThreadStallUs`.

---

## 5. Metal 3 `MTLBinaryArchive` Harvesting, Strict Verification & Atomic Serialization

### 5.1 Binary Archive Lifecycle

1. **Default Writable Archive at `initialize()`:** `initialize()` allocates an in-memory writable `MTLBinaryArchive` (`@"OrraShaderBinaryArchive"`, `bad.url = nil`) and caches `cachedArchiveArray = @[ binaryArchive ]` (avoiding per-compile ObjC `NSArray` allocations). It also enables `device.shouldMaximizeConcurrentCompilation = YES` (macOS 13.3+) whenever `cfg.maximizeConcurrentCompilation == true`.
2. **Mounting a Shipped Archive (`openBinaryArchive(const std::string& path)`):**
   - Takes **one parameter** (`path`). Checks `::access(path.c_str(), R_OK) == 0` first (failing cleanly with `StreamError::IoOpenFailed` if absent — allowing callers to fall back gracefully to the empty writable archive created by `initialize()`!).
   - Opens via `[device newBinaryArchiveWithDescriptor:bad error:&err]`, labels it `@"OrraPersistentBinaryArchive"`, updates `cachedArchiveArray`, and resets `archiveDirty = false`.
3. **Offline Harvesting (`addComputeToArchive` / `addRenderToArchive`):** Compiles pipeline functions directly into `binaryArchive` using `[binaryArchive addComputePipelineFunctionsWithDescriptor:cpd error:&err]` / `addRenderPipelineFunctionsWithDescriptor:` (with `attachArchive = false` on the descriptor) and marks `archiveDirty = true`.
4. **Strict Tier-0 Archive Hit Probe (`compileTier0Compute` / `compileTier0Render`):**
   - Attaches `cachedArchiveArray` to the Metal descriptor and probes `[device newComputePipelineStateWithDescriptor:cpd options:MTLPipelineOptionFailOnBinaryArchiveMiss reflection:nil error:&err]`.
   - **Hit:** Increments `stats.archiveHitCount`, records microsecond latency in `hitLatenciesUs`, and installs the PSO as `PsoState::Resident`.
   - **Miss:** Increments `stats.archiveMissCount`. If `requireArchiveHit == true` (production CI gate / negative control), immediately returns `StreamError::BinaryArchiveMiss`! Otherwise compiles cold with `MTLPipelineOptionNone`, records latency in `missLatenciesUs`, and if `cfg.autoPopulateArchive == true`, adds the pipeline to `binaryArchive` and sets `archiveDirty = true`.
5. **Crash-Safe Atomic Serialization (`saveBinaryArchive(const std::string& path)`):**
   - Flushes all resident slots flagged with `kHotFlagNeedsArchiveBake` / `needsArchiveBake` into `binaryArchive` via `recordIntoArchiveIfWritable()`.
   - Serializes via `[binaryArchive serializeToURL:tmpUrl error:&err]` to `path + ".tmp"`, then atomically replaces `path` via `std::rename(tmpPath.c_str(), path.c_str())` (unlinking `.tmp` on rename failure and returning `StreamError::IoWriteFailed`).

---

## 6. Metal 4 `MTL4Archive`, `MTL4PipelineDataSetSerializer` & 6-Compiler Pool (macOS 26+)

Guarded at compile time by `__MAC_OS_X_VERSION_MAX_ALLOWED >= 260000` and at runtime by `@available(macOS 26.0, *)`, `ShaderPipelineStreamer` exploits Metal 4's explicit compiler and binary dataset architecture to bypass `MTLFunction` AIR instantiation overhead on warm archive lookups and eliminate single-compiler serialization (`ShaderPipelineStreamer.hpp:776-793, 1055-1518`).

### 6.1 Metal 3 vs Metal 4 Hydration Decision Tree

```mermaid
flowchart TD
    Start["Need to Hydrate or Compile Metal PSOs"] --> Q1{"Target Role?"}
    Q1 -- "Boot Critical Uber / Fallback PSO" --> T0["compileTier0Compute / compileTier0Render\nSync MTLBinaryArchive probe\n(requireArchiveHit=true in CI / ship check)"]
    Q1 -- "Gameplay Material / Zone Variant\n(Must NEVER Stall Main Thread)" --> T1["requestAsyncCompute / requestAsyncRender\nSupply tier0Fallback, deferUntilPrefetch=true\nPrefetch via prefetchZone() + tick()"]
    Q1 -- "Loading Screen / Zone Prewarm Batch\n(Compute PSOs)" --> Q2{"Running on macOS 26+ (Metal 4)\nwith .mtl4archive Opened?"}
    Q2 -- "Yes" --> Q3{"Must Enforce Strict\nBinaryArchiveMiss on Miss?"}
    Q3 -- "Yes (Strict Hit Only)" --> M4Sync["prewarmBatchCompute(descs, true, true)\nUp to 12 AllCores calling\n[MTL4Archive newComputePipelineStateWithDescriptor:]"]
    Q3 -- "No (Best Throughput,\nAllow Miss Compile)" --> M4Async["prewarmBatchComputeAsync(descs, false, true)\nSuperCluster pinned to 2..6 persistent MTL4Compilers\n+ MTL4CompilerTaskOptions.lookupArchives"]
    Q2 -- "No (Metal 3 / macOS 13-25)" --> Q4{"Overlap IPC Across Super Cores?"}
    Q4 -- "Yes (Fastest Metal 3)" --> M3Async["prewarmBatchComputeAsync(descs, reqHit, false)\nSuperCluster parallel MTLFunction prep +\npipelined async completionHandlers"]
    Q4 -- "Sync Dynamic Work Stealing" --> M3Sync["prewarmBatchCompute(descs, reqHit, false)\nUp to 12 AllCores with reused ObjC descriptors"]
```

### 6.2 Offline Metal 4 Archive Baking (`bakeAndSaveMtl4Archive`)

1. Creates `MTL4PipelineDataSetSerializer` configured with `MTL4PipelineDataSetSerializerConfigurationCaptureBinaries`.
2. Creates an `id<MTL4Compiler>` (`@"OrraMetal4ArchiveBaker"`) with `compDesc.pipelineDataSetSerializer = serializer`.
3. Fans compilation of every `ComputePsoDesc` across **all 18 CPU cores** (`core::allCoreTeam().parallelForDeterministic(descs.size(), ...)`), building `MTL4LibraryFunctionDescriptor` → optional `MTL4SpecializedFunctionDescriptor` → `MTL4ComputePipelineDescriptor` inside per-item `@autoreleasepool` scopes.
4. Atomically flushes `[serializer serializeAsArchiveAndFlushToURL:tmpUrl error:&err]` to `path + ".tmp"` and `std::rename()`s into `path`.

### 6.3 Persistent Per-Super-Core `MTL4Compiler` Pool (`openMtl4Archive` & `ensureMtl4CompilerPool`)

- `openMtl4Archive(path)` loads `id<MTL4Archive>` via `[device newArchiveWithURL:url error:&err]`, configures reusable `MTL4CompilerTaskOptions` with `opts.lookupArchives = @[ arch ]`, and invokes `ensureMtl4CompilerPool()`.
- **Eliminating the Single-Compiler Mutex Convoy:** Submitting concurrent async compiles to a single `id<MTL4Compiler>` serializes on the compiler object's internal dispatch/mutex lock. `ensureMtl4CompilerPool()` therefore allocates `poolSize = clamp(core::cpuTopology().superCores, 2u, 6u)` (**6 persistent `id<MTL4Compiler>` objects on M5 Max**, labeled `@"OrraMtl4WorkerCompiler"`).
- During `prewarmBatchComputeAsync(descs, /*requireArchiveHit=*/false, /*preferMtl4Archive=*/true)`:
  - Workers run on `core::ExecutionTier::SuperCluster` (`nw = min(toHydrate.size(), mtl4CompilerPool.size())`).
  - Each worker pins to its own compiler `mtl4CompilerPool[workerIdx % nComp]`, reuses thread-local `MTL4LibraryFunctionDescriptor`, `MTL4SpecializedFunctionDescriptor`, `MTL4ComputePipelineDescriptor`, and `MTLFunctionConstantValues`, enters a `dispatch_group_t`, and fires `[comp newComputePipelineStateWithDescriptor:cpd compilerTaskOptions:taskOpts completionHandler:...]`.
  - Waits once at the end via `dispatch_group_wait(grp, DISPATCH_TIME_FOREVER)`, then registers all hydrated PSOs into `computeHot` / `computeCold` / `keyToHandle` on the caller thread.

> **Important Subtle Contract in `prewarmBatchComputeAsync` (`ShaderPipelineStreamer.hpp:1378`):**
> The Metal 4 `MTL4Compiler` async branch checks `if (preferMtl4Archive && mtl4ArchiveObj != nil && !requireArchiveHit)`. Because `MTL4CompilerTaskOptions.lookupArchives` does not reject archive misses the way Metal 3's `MTLPipelineOptionFailOnBinaryArchiveMiss` does, passing `requireArchiveHit == true` to `prewarmBatchComputeAsync()` intentionally falls through to the Metal 3 pipelined async path! To enforce strict archive hits on Metal 4 `MTL4Archive`, call `prewarmBatchCompute(descs, /*requireArchiveHit=*/true, /*preferMtl4Archive=*/true)`, which invokes `[arch newComputePipelineStateWithDescriptor:m4Cpd error:&aerr]` directly on the archive.

---

## 7. Apple `AGXMetalG17X` Kernel Mach-IPC `~10.4 µs` Floor & Production Batching

### 7.1 Anatomy of the `~10.4 µs` Apple Silicon Driver Floor

Even when 100% of GPU machine code is already precompiled inside a memory-mapped `MTLBinaryArchive` or `MTL4Archive` (zero LLVM/AIR compilation), hydrating a brand-new `id<MTLComputePipelineState>` or `id<MTLRenderPipelineState>` on Apple M5 Max (`AGXMetalG17X` kernel driver) requires:
1. Looking up the binary blob inside the archive and instantiating the Metal driver's pipeline wrapper object;
2. Issuing a **Mach-IPC / IOKit kernel call** into `AGXMetalG17X` to allocate GPU program instruction-cache memory, validate resource bindings/register counts, and register the executable GPU shader address with the GPU MMU.

On Apple M5 Max, this kernel Mach-IPC round-trip imposes an irreducible **~10.4 µs per PSO floor** when called synchronously on a single thread. Additionally, the **very first** `MTL4Compiler` invocation in a freshly launched process pays a one-time out-of-process XPC compiler daemon boot cost.

### 7.2 Four Engineering Strategies to Amortize and Bypass the `~10.4 µs` Floor

OrraMetal systematically engineers around both the `~10.4 µs` Mach-IPC floor and XPC boot latency:

1. **Never Hit the Driver Twice (`4.0 ns` / `15.4 ns` Lock-Free Resident Cache):** Once a PSO is hydrated, `findResidentComputeByKey()` (`4.0 ns`) and `getOrRequestComputePso()` (`15.4 ns`) return the cached `id<MTLComputePipelineState>` straight out of L1 cache — **`~2,600×` faster** than re-entering `AGXMetalG17X`.
2. **Prime the `MTL4Compiler` Pool XPC Connection at Boot (`StreamingEngineTest.mm:1841-1849, 1951-1954`):** Include one lightweight boot/warmup shader variant in your `.mtl4archive` and call `prewarmBatchComputeAsync(warmOne, false, true)` during application initialization so the XPC compiler service is warm before any level-load timing or gameplay prefetch occurs.
3. **Overlap Kernel IPC Across 6 Super Cores (`prewarmBatchComputeAsync` / `prewarmBatchCompute`):** Submitting 64 archive-cached PSOs across 6 persistent `MTL4Compiler`s or 12 `AllCores` threads overlaps Mach-IPC latency and driver descriptor validation concurrently across cores, cutting amortized wall time per PSO dramatically below single-threaded synchronous hydration.
4. **Lead-Time Spatial Prefetching (`ResourceStreamEngine` + `prefetchZone`):** Combining `prediction_lead_sec = 0.75 s` (`ResourceStreamEngine`) with `max_submits_per_tick = 8` and `max_concurrent_compiles = 16` spreads 64 PSOs across just 8 frames (`133 ms` at 60 fps) completely in the background while the player is still >100 meters outside the zone — yielding **`0.00 µs` main-thread stall** even if a variant misses the binary archive!

```mermaid
sequenceDiagram
    participant Main as Main Thread (Boot / Loading)
    participant Pool as SuperCluster (6 Super Cores)
    participant Comp as 6x Persistent MTL4Compilers
    participant AGX as AGXMetalG17X Kernel / XPC

    Note over Main,AGX: Step 1: One-Time Boot XPC Warmup (1 unrelated variant)
    Main->>Comp: prewarmBatchComputeAsync(warmupMtl4Desc, false, true)
    Comp->>AGX: Boot XPC compiler connection once at startup
    AGX-->>Main: Pool warm (0 XPC boot stalls during gameplay!)

    Note over Main,AGX: Step 2: Steady-State Batch Prewarm (64 Archive-Cached PSOs)
    Main->>Main: Pre-intern function names (0 worker NSString allocs)
    Main->>Pool: parallelForRangesDynamic(64, SuperCluster, nw=6)
    par 6 Pinned Compilers Overlap ~10.4 us Mach-IPC Floor
        Pool->>Comp: Worker 0 -> Compiler[0]: async newComputePipelineState(lookupArchives)
        Pool->>Comp: Worker 1 -> Compiler[1]: async newComputePipelineState(lookupArchives)
        Pool->>Comp: Workers 2..5 -> Compilers[2..5]: async newComputePipelineState(...)
        Comp->>AGX: Concurrent archive hits + Mach-IPC GPU program registration
        AGX-->>Comp: completionHandler -> outPsos[k] + dispatch_group_leave
    end
    Main->>Main: dispatch_group_wait() -> appendComputeSlot() -> keyToHandle
    Note over Main: Steady-State Frame Draw: findResidentComputeByKey() = 4.0 ns (0 IPC!)
```

---

## 8. Zero-Hitch `.metallib` Hot-Reload & Spatial Zone Manifests

### 8.1 Zero-Hitch Live Shader Hot-Reload (`reloadLibrary`)

During active art/shader iteration, `reloadLibrary(const std::string& name, id<MTLLibrary> newLib)` (`ShaderPipelineStreamer.hpp:976-1031`) rebuilds every PSO belonging to library `name` without blank frames, driver crashes, or main-thread hitches:

1. **Library Swap & Generation Bump:** Updates `entry.library = newLib`, increments `entry.generation`, and increments `stats.hotReloadCount`.
2. **Fresh Binary Archive Isolation:** Allocates a brand-new writable `MTLBinaryArchive` (`@"OrraHotReloadBinaryArchive"`) and replaces `binaryArchive` + `cachedArchiveArray`. **Why this is mandatory:** Apple's `gpuarchiver` packer rejects or collides when machine code from a superseded `MTLLibrary` version shares an archive with newly recompiled shader stages of the same function name.
3. **Preserving Unaffected Libraries:** Every `Resident` slot belonging to *other* libraries (`cold.libId != targetLibId`) is flagged `kHotFlagNeedsArchiveBake` (or `needsArchiveBake = true` for render) when `autoPopulateArchive == true`, so the next `saveBinaryArchive()` cleanly re-captures them into the new archive.
4. **In-Place Fallback Preservation & Stale-Completion Guard:** For every slot belonging to `targetLibId`:
   - Updates `libraryGeneration`, increments `hot.generation` (invalidating any in-flight pre-reload async compilation whose completion checks `if (res.handle.generation != hot.generation) continue`),
   - Sets `state = PsoState::Fallback` **WITHOUT clearing `hot.pipeline`** — so `resolveCompute()` / `resolveRender()` keeps serving the old compiled specialized pipeline cleanly until the new build finishes!
   - Enqueues `{ { i, hot.generation, isRender }, priority + 100.0f }` onto `pendingQueue` so hot-reloaded shaders jump ahead of background world prefetches.

```mermaid
sequenceDiagram
    participant Watcher as File Watcher / Studio Tool
    participant SPS as ShaderPipelineStreamer
    participant Render as Active Render Loop (60 fps)
    participant Metal as Metal Async Compiler Workers

    Watcher->>SPS: reloadLibrary("StreamShaders", libV2)
    SPS->>SPS: entry.library = libV2, ++entry.generation
    SPS->>SPS: Replace binaryArchive with fresh OrraHotReloadBinaryArchive
    SPS->>SPS: Mark affected slots: ++slot.generation, state = Fallback (keep V1 pipeline!)
    SPS->>SPS: Enqueue affected handles at priority + 100.0
    Render->>SPS: resolveCompute(handle) [Frame N]
    SPS-->>Render: Returns V1 pipeline, state = PsoState::Fallback (0 hitch, valid pixels!)
    Render->>SPS: tick() -> submits async compiles against libV2
    SPS->>Metal: newComputePipelineStateWithDescriptor(libV2)
    opt Stale V1 async completion arrives late
        Metal-->>SPS: AsyncResult(old generation)
        SPS->>SPS: res.handle.generation != slot.generation -> Discard cleanly!
    end
    Metal-->>SPS: AsyncResult(new generation, V2 pipeline)
    Render->>SPS: tick() -> swaps slot.pipeline = V2, state = Resident, kHotFlagNeedsArchiveBake
    Render->>SPS: resolveCompute(handle) [Frame N+k]
    SPS-->>Render: Returns V2 pipeline, state = PsoState::Resident
```

### 8.2 Spatial Zone PSO Manifests

Spatial zones couple cleanly to `ShaderPipelineStreamer` via three methods (`ShaderPipelineStreamer.hpp:1881-1947`):
- `registerZoneManifest(const Uuid& zoneUuid, std::span<const PsoHandle> handles)`: Registers or replaces the PSO handle list for a world zone, maintaining `unnotifiedZoneCount` so `tick()` performs **zero manifest scans** once all registered zones have notified readiness.
- `prefetchZone(const Uuid& zoneUuid, float priority = 10.0f)`: Scans the zone's handles; any handle currently in `PsoState::Unloaded` transitions to `PsoState::Fallback`, elevates its `priority = max(slot.priority, priority)`, and enters `pendingQueue`.
- `isZoneReady(const Uuid& zoneUuid) const noexcept`: Returns `true` iff every handle in the zone manifest is `PsoState::Resident`.

---

## 9. Function-Constant Specialization Engineering Patterns

Function constants (`[[function_constant(N)]]`) are Apple Silicon's premier mechanism for eliminating uber-shader register bloat and branch divergence while compiling from a single `.metallib` source.

### 9.1 Best Practices Verified Across OrraMetal

1. **Always Pair Every Specialized Tier-1 Variant with a Boot-Warmed Tier-0 Uber Fallback:**
   - Example: Compile a general `kOrgtModeMask = 0x7F` or `kMaterialFeatures = 0xFFFFFFFF` uber PSO synchronously at boot via `compileTier0Compute/Render(uberDesc, /*requireArchiveHit=*/true)`.
   - Register specialized dead-code-eliminated variants (`kOrgtModeMask = 0x1D` palette-only, wet-cloth-off, skin-subsurface-on, etc.) via `requestAsyncCompute/Render(specDesc, tier0Handle, priority, /*deferUntilPrefetch=*/true)`.
2. **Use Bitmasks Over Independent Booleans Where Features Co-Occur:**
   - Look at `StreamingDecompress.metal:39-44`: instead of 7 separate `bool` constants generating $2^7 = 128$ permutations, a single `uint kOrgtModeMask [[function_constant(0)]]` lets the engine curate **exactly 7 high-impact specialized masks** (`0x02, 0x1D, 0x21, 0x41, 0x61, 0x79, 0x7F`) — cutting archive size and compile time by `18×` while achieving full `1024`-thread occupancy on all 7!
3. **Guard Optional Constants with `is_function_constant_defined()`:**
   - As in `constant bool kOrgtHasModeMask = is_function_constant_defined(kOrgtModeMask);` (`StreamingDecompress.metal:40`), checking `is_function_constant_defined` ensures the exact same kernel compiles cleanly both unspecialized (Tier-0) and specialized (Tier-1).
4. **Stay Within `<= 32` Constants Per Stage:**
   - Keeps `KeyHasher128::mixConstants()` on the zero-allocation stack insertion-sort path (`n <= 32`) and keeps `ComputeHotSlot + ComputeColdMeta + constPool` ultra-compact (`44 + 12*n` bytes/PSO; `68 B` for `n = 2`).
5. **Pre-Compute `PsoKey` on Material / Effect Creation for `4.0 ns` Hot Binding:**
   - Store `const PsoKey cachedKey = ShaderPipelineStreamer::computeKey(desc);` (or the returned `PsoHandle`) on your material instance. Inside the hot command-encoding loop, call `resolveCompute(handle)` (`< 2 ns`) or `findResidentComputeByKey(cachedKey)` (`4.0 ns`) instead of rebuilding `std::vector<FunctionConstantSpec>` every draw!

---

## 10. Configuration Reference, Telemetry & Complete API Surface

### 10.1 Mirrored JSON Config (`Engine/Config/Streaming/shader_pipeline_streamer_config.json`)

Registered under config key `"Streaming/ShaderPipelineStreamer"` (`ShaderStreamerConfig::loadDefaultConfig`, `ShaderPipelineStreamer.hpp:202-230`), enforcing `schema_version == 1` and `finishStrict()`:

| JSON Key | C++ Field (`ShaderStreamerConfig`) | Type | JSON & Header Default | Valid `ConfigReader` Range | Operational Impact |
| --- | --- | --- | :---: | :---: | --- |
| `schema_version` | *(validated)* | `uint32` | `1` | `1` | Strict schema contract version. |
| `max_concurrent_compiles` | `maxConcurrentCompiles` | `uint32` | `16` | `[1, 128]` | Maximum in-flight async Metal compiles (`mailbox->inFlight < maxConcurrentCompiles`). `ResourceStreamEngineConfig::recommendedForHardware()` scales this to `clamp(totalCpuCores, 8, 32)` (`18` on M5 Max). |
| `max_submits_per_tick` | `maxSubmitsPerTick` | `uint32` | `8` | `[1, 128]` | Max queued compiles submitted during a single `tick()` call (bounds main-thread descriptor-setup micro-cost). Overridden by `FrameStreamBudget::maxPsoSubmitsPerFrame` when pumped via `ResourceStreamEngine`. |
| `maximize_concurrent_compilation` | `maximizeConcurrentCompilation` | `bool` | `true` | `true \| false` | Sets `device.shouldMaximizeConcurrentCompilation = YES` on macOS 13.3+ so Metal uses all available CPU cores for async compilation. |
| `auto_populate_archive` | `autoPopulateArchive` | `bool` | `true` | `true \| false` | Records Tier-0 cold misses immediately and flags async-compiled / unaffected hot-reload PSOs (`kHotFlagNeedsArchiveBake` / `needsArchiveBake`) to be baked into `MTLBinaryArchive` during `saveBinaryArchive()`. |

### 10.2 Telemetry & Footprint Structures

| Struct | Fields | Meaning |
| --- | --- | --- |
| `ShaderTelemetry` | `archiveHitCount`, `archiveMissCount`, `dedupHitCount`, `asyncQueuedCount`, `asyncCompletedCount`, `asyncFailedCount`, `fallbackServeCount`, `hotReloadCount`, `maxMainThreadStallUs`, `p50ArchiveHitUs`, `p99ArchiveHitUs`, `p50ColdMissUs`, `p99ColdMissUs` | Complete runtime health & latency percentiles (computed on demand via `telemetry()`). |
| `ShaderTickReport` | `completedThisTick`, `submittedThisTick`, `stillCompiling`, `queuedPending`, `std::vector<Uuid> newlyReadyZones` | Returned per frame from `tick()` and accumulated across `drainAllAsync()`. |
| `ShaderMemoryFootprint` | `computePsoCount`, `renderPsoCount`, `hotSlotBytes`, `coldMetaBytes`, `constantPoolBytes`, `internedStringBytes`, `totalMetaBytes`, `bytesPerComputePso` | Exact byte audit (`bytesPerComputePso = (hotSlotBytes + coldMetaBytes + constantPoolBytes) / computePsoCount`). |

### 10.3 Complete Public API Reference (`ShaderPipelineStreamer`)

| Category | Method Signature | Return Type / Behavior |
| --- | --- | --- |
| **Lifecycle** | `initialize(id<MTLDevice> gpu, const ShaderStreamerConfig& config = {})` | `fx::Result<fx::Unit, StreamError>`; sets `shouldMaximizeConcurrentCompilation`, creates writable `MTLBinaryArchive`, reserves slots & reusable ObjC descriptors. |
| **Lifecycle** | `shutdown()` | Drains all in-flight async compiles, marks `mailbox->alive = false`, releases all PSOs, archives, and Metal 4 compiler pool. |
| **Keys** | `static PsoKey computeKey(const ComputePsoDesc&)` / `static PsoKey renderKey(const RenderPsoDesc&)` | Deterministic 128-bit key with zero-alloc canonical constant sorting (`<= 32` constants). |
| **Libraries** | `registerLibrary(name, id<MTLLibrary>)` | Registers or updates library entry (bumping generation on re-register). |
| **Libraries** | `loadLibraryFromURL(name, path)` / `loadLibraryFromData(name, span)` / `loadLibraryFromSource(name, source)` | Loads `.metallib` file, memory buffer (`dispatch_data_create`), or compiles MSL source (`MTLMathModeSafe` + `MTLMathFloatingPointFunctionsFast`). |
| **Hot-Reload** | `reloadLibrary(const std::string& name, id<MTLLibrary> newLib)` | `fx::Result<uint32_t, StreamError>` (count of queued PSOs); preserves live pipelines while rebuilding into fresh archive. |
| **Metal 3 Archive** | `openBinaryArchive(const std::string& path)` | Mounts existing `.binarchive` (`IoOpenFailed` if unreadable, `BinaryArchiveError` if invalid). |
| **Metal 3 Archive** | `addComputeToArchive(const ComputePsoDesc&)` / `addRenderToArchive(const RenderPsoDesc&)` | Offline/cook-time function addition into active `MTLBinaryArchive`. |
| **Metal 3 Archive** | `saveBinaryArchive(const std::string& path)` | Flushes deferred `needsArchiveBake` slots, serializes to `.tmp`, atomically `rename()`s. |
| **Metal 4 Archive** | `bakeAndSaveMtl4Archive(const std::string& path, std::span<const ComputePsoDesc> descs)` | 18-core parallel `MTL4PipelineDataSetSerializer` capture + atomic `.tmp`/`rename` (macOS 26+; `UnsupportedPlatform` on older macOS). |
| **Metal 4 Archive** | `openMtl4Archive(const std::string& path)` | Loads `MTL4Archive`, binds `MTL4CompilerTaskOptions.lookupArchives`, spawns persistent 2..6 `MTL4Compiler` pool. |
| **Batch Prewarm** | `prewarmBatchCompute(std::span<const ComputePsoDesc> descs, bool requireArchiveHit = true, bool preferMtl4Archive = true)` | Blocking multi-core (`<= 12` `AllCores`) hydration supporting strict archive hits on both Metal 4 `MTL4Archive` and Metal 3 `MTLBinaryArchive`. |
| **Batch Prewarm** | `prewarmBatchComputeAsync(std::span<const ComputePsoDesc> descs, bool requireArchiveHit = false, bool preferMtl4Archive = true)` | Pipelined `SuperCluster` async hydration (uses 6x `MTL4Compiler` pool when `!requireArchiveHit`, else Metal 3 pipelined async), joining on `dispatch_group_wait`. |
| **Tier-0 Sync** | `compileTier0Compute(desc, bool requireArchiveHit = false)` / `compileTier0Render(desc, bool requireArchiveHit = false)` | Deduplicating sync compile with `MTLPipelineOptionFailOnBinaryArchiveMiss` fast path and optional auto-populate on miss. |
| **Tier-1 Async** | `requestAsyncCompute(desc, PsoHandle tier0Fallback, float priority = 1.0f, bool deferUntilPrefetch = false)` / `requestAsyncRender(...)` | Zero-hitch slot registration + optional deferred queueing. |
| **Hot Lookup** | `resolveCompute(PsoHandle)` / `resolveRender(PsoHandle)` / `getOrRequestComputePso(desc, fallback, prio)` / `findResidentComputeByKey(PsoKey)` | Non-blocking O(1) PSO resolution (`< 2 ns` handle, `4.0 ns` key, `15.4 ns` desc). |
| **Zone Manifests** | `registerZoneManifest(zoneUuid, handles)` / `prefetchZone(zoneUuid, priority = 10.0f)` / `isZoneReady(zoneUuid)` | Spatial zone PSO bundle tracking & bulk prefetch promotion. |
| **Scheduling** | `tick(uint32_t overrideMaxSubmits = 0)` / `drainAllAsync()` / `isIdleFast()` | Per-frame non-blocking pump and loading-screen/test synchronous drain. |
| **Inspection** | `stateOf(handle)`, `telemetry()`, `memoryFootprint()`, `isArchiveDirty()`, `archive()`, `totalPipelineCount()` | Zero-side-effect telemetry & diagnostics. |

### 10.4 Synchronous Tier-0 Resident Wrapper (`OrraMetal/Engine/Streaming/ResidentPrograms.hpp`)

Scene and camera modules that only need a fixed set of required compute kernels at initialization time borrow `engine::streaming::ResidentPrograms` (`OrraMetal/Engine/Streaming/ResidentPrograms.hpp`, `#ifdef __OBJC__`) instead of repeating `ShaderPipelineStreamer` setup, descriptor assembly, and residency assertions.

- **Why It Exists:** Enforces that every required compute kernel resolves through the session's Tier-0 `ShaderPipelineStreamer` cache (benefiting from `MTLBinaryArchive` reuse, canonical `FunctionConstantSpec` hashing, and deduplication) while allowing scene modules (`Engine/Camera/OpticalFiltersAndFilm.hpp`, `Engine/Camera/CinemaFrontier/CinemaSensorAndPrint.hpp`, `Engine/Camera/CinemaFrontier/MultiElementLensOptics.hpp`, `Engine/Render/Visuals/HybridReflections.hpp`, `Game/Runtime/MetalPipelines.hpp`) to borrow this owner only during setup and retain strictly the resulting resident `id<MTLComputePipelineState>` objects.
- **Public API & Invariants (`class ResidentPrograms`):**

| Member | Signature / Type | Exact Behavior & Failure Contract |
| --- | --- | --- |
| **Aliases & Owner** | `using Constant = FunctionConstantSpec;`, `using Constants = std::vector<Constant>;`, `ShaderPipelineStreamer stream;` | Direct access to underlying `ShaderPipelineStreamer` (e.g., for binary archive mounting/saving or telemetry). |
| **Constructor** | `ResidentPrograms(id<MTLDevice> gpu, id<MTLLibrary> shaders, const ShaderStreamerConfig& config, std::string name)` | Validates `gpu != nil`, `shaders != nil`, `shaders.device == gpu`, and `!name.empty()` (throwing `std::runtime_error` otherwise), then calls `stream.initialize(gpu, config)` and `stream.registerLibrary(library, shaders)`, converting any `StreamError` into `std::runtime_error` via `streamErrorName()`. |
| **`device()`** | `id<MTLDevice> device() const` | Returns the active Metal device bound at construction. |
| **`compute(...)`** | `id<MTLComputePipelineState> compute(NSString* name, const Constants& values = {})` | Rejects empty `name` (`std::runtime_error`), builds `ComputePsoDesc` for `library` + `values`, runs `stream.compileTier0Compute(desc)` and `stream.resolveCompute(handle)`, verifies `result.state == PsoState::Resident && result.pipeline != nil`, and returns the resident pipeline (throwing `std::runtime_error` on any error or non-resident state). |
| **`request(...)`** | `id<MTLComputePipelineState> request(NSString* name, std::string* errorOut, const Constants& values = {})` | Non-throwing wrapper around `compute(...)`: catches `std::runtime_error`, copies `problem.what()` to `*errorOut` if non-null, and returns `nil` cleanly for `bool initialize(..., std::string* errorOut)` callers. |

---

## 11. Production Metal 3 & Metal 4 Warm-Up & Hot-Reload Recipes

### Recipe 1: Offline CI Archive Baker (Metal 3 `.binarchive` + Metal 4 `.mtl4archive`)

```objc
#import <Metal/Metal.h>
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"

using namespace engine::streaming;

void bakeProductionArchives( id<MTLDevice> gpu,
                             const std::string& metallibPath,
                             std::span<const ComputePsoDesc> computeVariants,
                             std::span<const RenderPsoDesc> renderVariants,
                             const ComputePsoDesc& xpcWarmupVariant,
                             const std::string& outM3ArchivePath,
                             const std::string& outM4ArchivePath ) {
    ShaderPipelineStreamer baker;
    if ( !baker.initialize( gpu ) ) return;
    if ( !baker.loadLibraryFromURL( "GameShaders", metallibPath ) ) return;

    // 1. Harvest Metal 3 MTLBinaryArchive (macOS 13+ universal baseline).
    for ( const auto& cd : computeVariants ) (void)baker.addComputeToArchive( cd );
    for ( const auto& rd : renderVariants )  (void)baker.addRenderToArchive( rd );
    (void)baker.saveBinaryArchive( outM3ArchivePath );

    // 2. Harvest Metal 4 MTL4Archive across all 18 CPU cores (macOS 26+).
    //    Include 1 dedicated lightweight warmup variant for one-time XPC boot priming!
    if ( @available( macOS 26.0, * ) ) {
        std::vector<ComputePsoDesc> m4Descs( computeVariants.begin(), computeVariants.end() );
        m4Descs.push_back( xpcWarmupVariant );
        (void)baker.bakeAndSaveMtl4Archive( outM4ArchivePath, m4Descs );
    }
}
```

### Recipe 2: Production Boot Warm-Up (Tier-0 Strict + Metal 4 6-Compiler Pool + `4.0 ns` Hot Loop)

```objc
#import <Metal/Metal.h>
#include "Engine/Core/Config.hpp"
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"

using namespace engine;
using namespace engine::streaming;

// 1. Load mirrored JSON config (or fall back to defaults).
core::ConfigRegistry configRegistry;
auto cfgRes = ShaderStreamerConfig::loadDefaultConfig( configRegistry );
ShaderStreamerConfig cfg = cfgRes ? *cfgRes.value() : ShaderStreamerConfig{};

ShaderPipelineStreamer shaders;
(void)shaders.initialize( gpu, cfg );
(void)shaders.loadLibraryFromURL( "GameShaders", "Saved/Shaders/game.metallib" );

// 2. Mount persistent Metal 3 archive (if present on disk; falls back gracefully to writable archive).
(void)shaders.openBinaryArchive( "Saved/Shaders/game_pso.binarchive" );

// 3. On macOS 26+, mount Metal 4 archive & prime the persistent 6x MTL4Compiler XPC connection once!
bool hasMtl4 = false;
if ( @available( macOS 26.0, * ) ) {
    if ( shaders.openMtl4Archive( "Saved/Shaders/game_pso.mtl4archive" ) ) {
        hasMtl4 = true;
        const std::span<const ComputePsoDesc> warmOne( &xpcWarmupVariant, 1u );
        (void)shaders.prewarmBatchComputeAsync( warmOne, /*requireArchiveHit=*/false, /*preferMtl4=*/true );
    }
}

// 4. Synchronously hydrate Tier-0 uber fallback PSOs at boot (fail loudly in CI if archive missed!).
auto tier0Uber = shaders.compileTier0Compute( uberComputeDesc, /*requireArchiveHit=*/true ).value();
auto tier0Render = shaders.compileTier0Render( uberRenderDesc, /*requireArchiveHit=*/true ).value();

// 5. Batch-prewarm startup compute variants across Super cores (Metal 4 6-compiler pool or Metal 3 async).
auto startupHandles = shaders.prewarmBatchComputeAsync( startupComputeDescs,
                                                        /*requireArchiveHit=*/false,
                                                        /*preferMtl4Archive=*/hasMtl4 );

// 6. Register deferred Tier-1 zone variants with Tier-0 fallback (0.00 us gameplay stall!).
auto wetClothPso = shaders.requestAsyncCompute( wetClothDesc, tier0Uber, /*priority=*/5.0f,
                                                /*deferUntilPrefetch=*/true ).value();
const PsoKey wetClothKey = ShaderPipelineStreamer::computeKey( wetClothDesc );

// 7. Hot frame encoding loop (< 2 ns by handle, 4.0 ns by PsoKey, 0.00 us main-thread stall!):
auto encodeSurfacePass = [&]( id<MTLComputeCommandEncoder> enc ) {
    // Fast path 1: Handle resolve (always returns valid Resident or Tier-0 Fallback pipeline!)
    ResolvedComputePso r = shaders.resolveCompute( wetClothPso );
    [enc setComputePipelineState:r.pipeline];

    // Fast path 2: Const lock-free PsoKey probe (4.0 ns when resident; nil if still compiling)
    if ( auto hot = shaders.findResidentComputeByKey( wetClothKey ); hot.pipeline != nil ) {
        // Specialized Tier-1 fast-path uniform setup
    }
};

// 8. At shutdown or loading-screen pause, atomically flush any newly discovered PSOs to disk:
if ( shaders.isArchiveDirty() ) {
    (void)shaders.saveBinaryArchive( "Saved/Shaders/game_pso.binarchive" );
}
```

### Recipe 3: Studio `.metallib` Hot-Reload Watcher Without Frame Hitches

```objc
void onMetallibRecompiledOnDisk( ShaderPipelineStreamer& shaders, const std::string& updatedPath ) {
    NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:updatedPath.c_str()]];
    NSError* err = nil;
    id<MTLLibrary> newLib = [gpu newLibraryWithURL:url error:&err];
    if ( newLib == nil ) return; // Keep old shaders alive on syntax/link error!

    // Swaps library, replaces archive to prevent gpuarchiver collisions, keeps V1 pipelines live!
    auto queuedRes = shaders.reloadLibrary( "GameShaders", newLib );
    if ( queuedRes ) {
        std::printf( "[ShaderHotReload] Queued %u PSOs for zero-hitch background rebuild.\n",
                     queuedRes.value() );
    }
    // Normal per-frame shaders.tick() automatically drains completions and swaps to V2!
}
```

---

## 12. Apple M5 Max Benchmarks, Charts & Troubleshooting Playbook

### 12.1 Apple M5 Max Measured Performance & Memory Audit (`StreamingEngineTest.mm` Suite 3 & Suite 5 Bench 3)

Dataset: `64` distinct specialized compute PSOs (`benchPsoKernel` with 2 `FunctionConstantSpec`s: `kMode = 200..263`, `kTaps = 4..9`) executed and GPU-verified on **Apple M5 Max (`AGXMetalG17X`, 18 CPU cores / 6 Super cores, Metal 4)**.

| Benchmark Axis | OrraMetal Measured / Gate | UE 5.9 Ref (macOS) | Advantage | Engineering Driver |
| --- | :---: | :---: | :---: | --- |
| **Hot Resident Lookup (Precomputed `PsoKey`)** | **`4.0 ns`** | `~250 ns` (`TMap`) | **`62.5×`** | 2-op ARM64 `__crc32cd` + `FlatHashMap` + `24 B` `ComputeHotSlot` |
| **Hot Resident Lookup (`getOrRequestComputePso`)** | **`15.4 ns`** | `~250 ns` (`TMap`) | **`16.2×`** | Zero-alloc stack-sorted `KeyHasher128` + `resolveCompute` |
| **Handle Resolution (`resolveCompute`)** | **`< 2.0 ns`** | `~50–250 ns` | **`>25×`** | Direct array index into `24 B` `ComputeHotSlot` (5.33 slots/cache line) |
| **Idle Per-Frame Pump (`tick()` / `isIdleFast()`)** | **`< 1.0 ns`** | `~10–50 µs` | **`>10,000×`** | Zero atomics, zero mutexes, 3-register integer check |
| **Main-Thread Tier-1 Shader Stall** | **`0.00 µs`** | `5–45 ms` PSO hitch | **Zero hitch** | Pre-warmed Tier-0 fallback + background Metal async compilation |
| **Kernel `AGXMetalG17X` Mach-IPC Warm Floor (1T)** | **`~10.4 µs`** / PSO | `~8,000 µs` (AIR miss) | **`~770×`** | `MTLPipelineOptionFailOnBinaryArchiveMiss` (Metal 3) |
| **Multi-Core Batch Hydration (M3 Async / M4 6-Comp)** | Overlaps `~10.4 µs` floor across 6 Super cores | `~8,000 µs` (AIR miss) | **>100×–1000×** | Persistent 6× `MTL4Compiler` pool + reused ObjC descriptors + pre-interned `NSString*` |
| **Metadata Memory Footprint (2-const Compute PSO)** | **`68.0 B/PSO`** (gate `< 96 B`) | `~960 B/PSO` | **`14.1×` less** | `24 B` Hot + `20 B` Cold + `2×12 B` packed SoA constant pool |

```mermaid
xychart-beta
    title "Hot Resident PSO Lookup Latency on M5 Max (Nanoseconds, Lower Is Better)"
    x-axis ["Handle Resolve", "Key Lookup", "Desc Lookup", "UE 5.9 TMap Ref"]
    y-axis "Latency (ns)" 0 --> 260
    bar [2.0, 4.0, 15.4, 250.0]
```

```mermaid
xychart-beta
    title "Per-Compute-PSO Metadata Memory Overhead (Bytes, Lower Is Better)"
    x-axis ["OrraMetal 0-Const", "OrraMetal 2-Const", "OrraMetal 4-Const", "UE 5.9 PipelineCache"]
    y-axis "Bytes per PSO" 0 --> 1000
    bar [44, 68, 92, 960]
```

### 12.2 Troubleshooting & Production Failure Triage

```mermaid
flowchart TD
    Issue["ShaderPipelineStreamer Failure or Hitch"] --> Sym{"Observed Symptom?"}
    Sym -- "BinaryArchiveMiss on Tier-0" --> A1{"Archive & Library Match?"}
    A1 -- "Library changed / recompiled" --> FixA1["Re-bake .binarchive / .mtl4archive against\nexact shipped .metallib (AIR hash changed!)"]
    A1 -- "Missing variant in baker" --> FixA2["Add ComputePsoDesc / RenderPsoDesc to offline\nbaker or set requireArchiveHit=false during dev"]
    Sym -- "MTL4Archive Async Still Hits M3" --> FixB["Check requireArchiveHit!\nprewarmBatchComputeAsync() skips MTL4Compiler\nwhen requireArchiveHit==true; use prewarmBatchCompute()"]
    Sym -- "First M4 Batch Spikes Several ms" --> FixC["One-time XPC compiler service boot!\nWarmup 1 unrelated variant at startup before timing"]
    Sym -- "Hot-Reload Crashes or Ignores V2" --> FixD["Ensure reloadLibrary() is called (NOT registerLibrary),\nwhich replaces binaryArchive to avoid gpuarchiver\ncollisions and bumps hot.generation!"]
    Sym -- "Tier-1 Stays Fallback Forever" --> FixE["Verify tick() is called every frame AND\nif deferUntilPrefetch=true, prefetchZone() was triggered;\ncheck stats.asyncFailedCount for ShaderLibraryError"]
    Sym -- "Render PSO Memory Higher Than 68 B" --> FixF["Expected: RenderSlot is currently AoS (~inline RenderPsoDesc);\nkeep render permutations lean & rely on compute SoA for heavy tables"]
```

#### Critical Subtle Rules to Remember in Production

1. **Always Call `reloadLibrary()`, Never `registerLibrary()`, for Live Hot-Reload:** `registerLibrary()` updates the library entry and bumps `entry.generation`, but does **not** rotate `binaryArchive` or re-queue existing PSOs. `reloadLibrary()` handles archive rotation (preventing `gpuarchiver` collision errors), generation invalidation, fallback preservation, and `+100.0` priority re-queuing.
2. **Pass `openBinaryArchive(path)` Only 1 Argument:** Unlike older documentation drafts, `openBinaryArchive()` accepts only `const std::string& path` and returns `StreamError::IoOpenFailed` if the file does not yet exist — leaving `initialize()`'s empty writable `OrraShaderBinaryArchive` intact for first-run harvesting.
3. **`prewarmBatchComputeAsync()` Joins Internally:** Despite the `Async` suffix (meaning it submits Metal asynchronous `completionHandler:` calls in parallel instead of calling synchronous Metal methods), `prewarmBatchComputeAsync()` waits on `dispatch_group_wait(grp, DISPATCH_TIME_FOREVER)` before returning `fx::Result<std::vector<PsoHandle>, StreamError>`. Call it on loading screens or dedicated worker threads — for zero-stall in-game streaming, use `requestAsyncCompute()` + `prefetchZone()` + `tick()`.
4. **Never Share `ShaderPipelineStreamer` Across Unsynchronized Threads:** `scratchConstantValues`, `scratchComputeDesc`, `pendingQueue`, and `keyToHandle` assume single-threaded orchestration on the owner thread; internal worker parallelism inside `bakeAndSaveMtl4Archive()` and `prewarmBatchCompute*()` uses thread-local ObjC descriptors and joins before mutating maps.
5. **macOS Version Guards:** `shouldMaximizeConcurrentCompilation` activates on `macOS 13.3+`; `bakeAndSaveMtl4Archive()` and `openMtl4Archive()` require SDK `>= 260000` and runtime `macOS 26.0+`, returning `StreamError::UnsupportedPlatform` gracefully on earlier macOS releases.

---

## 13. Complete Descriptor Translation & Internal Data-Structure Reference

### 13.1 Internal Architecture Class Diagram

```mermaid
classDiagram
    class ShaderPipelineStreamer {
        -id~MTLDevice~ device
        -id~MTLBinaryArchive~ binaryArchive
        -id mtl4ArchiveObj
        -id mtl4TaskOptionsObj
        -vector~id~ mtl4CompilerPool
        -vector~LibraryEntry~ libraryEntries
        -vector~InternedName~ internedNames
        -vector~uint64_t~ constPoolValues
        -vector~uint32_t~ constPoolMeta
        -vector~ComputeHotSlot~ computeHot
        -vector~ComputeColdMeta~ computeCold
        -vector~RenderSlot~ renderSlots
        -FlatHashMap~PsoKey, PsoHandle~ keyToHandle
        -vector~ZoneManifest~ zoneManifests
        -vector~PendingCompileJob~ pendingQueue
        -shared_ptr~AsyncMailbox~ mailbox
        +initialize(gpu, config) Result
        +openBinaryArchive(path) Result
        +bakeAndSaveMtl4Archive(path, descs) Result
        +openMtl4Archive(path) Result
        +prewarmBatchCompute(descs, reqHit, preferM4) Result
        +prewarmBatchComputeAsync(descs, reqHit, preferM4) Result
        +compileTier0Compute(desc, reqHit) Result
        +compileTier0Render(desc, reqHit) Result
        +requestAsyncCompute(desc, fallback, prio, defer) Result
        +requestAsyncRender(desc, fallback, prio, defer) Result
        +resolveCompute(handle) ResolvedComputePso
        +resolveRender(handle) ResolvedRenderPso
        +findResidentComputeByKey(key) ResolvedComputePso
        +getOrRequestComputePso(desc, fallback, prio) ResolvedComputePso
        +reloadLibrary(name, newLib) Result
        +tick(overrideMaxSubmits) ShaderTickReport
        +drainAllAsync() ShaderTickReport
    }

    class ComputeHotSlot {
        +id~MTLComputePipelineState~ pipeline
        +uint32_t fallbackIdx
        +uint32_t generation
        +uint16_t libraryGeneration
        +PsoState state
        +uint8_t flags
    }

    class ComputeColdMeta {
        +uint32_t constOffset
        +uint32_t maxThreads
        +float priority
        +uint16_t constCount
        +uint16_t libId
        +uint16_t fnNameId
        +uint8_t descFlags
        +uint8_t reserved
    }

    class RenderSlot {
        +PsoKey key
        +RenderPsoDesc desc
        +PsoHandle fallback
        +id~MTLRenderPipelineState~ pipeline
        +PsoState state
        +uint32_t generation
        +uint32_t libraryGeneration
        +float priority
        +bool needsArchiveBake
    }

    class AsyncMailbox {
        +mutex mutex
        +condition_variable cv
        +vector~AsyncResult~ completed
        +atomic~uint32_t~ completedCount
        +atomic~uint32_t~ inFlight
        +atomic~bool~ alive
    }

    class ZoneManifest {
        +Uuid zoneUuid
        +vector~PsoHandle~ handles
        +bool notifiedReady
    }

    ShaderPipelineStreamer *-- ComputeHotSlot : SoA Hot (24 B)
    ShaderPipelineStreamer *-- ComputeColdMeta : SoA Cold (20 B)
    ShaderPipelineStreamer *-- RenderSlot : AoS Render Slots
    ShaderPipelineStreamer *-- ZoneManifest : Zone Bundles
    ShaderPipelineStreamer o-- AsyncMailbox : shared_ptr lifetime-safe
```

### 13.2 Complete Descriptor Field & Metal API Translation Tables

#### `ComputePsoDesc` (`ShaderPipelineStreamer.hpp:122-129`) → `MTLComputePipelineDescriptor` / `MTL4ComputePipelineDescriptor`

| `ComputePsoDesc` Field | Type | Default | Metal 3 Property (`buildMetalComputeDesc`) | Metal 4 Property (`bakeAndSaveMtl4Archive` / `prewarmBatchCompute*`) |
| --- | --- | :---: | --- | --- |
| `libraryName` | `std::string` | `""` | Resolved via `libNameToId` → `id<MTLLibrary>` | `MTL4LibraryFunctionDescriptor.library` |
| `functionName` | `std::string` | `""` | Resolved via `internedNames` `NSString*` → `[lib newFunctionWithName:constantValues:error:]` | `MTL4LibraryFunctionDescriptor.name` |
| `constants` | `std::vector<FunctionConstantSpec>` | `{}` | `fillConstantValues(reuseCv, constants)` → `MTLFunctionConstantValues` | `MTL4SpecializedFunctionDescriptor.constantValues` wrapping `baseFn` |
| `maxTotalThreadsPerThreadgroup` | `uint32_t` | `0` | Set on `cpd.maxTotalThreadsPerThreadgroup` ONLY if `> 0` | Set on `m4Cpd.maxTotalThreadsPerThreadgroup` ONLY if `> 0` |
| `supportIndirectCommandBuffers` | `bool` | `false` | `cpd.supportIndirectCommandBuffers = YES/NO` | *(Note: Metal 4 `MTL4ComputePipelineDescriptor` path does not set `supportIndirectCommandBuffers`; see Section 18 audit note!)* |
| `threadGroupSizeIsMultipleOfExecutionWidth` | `bool` | `false` | `cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth = YES/NO` | `m4Cpd.threadGroupSizeIsMultipleOfThreadExecutionWidth = YES/NO` |
| *(implicit archive)* | `cachedArchiveArray` / `mtl4ArchiveObj` | active | `cpd.binaryArchives = cachedArchiveArray` (when `attachArchive == true`) | `[arch newComputePipelineStateWithDescriptor:]` or `MTL4CompilerTaskOptions.lookupArchives` |

#### `RenderPsoDesc` & `RenderColorAttachmentSpec` (`ShaderPipelineStreamer.hpp:131-154`) → `MTLRenderPipelineDescriptor`

| Struct / Field | Type | Default | Exact Metal 3 Mapping (`buildMetalRenderDesc`, lines `616-655`) |
| --- | --- | :---: | --- |
| `RenderPsoDesc::libraryName` | `std::string` | `""` | Single registered `MTLLibrary` hosting both vertex and fragment stages. |
| `RenderPsoDesc::vertexFunction` | `std::string` | `""` | Required (`vfn == nil` aborts descriptor build with `ShaderLibraryError`). |
| `RenderPsoDesc::fragmentFunction` | `std::string` | `""` | **Optional!** When empty (`""`), `rpd.fragmentFunction = nil` (enables depth-only shadow-map / Z-prepass pipelines cleanly!). |
| `RenderPsoDesc::vertexConstants` | `std::vector<FunctionConstantSpec>` | `{}` | Specialized independently via `resolveFunction(lib, vertexFunction, vertexConstants)`. |
| `RenderPsoDesc::fragmentConstants` | `std::vector<FunctionConstantSpec>` | `{}` | Specialized independently via `resolveFunction(lib, fragmentFunction, fragmentConstants)` when `fragmentFunction` is non-empty. |
| `RenderPsoDesc::colorAttachments` | `std::vector<RenderColorAttachmentSpec>` | `{}` | Mapped 1:1 to `rpd.colorAttachments[i]` for MRT (G-buffer, deferred lighting, UI). |
| `RenderPsoDesc::depthPixelFormat` | `MTLPixelFormat` | `MTLPixelFormatInvalid` | `rpd.depthAttachmentPixelFormat` (e.g., `MTLPixelFormatDepth32Float`, `MTLPixelFormatDepth32Float_Stencil8`). |
| `RenderPsoDesc::stencilPixelFormat` | `MTLPixelFormat` | `MTLPixelFormatInvalid` | `rpd.stencilAttachmentPixelFormat`. |
| `RenderPsoDesc::rasterSampleCount` | `uint32_t` | `1` | `rpd.rasterSampleCount = max(desc.rasterSampleCount, 1u)` (supports `1, 2, 4, 8` MSAA). |
| `RenderPsoDesc::supportIndirectCommandBuffers` | `bool` | `false` | `rpd.supportIndirectCommandBuffers = YES/NO`. |
| `RenderColorAttachmentSpec::pixelFormat` | `MTLPixelFormat` | `MTLPixelFormatRGBA8Unorm` | `ca.pixelFormat`. |
| `RenderColorAttachmentSpec::blendingEnabled` | `bool` | `false` | `ca.blendingEnabled = YES/NO`. |
| `RenderColorAttachmentSpec::srcRgb` / `dstRgb` | `MTLBlendFactor` | `One` / `Zero` | `ca.sourceRGBBlendFactor` / `ca.destinationRGBBlendFactor`. |
| `RenderColorAttachmentSpec::rgbOp` | `MTLBlendOperation` | `MTLBlendOperationAdd` | `ca.rgbBlendOperation`. |
| `RenderColorAttachmentSpec::srcAlpha` / `dstAlpha` | `MTLBlendFactor` | `One` / `Zero` | `ca.sourceAlphaBlendFactor` / `ca.destinationAlphaBlendFactor`. |
| `RenderColorAttachmentSpec::alphaOp` | `MTLBlendOperation` | `MTLBlendOperationAdd` | `ca.alphaBlendOperation`. |
| `RenderColorAttachmentSpec::writeMask` | `MTLColorWriteMask` | `MTLColorWriteMaskAll` | `ca.writeMask`. |

#### `PsoHandle` (`sizeof == 12`, `ShaderPipelineStreamer.hpp:60-67`)

```text
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x00: uint32_t index (UINT32_MAX = invalid handle)             |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x04: uint32_t generation (slot generation at creation/reload) |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x08: isRender |0x09..0x0B: [3 bytes struct tail padding]      |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

- `explicit operator bool() const noexcept` tests `index != UINT32_MAX`.
- **Important Subtle Detail on `generation`:** When `reloadLibrary()` bumps `computeHot[i].generation` or `renderSlots[i].generation`, existing caller-held `PsoHandle` values retain `generation = 1`, which **still resolve cleanly** because `resolveCompute()` / `resolveRender()` index directly by `handle.index` without rejecting older handle generations! Meanwhile, `pendingQueue` receives `{ i, newGeneration, isRender }`, and `tick()` checks `if (res.handle.generation != slot.generation) continue` — using `generation` strictly to discard stale in-flight async Metal completions from before the reload!

---

## 14. `AsyncMailbox` Concurrency, Memory Ordering & Lifetime-Safe Teardown

Metal asynchronous compilation callbacks (`newComputePipelineStateWithDescriptor:options:completionHandler:` and `newRenderPipelineStateWithDescriptor:options:completionHandler:`) execute on private Apple Metal / GCD background threads whose completion timing can outlive arbitrary user code unless synchronized carefully.

### 14.1 Lock-Free Fast-Path + Lifetime-Safe Shared State (`ShaderPipelineStreamer.hpp:412-419, 693-758, 1952-2083`)

```text
Main Thread (tick / shutdown)                   Metal / GCD Background Worker
─────────────────────────────                   ─────────────────────────────
submitAsyncCompile(handle):
  ++asyncSubmittedCount
  box->inFlight.fetch_add(1, acq_rel)  ──────►  [device new*PipelineState:completionHandler:]
  capture `std::shared_ptr<AsyncMailbox> box`       │
                                                    ▼ (compiles off-thread across 18 CPU cores)
                                                elapsedUs = (steadyNowNs() - startNs) * 1e-3
                                                if (box->alive.load(acquire)) {
                                                    lock_guard(box->mutex)
                                                    box->completed.push_back({handle, pso, ok, us})
                                                    box->completedCount.fetch_add(1, release)
                                                }
                                                box->inFlight.fetch_sub(1, acq_rel)
                                                box->cv.notify_all()
tick():                                             │
  if (asyncSubmitted == asyncDrained && ...)        │
      return (< 1 ns, 0 atomics!)                   │
  n = box->completedCount.load(acquire)  ◄──────────┘
  if (n > 0) {
      lock_guard(box->mutex)
      completedScratch.swap(box->completed)
      box->completedCount.store(0, release)
  }
  asyncDrainedCount += completedScratch.size()
  apply results matching slot.generation
```

### 14.2 Why Teardown Never Races or Leaks (`shutdown()` & `drainAllAsync()`)

1. **`drainAllAsync()` Loop (`ShaderPipelineStreamer.hpp:2062-2083`):**
   - Loops while `!pendingQueue.empty() || mailbox->inFlight.load(acquire) > 0`.
   - Calls `tick(cfg.maxConcurrentCompiles)` to submit up to full concurrency and apply any already-finished completions, accumulating `newlyReadyZones` into `combined` so `ResourceStreamEngine::drainAll()` never loses a `ShaderBundleReadyEvent`!
   - Waits on `mailbox->cv.wait_for(lock, 2ms, [&]{ return !mailbox->completed.empty() || mailbox->inFlight.load(acquire) == 0; })`.
   - Runs one final `tick(cfg.maxConcurrentCompiles)` after the loop exits to publish the very last completion batch.
2. **Shutdown Safety (`shutdown()`, lines `802-834`):**
   - Calls `drainAllAsync()` first so all queued and in-flight compiles finish cleanly.
   - Sets `mailbox->alive.store(false, std::memory_order_release)` so even if a rogue callback were ever delayed, it skips touching `mailbox->completed` without ever dereferencing `this` (because the ObjC block captures **only** `std::shared_ptr<AsyncMailbox> box`, `handle`, and `startNs` — **never `this`**!).
3. **Zero-Allocation Swap Pattern:** `completedScratch` is pre-reserved to `64` entries in `initialize()`; swapping `completedScratch.swap(mailbox->completed)` inside `tick()` keeps both vectors' heap capacities warm across the entire application lifetime.

---

## 15. Metal 3 vs Metal 4 Parallel Execution Tiers & Descriptor Reuse Internals

Understanding the exact thread-tier mapping inside `ShaderPipelineStreamer.hpp` explains why each batch method has distinct throughput and latency characteristics on Apple M5 Max (`18` total cores = `6` Super/Performance cores + `12` efficiency/secondary cores, or architecture-reported `superCores`):

| Method | Execution Tier (`AllCoreRuntime.hpp`) | Worker Count `nw` | Per-Worker Reused ObjC Objects | Archive API Called | Strict `BinaryArchiveMiss`? |
| --- | --- | :---: | --- | --- | :---: |
| `bakeAndSaveMtl4Archive()` | `AllCores` (`parallelForDeterministic`) | All `18` cores | New per item inside `@autoreleasepool` | `[MTL4Compiler newComputePipelineStateWithDescriptor:]` w/ `MTL4PipelineDataSetSerializer` | N/A (offline bake) |
| `prewarmBatchCompute()` (Metal 4 path) | `ExecutionTier::AllCores` (`parallelForRangesDynamic`, chunk `1`) | `min(toHydrate, min(maxThreads, 12))` | `MTLFunctionConstantValues`, `MTL4LibraryFunctionDescriptor`, `MTL4SpecializedFunctionDescriptor`, `MTL4ComputePipelineDescriptor` | `[id<MTL4Archive> newComputePipelineStateWithDescriptor:m4Cpd error:]` | **Yes** (`requireArchiveHit == true` returns `BinaryArchiveMiss`) |
| `prewarmBatchCompute()` (Metal 3 path) | `ExecutionTier::AllCores` (`parallelForRangesDynamic`, chunk `1`) | `min(toHydrate, min(maxThreads, 12))` | `MTLFunctionConstantValues`, `MTLComputePipelineDescriptor` | `[device newComputePipelineStateWithDescriptor:cpd options:FailOnBinaryArchiveMiss]` | **Yes** |
| `prewarmBatchComputeAsync()` (Metal 4 path, `!requireArchiveHit`) | `ExecutionTier::SuperCluster` (`parallelForRangesDynamic`, chunk `1`) | `min(toHydrate, mtl4CompilerPool.size())` (`2..6`, **`6`** on M5 Max) | `MTL4LibraryFunctionDescriptor`, `MTL4SpecializedFunctionDescriptor`, `MTL4ComputePipelineDescriptor`, `MTLFunctionConstantValues` + pinned `mtl4CompilerPool[workerIdx % nComp]` | `[comp newComputePipelineStateWithDescriptor:cpd compilerTaskOptions:taskOpts completionHandler:]` | **No** (falls through to M3 if `requireArchiveHit == true`) |
| `prewarmBatchComputeAsync()` (Metal 3 path) | `ExecutionTier::SuperCluster` (`parallelForRangesDynamic`, chunk `1`) | `min(toHydrate, superThreads())` | `MTLFunctionConstantValues`, `MTLComputePipelineDescriptor` | `[device newComputePipelineStateWithDescriptor:cpd options:opts completionHandler:]` | **Yes** (`MTLPipelineOptionFailOnBinaryArchiveMiss`) |

### Why Pre-Interning `NSString*` Matters on the Hot Hydration Path

Before launching any `allCoreTeam()` fan-out in `prewarmBatchCompute()` (`line 1178`) and `prewarmBatchComputeAsync()` (`line 1365`), the caller thread executes:
```cpp
(void)internFunctionName( descs[i].functionName );
```
This guarantees two critical properties:
1. **Thread-Safe Read-Only Workers:** Worker threads only perform read-only lookups in `nameToId` / `internedNames` (zero mutation, zero locking!).
2. **Zero `NSString` Heap Allocations Per PSO:** `[NSString stringWithUTF8String:]` would otherwise allocate and autorelease a Cocoa string object on every single descriptor build across 6–12 concurrent threads, creating lock contention inside the Objective-C runtime's autorelease pool and allocator.

---

## 16. Production Render Pipeline Patterns & Unified Zone Integration

### 16.1 Complete Render Pipeline Matrix (`RenderPsoDesc` Recipes)

Below are the four canonical render pipeline configurations used in OrraMetal (G-buffer opaque, premultiplied alpha, additive VFX, and depth-only shadow pass):

```objc
#import <Metal/Metal.h>
#include "Engine/Streaming/ShaderPipelineStreamer.hpp"

using namespace engine::streaming;

// 1. Multi-Render-Target (MRT) Deferred G-Buffer Pipeline (3 Color Targets + Depth32F)
RenderPsoDesc makeGBufferRenderDesc( uint32_t materialFeatureMask ) {
    RenderPsoDesc d{};
    d.libraryName = "SurfaceShaders";
    d.vertexFunction = "gbufferVert";
    d.fragmentFunction = "gbufferFrag";
    d.fragmentConstants = {
        FunctionConstantSpec::makeUInt( 0u, materialFeatureMask ),
    };
    RenderColorAttachmentSpec albedoRough{};
    albedoRough.pixelFormat = MTLPixelFormatRGBA8Unorm_sRGB;
    albedoRough.blendingEnabled = false;

    RenderColorAttachmentSpec normalOct{};
    normalOct.pixelFormat = MTLPixelFormatRG16Float;
    normalOct.blendingEnabled = false;

    RenderColorAttachmentSpec emissiveMotion{};
    emissiveMotion.pixelFormat = MTLPixelFormatRGBA16Float;
    emissiveMotion.blendingEnabled = false;

    d.colorAttachments = { albedoRough, normalOct, emissiveMotion };
    d.depthPixelFormat = MTLPixelFormatDepth32Float;
    d.rasterSampleCount = 1u;
    d.supportIndirectCommandBuffers = true;
    return d;
}

// 2. Premultiplied Alpha Hair / Glass Pipeline (RGBA16F HDR + Alpha Blending)
RenderPsoDesc makeTransparentRenderDesc( bool enableSubsurface ) {
    RenderPsoDesc d{};
    d.libraryName = "SurfaceShaders";
    d.vertexFunction = "transparentVert";
    d.fragmentFunction = "transparentFrag";
    d.fragmentConstants = { FunctionConstantSpec::makeBool( 0u, enableSubsurface ) };

    RenderColorAttachmentSpec hdr{};
    hdr.pixelFormat = MTLPixelFormatRGBA16Float;
    hdr.blendingEnabled = true;
    hdr.srcRgb = MTLBlendFactorOne;
    hdr.dstRgb = MTLBlendFactorOneMinusSourceAlpha;
    hdr.rgbOp = MTLBlendOperationAdd;
    hdr.srcAlpha = MTLBlendFactorOne;
    hdr.dstAlpha = MTLBlendFactorOneMinusSourceAlpha;
    hdr.alphaOp = MTLBlendOperationAdd;
    hdr.writeMask = MTLColorWriteMaskAll;

    d.colorAttachments = { hdr };
    d.depthPixelFormat = MTLPixelFormatDepth32Float;
    return d;
}

// 3. Depth-Only Cascaded Shadow Map Pipeline (Empty fragmentFunction -> fragmentFunction = nil!)
RenderPsoDesc makeShadowDepthOnlyDesc( bool alphaTested ) {
    RenderPsoDesc d{};
    d.libraryName = "ShadowShaders";
    d.vertexFunction = "shadowVert";
    d.fragmentFunction = alphaTested ? "shadowAlphaTestFrag" : ""; // Empty string -> depth-only!
    d.depthPixelFormat = MTLPixelFormatDepth32Float;
    return d;
}
```

### 16.2 Spatial Zone Activation → `ShaderBundleReadyEvent` Sequence Flow

```mermaid
sequenceDiagram
    participant RSE as ResourceStreamEngine
    participant SPS as ShaderPipelineStreamer
    participant Metal as Metal 18C Async Compiler
    participant EB as EventBus (Domain 7)
    participant Game as Gameplay / Zone Renderer

    Note over RSE,SPS: Boot / World Registration
    RSE->>SPS: registerZoneManifest(zoneUuid, psoHandles[])
    SPS->>SPS: Increment unnotifiedZoneCount (if handles non-empty)

    Note over RSE,Game: Camera Enters loadRadiusCm (or Predicted Lead Position)
    RSE->>SPS: prefetchZone(zoneUuid, zonePriority)
    SPS->>SPS: Unloaded handles -> PsoState::Fallback, push to pendingQueue
    loop Frames N .. N+K (0.00 us Main-Thread Stall!)
        Game->>SPS: resolveRender(zonePsoHandle)
        SPS-->>Game: Returns Tier-0 Fallback PSO (state = Fallback)
        RSE->>SPS: tick(budget.maxPsoSubmitsPerFrame)
        SPS->>Metal: submitAsyncCompile() up to maxConcurrentCompiles
        Metal-->>SPS: completionHandler pushes AsyncResult to AsyncMailbox
        SPS->>SPS: Swap completedScratch, promote Resident, flag kHotFlagNeedsArchiveBake
    end
    Note over SPS: Final PSO in zoneManifest becomes Resident!
    SPS->>SPS: zm.notifiedReady = true, --unnotifiedZoneCount
    SPS-->>RSE: report.newlyReadyZones.push_back(zoneUuid)
    RSE->>RSE: invalidateSafeZone()
    RSE->>EB: tryPublish(ShaderBundleReadyEvent{zoneUuid, count, hits, asyncDone})
    Game->>EB: drain<ShaderBundleReadyEvent>() -> Zone 100% specialized!
    Game->>SPS: resolveRender(zonePsoHandle)
    SPS-->>Game: Returns Tier-1 Specialized PSO (state = Resident)
```

---

## 17. Telemetry Math, Scalability Budgeting & CI Regression Gates

### 17.1 Exact Latency Percentile & Telemetry Semantics

`ShaderPipelineStreamer::telemetry()` (`ShaderPipelineStreamer.hpp:480-487, 2085-2092`) computes exact nearest-rank percentiles over `hitLatenciesUs` (populated on archive hits in `compileTier0*` and `prewarmBatchCompute`) and `missLatenciesUs` (populated on cold compiles in `compileTier0*` and `prewarmBatchCompute`):

$$\text{idx}(N, p) = \min\!\big(N - 1, \; \lceil p \cdot N \rceil - 1\big)$$

- `p50ArchiveHitUs = percentile(hitLatenciesUs, 0.50)` — verifies whether binary archive lookups stay near the `AGXMetalG17X` `~10.4 µs` warm floor rather than silently falling back to multi-millisecond AIR compiles.
- `p99ArchiveHitUs = percentile(hitLatenciesUs, 0.99)` — exposes tail OS scheduling or archive page-fault spikes.
- `p50ColdMissUs` / `p99ColdMissUs` — tracks raw AIR → Apple GPU machine-code compilation time for CI shader-complexity budgets.
- `maxMainThreadStallUs` — tracks the worst-case main-thread time spent inside `requestAsyncCompute()`, `requestAsyncRender()`, and non-idle `tick()` calls.

### 17.2 Memory Scalability Calculator (`1,000` to `50,000` Compute PSOs)

Because `ComputeHotSlot` (`24 B`), `ComputeColdMeta` (`20 B`), and packed `constPool` (`12 B/const`) grow linearly with zero per-PSO heap allocations (`std::string` / `std::vector` headers eliminated):

| Cached Compute PSOs (2-Const Avg) | `computeHot` (`24 B`) | `computeCold` (`20 B`) | `constPool` (`24 B`) | OrraMetal Total (`68 B/PSO`) | UE 5.9 Ref (`~960 B/PSO`) | RAM Saved |
| :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `256` (small level) | `6.0 KiB` | `5.0 KiB` | `6.0 KiB` | **`17.0 KiB`** | `240 KiB` | `223 KiB` |
| `1,024` (district) | `24.0 KiB` | `20.0 KiB` | `24.0 KiB` | **`68.0 KiB`** | `960 KiB` | `892 KiB` |
| `10,000` (open world) | `234 KiB` | `195 KiB` | `234 KiB` | **`664 KiB`** | `9.38 MiB` | **`8.73 MiB`** |
| `50,000` (AAA mega-title) | `1.14 MiB` | `977 KiB` | `1.14 MiB` | **`3.24 MiB`** | `45.78 MiB` | **`42.54 MiB`** |

**Index Width Limits to Respect in Very Large Projects:**
- `constPoolMeta` packs `(c.index & 0xFFFFu) << 16 | (uint32_t(c.dataType) & 0xFFFFu)` → function constant indices `0..65,535`.
- `ComputeColdMeta::libId` and `fnNameId` are `uint16_t` → up to `65,535` distinct registered `MTLLibrary` instances and `65,535` unique kernel function names.
- `ComputeHotSlot::libraryGeneration` is `uint16_t` (wraps after `65,535` live hot-reloads of a single library in one session).
- `PsoKey` is 128-bit (`lo`, `hi`) → birthday collision probability across `50,000` PSOs is $< 10^{-29}$.

### 17.3 Mandatory CI Verification Gates (`StreamingEngineTest.mm` Suite 3 & Suite 5)

Every shader pipeline change should pass the five automated gates proven in `StreamingEngineTest.mm`:
1. **Strict Negative Control (`BinaryArchiveMiss`):** Calling `compileTier0Compute(uncachedDesc, /*requireArchiveHit=*/true)` MUST fail with `StreamError::BinaryArchiveMiss` (`line 868-870`).
2. **Deterministic Deduplication:** Issuing `32` identical `compileTier0Compute()` requests MUST return the exact same `PsoHandle` and increment `telemetry().dedupHitCount` by `>= 32` (`line 886-898`).
3. **Zero-Stall Fallback → Resident Promotion & GPU Output Parity:** Before `drainAllAsync()`, `resolveCompute()` / `resolveRender()` MUST return `pipeline != nil && state == PsoState::Fallback`; after draining, executing the specialized Tier-1 compute PSO on GPU MUST produce the exact specialized output (`101 * 2.5 + 5 = 257.5`, `line 910-943`).
4. **Live Hot-Reload Continuity & V2 GPU Output Parity:** `reloadLibrary("StreamShaders", libV2)` MUST keep `pipeline != nil && state == PsoState::Fallback` during async rebuild, then swap to `PsoState::Resident` producing exact V2 GPU output (`1000 + 257.5 = 1257.5`, `line 945-957`).
5. **Memory Footprint Regression Gate:** `psoMemFp.bytesPerComputePso < 96.0` (actual `68.0 B/PSO` on 2-constant variants, `line 2143`).

---

## 18. Header-vs-Config & Implementation Audit Notes

The following subtle behaviors in `ShaderPipelineStreamer.hpp` were audited directly from disk so engineers never hit surprises:

1. **Zero Header-vs-Config Mismatch on `shader_pipeline_streamer_config.json`:** All 4 JSON keys (`max_concurrent_compiles = 16`, `max_submits_per_tick = 8`, `maximize_concurrent_compilation = true`, `auto_populate_archive = true`) match `ShaderStreamerConfig` C++ defaults verbatim, and all 4 keys inside `resource_stream_engine_config.json -> shader_streamer` also match verbatim.
2. **Metal 4 `supportIndirectCommandBuffers` Omission (`ShaderPipelineStreamer.hpp:1098-1103, 1249-1253, 1416-1420`):** The Metal 4 compute descriptor builders (`bakeAndSaveMtl4Archive`, `prewarmBatchCompute`, `prewarmBatchComputeAsync`) copy `threadGroupSizeIsMultipleOfThreadExecutionWidth` and `maxTotalThreadsPerThreadgroup`, but do not explicitly set `supportIndirectCommandBuffers` on `MTL4ComputePipelineDescriptor` (which is configured via `MTL4IndirectCommandBufferSupportState` in Metal 4). For compute kernels dispatched from Indirect Command Buffers (ICBs), use the Metal 3 path (`preferMtl4Archive = false`) until ICB support state is added to the Metal 4 builder.
3. **Metal 4 `MTL4Archive` Scope:** `bakeAndSaveMtl4Archive()`, `prewarmBatchCompute()`, and `prewarmBatchComputeAsync()` currently target `ComputePsoDesc` batches; `RenderPsoDesc` uses Metal 3 `MTLBinaryArchive` (`addRenderToArchive`, `compileTier0Render`, `requestAsyncRender`).
4. **`prewarmBatchComputeAsync()` Archive-Hit Telemetry (`ShaderPipelineStreamer.hpp:1509`):** Every successfully hydrated PSO in `prewarmBatchComputeAsync()` increments `stats.archiveHitCount` even when `requireArchiveHit == false` triggered a fallback cold compile inside `MTL4Compiler` or Metal 3 async; use `compileTier0*` or `prewarmBatchCompute(..., requireArchiveHit=true)` when strict hit-rate accounting is required.
5. **Cross-Manual References:** See [`TextureAndAssetStreaming.md`](TextureAndAssetStreaming.md) for `ResourceStreamEngine` spatial zone scheduling, `.orrapak`, `.orst`, and `.orgt` GPU-direct texture streaming (which itself uses function-constant `kOrgtModeMask [[function_constant(0)]]` specialization!).

---

## Appendix A: Complete Method-to-`StreamError` Failure Contract Matrix

Every fallible method in `ShaderPipelineStreamer` returns `engine::fx::Result<T, StreamError>` with zero C++ exceptions on the runtime path. Use this exact contract table when writing callers, error telemetry, and automated negative controls:

| Method | Possible `StreamError` Values | Exact Condition & Recovery Action |
| --- | --- | --- |
| `initialize(gpu, config)` | `MetalDeviceUnavailable`, `BinaryArchiveError` | `gpu == nil`, or `[device newBinaryArchiveWithDescriptor:]` failed. Fatal at startup; verify Metal device creation. |
| `registerLibrary(name, lib)` | `InvalidArgument` | Uninitialized streamer, `name.empty()`, or `lib == nil`. |
| `loadLibraryFromURL(name, path)` | `InvalidArgument`, `ShaderLibraryError` | Empty `name`/`path`, or `[device newLibraryWithURL:error:]` failed (missing/corrupt `.metallib` or incompatible AIR target). |
| `loadLibraryFromData(name, bytes)` | `InvalidArgument`, `ShaderLibraryError` | Empty span/name, or `[device newLibraryWithData:error:]` failed (corrupt embedded `.metallib` inside `.orrapak`). |
| `loadLibraryFromSource(name, src)` | `InvalidArgument`, `ShaderLibraryError` | Empty `src`, or MSL syntax/type compile error under `MTLMathModeSafe` + `MTLMathFloatingPointFunctionsFast`. |
| `reloadLibrary(name, newLib)` | `InvalidArgument`, `AssetNotFound` | Uninitialized/`newLib == nil`, or `name` was never registered via `registerLibrary`/`loadLibraryFrom*`. |
| `openBinaryArchive(path)` | `InvalidArgument`, `IoOpenFailed`, `BinaryArchiveError` | `path.empty()`, `::access(path, R_OK) != 0` (file absent — fall back safely to writable archive from `initialize()`), or corrupt/wrong-GPU archive rejected by Metal. |
| `bakeAndSaveMtl4Archive(path, descs)` | `InvalidArgument`, `BinaryArchiveError`, `PipelineCompileFailed`, `IoWriteFailed`, `UnsupportedPlatform` | Empty inputs, serializer allocation failed, any worker failed to compile a descriptor, atomic `std::rename()` failed, or running on macOS `< 26.0` / SDK `< 260000`. |
| `openMtl4Archive(path)` | `InvalidArgument`, `IoOpenFailed`, `BinaryArchiveError`, `UnsupportedPlatform` | Unreadable file, invalid `.mtl4archive`, or macOS `< 26.0`. |
| `prewarmBatchCompute(descs, reqHit, preferM4)` | `InvalidArgument`, `ShaderLibraryError`, `BinaryArchiveMiss`, `PipelineCompileFailed` | Uninitialized, missing library/function, archive miss when `requireArchiveHit == true` (both M4 and M3), or cold compile failure. |
| `prewarmBatchComputeAsync(descs, reqHit, preferM4)` | `InvalidArgument`, `ShaderLibraryError`, `BinaryArchiveMiss`, `PipelineCompileFailed` | Same failure codes; note that M4 `MTL4Compiler` path runs only when `reqHit == false`. |
| `saveBinaryArchive(path)` | `InvalidArgument`, `BinaryArchiveError`, `IoWriteFailed` | Uninitialized/empty path, `[binaryArchive serializeToURL:tmpUrl]` failed, or `std::rename(tmp, path)` failed (`.tmp` unlinked cleanly). |
| `addComputeToArchive(desc)` / `addRenderToArchive(desc)` | `InvalidArgument`, `ShaderLibraryError`, `BinaryArchiveError` | Uninitialized, missing library/function, or Metal archiver rejected the descriptor. |
| `compileTier0Compute(desc, reqHit)` / `compileTier0Render(desc, reqHit)` | `InvalidArgument`, `ShaderLibraryError`, `BinaryArchiveMiss`, `PipelineCompileFailed` | Missing library/function, strict archive miss when `reqHit == true`, or Metal compilation failure. |
| `requestAsyncCompute(...)` / `requestAsyncRender(...)` | `InvalidArgument`, `ShaderLibraryError` | Uninitialized or unregistered `desc.libraryName` (note: function-name validity is checked during async submission in `submitAsyncCompile()`, transitioning the slot to `PsoState::Failed` and incrementing `stats.asyncFailedCount`). |
| `registerZoneManifest(zoneUuid, handles)` | `InvalidArgument` | Uninitialized or null `zoneUuid`. |

---

## Appendix B: Archive Lifecycle, GPU/OS Compatibility & Incremental Delta Strategy

### B.1 How Apple Silicon Binary Archives Behave Across Hardware & OS Updates

Metal `MTLBinaryArchive` (`.binarchive`) and Metal 4 `MTL4Archive` (`.mtl4archive`) store compiled **GPU family ISA binaries** (e.g., Apple GPU Family 9 / M5 Max `AGXMetalG17X`) keyed by the exact hash of:
1. The compiled AIR bitcode (`MTLLibrary` function body + compile options);
2. Specialized `MTLFunctionConstantValues`;
3. Pipeline descriptor state (color/depth/stencil pixel formats, blend ops, MSAA `rasterSampleCount`, `threadGroupSizeIsMultipleOfThreadExecutionWidth`, `maxTotalThreadsPerThreadgroup`, `supportIndirectCommandBuffers`).

**Operational Consequences for Shipping Titles:**
- **Compile Options Parity Is Mandatory:** Notice that `ShaderPipelineStreamer::loadLibraryFromSource()` (`line 962-964`) compiles with:
  ```objc
  opts.mathMode = MTLMathModeSafe;
  opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;
  ```
  If your offline archive baker compiles `.metallib` with `-ffast-math` or different math modes than runtime, the AIR hash changes and **every single lookup will trigger `BinaryArchiveMiss`**! Always bake binary archives against the **exact byte-identical `.metallib`** shipped in the application bundle.
- **Per-GPU-Family / OS-Version Archive Naming:** Include the GPU architecture name and macOS build version in your local user-cache filename (e.g. `Saved/Shaders/pso_cache_<gpuName>_<osBuild>.binarchive`) while shipping a baseline offline archive per target Apple Silicon family (`Apple9` / M3–M5).
- **Zero-Hitch Incremental Delta Persistence:**
  1. Boot opens the user delta archive (or falls back to the shipped archive, or `initialize()`'s writable empty archive on first launch).
  2. During gameplay, `auto_populate_archive = true` records Tier-0 cold misses immediately and marks newly async-compiled Tier-1 PSOs with `kHotFlagNeedsArchiveBake` (`computeHot`) or `needsArchiveBake = true` (`renderSlots`) — incurring **0 µs of archiver overhead during gameplay frames**.
  3. On level exit, pause screen, or clean shutdown, if `isArchiveDirty()` is true, call `saveBinaryArchive(userDeltaPath)` once. It flushes all flagged PSOs off-gameplay and atomically replaces the file via `.tmp` + `std::rename()`, so the next launch hits `~10.4 µs` warm archive hydration across 100% of encountered variants!

### B.2 Lifecycle Decision Flow for First-Run vs Warm-Run vs OS-Upgrade

```mermaid
flowchart TD
    Boot["App Launch: initialize(gpu, cfg)"] --> LoadLib["loadLibraryFromURL('Game', shipped.metallib)"]
    LoadLib --> TryUser{"openBinaryArchive(userDeltaPath)\nMatches GPU + OS?"}
    TryUser -- "Ok" --> TryM4{"macOS 26+ AND\nopenMtl4Archive(userM4Path)?"}
    TryUser -- "IoOpenFailed / BinaryArchiveError" --> TryShip{"openBinaryArchive(shippedArchivePath)?"}
    TryShip -- "Ok" --> TryM4
    TryShip -- "Miss / Stale OS" --> Empty["Keep initialize() Writable\nOrraShaderBinaryArchive"] --> BootT0
    TryM4 -- "Ok" --> Prime["Warmup 1 Unrelated Variant\n(Prime 6x MTL4Compiler XPC Pool)"] --> BootT0
    TryM4 -- "Unavailable / Missing" --> BootT0["compileTier0Compute/Render\n(requireArchiveHit=false on user box,\ntrue in CI Archive Gate!)"]
    BootT0 --> Play["Gameplay: requestAsync + prefetchZone + tick()\n0.00 us Stall (Tier-0 Fallback -> Tier-1 Resident)"]
    Play --> Exit{"Pause / Level Exit / Shutdown\nAND isArchiveDirty()?"}
    Exit -- "Yes" --> Save["saveBinaryArchive(userDeltaPath)\nFlushes kHotFlagNeedsArchiveBake + Atomic rename()"]
    Exit -- "No" --> Done["Clean Exit"]
    Save --> Done
```

---

## Appendix C: End-to-End Specialized MSL + Tier-0/Tier-1 Compute & Render Integration

The complete example below demonstrates how a single MSL file serves both **Tier-0 boot fallbacks** and **dead-code-eliminated Tier-1 specialized variants**, integrated into `ResourceStreamEngine` spatial zones with `ShaderBundleReadyEvent` notification:

### C.1 Unified MSL Shader Using `is_function_constant_defined`

```metal
#include <metal_stdlib>
using namespace metal;

// Canonical function-constant indices (sorted zero-alloc by KeyHasher128 for <= 32 constants)
constant uint kMaterialFeatureMask [[function_constant( 0 )]];
constant float kRoughnessScale     [[function_constant( 1 )]];

constant bool kHasFeatureMask = is_function_constant_defined( kMaterialFeatureMask );
constant bool kEnableWetSheen = !kHasFeatureMask || ( ( kMaterialFeatureMask & ( 1u << 0u ) ) != 0u );
constant bool kEnableSubsurf  = !kHasFeatureMask || ( ( kMaterialFeatureMask & ( 1u << 1u ) ) != 0u );
constant bool kEnableAniso    = !kHasFeatureMask || ( ( kMaterialFeatureMask & ( 1u << 2u ) ) != 0u );

struct SurfaceVertexOut {
    float4 position [[position]];
    float3 normalWs;
    float2 uv;
};

kernel void evaluateSurfaceLighting( const device float4* gbufAlbedo [[buffer( 0 )]],
                                     device float4* outRadiance      [[buffer( 1 )]],
                                     uint tid [[thread_position_in_grid]] ) {
    float4 c = gbufAlbedo[tid];
    // Dead-code-eliminated at compile time in Tier-1 variants; all branches live in Tier-0 uber fallback!
    if ( kEnableWetSheen ) {
        c.rgb += float3( 0.04f ) * kRoughnessScale;
    }
    if ( kEnableSubsurf ) {
        c.r *= 1.06f;
    }
    if ( kEnableAniso ) {
        c.b *= 0.98f;
    }
    outRadiance[tid] = c;
}

vertex SurfaceVertexOut surfaceBaseVert( uint vid [[vertex_id]] ) {
    const float2 tri[3] = { float2( -1.0f, -1.0f ), float2( 3.0f, -1.0f ), float2( -1.0f, 3.0f ) };
    SurfaceVertexOut o;
    o.position = float4( tri[vid % 3u], 0.0f, 1.0f );
    o.normalWs = float3( 0.0f, 0.0f, 1.0f );
    o.uv = tri[vid % 3u] * 0.5f + 0.5f;
    return o;
}

fragment float4 surfaceBaseFrag( SurfaceVertexOut in [[stage_in]] ) {
    float3 col = float3( in.uv, 0.5f );
    if ( kEnableWetSheen ) col *= 1.1f;
    return float4( col, 1.0f );
}
```

### C.2 Objective-C++20 Registration, Zone Binding & Event Consumption

```objc
#import <Metal/Metal.h>
#include "Engine/Core/EventBus.hpp"
#include "Engine/Streaming/ResourceStreamEngine.hpp"

using namespace engine;
using namespace engine::streaming;

void wireZoneShaders( ResourceStreamEngine& streamEngine,
                      events::EventBus& bus,
                      const core::Uuid& courtyardZoneId,
                      const std::string& surfaceMetallibPath ) {
    // 1. Register library & mount archive
    (void)streamEngine.shaders().loadLibraryFromURL( "SurfaceLib", surfaceMetallibPath );
    (void)streamEngine.shaders().openBinaryArchive( "Saved/Shaders/surface.binarchive" );

    // 2. Compile Tier-0 Uber Fallbacks synchronously at boot (all feature bits enabled: 0x7u)
    ComputePsoDesc uberCompute{};
    uberCompute.libraryName = "SurfaceLib";
    uberCompute.functionName = "evaluateSurfaceLighting";
    uberCompute.constants = {
        FunctionConstantSpec::makeUInt( 0u, 0x7u ),
        FunctionConstantSpec::makeFloat( 1u, 1.0f ),
    };
    uberCompute.threadGroupSizeIsMultipleOfExecutionWidth = true;
    const PsoHandle tier0Compute = streamEngine.registerPsoTier0Compute( uberCompute, false ).value();

    RenderPsoDesc uberRender{};
    uberRender.libraryName = "SurfaceLib";
    uberRender.vertexFunction = "surfaceBaseVert";
    uberRender.fragmentFunction = "surfaceBaseFrag";
    uberRender.fragmentConstants = { FunctionConstantSpec::makeUInt( 0u, 0x7u ) };
    RenderColorAttachmentSpec hdrTarget{};
    hdrTarget.pixelFormat = MTLPixelFormatRGBA16Float;
    uberRender.colorAttachments = { hdrTarget };
    uberRender.depthPixelFormat = MTLPixelFormatDepth32Float;
    const PsoHandle tier0Render = streamEngine.registerPsoTier0Render( uberRender, false ).value();

    // 3. Register deferred Tier-1 Specialized Zone Variants (dry stone: mask = 0x0u, wet cobble: mask = 0x1u)
    ComputePsoDesc dryCompute = uberCompute;
    dryCompute.constants = {
        FunctionConstantSpec::makeUInt( 0u, 0x0u ),
        FunctionConstantSpec::makeFloat( 1u, 0.85f ),
    };
    const PsoHandle dryTier1 = streamEngine.registerPsoAsyncCompute(
        dryCompute, tier0Compute, /*priority=*/4.0f, /*deferUntilPrefetch=*/true ).value();

    RenderPsoDesc wetRender = uberRender;
    wetRender.fragmentConstants = { FunctionConstantSpec::makeUInt( 0u, 0x1u ) };
    const PsoHandle wetRenderTier1 = streamEngine.registerPsoAsyncRender(
        wetRender, tier0Render, /*priority=*/4.0f, /*deferUntilPrefetch=*/true ).value();

    // 4. Attach Tier-1 handles to spatial zone (ResourceStreamEngine triggers prefetchZone automatically!)
    ZoneStreamingDescriptor zd{};
    zd.zoneUuid = courtyardZoneId;
    zd.centerCm = simd_make_float3( 4000.0f, 0.0f, 0.0f );
    zd.radiusCm = 2000.0f;
    zd.psoHandles = { dryTier1, wetRenderTier1 };
    (void)streamEngine.registerZone( zd );

    // 5. Subscribe to ShaderBundleReadyEvent on wait-free EventBus
    auto shaderCursor = bus.subscribe<ShaderBundleReadyEvent>();
    (void)shaderCursor; // Drain after bus.flush() each frame to observe zone 100% specialization!
}
```

---

## Appendix D: `KeyHasher128` Bit-Exact Walkthrough & Production Warm-Cache Diagnostic Checklist

### D.1 Exact `KeyHasher128` Mixing Trace & Tail-Load Inlining

To verify cross-platform and cross-build determinism (e.g., comparing offline baker `PsoKey` values against live runtime telemetry), `ShaderPipelineStreamer::KeyHasher128` (`ShaderPipelineStreamer.hpp:250-349`) executes the exact following mixing pipeline:

1. **Initialization:**
   - `lo = 0x9e3779b97f4a7c15ULL` (64-bit golden ratio constant)
   - `hi = 0xbf58476d1ce4e5b9ULL` (SplitMix64 multiplier 1)
2. **Word Mixing (`mixU64(uint64_t v)`):**
   ```cpp
   lo ^= v;
   const __uint128_t prod = __uint128_t( lo ) * 0x9e3779b97f4a7c15ULL;
   lo = uint64_t( prod ) ^ hi;
   hi = uint64_t( prod >> 64 ) ^ ( v + 0x94d049bb133111ebULL );
   ```
   Every input word diffuses across all 128 state bits in a single ARM64 `MUL` + `UMULH` pair (2 cycles latency, 1 cycle throughput on Apple M5 Max Super cores).
3. **Byte Span Mixing (`mixBytes(const void* p, size_t n)`):**
   - First mixes `uint64_t(n)` so length prefixes prevent extension collisions (e.g., `("foo", "bar")` vs `("foob", "ar")`).
   - Consumes full 8-byte little-endian words via `std::memcpy(&w, b + i, 8)`.
   - Consumes remaining `rem = n & 7` bytes using three constant-width branches (`if (rem & 4)`, `if (rem & 2)`, `if (rem & 1)`) shifted into `uint64_t tail`. Because every `memcpy` length is a compile-time constant (`4`, `2`, `1`), Clang emits native `LDR W`, `LDRH`, `LDRB` instructions with **zero calls to `_memcpy` PLT stubs** — the single largest contributor to `getOrRequestComputePso()` hitting **`15.4 ns`** end-to-end!
4. **Finalization (`finish()`):**
   ```cpp
   const __uint128_t a = __uint128_t( lo ^ 0x27d4eb2f165667c5ULL ) * 0xbf58476d1ce4e5b9ULL;
   const __uint128_t b = __uint128_t( hi ^ 0xd3a2646cfd7046c5ULL ) * 0x94d049bb133111ebULL;
   return PsoKey{ uint64_t( a ) ^ uint64_t( b >> 64 ), uint64_t( b ) ^ uint64_t( a >> 64 ) };
   ```
5. **Exact Bit-Packing of `RenderColorAttachmentSpec` inside `renderKey()` (`lines 904-910`):**
   ```text
   63        56 55       48 47        40 39       32 31      24 23      16 15       8 7         0
   +-----------+-----------+------------+-----------+----------+----------+----------+-----------+
   | writeMask |  alphaOp  |  dstAlpha  |  srcAlpha |   rgbOp  |  dstRgb  |  srcRgb  | blendEnab |
   +-----------+-----------+------------+-----------+----------+----------+----------+-----------+
   ```
   Preceded by `mixU64(uint64_t(a.pixelFormat))`, ensuring every blend factor, write mask, and attachment pixel format participates deterministically in `PsoKey`.

### D.2 Feature & Capability Parity Matrix: Metal 3 (`MTLBinaryArchive`) vs Metal 4 (`MTL4Archive`)

| Capability | Metal 3 Path (`MTLBinaryArchive`) | Metal 4 Path (`MTL4Archive` + `MTL4Compiler`) |
| --- | --- | --- |
| **Minimum macOS / SDK** | macOS 13.0+ (`shouldMaximizeConcurrentCompilation` macOS 13.3+) | macOS 26.0+ & SDK `>= 260000` (`UnsupportedPlatform` otherwise) |
| **Compute PSO Hydration** | Full (`compileTier0Compute`, `requestAsyncCompute`, `prewarmBatchCompute`, `prewarmBatchComputeAsync`) | Full batch (`bakeAndSaveMtl4Archive`, `prewarmBatchCompute`, `prewarmBatchComputeAsync`) |
| **Render PSO Hydration** | Full (`compileTier0Render`, `requestAsyncRender`, `addRenderToArchive`) | Uses Metal 3 `MTLBinaryArchive` path |
| **Strict `BinaryArchiveMiss` Enforcement** | `MTLPipelineOptionFailOnBinaryArchiveMiss` (sync & async) | `[MTL4Archive newComputePipelineStateWithDescriptor:]` in `prewarmBatchCompute(reqHit=true)` only |
| **Incremental Runtime Delta Writes** | Supported via `autoPopulateArchive` + deferred `saveBinaryArchive()` | Offline / batch capture via `bakeAndSaveMtl4Archive()` (`MTL4PipelineDataSetSerializer`) |
| **Zero-Hitch Live `.metallib` Hot-Reload** | Full (`reloadLibrary()` rotates to `OrraHotReloadBinaryArchive`) | Rebuild `.mtl4archive` offline after shader library iteration |
| **Indirect Command Buffer (`ICB`) Flag** | Explicitly forwarded on compute & render descriptors | Not yet forwarded on `MTL4ComputePipelineDescriptor` (use Metal 3 for ICB compute) |
| **Parallelism Architecture** | `device.shouldMaximizeConcurrentCompilation = YES` + SuperCluster async fan-out | Persistent `2..6` per-Super-core `id<MTL4Compiler>` pool eliminating mutex convoy |
| **First-Call Process Overhead** | Immediate (`MTLBinaryArchive` maps in-process) | One-time out-of-process XPC compiler daemon boot (prime with 1 boot warmup variant!) |

### D.3 Pre-Ship Studio Shader Warm-Cache Checklist

Before cutting a release candidate or profiling frame pacing on Apple Silicon, verify all seven checks in CI (`StreamingEngineTest` + game smoke run):

1. **Zero Archive Misses on Tier-0 Boot:** Run boot with `requireArchiveHit = true` on every Tier-0 compute and render PSO; assert `telemetry().archiveMissCount == 0`.
2. **Exact `.metallib` Parity:** Confirm offline archive baker and runtime load the exact same SHA-256 `.metallib` (or identical `MTLCompileOptions`: `MTLMathModeSafe` + `MTLMathFloatingPointFunctionsFast`).
3. **XPC Compiler Pool Primed Before First Gameplay Frame:** On macOS 26+, verify `prewarmBatchComputeAsync` was called on the single boot warmup descriptor during splash/loading before any timed gameplay frame begins.
4. **Zero Main-Thread Tier-1 Stalls:** Assert `telemetry().maxMainThreadStallUs` stays below your frame-budget threshold (typically `< 250 µs` on active submit frames, `< 1 ns` on idle frames) and `telemetry().asyncFailedCount == 0`.
5. **Fallback Coverage Complete:** Verify every `requestAsyncCompute()` and `requestAsyncRender()` call passes a valid, boot-resident `tier0Fallback` handle so `resolveCompute()` / `resolveRender()` can never return `nil`.
6. **Memory Budget Discipline:** Inspect `memoryFootprint().bytesPerComputePso` (target `< 96 B`, nominal `68.0 B` for 2-constant variants) and audit `renderSlots.size()` so render permutations remain tightly curated.
7. **Atomic Delta Flush Wired to Clean Shutdown:** Ensure `if (shaders.isArchiveDirty()) shaders.saveBinaryArchive(userCachePath);` executes cleanly on level exit or application termination so player-discovered permutations never recompile on subsequent launches.
