# OrraMetal Algebraic Effects, Lock-Free EventBus & Multi-Rate Scheduling Reference Manual

> **Scope:** Authoritative studio reference for `Engine/Core/Effect.hpp`, `Engine/Core/EventBus.hpp`, `Engine/Core/SystemScheduler.hpp`, `Engine/Core/SimulationTime.hpp`, `Engine/Core/Deadlines.hpp`, and their mirrored JSON schemas `Engine/Config/Core/event_bus_config.json` and `Engine/Config/Core/system_scheduler_config.json`.
>
> **Build & Include Contract:** C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`), `-IOrraMetal`, zero `Game/` includes, zero hot-path heap allocations (`gAllocCalls == 0` verified by `tests/EventTickSchedulerTest.cpp` across multi-producer publish+flush, 11-domain parallel `stepFrame()`, and reusable `snapshotInto()`/`restore()`).
>
> **Hardware Baseline:** Verified on Apple M5 Max (18 CPU cores: 6 Super @ 128 KiB L1D / 16 MiB shared L2 + 12 Performance @ 64 KiB L1D / 2x8 MiB L2; 128-byte cache lines; ARMv8.x `yield` + `cntvct_el0`).

---

## Table of Contents

1. [Architecture Overview & Causal Execution Model](#1-architecture-overview--causal-execution-model)
2. [Pure Typed Algebraic Effects (`Effect.hpp`)](#2-pure-typed-algebraic-effects-effecthpp)
3. [Lock-Free Multi-Producer Causal `EventBus` (`EventBus.hpp`)](#3-lock-free-multi-producer-causal-eventbus-eventbushpp)
4. [Independent Multi-Rate `SystemScheduler` (`SystemScheduler.hpp`)](#4-independent-multi-rate-systemscheduler-systemschedulerhpp)
5. [Fixed-Step Constants & Deterministic Local `Deadlines` (`SimulationTime.hpp`, `Deadlines.hpp`)](#5-fixed-step-constants--deterministic-local-deadlines-simulationtimehpp-deadlineshpp)
6. [Complete API Reference Catalog](#6-complete-api-reference-catalog)
7. [Mirrored JSON Configuration Reference & Override Recipes](#7-mirrored-json-configuration-reference--override-recipes)
8. [Production C++20 Engineering Examples](#8-production-c20-engineering-examples)
9. [Apple M5 Max Telemetry, Memory Footprint & Comparison vs. UE 5.9](#9-apple-m5-max-telemetry-memory-footprint--comparison-vs-ue-59)
10. [Concurrency Contract, Subtle Implementation Nuances & Troubleshooting Playbook](#10-concurrency-contract-subtle-implementation-nuances--troubleshooting-playbook)

---

## 1. Architecture Overview & Causal Execution Model

Monolithic single-rate game loops force 2 Hz thermodynamics, 10 Hz cloud advection, 20 Hz AI planning, 0 Hz fracture destruction, and 120 Hz rigid physics to share one cadence and mutate global singletons via untyped callbacks. That coupling causes severe cache thrashing, non-deterministic thread-interleaving bugs, hidden side effects, and wasted CPU on idle systems.

OrraMetal replaces monolithic ticking with a **five-header deterministic causal stack**:

| Header | Namespace | Core Primitives | Role in the Frame |
|---|---|---|---|
| `Engine/Core/Effect.hpp` | `engine::fx` | `Result<T,E>`, `Effect<T,E,R,F>`, `Env<Services...>`, `SmallEffect<T,E,R,kBuffer>`, `all`, `bracket`, `when`, `runBatch`, `Unit`, `Never` | Pure, immutable, zero-allocation computations parameterized by explicit read-only service capabilities `R` and typed failure channel `E` |
| `Engine/Core/EventBus.hpp` | `engine::events` | `EventEnvelope<P>`, `EventCursor<P>`, `RingSlice<P,C>`, `EventChannel<P,C>`, `EventBus`, `EventBusConfig`, `EventRuntime`, `emit`, `forEachEvent`, `routeEventToEntityOpen`, `routeEventToEntitySend` | Wait-free per-worker 128 B-isolated chunk staging, deterministic causal wave-barrier `flush()`, multi-rate ring channels, O(live) rollback snapshots |
| `Engine/Core/SystemScheduler.hpp` | `engine::tick` | `TickRate`, `TickMode`, `TickOutcome`, `TickError`, `TickEnv`, `TickEffect`, `DomainConfig`, `SystemSchedulerConfig`, `DomainBitset`, `SystemScheduler`, `SchedulerSnapshot` | Exact 128-bit rational per-domain clocks (`1` to `1e9` Hz + `0 Hz` EventDriven + VariableFrame), conflict-free parallel DAG wave partitioning, deterministic rollback |
| `Engine/Core/SimulationTime.hpp` | `engine::core` | `SimulationHz = 120`, `SimulationTick = 1.f / 120` | Canonical fixed-step fallback constants for physics/character code sharing a 120 Hz baseline |
| `Engine/Core/Deadlines.hpp` | `engine::core` | `Deadlines<Key>` | Fixed-size, zero-allocation deterministic per-owner min-heap clock with enum-ordered tie-breaking and strict anti-rewind/anti-recursion guards |

### End-to-End Multi-Core Causal Execution Pipeline

```mermaid
sequenceDiagram
    participant Main as "Owner Thread (advanceTo)"
    participant Sched as "SystemScheduler (DAG Waves)"
    participant Team as "18-Core AllCoreTeam / IO Lane"
    participant Bus as "EventBus (256-Lane Staging)"
    participant EvDom as "0 Hz EventDriven Domain"

    Main->>Sched: "advanceTo(targetTimeNs)"
    Sched->>Bus: "Initial flushAndWake(currentTimeNs)"
    loop Causal Timestamp Wave (nextNs <= targetTimeNs)
        Sched->>Sched: "Scan hot dueTime[] via scheduledMask, partition conflict-free wave via conflictMask[]"
        alt allowParallel && waveCount > 1
            Sched->>Team: "dispatchParallelWave(): jobs::parallelFor(CPU) + sched.submitIO(asyncIO)"
            par Worker A (InputCombat 120 Hz)
                Team->>Bus: "inTick(emit(CombatImpactEvent)) -> wait-free thread-local RawStagingChunk"
            and Worker B (WeatherClouds 10 Hz)
                Team->>Bus: "inTick(emit(WeatherTransitionEvent)) -> wait-free thread-local RawStagingChunk"
            end
            Team-->>Sched: "Wave Barrier Join"
        else Serial Single-Domain Wave
            Sched->>Bus: "executeOneDomain() -> thread-local RawStagingChunk"
        end
        Sched->>Sched: "commitWaveResults(): sync dueTime[] + drain WorkerSlot errors in exact (priority, id) order"
        Sched->>Bus: "bus.flush(onWake): 24 B SortEntry causal sort -> commit rings -> emit wake callbacks"
        Bus-->>EvDom: "Set eventWakeNs = max(eventNs, nextNs) (or nextNs+1 if self-wake)"
    end
    Main->>Sched: "runPresentation(frameDtNs): VariableFrame reads alpha(domain)"
```

---

## 2. Pure Typed Algebraic Effects (`Effect.hpp`)

### 2.1 Zero-Overhead Compact Tagged Union `fx::Result<T, E>`

Standard `std::variant<T, E>` carries visitation boilerplate and can inhibit register-passing optimizations when `E` is uninhabited or when `T` and `E` are small PODs. `engine::fx::Result<T, E>` uses a custom `detail::ResultStorage<T, E, kTrivDtor>` union paired with a single `bool ok` discriminator and C++20 `requires`-constrained defaulted special member functions:

- **Conditional triviality:** When both `T` and `E` are trivially copyable/destructible, `Result<T, E>` is **trivially copyable and trivially destructible** (`static_assert(std::is_trivially_copyable_v<fx::Result<float, int>>)` and `static_assert(sizeof(fx::Result<float, int>) == 8)` verified in `tests/EntityTest.cpp:359-362`).
- **Move-only payload support:** Types like `Result<std::unique_ptr<int>, int>` work seamlessly; copy constructors/assignment are constrained out cleanly when `!is_copy_constructible_v`.
- **Strong exception safety on copy-assignment:** When switching active union states with potentially throwing copy constructors, `Result::operator=` constructs a temporary `tmp` before destroying the old active member (`Effect.hpp:196-209`).
- **Uninhabited `fx::Never`:** `struct Never { Never() = delete; };` marks infallible effects (`Result<int, fx::Never>` is also trivially copyable!).
- **Cold fault trap:** Accessing `.value()` on a failure or `.error()` on a success invokes `[[noreturn]] [[gnu::cold]] detail::throwBadResultAccess()` throwing `std::logic_error`.

```text
fx::Result<float, int>  (sizeof = 8 B, alignof = 4 B, trivially copyable -> returned in single x0 register!)
+-----------------------+-------+-----------+
| Bytes 0..3 (4 B)      | Byte 4| Bytes 5..7|
| union { float val;    | bool  | tail pad  |
|         int   err; }  | ok    | (3 B)     |
+-----------------------+-------+-----------+

fx::SmallEffect<TickOutcome, TickError, TickEnv, 128>  (= engine::tick::TickEffect, ARM64 LP64)
+---------------------------------------------------------------+-----------------------+
| Bytes 0..127 (128 B, alignas(max_align_t))                    | Bytes 128..135 (8 B)  |
| std::array<std::byte, 128> storage                            | const Ops* ops        |
| (inline placement-new functor; static_assert sizeof <= 128)   | (4 fn ptrs in .rodata)|
+---------------------------------------------------------------+-----------------------+
Total sizeof = 136 B on ARM64 macOS (alignof(max_align_t) = 8 B). Zero heap allocation ever!
```

### 2.2 Compile-Time Capability Environments (`fx::Env<Services...>`)

Instead of passing a monolithic god-object `WorldContext*` to every function, `fx::Env<Services...>` stores a flat `std::tuple<const Services*...>` of non-owning pointers (`sizeof = 8 * sizeof...(Services)` bytes):

- **Construct:** `auto env = fx::makeEnv(clockView, eventRuntime);` (`noexcept`, `constexpr`).
- **Inspect:** `env.get<TickClockView>()` resolves the index at compile time via recursive `find<Target, I>()` with a `static_assert` if the requested capability is missing. `Env::has<Target>` exposes a compile-time `bool`.
- **Concept-gated lifting (`HasCapability<BigEnv, R>`):** Any effect written against a narrow single-service capability `R` (e.g., `EventRuntime` or `WindSvc`) automatically lifts into **any** larger `fx::Env<...>` containing `R` via `.lift<BigEnv>()` (`Effect.hpp:393-403`). If `BigEnv` lacks `R`, compilation fails cleanly at the constraint check.

### 2.3 Immutable `Effect<T, E, R, F>` Combinator Algebra

`Effect<T, E, R, F>` holds `[[no_unique_address]] F plan;` with copy/move **assignment deleted** (`Effect& operator=(...) = delete;`) to enforce immutable value semantics (`static_assert(!std::is_copy_assignable_v<decltype(plan)>)` in `EntityTest.cpp:249`). Every combinator provides both `const&` (reusable) and `&&` (zero-copy move) overloads:

| Constructor / Combinator | Resulting Signature / Type Transform | Short-Circuit & Semantics |
|---|---|---|
| `fx::defer<T, E, R>(fn)` | `Effect<T, E, R, F>` | Checks `invoke_result_t<const F&, const R&> == Result<T, E>`. Evaluates nothing until `.run(r)`. |
| `fx::succeed<E, R>(val)` | `Effect<V, E, R, ...>` | Always succeeds with captured `val`. |
| `fx::unit<E, R>()` | `Effect<Unit, E, R, ...>` | Succeeds with `Unit{}`. |
| `fx::fail<T, R>(err)` | `Effect<T, Err, R, ...>` | Always fails with `err`. |
| `fx::ask<S, E = Never>()` | `Effect<S, E, S, ...>` | Returns a copy of service `S`. |
| `fx::fromService<T, E, R>(fn)` | `Effect<T, E, R, ...>` | Calls `fn(const R&)` and wraps return value in `Result<T, E>::success`. |
| `.map(fn)` | `T -> U` | Skips `fn` on failure; transforms value on success. |
| `.as(replacement)` | `T -> U` | Replaces success value with constant `replacement`. |
| `.mapError(fn)` | `E -> B` | Skips `fn` on success; maps error type `E` to `B`. |
| `.provide<S>(proj)` | `R -> S` | Contravariant service adapter: runs `self` on `proj(const S&)`. |
| `.lift<BigEnv>()` | `R -> BigEnv` | Requires `HasCapability<BigEnv, R>`. Zero-cost projection via `env.get<R>()`. |
| `.flatMap(fn)` / `.andThen(fn)` | `T -> Effect<U, E, R, ...>` | Monadic bind. `static_assert` enforces matching `E` and `R`. Short-circuits on error. |
| `.recover(fn)` | `E -> Effect<T, B, R, ...>` | Error handler: runs fallback effect only on failure; may change error type `E -> B`. |
| `.zip(effB)` | `(T, U) -> std::pair<T, U>` | Evaluates `self` then `effB`; short-circuits if `self` fails. |
| `.ensure(pred, err)` | `T -> T` (or `err`) | Validates `pred(val)`; converts to `Result::failure(err)` if false. |
| `.tap(fn)` / `.tapError(fn)` | `T -> T` | Observes success value (or error) for tracing/metrics without changing the `Result`. |
| `fx::when(cond, unitEff)` | `Effect<Unit, E, R, ...>` | No-op `Unit{}` success when `!cond`; runs `unitEff` when `cond`. |
| `fx::bracket(acq, use, rel)` | `Effect<U, E, R, ...>` | Deterministic resource guard: runs `acq`; if it succeeds, runs `use(val)` and **always** runs `rel(val, r)` even if `use` fails! |
| `fx::all(e1, e2, ...)` | `Effect<std::tuple<T1, T2, ...>, E, R, ...>` | Flat single-tuple applicative join (zero intermediate `std::pair`/`tuple_cat`), evaluated left-to-right, short-circuiting on first error. |

### 2.4 `SmallEffect<T, E, R, kBuffer>` & `runBatch()`

When heterogeneous composed effects must be stored in an array or scheduler table (`SystemScheduler::ColdEntry` uses `TickEffect = fx::SmallEffect<TickOutcome, TickError, TickEnv, 128>`), `SmallEffect` performs **strict inline Small Buffer Optimization (SBO)**:

- Never falls back to `operator new` — if `sizeof(Fn) > kBuffer` or `alignof(Fn) > alignof(std::max_align_t)`, compilation fails with a clear `static_assert`.
- Uses a 4-function static `Ops` table (`invoke`, `copy`, `moveDestroy`, `destroy`) in `.rodata` (no RTTI, no virtual destructor overhead).
- Calling `.run(r)` on a default-constructed or moved-from empty `SmallEffect` throws `std::logic_error("Invoked empty SmallEffect")`.
- `fx::runBatch(span<const Eff>, services, span<Out>)` executes `min(effects.size(), out.size())` effects linearly into pre-allocated storage and returns the count of successes with **0 allocations**.

### 2.5 Effect Storage & Combinator Decision Tree

```mermaid
flowchart TD
    Start{"How will the computation\nbe stored or executed?"}
    Start -- "Local pipeline or template arg\n(known concrete type at call site)" --> Eff["Use fx::Effect combinators\n(defer / map / flatMap / all / bracket)\nZero erasure overhead, fully inlined"]
    Start -- "Heterogeneous array, domain table,\nor non-template API boundary" --> Q2{"Does closure capture fit\nin 96 B or 128 B?"}
    Q2 -- "Yes (pointers, handles, small structs)" --> Small["Use fx::SmallEffect(T, E, R, kBuffer)\nZero heap allocs; compile-time size guard"]
    Q2 -- "No (large captured state)" --> Shrink["Store large state in owner struct\nand capture pointer/index inside SmallEffect\n(NEVER silently spill to heap)"]
