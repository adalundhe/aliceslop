# Chapter 1: The OrraMetal Mental Model & Decima Philosophy

> **Reading Time:** ~10–15 minutes  
> **Audience:** Gameplay programmers, engine engineers, technical artists, and new studio collaborators  
> **What You Will Learn:** The seven architectural ideas that make OrraMetal tick, how a single 16.67 ms 60 FPS frame flows across Apple M5 Max's 18 CPU cores and 40 GPU cores, why scenes start visually rich while keeping gameplay opt-in, and where every problem belongs in the engine.  
> **Primary Headers Referenced:** `Engine/Core/Engine.hpp`, `Engine/Core/Entity.hpp`, `Engine/Core/Resource.hpp`, `Engine/Core/CoreFile.hpp`, `Engine/Core/StaticTileBlob.hpp`, `Engine/Core/Effect.hpp`, `Engine/Core/EventBus.hpp`, `Engine/Core/SystemScheduler.hpp`, `Engine/Core/Config.hpp`, `Engine/Core/Scene.hpp`, `Engine/Core/AllCoreRuntime.hpp`

---

## Table of Contents

1. [Why This Exists: One Big Shift Before You Write a Line of Code](#1-why-this-exists-one-big-shift-before-you-write-a-line-of-code)
2. [The Plain-English Mental Model: Blueprint Vault, Filing Cabinets & Pneumatic Tubes](#2-the-plain-english-mental-model-blueprint-vault-filing-cabinets--pneumatic-tubes)
3. [Traditional OOP Engines vs. OrraMetal's Decima Composition Model](#3-traditional-oop-engines-vs-orrametals-decima-composition-model)
4. [The Seven Non-Negotiable Pillars of OrraMetal](#4-the-seven-non-negotiable-pillars-of-orrametal)
   - [Pillar 1: Immutable Resources vs. Mutable Instances](#pillar-1-immutable-resources-vs-mutable-instances)
   - [Pillar 2: Composition-First Entities (8-Byte Handles, Not Class Trees)](#pillar-2-composition-first-entities-8-byte-handles-not-class-trees)
   - [Pillar 3: Static Scene Bypass (`StaticTileBlob`)](#pillar-3-static-scene-bypass-statictileblob)
   - [Pillar 4: Typed Algebraic Effects & Independent Multi-Rate Ticks](#pillar-4-typed-algebraic-effects--independent-multi-rate-ticks)
   - [Pillar 5: Default-On Physical Visuals & Materials vs. Opt-In Gameplay, AI & Audio](#pillar-5-default-on-physical-visuals--materials-vs-opt-in-gameplay-ai--audio)
   - [Pillar 6: `>= 10x` Smaller Memory Footprint Than Unreal Engine 5.9](#pillar-6--10x-smaller-memory-footprint-than-unreal-engine-59)
   - [Pillar 7: Zero Arbitrary Hard Caps & Partial JSON Overrides](#pillar-7-zero-arbitrary-hard-caps--partial-json-overrides)
5. [Coordinate System, Units & Camera Conventions](#5-coordinate-system-units--camera-conventions)
6. [Inside One 16.67 ms Frame on Apple M5 Max (18 CPU Cores + 40 GPU Cores + UMA)](#6-inside-one-1667-ms-frame-on-apple-m5-max-18-cpu-cores--40-gpu-cores--uma)
7. [Side-by-Side Memory Walkthrough: 1 Dynamic Hero vs. 1 Static Courtyard Parcel](#7-side-by-side-memory-walkthrough-1-dynamic-hero-vs-1-static-courtyard-parcel)
8. [First-Day Translation Guide (Coming from UE5 / Unity) & The `Engine/` vs. `Game/` Wall](#8-first-day-translation-guide-coming-from-ue5--unity--the-engine-vs-game-wall)
9. [Map of the Engine: Which System Owns Your Problem?](#9-map-of-the-engine-which-system-owns-your-problem)
10. [Progressive Code Walkthrough: Level 1 -> Level 2 -> Production Pattern](#10-progressive-code-walkthrough-level-1---level-2---production-pattern)
11. [Day-One Diagnostics: Reading Live Health Counters & Fast-Path Invariants](#11-day-one-diagnostics-reading-live-health-counters--fast-path-invariants)
12. [What NOT to Do: Six Classic Anti-Patterns](#12-what-not-to-do-six-classic-anti-patterns)
13. [Where to Go Next](#13-where-to-go-next)

---

## 1. Why This Exists: One Big Shift Before You Write a Line of Code

Most engineers arrive at a new game engine carrying muscle memory from classic object-oriented engines (Unreal's `UObject -> AActor -> APawn -> ACharacter`, Unity's `GameObject + MonoBehaviour` trees, or proprietary C++ virtual hierarchies). In those engines, everything in the world is an "object" that owns a heap allocation, a name string, a transform hierarchy, a virtual `Tick(float dt)` method, and pointers to a dozen other objects.

That model feels friendly for the first 50 objects. At **50,000 objects** in a streaming open world running at 60 FPS with 120 Hz physics and deterministic replay, it quietly collapses:

- **Cache misses dominate CPU time:** Every virtual `Tick()` chases pointers scattered across gigabytes of heap memory.
- **Asset data gets duplicated:** Every spawned barrel or soldier copies default parameters, pointers, and component metadata onto the heap.
- **Static scenery clogs the dynamic world:** A cobblestone street made of 10,000 immovable stones pays the same transform, GC, and scene-graph bookkeeping as an active swordfighter.
- **One monolithic `Tick(dt)` couples everything:** Weather that only changes every 100 ms wakes up at 120 Hz; structural destruction polls empty lists every frame; multithreading becomes a minefield of hidden data races.
- **Memory balloons to multi-gigabyte upfront reservations:** Every subsystem pre-allocates huge fixed pools "just in case."

OrraMetal takes its architectural lineage from **Guerrilla Games' Decima engine** and re-engineers every layer natively for **Apple Silicon Unified Memory Architecture (UMA)** — specifically configurations like **Apple M5 Max (18 CPU cores, 40 GPU cores, 128 GiB unified RAM at ~546 GB/s, 128-byte cache lines, hardware ARMv8 CRC32/NEON/Crypto, and Metal 3/4 `MTLIOCommandQueue`)**.

Before you memorize a single API signature, learn **one core rule**:

> **OrraMetal separates *what something is made of* (immutable Resources), *what is happening to it right now* (tiny mutable Instances & Component pools), *when a system should wake up* (independent rational Tick Domains), and *how systems talk* (typed Effects & lock-free EventBus channels).**

Once that picture clicks, every header in `OrraMetal/Engine/` reads like a clean variation on the exact same theme.

---

## 2. The Plain-English Mental Model: Blueprint Vault, Filing Cabinets & Pneumatic Tubes

Imagine running a huge, busy theatre and workshop instead of a sprawling mansion:

1. **The Blueprint Vault (`Resource<Data>`, `OCF1` CoreFiles, `StaticTileBlob`)**
   - Every architectural blueprint, armor thickness chart, material recipe, skeleton layout, and city block mesh lives in a **locked, read-only vault**.
   - Blueprints are identified by a permanent **128-bit `Uuid`**, never by fragile raw memory pointers or file paths.
   - Five thousand cobblestones or fifty identical guards all point to the **same single read-only blueprint** in memory. Nobody is allowed to scribble on a blueprint.

2. **The Sticky-Note Filing Cabinets (`Entity`, `Registry`, `Pool<T>`, `Instance`)**
   - A live object in the world is not a heavy suitcase full of fields — it is an **8-byte ticket number** (`engine::ecs::Entity { index, generation }`).
   - Instead of storing every possible property on every ticket, each capability has its own compact, tightly packed **filing cabinet** (`Pool<Transform>`, `Pool<Health>`, `Pool<Armor>`, `Pool<AcousticTripwire>`).
   - If a wooden crate does not have AI, Audio, or Combat, **its ticket number simply does not exist in those filing cabinets**. It pays **0 bytes** and **0 CPU cycles** for systems it never uses.

3. **The Static Scenery Stage (`StaticTileBlob`)**
   - Immovable architecture — masonry walls, cobblestones, quays, railings — does not even get an Entity ticket.
   - It is cooked offline into self-contained spatial parcels (`StaticTileBlob`, magic `"1OST"`) with 24-byte quantized vertices and a pre-built 4-wide NEON `QBVH4` tree. When the camera walks away, the entire parcel is freed in **one single block release** instead of destroying 10,000 individual objects.

4. **The Specialist Workshops (`SystemScheduler` Independent Domains)**
   - Physics runs in its own workshop at **120 Hz** (with deterministic 240 Hz inner substeps).
   - AI planning runs in its own workshop at **20 Hz**.
   - Weather & clouds run at **10 Hz**.
   - Thermodynamics & drying run at **2 Hz**.
   - Fracture & structural collapse sit at **0 Hz (`EventDriven`)** — completely asleep, burning **0% CPU** until an impact actually arrives.
   - Because each workshop declares which filing cabinets it reads and writes (`Resource` bitmasks), non-conflicting workshops run **in parallel across all 18 CPU cores** at the exact same simulation timestamp.

5. **The Pneumatic Mail Tubes (`fx::Effect`, `EventBus`, `Entity::dispatch`)**
   - Workshops never reach across the hall and mutate another workshop's private state directly.
   - Instead, they drop a **strictly typed, timestamped capsule** (`CombatImpactEvent`, `RigidContactEvent`, `MemberDetachedEvent`, `WeatherTransitionEvent`) into a wait-free pneumatic tube (`EventBus`).
   - At the end of each wave, the mailroom sorts capsules deterministically by causal timestamp, wakes any sleeping `0 Hz` workshops that care, and lets each workshop drain its inbox on its own schedule.

```text
+------------------------------------------------------------------------------+
|                         ORRAMETAL IN ONE PICTURE                             |
+------------------------------------------------------------------------------+
|                                                                              |
|  [IMMUTABLE VAULT]                    [MUTABLE RUNTIME]                      |
|  Read-only, UUID-addressed            Compact, contiguous, generational      |
|  - Resource<Data>                     - Entity (8 B handle)                  |
|  - CoreFile ("OCF1", 0-malloc mount)  - Pool<T> (dense + 4 KiB PagedSparse)  |
|  - StaticTileBlob ("1OST", bypasses   - Instance<Data, State, Variant, Mut>  |
|    ECS completely!)                   - AlignedBox<T> (128 B Config PODs)    |
|          \                                      /                            |
|           \  const pointer (0 copy)            /  read/write bitmasks        |
|            v                                  v                              |
|  +------------------------------------------------------------------------+  |
|  |         INDEPENDENT MULTI-RATE WORKSHOPS (SystemScheduler)             |  |
|  |  120 Hz RigidPhysics | 120 Hz InputCombat | 60 Hz Audio | 20 Hz AI     |  |
|  |  30 Hz Gas | 10 Hz Weather | 2 Hz Thermal | 0 Hz EventDriven Fracture  |  |
|  +------------------------------------------------------------------------+  |
|                     |                                ^                       |
|                     | fx::Effect emit<T>()           | drain<T>() / wake()   |
|                     v                                |                       |
|  +------------------------------------------------------------------------+  |
|  |        LOCK-FREE CAUSAL MAILROOM (EventBus + Entity::dispatch)         |  |
|  |   Wait-free per-thread staging -> deterministic wave-barrier flush     |  |
|  +------------------------------------------------------------------------+  |
+------------------------------------------------------------------------------+
```

---

## 3. Traditional OOP Engines vs. OrraMetal's Decima Composition Model

To appreciate why OrraMetal rejects inheritance trees and monolithic update loops, compare both designs side by side:

```mermaid
flowchart TD
    subgraph Traditional["Traditional OOP Inheritance Engine"]
        direction TB
        UObj["UObject (Refcount, GC, Name, Reflection)"]
        Actor["AActor (Transform, TickList, NetRole, Tags)"]
        Pawn["APawn (Controller, Perception, Movement)"]
        Char["ACharacter (Capsule, Mesh, AnimBP, CMC)"]
        Hero["AHero (Combat, Inventory, Audio, UI)"]
        Crate["ACrate (Inherits unused Tick, Net, Tags)"]
        StaticStone["AStaticMeshActor x 10,000 (10k heap nodes)"]
        MonoTick["Monolithic Frame Loop: for actor in world: actor->Tick(dt)"]

        UObj --> Actor
        Actor --> Pawn --> Char --> Hero
        Actor --> Crate
        Actor --> StaticStone
        Hero -. "virtual call + cache miss" .-> MonoTick
        Crate -. "virtual call + cache miss" .-> MonoTick
        StaticStone -. "scene graph overhead" .-> MonoTick
    end

    subgraph OrraMetal["OrraMetal Composition-First Architecture"]
        direction TB
        Vault["Immutable Vault: Resource / CoreFile (OCF1) / StaticTileBlob"]
        EHandle["Entity (8 B: index + generation)"]
        Pools["Contiguous Component Pools (PagedSparse + Dense Array)"]
        Traits["Declarative Component Traits (O(1) Bitmask)"]
        Msg["Open Message Routing (Entity::dispatch + fx::Effect)"]
        Sched["Multi-Rate SystemScheduler (120 / 60 / 30 / 20 / 10 / 2 / 0 Hz)"]
        Bus["Wait-Free Causal EventBus"]

        Vault -- "shared const ptr (0 copy)" --> Pools
        EHandle -- "O(1) index" --> Pools
        Pools --> Traits
        Traits --> Msg
        Pools --> Sched
        Sched -- "typed events" --> Bus
        Bus -- "wake 0 Hz domains" --> Sched
    end
```

### Concrete Architectural Contrast

| Design Axis | Traditional OOP Engine | OrraMetal (Decima + Apple Silicon UMA) |
|---|---|---|
| **Identity of a live actor** | Heap-allocated `AActor*` pointer (hundreds to thousands of bytes + GC tracking) | `engine::ecs::Entity` (**8 bytes**: `uint32_t index`, `uint32_t generation`) |
| **Asset vs. runtime state** | Mutable asset properties copied or wrapped into live actor subobjects | Strict split: immutable `Resource<Data>` (in `OCF1` binary blob) vs. tiny mutable `Instance` |
| **Static scenery (walls, roads)** | Thousands of `StaticMeshActor` objects in the actor graph | `StaticTileBlob` bypasses ECS completely; 24 B quantized verts + NEON `QBVH4` |
| **Adding behavior to an actor** | Subclassing or heavy `UActorComponent` inheritance with virtual `TickComponent` | Attach plain C++20 structs to `Registry::Pool<T>`, declare `TraitsList<...>` and `Messages<...>` |
| **Unused features on a simple prop** | Pays base-class fields, vtable pointers, reflection overhead | **0 bytes** and **0 CPU cycles** — absent from unused pools |
| **Visual scripting** | Bytecode VM interpreter (`UFunction` thunking, per-node virtual overhead) | AOT-compiled `Engine/Graph/` → SSA IR → native C++20 / 8-wide NEON / Metal + `.dylib` hot-reload |
| **AI planning** | Dynamic behavior-tree pointer graph allocating nodes on heap | AOT stack-only `goto`-backtracking HTN planner (`Engine/AI/HTN/`) — **0 heap allocs/plan** |
| **Cross-system communication** | Untyped multicast delegates, global singletons, direct pointer mutation | Pure `fx::Effect<T, E, R>`, open `Entity::dispatch()`, wait-free causal `EventBus` |
| **Tick scheduling** | Single frame-rate `Tick(dt)` with brittle tick groups | Independent rational `TickRate` domains (`120..0 Hz`), conflict-free parallel DAG waves |
| **Engine tuning & limits** | Hardcoded constants or forked engine `.ini` copies | Mirrored strict RFC 8259 `*_config.json` + 4-layer partial JSON patches + `0 = unbounded` |

---

## 4. The Seven Non-Negotiable Pillars of OrraMetal

Every system in `OrraMetal/Engine/` obeys seven engineering invariants. You can verify every number below directly in the source headers and `ARCHITECTURE.md`.

### Pillar 1: Immutable Resources vs. Mutable Instances

In `Engine/Core/Resource.hpp` (bridging `OrraResources/OrraResource.h`), OrraMetal enforces a hard boundary between **blueprints** and **live state**:

- **`engine::core::Uuid`** (16 bytes): Universal identity for every authored resource. Nil UUIDs are rejected at construction.
- **`engine::core::Resource<Data>`**: Holds `const Uuid uuid` and `const Data data`. Because `data` is `const`, the compiler itself prevents gameplay code from mutating shared asset definitions.
- **`engine::core::Instance<Data, State, Variant, Mutation>`**: Holds a `const Resource<Data>* base` pointer plus per-instance mutable `State`, deterministic identity-keyed `Variant` (using cursorless `Variation`), and persistent `Mutation` history. Empty `CommonVariant` and `NoMutation` use `[[no_unique_address]]`, costing **0 bytes** when omitted.
- **`CoreFile` (`OCF1`) + `CoreStreamer`**: Offline-cooked binary blobs mount in-place into `RelocatableHeap` (or zero-copy over `mmap` pages) with **zero `malloc` calls per object**. Internal pointers use 4-byte self-relative `OffsetPtr<T>`, so background heap defragmentation slides blobs cleanly without re-patching internal pointers.

> **Deep dive:** [Chapter 2: Resources & Instances](02_ResourcesAndInstances.md)

### Pillar 2: Composition-First Entities (8-Byte Handles, Not Class Trees)

In `Engine/Core/Entity.hpp` (`namespace engine::ecs`):

- An `Entity` is strictly `{ uint32_t index = 0, generation = 0; }` (`static_assert(sizeof(Entity) == 8)`). Generation `0` is invalid.
- Destroying an entity increments its slot's `generation` so stale handles fail safely (`Delivery::Stale`) instead of silently corrupting a newly spawned actor that recycled the same array index.
- Every `Registry::Slot` is **56 bytes** and holds a 32-byte `storage::Bitmask` covering 255 inline component types plus an overflow sentinel bit (bit 255) for unbounded component types.
- Components live in contiguous `Pool<T>` arrays indexed by `PagedSparse` (on-demand 1,024-entry / 4 KiB pages), so a rare singleton component attached to entity #50,000 allocates **only one 4 KiB page**, never a 200 KiB flat array.
- **Component Traits** (`using Traits = TraitsList<DamageableTrait, ThermalTrait>;`) let systems filter entities in **O(1)** via `registry.hasTrait<DamageableTrait>(e)` without knowing which concrete armor or body component provided that capability.
- **Open Message Dispatch** (`Entity::dispatch(msg)`) invokes only the components attached to that entity that declared `using Handles = Messages<...>;` (ordered by deterministic priority), while closed compile-time `Entity::send(req)` folds across a fixed `Receivers = Components<A, B>` list.

Measured M5 Max cost: `Entity::each<Common>` runs at **`0.20 ns/entity`**, and multi-component joins `each<Common, Rare>` drive from the smallest dense pool at **`0.72 ns/match`**.

> **Deep dive:** [Chapter 3: Entities, Components & Traits](03_EntitiesComponentsAndTraits.md)

### Pillar 3: Static Scene Bypass (`StaticTileBlob`)

In `Engine/Core/StaticTileBlob.hpp`:

- Worlds have orders of magnitude more static geometry than dynamic actors. Giving every brick arch, kerbstone, and wharf piling an `Entity` would waste megabytes and milliseconds.
- Instead, `StaticTileCooker::cook(...)` packs an entire spatial parcel into one immutable `StaticTileBlob` (magic `0x54534F31u` = `"1OST"`):
  - **`PackedStaticVertex` (24 bytes)** — `2.67x` smaller than legacy 64-byte `Vertex`, using `int16_t` local coordinates relative to the tile anchor (`anchorCm`), `snorm16` normals, `unorm16` UVs, `uint16_t materialId`, and packed RGBA8 color/AO.
  - **`TileClusterBatch` (64 bytes)** — pre-sorted draw batches grouped by `surfaceDomain`, `filterBits` (main / shadow / reflection / parent proxy), and LOD distance bounds.
  - **`QBVH4Node` (128 bytes = 1 Apple Silicon cache line)** — evaluates 4 child AABBs simultaneously via ARM64 NEON (`testQBVH4FrustumNEON` / `cullTileFrustumNEON`).
  - **`TileOccluderQuad`** — coarse software occluders for early depth rejection.
- `SpatialRingStreamer` asynchronously loads LOD0/LOD1/LOD2 rings around the camera (`lod0_radius = 1`, `lod1_radius = 3`, `lod2_radius = 5` by default in `Engine/Config/Core/static_tile_blob_config.json`) into `RelocatableHeap` and evicts distant parcels in **one single `heap.free()` call**.

### Pillar 4: Typed Algebraic Effects & Independent Multi-Rate Ticks

In `Engine/Core/Effect.hpp`, `Engine/Core/EventBus.hpp`, and `Engine/Core/SystemScheduler.hpp`:

- **No exceptions for control flow, no untyped callbacks:** Operations return immutable `fx::Effect<Value, Error, Services, F>` descriptions carrying explicit service requirements (`fx::Env<Services...>`) and compact tagged `fx::Result<T, E>` outcomes (8 bytes for `Result<float, int>`).
- **Wait-free causal `EventBus`:** Worker threads publish trivially copyable `EventEnvelope<Payload>` capsules into exclusively leased per-thread staging chunks (`RawStagingChunk`, 512 B, 128 B cache-line aligned). At wave barriers, `flush()` commits in exact deterministic causal order `(simTimeNs, sourceDomain, localOrder, target.index, target.generation)` at **`7.48 ns/event` (133.7M events/sec, 0 heap allocs)** and empty waves return in **`0.94 ns`**.
- **Independent multi-rate `SystemScheduler`:** Every subsystem registers its natural rational `TickRate` (128-bit integer math = **0 ns cumulative drift across centuries**) and its `Resource` read/write bitmasks:
  - `InputCombat`: **120 Hz** `FixedRate`
  - `RigidPhysics`: **120 Hz** `Substepped` (`substeps = 2` -> **240 Hz** inner solver)
  - `AnimationIK`: **120 Hz** `FixedRate` (in `SystemSchedulerConfig` / `system_scheduler_config.json`; `EngineConfig` uses `60 Hz` for lighter host setups — see Chapter 4)
  - `FluidPavement`: **60 Hz** `FixedRate` (sleep-on-calm via `TickOutcome::sleepUntilEvent()`)
  - `AudioHaptics`: **60 Hz** `FixedRate` + immediate event wakeup
  - `GasAtmosphere`: **30 Hz** `FixedRate`
  - `AiHtnPlanning`: **20 Hz** `FixedRate` + immediate alert wakeup
  - `ProceduralStreaming`: **15 Hz** `FixedRate` + cell-crossing wakeup
  - `WeatherClouds`: **10 Hz** `FixedRate` + lightning wakeup
  - `ThermalEvaporation`: **2 Hz** `FixedRate`
  - `FractureDeformation`: **0 Hz `EventDriven`** (0% idle CPU!)
  - `CheckpointIO`: **0 Hz `EventDriven`** on dedicated `asyncIOLane`
  - `PresentationRender`: **`VariableFrame`** at display Hz, reading exact sub-step interpolation `scheduler.alpha(Domain::RigidPhysics)`

> **Deep dive:** [Chapter 4: Typed Effects, Messages & Independent Ticks](04_TypedEffectsMessagesAndIndependentTicks.md)

### Pillar 5: Default-On Physical Visuals & Materials vs. Opt-In Gameplay, AI & Audio

OrraMetal draws a deliberate, studio-friendly line between **making a world look physically believable immediately** and **forcing game-specific simulation overhead on projects that do not need it**:

| Category | Engine Policy | Real Backing Config / Subsystem | Cost When Unused |
|---|---|---|---|
| **Physical Materials & Surface Physics** | **Default-On** | `SubstrateMaterial` (`Engine/Config/Materials/substrate_material_config.json` -> `"enabled_by_default": true`), `WeatheringField` (`weathering_field_config.json` -> `"enabled_by_default": true`), 73 calibrated `MaterialTraits` (Washburn capillary imbibition, frost/ice, CPU<->GPU parity) | Always calibrated out of the box |
| **Rendering, Lighting, Optics & Sky** | **Default-On** | `RenderGraph`, `ClusteredPBR`, `PostProcess` (AgX + EDR4x), `CheckerboardTAA`, `GpuVisibility`, `CinemaCamera` (`CameraLens` / `PhysicalLens`), `NubisClouds`, `VoxelIrradiance` | Automatically dead-pass culled by `RenderGraph` if a pass has no consumer |
| **Gameplay, Combat, AI, Senses, Nav, Audio, NetSync** | **Opt-In** | `Engine/AI/HTN/`, `Engine/AI/Senses/`, `Engine/Combat/`, `Engine/Navigation/`, `Engine/Audio/`, `Engine/Gameplay/`, `Engine/Persistence/` | **0 bytes & 0 CPU** unless you register their components and tick domains |
| **Game-Layer Isolation** | **Strictly Enforced** | `OrraMetal/Engine/` has **zero** `#include`s of `Game/`, zero `../` parent includes, and zero game-specific symbols — verified continuously by `Tools/check-config-mirror.py --check-boundaries` | Engine stays 100% reusable across projects |

If you drop a single mesh into a fresh OrraMetal scene with a physical material ID, it immediately responds correctly to lighting, wetness, roughness, exposure, and tone mapping — without having to wire up an AI director, a combat damage model, or a spatial reverb solver until your project actually asks for them.

#### Three Concrete Boot Profiles: Pay Only for What You Enable

Because visuals and physical material parity are default-on while gameplay, AI, and audio are strictly opt-in, the exact same `OrraMetal/Engine/` headers power three completely different boot profiles without `#ifdef` forks:

```text
+------------------------------------------------------------------------------+
| PROFILE 1: Headless Tool / Unit Test / Cooker  (~1–4 MiB RAM, < 2 ms boot)   |
|   Active: ConfigRegistry + CoreStreamer + Registry + EventBus + Scheduler    |
|   Unused: RenderGraph, Audio, AI, Nav, Combat, Cloth -> 0 B allocated        |
+------------------------------------------------------------------------------+
| PROFILE 2: Artist Look-Dev / Film Plate / Studio Preview  (~128–256 MiB)     |
|   Active: Profile 1 + SubstrateMaterial (default-on) + WeatheringField       |
|           (default-on) + RenderGraph + ClusteredPBR + PostProcess (AgX/EDR4x)|
|           + PhysicalLens + NodeGraph HotReload                               |
|   Unused: HTN AI, SensoryCortex, DynamicNavMesh, Combat -> 0 B, 0 CPU        |
+------------------------------------------------------------------------------+
| PROFILE 3: Full Playable Open World  (10x leaner than UE 5.9 baseline)       |
|   Active: Profile 2 + StaticTileBlob SpatialRingStreamer + RigidPhysics      |
|           (120/240 Hz) + AnimationIK + Combat + HTN AI (20 Hz) + SpatialAudio|
|           (60 Hz) + EventDriven Fracture (0 Hz idle) + SaveReplaySystem      |
|   Tuned:  100% via 3-line partial JSON overrides (0 hardcoded caps!)         |
+------------------------------------------------------------------------------+
```

Notice how Profile 2 ("film / look-dev") and Profile 3 ("playable Yard / city") share the **exact same materials, shaders, camera optics, lighting, and character rigs** — there is never a "preview-only material hack" or separate offline renderer to keep in sync.

### Pillar 6: `>= 10x` Smaller Memory Footprint Than Unreal Engine 5.9

Every core data structure in OrraMetal is sized for Apple Silicon's 128-byte cache lines and unified memory bandwidth rather than legacy discrete-GPU multi-GiB upfront reservations:

```text
+==============================================================================+
|              ORRAMETAL vs. UNREAL ENGINE 5.9 MEMORY DISCIPLINE               |
+==============================================================================+
| Subsystem / Structure         | OrraMetal (Verified)   | Typical UE 5.9 Ref  |
+-------------------------------+------------------------+---------------------+
| Live Entity handle            | 8 bytes                | ~1-4 KiB AActor     |
| Entity registry slot          | 56 bytes (0 B traits   | Heavy UObject +     |
|                               | until declared)        | reflection tables   |
| Mounted CoreFile metadata     | 56 bytes (0 inner vec) | >1.1 KiB UPackage   |
| Static world vertex           | 24 bytes quantized     | 48-64+ B FVertex    |
| Compute PSO tracking record   | ~68 B (Hot/Cold SoA)   | ~960 B (14.1x)      |
| Spatial streaming zone scan   | 21 B/zone NEON array   | ~256+ B/cell obj    |
| 128-cell destructible state   | ~76 bytes bitmask      | Multi-KiB Chaos obj |
| 16-part breakable armor state | <= 2,048 B (~128 B/pt) | ~30+ KiB BodyInst   |
| 1-hour deterministic replay   | < 500 KiB (216k ticks) | Tens of MiB         |
| Default high-mip texture pool | 128-256 MiB (lean,     | 1-4 GiB upfront     |
|                               | grows via override)    | reservation         |
+==============================================================================+
```

Because `Engine/` avoids upfront multi-gigabyte allocations, small tools, unit tests, and artist previews boot in milliseconds while massive open worlds scale smoothly upward via config overrides.

### Pillar 7: Zero Arbitrary Hard Caps & Partial JSON Overrides

Legacy engines bake arbitrary ceilings deep into headers (`MAX_BONE_INFLUENCES = 4`, `MAX_MATERIALS = 256`, `MAX_DOMAINS = 64`). OrraMetal replaces them with:

1. **Unbounded-by-default schemas (`0 = unbounded`):** Look at `Engine/Config/Materials/material_traits_config.json` (`"max_materials": 0`), `Engine/Config/Core/scene_config.json` (`"max_vertices_per_mesh": 0`), and `Engine/Config/Cooker/asset_cooker_config.json` (`"max_assets": 0`, `"max_meshlets": 0`).
2. **Generous upward scaling:** `gpu_skinning_and_micro_deform_config.json` defaults `max_bone_influences` to `8` (already 2x the legacy 4-weight cap) and scales cleanly to `12`, `16`, or up to `65535` via inline-4 + overflow weight slices.
3. **4-Layer Deep JSON Partial Overrides:** Change one leaf key in 3 lines of JSON via `ORRA_CONFIG_OVERRIDES`, `registry.addOverrideSearchRoot(dir)`, or `registry.setEngineOverrideJson(...)` without ever editing `OrraMetal/Engine/Config/` or copying a 1,700-line JSON file.

> **Deep dive:** [Chapter 6: Config, Data-Driven Defaults & Your First Project](06_ConfigDataDrivenDefaultsAndFirstProject.md)

---

## 5. Coordinate System, Units & Camera Conventions

Mixing up units (`m` vs `cm`) or handedness (`Z-up` vs `Y-up`) is the fastest way to introduce silent physics, animation, and rendering bugs. OrraMetal standardizes every convention across C++, Metal, and DCC bridges (verified in `Engine/Core/Scene.hpp`, `Engine/Audio/SpatialAudioEngine.hpp`, and `Engine/Camera/CameraDirector.hpp`):

```text
           +Z (Up)
            ^
            |
            |    +Y (Left)
            |   /
            |  /
            | /
            +-----------> +X (Forward)

  World Space: Right-Handed, Z-Up, Centimetre (cm) Positions
    cross(+X forward, +Z up) = -Y right   (so +Y = Left, -Y = Right)
```

| Quantity | Canonical Unit & Convention | Field Naming Convention (Verified in Engine Headers) |
|---|---|---|
| **World position & bounds** | **Centimetres (`cm`)**, right-handed **Z-up**, **`+X` forward**, **`+Y` left** | `worldPosCm[3]`, `anchorCm`, `boundsMin`, `focusDistanceCm`, `slopCm` |
| **Linear velocity & speed** | **SI `m/s`** (metres per second) | `linearVelMps[3]`, `windMps[3]`, `slipMps`, `speedMps` |
| **Angular velocity & angles** | **SI `rad/s`** and **radians** (degrees explicitly suffixed `Deg`) | `angularVelRadS[3]`, `angleRadians`, `selfContactOnsetDeg` |
| **Mass, force, impulse, energy** | **SI `kg`, `N`, `N*s`, `J`** | `massKg`, `loadN`, `impulseNs`, `energyJ` |
| **Pressure, stress, density** | **SI `Pa` / `MPa` / `kPa`, `kg/m^3`** | `compressive_pa`, `shear_kpa`, `density_kg_m3` |
| **Time** | **Exact integer nanoseconds (`SimTimeNs = uint64_t`)** in scheduler/events; **seconds (`s`)** in float APIs | `simTimeNs`, `dtNs`, `dtSeconds`, `enter`/`exit` (seconds) |
| **Color & radiance** | **Linear RGB** in world/shader math (never sRGB in lighting arithmetic) | `linearRgb`, `albedo`, `radiance` |
| **Camera local basis** | **`+X` right, `+Y` up, `+Z` forward**; **Reversed-Z** (`near -> 1.0`, `far -> 0.0`) | Matches `CameraDirector.hpp` & `GpuVisibility.hpp` |
| **DCC bridges (Blender / Maya)** | Blender Z-up native; Maya Y-up converted cleanly at export with parity checks | Validated by `AssetValidator` & `Tools/validate-cooked-assets.py` |

> **Rule of thumb:** Positions, mesh vertices, camera focus, and tile extents are in **centimetres (`cm`)** so sub-millimetre character detail stays crisp in float32; forces, velocities, masses, energies, and thermodynamics are in **pure SI units** so textbook physics formulas apply with zero hidden scaling factors!

---

## 6. Inside One 16.67 ms Frame on Apple M5 Max (18 CPU Cores + 40 GPU Cores + UMA)

Why does OrraMetal perform so differently on Apple Silicon than a ported Windows/DirectX engine? Because **CPU and GPU share the exact same 128 GiB physical Unified Memory (`~546 GB/s`)**, and **Apple M5 Max exposes two distinct CPU core tiers** that `Engine/Core/AllCoreRuntime.hpp` understands natively:

- **6 Super Cores:** `128 KiB` L1D per core, sharing a **`16 MiB` L2** cache (`ExecutionTier::SuperCluster`, `USER_INTERACTIVE` QoS). Best for latency-sensitive, L2-resident bursts.
- **12 Performance Cores:** `64 KiB` L1D per core, across **two `8 MiB` L2** clusters (`USER_INITIATED` QoS). Together with the 6 Super cores, `allCoreTeam()` harnesses **all 18 physical cores** (`ExecutionTier::AllCores`) with zero-convoy Darwin futex barriers (`os_sync_wait_on_address`) — `0` syscalls when hot, `0%` idle CPU when cold, and **bitwise identical `1T == 18T` determinism**.
- **40 GPU Cores (Metal TBDR + Async Compute + `MTLIOCommandQueue`):** Zero-copy `newBufferWithBytesNoCopy:` reads CPU-produced physics/pose rings directly without PCIe staging copies, while `MTLIOCommandQueue` streams textures straight from NVMe into Metal placement heaps at **`33.98 GB/s` raw** (`56.6x` faster than CPU blit).

Here is how a single **16.67 ms (60 FPS)** display frame actually unfolds across CPU, GPU, and NVMe on M5 Max (using real measured M5 Max timings from `ARCHITECTURE.md`):

```text
Time (ms)  0.0       1.0       2.0       4.0       6.0       8.0       10.0      16.67
           |---------|---------|---------|---------|---------|---------|---------|
CPU Super  [Wave 1:  ][Wave 2: ][Wave 3: ][Pack &  ][Encode  ]
(6 cores)  [120Hz    ][120Hz   ][120Hz   ][Commit  ][Metal   ]  (CPU idle /
           [Input +  ][Rigid   ][Step 2  ][40-Core ][Render  ]   headroom > 13 ms!)
           [Combat   ][Physics ][Physics ][CBs     ][Graph   ]
           [+ Audio  ][240Hz   ][+ AnimIK][0.05ms  ]
CPU Perf   [20Hz HTN ][Parallel Islands  ][15Hz    ][Defrag  ]
(12 cores) [AI Plan  ][NEON ManifoldBatch][Ring    ][64 KiB  ]
           [63 ns!   ][0.395ms @ 12T!    ][Stream  ][budget  ]
           |         |         |         |         |         |         |
EventBus   +---flush-+---flush-+---flush-+---flush-+         |
           | (7.5ns/ev, wakes 0Hz Fracture if hit) |         |
NVMe/MTLIO [==== Direct NVMe -> GPU Placement Heap (33.98 GB/s raw / 6.72 GB/s LZ4) ====]
           |                                       |         |         |
GPU 40C    |  (Previous frame finishing/async)     [GpuVis   ][Cluster ][PostProc]
(Metal 4K) |                                       [64 us +  ][PBR     ][2.41ms  ]
           |                                       [Place    ][2.18ms  ][+TAA/SSR]
           |                                       [101 us   ][+HairOIT][1.07ms  ]
           |                                       [+SWE/VFX ][0.21ms  ][+4K UI  ]
           |---------------------------------------|---------|---------|--------->
                                                                ~6.2 ms total 4K GPU!
                                                                (~10.4 ms headroom!)
```

Look closely at the **Wave Boundaries** between CPU domains:

```mermaid
flowchart LR
    FrameStart["Frame Start (dt = 16.67 ms)"] --> W1["Wave 1: t = +8.33 ms\nInputCombat (120 Hz) || AudioHaptics (60 Hz)"]
    W1 --> F1["EventBus::flush()\n(Deterministic causal sort + wake 0 Hz domains)"]
    F1 --> W2["Wave 2: t = +8.33 ms\nRigidPhysics (2x 240 Hz substeps, 12T) || AiHtnPlanning (20 Hz)"]
    W2 --> F2["EventBus::flush()\n(Wake FractureDeformation 0 Hz if impact occurred)"]
    F2 --> W3["Wave 3: t = +8.33..16.67 ms\nAnimationIK || FractureDeformation (if woken) || Step 2 of 120 Hz"]
    W3 --> F3["EventBus::flush()\n(Commit all simulation events)"]
    F3 --> Pres["PresentationRender (VariableFrame)\nReads scheduler.alpha() -> Metal RenderGraph (40C GPU)"]
    Pres --> Defrag["Budgeted RelocatableHeap::defragmentStep()\n(64 KiB/frame, 0 stalls)"]
```

Notice two crucial properties:
1. **Physics advances twice** (`2 x 8.333 ms = 16.667 ms`) inside one 60 FPS display frame — and because `RigidPhysics` uses `TickMode::Substepped` with `substeps = 2`, the solver actually executes **four exact 4.167 ms substeps** per 60 FPS frame without the rest of the engine having to run at 240 Hz!
2. **If a frame takes 17.5 ms instead of 16.67 ms**, `SystemScheduler` still steps every fixed-rate domain at its exact rational cadence (capped by `maxCatchUpSteps` to prevent spirals of death), and `PresentationRender` calls `scheduler.alpha(Domain::RigidPhysics)` to interpolate visual transforms cleanly to the exact display presentation instant.

### Visual Frame Budget on M5 Max (Measured 4K Metal Passes vs. 16.67 ms Target)

Measured directly on Apple M5 Max (40-core GPU, 4K output, from `ARCHITECTURE.md`), OrraMetal's default-on rendering pipeline spends roughly **6.2 ms** of its **16.67 ms** 60 FPS frame budget — leaving over **10.4 ms** of GPU headroom for dense scenes, higher ray budgets, or 120 FPS ProMotion displays:

```mermaid
xychart-beta
    title "Measured M5 Max 4K GPU Pass Cost vs. 16.67 ms Frame Budget (ms)"
    x-axis ["GpuVis", "Placement", "HairOIT", "TAA+SSR", "ClusterPBR", "PostProc", "TotalGPU", "60FPSCap"]
    y-axis "Milliseconds (ms)" 0 --> 18
    bar [0.064, 0.101, 0.210, 1.070, 2.180, 2.410, 6.200, 16.670]
```

And on the CPU side, look at the **single-frame execution state machine** that `SystemScheduler::stepFrame()` and `DecimaEngineHost` run every display tick:

```mermaid
stateDiagram-v2
    [*] --> AdvanceClock: "frameDtNs arrives (e.g. 16.67 ms)"
    AdvanceClock --> ComputeDue: "Advance exact integer SimTimeNs"
    ComputeDue --> BuildWave: "Select earliest due timestamp"
    ComputeDue --> Presentation: "All domains caught up to targetNs"

    BuildWave --> RunParallelWave: "Greedy conflict-free resource bitmask batch"
    RunParallelWave --> FlushEventBus: "All workers finish wave (zero-convoy futex)"
    FlushEventBus --> CheckCausalWake: "Sort staging chunks by (simTime, domain, order, entity)"
    CheckCausalWake --> BuildWave: "0 Hz EventDriven domain woken at same timestamp"
    CheckCausalWake --> ComputeDue: "No same-timestamp wakes remaining"

    Presentation --> EncodeMetal: "Run PresentationRender (VariableFrame) reading alpha()"
    EncodeMetal --> BudgetedDefrag: "RelocatableHeap::defragmentStep(budgetBytes)"
    BudgetedDefrag --> [*]: "Return AdvanceSummary (0 stalls)"
```

Look closely at the loop between `CheckCausalWake` and `BuildWave`: when `RigidPhysics` emits a `CombatImpactEvent` or `RigidContactEvent` at `t = 8.333 ms`, `FlushEventBus` wakes `FractureDeformation` (which sits at `0 Hz EventDriven`) **at the exact same simulation timestamp `t = 8.333 ms`** before the clock moves on to `t = 16.667 ms`. Zero-latency causality without polling!

### Why `AllCoreRuntime` Matters on Apple Silicon

Apple M5 Max is **asymmetric by design**: 6 Super cores (large 128 KiB L1D, shared 16 MiB L2) + 12 Performance cores (64 KiB L1D, two 8 MiB L2 clusters). Generic thread pools treat all 18 cores identically and pay `pthread_cond_broadcast` kernel lock convoys every wave. `Engine/Core/AllCoreRuntime.hpp` fixes both problems:

| Execution Tier | Cores Used | Best Workload | Synchronization Mechanism |
|---|---|---|---|
| `ExecutionTier::SuperCluster` | 6 Super cores (`16 MiB` shared L2) | Small/medium latency-critical bursts (`< 64 KiB` hot state, tight reductions) | Darwin `os_sync_wait_on_address` user-space futex (`0` syscalls when hot) |
| `ExecutionTier::AllCores` | All 18 cores (6 Super + 12 Performance) | Wide parallel physics islands, NEON culling, batch graph evaluation, parallel CoreFile mount | Per-slot cache-line-aligned atomic epoch + deterministic reduction order (`1T == 18T`) |
| `ExecutionTier::Auto` | Automatically picks tier from item count & work hint | General parallel-for work across subsystems | `0%` CPU usage when idle (`os_sync_wait_on_address` sleeps workers cleanly) |

---

## 7. Side-by-Side Memory Walkthrough: 1 Dynamic Hero vs. 1 Static Courtyard Parcel

Nothing cements the OrraMetal mental model faster than counting **exact bytes and ownership** for two objects sitting right next to each other in the same scene:

1. **Object A — A Static Courtyard Parcel:** 4,000 triangles of cobblestones, stone arches, drain grates, and masonry steps (say, 2,400 unique vertices + 12,000 indices + 6 material clusters + 16-node `QBVH4` tree).
2. **Object B — One Dynamic Hero Actor:** A playable character with transform, velocity, animation playback, combat health/posture, and a shared read-only character blueprint — without attaching AI or destruction components.

```text
+==============================================================================+
|  OBJECT A: STATIC COURTYARD PARCEL (4,000 tris, 2,400 verts, 12,000 idx)     |
|  Bypasses ECS completely! Stored as ONE StaticTileBlob ("1OST") allocation   |
+==============================================================================+
|  Registry::Slot count        : 0 slots           (       0 bytes)            |
|  Component Pool entries      : 0 entries         (       0 bytes)            |
|  StaticTileHeader            : 1 header          (      64 bytes)            |
|  PackedStaticVertex x 2,400  : 24 B each         (  57,600 bytes)            |
|  uint32_t indices x 12,000   : 4 B each          (  48,000 bytes)            |
|  TileClusterBatch x 6        : 64 B each         (     384 bytes)            |
|  QBVH4Node x 16              : 128 B cache-line  (   2,048 bytes)            |
|  TileOccluderQuad x 4        : 64 B each         (     256 bytes)            |
|  RelocatableHeap Handle      : 1 handle          (       8 bytes)            |
|  --------------------------------------------------------------------------  |
|  TOTAL FOR ENTIRE 4,000-TRI PARCEL               : ~108.4 KiB (1 single ptr) |
|  Eviction cost when player walks away            : 1 heap.free() call (O(1)) |
|  Per-frame CPU tick cost                         : 0 ns (NEON frustum cull)  |
+==============================================================================+

+==============================================================================+
|  OBJECT B: DYNAMIC HERO ACTOR (Composed Entity, Opt-In Capabilities Only)    |
+==============================================================================+
|  Entity handle (held by camera/input)            :       8 bytes (idx + gen) |
|  Registry::Slot (56 B + 32 B inline Bitmask)     :      56 bytes             |
|  Trait bitmask slot (demand-allocated uint64_t)  :       8 bytes             |
|  Transform + Velocity dense pool entries         :      32 bytes             |
|  Instance<HeroBlueprint, HeroState>              :      8 B ptr + ~64 B state|
|    -> points to shared Resource<HeroBlueprint>   :       0 B duplicated!     |
|  Animation / Combat components (opt-in)          :    ~256 bytes             |
|  Unused AI HTN / Senses / Destruction / Cloth    :       0 bytes (absent!)   |
|  --------------------------------------------------------------------------  |
|  TOTAL UNIQUE DYNAMIC RAM FOR HERO ENTITY        :    ~424 bytes             |
|  Shared immutable blueprint (CoreFile OCF1)      :       0 B per extra clone |
+==============================================================================+
```

Compare that mental picture to a classic OOP scene where those 4,000 courtyard triangles might be split across 80 `AStaticMeshActor` objects (each with a heap `UObject`, `USceneComponent`, `UStaticMeshComponent`, transform matrix, bounds, tag array, and GC entry) and the Hero derives from a 6-level inheritance hierarchy carrying networking, AI perception, and nav-agent boilerplate whether you use them or not.

In OrraMetal:
- **Static things** collapse into one cache-aligned, NEON-cullable `StaticTileBlob`.
- **Shared definitions** stay immutable inside `Resource<Data>` / `CoreFile` blobs.
- **Dynamic things** pay *only* for the exact capabilities currently attached to their 8-byte `Entity`.

---

## 8. First-Day Translation Guide (Coming from UE5 / Unity) & The `Engine/` vs. `Game/` Wall

If you already know Unreal Engine 5 or Unity, this translation table maps familiar mental models onto OrraMetal's exact types so you never fight the architecture:

| Familiar Concept (UE5 / Unity) | OrraMetal Equivalent | Key Mental Shift |
|---|---|---|
| `UObject` / `AActor*` / `GameObject*` | `engine::ecs::Entity` (8 B `{ index, generation }`) | Never store raw `Actor*` pointers; store 8 B generational handles (or persistent `Bindings` IDs) that detect staleness cleanly. |
| `UDataAsset` / `ScriptableObject` | `engine::core::Resource<Data>` + `CoreFile` (`OCF1`) | Strictly `const`, UUID-addressed, mounts in-place with zero per-object `malloc`. |
| `UActorComponent` / `MonoBehaviour` | Plain C++20 struct in `Registry::Pool<T>` | No virtual `Tick()`, no base class. Attach data; declare `TraitsList<...>` and `Messages<...>` only when needed. |
| `AStaticMeshActor` (immovable scenery) | `engine::core::StaticTileBlob` (`"1OST"`) | Do **not** spawn Entities for static world architecture; cook into spatial tiles streamed by `SpatialRingStreamer`. |
| `UInterface` / `GetComponent<IDamageable>()` | `ComponentTraits<T>` + `registry.hasTrait<Tag>(e)` + `Entity::dispatch(msg)` | O(1) bitmask capability checks and open priority-ordered message delivery with zero virtual inheritance. |
| Blueprints / Visual Scripting VM | `Engine/Graph/` (`compile.py` -> C++20 / NEON / Metal + `HotReload`) | Visual node authoring in `studio.py` compiles AOT to zero-overhead native code and hot-reloads via `.dylib` in dev. |
| Behavior Tree / StateTree | `Engine/AI/HTN/` (`htn_compile.py`, `WorldState`, `ByrdTrace`) | Stack-only AOT `goto`-backtracking planner: `0` heap allocs/plan, ~`63 ns` per replan. |
| `FTickFunction` / `Update()` / `FixedUpdate()` | `engine::tick::SystemScheduler` (`120..0 Hz`, `EventDriven`, `VariableFrame`) | Every subsystem runs at its own rational rate and sleeps at `0 Hz` when idle; render reads `alpha()`. |
| `FMulticastDelegate` / C# `event` | `fx::Effect` + wait-free causal `EventBus` | Typed, trivially copyable envelopes sorted deterministically at wave barriers; replayable and rollback-safe. |
| `DefaultEngine.ini` / Project Settings | Mirrored `Engine/Config/<Mod>/*_config.json` + 4-layer partial JSON patches | Never edit engine defaults or copy full configs; patch only the 2–3 keys you change via `ORRA_CONFIG_OVERRIDES` or `setEngineOverrideJson()`. |
| `UPackage` / Addressables | `CoreFile` (`OCF1`) + `CoreStreamer` + `.orrapak` + `TextureStreamPool` | Bottom-up UUID dependency mounting (`OffsetPtr<T>`), hardware PMULL+EOR3 CRC, and `MTLIOCommandQueue` direct NVMe -> GPU. |

### The Non-Negotiable `Engine/` vs. `Game/` Architectural Wall

OrraMetal enforces a **one-way dependency wall** between reusable engine technology (`OrraMetal/Engine/`) and project-specific game logic (`OrraMetal/Game/`):

```text
+-----------------------------------------------------------------------------+
|  GAME LAYER:  OrraMetal/Game/                                               |
|  - Game-specific graphs  (Game/Graphs/*.json -> Game/Graphs/Generated/*.hpp)|
|  - Game-specific AI      (Game/AI/Domains/OrraEncounter.htn.json)           |
|  - Game-specific configs (Game/Config/**/*_config.json)                     |
|  - Game bridges & rules  (Game/AI/EncounterBridge.hpp, Nell movement, etc.) |
+-----------------------------------------------------------------------------+
                       |                                 ^
                       |  ALLOWED: #include "Engine/..." |  FORBIDDEN!
                       v                                 |  Zero Game/ includes
+--------------------------------------------------------+--------------------+
|  ENGINE LAYER: OrraMetal/Engine/                                            |
|  - 100% project-agnostic: Core, Graph, Render, Materials, Physics, Combat,  |
|    AI, Navigation, Animation, Rigging, Audio, World, Streaming, Cooker, UI  |
|  - Mirrored defaults in Engine/Config/**/*_config.json (48 Engine files)    |
|  - Verified continuously by:                                                |
|      Tools/orra mirror |
|      -> engine_to_game=0, parent_includes=0                                 |
+-----------------------------------------------------------------------------+
```

Whenever you build a reusable mechanic (like a spring solver, an armor break model, or a skinning limit override), it belongs in **`Engine/`** with a mirrored `Engine/Config/` default. Whenever you author game-specific archetypes, encounter HTN domains, or tuning patches for a specific title, they belong in **`Game/`** or your project's override folder.

---

## 9. Map of the Engine: Which System Owns Your Problem?

Before writing new code, trace your requirement from source to visible output using this decision tree. A core rule of OrraMetal is **deciding which system owns a change** instead of duplicating logic in local helpers.

```mermaid
flowchart TD
    Q0["What problem are you solving?"] --> Q1{"Static immutable data\nor live per-frame state?"}
    Q1 -- "Immutable authored data" --> Q2{"Huge static world scenery\nor shared asset blueprint?"}
    Q2 -- "World scenery parcel" --> R_Tile["Use StaticTileBlob + SpatialRingStreamer\n(Engine/Core/StaticTileBlob.hpp)"]
    Q2 -- "Shared blueprint / table" --> R_Res["Use Resource + CoreFile OCF1 + CoreStreamer\n(Engine/Core/Resource.hpp, CoreFile.hpp)"]

    Q1 -- "Live mutable runtime state" --> Q3{"Need to represent an actor,\nprop, or interactive object?"}
    Q3 -- "Yes: compose capabilities" --> R_ECS["Use Entity + Registry + TraitsList + Messages\n(Engine/Core/Entity.hpp)"]

    Q3 -- "No: tuning, math, AI, or comms" --> Q4{"What kind of behavior?"}
    Q4 -- "Designer-tuned curves,\nsprings, blends, shaders" --> R_Graph["Use AOT NodeGraph + HotReload\n(Engine/Graph/compile.py, Spring.hpp, HotReload.hpp)"]
    Q4 -- "Multi-step tactical AI\nplans & squad roles" --> R_HTN["Use Stack-Only HTN Planner\n(Engine/AI/HTN/htn_compile.py, WorldState.hpp)"]
    Q4 -- "Cross-domain notifications\nor multi-rate scheduling" --> R_Bus["Use fx::Effect + EventBus + SystemScheduler\n(Engine/Core/Effect.hpp, EventBus.hpp, SystemScheduler.hpp)"]
    Q4 -- "Tunable numbers, budgets,\nor lifting capacity limits" --> R_Cfg["Use Mirrored *_config.json + Partial Overrides\n(Engine/Core/Config.hpp, Engine/Config/**)"]
    Q4 -- "Visuals, lighting, physics,\naudio, combat, streaming" --> R_Sub["Use Dedicated Engine/Domain/ Subsystem\n(Never reimplement inside Game/)"]
```

### Quick Subsystem Reference Table (`OrraMetal/Engine/`)

| Directory | Namespace | What It Owns | Default-On or Opt-In? |
|---|---|---|---|
| `Engine/Core/` | `engine::{core,ecs,fx,events,tick,jobs}` | Host, ECS, Resources, `CoreFile`, `StaticTileBlob`, `Effect`, `EventBus`, `SystemScheduler`, `AllCoreRuntime`, `Memory`, `Config`, `FlatHashMap`, `FlatMap` | Core foundation |
| `Engine/Graph/` | `engine::graph` | AOT NodeGraph compiler (`compile.py`), Studio (`studio.py`), `Program`, `Blend`, `Spring`/`SpringBank`, `Dual`/`Dual3` AD, `.dylib` `HotReload` | Opt-in per graph |
| `Engine/Materials/` | `engine::materials` | 73 calibrated `MaterialTraits`, `SubstrateMaterial`, `WeatheringField`, CPU<->GPU parity | **Default-On** |
| `Engine/Render/`, `Color/`, `Camera/` | `engine::{render,color,camera}` | `RenderGraph`, `ClusteredPBR`, `PostProcess` (AgX/EDR4x), `CheckerboardTAA`, `GpuVisibility`, `SpectralEngine`, `PhysicalLens`, `CameraDirector` | **Default-On** (dead-pass culled) |
| `Engine/World/` | `engine::world::*` | `NubisClouds`, `TerrainClipmap`, `VoxelIrradiance`, `ProceduralPlacement`, `DestructionSystem` | Visuals default-on; Destruction 0 Hz opt-in |
| `Engine/Physics/` | `engine::physics::*` | `ParallelPhysicsWorld`, `Joints`, `QBVH4`, `GjkEpa`, `ArticulatedRagdoll`, `TerrainIK`, `Thermo`, `FluidGasCompute`, `DeformationField` | Opt-in domains |
| `Engine/Combat/` | `engine::combat` | 8-modality biomechanical `DamageModel`, `PartBreakSystem`, `PostureAndClash`, `ActionTimeline` | Opt-in |
| `Engine/AI/`, `Navigation/` | `engine::{ai,navigation}` | Stack-only HTN planner, 5-sense `SensoryCortex`, `SquadDirector`, `DynamicNavMesh` + ORCA | Opt-in |
| `Engine/Animation/`, `Rigging/` | `engine::{animation,rigging}` | `AnimationRuntime`, motion matching, `FullBodyIK`, `RbfCorrectives`, `GpuSkinningAndMicroDeform` | Opt-in |
| `Engine/Audio/` | `engine::audio` | `SpatialAudioEngine` (8-mode modal DSP, ITD/ILD, QBVH4 occlusion, FDN reverb), `AudioDspGraph`, `ProceduralFoley` | Opt-in |
| `Engine/Streaming/`, `Cooker/`, `Persistence/` | `engine::{streaming,cooker,persistence}` | `.orrapak`, `TextureStreamPool` (`MTLIOCommandQueue`), `ShaderPipelineStreamer`, `AssetCooker`, `AssetValidator`, `SaveReplaySystem` | Opt-in streaming/saves |

---

## 10. Progressive Code Walkthrough: Level 1 -> Level 2 -> Production Pattern

Let's build up from the simplest working OrraMetal program to a production-structured multi-rate host — using 100% real symbols from `Engine/Core/`.

### Level 1: Minimal Composition-First World (No Inheritance, No Config Yet)

Start with just `Registry` (`Engine/Core/Entity.hpp`). Notice that `Entity` is a tiny value type, components are plain C++20 structs, and there is zero base class:

```cpp
#include "Engine/Core/Entity.hpp"
#include <cstdio>

struct TransformCm {
    float x = 0.f, y = 0.f, z = 0.f; // Right-handed Z-up, cm
};

struct VelocityMps {
    float vx = 0.f, vy = 0.f, vz = 0.f; // SI metres/second
};

int main() {
    engine::ecs::Registry world;

    // 1. Spawn a static landmark: only needs TransformCm (0 bytes in VelocityMps pool!)
    const engine::ecs::Entity milestone = world.create();
    world.attach( milestone, TransformCm{ 500.f, 0.f, 0.f } );

    // 2. Spawn a moving lantern-bearer: attach both TransformCm and VelocityMps
    const engine::ecs::Entity runner = world.create();
    world.attach( runner, TransformCm{ 0.f, 0.f, 0.f } );
    world.attach( runner, VelocityMps{ 2.5f, 0.f, 0.f } ); // 2.5 m/s along +X forward

    // 3. Advance 1/120 s (120 Hz): view<A, B> joins from the smallest pool (VelocityMps = 1 row!)
    constexpr float dtSec = 1.f / 120.f;
    world.view<TransformCm, VelocityMps>( [&]( engine::ecs::Entity e, const TransformCm&, const VelocityMps& v ) {
        world.edit<TransformCm>( e, [&]( TransformCm& t ) {
            t.x += v.vx * 100.f * dtSec; // m/s -> cm/s
            t.y += v.vy * 100.f * dtSec;
            t.z += v.vz * 100.f * dtSec;
        } );
    } );

    const auto* pos = world.get<TransformCm>( runner );
    std::printf( "Runner position: (%.2f, %.2f, %.2f) cm\n", pos->x, pos->y, pos->z );
    return 0;
}
```

**Why this already behaves like Decima:**
- `milestone` is never even touched by the movement loop because `view<TransformCm, VelocityMps>` automatically picks the smaller dense pool (`VelocityMps`, size 1) as its driver!
- `world.edit<TransformCm>` mutates in place with zero copy and bumps revision tokens automatically.

---

### Level 2: Adding `DecimaEngineHost`, Independent Multi-Rate Clocks & Typed Events

Now wrap the world inside `engine::core::DecimaEngineHost` (`Engine/Core/Engine.hpp`), register a typed `EventBus` channel, and wire a 120 Hz physics domain that wakes a 0 Hz `EventDriven` domain only when a collision actually occurs:

```cpp
#include "Engine/Core/Engine.hpp"
#include <cstdio>

using namespace engine;

struct TransformCm { float x = 0.f, y = 0.f, z = 0.f; };
struct VelocityMps { float vx = 0.f; };

// Trivially copyable cross-domain event capsule
struct BumperHitEvent {
    static constexpr size_t kRingCapacity = 64;
    float impactSpeedMps = 0.f;
};

int main() {
    core::DecimaEngineHost host; // Owns CoreStreamer, Registry, EventBus, SystemScheduler, RelocatableHeap

    // Pre-register event channel + wake FractureDeformation (0 Hz) whenever BumperHitEvent commits
    host.scheduler().wireEvent<BumperHitEvent>(
        tick::Domain::RigidPhysics, tick::Domain::FractureDeformation, "BumperHit", /*wakeConsumer=*/true );
    auto hitCursor = host.events().subscribe<BumperHitEvent>();

    const ecs::Entity cart = host.entities().create();
    host.entities().attach( cart, TransformCm{ 0.f, 0.f, 0.f } );
    host.entities().attach( cart, VelocityMps{ 12.f } ); // 12 m/s toward wall at x = 100 cm

    // Domain 1: 120 Hz RigidPhysics
    tick::DomainConfig physCfg = tick::SystemScheduler::preset( tick::Domain::RigidPhysics );
    physCfg.mode = tick::TickMode::FixedRate; // 120 Hz single-step for clarity
    host.registerDomain( tick::Domain::RigidPhysics, physCfg,
        fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>( [&]( const tick::TickEnv& env ) {
            const float dt = float( env.get<tick::TickClockView>().dtSeconds );
            bool hitWall = false;
            float speed = 0.f;

            host.entities().view<TransformCm, VelocityMps>( [&]( ecs::Entity e, const TransformCm&, const VelocityMps& v ) {
                host.entities().edit<TransformCm>( e, [&]( TransformCm& t ) {
                    t.x += v.vx * 100.f * dt;
                    if ( t.x >= 100.f && v.vx > 0.f ) {
                        t.x = 100.f;
                        hitWall = true;
                        speed = v.vx;
                    }
                } );
                if ( hitWall )
                    host.entities().edit<VelocityMps>( e, []( VelocityMps& mv ) { mv.vx = 0.f; } );
            } );

            if ( hitWall ) {
                auto emitRes = tick::inTick( events::emit( BumperHitEvent{ speed }, cart ) ).run( env );
                if ( !emitRes )
                    return fx::Result<tick::TickOutcome, tick::TickError>::failure( emitRes.error() );
            }
            return fx::Result<tick::TickOutcome, tick::TickError>::success( tick::TickOutcome::keepRunning() );
        } ) );

    // Domain 2: 0 Hz EventDriven FractureDeformation (0% CPU until BumperHitEvent fires!)
    uint32_t impactsHandled = 0;
    host.registerDomain( tick::Domain::FractureDeformation,
        tick::SystemScheduler::preset( tick::Domain::FractureDeformation ),
        fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>( [&]( const tick::TickEnv& env ) {
            auto r = tick::inTick( events::forEachEvent( hitCursor,
                [&]( const events::EventEnvelope<BumperHitEvent>& ev ) {
                    ++impactsHandled;
                    std::printf( "[Fracture @ %.3f ms] Cart hit wall at %.1f m/s!\n",
                                 double( ev.simTimeNs ) * 1e-6, ev.payload.impactSpeedMps );
                    return fx::unit<events::EventError, events::EventRuntime>();
                } ) ).run( env );
            if ( !r )
                return fx::Result<tick::TickOutcome, tick::TickError>::failure( r.error() );
            return fx::Result<tick::TickOutcome, tick::TickError>::success( tick::TickOutcome::keepRunning() );
        } ) );

    // Simulate ten 60 FPS frames (166.7 ms)
    for ( int frame = 0; frame < 10; ++frame )
        (void)host.advanceFrame( 1.0 / 60.0 );

    const auto physStats = host.scheduler().stats( tick::Domain::RigidPhysics );
    const auto fracStats = host.scheduler().stats( tick::Domain::FractureDeformation );
    std::printf( "Physics ticks=%llu, Fracture ticks=%llu (eventWakeups=%llu), impacts=%u\n",
                 physStats.ticksExecuted, fracStats.ticksExecuted, fracStats.eventWakeups, impactsHandled );
    return 0;
}
```

**Look at what happens:** Over 10 display frames (166.7 ms), `RigidPhysics` ticks **20 times** at exact 120 Hz intervals, while `FractureDeformation` ticks **exactly once** — on the precise nanosecond the cart hits `x = 100 cm` — burning zero CPU on all other 19 physics steps!

---

### Level 3: Production Pattern — Config-Driven Host + Partial Override + Interpolation `alpha()`

In production code, never hardcode heap sizes, tick rates, or capacities. Load mirrored JSON defaults through `ConfigRegistry`, apply minimal partial overrides when needed, and drive rendering through `stepFrame()` + `alpha()`:

```cpp
#include "Engine/Core/Engine.hpp"
#include <cstdio>

using namespace engine;

int main() {
    // 1. Load Engine/Config/Core/engine_config.json + apply a 2-key partial JSON patch
    //    (all untouched keys inherit cleanly from OrraMetal/Engine/Config/Core/engine_config.json)
    core::ConfigRegistry configs;
    configs.setEngineOverrideJson( "Core/Engine", R"({
        "streaming_heap_bytes": 33554432,
        "physics_rigid_hz": 120
    })" );
    const auto& engineCfg = *core::requireConfigOrThrow( core::EngineConfig::loadDefaultConfig( configs ) );

    // 2. Construct modular DecimaEngineHost from validated 128 B cache-line-aligned POD
    core::DecimaEngineHost host( engineCfg );

    // 3. Register a VariableFrame presentation domain reading exact physics interpolation alpha()
    host.registerDomain( tick::Domain::PresentationRender,
        tick::SystemScheduler::preset( tick::Domain::PresentationRender ),
        fx::defer<tick::TickOutcome, tick::TickError, tick::TickEnv>( [&]( const tick::TickEnv& env ) {
            const auto& clk = env.get<tick::TickClockView>();
            const double physAlpha = clk.scheduler->alpha( tick::Domain::RigidPhysics );
            std::printf( "Render frame @ %.3f ms (dt=%.2f ms, rigid alpha=%.3f)\n",
                         double( clk.simTimeNs ) * 1e-6, clk.dtSeconds * 1e3, physAlpha );
            return fx::Result<tick::TickOutcome, tick::TickError>::success( tick::TickOutcome::keepRunning() );
        } ) );

    // 4. Register 120 Hz RigidPhysics using engineCfg.physicsRigidHz
    tick::DomainConfig physCfg = tick::SystemScheduler::preset( tick::Domain::RigidPhysics );
    physCfg.rate = tick::TickRate::hz( engineCfg.physicsRigidHz );
    host.registerDomain( tick::Domain::RigidPhysics, physCfg, tick::keepRunningEffect() );

    // 5. Step one 60 FPS frame + run VariableFrame presentation + budgeted heap defrag
    //    (Note: prefer passing host.defragCopyBudgetBytes() explicitly or calling
    //    host.advanceFrame(dt, host.defragCopyBudgetBytes()) so custom defrag budgets apply!)
    const tick::SimTimeNs frameDtNs = tick::TickRate::hz( 60 ).timeForTick( 1 );
    const tick::AdvanceSummary summary = host.scheduler().stepFrame( frameDtNs );
    host.heap().defragmentStep( host.defragCopyBudgetBytes() );

    std::printf( "Frame %llu complete: totalTicks=%u, parallelWaves=%u, simTime=%.3f ms\n",
                 host.currentFrame(), summary.totalTicks, summary.parallelWaves,
                 double( summary.simTimeNs ) * 1e-6 );
    return 0;
}
```

**Compile any standalone example against OrraMetal** (matching `OrraMetal/Makefile`):

```sh
xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror \
  -IOrraMetal/Engine/Compat \
  -IAliceSlop/Source/AliceSlop \
  -IOrraMetal \
  -IOrraMetal/Engine/Core \
  my_example.cpp -o /tmp/my_example && /tmp/my_example
```

---

## 11. Day-One Diagnostics: Reading Live Health Counters & Fast-Path Invariants

Because OrraMetal is engineered around deterministic, zero-allocation hot paths, every core subsystem exposes lightweight, zero-overhead inspection counters directly on its host object. When something feels slower or heavier than expected, check these five built-in diagnostics **before** opening a profiler:

| Subsystem | Live Inspection API | Healthy Fast-Path Reading | Red Flag & Immediate Fix |
|---|---|---|---|
| **Tick Scheduler** | `host.scheduler().stats(domain)` | `clampedSteps == 0`, `effectErrors == 0`, `eventWakeups` proportional to real events, `ewmaCpuUs` well within budget | Rising `clampedSteps` -> a domain is overrunning its budget; `0 Hz` domain ticking every frame -> noisy producer emitting redundant wake events |
| **EventBus** | `host.events().sequence()`, `host.events().memoryFootprintBytes()`, `host.events().digest()` | Monotonic `sequence()`, compact `memoryFootprintBytes()`, deterministic `digest()` across runs, zero `EventError::RingOverflow` errors | `EventError::RingOverflow` or `EventError::CursorLagged` -> bump `default_ring_capacity` or per-event `kRingCapacity` via JSON override; check unconsumed cursors |
| **RelocatableHeap** | `host.heap().stats()` | Low `fragmentationRatio`, steady `liveBytes` vs `totalBytes`, small `freeHoleCount` | `fragmentationRatio` climbing -> call `defragmentStep(host.defragCopyBudgetBytes())` each frame and unpin handles immediately after mount |
| **CoreStreamer** | `host.streamer().memoryStats()` | `mountedFileCount` bounded by active ring, `activeMappedRegions` used for zero-copy packs, `56 B` metadata per file | Growing `mountedFileCount` / `heapUsedBytes` -> leaked streaming refcount on zone exit; `MountError::ChecksumMismatch` -> corrupted `OCF1` blob |
| **Entity Registry** | `host.entities().size()` & `host.entities().composition(e)` | Compact `size()` (zero static scenery!), stable `composition(e)` token when archetype is unchanged | Static props showing up in `size()` -> cook them into `StaticTileBlob`; high component churn -> split shared immutable fields into `Resource<Data>` |

### Reading Live Host Counters in 20 Lines

```cpp
#include "Engine/Core/Engine.hpp"
#include <cstdio>

void printHostHealth( const engine::core::DecimaEngineHost& host ) {
    const auto heapStats = host.heap().stats();
    const auto streamMem = host.streamer().memoryStats();
    const auto physStats = host.scheduler().stats( engine::tick::Domain::RigidPhysics );
    const auto fracStats = host.scheduler().stats( engine::tick::Domain::FractureDeformation );

    std::printf(
        "Frame %llu | Live Entities: %zu | Heap Live: %zu / %zu B (frag=%.1f%%, holes=%zu)\n"
        "  CoreStreamer: mounted=%u files (meta=%zu B, mapped=%zu B)\n"
        "  EventBus: seq=%llu footprint=%zu B digest=0x%016llx\n"
        "  RigidPhysics: ticks=%llu clamped=%llu ewma=%.2f us | Fracture(0Hz): ticks=%llu wakeups=%llu\n",
        host.currentFrame(),
        host.entities().size(),
        heapStats.liveBytes,
        heapStats.totalBytes,
        heapStats.fragmentationRatio * 100.0,
        heapStats.freeHoleCount,
        streamMem.mountedFileCount,
        streamMem.mountedMetaBytes,
        streamMem.mappedBytes,
        host.events().sequence(),
        host.events().memoryFootprintBytes(),
        host.events().digest(),
        physStats.ticksExecuted,
        physStats.clampedSteps,
        physStats.ewmaCpuUs,
        fracStats.ticksExecuted,
        fracStats.eventWakeups );
}
```

### The Five-Question Pre-Flight Checklist (Use Before Designing Any New Feature)

Before writing a single struct or component in OrraMetal, answer these five questions out loud:

1. **What part of this data is shared & immutable across instances?** -> Put it in `Resource<Data>` (cooked into `OCF1` `CoreFile` or `StaticTileBlob`), never duplicated per entity.
2. **Is this object immovable world scenery?** -> If yes, cook it into `StaticTileBlob`; do **not** create an `Entity`.
3. **Which minimal opt-in components and traits describe this actor's live state?** -> Attach only the pools it genuinely needs so unused systems cost `0 bytes`.
4. **What is this behavior's natural update frequency — or should it sleep at `0 Hz` until an event arrives?** -> Never default everything to 120 Hz; pick the slowest honest rate or `TickMode::EventDriven`.
5. **Which numbers might a designer, artist, or future title need to change?** -> Never hardcode a constant or cap; mirror it in `*_config.json` with `ConfigReader::finishStrict()` and `0 = unbounded` wherever resource budgets allow.

---

## 12. What NOT to Do: Six Classic Anti-Patterns

| Anti-Pattern | Why It Breaks OrraMetal | Do This Instead |
|---|---|---|
| **1. Building a deep `Actor -> Character -> Boss` class hierarchy** | Forces virtual dispatch, bloats simple props with unused fields, breaks cache locality, and prevents clean trait queries. | Compose plain data components on an 8 B `Entity`, tag capabilities with `TraitsList<...>`, and route interactions with `Entity::dispatch()`. |
| **2. Spawning static scenery (walls, stones, trees) as dynamic `Entity` objects** | Wastes megabytes of registry/pool memory and adds useless per-frame iteration overhead. | Cook immovable scenery into `StaticTileBlob` (`StaticTileCooker`) and stream parcels with `SpatialRingStreamer`. |
| **3. Mutating shared `Resource<Data>` fields at runtime** | Corrupts every other instance sharing that asset and breaks deterministic streaming and reload. | Keep `Resource<Data>` strictly `const`; store per-actor changes in `Instance::state` or `Instance::mutation`. |
| **4. Jamming every system into one 60/120 Hz `updateAll(dt)` loop** | Wastes CPU ticking slow systems (weather, drying, AI) too often and creates hidden execution-order dependencies. | Register each subsystem with its natural `TickRate` (or `0 Hz` `EventDriven`) in `SystemScheduler` and communicate via `EventBus`. |
| **5. Hardcoding tunable limits or copying full `*_config.json` files** | Creates hidden magic numbers, causes fork drift when engine schemas evolve, and violates `Tools/check-config-mirror.py`. | Read all tunables via `ConfigRegistry` + `ConfigReader::finishStrict()`, and customize via 3-line partial JSON overrides. |
| **6. Including `Game/` headers or using `"../"` relative paths inside `Engine/`** | Breaks engine reusability across projects and fails the CI boundary linter (`engine_to_game=0`, `parent_includes=0`). | Use `-IOrraMetal`-rooted paths (`"Engine/Core/..."`) and keep `Engine/` 100% asset- and game-agnostic. |

---

## 13. Where to Go Next

You now have the full big-picture mental model of OrraMetal. Continue straight through the Foundations track in order, or jump into the deep reference manuals for a specific subsystem:

### Next in Foundations (Recommended Onboarding Path)
- **Next Chapter:** [Chapter 2: Resources & Instances](02_ResourcesAndInstances.md) — learn `Resource<Data>`, `Instance`, `Variation`, `OCF1` binary `CoreFile`s, `OffsetPtr<T>`, `RelocatableHeap`, and zero-malloc bottom-up streaming.
- [Chapter 3: Entities, Components & Traits](03_EntitiesComponentsAndTraits.md) — compose Crate, 100 B Tripwire, Multi-Part Machine, and Hero entities with 0 bytes paid for unused systems.
- [Chapter 4: Typed Effects, Messages & Independent Ticks](04_TypedEffectsMessagesAndIndependentTicks.md) — master `fx::Effect`, `EventBus`, `SystemScheduler`, and trace an impact across 6 independent domains.
- [Chapter 5: NodeGraph First Principles](05_NodeGraphFirstPrinciples.md) — visual scripting without VM overhead: JSON -> SSA IR -> NEON/Metal + live `.dylib` hot-reload.
- [Chapter 6: Config, Data-Driven Defaults & Your First Project](06_ConfigDataDrivenDefaultsAndFirstProject.md) — 4-layer partial overrides, zero hard caps, and a complete interactive scene uniting everything.

### Deep Reference Manuals (Mirrored Tracks)
- **Core ECS, Resources & Scheduling:** [Entity, Resource & Host Reference](../Core/EntityAndComponentModel.md) · [CoreFile, StaticTiles & Scene](../Core/CoreFileStaticTilesAndScene.md) · [Effects, EventBus & Scheduling Reference](../Core/EffectsEventBusAndScheduling.md) · [Jobs, AllCore & Memory](../Core/JobsAllCoreAndMemory.md)
- **Configuration & Overrides:** [Config & Partial Overrides Manual](../Core/ConfigAndOverrideManual.md)
- **Streaming & Memory:** [View-Dependent Streaming Manual](../Streaming/ViewDependentStreaming.md) · [Texture & Asset Streaming Reference](../Streaming/TextureAndAssetStreaming.md) · [Shader Pipeline & PSO Streaming Reference](../Streaming/ShaderPipelineAndPsoStreaming.md)
- **Rendering & Materials:** [RenderGraph, Visibility & TAA Reference](../Render/RenderGraphVisibilityAndTaa.md) · [Default Hybrid Reflections & Visuals](../Render/DefaultHybridReflectionsAndVisuals.md) · [Material Registry & Thermodynamics Reference](../Materials/MaterialRegistryAndThermodynamics.md) · [Substrate Materials & Graph Compiler Reference](../Materials/SubstrateMaterialsAndGraphCompiler.md) · [Weathering & Frontier Materials](../Materials/WeatheringAndFrontierMaterials2030.md)
- **Physics, AI, Audio & Cookbooks:** [Rigid Physics Reference](../Physics/Rigid/RigidSolverJointsAndArticulations.md) · [Collision & GPU LBVH Reference](../Physics/Collision/CollisionBroadphaseSatAndGpuLbvh.md) · [Fluids & Sparse VDB Reference](../Physics/Fluids/FluidsThermoAndSparseVdb.md) · [HTN Planner & Core Tactics Reference](../AI/HtnPlannerAndCoreTactics.md) · [Spatial Audio & Acoustics Reference](../Audio/SpatialAudioAndAcousticPropagation.md) · [Hero Character Art-to-Runtime Cookbook](../Cookbooks/HeroCharacterArtToRuntime.md) · [Profiler, DebugDraw & Console](../Telemetry/ProfilerDebugDrawAndConsole.md) · [Cooker, Bridges & Validation](../Cooker/CookerBridgesAndValidation.md)
