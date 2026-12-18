# Chapter 4: Typed Effects, Messages & Independent Multi-Rate Ticks

> **Reading Time:** ~20 minutes  
> **Audience:** Gameplay programmers, physics/combat/audio/AI engineers, and networking/replay architects  
> **What You Will Learn:** How `engine::fx::Effect` replaces hidden globals and C++ exceptions with pure composable value descriptions, how `engine::events::EventBus` delivers lock-free causal messaging at `7.48 ns/event` (`133.7M events/sec`), how `engine::tick::SystemScheduler` drives 13 independent domains across `120 Hz`, `240 Hz` substeps, `60..2 Hz`, `0 Hz EventDriven`, and `VariableFrame` with zero drift, how a **Sword Strike / Arrow Hit** ripples cleanly across 6 independent systems, and why deterministic snapshots and rollback fall out almost for free.  
> **Primary Headers Referenced:** `Engine/Core/Effect.hpp`, `Engine/Core/EventBus.hpp`, `Engine/Core/SystemScheduler.hpp`, `Engine/Core/Entity.hpp`, `Engine/Combat/DamageModel.hpp`, `Engine/Combat/PartBreakSystem.hpp`, `Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp`, `Engine/Audio/SpatialAudioEngine.hpp`, `Engine/Camera/CameraDirector.hpp`

---

## Table of Contents