```

### 2.6 Closure Fusion, `fx::all` Recursive Evaluation & `fx::bracket` Failure Semantics

Understanding how the C++20 optimizer lowers composed `fx::Effect` chains prevents accidental bloat when boxing pipelines into `SmallEffect`:

1. **`[[no_unique_address]]` Stateless Closure Collapse:** Because `Effect<T, E, R, F>` stores `[[no_unique_address]] F plan`, stateless combinators (`ask()`, `lift<BigEnv>()`, non-capturing `map`/`flatMap` lambdas) add **0 bytes** to the enclosing closure. A 6-stage chain of stateless `map`/`lift`/`flatMap` transforms over a single 8-byte captured pointer occupies **8 bytes total** — fitting effortlessly inside `SmallEffect<..., 96>` or `TickEffect` (`128 B`).
2. **Flat Single-Tuple `fx::all` vs. Nested `zip` Chains:** Naive binary `zip` chains (`e1.zip(e2).zip(e3).zip(e4)`) produce deeply nested `std::pair<std::pair<std::pair<T1, T2>, T3>, T4>` values and force intermediate moves of non-assignable `struct { const int x; }` types. `fx::all(e1, e2, e3, e4)` (`Effect.hpp:572-598`) stores all effects in one flat `std::tuple<First, Rest...>` and evaluates them via tail-recursive `detail::evalAll<Tuple, E, R, I>`, forwarding each `std::move(res).value()` directly into the final `Tuple{ std::forward<Vals>(vals)... }` aggregate constructor. Thus non-assignable types (`Reading { const int x; }`) and move-only types construct in-place with **zero intermediate copies** (`tests/EntityTest.cpp:372-399`).
3. **`fx::bracket` Value-Error vs. C++ Exception Contract:**
   ```cpp
   auto res = acquire.run(r);
   if (!res) return Result<U, E>::failure(std::move(res).error());
   auto out = std::invoke(use, res.value()).run(r);
   std::invoke(release, res.value(), r);
   return out;
   ```
   `fx::bracket` guarantees deterministic `release(res.value(), r)` whenever `use` returns a typed `Result::failure(err)` **or** `Result::success(val)`. Notice there is deliberately **no `try`/`catch`** around `use` (keeping exception unwinding tables off the hot path): in OrraMetal's effect discipline, domain faults MUST be represented as `Result::failure(E)`, never thrown as C++ exceptions! If `use` throws an unexpected C++ exception, `release` will NOT run.
4. **Move-Qualified Combinator Chaining Discipline:** Always `std::move` named `Effect` locals when feeding them into a final combinator (`std::move(windEff)` -> `fx::all(...)`, `std::move(eff).map(...)`). Calling `.map()` on an lvalue invokes the `const&` overload, which **copies** the underlying closure (`self = *this`); calling it on an rvalue invokes the `&&` overload (`self = std::move(*this)`), eliminating closure copies and enabling move-only captures.

### 2.7 `fx::Result<T, E>` Special-Member & State-Transition Matrix

Because `Result<T, E>` sits on every hot boundary (`Entity::dispatch`, `Entity::send`, `EventBus::tryPublish`, `TickEffect::run`), its C++20 constrained special members (`Effect.hpp:125-253`) directly govern ARM64 ABI register passing:

| Trait Condition | `Result<T, E>` Property | ARM64 AAPCS64 Calling Convention Impact |
|---|---|---|
| `T` and `E` both trivially copyable & destructible (e.g., `Result<float, int>`, `Result<Unit, EventError>`, `Result<TickOutcome, TickError>`) | `kTrivDtor == kTrivCopyCtor == kTrivMoveCtor == kTrivCopyAssign == kTrivMoveAssign == true` | Returned directly in general-purpose registers (`x0`, `x1`) with zero hidden stack-return pointer (`x8`) and zero destructor landing pads |
| `E == fx::Never` and `T` trivial (e.g., `Result<int, Never>`) | `std::is_trivially_copyable_v == true` (`Never`'s deleted default ctor does not break trivial copyability!) | Identical register codegen to `struct { T val; bool ok; }` |
| `T` move-only (e.g., `std::unique_ptr<X>`), `E` trivial | `Result(const Result&)` & copy-assign constrained out; move ctor/assign active via `std::construct_at` / `std::destroy_at` | Clean compile-time ownership transfer; zero `std::shared_ptr` refcount traffic |
| `T` or `E` throws on copy construction | Copy-assign switching `ok` -> `!ok` or `!ok` -> `ok` constructs `tmp` before calling `std::destroy_at` | Strong exception guarantee: `*this` stays in its previous valid state if copy throws |
| `T` non-assignable with `const` fields (e.g., `struct Reading { const int x; };`) | Copy/move **construction** works; copy/move **assignment** constrained out (`requires is_copy_assignable_v<T>`) | Works seamlessly inside `fx::all`, `Entity::send`, `Entity::dispatch`, and `std::optional::emplace` |

---

## 3. Lock-Free Multi-Producer Causal `EventBus` (`EventBus.hpp`)

Parallel multi-rate domains running across 18 Apple Silicon cores must publish events without mutex contention, cache-line bouncing, heap allocations, or non-deterministic thread-interleaving order. `engine::events::EventBus` solves all four simultaneously.

### 3.1 `EventEnvelope<Payload>` & `SortEntry` Memory Layouts

Every cross-system payload is statically verified `std::is_trivially_copyable_v<Payload>` and wrapped in a fixed 32-byte causal header:

```text
engine::events::EventEnvelope<Payload>  (32-byte fixed causal header + Payload)
+------------------+------------------+----------+----------+----------+------------------+------------------+
| Bytes 0..7 (8 B) | Bytes 8..15 (8 B)| 16..17   | 18..19   | 20..23   | Bytes 24..31 (8B)| Bytes 32..N      |
| SimTimeNs        | uint64_t         | DomainId | uint16_t | uint32_t | ecs::Entity      | Payload payload  |
| simTimeNs        | sequence (flush) | sourceDom| localOrd | flags    | {index, gen}     | (triv. copyable) |
+------------------+------------------+----------+----------+----------+------------------+------------------+

engine::events::detail::SortEntry  (sizeof = 24 B exact — 5.33 entries per 128 B Apple Silicon cache line!)
+------------------+-------------+-------------+----------+----------+--------------------------------------+
| Bytes 0..7 (8 B) | 8..11 (4 B) | 12..15 (4 B)| 16..17   | 18..19   | Bytes 20..23 (4 B)                   |
| SimTimeNs        | targetIndex | targetGen   | sourceDom| localOrd | sourceSlot: (chunkIdx << 8) | itemIdx|
+------------------+-------------+-------------+----------+----------+--------------------------------------+
```

**Total Causal Sort Order (`causalLess` — identical on `Envelope` and `SortEntry`):**
`(simTimeNs ASC, sourceDomain ASC, localOrder ASC, target.index ASC, target.generation ASC)`, with **stable sort** preserving producer FIFO order when all 5 keys tie. Therefore, identical simulation inputs produce **bit-for-bit identical `sequence` numbers and ring contents** whether executed on 1 core or 18 cores in arbitrary thread scheduling order!

### 3.2 Lock-Free 256-Lane Producer Pool (`LanePool`) & Spill Fallback (Bug B6)

Older ring-bus designs hashed `std::thread::id` modulo 64 or allocated fixed per-thread slots — causing fatal lane aliasing when `> 48` threads spawned/exited over a process's lifetime or `> 64` threads ran concurrently.

`EventBus.hpp:167-213` replaces that with a lock-free **256-slot lease pool** (`detail::gLanePool`):

```text
detail::LanePool (4 x 128 B cache-line-isolated MaskWords = 256 lock-free fast lanes + spill)
  Word 0 (Cache Line 0, 128 B): atomic<uint64_t> freeMask -> Fast lanes   0..63  (preferred for L1 locality!)
  Word 1 (Cache Line 1, 128 B): atomic<uint64_t> freeMask -> Fast lanes  64..127
  Word 2 (Cache Line 2, 128 B): atomic<uint64_t> freeMask -> Fast lanes 128..191
  Word 3 (Cache Line 3, 128 B): atomic<uint64_t> freeMask -> Fast lanes 192..255
  Hint   (Cache Line 4, 128 B): atomic<uint32_t> nextHint -> Rotates start bit via std::rotr to spread CAS traffic
```

- **RAII `thread_local LaneLease`:** Each thread acquires one unique lane index on its first `tryStage()` via `compare_exchange_weak` and releases the bit via `fetch_or(bit, release)` when the thread exits. Sequential spawning of 80+ threads cleanly recycles released bits with zero leaks (`tests/EventTickSchedulerTest.cpp:1038-1077`).
- **Per-bus active lane cap & zero-drop spill:** Each `EventBus` sets `activeProducerLanes = clamp(cfg.maxConcurrentProducers, 1, 256)`. If a thread holds `laneIdx >= activeProducerLanes` (e.g., 72 simultaneous live threads on a default 64-lane bus, or `> 256` live threads process-wide -> `kSpillLane = UINT32_MAX`), `tryStage()` transparently routes into `tryStageSpill()` guarded by a lightweight ARM64 `yield`-backed `std::atomic_flag spillLock` — **zero aliasing, zero drops, zero corruption** (`EventTickSchedulerTest.cpp:1079-1134`).

### 3.3 512-Byte Staging Chunks & Lock-Free Multi-Slab `StagingChunkPool`

Instead of allocating huge fixed staging buffers inside every `EventChannel` (which previously bloated `EventChannel<CombatImpactEvent>` to `209 KiB` and an 8-channel bus to `1.4 MiB`), all channels on an `EventBus` share one **bus-wide `StagingChunkPool`** of 128 B cache-line-aligned 512 B `RawStagingChunk`s:

```text
detail::RawStagingChunk  (sizeof = 512 B = 4 Apple Silicon cache lines, alignof = 128 B)
+-------------+-------------+------------------+-------------+------------------------------------------------+
| 0..3 (4 B)  | 4..7 (4 B)  | 8..11 (4 B)      | 12..15 (4 B)| Bytes 16..511 (496 B, alignas(16))             |
| count       | nextChunk   | cumulativeCount  | ordered     | std::byte storage[496]                         |
| (in chunk)  | (linked)    | (lane total)     | (1=sorted)  | Packed EventEnvelope<Payload> items (memcpy)   |
+-------------+-------------+------------------+-------------+------------------------------------------------+
  Example packing: CombatImpactEvent Envelope = 80 B -> kItemsPerChunk = 496 / 80 = 6 envelopes/chunk
                   RigidContactEvent Envelope = 80 B -> 6 envelopes/chunk
                   WeatherTransitionEvent Env = 64 B -> 7 envelopes/chunk
```

**Two-Tier Pool Allocation:**
1. **Slab 0 (`slab0`):** Pre-allocated synchronously during `registerEvent<Payload>()` to `max(maxBaseChunks + extraBaseStagingChunks, ceil(minBaseStagingChunks * stagingChunkBytesHint / 512))` chunks. Guarantees **0 heap allocations** for full-capacity single-wave bursts.
2. **Overflow Slabs (`overflowSlabs[0..maxOverflowSlabs-1]`):** When an extreme multi-producer burst exceeds `slab0.size()`, `allocChunk()` atomically bumps `nextFree` and lock-free CAS-installs a new `RawStagingChunk[overflowSlabChunks]` (`new (std::nothrow)` — if a sibling thread wins the CAS race, the loser `delete[]`s its extra array). If `s >= maxOverflowSlabs`, returns `kNoChunk` -> triggers `handleStagingOverflow()`.
3. **Oversized payloads (`!kFitsInChunk`):** Any `EventEnvelope<Payload>` with `sizeof > 496` or `alignof > 16` bypasses `RawStagingChunk` and uses per-channel `LargeSpillStorage` (`std::vector<Envelope>` pre-sized to `ringCap`) via `tryStageSpill()`.
4. **Epoch-cached wait-free producer writes (`ProducerCache`):** Each fast lane owns a 128 B-aligned `ProducerCache { epoch, channelId, lastChunk }`. On consecutive publishes to the same channel within the same wave (`cache.epoch == shared->flushEpoch`), `tryStage()` never even touches `laneHeads[laneIdx]` — it appends directly into `chunk.storage`, tracks monotonic order inline (`if (causalLess(env, prev)) chunk.ordered = 0`), and exits in a handful of cycles with **zero atomics**!
5. **O(1) Wave Reclamation:** At the end of `EventBus::flush()`, once no channels remain dirty, `chunkPool.reset()` simply stores `nextFree = 0` and bumps `flushEpoch++`, reclaiming every staged chunk across all channels in **2 instructions**.

### 3.4 Three-Tier Deterministic Wave-Barrier `flush()`

```mermaid
stateDiagram-v2
    [*] --> IdleBus: flushEpoch = N, dirtyChannels = 0
    IdleBus --> EmptyFastExit: flush() sees dirtyChannels==0 and !dirtyOverflow (0.94 ns)
    EmptyFastExit --> IdleBus
    IdleBus --> StagingWave: Parallel workers call tryStage() / emit()
    StagingWave --> LaneFastPath: 1st chunk on lane sets activeLaneMasks and dirtyChannels
    StagingWave --> SpillFallback: laneIdx >= activeProducerLanes or Envelope > 496 B
    LaneFastPath --> FlushBarrier: Wave barrier -> EventBus::flush(onWake)
    SpillFallback --> FlushBarrier: Wave barrier -> EventBus::flush(onWake)
    FlushBarrier --> DirectCommitFP1: 1 lane, no spill, allOrdered, total <= ringCap (7.48 ns/ev)
    FlushBarrier --> InsertionSortFP2: Unordered or multi-lane, total <= 32 (24 B SortEntry)
    FlushBarrier --> MergeSortGen: Unordered or multi-lane, total > 32 (bottom-up 0-alloc merge)
    DirectCommitFP1 --> RingCommitted: Assign monotonic globalSequence, emit wake callbacks
    InsertionSortFP2 --> RingCommitted: Copy sorted envelopes into Po2 ring, emit wake callbacks
    MergeSortGen --> RingCommitted: Copy sorted envelopes into Po2 ring, emit wake callbacks
    RingCommitted --> IdleBus: chunkPool.reset() + ++flushEpoch (O(1) reclaim)
