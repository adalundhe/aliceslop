# OrraMetal Jobs, 18-Core AllCoreRuntime & Deterministic Memory Reference Manual

> **Scope:** Authoritative studio reference for `Engine/Core/AllCoreRuntime.hpp`, `Engine/Core/Jobs.hpp`, `Engine/Core/Memory.hpp`, and their mirrored JSON schemas `Engine/Config/Core/all_core_runtime_config.json`, `Engine/Config/Core/jobs_config.json`, and `Engine/Config/Core/memory_config.json`.
>
> **Build & Include Contract:** C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`), `-IOrraMetal`, Darwin kernel futex (`<os/os_sync_wait_on_address.h>` on macOS 14.4+) with clean `std::atomic::wait` / `std::condition_variable` fallback on older targets. Zero hot-path heap allocations (`0` allocations verified across 320 18-thread dispatches in `tests/AllCoreScalingTest.cpp` and 20,000 `parallelFor` + DAG waves in `tests/EntityTest.cpp`).
>
> **Hardware Baseline:** Engineered natively for Apple M5 Max: **18 heterogeneous CPU cores** (6 Super cores @ 128 KiB L1D / 16 MiB shared L2 + 12 Performance cores @ 64 KiB L1D / two 8 MiB L2 clusters), **128-byte L1/L2 cache lines**, **16 KiB Apple Silicon VM / Metal page alignment**, and 24 MHz ARM64 `cntvct_el0` hardware timebase.

---

## Table of Contents

1. [Apple Silicon M5 Max 18-Core Heterogeneous Topology](#1-apple-silicon-m5-max-18-core-heterogeneous-topology)
2. [`AllCoreRuntime`: Persistent 18-Core Team, Darwin `FutexBarrier` & Guided Wave Dispatch (`AllCoreRuntime.hpp`)](#2-allcoreruntime-persistent-18-core-team-darwin-futexbarrier--guided-wave-dispatch-allcoreruntimehpp)
3. [`Jobs::Scheduler`: Lock-Free Chase-Lev Work-Stealing DAG, Immortal Slabs & Async I/O (`Jobs.hpp`)](#3-jobsscheduler-lock-free-chase-lev-work-stealing-dag-immortal-slabs--async-io-jobshpp)
4. [Deterministic Memory Allocators: `Arena`, `SlabPool` & TLSF `RelocatableHeap` (`Memory.hpp`)](#4-deterministic-memory-allocators-arena-slabpool--tlsf-relocatableheap-memoryhpp)
5. [Complete API Reference Catalog](#5-complete-api-reference-catalog)
6. [Mirrored JSON Configuration Reference & Override Recipes](#6-mirrored-json-configuration-reference--override-recipes)
7. [Production C++20 Engineering Examples](#7-production-c20-engineering-examples)
8. [Apple M5 Max Roofline, Scaling Telemetry & Contention Tuning vs. UE 5.9 / Jolt](#8-apple-m5-max-roofline-scaling-telemetry--contention-tuning-vs-ue-59--jolt)
9. [Concurrency Contract, Subtle Header-vs-Config Findings & Troubleshooting Playbook](#9-concurrency-contract-subtle-header-vs-config-findings--troubleshooting-playbook)

---

## 1. Apple Silicon M5 Max 18-Core Heterogeneous Topology

Naive cross-platform thread pools treat all cores as homogeneous peers, split loops into equal static slices (`N / 18`), and synchronize with busy-wait spin barriers or `std::mutex` condition variables. On Apple M5 Max, all three assumptions break badly:

1. **Cluster Asymmetry (6 Super + 12 Performance):** M5 Max pairs **6 Super cores** (each with 128 KiB L1D sharing a massive 16 MiB L2) with **12 Performance cores** (two clusters of 6 cores, each with 64 KiB L1D sharing 8 MiB L2). Equal static partitioning causes every frame to stall on the slowest Performance core (straggler tail), while small working sets (`< 16 MiB`) spill across L2 cluster fabric when blindly fanned out to 18 cores.
2. **XNU QoS Oversubscription Trap:** If all 18 worker threads run at `QOS_CLASS_USER_INTERACTIVE` (or default QoS), macOS XNU can stack threads onto the 6 Super cores (3x oversubscription) or starve a `QOS_CLASS_DEFAULT` CLI main thread at barriers behind its own higher-QoS workers.
3. **Preemption Spin Convoys:** Pure user-space spin barriers waste 100% CPU across 17 cores for 2–4 ms whenever macOS preempts a single sibling thread for WindowServer or kernel I/O.

### Hardware Auto-Detection (`engine::core::cpuTopology()`)

`CpuTopology::detect()` runs once per process via macOS `sysctlbyname` (`AllCoreRuntime.hpp:154-222`):

| `sysctl` Key | M5 Max Detected Value | `CpuTopology` Field | Engine Usage |
|---|---:|---|---|
| `hw.ncpu` | `18` | `totalCores` | Upper bound for `AllCoreTeam::maxThreads()` and `jobs::workerCount()` |
| `hw.perflevel0.physicalcpu` | `6` | `superCores` | Workers `0..5` -> `QOS_CLASS_USER_INTERACTIVE` (`ExecutionTier::SuperCluster`) |
| `hw.perflevel1.physicalcpu` | `12` | `perfCores` | Workers `6..17` -> `QOS_CLASS_USER_INITIATED` (Performance clusters) |
| `hw.cachelinesize` | `128` | `cacheLineBytes` | Validates `kAllCoreCacheLine = 128` / `jobs::cacheLine = 128` / `kCacheLine = 128` |
| `hw.perflevel0.l1dcachesize` | `131,072` (`128 KiB`) | `superL1DBytes` | Informs solver tile sizing & hot working-set budgets |
| `hw.perflevel1.l1dcachesize` | `65,536` (`64 KiB`) | `perfL1DBytes` | Per-Performance-core L1D budget |
| `hw.perflevel0.l2cachesize` | `16,777,216` (`16 MiB`) | `superL2Bytes` | Shared L2 budget for `SuperCluster` small-wave locality |
| `hw.perflevel1.l2cachesize` | `8,388,608` (`8 MiB`) | `perfL2Bytes` | Per-Performance-cluster L2 budget |
| `mrs cntfrq_el0` | `24,000,000` (`24 MHz`) | `counterFreqHz` | Calibrates `microsecondsToTicks()` for sub-microsecond spin windows |
| Compile-time macOS `>= 14.4` | `true` | `hasDarwinFutex` | Enables `os_sync_wait_on_address` / `os_sync_wake_by_address_{any,all}` |

```text
Apple M5 Max Physical Cluster & QoS Worker Mapping in AllCoreTeam / Jobs::Scheduler
+---------------------------------------------------------------------------------------------------+
|  SUPER CLUSTER (6 Cores, 128 KiB L1D/core, 16 MiB Shared L2)  -- QOS_CLASS_USER_INTERACTIVE       |
|  [Worker 0: Caller Thread*] [Worker 1] [Worker 2] [Worker 3] [Worker 4] [Worker 5]                |
+---------------------------------------------------------------------------------------------------+
|  PERF CLUSTER A (6 Cores, 64 KiB L1D/core, 8 MiB Shared L2)   -- QOS_CLASS_USER_INITIATED         |
|  [Worker 6] [Worker 7] [Worker 8] [Worker 9] [Worker 10] [Worker 11]                              |
+---------------------------------------------------------------------------------------------------+
|  PERF CLUSTER B (6 Cores, 64 KiB L1D/core, 8 MiB Shared L2)   -- QOS_CLASS_USER_INITIATED         |
|  [Worker 12] [Worker 13] [Worker 14] [Worker 15] [Worker 16] [Worker 17]                          |
+---------------------------------------------------------------------------------------------------+
|  ASYNC I/O LANE (1 Dedicated Thread in Jobs::Scheduler)       -- QOS_CLASS_UTILITY                |
|  [ioThread: NVMe tile reads, CoreFile DMA, checkpoint fsync]                                      |
+---------------------------------------------------------------------------------------------------+
* Caller thread auto-promotes itself once via thread_local callerQosPromoted in AllCoreTeam::run().
```

---

## 2. `AllCoreRuntime`: Persistent 18-Core Team, Darwin `FutexBarrier` & Guided Wave Dispatch (`AllCoreRuntime.hpp`)

`engine::core::AllCoreTeam` (accessed globally via `engine::core::allCoreTeam()`) is OrraMetal's zero-allocation synchronous fork-join engine for tight data-parallel physics, collision broadphase, skinning, and batched ECS sweeps.

### 2.1 Zero-Convoy Darwin `FutexBarrier` Architecture

`FutexBarrier` eliminates both steady-state syscalls AND preemption spin convoys using three 128-byte cache-line-isolated 32-bit atomics and an exact ARM64 `seq_cst` Dekker protocol:

```text
engine::core::FutexBarrier  (alignas(128), total sizeof = 512 bytes = 4 isolated cache lines)
+-----------------------------------------------------------------------------------+
| Cache Line 0 (Bytes 0..127):   const uint32_t total; const uint64_t spinTicks;    | Read-only
+-----------------------------------------------------------------------------------+
| Cache Line 1 (Bytes 128..255): std::atomic<uint32_t> arrived { 0 }                | Contended on arrival
+-----------------------------------------------------------------------------------+
| Cache Line 2 (Bytes 256..383): std::atomic<uint32_t> epoch   { 0 }                | Broadcast wake addr
+-----------------------------------------------------------------------------------+
| Cache Line 3 (Bytes 384..511): std::atomic<uint32_t> waiters { 0 }                | Touched ONLY on park!
+-----------------------------------------------------------------------------------+
```

**Protocol Walkthrough (`AllCoreRuntime.hpp:308-342`):**
1. **Fast Path (all 18 cores arrive within `barrier_spin_us = 20 µs`):**
   - Workers `1..N-1` spin on `epoch.load(acquire)` in 32-iteration `yield` (`cpuPause()`) bursts, polling `cntvct_el0` once every 32 yields. Zero writes to `waiters`, **0 syscalls**.
   - Last arriver (`arrived.fetch_add(1, acq_rel) + 1 == total`) resets `arrived = 0`, executes `epoch.store(target, seq_cst)`, checks `waiters.load(seq_cst) != 0` (sees `0` -> skips syscall!). Typical latency: **~0.3–1.0 µs/barrier**.
2. **Preemption Park Path (sibling preempted `> 20 µs`):**
   - Waiting threads execute `waiters.fetch_add(1, seq_cst)` **before** re-reading `epoch.load(seq_cst)`. By sequential consistency, either the waiter sees the new `epoch` or the last arriver sees `waiters > 0` and invokes `os_sync_wake_by_address_all(&epoch, 4, ...)` — **zero lost wakeups**.
   - Parked threads immediately yield their physical cores back to XNU so the preempted sibling completes in microseconds instead of causing a 4 ms convoy (`tests/AllCoreScalingTest.cpp:158-177` proves 2 ms injected sleep resumes cleanly across all 18 threads!).

### 2.2 Persistent `AllCoreTeam` Wake, Join, Re-Entrancy & Exception Lifecycle

```mermaid
stateDiagram-v2
    [*] --> WorkerSpinning: AllCoreTeam spawns workers 1..N-1 (QoS stratified)
    WorkerSpinning --> WorkerExecuting: slot[id].gen != seenGen (0 syscalls when hot)
    WorkerSpinning --> WorkerParked: Idle > worker_spin_us (200 us) -> Dekker seq_cst fence -> os_sync_wait_on_address
    WorkerParked --> WorkerExecuting: Caller increments slot[id].gen + futexWakeOne32(slot.gen)
    WorkerExecuting --> WorkerFinished: Record failures and abort the shared barrier on exception
    WorkerFinished --> WorkerSpinning: Return worker bit and signal the dispatch join
    WorkerFinished --> WakeCaller: Last helper and join sleep bit set
    WakeCaller --> WorkerSpinning: Wake caller then release dispatch
    WorkerSpinning --> Shutdown: ~AllCoreTeam() sets shutdownFlag + wakes all slots
    WorkerParked --> Shutdown: ~AllCoreTeam() sets shutdownFlag + wakes all slots
    Shutdown --> [*]