1. [Why This Exists: The Monolithic `Tick(dt)` & Delegate Spaghetti Problem](#1-why-this-exists-the-monolithic-tickdt--delegate-spaghetti-problem)
2. [The Plain-English Mental Model: Sealed Recipes, Pneumatic Tubes & Air-Traffic Control](#2-the-plain-english-mental-model-sealed-recipes-pneumatic-tubes--air-traffic-control)
3. [Layer 1: `engine::fx` — Pure Typed Algebraic Effects (`Effect`, `Result`, `Env`, `SmallEffect`)](#3-layer-1-enginefx--pure-typed-algebraic-effects-effect-result-env-smalleffect)
4. [Layer 2: `engine::events` — Wait-Free Causal `EventBus` & Entity Routing](#4-layer-2-engineevents--wait-free-causal-eventbus--entity-routing)
5. [Layer 3: `engine::tick` — Independent Rational Clocks & Conflict-Free Parallel Waves](#5-layer-3-enginetick--independent-rational-clocks--conflict-free-parallel-waves)
6. [Domain Sleep & Event-Wakeup Lifecycle State Machine](#6-domain-sleep--event-wakeup-lifecycle-state-machine)
7. [End-to-End Causal Trace: Sword Strike / Arrow Hit Crossing 6 Independent Systems](#7-end-to-end-causal-trace-sword-strike--arrow-hit-crossing-6-independent-systems)
8. [Decision Tree: Which Communication or Timing Primitive Should I Use?](#8-decision-tree-which-communication-or-timing-primitive-should-i-use)
9. [Deterministic Snapshots, `digest()` Verification & Rollback Intuition](#9-deterministic-snapshots-digest-verification--rollback-intuition)
10. [Progressive Code Walkthrough: Level 1 -> Level 2 -> Production Pattern](#10-progressive-code-walkthrough-level-1---level-2---production-pattern)
11. [What NOT to Do: Six Event & Scheduling Anti-Patterns](#11-what-not-to-do-six-event--scheduling-anti-patterns)
12. [Where to Go Next](#12-where-to-go-next)

---

## 1. Why This Exists: The Monolithic `Tick(dt)` & Delegate Spaghetti Problem

Almost every traditional game engine starts with one tempting loop:

```cpp
// The classic trap:
void updateWorld( float dt ) {
    input.update( dt );
    physics.update( dt );   // calls combat->onHit() directly inside solver callback!
    combat.update( dt );    // calls audio->playClang() and camera->addShake() directly!
    ai.update( dt );        // runs at 60 Hz even though guards only rethink at 20 Hz!
    weather.update( dt );   // runs at 60 Hz even though clouds barely move in 100 ms!
    fracture.update( dt );  // polls empty debris queues 60 times a second when nothing broke!
}
```

Watch what breaks as soon as the project scales to 18 CPU cores and 60 FPS open-world play:
1. **Re-entrancy bugs & data races:** Physics invokes a delegate that destroys an entity whose rigid body Physics is still iterating over. Moving Physics onto worker threads turns every delegate into a mutex deadlock or undefined behavior.
2. **Wrong update rates everywhere:** Combat parry windows and rigid contacts need **120–240 Hz** precision, while fabric evaporation needs **2 Hz** and structural fracture needs **0 Hz** until an impact actually happens. Forcing one rate onto everything either wastes CPU or ruins physics fidelity.
3. **Floating-point clock drift:** Summing `time += 1.0f / 60.0f` drifts irreversibly over an hour-long session, desynchronizing replays, animations, and multiplayer rollback.
4. **Hidden global dependencies:** Functions reach into singletons (`AudioManager::get()`, `World::instance()`), making unit testing, deterministic replay, and parallel scheduling nearly impossible.

OrraMetal solves all four with three tightly integrated, zero-allocation primitives in `Engine/Core/`:
- **`engine::fx`** (`Effect.hpp`) — explicit, pure descriptions of computation with typed errors and typed service requirements.
- **`engine::events`** (`EventBus.hpp`) — wait-free multi-producer staging + deterministic causal wave-barrier commit.
- **`engine::tick`** (`SystemScheduler.hpp`) — 13 independent rational-rate domains executed in conflict-free parallel DAG waves.

---

## 2. The Plain-English Mental Model: Sealed Recipes, Pneumatic Tubes & Air-Traffic Control

Picture a modern international airport running 13 specialist teams simultaneously:

1. **Sealed Work Orders (`engine::fx::Effect<Value, Error, Services, F>`)**
   - Instead of letting a mechanic wander onto the runway and grab whatever wrench is lying around, every task is written as a **sealed work order** stating three facts right on the envelope:
     - What **result** it produces (`Value`, e.g., `TickOutcome` or `DamageReply`).
     - What **failures** can happen (`Error`, e.g., `EventError::RingOverflow` or `TickError`).
     - Which **authorized toolkits** it needs (`Services`, e.g., `fx::Env<TickClockView, EventRuntime>`).
   - Writing down an `Effect` does **nothing yet** — you can compose, transform, combine, or test it cleanly, and it executes only when handed the exact `Services` at `.run(env)`.

2. **Wait-Free Pneumatic Tubes (`engine::events::EventBus`)**
   - While 18 workers run in parallel during a wave, nobody ever walks into another team's office to mutate their spreadsheets.
   - Instead, each worker thread owns a **private, lock-free staging chute** (`LanePool` + 512 B `RawStagingChunk`). Dropping a capsule (`CombatImpactEvent`, `MemberDetachedEvent`, `HtnAlertEvent`) takes ~7 nanoseconds with **zero mutexes and zero `malloc`**.
   - When the wave finishes, the central mailroom (`EventBus::flush()`) gathers all chutes, sorts capsules strictly by **causal timestamp -> source workshop -> local order -> target entity**, deposits them into power-of-2 ring buffers, and rings the alarm bell for any sleeping `0 Hz` workshops that subscribed!

3. **Air-Traffic Control (`engine::tick::SystemScheduler`)**
   - Each workshop runs on its **own exact rational clock** (`120 Hz`, `240 Hz` substeps, `60 Hz`, `30 Hz`, `20 Hz`, `15 Hz`, `10 Hz`, `2 Hz`, or `0 Hz EventDriven`).
   - Before launching a wave at timestamp `T`, Air-Traffic Control checks each due workshop's **read/write `Resource` bitmask** (`RigidBodies`, `CombatState`, `AudioState`, `AiWorldState`). Any workshops whose bitmasks do **not** collide launch **simultaneously in parallel** across `AllCoreRuntime`!
   - When a workshop finishes calm work (like `FluidPavement` on dry streets), it simply returns `TickOutcome::sleepUntilEvent()` and burns **0% CPU** until rain or a footstep wakes it!

---

## 3. Layer 1: `engine::fx` — Pure Typed Algebraic Effects (`Effect`, `Result`, `Env`, `SmallEffect`)

`Engine/Core/Effect.hpp` gives C++20 a zero-overhead, zero-exception typed effect vocabulary used by `Entity::dispatch()`, `EventBus`, `SystemScheduler`, and compiled `NodeGraph`s (`asEffect()` / `asEventEffect()`).

### 3.1 Core Building Blocks

| Type / Function | Purpose | Key Property |
|---|---|---|
| `fx::Unit` / `fx::Never` | Empty success value / uninhabited error type | Allows infallible effects (`Effect<T, Never, R, F>`) |
| `fx::Result<T, E>` | Compact tagged sum (`success(v)` / `failure(e)`) | `sizeof(Result<float, int>) == 8 B`; zero exceptions! |
| `fx::Env<Services...>` | Compile-time capability environment (`makeEnv(a, b)`) | Access any service in O(1) via `env.get<S>()` (const ref, 0 allocs) |
| `fx::Effect<T, E, R, F>` | Lazy description of `const R& -> Result<T, E>` | Zero heap allocs; inlines completely under `-O3`! |
| `fx::SmallEffect<T, E, R, kBuffer>` | Inline SBO type-erased effect (`kBuffer = 96` default, `128` for `TickEffect`) | Stores heterogenous domain callbacks in arrays with **0 heap allocs** (`static_assert` if capture > `kBuffer`!) |

### 3.2 Essential Constructors & Combinators (Exact Signatures)

Watch the template parameter orders carefully (verified directly from `Engine/Core/Effect.hpp`):

- **`fx::defer<T, E, R>(fn)`** — wrap `fn(const R&) -> Result<T, E>` lazily.
- **`fx::succeed<E, R>(value)`** — pure immediate success (`value` type deduced).
- **`fx::unit<E, R>()`** — pure `Result<Unit, E>::success(Unit{})`.
- **`fx::fail<T, R>(error)`** — pure immediate failure (`error` type deduced).
- **`fx::ask<S, E = Never>()`** — read service `S` from environment `S` (**note: `<Service, Error>` order!**).
- **`fx::fromService<T, E, R>(fn)`** — compute from `const R&` without wrapping `Result` manually.
- **Chaining methods on `Effect`:**
  - `.map(fn)` — transform success value `T -> U`.
  - `.as(val)` — replace success value with constant `val`.
  - `.mapError(fn)` — transform error `E -> E2` (used by `tick::inTick(...)` to lift `EventError` -> `TickError`!).
  - `.flatMap(fn)` — sequence dependent effect `T -> Effect<U, E, R, F2>` (short-circuits on failure).
  - `.andThen(nextEff)` — sequence ignoring previous value.
  - `.recover(fn)` — catch error `E -> Effect<T, E2, R, F2>`.
  - `.zip(otherEff)` — run two effects in sequence, returning `std::pair<T, U>`.
  - `.ensure(cleanupFn)` — run `cleanupFn` on both success and failure.
  - `.tap(fn)` / `.tapError(fn)` — observe value/error without changing it.
  - **Environment adaptation:**
    - `.provide(svc)` — satisfy environment `R` permanently (resulting effect requires `Unit`!).
    - `.lift<BigEnv>()` — lift an effect requiring sub-service `S` (like `EventRuntime`) into a wider environment `Env<TickClockView, EventRuntime>` (like `TickEnv`)!
- **Structured combinators:**
  - **`fx::when(bool cond, unitEffect)`** — run `unitEffect` only if `cond` is true, else `Unit{}`.
  - **`fx::bracket(acquire, use, release)`** — guaranteed acquire -> use -> release resource safety (runs `release` even if `use` fails!).
  - **`fx::all(e1, e2, ...)`** — sequence multiple effects returning `std::tuple<T1, T2, ...>` (short-circuiting on first error).
  - **`fx::runBatch(effectsSpan, services, outSpan)`** — execute a contiguous slice of effects deterministically.

### 3.3 Quick-Reference Card: `fx::Effect` Combinators & Idioms

| Goal | Exact Call | What Happens on Failure? | Heap Allocs |
|---|---|---|---|
| Inspect success / error | `if (res) res.value(); else res.error();` | Safe tagged branch (`explicit operator bool()`) | `0` |
| Read service from `Env` | `fx::ask<MySvc, MyErr>()` | Infallible (carries `MyErr` for composition) | `0` |
| Narrow -> wide `Env` | `smallEff.lift<BigEnv>()` | Extracts `SmallSvc` from `BigEnv` automatically | `0` |
| Bind service permanently | `eff.provide(mySvc)` | Produces `Effect<T, E, Unit, ...>` | `0` |
| Chain dependent step | `effA.flatMap([](T a){ return effB(a); })` | Short-circuits immediately, skips `effB` | `0` |
| Transform value / error | `.map(fn)` / `.mapError(fn)` | `.map` skipped on error; `.mapError` skipped on success | `0` |
| Catch & recover error | `.recover([](E e){ return fallbackEff; })` | Runs `fallbackEff`; skipped on success | `0` |
| Guaranteed cleanup | `fx::bracket(acq, use, rel)` | Runs `rel` even when `use` fails! | `0` |
| Store in array / registry | `fx::SmallEffect<T, E, R, 128>` | Compile-time `static_assert` if capture > `128 B` | `0` |
| Lift `EventRuntime` into tick | `tick::inTick(events::emit(...))` | Lifts into `TickEnv` and maps `EventError -> TickError` | `0` |

---

## 4. Layer 2: `engine::events` — Wait-Free Causal `EventBus` & Entity Routing

`Engine/Core/EventBus.hpp` is OrraMetal's lock-free nervous system connecting every independent simulation domain.

### 4.1 How Wait-Free Multi-Producer Staging + Causal Flush Works

```text
PHASE 1: PARALLEL WAVE (Up to 18 cores publishing simultaneously -- 0 LOCKS, 0 MALLOC!)
+--------------------+    +--------------------+    +--------------------+
| Worker Core 0      |    | Worker Core 3      |    | Worker Core 11     |
| InputCombat 120Hz  |    | RigidPhysics 240Hz |    | AiHtnPlanning 20Hz |
+---------+----------+    +---------+----------+    +---------+----------+
          | tryPublish()            | tryPublish()            | tryPublish()
          v                         v                         v
  [Lane 0: 512 B Chunk]     [Lane 3: 512 B Chunk]     [Lane 11: 512 B Chunk]
  (128 B cache-line         (128 B cache-line         (128 B cache-line
   aligned, exclusive!)      aligned, exclusive!)      aligned, exclusive!)
          |                         |                         |
          +------------+------------+------------+------------+
                       |  Set 1 bit in shared->dirtyChannels (atomic OR)
                       v
================================================================================
PHASE 2: WAVE BARRIER -- EventBus::flush(onWake)
  * Fast path: if dirtyChannels == 0 -> returns 0 in ~0.94 ns!
  * Dirty channels only:
    1. Gather staged envelopes from active lanes into 24-byte SortEntry array:
         SortKey = (simTimeNs, sourceDomain, localOrder, target.index, target.generation)
    2. Sort deterministically (1T == 18T bitwise identical regardless of thread timing!)
    3. Commit into power-of-2 EventChannel<Payload, Cap> ring buffer (7.48 ns/event!)
    4. Fire onWake(domainId, earliestTimeNs) for every subscribed sleeping domain!
    5. Reset chunkPool in O(1) (0 heap deallocations!)
================================================================================
PHASE 3: SUBSCRIBER CONSUMPTION (Each consumer holds its own EventCursor<Payload>)
  * RigidPhysics drains CombatImpactEvent via cursorA  -> RingSlice<CombatImpactEvent>
  * AudioHaptics drains CombatImpactEvent via cursorB  -> RingSlice<CombatImpactEvent>
  * Fracture(0Hz) drains CombatImpactEvent via cursorC -> woken at exact impact ns!
```

Look closely at three properties that make `EventBus` bulletproof in production:
1. **Zero interference between subscribers:** Every consumer calls `bus.subscribe<MyEvent>()` to get its own lightweight `EventCursor<MyEvent>` (`uint64_t nextSeq`). `AudioHaptics` draining its cursor never removes events needed by `FractureDeformation` or `AiHtnPlanning`!
2. **Explicit overflow semantics (`OverflowPolicy`):**
   - `OverflowPolicy::StrictFail` (default in `Engine/Config/Core/event_bus_config.json`): returns `EventError::RingOverflow` rather than silently dropping gameplay events!
   - `OverflowPolicy::DropOldestCounted`: rings advance and increment `droppedCount` explicitly so telemetry never hides loss.
   - If a consumer falls more than `ringCapacity` behind, `tryDrain(cursor)` returns `EventError::CursorLagged`.
3. **Pure Effect API & Entity Routing Bridge (`EventBus.hpp:1673-1836`):**
   - `events::emit(payload, targetEntity, flags)` -> returns `fx::Effect<fx::Unit, EventError, EventRuntime>`.
   - `events::emitIf(cond, payload, targetEntity, flags)` -> conditional pure emit.
   - `events::drainEffect(cursor)` -> returns `fx::Effect<RingSlice<Payload, Cap>, EventError, EventRuntime>`.
   - `events::forEachEvent(cursor, handler)` -> drains cursor and executes an effect per `EventEnvelope<Payload>`.
   - **`events::routeEventToEntityOpen<Payload, Message, TraitTag>(cursor, toMessage, onReplyEffect)`** (and `routeEventToEntitySend`): One single pure effect pipeline that drains `EventBus` -> verifies `world.alive(ev.target)` -> tests `world.hasTrait<TraitTag>(ev.target)` in O(1) -> runs `ev.target.dispatch(msg)` -> emits follow-up events via `onReplyEffect(ev, reply)` -> returns a `DeliverySummary { delivered, stale, filteredOut, unhandled, failed }`!

### 4.1.1 Why 18 Worker Threads Always Produce Bitwise-Identical Event Order

Suppose Core 2 and Core 14 both publish `CombatImpactEvent` during the same parallel wave — Core 2 finishes slightly faster on Run A, while Core 14 finishes faster on Run B. How does `EventBus::flush()` guarantee **100% bitwise identical delivery (`1T == 18T`)** on every single run?

Because `flush()` never trusts thread completion order! Every staged envelope is sorted by its compact **24-byte `SortEntry` 5-tuple**:

```text
  Priority 1: simTimeNs         (uint64_t -- earlier causal nanosecond always wins)
  Priority 2: sourceDomain      (uint16_t -- lower DomainId breaks simultaneous ties)
  Priority 3: localOrder        (uint16_t -- monotonic EventRuntime::nextOrder() within domain)
  Priority 4: target.index      (uint32_t -- deterministic tie-break across parallel entities)
  Priority 5: target.generation (uint32_t -- deterministic generational tie-break)
```

Walk a concrete example:
- Core 14 (processing `Entity{ index=5, gen=1 }` inside `RigidPhysics`, `simTimeNs = 8,333,333`) finishes **after** Core 2 (processing `Entity{ index=19, gen=1 }` inside `RigidPhysics`, `simTimeNs = 8,333,333`).
- At wave barrier, `SortEntry` orders **`Entity{5, 1}` strictly BEFORE `Entity{19, 1}`** regardless of OS thread scheduling, thermal throttling, or core count!
- Even better: because `SortEntry` is only **24 bytes**, sorting 1,000 events stays 100% inside Apple M5 Max's L1D cache (`24 KiB`) before copying payloads once into the ring buffer!

### 4.2 The Eight Canonical Cross-System Events (`Engine/Core/EventBus.hpp:1842-1922`)

Every `EventBus` payload must be **trivially copyable** (so it streams straight into 512 B staging chunks and O(live) snapshots with zero constructors/destructors):

| Canonical Event (`engine::events::`) | Default Ring Cap | Key Fields | Typical Producers -> Consumers |
|---|---|---|---|
| `CombatImpactEvent` | `256` | `attacker`, `worldPosCm[3]`, `normal[3]`, `impulseNs`, `energyJ`, `materialId`, `parried`, `hitZone` | `InputCombat` -> `RigidPhysics`, `FractureDeformation`, `AudioHaptics`, `AiHtnPlanning` |
| `RigidContactEvent` | `512` | `bodyA`, `bodyB`, `worldPosCm[3]`, `normal[3]`, `impulseNs`, `energyJ`, `materialA`, `materialB` | `RigidPhysics` -> `AudioHaptics`, `FractureDeformation`, `FluidPavement` |
| `MemberDetachedEvent` | `128` | `parentEntity`, `boneIndex`, `detachedBodyId`, `worldPosCm[3]`, `linearVelMps[3]`, `angularVelRadS[3]`, `massKg` | `Combat` / `FractureDeformation` -> `RigidPhysics`, `AnimationIK`, `AudioHaptics`, `AiHtnPlanning` |
| `FootstepContactEvent` | `256` | `worldPosCm[3]`, `normal[3]`, `loadN`, `slipMps`, `surfaceMaterialId`, `footSide`, `wetSurface` | `AnimationIK` -> `AudioHaptics`, `FluidPavement`, `FractureDeformation` (snow/mud stamps), `AiHtnPlanning` |
| `WeatherTransitionEvent` | `64` | `rainIntensity`, `windMps[3]`, `airTempC`, `humidity`, `timeOfDayHours`, `lightningFlash`, `stormActive` | `WeatherClouds` -> `FluidPavement`, `ThermalEvaporation`, `GasAtmosphere`, `AudioHaptics` |
| `CellBoundaryCrossedEvent` | `64` | `cellX`, `cellY`, `worldPosCm[3]`, `speedMps` | `InputCombat` / `RigidPhysics` -> `ProceduralStreaming`, `CheckpointIO` |
| `HtnAlertEvent` | `256` | `sourceEntity`, `alertPosCm[3]`, `threatLevel`, `alertKind`, `groupId` | `InputCombat` / `AudioHaptics` / `Combat` -> `AiHtnPlanning` (immediate wakeup!) |
| `CheckpointDirtyEvent` | `64` | `reasonFlags`, `playerPosCm[3]` | Gameplay / Streaming -> `CheckpointIO` (wakes 0 Hz `asyncIOLane`!) |

> **Subtle Naming Note (Read Before Bridging Combat & Ragdoll):** OrraMetal defines two subsystem-local detachment structs in addition to the bus event: `engine::combat::PartDetachedEvent` (`Engine/Combat/PartBreakSystem.hpp`) and `engine::physics::ragdoll::MemberDetachedEvent` (`Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp`, which uses `V3` math types + `spawnedPartEntity`). When publishing across domains onto `EventBus`, convert into the trivially copyable `engine::events::MemberDetachedEvent` (`float[3]` arrays)!

---

## 5. Layer 3: `engine::tick` — Independent Rational Clocks & Conflict-Free Parallel Waves

`Engine/Core/SystemScheduler.hpp` eliminates the monolithic update loop by giving every domain its own exact clock, sleep policy, and resource access contract.

### 5.1 All 13 Canonical Engine Domains (`SystemScheduler::preset()`)

| # | `Domain` Enum | Default Rate (`system_scheduler_config.json`) | `TickMode` | Key Role & Wakeup Behavior |
|---|---|---|---|---|
| 0 | `InputCombat` | **120 Hz** | `FixedRate` | Player intent, parry windows, sword arcs, lock-on |
| 1 | `RigidPhysics` | **120 Hz** (`substeps = 2` -> **240 Hz**) | `Substepped` | Multi-body rigid solver, contacts, ragdoll impulses |
| 2 | `AnimationIK` | **120 Hz** *(note below!)* | `FixedRate` | Rig evaluation, TerrainIK, NodeGraph springs, powered ragdolls |
| 3 | `FluidPavement` | **60 Hz** | `FixedRate` | Shallow-water streets & splashes (returns `sleepUntilEvent()` when dry/calm!) |
| 4 | `AudioHaptics` | **60 Hz** + event wakeup | `FixedRate` | 8-mode modal DSP, spatial occlusion, reverb, haptics |
| 5 | `GasAtmosphere` | **30 Hz** | `FixedRate` | 3D Navier-Stokes wind, smoke, fog & vapor advection |
| 6 | `AiHtnPlanning` | **20 Hz** + immediate wakeup | `FixedRate` | Stack-only HTN planner, squad tactics, sensory reactions |
| 7 | `ProceduralStreaming` | **15 Hz** + cell-crossing wakeup | `FixedRate` | `StaticTileBlob` ring updates & GPU placement readback |
| 8 | `WeatherClouds` | **10 Hz** + lightning wakeup | `FixedRate` | Climate state, Nubis clouds, time-of-day voxel irradiance |
| 9 | `ThermalEvaporation` | **2 Hz** | `FixedRate` | IAPWS thermodynamics, condensation, frost, wet fabric drying |
| 10 | `FractureDeformation` | **0 Hz** | `EventDriven` | **0% idle CPU!** Wakes ONLY on impacts/detachment/footstep stamps |
| 11 | `CheckpointIO` | **0 Hz** (`asyncIOLane = true`) | `EventDriven` | **0% idle CPU!** Async background save/checkpoint serialization |
| 12 | `PresentationRender` | **Display Hz** (60 / 120 / VRR) | `VariableFrame` | Camera optics, Hi-Z visibility, Metal RenderGraph; reads `alpha()`! |

> **Subtle Config Note (`animation_ik_hz`):** `Engine/Config/Core/system_scheduler_config.json` (used by `SystemScheduler::preset()`) defaults `animation_ik_hz` to **`120 Hz`**, whereas `Engine/Config/Core/engine_config.json` (`EngineConfig` / `EngineFramePlan::kAnimationIkHz`) defaults to **`60 Hz`** (and groups fluid/gas at `30 Hz`). When wiring `AnimationIK` in production, pick your target cadence explicitly via `SystemSchedulerConfig` (or a 1-line JSON override) so both stay aligned!

### 5.1.1 Visual Proof: Why Independent Multi-Rate Ticks Slash Wasted Work

Instead of running all 12 simulation domains at 120 Hz (`1,440` ticks/sec!), each domain executes strictly at its physical necessity — with `FractureDeformation` and `CheckpointIO` sitting at **0 ticks/sec** when idle:

```mermaid
xychart-beta
    title "Domain Executions per Second (Hz) in OrraMetal Default Schedule"
    x-axis ["Input", "RigidSub", "AnimIK", "Fluid", "Audio", "Gas", "AI-HTN", "Stream", "Weather", "Thermal", "Frac0Hz", "Save0Hz"]
    y-axis "Ticks / Second (Hz)" 0 --> 260
    bar [120, 240, 120, 60, 60, 30, 20, 15, 10, 2, 0, 0]
```

### 5.1.2 Inside `TickClockView` & `TickMode::Substepped` (240 Hz Inner Physics)

Every tick effect receives an immutable `TickClockView` inside `TickEnv` (`env.get<TickClockView>()`) containing exact causal timing metadata:

```cpp
struct TickClockView {
    DomainId domain        = 0;       // Which domain is executing
    SimTimeNs simTimeNs    = 0;       // Exact integer nanosecond simulation time
    SimTimeNs dtNs         = 0;       // Exact nanosecond step duration (substep dt if Substepped!)
    double dtSeconds       = 0.0;     // dtNs * 1e-9
    uint64_t domainTick    = 0;       // Monotonic tick index for this domain (0, 1, 2, ...)
    uint32_t substepIndex  = 0;       // 0..substepCount-1 when TickMode::Substepped
    uint32_t substepCount  = 1;       // 2 for default RigidPhysics (120 Hz x 2 = 240 Hz!)
    bool wokenByEvent      = false;   // true iff triggered by EventBus::flush() wakeup!
    const SystemScheduler* scheduler = nullptr; // Query alpha(Domain::...) in PresentationRender!
};
```

Watch how `TickMode::Substepped` works for `RigidPhysics` (`120 Hz`, `substeps = 2`):
- At outer tick `t = 8.333 ms`, the scheduler calls `RigidPhysics` **twice** in tight sequence:
  - Substep `0`: `substepIndex = 0`, `substepCount = 2`, `dtSeconds = 1/240 s`, `simTimeNs = 4,166,666 ns`.
  - Substep `1`: `substepIndex = 1`, `substepCount = 2`, `dtSeconds = 1/240 s`, `simTimeNs = 8,333,333 ns`.
- Any `RigidContactEvent` emitted during substep `0` gets `simTimeNs = 4,166,666 ns` and monotonically incrementing `rt.nextOrder()` (`localOrder = 0, 1, 2...`), so downstream `AudioHaptics` and `FractureDeformation` receive every contact in **exact sub-4.17 ms chronological order**!

### 5.2 Exact 128-Bit Rational Clocks (`TickRate`) — Zero Drift Across Centuries

Instead of accumulating `float dt` error, `TickRate` computes every tick timestamp directly from its integer tick index using 128-bit arithmetic (`SystemScheduler.hpp:114-120`):

```cpp
// Closed-form exact nanosecond timestamp for tick #k:
//   timeForTick(k) = floor( k * 1,000,000,000 * denominator / numerator )
constexpr TickRate k120Hz     = TickRate::hz( 120 );              // 8,333,333 ns / 8,333,333 ns / 8,333,334 ns
constexpr TickRate kCinema239 = TickRate::rational( 24000, 1001 ); // Exact 23.976 FPS film plate cadence!
constexpr TickRate kZeroHz    = TickRate::eventDriven();           // 0 Hz EventDriven
```

Even after **10,000,000 ticks**, `TickRate::hz(120).timeForTick(120000000)` equals **literally `1,000,000,000,000,000` ns** — zero floating-point rounding drift!

### 5.3 Conflict-Free Parallel Wave Execution & `alpha()` Interpolation

When multiple domains fall due at the exact same simulation timestamp (for example, at `t = 50.0 ms`, `120 Hz`, `60 Hz`, `20 Hz`, and `10 Hz` all coincide!), `SystemScheduler` packs non-conflicting domains into parallel waves using their declared `readResources` / `writeResources` `Resource` bitmasks:

```text
HOW SystemScheduler BUILDS CONFLICT-FREE PARALLEL WAVES AT t = 50.000 ms:

  Due domains at t = 50.000 ms:
    - InputCombat    : writes { PlayerState, CombatState }
    - RigidPhysics   : reads  { CombatState }, writes { RigidBodies }
    - AudioHaptics   : reads  { RigidBodies, WeatherState }, writes { AudioState }
    - AiHtnPlanning  : reads  { PlayerState, RigidBodies }, writes { AiWorldState }
    - WeatherClouds  : writes { WeatherState }

  Conflict check (A conflicts with B iff (A.write & (B.read | B.write)) || (B.write & A.read)):
    * InputCombat  vs  WeatherClouds -> NO OVERLAP!  \__ WAVE 1 (Runs IN PARALLEL!)
    * InputCombat  vs  RigidPhysics  -> CombatState  /   (RigidPhysics waits for Wave 2)

  +---------------------------------+     +----------------------------------+
  | WAVE 1 (Parallel on AllCores)   | --> | EventBus::flush()                |
  |  InputCombat || WeatherClouds   |     | (Causal commit + wake 0Hz domains|
  +---------------------------------+     +----------------------------------+
                                                          |
  +---------------------------------+                     v
  | WAVE 2 (Parallel on AllCores)   | <-- +----------------------------------+
  |  RigidPhysics (2x 240Hz subs)   |     | Now CombatState & WeatherState   |
  |  || (non-conflicting domains)   |     | writes are committed!            |
  +---------------------------------+     +----------------------------------+
                   |
                   v
  +---------------------------------+     +----------------------------------+
  | WAVE 3 (Parallel on AllCores)   | --> | PresentationRender (VariableHz)  |
  |  AudioHaptics || AiHtnPlanning  |     | Reads scheduler.alpha(RigidPhys) |
  |  || Fracture (if woken @ 50ms!) |     | -> Smooth sub-tick visual interp!|
  +---------------------------------+     +----------------------------------+
```

And why does a **60 FPS** (or **120 Hz ProMotion** or **77 FPS variable**) monitor never show physics stutter even when `RigidPhysics` steps at `120 Hz`? Because `PresentationRender` calls `scheduler.alpha(Domain::RigidPhysics)` (a smooth `[0.0, 1.0]` fraction of how far `currentTimeNs` sits between the previous fixed step and the next fixed step) and blends `lerp(prevTransform, currTransform, alpha)` cleanly!

---

## 6. Domain Sleep & Event-Wakeup Lifecycle State Machine

Periodic domains can voluntarily put themselves to sleep when calm (like `FluidPavement` on dry cobblestone), and `0 Hz EventDriven` domains live permanently asleep until an event arrives:

```mermaid
stateDiagram-v2
    [*] --> Registered: "registerEffectDomain / registerContractDomain"
    Registered --> PeriodicScheduled: "FixedRate / Substepped (nextDueNs = first tick)"
    Registered --> SleepingEventDriven: "EventDriven (0 Hz, asleep = true, nextDueNs = kNeverNs)"
    Registered --> VariablePresentation: "VariableFrame (runs via runPresentation / stepFrame)"

    PeriodicScheduled --> ExecutingWave: "currentTimeNs reaches nextDueNs"
    ExecutingWave --> PeriodicScheduled: "TickOutcome::keepRunning() -> advance tickIndex"
    ExecutingWave --> DeferredWait: "TickOutcome::wakeAt(explicitNextNs)"
    ExecutingWave --> SleepingVoluntary: "TickOutcome::sleepUntilEvent() (0% CPU when calm!)"

    DeferredWait --> ExecutingWave: "Clock reaches explicitNextNs (or earlier event wake)"

    SleepingVoluntary --> WokenSameTimestamp: "EventBus::flush() commits subscribed event -> wakeOnEvent()"
    SleepingEventDriven --> WokenSameTimestamp: "EventBus::flush() commits subscribed event -> wakeOnEvent()"

    WokenSameTimestamp --> ExecutingWave: "Scheduled immediately at earliestEventTimeNs (same causal wave!)"
    ExecutingWave --> SleepingEventDriven: "EventDriven finishes -> returns to 0% idle CPU automatically"
```

---

## 7. End-to-End Causal Trace: Sword Strike / Arrow Hit Crossing 6 Independent Systems

Watch how **one single Sword Strike or Arrow Hit** flows across **6 completely decoupled subsystems** — **zero direct cross-system pointers, zero global singletons, zero polling in idle systems, and 100% deterministic replay order**:

```mermaid
sequenceDiagram
    autonumber
    participant IC as "InputCombat (120 Hz)"
    participant Bus as "EventBus (Causal Flush)"
    participant Phys as "RigidPhysics (240 Hz Substep)"
    participant Cbt as "Combat + PartBreak (Entity::dispatch)"
    participant Frac as "Fracture + Ragdoll (0 Hz EventDriven)"
    participant Aud as "AudioHaptics (60 Hz + Wake)"
    participant Ren as "PresentationRender (VariableFrame)"

    Note over Frac: "Asleep at 0 Hz (0% CPU!)"
    IC->>Bus: "emit(CombatImpactEvent {attacker, posCm, impulseNs, energyJ, matId}, bossEntity)"
    Bus->>Bus: "Wave 1 flush(): sort (simTimeNs, domain, order, entity) + wake subscribers"

    Bus-->>Phys: "drain(CombatImpactEvent) @ t = 8.333 ms"
    Phys->>Phys: "2x 240 Hz contact validation & impulse response"
    Phys->>Bus: "emit(RigidContactEvent {bodyA, bodyB, impulseNs, energyJ, matA, matB})"

    Bus-->>Cbt: "routeEventToEntityOpen(CombatImpactEvent -> DamageableTrait -> boss.dispatch())"
    Cbt->>Cbt: "ArmorPlate (prio 10) -> PartBreakSystem threshold exceeded! Core (prio 0) takes residual"
    Cbt->>Bus: "emit(MemberDetachedEvent {bossEntity, boneIdx, posCm, velMps, massKg})"
    Cbt->>Bus: "emit(HtnAlertEvent {attacker, posCm, threatLevel})"

    Bus->>Bus: "Wave 2 flush(): wakes FractureDeformation (0 Hz) & AudioHaptics at EXACT t = 8.333 ms!"

    par "Conflict-Free Parallel Wave 3 (Same Causal Timestamp)"
        Bus-->>Frac: "WAKE @ 8.333 ms! drain(MemberDetachedEvent + CombatImpactEvent)"
        Frac->>Frac: "Spawn tumbling plate debris Entity + ArticulatedRagdoll torque + fracture stamp"
        Note over Frac: "Returns to 0 Hz sleep (0% CPU next frame!)"
    and
        Bus-->>Aud: "WAKE! drain(RigidContactEvent + MemberDetachedEvent)"
        Aud->>Aud: "SpatialAudioEngine: 8-mode modal metal clang + QBVH4 occlusion + FDN reverb + haptics"
    end

    Note over Ren: "Display frame ready @ t = 16.667 ms"
    Ren->>Ren: "Read scheduler.alpha(RigidPhysics) + CameraDirector impact trauma shake + RenderGraph"
```

Pause and admire what did **not** happen in that diagram:
- `InputCombat` never `#include`d `SpatialAudioEngine.hpp`, `DestructionSystem.hpp`, `ArticulatedRagdoll.hpp`, or `CameraDirector.hpp`!
- `FractureDeformation` stayed at **0% CPU** for 10,000 quiet frames before the strike and went right back to **0% CPU** immediately after spawning the debris!
- Every single event arrived in **bitwise identical order** whether executed on 1 CPU core or all 18 cores of Apple M5 Max!

---

## 8. Decision Tree: Which Communication or Timing Primitive Should I Use?

```mermaid
flowchart TD
    Start["How should two pieces of code communicate or run?"] --> Q1{"Communication or Timing?"}

    Q1 -- "Communication" --> Q2{"Same-entity layered query\nor cross-system broadcast?"}
    Q2 -- "Same-entity synchronous fold" --> Q3{"Must future components opt in\nwithout editing the Message?"}
    Q3 -- "Yes: open gameplay interaction" --> R_Disp["Entity::dispatch(msg) +\nusing Handles = Messages<...>"]
    Q3 -- "No: fixed structural query" --> R_Send["Entity::send(req) +\nusing Receivers = Components<...>"]

    Q2 -- "Cross-system / multi-rate\nor multi-thread handoff" --> Q4{"Also needs to route to\ntarget Entity components?"}
    Q4 -- "Yes: Event -> Trait -> Entity" --> R_Route["EventBus +\nevents::routeEventToEntityOpen()"]
    Q4 -- "No: pure domain notification" --> R_Bus["EventBus: emit() + drain()\n(trivially copyable payload)"]

    Q1 -- "Timing / Scheduling" --> Q5{"Does work happen every frame\nor only on rare events?"}
    Q5 -- "Only when triggered\n(fracture, saves, explosions)" --> R_0Hz["TickMode::EventDriven (0 Hz)\n+ scheduler.wireEvent(..., wake=true)"]
    Q5 -- "Visual presentation / camera\n(needs alpha() interpolation)" --> R_Var["TickMode::VariableFrame\n(Domain::PresentationRender)"]
    Q5 -- "Continuous physics requiring\ninner substeps (240 Hz)" --> R_Sub["TickMode::Substepped\n(e.g. 120 Hz x substeps=2)"]
    Q5 -- "Continuous steady cadence\n(AI 20 Hz, Weather 10 Hz, Thermal 2 Hz)" --> R_Fix["TickMode::FixedRate\n(return sleepUntilEvent() when calm!)"]
```

---

## 9. Deterministic Snapshots, `digest()` Verification & Rollback Intuition

Why do fighting games (GGPO rollback), deterministic unit tests, and `< 500 KiB` 1-hour replays work so effortlessly in OrraMetal?

Because **all three core runtime pieces are value-snapshotable with zero hidden global state**:
1. **`Registry backup = world;`** — captures all live entities, dense component pools, sparse pages, `Bindings`, and `slotTraits`.
2. **`scheduler.snapshotInto(snap)`** — captures every domain's exact `tickIndex`, `nextDueNs`, `asleep` flag, `currentTimeNs`, **and** calls `bus->snapshotInto(snap.busSnapshot)` capturing ONLY live committed + unflushed staged envelopes (**0 bytes** when idle/flushed, and **0 heap allocations on reuse**!).
3. **`scheduler.digest()`** — mixes `currentTimeNs`, every domain's deterministic clock state, and `bus->digest()` into one 64-bit FNV-1a verification fingerprint!

```text
GGPO ROLLBACK / REPLAY VERIFICATION IN 4 LINES:

  Frame 100 (Confirmed) --> scheduler.snapshotInto(snap100); Registry world100 = world;
  Frame 101..104        --> Speculate forward with predicted remote input
  Late packet arrives!  --> world = world100; scheduler.restore(snap100);
  Re-simulate 101..104  --> With true input -> BITWISE IDENTICAL digest() to remote peer!
```

And if you ever want to visualize your project's live multi-rate domain wiring and event edges, call **`scheduler.exportTopologyDot()`** to emit a complete Graphviz `.dot` graph of all registered domains, rates, resource bitmasks, and `wireEvent` edges!

### 9.1 Saving Idle CPU on Periodic Domains (`sleepUntilEvent()` & `wakeAt()`)

Not every system is purely `0 Hz EventDriven` (like `FractureDeformation`) or permanently active every frame (like `InputCombat`). Some systems — like **`FluidPavement` (60 Hz shallow-water streets)** or **cloth settling** — run continuously while ripples or rain are active, and then become completely calm.

`TickOutcome` lets any periodic domain transition seamlessly between active ticking and `0%` idle sleep:

```cpp
// Inside FluidPavement (60 Hz FixedRate):
//   - While rainIntensity > 0 or puddle ripples are still settling -> TickOutcome::keepRunning()
//   - Once every puddle reaches kinetic energy < epsilon -> TickOutcome::sleepUntilEvent()!
//   - The moment WeatherTransitionEvent (rain starts) OR FootstepContactEvent (boots splash!)
//     commits in EventBus::flush(), SystemScheduler wakes FluidPavement immediately!
auto fluidTick = fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
    bool disturbed = false;
    auto r = inTick( forEachEvent( splashCursor, [&]( const EventEnvelope<FootstepContactEvent>& ) {
        disturbed = true;
        return fx::unit<EventError, EventRuntime>();
    } ) ).run( env );
    if ( !r ) return fx::Result<TickOutcome, TickError>::failure( r.error() );

    if ( disturbed )
        puddleEnergy = 1.0f;

    if ( puddleEnergy > 0.001f ) {
        puddleEnergy *= 0.92f; // Damp ripples at 60 Hz
        return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
    }
    // Completely calm! Sleep at 0% CPU until the next FootstepContactEvent or WeatherTransitionEvent!
    return fx::Result<TickOutcome, TickError>::success( TickOutcome::sleepUntilEvent() );
} );
```

And if a domain knows it won't have work until a specific future simulation timestamp (for example, a cooldown or scheduled weather shift 250 ms from now), return **`TickOutcome::wakeAt(clk.simTimeNs + 250'000'000ULL)`** — the scheduler skips all intermediate ticks until that exact nanosecond (or earlier if an urgent subscribed event wakes it sooner!).

### 9.2 Auditing Your Live Domain Graph With `exportTopologyDot()`

Whenever a team adds a new system or suspects an accidental feedback loop, dump `scheduler.exportTopologyDot()` into a `.dot` file and inspect it in Graphviz:

```text
digraph OrraSystemScheduler {
  "InputCombat"         [label="InputCombat\n120 Hz (FixedRate)"];
  "RigidPhysics"        [label="RigidPhysics\n120 Hz x2 (Substepped 240 Hz)"];
  "FractureDeformation" [label="FractureDeformation\n0 Hz (EventDriven)"];
  "AudioHaptics"        [label="AudioHaptics\n60 Hz (FixedRate)"];
  "InputCombat"         -> "RigidPhysics"        [label="ImpactToPhys (wake)"];
  "InputCombat"         -> "FractureDeformation" [label="ImpactToFrac (wake)"];
  "FractureDeformation" -> "AudioHaptics"        [label="DetachToAudio (wake)"];
}
```

Every `sched.wireEvent<Event>(producer, consumer, label, wake)` call both **pre-registers the lock-free `EventBus` channel** AND **documents the live dependency graph** in one single source of truth — zero stale architecture diagrams!

### 9.3 `SystemScheduler` vs. `EventBus`: Memory Footprint Summary

| Component | Idle Memory Footprint | Per-Event / Per-Wave Cost (Measured M5 Max) |
|---|---|---|
| `EventBus` (empty wave flush) | Lazy `shared` allocation (`0` channels until registered) | **`0.94 ns`** (single atomic load of `dirtyChannels`) |
| `EventBus` (active commit) | 512 B per active worker lane + power-of-2 ring per channel | **`7.48 ns/event`** (`133.7M events/sec`, `0` heap allocs) |
| `EventBus::Snapshot` (when flushed) | **`0 bytes` payload** (O(live) only; reuses vector capacity) | `0` allocations on `snapshotInto()` reuse |
| `SystemScheduler` (13 domains) | Inline `SmallEffect<..., 128>` per domain (`0` heap allocs!) | Conflict-free parallel waves across `AllCoreRuntime` |

---

## 10. Progressive Code Walkthrough: Level 1 -> Level 2 -> Production Pattern

Every snippet below uses 100% real symbols verified directly from `Effect.hpp`, `EventBus.hpp`, `SystemScheduler.hpp`, and `Entity.hpp`.

### Level 1: Pure Composable `fx::Effect` With `Env`, `.lift()`, `.provide()` & `bracket()`

Zero exceptions, zero singletons, zero heap allocations — every capability requirement is visible in the type signature:

```cpp
#include "Engine/Core/Effect.hpp"
#include <cstdio>

using namespace engine;

struct TuningService { float gravityMps2 = 9.81f; };
struct BudgetService { float maxImpulseNs = 500.f; };
using PhysicsEnv = fx::Env<TuningService, BudgetService>;

enum class SimErr { OverBudget };

int main() {
    // 1. Small effect requiring ONLY TuningService (note: fx::ask<Service, Error>()!)
    auto computeDropImpulse = []( float massKg, float fallSec ) {
        return fx::ask<TuningService, SimErr>().map( [=]( const TuningService& t ) {
            return massKg * t.gravityMps2 * fallSec;
        } );
    };

    // 2. Lift into wider PhysicsEnv and validate against BudgetService via flatMap
    auto checkedImpulse =
        computeDropImpulse( /*massKg=*/ 25.f, /*fallSec=*/ 1.5f )
            .lift<PhysicsEnv>()
            .flatMap( []( float impulseNs ) {
                return fx::ask<BudgetService, SimErr>().lift<PhysicsEnv>().flatMap(
                    [impulseNs]( const BudgetService& b ) {
                        return fx::defer<float, SimErr, PhysicsEnv>( [=]( const PhysicsEnv& ) {
                            if ( impulseNs > b.maxImpulseNs )
                                return fx::Result<float, SimErr>::failure( SimErr::OverBudget );
                            return fx::Result<float, SimErr>::success( impulseNs );
                        } );
                    } );
            } );

    // 3. Demonstrate fx::bracket (guaranteed release even on error!)
    bool scratchAcquired = false, scratchReleased = false;
    auto guarded = fx::bracket(
        fx::defer<int, SimErr, PhysicsEnv>( [&]( const PhysicsEnv& ) {
            scratchAcquired = true;
            return fx::Result<int, SimErr>::success( 1 );
        } ),
        [&]( int ) { return checkedImpulse; },
        [&]( int ) {
            return fx::defer<fx::Unit, SimErr, PhysicsEnv>( [&]( const PhysicsEnv& ) {
                scratchReleased = true;
                return fx::Result<fx::Unit, SimErr>::success( fx::Unit{} );
            } );
        } );

    // 4. Nothing executed until .run(env) (or .provide(env).run(fx::Unit{}))!
    const TuningService tuning{ 9.81f };
    const BudgetService budget{ 500.f };
    const auto res = guarded.run( fx::makeEnv( tuning, budget ) );

    std::printf( "Success=%d, impulse=%.2f N*s, acquired=%d, released=%d\n",
                 res ? 1 : 0, res ? res.value() : 0.f,
                 scratchAcquired ? 1 : 0, scratchReleased ? 1 : 0 );
    return 0;
}
```

---

### Level 2: Wait-Free `EventBus` + `routeEventToEntityOpen` (Event -> Trait -> `Entity::dispatch` -> Follow-Up Event!)

Watch how `events::routeEventToEntityOpen` connects `EventBus` to `Registry` and `ComponentTraits` in **one pure composable pipeline**:

```cpp
#include "Engine/Core/EventBus.hpp"
#include <cstdio>

using namespace engine;
using namespace engine::ecs;
using namespace engine::events;

struct BreakableTrait {};
struct BreakRules { float tearThresholdJ = 100.f; };

struct ArmorHitMsg {
    struct Reply { bool detached = false; float excessJ = 0.f; };
    struct Error { int code = 0; };
    using Services = BreakRules;

    float energyJ = 0.f;
    Reply initial() const noexcept { return { false, 0.f }; }
};

struct ShoulderPlate {
    using Traits  = TraitsList<BreakableTrait>;
    using Handles = Messages<ArmorHitMsg>;
    uint32_t boneIndex = 14u;
    float massKg = 4.2f;

    auto receive( const ArmorHitMsg& msg, const ArmorHitMsg::Reply& ) const {
        return fx::ask<BreakRules, ArmorHitMsg::Error>().map( [e = msg.energyJ]( const BreakRules& r ) {
            return ArmorHitMsg::Reply{ e >= r.tearThresholdJ, std::max( 0.f, e - r.tearThresholdJ ) };
        } );
    }
};

int main() {
    Registry world;
    world.registerComponent<ShoulderPlate>( /*priority=*/ 10 );

    const Entity boss  = world.create();
    const Entity crate = world.create(); // Does NOT have BreakableTrait -> filtered out in O(1)!
    world.attach( boss, ShoulderPlate{} );

    EventBus bus;
    bus.registerEvent<CombatImpactEvent>();
    bus.registerEvent<MemberDetachedEvent>();
    auto impactCursor = bus.subscribe<CombatImpactEvent>();
    auto detachCursor = bus.subscribe<MemberDetachedEvent>();

    // Stage two hits (one on boss, one on non-breakable crate) and commit at wave barrier
    CombatImpactEvent hit{};
    hit.energyJ = 165.f;
    hit.worldPosCm[0] = 320.f;
    (void)bus.tryPublish( /*simTimeNs=*/ 8'333'333ULL, /*sourceDomain=*/ 0, hit, boss );
    (void)bus.tryPublish( /*simTimeNs=*/ 8'333'333ULL, /*sourceDomain=*/ 0, hit, crate );
    bus.flush();

    // Pure pipeline: drain CombatImpactEvent -> filter BreakableTrait -> boss.dispatch(ArmorHitMsg)
    //                -> emit MemberDetachedEvent if plate detached!
    auto pipeline = routeEventToEntityOpen<CombatImpactEvent, ArmorHitMsg, BreakableTrait>(
        impactCursor,
        []( const EventEnvelope<CombatImpactEvent>& ev ) { return ArmorHitMsg{ ev.payload.energyJ }; },
        [&]( const EventEnvelope<CombatImpactEvent>& ev, const ArmorHitMsg::Reply& rep ) {
            MemberDetachedEvent det{};
            det.parentEntity = ev.target;
            det.boneIndex    = 14u;
            det.massKg       = 4.2f;
            return emitIf( rep.detached, det, ev.target );
        } );

    const BreakRules rules{ 100.f };
    const Context<BreakRules> entityCtx{ world, rules };
    const EventRuntime rt{ &bus, /*simTimeNs=*/ 8'333'333ULL, /*sourceDomain=*/ 1 };
    const auto summary = pipeline.run( fx::makeEnv( rt, entityCtx ) ).value();
    bus.flush();

    const auto detachedSlice = bus.drain( detachCursor );
    std::printf( "Delivered=%u, FilteredOut=%u (crate), MemberDetachedEvents=%zu\n",
                 summary.delivered, summary.filteredOut, detachedSlice.size() );
    return 0;
}
```

---

### Level 3: Production Pattern — Multi-Rate `SystemScheduler`, `DomainContract`, `wireEvent`, `alpha()`, Snapshots & `digest()`

Now unite 5 independent domains (`InputCombat 120 Hz`, `RigidPhysics 240 Hz Substepped`, `FractureDeformation 0 Hz EventDriven`, `AudioHaptics 60 Hz`, and `PresentationRender VariableFrame`), declare compile-time `DomainContract`s, verify bitwise identical rollback digests, and export the live topology graph:

```cpp
#include "Engine/Core/SystemScheduler.hpp"
#include <cstdio>

using namespace engine;
using namespace engine::events;
using namespace engine::tick;

int main() {
    // 1. Load mirrored configs for EventBus and SystemScheduler
    core::ConfigRegistry configs;
    const auto& busCfg   = *core::requireConfigOrThrow( EventBusConfig::loadDefaultConfig( configs ) );
    const auto& schedCfg = *core::requireConfigOrThrow( SystemSchedulerConfig::loadDefaultConfig( configs ) );

    EventBus bus( busCfg );
    SystemScheduler sched( &bus, schedCfg );

    // 2. Declare cross-domain event edges (also pre-registers channels & wakeups!)
    sched.wireEvent<CombatImpactEvent>( Domain::InputCombat, Domain::RigidPhysics, "ImpactToPhys", true );
    sched.wireEvent<CombatImpactEvent>( Domain::InputCombat, Domain::FractureDeformation, "ImpactToFrac", true );
    sched.wireEvent<MemberDetachedEvent>( Domain::FractureDeformation, Domain::AudioHaptics, "DetachToAudio", true );

    auto physCursor  = bus.subscribe<CombatImpactEvent>();
    auto fracCursor  = bus.subscribe<CombatImpactEvent>();
    auto audioCursor = bus.subscribe<MemberDetachedEvent>();

    uint32_t strikeCount = 0, detachCount = 0, clangCount = 0;

    // 3. Domain 1: 120 Hz InputCombat (emits 1 strike on tick #2)
    using InputContract = DomainContract<Emits<CombatImpactEvent>, Consumes<>>;
    sched.registerContractDomain<InputContract>( Domain::InputCombat, sched.presetFor( Domain::InputCombat ),
        fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
            const auto& clk = env.get<TickClockView>();
            if ( clk.domainTick == 2 ) { // Fires once at ~25 ms!
                ++strikeCount;
                CombatImpactEvent hit{};
                hit.energyJ = 210.f;
                auto r = inTick( emit( hit ) ).run( env );
                if ( !r ) return fx::Result<TickOutcome, TickError>::failure( r.error() );
            }
            return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
        } ) );

    // 4. Domain 2: 120 Hz Substepped RigidPhysics (substeps = 2 -> 240 Hz inner steps!)
    sched.registerEffectDomain( Domain::RigidPhysics, sched.presetFor( Domain::RigidPhysics ),
        fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
            auto r = inTick( drainEffect( physCursor ) ).run( env );
            if ( !r ) return fx::Result<TickOutcome, TickError>::failure( r.error() );
            return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
        } ) );

    // 5. Domain 3: 0 Hz EventDriven FractureDeformation (0% CPU until CombatImpactEvent commits!)
    sched.registerEffectDomain( Domain::FractureDeformation, sched.presetFor( Domain::FractureDeformation ),
        fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
            auto r = inTick( forEachEvent( fracCursor, [&]( const EventEnvelope<CombatImpactEvent>& ev ) {
                ++detachCount;
                MemberDetachedEvent det{};
                det.massKg = 3.5f;
                det.worldPosCm[0] = ev.payload.worldPosCm[0];
                return emit( det, ev.target );
            } ) ).run( env );
            if ( !r ) return fx::Result<TickOutcome, TickError>::failure( r.error() );
            return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
        } ) );

    // 6. Domain 4: 60 Hz AudioHaptics (woken immediately when MemberDetachedEvent commits!)
    sched.registerEffectDomain( Domain::AudioHaptics, sched.presetFor( Domain::AudioHaptics ),
        fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
            auto r = inTick( forEachEvent( audioCursor, [&]( const EventEnvelope<MemberDetachedEvent>& ) {
                ++clangCount;
                return fx::unit<EventError, EventRuntime>();
            } ) ).run( env );
            if ( !r ) return fx::Result<TickOutcome, TickError>::failure( r.error() );
            return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
        } ) );

    // 7. Domain 5: VariableFrame PresentationRender reading exact RigidPhysics alpha()
    double lastAlpha = 0.0;
    sched.registerEffectDomain( Domain::PresentationRender, sched.presetFor( Domain::PresentationRender ),
        fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
            lastAlpha = env.get<TickClockView>().scheduler->alpha( Domain::RigidPhysics );
            return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
        } ) );

    // 8. Capture clean snapshot at t = 0, run 5 display frames (60 FPS), record digest
    SchedulerSnapshot snap0{};
    sched.snapshotInto( snap0 );
    const EventCursor<CombatImpactEvent> p0 = physCursor, f0 = fracCursor;
    const EventCursor<MemberDetachedEvent> a0 = audioCursor;

    const SimTimeNs frameDtNs = TickRate::hz( 60 ).timeForTick( 1 );
    for ( int f = 0; f < 5; ++f )
        (void)sched.stepFrame( frameDtNs );
    const uint64_t digestRun1 = sched.digest();

    // 9. Roll back cleanly to t = 0 and re-simulate -> BITWISE IDENTICAL digest!
    sched.restore( snap0 );
    physCursor = p0; fracCursor = f0; audioCursor = a0;
    strikeCount = detachCount = clangCount = 0;
    for ( int f = 0; f < 5; ++f )
        (void)sched.stepFrame( frameDtNs );
    const uint64_t digestRun2 = sched.digest();

    const auto fracStats = sched.stats( Domain::FractureDeformation );
    std::printf( "Strikes=%u Detaches=%u Clangs=%u | Fracture ticks=%llu (wakeups=%llu) | alpha=%.3f\n",
                 strikeCount, detachCount, clangCount,
                 fracStats.ticksExecuted, fracStats.eventWakeups, lastAlpha );
    std::printf( "Deterministic rollback match? %s (0x%016llx == 0x%016llx)\n",
                 digestRun1 == digestRun2 ? "YES" : "NO", digestRun1, digestRun2 );
    std::printf( "Topology DOT size: %zu bytes\n", sched.exportTopologyDot().size() );
    return 0;
}
```

### Quick-Reference Cheat Sheet: `EventError`, `TickError` & Tuning Keys

| Error / Config Key | Source File | Meaning & Action |
|---|---|---|
| `EventError::ChannelUnregistered` | `EventBus.hpp` | Forgot `bus.registerEvent<E>()` or `sched.wireEvent<E>()` before parallel tick |
| `EventError::RingOverflow` | `EventBus.hpp` | Channel hit ring capacity under `OverflowPolicy::StrictFail` -> raise `kRingCapacity` or `Core/EventBus` `default_ring_capacity` |
| `EventError::CursorLagged` | `EventBus.hpp` | Slow consumer fell > ring capacity behind -> drain more frequently or raise ring size |
| `TickErrorKind::EventFault` | `SystemScheduler.hpp` | An `inTick(...)` event op failed; inspect `err.eventError` and `err.domain` |
| `max_causal_iterations` | `system_scheduler_config.json` | Bounds same-timestamp cascade loops (`default: 32`) to prevent infinite event ping-pong |
| `default_max_catch_up_steps` | `system_scheduler_config.json` | Prevents spiral-of-death when a frame hitch exceeds several ticks (`default: 4`; watch `stats(d).clampedSteps`) |
| `default_ring_capacity` | `event_bus_config.json` | Power-of-two fallback ring size for channels without explicit `kRingCapacity` (`default: 256`) |
| `max_concurrent_producers` | `event_bus_config.json` | Wait-free `LanePool` capacity (`default: 256` fast lock-free lanes + spill fallback) |

### 10.1 Deep Understanding: Spiral-of-Death Protection & Causal Cascade Safety

Two subtle runtime safeguards protect real shipping games from runaway CPU spikes inside `SystemScheduler`:

1. **Spiral-of-Death Clamping (`default_max_catch_up_steps = 4`):**
   - Suppose macOS pauses your process for **120 ms** (for example, the user alt-tabs or wakes their MacBook from sleep).
   - At `120 Hz` (`8.333 ms` per tick), catching up `120 ms` blindly would try to execute **14 consecutive physics ticks** inside one frame — taking longer than 16.67 ms, which forces even *more* catch-up ticks next frame (the classic "spiral of death")!
   - `SystemScheduler` caps each domain's ticks per `advanceTo()` call at `DomainConfig::maxCatchUpSteps` (default `4`, overridable in `Engine/Config/Core/system_scheduler_config.json`), fast-forwards the excess debt cleanly without drifting the rational tick grid, and increments **`stats(domain).clampedSteps`** so your telemetry HUD immediately highlights the hitch!

2. **Causal Loop Protection (`max_causal_iterations = 32`):**
   - Suppose Domain A emits Event X -> wakes Domain B at timestamp `T` -> Domain B emits Event Y -> wakes Domain A at the *same* timestamp `T` in an accidental infinite ping-pong loop!
   - `SystemScheduler` caps same-timestamp causal cascade waves at `max_causal_iterations` (default `32`), preventing a broken event cycle from freezing the frame forever while keeping legitimate multi-hop chains (`InputCombat -> Combat -> Fracture -> Audio` = 3 hops!) instantaneous at the exact impact nanosecond.

```text
TRACE OF A 100 ms OS HITCH ON A 120 Hz DOMAIN (maxCatchUpSteps = 4):
  Requested advance : +100.0 ms  (= 12 nominal 120 Hz ticks)
  Executed ticks    :  4 ticks   (exact 8.333 ms cadence each -> 33.33 ms simulated)
  Clamped excess    :  8 ticks   (fast-forwarded cleanly; stats.clampedSteps += 1)
  Next normal frame : +16.67 ms  -> IMMEDIATELY back to smooth 2 ticks/frame!
```

### 10.2 Compile-Time Verification With `DomainContract<Emits<...>, Consumes<...>>`

Whenever you register a production domain, prefer `sched.registerContractDomain<MyContract>(...)` over raw `registerEffectDomain(...)`:
- `DomainContract<Emits<CombatImpactEvent>, Consumes<RigidContactEvent>>` automatically pre-registers **every listed emitted and consumed event channel** on `EventBus` at startup (eliminating `EventError::ChannelUnregistered` surprises inside parallel waves!).
- It serves as live, compiler-checked documentation right at the top of each domain's registration site — if an event struct is renamed or deleted, every producer and consumer fails cleanly at compile time instead of failing silently at runtime!

---

## 11. What NOT to Do: Six Event & Scheduling Anti-Patterns

| Anti-Pattern | Why It Breaks OrraMetal | Do This Instead |
|---|---|---|
| **1. Calling `Audio->play()` or `Camera->shake()` directly inside a `RigidPhysics` callback** | Creates data races when Physics runs on 12–18 threads, breaks replay order, and tightly couples `Physics/` to `Audio/` and `Camera/`. | Emit a trivially copyable `RigidContactEvent` or `CombatImpactEvent` via `events::emit(...)` and let downstream domains drain it on their own rate/wave. |
| **2. Calling `bus.publish()` on an unregistered channel inside a parallel wave** | Auto-creating a channel (`ensureChannel`) mutates `channels` vector from a worker thread! | Pre-register every event channel at boot using `bus.registerEvent<MyEvent>()` or `sched.wireEvent<MyEvent>(...)`, and use `tryPublish` / `events::emit` in ticks. |
| **3. Putting `std::string`, `std::vector`, or raw pointers inside an `EventBus` payload** | Fails `static_assert(std::is_trivially_copyable_v<Payload>)` and breaks O(live) binary snapshots and staging chunks! | Store POD IDs, `Entity` handles, `Uuid`s, and fixed `float[3]` arrays inside event payloads. |
| **4. Running a calm or rare system at `120 Hz` "just to be safe"** | Burns CPU cycles polling empty queues every 8.33 ms and increases wave contention. | Use `TickMode::EventDriven` (`0 Hz`) for reactive systems (`FractureDeformation`, `CheckpointIO`) and return `TickOutcome::sleepUntilEvent()` when periodic domains go idle (`FluidPavement`). |
| **5. Forgetting to declare accurate `readResources` / `writeResources` bitmasks on a custom domain** | Two domains writing the same state could be scheduled into the same parallel wave! | Always declare every `Resource` bit your domain reads and writes (`DomainConfig::readResources` / `writeResources`), or start from `sched.presetFor(Domain::...)`. |
| **6. Passing `<Error, Service>` into `fx::ask<>()`** | `fx::ask<S, E = Never>()` takes **`<Service, Error>`** (unlike `fx::succeed<E, R>(val)`). Reversing them produces cryptic template errors. | Remember: `ask<Service, Error>()`, `succeed<Error, Env>(val)`, `fail<Value, Env>(err)`, `defer<Value, Error, Env>(fn)`. |

---

## 12. Where to Go Next

You have now mastered OrraMetal's core runtime loop: immutable Resources, composition-first Entities & Traits, pure `fx::Effect` pipelines, wait-free causal `EventBus`, and multi-rate `SystemScheduler`. Next, discover how designers and technical artists author high-speed curves, springs, blends, shaders, and AI rules visually — with **zero VM overhead**!

### Next in Foundations (Recommended Onboarding Path)
- **Next Chapter:** [Chapter 5: NodeGraph First Principles](05_NodeGraphFirstPrinciples.md) — visual scripting that compiles AOT straight to C++20, 8-wide ARM64 NEON, Metal, and live hot-reloading `.dylib`s, plus bridging NodeGraphs to stack-only HTN AI plans.
- **Previous Chapter:** [Chapter 3: Entities, Components & Traits](03_EntitiesComponentsAndTraits.md)
- [Chapter 1: The OrraMetal Mental Model & Decima Philosophy](01_MentalModelAndDecimaPhilosophy.md)
- [Chapter 2: Resources & Instances](02_ResourcesAndInstances.md)
- [Chapter 6: Config, Data-Driven Defaults & Your First Project](06_ConfigDataDrivenDefaultsAndFirstProject.md)

### Deep Reference Manuals
- **Effects, EventBus & Scheduler Deep Dive:** [Effects, EventBus & Scheduling Reference](../Core/EffectsEventBusAndScheduling.md) · [Lockless Concurrency & Deadlock Prevention](../Core/LocklessConcurrencyAndDeadlockPrevention.md)
- **Physics, Combat, Ragdoll, Audio & Camera:** [Rigid Physics Reference](../Physics/Rigid/RigidSolverJointsAndArticulations.md) · [Combat Timeline, Posture & PartBreak](../Combat/CombatTimelinePostureAndPartBreak.md) · [Articulated & Euphoria Ragdolls](../Physics/Ragdoll/ArticulatedAndEuphoriaRagdolls.md) · [Spatial Audio & Acoustics Reference](../Audio/SpatialAudioAndAcousticPropagation.md) · [Cinema Camera Optics & Film](../Camera/CinemaCameraOpticsAndFilm.md)
- **Persistence & Deterministic Replay:** [Persistence, Replay & NetSync](../Persistence/PersistenceReplayAndNetSync.md) · [Frontier Encrypted Delta & Lag Comp](../Network/FrontierEncryptedDeltaAndLagComp.md)