```

**Sort Stability & Zero-Alloc Guarantee:**
- `stableBottomUpMergeSort` (`EventBus.hpp:556-594`) sorts runs of `kRun = 16` via `stableInsertionSort`, then merges width `16 -> 32 -> 64 -> ...` ping-ponging across `BusSharedState::sortScratch` (`2 * ringCap * 24 B`, pre-sized on `registerEvent`). When `src[mid]` is already `>= src[mid-1]`, it skips the merge loop with a single `std::memcpy`.
- **Exception Safety in `EventBus::flush()` (`EventBus.hpp:1491-1511`):** If a `StrictFail` channel throws `"EventChannel merge buffer exhausted"` mid-flush, the `catch (...)` block re-ORs any unprocessed `dirty` bits back into `dirtyChannels` and bumps `flushEpoch` before rethrowing so remaining dirty channels are never lost!

### 3.5 Multi-Rate `EventCursor`, `RingSlice`, Overflow Policies & `>64` Wake Domains

- **Independent Consumer Cursors:** `EventCursor<Payload>` is a single 8-byte `uint64_t seen`. A 120 Hz producer (`InputCombat`), a 60 Hz consumer (`AudioHaptics`), and a 2 Hz consumer (`ThermalEvaporation`) all read the **same** ring via independent cursors without copying or destroying events for other subscribers.
- **`peek` vs `drain`:** `tryPeek(cursor)` returns a wrap-aware `RingSlice<Payload, Capacity>` without advancing `cursor.seen`; `tryDrain(cursor)` advances `cursor.seen = committedSerial`.
- **Runtime Power-of-Two Ring Overrides:** Every channel defaults to `Payload::kRingCapacity` (if declared) or `256` (or `EventBusConfig::defaultRingCapacity` when constructed with explicit config), and can be overridden per channel at registration via `bus.registerEvent<Payload>(policy, runtimeRingCapacity)` (any power of two `>= 2`). `RingSlice` stores `size_t mask` explicitly so wrap-indexing `(startSerial + idx) & mask` uses the runtime capacity seamlessly!
- **`OverflowPolicy` Behavior Matrix:**

| Failure Site | `OverflowPolicy::StrictFail` (Default) | `OverflowPolicy::DropOldestCounted` |
|---|---|---|
| `tryStage` lane/slab full | Returns `EventError::StagingOverflow` without incrementing `droppedCount` (`stage()` throws `std::length_error`) | Increments `droppedCount`; drops new event; returns `Result::success(Unit{})` |
| `flush` multi-lane sum `> ringCap` | Increments `droppedCount` for excess; throws `std::length_error("EventChannel merge buffer exhausted")` | Increments `droppedCount` for excess; commits first `ringCap` gathered items in sorted order |
| `tryPeek` (`available > ringCap`) | Returns `EventError::ConsumerOverrun` (`peek()` throws `std::logic_error`) | Returns latest `ringCap` items starting at `committedSerial - ringCap` (does not alter `droppedCount`) |
| `tryDrain` (`available > ringCap`) | Returns `EventError::ConsumerOverrun` (`drain()` throws `std::logic_error`) | Adds `available - ringCap` to `droppedCount`, snaps `cursor.seen = committedSerial - ringCap`, drains latest `ringCap` items |
| `cursor.seen > committedSerial` (e.g., forgot to restore cursor after rollback!) | Returns `EventError::CursorAhead` (`peek()`/`drain()` throw `std::logic_error`) | Returns `EventError::CursorAhead` (always an error under both policies!) |

- **`>64` Wake Domains (`EventBus.hpp:1060-1070, 1478-1488`):** `addWakeDomain(domain)` checks `domain < maxWakeDom` (up to `65535`). Domains `0..63` set a single bit in `uint64_t wakeDomains` (zero overhead); domains `64..maxWakeDom-1` append deduplicated IDs into `std::vector<DomainId> extraWakeDomains`. Both are serialized in `Snapshot`, hashed in `mixDigest()`, and fired in `EventBus::flush(onWake)`.

### 3.6 O(live) Snapshots, Rollback & Typed `EventRuntime` Effect Pipelines

- **O(live) Snapshots:** `bus.snapshotInto(snap)` copies **only** the `min(committedSerial, ringCap)` live ring entries plus any currently unflushed staged envelopes and `extraWakeDomains` into two contiguous reusable vectors (`headers` + `payloadBytes`). On an 8-channel bus with 15 live events, the entire snapshot is **`< 4 KiB`** (vs. `1.4 MiB` for naive full-channel cloning) and executes with **0 heap allocations** on reuse (`EventTickSchedulerTest.cpp:1167-1185, 1335-1344`).
- **Composable Entity Routing Effects (`EventBus.hpp:1729-1836`):**
  - `routeEventToEntityOpen<Payload, Message, TraitTag>(cursor, toMessage, onReplyEffect)` builds a single pure `fx::Effect<DeliverySummary, EventError, EntityEventEnv<Services>>` that drains `cursor`, checks `alive(ev.target)` (tallying `summary.stale`), optionally filters in `O(1)` by `world.hasTrait<TraitTag>(ev.target)` (tallying `summary.filteredOut`), runs `ev.target.dispatch(toMessage(ev))`, and on success chains `onReplyEffect(ev, reply.value()).run(rt)` (e.g., emitting a cascading `MemberDetachedEvent` via `emitIf()`).
  - `routeEventToEntitySend<Payload, Request, TraitTag>(...)` performs the identical pipeline against closed `Entity::send()`.

### 3.7 Canonical Built-In Engine Events (`EventBus.hpp:1842-1921`)

| Event Struct | Default `kRingCapacity` | Approx `sizeof(Payload)` / `sizeof(Envelope)` | Producer -> Typical Consumers |
|---|---:|---:|---|
| `CombatImpactEvent` | `256` | `44 B` / `80 B` | `InputCombat` -> `AiHtnPlanning`, `FractureDeformation`, `AudioHaptics` |
| `RigidContactEvent` | `512` | `52 B` / `88 B` | `RigidPhysics` -> `AudioHaptics`, `FractureDeformation`, `FluidPavement` |
| `MemberDetachedEvent` | `128` | `56 B` / `88 B` | `Combat`/`DamageRouter` -> `FractureDeformation`, `RigidPhysics`, `AnimationIK` |
| `FootstepContactEvent` | `256` | `36 B` / `72 B` | `AnimationIK` -> `AudioHaptics`, `FluidPavement`, `DeformationField` |
| `WeatherTransitionEvent` | `64` | `32 B` / `64 B` | `WeatherClouds` -> `FluidPavement`, `GasAtmosphere`, `ThermalEvaporation` |
| `CellBoundaryCrossedEvent` | `64` | `24 B` / `56 B` | `InputCombat`/`Player` -> `ProceduralStreaming` (wake) |
| `HtnAlertEvent` | `256` | `28 B` / `64 B` | `InputCombat`/`Perception` -> `AiHtnPlanning` (wake) |
| `CheckpointDirtyEvent` | `64` | `16 B` / `48 B` | Gameplay -> `CheckpointIO` (0 Hz async I/O wake) |

### 3.8 ARM64 Memory-Order Proof & Binary Snapshot Wire Layout

Apple Silicon implements ARMv8's weakly-ordered memory model (loads and stores may reorder freely across cores unless ordered by release/acquire pairs). `EventBus` achieves **zero mutexes and zero `seq_cst` fences** on the common staging path through a strict release-acquire chain between worker producers (`tryStage`) and the wave-barrier owner (`flush`):

```text
Producer Core (tryStage, worker lane L)                 Owner Core (flush, post-wave barrier)
=========================================               =========================================
1. epoch = flushEpoch.load(acquire)                     [All parallel worker jobs joined at barrier]
2. idx   = chunkPool.nextFree.fetch_add(1, relaxed)
   (if overflow slab needed: CAS acq_rel on
    overflowSlabs[s])
3. Write Envelope bytes into exclusive chunk[idx]
   and update laneHeads[L].{firstChunk, lastChunk}
