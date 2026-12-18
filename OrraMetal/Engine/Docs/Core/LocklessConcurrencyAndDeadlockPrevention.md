# OrraMetal Concurrency Bible: Lockless Architecture, ARM64 Memory Ordering & Deadlock Prevention

> **Document Scope & 1-to-1 Engine Mirror**
> - **Heterogeneous All-Core Runtime & Barriers:** `OrraMetal/Engine/Core/AllCoreRuntime.hpp` (`namespace engine::core`)
> - **Work-Stealing Task DAG & Immortal Slabs:** `OrraMetal/Engine/Core/Jobs.hpp` (`namespace engine::jobs`)
> - **Core Engine Concurrency Infrastructure:** `OrraMetal/Engine/Core/SystemScheduler.hpp`, `OrraMetal/Engine/Core/EventBus.hpp`, `OrraMetal/Engine/Core/StaticTileBlob.hpp`
> - **Physics & Spatial Concurrency Case Studies:** `OrraMetal/Engine/Physics/Rigid/ParallelSolver.hpp`, `OrraMetal/Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp`, `OrraMetal/Engine/Physics/Collision/QBVH4.hpp`, `OrraMetal/Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp`
> - **Subsystem `active`-Safe Slicing Case Studies:** `OrraMetal/Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp`, `OrraMetal/Engine/Navigation/Frontier/VolumetricNavOctree.hpp`, `OrraMetal/Engine/Animation/Frontier/CrowdAnimBatcher.hpp`, `OrraMetal/Engine/Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp`, `OrraMetal/Engine/Render/Neural/NeuralTextureCompression.hpp`
> - **Real-Time Audio & Async Persistence Lock-Free Protocols:** `OrraMetal/Engine/Audio/SpatialAudioEngine.hpp`, `OrraMetal/Engine/Audio/AudioStreamDecoder.hpp`, `OrraMetal/Engine/Audio/Frontier/HardwareRtAcoustics.hpp`, `OrraMetal/Engine/Audio/Frontier/PartitionedConvolutionAndVocalSynth.hpp`, `OrraMetal/Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp`
> - **Mirrored Core Config Schemas:** `OrraMetal/Engine/Config/Core/{all_core_runtime,jobs,system_scheduler,event_bus,static_tile_blob}_config.json`
> - **Adversarial Audit Suites:** `OrraMetal/tests/ConcurrencyLocklessAuditTest.cpp`, `OrraMetal/tests/PhysicsConcurrencyDeadlockAuditTest.cpp`, `OrraMetal/tests/SubsystemsConcurrencyAuditTest.cpp`

---

## 1. Executive Overview & Apple Silicon ARM64 First Principles

Modern game engines routinely suffer from a toxic combination of oversubscribed thread pools, lock-convoy barriers, subtle weak-memory races that pass on x86-64 TSO and corrupt state on ARM64, and fatal nested-parallelism deadlocks whenever two subsystems contend for the same worker pool. OrraMetal replaces legacy mutex-driven thread pools with a **single unified, lock-free, heterogeneous Apple Silicon concurrency fabric** engineered from the hardware up so that deadlocks, capacity starvation, lost wakeups, stack use-after-free, and 128-byte false sharing are **structurally impossible**.

### 1.1 Apple Silicon M5 Max Hardware Topology (`CpuTopology::detect()`)

`AllCoreRuntime.hpp` probes live hardware geometry once at startup via macOS `sysctlbyname` (`hw.ncpu`, `hw.cachelinesize`, `hw.perflevel0.physicalcpu`, `hw.perflevel1.physicalcpu`, `hw.perflevel{0,1}.l1dcachesize`, `hw.perflevel{0,1}.l2cachesize`) with zero steady-state overhead:

```text
Apple Silicon M5 Max Reference Topology (18 Physical Cores, 128-Byte Coherency Granule)
==================================================================================================
+----------------------------------------------------+-------------------------------------------+
| Cluster 0: 6 Super Cores (perflevel0)              | Cluster 1 & 2: 12 Perf Cores (perflevel1) |
|   Worker IDs: 0 (Caller, auto-promoted) & 1 .. 5   |   Worker IDs: 6 .. 17                     |
|   L1D Cache : 128 KiB / core                       |   L1D Cache : 64 KiB / core               |
|   Shared L2 : 16 MiB unified across all 6 cores    |   Shared L2 : 2 x 8 MiB cluster slices    |
|   macOS QoS : QOS_CLASS_USER_INTERACTIVE           |   macOS QoS : QOS_CLASS_USER_INITIATED    |
+----------------------------------------------------+-------------------------------------------+
  Cache Line Size      : 128 bytes (`kAllCoreCacheLine = 128`, `jobs::cacheLine = 128`)
  Hardware Timer       : ARM64 `cntvct_el0` / `cntfrq_el0` (24 MHz -> ~41.67 ns / tick, 0 syscalls)
  Kernel Park Primitive: Darwin Futex `os_sync_wait_on_address` / `os_sync_wake_by_address_{any,all}`
  Pause Hint           : ARM64 `yield` (`asm volatile("yield" ::: "memory")`)
==================================================================================================
```

Four architectural consequences follow directly from this silicon:

1. **128-Byte Cache-Line Isolation Is Mandatory:** x86-64 engineers routinely pad atomics to 64 bytes (`alignas(64)`). On Apple Silicon, the L1/L2 coherency line is **128 bytes** — two adjacent 64-byte-aligned atomics still collide on the same MESI coherency granule and ping-pong across clusters at ~40–80 ns per RMW. Every hot atomic in OrraMetal (`idleWorkerMask`, `WorkerSlot`, `DispatchRun::joinState`, `FutexBarrier::{arrived,epoch,waiters}`, `WaveSlot::waveState`, `FixedObjectSlab::freeHead`, `DynamicSpscCommandRing::{writeIdx,readIdx}`, `AcousticDoubleBuffer::state_`, `QBVH4::ReaderCounter`) is strictly **`alignas(128)`**.
2. **Cluster-Stratified QoS Prevents XNU 3x Oversubscription & Caller Starvation:**
   - If all 18 threads request `QOS_CLASS_USER_INTERACTIVE`, XNU attempts to pack all 18 threads onto the 6 Super cores (3x oversubscription, thrashing L1/L2!).
   - Conversely, if workers 1..5 run at `USER_INTERACTIVE` while a CLI main thread remains at `QOS_CLASS_DEFAULT`, the main thread (`workerId == 0`) gets preempted at barriers by its own workers!
   - `AllCoreTeam` solves both: workers `1..superThreadCount-1` set `QOS_CLASS_USER_INTERACTIVE`, workers `superThreadCount..totalThreads-1` set `QOS_CLASS_USER_INITIATED`, and `promoteCallerQoS()` promotes the calling thread (`workerId == 0`) once via `thread_local bool callerQosPromoted` to `QOS_CLASS_USER_INTERACTIVE`. Dedicated I/O threads (`Scheduler::ioThread`) run at `QOS_CLASS_UTILITY`.
3. **Calibrated Hybrid Spin + Darwin Futex Eliminates Spin Convoys:** Pure spinlocks waste battery and trigger catastrophic 4 ms macOS preemption convoys whenever XNU preempts one sibling thread at a barrier. Pure mutexes add ~3–8 µs kernel contention on every sub-millisecond physics wave. OrraMetal spins on `cntvct_el0` for calibrated windows (`worker_spin_us = 200`, `join_spin_us = 40`, `barrier_spin_us = 20`, `wait_spin_us = 50`) for **0 syscalls when hot (~0.3–1.0 µs rendezvous)**, then instantly parks into `os_sync_wait_on_address` (macOS 14.4+) to yield the core to the preempted sibling and drop idle CPU usage to **0%**.
4. **ARM64 Weak Memory Model Requires Explicit `acquire`/`release` and `seq_cst` Dekker Handshakes:** Unlike x86-64 TSO, ARM64 permits Load-Load, Load-Store, Store-Store, **and** Store-Load (Store-Buffering / SB) reordering. Every producer-consumer boundary in OrraMetal pairs `std::memory_order_release` (`stlr`) with `std::memory_order_acquire` (`ldar`), and every two-variable parking handshake (`sleeping`/`gen`, `waiters`/`epoch`, `readers[idx]`/`activeBuffer`) uses `std::memory_order_seq_cst` (`dmb ish`) to prove Store-Buffering lost wakeups and UAF windows are mathematically impossible.

---

## 2. Concurrency Primitive Selection Guide

Choosing the wrong synchronization tool is the #1 source of subtle regressions. Use the decision tree below to select the exact OrraMetal primitive for every workload:

```mermaid
flowchart TD
    Start["Need Parallelism or Cross-Thread Communication"] --> Kind{"Workload Category?"}

    Kind -- "Synchronous CPU Parallel Loop / Kernel" --> MultiWave{"Multiple Dependent Phases or Barriers?"}
    Kind -- "Asynchronous Task DAG / Deferred Continuation / File I/O" --> AsyncType{"CPU DAG or Blocking I/O?"}
    Kind -- "Hard Real-Time Audio / Lock-Free Spatial Read / Cross-Thread Messaging" --> RtType{"Communication Pattern?"}

    MultiWave -- "Yes: N Barrier-Separated Waves (e.g. Graph Coloring)" --> WaveStyle{"Fixed Task Count per Wave or Custom Per-Phase Logic?"}
    WaveStyle -- "Fixed Tasks per Wave" --> DispatchWaves["AllCoreTeam::dispatchWaves() (Ping-Pong Cursors + runWithBarrier)"]
    WaveStyle -- "Custom Multi-Phase Logic (Physics / Cloth)" --> RunWithBarrier["AllCoreTeam::runWithBarrier() (Auto-Sized FutexBarrier + Auto-Abort on Exception!)"]

    MultiWave -- "No: Single-Phase Fan-Out" --> Determinism{"Need Bitwise 1T==18T Determinism or Recursive Nesting?"}
    Determinism -- "Disjoint Logical Tasks (Bit-Identical 1T==18T)" --> ParDet["AllCoreTeam::parallelForDeterministic() (Dynamic 1-Task Stealing)"]
    Determinism -- "Uniform/Irregular Range Loop (Super Cores Auto-Absorb More)" --> ParDyn["AllCoreTeam::parallelForDynamic() / parallelForRangesDynamic() (Guided Chunk Stealing)"]
    Determinism -- "Recursive Nested Fan-Out or StopToken Cancellation" --> NestCheck{"Called Inside Outer jobs::parallelFor?"}
    NestCheck -- "Yes (Thread-Safe Inner Lambda, Depth <= 8)" --> ParNested["jobs::parallelForNested() (Harvests Early-Released Workers!)"]
    NestCheck -- "No (Top-Level or Inside SystemScheduler/AllCoreTeam)" --> ParJobs["jobs::parallelFor() (Super-Cluster L2 Affinity for Small Waves)"]
    Determinism -- "Custom Worker-Indexed Loop (Must Respect actualActive!)" --> TeamRun["AllCoreTeam::run(req, fn(workerId, active)) (NEVER Slice by req!)"]

    AsyncType -- "CPU Task Graph" --> JobsDag["jobs::Scheduler::submit() / after() / whenAll() / wait() (Chase-Lev + Nested Work-Helping)"]
    AsyncType -- "Disk / Asset / Save I/O" --> JobsIO["jobs::Scheduler::submitIO() (QOS_CLASS_UTILITY Lane)"]

    RtType -- "1 Producer -> 1 RT Consumer Queue" --> Spsc["DynamicSpscCommandRing / DynamicWaitFreeBlockRing (Acquire/Release, 0 RT Allocs)"]
    RtType -- "Game + I/O + RT 3-Thread Audio Stream" --> TaggedSpsc["AudioStreamPool::TaggedBlockRing + voiceCtrl Generation Tagging"]
    RtType -- "Latest-Snapshot Publisher -> Wait-Free RT Reader" --> TripleBuf["AcousticDoubleBuffer (3-Slot Wait-Free Triple Buffer, 1-Load Fast Path)"]
    RtType -- "Multi-Producer -> Single-Consumer Completion" --> Mpsc["SpatialRingStreamer Lock-Free MPSC Treiber Stack / EventBus 256-Lane Pool"]
    RtType -- "Concurrent Spatial Tree Queries During Rebuild" --> Seqlock["QBVH4::ReaderGuard (Dekker seq_cst) + Boehm C++20 Bounds Seqlock"]
```

### Primitive Comparison Matrix

| Primitive | Header | Hot-Path Heap Allocs | Nested / Concurrent Safety | Determinism (`1T == 18T`) | Exception Safety |
| :--- | :--- | :---: | :--- | :--- | :--- |
| **`AllCoreTeam::run`** | `AllCoreRuntime.hpp` | **0** | Lock-free sub-team leasing; falls back to `active == 1` | Caller responsibility (must slice by `active`, not `requested`) | Rethrows first exception; immediate self-release of all workers |
| **`AllCoreTeam::runWithBarrier`** | `AllCoreRuntime.hpp` | **0** | Leases first, sizes `FutexBarrier(active)` second — **deadlock-free** | Exact when each phase writes disjoint indices | Auto-calls `barrier.abort()` on any worker/caller throw |
| **`AllCoreTeam::dispatchWaves`** | `AllCoreRuntime.hpp` | **0** | Built on `runWithBarrier` + ping-pong 128 B cursors | Bit-identical if tasks within a wave are disjoint | Aborts barrier immediately on throw |
| **`AllCoreTeam::parallelForRangesDynamic`** | `AllCoreRuntime.hpp` | **0** | Guided chunk stealing (`rem / (active * divisor)`) | Associative / disjoint output per index | Sets `failed` flag, unwinds cleanly |
| **`AllCoreTeam::parallelForDeterministic`** | `AllCoreRuntime.hpp` | **0** | Atomic 1-task stealing over `[0..numTasks)` | **100% bitwise identical** across 1T..18T | Sets `failed` flag, unwinds cleanly |
| **`jobs::parallelFor`** | `Jobs.hpp` | **0** | Inline if `depth > 0`; harvests `AllCoreTeam` when `depth == 0` | Disjoint slot writes; Super-cluster L2 affinity for small waves | Rethrows defect; supports `StopToken` |
| **`jobs::parallelForNested`** | `Jobs.hpp` | **0** | True recursive fan-out up to `kMaxNestedParallelForDepth = 8` | Disjoint slot writes; harvests early-released sibling workers | Rethrows defect; supports `StopToken` |
| **`jobs::Scheduler::submit/after/whenAll`** | `Jobs.hpp` | **0** *(immortal slabs)* | True nested work-helping inside `wait()` | Continuation-ordered DAG (`after`, `whenAll`) | Captures `exception_ptr` in `Counter`, rethrows on `wait()` |
| **`DynamicSpscCommandRing`** | `SpatialAudioEngine.hpp` | **0** | Strictly 1 producer + 1 consumer | FIFO order | `noexcept` (`trivially_copyable` items) |
| **`AcousticDoubleBuffer`** | `HardwareRtAcoustics.hpp` | **0** | 1 producer + 1 wait-free RT reader | Monotonic `generation` snapshots, 0 torn reads | `noexcept` |

---

## 3. `AllCoreRuntime`: Lock-Free Sub-Team Leasing, Immediate Per-Worker Self-Release & Abort-Safe Barriers

`OrraMetal/Engine/Core/AllCoreRuntime.hpp` is the bedrock of OrraMetal's CPU parallelism. Unlike traditional thread pools that serialize concurrent callers behind a global queue mutex or block nested callers waiting for busy workers, `AllCoreTeam` manages up to 64 physical threads through a **single 64-bit lock-free idle bitmask** (`idleWorkerMask`).

### 3.1 Exact Bit-Layout & 128-Byte Cache-Line Maps

#### A. 64-Bit `idleWorkerMask` (Super-Preferred Lock-Free Leasing)

```text
alignas(128) std::atomic<uint64_t> idleWorkerMask   (Single 128-byte cache line)
Bit:  63 ................ 18 | 17 ............. 6 | 5 .... 1 |   0
     +-----------------------+--------------------+----------+--------+
     | Unused (0 on 18-core) | 12 Performance     | 5 Super  | Caller |
     | (up to 64 cores max)  | Workers (6..17)    | (1..5)   | (0!)   |
     |                       | USER_INITIATED     | USER_INT | Never  |
     +-----------------------+--------------------+----------+--------+
Initial value on 18-core M5 Max: 0x0000_0000_0003_FFFE (bits 1..17 set; bit 0 ALWAYS 0)

Leasing extraction (`leaseWorkers(wantBg)`):
  lowBit = rem & (0ull - rem)  --> Extracts LOWEST set bits first!
  Result: Bits 1..5 (Super cluster, 16 MiB shared L2) are ALWAYS leased before
          bits 6..17 (Performance clusters)!
  CAS: idleWorkerMask.compare_exchange_weak(avail, avail & ~grant, acq_rel, acquire)
  If avail == 0ull: returns 0ull immediately (0 blocking!) -> caller runs active == 1 inline.
```

#### B. 32-Bit `DispatchRun::joinState` (Single-Atomic Join + Stack-Lifetime Handshake)

```text
alignas(128) std::atomic<uint32_t> joinState   (Inside stack-allocated DispatchRun)
Bit:       31              30       29 ............................... 0
     +--------------+--------------+------------------------------------+
     | kJoinSleep   | kJoinWaking  | remaining background worker count  |
     | 0x80000000u  | 0x40000000u  | kJoinCountMask = 0x3FFFFFFFu       |
     +--------------+--------------+------------------------------------+
  - Initialized by caller before launching: joinState = leasedCount (Sleeping=0, Waking=0)
  - Caller parks after joinSpinTicks (40 us): CAS-sets bit 31 (kJoinSleepingBit), calls futexWait32
  - Last background worker (rem == 1 && Sleeping == 1):
      1. Atomically CAS-decrements count -> 0 AND sets bit 30 (kJoinWakingBit)
      2. Calls detail::futexWakeAll32(r->joinState)
      3. Clears bit 30 via fetch_and(~kJoinWakingBit, memory_order_release)
  - Caller spins on (st & kJoinWakingBit) != 0 before returning & popping stack DispatchRun!
```

#### C. `FutexBarrier` 512-Byte Cache-Line Map & 32-Bit `epoch` Layout

```text
struct alignas(128) FutexBarrier   (sizeof == 512 bytes = 4 isolated Apple Silicon cache lines)
  Line 0 [  0..127]: uint32_t total; uint64_t spinTicks;         (Read-only during run!)
  Line 1 [128..255]: std::atomic<uint32_t> arrived {0};          (Contended arrival fetch_add)
  Line 2 [256..383]: std::atomic<uint32_t> epoch   {0};          (CAS release + futex target)
  Line 3 [384..511]: std::atomic<uint32_t> waiters {0};          (Dekker parking counter)

32-bit `FutexBarrier::epoch` Bit Layout:
Bit:       31       30 ............................................... 0
     +-----------+------------------------------------------------------+
     | kAbortBit | Monotonic barrier epoch (wraps modulo 2^31)          |
     | 0x80000000| kEpochMask = 0x7FFFFFFFu                             |
     +-----------+------------------------------------------------------+
  - Normal last arriver: CAS(expected = oldEpoch, target = (oldEpoch+1) & kEpochMask, seq_cst, acquire)
    NOTE: If a sibling concurrently called abort() (setting bit 31), CAS FAILS instead of
          clobbering kAbortBit, returning false immediately so every worker unwinds!
  - Exception abort(): epoch.fetch_or(kAbortBit, seq_cst) -> if waiters.load(seq_cst) != 0 -> futexWakeAll32
```

#### D. `WorkerSlot` (128 B) & `DispatchRun` (384 B) Cache-Line Isolation