```

**How a nested call acquires workers**

- Each call owns a stack `DispatchRun`. A worker slot points to that run and holds its local index. Index zero belongs to the caller.
- `leaseWorkers` reserves up to the requested number of helpers from `idleWorkerMask`, subject to the execution tier. The call starts with the workers it gets. A helper can be available again while another member of its earlier dispatch is still finishing.
- Partition the whole input using the dense indices in `[0, active)`. A request for 18 can run with 1, 2 or any other granted count through 18. A logical task number can exceed the number of workers.
- Use `runWithBarrier` for dependent phases. It constructs the barrier for the grant before waking helpers. If any participant throws, the barrier aborts. Check the return from each wait, join all participants and let the caller propagate the exception. A caller exception takes precedence over a helper exception.

### 2.3 Heterogeneous Dispatch Primitives Compared

| Primitive | Work Distribution Algorithm | Bitwise `1T == 18T`? | Best Workload |
|---|---|---|---|
| `team.run(requested, fn(id, active))` | Divide work by the actual participants | Caller-controlled | Independent ranges |
| `team.runWithBarrier(requested, fn(id, active, barrier))` | Share one grant across all phases and check each wait | Caller-controlled | Dependent solver phases |
| `team.parallelForRangesDynamic(count, minChunk, fn(beg, end, wid), maxT, tier)` | Guided chunking: `chunk = max(minChunk, (count - cur) / (active * dynamicChunkDivisor))` (`divisor = 4`) | Yes, when `[beg, end)` writes disjoint output indices | Large uniform or moderately skewed arrays (skinning, particles, culling); Super cores naturally pull ~1.4x more work |
| `team.parallelForDynamic(count, minChunk, fn(i), maxT, tier)` | Element wrapper over `parallelForRangesDynamic` | Yes, when `fn(i)` writes only slot `i` | General per-entity / per-item compute loops |
| `team.parallelForDeterministic(numTasks, fn(taskIdx), maxT, tier)` | Dynamic 1-by-1 stealing via `nextTask.fetch_add(1)` over fixed tasks `0..numTasks-1` | **Guaranteed** when task `t` writes only disjoint output `t` | Heavy 10x-skewed heterogeneous tasks (broadphase query batches, contact islands, ray batches) |
| `team.dispatchWaves(numWaves, counts, fn(w, t, wid), maxT, tier)` | **Single** team launch executing `numWaves` barrier-separated waves via ping-pong `AlignedCursor cursors[2]` | **Guaranteed** with ping-pong double buffers across waves | Multi-pass graph/constraint coloring, Gauss-Seidel waves, iterative relaxation (`0` extra wake overhead!) |

**Multiple waves in one dispatch**

`runWithBarrier` returns the number of participants, including the caller. In both APIs the grant is available after the team joins. A worker can participate without winning a task. Counting distinct item callbacks gives a lower bound on the grant. `ConcurrencyLocklessAuditTest` holds the first item for a bounded time to require a second worker to make progress and verifies every item exactly once.

`dispatchWaves` uses two alternating cursors. While workers take tasks from one, the caller resets the next. A join separates phases. The number of workers is fixed for the call. Testing only `active > 1` cannot repair a barrier constructed with an earlier request. For example, two participants in a barrier sized for six can both wait forever. Use the barrier supplied to the callback, as in the ordered filter in section 7.4.

### 2.4 `AllCoreTeam` Cache-Line Isolation Layout & `WorkerSlot` Broadcast Architecture

The team stores the shutdown flag, idle mask and sleeping mask on separate cache lines. Each aligned `WorkerSlot` holds a generation, a dispatch-local worker index and a pointer to the run. A caller writes those last two fields before publishing the new generation. Each dispatch has its own completion count and exception state.

The caller wakes only the sleeping helpers it leased. A super-cluster request on a six-core cluster can take helpers 1 through 5 if all are idle. When another call owns any of those helpers, the caller works with the smaller grant.

**Darwin Futex Runtime Fallback (`detail::futexWait32` / `futexWakeOne32` / `futexWakeAll32`, `AllCoreRuntime.hpp:229-282`):**
- On macOS `>= 14.4` (`__MAC_OS_X_VERSION_MIN_REQUIRED >= 140400` or `@available(macOS 14.4, *)`), calls XNU's zero-lock user-space futex directly (`os_sync_wait_on_address` / `os_sync_wake_by_address_{any,all}`) over raw `uint32_t` addresses (`static_assert(sizeof(std::atomic<uint32_t>) == 4)`).
- On older macOS deployment targets or non-Apple POSIX builds, seamlessly degrades to C++20 `std::atomic<uint32_t>::wait()` / `notify_one()` / `notify_all()` with identical Dekker memory ordering semantics.

### 2.5 Parking and joining on ARM64

On weakly ordered ARM64 (Apple Silicon), naive "check condition then sleep" patterns lose wakeups because a core's store buffer can delay writing a `sleeping = 1` flag past a subsequent load of the wake variable. `AllCoreRuntime.hpp` uses three distinct **sequentially consistent Dekker pairs**, guaranteeing **0 lost wakeups** with **0 syscalls on the hot path**:

| Sync Point | Waiter Sequence (Before Kernel Park) | Waker Sequence (After Publishing Work) | Why Lost Wakeup Is Impossible |
|---|---|---|---|
| **1. `FutexBarrier::wait`** (`AllCoreRuntime.hpp:317-338`) | `waiters.fetch_add(1, seq_cst)` -> `epoch.load(seq_cst) == oldEpoch` -> `os_sync_wait_on_address(&epoch, oldEpoch)` | `epoch.store(target, seq_cst)` -> `waiters.load(seq_cst) != 0` -> `os_sync_wake_by_address_all(&epoch)` | In the global `seq_cst` total order, either `epoch.store(target)` precedes waiter's `epoch.load` (waiter skips futex) OR `waiters.fetch_add(1)` precedes waker's `waiters.load` (waker invokes `futexWakeAll32`). |
| **2. Worker park** | Publish the worker bit in `sleepingWorkerMask`, fence, recheck the slot generation and wait on the observed generation. | Publish each leased generation, fence and wake sleepers in the leased mask. | The worker sees the new generation or the producer observes its published sleep bit. |
| **3. Caller join** | Set the sleep bit in `joinState` with compare and exchange while helpers remain. Wait on that value and return only after observing zero. | The last helper decrements the count. If the sleep bit is set, it wakes the caller before storing zero with release ordering. | The count and sleep bit share one word. The caller keeps the run alive until the last wake finishes. |

```mermaid
sequenceDiagram
    participant W0 as "Worker 0 (Super Core)"
    participant W1 as "Workers 1..16 (Healthy)"
    participant W17 as "Worker 17 (Preempted 2 ms by XNU)"
    participant Kernel as "Darwin os_sync_wait_on_address"

    W0->>W0: "arrived.fetch_add(1) < 18 -> spin cntvct_el0 (20 us)"
    W1->>W1: "arrived.fetch_add(1) < 18 -> spin cntvct_el0 (20 us)"
    Note over W17: "Preempted by WindowServer for 2 ms!"
    W0->>Kernel: "20 us elapsed -> waiters.fetch_add(1, seq_cst) -> park on &epoch"
    W1->>Kernel: "20 us elapsed -> waiters.fetch_add(1, seq_cst) -> park on &epoch"
    Note over Kernel: "17 cores immediately returned to XNU -> W17 resumes fast!"
    W17->>W17: "arrived.fetch_add(1) + 1 == 18 -> arrived = 0 -> epoch.store(target, seq_cst)"
    W17->>Kernel: "waiters.load(seq_cst) == 17 -> os_sync_wake_by_address_all(&epoch)"
    Kernel-->>W0: "Instant wake -> waiters.fetch_sub(1, release)"
    Kernel-->>W1: "Instant wake -> waiters.fetch_sub(1, release)"
```

### 2.5 Guided Heterogeneous Chunking Math (`parallelForRangesDynamic`)

For an array of `N = 180,000` elements across `active = 18` cores (`6 Super + 12 Perf`), `minChunk = 64`, and `dynamicChunkDivisor = 4` (`divisor = 18 * 4 = 72`), each steal computes:

`chunk = max(minChunk, (count - cur) / 72)`

| Cumulative Stolen `cur` | Remaining `rem` | Dynamic Chunk Size `max(64, rem / 72)` | Stealing Phase Behavior on M5 Max |
|---:|---:|---:|---|
| `0` | `180,000` | **`2,500`** | Coarse initial chunks amortize atomic `fetch_add` to `< 0.05%` overhead; maximize hardware prefetcher streams |
| `45,000` | `135,000` | **`1,875`** | Super cores finish their first `2,500`-item chunk ~1.4x sooner than Perf cores and immediately pull next chunk |
| `90,000` | `90,000` | **`1,250`** | Smooth exponential taper matches remaining work to core throughput |
| `144,000` | `36,000` | **`500`** | Medium tail chunks prevent any slow Perf core from grabbing an oversized late block |
| `175,392` | `4,608` | **`64`** (`minChunk`) | Final 72 tiny `64`-item chunks drain cleanly so all 18 cores cross the finish line within `< 5 µs` of each other! |

Total atomic `fetch_add` operations across all `180,000` elements: **~310 steals total** (~17 per worker vs. 2,812 with fixed `minChunk = 64` stealing — **9x less atomic bus traffic** while preserving near-zero tail skew!).

---

## 3. `Jobs::Scheduler`: Lock-Free Chase-Lev Work-Stealing DAG, Immortal Slabs & Async I/O (`Jobs.hpp`)

While `AllCoreTeam` handles synchronous fork-join loops, `engine::jobs::Scheduler` (`engine::jobs::globalScheduler()`) provides asynchronous **task dependency DAGs** (`submit`, `after`, `whenAll`, `wait`), **nested work-helping parallelism**, **cooperative `StopToken` cancellation**, and a dedicated **`QOS_CLASS_UTILITY` async I/O lane** (`submitIO`).

### 3.1 Unified Thread Pool vs. Standalone `Scheduler`

OrraMetal intentionally avoids spawning two competing 18-thread pools that would thrash XNU across the 6 Super cores:
- Free function `engine::jobs::parallelFor(count, grain, fn [, stopToken])` delegates directly to `detail::parallelForAllCore` -> `engine::core::allCoreTeam()`.
- `jobs::globalScheduler()` constructs `Scheduler(0)`, which sets `delegateParallelForToAllCore = true` — so calling `globalScheduler().parallelFor(...)` from external threads ALSO uses `AllCoreTeam`!
- In automatic mode `parallelWorkers` limits small requests to `superThreads` when the slice count fits `superThreads * superClusterSliceMultiplier`. A barriered solver can use `barrierWorkers` to grow beyond that width as runnable work increases. Explicit team tiers and worker limits still apply.
- **Hybrid 75% Static + 25% Dynamic Tail Partitioning (`Jobs.hpp:676-753`):**
  - When `totalSlices <= 2 * requestedWorkers`: **100% static contiguous chunks** (just 1 atomic `nextSlot.fetch_add(1)` per worker!).
  - When `totalSlices > 2 * requestedWorkers` and `grain >= 4`: first `75%` of slices run as contiguous static blocks (`[0, staticEnd)`), and the final `25%` (`[staticEnd, count)`) are dynamically stolen in `grain`-sized chunks via `tailCursor.fetch_add(grain)` to absorb Super-vs-Perf skew!

### 3.2 Lock-Free Internal Data Structures & Exact Byte Layouts

#### 1. `SmallTask` (64 Bytes Exact — Half an Apple Silicon Cache Line)
```text
engine::jobs::detail::SmallTask  (static_assert(sizeof(SmallTask) == 64))
+-----------------------------------------------------------+-------------------+
| Bytes 0..55 (56 B, alignas(void*))                        | Bytes 56..63 (8 B)|
| std::byte storage[56]                                     | const Ops* ops    |
|  - Inline SBO if sizeof(F) <= 56 && alignof(F) <= 8       |  (invokeAndDestroy|
|    && is_nothrow_move_constructible_v<F>                  |   moveAndDestroy, |
|  - Otherwise holds F* heap pointer (cold fallback)        |   destroy)        |
+-----------------------------------------------------------+-------------------+
```
*Note on `wrap(body, JobHandle)` (`Jobs.hpp:1202-1220`):* `Runner` holds `{ Scheduler* (8 B), JobHandle (8 B), Fn }`, leaving **`40 bytes`** of inline SBO capture space inside `submit`/`after`/`submitIO` before spilling to heap!

#### 2. Immortal BSS `FixedObjectSlab<T, kCapacity>` (ABA-Safe 48-Bit Tagged Treiber Stack)
```text
Global Immortal BSS JobSlabs (placement-new into static std::byte[] — 0 init heap allocs, immune to static dtor order!)
  counters      : FixedObjectSlab<Counter, 2048>           (2048 x 128 B = 256 KiB + 8 KiB nextFree)
  tasks         : FixedObjectSlab<TaskNode, 4096>          (4096 x 72 B  = 288 KiB + 16 KiB nextFree)
  continuations : FixedObjectSlab<ContinuationNode, 2048>  (2048 x 80 B  = 160 KiB + 8 KiB nextFree)