4. First chunk on lane L in this wave:
   prev = activeLaneMasks[L>>6].fetch_or(bit, release)
   if (prev == 0):
     dirtyChannels.fetch_or(1<<chId, release)
     (or dirtyOverflow.store(true, release))
                        |                               1. dirtyPeek = dirtyChannels.load(acquire)
                        |    Synchronizes-With          2. dirty = dirtyChannels.exchange(0, acq_rel)
                        +-----------------------------> 3. d = activeLaneMasks[w].exchange(0, acq_rel)
                                                        4. Read laneHeads[L] + chunkPool.chunkAt(c)
                                                           (ALL producer writes strictly visible!)
                                                        5. Sort 24 B SortEntry keys + memcpy into ring[]
                                                        6. chunkPool.nextFree.store(0, release)
                                                        7. flushEpoch.fetch_add(1, release)
                                                           (Invalidates every lane's ProducerCache!)
```

**Why `ProducerCache` never reads stale chunk indices after `flush()`:**
`ProducerCache` is indexed exclusively by `laneIdx` (128 B cache-line-aligned per lane, never touched by any other thread!). When `flush()` completes, step 7 increments `flushEpoch` with `memory_order_release` **after** `resetStaging()` clears `laneHeads[laneIdx]`. On the next wave, every worker begins with `flushEpoch.load(acquire)` (step 1), sees `cache.epoch != epoch`, falls through to `laneHeads[laneIdx].lastChunk == kNoChunk`, and allocates a fresh chunk from reset `slab0[0..]`.

#### `EventBus::Snapshot` Binary Wire Format (`EventBus.hpp:419-433, 1149-1271`)

Every channel appends a compact `ChannelSnapshotHeader` (`88 B` LP64) to `Snapshot::headers` and packs ONLY its live bytes sequentially into `Snapshot::payloadBytes`:

```text
EventBus::Snapshot::payloadBytes layout for channel header H (starting at H.dataOffset):
+------------------------------------+------------------------------------+------------------------------+
| Committed Live Ring Envelopes      | Pending Unflushed Staged Envelopes | Extra Wake Domains (>= 64)   |
| H.committedCount * H.envelopeSize  | H.stagedCount * H.envelopeSize     | H.extraWakeDomainCount * 2 B |
| (unwrapped oldest -> newest order) | (deterministic lane 0..N + spill)  | (DomainId uint16_t array)    |
+------------------------------------+------------------------------------+------------------------------+
```
- **Restore behavior (`restoreSnapshot`):** Unwraps `committedCount` envelopes directly back into their exact modulo positions `ring[(startSerial + i) & ringMask]` in at most two `std::memcpy` calls; re-stages `stagedCount` pending envelopes via `tryStageSpill()` (which sets `spillActive = true` and `dirtyChannels` so the **very next `flush()`** commits them identically to pre-snapshot!); and restores `extraWakeDomains`.
- **Dynamic ring capacity restore:** If `hdr.ringCapacity != ringCap`, `restoreSnapshot()` transparently reallocates `ring` to match the snapshot's ring capacity and re-reserves `BusSharedState` scratch buffers.

### 3.9 `EventBus` Memory Budget Formula & Staging Slab Capacity Planner

Use these exact formulas from `EventBus::memoryFootprintBytes()` (`EventBus.hpp:411-414, 1273-1282, 1646-1655`) to size `event_bus_config.json` without wasting L2 cache or hitting `EventError::StagingOverflow`:

```text
Total EventBus RSS =
    sizeof(EventBus) + channels.capacity() * 8 B
  + BusSharedState:
      sizeof(BusSharedState)
    + activeProducerLanes * 128 B                        (ProducerCache[], 128 B aligned)
    + (slab0.size() + activeOverflowSlabs * overflowSlabChunks) * 512 B
    + maxOverflowSlabs * 8 B                             (overflowSlabs pointer table)
    + (2 * maxRegisteredRingCap) * 24 B                  (shared SortEntry merge scratch)
  + Sum over registered channels C:
      sizeof(EventChannel)
    + C.ringCap * sizeof(EventEnvelope<P>)               (power-of-two committed ring)
    + activeProducerLanes * 8 B                          (LaneList[] per channel)
    + C.extraWakeDomains.capacity() * 2 B                (0 B if all wake domains < 64)
    + (C.fitsInChunk ? 0 : C.ringCap * sizeof(Envelope)) (LargeSpillStorage only if > 496 B)
```

#### Concrete Staging Chunk Capacity Sizing Table (18-Core Burst Headroom)

Because **each active producer thread claims at least 1 dedicated 512 B `RawStagingChunk` per dirty channel per wave**, total chunks consumed in a single wave is bounded below by:

`worstCaseChunks = sum_over_dirty_channels( ceil(eventsInChannel / kItemsPerChunk) + (activeProducersPerChannel - 1) )`

| Scenario | Registered Channels | Default `slab0` Chunks | Max Overflow Ceiling (`16 x 64`) | Max Simultaneous Chunks / RAM | Safe Burst Headroom |
|---|---:|---:|---:|---:|---|
| Standard 8-channel Saint Orra bus (`event_bus_config.json` defaults) | 8 (`maxRing = 512`, `RigidContact` = 6/chunk) | `86 + 16 = 102` chunks (**51 KiB**) | `+1,024` chunks (**+512 KiB**) | `1,126` chunks (**563 KiB**) | ~6,000+ events across all 8 channels in a single wave before `StagingOverflow` |
| 18-core heavy physics + combat burst (`max_concurrent_producers = 64`, `min_base = 128`, `extra = 64`) | 16 (`maxRing = 2048`) | `~406` chunks (**203 KiB**) | `+2,048` (`32 x 64`, **+1 MiB**) | `2,454` chunks (**1.2 MiB**) | 18 workers × 16 channels = 288 partial chunks fit entirely in `slab0` (**0 overflow allocs**) |
| Minimal test harness (`max_concurrent_producers = 8`, `min_base = 16`, `extra = 4`) | 4 (`maxRing = 64`) | `~20` chunks (**10 KiB**) | `+64` (`4 x 16`, **+32 KiB**) | `84` chunks (**42 KiB**) | Sub-50 KiB total bus RSS |

---

## 4. Independent Multi-Rate `SystemScheduler` (`SystemScheduler.hpp`)

### 4.1 128-Bit Zero-Drift Rational Clocks (`TickRate`)

Floating-point accumulator loops (`accum += dt; while (accum >= 1.0/120.0) accum -= 1.0/120.0;`) accumulate rounding error and silently drift apart between 120 Hz, 60 Hz, and 23.976 Hz (`24000/1001`) domains over long open-world play sessions.

`TickRate` computes every periodic tick timestamp in closed form from the domain's `epochOriginNs` and integer `periodicStepIndex` using exact 128-bit integer division (`SystemScheduler.hpp:114-120`):

```cpp
constexpr SimTimeNs timeForTick(uint64_t tickIndex) const noexcept {
    if (!isPeriodic()) return kNeverNs;
    const __uint128_t num =
        __uint128_t(tickIndex) * __uint128_t(kSecondNs) * __uint128_t(denominator);
    return static_cast<SimTimeNs>(num / __uint128_t(numerator));
}
```
- Supports **any** rational frequency up to **`1,000,000,000` Hz** (`1e9` Hz = 1 ns resolution) via `SystemSchedulerConfig`.
- Over 600 frames at 60 Hz (`10.000000000 s`), `InputCombat` executes exactly `1200` ticks, `RigidPhysics` `1200` ticks (`2400` substeps summing to **exact `10,000,000,000 ns`**), `FluidPavement` `600`, `GasAtmosphere` `300`, `AiHtnPlanning` `200`, `ProceduralStreaming` `150`, `WeatherClouds` `100`, `ThermalEvaporation` `20`, and NTSC `24000/1001` exactly `239` ticks with **0 ns drift** (`EventTickSchedulerTest.cpp:203-220`).
- **Exact Substep Remainder Distribution (`SystemScheduler.hpp:580-587`):** When `TickMode::Substepped` subdivides `dtNs` into `nSub` steps, `subBase = dtNs / nSub`, `subRem = dtNs % nSub`, and substep `s` receives `subDt = subBase + (s < subRem ? 1 : 0)`. The sum of substep `dtNs` equals `dtNs` to the exact nanosecond (e.g., 120 Hz `8,333,333 ns` / 2 substeps = `4,166,667 ns + 4,166,666 ns = 8,333,333 ns`), and `wokenByEvent` is set only on `substepIndex == 0`.

### 4.2 Domain Modes, Lifecycle Actions & State Machine

```mermaid
stateDiagram-v2
    [*] --> RegisteredPeriodic: registerEffectDomain(FixedRate/Substepped, startAsleep=false)
    [*] --> Sleeping: registerEffectDomain(EventDriven or startAsleep=true)
    [*] --> PresentationOnly: registerEffectDomain(VariableFrame)
    RegisteredPeriodic --> DueAtTimestamp: nextPeriodicNs <= targetTimeNs
    Sleeping --> EventWoken: EventBus::flush() or wake(domain, atNs) sets eventWakeNs
    RegisteredPeriodic --> EventWoken: Subscribed event arrives earlier than nextPeriodicNs
    EventWoken --> DueAtTimestamp: min(nextPeriodicNs, eventWakeNs) <= targetTimeNs
    DueAtTimestamp --> ClampedCatchUp: stepsThisAdvance >= maxCatchUpSteps (re-anchors epochOriginNs)
    ClampedCatchUp --> RegisteredPeriodic: Increments stats.clampedSteps, clears eventWakeNs
    DueAtTimestamp --> ExecutingWave: Conflict-free wave dispatch (WorkerSlot isolated)
    ExecutingWave --> Sleeping: Returns TickOutcome::sleepUntilEvent() or EventDriven Continue
    ExecutingWave --> DeferredWake: Returns TickOutcome::wakeAt(ns) [clamped >= atNs + 1]
    ExecutingWave --> RegisteredPeriodic: Returns TickOutcome::keepRunning() [scheduleNextPeriodic]
    DeferredWake --> DueAtTimestamp: nextPeriodicNs <= targetTimeNs
    PresentationOnly --> ExecutingRender: stepFrame() / runPresentation(frameDtNs) reads alpha()
    ExecutingRender --> PresentationOnly: Always runs on owner thread (parallelSafe = false)
```

### 4.3 `DomainBitset` (Up to 65,535 Domains), Conflict Partitioning & Bug B4 Race-Free Error Handling

`SystemScheduler` replaces legacy 64-domain fixed arrays with `DomainBitset` (`uint64_t word0` + `std::vector<uint64_t> extra`), scaling seamlessly from `1` to `65,535` domains (`max_domains` in `system_scheduler_config.json`) while keeping the fast `<= 64` domain path in a single 64-bit register (`extra` empty, 0 pointer indirection).

**Precomputed Conflict Rule (`SystemScheduler.hpp:488-494`):**
```cpp
static bool conflicts(const DomainConfig& a, const DomainConfig& b) noexcept {
    if (!a.parallelSafe || !b.parallelSafe)
        return true;
    if (a.asyncIOLane || b.asyncIOLane)
        return false;
    return (a.writes & (b.reads | b.writes)) != 0 || (b.writes & a.reads) != 0;
}
```
At every domain registration, `rebuildSchedulingTables()` sorts `activeList` by `(priority ASC, id ASC)` and precomputes `conflictMask[a]` for every pair `(a, b)`. During `advanceTo()`, greedy wave partitioning runs in **zero-alloc `O(D)` bitmask ops**:
1. Walk `dueBatchScratch` (already in `(priority, id)` order!).
2. If `!waveConflictScratch.test(candidate)`, add `candidate` to `waveScratch`, OR `conflictMask[candidate]` into `waveConflictScratch`, and clear `candidate` from `pendingMaskScratch`.
3. If `allowParallel && waveCount > 1`, `dispatchParallelWave()` splits `waveScratch` into `ioDomainsScratch` (dispatched onto `jobs::globalScheduler().submitIO(...)`) and `cpuDomainsScratch` (dispatched onto `jobs::parallelFor(cpuCount, 1, ...)` across Apple M5 Max's `AllCoreTeam`), then joins I/O handles before returning.

**128 B Cache-Line-Isolated `WorkerSlot` & Overflow Wave Errors (Bug B4):**
```text
SystemScheduler::WorkerSlot  (alignas(128) — zero false sharing across parallel wave domains!)
+-------------------+-------------------+-------------------+-------------------+-------------------+
| DomainStats stats | Clocks & epoch    | waveErrorCount /  | waveErrors[8]     | overflowWaveErrors|
| (ticks, wakeups,  | (stepIdx, origin, | waveErrorStored   | (inline stack     | (std::vector      |
|  clamps, CPU EWMA)|  last, next, wake)| (uint32_t x2)     |  array, 0 alloc)  |  for >8 errors)   |
+-------------------+-------------------+-------------------+-------------------+-------------------+
```
During a parallel wave, worker threads write **exclusively** to `workers[id]`. They **never** update shared `dueTime[]` and **never** invoke `errorHandler`. Once the wave barrier joins, `commitWaveResults()` runs strictly on the **owner thread**, syncing `dueTime[id] = w.stats.nextDueNs` and draining `w.waveErrors[0..stored-1]` followed by `w.overflowWaveErrors` in exact `(priority, id)` order (`EventTickSchedulerTest.cpp:612-720`).

### 4.4 Canonical 13 Built-In Domain Presets (`SystemScheduler::preset`)

| `Domain` (ID) | Mode | Default Rate | Substeps | Catch-Up | Priority | Reads (`Resource`) | Writes (`Resource`) | Flags (`asleep`, `par`, `io`) |
|---|---|---|---:|---:|---:|---|---|---|
| `InputCombat` (`0`) | `FixedRate` | `120 Hz` | `1` | `4` | `10` | `RigidBodies` | `PlayerState \| CombatState` | `false, true, false` |
| `RigidPhysics` (`1`) | `Substepped` | `120 Hz` | `2` (`240 Hz`) | `4` | `20` | `PlayerState \| FluidField` | `RigidBodies` | `false, true, false` |
| `AnimationIK` (`2`) | `FixedRate` | `120 Hz` | `1` | `4` | `30` | `PlayerState \| RigidBodies` | `AnimationPose` | `false, true, false` |
| `FluidPavement` (`3`) | `FixedRate` | `60 Hz` | `1` | `3` | `40` | `WeatherState \| RigidBodies` | `FluidField` | `false, true, false` |
| `AudioHaptics` (`4`) | `FixedRate` | `60 Hz` | `1` | `2` | `45` | `PlayerState \| CombatState` | `AudioState` | `false, true, false` |
| `GasAtmosphere` (`5`) | `FixedRate` | `30 Hz` | `1` | `2` | `50` | `WeatherState` | `GasField` | `false, true, false` |
| `AiHtnPlanning` (`6`) | `FixedRate` | `20 Hz` | `1` | `2` | `60` | `PlayerState \| CombatState` | `AiWorldState` | `false, true, false` |
| `ProceduralStreaming` (`7`) | `FixedRate` | `15 Hz` | `1` | `2` | `70` | `PlayerState` | `StreamingWorld` | `false, true, false` |
| `WeatherClouds` (`8`) | `FixedRate` | `10 Hz` | `1` | `2` | `80` | `None` | `WeatherState` | `false, true, false` |
| `ThermalEvaporation` (`9`) | `FixedRate` | `2 Hz` | `1` | `1` | `90` | `FluidField \| WeatherState \| GasField` | `ThermalState` | `false, true, false` |
| `FractureDeformation` (`10`) | `EventDriven` | `0 Hz` | `1` | `8` | `25` | `RigidBodies` | `DeformationField` | `true, true, false` |
| `CheckpointIO` (`11`) | `EventDriven` | `0 Hz` | `1` | `2` | `95` | `None` | `CheckpointState` | `true, true, true` |
| `PresentationRender` (`12`) | `VariableFrame` | Display Hz | `1` | `1` | `100` | `RigidBodies \| AnimationPose \| FluidField \| WeatherState` | `RenderState` | `false, false, false` |

### 4.5 Tick Mode & Clock Selection Decision Tree

```mermaid
flowchart TD
    Start{"What drives when this\nsubsystem needs to execute?"}
    Start -- "Per-actor local timers\n(cooldowns, parry windows, fidgets)" --> UseDeadlines["Use engine::core::Deadlines(Key)\nFixed stack min-heap, enum tie-break, 0 alloc"]
    Start -- "Engine-wide subsystem domain" --> Q2{"Does it run once per\ndisplay frame (camera/UI/GPU)?"}
    Q2 -- "Yes" --> VarFrame["TickMode::VariableFrame\nRuns in runPresentation(); reads alpha(domain)"]
    Q2 -- "No (Simulation clock)" --> Q3{"Does it do work ONLY\nwhen an event arrives?"}
    Q3 -- "Yes (0 idle CPU)" --> EvDriven["TickMode::EventDriven (0 Hz)\nstartAsleep=true; set asyncIOLane=true for disk/net"]
    Q3 -- "No (Periodic rate)" --> Q4{"Needs finer inner solver\nintegration than outer step?"}
    Q4 -- "Yes (e.g. 120 Hz x 2 = 240 Hz)" --> Substep["TickMode::Substepped\nExact remainder-preserving substep dtNs"]
    Q4 -- "No" --> Fixed["TickMode::FixedRate\n128-bit rational TickRate; optional Sleep/wakeAt"]
```

### 4.6 Concrete Coinciding-Timestamp Wave Partitioning Trace (`t = 50.000 ms`)

Consider what happens at `t = 50,000,000 ns` (`1/20 s`), when **7 canonical periodic domains** are simultaneously due (`InputCombat` 120 Hz, `RigidPhysics` 120 Hz, `AnimationIK` 120 Hz, `FluidPavement` 60 Hz, `AudioHaptics` 60 Hz, `AiHtnPlanning` 20 Hz, and `WeatherClouds` 10 Hz — say at `t = 100 ms` where `10 Hz` also lands, plus `GasAtmosphere` 30 Hz at `t = 100 ms`!). `SystemScheduler` scans `dueBatchScratch` in `(priority, id)` order and greedily packs maximal conflict-free waves using `conflictMask[]`:

```mermaid
flowchart LR
    subgraph W0["Wave 0 (Parallel CPU — Disjoint Writes & Reads)"]
        D0["InputCombat (prio 10)\nR: Rigid | W: Player, Combat"]
        D5["GasAtmosphere (prio 50)\nR: Weather | W: Gas"]
    end
    F0["bus.flush() #1\n(Commits CombatImpact,\nwakes FractureDeformation)"]
    subgraph W1["Wave 1 (Parallel CPU — Reads Wave 0 Writes)"]
        D1["RigidPhysics (prio 20)\nR: Player, Fluid | W: Rigid"]
        D4["AudioHaptics (prio 45)\nR: Player, Combat | W: Audio"]
        D6["AiHtnPlanning (prio 60)\nR: Player, Combat | W: AI"]
        D8["WeatherClouds (prio 80)\nR: None | W: Weather"]
    end
    F1["bus.flush() #2\n(Commits RigidContact +\nWeatherTransition)"]
    subgraph W2["Wave 2 (Parallel CPU — Reads Wave 1 Writes)"]
        D2["AnimationIK (prio 30)\nR: Player, Rigid | W: AnimPose"]
        D3["FluidPavement (prio 40)\nR: Weather, Rigid | W: Fluid"]
    end
    F2["bus.flush() #3\n(Commits Footsteps)"]
    W0 --> F0 --> W1 --> F1 --> W2 --> F2
```

**Why this beats static Unreal Tick Groups (`TG_PrePhysics`, `TG_DuringPhysics`, `TG_PostPhysics`):**
- Unreal forces engineers to manually assign coarse tick groups and add per-actor prerequisite edges (`AddTickPrerequisiteActor`), incurring per-frame graph sorting overhead.
- OrraMetal precomputes the exact `DomainBitset conflictMask[id]` **once at registration time**, partitions waves in `O(D)` bitwise ORs with **0 heap allocations**, and automatically interleaves `EventBus::flush()` between every wave so downstream domains due at the same causal nanosecond observe upstream events immediately!

#### `advanceTo()` Loop Invariants & Catch-Up Clamping Math

When a display frame hitch arrives (e.g., `advanceBy(500 ms)` after macOS window resize or debugger pause):
- Each domain tracks `stepsThisAdvanceScratch[id]` reset to `0` at the entry of `advanceTo()`.
- Once `stepsThisAdvanceScratch[id] >= domains[id].config.maxCatchUpSteps`, instead of executing 60 backlog physics steps (classic spiral-of-death), `advanceTo()` increments `w.stats.clampedSteps`, **re-anchors** `w.epochOriginNs = targetTimeNs`, sets `w.periodicStepIndex = 1`, schedules `w.nextPeriodicNs = targetTimeNs + cfg.rate.timeForTick(1)`, clears `w.eventWakeNs = kNeverNs`, and moves on cleanly.
- `maxCausalIterations` (default `4096`) bounds the outer `while (causalIter++ < maxCausalIters)` loop so a rogue pair of `EventDriven` domains pinging each other with `wakeAt(now + 1)` can never hang the main thread.

#### `SchedulerSnapshot` Memory Footprint

- Inline `clocks[64]`: `64 * sizeof(DomainClock)` (`64 * 64 B = 4,096 B` fixed stack footprint for `<= 64` domains; `extraClocks` empty = `0 B`).
- `busSnapshot`: O(live) headers (`88 B` per registered channel) + live committed/staged envelope bytes only (`~1–4 KiB` typical).
- Total typical rollback checkpoint size: **`~5–8 KiB`** — small enough to keep a **300-tick (5-second) rolling history ring in `< 2.4 MiB`** of L2-warm RAM!

#### 128-Bit Rational `TickRate` Precision & Overflow Proof (`TickRate::timeForTick`)

Naïve game loops advance a fixed-rate domain via `nextTime += (1'000'000'000ULL / hz)` or `accum += float(1.0 / hz)`. At `60 Hz`, `1e9 / 60 = 16,666,666 ns` drops `0.666... ns` on every tick, drifting **`-40 µs/sec` (`-144 ms/hour`)** relative to wall-clock / audio sample clocks (`48,000 Hz`), eventually causing audio/physics desync and non-deterministic network rollback!

`SystemScheduler` computes every periodic tick timestamp from `w.epochOriginNs` using exact **unsigned 128-bit rational arithmetic** (`SystemScheduler.hpp:132-160`):

```text
TickRate { uint64_t numerator; uint64_t denominator; }   (Hz = numerator / denominator)
  timeForTick(k) = ( (__uint128_t(k) * 1'000'000'000ULL * denominator) ) / numerator

Example 1 — 60 Hz (numerator = 60, denominator = 1):
  k = 1 -> 16,666,666 ns   | k = 2 -> 33,333,333 ns   | k = 3 -> 50,000,000 ns (EXACT!)
  Error bound: ALWAYS in (-1 ns, 0] forever — ZERO cumulative drift after 10,000 hours!

Example 2 — 120 Hz RigidPhysics vs. 20 Hz AiHtnPlanning vs. 1 Hz WeatherClouds:
  At k_120 = 120, k_20 = 20, k_1 = 1:
    ALL THREE evaluate to EXACTLY 1,000,000,000 ns -> guaranteed to land in the SAME causal
    wave timestamp for deterministic conflict-free parallel execution!

Example 3 — Overflow Ceiling at Max Validated Rate (1e9 Hz, numerator = 1e9, denominator = 1):
  __uint128_t max = 3.4028e38 -> k * 1e9 overflows only at k = 3.4e29 ticks (> 10^13 YEARS!).
```

#### `EventBus::Snapshot` Exact Binary Wire Layout (O(live) Deterministic Rollback)

```text
EventBus::Snapshot (in-memory contiguous byte stream — zero unused ring capacity serialized!)
+==========================================================================================+
| Header: uint64_t nextPublishSeq | uint32_t channelCount | uint32_t wakeDomainCount       |
+------------------------------------------------------------------------------------------+
| Per Registered Channel [0 .. channelCount - 1] (88 B fixed header + live payload bytes): |
|   uint64_t typeId          (8 B)  | uint64_t totalPublished  (8 B)                       |
|   uint64_t totalDropped    (8 B)  | uint64_t writeHead       (8 B)                       |
|   uint32_t ringCapacity    (4 B)  | uint32_t liveCommitted   (4 B)  [<= ringCapacity]    |
|   uint32_t liveStaged      (4 B)  | uint8_t  overflowPolicy  (1 B)  | pad (3 B)          |
|   uint64_t wakeMaskLo      (8 B)  [domains 0..63]                                        |
|   uint32_t extraWakeCount  (4 B)  + DomainId[extraWakeCount]        [domains >= 64]      |
|   Followed by: liveCommitted x Envelope<T> bytes + liveStaged x Envelope<T> bytes        |
+==========================================================================================+
```
Because only `liveCommitted` and `liveStaged` envelopes are copied (not the full 4,096-slot backing ring!), overriding `default_ring_capacity` from `256` to `4096` adds **zero bytes** to rollback snapshot size during normal traffic!

### 4.7 Diagnostic Telemetry (`DomainStats`, `AdvanceSummary`, `TickClockView`) & GraphViz DOT Export

Every registered domain exposes lock-free owner-thread statistics via `sched.stats(Domain)` and per-advance totals via `AdvanceSummary`:

| Struct | Field | Type | Exact Meaning & Diagnostic Usage |
|---|---|---|---|
| `TickClockView` | `domain` | `DomainId` | Executing domain ID (`0..65534`) |
| `TickClockView` | `simTimeNs` | `SimTimeNs` | Exact causal timestamp of this tick (or substep endpoint when `Substepped`) |
| `TickClockView` | `dtNs` / `dtSeconds` | `SimTimeNs` / `double` | Exact delta since `lastTickNs` (or nominal `timeForTick(1)` on first periodic tick; `0` on first `EventDriven` tick; `frameDtNs` on `VariableFrame`) |
| `TickClockView` | `domainTick` | `uint64_t` | Zero-based tick index (`w.stats.ticksExecuted` **before** incrementing at end of tick!) |
| `TickClockView` | `substepIndex` / `substepCount` | `uint32_t` | `0..substepCount-1` for `Substepped`; `0 / 1` otherwise |
| `TickClockView` | `wokenByEvent` | `bool` | `true` iff this tick was triggered by an event wakeup (`substepIndex == 0` only on substepped domains) |
| `TickClockView` | `scheduler` | `const SystemScheduler*` | Read-only back-pointer used by `VariableFrame` presentation to query `scheduler->alpha(Domain)` |
| `DomainStats` | `ticksExecuted` / `eventWakeups` | `uint64_t` | Total completed ticks and count of those triggered by event wakeups |
| `DomainStats` | `clampedSteps` | `uint64_t` | Non-zero indicates display hitches hit `maxCatchUpSteps` (spiral-of-death clamp triggered) |
| `DomainStats` | `parallelDispatches` | `uint64_t` | Count of waves where this domain executed inside `dispatchParallelWave()` |
| `DomainStats` | `effectErrors` | `uint64_t` | Cumulative `TickEffect` failures returned by this domain |
| `DomainStats` | `totalCpuNs` / `minCpuNs` / `maxCpuNs` / `ewmaCpuUs` | `uint64_t` / `double` | Populated only when `measure_cpu_telemetry == true`; `ewmaCpuUs` converges with time constant `~1 / ewma_alpha` ticks (8 ticks at `0.125`) |
| `AdvanceSummary` | `totalTicks` / `parallelWaves` / `eventsCommitted` / `domainsWoken` / `effectErrors` / `simTimeNs` | `uint32_t` / `SimTimeNs` | Exact counters returned by `advanceTo()`, `advanceBy()`, `advanceBySeconds()`, and `stepFrame()` |

**Sample Output of `sched.exportTopologyDot()` (`SystemScheduler.hpp:1103-1124`):**
```dot
digraph OrraTickTopology {
  d0 [label="InputCombat\n120 Hz | ticks=120"];
  d6 [label="AiHtnPlanning\n20 Hz | ticks=21"];
  d10 [label="FractureDeformation\nEventDriven (0 Hz) | ticks=1"];
  d12 [label="PresentationRender\nVariableFrame | ticks=60"];
  d0 -> d6 [label="CombatImpact [wake]"];
  d6 -> d10 [label="MemberDetached [wake]"];
}
```
Feed this string directly into `dot -Tsvg` during frame-budget reviews to audit causal wake chains, verify 0 Hz idle domains never accidentally acquire periodic clocks, and confirm tick counts match expected rational ratios.

---

## 5. Fixed-Step Constants & Deterministic Local `Deadlines` (`SimulationTime.hpp`, `Deadlines.hpp`)

### 5.1 Canonical Fixed-Step Constants (`SimulationTime.hpp`)

```cpp
namespace engine::core {
inline constexpr int   SimulationHz   = 120;
inline constexpr float SimulationTick = 1.f / SimulationHz;
}
```
Use `SimulationHz` / `SimulationTick` for compile-time fixed-rate physics, character locomotion, and spring filter sizing that assume the canonical 120 Hz baseline. For any multi-rate system or long-running world clock, always derive exact nanosecond timestamps from `engine::tick::TickClockView` (`simTimeNs`, `dtNs`, `dtSeconds`) and `TickRate::timeForTick()` to avoid float32 accumulation drift (`1.f / 120` is `0.00833333376795f`, drifting ~`+52 ns` per tick = `+22.7 ms/hour` if summed naively!).

### 5.2 Deterministic Per-Owner Min-Heap Clock (`Deadlines<Key>`)

`Engine/Core/Deadlines.hpp` (`engine::core::Deadlines<Key>`) gives any individual entity, encounter, or state machine an ultra-compact, **zero-heap-allocation** local event clock parameterized by an `enum class Key { ..., Count };`:

```text
engine::core::Deadlines<MyKey>  (Count = N enum keys, 100% inline value — 0 heap allocs!)
+-----------------------------------------+---------------------------------+--------+--------+-------+----------+
| heap[0..N-1] (binary min-heap of Entry) | slot[0..N-1] (1-based reverse)  | live   | now    | disp  | dispatch |
| Entry { uint64_t at; Key key; }         | 0 = asleep; idx+1 = heap pos    | (u32)  | (u64)  | (bool)| (Key)    |
+-----------------------------------------+---------------------------------+--------+--------+-------+----------+
  Invariant: heap[i].key == k  <==>  slot[unsigned(k)] == i + 1   (enables O(log N) cancel & earliest-wins wake!)
```

**Determinism & Causality Guarantees (`Deadlines.hpp:33-96`):**
1. **At most one deadline per `Key`:** Keys represent *idempotent work triggers* (e.g., `Key::ParryWindowClose`, `Key::BreathRecover`, `Key::GuardDrop`), never multi-instance payloads.
2. **Earliest-wins `wake(key, at)`:** If `key` is already scheduled at `t0 <= at`, `wake()` is a no-op; if `at < t0`, it updates the existing heap node in place via `balance()` (`O(log N)`).
3. **Enum declaration order breaks timestamp ties:** `earlier(a, b)` compares `a.at < b.at || (a.at == b.at && a.key < b.key)`. Insertion history can **never** alter firing order during replay.
4. **Strict Anti-Rewind & Anti-Recursion Traps (throw `std::logic_error`):**
   - `wake(key, at)` rejects `at < now`, `at == never` (`UINT64_MAX`), AND `(dispatching && at == now && key <= dispatch)`. Thus a handler running for `Key::B` at timestamp `T` may schedule `Key::C` (`C > B`) at `T` or any key at `T + 1`, but **cannot** re-trigger `Key::B` or earlier `Key::A` at `T` — structurally eliminating infinite zero-time loops!
   - `through(end, run)` rejects `end == never`, `end < now`, or re-entrant `dispatching == true`.
   - Before invoking `run(next.key, next.at)`, `through()` pops the entry via `cancel(next.key)`, sets `now = next.at`, `dispatch = next.key`, and arms a stack RAII `Guard` so `dispatching` resets to `false` even if `run()` throws. After draining all entries with `at <= end`, advances `now = end`.

```mermaid
stateDiagram-v2
    [*] --> Asleep: slot[key] == 0
    Asleep --> Scheduled: wake(key, at) [at >= now, at != never]
    Scheduled --> Scheduled: wake(key, earlierAt) [re-balances min-heap upward]
    Scheduled --> Asleep: cancel(key) [O(log N) heap repair]
    Scheduled --> Dispatching: through(end, fn) pops heap[0] <= end
    Dispatching --> Asleep: fn(key, at) completes [RAII Guard clears dispatching]
    Dispatching --> Scheduled: fn wakes key at t > now (or laterKey > key at t == now)
    Dispatching --> LogicError: wake(key <= dispatch, now) or nested through()
```

### 5.3 Exact Rational Substep Math, Fixed-Point Conversions & `Deadlines` Sizing Guide

#### Closed-Form Rational Timestamps Across Common Display & Film Cadences

Because `SimTimeNs` is an unsigned 64-bit integer count of nanoseconds (`kSecondNs = 1'000'000'000ull`, wrapping only after **`584.5 years`** of continuous uptime), rational division inside `TickRate::timeForTick(k)` never loses long-term phase even for repeating binary decimals:

| Cadence (`TickRate`) | Tick 1 (`ns`) | Tick 2 (`ns`) | Tick 3 (`ns`) | Tick `N` Exact Alignment | Float32 Accumulator Drift over 1 Hour |
|---|---:|---:|---:|---|---|
| `TickRate::hz(120)` | `8,333,333` | `16,666,666` | `25,000,000` | Every 3rd tick exact `25 ms`; 120th = `1,000,000,000 ns` | `0 ns` vs. `+22.7 ms` float32 drift |
| `TickRate::hz(60)` | `16,666,666` | `33,333,333` | `50,000,000` | Every 3rd tick exact `50 ms`; 60th = `1,000,000,000 ns` | `0 ns` vs. `+11.3 ms` float32 drift |
| `TickRate::hz(24)` (Blender native) | `41,666,666` | `83,333,333` | `125,000,000` | Every 3rd tick exact `125 ms`; 24th = `1,000,000,000 ns` | `0 ns` vs. `+4.5 ms` float32 drift |
| `TickRate::rational(24000, 1001)` (NTSC) | `41,708,333` | `83,416,666` | `125,125,000` | 24,000th tick = exact `1,001,000,000,000 ns` | `0 ns` (exact SMPTE drop-frame parity!) |
| `TickRate::hz(120)` × `2` substeps | Sub0: `4,166,667` / Sub1: `4,166,666` | Sub0: `4,166,667` / Sub1: `4,166,666` | Sub0: `4,166,667` / Sub1: `4,166,667` | Sum of all substeps over 10 s = exact `10,000,000,000 ns` | `0 ns` exact energy conservation |

#### `Deadlines<Key>` vs. `SystemScheduler` Responsibility Split

| Criterion | `engine::core::Deadlines<Key>` | `engine::tick::SystemScheduler` |
|---|---|---|
| **Ownership Scope** | Per-entity or per-component local state machine (1 instance per actor/controller) | Process/world-wide top-level simulation subsystems (`1` instance per `DecimaEngineHost`) |
| **Time Base** | Arbitrary monotonic `uint64_t` unit chosen by owner (simulation ticks, nanoseconds, or audio samples) | Global `SimTimeNs` (`uint64_t` nanoseconds since world origin) |
| **Memory Footprint** | `Count * (sizeof(Entry) + 4) + 24 B` inline (~`184 B` for 8 keys, **0 heap allocs**) | Pre-allocated per-domain `WorkerSlot` (`alignas(128)`) + scratch vectors |
| **Parallelism** | Single-owner local call inside a domain tick or worker job | Orchestrates 18-core parallel DAG waves + async I/O lane |
| **Tie-Breaking** | `Key` enum declaration order (`a.key < b.key`) | `(DomainConfig::priority ASC, DomainId ASC)` |
| **Rewind / Rollback** | Trivially copyable value (`Deadlines copy = orig;`) — copy/restore in `O(Count)` `memcpy`! | `snapshotInto(SchedulerSnapshot&)` / `restore()` |

---

## 6. Complete API Reference Catalog

All signatures below match live headers on disk verbatim.

### 6.1 `Engine/Core/Effect.hpp` (`engine::fx`)

| Symbol | Verbatim Signature | Complexity / Notes |
|---|---|---|
| `Env<Services...>` | `constexpr explicit Env(Args&&... svc) noexcept` *(lvalues only; rvalues/temporaries deleted)*, `get<Target>() const noexcept`, `static constexpr bool has<Target>` | Zero alloc; compile-time index lookup & lifetime guard |
| `makeEnv` | `template <class... Args> constexpr Env<std::remove_cvref_t<Args>...> makeEnv(Args&&... svc) noexcept` *(rvalues deleted)* | Zero alloc; rejects temporaries at compile time |
| `HasCapability` | `template <class E, class Service> concept HasCapability` | Compile-time constraint for `.lift<BigEnv>()` |
| `Result<T, E>` | `Result::success(T)`, `Result::failure(E)`, `explicit operator bool() const noexcept`, `value() const&`, `value() &&`, `error() const&`, `error() &&` | Trivially copyable when `T, E` are trivial; throws `std::logic_error` on wrong-variant access |
| `defer` / `succeed` / `unit` / `fail` / `ask` / `fromService` | `defer<T,E,R>(F)`, `succeed<E,R>(T)`, `unit<E,R>()`, `fail<T,R>(E)`, `ask<S,E=Never>()`, `fromService<T,E,R>(Fn)` | Pure constructors; zero alloc |
| `Effect<T,E,R,F>` | `run(const R&) const`, `map`, `as`, `mapError`, `provide<S>`, `lift<BigEnv>`, `flatMap`, `andThen`, `recover`, `zip`, `ensure`, `tap`, `tapError` | All combinators have `const&` and `&&` overloads; assignment deleted |
| `when` / `bracket` / `all` | `when(bool, Effect<Unit,E,R,F>)`, `bracket(acq, use, rel)`, `all(first, rest...)` | Left-to-right evaluation, short-circuit on error, flat tuple |
| `SmallEffect<T,E,R,kBuffer=96>` | Ctors from `Effect<T,E,R,F>` or invocable `Fn`, copy/move/assign, `reset()`, `operator bool()`, `run(const R&) const` | Strict inline SBO (`static_assert(sizeof(Fn) <= kBuffer)`); throws on empty `.run()` |
| `runBatch` | `template <class Eff, class R, class Out> std::size_t runBatch(std::span<const Eff>, const R&, std::span<Out>)` | Returns count of successes; zero alloc |

### 6.2 `Engine/Core/EventBus.hpp` (`engine::events`)

| Symbol | Verbatim Signature | Complexity / Threading |
|---|---|---|
| `EventError` | `enum class EventError : uint8_t { StagingOverflow, ConsumerOverrun, CursorAhead, ChannelUnregistered, InvalidDomain, EntityStale, EntityUnhandled, HandlerFault };` | Typed non-throwing failure channel |
| `OverflowPolicy` | `enum class OverflowPolicy : uint8_t { StrictFail, DropOldestCounted };` | Per-channel or bus-default policy |
| `EventBusConfig` | `fromConfig(const ConfigObject&, std::string_view)`, `loadDefaultConfig(ConfigRegistry&)` (`"Core/EventBus"`) | Strict schema v1 |
| `RingSlice<P, C>` | `size()`, `empty()`, `operator[](size_t)`, `forEach(Fn&&)` | Zero-copy wrap-aware view using runtime `mask` |
| `EventBus` ctors | `EventBus() = default;`, `explicit EventBus(const EventBusConfig& cfg)`, copy/move | Copy uses O(live) `snapshot()`/`restore()` |
| `registerEvent` | `template <class P, size_t C=...> void registerEvent()` and `void registerEvent(OverflowPolicy policy, size_t runtimeRingCapacity = 0u)` | Call during startup for 0-alloc waves; `runtimeRingCapacity` must be Po2 `>= 2` |
| `channelCapacity<P>` | `template <class Payload> size_t channelCapacity() const noexcept` | `0` if unregistered |
| `wakeDomainOn<P>` | `template <class P, size_t C=...> void wakeDomainOn(DomainId domain)` | Throws `std::out_of_range` if `domain >= max_wake_domains` |
| `tryPublish<P>` | `fx::Result<fx::Unit, EventError> tryPublish(SimTimeNs, DomainId, const P&, Entity={}, uint16_t localOrder=0, uint32_t flags=0) noexcept` | **Thread-safe wait-free** on pre-registered channels (lanes 0..active-1); spin spill beyond |
| `publish<P>` | `void publish(SimTimeNs, DomainId, const P&, Entity={}, uint16_t localOrder=0, uint32_t flags=0)` | Lazily registers channel if missing (NOT thread-safe if unregistered!); throws on `StrictFail` overflow |
| `publishImmediate<P>` | `FlushWakeup publishImmediate(SimTimeNs, DomainId, const P&, Entity={}, uint32_t flags=0)` | Single-threaded direct ring commit bypassing wave staging |
| `flush` | `template <class WakeFn> uint32_t flush(WakeFn&& onWake)` and `uint32_t flush()` | **Owner thread at wave barrier only.** `0.94 ns` empty fast path; returns committed event count |
| `subscribe<P>` | `EventCursor<P> subscribe()` | Creates cursor at `committedSerial` |
| `tryPeek` / `peek` / `tryDrain` / `drain` / `drainEach` | Return `fx::Result<RingSlice, EventError>` (`try*`), `RingSlice` (throwing), or `size_t` count (`drainEach`) | Thread-safe concurrent reads with `tryPeek`/`peek`; each consumer owns its private `EventCursor` |
| `snapshotInto` / `snapshot` / `restore` | `void snapshotInto(Snapshot&) const`, `Snapshot snapshot() const`, `void restore(const Snapshot&)` | O(live) committed + staged + extra wake domains; 0 allocs on reuse |
| `resetAll` / `sequence` / `memoryFootprintBytes` / `digest` | `void resetAll() noexcept`, `uint64_t sequence() const noexcept`, `size_t memoryFootprintBytes() const noexcept`, `uint64_t digest() const noexcept` | FNV-1a deterministic state digest |
| Effect combinators | `emit<P>(payload, target={}, flags=0)`, `emitIf<P>(cond, ...)`, `drainEffect<P>(cursor)`, `forEachEvent<P>(cursor, handler)`, `routeEventToEntityOpen<P, M, TraitTag>(cursor, toMsg, onReply)`, `routeEventToEntitySend<P, Req, TraitTag>(cursor, toReq, onReply)` | Pure zero-alloc `fx::Effect`s over `EventRuntime` or `EntityEventEnv<Svc>` |

### 6.3 `Engine/Core/SystemScheduler.hpp` (`engine::tick`)

| Symbol | Verbatim Signature | Semantics / Notes |
|---|---|---|
| `TickRate` | `hz(uint32_t)`, `rational(uint32_t num, uint32_t den)`, `eventDriven()`, `isPeriodic()`, `hertz()`, `nominalStepSeconds()`, `timeForTick(uint64_t)` | Exact `__uint128_t` zero-drift division |
| `TickOutcome` | `keepRunning()`, `sleepUntilEvent()`, `wakeAt(SimTimeNs)` | Returned by every domain `TickEffect` |
| `TickError` | `fromEvent(EventError, DomainId=0)`, `domainFault(DomainId, uint32_t code=1)` | Kinds: `None`, `EventFault`, `DomainFault`, `BudgetExceeded` |
| `TickEnv` / `TickEffect` | `using TickEnv = fx::Env<TickClockView, EventRuntime>;` / `using TickEffect = fx::SmallEffect<TickOutcome, TickError, TickEnv, 128>;` | 128 B SBO erased domain tick body |
| `inTick` | `template <class T, class F> auto inTick(fx::Effect<T, EventError, EventRuntime, F>)` | Lifts `EventRuntime` effect into `TickEnv` + maps `EventError -> TickError` |
| `keepRunningEffect` / `sleepUntilEventEffect` / `wakeAtEffect` | Pure convenience constructors returning `Effect<TickOutcome, TickError, TickEnv, ...>` | Zero alloc |
| `SystemScheduler` ctors | `explicit SystemScheduler(EventBus&, bool enableParallel = true)`, `explicit SystemScheduler(EventBus&, const SystemSchedulerConfig&)` | Pre-allocates all scratch vectors/bitsets in `initStorage()` |
| `registerEffectDomain` | `void registerEffectDomain(const DomainConfig&, EffectOrFn&&)` and `(Domain, DomainConfig, EffectOrFn&&)` | Throws `std::out_of_range` if `cfg.id >= maxDomains()`; rebuilds `activeList` & `conflictMask` |
| `registerContractDomain<Contract>` | `void registerContractDomain(Domain, DomainConfig, EffectOrFn&&)` | Auto-registers `Emits` + `Consumes` channels and binds `wakeDomainOn` when `EventDriven \|\| startAsleep` |
| `wireEvent<P>` / `wakeOnEvent<P>` | `void wireEvent(Domain prod, Domain cons, std::string_view label, bool wakeConsumer = true)`, `void wakeOnEvent(DomainId / Domain)` | Registers channel, binds wake, logs `CausalEdge` for DOT export |
| `wake` / `sleep` | `void wake(DomainId / Domain, SimTimeNs atNs)`, `void sleep(DomainId / Domain)` | Explicit external wake/sleep (`wake` clamps `atNs >= currentTimeNs`) |
| `advanceTo` / `advanceBy` / `advanceBySeconds` / `runPresentation` / `stepFrame` | Return `AdvanceSummary` (except `runPresentation`: `void`) | `advanceTo` throws `std::logic_error` on rewind; `stepFrame` calls `advanceBy` + `runPresentation` |
| `alpha` / `stats` / `nowNs` / `nowSeconds` | `double alpha(DomainId / Domain) const noexcept`, `DomainStats stats(DomainId / Domain) const noexcept` | `alpha()` returns `[0.0, 1.0]` interpolation fraction (`1.0` when asleep or unregistered) |
| `snapshotInto` / `snapshot` / `restore` | Captures/restores `currentTimeNs`, all domain clocks (`clocks[64]` + `extraClocks`), and `bus->snapshotInto` | Zero alloc on reuse (`EventTickSchedulerTest.cpp:1335-1344`) |
| `exportTopologyDot` / `digest` / `preset` / `presetFor` | GraphViz DOT string, FNV-1a 64-bit digest, and canonical domain presets | `presetFor(d)` applies instance `config_` |

### 6.4 `Engine/Core/Deadlines.hpp` & `SimulationTime.hpp` (`engine::core`)

| Symbol | Verbatim Signature | Semantics |
|---|---|---|
| `SimulationHz` / `SimulationTick` | `inline constexpr int SimulationHz = 120;`, `inline constexpr float SimulationTick = 1.f / SimulationHz;` | Canonical 120 Hz constants |
| `Deadlines<Key>` | `static constexpr uint64_t never = UINT64_MAX;`, `first() const`, `pending(Key) const`, `when(Key) const`, `cancel(Key)`, `wake(Key, uint64_t at)`, `through(uint64_t end, Fn&& run)` | Fixed stack min-heap (`Count = unsigned(Key::Count) > 0`); enum-ordered tie-break; strict rewind & same-tick recursion guards |

---

## 7. Mirrored JSON Configuration Reference & Override Recipes

### 7.1 `Engine/Config/Core/event_bus_config.json` (`engine::events::EventBusConfig`)

**Lookup key:** `registry.loadEngine<engine::events::EventBusConfig>("Core/EventBus")` (`EventBusConfig::loadDefaultConfig`).

| JSON Key | C++ Field | Default | Validation (`EventBus.hpp:121-139`) | Valid Range | Notes & Real Consumer Behavior |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `requireSchemaVersion(1u)` | `1` | Required schema guard |
| `default_ring_capacity` | `defaultRingCapacity` | `256` | `requirePowerOfTwoUint(..., 2u)` | Power of 2 `>= 2` | Overrides default capacity for payloads without `kRingCapacity`; raises (never lowers) payloads declaring `kRingCapacity` unless `runtimeRingCapacity` is passed |
| `max_wake_domains` | `maxWakeDomains` | `64` | `requireUintAtLeast(..., 1u, 65535u)` | `[1, 65535]` | Upper bound checked by `EventChannel::addWakeDomain()`; domains `>= 64` use `extraWakeDomains` |
| `max_concurrent_producers` | `maxConcurrentProducers` | `64` | `requireUintAtLeast(..., 1u)` | `>= 1` | Fast lock-free lanes clamped to `[1, 256]` (`kMaxFastProducerLanes`); threads beyond route via spin spill |
| `staging_chunk_bytes` | `stagingChunkBytes` | `512` | `requireUintAtLeast(..., 128u)` | `>= 128` | **Hint only:** `RawStagingChunk` is fixed at `512 B`; values `< 512` clamp to `512`, values `> 512` scale `slab0` chunk count (`minFromHint`) |
| `overflow_slab_chunks` | `overflowSlabChunks` | `64` | `requirePowerOfTwoUint(..., 1u)` | Power of 2 `>= 1` | Chunks per lock-free dynamically grown overflow slab (`64 * 512 B = 32 KiB/slab`) |
| `max_overflow_slabs` | `maxOverflowSlabs` | `16` | `requireUintAtLeast(..., 1u)` | `>= 1` | Maximum overflow slabs (`16 * 32 KiB = 512 KiB` default burst ceiling) |
| `min_base_staging_chunks` | `minBaseStagingChunks` | `32` | `requireUintAtLeast(..., 1u)` | `>= 1` | Minimum chunks pre-allocated in `slab0` (`32 * 512 B = 16 KiB`) |
| `extra_base_staging_chunks` | `extraBaseStagingChunks` | `16` | `requireUintAtLeast(..., 0u)` | `>= 0` | Extra chunks added atop `maxBaseChunks` in `slab0` |
| `default_overflow_policy` | `defaultOverflowPolicy` | `"strict_fail"` | `requireString` enum match | `"strict_fail" \| "drop_oldest_counted"` | Invalid strings trigger `ConfigErrorCode::RangeViolation` |

### 7.2 `Engine/Config/Core/system_scheduler_config.json` (`engine::tick::SystemSchedulerConfig`)

**Lookup key:** `registry.loadEngine<engine::tick::SystemSchedulerConfig>("Core/SystemScheduler")` (`SystemSchedulerConfig::loadDefaultConfig`).

| JSON Key | C++ Field | Default | Validation (`SystemScheduler.hpp:203-222`) | Valid Range | Notes |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `requireSchemaVersion(1u)` | `1` | Required schema guard |
| `allow_parallel` | `allowParallel` | `true` | `requireBool` | `true \| false` | Enables conflict-free parallel DAG wave dispatch |
| `measure_cpu_telemetry` | `measureCpuTelemetry` | `false` | `requireBool` | `true \| false` | Enables `steady_clock` timing & EWMA per domain (`false` avoids `clock_gettime` on empty ticks) |
| `ewma_alpha` | `ewmaAlpha` | `0.125` | `requireDouble(..., 1e-9, 1.0)` | `[1e-9, 1.0]` | Exponential moving average smoothing for `DomainStats::ewmaCpuUs` |
| `input_combat_hz` | `inputCombatHz` | `120` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::InputCombat` preset rate |
| `rigid_physics_hz` | `rigidPhysicsHz` | `120` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::RigidPhysics` preset rate |
| `rigid_physics_substeps` | `rigidPhysicsSubsteps` | `2` | `requireUintAtLeast(..., 1u)` | `>= 1` | Inner deterministic substeps per `RigidPhysics` tick |
| `animation_ik_hz` | `animationIkHz` | `120` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::AnimationIK` preset rate |
| `fluid_pavement_hz` | `fluidPavementHz` | `60` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::FluidPavement` preset rate |
| `audio_haptics_hz` | `audioHapticsHz` | `60` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::AudioHaptics` preset rate |
| `gas_atmosphere_hz` | `gasAtmosphereHz` | `30` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::GasAtmosphere` preset rate |
| `ai_htn_planning_hz` | `aiHtnPlanningHz` | `20` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::AiHtnPlanning` preset rate |
| `procedural_streaming_hz` | `proceduralStreamingHz` | `15` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::ProceduralStreaming` preset rate |
| `weather_clouds_hz` | `weatherCloudsHz` | `10` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::WeatherClouds` preset rate |
| `thermal_evaporation_hz` | `thermalEvaporationHz` | `2` | `requireUintAtLeast(..., 1u, 1e9)` | `[1, 1e9]` | `Domain::ThermalEvaporation` preset rate |
| `default_max_catch_up_steps` | `defaultMaxCatchUpSteps` | `4` | `requireUintAtLeast(..., 1u)` | `>= 1` | If `!= 4`, overrides ALL preset domains' catch-up caps uniformly; also fallback when `DomainConfig::maxCatchUpSteps == 0` |
| `max_causal_iterations` | `maxCausalIterations` | `4096` | `requireUintAtLeast(..., 1u)` | `>= 1` | Safety ceiling on cascading same-advance causal wakeups |
| `max_domains` | `maxDomains` | `64` | `requireUintAtLeast(..., 1u, 65535u)` | `[1, 65535]` | Total domain capacity (`<= 64` = single-word `DomainBitset`, `> 64` = dynamic overflow words) |

### 7.3 Production Override Recipes

#### Recipe A: Large-Scale World Simulation (512 Custom Domains + 4096-Event Contact Bursts + Telemetry)

```json
// Overrides/Core/event_bus_config.json
{
  "default_ring_capacity": 4096,
  "max_wake_domains": 512,
  "max_concurrent_producers": 256,
  "overflow_slab_chunks": 256,
  "max_overflow_slabs": 32,
  "min_base_staging_chunks": 128,
  "extra_base_staging_chunks": 64
}
```

```json
// Overrides/Core/system_scheduler_config.json
{
  "max_domains": 512,
  "measure_cpu_telemetry": true,
  "ewma_alpha": 0.1,
  "max_causal_iterations": 16384
}
```
*Note:* Keep `event_bus_config.json`'s `max_wake_domains` `>=` `system_scheduler_config.json`'s `max_domains` whenever custom domains `>= 64` subscribe to event wakeups!

#### Recipe B: High-Frequency Robotics / Haptics Research Profile (`1000 Hz` Rigid Physics + `4` Substeps)

```json
// Overrides/Core/system_scheduler_config.json
{
  "rigid_physics_hz": 1000,
  "rigid_physics_substeps": 4,
  "input_combat_hz": 1000,
  "default_max_catch_up_steps": 16
}
```

#### Recipe C: Resilient Live Telemetry / Stress Burst Policy (No Throw on Overrun)

```json
// Overrides/Core/event_bus_config.json
{
  "default_overflow_policy": "drop_oldest_counted",
  "default_ring_capacity": 1024
}
```
*Impact:* Slow diagnostic consumers never halt simulation; poll `droppedEvents()` on each channel to surface overrun alerts in HUD/telemetry.

---

## 8. Production C++20 Engineering Examples

### 8.1 Example 1: Full Multi-Rate Contract Pipeline with `routeEventToEntityOpen`, Cascading 0 Hz Wakeup & Presentation `alpha()`

```cpp
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>

namespace multirate_pipeline_example {

namespace ecs    = engine::ecs;
namespace fx     = engine::fx;
namespace events = engine::events;
namespace tick   = engine::tick;

struct DestructibleTrait {};
struct CombatSvc { float kineticScale = 1.0f; };

struct StrikeMsg {
    using Reply    = float; // Remaining structural integrity
    using Error    = int;
    using Services = CombatSvc;
    float joules = 0.f;
    Reply initial() const noexcept { return joules; }
};

struct MasonryWall {
    using Traits  = ecs::TraitsList<DestructibleTrait>;
    using Handles = ecs::Messages<StrikeMsg>;
    float integrityJ = 120.f;

    auto receive(const StrikeMsg&, const float& incomingJ) const {
        return fx::defer<float, int, CombatSvc>([hp = integrityJ, incomingJ](const CombatSvc& svc) {
            return fx::Result<float, int>::success(std::max(0.f, hp - incomingJ * svc.kineticScale));
        });
    }
};

inline void runCascadingPipeline() {
    // 1. Setup ECS world with one destructible wall entity.
    ecs::Registry world;
    world.registerComponent<MasonryWall>(/*priority=*/10);
    const ecs::Entity wall = world.create();
    assert(world.attach(wall, MasonryWall{120.f}));

    // 2. Setup EventBus & SystemScheduler.
    events::EventBus bus;
    tick::SystemScheduler sched(bus, /*enableParallel=*/true);

    // 3. Declare compile-time contracts & explicit GraphViz edges.
    using StrikeProducer  = tick::DomainContract<tick::Emits<events::CombatImpactEvent>, tick::Consumes<>>;
    using DamageEvaluator = tick::DomainContract<tick::Emits<events::MemberDetachedEvent>,
                                                 tick::Consumes<events::CombatImpactEvent>>;
    using FractureRunner  = tick::DomainContract<tick::Emits<>, tick::Consumes<events::MemberDetachedEvent>>;

    sched.wireEvent<events::CombatImpactEvent>(
        tick::Domain::InputCombat, tick::Domain::AiHtnPlanning, "CombatImpact", /*wakeConsumer=*/true);
    sched.wireEvent<events::MemberDetachedEvent>(
        tick::Domain::AiHtnPlanning, tick::Domain::FractureDeformation, "MemberDetached", /*wakeConsumer=*/true);

    auto impactCursor = bus.subscribe<events::CombatImpactEvent>();
    auto detachCursor = bus.subscribe<events::MemberDetachedEvent>();

    // 4. 120 Hz InputCombat emits a lethal 200 J impact on tick 6.
    sched.registerContractDomain<StrikeProducer>(
        tick::Domain::InputCombat, sched.presetFor(tick::Domain::InputCombat),
        fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>([wall](const tick::TickEnv& env) {
            if (env.get<tick::TickClockView>().domainTick == 6) {
                events::CombatImpactEvent ev{};
                ev.energyJ = 200.f;
                ev.hitZone = 2;
                auto r = tick::inTick(events::emit(ev, wall)).run(env);
                if (!r) return fx::Result<tick::TickOutcome, tick::TickError>::failure(r.error());
            }
            return fx::Result<tick::TickOutcome, tick::TickError>::success(tick::TickOutcome::keepRunning());
        }));

    // 5. 20 Hz AiHtnPlanning (woken immediately at exact 120 Hz timestamp!) routes impact -> Entity::dispatch
    //    -> conditionally emits cascading MemberDetachedEvent if wall shattered.
    const CombatSvc combatSvc{1.0f};
    sched.registerContractDomain<DamageEvaluator>(
        tick::Domain::AiHtnPlanning, sched.presetFor(tick::Domain::AiHtnPlanning),
        fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>(
            [&world, &combatSvc, &impactCursor](const tick::TickEnv& env) {
                auto pipe = events::routeEventToEntityOpen<events::CombatImpactEvent, StrikeMsg, DestructibleTrait>(
                    impactCursor,
                    [](const events::EventEnvelope<events::CombatImpactEvent>& e) {
                        return StrikeMsg{e.payload.energyJ};
                    },
                    [](const events::EventEnvelope<events::CombatImpactEvent>& e, float remainingIntegrity) {
                        events::MemberDetachedEvent det{};
                        det.parentEntity = e.target;
                        det.boneIndex    = e.payload.hitZone;
                        det.massKg       = 18.5f;
                        return events::emitIf(remainingIntegrity <= 0.f, det, e.target);
                    });
                const ecs::Context<CombatSvc> ectx{world, combatSvc};
                const auto combinedEnv = fx::makeEnv(env.get<events::EventRuntime>(), ectx);
                auto res = pipe.run(combinedEnv);
                if (!res)
                    return fx::Result<tick::TickOutcome, tick::TickError>::failure(
                        tick::TickError::fromEvent(res.error()));
                return fx::Result<tick::TickOutcome, tick::TickError>::success(tick::TickOutcome::keepRunning());
            }));

    // 6. 0 Hz EventDriven FractureDeformation sleeps at 0% CPU until woken by MemberDetachedEvent!
    uint32_t collapses = 0;
    sched.registerContractDomain<FractureRunner>(
        tick::Domain::FractureDeformation, sched.presetFor(tick::Domain::FractureDeformation),
        fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>([&detachCursor, &collapses](const tick::TickEnv& env) {
            assert(env.get<tick::TickClockView>().wokenByEvent);
            auto r = tick::inTick(events::forEachEvent(detachCursor,
                [&collapses](const events::EventEnvelope<events::MemberDetachedEvent>&) {
                    ++collapses;
                    return fx::unit<events::EventError, events::EventRuntime>();
                })).run(env);
            if (!r) return fx::Result<tick::TickOutcome, tick::TickError>::failure(r.error());
            return fx::Result<tick::TickOutcome, tick::TickError>::success(tick::TickOutcome::keepRunning());
        }));

    // 7. VariableFrame PresentationRender reads exact sub-step interpolation alpha().
    double lastAiAlpha = 0.0;
    sched.registerEffectDomain(
        tick::Domain::PresentationRender, sched.presetFor(tick::Domain::PresentationRender),
        fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>([&lastAiAlpha](const tick::TickEnv& env) {
            lastAiAlpha = env.get<tick::TickClockView>().scheduler->alpha(tick::Domain::AiHtnPlanning);
            return fx::Result<tick::TickOutcome, tick::TickError>::success(tick::TickOutcome::keepRunning());
        }));

    // Step 10 frames at 60 Hz:
    const events::SimTimeNs frame60Ns = tick::TickRate::hz(60).timeForTick(1);
    for (int f = 0; f < 10; ++f)
        (void)sched.stepFrame(frame60Ns);

    assert(collapses == 1u);
    assert(sched.stats(tick::Domain::FractureDeformation).ticksExecuted == 1u);
    assert(lastAiAlpha >= 0.0 && lastAiAlpha <= 1.0);
    const std::string dot = sched.exportTopologyDot();
    assert(dot.find("MemberDetached [wake]") != std::string::npos);
}

} // namespace multirate_pipeline_example
```

---

### 8.2 Example 2: Speculative Rollback, Zero-Alloc `snapshotInto`/`restore`, `1T == 18T` Parity & `>64` Custom Domain IDs

```cpp
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/SystemScheduler.hpp"
#include <cassert>
#include <cstdint>
#include <vector>

namespace rollback_and_high_domains_example {

namespace fx     = engine::fx;
namespace events = engine::events;
namespace tick   = engine::tick;

struct CustomSensorPing {
    static constexpr size_t kRingCapacity = 128;
    uint32_t zoneId = 0;
    float    signal = 0.f;
};

struct RollbackState {
    uint64_t accumulator = 0;
    events::EventCursor<CustomSensorPing> sensorCursor{};
};

inline uint64_t simulateWithRollback(bool parallelMode) {
    // Configure both EventBus and SystemScheduler for 128 domains (>64 overflow DomainBitset & extraWakeDomains).
    events::EventBusConfig busCfg{};
    busCfg.maxWakeDomains = 128u;
    events::EventBus bus(busCfg);
    bus.registerEvent<CustomSensorPing>(events::OverflowPolicy::StrictFail, /*runtimeRingCapacity=*/256u);

    tick::SystemSchedulerConfig schedCfg{};
    schedCfg.allowParallel = parallelMode;
    schedCfg.maxDomains    = 128u;
    tick::SystemScheduler sched(bus, schedCfg);

    constexpr tick::DomainId kProducerDom = 70u; // > 64 -> exercises DomainBitset::extra[]!
    constexpr tick::DomainId kConsumerDom = 95u; // > 64 -> exercises EventChannel::extraWakeDomains!

    RollbackState state{};
    state.sensorCursor = bus.subscribe<CustomSensorPing>();
    sched.wakeOnEvent<CustomSensorPing>(kConsumerDom);

    tick::DomainConfig prodCfg{};
    prodCfg.id           = kProducerDom;
    prodCfg.name         = "HighZoneEmitter";
    prodCfg.mode         = tick::TickMode::FixedRate;
    prodCfg.rate         = tick::TickRate::hz(120);
    prodCfg.priority     = 10;
    prodCfg.writes       = tick::mask(tick::Resource::AiWorldState);
    prodCfg.parallelSafe = true;

    tick::DomainConfig consCfg{};
    consCfg.id           = kConsumerDom;
    consCfg.name         = "HighZoneResponder";
    consCfg.mode         = tick::TickMode::EventDriven;
    consCfg.rate         = tick::TickRate::eventDriven();
    consCfg.priority     = 20;
    consCfg.writes       = tick::mask(tick::Resource::AudioState); // Disjoint from prodCfg -> parallel wave safe
    consCfg.startAsleep  = true;
    consCfg.parallelSafe = true;

    sched.registerEffectDomain(prodCfg, fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>(
        [](const tick::TickEnv& env) {
            const auto& clk = env.get<tick::TickClockView>();
            if ((clk.domainTick % 5u) == 0u) {
                CustomSensorPing ping{uint32_t(clk.domainTick), 1.5f};
                auto r = tick::inTick(events::emit(ping)).run(env);
                if (!r) return fx::Result<tick::TickOutcome, tick::TickError>::failure(r.error());
            }
            return fx::Result<tick::TickOutcome, tick::TickError>::success(tick::TickOutcome::keepRunning());
        }));

    sched.registerEffectDomain(consCfg, fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>(
        [&state](const tick::TickEnv& env) {
            auto r = tick::inTick(events::forEachEvent(state.sensorCursor,
                [&state](const events::EventEnvelope<CustomSensorPing>& ev) {
                    state.accumulator = (state.accumulator ^ (ev.sequence * 0x9e3779b97f4a7c15ull)) + ev.payload.zoneId;
                    return fx::unit<events::EventError, events::EventRuntime>();
                })).run(env);
            if (!r) return fx::Result<tick::TickOutcome, tick::TickError>::failure(r.error());
            return fx::Result<tick::TickOutcome, tick::TickError>::success(tick::TickOutcome::keepRunning());
        }));

    // Advance 30 frames (0.5 s), then capture reusable zero-alloc rollback checkpoint (INCLUDING EventCursor!).
    sched.advanceTo(tick::TickRate::hz(60).timeForTick(30));

    tick::SchedulerSnapshot snap{};
    snap.busSnapshot.headers.reserve(8);
    snap.busSnapshot.payloadBytes.reserve(16u * 1024u);
    sched.snapshotInto(snap);
    const RollbackState savedState = state; // CRITICAL: always save consumer EventCursor alongside SchedulerSnapshot!

    // Speculative forward branch to frame 60:
    sched.advanceTo(tick::TickRate::hz(60).timeForTick(60));
    const uint64_t digestRun1 = sched.digest() ^ state.accumulator;

    // Roll back in-place (0 heap allocs) and replay to frame 60:
    sched.restore(snap);
    state = savedState;
    sched.advanceTo(tick::TickRate::hz(60).timeForTick(60));
    const uint64_t digestRun2 = sched.digest() ^ state.accumulator;

    assert(digestRun1 == digestRun2);
    return digestRun2;
}

inline void verifySerialVsParallelRollback() {
    const uint64_t dSerial   = simulateWithRollback(false);
    const uint64_t dParallel = simulateWithRollback(true);
    assert(dSerial == dParallel);
}

} // namespace rollback_and_high_domains_example
```

---

### 8.3 Example 3: Composed `fx::Env` + `fx::bracket` + `SmallEffect` Batch + Per-Owner `Deadlines<Key>` Combat State Machine

```cpp
#include "Engine/Core/Deadlines.hpp"
#include "Engine/Core/Effect.hpp"
#include "Engine/Core/SimulationTime.hpp"
#include <array>
#include <cassert>
#include <cstdint>

namespace deadlines_and_effects_example {

namespace fx   = engine::fx;
namespace core = engine::core;

// Enum order breaks timestamp ties deterministically: ParryClose ALWAYS fires before RecoveryEnd if equal!
enum class DuelTimer : uint8_t {
    WindupComplete = 0,
    ParryWindowClose,
    HitConfirmExpire,
    RecoveryEnd,
    Count
};

struct DuelActorClock {
    core::Deadlines<DuelTimer> timers{};
    bool parryActive    = false;
    bool inRecovery     = false;
    uint32_t transitions = 0;

    void beginParry(uint64_t nowTick) {
        parryActive = true;
        // Schedule window close 18 ticks later (~150 ms at canonical SimulationHz = 120 Hz)
        timers.wake(DuelTimer::ParryWindowClose, nowTick + 18u);
        timers.wake(DuelTimer::RecoveryEnd, nowTick + 36u);
    }

    void advanceToTick(uint64_t targetTick) {
        timers.through(targetTick, [&](DuelTimer key, uint64_t atTick) {
            ++transitions;
            switch (key) {
                case DuelTimer::ParryWindowClose:
                    parryActive = false;
                    inRecovery  = true;
                    // Valid: schedule a strictly LATER enum key at the SAME tick, or any key at atTick + 1.
                    timers.wake(DuelTimer::HitConfirmExpire, atTick);
                    break;
                case DuelTimer::HitConfirmExpire:
                    break;
                case DuelTimer::RecoveryEnd:
                    inRecovery = false;
                    break;
                default:
                    break;
            }
        });
    }
};

// Pure algebraic effect pipeline with capability lifting, bracket guard, and zero-alloc SmallEffect batch.
struct EffortSvc { float reserveJ = 80.f; };
struct PostureSvc { float balance = 0.92f; };
using DuelEnv = fx::Env<EffortSvc, PostureSvc>;
enum class ActionFault : uint8_t { Exhausted, Unbalanced };

inline void runDuelEffectsAndDeadlines() {
    DuelActorClock duel{};
    duel.beginParry(/*nowTick=*/10u);
    assert(duel.timers.pending(DuelTimer::ParryWindowClose));
    assert(duel.timers.first() == 28u);

    duel.advanceToTick(28u); // Fires ParryWindowClose then HitConfirmExpire (same tick, enum order!)
    assert(!duel.parryActive && duel.inRecovery && duel.transitions == 2u);

    duel.advanceToTick(46u); // Fires RecoveryEnd
    assert(!duel.inRecovery && duel.transitions == 3u && duel.timers.first() == core::Deadlines<DuelTimer>::never);

    // Narrow capability effects lifted cleanly into DuelEnv:
    auto checkEffort = fx::fromService<float, ActionFault, EffortSvc>(
        [](const EffortSvc& e) { return e.reserveJ; })
        .ensure([](float j) { return j >= 25.f; }, ActionFault::Exhausted)
        .lift<DuelEnv>();

    auto checkPosture = fx::fromService<float, ActionFault, PostureSvc>(
        [](const PostureSvc& p) { return p.balance; })
        .ensure([](float b) { return b >= 0.5f; }, ActionFault::Unbalanced)
        .lift<DuelEnv>();

    int leasedSlots = 0;
    auto guardedAttack = fx::bracket(
        fx::defer<uint32_t, ActionFault, DuelEnv>([&leasedSlots](const DuelEnv&) {
            ++leasedSlots;
            return fx::Result<uint32_t, ActionFault>::success(7u);
        }),
        [eff = fx::all(std::move(checkEffort), std::move(checkPosture))](uint32_t) {
            return eff.map([](const std::tuple<float, float>& t) {
                return std::get<0>(t) * std::get<1>(t);
            });
        },
        [&leasedSlots](uint32_t, const DuelEnv&) { --leasedSlots; });

    // Type-erase into inline 128 B SmallEffect array and execute with runBatch (0 heap allocs):
    std::array<fx::SmallEffect<float, ActionFault, DuelEnv, 128>, 1> batch{ std::move(guardedAttack) };
    std::array<fx::Result<float, ActionFault>, 1> out{ fx::Result<float, ActionFault>::success(0.f) };

    const EffortSvc effort{80.f};
    const PostureSvc posture{0.92f};
    const DuelEnv env = fx::makeEnv(effort, posture);

    const size_t ok = fx::runBatch(std::span<const fx::SmallEffect<float, ActionFault, DuelEnv, 128>>{batch},
                                   env, std::span{out});
    assert(ok == 1u && leasedSlots == 0 && out[0] && out[0].value() > 73.f);
}

} // namespace deadlines_and_effects_example
```

---

### 8.4 Example 4: 18-Core Multi-Producer Burst Staging, Oversized `LargeSpillStorage` Event & `DropOldestCounted` Overrun Audit

This example exercises the exact multi-core staging concurrency contract: 18 Apple Silicon worker threads simultaneously publishing out-of-order events into a pre-registered `EventBus` via `jobs::parallelFor`, alongside an oversized `>496 B` payload (automatically routed to `LargeSpillStorage`) and a `DropOldestCounted` diagnostic channel auditing consumer lag cleanly.

```cpp
#include "Engine/Core/EventBus.hpp"
#include "Engine/Core/Jobs.hpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <cstdio>

namespace multicore_burst_example {

namespace events = engine::events;
namespace jobs   = engine::jobs;
namespace ecs    = engine::ecs;

// Standard compact payload (fits in 512 B RawStagingChunk -> wait-free 0-lock staging!).
struct AcousticRayHit {
    static constexpr size_t kRingCapacity = 1024;
    uint32_t emitterId = 0;
    float    energyDb  = 0.f;
    float    delayMs   = 0.f;
};

// Oversized payload: sizeof(Envelope) = 32 + 576 = 608 B > 496 B -> automatically uses LargeSpillStorage!
struct LargeNavPatchEvent {
    static constexpr size_t kRingCapacity = 16;
    uint32_t tileX = 0;
    uint32_t tileY = 0;
    std::array<float, 142> heightSamples{}; // 568 B -> total payload 576 B
};
static_assert(sizeof(events::EventEnvelope<LargeNavPatchEvent>) > 496u);

inline void runEighteenCoreBurstDemo() {
    events::EventBusConfig cfg{};
    cfg.defaultRingCapacity    = 256u;
    cfg.maxConcurrentProducers = 64u;
    cfg.defaultOverflowPolicy  = events::OverflowPolicy::StrictFail;

    events::EventBus bus(cfg);

    // 1. Pre-register ALL channels BEFORE launching parallel worker threads (mandatory for 0-alloc wait-free staging!).
    bus.registerEvent<AcousticRayHit>(events::OverflowPolicy::StrictFail, /*runtimeRingCapacity=*/1024u);
    bus.registerEvent<LargeNavPatchEvent>(events::OverflowPolicy::DropOldestCounted, /*runtimeRingCapacity=*/16u);

    auto fastCursor = bus.subscribe<AcousticRayHit>();
    auto slowCursor = bus.subscribe<LargeNavPatchEvent>();

    // 2. Fan out 512 deliberately out-of-order ray hits across ALL 18 Apple Silicon cores concurrently!
    constexpr size_t kRays = 512;
    const bool parOk = jobs::parallelFor(kRays, /*grain=*/16, [&](size_t i) {
        AcousticRayHit hit{};
        hit.emitterId = uint32_t(i);
        hit.energyDb  = 60.f - float(i & 31u);
        hit.delayMs   = float(i) * 0.05f;

        // Deliberately reversed causal timestamps across cores: flush() MUST produce identical sorted output!
        const events::SimTimeNs ts = uint64_t(kRays - 1u - i) * 1000ull;
        const events::DomainId dom = events::DomainId(i & 7u);
        const auto res = bus.tryPublish<AcousticRayHit>(ts, dom, hit, ecs::Entity{uint32_t(i), 1u}, uint16_t(i));
        assert(static_cast<bool>(res));
    });
    assert(parOk);

    // 3. Wave-barrier flush on owner thread: bottom-up 0-alloc stable merge sort restores exact causal order.
    const uint32_t committed = bus.flush();
    assert(committed == kRays);

    const auto slice = bus.drain(fastCursor);
    assert(slice.size() == kRays);
    for (size_t i = 1; i < slice.size(); ++i) {
        assert(slice[i - 1].simTimeNs <= slice[i].simTimeNs);
        assert(slice[i - 1].sequence < slice[i].sequence);
    }

    // 4. Exercise oversized LargeSpillStorage + DropOldestCounted consumer overrun audit:
    //    Push 24 nav patches into a 16-slot ring across two flushes before slowCursor drains.
    for (uint32_t wave = 0; wave < 2; ++wave) {
        for (uint32_t k = 0; k < 12; ++k) {
            LargeNavPatchEvent patch{};
            patch.tileX = wave * 12u + k;
            const auto r = bus.tryPublish<LargeNavPatchEvent>(uint64_t(patch.tileX) * 100ull, 7, patch);
            assert(static_cast<bool>(r));
        }
        assert(bus.flush() == 12u);
    }

    // slowCursor lags by 24 > 16: DropOldestCounted snaps cursor to newest 16 (tileX = 8..23) and counts 8 drops!
    const auto navRes = bus.tryDrain(slowCursor);
    assert(static_cast<bool>(navRes));
    const auto& navSlice = navRes.value();
    assert(navSlice.size() == 16u);
    assert(navSlice[0].payload.tileX == 8u);
    assert(navSlice[15].payload.tileX == 23u);
    std::printf("Verified 18-core burst (%u sorted rays) + oversized DropOldestCounted (%zu latest patches)\n",
                committed, navSlice.size());
}

} // namespace multicore_burst_example
```

---

## 9. Apple M5 Max Telemetry, Memory Footprint & Comparison vs. UE 5.9

All OrraMetal numbers below are verified on **Apple M5 Max** via `tests/EventTickSchedulerTest.cpp` and recorded in `ARCHITECTURE.md:87`:

| Benchmark / Metric | OrraMetal (Measured M5 Max) | Heap Allocs | UE 5.9 Equivalent (`FTickTaskManager` / Multicast Delegates) | Advantage |
|---|---:|---:|---:|---:|
| Empty-wave `EventBus::flush()` (8 channels) | **0.94 ns / call** | **0** | ~150–400 ns (tick group barrier + empty delegate lists) | **160–425x** |
| `EventBus` ordered publish + flush (Fast Path 1, 160/batch) | **7.48 ns / event** (**133.7 M ev/s**) | **0** | ~180–600 ns / broadcast (`FMulticastScriptDelegate` / mutex queue) | **24–80x** |
| `SystemScheduler::stepFrame()` (11 domains, 60 Hz frame, serial) | **0.17 µs / frame** | **0** | ~85–320 µs / frame (`FTickFunction` graph sorting & dispatch) | **500–1,880x** |
| `SystemScheduler::stepFrame()` (11 domains, parallel DAG waves) | **1.04 µs / frame** | **0** | ~180–550 µs / frame (`FTaskGraphInterface` + tick prerequisites) | **170–530x** |
| Per-channel RAM (`EventChannel<CombatImpactEvent>`) | **~21 KiB** (`< 32 KiB` asserted) | Pooled | Legacy fixed-lane bus `209 KiB` (10x reduction!) | **10x leaner** |
| O(live) `EventBus::Snapshot` (8 channels, 15 live events) | **< 4 KiB** (~1.2 KiB payload) | **0** on reuse | Legacy full-channel clone `1.4 MiB` | **350x smaller** |
| Multi-rate clock drift over 10 s (`120 / 240 / 60 / 30 / 20 / 15 / 10 / 2 / 23.976 Hz`) | **0 ns exact** (`__uint128_t`) | **0** | Sub-millisecond float accumulator drift (`DeltaSeconds`) | **Bit-exact** |

```mermaid
xychart-beta
    title "Scheduling & Event Dispatch Overhead: OrraMetal vs UE 5.9 (microseconds, lower is better)"
    x-axis ["Empty Flush (x1000)", "160 Ev Batch", "11-Dom Serial", "11-Dom Parallel"]
    y-axis "Microseconds (us)" 0 --> 320
    bar [0.94, 1.20, 0.17, 1.04]
    bar [250.0, 48.0, 180.0, 310.0]
```
*(Series 1 = OrraMetal M5 Max measured; Series 2 = representative UE 5.9 macOS baselines. Empty Flush scaled to 1,000 calls = 0.94 µs vs ~250 µs.)*

---

## 10. Concurrency Contract, Subtle Implementation Nuances & Troubleshooting Playbook

### 10.1 Strict Threading Rules

1. **Pre-Register Every Event Channel Before Parallel Waves:** `EventBus::tryPublish()` (and `events::emit()`) is **wait-free and thread-safe** ONLY when the channel was already created via `bus.registerEvent<Payload>()` or `sched.registerContractDomain<...>()` during setup. Calling `bus.publish()` on an unregistered type from parallel workers races on `channels.resize()`.
2. **Owner-Thread Only for `EventBus::flush()`, `SystemScheduler::advanceTo()`, `snapshotInto()`, `restore()`:** Never invoke `flush()` while workers are still publishing into the active wave.
3. **Always Save Consumer `EventCursor<P>` Alongside `SchedulerSnapshot`:** `EventBus::restore(snap)` rewinds `committedSerial` to the snapshot value; if a caller keeps an un-restored `EventCursor` whose `seen > committedSerial`, the next `tryDrain()`/`tryPeek()` immediately returns `EventError::CursorAhead`!
4. **Keep `TickEffect` Closures `<= 128` Bytes:** `TickEffect` uses `SmallEffect<..., 128>`. Capture a pointer to a domain state struct rather than copying large buffers or `std::array`s by value into the lambda.

### 10.2 Subtle Header-vs-Config Findings & Implementation Nuances

1. **`EventBusConfig::staging_chunk_bytes` Is a Pool-Sizing Hint, NOT a Dynamic Chunk Size (`EventBus.hpp:155, 229-236, 291, 313-315`):**
   - `RawStagingChunk` has compile-time fixed size `kChunkBytes = 512` (`496 B` payload capacity). `StagingChunkPool` clamps `stagingChunkBytesHint = max(cfg.stagingChunkBytes, 512u)` and uses it ONLY to scale the minimum number of 512 B chunks pre-allocated in `slab0`. Setting `"staging_chunk_bytes": 128` passes JSON validation (`>= 128`) without changing `sizeof(RawStagingChunk)`; envelopes `> 496 B` or `alignof > 16` always spill into `LargeSpillStorage`.
2. **`EventBusConfig::max_concurrent_producers` Clamps Fast Lanes to `256` (`EventBus.hpp:159, 399`):**
   - JSON accepts any `>= 1` (ceiling-free), while `BusSharedState` clamps lock-free `activeProducerLanes` to `[1, 256]` (`kMaxFastProducerLanes`). Additional concurrent threads never fail or alias — they seamlessly route through the `yield`-backed `tryStageSpill()` path.
3. **`EventBus::publishImmediate()` Return Value Only Reports Domains `0..63` (`EventBus.hpp:96-100, 1451-1457`):**
   - `FlushWakeup::domainMask` is a 64-bit mask. `EventBus::flush(onWake)` wakes **both** `domainMask` (`0..63`) and `extraWakeDomainList()` (`64..65534`), whereas callers manually inspecting `publishImmediate()`'s returned `FlushWakeup` only observe domains `< 64`.
4. **`EventBusConfig::default_ring_capacity` Only Raises (Never Lowers) Payloads Declaring `kRingCapacity` (`EventBus.hpp:1308-1321`):**
   - For canonical payloads declaring `static constexpr size_t kRingCapacity` (e.g., `RigidContactEvent = 512`), `resolveChannelCapacity()` takes `std::max(Capacity, config_.defaultRingCapacity)`. To shrink such a channel below its compiled default, explicitly pass `runtimeRingCapacity` to `bus.registerEvent<P>(policy, runtimeRingCapacity)`.
5. **`SystemScheduler::conflicts()` Exempts `asyncIOLane` From Resource Mask Overlap (`SystemScheduler.hpp:488-494`):**
   - If either domain has `asyncIOLane == true` (and both have `parallelSafe == true`), `conflicts()` returns `false` **before** testing `reads`/`writes` bitmasks! Ensure `asyncIOLane` domains (such as `CheckpointIO`) operate only on snapshot buffers or thread-safe state rather than relying on `Resource` masks to serialize them against CPU waves.
6. **`SystemSchedulerConfig::default_max_catch_up_steps != 4` Overrides All Per-Domain Preset Caps (`SystemScheduler.hpp:1148-1150`):**
   - Leaving `default_max_catch_up_steps` at `4` preserves each domain's bespoke preset (`4, 3, 2, 1, 8`). Setting it to any other value (e.g., `6` or `3`) uniformly overwrites every preset domain's catch-up cap (except `PresentationRender`, which stays `1`).
7. **`SystemScheduler::advanceBySeconds(double)` Does Not Guard `NaN` (`SystemScheduler.hpp:860-864`):**
   - `if (seconds < 0.0)` evaluates `false` for `NaN`, casting `NaN` to `SimTimeNs` (UB). Validate `std::isfinite(dt) && dt >= 0.0` at the host boundary (note `DecimaEngineHost::advanceFrame` uses `!(dt >= 0.0)` which DOES reject `NaN`).
8. **Over-Capacity Multi-Lane `flush()` Under `DropOldestCounted` (`EventBus.hpp:965-971`):**
   - On consumer drain overrun, `DropOldestCounted` strictly discards the oldest committed events (`available - ringCap`). However, if total staged events across lanes in a **single wave** exceed `ringCap`, `flush()` caps gather at `total < ringCap` in lane order before sorting — size `ringCap` to at least 2x your peak single-wave burst!

### 10.3 Troubleshooting Playbook

| Symptom | Root Cause | Verified Fix |
|---|---|---|
| `events::emit()` returns `EventError::ChannelUnregistered` | Channel was not registered before `tryPublish()` / `emit()` ran inside a tick. | Call `bus.registerEvent<Payload>()` or `sched.registerContractDomain<DomainContract<Emits<Payload>, ...>>()` during startup. |
| `EventError::CursorAhead` right after rollback | Called `sched.restore(snap)` / `bus.restore(snap)` without restoring the consumer's `EventCursor<P>` value! | Store all `EventCursor<P>` structs in your rollback checkpoint state alongside `SchedulerSnapshot`. |
| `EventError::ConsumerOverrun` on slow 2 Hz domain | 120 Hz producer pushed `> ringCap` events in 0.5 s before the 2 Hz domain drained its cursor. | Increase channel capacity via `bus.registerEvent<P>(policy, 1024u)` or override `default_ring_capacity` in `event_bus_config.json`. |
| Compile error: `"Callable exceeds SmallEffect inline buffer"` | Lambda passed to `registerEffectDomain()` captures `> 128` bytes. | Store domain state in a struct and capture a single pointer/reference (`8 B`) in the tick lambda. |
| `EventChannel::addWakeDomain` throws `std::out_of_range` | Domain ID `>= 64` registered while `event_bus_config.json` still has `"max_wake_domains": 64`. | Raise BOTH `event_bus_config.json::max_wake_domains` AND `system_scheduler_config.json::max_domains` to match. |
| `EventDriven` domain wakes 1 ns late (`nextNs + 1`) | Domain emitted an event that woke *itself* (or another domain executing in the **same** wave), triggering anti-infinite-loop self-wake deferral (`SystemScheduler.hpp:972-973`). | Expected safety behavior; to wake at identical `nextNs`, place producer and consumer in conflicting waves (e.g., consumer reads resource written by producer) so consumer runs in the subsequent wave at `nextNs`. |
| `Deadlines::wake` throws `"Rewound or recursive local deadline"` | Callback inside `through()` scheduled `at < now`, `at == never`, or scheduled `key <= dispatch` at `at == now`. | Schedule same-tick follow-ups only on strictly higher enum keys (`key > dispatch`), or advance timestamp by `+ 1`. |
| `DomainStats::ewmaCpuUs` and `totalCpuNs` stay `0` | `measure_cpu_telemetry` defaults to `false` in `system_scheduler_config.json`. | Call `sched.setTelemetryEnabled(true)` or override `"measure_cpu_telemetry": true`. |
| Parallel wave runs serially (`summary.parallelWaves == 0`) | Either `allow_parallel` is `false`, `parallelSafe == false` on one domain, or their `Resource` read/write masks overlap (`writes & (reads \| writes) != 0`). | Inspect `reads`/`writes` bitmasks and verify `parallelSafe = true` on all co-scheduled domains. |
| Unexpected heap allocation during parallel wave error storm | Single substepped domain emitted `> 8` errors in one tick, spilling into `WorkerSlot::overflowWaveErrors`. | Reserve `overflowWaveErrors` or fix recurring fault; `<= 8` errors/tick stay 100% inline (`0 allocs`). |