```text
struct alignas(128) WorkerSlot (128 B per physical background worker, 0 inter-worker false sharing):
  [0..3]   std::atomic<uint32_t> gen{0};        // Futex wait target & release-acquire dispatch trigger
  [4..7]   std::atomic<uint32_t> sleeping{0};   // Dekker flag: 1 = parked or parking in futexWait32
  [8..11]  uint32_t localWorkerId{0};           // Dense 1..active-1 ID for this dispatch
  [16..23] DispatchRun* run{nullptr};           // Captured & cleared BEFORE worker self-releases!
  [24..127] padding to 128 B boundary

struct alignas(128) DispatchRun (384 B stack frame on caller, 3 isolated 128 B cache lines):
  Line 0 [  0..127]: fn, ctx, barrier, activeWorkers            (Read-only metadata written before launch)
  Line 1 [128..255]: std::atomic<uint32_t> joinState{0};        (Hot worker completion CAS & caller futex)
  Line 2 [256..383]: std::atomic<bool> failed{false}; error;    (Cold exception capture slot)
```

### 3.2 Worker Slot Lock-Free Lifecycle (`stateDiagram-v2`)

Every physical background worker `workerId in [1..totalThreads-1]` cycles continuously through a strictly lock-free state machine with **immediate per-worker self-release**:

```mermaid
stateDiagram-v2
    [*] --> IdleInMask : "AllCoreTeam ctor sets bit (1 << workerId)"

    IdleInMask --> Leased : "Caller CAS clears bit in idleWorkerMask (acq_rel)"
    Leased --> Executing : "Caller writes slot.run & slot.localWorkerId, stores slot.gen+1 (release) + Dekker wake"

    Executing --> SelfReleasedToMask : "Normal return: slot.run already nullptr -> idleWorkerMask.fetch_or(bit, release)"
    Executing --> ExceptionAbort : "Worker throws: barrier->abort() + first error captured via failed.exchange(true, acq_rel)"
    ExceptionAbort --> SelfReleasedToMask : "Immediate self-release even on exception: idleWorkerMask.fetch_or(bit, release)"

    SelfReleasedToMask --> SignallingParentJoin : "completeWorkerRun(r): CAS joinState count-1 (acq_rel) [+ kJoinWakingBit + futexWakeAll32]"
    SignallingParentJoin --> NextRunOrSpinOrFutexPark : "Loop checks slot.gen.load(acquire) != seenGen"

    NextRunOrSpinOrFutexPark --> Executing : "Hot re-lease already arrived! (gen != seenGen, 0 syscalls)"
    NextRunOrSpinOrFutexPark --> Spinning : "gen == seenGen: spin cntvct_el0 up to worker_spin_us (200 us)"
    Spinning --> Executing : "New dispatch arrives during spin (< 1 us wake, 0 syscalls)"
    Spinning --> FutexParked : "Spin expired: sleeping=1, seq_cst fence, re-check gen, futexWait32(slot.gen, seenGen)"
    FutexParked --> Executing : "Caller Dekker wake or spurious wake observes gen != seenGen (sleeping=0)"

    Spinning --> Shutdown : "shutdownFlag.load() == true"
    FutexParked --> Shutdown : "dtor sets shutdownFlag=true, gen++, seq_cst, futexWakeAll32"
    NextRunOrSpinOrFutexPark --> Shutdown : "shutdownFlag.load(acquire) == true"
    Shutdown --> [*] : "workerLoop returns; thread joined in ~AllCoreTeam()"
```

### 3.3 Formal Proofs of the Four Core `AllCoreTeam` Invariants

#### Proof 1: Immediate Per-Worker Self-Release Eliminates Straggler & Exception Starvation

In older thread-pool designs, the parent caller held `leasedMask` and released all worker bits together inside `~JoinGuard()` **only after the slowest straggler finished**. If Worker 1 finished in 20 µs while Worker 17 took 4 ms (or threw an exception), 16 idle cores sat locked out of `idleWorkerMask` for 4 ms — starving concurrent simulations or nested tasks!

In OrraMetal's hardened `workerLoop(uint32_t workerId)` (`AllCoreRuntime.hpp` lines 599–625):

```cpp
// 1. Capture run metadata & clear slot.run STRICTLY BEFORE self-releasing!
DispatchRun* const r = slot.run;
const uint32_t localId = slot.localWorkerId;
slot.run = nullptr;

// 2. Execute user task (normal or throwing)
try {
    r->fn(r->ctx, localId, r->activeWorkers);
} catch (...) {
    if (r->barrier)
        r->barrier->abort();
    if (!r->failed.exchange(true, std::memory_order_acq_rel))
        r->error = std::current_exception();
}

// 3. Immediate per-worker self-release BEFORE signalling parent join!
idleWorkerMask.fetch_or(uint64_t(1u) << workerId, std::memory_order_release);
completeWorkerRun(r);
```

Why is every single line of this ordering mathematically airtight?
1. **Slot-Reuse Data-Race Freedom:** `slot.run` and `slot.localWorkerId` are read into registers and `slot.run` is cleared **sequenced-before** `idleWorkerMask.fetch_or(bit, memory_order_release)`. Any concurrent or nested caller that acquires `bit` via `idleWorkerMask.compare_exchange_weak(..., memory_order_acq_rel, memory_order_acquire)` establishes a **synchronizes-with** edge from the releasing worker's reads to the new caller's writes to `slot.run` and `slot.localWorkerId`. Zero data race!
2. **Back-to-Back Wave 100% Core Visibility:** `idleWorkerMask.fetch_or(bit, release)` is **sequenced-before** `completeWorkerRun(r)` (`joinState.compare_exchange_weak(..., acq_rel)`), which **synchronizes-with** the parent's `waitForRun(r)` (`joinState.load(acquire)` observing `count == 0`). By C++20 happens-before transitivity, when `AllCoreTeam::run()` returns to the parent, **100% of released worker bits are guaranteed visible** in `idleWorkerMask` for the very next wave!
3. **Zero Double-Release Hazard (`JoinGuard::unlaunchedMask`):** In `executeLeased()` (lines 637–670), `guard.unlaunchedMask` starts equal to `leasedMask`. For each worker `physId`, the caller clears `bit` from `guard.unlaunchedMask` **strictly before** storing `slot.gen + 1` (`memory_order_release`). Once `slot.gen` is incremented, ownership of returning `bit` to `idleWorkerMask` transfers irrevocably to `workerLoop`. `~JoinGuard()` **never** releases launched bits — it only releases `unlaunchedMask` if an unexpected unwind occurs prior to launching a worker.

#### Proof 2: `kJoinWakingBit` Eliminates Stack Use-After-Free on `DispatchRun`

Because `DispatchRun` is allocated on the **caller's stack** (zero heap allocations!), a subtle UAF race would occur if the last worker decremented `joinState` to `0` and the caller woke up via spin/spurious-wake and returned — popping `DispatchRun` off the stack **before** the last worker finished calling `futexWakeAll32(r->joinState)`!

`completeWorkerRun` and `waitForRun` close this window completely with a single bit (`kJoinWakingBit = 0x40000000u`):
- When `rem == 1 && (cur & kJoinSleepingBit) != 0`, the worker atomically transitions `count: 1 -> 0` **and** sets `kJoinWakingBit` in the **same CAS**.
- The caller's `waitForRun()` refuses to return while `(st & kJoinWakingBit) != 0`, spinning gently on `cpuPause()` until the worker finishes `futexWakeAll32(r->joinState)` and clears `kJoinWakingBit` with `fetch_and(~kJoinWakingBit, memory_order_release)`.
- Because the last worker never touches `r` again after `fetch_and`, stack destruction of `DispatchRun` is guaranteed **strictly after** the worker's final access to `r->joinState`.

#### Proof 3: Batched ARM64 Dekker `seq_cst` Worker Wakeup (Zero Lost Wakeups)

On ARM64, a store followed by a load to a different address (`str` then `ldr`) can be reordered by the CPU store buffer. Consider worker sleep vs caller launch:
- **Worker (`workerLoop` lines 583–585):**
  1. `slot.sleeping.store(1u, relaxed)`
  2. `std::atomic_thread_fence(std::memory_order_seq_cst)` (`dmb ish`)
  3. `gen = slot.gen.load(acquire)` -> park in `futexWait32(slot.gen, seenGen)` ONLY if `gen == seenGen`.
- **Caller (`executeLeased` lines 668–677):**
  1. For every leased slot: `slot.gen.store(gen + 1, release)`
  2. **One batched** `std::atomic_thread_fence(std::memory_order_seq_cst)` (`dmb ish`) across all leased slots (amortizing the barrier cost to 1 `dmb ish` per dispatch instead of 17!)
  3. For every leased slot: if `slot.sleeping.load(relaxed) != 0` -> `futexWakeOne32(slot.gen)`.

By C++20 `seq_cst` total order $S$: either the worker's `seq_cst` fence precedes the caller's `seq_cst` fence (so the caller is guaranteed to observe `slot.sleeping == 1` and issue `futexWakeOne32`), OR the caller's `seq_cst` fence precedes the worker's `seq_cst` fence (so the worker is guaranteed to observe `slot.gen == seenGen + 1` and skip `futexWait32`). Lost wakeups are mathematically impossible. *(Note: if an ultra-fast worker finishes, self-releases, and gets re-leased by another thread before the original caller reaches step 3, calling `futexWakeOne32(slot.gen)` produces at most a harmless spurious wake because `workerLoop` loops on `gen == seenGen`.)*

#### Proof 4: Impossible-to-Misuse `runWithBarrier` & `kAbortBit`-Preserving CAS

`AllCoreTeam::runWithBarrier(requestedThreads, fn, spinUsOverride)` (`AllCoreRuntime.hpp` lines 794–830) makes both pre-sized barrier deadlocks and exception hangs structurally unexpressible:
1. Calls `leaseWorkers(num - 1u)` **first**.
2. Computes exact `active = 1u + popcount(leasedMask)` **after** leasing.
3. Constructs `FutexBarrier barrier(active, effSpinUs)` on the stack sized to exact `active` **before** launching any worker.
4. Stores `dispatch.barrier = &barrier` so both `workerLoop`'s `catch (...)` and `executeLeased`'s caller `catch (...)` (and `~JoinGuard()`) automatically invoke `barrier.abort()`.
5. Inside `FutexBarrier::wait()`, the last arriver updates `epoch` via `compare_exchange_strong(expected = oldEpoch, target, seq_cst, acquire)` — **never** a blind `epoch.store(target)` — so a concurrent `abort()` setting `kAbortBit` (`0x80000000u`) causes the CAS to fail immediately instead of overwriting `kAbortBit` and trapping siblings on the next wave!

---

## 4. `Jobs::Scheduler`: Chase-Lev Deques, Vyukov Injector, Immortal Slabs & Nested Work-Helping

`OrraMetal/Engine/Core/Jobs.hpp` provides asynchronous task DAGs (`submit`, `after`, `whenAll`, `wait`, `submitIO`) and zero-allocation parallel-for waves (`jobs::parallelFor`, `jobs::parallelForNested`) with zero hot-path `malloc`/`std::shared_ptr` traffic.

### 4.1 Exact Bit-Layout & Memory Maps

#### A. Lock-Free ABA-Safe `FixedObjectSlab<T, kCapacity>::freeHead`

```text
alignas(128) std::atomic<uint64_t> freeHead   (Inside FixedObjectSlab<T, kCapacity>)
Bit:  63 ................................................. 16 | 15 ................... 0
     +--------------------------------------------------------+-------------------------+
     | 48-Bit Monotonic ABA Tag (increments by kTagStep=1<<16)| 16-Bit Free Slot Index  |
     | (wraps after 281 trillion push/pop operations!)        | kIndexMask  = 0xFFFF    |
     |                                                        | kEmptyIndex = 0xFFFF    |
     +--------------------------------------------------------+-------------------------+

Memory Optimization — Parallel nextFree[] Array:
  Instead of embedding `uint32_t nextFree` inside each `alignas(128) Counter` slot (which would
  bloat each slot by 128 B alignment padding!), `FixedObjectSlab` keeps a separate
  `std::array<std::atomic<uint32_t>, kCapacity> nextFree{}` alongside `SlotStorage slots[]`.
  Exception Safety: If placement `::new (slots[idx].bytes) T(...)` throws during `acquire()`,
  `catch (...)` calls `pushFreeSlot(idx)` before rethrowing -> zero leaked slab slots!
  Overflow Fallback: When `idx == kEmptyIndex` (slab transiently full), `acquire()` falls back
  cleanly to heap `new T(...)` tagged with `slabIdx = UINT32_MAX` and freed via `delete` in `release()`.
```

Immortal BSS-backed slab capacities (`detail::globalSlabs()`):
- `counters`: **`2,048`** pre-allocated `alignas(128) Counter` slots (immune to static teardown ordering if any `JobHandle` outlives a `Scheduler`!)
- `tasks`: **`4,096`** `TaskNode` slots (`SmallTask` = exact **64 bytes**: `56 B` inline SBO + `8 B const Ops*` vtable, verified by `static_assert(sizeof(SmallTask) == 64)`!)
- `continuations`: **`2,048`** `ContinuationNode` slots (intrusively linked onto `Counter::contHead` via lock-free Treiber CAS; closed sentinel `Counter::kClosed = 1u`).

#### B. 64-Bit `WaveSlot::waveState` Bitfield (`Jobs.hpp` Lines 608–638)

```text
alignas(128) std::atomic<uint64_t> waveState   (Inside 5 x 128 B = 640 B WaveSlot)
Bit:  63 ......................... 25 | 24 ...... 13 |   12   | 11 ............ 0
     +--------------------------------+--------------+--------+-------------------+
     | 39-Bit Monotonic Generation    | 12-Bit       | kOpen  | 12-Bit activeRefs |
     | kGenShift = 25                 | bgLimit      | Bit    | kRefMask = 0xFFF  |
     | (549 billion waves w/o wrap!)  | (<= 4,095)   | (1<<12)| (bg workers in)   |
     +--------------------------------+--------------+--------+-------------------+
Cache-Line Isolation Inside WaveSlot:
  Line 0: Read-only metadata (trampoline, fnPtr, count, grain, staticEnd, workerTarget, token, hasStop)
  Line 1: waveState (atomic uint64_t)
  Line 2: nextSlot  (atomic size_t)
  Line 3: tailCursor (atomic size_t)
  Line 4: failed (atomic bool) + std::exception_ptr defect
```

### 4.2 ARM64 C++20 P0982R1 `ChaseLevDeque` Memory-Ordering Audit

A famous subtle bug in pre-C++20 Chase-Lev work-stealing deque implementations (documented in Le et al. PPoPP 2013 and corrected under C++20 P0982R1) used `atomic_thread_fence(release)` + `bottom.store(b + 1, relaxed)`, which was technically undefined under the C++ memory model when paired with a thief's `bottom.load(acquire)`, and used `bottom.store(b, relaxed)` in `pop()`. `Jobs.hpp` lines 480–521 implements the **exact ARM64 C++20 P0982R1-compliant protocol**:

| Operation | Thread | Exact Atomic Ordering Sequence (`Jobs.hpp`) | Why Required on ARM64 |
| :--- | :--- | :--- | :--- |
| **`push(node)`** | Owner only | 1. `b = bottom.load(relaxed)`<br>2. `t = top.load(acquire)`<br>3. `buffer[b & mask].store(node, relaxed)`<br>4. **`bottom.store(b + 1, release)`** (`stlr`) | Direct `release` store synchronizes-with thief's `bottom.load(acquire)` (`ldar`), publishing both `buffer[]` and `TaskNode` construction writes with zero extra fence! |
| **`pop()`** | Owner only | 1. `b = bottom.load(relaxed) - 1`<br>2. **`bottom.store(b, release)`**<br>3. **`atomic_thread_fence(seq_cst)`** (`dmb ish`)<br>4. `t = top.load(relaxed)`<br>5. If `t == b`: **`top.CAS(t, t+1, seq_cst, relaxed)`**; `bottom.store(b+1, relaxed)` | Prevents Store-Buffering between owner's `bottom = b` and `load(top)` vs thief's `top.CAS` and `load(bottom)` on the last single element (`t == b`). |
| **`steal()`** | Any thief | 1. `t = top.load(acquire)`<br>2. **`atomic_thread_fence(seq_cst)`** (`dmb ish`)<br>3. **`b = bottom.load(acquire)`**<br>4. If `t < b`: read `buffer[t & mask](relaxed)` -> **`top.CAS(t, t+1, seq_cst, relaxed)`** | `seq_cst` fence enforces `load(top)` strictly before `load(bottom)`; `bottom.load(acquire)` pairs with owner's `bottom.store(..., release)` so `buffer[t & mask]` and `*node` are fully visible before CAS claims ownership. |

### 4.3 Vyukov Bounded MPMC `InjectorQueue` & Nested Work-Helping `wait()`

External threads submit DAG tasks (`submit`, `after`, `whenAll`) into the lock-free Vyukov bounded MPMC ring (`InjectorQueue`, default `injector_queue_capacity = 4096`):
- Each `Cell` stores `std::atomic<size_t> seq` initialized to its index `i`.
- **`tryPush`:** claims `pos` via `enqueuePos.compare_exchange_weak(pos, pos+1, relaxed)` when `cell.seq.load(acquire) == pos`, writes `cell.data = node`, and publishes `cell.seq.store(pos + 1, release)`.
- **`tryPop`:** claims `pos` via `dequeuePos.compare_exchange_weak(pos, pos+1, relaxed)` when `cell.seq.load(acquire) == pos + 1`, reads `cell.data`, and recycles `cell.seq.store(pos + mask + 1, release)`.
- If the bounded ring is instantaneously full under extreme burst load, `enqueueTask` spills seamlessly to a cold `overflowMutex`-protected `std::deque<TaskNode*>` so submissions **never drop tasks**.

When a worker thread calls **`Scheduler::wait(const JobHandle& h)`** (nested DAG join!):
1. It **never** blindly parks while holding a worker slot (which would cause classic thread-pool starvation deadlock!). Instead, it actively executes tasks (`runOneTaskWorker`: own Chase-Lev deque -> injector -> overflow -> random victim steal) while `!c->done()`.
2. If no tasks are immediately available, it spins up to `wait_spin_us` (`50 us`) watching `pendingTasks.load(acquire)` and `c->done()`.
3. Before parking on `c->remaining`, it executes the Dekker handshake (`c->waiters.fetch_add(1, relaxed)` + `atomic_thread_fence(seq_cst)` + `c->remaining.load(acquire)`).
4. **Crucial Own-Worker Timeout Guard:** External threads call `futexWait32(c->remaining, rem)`, whereas an **own Scheduler worker** (`isOwnWorker == true`) calls `os_sync_wait_on_address_with_timeout(..., worker_wait_timeout_us * 1000)` (`100 us`) so it periodically re-checks stolen/injected work spawned by sibling dependencies while waiting!

### 4.4 `jobs::parallelFor` vs `jobs::parallelForNested` (Early-Released Worker Harvesting)

`Jobs.hpp` delegates free functions `jobs::parallelFor` and `jobs::parallelForNested` directly onto the engine-wide `core::allCoreTeam()` (`parallelForAllCore<HasStop, AllowNested>`, lines 656–787), eliminating a redundant competing thread pool:

- **Shared-L2 Super-Cluster Locality:** When `tier == ExecutionTier::Auto` and `totalSlices <= superMax * 6` (36 slices on a 6-Super-core M5 Max), `capThreads` stays within the 6 Super cores sharing one 16 MiB L2 cache — avoiding cross-cluster L2 migration on fine waves. Larger waves automatically fan out across all 18 physical cores.
- **Two Explicit Nesting Contracts:**
  - **`jobs::parallelFor` (`AllowNested == false`):** Preserves the legacy inline-on-reentrancy contract (`depth > 0u` runs inline) for outer callers whose inner lambdas assume non-reentrant thread-local buffers — while **still harvesting** `AllCoreTeam` workers whenever invoked from `AllCoreTeam::run`/`runWithBarrier`, `SystemScheduler`, or `Scheduler::submit` (where `jobs::detail::depth == 0u`).
  - **`jobs::parallelForNested` (`AllowNested == true`):** Permits true recursive parallel fan-out up to **`kMaxNestedParallelForDepth = 8u`**. Combined with `AllCoreTeam`'s immediate per-worker self-release, an inner `parallelForNested` inside a slow outer task **immediately harvests physical cores released by fast sibling tasks** — and degrades cleanly to inline execution in ~2 ns when all 18 cores are saturated!

