# Chapter 3: Entities, Components & Traits — Composition-First Worlds With Zero Unused Overhead

> **Reading Time:** ~15–20 minutes  
> **Audience:** Gameplay programmers, combat/AI engineers, engine developers, and technical artists  
> **What You Will Learn:** Why an `Entity` is strictly an 8-byte generational handle (not a class hierarchy), how `Registry`, `Bitmask`, `PagedSparse`, and dense `Pool<T>` deliver `0.20 ns/entity` iteration and O(owned) destruction, how **Component Traits** decouple systems cleanly in O(1), how open `Entity::dispatch()` and closed `Entity::send()` compose pure effect-returning handlers, and how to assemble a Wooden Crate, a **~100-byte Acoustic Tripwire**, a Multi-Part Armored Machine, and a Playable Hero paying **0 bytes** for every system they do not use.  
> **Primary Headers Referenced:** `Engine/Core/Entity.hpp`, `Engine/Core/Effect.hpp`, `Engine/Core/Resource.hpp`, `Engine/Config/Core/entity_config.json`

---

## Table of Contents

1. [Why This Exists: The Inheritance Hierarchy Tax](#1-why-this-exists-the-inheritance-hierarchy-tax)
2. [The Plain-English Mental Model: Passport Numbers, Filing Cabinets & The Mailroom](#2-the-plain-english-mental-model-passport-numbers-filing-cabinets--the-mailroom)
3. [Traditional OOP Class Trees vs. OrraMetal Composition-First Entities](#3-traditional-oop-class-trees-vs-orrametal-composition-first-entities)
4. [Under the Hood: Exact Memory Layout (`Entity`, `Slot`, `PagedSparse`, Dense `Pool<T>`)](#4-under-the-hood-exact-memory-layout-entity-slot-pagedsparse-dense-poolt)
5. [Generational Entity Lifecycle State Machine](#5-generational-entity-lifecycle-state-machine)
6. [Component Traits: O(1) Capability Queries Without Coupling](#6-component-traits-o1-capability-queries-without-coupling)
7. [Entity Message Passing: Open `Entity::dispatch()` vs. Closed `Entity::send()`](#7-entity-message-passing-open-entitydispatch-vs-closed-entitysend)
8. [Four Real Archetypes & Exact Byte Budgets (Zero Bytes for Unused Systems)](#8-four-real-archetypes--exact-byte-budgets-zero-bytes-for-unused-systems)
9. [Decision Tree: Entity vs. StaticTileBlob vs. Component vs. Trait vs. EventBus](#9-decision-tree-entity-vs-statictileblob-vs-component-vs-trait-vs-eventbus)
10. [Fast Joins, Persistent `Bindings`, Lifecycle Hooks & `TrackChanges`](#10-fast-joins-persistent-bindings-lifecycle-hooks--trackchanges)
11. [Progressive Code Walkthrough: Level 1 -> Level 2 -> Production Pattern](#11-progressive-code-walkthrough-level-1---level-2---production-pattern)
12. [What NOT to Do: Six Entity & Component Anti-Patterns](#12-what-not-to-do-six-entity--component-anti-patterns)
13. [Where to Go Next](#13-where-to-go-next)

---

## 1. Why This Exists: The Inheritance Hierarchy Tax

Watch what happens over the life of any large game built on C++ or engine class inheritance:

- Month 1: You create `Actor -> Prop -> WoodenCrate` and `Actor -> Character -> Guard`. Clean!
- Month 4: Designers ask for an **explosive wooden crate** that also alerts nearby AI acoustically and reacts to wet weather. Does it inherit from `WoodenCrate`, `AcousticEmitter`, or `FlammableObject`?
- Month 8: Designers want a **breakaway armor plate** that starts attached to a Boss machine, detaches on heavy impact, tumbles as a rigid debris piece, and can then be picked up or hit again.
- Month 12: Your base `Actor` class has bloated to **1,500+ bytes** carrying transform hierarchies, tick lists, network role flags, perception hooks, audio handles, and tag vectors — so a tiny silent **acoustic tripwire** sitting in a dark alleyway burns kilobytes of RAM and drags every subsystem into its constructor!

OrraMetal solves this completely by following **Decima's composition-first architecture** (`Engine/Core/Entity.hpp`):

> **An `Entity` is NOT an object. It has no name string, no transform, no base class, no virtual table, and no update list. It is strictly an 8-byte generational address (`{ uint32_t index, uint32_t generation }`) that ties together whichever plain data components you choose to attach to it.**

If an acoustic tripwire does not need physics rigid bodies, AI planning, skeletal animation, or combat posture, it simply **never attaches those components** — and pays **literally 0 bytes and 0 CPU cycles** for all of them.

---

## 2. The Plain-English Mental Model: Passport Numbers, Filing Cabinets & The Mailroom

Picture a busy port authority managing cargo crates, alarm tripwires, armored machines, and sailors:

1. **The Passport Number (`engine::ecs::Entity` — 8 Bytes)**
   - Every active object in the port receives a tiny stamped card with two integers: a **slot number (`index`)** and a **reissue counter (`generation`)**.
   - If Crate #42 is smashed to splinters, slot #42 goes back into the recycling tray and its reissue counter bumps from `generation = 1` to `generation = 2`. Anyone still holding an old ticket `{42, 1}` is politely rejected at the gate (`Delivery::Stale`) — never accidentally mutating the new Lantern later issued `{42, 2}`!

2. **The Specialist Filing Cabinets (`Pool<T>` with 4 KiB `PagedSparse` Indexes)**
   - Instead of cramming every form into one giant folder per actor, each capability owns its own tightly packed cabinet: a **Transform Cabinet**, an **Armor Cabinet**, an **Acoustic Tripwire Cabinet**, a **Combat Posture Cabinet**.
   - Inside each cabinet, active folders sit **shoulder-to-shoulder with zero gaps** (`std::vector<Row> dense`). When the Physics workshop scans all moving objects, the CPU streams straight down contiguous cache lines at **`0.20 ns/entity`**.
   - What if only ONE boss at slot `#50,000` owns a rare `BossPhaseState` folder? Instead of allocating a 200 KiB flat lookup table for 50,000 empty slots, `PagedSparse` allocates **just one 4 KiB index page** covering slots `49,152..50,175`.

3. **The Capability Stamps (`ComponentTraits` & `TraitsList<Tags...>`)**
   - Every filing cabinet stamps its folders with capability badges (for example: `DamageableTrait`, `ThermalTrait`, `AcousticEmitterTrait`).
   - When a fire system wants to ask *"Can entity `e` react to heat?"*, it does **not** check `has<WoodenCrate>() || has<OilBarrel>() || has<ClothBanner>() || has<MachineArmor>()`. It checks **one bit** (`world.hasTrait<ThermalTrait>(e)`) in **O(1)**!

4. **The Internal Mailroom (`Entity::dispatch()` & `Entity::send()`)**
   - When an arrow strikes entity `e`, the Combat system does not hardcode `if (boss) ... else if (crate) ...`.
   - It drops a typed **`ImpactMessage`** into the entity's mailroom (`e.dispatch(msg)`). The mailroom checks a single 256-bit mask (`owned.intersects(table->mask)`), skips every absent cabinet instantly, and routes the message in **priority order** strictly to the attached components that declared `using Handles = Messages<ImpactMessage>;` (e.g., `ArmorPlate` at priority `10` deflects first, then `CoreHealth` at priority `0` absorbs whatever got through!).

---

## 3. Traditional OOP Class Trees vs. OrraMetal Composition-First Entities

```mermaid
flowchart TD
    subgraph OOP["Traditional OOP Class Tree (Rigid & Bloated)"]
        direction TB
        Base["ActorBase (1.5 KiB+: Transform, Name, Tick, Net, Tags, VTable)"]
        Prop["PropBase (+Mesh, +Collision)"]
        Char["CharacterBase (+Capsule, +Anim, +AI, +Inventory)"]
        TripOOP["TripwireActor (Inherits unused Mesh, Net, Tick, Tags!)"]
        CrateOOP["ExplosiveCrate (Diamond problem: Prop + Flammable + Acoustic!)"]
        BossOOP["ArmoredBoss (God-class with 20 virtual overrides)"]

        Base --> Prop
        Base --> Char
        Prop --> TripOOP
        Prop --> CrateOOP
        Char --> BossOOP
    end

    subgraph Orra["OrraMetal Composition-First Registry (0 B Unused)"]
        direction TB
        E["Entity (8 B: index + generation)"]
        Slot["Registry::Slot (56 B + 32 B inline Bitmask)"]
        P_Pos["Pool of TransformCm (dense)"]
        P_Trip["Pool of AcousticTripwire (dense, 12 B)"]
        P_Armor["Pool of ArmorPlates (dense, Traits: Damageable)"]
        P_Core["Pool of CoreHealth (dense, Traits: Damageable)"]
        P_AI["Pool of HtnAgent (dense -- 0 B for Crate/Tripwire/Hero!)"]
        Mail["Entity::dispatch() (Priority-Ordered Open Routing)"]

        E --> Slot
        Slot -. "bitmask test O(1)" .-> P_Pos
        Slot -. "bitmask test O(1)" .-> P_Trip
        Slot -. "bitmask test O(1)" .-> P_Armor
        Slot -. "bitmask test O(1)" .-> P_Core
        Slot -. "only AI enemies!" .-> P_AI
        P_Armor --> Mail
        P_Core --> Mail
    end
```

---

## 4. Under the Hood: Exact Memory Layout (`Entity`, `Slot`, `PagedSparse`, Dense `Pool<T>`)

Every byte inside `Engine/Core/Entity.hpp` is engineered for Apple Silicon's 128-byte cache lines and low memory footprint:

```text
+------------------------------------------------------------------------------+
|  1. ENTITY HANDLE (8 bytes, static_assert(sizeof(Entity) == 8))              |
|     [ uint32_t index (4 B) | uint32_t generation (4 B, 0 == invalid) ]       |
+------------------------------------------------------------------------------+
                   |
                   | direct array index: addresses[e.index]
                   v
+------------------------------------------------------------------------------+
|  2. REGISTRY::SLOT (56 bytes per slot)                                       |
|     generation  (4 B) : live slot generation (must match e.generation)       |
|     next        (4 B) : intrusive free-list index when destroyed             |
|     instance    (4 B) : optional persistent Bindings uint32_t ID (0 = none)  |
|     composition (4 B) : bumped whenever any component is attached/removed    |
|     owned      (32 B) : storage::Bitmask (4 x uint64_t)                      |
|                         - Bits 0..254 : inline component ownership bits      |
|                         - Bit  255    : overflow sentinel (>255 types!)      |
|     occupied    (1 B) + 7 B padding  ->  total 56 B                          |
+------------------------------------------------------------------------------+
                   |
                   | Demand-allocated side array (0 B until a component has Traits!)
                   v
+------------------------------------------------------------------------------+
|  3. slotTraits[e.index]  (32 B Bitmask, ONLY resized when traitMask.any()!)  |
|     - Bits 0..254 : inline TraitTag bits (e.g. Damageable, Thermal, Liquid)  |
|     - Bit  255    : overflow trait sentinel                                  |
+------------------------------------------------------------------------------+
                   |
                   | Per-component type T: Pool<T>
                   v
+------------------------------------------------------------------------------+
|  4. Pool<T> = PagedSparse + Dense Contiguous Array                           |
|                                                                              |
|  PagedSparse (1,024 entries = 4 KiB page allocated ONLY on first write!):    |
|    pageIdx = e.index >> 10   |   slotInPage = e.index & 1023                 |
|    pages[pageIdx][slotInPage]  --->  denseIdx (or storage::none = 0xFFFFFFFF)|
|                                                                              |
|  std::vector<Row> dense  (packed contiguous, swap-and-pop O(1) erase!):      |
|    Row[0]: { Entity owner (8 B), T value, [[no_unique_address]] written }    |
|    Row[1]: { Entity owner (8 B), T value, [[no_unique_address]] written }    |
|    Row[2]: { Entity owner (8 B), T value, [[no_unique_address]] written }    |
|    (written costs 8 B ONLY if T declares `using TrackChanges = void;`,       |
|     otherwise Untracked = 0 bytes via [[no_unique_address]]!)                |
+------------------------------------------------------------------------------+
```

Look at four brilliant mechanical consequences of this layout:
1. **O(owned components) destruction (`Registry::destroy(e)`):** Instead of scanning every component pool registered anywhere in the engine (which could be 150+ pools in an open world!), `destroy(e)` iterates **only the set bits** in `s.owned` using hardware `std::countr_zero` (`forEachInlineBit`). Destroying a 2-component Tripwire touches **exactly 2 pools**, never the other 148!
2. **Unbounded component types with O(1) common path:** The first **255 component types** live directly inside the 32-byte inline `Bitmask` (4 CPU registers). If a massive project registers a 256th+ component type, bit 255 flips on automatically as an overflow sentinel and falls back cleanly without any arbitrary hard cap!
3. **Zero-cost optional change tracking:** A component that does not declare `using TrackChanges = void;` pays **0 extra bytes** per row thanks to `[[no_unique_address]]` on `storage::Untracked`.
4. **Zero-cost optional trait storage:** If a lightweight simulation uses zero `TraitsList<...>` declarations, `Registry::slotTraits` remains completely empty (`0 bytes` allocated!).

### Why 4 KiB `PagedSparse` Matters in Open Worlds

Consider a rare component like `BossPhaseState` attached to **only 1 entity** whose slot index happens to be `#200,000` in a busy world:
- A naive flat `std::vector<uint32_t>` sparse array would allocate `200,000 * 4 B = 800 KiB` **per rare component type**! Across 100 rare component types, that wastes **80 MiB** of mostly-`0xFFFFFFFF` empty memory!
- OrraMetal's `PagedSparse` splits the index space into on-demand **1,024-entry (4 KiB) pages** (`pageIdx = index >> 10`, `slot = index & 1023`). That single boss allocates **exactly one 4 KiB page** — **`200x` less memory**!

```mermaid
xychart-beta
    title "Rare Component Sparse Index RAM (KiB) for 1 Entity at High Slot Index"
    x-axis ["Flat-10k", "Paged-10k", "Flat-50k", "Paged-50k", "Flat-200k", "Paged-200k"]
    y-axis "Kilobytes (KiB)" 0 --> 850
    bar [40, 4, 200, 4, 800, 4]
```

---

## 5. Generational Entity Lifecycle State Machine

Every `Entity` slot transitions cleanly through a deterministic generational lifecycle:

```mermaid
stateDiagram-v2
    [*] --> Unallocated: "Registry starts lean (entity_config.json)"
    Unallocated --> LiveGen1: "create() allocates slot (gen=1, composition=1)"

    state LiveGen1 {
        [*] --> BareHandle: "0 components attached (56 B slot only)"
        BareHandle --> Composed: "attach() sets owned bit + ORs traitMask + bumps composition"
        Composed --> Composed: "edit() / replace() mutates in-place (+ revision if TrackChanges)"
        Composed --> Composed: "remove() swap-pops dense row + recomputeTraits() + bumps composition"
        Composed --> Bound: "bind(persistentId, e) registers in Bindings table"
        Bound --> Composed: "resolve(persistentId) -> O(1) Entity lookup"
    }

    LiveGen1 --> Destroyed: "destroy(e): O(owned) erase + onDestroyHooks + erase Binding"
    Destroyed --> FreeList: "++generation != 0 -> push slot onto intrusive freeHead"
    Destroyed --> Retired: "++generation == 0 (4.29B cycles) -> permanently retired, NEVER resurrected"

    FreeList --> LiveGenN: "create() pops freeHead (gen = N >= 2)"
    LiveGenN --> Destroyed: "destroy(e)"
```

**Why stale handles never corrupt live state:**
Suppose you hold `Entity oldArrow = { index: 7, generation: 1 }`. The arrow impacts a wall and calls `world.destroy(oldArrow)`, incrementing `addresses[7].generation` to `2`. Ten frames later, a new guard spawns and recycles slot `7` with `Entity guard = { index: 7, generation: 2 }`.
- `world.alive(oldArrow)` checks `addresses[7].occupied && addresses[7].generation == 1` -> **`false`!**
- `world.get<Health>(oldArrow)` checks `dense[i].owner == oldArrow` -> **`nullptr`!**
- `oldArrow.dispatch(DamageMsg{...})` returns **`Delivery::Stale`** — never touching `guard`!

---

## 6. Component Traits: O(1) Capability Queries Without Coupling

In a real game, many different concrete components can grant the **same logical capability**:
- `WoodenHull`, `ArmoredCarapace`, `FleshBody`, and `GlassPane` can all be **damageable** (`DamageableTrait`).
- `Campfire`, `MoltenSlag`, `WetCoat`, and `WoodenCrate` can all participate in **thermodynamics** (`ThermalTrait`).
- `AcousticTripwire`, `FootstepEmitter`, and `BellTower` can all emit **AI-audible sound** (`AcousticSourceTrait`).

Without Component Traits, every system ends up with fragile type lists (`if (has<A>() || has<B>() || has<C>() || ...)`). With **Component Traits** (`Engine/Core/Entity.hpp:46-84`), components declare their capabilities right on the struct:

```cpp
// Empty capability tag structs (0 bytes at runtime!)
struct DamageableTrait {};
struct ThermalTrait {};
struct AcousticSourceTrait {};

struct WoodenHull {
    using Traits = engine::ecs::TraitsList<DamageableTrait, ThermalTrait>;
    float integrity = 40.f;
    float moisture  = 0.1f;
};

struct SteelArmorPlate {
    using Traits = engine::ecs::TraitsList<DamageableTrait>;
    float thicknessMm = 14.f;
};
```

Look at what `Engine/Core/Entity.hpp` gives you both at **compile time** and at **runtime**:
1. **Compile-time C++20 Concept (`engine::ecs::HasTrait<Comp, Tag>`):**
   ```cpp
   static_assert( engine::ecs::HasTrait<WoodenHull, DamageableTrait> );
   static_assert( !engine::ecs::HasTrait<SteelArmorPlate, ThermalTrait> );
   ```
2. **O(1) Runtime Capability Query (`world.hasTrait<Tag>(entity)`):**
   - When `world.attach(e, WoodenHull{})` runs, `Registry` bitwise-ORs `Pool<WoodenHull>::traitMask` into `slotTraits[e.index]`.
   - Any system can now test `world.hasTrait<ThermalTrait>(e)` in **one single bit test**, completely decoupled from whether `e` is a crate, a coat, or a brazier!
3. **Exact Recomputation on `remove<T>(e)` (`recomputeTraits`):**
   - Suppose a boss machine has *both* `SteelArmorPlate` (`DamageableTrait`) and `CoreChassis` (`DamageableTrait`).
   - If the player shoots off `SteelArmorPlate` and calls `world.remove<SteelArmorPlate>(boss)`, `Registry::recomputeTraits()` recomputes `slotTraits[boss.index]` from the remaining owned components — so `world.hasTrait<DamageableTrait>(boss)` **remains `true`** because `CoreChassis` is still attached! If *both* are removed, `hasTrait<DamageableTrait>(boss)` accurately flips to `false`.

---

## 7. Entity Message Passing: Open `Entity::dispatch()` vs. Closed `Entity::send()`

OrraMetal gives entities **two complementary, pure effect-returning message routers** — both built directly on `engine::fx::Effect` (covered deeply in Chapter 4):

| Feature | Open `Entity::dispatch(msg)` | Closed `Entity::send(req)` |
|---|---|---|
| **Who decides receivers?** | **Components opt in** via `using Handles = Messages<...>;` + `world.registerComponent<C>(priority)` (or `registerHandler<C, M>(priority)`). The `Message` struct never lists component types! | **The Request declares** `using Receivers = Components<A, B>;` (+ optional `static constexpr bool requireAll = true;`). |
| **Extensibility** | **Open:** Add a brand-new `EnergyShield` component in `Game/` that handles an `Engine/` `DamageMessage` without modifying `DamageMessage`! | **Closed:** Strict compile-time receiver list; ideal for tightly coupled internal queries where all contributors are known upfront. |
| **Execution order** | Deterministic descending **priority** (higher `int priority` runs first; ties preserve registration order). | Exact left-to-right order of `Components<A, B, C>`. |
| **Fast reject on mismatch** | Single 256-bit mask check: `!addresses[e.index].owned.intersects(table->mask)` -> immediate `Delivery::Unhandled`! | Resolves component pointers once in a tuple (`std::tuple<const C*...>`), skipping missing optional parts. |
| **Return type** | `fx::Effect<Reply, std::variant<Delivery, Error>, Context<Services>>` | `fx::Effect<Reply, std::variant<Delivery, Error>, Context<Services>>` |
| **Error channels** | `std::variant<Delivery, Error>`: index `0` is `Delivery::{Stale, Unhandled}`, index `1` is domain `Message::Error`. | Identical! |

### How Pipeline Folding Works Inside a Message

Notice how `receive(const Message& msg, const Reply& prior) const` works in `Entity.hpp` (lines 1018 & 1102):
1. The router seeds `reply = msg.initial()`.
2. Each attached handler receives `(msg, priorReply)` and returns an `fx::Effect<Reply, Error, Services>`.
3. If a handler succeeds, its returned `Reply` becomes the `prior` passed into the next lower-priority component on the same entity!
4. If any handler returns `Error`, dispatch short-circuits immediately with `Failure(in_place_index<1>, error)`.

Think about how cleanly this models layered combat armor:
- `ImpactMessage::initial()` starts with `{ remainingEnergyJ = msg.kineticEnergyJ, deflected = false }`.
- **`ArmorPlate` (priority `10`)** runs first: absorbs energy up to its plate rating, returning `{ remainingEnergyJ = residual, deflected = (residual == 0) }`.
- **`CoreHealth` (priority `0`)** runs second: receives `prior.remainingEnergyJ` and computes final structural damage — completely oblivious to whether an `ArmorPlate`, a `Shield`, a `WetCoat`, or nothing at all ran ahead of it!

### Worked Contrast: Closed `Entity::send()` With `requireAll` & Error Handling

Use closed `Entity::send(req)` when a query has a **fixed, known set of component contributors** and you want compile-time verification (plus optional `requireAll = true` so partial entities return `Delivery::Unhandled` cleanly):

```cpp
struct EmptyServices {};
struct MassComp   { float massKg = 10.f; auto receive( const auto&, float acc ) const { return fx::succeed<int, EmptyServices>( acc + massKg ); } };
struct CargoComp  { float cargoKg = 4.f; auto receive( const auto&, float acc ) const { return fx::succeed<int, EmptyServices>( acc + cargoKg ); } };

// Closed Request: declares its exact ordered receiver tuple at compile time
struct TotalLoadedMassQuery {
    using Reply     = float;
    using Error     = int;
    using Services  = EmptyServices;
    using Receivers = engine::ecs::Components<MassComp, CargoComp>;
    static constexpr bool requireAll = true; // Return Delivery::Unhandled unless BOTH are attached!
    float initial() const noexcept { return 0.f; }
};

// Calling e.send(...) returns a pure fx::Effect; inspect Delivery vs. domain Error cleanly:
// auto out = e.send( TotalLoadedMassQuery{} ).run( Context<EmptyServices>{ world, {} } );
// if ( !out ) {
//     if ( auto* del = std::get_if<Delivery>( &out.error() ) ) {
//         // *del == Delivery::Stale (entity destroyed) OR Delivery::Unhandled (missing MassComp/CargoComp)
//     } else {
//         // int domainErr = std::get<1>( out.error() );
//     }
// }
```

Notice the exact rule of thumb:
- Reach for **open `Entity::dispatch(msg)`** for gameplay interactions (`Damage`, `Interact`, `TriggerAudio`, `ApplyImpulse`) where future game components should opt in without editing engine message headers.
- Reach for **closed `Entity::send(req)`** for tightly scoped structural queries where the full set of contributing components is fixed and compile-time distinctness (`delivery::Distinct<C...>`) is desirable.

### Why `Entity::dispatch()` Beats Virtual Inheritance on Cache & Reject Speed

```text
OOP VIRTUAL CALL ON 500 MIXED ACTORS:
  for each actor: actor->OnImpact(msg)
    -> 500 pointer chases to scattered heap AActors
    -> 500 vtable indirect branch predictions (high branch-mispredict rate!)
    -> 480 actors execute an empty `virtual void OnImpact() {}` stub anyway!

ORRAMETAL Entity::dispatch(msg) ON 500 MIXED ENTITIES:
  1. Single 256-bit mask test: addresses[e.index].owned.intersects(table->mask)
     -> 480 non-damageable entities REJECT IN ~1 NANOSECOND (0 pool touches!)
  2. For the 20 matching entities: iterate ONLY the compact priority-sorted bindings
     array, reading contiguous dense Pool<T> rows in exact priority order!
```

---

## 8. Four Real Archetypes & Exact Byte Budgets (Zero Bytes for Unused Systems)

Let's prove OrraMetal's zero-unused-overhead promise by composing **four concrete game objects** and counting **every single byte** inside `Registry`:

```text
+==============================================================================+
| ARCHETYPE 1: WOODEN SUPPLY CRATE                                             |
| Attached: TransformCm (16 B) + StaticMeshRef (16 B) + WoodHull (8 B)         |
+------------------------------------------------------------------------------+
|  Registry::Slot                    :  56 B                                   |
|  slotTraits (Thermal + Damageable) :  32 B  (1 Bitmask)                      |
|  Pool<TransformCm>::Row            :  24 B  (8 B owner + 16 B data + 0 track)|
|  Pool<StaticMeshRef>::Row          :  24 B  (8 B owner + 16 B UUID/ptr)      |
|  Pool<WoodHull>::Row               :  16 B  (8 B owner + 8 B hp/moisture)    |
|  AI / Audio / Combat / Skeleton    :   0 B  (NOT ATTACHED!)                  |
|  --------------------------------------------------------------------------  |
|  TOTAL UNIQUE DYNAMIC RAM          : 152 B  (vs. ~2,400+ B OOP AActor!)      |
+==============================================================================+

+==============================================================================+
| ARCHETYPE 2: ACOUSTIC TRIPWIRE  (~100 BYTES TOTAL!)                          |
| Attached: WireSegmentCm (16 B) + AcousticTrigger (12 B), NO TraitsList!      |
+------------------------------------------------------------------------------+
|  Registry::Slot                    :  56 B  (0 B slotTraits if unused!)      |
|  Pool<WireSegmentCm>::Row          :  24 B  (8 B owner + 16 B endpoints/len) |
|  Pool<AcousticTrigger>::Row        :  20 B  (8 B owner + 12 B threshold/id)  |
|  Physics / Render / AI / Combat    :   0 B  (NOT ATTACHED!)                  |
|  --------------------------------------------------------------------------  |
|  TOTAL UNIQUE DYNAMIC RAM          : 100 B  (10,000 tripwires = ~1.0 MiB!)   |
+==============================================================================+

+==============================================================================+
| ARCHETYPE 3: MULTI-PART ARMORED MACHINE                                      |
| Attached: TransformCm + VelocityMps + SharedArchetypeRef (8 B const*) +      |
|           PartBreakState (~128 B/part) + ArmorPlate + CoreChassis + HtnAgent |
+------------------------------------------------------------------------------+
|  Shared PartBreakArchetypeResource :   0 B duplicated (1 shared const*!)     |
|  Registry::Slot + slotTraits       :  88 B                                   |
|  Core kinematic + combat + HTN     : ~280 B + PartBreakState (<= 2,048 B     |
|                                      for a 16-part boss!)                    |
|  Cloth / Hair / Player Input / UI  :   0 B  (NOT ATTACHED!)                  |
+==============================================================================+

+==============================================================================+
| ARCHETYPE 4: PLAYABLE HERO (NELL)                                            |
| Attached: TransformCm + Kinematics + HeroBlueprintRef (8 B const*) +         |
|           AnimPlayback + EffortState + CombatPosture + PlayerInput           |
+------------------------------------------------------------------------------+
|  Shared Hero Blueprint + Rig OCF1  :   0 B duplicated (1 shared const*!)     |
|  Registry::Slot + slotTraits       :  88 B                                   |
|  Opt-in Player/Anim/Combat state   : ~380 B                                  |
|  AI HTN / SensoryCortex / NavAgent :   0 B  (Player is NOT an AI agent!)     |
+==============================================================================+
```

Look closely at **Archetype 2 (the 100-byte Acoustic Tripwire)**:
- `56 B` (`Registry::Slot`) + `24 B` (`Pool<WireSegmentCm>::Row`) + `20 B` (`Pool<AcousticTrigger>::Row`) = **exactly 100 bytes**!
- Because it has zero traits, zero `TrackChanges`, zero physics rigid body, zero skeletal rig, and zero AI component, it occupies **less than a single Apple Silicon 128-byte cache line** of active component rows!

### 8.1 Why Composition Shines at Runtime: Live Role Mutation (Detaching an Armor Plate)

In an inheritance-based engine, turning a **boss's shoulder armor plate** into a **tumble-able rigid debris prop** that can still spark when struck requires awkward object-type conversion or pre-allocating hidden `ADebrisActor` proxies for every plate.

In OrraMetal, **an entity's role IS simply the set of components attached to it right now**:

```text
BEFORE DETACHMENT (Single Boss Entity):
  Boss {idx=12, gen=1}:
    [TransformCm] + [BossChassis (DamageableTrait)] + [ShoulderPlate (ArmoredTrait, DamageableTrait)]
    -> composition(Boss) = 4
    -> hasTrait<ArmoredTrait>(Boss) == true

AFTER HEAVY STRIKE DETACHES SHOULDER PLATE:
  1. world.remove<ShoulderPlate>(Boss):
     - Boss loses ArmoredTrait immediately (recomputeTraits() keeps DamageableTrait via BossChassis!)
     - composition(Boss) bumps 4 -> 5 (render & physics caches notice immediately!)
  2. Entity debris = world.create():
     - world.attach(debris, TransformCm{ detachWorldPosCm })
     - world.attach(debris, DetachedDebrisVelocity{ impulseMps })
     - world.attach(debris, ShoulderPlate{ remainingIntegrity }) // SAME component struct!
     - Now `debris` automatically participates in RigidPhysics AND DamageableTrait queries
       without a single new subclass!
```

Look how cleanly that composes with `world.onRemove<ShoulderPlate>()` and `world.onAttach<DetachedDebrisVelocity>()`:
- The **Audio** system listens for detachment events (`MemberDetachedEvent` / `PartDetachedEvent` on `EventBus`) and rings a metallic clang.
- The **Physics** system spawns a rigid debris body when `DetachedDebrisVelocity` attaches.
- The **Combat** system immediately starts routing future arrows on `Boss` straight into `BossChassis` with zero `if (plateDetached)` branches in `BossChassis`!

### 8.2 Memory Comparison: 10,000 Mixed World Actors in OrraMetal vs. OOP Inheritance

Suppose a busy district contains **5,000 Acoustic Tripwires**, **3,500 Wooden Crates**, **1,400 Props/Lanterns**, **99 Armored Patrol Machines**, and **1 Playable Hero** (`10,000` live dynamic entities total — remembering that all static architecture already lives in `StaticTileBlob` at `0` entities!):

```text
+------------------------------------------------------------------------------+
|  10,000 MIXED DYNAMIC ENTITIES -- MEMORY FOOTPRINT BREAKDOWN                 |
+------------------------------------------------------------------------------+
|  5,000 Acoustic Tripwires  x   100 B  =   0.50 MiB  (0 B Physics/AI/Combat)  |
|  3,500 Wooden Crates       x   152 B  =   0.53 MiB  (0 B AI/Audio/Skeleton)  |
|  1,400 Lantern Instances   x    96 B  =   0.13 MiB  (1 shared Resource<Data>)|
|     99 Armored Machines    x 2,400 B  =   0.24 MiB  (1 shared PartBreakRes)  |
|      1 Playable Hero       x   468 B  =  <0.01 MiB  (0 B AI/HTN/NavAgent)    |
|  PagedSparse index pages              =  ~0.35 MiB  (4 KiB demand pages)     |
|  --------------------------------------------------------------------------  |
|  TOTAL ORRAMETAL DYNAMIC ENTITY RAM   =  ~1.75 MiB for ALL 10,000 actors!    |
|  Typical OOP Engine (10,000 AActors)  = ~25-45 MiB (+ GC & tick-list bloat)  |
+------------------------------------------------------------------------------+
```

Because **no entity ever pays for a capability it does not attach**, scaling dynamic interactivity up by an order of magnitude fits effortlessly inside Apple M5 Max's `16 MiB` Super-core L2 cache!

### 8.3 Checking Compile-Time Guarantees With `static_assert`

OrraMetal encourages putting structural invariants directly beside your component definitions so regressions fail at compile time instead of showing up in a profiler six months later:

```cpp
// Catch accidental component bloat or unintended trait loss at compile time!
static_assert( sizeof( engine::ecs::Entity ) == 8 );
static_assert( std::is_trivially_copyable_v<WireSegmentCm> );
static_assert( sizeof( WireSegmentCm ) <= 16 );
static_assert( sizeof( AcousticTrigger ) <= 16 );
static_assert( engine::ecs::HasTrait<ArmorPlate, ArmoredTrait> );
static_assert( !engine::ecs::HasTrait<CoreChassis, ArmoredTrait> );
```

### 8.4 How `Registry::routing<T>()` Protects Cached Lookups

Suppose an audio or camera helper looks up a persistent entity by site ID (`world.resolve(siteId)`) and wants to cache the resolved `Entity` across frames while verifying that neither the `Bindings` table nor the target component pool has mutated:

```cpp
// Cache both the resolved Entity and the routing token pair { nameRevision, poolRevision }
struct CachedHeroLookup {
    uint32_t persistentId = 0;
    Entity cached{};
    std::pair<uint64_t, uint64_t> lastRouting{ 0, 0 };

    const HeroTransformCm* get( const Registry& world ) {
        const auto cur = world.routing<HeroTransformCm>();
        if ( cur != lastRouting || !world.alive( cached ) ) {
            cached = world.resolve( persistentId );
            lastRouting = cur;
        }
        return cached ? world.get<HeroTransformCm>( cached ) : nullptr;
    }
};
```

Notice the comment in `Entity.hpp:830`: `routing<T>()` tells you whether the name map and pool layout are untouched, **while component pointers themselves remain transient across any `attach`, `remove`, or `reserve`** — so `CachedHeroLookup` safely caches the `Entity` handle and calls `world.get<HeroTransformCm>(cached)` on demand!

---

## 9. Decision Tree: Entity vs. StaticTileBlob vs. Component vs. Trait vs. EventBus

Use this decision tree whenever you design a new gameplay or engine feature:

```mermaid
flowchart TD
    Start["You are modeling a new world element or behavior"] --> Q1{"Can this object move, break,\nchange state, or be targeted?"}
    Q1 -- "No: immovable architecture" --> R_Tile["Use StaticTileBlob ('1OST')\n(Do NOT create an Entity!)"]

    Q1 -- "Yes: dynamic runtime state" --> Q2{"Is this an independent actor\nor a reusable capability on actors?"}
    Q2 -- "Independent actor" --> R_Ent["Create an 8 B Entity in Registry\nand attach ONLY needed Components"]
    Q2 -- "Reusable capability" --> Q3{"Does it store per-actor data,\nor just tag a capability for queries?"}

    Q3 -- "Stores per-actor data" --> R_Comp["Define plain C++20 Component struct\n(keep immutable tables in Resource!)"]
    Q3 -- "Just tags a capability" --> R_Trait["Declare empty TraitTag in\nusing Traits = TraitsList(Tag)"]

    R_Comp --> Q4{"How do other systems interact with it?"}
    Q4 -- "Synchronous layered query/response\non ONE specific Entity" --> Q5{"Open to new future components\nor fixed compile-time list?"}
    Q5 -- "Open extensibility (priority order)" --> R_Disp["Entity::dispatch(msg) +\nusing Handles = Messages<...>"]
    Q5 -- "Fixed closed pipeline" --> R_Send["Entity::send(req) +\nusing Receivers = Components<...>"]

    Q4 -- "Cross-domain async broadcast\n(e.g. Physics -> Audio + AI + 0 Hz Fracture)" --> R_Bus["Publish typed EventEnvelope on EventBus\n(See Chapter 4!)"]
```

---

## 10. Fast Joins, Persistent `Bindings`, Lifecycle Hooks & `TrackChanges`

Before we jump into full runnable code, know these five high-leverage `Registry` features from `Engine/Core/Entity.hpp`:

### 10.1 Automatic Smallest-Pool Join (`view<A, B, ...>` / `each<A, B, ...>`)
When you call `world.view<TransformCm, VelocityMps, BurningEffect>(fn)`:
- `Registry` inspects the `dense.size()` of **all** requested pools (`smallestPoolIndex`).
- Suppose there are **50,000** `TransformCm` entities, **2,000** `VelocityMps` entities, and only **7** `BurningEffect` entities.
- `view()` automatically drives from the **7-row `BurningEffect` pool**, verifies each candidate in **one single bitmask AND** (`(owned & reqMask) == reqMask`) for inline types, and visits **only the 7 burning entities**!
- Measured on Apple M5 Max: **`0.20 ns/entity`** for single-component scans and **`0.72 ns/match`** for multi-component joins!

```text
HOW view<TransformCm, VelocityMps, BurningEffect>() AVOIDS 49,993 USELESS LOOPS:

  Pool<TransformCm>::dense   : [ 50,000 rows ]  (NOT iterated!)
  Pool<VelocityMps>::dense   : [  2,000 rows ]  (NOT iterated!)
  Pool<BurningEffect>::dense : [      7 rows ]  <-- CHOSEN AS DRIVER (smallestPoolIndex!)

  For each of the 7 rows in BurningEffect::dense:
    1. Load Entity e = row.owner
    2. Single-word Bitmask check: (addresses[e.index].owned & reqMask) == reqMask
       - Miss -> skip immediately (0 sparse-page lookups!)
       - Hit  -> PagedSparse::getPresent(e.index) -> direct O(1) ref to Transform + Velocity!
```

### 10.2 Persistent `Bindings` (`bind(uint32_t id, Entity)` / `resolve(uint32_t id)`)
Never save raw `Entity { index, generation }` handles to disk savegames or level scripts — slot indices depend on spawn order! Instead, assign stable authored/save IDs (`uint32_t instance != 0`) using `Registry::bind(instanceId, entity)` and look them up later in **O(1)** via `world.resolve(instanceId)`.
- Internally, `storage::Bindings` uses a flat open-addressed hash table with **backward-shift deletion** (0 tombstones, never degrades over long sessions) and cleans up automatically when `world.destroy(e)` runs!

### 10.3 Component Lifecycle Hooks (`onAttach`, `onRemove`, `onDestroy`)
Need to mirror a component into an external broadphase BVH or clean up a Metal handle when an entity dies? Register typed lifecycle hooks once at startup:
- `world.onAttach<RigidBodyLink>([&](Entity e, const RigidBodyLink& rb) { ... });`
- `world.onRemove<RigidBodyLink>([&](Entity e, const RigidBodyLink& rb) { ... });`
- `world.onDestroy<RigidBodyLink>([&](Entity e, const RigidBodyLink& rb) { ... });`

### 10.4 Opt-In Per-Entity Dirty Tracking (`TrackChanges` + `revision<T>(e)`)
Any component that adds a single line `using TrackChanges = void;` automatically stamps a unique process-local `uint64_t` revision token (`written`) on every `attach`, `replace`, or `edit`:
- Systems check `world.revision<TransformCm>(e) != cachedRev` to skip unchanged entities cleanly.
- Revision counters are issued in **thread-local blocks of `revision_batch_size` (default `4096`)**, so hot writes touch **zero shared atomic counters**!
- **Important rule (from `Entity.hpp:213`):** Revision tokens are opaque invalidation stamps — compare them with `==`/`!=` only; never serialize, sort, or include them in a deterministic simulation digest!

### 10.5 Cheap Composition & Routing Invalidation Tokens + Full Copy-Snapshots
- **`world.composition(e)`** (`uint32_t`): Bumps whenever any component is attached to or removed from `e` — great for invalidating per-entity render/physics caches.
- **`world.routing<T>()`** (`std::pair<uint64_t, uint64_t>`): Returns `{ nameRevision, poolRevision }` so cached binding-to-pool lookups know instantly if anything changed.
- **Full Value-Semantic Snapshot (`Registry backup = world;`):** `Registry` implements deep copy construction (`clone()` on every `Pool<T>`), copying live slots, dense rows, sparse pages, `Bindings`, and `slotTraits` cleanly for deterministic rollback, branching AI lookahead, or unit-test isolation!

---

## 11. Progressive Code Walkthrough: Level 1 -> Level 2 -> Production Pattern

All three examples use exact live symbols from `Engine/Core/Entity.hpp` and `Engine/Core/Effect.hpp`.

### Level 1: Composing a Crate and a ~100-Byte Acoustic Tripwire (0 Bytes Unused!)

```cpp
#include "Engine/Core/Entity.hpp"
#include <cstdio>

using namespace engine::ecs;

// Plain C++20 data structs -- ZERO base class, ZERO virtual functions!
struct TransformCm {
    float x = 0.f, y = 0.f, z = 0.f;
    float yawRad = 0.f;
};
static_assert( sizeof( TransformCm ) == 16 );

struct WoodHull {
    float integrity = 40.f;
    float moisture  = 0.1f;
};

struct WireSegmentCm {
    int16_t axCm, ayCm, azCm; // Start anchor (cm)
    int16_t bxCm, byCm, bzCm; // End anchor (cm)
    uint32_t materialId;
};
static_assert( sizeof( WireSegmentCm ) == 16 );

struct AcousticTrigger {
    float tensionThresholdN = 8.0f;
    uint32_t bellSoundId    = 104u;
    uint32_t armed          = 1u;
};
static_assert( sizeof( AcousticTrigger ) == 12 );

int main() {
    Registry world;

    // 1. Compose a Wooden Crate (only Transform + WoodHull; 0 B in Tripwire pools!)
    const Entity crate = world.create();
    world.attach( crate, TransformCm{ 240.f, -80.f, 0.f, 0.f } );
    world.attach( crate, WoodHull{ 40.f, 0.15f } );

    // 2. Compose a ~100-Byte Acoustic Tripwire (56 B Slot + 24 B WireRow + 20 B TriggerRow!)
    //    Notice: NO TransformCm, NO WoodHull, NO AI, NO Physics rigid body!
    const Entity tripwire = world.create();
    world.attach( tripwire, WireSegmentCm{ 0, -60, 18, 0, 60, 18, /*steelWire=*/ 7u } );
    world.attach( tripwire, AcousticTrigger{ 6.5f, /*tinCanRattle=*/ 201u, 1u } );

    // 3. Tripwire check loop iterates ONLY AcousticTrigger + WireSegmentCm (Crate is NEVER touched!)
    world.view<WireSegmentCm, AcousticTrigger>( [&]( Entity e, const WireSegmentCm& seg, const AcousticTrigger& trig ) {
        std::printf( "Armed tripwire (idx=%u gen=%u): span (%d,%d,%d)->(%d,%d,%d) cm, threshold=%.1f N\n",
                     e.index, e.generation,
                     seg.axCm, seg.ayCm, seg.azCm, seg.bxCm, seg.byCm, seg.bzCm,
                     trig.tensionThresholdN );
    } );

    // 4. Destroy tripwire -> O(owned) touches ONLY 2 pools; old handle immediately becomes stale!
    world.destroy( tripwire );
    std::printf( "Tripwire alive after destroy? %s | Live entities: %zu\n",
                 world.alive( tripwire ) ? "yes" : "no", world.size() );
    return 0;
}
```

---

### Level 2: Component Traits + Priority-Ordered Open `Entity::dispatch()` on a Multi-Part Armored Machine

Watch how `ArmorPlate` (priority `10`) intercepts an `ImpactMessage` first and passes only the residual kinetic energy down to `CoreChassis` (priority `0`), while systems query `DamageableTrait` in O(1):

```cpp
#include "Engine/Core/Entity.hpp"
#include <cstdio>

using namespace engine;
using namespace engine::ecs;

// 1. Declarative capability tags (0 bytes!)
struct DamageableTrait {};
struct ArmoredTrait {};

// 2. Services provided when evaluating impact messages (immutable capability env!)
struct CombatRules {
    float armorEfficiency = 0.85f;
};

// 3. Open Message definition -- notice it NEVER mentions ArmorPlate or CoreChassis!
struct ImpactMessage {
    struct Reply {
        float remainingEnergyJ = 0.f;
        float coreDamageApplied = 0.f;
        bool deflectedByArmor = false;
    };
    struct Error { int code = 0; };
    using Services = CombatRules;

    float kineticEnergyJ = 0.f;
    Reply initial() const noexcept { return { kineticEnergyJ, 0.f, false }; }
};

// 4. Layered components opting into Traits & ImpactMessage independently
struct ArmorPlate {
    using Traits  = TraitsList<DamageableTrait, ArmoredTrait>;
    using Handles = Messages<ImpactMessage>;

    float absorbCapacityJ = 120.f;

    auto receive( const ImpactMessage&, const ImpactMessage::Reply& prior ) const {
        return fx::ask<CombatRules, ImpactMessage::Error>().map(
            [cap = absorbCapacityJ, prior]( const CombatRules& rules ) {
                const float absorbed = std::min( prior.remainingEnergyJ, cap * rules.armorEfficiency );
                const float residual = prior.remainingEnergyJ - absorbed;
                return ImpactMessage::Reply{
                    .remainingEnergyJ  = residual,
                    .coreDamageApplied = prior.coreDamageApplied,
                    .deflectedByArmor  = ( residual <= 0.001f ),
                };
            } );
    }
};

struct CoreChassis {
    using Traits  = TraitsList<DamageableTrait>;
    using Handles = Messages<ImpactMessage>;

    float integrityJ = 250.f;

    auto receive( const ImpactMessage&, const ImpactMessage::Reply& prior ) const {
        const float dmg = prior.remainingEnergyJ;
        return fx::succeed<ImpactMessage::Error, CombatRules>( ImpactMessage::Reply{
            .remainingEnergyJ  = 0.f,
            .coreDamageApplied = prior.coreDamageApplied + dmg,
            .deflectedByArmor  = prior.deflectedByArmor,
        } );
    }
};

int main() {
    Registry world;
    // Register open handlers with explicit deterministic priorities:
    // ArmorPlate (priority 10) ALWAYS evaluates before CoreChassis (priority 0)!
    world.registerComponent<ArmorPlate>( /*priority=*/ 10 );
    world.registerComponent<CoreChassis>( /*priority=*/ 0 );

    const Entity machine = world.create();
    world.attach( machine, ArmorPlate{ 120.f } );
    world.attach( machine, CoreChassis{ 250.f } );

    const CombatRules rules{ 0.85f }; // Armor absorbs up to 120 * 0.85 = 102 J
    const Context<CombatRules> ctx{ world, rules };

    // Strike 1: 180 J hit -> Armor absorbs 102 J, Core takes 78 J residual!
    auto r1 = machine.dispatch( ImpactMessage{ 180.f } ).run( ctx );
    std::printf( "With Armor: deflected=%d, coreDamage=%.1f J, hasArmored=%d, hasDamageable=%d\n",
                 r1.value().deflectedByArmor ? 1 : 0, r1.value().coreDamageApplied,
                 world.hasTrait<ArmoredTrait>( machine ) ? 1 : 0,
                 world.hasTrait<DamageableTrait>( machine ) ? 1 : 0 );

    // Blow off the ArmorPlate -> Registry::recomputeTraits() removes ArmoredTrait
    // while keeping DamageableTrait TRUE (CoreChassis still provides it)!
    world.remove<ArmorPlate>( machine );

    // Strike 2: 180 J hit -> Armor is gone, Core absorbs the full 180 J!
    auto r2 = machine.dispatch( ImpactMessage{ 180.f } ).run( ctx );
    std::printf( "Armor Gone: deflected=%d, coreDamage=%.1f J, hasArmored=%d, hasDamageable=%d\n",
                 r2.value().deflectedByArmor ? 1 : 0, r2.value().coreDamageApplied,
                 world.hasTrait<ArmoredTrait>( machine ) ? 1 : 0,
                 world.hasTrait<DamageableTrait>( machine ) ? 1 : 0 );
    return 0;
}
```

#### Open-Closed Superpower: Adding a 3rd Layer Without Editing Existing Code!

Six months later, a designer introduces a **heavy oil-soaked cloak (`WetCloak`)** that cushions blunt kinetic blows by 25% *before* they even reach `ArmorPlate`. Look how you add it in **15 lines without touching `ImpactMessage`, `ArmorPlate`, or `CoreChassis`**:

```cpp
struct ThermalTrait {};
struct WetCloak {
    using Traits  = TraitsList<ThermalTrait>;
    using Handles = Messages<ImpactMessage>;
    float cushionFraction = 0.25f;

    auto receive( const ImpactMessage&, const ImpactMessage::Reply& prior ) const {
        const float reduced = prior.remainingEnergyJ * ( 1.0f - cushionFraction );
        return fx::succeed<ImpactMessage::Error, CombatRules>( ImpactMessage::Reply{
            .remainingEnergyJ  = reduced,
            .coreDamageApplied = prior.coreDamageApplied,
            .deflectedByArmor  = prior.deflectedByArmor,
        } );
    }
};

// Register at priority 20 -> runs BEFORE ArmorPlate (10) and CoreChassis (0)!
// world.registerComponent<WetCloak>( /*priority=*/ 20 );
// world.attach( machine, WetCloak{ 0.25f } );
```

Notice what **never changed**:
- `ImpactMessage` stayed untouched inside `Engine/`.
- `ArmorPlate` and `CoreChassis` never knew `WetCloak` existed!
- Entities *without* `WetCloak` pay **0 bytes** in `Pool<WetCloak>` and **0 nanoseconds** inside `Entity::dispatch()` (skipped by a single bit test in `owned.test(slot)`!).

#### Day-One ECS Debugging Checklist

| Symptom | Root Cause | Immediate Fix |
|---|---|---|
| `e.dispatch(msg)` returns `Delivery::Unhandled` even though component is attached | Forgot `world.registerComponent<Comp>(prio)` (or `registerHandler<Comp, Msg>(prio)`) | Register component message handlers once during world setup |
| `e.dispatch(msg)` returns `Delivery::Stale` | Target `Entity` was destroyed (generation incremented) | Guard or prune stale handles; use `world.alive(e)` before caching |
| `world.get<Comp>(e)` crashes after `attach()` in a loop | Held raw `const Comp*` across a `Pool<Comp>` reallocation / swap-pop | Never hold raw pointers across `attach`/`remove`/`destroy`; re-fetch or use `edit<Comp>` |
| `world.view<A, B>()` is unexpectedly slow | Attached a heavy "tag" component to all 50,000 entities instead of only active ones | Attach opt-in components strictly to entities that need them so `smallestPoolIndex` stays tiny |
| `world.hasTrait<Tag>(e)` unexpectedly `false` | Forgot `using Traits = TraitsList<Tag>;` on the component struct | Declare `TraitsList<...>` on the component (verified at compile time via `HasTrait<C, Tag>`) |

---

### Level 3: Production Pattern — `EntityConfig`, `Bindings`, `TrackChanges`, Lifecycle Hooks & Rollback Snapshot

In production, construct `Registry` from mirrored `Engine/Config/Core/entity_config.json`, use persistent `Bindings` for save/script IDs, opt hot transforms into `TrackChanges` for zero-cost dirty detection, and take value-semantic snapshots cleanly:

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Entity.hpp"
#include <cstdio>

using namespace engine;
using namespace engine::ecs;

struct HeroTransformCm {
    using TrackChanges = void; // Opt into per-entity opaque uint64_t revision token!
    float x = 0.f, y = 0.f, z = 0.f;
};

struct HeroCombatState {
    float posture = 100.f;
    float effort  = 0.f;
};

int main() {
    // 1. Load mirrored defaults from Engine/Config/Core/entity_config.json
    core::ConfigRegistry configs;
    const auto& entityCfg = *core::requireConfigOrThrow( EntityConfig::loadDefaultConfig( configs ) );
    Registry world( entityCfg );

    // 2. Register lifecycle hooks (e.g., to sync an external broadphase or debug log)
    uint32_t activeHeroes = 0;
    world.onAttach<HeroTransformCm>( [&]( Entity, const HeroTransformCm& ) { ++activeHeroes; } );
    world.onDestroy<HeroTransformCm>( [&]( Entity, const HeroTransformCm& ) { --activeHeroes; } );

    // 3. Spawn Hero and bind to a persistent site/save ID (never serialize raw Entity handles!)
    constexpr uint32_t kNellPersistentId = 1001u;
    const Entity nell = world.create();
    world.bind( kNellPersistentId, nell );
    world.attach( nell, HeroTransformCm{ 0.f, 0.f, 0.f } );
    world.attach( nell, HeroCombatState{ 100.f, 0.f } );

    const uint64_t revBefore = world.revision<HeroTransformCm>( nell );
    const uint32_t compBefore = world.composition( nell );

    // 4. Take a full value-semantic rollback snapshot (0 shared state with live world!)
    const Registry checkpoint = world;

    // 5. Mutate in place via edit<T> -> bumps HeroTransformCm revision token, NOT composition!
    world.edit<HeroTransformCm>( nell, []( HeroTransformCm& t ) { t.x += 125.f; } );
    const uint64_t revAfter = world.revision<HeroTransformCm>( nell );

    std::printf( "Moved Nell to x=%.1f cm (rev changed=%d, composition unchanged=%d)\n",
                 world.get<HeroTransformCm>( nell )->x,
                 revAfter != revBefore ? 1 : 0,
                 world.composition( nell ) == compBefore ? 1 : 0 );

    // 6. Roll back cleanly to checkpoint & resolve via persistent ID!
    world = checkpoint;
    const Entity restoredNell = world.resolve( kNellPersistentId );
    std::printf( "Rolled back Nell via Bindings(%u): x=%.1f cm (activeHeroes=%u)\n",
                 kNellPersistentId, world.get<HeroTransformCm>( restoredNell )->x, activeHeroes );
    return 0;
}
```

### Quick-Reference `Registry` API & Complexity Cheat Sheet

| Operation | Exact Call (`engine::ecs::Registry`) | Complexity | Key Guarantee / Pitfall |
|---|---|---|---|
| **Spawn entity** | `Entity e = world.create();` | `O(1)` | Generation starts at `1`; `0` is always invalid |
| **Liveness check** | `bool ok = world.alive(e);` | `O(1)` | Checks `occupied && addresses[e.index].generation == e.generation` |
| **Destroy entity** | `world.destroy(e);` | `O(owned)` | Touches *only* owned component bits; runs `onDestroyHooks`, bumps generation |
| **Attach component** | `world.attach(e, Comp{...});` | `O(1)` amort. | Sets `owned` bit, ORs `traitMask` into `slotTraits`, bumps `composition(e)` |
| **Remove component** | `world.remove<Comp>(e);` | `O(1)` + traits | Swap-and-pop dense row, runs `onRemoveHooks`, accurately calls `recomputeTraits()` |
| **Mutate in-place** | `world.edit<Comp>(e, [&](Comp& c){...});` | `O(1)` | Zero copy; stamps `written` token if `TrackChanges` declared |
| **Replace value** | `world.replace(e, Comp{...});` | `O(1)` | Overwrites dense row and bumps revision token |
| **Read component** | `const Comp* p = world.get<Comp>(e);` (or `tryGet<Comp>(e)`) | `O(1)` | Returns `nullptr` if absent or stale; **never cache raw pointer across `attach`/`remove`!** |
| **Capability check** | `world.hasTrait<Tag>(e)` | `O(1)` | Single bit test in `slotTraits` (or overflow check for trait `>= 255`) |
| **Fast multi-join** | `world.view<A, B, ...>(fn)` / `world.each<A, B, ...>(fn)` | `O(min(|A|,|B|,...))` | Drives from smallest dense pool; single-word bitmask skip (`0.72 ns/match`) |
| **Persistent IDs** | `world.bind(id, e)` / `world.resolve(id)` | `O(1)` | Tombstone-free backward-shift `Bindings`; safe for save/script IDs |
| **Open routing** | `world.registerComponent<C>(prio)` + `e.dispatch(msg)` | `O(handlers)` | Fast `owned.intersects(table->mask)` reject; descending priority fold |
| **Closed routing** | `e.send(req)` | `O(|Receivers|)` | Compile-time receiver list (`Components<...>`) + optional `requireAll` |
| **Dirty tracking** | `world.revision<Comp>(e)` | `O(1)` | Requires `using TrackChanges = void;`; compare `==`/`!=` only, never serialize |
| **Full snapshot** | `Registry snap = world;` / `world = snap;` | `O(live rows)` | Deep clones all pools, `Bindings`, and `slotTraits` for rollback/testing |

---

## 12. What NOT to Do: Six Entity & Component Anti-Patterns

| Anti-Pattern | Why It Breaks OrraMetal | Do This Instead |
|---|---|---|
| **1. Caching raw `const MyComp*` pointers from `world.get<T>(e)` across `attach`/`remove`** | Dense `Pool<T>::dense` uses `std::vector` and swap-and-pop deletion; any `attach`, `remove`, or `reserve` invalidates raw component pointers! | Store the 8-byte `Entity` handle (or persistent `Bindings` ID) and call `world.get<T>(e)` / `world.edit<T>(e, fn)` on demand. |
| **2. Serializing raw `Entity { index, generation }` handles into save files or level data** | Slot indices and generations depend on runtime spawn/destroy history and won't match across sessions. | Bind stable `uint32_t` IDs via `world.bind(id, e)` and save/load through `world.resolve(id)`. |
| **3. Turning `Entity::dispatch()` into a direct mutable backdoor** | Handlers receive `const Component*` and return pure `fx::Effect` replies; mutating external globals inside `receive()` breaks parallelism and replay determinism. | Compute pure replies inside `receive()`, then apply mutations cleanly via `world.edit<T>()` or publish an event on `EventBus`. |
| **4. Checking long chains of concrete `world.has<A>() || has<B>() || has<C>()`** | Couples unrelated subsystems and breaks whenever a new game component introduces the same capability. | Tag components with `using Traits = TraitsList<MyCapability>;` and query `world.hasTrait<MyCapability>(e)` in O(1). |
| **5. Putting `using TrackChanges = void;` on every component blindly** | Adds 8 bytes per dense row even for components nobody ever dirty-checks. | Opt into `TrackChanges` *only* on components whose continuous dirty state drives external caches (transforms, material overrides, bounds). |
| **6. Including `world.revision<T>(e)` in deterministic hashes or network checksums** | Revision tokens are process-local invalidation stamps (`newRevision()` grabs thread-local batches of 4,096) and intentionally differ across copies receiving parallel edits! | Compare revision tokens with `==`/`!=` only; hash actual component state values for replay digests. |

---

## 13. Where to Go Next

You now know how OrraMetal composes dynamic worlds out of 8-byte handles, contiguous pools, O(1) capability traits, and layered message routing with zero bytes paid for unused systems. Next, let's connect independent multi-rate systems across threads cleanly!

### Next in Foundations (Recommended Onboarding Path)
- **Next Chapter:** [Chapter 4: Typed Effects, Messages & Independent Ticks](04_TypedEffectsMessagesAndIndependentTicks.md) — master `fx::Effect`, lock-free causal `EventBus`, `SystemScheduler`'s 13 independent domains, and trace a Sword Strike / Arrow Impact across 6 systems end-to-end.
- **Previous Chapter:** [Chapter 2: Resources & Instances](02_ResourcesAndInstances.md)
- [Chapter 1: The OrraMetal Mental Model & Decima Philosophy](01_MentalModelAndDecimaPhilosophy.md)
- [Chapter 5: NodeGraph First Principles](05_NodeGraphFirstPrinciples.md)
- [Chapter 6: Config, Data-Driven Defaults & Your First Project](06_ConfigDataDrivenDefaultsAndFirstProject.md)

### Deep Reference Manuals
- **Core ECS Deep Dive:** [Entity, Resource & Host Reference](../Core/EntityAndComponentModel.md) · [Jobs, AllCore & Memory](../Core/JobsAllCoreAndMemory.md)
- **Effects, Events & Scheduling:** [Effects, EventBus & Scheduling Reference](../Core/EffectsEventBusAndScheduling.md)
- **Combat & Breakable Parts:** [Combat Timeline, Posture & PartBreak](../Combat/CombatTimelinePostureAndPartBreak.md) · [Ability System Manual](../Gameplay/AbilitySystemManual.md)
- **Hero Character Pipeline:** [Hero Character Art-to-Runtime Cookbook](../Cookbooks/HeroCharacterArtToRuntime.md)