freeHead (alignas(128) std::atomic<uint64_t>):
+-------------------------------------------------------+-----------------------+
| Bits 63..16 (48 bits): Monotonic ABA Tag Counter      | Bits 15..0 (16 bits): |
| Incremented by kTagStep (1<<16) on every CAS pop/push | Free index (0xFFFF=nil|
+-------------------------------------------------------+-----------------------+

Compiler-Verified ARM64 Slab Object Byte-Offset Layouts (LP64 macOS):
TaskNode (sizeof = 72 B, alignof = 8 B):
+-----------------------------------------------------------+----------+-------+
| Bytes 0..63 (64 B): SmallTask task (56 B inline + 8 B ops)| 64..67   | 68..71|
|                                                           | slabIdx  | pad   |
+-----------------------------------------------------------+----------+-------+

ContinuationNode (sizeof = 80 B, alignof = 8 B):
+--------------------------------------------------+-----------+----------+----+---+
| Bytes 0..63 (64 B): SmallTask task               | 64..71    | 72..75   | 76 |77.|
|                                                  | next ptr  | slabIdx  | inl|pad|
+--------------------------------------------------+-----------+----------+----+---+

Counter (alignas(128), sizeof = 128 B on Darwin futex — EXACTLY 1 Apple Silicon Cache Line!):
+--------+--------+--------+--------+----------+------+----+-----------+----------------+
| 0..3   | 4..7   | 8..11  | 12..15 | 16..23   | 24   |25..| 32..39    | 40..127 (88 B) |
| rem    | refCnt | waiters| slabIdx| contHead | hasEr| pad| exception | cache-line pad |
| (u32)  | (u32)  | (u32)  | (u32)  | (uptr)   | (b)  |(7B)| _ptr (8B) | (0 false share)|
+--------+--------+--------+--------+----------+------+----+-----------+----------------+
```
Separating `nextFree[]` into a parallel `std::array<std::atomic<uint32_t>, kCapacity>` prevents `124 B/slot` alignment padding on 128 B-aligned `Counter`s (saving `254 KiB` on the `Counter` slab alone!) while remaining 100% lock-free. The 48-bit tag space (`2^48 = 2.81 × 10^14` operations) takes **>89 years** at `100 million` slab ops/sec to wrap, eliminating Treiber-stack ABA faults completely. If a massive storm temporarily exceeds `2048`/`4096` live objects, `acquire()` transparently falls back to `new T(...)` with `slabIdx = UINT32_MAX` and `release()` calls `delete ptr`.

#### 3. `ChaseLevDeque` (Le et al., PPoPP 2013 ARM64) & Vyukov `InjectorQueue`
- **`ChaseLevDeque` (`Jobs.hpp:445-511`):** One per background worker (`local_deque_capacity = 1024` Po2 slots). Owner pushes/pops LIFO at `bottom` (maximizing L1 temporal locality for child tasks), while idle thieves steal FIFO from `top` (maximizing chunk granularity). Uses exact ARM64 fences: `release` fence in `push()`, `seq_cst` fence after `bottom - 1` in `pop()`, and `acquire` `top` + `seq_cst` fence + `acquire` `bottom` + `seq_cst` CAS in `steal()`.
- **`InjectorQueue` (`Jobs.hpp:517-582`):** Bounded lock-free MPMC Vyukov ring (`injector_queue_capacity = 4096` Po2 slots) for external thread submissions. Each `Cell` pairs a turn-sequence counter `atomic<size_t> seq` with `TaskNode* data`. If `> 4096` concurrent external submissions saturate the ring, `enqueueTask()` transparently falls back to `overflowQueue` (`overflowMutex` + `overflowCount` atomic fast-skip).

#### 4. `WaveSlot::waveState` 64-Bit Packed Atomic Layout (12-Bit Worker Masks)
```text
WaveSlot::waveState  (uint64_t, alignas(128))
+---------------------------------------+-------------------+-------+-------------------+
| Bits 63..25 (39 bits)                 | Bits 24..13 (12 b)| Bit 12| Bits 11..0 (12 b) |
| generation (monotonic wave ID)        | bgLimit (0..4095) | Open  | activeRefs (0..4095)
+---------------------------------------+-------------------+-------+-------------------+
```
Packing `activeRefs` (12 bits = up to `4095` workers), `kOpenBit` (1 bit), `bgLimit` (12 bits = up to `4095` workers, matching `kMaxWaveSlotWorkers = 4095u`), and `generation` (39 bits = 549 billion waves) into **one single 64-bit atomic word** lets workers atomically join a wave with a single `compare_exchange_weak` and lets the caller close the wave with a single `fetch_and(~kOpenBit)`!

### 3.3 Lock-Free Task DAG Execution & Work-Helping `wait()` Sequence

```mermaid
sequenceDiagram
    participant Caller
    participant Sched as "Jobs::Scheduler"
    participant CounterA as "Counter A (rem=1)"
    participant CounterJ as "Counter Joined (rem=2)"
    participant Worker as "Worker Thread (ChaseLev)"
    participant IO as "Async IO Thread (UTILITY)"

    Caller->>Sched: "a = submit(taskA)"
    Sched->>Worker: "enqueueTask -> InjectorQueue -> wakeOneSleepingWorker()"
    Caller->>Sched: "b = submitIO(ioTaskB)"
    Sched->>IO: "ioQueue.push_back -> ioCv.notify_one()"
    Caller->>Sched: "joined = whenAll({a, b})"
    Sched->>CounterA: "tryAttachContinuation(a, inline completeCounter(joined))"
    Note over CounterA: "Lock-free CAS push onto contHead (or inline if kClosed)"
    Caller->>Sched: "finalStep = after(joined, taskFinal)"
    Sched->>CounterJ: "tryAttachContinuation(joined, enqueue taskFinal)"
    Caller->>Sched: "wait(finalStep)"
    loop While !finalStep->done()
        Caller->>Sched: "Work-help: runOneTaskExternal() (prevents nested deadlock!)"
        Note over Caller: "If idle > wait_spin_us (50 us): Dekker park on Counter::remaining futex"
    end
    Worker->>CounterA: "completeCounter(A): rem 1->0, contHead=kClosed -> inline completeCounter(joined)"
    IO->>CounterJ: "completeCounter(B) -> completeCounter(joined): rem 1->0 -> enqueueTask(taskFinal)"
    Worker->>Sched: "Run taskFinal -> completeCounter(finalStep) -> futexWakeAll32(remaining)"
    Sched-->>Caller: "wait() returns (or rethrows first captured std::exception_ptr)"
```

### 3.4 Concurrency Primitive Decision Tree (`AllCoreRuntime` vs. `Jobs::Scheduler`)

```mermaid
flowchart TD
    Start{"What concurrency pattern\ndoes your system need?"}
    Start -- "Disk, NVMe, CoreFile DMA,\nor checkpoint fsync" --> IO["jobs::globalScheduler().submitIO(fn)\nDedicated QOS_CLASS_UTILITY lane"]
    Start -- "Async dependency graph\n(fan-out -> whenAll -> after)" --> DAG["jobs::globalScheduler()\nsubmit / after / whenAll / wait\nWork-helping nested parallelism"]
    Start -- "Synchronous parallel loop" --> Q2{"Need cooperative mid-flight\ncancellation (StopToken)?"}
    Q2 -- "Yes" --> JobsPF["jobs::parallelFor(N, grain, fn, stop.token())\nDelegates to AllCoreTeam + Super L2 heuristic"]
    Q2 -- "No" --> Q3{"Multiple barrier-separated\nwaves back-to-back?"}
    Q3 -- "Yes" --> Waves["allCoreTeam().dispatchWaves(W, counts, fn)\nSingle team launch + ping-pong FutexBarrier"]
    Q3 -- "No" --> Q4{"Skewed per-task cost OR\nstrict 1T == 18T determinism?"}
    Q4 -- "Heavy skew / discrete logical tasks" --> Det["allCoreTeam().parallelForDeterministic(tasks, fn)\n1-by-1 stealing, guaranteed 1T == 18T"]
    Q4 -- "Large uniform range / SIMD slices" --> Dyn["allCoreTeam().parallelForRangesDynamic(N, minChunk, fn)\nGuided stealing (~1.4x Super absorption)"]
```

### 3.5 Lock-Free Algorithm Internals: `ChaseLevDeque`, Vyukov Ring & `Counter::contHead` Closure Proof

#### 1. ARM64 `ChaseLevDeque` (Le et al., PPoPP 2013) Ordering Guarantees (`Jobs.hpp:470-510`)
- **`push(node)` (owner-only):** Loads `bottom` (`relaxed`) and `top` (`acquire`); if `b - t >= capacity` returns `false` (caller falls back to `injector.tryPush`). Writes `buffer[b & mask]` (`relaxed`), executes **`atomic_thread_fence(release)`**, then publishes `bottom.store(b + 1, relaxed)`. Thieves executing `bottom.load(acquire)` strictly see `buffer[b & mask]`.
- **`pop()` (owner-only):** Speculatively decrements `bottom` to `b = bottom - 1` (`relaxed`), executes **`atomic_thread_fence(seq_cst)`**, then reads `t = top.load(relaxed)`.
  - If `t < b`: strictly owned by local worker — **zero CAS, zero contention!**
  - If `t == b`: last-element race with thieves! Owner resolves via `top.compare_exchange_strong(t, t + 1, seq_cst, relaxed)` and restores `bottom = b + 1`. Whichever thread wins the CAS executes the node; the loser returns `nullptr`.
  - If `t > b`: deque was empty — restores `bottom = b + 1` and returns `nullptr`.
- **`steal()` (multi-thief):** Loads `t = top.load(acquire)`, executes **`atomic_thread_fence(seq_cst)`**, loads `b = bottom.load(acquire)`. If `t >= b` returns `nullptr`. Reads `node = buffer[t & mask]` **before** attempting `top.compare_exchange_strong(t, t + 1, seq_cst, relaxed)` (safe because `TaskNode*` is never overwritten while `top == t` and `b - t < capacity`).

#### 2. Vyukov MPMC `InjectorQueue` Lap-Sequence Invariant (`Jobs.hpp:543-581`)
Each slot `i` initializes `cells[i].seq = i`.
- **Empty & ready to write:** `seq == pos` (`diff == 0`). Producer claims `pos` via `enqueuePos.compare_exchange_weak(pos, pos + 1)`, writes `cell.data = node`, then stores `cell.seq = pos + 1` (`release`).
- **Full (ring saturated):** `seq < pos` (`diff < 0`) -> returns `false` immediately so `enqueueTask` routes to `overflowQueue`.
- **Ready to read:** Consumer checks `seq == pos + 1` (`diff == 0`), claims `pos` via `dequeuePos.compare_exchange_weak`, reads `cell.data`, then advances `cell.seq = pos + mask + 1` (`release`, i.e., `pos + capacity`) for the next lap!

#### 3. Lock-Free `Counter::contHead` Continuation State Machine (`Jobs.hpp:1149-1200`)
Attaching a continuation via `after(dep, fn)` or `whenAll(deps)` races concurrently with the last worker calling `completeCounter(dep)`. Both sides synchronize via a single atomic pointer `Counter::contHead` with sentinel `kClosed = 1u`:

```mermaid
stateDiagram-v2
    [*] --> OpenEmpty: Counter(remaining > 0) [contHead = 0]
    OpenEmpty --> OpenList: tryAttachContinuation() CAS 0 -> node*
    OpenList --> OpenList: tryAttachContinuation() CAS head -> newNode* (Treiber push)
    OpenEmpty --> Closed: completeCounter() rem 1->0, contHead.exchange(kClosed, acq_rel) == 0
    OpenList --> Closed: completeCounter() rem 1->0, contHead.exchange(kClosed) returns list -> drain & run/enqueue all
    Closed --> Closed: Late tryAttachContinuation() sees kClosed -> releases node & caller runs/enqueues immediately
```

Because `tryAttachContinuation` re-checks `head == kClosed` inside the CAS loop and `completeCounter` atomically swaps `contHead` to `kClosed` with `acq_rel`, **every continuation executes exactly once** — never zero times (lost wakeup) and never twice!

#### 4. `WorkerSlot::parkState` 3-State Darwin Futex Machine (`Jobs.hpp:585-592, 866-921`)
- `0` (`Awake/Spinning`): Worker is executing tasks or spinning on `cntvct_el0` (`worker_spin_us = 200 µs`). Producers see `0` and skip `futexWakeOne32` (`0` syscalls).
- `1` (`Parked`): Worker wrote `1`, ran `atomic_thread_fence(seq_cst)`, re-verified `!hasWork()`, and entered `os_sync_wait_on_address(&slot.parkState, 1)`.
- `2` (`WakePending`): Producer won `parkState.exchange(2, acq_rel) == 1` and issued **exactly one** `os_sync_wake_by_address_any(&slot.parkState)`. On resume, worker resets `parkState = 0` and decrements `sleepingWorkers`.

### 3.6 `Jobs::Scheduler` Worker Poll Order & Teardown Drain Protocol

Inside `Scheduler::workerLoop(selfBg)` (`Jobs.hpp:1069-1115`), every background worker polls work sources in a strict cache-locality priority hierarchy before spinning and parking:

| Priority | Source | Mechanism | Why This Order |
|---:|---|---|---|
| **1** | Active `WaveSlot` (`tryJoinWave`) | Single atomic CAS on 64-bit `waveState` | Synchronous `parallelFor` waves block the calling frame thread and have highest latency sensitivity |
| **2** | Own `localDeques[selfBg].pop()` | Owner-only LIFO pop (0 CAS when `t < b`) | Maximizes L1D cache warmth for recently spawned child tasks |
| **3** | Global `injector.tryPop()` | Lock-free Vyukov MPMC ring | Picks up external `submit()` / `after()` continuations before stealing from siblings |
| **4** | Cold `popOverflow()` | Fast-skip atomic `overflowCount == 0` check + `overflowMutex` | Drains external burst tasks when `> 4096` submissions saturated the Vyukov ring |
| **5** | Victim `localDeques[(selfBg + k) % bg].steal()` | Round-robin FIFO steal from `top` | Steals coarsest oldest tasks from busy siblings without competing with victim's `bottom` |

**Clean Deterministic Shutdown (`~Scheduler`, `Jobs.hpp:1397-1424`):**
1. Stores `shuttingDown = true` (`release`), executes `atomic_thread_fence(seq_cst)`, and invokes `wakeWorkerUnconditional(slots[w])` across every worker (plus `ioCv.notify_all()`).
2. Joins all `workers` and `ioThread` so no background thread can touch any deque or slab during cleanup.
3. Explicitly drains any unexecuted `TaskNode*` left in `injector`, `overflowQueue`, `localDeques[0..bg-1]`, and `ioQueue`, returning every node to `detail::globalSlabs().tasks` with zero leaked tasks.

### 3.7 `jobs::parallelFor` 75% Static + 25% Atomic-Tail Heterogeneous Scheduling (`detail::parallelForAllCore`)

Pure static splitting (`count / 18`) fails catastrophically on Apple Silicon M5 Max because the 6 Super cores execute ~`1.35–1.50×` faster per thread than the 12 Performance cores — leaving 6 Super cores idle for ~30% of the loop waiting on Performance stragglers. Conversely, pure fine-grained atomic stealing (`fetch_add(grain)` from element `0`) adds unnecessary atomic bus traffic on uniform SIMD loops.

`detail::parallelForAllCore()` (`Jobs.hpp:635-770`) resolves both extremes with a **two-phase 75% static + 25% dynamic tail schedule**:

```text
jobs::parallelFor(count = 180,000, grain = 64, tier = Auto) on M5 Max (6 Super + 12 Perf = 18T)
Total slices = 2,813  (> 2 * 18 = 36 AND grain >= 4 -> 75/25 Hybrid Split Activated!)

[0 ........................................ 134,976) | [134,976 ............ 180,000)
|<----------- 75% Static Phase (2,109 slices) ------>|<-- 25% Dynamic Tail (704) -->|
|  18 contiguous equal slots (~7,499 items/slot)     |  Atomic tailCursor.fetch_add |
|  Worker 0 claims slot 0 immediately (0 atomics!)   |  (grain = 64 items / steal)  |
|  Workers 1..17 claim slots 1..17 via nextSlot      |                              |
|                                                    |                              |
|  Super cores (0..5) finish their 7,499-item static |  Super cores arrive FIRST    |
|  slice ~35% earlier than Perf cores (6..17) ------>|  and absorb ~1.4x share of   |
|                                                    |  the 704 dynamic tail chunks |
|  Perf cores finish their static slice ------------>|  Perf cores help finish last |
|                                                    |  few chunks -> ALL 18 CORES  |
|                                                    |  FINISH WITHIN <= 1 GRAIN!   |
```

| Condition in `detail::parallelForAllCore` | Selected Schedule | Why |
|---|---|---|
| One slice or one requested participant | Run inline | A caller with an out-of-range worker index temporarily uses zero. The parent index returns on completion, cancellation or exception. |
| Already in a jobs loop | `parallelFor` runs inline. `parallelForNested` can lease idle workers until the configured depth limit. | The borrowed worker inherits the current logical depth. |
| Automatic tier, slices within the configured super-cluster budget | Limit the request to the fast cluster width | A wider team can still service independent work. |
| `totalSlices <= 2 * requestedWorkers` | 100% static (`staticEnd = count`) | Too few slices to benefit from a dynamic tail; each worker claims 1 slot via `nextSlot`. |
| `totalSlices > 2 * requestedWorkers && grain < 4` | `requestedWorkers * grain` static + remaining dynamic | Fine-grained irregular loops (`grain = 1..3`) hand each worker just 1 initial grain and steal the rest dynamically so a single expensive item never stalls the wave. |
| `totalSlices > 2 * requestedWorkers && grain >= 4` | **75% static (`(totalSlices * 3) / 4 * grain`) + 25% dynamic tail** | Combines contiguous L1/L2 hardware prefetching for 75% of the loop with exact heterogeneous Super/Perf load balancing across the final 25%! |

**Exception & Cancellation Discipline inside `detail::parallelForAllCore`:**
- When `HasStop == true`, `runRange()` polls `token.stopped()` every 8th iteration (`(i & 7u) == 0u`), avoiding branch overhead inside tight inner loops while aborting promptly on cancellation.
- First thrown exception is captured once via `failed.exchange(true, acq_rel)` into `std::exception_ptr firstErr` (protected by `errMutex`), causing all sibling workers to bail out on their next slot/tail iteration, and is rethrown deterministically on the calling thread after `team.run()` joins!

---

## 4. Deterministic Memory Allocators: `Arena`, `SlabPool` & TLSF `RelocatableHeap` (`Memory.hpp`)

Calling system `malloc`/`free` during gameplay creates unpredictable latency jitter, heap fragmentation over multi-hour sessions, and lock contention across 18 threads. `Engine/Core/Memory.hpp` provides three deterministic, zero-fragmentation allocators built natively around Apple Silicon's **128-byte cache lines** and **16 KiB VM / Metal no-copy page alignment**.

### 4.1 Linear Frame Scratch `Arena` & RAII `ArenaScope`

- **Backing buffer:** Single `posix_memalign(&p, 128, alignUp(cap, 128))` allocation (`default_arena_capacity_bytes = 4 MiB`).
- **Allocation cost:** 3 ALU instructions (`alignUp(cursor, alignment)`, bounds check, `cursor = start + bytes`, update `highWater`). Zero free-list overhead, zero metadata headers between allocations.
- **Typed helpers:**
  - `make<T>(args...)`: placement-new at `alignof(T)`. *(Does NOT register destructors — prefer trivially destructible types or call `~T()` manually before `rewind()`.)*
  - `allocArray<T>(count)`: `static_assert(std::is_trivially_destructible_v<T>)`, guards `count * sizeof(T)` against multiplication overflow, aligns to `max(alignof(T), 16)` for immediate ARM64 NEON 128-bit vector loads/stores.
- **O(1) Scoped Rewind:** `ArenaScope scope(arena);` saves `Marker{cursor}` and rewinds `cursor` on scope exit (`peak()` preserves the lifetime high-water mark for budget telemetry).

### 4.2 Fixed-Size Streaming `SlabPool<BlockBytes, Alignment>`

- **Template parameters:** `BlockBytes = kStreamBlock64K` (`65,536 B`) or `kStreamBlock256K` (`262,144 B`), `Alignment = 4096` (power-of-two; backing buffer aligned to `max(Alignment, 128)`).
- **Zero internal/external fragmentation:** Allocates `maxBlocks * BlockBytes` in one contiguous `posix_memalign` call and manages free indices in an out-of-band `std::vector<uint32_t> nextFree` stack (`O(1)` `acquire()` / `release()`).
- **Pointer validation:** `release(ptr)` validates `ptr != nullptr`, `byte >= storage`, `(byte - storage) % BlockBytes == 0`, and `idx < blockCount` before returning to the free list (returns `false` on foreign/unaligned pointers).

### 4.3 TLSF `RelocatableHeap` & Incremental Sliding Defragmenter

Long-lived variable-size streamed assets (`OCF1` CoreFiles, `StaticTileBlob`s, compressed meshes) allocate and free continuously as the camera traverses districts. `RelocatableHeap` combines **O(1) Two-Level Segregated Fit (TLSF)** allocation with an **8-byte generational handle table** and **budget-bounded incremental compaction**.

#### Handle Table, Address-Order Spans & TLSF Bitmap Layout

```text
RelocatableHandle (8 B, static_assert sizeof == 8)   TypedHandle<T> (8 B wrapper)
+------------------------+------------------------+
| Bytes 0..3: index (u32)| Bytes 4..7: gen (u32)  |   generation == 0 is invalid/null
+------------------------+------------------------+

RelocatableHeap::Slot (40 B, indexed by handle.index):
+--------------+--------------+----------+-----------+----------+----------+-------+--------+
| offset (8 B) | size (8 B)   | spanIdx  | alignment | gen      | nextFree | alive | pinned |
| (byte pos)   | (16B padded) | (4 B O1) | (4 B Po2) | (4 B)    | (4 B)    | (1 B) | (1 B)  |
+--------------+--------------+----------+-----------+----------+----------+-------+--------+

RelocatableHeap::SpanNode (40 B, dual intrusive doubly-linked lists via uint32_t indices):
+--------------+--------------+------+------+----------+----------+------------+----+----+-------+
| offset (8 B) | size (8 B)   | prev | next | freePrev | freeNext | handleSlot | fl | sl | inFree|
|              |              | (addr order)| (TLSF free bin list)| (kNil=hole)| 1B | 1B | (1 B) |
+--------------+--------------+------+------+----------+----------+------------+----+----+-------+

TLSF Segregated Free-List Index (kMinShift = 4 -> 16 B min, kFlCount = 32 -> up to 64 GiB, kSlCount = 16):
  flBitmap (uint32_t)        --> 1 bit per power-of-two size class [2^(fl+4) .. 2^(fl+5) - 1]
  slBitmap[32] (uint16_t)    --> 16 linear sub-bins per fl (6.25% max bin width quantization)
  freeHeads[32][16] (u32)    --> 512 bin head indices into spans[] (2 KiB total — fits in L1D!)
```

#### Three-Tier `findFreeSpan(padded, alignment)` Algorithm (`Memory.hpp:446-525`)

1. **Fast Path 1 — Exact-Bin Reuse (`tlsf_exact_bin_probes = 4`):** Computes `(fl0, sl0) = mappingInsert(padded)` and walks up to `exactBinProbes` nodes in `freeHeads[fl0][sl0]`. When streaming tiles of identical size churn in/out, newly freed holes are recycled in **O(1)** without splitting larger spans.
2. **Fast Path 2 — O(1) TLSF Guaranteed-Fit:** Since all spans begin on 16-byte boundaries (`padded = alignUp(bytes, 16)`), alignment padding inside any span is bounded above by `alignSlack = max(0, alignment - 16)`. `mappingSearch(padded + alignSlack)` rounds up to the next sub-bin boundary, then two `std::countr_zero` instructions (`slBitmap[flNeed]` or `flBitmap`) return a **guaranteed-fit** span in constant time with zero looping.
3. **Fallback Path 3 — Near-OOM Exact Scan (Zero False OOM):** If the heap is nearly full and no guaranteed-fit larger bin exists, scans intermediate populated bins in `[(fl0, sl0) .. (flNeed, slNeed)]` to find any hole whose actual `alignUp(offset, alignment) + padded <= offset + size` — guaranteeing zero false OOM failures from bin rounding (`CoreArchitectureTest.cpp:692-711`).

#### 16 KiB Apple Silicon Page Alignment & Arbitrary Power-of-Two Overrides

- `MemoryConfig::maxAllocationAlignmentBytes` defaults to **`16384`** (`16 KiB`), matching Apple Silicon's hardware VM page size and Metal's `MTLDevice::newBufferWithBytesNoCopy` page-alignment contract.
- `initStorage()` aligns the entire backing memory buffer to `baseAlign = max(maxAllocationAlignmentBytes, 4096u)` and rounds `totalBytes` up to a multiple of `baseAlign` (`>= 64 KiB`).
- Overriding `max_allocation_alignment_bytes` in `memory_config.json` to any power of two `>= 16` (e.g., `65536` for 64 KiB DMA slabs or `262144` for 256 KiB tile heaps) automatically scales both the backing buffer alignment and `allocate()`'s upper alignment check!

#### Incremental Sliding Defragmentation State Machine (`defragmentStep`)

```mermaid
stateDiagram-v2
    [*] --> AllocatedLive: allocate(bytes, align) -> handle {idx, gen}
    AllocatedLive --> PinnedLive: pin(handle, true) [DMA / active GPU upload]
    PinnedLive --> AllocatedLive: pin(handle, false) [resets defragCursor = kNil]
    AllocatedLive --> SlidingDown: defragmentStep(budget) sees preceding free hole
    SlidingDown --> AllocatedLive: memmove(dst, old, size), s.offset=dst, coalesce postHole, invoke onRelocate()
    AllocatedLive --> FreedHole: free(handle) [++generation (skip 0), coalesce prev/next in O(1)]
    PinnedLive --> FreedHole: free(handle)
    FreedHole --> AllocatedLive: TLSF findFreeSpan() splits/reuses hole
    FreedHole --> SingleTrailingSpan: Incremental defrag compacts all holes to tailSpan (frag = 0.0%)
```

**Why `defragmentStep(budgetBytes, onRelocate)` Never Stalls a Frame:**
- **Zero-cost idle early-exit:** Returns `0` immediately in 2 comparisons when `freeSpanCount == 0` OR when the only free span is `tailSpan` (heap already 100% compacted!).
- **Persistent `defragCursor`:** Resumes right where the previous frame stopped (`O(1)` per relocated block, zero full-heap scans). If `free()` opens a hole earlier than `defragCursor`, `defragCursor` jumps back to that earlier hole.
- **Strict budget bounding:** Moves at least one movable block when `moved == 0` (preventing livelock when `budgetBytes < blockSize` of a single large asset), then halts as soon as `moved + nextBlockSize > budgetBytes`.
- **Self-relative `OCF1` synergy:** Because `CoreFile` blobs use 4-byte self-relative `OffsetPtr<T>`, sliding a mounted CoreFile inside `RelocatableHeap` requires **zero internal pointer patching** — `onRelocate` can be a no-op!

### 4.4 Memory Allocator Selection Decision Tree

```mermaid
flowchart TD
    Start{"What is the lifetime and\nsize pattern of the allocation?"}
    Start -- "Single frame / single function\nscratch data (bulk rewind)" --> Arena["engine::core::Arena + ArenaScope\n128 B aligned bump, O(1) rewind, 0 fragmentation"]
    Start -- "Fixed-size DMA / decompression\nblocks (64 KiB or 256 KiB)" --> Slab["engine::core::SlabPool(BlockBytes, Alignment)\nO(1) acquire/release, 0 fragmentation"]
    Start -- "Variable-size long-lived streamed\nassets (OCF1, StaticTileBlob, meshes)" --> Reloc["engine::core::RelocatableHeap (TLSF)\nO(1) alloc/free, 16 KiB Metal align,\nbounded incremental defragmentStep()"]
```

### 4.5 Exact TLSF Two-Level Bin Mapping Table & Sliding Defragmentation Pointer Rewiring

`RelocatableHeap` partitions sizes `[16 B .. 64 GiB)` into `32` power-of-two first-level classes (`fl = msb - 4`), each subdivided into `16` linear second-level bins (`sl = (size >> (msb - 4)) ^ 16`):

| `fl` | Size Range `[2^(fl+4) .. 2^(fl+5) - 1]` | Sub-Bin Step Size (`2^fl` B) | Max Quantization Waste | Typical OrraMetal Assets in Bin |
|---:|---|---:|---:|---|
| `0` | `16 B .. 31 B` | `1 B` (16 B alloc quantum) | `0.0%` | Small header / handle arrays |
| `4` | `256 B .. 511 B` | `16 B` | `<= 6.25%` | Tiny material parameter blocks |
| `8` | `4 KiB .. 8 KiB - 1` | `256 B` | `<= 6.25%` | Small `OCF1` metadata blobs |
| `10` | `16 KiB .. 32 KiB - 1` | `1 KiB` | `<= 6.25%` | Single 16 KiB Metal page CoreFiles |
| `12` | `64 KiB .. 128 KiB - 1` | `4 KiB` | `<= 6.25%` | Compressed `StaticTileBlob` tiles |
| `16` | `1 MiB .. 2 MiB - 1` | `64 KiB` | `<= 6.25%` | High-LOD district `OCF1` slabs |
| `20` | `16 MiB .. 32 MiB - 1` | `1 MiB` | `<= 6.25%` | Streaming geometry arenas |
| `31` | `32 GiB .. 64 GiB - 1` | `2 GiB` | `<= 6.25%` | Large unified-memory pools |

#### Step-by-Step Sliding Defragmentation Rewiring (`defragmentStep`, `Memory.hpp:751-786`)

When sliding live block `L` (at `oldOffset`, alignment `A`, size `S`) down into preceding free hole `H` (at `holeStart`, size `holeSize`), `dstOffset = alignUp(holeStart, A)` produces two exact topological cases:

```text
Case 1: preGap == 0 (holeStart already satisfies L's alignment A — common for uniform 16 KiB tiles!)
  BEFORE:  ... <-> [ H: holeStart .. oldOffset (FREE) ] <-> [ L: oldOffset .. oldOffset+S (LIVE) ] <-> [ N ]
  ACTION:  memmove(dst=holeStart, src=oldOffset, S);  unlink H;  re-insert H AFTER L as postHole;
  AFTER:   ... <-> [ L: holeStart .. holeStart+S (LIVE) ] <-> [ H: holeStart+S .. oldOffset+S (FREE) ] <-> [ N ]
           (Then coalesceFreeSpan(H) merges H with N if N is also FREE! Zero new SpanNodes allocated!)

Case 2: preGap > 0 (holeStart was unaligned for L, e.g., 64 B holeStart before a 4096 B-aligned block L!)
  BEFORE:  ... <-> [ H: holeStart .. oldOffset (FREE) ] <-> [ L: oldOffset .. oldOffset+S (LIVE) ] <-> [ N ]
  ACTION:  memmove(dst=dstOffset, src=oldOffset, S);  shrink H to [holeStart..dstOffset) (preGap);
           allocSpanNode() postIdx for [dstOffset+S..oldOffset+S) (postHole); insert postIdx AFTER L;
  AFTER:   ... <-> [ H: preGap (FREE) ] <-> [ L: dstOffset..dstOffset+S (LIVE) ] <-> [ postIdx: postHole (FREE) ] <-> [ N ]
           (Then coalesceFreeSpan(postIdx) merges postIdx with N if N is FREE!)
```
In both cases, `s.offset` updates atomically in place, `onRelocate(RelocatableHandle{slotIdx, generation}, memory + dstOffset, delta)` fires with `delta < 0`, and `defragCursor` advances straight to `mergedHole` so the very next iteration pulls the next live block seamlessly into the newly enlarged trailing hole!

### 4.6 `RelocatableHeap` Metadata Overhead & Per-Frame Defrag Budget Sizing

Because `Slot` (`40 B`) and `SpanNode` (`40 B`) live out-of-band from `memory`, every single byte of `memory` is usable payload (zero in-band headers breaking 16 KiB Metal page alignment!):

| Active Allocation Scale | `slots` Vector (`40 B` each) | Worst-Case `spans` (`~2x` live, `40 B` each) | Fixed TLSF Tables (`freeHeads` + bitmaps) | Total Out-of-Band Metadata |
|---:|---:|---:|---:|---:|
| `256` live blocks (default reserve) | `10.0 KiB` | `20.0 KiB` | `2.1 KiB` | **`32.1 KiB`** |
| `4,096` live blocks (dense district) | `160.0 KiB` | `320.0 KiB` | `2.1 KiB` | **`482.1 KiB`** |
| `65,536` live blocks (city-scale stress) | `2.50 MiB` | `5.00 MiB` | `2.1 KiB` | **`7.50 MiB`** |

**Per-Frame Defragmentation Budget Formula:**
If open-world streaming churns `C` MiB/sec of variable-size blocks at display rate `F` Hz (e.g., `60` fps), choose `defragBudgetBytes >= ceil((C * 1024 * 1024) / F) * 1.5`. For example, at `10 MiB/s` churn at `60` fps, `256 KiB/frame` (`defrag_budget_per_frame_bytes = 262144` in `static_tile_blob_config.json`) provides **`15.0 MiB/s`** of compaction bandwidth (~`4–8 µs` of `memmove` on M5 Max unified memory @ >400 GB/s!), keeping steady-state `Stats::fragmentationRatio` pinned near **`0.00%`** with zero frame-time spikes!

---

## 5. Complete API Reference Catalog

Every signature below is verified verbatim against `AllCoreRuntime.hpp`, `Jobs.hpp`, and `Memory.hpp`.

### 5.1 `Engine/Core/AllCoreRuntime.hpp` (`engine::core`)

| Symbol | Verbatim Signature | Complexity / Notes |
|---|---|---|
| `ExecutionTier` | `enum class ExecutionTier : uint8_t { Auto = 0, SuperCluster = 1, AllCores = 2 };` | Cluster dispatch policy |
| `AllCoreRuntimeConfig` | `fromConfig(const ConfigObject&, std::string_view)`, `loadDefaultConfig(ConfigRegistry&)` (`"Core/AllCoreRuntime"`) | Strict schema v1 |
| Timing / Pause helpers | `cpuPause() noexcept`, `readHardwareCounter() noexcept`, `hardwareCounterFreqHz() noexcept`, `microsecondsToTicks(uint64_t us) noexcept` | ARM64 `yield`, `cntvct_el0`, `cntfrq_el0` |
| `CpuTopology` / `cpuTopology()` | `static CpuTopology detect() noexcept`, `bool isHeterogeneous() const noexcept`, `const CpuTopology& cpuTopology() noexcept` | Detected once via macOS `sysctlbyname` |
| `FutexBarrier` | `explicit FutexBarrier(uint32_t n, uint64_t spinUs = 20ull) noexcept`, `bool wait(uint32_t& localEpoch) noexcept` | Return from the callback if `wait` returns false. |
| `AllCoreTeam` ctors / queries | `AllCoreTeam()`, `explicit AllCoreTeam(const AllCoreRuntimeConfig&)`, `topology()`, `maxThreads()`, `superThreads()`, `perfThreads()`, `barrierSpinUsValue()`, `dynamicChunkDivisorPerWorker()`, `defaultExecutionTier()`, `resolveThreads(uint32_t requested, ExecutionTier tier = ExecutionTier::Auto)` | Persistent QoS-stratified worker team (`kMaxTeamThreads = 32u`) |
| `AllCoreTeam::run` | `run(uint32_t requestedThreads, Fn&& fn, ExecutionTier tier = ExecutionTier::Auto)` | Divide work by the `active` count passed to `fn(workerId, active)`. Busy teams may grant fewer workers than requested. |
| `AllCoreTeam::runWithBarrier` | `uint32_t runWithBarrier(uint32_t requestedThreads, Fn&& fn, uint64_t spinUsOverride = 0, ExecutionTier tier = ExecutionTier::Auto)` | Use `fn(workerId, active, barrier)` for synchronized phases. The team sizes its barrier after leasing workers and cancels it on a callback exception. |
| `parallelForRangesDynamic` | `template <class Fn> void parallelForRangesDynamic(size_t count, size_t minChunk, Fn&& fn, uint32_t maxThreads = 0u, ExecutionTier tier = ExecutionTier::AllCores)` | Guided chunk stealing `fn(size_t start, size_t end, uint32_t workerId)` |
| `parallelForDynamic` | `template <class Fn> void parallelForDynamic(size_t count, size_t minChunk, Fn&& fn, uint32_t maxThreads = 0u, ExecutionTier tier = ExecutionTier::AllCores)` | Element wrapper `fn(size_t i)` |
| `parallelForDeterministic` | `template <class Fn> void parallelForDeterministic(size_t numTasks, Fn&& fn, uint32_t maxThreads = 0u, ExecutionTier tier = ExecutionTier::AllCores)` | 1-by-1 stealing over `0..numTasks-1`; exact `1T == NT` |
| `dispatchWaves` | `template <class Fn> uint32_t dispatchWaves(uint32_t numWaves, const uint32_t* waveTaskCounts, Fn&& fn, uint32_t maxThreads = 0u, ExecutionTier tier = ExecutionTier::Auto)` | Returns the grant for all phases, or zero for empty work. |
| `allCoreTeam()` | `inline AllCoreTeam& allCoreTeam(const AllCoreRuntimeConfig* startup = nullptr)` | Persistent hardware team. Supply the resolved configuration on first access. |

### 5.2 `Engine/Core/Jobs.hpp` (`engine::jobs`)

| Symbol | Verbatim Signature | Complexity / Notes |
|---|---|---|
| Constants | `cacheLine = 128`, `kExternalWorker = -1`, `kMaxWaveSlotWorkers = 4095u` | 12-bit worker masks in `WaveSlot` |
| `JobsConfig` | `fromConfig(const ConfigObject&, std::string_view)`, `loadDefaultConfig(ConfigRegistry&)` (`"Core/Jobs"`) | Strict schema v1 |
| `StopSource` / `StopToken` | `StopSource::token() const& noexcept` (`&&` deleted!), `requestStop() noexcept`, `StopToken::active()`, `stopped()` | Cache-line-isolated cooperative cancellation |
| `JobHandle` | 8-byte intrusive smart pointer to slab-backed `Counter`; copy/move/`reset()`/`operator bool()`/`operator->()`/`get()` | `static_assert(sizeof(JobHandle) == sizeof(void*))` |
| `Counter` | `alignas(128)`, `done() const noexcept` | `2048` pre-allocated in immortal BSS `JobSlabs` |
| `Scheduler` ctors / queries | `explicit Scheduler(size_t threadCount = 0)`, `explicit Scheduler(const JobsConfig& cfg)`, `threadCount()`, `workerCount()`, `superCoreCount()`, `localDequeCapacity()`, `injectorQueueCapacity()` | `threadCount == 0` delegates external `parallelFor` to `AllCoreTeam` |
| `Scheduler::submit` | `template <class Fn> JobHandle submit(Fn&& fn)` | Wait-free slab acquire + local Chase-Lev push or Vyukov injector push |
| `Scheduler::after` | `template <class Fn> JobHandle after(const JobHandle& dependency, Fn&& fn)` | Lock-free CAS continuation attachment; never blocks caller |
| `Scheduler::whenAll` | `JobHandle whenAll(std::span<const JobHandle> deps)` | Zero-alloc inline-completion fan-in counter |
| `Scheduler::submitIO` | `template <class Fn> JobHandle submitIO(Fn&& fn)` | Dispatches onto dedicated `QOS_CLASS_UTILITY` `ioThread` |
| `Scheduler::wait` | `void wait(const JobHandle& h)` | Work-helping nested-safe wait + Darwin futex park; rethrows captured exception |
| `Scheduler::parallelFor` | `bool parallelFor(size_t count, size_t grain, const Fn& fn [, StopToken token])` | Returns `false` iff stopped via `StopToken` |
| Free functions | `globalScheduler(const JobsConfig* startup = nullptr)`, `workerCount()`, `superCoreCount()`, `currentWorkerIndex()`, `parallelFor(count, grain, fn [, token])` | `currentWorkerIndex()` returns `0..N-1` inside parallel region or `-1` outside |

### 5.3 `Engine/Core/Memory.hpp` (`engine::core`)

| Symbol | Verbatim Signature | Complexity / Notes |
|---|---|---|
| Constants / Helpers | `kCacheLine = 128`, `kStreamBlock64K = 65536`, `kStreamBlock256K = 262144`, `alignUp(size_t value, size_t alignment) noexcept` | `alignment` must be power of two |
| `MemoryConfig` | `fromConfig(const ConfigObject&, std::string_view)`, `loadDefaultConfig(ConfigRegistry&)` (`"Core/Memory"`) | Strict schema v1 |
| `Arena` / `ArenaScope` | `Arena(size_t capacityBytes = 4 MiB)`, `Arena(const MemoryConfig&)`, `allocate(bytes, align)`, `make<T>(args...)`, `allocArray<T>(count)`, `mark()`, `rewind(Marker)`, `reset()`, `used()`, `capacity()`, `peak()`, `ArenaScope(Arena&)` | `O(1)` bump; throws `std::bad_alloc` on overflow, `std::invalid_argument` on non-Po2 alignment |
| `SlabPool<BlockBytes, Alignment>` | `explicit SlabPool(uint32_t maxBlocks)`, `acquire() noexcept`, `release(void*) noexcept`, `usedBlocks()`, `capacityBlocks()`, `usedBytes()`, `capacityBytes()` | `O(1)` acquire/release; returns `nullptr` when full; **do not double-free** |
| `RelocatableHandle` / `TypedHandle<T>` | `struct RelocatableHandle { uint32_t index = 0, generation = 0; ... }` (`8 B`) | `generation == 0` is null/invalid |
| `RelocatableHeap` ctors | `RelocatableHeap(size_t capacityBytes = 64 MiB)`, `RelocatableHeap(size_t capacityBytes, const MemoryConfig&)`, `RelocatableHeap(const MemoryConfig&)` | Base aligned to `max(maxAllocationAlignmentBytes, 4096)` |
| `RelocatableHeap` alloc/free/pin | `valid(h)`, `allocate(size_t bytes, uint32_t alignment = 16)`, `free(h) noexcept`, `pin(h, bool pinned = true) noexcept`, `resolve(h)`, `resolveAs<T>(TypedHandle<T>)`, `sizeOf(h)` | `allocate` returns `{}` on OOM; throws `std::invalid_argument` if `bytes == 0`, non-Po2, or `alignment > maxAllocationAlignment` |
| `RelocatableHeap` defrag & stats | `defragmentStep(size_t budgetBytes [, OnRelocate&&])`, `stats()`, `usedBytes()`, `freeBytes()`, `capacityBytes()`, `fragmentCount()`, `maxAllocationAlignmentBytes()`, `slotCapacity()`, `spanCapacity()` | `O(1)` per moved block; `Stats::fragmentationRatio = 1.0 - largestFree / totalFree` |

---

## 6. Mirrored JSON Configuration Reference & Override Recipes

### 6.1 `Engine/Config/Core/all_core_runtime_config.json` (`engine::core::AllCoreRuntimeConfig`)

**Lookup key:** `registry.loadEngine<engine::core::AllCoreRuntimeConfig>("Core/AllCoreRuntime")`.

| JSON Key | C++ Field | Default | Validation (`AllCoreRuntime.hpp:73-88`) | Valid Range | Tuning Effect |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `requireSchemaVersion(1u)` | `1` | Schema guard |
| `worker_spin_us` | `workerSpinUs` | `200` | `requireInt64AtLeast(..., 0)` | `>= 0` | Bridges consecutive sub-ms waves at `< 1 µs` wake latency while dropping to `0%` CPU when idle |
| `join_spin_us` | `joinSpinUs` | `40` | `requireInt64AtLeast(..., 0)` | `>= 0` | Absorbs Super-vs-Perf finish skew on caller thread before parking into Darwin futex |
| `barrier_spin_us` | `barrierSpinUs` | `20` | `requireInt64AtLeast(..., 0)` | `>= 0` | `FutexBarrier` spin window before parking preempted waves (prevents 4 ms spin convoys) |
| `max_team_threads` | `maxTeamThreads` | `32` | `requireUintAtLeast(..., 1u)` | `>= 1` | Upper clamp on `AllCoreTeam` worker count (effective `min(hw.ncpu, max_team_threads)`) |
| `dynamic_chunk_divisor_per_worker` | `dynamicChunkDivisorPerWorker` | `4` | `requireUintAtLeast(..., 1u)` | `>= 1` | Guided stealing granularity `chunk = max(minChunk, rem / (active * divisor))`; raise to `8` for heavy skew, lower to `2` for uniform SIMD |
| `default_execution_tier` | `defaultExecutionTier` | `"auto"` | `requireString` enum | `"auto" \| "super_cluster" \| "all_cores"` | Exposed via `team.defaultExecutionTier()` (pass explicitly to `resolveThreads`/`parallelFor*` — see Section 9.2!) |

### 6.2 `Engine/Config/Core/jobs_config.json` (`engine::jobs::JobsConfig`)

**Lookup key:** `registry.loadEngine<engine::jobs::JobsConfig>("Core/Jobs")`.

| JSON Key | C++ Field | Default | Validation (`Jobs.hpp:48-55`) | Valid Range | Tuning Effect |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `requireSchemaVersion(1u)` | `1` | Schema guard |
| `default_thread_count` | `defaultThreadCount` | `0` | `requireUintAtLeast(..., 0u, 4095u)` | `[0, 4095]` | Zero selects automatic width. Positive values bound the process job width and configure the scheduler pool. |
| `max_worker_threads` | `maxWorkerThreads` | `254` | `requireUintAtLeast(..., 1u, 4095u)` | `[1, 4095]` | Upper bound for the scheduler and synchronous job requests, including the caller on shared waves. |
| `local_deque_capacity` | `localDequeCapacity` | `1024` | `requirePowerOfTwoUint(..., 16u)` | Power of 2 `>= 16` | Per-worker Chase-Lev work-stealing deque slots (`1024 * 8 B = 8 KiB/worker`) |
| `injector_queue_capacity` | `injectorQueueCapacity` | `4096` | `requirePowerOfTwoUint(..., 16u)` | Power of 2 `>= 16` | External MPMC Vyukov ring slots (`4096 * 16 B = 64 KiB`); spills to mutex `overflowQueue` if saturated |
| `worker_spin_us` | `workerSpinUs` | `200` | `requireInt64AtLeast(..., 0)` | `>= 0` | Worker idle spin before `parkWorker()` Darwin futex sleep |
| `wait_spin_us` | `waitSpinUs` | `50` | `requireInt64AtLeast(..., 0)` | `>= 0` | `Scheduler::wait()` spin before parking on `Counter::remaining` futex |
| `worker_wait_timeout_us` | `workerWaitTimeoutUs` | `100` | `requireInt64AtLeast(..., 1)` | `>= 1` | Timeout for worker-side `os_sync_wait_on_address_with_timeout` to re-check deques/waves |
| `super_cluster_slice_multiplier` | `superClusterSliceMultiplier` | `6` | `requireUintAtLeast(..., 1u)` | `>= 1` | Controls the automatic width for scheduler loops and shared jobs. |
| `max_nested_parallel_for_depth` | `maxNestedParallelForDepth` | `8` | `requireUintAtLeast(..., 1u)` | `>= 1` | `jobs::parallelForNested` inherits the calling depth on each borrowed worker. At the limit, new calls run inline until their parent returns. |

### 6.3 `Engine/Config/Core/memory_config.json` (`engine::core::MemoryConfig`)

**Lookup key:** `registry.loadEngine<engine::core::MemoryConfig>("Core/Memory")`.

| JSON Key | C++ Field | Default | Validation (`Memory.hpp:47-54`) | Valid Range | Tuning Effect |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `requireSchemaVersion(1u)` | `1` | Schema guard |
| `default_arena_capacity_bytes` | `defaultArenaCapacityBytes` | `4194304` (4 MiB) | `requireSizeAtLeast(..., 128)` | `>= 128` | Default backing capacity for `Arena(cfg)` |
| `default_relocatable_heap_bytes` | `defaultRelocatableHeapBytes` | `67108864` (64 MiB) | `requireSizeAtLeast(..., 65536)` | `>= 64 KiB` | Default backing capacity for `RelocatableHeap(cfg)` |
| `max_allocation_alignment_bytes` | `maxAllocationAlignmentBytes` | `16384` (16 KiB) | `requirePowerOfTwoUint(..., 16u)` | Power of 2 `>= 16` | Backing buffer alignment & max `allocate(bytes, align)`; matches Apple Silicon 16 KiB VM / Metal no-copy pages |
| `initial_heap_slot_reserve` | `initialHeapSlotReserve` | `256` | `requireUintAtLeast(..., 1u)` | `>= 1` | Pre-reserved `RelocatableHeap::slots` vector entries (`40 B` each) |
| `initial_heap_span_reserve` | `initialHeapSpanReserve` | `512` | `requireUintAtLeast(..., 1u)` | `>= 1` | Pre-reserved `RelocatableHeap::spans` vector entries (`40 B` each) |
| `tlsf_exact_bin_probes` | `tlsfExactBinProbes` | `4` | `requireUintAtLeast(..., 1u)` | `>= 1` | Head probe depth in exact TLSF bin `(fl0, sl0)` before falling back to guaranteed-fit bin |
| `default_stream_block_bytes` | `defaultStreamBlockBytes` | `65536` (64 KiB) | `requireSizeAtLeast(..., 4096u)` | `>= 4 KiB` | Advisory default streaming I/O block granularity for streaming consumers |

### 6.4 Production Override Recipes

#### Recipe A: Heavy Open-World Streaming + 64 KiB DMA Alignment (`Core/Memory`)

```json
// Overrides/Core/memory_config.json
{
  "default_arena_capacity_bytes": 16777216,
  "default_relocatable_heap_bytes": 536870912,
  "max_allocation_alignment_bytes": 65536,
  "initial_heap_slot_reserve": 4096,
  "initial_heap_span_reserve": 8192,
  "tlsf_exact_bin_probes": 8
}
```
*Impact:* Supports `64 KiB` aligned allocations (matching `.orrapak` DMA slab alignment) inside a 512 MiB `RelocatableHeap` with zero vector reallocations up to 4,096 simultaneously mounted blobs.

#### Recipe B: Ultra-Low-Power Laptop Battery / Background Editor Mode (`Core/AllCoreRuntime` + `Core/Jobs`)

```json
// Overrides/Core/all_core_runtime_config.json
{
  "worker_spin_us": 10,
  "join_spin_us": 5,
  "barrier_spin_us": 5
}
```
```json
// Overrides/Core/jobs_config.json
{
  "worker_spin_us": 10,
  "wait_spin_us": 5
}
```
*Impact:* Workers park into Darwin kernel futex after 10 µs instead of 200 µs, cutting idle power draw between sparse editor viewport frames while keeping wake latency ~3–5 µs.

#### Recipe C: Massive Fan-Out Task Graph (Offline Asset Cooker / NavMesh Bake)

```json
// Overrides/Core/jobs_config.json
{
  "local_deque_capacity": 8192,
  "injector_queue_capacity": 32768
}
```
*Impact:* Eliminates `overflowQueue` mutex fallback even when submitting tens of thousands of concurrent fine-grained bake jobs from external threads.

---

## 7. Production C++20 Engineering Examples

### 7.1 Example 1: Deterministic `1T == 18T` Parallel Reduction Recipe (Bitwise-Exact Floating-Point Sum Across Heterogeneous Cores)

Floating-point addition is **not associative** (`(a + b) + c != a + (b + c)`). Calling `std::atomic<float>` or accumulating per-worker totals indexed by `workerId` breaks `1T == 18T` bitwise determinism because Super cores steal more chunks than Performance cores!

The OrraMetal canonical pattern splits the array into **fixed logical buckets** (`kBuckets = 128` independent of thread count), computes each bucket's exact partial sum in parallel via `parallelForDeterministic`, and merges the `kBuckets` partials in **fixed ascending index order** on the caller thread:

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace deterministic_reduction_example {

namespace core = engine::core;

// Bitwise-identical across 1T, 4T, 6T (SuperCluster), 12T, and 18T (AllCores)!
inline float deterministicKineticEnergySum(const std::vector<float>& masses,
                                           const std::vector<float>& speeds,
                                           uint32_t threadCountOverride = 0u) {
    assert(masses.size() == speeds.size());
    const size_t n = masses.size();
    if (n == 0u) return 0.f;

    // Fixed logical partition count: completely independent of hardware thread count!
    constexpr size_t kBuckets = 128u;
    const size_t bucketStride = (n + kBuckets - 1u) / kBuckets;
    const size_t activeBuckets = (n + bucketStride - 1u) / bucketStride;

    // Pad each partial slot to its own 128 B cache line? Not even needed if each bucket writes ONCE at the end
    // into a local register accumulator first — zero false sharing in the inner loop!
    std::array<float, kBuckets> partials{};

    auto& team = core::allCoreTeam();
    team.parallelForDeterministic(
        activeBuckets,
        [&](size_t b) noexcept {
            const size_t beg = b * bucketStride;
            const size_t end = std::min(n, beg + bucketStride);
            float localSum = 0.f; // Pure register accumulation — zero cache-line writes inside loop!
            for (size_t i = beg; i < end; ++i) {
                const float v = speeds[i];
                localSum = std::fma(0.5f * masses[i], v * v, localSum);
            }
            partials[b] = localSum; // Single disjoint write per logical bucket
        },
        threadCountOverride,
        core::ExecutionTier::AllCores);

    // Deterministic fixed-order final tree/serial merge over <= 128 buckets (~40 ns!):
    float total = 0.f;
    for (size_t b = 0u; b < activeBuckets; ++b)
        total += partials[b];
    return total;
}

inline void verifyBitwiseParity1Tvs18T() {
    std::vector<float> m(100000u), v(100000u);
    for (size_t i = 0; i < m.size(); ++i) {
        m[i] = 1.0f + float(i % 97u) * 0.13f;
        v[i] = 0.5f + float((i * 17u) % 251u) * 0.07f;
    }

    const float e1  = deterministicKineticEnergySum(m, v, /*1T*/ 1u);
    const float e6  = deterministicKineticEnergySum(m, v, /*6T*/ 6u);
    const float e18 = deterministicKineticEnergySum(m, v, /*All*/ 0u);

    uint32_t b1 = 0, b6 = 0, b18 = 0;
    std::memcpy(&b1, &e1, 4);
    std::memcpy(&b6, &e6, 4);
    std::memcpy(&b18, &e18, 4);
    assert(b1 == b6 && b6 == b18); // EXACT bit-for-bit IEEE-754 parity!
}

} // namespace deterministic_reduction_example
```

---

### 7.2 Example 2: Multi-Wave `dispatchWaves` Constraint Relaxation + Lock-Free `Jobs::Scheduler` DAG (`submit`/`submitIO`/`whenAll`/`after` + `StopToken`)

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"
#include <array>
#include <atomic>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>

namespace waves_and_dag_example {

namespace core = engine::core;
namespace jobs = engine::jobs;

inline void runMultiWaveAndJobDag() {
    // 1. Multi-wave ping-pong relaxation inside ONE AllCoreTeam launch (zero extra wakes, 0 heap allocs):
    constexpr uint32_t kNodes = 256u;
    constexpr uint32_t kWaves = 6u;
    const std::array<uint32_t, kWaves> waveCounts = { kNodes, kNodes, kNodes, kNodes, kNodes, kNodes };

    std::vector<float> bufA(kNodes, 1.0f);
    std::vector<float> bufB(kNodes, 1.0f);

    core::allCoreTeam().dispatchWaves(
        kWaves, waveCounts.data(),
        [&](uint32_t w, uint32_t i, uint32_t /*workerId*/) noexcept {
            const auto& src = (w & 1u) ? bufB : bufA;
            auto& dst       = (w & 1u) ? bufA : bufB;
            const uint32_t prev = (i + kNodes - 1u) % kNodes;
            const uint32_t next = (i + 1u) % kNodes;
            dst[i] = 0.5f * src[i] + 0.25f * (src[prev] + src[next]);
        });

    // 2. Lock-free Task DAG on globalScheduler() combining CPU compute, nested fan-out, and async I/O:
    auto& sched = jobs::globalScheduler();
    std::atomic<uint32_t> cpuWorkDone{ 0u };
    std::atomic<uint32_t> ioWorkDone{ 0u };
    uint32_t mergedChecksum = 0u;

    // Fan out 4 CPU tasks (note lambda captures <= 40 B so SmallTask stays 100% inline SBO, 0 heap allocs!):
    std::array<jobs::JobHandle, 5> stage1{};
    for (uint32_t k = 0; k < 4u; ++k) {
        stage1[k] = sched.submit([&sched, &cpuWorkDone, k]() {
            // True nested parallelism: work-helping wait() inside a worker never deadlocks!
            auto child = sched.submit([&cpuWorkDone, k]() noexcept {
                cpuWorkDone.fetch_add(k + 1u, std::memory_order_relaxed);
            });
            sched.wait(child);
        });
    }
    // Concurrent disk/checkpoint job on dedicated QOS_CLASS_UTILITY async I/O thread:
    stage1[4] = sched.submitIO([&ioWorkDone]() noexcept {
        ioWorkDone.store(100u, std::memory_order_release);
    });

    // Zero-alloc fan-in -> continuation:
    jobs::JobHandle allStage1 = sched.whenAll(std::span<const jobs::JobHandle>{ stage1 });
    jobs::JobHandle finalize  = sched.after(allStage1, [&]() noexcept {
        mergedChecksum = cpuWorkDone.load(std::memory_order_acquire) + ioWorkDone.load(std::memory_order_acquire);
    });

    sched.wait(finalize);
    assert(mergedChecksum == (1u + 2u + 3u + 4u) + 100u);

    // 3. Cooperative early cancellation via StopSource / StopToken on jobs::parallelFor:
    jobs::StopSource cancel;
    std::atomic<int64_t> foundIndex{ -1 };
    const bool finishedAll = jobs::parallelFor(
        16384u, /*grain=*/64u,
        [&](size_t i) noexcept {
            if (i == 4096u) {
                foundIndex.store(int64_t(i), std::memory_order_release);
                cancel.requestStop();
            }
        },
        cancel.token());
    assert(!finishedAll && foundIndex.load(std::memory_order_acquire) == 4096);
}

} // namespace waves_and_dag_example
```

---

### 7.3 Example 3: Full Deterministic Memory Stack (`ArenaScope` + `SlabPool` + 16 KiB Metal-Aligned TLSF `RelocatableHeap` with Pinning & Bounded Defrag)

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Memory.hpp"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace deterministic_memory_example {

namespace core = engine::core;

struct TileGpuHeader {
    uint32_t tileId;
    uint32_t vertexCount;
    float    boundsRadiusCm;
};

inline void runMemoryStackDemo(core::ConfigRegistry& cfgReg) {
    // 1. Load mirrored MemoryConfig (honors any Engine/Config/Core/memory_config.json overrides).
    auto cfgRes = core::MemoryConfig::loadDefaultConfig(cfgReg);
    assert(cfgRes.ok());
    const core::MemoryConfig& memCfg = *cfgRes.value();

    // 2. Frame scratch Arena with RAII ArenaScope rewind (0 fragmentation, 128 B aligned):
    core::Arena frameScratch(memCfg);
    {
        core::ArenaScope scope(frameScratch);
        // allocArray enforces is_trivially_destructible_v and >= 16 B NEON alignment!
        float* tempNormals = frameScratch.allocArray<float>(4096u);
        auto*  hdr         = frameScratch.make<TileGpuHeader>(TileGpuHeader{ 7u, 12000u, 2500.f });
        tempNormals[0] = hdr->boundsRadiusCm;
        assert(frameScratch.used() >= 4096u * sizeof(float) + sizeof(TileGpuHeader));
    }
    assert(frameScratch.used() == 0u && frameScratch.peak() > 16384u);

    // 3. Fixed 64 KiB DMA SlabPool (matching NVMe / LZFSE decompression blocks):
    core::SlabPool<core::kStreamBlock64K, 4096> dmaPool(/*maxBlocks=*/16u);
    void* ioBuf = dmaPool.acquire();
    assert(ioBuf != nullptr && (reinterpret_cast<uintptr_t>(ioBuf) % 4096u) == 0u);
    assert(dmaPool.usedBlocks() == 1u);
    assert(dmaPool.release(ioBuf) && dmaPool.usedBlocks() == 0u);

    // 4. TLSF RelocatableHeap with 16 KiB Apple Silicon / Metal no-copy page alignment:
    core::RelocatableHeap heap(/*capacityBytes=*/4u * 1024u * 1024u, memCfg);
    assert(heap.maxAllocationAlignmentBytes() == memCfg.maxAllocationAlignmentBytes);

    std::vector<core::TypedHandle<TileGpuHeader>> liveTiles;
    liveTiles.reserve(32u);
    for (uint32_t i = 0; i < 32u; ++i) {
        // Align every tile to 16 KiB so it can be wrapped directly in Metal newBufferWithBytesNoCopy!
        const core::RelocatableHandle raw = heap.allocate(32768u, /*alignment=*/16384u);
        assert(raw);
        auto* p = static_cast<TileGpuHeader*>(heap.resolve(raw));
        assert((reinterpret_cast<uintptr_t>(p) % 16384u) == 0u);
        *p = TileGpuHeader{ i, 8192u + i, 500.f + float(i) };
        liveTiles.push_back({ raw });
    }

    // Pin tile #5 while an active MTLCommandBuffer / DMA transfer reads its bytes:
    heap.pin(liveTiles[5].raw, true);
    const void* pinnedAddrBefore = heap.resolve(liveTiles[5].raw);

    // Free every even tile to create heavy checkerboard fragmentation:
    for (size_t i = 0; i < liveTiles.size(); i += 2u) {
        assert(heap.free(liveTiles[i].raw));
        liveTiles[i] = {};
    }
    const auto fragBefore = heap.stats();
    // 16 x 32 KiB freed holes + 3.0 MiB trailing span => 1 - 3.0 / 3.5 = 1/7 (~0.1429).
    assert(fragBefore.freeHoleCount > 8u && fragBefore.fragmentationRatio > 0.1);

    // Run bounded per-frame sliding defragmentation (128 KiB/frame budget):
    size_t relocatedEvents = 0u;
    for (int frame = 0; frame < 16; ++frame) {
        (void)heap.defragmentStep(128u * 1024u, [&](core::RelocatableHandle h, void* newAddr, ptrdiff_t delta) {
            assert(h != liveTiles[5].raw); // Pinned block MUST NOT move!
            assert(delta < 0 && newAddr == heap.resolve(h));
            assert((reinterpret_cast<uintptr_t>(newAddr) % 16384u) == 0u); // Alignment preserved!
            ++relocatedEvents;
        });
    }
    assert(relocatedEvents > 0u && heap.resolve(liveTiles[5].raw) == pinnedAddrBefore);

    // Once GPU command buffer signals completion, unpin tile #5 (automatically resets defragCursor!)
    heap.pin(liveTiles[5].raw, false);
    while (heap.defragmentStep(128u * 1024u) > 0u) {}

    const auto fragAfter = heap.stats();
    assert(fragAfter.freeHoleCount == 1u && fragAfter.fragmentationRatio < 1e-6);

    // Every surviving handle resolves to intact data on exact 16 KiB boundaries:
    for (size_t i = 1; i < liveTiles.size(); i += 2u) {
        const TileGpuHeader* hdr = heap.resolveAs(liveTiles[i]);
        assert(hdr != nullptr && hdr->tileId == uint32_t(i));
        assert((reinterpret_cast<uintptr_t>(hdr) % 16384u) == 0u);
    }
}

} // namespace deterministic_memory_example
```

---

### 7.4 Filter in order with per-worker scratch and a shared barrier

`runWithBarrier` grants a team for this call. Each worker filters a contiguous part of the input into its own arena. The first wait makes the counts available to worker zero. The second wait publishes the destination offsets. The output keeps input order even when the caller runs the whole job on a busy team.

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Memory.hpp"
#include <limits>
#include <stdexcept>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>

namespace per_worker_arena_scatter_example {

namespace core = engine::core;

struct alignas(core::kAllCoreCacheLine) WorkerScratch {
    core::Arena arena{ 256u * 1024u }; // Initial capacity per worker
    uint32_t*   localOut = nullptr;
    uint32_t    count    = 0u;
    uint32_t    baseOff  = 0u;
};

// Filters all elements where predicate(i) holds into `packedOut` in exact ascending order!
inline void parallelDeterministicFilter(const std::vector<float>& input,
                                        float threshold,
                                        std::vector<uint32_t>& packedOut,
                                        std::vector<WorkerScratch>& scratches,
                                        uint32_t threadOverride = 0u) {
    auto& team = core::allCoreTeam();
    const uint32_t nw = team.resolveThreads(threadOverride);
    const size_t n = input.size();
    if (n == 0u) {
        packedOut.clear();
        return;
    }

    if (n > std::numeric_limits<uint32_t>::max()) throw std::length_error("filter indices");
    packedOut.resize(n);
    uint32_t totalMatched = 0u;
    if (scratches.size() < nw) scratches.resize(nw);
    // Size the arenas for a single grant. Reuse allocations across calls.
    for (uint32_t i = 0; i < nw; ++i)
        if (scratches[i].arena.capacity() < n * sizeof(uint32_t))
            scratches[i].arena = core::Arena(n * sizeof(uint32_t));

    team.runWithBarrier(nw, [&](uint32_t wid, uint32_t active, core::FutexBarrier& barrier) {
        uint32_t epoch = 0u;
        auto& sc = scratches[wid];
        core::ArenaScope scope(sc.arena); // Automatically rewinds worker Arena on wave exit!

        // Contiguous static range per worker -> preserves ascending input index order across workers!
        const size_t base  = n / active;
        const size_t rem   = n % active;
        const size_t first = size_t(wid) * base + std::min<size_t>(wid, rem);
        const size_t last  = first + base + (wid < rem ? 1u : 0u);

        sc.localOut = sc.arena.allocArray<uint32_t>(last - first);
        uint32_t cnt = 0u;
        for (size_t i = first; i < last; ++i) {
            if (input[i] > threshold)
                sc.localOut[cnt++] = uint32_t(i);
        }
        sc.count = cnt;

        // Barrier 1: All workers finished Phase 1 filtering into private 128 B-isolated Arenas.
        if (!barrier.wait(epoch)) return;

        // Only the granted lanes produced counts.
        if (wid == 0u) {
            uint32_t offset = 0u;
            for (uint32_t w = 0u; w < active; ++w) {
                scratches[w].baseOff = offset;
                offset += scratches[w].count;
            }
            totalMatched = offset;
        }

        // Barrier 2: Prefix offsets visible to all workers.
        if (!barrier.wait(epoch)) return;

        // Phase 2: Disjoint parallel memcpy into final packed array (zero contention, exact ascending order!).
        if (sc.count > 0u) {
            std::memcpy(packedOut.data() + sc.baseOff, sc.localOut, size_t(sc.count) * sizeof(uint32_t));
        }
    });

    packedOut.resize(totalMatched);
}

inline void verifyFilterParity() {
    std::vector<float> data(65536u);
    for (size_t i = 0; i < data.size(); ++i)
        data[i] = float((i * 73u) % 1000u) * 0.001f;

    std::vector<WorkerScratch> scratches{};
    std::vector<uint32_t> out1T, automatic;
    parallelDeterministicFilter(data, 0.75f, out1T, scratches, /*1T*/ 1u);
    parallelDeterministicFilter(data, 0.75f, automatic, scratches, /*Auto*/ 0u);
    assert(out1T == automatic);
}

} // namespace per_worker_arena_scatter_example
```

---

### 7.5 Example 5: Config-Driven Standalone `jobs::Scheduler(JobsConfig)` with Exception Propagation & Clean Recovery

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Jobs.hpp"
#include <atomic>
#include <cassert>
#include <stdexcept>

namespace config_scheduler_example {

namespace core = engine::core;
namespace jobs = engine::jobs;

inline void runConfiguredSchedulerDemo(core::ConfigRegistry& cfgReg) {
    auto cfgRes = jobs::JobsConfig::loadDefaultConfig(cfgReg);
    assert(cfgRes.ok());

    // Construct a custom standalone Scheduler honoring jobs_config.json (e.g., custom deque/injector sizing).
    jobs::JobsConfig customCfg = *cfgRes.value();
    customCfg.defaultThreadCount = 4u; // Standalone 4-worker pool (uses own WaveSlot + superClusterSliceMultiplier)
    jobs::Scheduler sched(customCfg);

    assert(sched.localDequeCapacity() == customCfg.localDequeCapacity);
    assert(sched.injectorQueueCapacity() == customCfg.injectorQueueCapacity);

    // 1. Verify worker exception propagates cleanly through wait() to caller:
    auto failing = sched.submit([]() {
        throw std::runtime_error("simulated bake fault");
    });
    bool caught = false;
    try {
        sched.wait(failing);
    } catch (const std::runtime_error&) {
        caught = true;
    }
    assert(caught);

    // 2. Verify Scheduler remains 100% healthy after exception & supports deep nested work-helping wait:
    std::atomic<int> total{ 0 };
    auto root = sched.submit([&]() {
        auto childA = sched.submit([&]() noexcept { total.fetch_add(10, std::memory_order_relaxed); });
        auto childB = sched.after(childA, [&]() noexcept { total.fetch_add(20, std::memory_order_relaxed); });
        sched.wait(childB);
    });
    sched.wait(root);
    assert(total.load(std::memory_order_acquire) == 30);
}

} // namespace config_scheduler_example
```

---

### 7.6 Example 6: Config-Driven `AllCoreTeam(AllCoreRuntimeConfig)` Honoring `defaultExecutionTier()` + RAII Double-Free-Safe 16 KiB Metal DMA `SlabPool`

Directly addresses two subtle engine invariants documented in Section 9.2:
1. `AllCoreTeam::parallelForRangesDynamic()` defaults `tier = ExecutionTier::AllCores` rather than reading `team.defaultExecutionTier()`; pass `team.defaultExecutionTier()` explicitly when honoring `all_core_runtime_config.json`.
2. `SlabPool::release()` validates alignment and range but does **not** catch double-free; wrap acquired slab blocks in a move-only `SlabLease` RAII guard so every 256 KiB 16 KiB-aligned Metal DMA block is guaranteed to be released **at most once**.

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Memory.hpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <utility>

namespace configured_team_and_slab_lease_example {

namespace core = engine::core;

// Move-only RAII guard preventing accidental double-free or leak on SlabPool<BlockBytes, Alignment>.
template <size_t BlockBytes, size_t Alignment>
class SlabLease {
    core::SlabPool<BlockBytes, Alignment>* pool_ = nullptr;
    void* ptr_ = nullptr;

public:
    SlabLease() noexcept = default;
    SlabLease(core::SlabPool<BlockBytes, Alignment>& pool, void* p) noexcept : pool_(&pool), ptr_(p) {}
    SlabLease(const SlabLease&) = delete;
    SlabLease& operator=(const SlabLease&) = delete;

    SlabLease(SlabLease&& other) noexcept
        : pool_(std::exchange(other.pool_, nullptr)), ptr_(std::exchange(other.ptr_, nullptr)) {}

    SlabLease& operator=(SlabLease&& other) noexcept {
        if (this != &other) {
            release();
            pool_ = std::exchange(other.pool_, nullptr);
            ptr_  = std::exchange(other.ptr_, nullptr);
        }
        return *this;
    }

    ~SlabLease() noexcept { release(); }

    void release() noexcept {
        if (pool_ != nullptr && ptr_ != nullptr) {
            const bool ok = pool_->release(ptr_);
            assert(ok);
            ptr_  = nullptr;
            pool_ = nullptr;
        }
    }

    [[nodiscard]] void* data() const noexcept { return ptr_; }
    [[nodiscard]] explicit operator bool() const noexcept { return ptr_ != nullptr; }
};

inline void runConfiguredTeamAndMetalDmaSlabs(core::ConfigRegistry& cfgReg) {
    // 1. Load mirrored AllCoreRuntimeConfig (with optional studio override e.g. default_execution_tier="super_cluster"):
    auto acrRes = core::AllCoreRuntimeConfig::loadDefaultConfig(cfgReg);
    assert(acrRes.ok());
    const core::AllCoreRuntimeConfig& acrCfg = *acrRes.value();

    core::AllCoreTeam customTeam(acrCfg);
    assert(customTeam.barrierSpinUsValue() == acrCfg.barrierSpinUs);
    assert(customTeam.dynamicChunkDivisorPerWorker() == acrCfg.dynamicChunkDivisorPerWorker);

    // 2. Allocate a 16 KiB Apple Silicon / Metal no-copy page-aligned 256 KiB DMA SlabPool:
    constexpr size_t kMetalPageAlign = 16384u;
    core::SlabPool<core::kStreamBlock256K, kMetalPageAlign> dmaRing(/*maxBlocks=*/8u);

    std::array<SlabLease<core::kStreamBlock256K, kMetalPageAlign>, 4> activeBlocks{};
    for (auto& lease : activeBlocks) {
        void* raw = dmaRing.acquire();
        assert(raw != nullptr && (reinterpret_cast<std::uintptr_t>(raw) % kMetalPageAlign) == 0u);
        lease = SlabLease<core::kStreamBlock256K, kMetalPageAlign>(dmaRing, raw);
    }
    assert(dmaRing.usedBlocks() == 4u);

    // 3. Populate all 4x 256 KiB DMA blocks in parallel while explicitly honoring customTeam.defaultExecutionTier():
    constexpr size_t kU32PerBlock = core::kStreamBlock256K / sizeof(uint32_t); // 65,536 u32s per block
    const core::ExecutionTier configuredTier = customTeam.defaultExecutionTier();
    for (size_t b = 0u; b < activeBlocks.size(); ++b) {
        auto* dst = static_cast<uint32_t*>(activeBlocks[b].data());
        customTeam.parallelForRangesDynamic(
            kU32PerBlock, /*minChunk=*/1024u,
            [dst, b](size_t start, size_t end, uint32_t) noexcept {
                for (size_t i = start; i < end; ++i)
                    dst[i] = uint32_t((b << 20u) ^ i);
            },
            /*maxThreads=*/0u, configuredTier);
    }

    // 4. Deterministic RAII release (calling release() twice is a safe no-op; zero double-free possible!):
    activeBlocks[0].release();
    activeBlocks[0].release(); // Safe idempotent no-op!
    assert(dmaRing.usedBlocks() == 3u);
    for (auto& lease : activeBlocks)
        lease.release();
    assert(dmaRing.usedBlocks() == 0u);
}

} // namespace configured_team_and_slab_lease_example
```

---

## 8. Apple M5 Max Roofline, Scaling Telemetry & Contention Tuning vs. UE 5.9 / Jolt

### 8.1 Verified Apple M5 Max Measurements (`ARCHITECTURE.md:66-74`, `AllCoreScalingTest.cpp`, `EntityTest.cpp`)

| Benchmark / Metric | OrraMetal (Measured M5 Max) | Heap Allocs | Reference Baseline | Advantage |
|---|---:|---:|---|---|
| `AllCoreScalingTest` uniform compute (`180,000` items, `18T`) | **72.0 µs** (**12.48x** scaling across 6S+12P) | **0** | Static 18-slice split suffers ~1.4x Performance-core straggler tail | Eliminates heterogeneous tail |
| `FutexBarrier` steady-state all-18-core rendezvous (`4,000` barriers) | **~0.3–1.0 µs / barrier** (`0` syscalls) | **0** | `pthread_barrier` / `std::mutex` CV (~8–25 µs); spin barrier stalls 4 ms on preemption | **10–30x** & **0 convoy** |
| `ParallelPhysicsWorld` (`1,240` dynamic boxes, `AllCoreTeam` + `FutexBarrier`) | **2,532.3 steps/sec** (`0.395 ms/step`) @ 12T; `1T == 18T` exact | **0** | JoltPhysics `Distribution` peak `452.5 steps/sec` (`2.210 ms/step`) | **5.60x** vs. Jolt |
| `jobs::parallelFor` 10,000 waves + `Scheduler` 10,000 DAG waves (`EntityTest.cpp`) | Sub-10 µs/wave across all 18 threads | **0** | UE 5.9 `FTaskGraphInterface` (`~15–45 µs` dispatch + `TGraphTask` heap allocs) | **0 allocs** + **3–6x** faster |
| `RelocatableHeap` TLSF (4,096 mixed blocks + 2,048 frees + full defrag) | O(1) ~20–45 ns/alloc, ~15–30 ns/free; `0.00%` final frag | **0** (in pre-reserved pool) | System `malloc`/`free` multi-thread lock + permanent open-world fragmentation | Bounded latency + **0% frag** |

```mermaid
xychart-beta
    title "Apple M5 Max Multi-Core Physics Throughput: OrraMetal AllCoreRuntime vs Jolt (steps/sec, higher is better)"
    x-axis ["Jolt 4T Peak", "Orra 1T", "Orra 6T Super", "Orra 12T 6S+6P"]
    y-axis "Steps per second" 0 --> 2800
    bar [452.5, 733.7, 2429.8, 2532.3]
```

### 8.2 Roofline & Cache-Contention Tuning Playbook on M5 Max

1. **Choose `SuperCluster` (`6T`) vs. `AllCores` (`18T`) by Working-Set Roofline:**
   - **Shared-L2 sweet spot (`<= 16 MiB` read-write shared dataset, `< 100 µs` compute):** Run on `ExecutionTier::SuperCluster` (6 Super cores sharing one unified 16 MiB L2). Moving dirty cache lines across the 3 L2 clusters (Super <-> Perf A <-> Perf B) costs ~40–65 ns per coherence miss; staying inside Super L2 avoids fabric traffic completely (`ChaoticDynamicBurst` peaks at `2,917.8 sps` on 6T Super vs `2,811.8 sps` on 12T!).
   - **Compute-bound or streaming bandwidth-bound (`> 150 µs` compute, disjoint per-task slices, or large `> 16 MiB` datasets):** Run on `ExecutionTier::AllCores` (all 18 cores) using `parallelForRangesDynamic` or `parallelForDeterministic` so the 6 Super cores naturally absorb ~1.4x more chunks than the 12 Performance cores.
2. **Enforce 128-Byte Cache-Line Padding on Per-Worker Atomics & Counters:**
   - Apple Silicon's L1/L2 coherency granularity is **128 bytes** (double x86's 64 bytes!). Placing two workers' mutable counters 64 bytes apart causes catastrophic false sharing across M5 Max's 3 L2 clusters. Always align per-worker structs to `alignas(engine::core::kAllCoreCacheLine)` (`128`).
3. **Never Exceed 40 Bytes of Captures in `Scheduler::submit`/`after`/`submitIO` Hot Loops:**
   - `SmallTask` is `64 B` (`56 B` inline storage), and `Scheduler::wrap()` consumes `16 B` (`Scheduler*` + `JobHandle`), leaving **40 bytes** for user captures. Capturing `> 40 B` (or a non-`noexcept`-movable type!) silently triggers `new F(...)` inside `SmallTask`! Pass a single pointer to a pre-allocated task context struct.
4. **Tune `grain` in `jobs::parallelFor` & `minChunk` in `AllCoreTeam`:**
   - Target `>= 4–8 µs` of work per stolen chunk to amortize atomic `fetch_add` (~8–15 ns uncontended, ~40–90 ns under 18-core contention). For trivial per-element math (e.g., 10 FLOPs/item), set `minChunk` / `grain` to `256–1024`; for heavy tasks (e.g., BVH ray query or IK solve), set `grain = 1..8`.

### 8.3 M5 Max Runtime Footprint & Scaling Sweet-Spot Matrix

| Runtime Component | Static / Persistent Memory Footprint | Primary Cache Residency | Bottleneck / Ceiling |
|---|---:|---|---|
| `detail::globalSlabs()` (`JobSlabs` immortal BSS) | `256 KiB` (`Counter`) + `288 KiB` (`TaskNode`) + `160 KiB` (`Continuation`) + `32 KiB` (`nextFree`) = **`736 KiB`** | Super 16 MiB L2 | `2048` live `Counter`s / `4096` live `TaskNode`s before cold heap fallback |
| `Jobs::Scheduler` (`17` bg workers, default config) | `17 * 8 KiB` (`ChaseLevDeque`) + `64 KiB` (`InjectorQueue`) + `17 * 128 B` (`WorkerSlot`) = **`202 KiB`** | L1D / L2 | `4096` queued external tasks before `overflowQueue` mutex |
| `AllCoreTeam` (`18` threads) | `18 * 128 B` (`WorkerSlot`) + header = **`~3 KiB`** | L1D | `max_team_threads` (default `32`, ceiling-free in JSON) |
| `FutexBarrier` (stack-allocated per `run`/`dispatchWaves`) | **`512 B`** (`4` isolated 128 B cache lines) | L1D | ~`0.3–1.0 µs` healthy; parks cleanly at `barrier_spin_us = 20 µs` |
| `RelocatableHeap` TLSF bin index | `4 B` `flBitmap` + `64 B` `slBitmap` + `2048 B` `freeHeads` = **`2.06 KiB`** | **100% L1D resident!** | Max alignment `max_allocation_alignment_bytes` (default `16 KiB`, arbitrary Po2) |

| Workload Profile on M5 Max | Recommended Thread Target | Recommended Primitive | Expected Speedup vs. 1T |
|---|---|---|---|
| Tiny shared-L2 wave (`< 50 µs`, `< 36` slices, e.g., hair/cloth patch) | `6T` (`SuperCluster`) | `jobs::parallelFor` (`Auto`) or `ExecutionTier::SuperCluster` | **3.5–5.2x** (zero cross-L2 traffic) |
| Medium physics island / contact manifold solve (`200–400 µs`) | `6T`–`12T` (`6S` or `6S+6P`) | `AllCoreTeam::run` + `FutexBarrier` / `dispatchWaves` | **3.1–3.5x** (`5.60x` vs. Jolt!) |
| Heavy uniform compute / culling / skinning (`> 200 µs`, disjoint output) | `18T` (`AllCores`) | `parallelForRangesDynamic` (`divisor = 4`) | **11.5–13.5x** (`12.48x` measured!) |
| Heavy 10x-skewed tasks (QBVH4 ray batches, pathfinding, baking) | `18T` (`AllCores`) | `parallelForDeterministic` | **10–13x** with exact `1T == 18T` parity |

---

## 9. Concurrency Contract, Subtle Header-vs-Config Findings & Troubleshooting Playbook

### 9.1 Strict Threading Contract

1. **Never Spawn Ad-Hoc `std::thread` Worker Pools:** Always dispatch CPU compute through `allCoreTeam()`, `jobs::parallelFor()`, or `jobs::globalScheduler()`. Extra compute threads oversubscribe the 6 `USER_INTERACTIVE` Super cores and defeat XNU QoS stratification.
2. **Thread Safety of `Memory.hpp` Allocators:**
   - `Arena`, `SlabPool`, and `RelocatableHeap` are **single-owner (non-thread-safe)** by design to keep allocation overhead at ~3–30 ns with zero atomic overhead.
   - For multi-threaded frame scratch, give each worker its own 128 B-aligned `Arena` (indexed by `workerId`) and rewind after the wave joins!
   - For `RelocatableHeap`, perform `allocate()`, `free()`, `pin()`, and `defragmentStep()` strictly on the owner thread between parallel read phases; once pinned or between `defragmentStep()` calls, arbitrary numbers of worker threads may read resolved `const void*` memory concurrently.
3. **Never Cache Raw Pointers Across `RelocatableHeap::defragmentStep()`:** Store `RelocatableHandle` / `TypedHandle<T>` (`8 B`) and resolve via `heap.resolve(h)` inside the active frame, OR `heap.pin(h, true)` during active DMA/GPU execution.
4. **`StopSource` Lifetime Rule:** `StopSource::token() const&&` is explicitly `= delete` (`Jobs.hpp:85`) so a temporary `StopSource{}.token()` cannot dangle. Keep `StopSource` alive on the stack until the synchronous `parallelFor()` returns.

### 9.2 Subtle Header-vs-Config Findings & Implementation Nuances

1. **Execution tier.** `AllCoreTeam::resolveThreads` resolves `Auto` from `default_execution_tier`. Set `max_team_threads` in `Core/AllCoreRuntime` to bound the hardware team. The value returned by `resolveThreads` is a request. Inside a collective use the supplied `active` count to partition work and the barrier from `runWithBarrier` to synchronize it.
2. **Startup.** Load `AllCoreRuntimeConfig` and `JobsConfig` from the session registry, then call `allCoreTeam(teamConfig)` and `jobs::globalScheduler(jobsConfig)` before constructing a client. Each freezes its profile on first use. A conflicting later registration fails. A synchronous job can read the registered settings without constructing another scheduler.
3. **Shared and independent job limits.** `jobs::parallelFor`, `jobs::parallelForNested`, `parallelWorkers` and `barrierWorkers` use the same process settings. With `max_worker_threads` set to 3 and `default_thread_count` set to 2, direct job calls can request at most two participants. The automatic tier uses `super_cluster_slice_multiplier` within this ceiling. A separately constructed scheduler applies its own settings and leaves the process profile intact. `workerCeiling` applies the registered profile, the requested limit and the current nesting depth to solver requests. A direct call to the hardware team bypasses the jobs profile. Use `jobs::parallelForGranted(count, grain, limit, fn)` for a synchronous batch with a caller limit. Zero for `limit` uses the process profile. An empty range returns zero without starting the team. A nonempty range returns the granted lane count after the join. Lane indices start at zero even if a single borrowed parent runs the entire batch inline. The grant includes the caller and describes participation, not time spent computing.
4. **`MemoryConfig::default_stream_block_bytes` Is an Advisory Config Constant (`Memory.hpp:40, 162`):**
   - `SlabPool<BlockBytes, Alignment>` takes `BlockBytes` as a compile-time template parameter (`kStreamBlock64K` default), so `MemoryConfig::defaultStreamBlockBytes` is read by runtime streaming modules rather than by `SlabPool`'s constructor.
5. **`SlabPool::release()` Does Not Guard Double-Free (`Memory.hpp:202-218`):**
   - Validating pointer alignment/range catches foreign pointers, but calling `release(ptr)` twice on the same block pushes `idx` onto `freeHead` twice and corrupts `liveCount`. Track ownership via RAII wrappers around acquired slab blocks.
6. **`RelocatableHeap::free()` Wraps Generation `0xFFFFFFFF -> 1` (`Memory.hpp:670-671`):**
   - Unlike `ecs::Registry::destroy()` (which permanently retires a slot on 32-bit wrap), `RelocatableHeap` skips `0` and recycles the slot with `generation = 1`.
7. **`Arena::make<T>()` Does Not Invoke Destructors on `rewind()`/`reset()` (`Memory.hpp:122-125`):**
   - Only allocate trivially destructible types in `Arena`, or explicitly call `obj->~T()` before `ArenaScope` exits.

### 9.3 Troubleshooting Playbook

| Symptom | Root Cause | Verified Fix |
|---|---|---|
| Unexpected heap allocations inside `jobs::globalScheduler().submit(...)` hot loop | Captured lambda exceeds `40 B` (`SmallTask` `56 B` minus `16 B` `Runner` overhead) or captures a type without `noexcept` move constructor; OR `> 2048` simultaneous live `Counter`s / `> 4096` live `TaskNode`s overflowed `JobSlabs`. | Shrink captures to `<= 40 B` (pass pointer to context struct), verify `std::is_nothrow_move_constructible_v`, and bound active in-flight handles `<= 2048`. |
| `1T` and `18T` floating-point totals differ in low mantissa bits (`1e-6`) | Accumulated floats in worker-arrival order or per-`workerId` buckets whose chunk assignment varies between `1T` and `18T`. | Partition into a fixed logical bucket count independent of thread count, use `parallelForDeterministic`, and merge buckets in ascending index order (see Example 1). |
| `AllCoreTeam::run` executes slower on `18T` than `6T` for a 20 µs kernel | Tiny working set (`< 16 MiB`) suffered cross-L2-cluster cache coherence bounce across Super + Perf A + Perf B. | Pass `ExecutionTier::SuperCluster` (6 cores inside unified 16 MiB Super L2) or increase `grain` so `jobs::parallelFor`'s Super-cluster heuristic triggers. |
| `RelocatableHeap::allocate(bytes, align)` throws `std::invalid_argument` | Either `bytes == 0`, `alignment` is not a power of two, or `alignment > max_allocation_alignment_bytes` (default `16384`). | Raise `max_allocation_alignment_bytes` in `memory_config.json` (must be power of two `>= 16`) and construct `RelocatableHeap(cap, memCfg)`. |
| `RelocatableHeap::allocate()` returns null handle `{0, 0}` despite `freeBytes() >= bytes` | Heap has enough total free bytes across disconnected holes, but no single hole fits `alignUp(bytes, 16)` at `alignment`. | Call `heap.defragmentStep(budgetBytes)` incrementally each frame (or a full compaction loop `while (heap.defragmentStep(budget) > 0) {}` on OOM retry), and ensure long-lived allocations are not left `pin()`ned indefinitely. |
| Corrupted data after `RelocatableHeap::defragmentStep()` | Held a raw `void*` / `T*` obtained from `resolve()` across `defragmentStep()` without calling `pin(h, true)`. | Store `RelocatableHandle` / `TypedHandle<T>` across frames and re-call `resolve(h)`, or `pin(h, true)` until DMA/GPU completes. |
| A nested barrier hangs | Its expected participant count exceeds the number of leased workers, or a participant left before the join. | Use `runWithBarrier`, partition by `active`, and check every wait. All participants reach the same joins unless aborted. Test a partial grant as well as single-worker and full-team calls. |
| `Scheduler::wait()` deadlocks when all workers spawn child tasks and wait | Used an external blocking primitive (`std::mutex`/`std::condition_variable`/spinning) instead of `sched.wait(handle)`. | Always wait on `JobHandle` via `sched.wait(h)`, which performs Chase-Lev work-helping to drain child tasks on the waiting worker thread. |
| High idle CPU (`100%` on 17 cores) between sparse 10 Hz editor refreshes | Custom spin config set `worker_spin_us` very high (e.g., `50000` = 50 ms). | Keep `worker_spin_us` at `200` (default) or `10–50` for battery/editor workloads so idle workers park in Darwin futex at `0%` CPU. |