---

## 5. Core Engine Infrastructure Concurrency (`SystemScheduler`, `EventBus`, `StaticTileBlob`)

### 5.1 `SystemScheduler`: O(D) Conflict-Bitmask Waves & Nested All-Core Leasing (`SystemScheduler.hpp`)

`engine::tick::SystemScheduler` executes heterogeneous multi-rate domains (`120 Hz` rigid physics/combat/IK, `60 Hz` fluids/audio, `20 Hz` AI, `10 Hz` weather, `2 Hz` thermal/defrag) deterministically:
- **Conflict-Free Parallel Wave Partitioning:** Each registered domain declares a 64-bit `reads` and `writes` resource bitmask (`DomainDef`). During a simulation tick, ready domains are greedily packed into parallel waves where no two domains in the same wave violate `((a.writes & (b.reads | b.writes)) != 0 || (b.writes & a.reads) != 0)`.
- **Zero-False-Sharing `WorkerSlot` & Serialized Error Handling:** Each domain owns its own `alignas(128)` telemetry/error slot. Parallel CPU domains in a wave are dispatched via **`allCoreTeam().parallelForDeterministic(cpuCount, ..., cpuCount)`** — explicitly requesting only `cpuCount` workers (e.g., 3 workers for a 3-domain parallel wave), leaving the remaining **15 idle cores in `idleWorkerMask`** so heavy domains inside the wave (such as rigid physics or cloth) can immediately lease sub-teams via `AllCoreTeam::runWithBarrier()`!
- **Async I/O Lane & Input Guards:** I/O domains run concurrently on `asyncIOLane` protected by an RAII `IoJoinGuard` (guarantees join even if a CPU domain throws). `advanceBySeconds()` and `advanceBy()` reject `NaN`, `+/-Inf`, negative values, and `SimTimeNs` overflow cleanly.

### 5.2 `EventBus`: 256-Lane Lock-Free Staging & ARM64 TTAS Spill (`EventBus.hpp`)

`engine::events::EventBus` delivers strictly deterministic, causally ordered cross-domain messages from arbitrary concurrent producers without global publishing locks:
- **Lock-Free 256-Slot `LanePool`:** Maintains four 64-bit `alignas(128)` `MaskWord` bitmaps (`4 x 64 = 256` producer lanes). Each publishing thread lazily acquires one lane via `thread_local LaneLease` (atomic bit clear in `MaskWord` with `acq_rel`, released on thread exit) and appends envelopes into its thread-private `512 B` (`alignas(128)`) `RawStagingChunk`s (16 B header + 496 B payload) with **zero contention**.
- **`LargeSpillStorage` with ARM64 TTAS Spinlock:** For oversized envelopes (>496 B) or bursts exceeding `max_concurrent_producers` (default 64, max 256), `EventBus` falls back cleanly to `LargeSpillStorage` guarded by an ARM64 Test-and-Test-and-Set (`spillLock.test_and_set(acquire)` after spinning on `spillLock.test(relaxed)` + `cpuPause()`) — keeping cache lines in Shared state while waiting instead of hammering exclusive ownership.
- **Zero-Allocation Causal Merge Sort:** On `dispatch()`, all non-empty producer lanes are merged via compact 24-byte `SortEntry` keys (`simTimeNs`, `sourceDomain`, `localOrder`, `targetIndex`, `targetGen`) so handler execution order is 100% invariant to thread scheduling.

### 5.3 `SpatialRingStreamer`: Lock-Free MPSC Treiber Stack & Exception-Safe Drain (`StaticTileBlob.hpp`)

`engine::core::SpatialRingStreamer` streams immutable `StaticTileBlob` spatial tiles asynchronously off background I/O threads (`jobs::Scheduler::submitIO`) into the owner thread's `RelocatableHeap` without mutexes on the completion path:
- **Lock-Free MPSC Treiber Completion Stack:** Background loader tasks push completed `PendingNode*` nodes onto `alignas(128) std::atomic<PendingNode*> readyHead` via CAS loop (`node->next = head; readyHead.compare_exchange_weak(head, node, release, relaxed)`).
- **O(1) Batch Detach + FIFO Restoration:** The owner thread detaches the entire batch in a single atomic **`readyHead.exchange(nullptr, std::memory_order_acq_rel)`** and reverses the LIFO linked list locally into strict FIFO commit order before committing up to `max_commits_per_frame` (default `4`).
- **Shutdown & Throwing-Loader Immunity:** A dedicated `std::atomic<bool> shuttingDown` prevents queuing new loads during teardown, and every `fetchBlob` invocation executes inside `try/catch (...)` — returning an explicit error node on exception so `inFlightSet` never leaks a tile key and `drain()` never livelocks waiting for a dead task.

### 5.4 Immutable Process-Wide Pool Startup (`StartupService.hpp`)

Both `engine::core::allCoreTeam(const AllCoreRuntimeConfig* startup = nullptr)` and `engine::jobs::globalScheduler(const JobsConfig* startup = nullptr)` initialize their process-wide thread pools through `engine::core::startupService<Service>(startup)` (`Engine/Core/StartupService.hpp`):

- **Why process-wide pools cannot be swapped at runtime:** Live tasks, `JobHandle` continuations, and stack `DispatchRun` frames hold direct pointers to worker/slab state.
- **Explicit Host Profile + Fail-Loudly Mismatch Guard:** The application host passes its loaded `AllCoreRuntimeConfig*` or `JobsConfig*` once during startup. If any later caller attempts to reconfigure the already-constructed process pool with conflicting settings (`settings != *requested`), `startupSettings<Service, Settings>` throws `std::logic_error("Process service already configured with different settings")` immediately instead of silently ignoring the override!

---

## 6. Real-World Case Study 1: The 512-Body Nested Pre-Sized Barrier Deadlock (`ParallelSolver.hpp` & `XpbdSoftBodyCloth.hpp`)

Nothing illustrates why OrraMetal's lock-free concurrency guarantees must be **structural** better than the production 512-body nested physics deadlock and held-worker starvation audit captured in `OrraMetal/tests/PhysicsConcurrencyDeadlockAuditTest.cpp`.

### 6.1 Anatomy of the Three Legacy Failures vs OrraMetal's Structural Fixes

