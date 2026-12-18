# OrraMetal Telemetry: Lock-Free Profiler, 3D DebugDraw & Live CVar Console — Studio Engineering Bible

**Subsystems:** `OrraMetal/Engine/Telemetry/` (`Profiler.hpp`, `DebugDraw.hpp`, `Console.hpp`) + `OrraMetal/Engine/Remote/` (`Protocol.hpp`, `Server.hpp`) + `OrraMetal/Game/Runtime/FrameStats.hpp`  
**Mirrored Configs:** `Engine/Config/Telemetry/{profiler_config.json,debug_draw_config.json,console_config.json}`, `Engine/Config/Remote/server_config.json`  
**Target Platform:** Apple Silicon ARM64 (`LP64`, `cntvct_el0` / `cntfrq_el0`, `128 B` cache line, Apple M5 Max `546 GB/s` UMA / `3.2 TFLOP/s` CPU / `30 TFLOP/s` GPU)  
**Verification Suites:** `OrraMetal/tests/ToolingGameplayTier3Test.cpp` (`testProfilerAndPerfettoExport()`, `testDebugDrawAndConsole()`), `OrraMetal/tests/EngineMemoryAuditTest.mm` (`auditTelemetryAndCooker()`)

---

## Table of Contents

1. [Architecture & Zero-Allocation Telemetry Philosophy](#1-architecture--zero-allocation-telemetry-philosophy)
2. [Tooling Selection Decision Tree](#2-tooling-selection-decision-tree)
3. [State Machines & Capture / Remote Execution Pipelines](#3-state-machines--capture--remote-execution-pipelines)
4. [Lock-Free Per-Thread Profiler, GPU Correlation, Causal Tracing & Roofline (`Profiler.hpp`)](#4-lock-free-per-thread-profiler-gpu-correlation-causal-tracing--roofline-profilerhpp)
5. [Zero-Alloc Split-End 3D DebugDraw & Two-Pass Depth/X-Ray Metal Rendering (`DebugDraw.hpp`)](#5-zero-alloc-split-end-3d-debugdraw--two-pass-depthx-ray-metal-rendering-debugdrawhpp)
6. [Typed CVar Registry, Live Command Console & Remote JSON-RPC Execution (`Console.hpp` + `Engine/Remote/`)](#6-typed-cvar-registry-live-command-console--remote-json-rpc-execution-consolehpp--engineremote)
7. [Compiler-Verified ARM64 Binary Layouts & Cache-Line Isolation](#7-compiler-verified-arm64-binary-layouts--cache-line-isolation)
8. [Complete C++ API & Mirrored JSON Configuration Reference](#8-complete-c-api--mirrored-json-configuration-reference)
9. [Production Recipes (Multi-Thread Perfetto, M5 Max Roofline, Two-Pass Metal DebugDraw, Physics/Nav/Stress Overlays, CVars & Live Remote RPC)](#9-production-recipes-multi-thread-perfetto-m5-max-roofline-two-pass-metal-debugdraw-physicsnavstress-overlays-cvars--live-remote-rpc)
10. [Apple M5 Max Memory Budget & Overhead Analysis vs. Unreal Engine 5.9](#10-apple-m5-max-memory-budget--overhead-analysis-vs-unreal-engine-59)
11. [Concurrency, Thread-Safety & Verified Discrepancies](#11-concurrency-thread-safety--verified-discrepancies)
12. [Troubleshooting Playbook](#12-troubleshooting-playbook)

---

## 1. Architecture & Zero-Allocation Telemetry Philosophy

Instrumentation that allocates memory, takes global locks, or calls `mach_absolute_time()` / `gettimeofday()` distorts the very frame times it measures (the observer effect). OrraMetal's telemetry stack enforces **strict zero-allocation, lock-free hot paths** across all three pillars:

1. **`Profiler` (`Engine/Telemetry/Profiler.hpp`):**
   - `ORRA_PROFILE_SCOPE("name")` reads the ARM64 hardware virtual counter `cntvct_el0` directly (`~1–2 ns`, `0` syscalls, `0` atomics, `0` mutexes, `0` heap allocations, `0` string copies) and writes a compact `32 B` `ProfileSample` into the calling thread's dedicated **`128 B` cache-line-aligned `ThreadRing`** via `thread_local gTlsRing`.
   - Complements CPU scopes with three lock-free atomic rings: **GPU pass timing** (`GpuPassSample`, `32 B`), **Causal `fx::Effect` / `EventBus` traces** (`CausalTraceEntry`, `64 B`), and **Apple M5 Max Roofline analysis** (`RooflineSample`, `88 B`).
   - Exports all three timelines (`OrraMetal CPU`, `OrraMetal GPU`, `Causal EffectBus`) into a single self-contained **Chrome Trace Event / Perfetto JSON** file readable in `ui.perfetto.dev` or `chrome://tracing`.
2. **`DebugDraw` (`Engine/Telemetry/DebugDraw.hpp`):**
   - Pre-allocates unified **split-end pools** once at construction: 1-frame immediate primitives grow forward from index `0`, while multi-frame retained primitives grow backward from `cap - 1` using compact `36 B` lines / `48 B` triangles (cutting RAM by **2.3×** vs. storing expanded vertices).
   - `add*()`, `buildDrawLists(mask)`, and `tick(dtSec)` perform **0 heap allocations** and export contiguous `std::span<const DebugVertex>` (`32 B` each) ready for **1 Metal line draw call + 1 Metal solid draw call**.
3. **`Console` (`Engine/Telemetry/Console.hpp`) + `Engine/Remote/Server.hpp`:**
   - Typed `CVar<bool | int32_t | float | std::string>` handles expose **~0.5 ns relaxed-atomic `get()`** and zero-alloc `view()` reads on hot render/sim paths, with automatic `[min, max]` clamping, `NonFiniteFloat` rejection, `isModified()` dirty tracking, `changeGeneration` counters, `onChange(prev, next)` callbacks, lexicographical prefix autocomplete (including zero-alloc `std::span` overload), and bounded command history.
   - Integrates cleanly at the host layer with `engine::remote::Server` (`Engine/Remote/Server.hpp`), which runs a dedicated socket thread over an owner-only (`0600`, `getpeereid`-verified) Unix domain socket and dispatches JSON-RPC 2.0 calls on the main thread during `pump()` (`0` allocs when idle, `2,000 us` frame budget).

### Subsystem Ownership Matrix

| Component | Disk File(s) | Owns | Does NOT Own |
| :--- | :--- | :--- | :--- |
| **CPU/GPU/Causal/Roofline Profiler** | `Engine/Telemetry/Profiler.hpp`, `Engine/Config/Telemetry/profiler_config.json` | `cntvct_el0` hardware timing, per-thread `ThreadRing`s, GPU/Causal/Roofline rings, window-filtered `ScopeStats` percentiles, Chrome/Perfetto JSON formatting & file export, `ORRA_PROFILE_SCOPE` macros | Metal command buffer timestamp query callbacks (Metal host feeds `recordGpuPass`) |
| **Frame Cadence Bridge** | `Game/Runtime/FrameStats.hpp` | `FrameStats` 60 Hz / 120 Hz pacing distributions + `recordFrameStatsToProfiler()` bridge | Per-scope CPU sampling |
| **3D Debug Primitive Collector** | `Engine/Telemetry/DebugDraw.hpp`, `Engine/Config/Telemetry/debug_draw_config.json` | Split-end immediate/retained pools (`CompactLine`, `CompactTri`, `DebugTextAnchor`), 13 geometry builders, 9 `DebugCategory` bits, `buildDrawLists()` vertex expansion, `tick()` lifetime expiry | Metal PSO / depth-stencil state (renderer owns depth vs. X-ray PSOs) |
| **Typed CVar & Command Console** | `Engine/Telemetry/Console.hpp`, `Engine/Config/Telemetry/console_config.json` | `CVar<T>` slots & handles, clamping/validation, `execute()` parser & built-ins (`set`, `reset`, `resetall`, `list`, `help`), custom commands, autocomplete, bounded history | Socket I/O, on-screen UI overlay, or file config persistence |
| **Remote JSON-RPC Transport** | `Engine/Remote/{Protocol,Server}.hpp`, `Engine/Config/Remote/server_config.json` | Owner-only `AF_UNIX` socket thread, JSON-RPC 2.0 validation (`rpc.describe`, schemas, `Access::Read|Write|Destructive`), bounded inbox/outbox, main-thread `pump()` | CVar storage or command semantics |

### Entity Relationship & Class Topology

```mermaid
erDiagram
    PROFILER ||--o{ THREAD_RING : "up to 32 demand-allocated 128 B rings"
    THREAD_RING ||--o{ PROFILE_SAMPLE : "16384 x 32 B = 512 KiB per active thread"
    PROFILER ||--o{ GPU_PASS_SAMPLE : "2048 x 32 B = 64 KiB atomic ring"
    PROFILER ||--o{ CAUSAL_TRACE_ENTRY : "4096 x 64 B = 256 KiB atomic ring"
    PROFILER ||--o{ ROOFLINE_SAMPLE : "512 x 88 B = 44 KiB atomic ring"
    DEBUG_DRAW ||--o{ COMPACT_LINE : "split-end pool (32768 x 36 B)"
    DEBUG_DRAW ||--o{ COMPACT_TRI : "split-end pool (8192 x 48 B)"
    DEBUG_DRAW ||--o{ DEBUG_TEXT_ANCHOR : "split-end pool (1024 x 88 B)"
    DEBUG_DRAW ||--o{ DEBUG_VERTEX : "contiguous 32 B GPU export spans"
    CONSOLE ||--o{ CVAR_SLOT : "TypedCVarSlot<T> / StringCVarSlot"
    CONSOLE ||--o{ COMMAND_ENTRY : "named CommandFn handlers"
    REMOTE_SERVER ||--o{ RPC_METHOD : "JSON-RPC 2.0 host bridge to Console & Profiler"
```

```mermaid
classDiagram
    class Profiler {
        -unique_ptr~ThreadRing[]~ rings
        -vector~unique_ptr~ProfileSample[]~~ threadBuffers
        -vector~GpuPassSample~ gpuRing
        -vector~CausalTraceEntry~ causalRing
        -vector~RooflineSample~ rooflineRing
        +global() Profiler
        +bindCurrentThread(name) Result
        +recordGpuPass(name, startNs, endNs, q) void
        +recordCausal(tick, sys, ev, ent, durNs, ok) void
        +traceEffect(tick, sys, ev, ent, eff) Effect
        +recordRoofline(kernel, flops, bytes, durNs, gpu) RooflineSample
        +computeScopeStats(beginTicks, endTicks) vector~ScopeStats~
        +formatChromeTraceJson(out) void
        +exportChromeTraceJson(path) Result
    }
    class ThreadRing {
        +uint32_t writeCursor
        +uint32_t mask
        +uint32_t capacity
        +uint32_t depth
        +uint32_t threadIdx
        +uint32_t active
        +uint64_t totalWritten
        +ProfileSample* samples
        +char threadName[64]
    }
    class ProfileScope {
        -ThreadRing* ring
        -const char* name
        -uint64_t startTicks
        -uint16_t depth
        -uint16_t category
    }
    class DebugDraw {
        -uint32_t enabledMask
        -vector~CompactLine~ linePool
        -vector~CompactTri~ triPool
        -vector~DebugTextAnchor~ textPool
        -vector~DebugVertex~ gpuLineVerts
        -vector~DebugVertex~ gpuTriVerts
        +addLine(...) void
        +addTriangle(...) void
        +addText(...) void
        +addAabb / addObb / addSphere / addCapsule / addFrustum(...) void
        +addNavMeshPolygon / addStressTensor(...) void
        +buildDrawLists(overrideMask) void
        +tick(dtSec) void
        +lineVertices() span~DebugVertex~
        +solidVertices() span~DebugVertex~
    }
    class Console {
        -vector~unique_ptr~CVarSlotBase~~ cvarStorage
        -FlatHashMap cvarIndex
        -vector~unique_ptr~CommandEntry~~ cmdStorage
        -FlatHashMap cmdIndex
        -vector~string~ historyRing
        +registerBool / Int / Float / String(...) Result
        +registerCommand(name, help, fn) Result
        +findCVar~T~(name) Result
        +execute(line) Result
        +autocomplete(prefix) vector~string_view~
        +modifiedCVars() vector~string_view~
    }
    class RemoteServer {
        -Registry registry_
        -vector~Arrival~ inbox_
        -vector~Departure~ outbox_
        +open(socketPath, cfg, about) Result
        +registry() Registry
        +pump() void
    }
    Profiler *-- ThreadRing : demand-allocates per thread
    ProfileScope ..> ThreadRing : writes via gTlsRing
    RemoteServer ..> Console : host registers console.* RPC methods
    RemoteServer ..> Profiler : host registers profiler.* RPC methods
```

---

## 2. Tooling Selection Decision Tree

Use the decision tree below to pick the exact telemetry mechanism without introducing unnecessary runtime cost or coupling.

```mermaid
flowchart TD
    START["Need to measure, visualize, or tune live engine behavior"] --> Q1{"Measuring execution timing, bandwidth, or event causality?"}
    Q1 -->|Yes| Q1A{"What are you measuring?"}
    Q1A -->|CPU function / loop latency| USE_SCOPE["ORRA_PROFILE_SCOPE / ORRA_PROFILE_SCOPE_CAT (cntvct_el0, ~1-2 ns)"]
    Q1A -->|Metal command buffer / pass time| USE_GPU["Profiler::recordGpuPass() or recordFrameStatsToProfiler()"]
    Q1A -->|fx::Effect or EventBus causality| USE_CAUSAL["Profiler::traceEffect() or recordCausal()"]
    Q1A -->|Memory vs Compute bottleneck on M5 Max| USE_ROOF["Profiler::recordRoofline(kernel, flops, bytes, durNs, isGpu)"]
    Q1 -->|No| Q2{"Visualizing 3D spatial geometry, colliders, frustums, navmesh, or stress tensors?"}
    Q2 -->|Yes| Q2A{"Must geometry survive past the current frame?"}
    Q2A -->|Single frame| USE_DD_IMM["DebugDraw::add*(..., durationSec = 0.0f) -> front immediate pool"]
    Q2A -->|Timed persistence| USE_DD_RET["DebugDraw::add*(..., durationSec > 0.0f) -> back retained pool"]
    Q2A -->|Need Depth-Tested AND X-Ray layers| USE_DD_2P["Partition DebugCategory bits -> two buildDrawLists(mask) passes with Depth & Always PSOs"]
    Q2 -->|No| Q3{"Tuning live scalar/string parameters or triggering dev actions?"}
    Q3 -->|Yes| Q3A{"Read every frame in hot sim / render loop?"}
    Q3A -->|Yes| USE_CVAR["Console::registerBool/Int/Float/String -> cache CVar<T> handle (~0.5 ns get())"]
    Q3A -->|No, imperative action| USE_CMD["Console::registerCommand(name, help, handler)"]
    Q3A -->|Needs external CLI / IDE / agent access| USE_RPC["Expose Console/Profiler via engine::remote::Server Unix socket JSON-RPC 2.0"]
```

---

## 3. State Machines & Capture / Remote Execution Pipelines

### Profiler Thread-Ring & Capture Lifecycle (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> Unbound : "Thread starts (gTlsRing == nullptr)"
    Unbound --> Unbound : "ORRA_PROFILE_SCOPE() is a safe ~1-cycle no-op"
    Unbound --> DemandAllocated : "ScopedProfilerThread / bindCurrentThread(name)"
    DemandAllocated --> ThreadSlotsFull : "slot >= maxThreads or OOM -> ThreadSlotsExhausted"
    ThreadSlotsFull --> Unbound : "ScopedProfilerThread restores prev gTlsRing"

    DemandAllocated --> Recording : "ProfileSample[16384] allocated once (512 KiB)"
    state Recording {
        [*] --> Idle
        Idle --> ScopeActive : "ProfileScope ctor: cntvct_el0 + ++ring->depth"
        ScopeActive --> ScopeActive : "Nested child scope pushes depth"
        ScopeActive --> Idle : "ProfileScope dtor: cntvct_el0, write rings[cursor & mask], ++cursor"
    }

    Recording --> Analyzing : "Frame barrier / producers joined"
    Analyzing --> WindowStats : "computeScopeStats(beginTicks, endTicks)"
    Analyzing --> PerfettoExport : "formatChromeTraceJson() / exportChromeTraceJson(path)"
    WindowStats --> Recording : "Rings remain intact for other consumers"
    PerfettoExport --> Recording : "3 process tracks written (CPU/GPU/Causal)"
    Analyzing --> Resetting : "Profiler::reset() zeroes cursors & updates epochTicks"
    Resetting --> Recording
    Recording --> Unbound : "ScopedProfilerThread dtor restores prev TLS"
```

### Console CVar State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> RegisteredDefault : "registerBool/Int/Float/String (clamped to [min, max])"
    RegisteredDefault --> HotRead : "CVar<T>::get() / view() (~0.5 ns relaxed load)"
    HotRead --> RegisteredDefault

    RegisteredDefault --> ValidatingWrite : "set(v) or execute('cvar val' / 'set cvar val')"
    Modified --> ValidatingWrite : "Subsequent write"

    state ValidatingWrite {
        [*] --> ParseAndCheck
        ParseAndCheck --> Rejected : "NaN/Inf (NonFiniteFloat) or bad syntax (InvalidArgument)"
        ParseAndCheck --> ClampedExchange : "Finite -> clamp [min, max] -> atomic exchange"
    }

    Rejected --> RegisteredDefault : "If previously default (value unchanged)"
    Rejected --> Modified : "If previously modified (value unchanged)"

    ClampedExchange --> Modified : "clamped != defaultValue (modified=true, gen++, onChange)"
    ClampedExchange --> RegisteredDefault : "clamped == defaultValue (modified=false, onChange if changed)"

    Modified --> RegisteredDefault : "reset <cvar> / resetall / CVar::reset()"
```

### Profiler Lock-Free Capture → Chrome / Perfetto JSON Pipeline (`flowchart LR`)

```mermaid
flowchart LR
    T0["Thread 0 (Main)\ngTlsRing -> ThreadRing[0] (128 B)\n512 KiB Sample Ring"] --> AGG["Aggregator (Safe Barrier)\ncomputeScopeStats(t0, t1)\nformatChromeTraceJson()"]
    T1["Thread 1..N (Workers)\ngTlsRing -> ThreadRing[i] (128 B)\nZero False Sharing"] --> AGG
    GPU["Metal Command Buffers +\nFrameStats Bridge"] -->|"recordGpuPass() atomic"| GR["gpuRing\n(2048 x 32 B = 64 KiB)"]
    GR --> AGG
    FX["fx::Effect / EventBus"] -->|"traceEffect() / recordCausal()"| CR["causalRing\n(4096 x 64 B = 256 KiB)"]
    CR --> AGG
    ROOF["Compute / Render Kernels"] -->|"recordRoofline() atomic"| RR["rooflineRing\n(512 x 88 B = 44 KiB)"]
    RR --> STATS["M5 Max Roofline Audit\n(AI, Ridge, Ceiling, Util%)"]
    AGG --> JSON["Chrome / Perfetto JSON\npid=1: OrraMetal CPU\npid=2: OrraMetal GPU\npid=3: Causal EffectBus"]
```

### Remote JSON-RPC Execution Loop (`Engine/Remote/Server.hpp` → `Console` & `Profiler`)

```mermaid
sequenceDiagram
    participant CLI as "External Dev Tool / Agent (AF_UNIX)"
    participant SOCK as "Remote::Server Socket Thread"
    participant MAIN as "Main Simulation Thread"
    participant CON as "telemetry::Console"
    participant PRF as "telemetry::Profiler"

    CLI->>SOCK: Connect Unix socket (0600, getpeereid UID verified)
    CLI->>SOCK: {"jsonrpc":"2.0","id":1,"method":"console.exec","params":{"line":"r.lodBias 2.0"}}\n
    SOCK->>SOCK: Enforce maxRequestBytes (1 MiB) & JSON-RPC 2.0 + maxQueuedRequests (256)
    SOCK->>MAIN: Push Arrival to inbox_ + inboxReady_.store(true, release)

    Note over MAIN: Between simulation steps (0 allocs if inboxReady_ == false)
    MAIN->>MAIN: server->pump() swaps inbox_ -> working_ (2000 us deadline)
    MAIN->>MAIN: Validate params against JSON Schema (mismatch())
    MAIN->>CON: console.execute("r.lodBias 2.0")
    CON->>CON: Parse float -> clamp [0.25, 4.0] -> atomic exchange + onChange()
    CON-->>MAIN: Result::success("2")
    MAIN->>SOCK: Push JSON-RPC result to outbox_ + write wake_ pipe byte
    SOCK-->>CLI: {"jsonrpc":"2.0","id":1,"result":{"output":"2"}}\n

    CLI->>SOCK: {"jsonrpc":"2.0","id":2,"method":"profiler.exportTrace","params":{"path":"/tmp/cap.json"}}\n
    SOCK->>MAIN: Enqueue request
    MAIN->>PRF: profiler.exportChromeTraceJson("/tmp/cap.json")
    PRF-->>MAIN: Result::success(bytesWritten)
    MAIN->>SOCK: Reply with byte count
    SOCK-->>CLI: {"jsonrpc":"2.0","id":2,"result":{"bytes":...}}\n
```

---

## 4. Lock-Free Per-Thread Profiler, GPU Correlation, Causal Tracing & Roofline (`Profiler.hpp`)

### ARM64 Direct Hardware Counter (`cntvct_el0` / `cntfrq_el0`)

On `__aarch64__`, `readHardwareCounter()` executes a single user-space system register read (`Profiler.hpp:59-67`):

```cpp
uint64_t ticks = 0;
asm volatile( "mrs %0, cntvct_el0" : "=r"( ticks ) );
```

- **Frequency:** Queried once via `mrs %0, cntfrq_el0` (cached in `static const uint64_t kFreq`, fallback `24'000'000ull` = `24 MHz`, i.e., `41.67 ns` tick resolution on Apple Silicon; non-ARM64 platforms fall back to `std::chrono::steady_clock` at `1 GHz`).
- **Overflow-safe conversion:** `ticksToNs(ticks)` uses `__uint128_t(ticks) * 1'000'000'000ull / freq` (`Profiler.hpp:82-89`), preventing 64-bit multiplication overflow even after years of uptime.
- **Hot-path cost:** Verified in `ToolingGameplayTier3Test.cpp:252-274` over `100,000` nested `ORRA_PROFILE_SCOPE` calls inside `ZeroAllocScope`: **strictly `0` heap allocations**, **0 atomic RMWs**, **0 mutex acquisitions**, and single-digit nanosecond overhead per scope pair.
- **String lifetime rule:** `ProfileSample::name` stores a raw `const char*` pointer without copying. Always pass **string literals** (`"PhysicsStep"`) or pointers with lifetime exceeding the `Profiler` instance!

### Demand-Allocated Per-Thread Rings & Zero False Sharing

- Each `ThreadRing` is `alignas(128)` (`kProfilerCacheLine = 128u`, matching Apple Silicon M-series L1/L2 cache line size) and measures **exactly `128 bytes`**. Two adjacent worker threads writing to `rings[0]` and `rings[1]` never touch the same cache line.
- **Demand allocation (`Profiler.hpp:306-341`):** Constructing `Profiler` allocates only the `32 × 128 B = 4 KiB` metadata array (`rings`) and keeps `rings[i].samples = nullptr`. The `16,384 × 32 B = 512 KiB` sample array is allocated on first `bindCurrentThread()` / `ScopedProfilerThread` call for each active thread, avoiding `16 MiB` of wasted RAM for idle thread slots.
- **Ring overwrite semantics:** `writeCursor` wraps monotonically via `writeCursor & mask` (power-of-two capacity enforced via `std::bit_ceil(std::max(perThreadSamples, 64u))`). When a thread records more than `capacity` scopes, oldest samples are overwritten seamlessly while `totalWritten` keeps exact lifetime count.

### Window-Filtered Statistics (`computeScopeStats`)

`computeScopeStats(uint64_t beginTicks = 0, uint64_t endTicks = UINT64_MAX)` (`Profiler.hpp:481-541`):
- Collects only completed samples wholly contained in `[beginTicks, endTicks]` (`s.startTicks >= beginTicks && s.endTicks <= endTicks`) — critical for multi-pass capture replays where you isolate a single visual pass without resetting the session ring (`ToolingGameplayTier3Test.cpp:319-350`).
- Computes exact linear-interpolated percentiles (`minNs`, `meanNs`, `p50Ns`, `p95Ns`, `p99Ns`, `maxNs`, `totalNs`) plus `budgetPct60Hz` (`totalNs / 16.6667 ms * 100`) and `budgetPct120Hz` (`totalNs / 8.3333 ms * 100`).
- Returns `std::vector<ScopeStats>` sorted descending by `totalNs` (heaviest hotspots first).

### GPU Correlation, `FrameStats` Bridge & Causal `fx::Effect` Tracing

- **GPU Passes (`recordGpuPass`):** Multi-producer lock-free via `gpuWriteCursor.fetch_add(1u, memory_order_acq_rel)`. Pass Metal `MTLCommandBuffer.GPUStartTime` / `GPUEndTime` converted to nanoseconds relative to session epoch, or use `game::orra::runtime::recordFrameStatsToProfiler(summary)` (`FrameStats.hpp:387-405`), which emits `SaintOrra.GpuMedian`, `SaintOrra.GpuP99`, `SaintOrra.GpuPeak` into `gpuRing` and `FrameStats::DisplayCadenceP99` into `causalRing` with zero allocations.
- **Causal `fx::Effect` Wrapper (`traceEffect`):** Wraps any pure `engine::fx::Effect<T, E, R>` in `fx::defer`, times `eff.run(services)` via `cntvct_el0`, and records `(tick, timestampNs, durationNs, sourceSystem, eventType, targetEntity, sourceSystemId, eventTypeId, succeeded)` into `causalRing` (`pid=3` `"Causal EffectBus"` in Perfetto JSON).

### Apple M5 Max Roofline Telemetry (`recordRoofline`)

`RooflineHardwareSpec` models the Apple M5 Max unified memory architecture (`Profiler.hpp:145-150`):

| Hardware Parameter | Default Value | Derived Ridge Point (`Peak / BW`) |
| :--- | :---: | :---: |
| `peakMemoryBandwidthGBs` | **`546.0 GB/s`** | — |
| `peakCpuFp32Gflops` | **`3,200.0 GFLOP/s`** (18-core NEON/AMX) | **`5.86 FLOP/Byte`** |
| `peakGpuFp32Gflops` | **`30,000.0 GFLOP/s`** (~30 TFLOP/s GPU) | **`54.95 FLOP/Byte`** |
| `cacheLineBytes` | **`128 B`** | — |

For every `recordRoofline(kernelName, flops, bytesMoved, durationNs, isGpu)` call (`Profiler.hpp:414-442`):
- `achievedGflops = flops / max(durationNs, 1e-3)` (since `1 FLOP / 1 ns == 1 GFLOP/s`)
- `achievedBandwidthGBs = bytesMoved / max(durationNs, 1e-3)` (`1 Byte / 1 ns == 1 GB/s`)
- `arithmeticIntensity = bytesMoved > 0 ? flops / bytesMoved : 1e9`
- `ceilingGflops = min(peakCompute, arithmeticIntensity * peakMemoryBandwidthGBs)`
- `utilizationPct = (achievedGflops / ceilingGflops) * 100.0`
- `memoryBound = arithmeticIntensity < ridgePoint`

#### Worked M5 Max Roofline Examples (Verified in `ToolingGameplayTier3Test.cpp:282-290`)

| Kernel | Device | FLOPs | Bytes | Duration | AI (`FLOP/B`) | Ridge | Regime | Achieved | Ceiling | Util % |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| `FluidAdvect` | CPU | `1.0e8` | `1.0e8` | `0.50 ms` | `1.00` | `5.86` | **Memory-bound** | `200 GB/s` (`200 GFLOP/s`) | `546 GFLOP/s` | `36.6%` |
| `SkinningAMX` | CPU | `6.4e9` | `1.0e8` | `4.00 ms` | `64.0` | `5.86` | **Compute-bound** | `1,600 GFLOP/s` (`25 GB/s`) | `3,200 GFLOP/s` | `50.0%` |
| `DeferredLit` | GPU | `6.0e10` | `2.0e9` | `4.00 ms` | `30.0` | `54.95` | **Memory-bound** | `500 GB/s` (`15,000 GFLOP/s`) | `16,380 GFLOP/s` | `91.6%` |

### Chrome Trace Event / Perfetto JSON Output Structure (`Profiler.hpp:544-671`)

`formatChromeTraceJson(std::string& out)` emits strictly escaped JSON with 3 process tracks:
- `pid = 1` (`"OrraMetal CPU"`): `thread_name` metadata + `"ph":"X"` complete events (`ts` in microseconds relative to earliest `minTicks`, `dur` in us, `args: {depth, catId}`).
- `pid = 2` (`"OrraMetal GPU"`): `"cat":"gpu"`, `"ph":"X"`, `tid = queueIndex`.
- `pid = 3` (`"Causal EffectBus"`): `"cat": sourceSystem`, `"name": eventType`, `"ph":"X"` (clamped `dur >= 0.001 us` so instant events remain clickable in Perfetto), `tid = sourceSystemId`, `args: {tick, entityIndex, entityGen, ok}`.

#### Verbatim Perfetto JSON Wire Output Example

```json
{"displayTimeUnit":"ns","metadata":{"device":"Apple M5 Max","cacheLineBytes":128},"traceEvents":[
{"name":"process_name","ph":"M","pid":1,"tid":0,"args":{"name":"OrraMetal CPU"}},
{"name":"process_name","ph":"M","pid":2,"tid":0,"args":{"name":"OrraMetal GPU"}},
{"name":"process_name","ph":"M","pid":3,"tid":0,"args":{"name":"Causal EffectBus"}},
{"name":"thread_name","ph":"M","pid":1,"tid":0,"args":{"name":"M5Max-Main"}},
{"name":"FrameTick","cat":"cpu","ph":"X","ts":0.000,"dur":842.125,"pid":1,"tid":0,"args":{"depth":0,"catId":0}},
{"name":"PhysicsStep","cat":"cpu","ph":"X","ts":12.500,"dur":310.042,"pid":1,"tid":0,"args":{"depth":1,"catId":0}},
{"name":"HiZVisibility","cat":"gpu","ph":"X","ts":100.000,"dur":320.000,"pid":2,"tid":0},
{"name":"CombatImpact","cat":"CombatDomain","ph":"X","ts":418.250,"dur":4.167,"pid":3,"tid":1,"args":{"tick":42,"entityIndex":7,"entityGen":1,"ok":1}}
]}
```

### `FrameStats` 60 Hz / 120 Hz Cadence Engine & Bridge (`Game/Runtime/FrameStats.hpp`)

`FrameStats` tracks presentation & Metal GPU timestamps across a rolling history ring (`default 7,200` frames = `2 minutes` @ 60 fps) with strict cadence auditing:
- **`FrameStats::consume()` (`FrameStats.hpp:314-331`):** Classifies every presentation stamp into `dropped` (`seconds == 0`), `invalidStamp` (`seconds < 0` or non-finite), `nonmonotonic` (`seconds <= last.seconds`), or valid interval feeding `Distribution` (`medianMs`, `p95Ms`, `p99Ms`, `p999Ms`, `peakMs`, `overBudget` > `1/60 s`, `overFloor` > `1/30 s`, plus exact worst `frame`/`tick` receipt). Resumes (`item.receipt.resumed == true`) reset `last` cleanly so pause intervals never pollute percentiles.
- **`recordFrameStatsToProfiler()` (`FrameStats.hpp:387-405`):** Zero-alloc bridge pushing `SaintOrra.GpuMedian`, `SaintOrra.GpuP99`, `SaintOrra.GpuPeak` into `gpuRing`, and `FrameStats::DisplayCadenceP99` into `causalRing` with `succeeded = (failed == 0 && dropped == 0 && display.overFloor == 0)`.

| `FrameStatsConfig` Key (`Runtime/FrameStats`) | C++ Field | Default | Valid Range |
| :--- | :--- | :---: | :---: |
| `history_capacity` | `historyCapacity` | `7200` | `[60, 1000000]` |
| `callback_queue_depth` | `callbackQueueDepth` | `32` | `[4, 256]` |
| `target_fps` | `targetFps` | `60.0` | `[15.0, 240.0]` |
| `simulation_hz` | `simulationHz` | `120.0` | `[30.0, 480.0]` |
| `floor_fps` | `floorFps` | `30.0` | `[10.0, 120.0]` |
| `tolerance_ms` | `toleranceMs` | `0.000001` | `[0.0, 1.0]` |
| `max_ticks_per_frame_budget` | `maxTicksPerFrameBudget` | `2` | `[1, 16]` |
| `max_ticks_per_frame_floor` | `maxTicksPerFrameFloor` | `4` | `[1, 32]` |
| `shutdown_wait_ms` | `shutdownWaitMs` | `100` | `[0, 5000]` |

---

## 5. Zero-Alloc Split-End 3D DebugDraw & Two-Pass Depth/X-Ray Metal Rendering (`DebugDraw.hpp`)

### Unified Split-End Pool Architecture (`DebugDraw.hpp:113-155, 219-273, 483-519`)

Instead of allocating separate vectors for immediate and retained geometry (which wastes half the budget whenever one half is idle), `DebugDraw` stores both lifetimes inside **one contiguous pool per primitive type** (`linePool`, `triPool`, `textPool`):

```text
Index:  0         1         ...  immCount-1  |   FREE SLACK   |  cap-retCount  ...  cap-2      cap-1
        [ Imm 0 ][ Imm 1 ] ...  [ Imm K-1 ]  |  (unused RAM)  | [ Ret M-1 ]   ... [ Ret 1 ][ Ret 0 ]
        -------- grows forward (+) -------->                    <-------- grows backward (-) --------
```

- **Capacity check:** `immCount + retCount >= cap` increments `droppedLines` / `droppedTriangles` / `droppedText` and returns cleanly with zero allocation or crash.
- **Immediate expiry (`tick(dtSec)`):** Resets `immLineCount = immTriCount = immTextCount = 0` in `O(1)`.
- **Retained expiry (`tick(dtSec)`):** Walks `i = 0 .. retCount - 1` at index `cap - 1 - i`, subtracts `max(dtSec, 0.f)`, and on `remainingSec <= 0.f` performs an **`O(1)` swap-remove** with the tail element `pool[cap - retCount]` (`DebugDraw.hpp:489-518`). Zero `std::vector::erase()` shifts, zero allocations!
- **2.3× RAM savings:** Storing `CompactLine` (`36 B`) instead of `2 × DebugVertex + lifetime` (`68 B`) and `CompactTri` (`48 B`) instead of `3 × DebugVertex + lifetime` (`100 B`) trims pool RAM substantially before `buildDrawLists()` expands only the category-matched active primitives into `gpuLineVerts` / `gpuTriVerts`.

#### Worked Split-End Pool Lifecycle Trace (`cap = 4096`, `ToolingGameplayTier3Test.cpp:404-458`)

| Operation | `immLineCount` (Front `[0 .. imm-1]`) | `retLineCount` (Back `[4095 .. 4096-ret]`) | `buildDrawLists(Nav)` Line Verts | `buildDrawLists(Combat)` Line Verts |
| :--- | :---: | :---: | :---: | :---: |
| Init `DebugDraw({4096, 1024, 128})` | `0` | `0` | `0` | `0` |
| `addAabb(..., Physics, 0.f)` + `addObb(..., AI, 0.f)` + `addFrustum(..., Rendering, 0.f)` | `36` (`3 × 12` lines) | `0` | `0` | `0` |
| `addSphere(..., Combat, 12u, 0.5f)` + `addCapsule(..., Physics, 8u, 0.5f)` + `addStressTensor(..., 0.5f)` + `addNavMeshPolygon(quad, ..., 0.5f)` | `36` | `36 + 36 + 30 + 4 = 106` | `8` (`4` border lines) | `72` (`12 × 3 × 2` verts) |
| `tick(0.3f)` (immediates wiped; retained `rem = 0.2s > 0`) | **`0`** | `106` | `8` (Nav quad alive) | `72` (Combat sphere alive) |
| `tick(0.3f)` (retained `rem = -0.1s <= 0` → `O(1)` swap-remove) | `0` | **`0`** | `0` | `0` |

### Categories & Built-in Color Palette (`DebugDraw.hpp:30-66`)

| `DebugCategory` Bit | Value | Intended Domain | Color Constant | RGBA8 (`r, g, b, a`) |
| :--- | :---: | :--- | :--- | :--- |
| `Physics` | `1 << 0` | Colliders, contacts, rays | `kColorRed` | `(245, 62, 62, 255)` |
| `AI` | `1 << 1` | Sight cones, HTN targets, cover | `kColorGreen` | `(58, 224, 112, 255)` |
| `Combat` | `1 << 2` | Hitboxes, parry spheres, arcs | `kColorBlue` | `(66, 153, 255, 255)` |
| `Destruction` | `1 << 3` | Principal stress tensors, fracture | `kColorYellow` | `(250, 214, 64, 255)` |
| `Audio` | `1 << 4` | Sound emitters, occlusion portals | `kColorCyan` | `(56, 226, 240, 255)` |
| `Nav` | `1 << 5` | NavMesh polygons, off-mesh links | `kColorOrange` | `(252, 146, 52, 255)` |
| `Streaming` | `1 << 6` | Cell bounds, HLOD cages | `kColorMagenta` | `(236, 78, 224, 255)` |
| `Rendering` | `1 << 7` | Frustums, cascade splits, probes | `kColorWhite` | `(245, 247, 250, 255)` |
| `Gameplay` | `1 << 8` | Triggers, checkpoints, splines | `rgba8(r,g,b,a)` | Custom packed ABGR little-endian `uint32_t` |
| `All` | `0xFFFFFFFF` | All categories enabled | — | — |

### Complete 13-Primitive Geometry Catalog (`DebugDraw.hpp:219-439`)

| Method | Emitted Primitives | Notes / Exact Math |
| :--- | :--- | :--- |
| `addLine(a, b, color, cat, dur)` | 1 `CompactLine` → 2 `DebugVertex` | Vertex normal stores `safeNormalize(b - a)` |
| `addTriangle(a, b, c, color, cat, dur)` | 1 `CompactTri` → 3 `DebugVertex` | Vertex normal stores `safeNormalize(cross(b - a, c - a))` |
| `addText(pos, label, color, cat, dur)` | 1 `DebugTextAnchor` (`88 B`) | Truncates `label` to `63` chars + NUL inline (0 allocs) |
| `addAabb(bmin, bmax, ...)` | 12 lines (`24` verts) | Axis-aligned wireframe box |
| `addObb(center, halfExtents, axes[3], ...)` | 12 lines (`24` verts) | Oriented bounding box from 3 basis vectors |
| `addSphere(center, radius, ..., segments=16)` | `3 × clamp(segments, 6, 64)` lines | 3 orthogonal great circles (`XY`, `XZ`, `YZ`) |
| `addCapsule(p0, p1, radius, ..., segments=12)` | `2*segs + 4 + 4*max(segs/2, 4)` lines | 2 cap rings (`6..32` segs), 4 axial rails, 2 meridian arches per cap |
| `addFrustum(corners[8], ...)` | 12 lines (`24` verts) | Near corners `0..3`, far corners `4..7` |
| `addFrustumFromInvViewProj(invVP, ...)` | 12 lines (`24` verts) | Unprojects **Metal Reversed-Z NDC** (`z = 1.0` near, `z = 0.0` far!) |
| `addArrow(origin, tip, ..., headRatio=0.18)` | 5 lines (`10` verts) | Shaft + 4-fin head (`headRatio` clamped `[0.05, 0.4]`, radius `0.45 * hLen`) |
| `addNormal(origin, normal, len, ...)` | 5 lines (`10` verts) | Wrapper over `addArrow` with `headRatio = 0.2f` |
| `addNavMeshPolygon(verts, fill, border, dur)` | `(N-2)` tris + `N` border lines | Fixed category `DebugCategory::Nav`; fan triangulation from `verts[0]` |
| `addStressTensor(origin, dirs[3], mpa[3], scale, dur)` | Up to 6 arrows (`30` lines) | Fixed category `DebugCategory::Destruction`; **tension (`>= 0`) = red outward**, **compression (`< 0`) = blue inward** |

### Implementing Depth-Tested vs. No-Depth (X-Ray) Layers in Metal

**Important Verified Design Detail:** `DebugDraw` intentionally keeps `CompactLine` (`36 B`) and `CompactTri` (`48 B`) minimal and does **not** carry a per-primitive `bool depthTested` field. To render both depth-tested world geometry (e.g., NavMesh polygons, physics colliders occluded by walls) and always-on-top X-ray overlays (e.g., combat parry windows, AI alerts, camera frustums):

- **Option A (Zero Extra RAM — Category Bitmask Two-Pass):** Call `dd.buildDrawLists(depthTestedMask)` → upload/draw with a Metal `MTLDepthStencilState` (`MTLCompareFunctionGreaterEqual` for reversed-Z, `depthWriteEnabled = NO`), then call `dd.buildDrawLists(xrayMask)` → upload/draw with `MTLCompareFunctionAlways`.
- **Option B (Independent Per-Call Control):** Hold two `DebugDraw` instances (`DebugDraw depthLayer`, `DebugDraw xrayLayer` with smaller pool capacities, e.g. `24K` + `8K` lines = identical RAM budget).

---

## 6. Typed CVar Registry, Live Command Console & Remote JSON-RPC Execution (`Console.hpp` + `Engine/Remote/`)

### Zero-Allocation `CVar<T>` Hot-Path Architecture

Every registered CVar allocates one stable heap slot (`TypedCVarSlot<bool|int32_t|float>` or `StringCVarSlot`) owned by `Console::cvarStorage` and indexed in `FlatHashMap<string_view, CVarSlotBase*>`. Subsystems cache the lightweight `8 B` non-owning handle `CVar<T>`:

- **Hot read (`CVar<bool|int32_t|float>::get()`):** Single `slot->value.load(std::memory_order_relaxed)` — compiles to one `ldr` on ARM64 (**`~0.5 ns`**, `0` allocations, `0` hash lookups).
- **Hot string read (`CVar<std::string>::view()`):** Single `inlineLen.load(std::memory_order_acquire)` returning `std::string_view` over the fixed `128 B` inline buffer (`kInlineMax = 127` chars + NUL) — **`0` allocations**! (Avoid `CVar<std::string>::get()` in hot loops as it copies into `std::string`.)
- **Clamped & validated write (`set()` / `parseAndSet()`):**
  - `bool`: Case-insensitive `1/true/on/yes` and `0/false/off/no` (`Console.hpp:164-176`).
  - `int32_t`: Base-10 `strtol` with full-string consumption check, clamped to `int32_t` bounds then `[minValue, maxValue]`.
  - `float`: `strtof` with full-string consumption check; finite out-of-range literals that overflow float32 (`ERANGE`, e.g., `1e39`, `-1e39`) clamp to `[minValue, maxValue]` consistently with `int32_t`, while explicit non-finite literals (`nan`, `inf`, `-inf`, `infinity`) and non-finite typed writes are rejected with `ConsoleError::NonFiniteFloat`.
  - `std::string`: Truncates cleanly to `kInlineMax = 127` bytes, NUL-terminates, stores `inlineLen` with `memory_order_release`.
- **Dirty tracking & observers:** Every write updates `modified` (`clamped != defaultValue`, `memory_order_release`). If `clamped != prev`, increments `changeGeneration` and invokes `onChange(prev, clamped)`.

### Built-In Commands, Tokenizer & Autocomplete (`Console.hpp:332-358, 514-653`)

- **Tokenizer:** Splits on ASCII whitespace, supports `"quoted strings with spaces"` (preserving spaces, stripping outer quotes), and terminates lines at `#` or `//` comments.
- **Built-in execution rules (`Console::execute(line)`):**
  1. `set <cvar> <val>` — parse & assign CVar, returning formatted clamped value.
  2. `reset <cvar>` — restore single CVar to its registered `defaultValue`.
  3. `resetall` — call `resetAllToDefaults()` across all registered CVars; returns `"ok"`.
  4. `list [prefix]` — newline-joined sorted autocomplete list.
  5. `help [symbol]` — prints `<name> = <val> : <help>` for CVars, `<name> : <help>` for commands, or summary if no arg.
  6. `<cvar>` — queries current formatted value; `<cvar> <val>` — shorthand assignment.
  7. `<command> [args...]` — dispatches `CommandFn(std::span<const std::string_view>)`.
- **Autocomplete:** Deterministic lexicographical sort across both `cvarStorage` and `cmdStorage`. Two overloads: zero-alloc `autocomplete(prefix, std::span<std::string_view> outBuffer)` (for live UI overlays) and allocating `std::vector<std::string_view>` (for CLI/RPC).
- **Bounded Command History:** Keeps the most recent `maxHistoryEntries` (`default 256`, minimum `8`) non-empty executed lines; `historyPrev()` / `historyNext()` emulate bash/terminal up/down arrow traversal.

### Remote Execution Integration (`Engine/Remote/Server.hpp` & `Protocol.hpp`)

`Engine/Telemetry/Console.hpp` stays decoupled from sockets/OS headers. To enable remote live tuning from external CLI tools, tests, or AI dev agents:

- Open `engine::remote::Server::open(socketPath, serverConfig, aboutJson)` on an owner-only (`0600`) `AF_UNIX` socket (`Server.hpp:69-117`). It automatically detects stale leftover socket files vs. live servers and enforces `chmod(0600)` + peer UID verification (`getpeereid`).
- Register schema-checked JSON-RPC 2.0 methods on `server->registry()` using `Access::Read`, `Access::Write`, or `Access::Destructive` and `schema::object(...)`. Every client automatically discovers them via the built-in `rpc.describe` method!
- Call `server->pump()` once per frame between simulation steps on the main thread:
  - When idle: **1 `memory_order_acquire` atomic load, `0` locks, `0` allocations**.
  - When active: swaps `inbox_` into `working_` and executes handlers on the main thread (so handlers safely touch `Console`, `DebugDraw`, and `Profiler` with **zero extra locks!**) up to `pumpBudgetMicros` (`2,000 us` default).

#### `Engine/Remote/Protocol.hpp` JSON-RPC 2.0 Error Codes & Schema Builders

| Constant (`engine::remote::code::*`) | Value | Meaning |
| :--- | :---: | :--- |
| `parseError` | `-32700` | Incoming line failed `Json::parse()` |
| `invalidRequest` | `-32600` | Missing `"jsonrpc":"2.0"`, bad `id`, or line exceeded `maxRequestBytes` (`1 MiB`) |
| `methodNotFound` | `-32601` | Unregistered RPC method name |
| `invalidParams` | `-32602` | `params` failed `schema::*` `mismatch()` validation or not an object |
| `internalError` | `-32603` | Handler failure / unhandled exception |
| `unavailable` | `-32001` | Host cannot apply call in current state (or socket path already served) |
| `busy` | `-32002` | Queue reached `maxQueuedRequests` (`256`); retry safely |
| `refused` | `-32003` | Host policy refused the call |
| `cancelled` | `-32004` | Client disconnected or host shut down before `Call::defer()` resolved |

- **Schema Builders (`engine::remote::schema::*`):** `boolean`, `string`, `integer(lo, hi)`, `number(lo, hi)`, `anyNumber`, `choice({...})`, `list(itemSchema)`, `any`, `object({Field{name, schema, required}}, desc)` (always sets `"additionalProperties": false`), `nothing()`.
- **Access Levels (`engine::remote::Access`):** `Read` (`"read"`), `Write` (`"write"`), `Destructive` (`"destructive"`).
- **Deferred Replies:** Long-running commands (e.g., waiting 60 frames before exporting a Perfetto trace) call `const uint64_t ticket = call.defer();` and later invoke `server.resolve(ticket, ok(...))` when the capture finishes.

#### Built-In `engine::remote::Server` Methods & Topics (`Server.hpp:409-469`)

| Built-In Symbol | Kind | Access | Purpose |
| :--- | :---: | :---: | :--- |
| `rpc.describe` | Method | `Read` | Lists every registered method & topic with JSON Schemas, plus host `about` & client count |
| `rpc.hello` | Method | `Write` | Identifies calling client (`name` <= 64, `kind`: `editor`/`agent`/`tool`/`test`, optional `version` <= 32) |
| `rpc.clients` | Method | `Read` | Returns current attached client roster |
| `rpc.ping` | Method | `Read` | Replies from main loop during `pump()`, proving simulation liveness |
| `rpc.subscribe` | Method | `Write` | Subscribes calling client to push topics (`params.topics[]`) |
| `rpc.unsubscribe` | Method | `Write` | Unsubscribes calling client from push topics (`params.topics[]`) |
| `rpc.clients` | Topic | — | Broadcast whenever a client joins, leaves, or calls `rpc.hello` |
| `rpc.activity` | Topic | — | Broadcast after every non-`rpc.*` call (`client, name, kind, method, ok, micros`) — ideal audit trail for live CVar changes |

#### External Python Client Calling Remote Console Over `AF_UNIX`

```python
import json, socket

def rpc_call(sock_path: str, method: str, params: dict, req_id: int = 1) -> dict:
    with socket.socket(socket.AF_UNIX, socket.SOCK_STREAM) as s:
        s.connect(sock_path)
        s.sendall((json.dumps({"jsonrpc": "2.0", "id": req_id, "method": method, "params": params}) + "\n").encode())
        buf = b""
        while not buf.endswith(b"\n"):
            chunk = s.recv(4096)
            if not chunk:
                break
            buf += chunk
        return json.loads(buf.decode())

# Example: tune meshlet LOD bias live and dump a Perfetto capture
print(rpc_call("/tmp/orra_remote.sock", "console.exec", {"line": "r.lodBias 1.5"}, 1))
print(rpc_call("/tmp/orra_remote.sock", "profiler.exportTrace", {"path": "/tmp/live_trace.json"}, 2))
```

---

## 7. Compiler-Verified ARM64 Binary Layouts & Cache-Line Isolation

All sizes and byte offsets below were measured directly via `xcrun clang++ -std=c++20` on Apple Silicon ARM64 (`LP64`).

### `ProfileSample` (`32 B`, `static_assert`) & `GpuPassSample` (`32 B`, `static_assert`)

```text
ProfileSample — 32 bytes (alignof = 8)        GpuPassSample — 32 bytes (alignof = 8)
Offset  Size  Field                           Offset  Size  Field
------  ----  --------------------------      ------  ----  --------------------------
 0.. 7     8  name        (const char*)        0.. 7     8  name        (const char*)
 8..15     8  startTicks  (uint64_t)           8..15     8  startNs     (uint64_t)
16..23     8  endTicks    (uint64_t)          16..23     8  endNs       (uint64_t)
24..25     2  depth       (uint16_t)          24..27     4  queueIndex  (uint32_t)
26..27     2  category    (uint16_t)          28..31     4  pad         (uint32_t)
28..31     4  threadIdx   (uint32_t)
```

*Cache efficiency:* **4 `ProfileSample`s fit cleanly inside 1 Apple Silicon `128 B` cache line** with zero straddling.

### `ThreadRing` — `128 bytes` (`alignas(128)`, Exact 1 Apple Silicon Cache Line!)

```text
Offset   Size  Field            Type / Notes
-------  ----  ---------------  ------------------------------------------------------
  0.. 3     4  writeCursor      uint32_t (thread-owned non-atomic monotonic cursor)
  4.. 7     4  mask             uint32_t (capacity - 1, power-of-two bitmask)
  8..11     4  capacity         uint32_t (default 16384)
 12..15     4  depth            uint32_t (live scope nesting depth)
 16..19     4  threadIdx        uint32_t (0 .. maxThreads-1)
 20..23     4  active           uint32_t (1 = bound & initialized)
 24..31     8  totalWritten     uint64_t (lifetime monotonic sample count)
 32..39     8  samples          ProfileSample* (512 KiB demand-allocated array)
 40..103   64  threadName[64]   char[64] (inline NUL-terminated Perfetto thread name)
104..127   24  [tail pad]       Pads struct to exact 128 B cache line (0 false sharing!)
```

### `CausalTraceEntry` (`64 B`) & `RooflineSample` (`88 B`)

```text
CausalTraceEntry — 64 bytes (alignof = 8)     RooflineSample — 88 bytes (alignof = 8)
Offset  Size  Field                           Offset  Size  Field
------  ----  --------------------------      ------  ----  --------------------------
 0.. 7     8  tick            (uint64_t)       0.. 7     8  kernelName           (const char*)
 8..15     8  timestampNs     (uint64_t)       8..15     8  flops                (double)
16..23     8  durationNs      (uint64_t)      16..23     8  bytesMoved           (double)
24..31     8  sourceSystem    (const char*)   24..31     8  durationNs           (double)
32..39     8  eventType       (const char*)   32..39     8  achievedGflops       (double)
40..47     8  targetEntity    (Entity: 8 B)   40..47     8  achievedBandwidthGBs (double)
48..51     4  sourceSystemId  (uint32_t)      48..55     8  arithmeticIntensity  (double)
52..55     4  eventTypeId     (uint32_t)      56..63     8  ridgePoint           (double)
56..56     1  succeeded       (uint8_t)       64..71     8  ceilingGflops        (double)
57..63     7  pad[7]          (uint8_t[7])    72..79     8  utilizationPct       (double)
                                              80..80     1  memoryBound          (bool)
                                              81..81     1  isGpu                (bool)
                                              82..87     6  [tail pad]
```

### `DebugVertex` (`32 B`, `static_assert`), `CompactLine` (`36 B`), `CompactTri` (`48 B`) & `DebugTextAnchor` (`88 B`)

```text
DebugVertex — 32 bytes (GPU Metal Vertex)     DebugTextAnchor — 88 bytes (trivially_copyable)
Offset  Size  Field                           Offset  Size  Field
------  ----  --------------------------      ------  ----  --------------------------
 0..11    12  x, y, z         (float3 pos)     0..11    12  x, y, z       (float3 world pos)
12..15     4  colorRgba8      (uint32_t)      12..15     4  colorRgba8    (uint32_t)
16..27    12  nx, ny, nz      (float3 dir/N)  16..19     4  remainingSec  (float)
28..31     4  categoryMask    (uint32_t)      20..23     4  categoryMask  (uint32_t)
                                              24..87    64  text[64]      (char[64], <=63 + NUL)

CompactLine — 36 bytes (alignof = 4)          CompactTri — 48 bytes (alignof = 4)
Offset  Size  Field                           Offset  Size  Field
------  ----  --------------------------      ------  ----  --------------------------
 0..11    12  ax, ay, az      (float3)         0..11    12  ax, ay, az    (float3)
12..23    12  bx, by, bz      (float3)        12..23    12  bx, by, bz    (float3)
24..27     4  colorRgba8      (uint32_t)      24..35    12  cx, cy, cz    (float3)
28..31     4  categoryMask    (uint32_t)      36..39     4  colorRgba8    (uint32_t)
32..35     4  remainingSec    (float)         40..43     4  categoryMask  (uint32_t)
                                              44..47     4  remainingSec  (float)
```

**Inline Object Sizes:** `sizeof(Profiler) == 192 B`, `sizeof(DebugDraw) == 272 B`, `sizeof(Console) == 200 B`.

---

## 8. Complete C++ API & Mirrored JSON Configuration Reference

### `Profiler` API & Macros (`Engine/Telemetry/Profiler.hpp`)

| Symbol | Signature / Macro | Allocations | Thread-Safety |
| :--- | :--- | :---: | :--- |
| `ORRA_PROFILE_SCOPE(name)` | RAII `ProfileScope` (`cat = 0`) | **0** | Lock-free (TLS) |
| `ORRA_PROFILE_SCOPE_CAT(name, cat)` | RAII `ProfileScope` with `uint16_t cat` | **0** | Lock-free (TLS) |
| `ScopedProfilerThread(prof, name)` | RAII `bindCurrentThread` + restore on dtor | `512 KiB` once | Atomic slot acquire |
| `readHardwareCounter()` | `uint64_t` (`mrs cntvct_el0`) | **0** | Lock-free |
| `hardwareCounterFrequencyHz()` | `uint64_t` (`mrs cntfrq_el0`, fallback `24 MHz`) | **0** | Lock-free |
| `ticksToNs` / `ticksToNsDouble` | `uint64_t` / `double` conversion | **0** | Lock-free |
| `Profiler::global()` | Process-wide default `Profiler&` singleton | Init once | Thread-safe init |
| `Profiler::bindCurrentThread(name)` | `fx::Result<ThreadRing*, ProfilerError>` | `512 KiB` once | Multi-thread safe |
| `Profiler::unbindCurrentThread()` | Clears `gTlsRing = nullptr` | **0** | Thread-local |
| `Profiler::reset()` | Resets all cursors & `epochTicks` | **0** | Call at barrier |
| `Profiler::recordGpuPass(...)` | Records `GpuPassSample` | **0** | Lock-free MPMC |
| `Profiler::recordCausal(...)` | Records `CausalTraceEntry` | **0** | Lock-free MPMC |
| `Profiler::traceEffect(...)` | Wraps `fx::Effect` with causal timing | **0** | Lock-free MPMC |
| `Profiler::recordRoofline(...)` | Computes & records `RooflineSample` | **0** | Lock-free MPMC |
| `Profiler::computeScopeStats(t0, t1)` | Rolling `min/mean/p50/p95/p99/max/budget%` | Allocates output | Call after joining |
| `Profiler::formatChromeTraceJson(out)` | Serializes Perfetto JSON into `std::string` | Allocates string | Call after joining |
| `Profiler::exportChromeTraceJson(path)` | Writes Perfetto JSON file (`Result<size_t, ProfilerError>`) | File I/O | Call after joining |

### `DebugDraw` API (`Engine/Telemetry/DebugDraw.hpp`)

| Method | Allocations | Notes |
| :--- | :---: | :--- |
| `DebugDraw(DebugDrawConfig cfg = {})` | Init once (`~4.54 MiB` default) | Pre-allocates pools + GPU vertex export vectors |
| `setEnabledCategories` / `enableCategory` / `disableCategory` / `enabledCategories` | **0** | Controls default mask used by 0-arg `buildDrawLists()` |
| `clearAll()` | **0** | Zeroes all immediate, retained, and GPU export counts |
| `addLine`, `addTriangle`, `addText` | **0** | `durationSec <= 0` → immediate front; `> 0` → retained back |
| `addAabb`, `addObb`, `addSphere`, `addCapsule`, `addFrustum`, `addFrustumFromInvViewProj`, `addArrow`, `addNormal`, `addNavMeshPolygon`, `addStressTensor` | **0** | Composite builders emitting into split-end pools |
| `buildDrawLists(uint32_t overrideMask)` / `buildDrawLists()` | **0** | Filters active primitives & writes contiguous `DebugVertex` arrays |
| `tick(float dtSec)` | **0** | Drops immediates; decrements & swap-removes expired retained items |
| `lineVertices()`, `solidVertices()`, `textAnchors()` | **0** | Contiguous `std::span` ready for `setVertexBytes`/`memcpy` + 1 draw call |
| `retainedLineCount()`, `retainedTriangleCount()`, `retainedTextCount()`, `droppedLineCount()`, `droppedTriangleCount()` | **0** | Pool utilization & overflow telemetry |

### `Console` & `CVar<T>` API (`Engine/Telemetry/Console.hpp`)

| Method | Error Codes (`ConsoleError`) | Allocations |
| :--- | :--- | :---: |
| `Console(const ConsoleConfig&)` / `Console(size_t maxHistory = 256)` | — | Init reserve |
| `registerBool` / `registerInt` / `registerFloat` / `registerString` | `DuplicateSymbol`, `InvalidArgument` | Slot alloc once |
| `registerCommand(name, help, CommandFn)` | `DuplicateSymbol` | Entry alloc once |
| `findCVar<T>(name)` | `UnknownSymbol`, `TypeMismatch` | **0** |
| `CVar<T>::get()` / `CVar<std::string>::view()` | — | **0** (`~0.5 ns`) |
| `CVar<T>::set(val)` | Returns `false` if non-finite float or null | **0** |
| `CVar<T>::isModified()`, `generation()`, `reset()`, `defaultValue()`, `minValue()`, `maxValue()` | — | **0** |
| `Console::execute(std::string_view line)` | `EmptyCommand`, `UnknownSymbol`, `InvalidArgument`, `NonFiniteFloat`, `CommandFailed` | Tokenizes & formats reply |
| `Console::autocomplete(prefix, std::span<std::string_view>)` | — | **0** |
| `Console::autocomplete(prefix)` / `modifiedCVars()` | — | Allocates `std::vector` |
| `Console::resetAllToDefaults()`, `history()`, `historyPrev()`, `historyNext()` | — | **0** |

### Mirrored JSON Config Tables

#### 1. `OrraMetal/Engine/Config/Telemetry/profiler_config.json` (`Profiler.hpp:152-190`)

| JSON Key | C++ Field | Default (Disk) | Valid Range |
| :--- | :--- | :---: | :---: |
| `schema_version` | — | `1` | `== 1` |
| `thread_capacity` | `ProfilerConfig::threadCapacity` | `32` | `[1, 256]` |
| `per_thread_samples` | `ProfilerConfig::perThreadSamples` | `16384` | `[64, 1048576]` (rounded via `bit_ceil`) |
| `gpu_ring_capacity` | `ProfilerConfig::gpuRingCapacity` | `2048` | `[64, 262144]` (rounded via `bit_ceil`) |
| `causal_ring_capacity` | `ProfilerConfig::causalRingCapacity` | `4096` | `[64, 262144]` (rounded via `bit_ceil`) |
| `roofline_capacity` | `ProfilerConfig::rooflineCapacity` | `512` | `[16, 65536]` (rounded via `bit_ceil`) |
| `frame_budget_60hz_ns` | `ProfilerConfig::frameBudget60HzNs` | `16666666.6666667` | `[1e6, 1e8]` *(see Discrepancy #1)* |
| `frame_budget_120hz_ns` | `ProfilerConfig::frameBudget120HzNs` | `8333333.3333333` | `[1e6, 1e8]` *(see Discrepancy #1)* |
| `hardware_spec.peak_memory_bandwidth_gbs` | `hardwareSpec.peakMemoryBandwidthGBs` | `546.0` | `[1.0, 10000.0]` |
| `hardware_spec.peak_cpu_fp32_gflops` | `hardwareSpec.peakCpuFp32Gflops` | `3200.0` | `[1.0, 1000000.0]` |
| `hardware_spec.peak_gpu_fp32_gflops` | `hardwareSpec.peakGpuFp32Gflops` | `30000.0` | `[1.0, 10000000.0]` |
| `hardware_spec.cache_line_bytes` | `hardwareSpec.cacheLineBytes` | `128` | `[32, 512]` |

#### 2. `OrraMetal/Engine/Config/Telemetry/debug_draw_config.json` (`DebugDraw.hpp:88-110`)

| JSON Key | C++ Field | Default (Disk) | Valid Range |
| :--- | :--- | :---: | :---: |
| `schema_version` | — | `1` | `== 1` |
| `max_lines` | `DebugDrawConfig::maxLines` | `32768` | `[64, 1048576]` |
| `max_triangles` | `DebugDrawConfig::maxTriangles` | `8192` | `[64, 524288]` |
| `max_text_anchors` | `DebugDrawConfig::maxTextAnchors` | `1024` | `[16, 65536]` |

#### 3. `OrraMetal/Engine/Config/Telemetry/console_config.json` (`Console.hpp:57-82`)

| JSON Key | C++ Field | Default (Disk) | Valid Range |
| :--- | :--- | :---: | :---: |
| `schema_version` | — | `1` | `== 1` |
| `max_history_entries` | `ConsoleConfig::maxHistoryEntries` | `256` | `[8, 16384]` |
| `initial_cvar_capacity` | `ConsoleConfig::initialCvarCapacity` | `128` | `[8, 65536]` |
| `initial_command_capacity` | `ConsoleConfig::initialCommandCapacity` | `64` | `[8, 16384]` |
| `max_string_cvar_bytes` | `ConsoleConfig::maxStringCvarBytes` | `127` | `[16, 1024]` *(see Discrepancy #2)* |

#### 4. `OrraMetal/Engine/Config/Remote/server_config.json` (`Engine/Remote/Server.hpp:32-58`)

| JSON Key | C++ Field | Default (Disk) | Valid Range |
| :--- | :--- | :---: | :---: |
| `schema_version` | — | `1` | `== 1` |
| `max_clients` | `ServerConfig::maxClients` | `16` | `[1, 64]` |
| `max_request_bytes` | `ServerConfig::maxRequestBytes` | `1048576` (`1 MiB`) | `[1024, 67108864]` |
| `max_queued_requests` | `ServerConfig::maxQueuedRequests` | `256` | `[1, 65536]` |
| `max_outbox_bytes` | `ServerConfig::maxOutboxBytes` | `16777216` (`16 MiB`) | `[65536, 1073741824]` |
| `pump_budget_us` | `ServerConfig::pumpBudgetMicros` | `2000` (`2 ms`) | `[50, 1000000]` |

---

## 9. Production Recipes (Multi-Thread Perfetto, M5 Max Roofline, Two-Pass Metal DebugDraw, Physics/Nav/Stress Overlays, CVars & Live Remote RPC)

### Recipe 1: Multi-Threaded Profiling + `FrameStats` Bridge + Windowed Perfetto Export

```cpp
#include "Engine/Telemetry/Profiler.hpp"
#include "Game/Runtime/FrameStats.hpp"
#include <thread>

void runProfiledCapture(const FrameStats::Summary& frameSummary) {
    using namespace engine::telemetry;
    Profiler& prof = Profiler::global();

    // Bind main thread once (demand-allocates 512 KiB ThreadRing)
    ScopedProfilerThread mainBind(prof, "SimMain");

    // Capture a specific window without resetting historical samples
    const uint64_t windowBegin = readHardwareCounter();
    {
        ORRA_PROFILE_SCOPE("FrameTick");
        std::thread worker([&prof] {
            ScopedProfilerThread workerBind(prof, "PhysicsWorker-0");
            ORRA_PROFILE_SCOPE_CAT("XpbdClothSolve", 2u);
            // ... zero-alloc physics work ...
        });
        {
            ORRA_PROFILE_SCOPE_CAT("RenderEncode", 1u);
            // ... Metal command encoding ...
        }
        worker.join();
    }
    const uint64_t windowEnd = readHardwareCounter();

    // Bridge Metal GPU + display cadence percentiles into Profiler
    game::orra::runtime::recordFrameStatsToProfiler(frameSummary, prof);

    // Inspect hotspots strictly inside [windowBegin, windowEnd]
    for (const ScopeStats& st : prof.computeScopeStats(windowBegin, windowEnd)) {
        std::printf("%-20.*s calls=%llu p50=%.1fus p99=%.1fus 60Hz=%.2f%%\n",
                    int(st.name.size()), st.name.data(),
                    static_cast<unsigned long long>(st.callCount),
                    st.p50Ns * 1e-3, st.p99Ns * 1e-3, st.budgetPct60Hz);
    }

    // Export combined CPU (pid=1) + GPU (pid=2) + Causal (pid=3) trace for ui.perfetto.dev
    (void)prof.exportChromeTraceJson("/tmp/orra_m5max_capture.json");
}
```

### Recipe 2: Apple M5 Max Roofline Audit & Causal `fx::Effect` Instrumentation

```cpp
#include "Engine/Telemetry/Profiler.hpp"

void profileKernelAndCausalEffect(engine::telemetry::Profiler& prof,
                                  uint64_t simTick, engine::ecs::Entity nell) {
    using namespace engine::telemetry;

    // 1) Measure an Apple Silicon compute kernel against the 546 GB/s / 30 TFLOP/s roofline
    const uint64_t t0 = readHardwareCounter();
    // runSparseFluidStep(voxels, ...);
    const double durNs = ticksToNsDouble(readHardwareCounter() - t0);
    const RooflineSample rs = prof.recordRoofline(
        "SparseFluidAdvect", /*flops=*/2.4e8, /*bytesMoved=*/1.8e8, durNs, /*isGpu=*/true);
    std::printf("%s: AI=%.2f FLOP/B (%s-bound), %.1f GB/s, %.1f%% of M5 Max ceiling\n",
                rs.kernelName, rs.arithmeticIntensity,
                rs.memoryBound ? "Memory" : "Compute",
                rs.achievedBandwidthGBs, rs.utilizationPct);

    // 2) Wrap a pure fx::Effect so execution timing & pass/fail land in causalRing (pid=3)
    struct CombatSvc { float armorScale; };
    auto applyDamage = engine::fx::fromService<float, int, CombatSvc>(
        [](const CombatSvc& svc) { return 42.0f * svc.armorScale; });
    auto traced = prof.traceEffect(simTick, "Combat", "SwordStrike", nell, std::move(applyDamage), 3u, 11u);
    const auto res = traced.run(CombatSvc{0.75f});
    (void)res;
}
```

### Recipe 3: Two-Pass Depth-Tested + X-Ray `DebugDraw` Metal Renderer

**Metal Shader (`DebugDrawShader.metal` — matching `DebugVertex` `32 B` ABI):**

```metal
#include <metal_stdlib>
using namespace metal;

struct DebugVertexIn {
    packed_float3 pos;       // bytes  0..11
    uint          colorRgba; // bytes 12..15
    packed_float3 normal;    // bytes 16..27
    uint          catMask;   // bytes 28..31
};

struct DebugUniforms {
    float4x4 viewProj;
    float    alphaScale;
};

struct DebugVaryings {
    float4 clipPos [[position]];
    half4  color;
};

vertex DebugVaryings debugDrawVertex(const device DebugVertexIn* verts [[buffer(0)]],
                                     constant DebugUniforms& u [[buffer(1)]],
                                     uint vid [[vertex_id]]) {
    const DebugVertexIn v = verts[vid];
    DebugVaryings out;
    out.clipPos = u.viewProj * float4(float3(v.pos), 1.0f);
    half4 rgba = half4(unpack_unorm4x8_to_float(v.colorRgba));
    rgba.a *= half(u.alphaScale);
    out.color = rgba;
    return out;
}

fragment half4 debugDrawFragment(DebugVaryings in [[stage_in]]) {
    return in.color;
}
```

**Host Two-Pass Metal Encoding (Zero Allocations Per Frame):**

```cpp
// Partition categories: world-occluded vs always-on-top X-ray overlays
constexpr uint32_t kDepthMask =
    engine::telemetry::DebugCategory::Physics | engine::telemetry::DebugCategory::Nav |
    engine::telemetry::DebugCategory::Destruction;
constexpr uint32_t kXrayMask =
    engine::telemetry::DebugCategory::Combat | engine::telemetry::DebugCategory::AI |
    engine::telemetry::DebugCategory::Rendering | engine::telemetry::DebugCategory::Gameplay;

auto encodePass = [&](uint32_t mask, id<MTLDepthStencilState> dsState,
                      id<MTLBuffer> stagingLineBuf, id<MTLBuffer> stagingTriBuf,
                      id<MTLRenderCommandEncoder> enc) {
    dd.buildDrawLists(mask);
    [enc setDepthStencilState:dsState];

    if (const auto solids = dd.solidVertices(); !solids.empty()) {
        std::memcpy(stagingTriBuf.contents, solids.data(), solids.size_bytes());
        [enc setVertexBuffer:stagingTriBuf offset:0 atIndex:0];
        [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:solids.size()];
    }
    if (const auto lines = dd.lineVertices(); !lines.empty()) {
        std::memcpy(stagingLineBuf.contents, lines.data(), lines.size_bytes());
        [enc setVertexBuffer:stagingLineBuf offset:0 atIndex:0];
        [enc drawPrimitives:MTLPrimitiveTypeLine vertexStart:0 vertexCount:lines.size()];
    }
};
// Pass 1: depth-tested (GreaterEqual reversed-Z, depthWrite=NO); Pass 2: X-ray (Always)
// After rendering both passes, advance retained lifetimes & drop 1-frame immediates:
dd.tick(frameDtSec);
```

### Recipe 4: Physics, NavMesh, Reversed-Z Frustum & Principal Stress Tensor Overlays

```cpp
#include "Engine/Telemetry/DebugDraw.hpp"

void emitDiagnosticOverlays(engine::telemetry::DebugDraw& dd,
                            simd_float4x4 invCameraViewProj,
                            simd_float3 nellRootCm) {
    using namespace engine::telemetry;

    // 1-frame character capsule & camera frustum (Metal reversed-Z near=1, far=0)
    dd.addCapsule(nellRootCm + simd_make_float3(0.f, 0.f, 25.f),
                  nellRootCm + simd_make_float3(0.f, 0.f, 145.f),
                  25.f, kColorCyan, DebugCategory::Physics, 12u, /*dur=*/0.f);
    dd.addFrustumFromInvViewProj(invCameraViewProj, kColorMagenta, DebugCategory::Rendering, 0.f);

    // Retained 0.40 s combat parry sphere + 3D text anchor (projected via UiEngine MSDF)
    dd.addSphere(nellRootCm + simd_make_float3(0.f, 40.f, 110.f), 55.f,
                 kColorYellow, DebugCategory::Combat, 16u, 0.40f);
    dd.addText(nellRootCm + simd_make_float3(0.f, 0.f, 185.f),
               "ParryActive 160ms", kColorYellow, DebugCategory::Combat, 0.40f);

    // Retained 0.75 s fracture principal stress tensor (tension=red outward, compression=blue inward)
    const simd_float3 dirs[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    const float mpa[3] = {18.5f, -12.0f, 3.2f};
    dd.addStressTensor(nellRootCm + simd_make_float3(120.f, 0.f, 80.f), dirs, mpa, 2.0f, 0.75f);
}
```

### Recipe 5: Subsystem `Console` CVar Registration & Sub-Nanosecond Hot Reads

```cpp
#include "Engine/Telemetry/Console.hpp"

struct RendererCVars {
    engine::telemetry::CVar<bool>        shadows;
    engine::telemetry::CVar<float>       lodBias;
    engine::telemetry::CVar<int32_t>     maxLights;
    engine::telemetry::CVar<std::string> qualityPreset;

    void registerAll(engine::telemetry::Console& con, std::atomic<bool>& dirtyPipelineFlag) {
        shadows   = con.registerBool("r.shadows", true, "Enable cascaded shadows").value();
        lodBias   = con.registerFloat("r.lodBias", 1.0f, 0.25f, 4.0f, "Meshlet LOD scale",
                                      [&dirtyPipelineFlag](float, float) {
                                          dirtyPipelineFlag.store(true, std::memory_order_release);
                                      }).value();
        maxLights = con.registerInt("r.maxClusterLights", 128, 16, 512, "Clustered light cap").value();
        qualityPreset = con.registerString("r.preset", "Ultra4K", "Named render profile").value();
    }

    // Called inside render loop: 0 heap allocations, ~0.5 ns per scalar load
    void applyHotFrameParams(float& outBias, bool& outShadows, std::string_view& outPreset) const noexcept {
        outBias    = lodBias.get();
        outShadows = shadows.get();
        outPreset  = qualityPreset.view(); // zero-alloc inline string_view!
    }
};
```

### Recipe 6: Live Remote Console & Profiler Bridge via `engine::remote::Server`

Wires `Console` and `Profiler` onto `Engine/Remote/Server.hpp` so external tools can query/mutate CVars, run autocomplete, inspect top scopes, and trigger Perfetto trace dumps over an owner-only Unix domain socket:

```cpp
#include "Engine/Remote/Server.hpp"
#include "Engine/Telemetry/Console.hpp"
#include "Engine/Telemetry/Profiler.hpp"

void registerTelemetryRemoteRpc(engine::remote::Server& server,
                                engine::telemetry::Console& console,
                                engine::telemetry::Profiler& profiler) {
    using namespace engine::remote;

    server.registry()
        .add(Method{
            .name = "console.exec",
            .summary = "Execute a console line (CVar read/write or registered command).",
            .access = Access::Write,
            .params = schema::object({{"line", schema::string("Command line to execute")}}),
            .result = schema::object({{"output", schema::string("Formatted result")}}),
            .handler = [&console](const Json& params, Call&) -> Reply {
                auto res = console.execute(params.at("line").string());
                if (!res) {
                    return fail(code::invalidParams,
                                "Console error code " + std::to_string(unsigned(res.error())));
                }
                return ok(Json::object().set("output", res.value()));
            },
        })
        .add(Method{
            .name = "console.complete",
            .summary = "Lexicographical prefix autocomplete over CVars and commands.",
            .access = Access::Read,
            .params = schema::object({{"prefix", schema::string("Prefix filter"), /*required=*/false}}),
            .result = schema::object({{"matches", schema::list(schema::string())}}),
            .handler = [&console](const Json& params, Call&) -> Reply {
                const auto prefix = params.has("prefix") ? params.at("prefix").string() : std::string_view{};
                Json arr = Json::array();
                for (std::string_view sym : console.autocomplete(prefix))
                    arr.push(sym);
                return ok(Json::object().set("matches", std::move(arr)));
            },
        })
        .add(Method{
            .name = "console.modified",
            .summary = "List all CVars currently differing from their default values.",
            .access = Access::Read,
            .params = schema::nothing(),
            .result = schema::object({{"cvars", schema::list(schema::string())}}),
            .handler = [&console](const Json&, Call&) -> Reply {
                Json arr = Json::array();
                for (std::string_view name : console.modifiedCVars())
                    arr.push(name);
                return ok(Json::object().set("cvars", std::move(arr)));
            },
        })
        .add(Method{
            .name = "profiler.exportTrace",
            .summary = "Export combined CPU, GPU and Causal Perfetto JSON trace to disk.",
            .access = Access::Write,
            .params = schema::object({{"path", schema::string("Destination .json file path")}}),
            .result = schema::object({{"bytes", schema::integer(0, 1LL << 40)}}),
            .handler = [&profiler](const Json& params, Call&) -> Reply {
                const std::string path(params.at("path").string());
                auto res = profiler.exportChromeTraceJson(path);
                if (!res)
                    return fail(code::internalError, "Failed to write Perfetto trace to " + path);
                return ok(Json::object().set("bytes", static_cast<int64_t>(res.value())));
            },
        });
}
```

### Recipe 7: Zero-Allocation In-Game Autocomplete & `DebugTextAnchor` Projection to `UiEngine`

Connects `Console::autocomplete(prefix, std::span)` and `DebugDraw::textAnchors()` into an on-screen HUD overlay with strictly zero per-frame heap allocations:

```cpp
#include "Engine/Telemetry/Console.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include <array>
#include <simd/simd.h>

// 1) Stack-only zero-allocation autocomplete for live console text input
void renderConsoleSuggestions(const engine::telemetry::Console& console,
                              std::string_view currentInput) {
    std::array<std::string_view, 12> matches{};
    const size_t n = console.autocomplete(currentInput, matches);
    for (size_t i = 0; i < n; ++i) {
        // Draw matches[i] into UiEngine MSDF list row i (0 heap allocs!)
        (void)matches[i];
    }
}

// 2) Project 3D DebugTextAnchor world positions (cm) into 4K screen pixel coordinates
struct ProjectedLabel {
    float screenX;
    float screenY;
    uint32_t colorRgba8;
    std::string_view label;
};

size_t projectDebugTextAnchors(const engine::telemetry::DebugDraw& dd,
                               simd_float4x4 viewProj,
                               float viewportW, float viewportH,
                               std::span<ProjectedLabel> outLabels) noexcept {
    size_t written = 0;
    for (const auto& anchor : dd.textAnchors()) {
        if (written >= outLabels.size()) break;
        const simd_float4 clip = simd_mul(viewProj, simd_make_float4(anchor.x, anchor.y, anchor.z, 1.0f));
        if (clip.w <= 1e-4f) continue; // behind camera
        const float invW = 1.0f / clip.w;
        const float ndcX = clip.x * invW;
        const float ndcY = clip.y * invW;
        const float ndcZ = clip.z * invW;
        // Metal reversed-Z clip volume: z in [0, 1], x/y in [-1, 1]
        if (ndcZ < 0.0f || ndcZ > 1.0f || std::fabs(ndcX) > 1.0f || std::fabs(ndcY) > 1.0f) continue;
        outLabels[written++] = ProjectedLabel{
            (ndcX * 0.5f + 0.5f) * viewportW,
            (0.5f - ndcY * 0.5f) * viewportH,
            anchor.colorRgba8,
            anchor.label(),
        };
    }
    return written;
}
```

### Recipe 8: Strict Telemetry & Remote Config Loading + Negative-Control Verification

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Remote/Server.hpp"
#include "Engine/Telemetry/Console.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"
#include "Engine/Telemetry/Profiler.hpp"
#include <cassert>

struct TelemetryStack {
    engine::telemetry::Profiler  profiler;
    engine::telemetry::DebugDraw debugDraw;
    engine::telemetry::Console   console;
};

TelemetryStack initTelemetryFromRegistry(engine::core::ConfigRegistry& registry) {
    using namespace engine::telemetry;

    // Load all 4 mirrored JSON configs via strict ConfigRegistry loaders
    auto profCfg = ProfilerConfig::loadDefaultConfig(registry);
    auto ddCfg   = DebugDrawConfig::loadDefaultConfig(registry);
    auto conCfg  = ConsoleConfig::loadDefaultConfig(registry);
    auto srvCfg  = engine::remote::ServerConfig::loadDefaultConfig(registry);
    assert(profCfg && ddCfg && conCfg && srvCfg);

    // Negative control: empty / malformed ConfigObject MUST be rejected by finishStrict()
    engine::core::ConfigObject emptyObj{};
    assert(!ProfilerConfig::fromConfig(emptyObj, "bad_profiler.json"));
    assert(!DebugDrawConfig::fromConfig(emptyObj, "bad_dd.json"));
    assert(!ConsoleConfig::fromConfig(emptyObj, "bad_console.json"));
    assert(!engine::remote::ServerConfig::fromConfig(emptyObj, "bad_remote.json"));

    return TelemetryStack{
        Profiler(*profCfg.value()),
        DebugDraw(*ddCfg.value()),
        Console(*conCfg.value()),
    };
}
```

### Verification & Automated Gate Matrix

| Test Suite | Target Function / Lines | Verified Hardware & Runtime Invariants |
| :--- | :--- | :--- |
| `tests/ToolingGameplayTier3Test.cpp` | `testProfilerAndPerfettoExport()` (`252–397`) | `100,000` nested `ORRA_PROFILE_SCOPE` calls under `ZeroAllocScope` (`0` heap allocs), `recordGpuPass()`, M5 Max memory-bound (`FluidAdvect`, `AI=1.0`, `>190 GB/s`) & compute-bound (`SkinningAMX`, `AI=64`, `>1500 GFLOP/s`) `recordRoofline()`, `traceEffect()` causal recording, monotonic `min <= p50 <= p95 <= p99 <= max` stats, exact `[beginTicks, endTicks]` window isolation (`17` of `20` samples without reset), balanced-brace Chrome/Perfetto JSON & file export. |
| `tests/ToolingGameplayTier3Test.cpp` | `testDebugDrawAndConsole()` (`402–528`) | `DebugDraw` zero-alloc insertion across `addAabb`, `addSphere`, `addCapsule`, `addObb`, `addFrustumFromInvViewProj`, `addStressTensor`, `addNavMeshPolygon`, `addText`; exact category mask filtering (`Nav` → `6` solid verts + `8` line verts; `Combat` → `72` line verts + `1` text anchor); `tick(0.3f)` immediate drop vs retained persistence and `tick(0.3f)` swap-remove expiry (`0` allocs); `Console` range clamping, `onChange` callback count, `NonFiniteFloat` (`nan`) & `InvalidArgument` rejection, sorted `autocomplete("r.")`, `historyPrev`/`historyNext`, `100,000` hot `CVar::get()` + `view()` + `set()` calls under `ZeroAllocScope` (`0` allocs), and `reset` dirty clearing. |
| `tests/EngineMemoryAuditTest.mm` | `auditTelemetryAndCooker()` (`1610–1674`) | Measures live C++ heap + inline footprint for `100,000` Profiler scopes + default `DebugDraw` + `64` CVars against UE 5.9 `64.0 MiB` telemetry baseline (`~5.32 MiB`, `> 11×` smaller). |

---

## 10. Apple M5 Max Memory Budget & Overhead Analysis vs. Unreal Engine 5.9

Exact memory accounting mirrors `OrraMetal/tests/EngineMemoryAuditTest.mm:1610-1674` (`auditTelemetryAndCooker()`):

### Per-Component Default Memory Breakdown

| Component | Default Allocation Formula | Default Footprint | Notes |
| :--- | :--- | :---: | :--- |
| **`Profiler` base** (`32` thread slots, 0 bound) | `32×128 B` rings + `2048×32 B` GPU + `4096×64 B` Causal + `512×88 B` Roofline | **`0.36 MiB`** | Demand-allocated thread rings avoid `16 MiB` idle waste |
| **`Profiler` per active bound thread** | `16,384 × 32 B` (`ProfileSample[]`) | **`0.50 MiB` / thread** | 1 active thread = `0.86 MiB`; 4 active threads = `2.36 MiB` |
| **`DebugDraw` split-end pools** | `32768×36 B` lines (`1.125 MiB`) + `8192×48 B` tris (`0.375 MiB`) + `1024×88 B` text (`0.086 MiB`) | **`1.59 MiB`** | Compact storage saves `2.3×` vs. expanded pools |
| **`DebugDraw` GPU export buffers** | `65536×32 B` line verts (`2.00 MiB`) + `24576×32 B` tri verts (`0.75 MiB`) + `1024×88 B` active text (`0.086 MiB`) | **`2.84 MiB`** | Pre-allocated once; `0` hot allocs on `buildDrawLists()` |
| **`DebugDraw` total** | Split-end pools + GPU export buffers + `272 B` inline | **`4.43 MiB`** | Configurable down to `< 0.5 MiB` in tight builds |
| **`Console` (64 CVars + 256 history)** | `200 B` inline + `FlatHashMap` indices + `64` slots | **`~0.03 MiB`** (`~30 KiB`) | Negligible RAM |
| **Combined OrraMetal Telemetry (Audit 19: 1 active thread + Default DebugDraw + 64 CVars)** | `0.86 + 4.43 + 0.03 MiB` | **`~5.32 MiB`** | **`12.0×` smaller** than UE 5.9 baseline (`64.0 MiB`) |
| **Combined OrraMetal Telemetry (4 active worker threads)** | `2.36 + 4.43 + 0.03 MiB` | **`~6.82 MiB`** | **`9.4×` smaller** than UE 5.9 baseline (`64.0 MiB`) |

```mermaid
xychart-beta
    title "Telemetry Suite RAM Budget (MiB) - OrraMetal vs Unreal Engine 5.9 (Lower is Better)"
    x-axis ["Profiler (1T)", "DebugDraw", "Console (64 CVars)", "Total Suite"]
    y-axis "Memory (MiB)" 0 --> 68
    bar [42.0, 18.0, 4.0, 64.0]
    bar [0.86, 4.43, 0.03, 5.32]
```

*(Bar 1: Unreal Engine 5.9 `Unreal Insights Trace Buffer + Stat + LineBatchComponent + IConsoleManager` = `64.0 MiB` reference in `EngineMemoryAuditTest.mm:1670`; Bar 2: OrraMetal `Profiler + DebugDraw + Console` = `5.32 MiB` — `< 1/10th` UE 5.9!)*

---

## 11. Concurrency, Thread-Safety & Verified Discrepancies

### Thread-Safety Contract

| Subsystem & Method | Safe Concurrently? | Ordering / Barrier Rule |
| :--- | :---: | :--- |
| `ORRA_PROFILE_SCOPE` / `ProfileScope` | **Yes (lock-free)** | Each thread MUST have its own bound `ThreadRing` via `bindCurrentThread()` / `ScopedProfilerThread` (never share a `ThreadRing*` across threads) |
| `Profiler::recordGpuPass`, `recordCausal`, `traceEffect`, `recordRoofline` | **Yes (lock-free MPMC)** | Atomic `fetch_add(1u, memory_order_acq_rel)` slot claim |
| `Profiler::computeScopeStats`, `formatChromeTraceJson`, `reset` | **Barrier required** | Call after joining or quiescent-pausing producer threads (`Profiler.hpp:479`) so non-atomic `ThreadRing::writeCursor` / `samples[]` cannot tear |
| `DebugDraw::add*`, `buildDrawLists`, `tick` | **Single-threaded** | Not internally mutex-locked; collect on main thread (or aggregate per-thread scratch lists into `DebugDraw` before `buildDrawLists()`) |
| `CVar<bool\|int32_t\|float>::get()` / `set()` | **Yes (lock-free)** | `get()` uses `relaxed`; `set()` uses `acq_rel` exchange + `release` on `modified`. Caution: `onChange` fires synchronously on the writer thread |
| `CVar<std::string>::view()` / `set()` | **Single-writer + concurrent readers (caution)** | `StringCVarSlot::setString()` writes `inlineBuf` in-place then publishes `inlineLen` (`release`) — a concurrent reader during a string edit can observe torn bytes! Mutate string CVars on the main thread (e.g., via `Remote::Server::pump()`) |
| `Console::register*`, `execute`, `autocomplete` | **Main thread** | `cvarStorage` / `cvarIndex` are non-atomic containers; mutate only on owner thread |
| `engine::remote::Server` | **Dual-thread safe** | Socket thread owns `AF_UNIX` I/O and `inbox_`/`outbox_` mutex handoff; all RPC handlers execute exclusively on the thread calling `pump()` |

### Verified Code & Config Discrepancies (Live Disk Audit)

Every discrepancy below was verified directly against live disk headers and JSON files (read-only audit):

1. **`ProfilerConfig::frameBudget60HzNs` and `frameBudget120HzNs` are parsed from `profiler_config.json` but unused by `Profiler` (`Profiler.hpp:289-291, 534-535`):**
   - `Profiler(const ProfilerConfig& cfg)` forwards `threadCapacity`, `perThreadSamples`, `hardwareSpec`, `gpuRingCapacity`, `causalRingCapacity`, and `rooflineCapacity`, dropping `cfg.frameBudget60HzNs` and `cfg.frameBudget120HzNs`. `computeScopeStats()` always divides by compile-time `kFrameBudget60HzNs` (`16.6667 ms`) and `kFrameBudget120HzNs` (`8.3333 ms`).
2. **`ConsoleConfig::maxStringCvarBytes` is parsed from `console_config.json` (range `16..1024`) but not wired to `StringCVarSlot` (`Console.hpp:202, 371-376`):**
   - `StringCVarSlot::kInlineMax` is compile-time constant `127u` (`std::array<char, 128>`). Changing `max_string_cvar_bytes` in `console_config.json` does not alter inline string truncation length.
3. **`DebugDraw` has no built-in per-primitive `depthTested` flag (`DebugDraw.hpp:116-130`):**
   - Depth-tested vs. no-depth X-ray layers are achieved cleanly via `DebugCategory` bitmask partitioning across two `buildDrawLists(mask)` passes (Recipe 3) or two `DebugDraw` instances, rather than a per-primitive boolean.
4. **`Console.hpp` does not `#include` `Engine/Remote/` directly:**
   - Remote command execution is an explicit host-layer composition registering `console.*` and `profiler.*` RPC methods on `engine::remote::Server::registry()` (Recipe 6), keeping `Engine/Telemetry/` completely free of POSIX socket dependencies.

---

## 12. Troubleshooting Playbook

| Symptom | Root Cause | Concrete Fix |
| :--- | :--- | :--- |
| `ORRA_PROFILE_SCOPE` records `0` samples on a worker thread | Thread never called `ScopedProfilerThread` / `bindCurrentThread()`, so `gTlsRing == nullptr` | Instantiate `ScopedProfilerThread bind(Profiler::global(), "WorkerName");` at thread entry |
| `bindCurrentThread()` fails with `ProfilerError::ThreadSlotsExhausted` | More than `thread_capacity` (`32` default) distinct threads bound over the lifetime of `Profiler` (`nextThreadSlot` is monotonic — `unbindCurrentThread()` does not recycle slots!) | Raise `thread_capacity` in `profiler_config.json` or bind long-lived worker pool threads once rather than per-task ephemeral threads |
| Garbled scope names or crash inside `formatChromeTraceJson()` | Passed a temporary `std::string::c_str()` into `ORRA_PROFILE_SCOPE` (`ProfileSample::name` stores raw pointer without copying) | Pass only string literals (`"MyPass"`) or static-storage `const char*` |
| Perfetto shows negative or huge `dur` values on GPU passes | `recordGpuPass(name, startNs, endNs)` called with unnormalized `MTLCommandBuffer.GPUStartTime` or `startNs > endNs` | Subtract a shared session origin timestamp before passing to `recordGpuPass`, and guard `endNs >= startNs` |
| `DebugDraw` stops showing new lines mid-frame (`droppedLineCount() > 0`) | Combined `immLineCount + retLineCount` hit `max_lines` (`32768`), often because `tick(dtSec)` was not called or high-segment spheres/capsules filled the pool | Verify `dd.tick(dtSec)` runs once per frame; reduce `addSphere`/`addCapsule` segment counts or raise `max_lines` in `debug_draw_config.json` |
| `DebugDraw::addFrustumFromInvViewProj` draws an inverted or collapsed frustum | Passed an OpenGL `[-1, 1]` projection inverse instead of Metal Reversed-Z (`near = 1.0`, `far = 0.0`, `DebugDraw.hpp:373-376`) | Ensure camera matrix uses OrraMetal's standard Metal Reversed-Z clip convention, or compute corners manually and call `addFrustum(corners)` |
| `Console::execute("r.exposure nan")` returns `ConsoleError::NonFiniteFloat` | Intentional safety guard rejecting `NaN` / `Inf` before corrupting render uniforms | Pass finite numeric strings only; inspect `result.error()` in UI/RPC handlers |
| `CVar<float>::set(999.f)` stores a smaller number | Automatic clamping to `[minValue, maxValue]` registered in `registerFloat()` | Inspect `cvar.minValue()` / `cvar.maxValue()` or widen registration bounds |
| String CVar truncated at 127 characters | `StringCVarSlot::kInlineMax == 127u` fixed inline buffer | Keep CVar string values `<= 127` bytes (paths/presets); use registered commands for long payloads |
| Remote JSON-RPC `Server::open()` fails with `"Another host is already serving ..."` | Live process already holds the `AF_UNIX` socket (`Server.hpp:88-97`), or path exceeds `sizeof(sockaddr_un::sun_path) - 1` (`103` bytes on macOS) | Check running processes or use a short per-PID/per-workspace socket path under `/tmp/` |
| Remote RPC calls never execute | Host loop forgot to call `server->pump()` between simulation ticks | Call `server->pump()` once per main-loop frame (costs 1 atomic load when idle) |