Consider two realistic engine scenarios on an 18-core M5 Max:
- **Scenario A (Nested Contention):** `SystemScheduler` dispatches a multi-domain parallel wave or a parallel tool invokes `ParallelPhysicsWorld::step(512 bodies)` from inside an active `AllCoreTeam::run(18, ...)` call where all 17 background workers are currently busy. `AllCoreTeam::run` grants `actualActive == 1` (caller only) to stay deadlock-free.
- **Scenario B (Concurrent Partial Sub-Team Lease):** Two independent 512-body `ParallelPhysicsWorld` instances step concurrently (e.g., dual-world speculative lookahead or client/server simulation in one process). World A requests 18 workers and leases 17; World B requests 18 workers concurrently and gets `1 < active < 18` (e.g., 9 workers after World A's fast workers self-release).
- **Scenario C (Straggler + Worker Exception):** Inside a multi-wave physics or cloth step, Worker 2 throws an exception (or encounters a malformed mesh) while Workers 0, 1, 3..17 are racing toward the next phase barrier, or Worker 17 takes 4 ms while Workers 1..16 finish in 20 µs.

Three fatal defects occurred under the legacy pre-sized barrier + batch-release design:
1. **Pre-Sized Barrier Deadlock:** Calling `FutexBarrier barrier(solveWorkers)` (e.g., `18`) *before* `allCoreTeam().run(solveWorkers, ...)` permanently hung whenever `actualActive < solveWorkers`: `arrived` climbed to `actualActive` (1 or 9), never reached `18`, and every participating thread parked forever in `os_sync_wait_on_address`!
2. **Pre-Launch Cursor Drop (`waveCursor[0]`):** Initializing `waveCursor[0] = solveWorkers` (18) before launch while only `nw = 9` workers actually ran caused tasks `[9..17]` to be skipped completely whenever `1 < nw < solveWorkers`!
3. **Held-Worker Starvation & Exception Hang:** Holding `leasedMask` until `~JoinGuard()` locked all 16 finished workers out of `idleWorkerMask` while a straggler ran; and an uncaught worker exception inside a barriered wave never alerted waiting siblings, deadlocking them in the kernel futex!

### 6.2 Sequence Proof: Legacy Deadlock & Starvation vs Hardened `runWithBarrier` + Self-Release

```mermaid
sequenceDiagram
    autonumber
    participant Outer as "Outer Caller / World A"
    participant Mask as "idleWorkerMask (64-bit)"
    participant W1 as "Fast Worker 1"
    participant W17 as "Straggler / Throwing Worker 17"
    participant WorldB as "Nested / Concurrent World B"

    Note over Outer,WorldB: "(A) LEGACY BROKEN TIMELINE: Pre-Sized Barrier(18) + Batch Release in ~JoinGuard()"
    Outer->>Mask: "Lease all 17 bg workers -> idleWorkerMask = 0"
    WorldB->>WorldB: "Construct FutexBarrier(requested = 18) BEFORE launch!"
    WorldB->>Mask: "leaseWorkers(17) -> avail == 0 -> granted active = 1"
    WorldB->>WorldB: "barrier.wait(): arrived = 1 != 18 -> PARKS FOREVER (DEADLOCK!)"
    W1->>W1: "Finishes World A work in 20 us, sits IDLE waiting for W17 (4 ms)"
    Note over Mask,W1: "W1 bit NOT returned until W17 finishes -> World B starved of W1!"

    Note over Outer,WorldB: "(B) HARDENED ORRAMETAL TIMELINE: runWithBarrier + Immediate Self-Release + abort()"
    Outer->>Mask: "CAS lease 17 bg workers -> idleWorkerMask = 0"
    W1->>W1: "Finishes World A task in 20 us, slot.run = nullptr"
    W1->>Mask: "IMMEDIATE SELF-RELEASE: fetch_or(bit 1, release) BEFORE completeWorkerRun!"
    W1->>Outer: "completeWorkerRun(rA): joinState count-- (acq_rel)"
    WorldB->>Mask: "runWithBarrier(18): leaseWorkers(17) FIRST -> harvests released W1 immediately!"
    WorldB->>WorldB: "Compute exact active = 1 + popcount(leased) = 2, build FutexBarrier(2)!"
    WorldB->>W1: "Write slot[1].run, gen++ (release), seq_cst Dekker wake -> W1 executes World B!"
    par "World B Wave 1"
        WorldB->>WorldB: "Worker 0 reaches barrier.wait(epoch) (arrived = 1 / 2)"
    and "W1 Throws Exception"
        W1->>W1: "Throws std::runtime_error inside workerLoop catch(...)"
        W1->>WorldB: "r->barrier->abort(): epoch.fetch_or(kAbortBit, seq_cst) + futexWakeAll32!"
        W1->>Mask: "IMMEDIATE SELF-RELEASE even on throw: fetch_or(bit 1, release)"
        W1->>WorldB: "completeWorkerRun(rB): joinState -> 0 (acq_rel)"
    end
    WorldB->>WorldB: "barrier.wait() observes kAbortBit -> returns false in < 10 us (ZERO HANG!)"
    WorldB->>WorldB: "waitForRun(rB) sees joinState==0, rethrows exact W1 exception cleanly!"
    W17->>Mask: "World A straggler finishes -> fetch_or(bit 17, release) -> completeWorkerRun(rA)"
```

### 6.3 Exact Hardened Fixes Verified in `ParallelSolver.hpp`, `XpbdSoftBodyCloth.hpp` & `QBVH4.hpp`

#### 1. `ParallelSolver.hpp` (`AllCoreTeam::runWithBarrier` + Exact Granted `nw`)
`ParallelSolver.hpp` completely eliminated its duplicate local barrier helper (`ActiveWorkerBarrier`) and migrated all **3 multi-phase barrier sites** directly onto **`physicsSolverTeam().runWithBarrier(requested, [&](uint32_t workerId, uint32_t nw, core::FutexBarrier& barrier) { ... })`**:
- `runWithBarrier` leases `leasedMask` FIRST, computes exact `nw = 1 + popcount(leasedMask)`, constructs `core::FutexBarrier(nw, effSpinUs)`, and binds `dispatch.barrier = &barrier` so any worker or caller exception calls `barrier.abort()` automatically!
- Inside each worker lambda: `auto sync = [&]() noexcept -> bool { return nw <= 1u || barrier.wait(localEpoch); };` unwinds cleanly the instant `barrier.wait()` observes `kAbortBit` (`0x80000000u`).
- Applied uniformly across all **3 multi-phase barrier sites** in `ParallelSolver.hpp`:
  1. **Broadphase + Narrowphase fused pass** (`ParallelSolver.hpp` line 5440): `physicsSolverTeam().runWithBarrier(bpNpWorkers, ...)` synced via `core::FutexBarrier`.
  2. **`solveLargeIsland()` SpatialSubdomainSplitter 4-wave NEON solver** (`ParallelSolver.hpp` line 4578): `physicsSolverTeam().runWithBarrier(solveWorkers, ...)` synced via `core::FutexBarrier`, **and** `waveCursor[0].v.store(nw, relaxed)` on `workerId == 0` (line 4587) BEFORE Phase A0's barrier so partial sub-team leases (`1 < nw < solveWorkers`) process 100% of wave tasks with zero dropped batches!
  3. **Non-fused `warmCache.rebuildDynamicSlice`** (`ParallelSolver.hpp` line 5871): `physicsSolverTeam().runWithBarrier(ww, ...)` passing `core::FutexBarrier&` directly into `warmCache.rebuildDynamicSlice(...)`.

#### 2. `XpbdSoftBodyCloth.hpp` (Dual-Path Barrier-Free Islands + `ActiveWaveBarrier`)
`XpbdSoftBodyClothSolver::step()` executes two mathematically 100% bitwise-deterministic paths:
- **Path A (Multi-Island LPT, `useMultiIslandPath_ == true`):** Connected components built via Union-Find and sorted longest-processing-time-first are dispatched via `allCoreTeam().parallelForDeterministic()` — **zero inter-worker barriers**, 100% L1/L2-local per island.
- **Path B (Single Massive Graph-Colored Cloth/Muscle Mesh):** Greedy 64-bit bitmask graph coloring produces contiguous conflict-free color waves (`stretchColors_`, `bendColors_`, `rodSSColors_`, `rodBTColors_`, `muscleColors_`). All `substepsPerFrame` execute inside **one** `allCoreTeam().run(ww, ...)` synchronized via `xpbd_detail::ActiveWaveBarrier` (`arrived`, `epoch`, `waiters`, `aborted` each `alignas(128)`, `wait(effectiveActive, localEpoch)` passing runtime-granted `active`, RAII `AbortGuard`).

#### 3. `QBVH4.hpp`: Boehm C++20 Bounds Seqlock + ARM64 Dekker/SB `ReaderGuard` + `updateEpoch` Replay
Concurrent collision queries read `QBVH4::QuadTree4` while physics refits bounds and asynchronously swaps double-buffered BVH trees:
- **ARM64 Dekker/SB `ReaderGuard` (`QBVH4.hpp` lines 580–598):**
  ```cpp
  for (;;) {
      idx = tree.activeBuffer.load(std::memory_order_acquire);
      tree.readers[idx].count.fetch_add(1u, std::memory_order_seq_cst);
      if (tree.activeBuffer.load(std::memory_order_seq_cst) == idx)
          break;
      tree.readers[idx].count.fetch_sub(1u, std::memory_order_release);
      core::cpuPause();
  }
  ```
  Pairs with the writer's `commitRebuild()` sequence: `activeBuffer.store(back, seq_cst)` followed by draining `readers[old].count.load(seq_cst) == 0`. Without `seq_cst` on **both** operations, ARM64 Store-Buffering could allow a reader to observe the old `activeBuffer` while the writer observes `readers[old] == 0` and immediately overwrites the old buffer (catastrophic UAF!).
- **Boehm C++20 Seqlock (`writeBounds` / `tryReadBounds`):** Writers increment `seq` to odd (`acq_rel`), emit `atomic_thread_fence(release)`, store `minX..maxZ` with `relaxed` atomics, and increment `seq` to even (`release`). Readers load `s1 = seq.load(acquire)` (retry if odd), read all 6 bounds (`relaxed`), emit `atomic_thread_fence(acquire)`, and verify `seq.load(relaxed) == s1` — eliminating torn AABBs under concurrent refits.
- **`updateEpoch` Replay:** Any `updateBounds()` that lands while a background rebuild is in progress stamps a monotonic `updateEpoch`; `commitRebuild()` replays newer bounds onto the newly swapped back buffer before making it live so concurrent motion updates are never lost!

---

## 7. Real-World Case Study 2: `active`-Safe Slicing vs Silent Dropped-Work Bugs

A subtle class of bugs appears whenever a subsystem calls `allCoreTeam().run(requestedThreads, [&](uint32_t workerId, uint32_t active) { ... })` and partitions work `[0..N)` using **`requestedThreads`** instead of **`active`**:

```cpp
// BROKEN ANTI-PATTERN — SILENTLY DROPS WORK WHEN active < requested!
const uint32_t requested = 18u;
allCoreTeam().run(requested, [&](uint32_t workerId, uint32_t active) {
    (void)active; // BUG! Ignoring actual granted count!
    const size_t begin = (N * workerId) / requested;
    const size_t end   = (N * (workerId + 1u)) / requested;
    // When called nested on a busy pool (active == 1), ONLY workerId == 0 runs ->
    // items [N/18 .. N) (94.4% of the workload!) ARE SILENTLY SKIPPED!
    processRange(begin, end);
});
```

Even without nesting, passing `requested = 32` on an 18-core M5 Max clamps `active = 18`, silently dropping `14/32` (`43.75%`) of the frame's work if partitioned by `requested`!

### Verified `active`-Safe Subsystem Patterns Across OrraMetal

Every parallel subsystem audited in `OrraMetal/tests/SubsystemsConcurrencyAuditTest.cpp` eliminates dropped-work bugs via one of three verified patterns:

| Subsystem & File | Audited Method | Hardened `active`-Safe Pattern | Verified Stress Matrix |
| :--- | :--- | :--- | :--- |
| **`MultiRadiusHpaNav`** (`Navigation/Frontier/MultiRadiusHpaNav.hpp`) | `findPathsBatch()` | Guards `if (workerId >= active \|\| workerId >= workerContexts.size()) return;`, then dynamically steals via `nextReq.fetch_add(1u, relaxed)` until `idx >= requests.size()`. | `1T`, `18T`, busy-pool (`active == 1`), `32T` over-requested -> 100% bit-identical paths |
| **`VolumetricNavOctree`** (`Navigation/Frontier/VolumetricNavOctree.hpp`) | `findPathsBatch3D()` | Same atomic stealing cursor `nextReq.fetch_add(1u, relaxed)` bounded strictly by `active` and `workerContexts.size()`. | `1T == 18T == Busy(1) == OverReq(32)` exact 3D A* voxel paths |
| **`CrowdAnimBatcher`** (`Animation/Frontier/CrowdAnimBatcher.hpp`) | `tick()` Pass 1 | Fast 1:1 slice path **ONLY** when `active == numSlices`; whenever `active < numSlices`, workers steal remaining slices via `nextSlice.fetch_add(1u, relaxed)`. | 1,024 animated characters bit-identical across `1T`, `18T`, `Busy(1)`, `32T` |
| **`CrowdRagdollPool`** (`Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp`) | `step()` | Explicit `if (active <= 1u)` serial fast path; otherwise steals ragdoll indices via `nextIdx.fetch_add(1u, relaxed)` across `active` workers. | Bit-identical ragdoll poses under busy-pool & concurrent contention |
| **`TgsSoftCcdSolver`** (`Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp`) | `step()` | Uses `allCoreTeam().parallelForRangesDynamic()` and `parallelForDeterministic()`, which inherently drive cursors to `count` regardless of `active`. | 100% bitwise parity across arbitrary sub-team leases |
| **`NtcEncoder`** (`Render/Neural/NeuralTextureCompression.hpp`) | `encodeCpu()` | Per-step dynamic `active` adaptation (tested flipping `18 <-> 1` mid-training) with zero stale per-worker gradient accumulation outside `[0..active-1]`. | Zero NaNs, identical convergence across dynamic pool saturation |

---

## 8. Real-World Case Study 3: Lockless Real-Time Audio & Async Persistence ARM64 Invariants

Hard real-time audio callbacks (CoreAudio / AUHAL at 48 kHz, 128–512 frames = 2.67–10.67 ms deadlines) cannot touch locks, syscalls, or the system heap. OrraMetal enforces **strictly 0 locks, 0 syscalls, and 0 RT allocations** using four specialized ARM64 lock-free protocols.

### 8.1 `DynamicSpscCommandRing<T>` (`Audio/SpatialAudioEngine.hpp` Lines 432–492)

Connects the simulation thread (single producer: `setListener`, `playModalImpact`) to the RT audio thread (single consumer: `renderBlock`):

```text
DynamicSpscCommandRing<T> Cache-Line Isolation (3 x 128 B = 384 B header + pre-allocated slots):
  Line 0 [  0..127]: std::atomic<uint32_t> writeIdx{0};  // Written ONLY by producer, read by consumer
  Line 1 [128..255]: std::atomic<uint32_t> readIdx{0};   // Written ONLY by consumer, read by producer
  Line 2 [256..383]: std::vector<T> slots (power-of-2 cap in [16..65536]), cap, mask (read-only after init)
```

Exact ARM64 Acquire/Release Protocol:
- **`tryPush(item)` (Producer):**
  1. `w = writeIdx.load(relaxed)` *(own index — no barrier needed)*
  2. `r = readIdx.load(acquire)` *(synchronizes-with consumer's `readIdx.store(release)` so slot is free)*
  3. If `(w - r) >= cap` -> return `false` *(unsigned wraparound arithmetic works across $2^{32}$ pushes!)*
  4. `slots[w & mask] = item;` *(`static_assert(std::is_trivially_copyable_v<T>)`)*
  5. `writeIdx.store(w + 1u, release)` *(ARM64 `stlr` publishes payload before advancing index)*
- **`tryPop(out)` (Consumer):**
  1. `r = readIdx.load(relaxed)`
  2. `w = writeIdx.load(acquire)` *(ARM64 `ldar` guarantees payload writes are visible)*
  3. If `r == w` -> return `false`
  4. `out = slots[r & mask];`
  5. `readIdx.store(r + 1u, release)` *(ARM64 `stlr` guarantees slot read finishes before producer can overwrite)*
- **Stale-Read Underflow Guard in `pendingApprox()`:** Because `r` is loaded before `w` from an observer thread, a concurrent pop/push cycle could theoretically yield `w - r > cap` (unsigned wraparound) if read unsynchronized; `(diff <= cap) ? diff : 0u` guarantees diagnostic gauges never report `~4,294,967,295` pending commands.

### 8.2 Solving 3-Thread SPSC Index Corruption & ABA: `AudioStreamPool::TaggedBlockRing` (`Audio/AudioStreamDecoder.hpp` Lines 615–780)

Audio streaming involves **three** concurrent threads per `StreamVoice`:
1. **Game Thread:** starts (`triggerStream`) and stops (`stopVoice`) voices.
2. **Background I/O Thread:** decodes/pushes compressed audio tail blocks into `tailRing`.
3. **Hard RT Audio Thread:** pops blocks from `tailRing` and renders PCM.

**The Classic 3-Thread SPSC Bug:** If the Game thread calls `tailRing.reset()` (writing `writeIdx = 0, readIdx = 0`) while the I/O thread is mid-`tryPush` and the RT thread is mid-`tryPop`, **both** SPSC invariants break catastrophically — producing torn indices, out-of-bounds diffs, and stale audio from a previous sound bleeding into a newly triggered voice!

**OrraMetal's Generation-Tagged Solution:**
1. **`StreamVoice::voiceCtrl` (`alignas(128) std::atomic<uint64_t>`):** Packs `(generation << 2) | state` (`kVoiceFree = 0`, `kVoiceInitializing = 1`, `kVoiceActive = 2`) into one 64-bit word. Every `triggerStream()` increments `generation` monotonically via CAS (`kVoiceFree -> kVoiceInitializing -> kVoiceActive`), making ABA clobbering between `triggerStream`, `stopVoice`, and natural RT end-of-stream impossible.
2. **Strictly 2-Thread SPSC Ownership:** The Game thread **NEVER** calls `tailRing.reset()` after initialization! `writeIdx_` is owned solely by the I/O thread; `readIdx_` is owned solely by the RT thread.
3. **Generation-Stamped Slots (`TaggedSlot { CompressedAudioBlock blk; uint32_t generation; }`):** The I/O thread stamps every pushed block with the voice's generation (`tryPush(blk, gen)`). The RT thread calls `tryPopForGeneration(expectedGen, out)` (and `discardStaleBefore(expectedGen)`), advancing `readIdx_` seamlessly past any leftover blocks belonging to older voice generations with **zero index resets and zero locks**.

### 8.3 Wait-Free 3-Slot Triple Buffer: `AcousticDoubleBuffer` (`Audio/Frontier/HardwareRtAcoustics.hpp` Lines 421–488)

Despite its historical class name, `AcousticDoubleBuffer` is a **true 3-buffer wait-free triple buffer** publishing GPU ray-traced early reflections and RIR snapshots to the RT audio thread with **zero torn reads even under 500,000 back-to-back producer publishes**:

```text
alignas(128) std::atomic<uint64_t> state_   (Initial value = 1: middle=1, dirty=0, gen=0)
Bit:  63 ................................................ 3 |    2     |  1 .. 0
     +------------------------------------------------------+----------+----------+
     | 61-Bit Monotonic Snapshot Generation (kGenShift = 3) | kDirtyBit| middleIdx|
     | (Never wraps in centuries!)                          | (0x4)    | (0,1,2)  |
     +------------------------------------------------------+----------+----------+
Buffer Ownership Invariant (Always a permutation of {0, 1, 2}):
  - writerIdx_ (producer-private, init 2): Strictly exclusive to non-RT GPU readback thread!
  - readerIdx_ (RT-reader-private, init 0): Strictly exclusive to RT audio thread!
  - middleIdx  (inside atomic state_, init 1): Shared handoff slot swapped via CAS(acq_rel)!
```

- **Producer `publish()`:** Stamps `buffers_[writerIdx_].generation = nextGen`, then CAS-swaps `writerIdx_` into `state_` with `kDirtyBit = 1` (`acq_rel`) and claims `oldMid` as its new `writerIdx_`. **Never touches `readerIdx_`!**
- **RT Reader `readFrontBuffer()`:**
  - **Fast path (no new snapshot since last audio block):** single `state_.load(acquire)` checks `(cur & kDirtyBit) == 0` -> returns `buffers_[readerIdx_]` immediately with **0 RMWs and 0 cache-line invalidations**!
  - **Swap path (`kDirtyBit == 1`):** CAS-swaps `readerIdx_` into `middleIdx`, clears `kDirtyBit`, and adopts `newReader` (`acq_rel`). Strictly wait-free in 1–2 CAS attempts even if the producer publishes continuously!

### 8.4 Lock-Free 3-Bank Live Convolution IR Swap: `PartitionedConvolutionEngine` (`Audio/Frontier/PartitionedConvolutionAndVocalSynth.hpp` Lines 583–820)

Swapping a multi-second room impulse response (IR) on a live RT thread normally risks either an allocation/lock stutter or an audible discontinuity click. `PartitionedConvolutionEngine` keeps **3 pre-allocated spectral IR banks (`0, 1, 2`)** coordinated by one `alignas(128) std::atomic<uint32_t> mailbox_`:

```text
alignas(128) std::atomic<uint32_t> mailbox_
Bit:  31 ............. 5 |  4 .. 3  |  2 .. 0
     +-------------------+----------+-----------+
     | Unused (0)        | pending  | freeMask  |
     |                   | Bank 0..2| bit i = 1 |
     |                   | (3=None) | bank free |
     +-------------------+----------+-----------+
```

- The non-RT thread claims a free bank from `freeMask` (or atomically supersedes an unconsumed `pending` bank), FFT-partitions the new IR off-thread, and publishes its bank index into `pending` (`acq_rel`).
- The RT thread atomically pops `pending`, blends smoothly from the outgoing active bank to the incoming bank via a **$C^1$ raised-cosine crossfade**, and returns the retired bank bit via `mailbox_.fetch_or(1u << oldBank, memory_order_release)`. Verified across **10,000 live concurrent IR swaps** with 0 torn spectra, 0 NaNs, and 0 RT allocations.

### 8.5 Copy-on-Write + Ticket-Ordered Async Save: `StreamingWorldDeltaStore` (`Persistence/Frontier/StreamingWorldDeltaStore.hpp`)

Auto-saving an open-world delta journal without stalling the 16.67 ms render budget uses a two-stage lock-free handoff:
1. **Foreground CoW Snapshot (< 50 µs):** `beginAsyncAutoSave()` freezes a lightweight immutable Copy-on-Write snapshot of dirty chunks and claims a strictly monotonic ticket `const uint64_t ticket = nextTicket.fetch_add(1u, acq_rel)`.
2. **Ticket-Ordered FIFO Commit Queue:** Background compression/disk workers serialize chunks asynchronously and commit final manifest journals in strict `ticket` order — guaranteeing monotonically increasing save generations `1..50` even while live gameplay continuously mutates the world delta table!

---

## 9. Compilable End-to-End C++20 Concurrency Patterns & Config Reference

### 9.1 Pattern A: Multi-Wave Barriered Kernel Using `runWithBarrier` (Impossible to Deadlock)

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"

#include <atomic>
#include <cassert>
#include <vector>

void runTwoPhaseKernel(std::vector<float>& input, std::vector<float>& mid, std::vector<float>& output) {
    using namespace engine::core;
    const size_t n = input.size();
    mid.resize(n);
    output.resize(n);

    alignas(kAllCoreCacheLine) std::atomic<size_t> cursorPhase1{ 0u };
    alignas(kAllCoreCacheLine) std::atomic<size_t> cursorPhase2{ 0u };

    // Leases idle workers FIRST, sizes FutexBarrier to exact granted `active`,
    // and automatically calls `barrier.abort()` if any worker or caller throws!
    allCoreTeam().runWithBarrier(allCoreTeam().maxThreads(),
        [&](uint32_t /*workerId*/, uint32_t /*active*/, FutexBarrier& barrier) {
            uint32_t epoch = 0u;

            // Phase 1: Transform input -> mid (dynamic 64-item stealing)
            for (;;) {
                const size_t start = cursorPhase1.fetch_add(64u, std::memory_order_relaxed);
                if (start >= n) break;
                const size_t end = std::min(n, start + 64u);
                for (size_t i = start; i < end; ++i) {
                    mid[i] = input[i] * 2.0f + 1.0f;
                }
            }

            // Rendezvous across exact `active` participants; unwind immediately if aborted!
            if (!barrier.wait(epoch)) {
                return;
            }

            // Phase 2: Read neighbor mid[i-1..i+1] safely -> write disjoint output[i]
            for (;;) {
                const size_t start = cursorPhase2.fetch_add(64u, std::memory_order_relaxed);
                if (start >= n) break;
                const size_t end = std::min(n, start + 64u);
                for (size_t i = start; i < end; ++i) {
                    const float lo = (i > 0u) ? mid[i - 1u] : mid[i];
                    const float hi = (i + 1u < n) ? mid[i + 1u] : mid[i];
                    output[i] = 0.25f * lo + 0.5f * mid[i] + 0.25f * hi;
                }
            }
        });
}
```

### 9.2 Pattern B: Nested Fan-Out Harvesting Early-Released Workers (`jobs::parallelForNested`)

```cpp
#include "Engine/Core/Jobs.hpp"

#include <atomic>
#include <cassert>
#include <vector>

void processNestedBatches(const std::vector<std::vector<float>>& batches,
                          std::vector<std::vector<float>>& results) {
    results.resize(batches.size());

    // Outer wave: uneven batch sizes finish at different times.
    // As fast outer workers return, AllCoreTeam immediately self-releases their bits
    // into `idleWorkerMask`, so slow outer batches running `parallelForNested`
    // immediately harvest those freed cores (zero starvation, zero deadlock!).
    engine::jobs::parallelForNested(batches.size(), 1u, [&](size_t b) {
        const auto& src = batches[b];
        auto& dst = results[b];
        dst.resize(src.size());
        engine::jobs::parallelForNested(src.size(), 256u, [&](size_t i) {
            dst[i] = src[i] * src[i];
        });
    });
}
```

### 9.3 Pattern C: Asynchronous Task DAG (`submit` / `whenAll` / `after` / `submitIO` / `wait`)

```cpp
#include "Engine/Core/Jobs.hpp"

#include <array>
#include <atomic>
#include <cassert>

void runAsyncFrameDag() {
    auto& sched = engine::jobs::globalScheduler();
    std::atomic<int> stageSum{ 0 };

    // Fan-out 3 independent CPU tasks + 1 QOS_CLASS_UTILITY I/O prefetch task
    auto hVis  = sched.submit([&] { stageSum.fetch_add(10, std::memory_order_relaxed); });
    auto hNav  = sched.submit([&] { stageSum.fetch_add(20, std::memory_order_relaxed); });
    auto hAnim = sched.submit([&] { stageSum.fetch_add(30, std::memory_order_relaxed); });
    auto hDisk = sched.submitIO([&] { stageSum.fetch_add(40, std::memory_order_relaxed); });

    // Zero-allocation fan-in continuation (immortal BSS Counter + ContinuationNode slabs)
    const std::array<engine::jobs::JobHandle, 4u> deps = { hVis, hNav, hAnim, hDisk };
    auto joined = sched.whenAll(deps);
    auto finalH = sched.after(joined, [&] {
        // Guaranteed happens-after all 4 dependencies!
        stageSum.fetch_add(100, std::memory_order_relaxed);
    });

    // Work-helping wait (never starves if called from inside a worker!)
    sched.wait(finalH);
    assert(stageSum.load(std::memory_order_acquire) == 200);
}
```

### 9.4 Complete Mirrored Core Concurrency JSON Reference Tables

#### `Engine/Config/Core/all_core_runtime_config.json` (`AllCoreRuntimeConfig`)

| JSON Key | C++ Field | Valid Range | Default | Operational Meaning |
| :--- | :--- | :--- | :---: | :--- |
| `schema_version` | — | `== 1` | `1` | Strict schema guard |
| `worker_spin_us` | `workerSpinUs` | `>= 0` | `200` | `cntvct_el0` spin bridging sub-ms waves at `< 1 us` before Darwin futex park (0% idle CPU) |
| `join_spin_us` | `joinSpinUs` | `>= 0` | `40` | Caller spin absorbing Super-vs-Perf skew before parking on `DispatchRun::joinState` |
| `barrier_spin_us` | `barrierSpinUs` | `>= 0` | `20` | `FutexBarrier` spin before instant kernel park (prevents 4 ms preemption convoy) |
| `max_team_threads` | `maxTeamThreads` | `>= 1` (clamped `<= 64`) | `32` | Upper cap on physical threads spawned (`totalThreads = min(hw.ncpu, maxTeamThreads)`) |
| `dynamic_chunk_divisor_per_worker` | `dynamicChunkDivisorPerWorker` | `>= 1` | `4` | Guided stealing chunk divisor (`chunk = max(minChunk, rem / (active * divisor))`) |
| `default_execution_tier` | `defaultExecutionTier` | `"auto"`, `"super_cluster"`, `"all_cores"` | `"auto"` | Default core-cluster selection policy |

#### `Engine/Config/Core/jobs_config.json` (`JobsConfig`)

| JSON Key | C++ Field | Valid Range | Default | Operational Meaning |
| :--- | :--- | :--- | :---: | :--- |
| `schema_version` | — | `== 1` | `1` | Strict schema guard |
| `default_thread_count` | `defaultThreadCount` | `[0, 4095]` | `0` | `0` = auto-detect all physical hardware cores (`hw.ncpu`) |
| `max_worker_threads` | `maxWorkerThreads` | `[1, 4095]` | `254` | Hard cap on `Scheduler` background workers |
| `local_deque_capacity` | `localDequeCapacity` | Power of 2 `>= 16` | `1024` | Per-worker `ChaseLevDeque` slot count |
| `injector_queue_capacity` | `injectorQueueCapacity` | Power of 2 `>= 16` | `4096` | Bounded Vyukov MPMC `InjectorQueue` ring capacity |
| `worker_spin_us` | `workerSpinUs` | `>= 0` | `200` | Worker idle spin window before Dekker futex park |
| `wait_spin_us` | `waitSpinUs` | `>= 0` | `50` | `Scheduler::wait()` spin window before parking on `Counter::remaining` |
| `worker_wait_timeout_us` | `workerWaitTimeoutUs` | `>= 1` | `100` | Own-worker `os_sync_wait_on_address_with_timeout` interval for nested work-helping |
| `super_cluster_slice_multiplier` | `superClusterSliceMultiplier` | `>= 1` | `6` | Max slices per Super core before fanning out from Super cluster to all cores |

#### `Engine/Config/Core/{system_scheduler,event_bus,static_tile_blob}_config.json` Detailed Reference

| Config File | JSON Key | Shipped Default | Concurrency / Scheduling Effect |
| :--- | :--- | :---: | :--- |
| `system_scheduler_config.json` | `allow_parallel` | `true` | Enables parallel wave execution across conflict-free domains via `AllCoreTeam` |
| `system_scheduler_config.json` | `max_domains` | `64` | Upper bound on registered domains and conflict-bitmask width |
| `system_scheduler_config.json` | `max_causal_iterations` | `4096` | Loop ceiling preventing infinite zero-delay causal event ping-pong |
| `system_scheduler_config.json` | `default_max_catch_up_steps` | `4` | Spiral-of-death cap when frame `dt` exceeds domain simulation budget |
| `system_scheduler_config.json` | `rigid_physics_hz` / `rigid_physics_substeps` | `120` / `2` | Fixed-rate physics domain cadence & substep count |
| `system_scheduler_config.json` | `input_combat_hz` / `animation_ik_hz` | `120` / `120` | High-frequency control & skeletal IK domain rates |
| `system_scheduler_config.json` | `fluid_pavement_hz` / `audio_haptics_hz` | `60` / `60` | Frame-synchronous fluid & audio bridge rates |
| `system_scheduler_config.json` | `gas_atmosphere_hz` / `ai_htn_planning_hz` | `30` / `20` | Mid-frequency volumetric gas & HTN planner rates |
| `system_scheduler_config.json` | `procedural_streaming_hz` / `weather_clouds_hz` / `thermal_evaporation_hz` | `15` / `10` / `2` | Low-frequency world streaming, weather, and thermal rates |
| `event_bus_config.json` | `default_ring_capacity` | `256` | Per-channel power-of-two ring capacity for committed causal envelopes |
| `event_bus_config.json` | `max_wake_domains` | `64` | Bitmask width of domains auto-woken on event commit |
| `event_bus_config.json` | `max_concurrent_producers` | `64` | Initial lock-free `LanePool` capacity (scales up to 256 via `4 x 64` `MaskWord`s) |
| `event_bus_config.json` | `staging_chunk_bytes` | `512` | Thread-local `RawStagingChunk` size (`16 B` header + `496 B` payload, `alignas(128)`) |
| `event_bus_config.json` | `overflow_slab_chunks` / `max_overflow_slabs` | `64` / `16` | Bounded lock-free chunk-pool growth ceiling under extreme event bursts |
| `event_bus_config.json` | `default_overflow_policy` | `"strict_fail"` | Returns `EventError::StagingOverflow` loudly when capacity is exhausted |
| `static_tile_blob_config.json` | `lod0_radius` / `lod1_radius` / `lod2_radius` | `1` / `3` / `5` | Chebyshev ring radii governing async `submitIO` prefetch & atomic eviction |
| `static_tile_blob_config.json` | `max_commits_per_frame` | `4` | Per-frame commit cap draining the lock-free MPSC Treiber `readyHead` stack |
| `static_tile_blob_config.json` | `defrag_budget_per_frame_bytes` | `262144` | Incremental `RelocatableHeap` defragmentation budget when no tiles commit |

---

## 10. Adversarial Concurrency Debugging & Misuse Runbook: The 7 Deadly Concurrency Bugs on Apple Silicon ARM64

Every defect below has caused real-world hangs, memory corruption, or 3x throughput collapses in C++ game engines on Apple Silicon. Use this runbook during code reviews and incident triage — every single bug has a corresponding structural guard in OrraMetal and a deterministic regression test in our audit suite.

---

### Deadly Bug #1: Pre-Sized Barrier Deadlock Under Nesting or Concurrent Contention

- **Symptom:** Application freezes permanently at 0% CPU (all threads stuck inside `os_sync_wait_on_address` / `ulock_wait`) whenever two physics worlds run concurrently or a parallel solver is called inside a `SystemScheduler` parallel wave.
- **Broken Pattern:**
  ```cpp
  FutexBarrier barrier(requestedWorkers); // BUG: assumes all `requestedWorkers` will be granted!
  allCoreTeam().run(requestedWorkers, [&](uint32_t id, uint32_t active) {
      phase1(id, active);
      barrier.wait(epoch); // HANGS FOREVER if active < requestedWorkers!
  });
  ```
- **OrraMetal Structural Prevention:** Always use **`allCoreTeam().runWithBarrier(requested, [&](uint32_t id, uint32_t active, FutexBarrier& b) { ... })`** (used directly by `ParallelSolver.hpp` across all 3 multi-phase sites) or `xpbd_detail::ActiveWaveBarrier::wait(active, epoch)` with an RAII `AbortGuard`. `runWithBarrier` leases `leasedMask` **before** constructing `FutexBarrier(1 + popcount(leasedMask))`, making participant-count mismatch impossible.
- **Regression Proof:** `ConcurrencyLocklessAuditTest.cpp` (`runWithBarrier` nested/contended stress) & `PhysicsConcurrencyDeadlockAuditTest.cpp` (512-body nested & dual-world concurrent stress).

---

### Deadly Bug #2: Held-Worker Capacity Starvation Under Stragglers & Exceptions

- **Symptom:** Throughput collapses to 1 core when one outer worker is slow (e.g., an asymmetric solver island) or throws an exception; nested `parallelForNested` tasks execute serially even though 16 physical cores are sitting idle.
- **Broken Pattern:** Releasing the entire `leasedMask` inside the parent's `~JoinGuard()` only after the slowest sibling exits, or forgetting to call `barrier.abort()` when a sibling throws.
- **OrraMetal Structural Prevention:**
  1. `AllCoreTeam::workerLoop()` clears `slot.run = nullptr` **before** executing the task and calls **`idleWorkerMask.fetch_or(1ull << workerId, memory_order_release)`** *immediately* upon normal return OR `catch (...)` — strictly before `completeWorkerRun(r)`.
  2. `JoinGuard::unlaunchedMask` clears each bit before incrementing `slot.gen`, ensuring zero double-release.
  3. On any worker or caller exception, `r->barrier->abort()` atomically sets `kAbortBit` (`0x80000000u`) and wakes every parked sibling in `< 10 µs`, while `FutexBarrier::wait()`'s last-arriver CAS refuses to clobber `kAbortBit`.
- **Regression Proof:** `ConcurrencyLocklessAuditTest.cpp` (straggler early-release harvesting, exception `barrier.abort()` wakeup, and `jobs::parallelForNested` core-harvesting tests).

---

### Deadly Bug #3: Static Slicing by `requestedThreads` Silently Dropping Work When `active < requested`

- **Symptom:** Non-deterministic missing pathfinding results, frozen crowd animation subsets, or missing physics contacts ONLY under heavy multi-world contention or when `requested > hw.ncpu` (e.g., 32 on an 18-core M5 Max).
- **Broken Pattern:**
  ```cpp
  allCoreTeam().run(requested, [&](uint32_t workerId, uint32_t active) {
      // BUG: uses `requested` instead of `active`, or sets waveCursor[0] = requested before launch!
      size_t begin = workerId * count / requested;
      size_t end   = (workerId + 1) * count / requested;
  });
  ```
- **OrraMetal Structural Prevention:** Prefer **`parallelForDeterministic()`**, **`parallelForRangesDynamic()`**, or **`dispatchWaves()`**, which consume an atomic cursor to `count` regardless of `active`. When writing a custom `run()` loop, derive **every** slice boundary and initial ping-pong cursor (`waveCursor[0].v.store(nw, relaxed)`) strictly from the runtime-granted **`active`** parameter — never `requested`.
- **Regression Proof:** `SubsystemsConcurrencyAuditTest.cpp` (bit-exact `1T == 18T == Busy(active==1) == OverRequested(32)` matrix across `MultiRadiusHpaNav`, `VolumetricNavOctree`, `CrowdAnimBatcher`, `CrowdRagdollPool`, `NtcEncoder`, and `TgsSoftCcdSolver`).

---

### Deadly Bug #4: ARM64 Store-Buffering (SB) Lost Wakeups & Stack Use-After-Free

- **Symptom:** Rare 1-in-100,000 hang where a worker sleeps forever even though work was dispatched, OR an intermittent crash/heap corruption inside `os_sync_wake_by_address_all` after a caller returns from `run()` or destroys a `QBVH4` tree buffer. Passes 100% on x86-64 in naive tests; fails on Apple Silicon ARM64!
- **Root Cause:** On ARM64, a store followed by a load to a different address (`sleeping = 1; load(gen)` vs `gen = 1; load(sleeping)`) reorders freely without a `seq_cst` barrier (`dmb ish`). Similarly, returning from `waitForRun()` the instant `joinState` count hits 0 allows popping stack `DispatchRun` while the last worker is still inside `futexWakeAll32(r->joinState)`.
- **OrraMetal Structural Prevention:**
  1. Every two-variable parking handshake (`AllCoreTeam` `sleeping`/`gen`, `FutexBarrier` `waiters`/`epoch`, `Counter` `waiters`/`remaining`, `QBVH4::ReaderGuard` `readers[idx]`/`activeBuffer`) enforces paired **`std::memory_order_seq_cst`** barriers on both sides.
  2. `DispatchRun::joinState` enforces the **`kJoinWakingBit` (`0x40000000u`)** handshake: the caller spins while `(st & kJoinWakingBit) != 0` until the waking worker clears it after `futexWakeAll32` completes.
- **Regression Proof:** `ConcurrencyLocklessAuditTest.cpp` (100,000+ rapid futex sleep/wake & stack-lifetime stress iterations) and `PhysicsConcurrencyDeadlockAuditTest.cpp` (`QBVH4` concurrent query/refit/rebuild storm).

---

### Deadly Bug #5: Relaxed-Order Data Tearing on ARM64 Weak Memory (Chase-Lev, SPSC, Seqlocks)

- **Symptom:** Corrupted task pointers, garbled audio command structs, or NaN AABBs showing up exclusively on ARM64 under high core saturation (never reproduced under single-threaded debug runs).
- **Root Cause:** Writing payload data followed by a `memory_order_relaxed` index update allows ARM64 out-of-order stores to publish the new index *before* the payload reaches L2 coherency. Similarly, pre-C++20 `ChaseLevDeque` code using `fence(release) + store(relaxed)` violates C++20 P0982R1.
- **OrraMetal Structural Prevention:**
  - `ChaseLevDeque::push` uses direct **`bottom.store(b + 1, memory_order_release)`** (`stlr`) paired with `steal`'s **`bottom.load(memory_order_acquire)`** (`ldar`) + `seq_cst` fence.
  - `DynamicSpscCommandRing` & `TaggedBlockRing` pair `writeIdx.store(..., release)` / `writeIdx.load(acquire)` and `readIdx.store(..., release)` / `readIdx.load(acquire)`.
  - `QBVH4` bounds refits implement the exact Boehm C++20 seqlock (`seq` odd + `atomic_thread_fence(release)` + atomic `relaxed` float stores + `seq` even `release`, paired with reader `seq.load(acquire)` + atomic `relaxed` loads + `atomic_thread_fence(acquire)` + `seq.load(relaxed)`).
- **Regression Proof:** `ConcurrencyLocklessAuditTest.cpp` (Chase-Lev & Vyukov linearizability fuzzing) and `SubsystemsConcurrencyAuditTest.cpp` (1M+ SPSC audio command & 500k triple-buffer snapshot integrity tests).

---

### Deadly Bug #6: 3-Thread SPSC Index Corruption & Pointer/Slot ABA

- **Symptom:** Clicking/popping audio from stale voices, frozen audio stream decoders, or corrupted `JobHandle` `Counter` freelist cycles under rapid voice/task churn.
- **Root Cause:** Allowing a 3rd thread (Game thread) to call `reset()` on a 2-thread SPSC ring (I/O + RT), or building a lock-free Treiber freelist on raw indices/pointers without an ABA version counter.
- **OrraMetal Structural Prevention:**
  1. `AudioStreamPool::TaggedBlockRing` forbids Game-thread index resets completely; `StreamVoice::voiceCtrl` packs `(generation << 2) | state` and the RT consumer filters/discards stale generations via `tryPopForGeneration(expectedGen, out)`.
  2. `FixedObjectSlab<T, kCapacity>::freeHead` packs a **48-bit monotonic ABA tag** (`kTagStep = 1ull << 16`) with the 16-bit slot index — immune to ABA across $2^{48}$ (~281 trillion) allocations.
  3. `AcousticDoubleBuffer::state_` packs a **61-bit monotonic generation** + `kDirtyBit` + `middleIdx`.
- **Regression Proof:** `SubsystemsConcurrencyAuditTest.cpp` (3-thread Game+I/O+RT `AudioStreamPool` storm + 10,000 live `PartitionedConvolutionEngine` IR swaps + 0 RT allocations verified via global `operator new` hook).

---

### Deadly Bug #7: 128-Byte Apple Silicon False Sharing & XNU QoS Priority Inversion

- **Symptom:** Parallel scaling flattens or *slows down* above 4 threads; barrier latencies spike from 0.8 µs to 4,000 µs on macOS even when CPU utilization looks low.
- **Root Cause:**
  1. Padding shared atomics to 64 bytes (x86-64 habit) instead of Apple Silicon's **128-byte** cache-line size.
  2. Running all 18 workers at `QOS_CLASS_USER_INTERACTIVE` (XNU packs 18 threads onto 6 Super cores -> 3x oversubscription!), OR leaving the CLI main thread at `QOS_CLASS_DEFAULT` while workers run at `USER_INTERACTIVE` (caller starved at every barrier!).
  3. Spinning indefinitely without a Darwin futex fallback when XNU preempts a worker.
- **OrraMetal Structural Prevention:**
  1. `kAllCoreCacheLine = 128` (`jobs::cacheLine = 128`) applied to every contended atomic across `AllCoreRuntime.hpp`, `Jobs.hpp`, `ParallelSolver.hpp`, `XpbdSoftBodyCloth.hpp`, `EventBus.hpp`, `QBVH4.hpp`, and all audio rings.
  2. Cluster-stratified QoS: Caller (`workerId 0`) promoted via `promoteCallerQoS()` to `USER_INTERACTIVE`, workers `1..superThreadCount-1` -> `USER_INTERACTIVE`, workers `superThreadCount..totalThreads-1` -> `USER_INITIATED`, I/O thread -> `QOS_CLASS_UTILITY`.
  3. Calibrated `cntvct_el0` spin (`20 µs` barrier, `40 µs` join, `200 µs` worker) transitioning seamlessly into Darwin `os_sync_wait_on_address`.

---

## 11. Adversarial Audit Suite Verification Matrix

All concurrency invariants in this manual are validated continuously by three standalone C++20/Apple Silicon stress binaries:

| Audit Test Binary | Primary Subsystems Audited | Key Adversarial Scenarios Enforced |
| :--- | :--- | :--- |
| **`OrraMetal/tests/ConcurrencyLocklessAuditTest.cpp`** | `AllCoreRuntime.hpp`, `Jobs.hpp`, `SystemScheduler.hpp`, `EventBus.hpp`, `StaticTileBlob.hpp` | Lock-free `idleWorkerMask` Super-first preference; immediate per-worker self-release under stragglers & exceptions; `runWithBarrier` nested/contended deadlock immunity; `FutexBarrier` concurrent `abort()` vs last-arriver CAS; `kJoinWakingBit` 100k-iteration stack-UAF stress; P0982R1 `ChaseLevDeque` & Vyukov `InjectorQueue` linearizability; `FixedObjectSlab` ABA & throwing-ctor rollback; `jobs::parallelForNested` early-released worker harvesting; `SystemScheduler` conflict waves + NaN/overflow guards; `EventBus` 256-lane causal merge + TTAS spill; `SpatialRingStreamer` throwing `fetchBlob` & shutdown drain safety. |
| **`OrraMetal/tests/PhysicsConcurrencyDeadlockAuditTest.cpp`** | `ParallelSolver.hpp`, `XpbdSoftBodyCloth.hpp`, `QBVH4.hpp` | **512-body `ParallelPhysicsWorld::step()` nested inside a saturated `AllCoreTeam::run(18)`** (`active == 1`); dual concurrent 512-body worlds racing on partial sub-team leases (`1 < nw < 18`) verifying exact `waveCursor[0] = nw` and 100% bitwise `1T == 18T` parity; `XpbdSoftBodyClothSolver` Path A & Path B under nested saturation & `ActiveWaveBarrier::abort()`; `QBVH4` concurrent multi-reader queries + refit bounds seqlock + async rebuild `ReaderGuard` Dekker UAF & `updateEpoch` replay storm. |
| **`OrraMetal/tests/SubsystemsConcurrencyAuditTest.cpp`** | `MultiRadiusHpaNav.hpp`, `VolumetricNavOctree.hpp`, `CrowdAnimBatcher.hpp`, `PoseMatchedGetUpAndCrowd.hpp`, `TgsSoftCcdSolver.hpp`, `NeuralTextureCompression.hpp`, `SpatialAudioEngine.hpp`, `AudioStreamDecoder.hpp`, `HardwareRtAcoustics.hpp`, `PartitionedConvolutionAndVocalSynth.hpp`, `StreamingWorldDeltaStore.hpp` | `1T == 18T == Busy(active==1) == OverRequested(32)` bit-exact anti-dropped-work verification across Navigation, Crowd Animation, Ragdoll, TGS CCD, and NTC; 1M-command `DynamicSpscCommandRing` FIFO integrity; 3-thread Game+I/O+RT `AudioStreamPool` generation-tagging storm; 500,000 back-to-back `AcousticDoubleBuffer` wait-free publishes with 0 torn reads; 10,000 live `PartitionedConvolutionEngine` 3-bank IR crossfades with 0 NaNs & 0 RT allocs; `StreamingWorldDeltaStore` CoW + ticket-ordered monotonic FIFO generations `1..50` under live mutation. |

---

## 12. Deep Dive: Memory-Ordering Proof Ledger & Apple Silicon Cache-Line Budget

When auditing or extending lock-free code on Apple Silicon ARM64, every single cross-thread read/write pair must map to an explicit **happens-before chain** (`sequenced-before` + `synchronizes-with` / `seq_cst` total order $S$). The ledger below documents every synchronization edge across OrraMetal's core and subsystem concurrency primitives so engineers can verify edits without guessing.

### 12.1 Complete ARM64 Synchronization Edge Ledger

| Primitive & File | Producer / Releaser Side | Consumer / Acquirer Side | ARM64 Instruction Pair | Invariant Protected |
| :--- | :--- | :--- | :--- | :--- |
| **`AllCoreTeam::leaseWorkers`** (`AllCoreRuntime.hpp:482`) | `workerLoop`: `slot.run = nullptr;` -> `idleWorkerMask.fetch_or(bit, release)` | Next caller: `idleWorkerMask.CAS(avail, avail & ~grant, acq_rel, acquire)` | `ldsetal` / `casal` | New caller's writes to `slot.run` / `slot.localWorkerId` strictly happen-after previous worker cleared `slot.run` |
| **`AllCoreTeam` Dispatch Launch** (`AllCoreRuntime.hpp:668`) | Caller: write `slot.run`, `slot.localWorkerId`, clear `unlaunchedMask` -> `slot.gen.store(g+1, release)` | Worker: `slot.gen.load(acquire)` -> reads `slot.run` & `slot.localWorkerId` | `stlr` -> `ldar` | Zero torn `DispatchRun*` or stale `localWorkerId` reads |
| **`AllCoreTeam` Dekker Worker Wake** (`AllCoreRuntime.hpp:583,673`) | Caller: `slot.gen.store(release)` -> batched `fence(seq_cst)` -> `slot.sleeping.load(relaxed)` | Worker: `slot.sleeping.store(1, relaxed)` -> `fence(seq_cst)` -> `slot.gen.load(acquire)` | `dmb ish` <-> `dmb ish` | Eliminates Store-Buffering lost wakeups with 1 fence per wave |
| **`AllCoreTeam` Back-to-Back Wave Return** (`AllCoreRuntime.hpp:623,539,497`) | Worker: `idleWorkerMask.fetch_or(bit, release)` -> `joinState.CAS(..., acq_rel)` | Parent: `joinState.load(acquire)` observes `count == 0` | `ldsetl` -> `casal` -> `ldar` | Parent sees 100% of workers already back in `idleWorkerMask` upon return |
| **`AllCoreTeam` Stack-Lifetime Handshake** (`AllCoreRuntime.hpp:538,543,525`) | Last worker: `joinState.CAS(count=0 \| kJoinWakingBit, acq_rel)` -> `futexWakeAll32` -> `fetch_and(~kJoinWakingBit, release)` | Parent: spins while `(joinState.load(acquire) & kJoinWakingBit) != 0` | `casal` -> `ldclrl` -> `ldar` | Stack-allocated `DispatchRun` cannot be popped while worker accesses `r->joinState` |
| **`FutexBarrier::wait` & `abort`** (`AllCoreRuntime.hpp:336,358,380`) | Last arriver: `epoch.CAS(oldEpoch, target, seq_cst, acquire)` -> `waiters.load(seq_cst)`; Aborter: `epoch.fetch_or(kAbortBit, seq_cst)` -> `waiters.load(seq_cst)` | Waiter: `waiters.fetch_add(1, seq_cst)` -> `epoch.load(seq_cst)` -> `futexWait32` | `casal` / `ldsetal` <-> `ldaddal` | Preserves `kAbortBit` against concurrent last arrival; zero lost barrier wakes |
| **`ChaseLevDeque::push` / `steal`** (`Jobs.hpp:487,512-518`) | Owner: `buffer[b & mask].store(node, relaxed)` -> `bottom.store(b+1, release)` | Thief: `top.load(acquire)` -> `fence(seq_cst)` -> `bottom.load(acquire)` -> `top.CAS(t, t+1, seq_cst, relaxed)` | `stlr` -> `dmb ish` + `ldar` + `casal` | Exact C++20 P0982R1 compliance; publishes `TaskNode` before visibility |
| **`ChaseLevDeque::pop` (last item)** (`Jobs.hpp:494-501`) | Owner: `bottom.store(b, release)` -> `fence(seq_cst)` -> `top.load(relaxed)` -> if `t == b`: `top.CAS(t, t+1, seq_cst, relaxed)` | Thief: `top.load(acquire)` -> `fence(seq_cst)` -> `bottom.load(acquire)` | `stlr` + `dmb ish` <-> `dmb ish` | Guarantees at most one of owner/thief claims the last deque task |
| **`InjectorQueue` (Vyukov MPMC)** (`Jobs.hpp:563,578,583`) | Producer: `cell.data = node` -> `cell.seq.store(pos+1, release)` | Consumer: `cell.seq.load(acquire)` == `pos+1` -> read `cell.data` -> `cell.seq.store(pos+mask+1, release)` | `stlr` <-> `ldar` | Lock-free multi-producer slot publication and recycling |
| **`FixedObjectSlab` ABA Freelist** (`Jobs.hpp:312,339`) | `release`: `~T()` -> `nextFree[idx].store(headIdx, relaxed)` -> `freeHead.CAS(head, (tag+1)\|idx, acq_rel, acquire)` | `acquire`: `freeHead.load(acquire)` -> read `nextFree[idx]` -> `freeHead.CAS(head, (tag+1)\|next, acq_rel, acquire)` | `casal` (48-bit tag + 16-bit idx) | Immune to Treiber ABA across $2^{48}$ push/pops; 0 leaked slots on ctor throw |
| **`Scheduler::parkWorker` / `wakeOne`** (`Jobs.hpp:924-956`) | Enqueuer: publish task -> `fence(seq_cst)` -> `sleepingWorkers.load(relaxed)` -> `slot.parkState.exchange(2, acq_rel)` | Worker: `slot.parkState.store(1, relaxed)` -> `fence(seq_cst)` -> `hasWork()` -> `futexWait32(parkState, 1)` | `dmb ish` + `swpal` | Zero lost wakes across per-worker 128 B `WorkerSlot::parkState` |
| **`QBVH4::ReaderGuard` / `commitRebuild`** (`QBVH4.hpp:589,590`) | Writer: `activeBuffer.store(back, seq_cst)` -> spin until `readers[old].count.load(seq_cst) == 0` | Reader: `readers[idx].count.fetch_add(1, seq_cst)` -> `activeBuffer.load(seq_cst) == idx` | `stlr` + `dmb ish` <-> `ldaddal` | Closes ARM64 Store-Buffering buffer-swap UAF window |
| **`QBVH4` Bounds Seqlock** (`QBVH4.hpp`) | Writer: `seq.fetch_add(1, acq_rel)` (odd) -> `fence(release)` -> atomic float `relaxed` stores -> `seq.fetch_add(1, release)` (even) | Reader: `s1 = seq.load(acquire)` (retry odd) -> atomic float `relaxed` loads -> `fence(acquire)` -> verify `seq.load(relaxed) == s1` | `dmb ish` (release/acquire) | Exact Boehm C++20 seqlock preventing torn 6-float AABBs |
| **`DynamicSpscCommandRing` & `TaggedBlockRing`** (`SpatialAudioEngine.hpp`, `AudioStreamDecoder.hpp`) | Producer: write `slots[w & mask]` -> `writeIdx.store(w+1, release)` | Consumer: `writeIdx.load(acquire)` -> read `slots[r & mask]` -> `readIdx.store(r+1, release)` | `stlr` <-> `ldar` | Lock-free RT audio command & generation-tagged tail block streaming |
| **`AcousticDoubleBuffer` Triple Buffer** (`HardwareRtAcoustics.hpp:451,462,472`) | Producer: write `buffers_[writerIdx_]` -> `state_.CAS(cur, nextGen\|kDirtyBit\|writerIdx_, acq_rel, acquire)` | RT Reader: fast-path `state_.load(acquire)` (0 RMWs); dirty-path `state_.CAS(..., acq_rel, acquire)` | `casal` -> `ldar` | Strictly wait-free 3-buffer snapshot handoff; 0 torn reads |
| **`PartitionedConvolutionEngine::mailbox_`** (`PartitionedConvolutionAndVocalSynth.hpp:612-659`) | Non-RT: claim free bank, FFT-partition -> `mailbox_.CAS(..., acq_rel)` publish `pending` | RT: pop `pending` -> $C^1$ crossfade -> `mailbox_.fetch_or(1u << oldBank, release)` | `casal` / `ldsetl` | Lock-free 3-bank IR swap with 0 RT heap allocs & 0 clicks |
| **`SpatialRingStreamer` MPSC Stack** (`StaticTileBlob.hpp`) | I/O worker: `node->next = head` -> `readyHead.CAS(head, node, release, relaxed)` | Owner: `readyHead.exchange(nullptr, acq_rel)` -> reverse LIFO to FIFO | `casl` -> `swpal` | Lock-free multi-I/O completion handoff |

### 12.2 128-Byte Apple Silicon Cache-Line Budget & Sizing Diagram

```text
Memory Footprint of Core Lock-Free Coordination Structures (Apple Silicon 128 B Granule)
==================================================================================================
AllCoreTeam (18 cores):
  shutdownFlag   :  128 B  (Line A — read-mostly; cold except destructor)
  idleWorkerMask :  128 B  (Line B — hot 64-bit leasing/self-release CAS/fetch_or)
  slots[18]      : 2304 B  (18 x 128 B — each worker exclusively owns its own gen/sleeping line!)
  DispatchRun    :  384 B  (3 x 128 B stack frame: [metadata] | [joinState] | [failed/error])
  FutexBarrier   :  512 B  (4 x 128 B stack frame: [total/spin] | [arrived] | [epoch] | [waiters])

Jobs::Scheduler (18 cores, immortal BSS GlobalSlabs):
  WaveSlot       :  640 B  (5 x 128 B: [metadata] | [waveState] | [nextSlot] | [tailCursor] | [err])
  WorkerSlot[17] : 2176 B  (17 x 128 B isolated parkState futex lines)
  InjectorQueue  :  256 B header ([enqueuePos] | [dequeuePos]) + 4096 x 16 B = 64 KiB ring
  ChaseLevDeque  :  256 B header ([top] | [bottom]) + 1024 x 8 B = 8 KiB per worker
  Counter Slab   : 2048 x 128 B = 256 KiB (parallel nextFree[] avoids +124 B/slot padding!)
  TaskNode Slab  : 4096 x  72 B = 288 KiB (SmallTask == exact 64 B SBO)
  ContNode Slab  : 2048 x  80 B = 160 KiB

Audio RT Lock-Free Fabric:
  DynamicSpscCommandRing : 384 B header ([writeIdx] | [readIdx] | [slots])
  AcousticDoubleBuffer   : 384 B control ([state_] | [writerIdx_] | [readerIdx_]) + 3 pre-reserved snapshots
  PartitionedConv mailbox: 128 B control + 3 pre-allocated spectral IR banks
==================================================================================================
```

---

## 13. Detailed Walkthrough of Multi-Rate `SystemScheduler` & `EventBus` Parallel Wave Flow

To understand how `SystemScheduler`, `EventBus`, and `AllCoreTeam` compose during a single 60 Hz frame without locks or deadlocks, trace the exact execution timeline of a multi-domain tick:

```mermaid
sequenceDiagram
    autonumber
    participant Main as "Main Simulation Thread"
    participant Bus as "EventBus (256 Lock-Free Lanes)"
    participant Sched as "SystemScheduler (Conflict DAG)"
    participant Team as "AllCoreTeam (18 Cores)"
    participant Phys as "Rigid Physics Domain (120 Hz)"
    participant Anim as "Animation/IK Domain (120 Hz)"
    participant IO as "Async IO Lane (QOS_UTILITY)"

    Main->>Sched: "stepFrame(16.667 ms)"
    Sched->>Bus: "flushAndWake(currentTimeNs) -> Causal Merge-Sort 24B SortEntry"
    loop "Causal Time-Step Loop (nextNs <= targetTimeNs)"
        Sched->>Sched: "Partition due domains by O(D) writes & (reads | writes) conflict bitmask"
        Note over Sched: "Wave 0 has 2 conflict-free CPU domains (Physics + Anim) + 1 IO domain"
        Sched->>IO: "Dispatch IO domain asynchronously (guarded by RAII IoJoinGuard)"
        Sched->>Team: "parallelForDeterministic(cpuCount=2, ..., maxThreads=2)"
        Note over Team: "Leases ONLY 1 bg Super core (2 total active)! 16 cores stay in idleWorkerMask!"
        par "Worker 0 executes Physics Domain"
            Team->>Phys: "Run ParallelPhysicsWorld::step(512 bodies)"
            Phys->>Team: "runWithBarrier(18) -> leases ALL 16 remaining idle cores immediately!"
            Phys->>Bus: "publish() into thread_local LaneLease 512B RawStagingChunk (0 contention)"
            Phys-->>Team: "Physics finishes, all 16 cores self-release to idleWorkerMask!"
        and "Worker 1 executes Animation/IK Domain"
            Team->>Anim: "Run CrowdAnimBatcher::tick(1024 chars)"
            Anim->>Team: "run(18) -> harvests Physics's early-released cores via active-safe stealing!"
            Anim->>Bus: "publish() into own thread_local LaneLease (0 contention)"
            Anim-->>Team: "Anim finishes, self-releases Worker 1 to idleWorkerMask!"
        end
        Sched->>IO: "IoJoinGuard joins async IO lane before causal flush"
        Sched->>Sched: "Replay any WorkerSlot::error sequentially on main thread (0 races!)"
        Sched->>Bus: "flushAndWake(nextNs) -> deterministic causal delivery to next wave"
    end
    Sched->>Sched: "runPresentation(frameDtNs) for VariableFrame domains"
    Sched-->>Main: "Return AdvanceSummary"
```

### Key Takeaways From This Composition Timeline

1. **Zero Thread Oversubscription:** Even though `SystemScheduler` runs Physics and Animation in parallel *and* both Physics and Animation fan out across `AllCoreTeam`, there is **only one 18-thread pool** (`allCoreTeam()`). Total runnable CPU threads never exceed the 18 physical Apple Silicon cores!
2. **Dynamic Core Sharing Without Starvation:** Because `SystemScheduler` requests only `cpuCount` workers for the outer wave and every `AllCoreTeam` worker self-releases its bit into `idleWorkerMask` the instant its inner phase finishes, Physics and Animation smoothly share all 18 physical cores with zero idle gaps and zero deadlocks.
3. **Serialized Error & Causal Semantics:** Neither `errorHandler` nor `EventBus::flush()` is ever invoked concurrently from inside parallel waves. Errors are buffered in per-domain `alignas(128)` slots and dispatched in deterministic domain order after the wave joins, and `EventBus` merges all 256 thread-local staging lanes via exact 5-tuple causal ordering (`simTimeNs`, `sourceDomain`, `localOrder`, `target.index`, `target.generation`).

---

## 14. Additional Compilable Production Patterns

### 14.1 Pattern D: `active`-Safe Custom Dynamic Work-Stealing Kernel

Whenever an algorithm requires thread-local scratch contexts indexed by `workerId` (like `MultiRadiusHpaNav::workerContexts` or `CrowdAnimBatcher`), follow this exact `active`-safe template so partial leases (`active < requested`) and over-requests (`requested > maxThreads`) remain 100% bit-identical:

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"

#include <atomic>
#include <cstdint>
#include <vector>

struct PerWorkerScratch {
    alignas(engine::core::kAllCoreCacheLine) std::vector<uint32_t> openList{};
};

void runActiveSafeBatch(size_t itemCount,
                        std::vector<PerWorkerScratch>& workerScratch,
                        std::vector<uint32_t>& deterministicOut) {
    using namespace engine::core;
    deterministicOut.assign(itemCount, 0u);
    if (itemCount == 0u) {
        return;
    }

    auto& team = allCoreTeam();
    const uint32_t maxSlots = std::min<uint32_t>(team.maxThreads(), uint32_t(workerScratch.size()));
    const uint32_t requested = std::min<uint32_t>(maxSlots, uint32_t(itemCount));

    alignas(kAllCoreCacheLine) std::atomic<size_t> nextItem{ 0u };

    team.run(requested, [&](uint32_t workerId, uint32_t active) {
        // Guard against BOTH runtime active count AND scratch array size:
        if (workerId >= active || workerId >= workerScratch.size()) {
            return;
        }
        auto& scratch = workerScratch[workerId];

        // Dynamic stealing guarantees 100% of [0..itemCount) finishes whether active == 1 or active == 18!
        for (;;) {
            const size_t idx = nextItem.fetch_add(1u, std::memory_order_relaxed);
            if (idx >= itemCount) {
                break;
            }
            scratch.openList.clear();
            scratch.openList.push_back(uint32_t(idx));
            // Writing strictly to disjoint index `idx` guarantees 1T == 18T bitwise determinism!
            deterministicOut[idx] = scratch.openList[0] * 3u + 1u;
        }
    });
}
```

### 14.2 Pattern E: Multi-Wave Graph-Colored Solver Using `AllCoreTeam::dispatchWaves`

For algorithms whose work partitions into $W$ barrier-separated independent color waves (such as XPBD constraints, cloth bending, or finite-element mesh coloring), `dispatchWaves()` eliminates all manual barrier, cursor, and abort boilerplate in 6 lines:

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"

#include <array>
#include <cstdint>

void solveColoredConstraints(const std::array<uint32_t, 4>& colorOffsets,
                             const std::array<uint32_t, 4>& colorCounts,
                             auto&& solveOneConstraint) {
    // Executes all 4 waves inside ONE AllCoreTeam launch using ping-pong 128 B
    // AlignedCursor[2] + auto-sized abort-safe FutexBarrier (0 heap allocations!).
    engine::core::allCoreTeam().dispatchWaves(
        uint32_t(colorCounts.size()),
        colorCounts.data(),
        [&](uint32_t waveIdx, uint32_t taskIdx, uint32_t /*workerId*/) {
            const uint32_t constraintIndex = colorOffsets[waveIdx] + taskIdx;
            solveOneConstraint(constraintIndex);
        });
}
```

### 14.3 Pattern F: Lock-Free Real-Time Producer-to-Consumer Snapshot Handoff

Modeled directly on `HardwareRtAcoustics.hpp`'s `AcousticDoubleBuffer` and `SpatialAudioEngine.hpp`'s `DynamicSpscCommandRing`, use this two-rule checklist before shipping any new audio or telemetry handoff:

1. **Command Stream (every event must be delivered in FIFO order):** Use `DynamicSpscCommandRing<T>` (`static_assert(std::is_trivially_copyable_v<T>)`). If a 3rd thread (e.g., Game thread) can cancel/restart streams while I/O pushes and RT pops, **never** reset `writeIdx`/`readIdx` from the 3rd thread — pack a monotonic generation into a control word and discard stale generations on the RT consumer (exact `AudioStreamPool::TaggedBlockRing` pattern).
2. **State Snapshot (RT thread always wants only the latest coherent frame):** Use a 3-slot wait-free triple buffer (`state_` packing `(generation << 3) | (kDirtyBit << 2) | middleIndex`). Pre-allocate maximum capacity in all 3 buffers during `initialize()` so `publish()` and `readFrontBuffer()` execute **0 heap allocations** and the steady-state RT fast path executes **1 `acquire` load and 0 RMWs**.

### 14.4 Pattern G: Explicit Startup Profile Configuration via `StartupService.hpp`

When an application host loads `AllCoreRuntimeConfig` or `JobsConfig` from mirrored JSON (with overrides or presets applied) and wants the global engine pools to inherit those exact parameters:

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/ConfigBootstrap.hpp"
#include "Engine/Core/Jobs.hpp"

void configureProcessPoolsAtStartup(engine::core::ConfigRegistry& registry) {
    // 1. Load mirrored configs (with 4-layer overrides / PresetLibrary already applied)
    const auto allCoreCfg = engine::core::loadConfigOrThrow<engine::core::AllCoreRuntimeConfig>(registry);
    const auto jobsCfg    = engine::core::loadConfigOrThrow<engine::jobs::JobsConfig>(registry);

    // 2. Construct process-wide pools ONCE with explicit host profiles:
    auto& team  = engine::core::allCoreTeam(&allCoreCfg);
    auto& sched = engine::jobs::globalScheduler(&jobsCfg);

    (void)team;
    (void)sched;
    // NOTE: Passing a DIFFERENT AllCoreRuntimeConfig* later throws std::logic_error loudly!
    // Passing nullptr later safely returns the already-configured immutable instance.
}
```

---

## 15. Pre-Merge Concurrency Code-Review Checklist

Before landing any new parallel loop, lock-free container, or audio/physics/streaming subsystem in OrraMetal, verify every box below:

- [ ] **No Pre-Sized Barriers:** Does any barrier assume `requestedThreads` will all be granted? Replace with `AllCoreTeam::runWithBarrier()` or `dispatchWaves()`, or pass runtime `active` into `wait(active, epoch)` with an RAII `AbortGuard`.
- [ ] **No `requested`-Based Work Slicing:** Does every `AllCoreTeam::run(req, [&](id, active){...})` slice strictly by `active` (or use atomic stealing / `parallelForDeterministic` / `parallelForRangesDynamic`) and behave bit-identically when `active == 1` and when `req == 32`?
- [ ] **Exception Safety Under Barriers & Async Tasks:** If a worker throws mid-wave, does the barrier abort immediately (`kAbortBit` preserved via CAS) and do all workers self-release back to `idleWorkerMask`? Do async `submitIO` tasks catch exceptions so in-flight sets never leak?
- [ ] **ARM64 Weak-Memory Completeness:** Are all payload writes published with `memory_order_release` (`stlr`) and read after `memory_order_acquire` (`ldar`)? Do all two-variable sleep/wake or reader-drain handshakes use paired `memory_order_seq_cst` (`dmb ish`)?
- [ ] **128-Byte Cache-Line Isolation:** Is every contended atomic padded with `alignas(128)` (`kAllCoreCacheLine`), never `alignas(64)`?
- [ ] **Zero RT / Hot-Path Heap Allocations:** Are all scratch buffers, ring slots, and triple-buffer snapshots pre-allocated at `initialize()`, with zero `malloc`/`operator new` calls on steady-state simulation or RT audio threads?
- [ ] **No Competing Thread Pools:** Does the subsystem reuse `engine::core::allCoreTeam()` / `engine::jobs::globalScheduler()` instead of spawning raw `std::thread` pools that oversubscribe the 18 Apple Silicon cores?
- [ ] **Adversarial Stress Coverage:** Has the change been exercised under busy-pool nesting (`active == 1`), dual-instance contention (`1 < active < 18`), over-request (`requested = 32`), worker exceptions, and `1T == 18T` bitwise determinism checks?

---

## 16. Complete Public API Reference Matrix (`AllCoreRuntime.hpp` & `Jobs.hpp`)

To serve as a self-contained engineering desktop reference, the tables below catalog every public type, constant, and method across OrraMetal's two primary concurrency headers.

### 16.1 `engine::core` Concurrency Primitives (`Engine/Core/AllCoreRuntime.hpp`)

| Symbol | Signature / Value | Thread-Safety & Allocation Guarantee |
| :--- | :--- | :--- |
| `kAllCoreCacheLine` | `inline constexpr size_t = 128u` | Apple Silicon L1/L2 coherency granule |
| `ExecutionTier` | `enum class : uint8_t { Auto = 0, SuperCluster = 1, AllCores = 2 }` | `Auto` maps to all physical cores (`AllCoreTeam::resolveThreads`), or Super cluster for small waves in `jobs::parallelFor` |
| `cpuPause()` | `inline void cpuPause() noexcept` | ARM64 `yield` (`asm volatile("yield" ::: "memory")`), x86-64 `pause`, fallback `std::this_thread::yield()` |
| `readHardwareCounter()` | `inline uint64_t readHardwareCounter() noexcept` | ARM64 `mrs %0, cntvct_el0` (0 syscalls, ~24 MHz on Apple Silicon) |
| `hardwareCounterFreqHz()` | `inline uint64_t hardwareCounterFreqHz() noexcept` | Cached `mrs %0, cntfrq_el0` (`24,000,000` Hz fallback) |
| `microsecondsToTicks(us)` | `inline uint64_t microsecondsToTicks(uint64_t us) noexcept` | Exact hardware tick conversion (`0` if `us == 0`, else `max(1, freq * us / 1e6)`) |
| `cpuTopology()` | `inline const CpuTopology& cpuTopology() noexcept` | Cached once via `sysctlbyname`: `totalCores`, `superCores`, `perfCores`, `cacheLineBytes`, `superL1DBytes`, `perfL1DBytes`, `superL2Bytes`, `perfL2Bytes`, `counterFreqHz`, `hasDarwinFutex`, `isHeterogeneous()` |
| `FutexBarrier` | `alignas(128)` 512 B (`kAbortBit = 0x80000000u`, `kEpochMask = 0x7FFFFFFFu`) | `reset(actualN [, spinUs])`, `participantCount()`, `isAborted()`, `abort()` (wait-free idempotent), `wait(uint32_t& localEpoch) -> bool` |
| `AllCoreTeam::kMaxTeamThreads` | `static constexpr uint32_t = 32u` | Default max threads (`kMaxMaskThreads = 64u` internal 64-bit bitmask ceiling) |
| `AllCoreTeam::topology()` | `const CpuTopology& topology() const noexcept` | Read-only hardware geometry |
| `AllCoreTeam::maxThreads()` / `superThreads()` / `perfThreads()` | `uint32_t ...() const noexcept` | Active cluster thread counts (`18` / `6` / `12` on M5 Max) |
| `AllCoreTeam::idleWorkers()` | `uint32_t idleWorkers() const noexcept` | Instantaneous `popcount(idleWorkerMask.load(relaxed))` telemetry |
| `AllCoreTeam::resolveThreads(req, tier)` | `uint32_t resolveThreads(uint32_t, ExecutionTier = Auto) const noexcept` | Clamps `req > 0` to `[1..totalThreads]`; when `req == 0` picks `superThreadCount` (`SuperCluster`) or `totalThreads` (`Auto`/`AllCores`) |
| `AllCoreTeam::run(req, fn)` | `void run(uint32_t, Fn&&)` invoking `fn(uint32_t workerId, uint32_t actualActive)` | **0 heap allocs**; lock-free sub-team leasing; Super cores leased first; immediate per-worker self-release; rethrows first exception |
| `AllCoreTeam::runFlexible(req, fn)` | `void runFlexible(uint32_t, Fn&&)` | Alias for `run()` |
| `AllCoreTeam::runWithBarrier(req, fn, spinUsOverride)` | `void runWithBarrier(uint32_t, Fn&&, uint64_t = 0)` invoking `fn(workerId, active, FutexBarrier&)` | **0 heap allocs**; sizes `FutexBarrier` to exact granted `active` BEFORE launch; auto-calls `barrier.abort()` on any worker/caller throw |
| `AllCoreTeam::parallelForRangesDynamic` | `void parallelForRangesDynamic(size_t count, size_t minChunk, Fn&& fn, uint32_t maxThreads = 0, ExecutionTier = AllCores)` | Guided chunk stealing `fn(start, end, workerId)`; Super cores absorb ~1.4x more chunks automatically |
| `AllCoreTeam::parallelForDynamic` | `void parallelForDynamic(size_t count, size_t minChunk, Fn&& fn, uint32_t maxThreads = 0, ExecutionTier = AllCores)` | Element wrapper `fn(size_t i)` over `parallelForRangesDynamic` |
| `AllCoreTeam::parallelForDeterministic` | `void parallelForDeterministic(size_t numTasks, Fn&& fn, uint32_t maxThreads = 0, ExecutionTier = AllCores)` | Atomic 1-task stealing `fn(size_t taskIdx)`; **100% bitwise identical `1T == 18T`** for disjoint output slots |
| `AllCoreTeam::dispatchWaves` | `void dispatchWaves(uint32_t numWaves, const uint32_t* waveTaskCounts, Fn&& fn, uint32_t maxThreads = 0, ExecutionTier = AllCores)` | Single-launch ping-pong `AlignedCursor[2]` + `runWithBarrier`; invokes `fn(waveIdx, taskIdx, workerId)` |
| `allCoreTeam(startup)` | `inline AllCoreTeam& allCoreTeam(const AllCoreRuntimeConfig* startup = nullptr)` | Process-wide `startupService<AllCoreTeam>(startup)`; throws `std::logic_error` on mismatched reconfiguration |

### 16.2 `engine::jobs` Task DAG & Nested Parallel-For API (`Engine/Core/Jobs.hpp`)

| Symbol | Signature / Value | Thread-Safety & Allocation Guarantee |
| :--- | :--- | :--- |
| `cacheLine` | `inline constexpr size_t = 128` | Apple Silicon cache line |
| `kExternalWorker` / `kMaxWaveSlotWorkers` | `-1` / `4095u` | Sentinel for non-team threads / 12-bit `WaveSlot` worker limit |
| `StopSource` & `StopToken` | `alignas(128) atomic<bool> flag` | Cooperative cancellation (`requestStop()` release, `stopped()` acquire); `token() const&& = delete` prevents dangling temporaries! |
| `JobHandle` | 8-byte intrusive smart handle (`static_assert(sizeof == sizeof(void*))`) | Backed by immortal BSS `FixedObjectSlab<Counter, 2048>` (zero `make_shared`) |
| `Scheduler::submit(fn)` | `JobHandle submit(Fn&&)` | Enqueues into own `ChaseLevDeque` (worker) or Vyukov `InjectorQueue` (external) |
| `Scheduler::after(dep, fn)` | `JobHandle after(const JobHandle&, Fn&&)` | Lock-free Treiber continuation attach on `Counter::contHead`; immediate enqueue if `dep` already done |
| `Scheduler::whenAll(deps)` | `JobHandle whenAll(std::span<const JobHandle>)` | Zero-alloc fan-in counter across arbitrary handles |
| `Scheduler::submitIO(fn)` | `JobHandle submitIO(Fn&&)` | Executes on dedicated `QOS_CLASS_UTILITY` I/O lane |
| `Scheduler::wait(h)` | `void wait(const JobHandle&)` | Nested work-helping loop + Dekker `Counter::remaining` futex (`worker_wait_timeout_us` for own workers); rethrows captured exception |
| `globalScheduler(startup)` | `inline Scheduler& globalScheduler(const JobsConfig* startup = nullptr)` | Process-wide `startupService<Scheduler>(startup)` |
| `currentWorkerIndex()` | `inline int currentWorkerIndex() noexcept` | Dense `0..active-1` inside `parallelFor*`, or `kExternalWorker` (`-1`) outside |
| `parallelFor(count, grain, fn [, token])` | `bool parallelFor(...)` | Delegates to `allCoreTeam()`; Super-cluster locality for `totalSlices <= superMax * 6`; inline when `depth > 0` |
| `parallelForNested(count, grain, fn [, token])` | `bool parallelForNested(...)` | Recursive parallel fan-out up to `kMaxNestedParallelForDepth = 8u`; harvests early-released sibling workers immediately |

---

## 17. QBVH4 Dual-Layer Spatial Concurrency State Machine

Because `QBVH4::QuadTree4` (`Engine/Physics/Collision/QBVH4.hpp`) sits on the hottest read path of physics broadphase, raycasting, AI line-of-sight, and acoustic occlusion, its double-buffered concurrent reader/writer protocol warrants an explicit state diagram showing how **zero-stall reads** coexist with live AABB refits and background Morton-tree rebuilds:

```mermaid
stateDiagram-v2
    [*] --> Buffer0Active : "activeBuffer = 0; readers[0] = 0, readers[1] = 0"

    state Buffer0Active {
        [*] --> ConcurrentQueries0 : "ReaderGuard: readers[0]++ (seq_cst), verify activeBuffer==0 (seq_cst)"
        ConcurrentQueries0 --> ConcurrentQueries0 : "4-wide NEON traversal + Boehm seqlock tryReadBounds() (0 locks!)"
        ConcurrentQueries0 --> LiveRefit0 : "updateBounds(): seq odd (acq_rel) -> fence(release) -> atomic bounds -> seq even + atomicExpandMin/Max upwards + stamp updateEpoch"
        LiveRefit0 --> ConcurrentQueries0 : "Seqlock even -> readers observe exact coherent AABB"
    }

    Buffer0Active --> BackgroundBuildOn1 : "beginRebuild() snapshots entries into back buffers[1] (readers[0] uninterrupted!)"
    BackgroundBuildOn1 --> ReplayUpdatesOn1 : "commitRebuild(): replays any updateBounds() with updateEpoch > buildEpoch onto buffers[1]"
    ReplayUpdatesOn1 --> AtomicSwapTo1 : "activeBuffer.store(1, seq_cst)"
    AtomicSwapTo1 --> DrainOldReaders0 : "Spin until readers[0].count.load(seq_cst) == 0 (Dekker closes ARM64 SB UAF window!)"
    DrainOldReaders0 --> Buffer1Active : "buffers[0] now 100% quiescent & safe for next rebuild!"

    state Buffer1Active {
        [*] --> ConcurrentQueries1 : "ReaderGuard: readers[1]++ (seq_cst), verify activeBuffer==1 (seq_cst)"
        ConcurrentQueries1 --> ConcurrentQueries1 : "New queries hit fresh tight Morton QBVH4 in buffers[1]"
    }

    Buffer1Active --> Buffer0Active : "Symmetric next rebuild swaps activeBuffer 1 -> 0 & drains readers[1]"
```

### Why `Node4` Fits Exactly One Apple Silicon Cache Line (`sizeof(Node4) == 128 B`)

Inspecting `QBVH4.hpp` lines 286–298 reveals how lock-free atomic bounds expansion coexists with 4-wide ARM64 NEON SIMD without splitting a node across two cache lines:

```text
struct alignas(128) Node4  (Exact 128 Bytes = 1 Apple Silicon L1/L2 Cache Line)
  Offset   0.. 15 : std::atomic<float>    minX[4]      (16 B -> vld1q_f32 NEON lane)
  Offset  16.. 31 : std::atomic<float>    minY[4]      (16 B)
  Offset  32.. 47 : std::atomic<float>    minZ[4]      (16 B)
  Offset  48.. 63 : std::atomic<float>    maxX[4]      (16 B)
  Offset  64.. 79 : std::atomic<float>    maxY[4]      (16 B)
  Offset  80.. 95 : std::atomic<float>    maxZ[4]      (16 B)
  Offset  96..111 : int32_t               child[4]     (16 B: >=0 node, <0 leaf, INT32_MIN empty)
  Offset 112..127 : std::atomic<uint32_t> layerMask[4] (16 B: bitmask culling via vld1q_u32)
  -----------------------------------------------------------------------------------------------
  Total Size      : 128 Bytes (0 wasted padding, 1 cache-line fetch per 4-child BVH descent!)
```

Upward parent expansion (`expandUpwards`) updates parent `minX..maxZ` monotonically using lock-free CAS loops (`atomicExpandMin` / `atomicExpandMax` with `memory_order_release` on success), ensuring an expanding bounding box can **never** shrink or miss a moving collider during concurrent queries.

---

## 18. Audio & Persistence Lock-Free State Transitions

### 18.1 `AudioStreamPool::StreamVoice` 3-Thread Generation Lifecycle (`AudioStreamDecoder.hpp`)

```mermaid
stateDiagram-v2
    [*] --> Free : "voiceCtrl = (gen=0 << 2) | kVoiceFree (0)"

    Free --> Initializing : "Game thread CAS: (gen << 2) | kVoiceFree -> ((gen+1) << 2) | kVoiceInitializing (acq_rel)"
    Initializing --> Active : "Game thread writes asset/gain/looping, stores ((gen+1) << 2) | kVoiceActive (release)"

    state Active {
        [*] --> Streaming : "I/O thread pushes TaggedSlot{blk, gen} via tailRing.tryPush() (writeIdx_ owner)"
        Streaming --> Rendering : "RT audio thread pops matching gen via tryPopForGeneration(gen) (readIdx_ owner; discards older gens!)"
        Rendering --> Streaming : "Loop until EOF or Game thread stops voice"
    }

    Active --> Free : "Game thread stopVoice() OR RT thread natural EOF CAS: (gen << 2) | kVoiceActive -> ((gen+1) << 2) | kVoiceFree (acq_rel)"
    Note right of Active : "Game thread NEVER resets tailRing writeIdx_/readIdx_! Stale blocks with old gen are skipped automatically by RT consumer."
```

### 18.2 `AcousticDoubleBuffer` Wait-Free Triple-Buffer Slot Permutation (`HardwareRtAcoustics.hpp`)

| Step | Event | `writerIdx_` (Producer Only) | `middleIdx` (Inside `state_`) | `kDirtyBit` | `readerIdx_` (RT Only) | `generation` |
| :---: | :--- | :---: | :---: | :---: | :---: | :---: |
| **0** | Initial quiescent state | `2` | `1` | `0` | `0` | `0` |
| **1** | RT calls `readFrontBuffer()` (fast path: 1 `acquire` load, **0 RMWs**) | `2` | `1` | `0` | `0` | `0` |
| **2** | Producer finishes RT ray-trace into `buffers_[2]`, calls `publish()` (`CAS acq_rel`) | `1` | `2` | `1` | `0` | `1` |
| **3** | Producer immediately finishes a faster snapshot into `buffers_[1]`, calls `publish()` again while RT is still reading `buffers_[0]`! | `2` | `1` | `1` | `0` | `2` |
| **4** | RT calls `readFrontBuffer()` (`kDirtyBit == 1` -> `CAS acq_rel` swaps `0 <-> 1`, clears dirty) | `2` | `0` | `0` | `1` | `2` |
| **5** | RT reads `buffers_[1]` (complete gen 2 snapshot, **0 torn reads**!) while Producer safely writes gen 3 into `buffers_[2]` | `2` | `0` | `0` | `1` | `2` |

Notice step 3: even if the GPU readback producer publishes **ten times faster** than the RT audio callback consumes, `writerIdx_` and `middleIdx` simply ping-pong (`1 <-> 2`) without **ever** touching `buffers_[readerIdx_]` (`0`). The RT audio thread never blocks, never retries infinitely, and never observes a half-written reflection tap.

---

## 19. Operational Diagnostics & Telemetry Counters for Live Profiling

When diagnosing frame-time spikes or verifying full 18-core utilization on Apple Silicon, inspect these exact zero-overhead telemetry points exposed by OrraMetal's concurrency headers:

| Telemetry Query / Field | Header | Healthy M5 Max Target | What an Anomaly Indicates |
| :--- | :--- | :--- | :--- |
| `allCoreTeam().idleWorkers()` | `AllCoreRuntime.hpp` | `17` when quiescent; `0..16` during active waves | Persistently `< 17` after quiescent frame boundary indicates a stuck worker or hung user callback inside `run()` (impossible for `AllCoreTeam` itself because workers self-release even on exception) |
| `allCoreTeam().topology()` | `AllCoreRuntime.hpp` | `totalCores == 18`, `superCores == 6`, `perfCores == 12`, `cacheLineBytes == 128`, `hasDarwinFutex == true` | `hasDarwinFutex == false` means build targeted `< macOS 14.4` and fell back to `std::atomic::wait` |
| `SpatialAudioEngine` `DynamicSpscCommandRing::pendingApprox()` | `SpatialAudioEngine.hpp` | `< 10%` of `capacity()` | Approaching `capacity()` indicates RT audio callback is stalled or simulation thread is flooding impacts faster than 48 kHz render blocks drain |
| `AcousticDoubleBuffer::publishedGeneration()` | `HardwareRtAcoustics.hpp` | Monotonic increment at acoustic ray-trace cadence | Flat value indicates GPU acoustic readback stalled; jumping > 1 per RT block is completely safe (wait-free triple buffer drops superseded frames cleanly) |
| `EventChannel::droppedCount` | `EventBus.hpp` | `0` | Non-zero indicates staging overflow (`EventError::StagingOverflow`); raise `default_ring_capacity` or `max_overflow_slabs` in `event_bus_config.json` |
| `SpatialRingStreamer::pendingCount()` | `StaticTileBlob.hpp` | Bounded by ring tile count; `0` after `drain()` | Growing monotonically indicates `update()` is not being called to harvest `readyHead` |
| `SystemScheduler::AdvanceSummary` | `SystemScheduler.hpp` | Catch-up steps `<= default_max_catch_up_steps` (`4`), `0` domain errors | Spiraling catch-up indicates frame `dt` exceeds simulation budget; inspect per-domain EWMA telemetry (`setTelemetryEnabled(true)`) |

---

## 20. Quick-Reference Index of Audited Concurrency Source Files

Every file below has been directly audited against the invariants in this manual and verified by the three concurrency audit test suites:

| Subsystem Category | Verified Engine Header Path | Core Lock-Free / Anti-Deadlock Mechanism |
| :--- | :--- | :--- |
| **All-Core Runtime** | `OrraMetal/Engine/Core/AllCoreRuntime.hpp` | 64-bit `idleWorkerMask` Super-first leasing, immediate per-worker self-release (normal + throw), `kJoinWakingBit`, batched Dekker `seq_cst` wake, `FutexBarrier` (`kAbortBit` CAS) & `runWithBarrier`, `dispatchWaves` |
| **Task DAG & Slabs** | `OrraMetal/Engine/Core/Jobs.hpp` | ARM64 P0982R1 `ChaseLevDeque`, Vyukov MPMC `InjectorQueue`, 48-bit ABA `FixedObjectSlab`, 64-bit `WaveSlot`, nested work-helping `wait()`, `jobs::parallelForNested` (`depth <= 8`) |
| **Startup Singleton Guard** | `OrraMetal/Engine/Core/StartupService.hpp` | Immutable host-profile process pool startup (`startupService` / `startupSettings`) |
| **Multi-Rate Scheduler** | `OrraMetal/Engine/Core/SystemScheduler.hpp` | O(D) conflict-bitmask waves, `parallelForDeterministic(cpuCount)`, RAII `IoJoinGuard`, NaN/Inf/overflow guards |
| **Causal Event Bus** | `OrraMetal/Engine/Core/EventBus.hpp` | 256-slot `LanePool` (`4 x 64` `MaskWord`), 512 B chunks, ARM64 TTAS `spillLock`, 24 B `SortEntry` zero-alloc merge sort |
| **Tile Streamer** | `OrraMetal/Engine/Core/StaticTileBlob.hpp` | Lock-free MPSC Treiber stack (`readyHead`), LIFO->FIFO owner reversal, `shuttingDown` & exception-catching `fetchBlob` |
| **Rigid Physics Solver** | `OrraMetal/Engine/Physics/Rigid/ParallelSolver.hpp` | `AllCoreTeam::runWithBarrier` (`core::FutexBarrier` auto-sized to granted `nw` + auto-abort) at all 3 barrier sites, runtime `nw` `waveCursor[0]` init, 128 B `AlignedBuffer` |
| **XPBD Soft Body & Cloth** | `OrraMetal/Engine/Physics/Frontier/XpbdSoftBodyCloth.hpp` | Path A barrier-free LPT islands (`parallelForDeterministic`) + Path B graph-colored `ActiveWaveBarrier` (`AbortGuard`, exact `active`) |
| **TGS Soft CCD Solver** | `OrraMetal/Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp` | `parallelForRangesDynamic` & `parallelForDeterministic` (`active`-independent completion) |
| **4-Wide SIMD QBVH4** | `OrraMetal/Engine/Physics/Collision/QBVH4.hpp` | 128 B `Node4`, ARM64 Dekker `ReaderGuard` (`seq_cst`), Boehm C++20 bounds seqlock, `updateEpoch` replay |
| **Navigation (HPA & 3D Octree)** | `OrraMetal/Engine/Navigation/Frontier/MultiRadiusHpaNav.hpp`, `VolumetricNavOctree.hpp` | `active`-guarded atomic `nextReq.fetch_add(1)` work stealing |
| **Crowd Animation & Ragdoll** | `OrraMetal/Engine/Animation/Frontier/CrowdAnimBatcher.hpp`, `Physics/Ragdoll/Frontier/PoseMatchedGetUpAndCrowd.hpp` | `active == numSlices` fast path + `nextSlice`/`nextIdx` stealing fallback (`1T == 18T == Busy(1) == 32T`) |
| **Neural Texture Compression** | `OrraMetal/Engine/Render/Neural/NeuralTextureCompression.hpp` | Dynamic `active` (`18 <-> 1`) gradient accumulation safety |
| **Real-Time Spatial & Stream Audio** | `OrraMetal/Engine/Audio/SpatialAudioEngine.hpp`, `AudioStreamDecoder.hpp` | `DynamicSpscCommandRing`, `DynamicWaitFreeBlockRing`, 3-thread generation-tagged `AudioStreamPool::TaggedBlockRing` + `voiceCtrl` |
| **Frontier RT Acoustics & Conv** | `OrraMetal/Engine/Audio/Frontier/HardwareRtAcoustics.hpp`, `PartitionedConvolutionAndVocalSynth.hpp` | Wait-free 3-slot `AcousticDoubleBuffer` (`state_` gen+dirty+mid), lock-free 3-bank `mailbox_` $C^1$ IR crossfade |
| **Async Open-World Persistence** | `OrraMetal/Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp` | `< 50 us` immutable CoW pages + ticket-ordered monotonic FIFO background commits |

---

## 21. Deep Dive: Hybrid Static-Prefix + Dynamic-Tail Wave Scheduling (`Jobs.hpp`) & Lock-Free Union-Find Island Decomposition (`ParallelSolver.hpp`)

Two subtle load-balancing techniques power OrraMetal's near-linear 18-core scaling across heterogeneous 6-Super + 12-Performance Apple Silicon clusters while maintaining 0 heap allocations and 100% deterministic outputs.

### 21.1 Hybrid 75% Static-Prefix + 25% Dynamic-Tail Slicing (`parallelForAllCore`, `Jobs.hpp:700-776`)

Pure static slicing (`N / 18` per worker) suffers severe tail skew on heterogeneous silicon because the 6 Super cores finish ~1.4x faster than the 12 Performance cores and sit idle waiting for the slowest Perf core. Conversely, pure 1-item atomic stealing (`fetch_add(1)` per element) hammers L2 coherency lines when `N` is large and each item is cheap.

`jobs::detail::parallelForAllCore` solves both in a single cache-line-friendly two-stage algorithm:

```text
Range [0 ..................................................................... count)
      |<---------------- staticEnd (75% of slices if grain >= 4) ------------->|<-- Tail (25%) -->|
      +--------+--------+--------+-----+--------+--------+---------------------+----+----+----+---+
      | Slot 0 | Slot 1 | Slot 2 | ... |Slot w-2|Slot w-1|  tailCursor += grain (dynamic steal!)  |
      +--------+--------+--------+-----+--------+--------+---------------------+----+----+----+---+
      ^        ^
      |        +-- Background workers claim via `nextSlot.fetch_add(1, relaxed)` (1 atomic / worker!)
      +-- Caller (workerId == 0) starts Slot 0 IMMEDIATELY with 0 atomic contention!
```

- **Stage 1 (Static Prefix `[0, staticEnd)`):** Partitioned into `w = active` balanced chunks (`base = staticEnd / w`, `rem = staticEnd % w`). Worker 0 (the caller) begins `Slot 0` immediately with **zero** atomic traffic while background workers wake and claim `Slots 1..w-1` via a single `nextSlot.fetch_add(1u, relaxed)`.
- **Stage 2 (Dynamic Tail `[staticEnd, count)`):** Whichever Super cores finish their static slot first immediately roll into `tailCursor.fetch_add(grain, relaxed)` and absorb the remaining 25% tail — erasing heterogeneous Super-vs-Perf skew while cutting atomic contention by >90%!
- **Early-Exit Cancellation & Exception Propagation:** Both loops check `failed.load(relaxed)` and `token.stopped()` (every 8 iterations inside `runRange` via `(i & 7u) == 0u`), unwinding the entire team cleanly on `StopSource::requestStop()` or the first thrown exception.

### 21.2 128-Byte Cache-Line-Aligned Partitioning in XPBD Cloth (`XpbdSoftBodyCloth.hpp:1646-1658`)

In `XpbdSoftBodyClothSolver::step()` Path B (single large graph-colored textile/muscle mesh), particle positions (`posX_`, `posY_`, `posZ_`) are stored in SoA `float` arrays. Slicing particles arbitrarily by `nP / effectiveActive` risks splitting a 128-byte cache line (32 `float`s) across two adjacent workers — causing severe false sharing during prediction/integration passes!

OrraMetal aligns every particle slice boundary to **32 floats = exact 128 bytes**:

```cpp
// 32 floats * 4 B/float = 128 bytes (1 Apple Silicon L1/L2 cache line!)
const size_t pBlocks = (nP + 31u) >> 5u;
const size_t pStart  = std::min(nP, ((pBlocks * workerId) / effectiveActive) << 5u);
const size_t pEnd    = std::min(nP, ((pBlocks * (workerId + 1u)) / effectiveActive) << 5u);
```

Combined with greedy 64-bit bitmask graph coloring (`colorAndReorder`), zero particles are shared between two constraints within the same color wave, and zero 128-byte particle cache lines straddle two worker integration slices.

### 21.3 Lock-Free Union-Find & SpatialSubdomainSplitter Determinism (`ParallelSolver.hpp`)

Achieving **100% bitwise `1T == 4T == 6T == 8T == 12T == 14T == 16T == 18T` parity** in a 512-body rigid physics solver requires eliminating nondeterministic accumulation order at every stage:

1. **Deterministic Union-Find Island Building:** Lock-free atomic CAS path halving always merges larger root indices into the **smallest canonical body ID** (`min(rootA, rootB)`), producing the exact same island partitioning regardless of worker execution order.
2. **4-Wave Shifted 2x2 `SpatialSubdomainSplitter`:** Bodies inside a large island are permuted into 128-byte cache-line-isolated `SolverBodyVel` spatial blocks partitioned into 4 non-adjacent shifted 2x2 waves. Within each wave, blocks touch completely disjoint body velocity slots — so parallel workers solve all blocks in a wave via `waveCursor[slot].v.fetch_add(1)` with **zero write-write conflicts** and **zero atomic velocity updates**, synchronized between waves by `AllCoreTeam::runWithBarrier()` (`core::FutexBarrier`).
3. **Deterministic Ping-Pong Cursor Seeding (`waveCursor[0].v.store(nw, relaxed)`):** Each worker runs its initial wave block indexed by `workerId` (`0..nw-1`) and then steals remaining blocks starting at `nw`. Seeding `waveCursor[0]` with the exact runtime-granted **`nw`** inside `runWithBarrier` (never pre-launch `solveWorkers`) guarantees every block in `[0..waveBlockCount)` executes **exactly once** under any sub-team lease (`active = 1, 2, ..., 18`).

---

## 22. Complete Lock-Free Wait-Free Progress Guarantees Summary

Not all non-blocking algorithms provide the same progress guarantee under OS thread preemption. This reference table classifies every major OrraMetal concurrency primitive by its formal progress guarantee so systems engineers can verify hard real-time suitability:

| Primitive | Formal Progress Guarantee | Blocking Fallback? | Safe on Hard RT Audio Thread? |
| :--- | :--- | :--- | :---: |
| **`DynamicSpscCommandRing::tryPush/tryPop`** | **Wait-Free** (bounded $O(1)$ instructions) | Never | **YES** |
| **`DynamicWaitFreeBlockRing::tryPush/tryPop`** | **Wait-Free** (bounded $O(1)$ instructions) | Never | **YES** |
| **`AudioStreamPool::TaggedBlockRing::tryPush`** | **Wait-Free** (bounded $O(1)$ instructions) | Never | **YES** *(I/O -> RT)* |
| **`AudioStreamPool::TaggedBlockRing::tryPopForGeneration`** | **Wait-Free** (bounded by ring capacity $\le 1024$) | Never | **YES** |
| **`AcousticDoubleBuffer::readFrontBuffer()`** | **Wait-Free** (fast path: 1 `acquire` load; dirty path: $\le 2$ CAS) | Never | **YES** |
| **`PartitionedConvolutionEngine::tryConsumePendingBank`** | **Lock-Free** ($\le 2$ CAS retries against single producer) | Never | **YES** |
| **`FutexBarrier::abort()`** | **Wait-Free** (`fetch_or` + conditional wake) | Never | N/A *(CPU worker pool)* |
| **`AllCoreTeam::leaseWorkers()`** | **Lock-Free** (CAS loop on 64-bit `idleWorkerMask`; returns `0` immediately when empty) | Never blocks on busy workers | No *(CPU sim only)* |
| **`AllCoreTeam::workerLoop()` Self-Release** | **Wait-Free** (`fetch_or(bit, release)`) | Never | N/A *(worker thread)* |
| **`FixedObjectSlab::acquire/release`** | **Lock-Free** (48-bit ABA-tagged Treiber CAS) | Heap fallback only if slab exhausted | No *(DAG CPU threads)* |
| **`ChaseLevDeque::push/pop/steal`** | **Wait-Free** (`push`), **Lock-Free** (`pop`/`steal` single CAS) | Never | No *(DAG CPU threads)* |
| **`InjectorQueue::tryPush/tryPop`** | **Lock-Free** (Vyukov MPMC ring CAS) | Cold `overflowMutex` only if ring full | No *(DAG CPU threads)* |
| **`SpatialRingStreamer::pushReadyLockFree/harvest`** | **Lock-Free** (MPSC Treiber push; wait-free `exchange` harvest) | Never | No *(streaming/main)* |
| **`EventBus` Thread-Local `LaneLease` Publish** | **Wait-Free** (fast path into 512 B `RawStagingChunk`) | ARM64 TTAS `spillLock` only on spill/>lanes | No *(sim domains)* |
| **`QBVH4::ReaderGuard` + Seqlock** | **Lock-Free** (`ReaderGuard` retries only during swap; seqlock retries only during refit) | Writer drains old readers on swap | No *(sim/raycast threads)* |
| **`AllCoreTeam::waitForRun` / `FutexBarrier::wait` / `Scheduler::wait`** | **Obstruction-Free Spin -> Kernel Futex Park** | `os_sync_wait_on_address` after calibrated spin | No *(CPU sync join)* |

---

---

## 23. Adversarial Verification Runbook: Writing & Running Lock-Free Stress Tests on Apple Silicon

Verifying lock-free code on ARM64 requires adversarial tests that deliberately force **every** interleaving that benign unit tests miss: full-pool saturation, partial sub-team leases (`1 < active < maxThreads`), over-requested threads (`32` on 18 cores), mid-barrier worker exceptions, straggler delays, concurrent rebuild storms, and zero-allocation RT assertions.

### 23.1 Building & Running the Three Concurrency Audit Suites

All three standalone audit binaries live under `OrraMetal/tests/` and compile cleanly with C++20 `-O2` (and optional `-fsanitize=thread` for data-race confirmation on lock-free atomics):

```bash
# 1. Core Lockless Runtime, Chase-Lev, Vyukov, Slabs, EventBus, SystemScheduler, StaticTileBlob
clang++ -std=c++20 -O2 -IOrraMetal OrraMetal/tests/ConcurrencyLocklessAuditTest.cpp -o /tmp/orra_lockless_audit && /tmp/orra_lockless_audit

# 2. Physics 512-Body Nested Deadlock, Dual-World Contention, XPBD Cloth & QBVH4 Seqlock/Dekker Audit
clang++ -std=c++20 -O2 -IOrraMetal OrraMetal/tests/PhysicsConcurrencyDeadlockAuditTest.cpp -o /tmp/orra_physics_audit && /tmp/orra_physics_audit

# 3. Subsystems active-Safe Slicing, RT Audio SPSC/Triple-Buffer/3-Bank IR & Async Delta Persistence Audit
clang++ -std=c++20 -O2 -IOrraMetal OrraMetal/tests/SubsystemsConcurrencyAuditTest.cpp -o /tmp/orra_subsystems_audit && /tmp/orra_subsystems_audit
```

### 23.2 Canonical Adversarial Stress Harness Blueprint

When adding a new parallel algorithm or lock-free data structure to OrraMetal, add a regression case matching these **four mandatory adversarial probes** (modeled directly on `ConcurrencyLocklessAuditTest.cpp` and `SubsystemsConcurrencyAuditTest.cpp`):

```cpp
#include "Engine/Core/AllCoreRuntime.hpp"
#include "Engine/Core/Jobs.hpp"

#include <atomic>
#include <cassert>
#include <chrono>
#include <stdexcept>
#include <thread>
#include <vector>

template <class RunWorkloadFn>
void verifyActiveSafeAndDeadlockFree(RunWorkloadFn&& runWorkload) {
    using namespace engine::core;
    auto& team = allCoreTeam();

    // Probe 1: 1T Baseline Reference
    const auto baseline = runWorkload(1u);

    // Probe 2: Full All-Core 18T Parity
    const auto allCore = runWorkload(team.maxThreads());
    assert(allCore == baseline);

    // Probe 3: Over-Requested Threads (32 > 18 cores) -> catches `requested`-slicing dropped work!
    const auto overReq = runWorkload(32u);
    assert(overReq == baseline);

    // Probe 4: Saturated Busy-Pool Nesting (actualActive == 1) -> catches pre-sized barrier deadlocks!
    std::atomic<bool> nestedDone{ false };
    team.run(team.maxThreads(), [&](uint32_t workerId, uint32_t /*active*/) {
        if (workerId == 0u) {
            const auto nested = runWorkload(team.maxThreads());
            assert(nested == baseline);
            nestedDone.store(true, std::memory_order_release);
        } else {
            // Hold background workers busy briefly to force caller into active == 1 fallback.
            while (!nestedDone.load(std::memory_order_acquire)) {
                cpuPause();
            }
        }
    });

    // Probe 5: Concurrent Dual-Instance Contention (partial sub-team leases 1 < active < 18)
    std::vector<decltype(baseline)> dualOut(2);
    std::thread tA([&] { dualOut[0] = runWorkload(team.maxThreads()); });
    std::thread tB([&] { dualOut[1] = runWorkload(team.maxThreads()); });
    tA.join();
    tB.join();
    assert(dualOut[0] == baseline && dualOut[1] == baseline);

    // Probe 6: Immediate Per-Worker Self-Release Verification (quiescent mask == all bg workers!)
    assert(team.idleWorkers() == team.maxThreads() - 1u);
}
```

### 23.3 Zero-RT-Allocation Verification Harness (Audio & Lock-Free Fast Paths)

To prove a hard real-time audio callback (`AudioStudio::processRtBlock`, `DynamicSpscCommandRing`, `AcousticDoubleBuffer`, `PartitionedConvolutionEngine`) performs **strictly 0 heap allocations**, guard the invocation with a thread-local allocation counter hooked into global `operator new`:

```cpp
namespace rt_audit {
inline thread_local bool gCountRtAllocs = false;
inline thread_local size_t gRtAllocCount = 0u;
} // namespace rt_audit

struct ScopedZeroAllocAssert {
    ScopedZeroAllocAssert() noexcept {
        rt_audit::gRtAllocCount = 0u;
        rt_audit::gCountRtAllocs = true;
    }
    ~ScopedZeroAllocAssert() noexcept {
        rt_audit::gCountRtAllocs = false;
        assert(rt_audit::gRtAllocCount == 0u && "Heap allocation detected on hard RT path!");
    }
};
```

### 23.4 Live Hang Triage Matrix (When Debugging Any Custom Engine Subsystem)

If a newly introduced subsystem ever stalls under multi-core stress on macOS, capture a stack sample (`sample <pid> 1`) and match the stuck stack signature against this diagnostic table:

| Sampled Call Stack Signature | Immediate Root Cause | Deterministic Fix |
| :--- | :--- | :--- |
| Threads parked in `FutexBarrier::wait` -> `os_sync_wait_on_address` with `arrived < total` | Caller constructed a standalone `FutexBarrier(requested)` before `AllCoreTeam::run(requested, ...)` and received `active < requested` | Replace with **`allCoreTeam().runWithBarrier(requested, ...)`** so `FutexBarrier` is sized AFTER leasing `leasedMask` |
| Threads parked in `FutexBarrier::wait` while 1 worker threw or returned early | Early `return` or exception bypassed `barrier.wait()` without calling `barrier.abort()` | Use **`runWithBarrier`** (auto-aborts on throw) and check `if (!barrier.wait(epoch)) return;` on every phase; NEVER early-return before a barrier without aborting! |
| Thread parked in `AllCoreTeam::waitForRun` (`kJoinSleepingBit` set) while workers are idle | User code leaked/detached a background worker or deadlocked inside a user mutex held across a nested `AllCoreTeam::run` | Never hold a non-recursive mutex across a parallel dispatch; inspect `allCoreTeam().idleWorkers()` |
| Worker stuck in `Scheduler::wait` (`Counter::remaining != 0`) | Circular DAG dependency (`after(B, A)` + `after(A, B)`) or external thread waiting on an unsubmitted `JobHandle` | Audit DAG acyclicity; remember `Scheduler::wait` already runs work-helping + `100 us` timeout for own workers, so hangs indicate a true dependency cycle |
| Writer spinning in `QBVH4::commitRebuild` waiting for `readers[old].count == 0` | A caller held a `QBVH4::ReaderGuard` across a blocking call or recursive call back into `commitRebuild()` | Keep `ReaderGuard` strictly scoped to pure read-only queries; never call `commitRebuild()` while holding a `ReaderGuard` on the same thread |
| Audio RT glitch / buffer underrun while `DynamicSpscCommandRing` or `AcousticDoubleBuffer` runs | Allocation or lock accidentally placed inside RT callback, OR Game thread called `reset()` on an active SPSC ring | Enforce `ScopedZeroAllocAssert` in test suite; migrate 3-thread streams to generation-tagged `TaggedBlockRing` + `voiceCtrl` |

---

## 24. Cross-Reference to Companion OrraMetal Manuals

- **Ergonomic APIs, Physical Units, 4-Layer Config Bootstrap & Studio Facades:** See [UnitsConfigBootstrapAndStudioFacades.md](../API/UnitsConfigBootstrapAndStudioFacades.md) for `Engine/Core/Units.hpp`, `ConfigBootstrap.hpp`, `HtnRelationRegistry.hpp`, and `CoreStudio` / `AudioStudio` / `VisualsAndMaterialsStudio` composition (including the 0-RT-allocation audio verification contract and `CoreStudio::parallelFor`).
- **Config Override Precedence & Schema Validation Details:** See [ConfigAndOverrideManual.md](ConfigAndOverrideManual.md) for exhaustive JSON parser internals and preset catalog authoring.
- **Jobs, Memory Arenas & RelocatableHeap Overview:** See [JobsAllCoreAndMemory.md](JobsAllCoreAndMemory.md) for companion allocator (`Arena`, `RelocatableHeap`) documentation.
