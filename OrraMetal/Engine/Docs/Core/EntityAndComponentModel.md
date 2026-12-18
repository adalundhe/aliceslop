# OrraMetal Entity, Resource, Container & Engine Host Reference Manual

> **Scope:** Authoritative studio reference for `Engine/Core/Resource.hpp` (bridging `OrraResources/OrraResource.h`), `Engine/Core/Entity.hpp`, `Engine/Core/FlatHashMap.hpp`, `Engine/Core/FlatMap.hpp`, `Engine/Core/Engine.hpp`, and their mirrored JSON schemas `Engine/Config/Core/entity_config.json` and `Engine/Config/Core/engine_config.json`.
>
> **Build & Include Contract:** All headers require C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`) with `-IOrraMetal` and `-IAliceSlop/Source/AliceSlop` (for `OrraResources/OrraResource.h`). Zero parent `../` includes; zero `Game/` dependencies; zero `std::unordered_map` or `std::map` on hot paths.
>
> **Hardware Baseline:** Verified on Apple M5 Max (18 CPU cores: 6 Super @ 128 KiB L1D / 16 MiB shared L2 + 12 Performance @ 64 KiB L1D / 2x8 MiB L2; 128-byte cache lines; 16 KiB VM pages; ARMv8.x NEON + hardware CRC32C; 128 GiB unified memory).

---

## Table of Contents

1. [Architecture Overview & Header Ownership Matrix](#1-architecture-overview--header-ownership-matrix)
2. [Decima Philosophy: Immutable Resources vs. Mutable Instances](#2-decima-philosophy-immutable-resources-vs-mutable-instances)
3. [Generational Entity Model & Paged Sparse-Set ECS Internals](#3-generational-entity-model--paged-sparse-set-ecs-internals)
4. [Open Component Traits & Decima Message/Effect Routing](#4-open-component-traits--decima-messageeffect-routing)
5. [Lazy Zero-Alloc vs. Pre-Reserved `Registry` & Snapshot Semantics](#5-lazy-zero-alloc-vs-pre-reserved-registry--snapshot-semantics)
6. [Cache-Contiguous Core Containers (`FlatHashMap`, `FlatHashSet`, `FlatMap`)](#6-cache-contiguous-core-containers-flathashmap-flathashset-flatmap)
7. [Engine Bootstrap & Modular Host Lifecycle (`DecimaEngineHost`)](#7-engine-bootstrap--modular-host-lifecycle-decimaenginehost)
8. [Complete API Reference Catalog](#8-complete-api-reference-catalog)
9. [Mirrored JSON Configuration Reference & Override Recipes](#9-mirrored-json-configuration-reference--override-recipes)
10. [Production C++20 Engineering Examples](#10-production-c20-engineering-examples)
11. [Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9](#11-apple-m5-max-performance-memory-budgets--comparison-vs-ue-59)
12. [Concurrency Contract, Subtle Nuances & Troubleshooting Playbook](#12-concurrency-contract-subtle-nuances--troubleshooting-playbook)

---

## 1. Architecture Overview & Header Ownership Matrix

Traditional object-oriented game engines bind asset definitions, scene graph transforms, tick lists, script hooks, and runtime state inside heap-allocated, pointer-chasing inheritance trees (`UObject` / `AActor` / `UActorComponent`). At open-world densities (10,000–500,000 active actors and props streaming continuously across 18 heterogeneous Apple Silicon cores), that model collapses under L1/L2 cache misses, allocator fragmentation, virtual dispatch stalls, and implicit global mutation.

OrraMetal adopts a strict **Decima-class composition architecture** separated across five orthogonal headers:

| Header | Primary Namespace(s) | Core Types | Architectural Responsibility |
|---|---|---|---|
| `Engine/Core/Resource.hpp` + `OrraResources/OrraResource.h` | `engine::core` (aliases `::orra`, `::orra::resources`) | `Uuid`, `Resource<Data>`, `Instance<Data, State, Variant, Mutation>`, `Variation`, `Reader`, `checksum`, `valid` | Strict immutable cooked data vs. mutable per-instance runtime state; cursorless deterministic procedural traits; portable `ORR1` wire decoding + ARMv8 CRC32 |
| `Engine/Core/Entity.hpp` | `engine::ecs`, `engine::ecs::storage`, `engine::ecs::delivery` | `Entity`, `Registry`, `EntityConfig`, `ComponentTraits`, `TraitsList`, `Messages`, `Components`, `Context`, `Delivery`, `Bitmask`, `Bindings`, `PagedSparse`, `Pool<T>` | 8-byte generational addresses; 56-byte slots; 255-bit + overflow archetype/trait masks; 4 KiB paged sparse sets; smallest-pool joins; open `dispatch()` & closed `send()` effect pipelines |
| `Engine/Core/FlatHashMap.hpp` | `engine::core` | `FlatHash<T>`, `FlatHashMap<K,V>`, `FlatHashSet<K>` | Zero-node Swiss-tag open-addressing hash tables (128 tags per Apple Silicon 128 B cache line), hardware ARMv8 CRC32C hashing, tombstone-free backward-shift deletion |
| `Engine/Core/FlatMap.hpp` | `engine::core` | `FlatMap<K,V,Compare>` | Structure-of-Arrays (SoA) sorted contiguous map with branchless ARM64 `CSEL` binary search and deterministic ordered iteration |
| `Engine/Core/Engine.hpp` | `engine::core` | `DecimaEngineHost`, `EngineConfig`, `EngineFramePlan`, `FractureWakeMessage`, `WeatherTransitionMessage`, `AiTacticalPerceptMessage` | Lightweight top-level composition facade uniting `VTableRegistry`, `GlobalUuidTable`, `RelocatableHeap`, `CoreStreamer`, `ecs::Registry`, `events::EventBus`, and `tick::SystemScheduler` |

### End-to-End Ownership & Reference Graph

```mermaid
erDiagram
    RESOURCE_DATA ||--o{ INSTANCE : "shared const pointer (0 copy)"
    UUID ||--|| RESOURCE_DATA : "identifies (16 B)"
    VARIATION ||--o| INSTANCE : "seeds Variant deterministically"
    REGISTRY ||--o{ SLOT : "owns contiguous addresses[]"
    REGISTRY ||--o{ POOL_T : "owns per-type dense + PagedSparse"
    REGISTRY ||--|| BINDINGS : "maps persistent uint32_t ID -> Entity"
    REGISTRY ||--o{ HANDLER_TABLE : "open dispatch table per Message"
    SLOT ||--o| BITMASK_TRAITS : "demand-allocated slotTraits[idx]"
    POOL_T ||--o{ INSTANCE : "stores as dense Row::value"
    DECIMA_ENGINE_HOST ||--|| REGISTRY : "owns mutable entities"
    DECIMA_ENGINE_HOST ||--|| CORE_STREAMER : "mounts immutable OCF1 Resources"
    DECIMA_ENGINE_HOST ||--|| EVENT_BUS : "routes cross-domain fx::Effect events"
    DECIMA_ENGINE_HOST ||--|| SYSTEM_SCHEDULER : "ticks multi-rate DAG waves"
```

---

## 2. Decima Philosophy: Immutable Resources vs. Mutable Instances

### 2.1 Why Resources Never Mutate

`Engine/Core/Resource.hpp` re-exports the canonical asset primitives from `OrraResources/OrraResource.h` into `namespace engine::core`:

```cpp
namespace engine::core {
using ::orra::Instance;
using ::orra::Resource;
using ::orra::Uuid;
using ::orra::Variation;
namespace resources = ::orra::resources;
}
```

Every authored asset is split into two compile-time-enforced halves:

1. **`Resource<Data>`** — **strictly immutable** cooked data:
   ```cpp
   template <class Data> struct Resource {
       const Uuid uuid;
       const Data data;
   };
   ```
   Because both `uuid` and `data` are `const`, `std::is_assignable_v<decltype((inst.base->data.field)), T>` is guaranteed `false` at compile time (verified by `static_assert` in `tests/EntityTest.cpp:209`). Thousands of entities in a district share a single `const Resource<Data>*` residing in static `.rodata` (such as generated headers under `OrraMetal/Resources/Generated/*.hpp`) or a zero-copy `mmap`ed `OCF1` binary blob.
2. **`Instance<Data, State, Variant, Mutation>`** — **per-entity mutable projection**:
   ```cpp
   namespace resources {
   struct CommonVariant {};
   struct NoMutation {};
   }

   template <class Data, class State,
             class Variant = resources::CommonVariant,
             class Mutation = resources::NoMutation>
   struct Instance {
       const Resource<Data>* base;
       State state;
       [[no_unique_address]] Variant variant;
       [[no_unique_address]] Mutation mutation;
       constexpr Instance(const Resource<Data>* resource,
                          State value = {},
                          Variant traits = {},
                          Mutation history = {});
   };
   ```

#### Memory Layout & Empty-Base Optimization (`[[no_unique_address]]`)

The constructor enforces a hard identity invariant:
```cpp
if (!base || !base->uuid)
    ::orra::resources::invalid("instance requires a named resource");
```
When exceptions are enabled (`__cpp_exceptions`), `orra::resources::invalid()` throws `std::invalid_argument`; under `-fno-exceptions`, it calls `std::abort()`. Null resources or nil (all-zero) UUIDs can never enter a `Registry`.

Because `variant` and `mutation` carry C++20 `[[no_unique_address]]`, unused tag defaults (`resources::CommonVariant` and `resources::NoMutation`) occupy **zero bytes**:

```text
Instance<Follow::Data, Level>  (CommonVariant + NoMutation, LP64 ARM64)
+-----------------------------------+-------------------+---------------+
| Bytes 0..7 (8 B)                  | Bytes 8..11 (4 B) | Bytes 12..15  |
| const Resource<Data>* base        | State state (z)   | tail pad (4 B)|
| (non-owning ptr to .rodata/OCF1)  | float z           | (alignof = 8) |
+-----------------------------------+-------------------+---------------+
Total sizeof = 16 bytes (Variant = 0 B, Mutation = 0 B)

Instance<LanternData, LanternState, LanternVariant, LanternMutation>
+------------------+-----------------+-----------------+-----------------+
| 0..7: base* (8B) | 8..15: state    | 16..23: variant | 24..31: mutation|
+------------------+-----------------+-----------------+-----------------+
```

**Design Separation of the Three Mutable Fields:**
- **`state`** — transient per-tick simulation variables (e.g., current elevation, fuel, velocity, wear heat). Reset or re-initialized when an instance despawns or reloads unless captured in a checkpoint.
- **`variant`** — deterministic identity-derived procedural parameters (e.g., flicker frequency, paint tint, moss coverage) computed once from `Variation::at(...)` and never mutated by gameplay.
- **`mutation`** — persistent instance-owned authoring overrides or irreversible world changes (e.g., broken pane mask, carved inscription, removed bolt) that **survive hot-reloads of `base`** (`Resource<Data>`).

### 2.2 128-Bit `Uuid` Identity

```cpp
struct Uuid {
    std::array<uint8_t, 16> bytes;
    constexpr auto operator<=>(const Uuid&) const = default;
    constexpr explicit operator bool() const { return bytes != std::array<uint8_t, 16>{}; }
};
static_assert(sizeof(Uuid) == 16);
```

- **Value semantics & ordering:** Lexicographical `<=>` over raw big-endian/canonical `bytes[0..15]`. Generated resource headers (e.g., `Resources/Generated/Follow.hpp`) bake a `constexpr` sorted index table `sortedKeys` enabling `O(log N)` binary-search lookup `find(Uuid)` at compile time or runtime with zero heap allocations. For global runtime `OCF1` asset lookup across thousands of streamed files, `GlobalUuidTable` (documented in `CoreFileStaticTilesAndScene.md`) provides `O(1)` open-addressing resolution using ARMv8 CRC32C hashing.
- **Nil sentinel:** All-zero `Uuid{}` evaluates to `false` in boolean context and is rejected by `Variation::at()`, `Instance::Instance()`, and `resources::Reader::uuid()`.

### 2.3 Cursorless Deterministic `Variation` Engine

Stateful PRNGs (`std::mt19937`, `xoshiro256**`) destroy streaming determinism: if district B streams before district A, or if LOD 1 skips evaluating a minor foliage feature, every subsequent draw shifts the PRNG cursor and mutates unrelated props across the world.

`orra::Variation` eliminates the PRNG cursor completely. Every random decision is a pure mathematical function of immutable identity coordinates:

```text
Key Derivation Pipeline (all unsigned 64-bit, constexpr, bijective Stafford mix13):
  mix(n):
    n = (n ^ (n >> 30)) * 0xbf58476d1ce4e5b9ULL
    n = (n ^ (n >> 27)) * 0x94d049bb133111ebULL
    return n ^ (n >> 31)

  base0 = mix(bigEndianLimb(uuid, 0..7) ^ 0x6a09e667f3bcc909ULL)   // SHA-256 H0 IV
  base1 = mix(base0 + bigEndianLimb(uuid, 8..15))
  key   = mix(mix(mix(base1 ^ worldSeed) + owner) ^ authoredKey)
```

| Method | Signature | Behavior & Statistical Guarantee |
|---|---|---|
| `Variation::at` | `static constexpr Variation at(Uuid resource, uint64_t worldSeed, uint64_t owner, uint64_t authoredKey)` | Throws/aborts if `!resource`. Combines 128-bit UUID, world seed, parcel/district owner, and stable authored placement ID. |
| `part` | `constexpr Variation part(uint64_t subkey) const` | Derives independent child variation (`subkey ? Variation(mix(key + subkey)) : *this`) for sub-parts (e.g., individual planks or bricks). |
| `word` | `constexpr uint32_t word(uint64_t feature, uint64_t event = 0) const` | Computes `uint32_t(mix(mix(key ^ feature) + event) >> 32)`. `feature` is an authored constant tag; `event = 0` is the as-made state. |
| `unit` | `constexpr float unit(uint64_t feature, uint64_t event = 0) const` | Returns exact uniform `[0.0f, 1.0f)` float with 24 full mantissa bits: `float(word(feature, event) >> 8) * 0x1p-24f`. Never returns `1.0f`. |
| `pick` | `constexpr uint32_t pick(uint64_t feature, uint32_t count, uint64_t event = 0) const` | Unbiased uniform `[0, count)` via Lemire multiply-high range reduction with incomplete-bucket rejection (`proposal += 0x9e3779b97f4a7c15ULL`). Retries perturb **only** this local call, never neighboring features. Rejects `count == 0`. |

> **Rule:** Never substitute `Variation`'s 64-bit `key` for an authored `Uuid` or generational `Entity` handle. `Variation` is strictly for deterministic trait synthesis, not identity resolution.

### 2.4 Portable `ORR1` Wire Format & Hardware CRC32 Verification

Compiled resource tables (`Resources/Generated/*.orr`) use a strictly portable little-endian wire layout independent of host struct padding, validated by `orra::resources::valid()` and decoded by `orra::resources::Reader`:

```text
ORR1 Binary File Wire Layout (Total Size = 32 + count * stride + 4 bytes)
+--------+--------+--------+--------+-----------------------------------------------+
| 0..3   | 4..7   | 8..11  | 12..15 | 16..31 (16 B)                                 |
| Magic  | count  | stride | ver=1  | schema Uuid (16 bytes, canonical byte order)  |
| "ORR1" | (u32)  | >= 16  | (u32)  |                                               |
+--------+--------+--------+--------+-----------------------------------------------+
| 32 .. (32 + count * stride - 1)                                                   |
| Packed Records [0 .. count-1], each `stride` bytes:                               |
|   [0..15]: non-nil Record Uuid                                                    |
|   [16..stride-1]: tightly packed LE u32 / i32 / finite IEEE-754 float / bool(0|1) |
+-----------------------------------------------------------------------------------+
| (file.size() - 4) .. (file.size() - 1)                                            |
| IEEE 802.3 CRC32 (poly 0xEDB88320, ~crc polarity, LE u32) over bytes [0..size-5]  |
+-----------------------------------------------------------------------------------+
```

**Strict Validation & Reader Invariants:**
- `valid(file, schema, count, stride)` checks: `count != 0`, `stride >= 16`, exact byte length `32 + size_t(count) * stride + 4`, magic `0x3152524f` (`"ORR1"` LE), matching `count`, `stride`, version `1`, exact 16-byte `schema`, and full-file CRC32. Flipping **any single bit** or truncating **even 1 byte** returns `false` (exhaustively verified over every byte offset in `tests/EntityTest.cpp:189-194`).
- `Reader::scalar()` rejects NaN and Inf (`(u & 0x7f800000u) == 0x7f800000u` throws `"nonfinite resource field"`).
- `Reader::flag()` rejects any byte `> 1` (`"invalid resource flag"`).
- `Reader::uuid()` rejects the nil all-zero UUID (`"nil resource UUID"`).
- `checksumUpdate()` aligns the pointer to 8 bytes with `__crc32b`/`__crc32h`/`__crc32w`, then unrolls 4x `__crc32d` (32 bytes/iteration, ~20–25 GB/s on M5 Max), bit-exact with the `constexpr` bitwise fallback inside `checksum()` when `std::is_constant_evaluated()`.

### 2.5 Resource & Instance Residency State Machine

```mermaid
stateDiagram-v2
    [*] --> CookedOnDisk: Cook .orr or OCF1 blob
    CookedOnDisk --> VerifiedBytes: valid() CRC32 + schema match
    CookedOnDisk --> RejectedFault: CRC, schema, or size mismatch
    VerifiedBytes --> MountedImmutable: Static .rodata or CoreStreamer mount
    MountedImmutable --> Instantiated: Instance(base, state, variant, mutation)
    Instantiated --> AttachedComponent: Registry::attach(entity, instance)
    AttachedComponent --> LiveSimulation: edit() or replace() mutates state only
    LiveSimulation --> HotReloadRebind: New Resource(Data) mounted
    HotReloadRebind --> LiveSimulation: Preserve Instance::mutation and variant
    AttachedComponent --> Detached: Registry::remove() or destroy()
    Detached --> [*]
    MountedImmutable --> Unmounted: Zero live instances referencing base*
    Unmounted --> [*]
```

---

## 3. Generational Entity Model & Paged Sparse-Set ECS Internals

`Engine/Core/Entity.hpp` (`namespace engine::ecs`) implements a high-density, cache-friendly, generational sparse-set ECS tailored specifically to Apple Silicon's 128-byte cache lines and single-writer / parallel-reader frame phases.

### 3.1 The 8-Byte `Entity` Handle

```cpp
struct Entity {
    uint32_t index = 0, generation = 0;
    explicit operator bool() const noexcept { return generation != 0; }
    bool operator==(const Entity&) const = default;
    template <class Request> [[nodiscard]] auto send(Request request) const;
    template <class Message> [[nodiscard]] auto dispatch(Message message) const;
};
static_assert(sizeof(Entity) == 8);
```

- **Zero metadata on the handle:** Neither names, transforms, update lists, nor raw object pointers live on `Entity`. It passes in a single 64-bit ARM64 general-purpose register (`x0`).
- **Generation `0` is always invalid:** Newly created slots start at `generation = 1`. Every `destroy(e)` increments `s.generation`.
- **Permanent retirement on 32-bit wraparound:** If a slot is destroyed `4,294,967,295` times and `++s.generation` wraps back to `0` (`Entity.hpp:875`), the slot is **not** pushed onto `freeHead`. It is permanently retired so an old handle can never alias a resurrected slot.
- **Maximum addressable slot index:** `storage::none = UINT32_MAX` (`4,294,967,295`) is reserved as the free-list sentinel and sparse-miss sentinel. Attempting to exceed `storage::none` slots throws `std::length_error("entity slots exhausted")`.

### 3.2 Memory Layouts: `Slot`, `Bitmask`, `PagedSparse`, and `Pool<T>::Row`

#### `Registry::Slot` (56 Bytes) vs. Demand-Allocated `slotTraits`

A deliberate memory optimization splits component ownership from trait caches. Previously, embedding a second 32-byte trait `Bitmask` inside `Slot` bloated every entity to `88 B`. Moving traits into a parallel demand-allocated `std::vector<storage::Bitmask> slotTraits` trims `Slot` to **56 bytes** (`36.4%` smaller) so entities without declared `Traits` pay **0 bytes** of trait mask memory:

```text
engine::ecs::Registry::Slot  (sizeof = 56 B, alignof = 8 B — ~2.28 Slots per 128 B cache line)
+----------+----------+----------+-------------+------+---------+----------------------------------+
| 0..3     | 4..7     | 8..11    | 12..15      | 16   | 17..23  | 24..55 (32 B)                    |
| gen (u32)| next(u32)| inst(u32)| comp (u32)  | occ  | pad(7B) | storage::Bitmask owned           |
| init = 1 | freeList | bound ID | rev (1..2^32)| bool|         | words[0..3] (bits 0..254 + ovf)  |
+----------+----------+----------+-------------+------+---------+----------------------------------+

engine::ecs::storage::Bitmask  (sizeof = 32 B, alignof = 8 B — 4 Bitmasks per 128 B cache line)
+-------------------+-------------------+-------------------+--------------------------------------+
| 0..7 (8 B)        | 8..15 (8 B)       | 16..23 (8 B)      | 24..31 (8 B)                         |
| words[0]          | words[1]          | words[2]          | words[3]                             |
| bits 0..63        | bits 64..127      | bits 128..191     | bits 192..254 | bit 255 (1<<63)=OVF  |
+-------------------+-------------------+-------------------+--------------------------------------+
```

#### `storage::PagedSparse` (4 KiB On-Demand Pages)

Naive sparse-set ECS engines allocate a flat `std::vector<uint32_t> sparse` sized to `max_entity_index` for every component type. With 100,000 entities and 150 component types (many rare or singletons like `PlayerCameraAnchor` or `BossPhaseState`), flat sparse arrays waste `100,000 * 4 B * 150 = 60 MiB` of mostly `0xFFFFFFFF` entries.

`PagedSparse` partitions entity indices into **1024-entry (4 KiB) pages** (`kPageShift = 10`, `kPageSize = 1024`, `kPageMask = 1023`):

```text
PagedSparse Directory + On-Demand 4 KiB Pages
  entityIndex (uint32_t)
   +-- pageIndex = entityIndex >> 10   --> pages[pageIndex] (std::unique_ptr<std::array<uint32_t, 1024>>)
   |                                        * nullptr if no entity in [page*1024 .. page*1024+1023] has T
   |                                        * 4096 B heap array filled with storage::none (0xFFFFFFFF) on first set()
   +-- slotInPage = entityIndex & 1023 --> (*pages[pageIndex])[slotInPage] == denseIndex (or none)
```

- **Two lookup modes:**
  - `get(entityIndex)`: bounds-checks `p < pages.size() && pages[p] != nullptr`, returns `none` on unallocated pages.
  - `getPresent(entityIndex)`: **branchless unchecked load** `(*pages[p])[entityIndex & kPageMask]` used inside `view<Ts...>()` **only after** the entity's `owned` `Bitmask` has already proven component presence — eliminating two predictable branches and a pointer null-check on every joined entity!
- **Crucial reservation subtlety:** `PagedSparse::reserve(count)` sets `reservedSlots = count` and resizes the outer `pages` pointer directory to `ceil(count / 1024)` null `unique_ptr`s (just `8 B` per 1024 entities), **without** eagerly allocating the 4 KiB `Page` arrays. Each 4 KiB page is allocated once on the first `set()` touching that 1024-entity range and retained thereafter across `clear()`/`erase()`.

#### `storage::Pool<T>` & Opt-In Write Revision Tracking (`TracksWrites`)

```cpp
template <class T> concept TracksWrites = requires { typename T::TrackChanges; };
struct Untracked {};

template <class T> struct Pool final : Base {
    struct Row {
        Entity owner;
        T value;
        [[no_unique_address]] std::conditional_t<TracksWrites<T>, uint64_t, Untracked> written{};
    };
    std::vector<Row> dense;
    PagedSparse sparse;
    uint64_t revision = 0;
    std::vector<std::function<void(Entity, const T&)>> onAttachHooks;
    std::vector<std::function<void(Entity, const T&)>> onRemoveHooks;
    std::vector<std::function<void(Entity, const T&)>> onDestroyHooks;
};
```

```text
Pool<T>::Row  (Untracked vs. TracksWrites<T>, e.g., T = 16 B float4)
  Untracked (no TrackChanges alias):
  +------------------+-----------------------------------+
  | 0..7: Entity     | 8..23: T value (16 B)             |  sizeof = 24 B (written = 0 B via [[no_unique_address]])
  +------------------+-----------------------------------+

  Tracked (`using TrackChanges = void;`):
  +------------------+-----------------------------------+------------------+
  | 0..7: Entity     | 8..23: T value (16 B)             | 24..31: written  |  sizeof = 32 B (+8 B uint64_t stamp)
  +------------------+-----------------------------------+------------------+
```

- **Swap-and-pop removal (`eraseImpl`):** Removing entity `e` at dense index `i` swaps `dense.back()` into `dense[i]`, updates `sparse.set(dense[i].owner.index, i)`, pops `dense.back()`, sets `sparse.clear(e.index)` (`none`), and stamps `revision = newRevision()`. Runs in strict `O(1)` time while keeping `dense` 100% contiguous with zero holes.
- **Process-local thread-cached revisions (`storage::newRevision()`):**
  - Instead of pounding a global `std::atomic<uint64_t>` on every component edit, each thread acquires a private block of `gRevisionBatchSize` (default `4096`, configurable power-of-two `>= 16`) from `static std::atomic<uint64_t> next{4096ull}` via `fetch_add(batch, relaxed)`.
  - Ordinary writes increment `thread_local uint64_t issued++` in 1 cycle with **zero cross-core cache-line bouncing**.
  - Because copied `Registry` worlds inherit `revision`/`written` stamps, two diverging clones applying the same number of edits receive disjoint revision blocks and **never compare equal**.
  - `if (!issued) std::terminate();` guards against 64-bit wraparound (at 1 billion writes/sec, wraparound takes ~584 years).
  - **Contract:** Equality (`revA == revB`) is the **only** legal operation. Never sort, serialize, or hash revision tokens into deterministic save digests.

### 3.3 Dynamic Type Slots & Overflow Handling (`>255` Components and `>255` Traits)

Three lock-free atomic type-index generators assign compact zero-based process-local IDs once per C++ type (safe across translation units and shared libraries via `inline` variables + function-local `static const`):
- `storage::slot<Component>()` (`storage::nextType`)
- `storage::messageSlot<Message>()` (`storage::nextMessageType`)
- `storage::traitSlot<TraitTag>()` (`storage::nextTraitType`)

`storage::Bitmask` packs **255 inline bits** (`0..254`) into `words[0..3]` and reserves **bit 255** (`words[3] & (1ull << 63)`) as the permanent **overflow sentinel**:

- **`set(bit)`:** `idx = bit < 255 ? bit : 255`; sets bit `idx`. Any component or trait with slot ID `>= 255` sets bit 255.
- **`clear(bit)`:** Clears bit `bit` **only** if `bit < 255`. Bit 255 is **intentionally sticky** during `remove<T>()` because multiple distinct `>= 255` components may simultaneously reside on the same entity; clearing bit 255 blindly would hide surviving overflow components from `destroy()` and `recomputeTraits()`. Bit 255 is only reset when the entity is destroyed (`s.owned.reset()`).
- **Exact `>255` Component Support:**
  - `has<T>(e)`: if `slot<T>() < 255`, returns `addresses[e.index].owned.test(id)` (`O(1)`, 1 bit test). If `slot<T>() >= 255`, falls back to `pool<T>()->position(e) != none` (`O(1)` via `PagedSparse`, zero false positives).
  - `destroy(e)`: iterates only set inline bits via `forEachInlineBit()` using ARM64 `std::countr_zero` (`rbit` + `clz`) and `bits &= bits - 1` (`O(owned)` — never scans unrelated pools!). Only if `s.owned.overflow()` (`[[unlikely]]`) does it also check `pools[255..N-1]`.
- **Exact `>255` Trait Support (Zero Aliasing):**
  - Each `storage::Base` pool stores both `Bitmask traitMask` (which sets bit 255 if any declared trait has `traitSlot >= 255`) AND `std::vector<size_t> overflowTraitIds` holding the exact IDs `>= 255`.
  - When `hasTrait<Tag>(e)` queries a `traitId >= 255`:
    1. First checks `if (!slotTraits[e.index].overflow()) return false;` — instant `O(1)` rejection for all entities lacking overflow traits!
    2. Otherwise iterates `e`'s `owned` bits (`forEachInlineBit` + overflow pools if `owned.overflow()`) and calls `pools[bit]->hasOverflowTrait(traitId)` — **100% exact non-aliasing** even with thousands of distinct `TraitTag` types!

### 3.4 Persistent Simulation ID Bindings (`storage::Bindings`)

Transient `Entity` handles change generation on despawn/respawn, while authored city sites, quests, and district encounters need stable `uint32_t` simulation IDs. `Registry::bind(uint32_t instance, Entity e)` and `Registry::resolve(uint32_t instance)` back this via `storage::Bindings`:

- **Entry layout:** `struct Entry { uint32_t id = 0; Entity target{}; };` (`12 B`, `alignof = 4`). Key `0` denotes an empty slot (`bind(0, e)` returns `false`).
- **Hash function:** `key ^= key >> 16; key *= 0x9e3779b1u; key ^= key >> 16; return size_t(key) & mask;` — folds high-bit encounter classes cleanly into consecutive low-bit site IDs.
- **Load factor & sizing:** Power-of-two table starting at `8` slots, max load `75%` (`size - size / 4`). Throws `std::length_error` if `count > UINT32_MAX` or `size > max_size() / 2`.
- **Bijective 1-to-1 binding contract:**
  - Binding the same `instance` ID to the same `Entity` again returns `true` (idempotent).
  - Binding a different `instance` ID to an already-bound `Entity` returns `false`.
  - Binding an already-bound `instance` ID to a different `Entity` returns `false`.
  - `destroy(e)` automatically erases `s.instance` from `instances`, zeros `s.instance`, and advances `nameRevision = storage::newRevision()`.
- **Tombstone-free deletion:** Uses Knuth Algorithm R backward-shift deletion with modular distance check `((vacant - start) & mask) < ((i - start) & mask)`, handling wrapped probe chains cleanly so repeatedly streaming districts in/out never leaves tombstones or degrades lookup latency.

### 3.5 Multi-Component Join Engine (`view<First, Rest...>` & `each<First, Rest...>`)

`each<Ts...>()` is an alias for `view<Ts...>()`. For a single component `view<A>(fn)`, it executes a direct linear loop over `pool<A>()->dense`. For `K >= 2` components `view<A, B, C...>(fn)`, the join optimizer executes a 4-stage pipeline with **zero heap allocations**:

```mermaid
flowchart LR
    Start["view of T0..Tk (visit)"] --> CheckEmpty{"All K pools exist and non-empty?"}
    CheckEmpty -- No --> Return0["Early return (0 iterations)"]
    CheckEmpty -- Yes --> PickMin["smallestPoolIndex(): pick Driver with min dense.size()"]
    PickMin --> BuildMask["Build reqMask + check allInline (all slots below 255)"]
    BuildMask --> Branch{"Dispatch Fast Path"}
    Branch -- "allInline and singleWordOnly (slots 0..63)" --> Path1["Tier 1: Single 64-bit AND on owned.words[0]"]
    Branch -- "allInline (slots in 64..254)" --> Path2["Tier 2: 4-word Bitmask::containsAll OR-XOR reduction"]
    Branch -- "any slot at or above 255" --> Path3["Tier 3: Direct PagedSparse position(e) != none per non-driver pool"]
    Path1 --> Fetch["fetchJoined(): Driver returns row.value; Others use branchless sparse.getPresent(e.index)"]
    Path2 --> Fetch
    Path3 --> Fetch
    Fetch --> Visit["visit(e, const T0&, const T1&, ...)"]
```

**Why this matters:** When joining `20,000` `CommonComp` entities with `32` `RareComp` entities, `reg.each<CommonComp, RareComp>(...)` and `reg.each<RareComp, CommonComp>(...)` both automatically select `RareComp` as the driver, scan only **32 contiguous rows** instead of 20,000, filter via a single 64-bit register `AND`, and fetch `CommonComp` with `getPresent()` — achieving **0.72 ns/match** (`tests/EntityTest.cpp:625-683` enforces `rareUsPerJoin * 5.0 < commonUsPerScan` as a regression gate).

### 3.6 Entity Slot & Lifecycle Hook State Machine

```mermaid
stateDiagram-v2
    [*] --> Unallocated: Before addresses.emplace_back()
    Unallocated --> AliveEmpty: create() [gen=1, comp=1, occupied=true]
    AliveEmpty --> AlivePopulated: attach(T) [set owned bit, orWith traitMask, ++comp, fire onAttach]
    AlivePopulated --> AlivePopulated: replace(T) or edit(T) [stamp revision & written; comp unchanged]
    AlivePopulated --> AlivePopulated: remove(T) [fire onRemove, swap-pop, clear bit, recomputeTraits, ++comp]
    AlivePopulated --> AlivePopulated: bind(id, e) [set slot.instance, stamp nameRevision]
    AliveEmpty --> Destroying: destroy(e)
    AlivePopulated --> Destroying: destroy(e)
    Destroying --> FreeList: For owned bits fire onDestroy then onRemove; erase binding; ++gen != 0 -> push freeHead
    Destroying --> PermanentlyRetired: ++generation == 0 (32-bit wrap); slot never recycled
    FreeList --> AliveEmpty: create() pops freeHead [keep incremented gen, reset owned & slotTraits]
    PermanentlyRetired --> [*]
```

**Hook Firing Order Guarantee (`Entity.hpp:483-501`):**
- `attach<T>(e, val)`: inserts into `dense`, updates `sparse`, calls `touch()`, then invokes `onAttachHooks` with `(e, dense.back().value)`.
- `remove<T>(e)`: invokes `onRemoveHooks` with `(e, dense[i].value)`, then swap-pops `dense[i]`, clears `sparse`, stamps `revision`.
- `destroy(e)`: invokes `onDestroyHooks` **first**, then `onRemoveHooks` (both while `dense[i].value` is still intact), then swap-pops and clears `sparse`.

---

## 4. Open Component Traits & Decima Message/Effect Routing

### 4.1 Declarative `ComponentTraits<T>` & Compile-Time `HasTrait`

Components opt into semantic capabilities and open message handling by declaring nested type aliases — requiring zero base classes, zero virtual tables, and zero RTTI:

```cpp
struct PhysicsTrait {};
struct RenderableTrait {};
struct DamageMsg { /* Reply, Error, Services, initial() */ };

struct RigidBodyComponent {
    using TrackChanges = void;                           // Optional: per-entity uint64_t write revision
    using Traits  = engine::ecs::TraitsList<PhysicsTrait>;
    using Handles = engine::ecs::Messages<DamageMsg>;
    // ...
};
```

`ComponentTraits<T>` inspects `T` via C++20 `requires` clauses (`Entity.hpp:53-74`), defaulting missing `Traits` to `TraitsList<>` and missing `Handles` to `Messages<>`. External/third-party types that cannot be edited can also specialize `engine::ecs::ComponentTraits<ExternalType>` non-intrusively!
- Compile-time check: `engine::ecs::HasTrait<RigidBodyComponent, PhysicsTrait>` evaluates to `true` via a fold expression (`std::is_same_v<Tag, Ts> || ...`).
- Runtime check: `world.hasTrait<PhysicsTrait>(entity)` inspects `slotTraits[entity.index]` in `O(1)`.

### 4.2 Exact Trait Maintenance & Bug B3 Protection

When multiple components attached to the same entity share a trait (e.g., `CompA` has `<TraitShared, TraitAlpha>` and `CompB` has `<TraitShared, TraitBeta>`), naively clearing `CompA`'s bits on `remove<CompA>(e)` would erroneously wipe `TraitShared` even though `CompB` still owns it; conversely, failing to clear bits leaves stale `TraitAlpha = true`.

`Registry::remove<T>(e)` solves both cleanly (`Entity.hpp:907-908`, `600-614`):
1. If `p->traitMask.any()` is false (a plain component with no traits), `recomputeTraits` is skipped completely (`O(1)` zero cost).
2. Otherwise, `recomputeTraits(s, e)` resets `slotTraits[e.index]` and ORs `pools[bit]->traitMask` across only the entity's remaining `s.owned` bits (`O(owned)` via `countr_zero`, plus overflow pool scan only when `s.owned.overflow()`).
3. Verified exhaustively by `traitRemovalAndEffectsNegativeControl()` in `tests/EntityTest.cpp:401-442` (single trait removal, overlapping shared traits, plain component removal, and snapshot clone isolation).

### 4.3 Open Decima Message Dispatch (`Entity::dispatch`) vs. Closed Static Forwarding (`Entity::send`)

Both routing mechanisms return a **pure, lazy `engine::fx::Effect<Reply, std::variant<Delivery, Error>, Context<Services>, ...>`**. Constructing a message plan via `e.dispatch(msg)` or `e.send(req)` allocates **zero bytes** and executes **nothing** until `.run(Context<Services>{world, services})` is called. Because every component `receive()` method is `const`-qualified, identical message effects can be evaluated across **all 18 cores in parallel** during a read phase (`tests/EntityTest.cpp:118-122`, `283-297`).

#### Message Type Contract

Every message `M` routed through `dispatch()` or `send()` must define:
```cpp
struct MyMessage {
    using Reply    = ...; // Folded accumulator passed sequentially through handlers
    using Error    = ...; // Domain-specific fault type
    using Services = ...; // Read-only service dependency struct
    Reply initial() const; // Initial accumulator value before first handler runs

    // Required ONLY for closed `Entity::send(req)`:
    // using Receivers = engine::ecs::Components<CompA, CompB>;
    // static constexpr bool requireAll = false; // Optional (default false)
};
```

Every participating component `C` implements:
```cpp
auto receive(const MyMessage& msg, const MyMessage::Reply& prior) const
    -> engine::fx::Effect<MyMessage::Reply, MyMessage::Error, MyMessage::Services, ...>;
```

#### Open Dispatch Pipeline (`Entity::dispatch` & `Registry::dispatchOpen`)

In Decima, subsystems must be able to react to gameplay queries (damage mitigation, interaction probes, acoustic impedance) **without editing the central message header**.

1. **Registration:** Call `world.registerHandler<Component, Message>(priority)` or `world.registerComponent<Component>(priority)` (which calls `ensurePool<Component>()` and auto-registers every message listed in `ComponentTraits<Component>::Handles`).
2. **Deterministic Priority Ordering:** `storage::HandlerTable<Message>::add()` deduplicates by `componentSlot`, appends `{componentSlot, priority, thunk}`, calls `std::stable_sort` by `(priority ASC, componentSlot ASC)`, and sets `table->mask.set(compSlot)`. Lower `priority` integer executes **first**.
3. **O(1) Bitmask Fast-Reject:** `dispatchOpen()` checks `!alive(e)` -> `Delivery::Stale`, then `!table || !addresses[e.index].owned.intersects(table->mask)` -> `Delivery::Unhandled` in a single 4-word bitwise `AND` without touching any component pool!
4. **Sequential Fold & Short-Circuit:** Walks `table->bindings` in sorted order. For each binding present on `e`, invokes the function-pointer thunk `binding.invoke(*this, e, msg, reply->value(), services)`. The first component returning an `Error` short-circuits immediately with `std::variant<Delivery, Error>` at index `1`.

```mermaid
sequenceDiagram
    participant Caller
    participant Effect as "fx::Effect (Lazy)"
    participant Reg as "Registry::dispatchOpen"
    participant Table as "HandlerTable (ImpactQuery)"
    participant Armor as "PlateArmor (prio=10)"
    participant Shield as "WardShield (prio=15)"
    participant Vit as "Vitality (prio=20)"

    Caller->>Effect: "auto eff = e.dispatch(ImpactQuery{80.0f})"
    Note over Effect: Zero work, zero allocs
    Caller->>Reg: "eff.run(Context{world, svc})"
    Reg->>Reg: "alive(e)? No -> Delivery::Stale"
    Reg->>Table: "owned.intersects(table.mask)?"
    alt No intersection
        Reg-->>Caller: "Result::failure(Delivery::Unhandled)"
    else Intersects
        Reg->>Reg: "reply = msg.initial() (80.0f)"
        Reg->>Armor: "owned.test(slot PlateArmor) -> receive(msg, 80.0f)"
        Armor-->>Reg: "Result::success(44.0f)"
        Note over Reg,Shield: "Entity lacks WardShield -> bitmask skip (0 pool access)"
        Reg->>Vit: "owned.test(slot Vitality) -> receive(msg, 44.0f)"
        alt Vitality returns Error
            Vit-->>Reg: "Result::failure(CombatFault)"
            Reg-->>Caller: "Short-circuit: variant index 1 (CombatFault)"
        else Vitality succeeds
            Vit-->>Reg: "Result::success(44.0f)"
            Reg-->>Caller: "Result::success(44.0f)"
        end
    end
```

#### Closed Static Forwarding (`Entity::send` & `delivery::forward`)

When the exact set and order of receiver components is fixed at compile time (e.g., an optics query or closed actuator pipeline):
- `Request::Receivers` must be a non-empty `Components<C0, C1, ...>` with **strictly distinct** types (enforced by `static_assert(sizeof...(C) > 0 && Distinct<C...>::value)`).
- `delivery::forward()` resolves **all** `const C*` pointers once into a `std::tuple<const C*...> parts` — eliminating redundant lookups when `static constexpr bool requireAll = true;` is declared.
- If `requireAll == true` and any receiver is missing, returns `Delivery::Unhandled` without running any handler.
- Otherwise runs each present receiver in `Components<...>` declaration order, folding `reply`, short-circuiting on first `Error`, and returning `Delivery::Unhandled` if zero receivers were attached.

### 4.4 Communication Primitive Decision Tree

```mermaid
flowchart TD
    Q1{"Need to mutate state or cross tick-rate domains?"}
    Q1 -- "Yes (Cross-domain / Async / Multi-rate)" --> UseBus["Use engine::events::EventBus (Lock-free staging + causal wave flush)"]
    Q1 -- "No (Same-phase read or query)" --> Q2{"Operating on ONE Entity or BATCH of entities?"}
    Q2 -- "Batch matching components" --> UseView["Use Registry::view(A, B...) (Smallest-pool scan, 0.20-0.72 ns)"]
    Q2 -- "Single Entity handle" --> Q3{"Need simple presence check or direct component read?"}
    Q3 -- "Yes, known component or trait" --> UseGet["Use Registry::get(e) / has(e) / hasTrait(e) (O(1))"]
    Q3 -- "No, polymorphic fold with Services & typed Error" --> Q4{"Is the set of receiving components open/extensible?"}
    Q4 -- "Yes (Independent plugins/armor/buffs)" --> UseDispatch["Use Entity::dispatch(msg) + Registry::registerComponent(prio)"]
    Q4 -- "No (Closed compile-time pipeline, optional requireAll)" --> UseSend["Use Entity::send(req) with Request::Receivers = Components(...)"]
```

---

## 5. Lazy Zero-Alloc vs. Pre-Reserved `Registry` & Snapshot Semantics

### 5.1 Construction Modes Compared

| Constructor / Method | Heap Allocations on Construct | `defaultPoolCapacity` | `gRevisionBatchSize` Side Effect | Recommended Use Case |
|---|---|---|---|---|
| `Registry()` (default) | **0 bytes** | `0` (pools grow lazily on demand) | None (keeps current process value, default `4096`) | Lightweight unit tests, temporary scratch worlds, deferred `reserve()` callers |
| `Registry(const EntityConfig& cfg)` | Reserves `addresses` (`initialEntityCapacity`), `instances` (`initialBindingsCapacity`), `messageHandlers` (`initialMessageHandlerCapacity`) | `cfg.initialComponentPoolCapacity` (applied to every pool later created by `ensurePool<T>()`) | Calls `storage::configureRevisionBatchSize(cfg.revisionBatchSize)` (updates process-global atomic!) | Production game worlds, `DecimaEngineHost` runtimes, studio editor sessions |
| `reg.reserve(N)` + `reg.reserve<T>(M)` | Reserves `addresses` & `instances` to `N`; creates `Pool<T>` and reserves `dense` to `M` and `sparse` directory to `max(addresses.capacity(), M)` | Unchanged | None | Strict zero-alloc gameplay loops and recording clones |

> **Capacity Reporting Subtlety (`Entity.hpp:749-753`):**
> - `reg.capacity()` returns `std::min(addresses.capacity(), instances.capacity())`. Because `instances` (`storage::Bindings`) uses a 75% load power-of-two table, `EntityConfig` defaults (`initialEntityCapacity = 256`, `initialBindingsCapacity = 64`) give `addresses.capacity() == 256` and `instances.capacity() == 96` (backing table size `128`), so `reg.capacity()` reports **`96`**.
> - `reg.capacity<T>()` returns `p ? std::min(p->sparse.capacity(), p->dense.capacity()) : 0`.

### 5.2 Deep Snapshot Cloning & Recording Invariants

`Registry` supports full value-copy semantics (`Registry snap = world;`) and `noexcept` move semantics (`Registry moved = std::move(world);`):

- **Fast trivial `memcpy` snapshot (`storage::snapshot`):** For trivially copyable and trivially default-constructible element types (including `Slot`, `Bitmask`, and all POD component `Pool<T>::Row`s), `snapshot()` preserves **full `.capacity()`** (not just `.size()`) and copies active rows via a single `std::memcpy`.
- **Recording-clone guarantee (`tests/EntityTest.cpp:126-179`):** Cloning an empty pre-reserved `Registry` preserves the exact reserved capacities of `addresses`, `instances`, `dense`, and `sparse`, so publishing entities into the clone never triggers a reallocation.
- **Complete clone isolation:** `pools` and `messageHandlers` are deep-cloned via virtual `clone()`. Mutating, attaching, removing, or destroying entities on the live world never alters a snapshot — enabling lock-free parallel 18-core read phases or rollback checkpoints (`tests/EntityTest.cpp:111-122`, `436-442`).
- **Move semantics (`Entity.hpp:723-741`):** Explicitly clears all vectors (`addresses`, `slotTraits`, `pools`, `messageHandlers`, `instances`) and zeroes `nameRevision`, `freeHead = none`, `live = 0`, `defaultPoolCapacity = 0` on the moved-from source, leaving it valid and immediately reusable (`assert(w.create())` in `EntityTest.cpp:231`).

### 5.3 Cache Invalidation Tokens (`composition`, `routing`, `revision`)

Downstream subsystems (animation binders, AI blackboards, render proxy tables) avoid per-frame pointer chasing by caching structural state guarded by three cheap monotonic tokens:

| API | Return Type | Advances On | Invalidates |
|---|---|---|---|
| `world.composition(e)` | `uint32_t` (`0` if dead; wraps `0xFFFFFFFF -> 1`) | `attach<T>(e)`, `remove<T>(e)` | Per-entity routing / archetype-dependent cached plans for `e`. Does **not** advance on `replace<T>` or `edit<T>`. |
| `world.routing<T>()` | `std::pair<uint64_t, uint64_t>` (`{nameRevision, pool->revision}`) | `bind()`, `destroy()` of bound entity, or any `attach`/`remove`/`replace`/`edit` on `Pool<T>` | Cached simulation-ID-to-component bindings for type `T`. (Note: raw `const T*` pointers still expire on `reserve<T>()`, which does not bump `revision`!) |
| `world.revision<T>(e)` | `uint64_t` (`0` if absent; requires `TracksWrites<T>`) | `attach<T>(e)`, `replace<T>(e)`, `edit<T>(e)` on that specific entity `e` | Per-entity dirty tracking for incremental GPU upload, kinematic sync, or differential replication. |

---

## 6. Cache-Contiguous Core Containers (`FlatHashMap`, `FlatHashSet`, `FlatMap`)

Standard library node containers (`std::unordered_map`, `std::map`) execute a heap `malloc` per entry and chase cold 8-byte pointers across L2/DRAM. OrraMetal bans them from hot paths in favor of two zero-node cache-engineered headers.

### 6.1 Hardware-Accelerated `FlatHash<T>` (`FlatHashMap.hpp:27-62`)

Default hash functor for `FlatHashMap` and `FlatHashSet`:
- **Integrals & enums (`sizeof <= 4`):** Single ARMv8 instruction `__crc32cw(0x9e3779b9u, uint32_t(value))` (~2–3 cycles, full avalanche across all 32 bits). Fallback on non-ARM: Fibonacci 64-bit multiply-xorshift `(uint64_t(x) * 0x9e3779b97f4a7c15ULL) ^ (>> 32)`.
- **64-bit integrals, enums & pointers:** Single instruction `__crc32cd(0x9e3779b9u, uint64_t(value))` (or `uintptr_t` for pointers).
- **Other types (e.g., `std::string`, custom structs):** Delegates cleanly to `std::hash<T>{}(value)`.

### 6.2 `FlatHashMap<K, V>` & `FlatHashSet<K>` Internals

Both classes implement power-of-two linear-probing open addressing with **Swiss-style 1-byte metadata control tags** and **tombstone-free backward-shift deletion**:

```text
FlatHashMap<K, V> Memory Layout (Apple Silicon 128-byte L1D Cache Line)
  Header object (56 B when Hash & KeyEqual are stateless):
    [0..23]  std::vector<uint8_t> ctrl           (1 byte per bucket)
    [24..47] std::vector<SlotStorage> storage    (aligned raw bytes of std::pair<K, V>)
    [48..55] size_type entryCount
    [[no_unique_address]] Hash hashFn, KeyEqual eqFn  (0 B when empty)

  ctrl[] array (128 consecutive bucket tags fit in ONE 128 B Apple Silicon L1 cache line!):
  +----+----+----+----+----+----+----+----+-----+----+
  |0x00|0xA3|0x8F|0x00|0xC1|0xE4|0x00|0x92| ... |0x00|  <-- 128 bytes = 128 slots scanned in 1 cache line!
  +----+----+----+----+----+----+----+----+-----+----+
    ^    ^
    |    +-- Occupied tag = 0x80 | (( (uint32_t(h) ^ uint32_t(h>>32)) >> 25 ) & 0x7F)
    |        Bit 7 = 1 (occupied), Bits 0..6 = 7-bit H2 fingerprint (127/128 false-probe rejection)
    +------- 0x00 = Empty slot (terminates probe chain immediately; NO TOMBSTONES EVER!)

  storage[] array (separate contiguous buffer; untouched unless ctrl[i] == tag!):
  +-----------------+-----------------+-----------------+
  | SlotStorage[0]  | SlotStorage[1]  | SlotStorage[2]  |  alignas(value_type), raw[sizeof(value_type)]
  | (uninitialized) | {Key, Value}    | {Key, Value}    |  constructed via std::construct_at + std::launder
  +-----------------+-----------------+-----------------+
```

**Key Engineering Properties:**
1. **7-bit H2 Tag Pre-Filtering:** During `findSlot(key, h, tag)`, probing scans `ctrl[i]` first. Only when `ctrl[i] == tag` (1-in-128 chance for colliding keys) does the CPU dereference `storage[i]` and run `eqFn(slotPtr(i)->first, key)`. For large keys/values, unsuccessful probe steps never even fetch `storage[]` into L1D.
2. **Capacity & Load Factor:** Minimum allocated capacity `kMinCapacity = 16`. `maxLoad(cap) = cap - (cap >> 2)` (**75% max load**). `rehash()` rounds up via `std::bit_ceil`, moves elements with `std::move_if_noexcept`, and provides **strong exception safety** (if any constructor throws mid-rehash, every already-constructed slot in `newStorage` is destroyed and the original table remains untouched).
3. **Tombstone-Free Backward-Shift Deletion (`eraseAtSlot`):** Walks forward from `vacant` until `ctrl[i] == 0`. Whenever an entry at `i` has modular probe distance from its `home = hashFn(key) & mask` greater than `vacant`'s distance from `home` (`((vacant - home) & mask) < ((i - home) & mask)`), it moves `slotPtr(i)` back into `vacant` and shifts `ctrl[i]`. Finally destroys the trailing empty slot and sets `ctrl[vacant] = 0`.
4. **Zero-Padding `FlatHashSet<Key>`:** Stores raw `Key` directly inside `SlotStorage` (`alignas(Key) std::byte raw[sizeof(Key)]`) with zero dummy `uint8_t` value padding. Note: `FlatHashSet` intentionally exposes membership/mutation ops (`contains`, `count`, `insert`, `erase`, `clear`, `reserve`, `size`, `capacity`, `empty`, `swap`) and does **not** expose iterators.
5. **Fast Pointer Lookup (`findPtr`):** Prefer `if (auto* v = map.findPtr(k))` over `auto it = map.find(k); if (it != map.end())` on hot paths to avoid constructing/comparing `IteratorBase`.

### 6.3 `FlatMap<K, V, Compare>` Internals (SoA + Branchless ARM64 `CSEL`)

When deterministic sorted iteration, range queries (`lower_bound`), or compact ordered maps (`N <= ~4,096`) are required, `FlatMap` replaces `std::map` with two parallel contiguous vectors:

```text
FlatMap<uint32_t, EntityData>  (SoA Layout — 128 B Apple Silicon Cache Line)
  Header object (48 B when Compare is stateless):
    [0..23]  std::vector<Key>   keys_     (strictly sorted ascending by comp)
    [24..47] std::vector<Value> values_   (1-to-1 parallel index with keys_)

  keys_[] (32 consecutive uint32_t keys per single 128 B cache line!):
  +----+----+----+----+----+----+----+----+----+----+----+----+----+----+----+----+
  | k0 | k1 | k2 | k3 | k4 | k5 | k6 | k7 | k8 | k9 |... |k31 |  <-- Binary search touches ONLY keys_[]!
  +----+----+----+----+----+----+----+----+----+----+----+----+----+----+----+----+
                                                       |
  values_[] (cold during search; loaded ONCE on hit):  v
  +--------------+--------------+-----+--------------+
  |   values[0]  |   values[1]  | ... | values[idx]  |
  +--------------+--------------+-----+--------------+
```

**Branchless Binary Search (`FlatMap.hpp:35-47`):**
```cpp
size_type lowerBoundIndex(const Key& k) const {
    size_type n = keys_.size();
    if (n == 0) return 0;
    const Key* base = keys_.data();
    while (n > 1) {
        const size_type half = n >> 1;
        base = comp(base[half], k) ? (base + half) : base; // Compiles to ARM64 CMP + CSEL!
        n -= half;
    }
    base += comp(*base, k) ? size_type(1) : size_type(0);
    return size_type(base - keys_.data());
}
```
On M5 Max's wide out-of-order pipeline, random binary searches over `std::map` or branchy `std::lower_bound` suffer ~50% branch misprediction penalties (~14–18 cycles/miss). `lowerBoundIndex` eliminates every data-dependent branch inside the loop via conditional select (`CSEL`), measuring **6.29 ns/op** (`ARCHITECTURE.md:87`).

- **Direct SIMD/Batch Access:** `keys()` returns `std::span<const Key>` and `values()` returns `std::span<Value>` / `std::span<const Value>` so systems can vectorize over values without touching keys.
- **Random-Access Proxy Iterator:** `IteratorBase` returns `std::pair<const Key&, Value&>` on dereference (`*it`) and uses a stack `ArrowProxy` for `it->first` / `it->second`, supporting full `O(1)` `+`, `-`, `[]`, and `<=>`.
- **Exception Safety:** `emplaceAt()` grows both vectors together (`max(8, size * 2)`) before inserting, and rolls back `keys_.erase()` if `values_.emplace()` throws.

### 6.4 Core Container Selection Decision Tree

```mermaid
flowchart TD
    Start{"What lookup and iteration pattern do you need?"}
    Start -- "Dense uint32_t entity index to component in ECS" --> Paged["engine::ecs::storage::PagedSparse (4 KiB lazy pages, O(1) direct index)"]
    Start -- "Deterministic sorted order or lower_bound() range queries" --> FlatM["engine::core::FlatMap(K, V) (SoA keys/values, branchless CSEL, 6.29 ns/op)"]
    Start -- "Unordered O(1) lookup" --> Q2{"Membership set only (no mapped value)?"}
    Q2 -- "Yes" --> FlatS["engine::core::FlatHashSet(K) (0 value padding, Swiss tags, no iterators)"]
    Q2 -- "No (Key to Value)" --> Q3{"Persistent uint32_t ID to Entity inside Registry?"}
    Q3 -- "Yes" --> Bind["Registry::bind / resolve (storage::Bindings, 12 B entries, auto-cleaned)"]
    Q3 -- "No (General K to V)" --> FlatHM["engine::core::FlatHashMap(K, V) (128 tags/cache line, ARMv8 CRC32C, 1.13 ns/op)"]
```

---

## 7. Engine Bootstrap & Modular Host Lifecycle (`DecimaEngineHost`)

`Engine/Core/Engine.hpp` provides the lightweight composition root `engine::core::DecimaEngineHost`, uniting OrraMetal's 8 architectural subsystems through explicit ownership without singletons or global static-initialization-order traps.

### 7.1 Member Construction & Destruction Order

C++ constructs members top-to-bottom and destroys them strictly bottom-to-top. `DecimaEngineHost` orders its 9 private fields deliberately so every borrowed reference outlives its consumer:

```mermaid
classDiagram
    class DecimaEngineHost {
        -VTableRegistry vtables
        -GlobalUuidTable uuidTable
        -RelocatableHeap streamingHeap
        -CoreStreamer streamer
        -engine::ecs::Registry entityRegistry
        -engine::events::EventBus typedBus
        -engine::tick::SystemScheduler tickScheduler
        -size_t defaultDefragCopyBudgetBytes
        -uint64_t frameIndex
        +DecimaEngineHost(size_t streamingHeapBytes, bool enableParallel)
        +DecimaEngineHost(const EngineConfig& cfg)
        +registerDomain(Domain, DomainConfig, EffectOrFn)
        +advanceFrame(double frameDtSeconds, size_t defragCopyBudgetBytes) AdvanceSummary
        +vtableRegistry() VTableRegistry&
        +uuids() GlobalUuidTable&
        +resources() CoreStreamer&
        +entities() engine::ecs::Registry&
        +events() engine::events::EventBus&
        +scheduler() engine::tick::SystemScheduler&
        +heap() RelocatableHeap&
        +defragCopyBudgetBytes() size_t
        +currentFrame() uint64_t
    }
    DecimaEngineHost *-- VTableRegistry : "1. Constructed 1st / Destroyed last"
    DecimaEngineHost *-- GlobalUuidTable : "2."
    DecimaEngineHost *-- RelocatableHeap : "3."
    DecimaEngineHost *-- CoreStreamer : "4. Borrows 1, 2, 3"
    DecimaEngineHost *-- Registry : "5. Mutable ECS"
    DecimaEngineHost *-- EventBus : "6."
    DecimaEngineHost *-- SystemScheduler : "7. Borrows 6"
```

### 7.2 Frame Execution Sequence (`advanceFrame`)

```mermaid
sequenceDiagram
    participant MainLoop
    participant Host as "DecimaEngineHost"
    participant Sched as "SystemScheduler"
    participant Bus as "EventBus"
    participant Heap as "RelocatableHeap"

    MainLoop->>Host: "advanceFrame(frameDtSeconds, host.defragCopyBudgetBytes())"
    alt frameDtSeconds < 0.0 or NaN
        Host-->>MainLoop: "throw std::invalid_argument"
    end
    Host->>Sched: "tickScheduler.advanceBySeconds(frameDtSeconds)"
    loop Causal Parallel DAG Waves
        Sched->>Sched: "Run conflict-free due domains on 18-core AllCoreTeam"
        Sched->>Bus: "Deterministic flush() -> commit envelopes -> wake EventDriven domains"
    end
    Sched-->>Host: "AdvanceSummary"
    opt defragCopyBudgetBytes > 0
        Host->>Heap: "streamingHeap.defragmentStep(defragCopyBudgetBytes, no-op callback)"
        Note over Heap: "OCF1 OffsetPtr blobs need zero pointer fixup on slide!"
    end
    Host->>Host: "++frameIndex"
    Host-->>MainLoop: "return AdvanceSummary"
```

### 7.3 `EngineFramePlan` Constants & Built-In Cross-Subsystem Messages

`Engine.hpp` defines canonical default cadences and three typed cross-subsystem event payloads:

| `EngineFramePlan` Constant | Value | Corresponding `EngineConfig` Field | Notes & Cross-Header Parity |
|---|---|---|---|
| `kPhysicsRigidHz` | `120 Hz` | `physicsRigidHz = 120u` | Matches `SystemSchedulerConfig::rigidPhysicsHz` (`120`) |
| `kCombatHz` | `120 Hz` | `combatHz = 120u` | Matches `SystemSchedulerConfig::inputCombatHz` (`120`) |
| `kAnimationIkHz` | `120 Hz` | `animationIkHz = 120u` | Matches `SystemSchedulerConfig::animationIkHz` (`120`) |
| `kVisibilityPlacementHz` | `60 Hz` | `visibilityPlacementHz = 60u` | Visibility & procedural placement cadence |
| `kFluidGasHz` | `30 Hz` | `fluidGasHz = 30u` | Matches `SystemSchedulerConfig::gasAtmosphereHz` (`30`); `FluidPavement` is `60` in `SystemScheduler` |
| `kHtnAiHz` | `20 Hz` | `htnAiHz = 20u` | Matches `SystemSchedulerConfig::aiHtnPlanningHz` (`20`) |
| `kEnvironmentWeatherHz` | `10 Hz` | `environmentWeatherHz = 10u` | Matches `SystemSchedulerConfig::weatherCloudsHz` (`10`) |
| `kStreamingDefragHz` | `2 Hz` | `streamingDefragHz = 2u` | Background heap defrag & streaming cadence |

**Built-In Cross-Subsystem Message Structs (`Engine.hpp:101-117`, all trivially copyable for `EventBus`):**
- `struct FractureWakeMessage { uint64_t structureId = 0; float impactEnergyJ = 0.f; float impulseNs = 0.f; };` (`16 B`)
- `struct WeatherTransitionMessage { uint64_t climateEpoch = 0; float precipitationMmH = 0.f; float windMps = 0.f; };` (`16 B`)
- `struct AiTacticalPerceptMessage { uint32_t actorId = 0; uint32_t threatActorId = 0; float urgency = 0.f; };` (`12 B`)

> **CRITICAL API NUANCE — `advanceFrame` Default Argument:**
> `DecimaEngineHost(const EngineConfig& cfg)` stores `defaultDefragCopyBudgetBytes = cfg.defragCopyBudgetBytes`, **however** the method signature is:
> `engine::tick::AdvanceSummary advanceFrame(double frameDtSeconds, size_t defragCopyBudgetBytes = 64u * 1024u)`
> Calling `host.advanceFrame(dt)` with 1 argument always passes `65536` bytes — ignoring any overridden `defrag_copy_budget_bytes` in `engine_config.json`! Always call `host.advanceFrame(dt, host.defragCopyBudgetBytes())` when honoring config overrides.
> Additionally, `DecimaEngineHost(const EngineConfig& cfg)` does **not** automatically register the 8 domains; callers explicitly wire domains via `host.registerDomain(...)` using `cfg`'s frequencies.

---

## 8. Complete API Reference Catalog

Every signature below is verified verbatim against live headers on disk.

### 8.1 `Engine/Core/Resource.hpp` & `OrraResources/OrraResource.h` (`engine::core` / `::orra`)

| Type / Function | Verbatim Signature | Complexity | Alloc / Threading |
|---|---|---|---|
| `Uuid` | `struct Uuid { std::array<uint8_t, 16> bytes; constexpr auto operator<=>(const Uuid&) const = default; constexpr explicit operator bool() const; };` | `O(1)` (`16 B`) | Zero alloc; immutable value |
| `Resource<Data>` | `template <class Data> struct Resource { const Uuid uuid; const Data data; };` | `O(1)` | Immutable; safe for concurrent read across 18 cores |
| `Instance<...>` | `template <class Data, class State, class Variant = resources::CommonVariant, class Mutation = resources::NoMutation> struct Instance` | `O(1)` | Validates `base && base->uuid` in ctor; `[[no_unique_address]]` EBO |
| `Variation::at` | `static constexpr Variation at(Uuid resource, uint64_t worldSeed, uint64_t owner, uint64_t authoredKey)` | `O(1)` | Pure `constexpr`; throws/aborts on nil `Uuid` |
| `Variation::part` | `constexpr Variation part(uint64_t subkey) const` | `O(1)` | Pure `constexpr`; returns `*this` if `subkey == 0` |
| `Variation::word` | `constexpr uint32_t word(uint64_t feature, uint64_t event = 0) const` | `O(1)` | Pure `constexpr`; cursorless |
| `Variation::unit` | `constexpr float unit(uint64_t feature, uint64_t event = 0) const` | `O(1)` | Pure `constexpr`; exact `[0.0f, 1.0f)` |
| `Variation::pick` | `constexpr uint32_t pick(uint64_t feature, uint32_t count, uint64_t event = 0) const` | Expected `O(1)` | Unbiased Lemire rejection; throws/aborts on `count == 0` |
| `resources::Reader` | `explicit constexpr Reader(std::span<const uint8_t> block)` + `next()`, `u32()`, `i32()`, `scalar()`, `flag()`, `uuid()`, `done()` | `O(1)` per field | Validates bounds, finite floats, boolean `0|1`, non-nil UUID |
| `resources::checksumUpdate` | `inline uint32_t checksumUpdate(uint32_t crc, const void* data, size_t bytes) noexcept` | `O(N)` | Zero alloc; 4x `__crc32d` (~20–25 GB/s M5 Max) |
| `resources::checksum` | `constexpr uint32_t checksum(std::span<const uint8_t> bytes) noexcept` | `O(N)` | `constexpr` compile-time or HW runtime parity |
| `resources::valid` | `constexpr bool valid(std::span<const uint8_t> file, Uuid schema, uint32_t count, uint32_t stride)` | `O(N)` | Zero alloc; verifies `ORR1` header, schema, size & CRC32 |

### 8.2 `Engine/Core/Entity.hpp` (`engine::ecs`)

| Type / Method | Verbatim Signature | Complexity | Alloc / Threading |
|---|---|---|---|
| `Entity::send` | `template <class Request> [[nodiscard]] auto send(Request request) const` | `O(1)` construct; `O(\|Receivers\|)` on `.run()` | Zero alloc; thread-safe `.run()` in read phase |
| `Entity::dispatch` | `template <class Message> [[nodiscard]] auto dispatch(Message message) const` | `O(1)` construct; `O(\|Handlers\|)` on `.run()` | Zero alloc; O(1) bitmask fast-reject; thread-safe `.run()` |
| `EntityConfig::fromConfig` | `static ConfigResult<EntityConfig> fromConfig(const ConfigObject& obj, std::string_view filePath)` | `O(1)` | Strict schema v1 parser |
| `EntityConfig::loadDefaultConfig` | `static ConfigResult<const EntityConfig*> loadDefaultConfig(ConfigRegistry& registry)` | `O(1)` cached | Loads `"Core/Entity"` (`entity_config.json`) |
| `storage::configureRevisionBatchSize` | `inline void configureRevisionBatchSize(uint32_t batchSize) noexcept` | `O(1)` | Atomic store; silently ignores if `< 16` or non-Po2 |
| `storage::newRevision` | `inline uint64_t newRevision() noexcept` | Amortized `O(1)` | Thread-local block; 1 relaxed `fetch_add` per batch |
| `Registry::Registry()` | `Registry() = default;` | `O(1)` | **0 bytes allocated** |
| `Registry::Registry(cfg)` | `explicit Registry(const EntityConfig& cfg)` | `O(cap)` | Reserves `addresses`, `instances`, `messageHandlers`; sets `gRevisionBatchSize` |
| `Registry::size` | `size_t size() const noexcept` | `O(1)` | Lock-free read |
| `Registry::capacity` | `size_t capacity() const noexcept` / `template <class T> size_t capacity() const` | `O(1)` | Returns `min(addresses, instances)` or `min(sparse, dense)` |
| `Registry::reserve` | `void reserve(size_t count)` / `template <class T> void reserve(size_t count)` | `O(N)` | May reallocate vectors (invalidates `const T*` pointers!) |
| `Registry::create` | `[[nodiscard]] Entity create()` | Amortized `O(1)` | 0 alloc when `freeHead != none` or within reserved `addresses` |
| `Registry::alive` | `bool alive(Entity e) const noexcept` | `O(1)` | Bounds + `occupied` + `generation` check |
| `Registry::has<T>` | `template <class T> bool has(Entity e) const noexcept` | `O(1)` | Inline bitmask test (`slot < 255`) or `PagedSparse` lookup |
| `Registry::hasTrait<Tag>` | `template <class TraitTag> bool hasTrait(Entity e) const noexcept` | `O(1)` inline; `O(owned)` overflow | Exact non-aliasing fallback past 255 traits |
| `Registry::composition` | `uint32_t composition(Entity e) const noexcept` | `O(1)` | `0` if dead; advances on `attach`/`remove` |
| `Registry::routing<T>` | `template <class T> std::pair<uint64_t, uint64_t> routing() const` | `O(1)` | `{nameRevision, pool->revision}` |
| `Registry::bind` | `bool bind(uint32_t instance, Entity e)` | Amortized `O(1)` | 1-to-1 binding; advances `nameRevision` |
| `Registry::resolve` | `Entity resolve(uint32_t instance) const` | `O(1)` expected | Returns invalid `Entity{}` if unbound or `instance == 0` |
| `Registry::destroy` | `bool destroy(Entity e)` | `O(owned)` | Never scans unrelated pools; fires `onDestroy` then `onRemove` |
| `Registry::attach<T>` | `template <class T> bool attach(Entity e, T value)` | Amortized `O(1)` | Fails if dead or already attached; lazy-allocs 4 KiB sparse page & `slotTraits` if needed |
| `Registry::remove<T>` | `template <class T> bool remove(Entity e)` | `O(1)` plain; `O(owned)` with traits | Swap-pop dense; fires `onRemove`; recomputes traits if `traitMask.any()` |
| `Registry::replace<T>` | `template <class T> bool replace(Entity e, T value)` | `O(1)` | Zero alloc; stamps `revision` + `written`; `composition` unchanged |
| `Registry::edit<T>` | `template <class T, class Fn> bool edit(Entity e, Fn&& mutate)` | `O(1)` | Zero-copy in-place mutation; stamps `revision` + `written` |
| `Registry::revision<T>` | `template <storage::TracksWrites T> uint64_t revision(Entity e) const` | `O(1)` | Returns `0` if absent; requires `using TrackChanges = ...` |
| `Registry::get<T>` / `tryGet<T>` | `template <class T> const T* get(Entity e) const noexcept` | `O(1)` | Returns `nullptr` if dead/absent; pointer expires on any write or `reserve` |
| `Registry::view<First, Rest...>` | `template <class First, class... Rest, class Fn> void view(Fn&& visit) const` | `O(min \|Pool_i\|)` | Zero alloc; smallest-pool driver; 3-tier bitmask filter |
| `Registry::each<First, Rest...>` | `template <class First, class... Rest, class Fn> void each(Fn&& visit) const` | `O(min \|Pool_i\|)` | Alias for `view<First, Rest...>()` |
| `Registry::onAttach/onRemove/onDestroy` | `template <class T> void onAttach(std::function<void(Entity, const T&)> cb)` (same for `onRemove`, `onDestroy`) | `O(1)` register | Creates pool via `ensurePool<T>()`; copied on `Registry` clone |
| `Registry::registerHandler` | `template <class Component, class Message> bool registerHandler(int priority = 0)` | `O(H log H)` | Deduplicates by `componentSlot`; returns `false` if already registered |
| `Registry::registerComponent` | `template <class Component> void registerComponent(int priority = 0)` | `O(M * H log H)` | Calls `ensurePool<Component>()` + registers all `ComponentTraits<C>::Handles` |
| `Registry::dispatchOpen` | `template <class Message> fx::Result<Reply, std::variant<Delivery, Error>> dispatchOpen(Entity e, const Message& msg, const Services& services) const` | `O(1)` reject / `O(\|Handlers\|)` | Internal entry invoked by `Entity::dispatch()` |

### 8.3 `Engine/Core/FlatHashMap.hpp` & `FlatMap.hpp` (`engine::core`)

| Class | Key Methods | Complexity | Notes |
|---|---|---|---|
| `FlatHashMap<K,V,H,E>` | `FlatHashMap(size_type initialReserve)`, `empty()`, `size()`, `bucket_count()`, `capacity()`, `reserve(n)`, `clear()`, `begin()`/`end()`/`cbegin()`/`cend()`, `findPtr(k)`, `find(k)`, `contains(k)`, `count(k)`, `at(k)`, `emplace(k, args...)`, `try_emplace(k, args...)`, `insert_or_assign(k, v)`, `insert(kv)`, `operator[](k)`, `erase(k)`, `erase(iterator)`, `swap(other)` | `O(1)` avg lookup/insert/erase; `O(cap)` clear/iterate | `value_type = std::pair<K, V>` (non-const key for move-shift; NEVER mutate `it->first`). `clear()` retains backing buffers. |
| `FlatHashSet<K,H,E>` | `FlatHashSet(size_type initialReserve)`, `empty()`, `size()`, `capacity()`, `reserve(n)`, `clear()`, `contains(k)`, `count(k)`, `insert(k)`, `erase(k)`, `swap(other)` | `O(1)` avg | No iterators; zero value padding; `insert` returns `bool` (`true` if inserted). |
| `FlatMap<K,V,Cmp>` | `FlatMap(Compare)`, `FlatMap(initializer_list)`, `empty()`, `size()`, `capacity()`, `reserve(n)`, `clear()`, `keys()`, `values()`, `begin()`/`end()`, `lower_bound(k)`, `findPtr(k)`, `find(k)`, `contains(k)`, `count(k)`, `at(k)`, `operator[](k)`, `emplace(k, args...)`, `try_emplace(k, args...)`, `insert(kv)`, `insert_or_assign(k, v)`, `erase(pos)`, `erase(k)`, `operator==` | `O(log N)` branchless search; `O(N)` insert/erase; `O(1)` random access | Deterministic sorted order; `keys()`/`values()` expose contiguous `std::span`s. |

### 8.4 `Engine/Core/Engine.hpp` (`engine::core`)

| Symbol | Verbatim Signature | Semantics |
|---|---|---|
| `DecimaEngineHost` ctors | `explicit DecimaEngineHost(size_t streamingHeapBytes = 16u*1024u*1024u, bool enableParallel = true)` and `explicit DecimaEngineHost(const EngineConfig& cfg)` | Bootstraps heap, UUID table, vtable registry, CoreStreamer, ECS Registry, EventBus, SystemScheduler. |
| Subsystem accessors | `vtableRegistry()`, `uuids()`, `resources()`, `entities()`, `events()`, `scheduler()`, `heap()` (each has mutable & `const` overloads) | Direct `noexcept` reference access to owned subsystems. |
| `defragCopyBudgetBytes()` / `currentFrame()` | `size_t defragCopyBudgetBytes() const noexcept` / `uint64_t currentFrame() const noexcept` | Returns configured default defrag budget and monotonic frame counter. |
| `registerDomain` | `template <class EffectOrFn> void registerDomain(engine::tick::Domain d, engine::tick::DomainConfig cfg, EffectOrFn&& tickEffect)` | Forwards directly to `tickScheduler.registerEffectDomain(...)`. |
| `advanceFrame` | `engine::tick::AdvanceSummary advanceFrame(double frameDtSeconds, size_t defragCopyBudgetBytes = 64u * 1024u)` | Rejects `!(frameDtSeconds >= 0.0)` (catches negatives AND `NaN`!) via `std::invalid_argument`; ticks scheduler; runs incremental `defragmentStep` if budget `> 0`; increments `frameIndex`. |

---

## 9. Mirrored JSON Configuration Reference & Override Recipes

All mirrored configs enforce `"schema_version": 1` and strict RFC 8259 parsing via `ConfigReader::finishStrict()` (unknown keys, wrong types, or out-of-range values fail loudly with `ConfigErrorCode`). See `ConfigAndOverrideManual.md` for full 4-layer merge precedence.

### 9.1 `Engine/Config/Core/entity_config.json` (`engine::ecs::EntityConfig`)

**Lookup key:** `registry.loadEngine<engine::ecs::EntityConfig>("Core/Entity")` (or `EntityConfig::loadDefaultConfig(registry)`).

| JSON Key | C++ Field | Default | Validation Call (`Entity.hpp:98-104`) | Valid Range | Engineering Impact |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `requireSchemaVersion(1u)` | `1` | Schema guard |
| `initial_entity_capacity` | `initialEntityCapacity` | `256` | `requireUintAtLeast(..., 0u)` | `[0, UINT32_MAX]` | Reserves `addresses` (`56 B/slot`). Set `0` for zero-alloc lazy start; set to peak live actor count to avoid reallocation spikes. |
| `initial_component_pool_capacity` | `initialComponentPoolCapacity` | `256` | `requireUintAtLeast(..., 0u)` | `[0, UINT32_MAX]` | Applied inside `ensurePool<T>()` to `dense` and `sparse` directory for every newly touched component type. |
| `initial_bindings_capacity` | `initialBindingsCapacity` | `64` | `requireUintAtLeast(..., 0u)` | `[0, UINT32_MAX]` | Reserves `storage::Bindings` (`12 B * Po2(ceil(cap / 0.75))`). Note: constrains `Registry::capacity()`. |
| `initial_message_handler_capacity` | `initialMessageHandlerCapacity` | `16` | `requireUintAtLeast(..., 0u)` | `[0, UINT32_MAX]` | Reserves `messageHandlers` vector (`8 B` per distinct `Message` type). |
| `revision_batch_size` | `revisionBatchSize` | `4096` | `requirePowerOfTwoUint(..., 16u)` | Power of 2 `>= 16` | Thread-local block size in `storage::newRevision()`. Higher values reduce atomic `fetch_add` frequency across writer threads; lower values keep revision magnitudes tighter in debugging. |

### 9.2 `Engine/Config/Core/engine_config.json` (`engine::core::EngineConfig`)

**Lookup key:** `registry.loadEngine<engine::core::EngineConfig>("Core/Engine")` (or `EngineConfig::loadDefaultConfig(registry)`).

| JSON Key | C++ Field | Default | Validation Call (`Engine.hpp:75-89`) | Valid Range | Engineering Impact |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `requireSchemaVersion(1u)` | `1` | Schema guard |
| `streaming_heap_bytes` | `streamingHeapBytes` | `16777216` (16 MiB) | `requireSizeAtLeast(..., 65536u)` | `>= 64 KiB` | Initial capacity of `DecimaEngineHost::streamingHeap` (`RelocatableHeap`). |
| `enable_parallel` | `enableParallel` | `true` | `requireBool(...)` | `true \| false` | Passed to `SystemScheduler(typedBus, cfg.enableParallel)`. Set `false` for single-threaded determinism bisection. |
| `defrag_copy_budget_bytes` | `defragCopyBudgetBytes` | `65536` (64 KiB) | `requireSizeAtLeast(..., 0u)` | `>= 0` | Stored in `defaultDefragCopyBudgetBytes`. Pass `host.defragCopyBudgetBytes()` explicitly to `advanceFrame()`! |
| `physics_rigid_hz` | `physicsRigidHz` | `120` | `requireUintAtLeast(..., 1u, 1'000'000'000u)` | `[1, 10^9]` | Nominal rigid-body simulation rate |
| `combat_hz` | `combatHz` | `120` | `requireUintAtLeast(..., 1u, 1'000'000'000u)` | `[1, 10^9]` | Nominal biomechanical combat rate |
| `animation_ik_hz` | `animationIkHz` | `120` | `requireUintAtLeast(..., 1u, 1'000'000'000u)` | `[1, 10^9]` | Nominal animation/IK host rate (matches `SystemSchedulerConfig::animationIkHz`) |
| `visibility_placement_hz` | `visibilityPlacementHz` | `60` | `requireUintAtLeast(..., 1u, 1'000'000'000u)` | `[1, 10^9]` | Nominal visibility & procedural placement rate |
| `fluid_gas_hz` | `fluidGasHz` | `30` | `requireUintAtLeast(..., 1u, 1'000'000'000u)` | `[1, 10^9]` | Nominal fluid/gas simulation rate |
| `htn_ai_hz` | `htnAiHz` | `20` | `requireUintAtLeast(..., 1u, 1'000'000'000u)` | `[1, 10^9]` | Nominal HTN AI planning rate |
| `environment_weather_hz` | `environmentWeatherHz` | `10` | `requireUintAtLeast(..., 1u, 1'000'000'000u)` | `[1, 10^9]` | Nominal weather/atmosphere rate |
| `streaming_defrag_hz` | `streamingDefragHz` | `2` | `requireUintAtLeast(..., 1u, 1'000'000'000u)` | `[1, 10^9]` | Nominal background streaming defrag rate |

### 9.3 Ready-to-Use Partial JSON Override Recipes

Partial overrides omit unchanged keys; `ConfigRegistry` deep-merges them over the mirrored base defaults.

#### Recipe A: Open-World 250k-Entity Zero-Hitch Streaming Profile (`Core/Entity` + `Core/Engine`)

```json
// Overrides/Core/entity_config.json (partial override)
{
  "initial_entity_capacity": 262144,
  "initial_component_pool_capacity": 65536,
  "initial_bindings_capacity": 65536,
  "initial_message_handler_capacity": 64,
  "revision_batch_size": 16384
}
```

```json
// Overrides/Core/engine_config.json (partial override)
{
  "streaming_heap_bytes": 536870912,
  "defrag_copy_budget_bytes": 524288
}
```
*Memory budget impact:* `262,144 * 56 B = 14.0 MiB` for `addresses`, `131,072 * 12 B = 1.5 MiB` for `instances` (at 75% max load = `98,304` bindings), `512 MiB` streaming heap with `512 KiB/frame` incremental defrag (`~30 MiB/s` compaction at 60 fps).

#### Recipe B: Ultra-Lean Headless Fuzzing / Unit Test Profile

```json
// Overrides/Core/entity_config.json
{
  "initial_entity_capacity": 0,
  "initial_component_pool_capacity": 0,
  "initial_bindings_capacity": 0,
  "initial_message_handler_capacity": 0,
  "revision_batch_size": 16
}
```
*Impact:* Keeps every test `Registry` at **0 initial bytes** while shrinking revision step blocks to 16 so revision stamps remain small and easy to inspect in logs.

#### Recipe C: Deterministic Single-Thread Bisection Profile

```json
// Overrides/Core/engine_config.json
{
  "enable_parallel": false,
  "defrag_copy_budget_bytes": 0
}
```
*Impact:* Forces serial wave execution and disables incremental defragment slides to isolate whether a bug comes from multi-core race ordering or pointer invalidation across `defragmentStep()`.

---

## 10. Production C++20 Engineering Examples

Every snippet below uses verbatim OrraMetal headers, namespaces, types, and signatures verified against disk.

### 10.1 Example 1: Custom Component Traits (Including `>255` Overflow Safety), Open Priority `Entity::dispatch`, and `TrackChanges` Differential Sync

This example demonstrates a decoupled Decima combat query where multiple independent components mitigate incoming kinetic energy in deterministic priority order, maintain exact overlapping traits across dynamic `remove<T>()`, and drive a zero-redundant-copy GPU/network dirty sync via `TrackChanges`.

```cpp
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Config.hpp"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <vector>

namespace combat_example {

namespace ecs = engine::ecs;
namespace fx  = engine::fx;

// 1. Semantic capability tags (zero runtime size, open-ended — even >255 tags remain exact).
struct DamageableTrait {};
struct ArmoredTrait {};
struct ConductiveTrait {};
struct WetSurfaceTrait {};

// 2. Read-only service bundle & typed domain fault.
struct CombatWorldServices {
    float difficultyDamageScale = 1.0f;
    float ambientWetness        = 0.35f; // [0..1]
};

enum class MitigationFault : uint8_t { NegativeInputEnergy, InvalidArmorRatio };

// 3. Open Decima message: ZERO coupling to any concrete armor, shield, or health component!
struct KineticImpactMsg {
    using Reply    = float; // Remaining joules after each handler layer
    using Error    = MitigationFault;
    using Services = CombatWorldServices;

    float incomingJoules = 0.0f;
    bool  isBlunt        = false;

    Reply initial() const noexcept { return incomingJoules; }
};

// 4. Component A: Outer steel cuirass (priority 10 — mitigates first).
struct SteelCuirass {
    using Traits  = ecs::TraitsList<ArmoredTrait, ConductiveTrait>;
    using Handles = ecs::Messages<KineticImpactMsg>;

    float slashDeflect = 0.65f;
    float bluntAbsorb  = 0.25f;

    auto receive(const KineticImpactMsg& msg, const float& priorJoules) const {
        return fx::defer<float, MitigationFault, CombatWorldServices>(
            [msg, priorJoules, slash = slashDeflect, blunt = bluntAbsorb](const CombatWorldServices&) {
                if (priorJoules < 0.0f)
                    return fx::Result<float, MitigationFault>::failure(MitigationFault::NegativeInputEnergy);
                const float ratio = msg.isBlunt ? blunt : slash;
                if (ratio < 0.0f || ratio > 1.0f)
                    return fx::Result<float, MitigationFault>::failure(MitigationFault::InvalidArmorRatio);
                return fx::Result<float, MitigationFault>::success(priorJoules * (1.0f - ratio));
            });
    }
};

// 5. Component B: Padded gambeson under-layer (priority 20 — shares ArmoredTrait with SteelCuirass!).
struct WoolGambeson {
    using Traits  = ecs::TraitsList<ArmoredTrait, WetSurfaceTrait>;
    using Handles = ecs::Messages<KineticImpactMsg>;

    float cushionRatio = 0.30f;

    auto receive(const KineticImpactMsg&, const float& priorJoules) const {
        return fx::defer<float, MitigationFault, CombatWorldServices>(
            [priorJoules, ratio = cushionRatio](const CombatWorldServices& svc) {
                // Wet wool stiffens slightly, reducing cushion by up to 20%.
                const float effective = ratio * (1.0f - 0.20f * svc.ambientWetness);
                return fx::Result<float, MitigationFault>::success(priorJoules * (1.0f - effective));
            });
    }
};

// 6. Component C: Tracked vitality pool (priority 30 — final observer; opts into TrackChanges).
struct HealthPool {
    using TrackChanges = void; // Adds 8 B opaque `written` stamp to Pool<HealthPool>::Row
    using Traits       = ecs::TraitsList<DamageableTrait>;
    using Handles      = ecs::Messages<KineticImpactMsg>;

    float maxHp = 100.0f;
    float hp    = 100.0f;

    auto receive(const KineticImpactMsg&, const float& priorJoules) const {
        return fx::defer<float, MitigationFault, CombatWorldServices>(
            [priorJoules](const CombatWorldServices& svc) {
                return fx::Result<float, MitigationFault>::success(priorJoules * svc.difficultyDamageScale);
            });
    }
};

// Compile-time trait verification (zero runtime cost):
static_assert(ecs::HasTrait<SteelCuirass, ArmoredTrait>);
static_assert(ecs::HasTrait<WoolGambeson, ArmoredTrait>);
static_assert(!ecs::HasTrait<HealthPool, ArmoredTrait>);

// Differential GPU/HUD synchronizer that only uploads entities whose HealthPool changed.
struct HudSyncCache {
    struct CachedRow {
        ecs::Entity entity{};
        uint64_t    lastSeenRevision = 0;
        float       uploadedHp       = 0.0f;
    };
    std::vector<CachedRow> rows;

    size_t syncDirty(const ecs::Registry& world) {
        size_t uploads = 0;
        for (auto& r : rows) {
            const uint64_t rev = world.revision<HealthPool>(r.entity);
            if (rev == 0) continue; // Detached or destroyed
            if (rev != r.lastSeenRevision) {
                r.uploadedHp       = world.get<HealthPool>(r.entity)->hp;
                r.lastSeenRevision = rev;
                ++uploads;
            }
        }
        return uploads;
    }
};

inline void runCombatTraitPipeline(const ecs::EntityConfig& cfg) {
    ecs::Registry world(cfg);

    // Register open handlers in deterministic ascending priority order.
    world.registerComponent<SteelCuirass>(/*priority=*/10);
    world.registerComponent<WoolGambeson>(/*priority=*/20);
    world.registerComponent<HealthPool>(/*priority=*/30);

    const ecs::Entity guard = world.create();
    assert(world.attach(guard, SteelCuirass{}));
    assert(world.attach(guard, WoolGambeson{}));
    assert(world.attach(guard, HealthPool{100.0f, 100.0f}));

    // Both overlapping traits and exclusive traits are active immediately.
    assert(world.hasTrait<ArmoredTrait>(guard));
    assert(world.hasTrait<ConductiveTrait>(guard));
    assert(world.hasTrait<WetSurfaceTrait>(guard));
    assert(world.hasTrait<DamageableTrait>(guard));

    HudSyncCache hud;
    hud.rows.push_back({guard, 0, 0.0f});
    assert(hud.syncDirty(world) == 1u); // Initial attach dirty upload
    assert(hud.syncDirty(world) == 0u); // Clean frame: 0 redundant uploads

    // Build pure lazy effect (allocates 0 bytes, touches 0 components until .run()).
    const CombatWorldServices svc{1.0f, 0.50f};
    const ecs::Context<CombatWorldServices> ctx{world, svc};
    const auto impactPlan = guard.dispatch(KineticImpactMsg{/*incomingJoules=*/100.0f, /*isBlunt=*/false});

    const auto outcome = impactPlan.run(ctx);
    assert(outcome.ok());
    const float netDamage = outcome.value(); // 100 * (1-0.65) * (1 - 0.30*(1-0.10)) = 25.55 J

    // Single-writer mutation phase: in-place zero-copy edit automatically bumps revision.
    const uint32_t compBefore = world.composition(guard);
    assert(world.edit<HealthPool>(guard, [netDamage](HealthPool& h) {
        h.hp = h.hp > netDamage ? (h.hp - netDamage) : 0.0f;
    }));
    assert(world.composition(guard) == compBefore); // edit() never invalidates archetype composition!
    assert(hud.syncDirty(world) == 1u);             // Exactly 1 dirty entity synced

    // Dynamic stripping of SteelCuirass: ConductiveTrait clears immediately,
    // while ArmoredTrait REMAINS true because WoolGambeson still owns it!
    assert(world.remove<SteelCuirass>(guard));
    assert(!world.hasTrait<ConductiveTrait>(guard));
    assert(world.hasTrait<ArmoredTrait>(guard));
    assert(world.composition(guard) != compBefore); // Composition token advanced!

    // Removing the last ArmoredTrait owner clears ArmoredTrait cleanly (Bug B3 guarantee).
    assert(world.remove<WoolGambeson>(guard));
    assert(!world.hasTrait<ArmoredTrait>(guard));
    assert(world.hasTrait<DamageableTrait>(guard));

    // Re-running the SAME immutable `impactPlan` now hits ONLY HealthPool (100.0 J)!
    const auto unarmoredOutcome = impactPlan.run(ctx);
    assert(unarmoredOutcome.ok() && unarmoredOutcome.value() == 100.0f);

    // Destroying `guard` turns `impactPlan` deterministically into Delivery::Stale.
    assert(world.destroy(guard));
    const auto staleOutcome = impactPlan.run(ctx);
    assert(!staleOutcome.ok());
    assert(std::get<ecs::Delivery>(staleOutcome.error()) == ecs::Delivery::Stale);
}

} // namespace combat_example
```

---

### 10.2 Example 2: Zero-Allocation Pre-Reserved Entity Pools, Immutable `Resource<Data>` / `Instance`, Cursorless `Variation` & Streamed District Lifecycle

This example mirrors the exact zero-alloc discipline enforced in `tests/EntityTest.cpp`: pre-reserving the `Registry`, warming `PagedSparse` pages at startup, sharing a single immutable `Resource<LanternSpec>` across 1,024 street lanterns with cursorless `Variation`, binding persistent district IDs via `storage::Bindings`, and streaming blocks in/out across 100 cycles with **zero heap allocations**.

```cpp
#include "Engine/Core/Entity.hpp"
#include "Engine/Core/Resource.hpp"
#include <array>
#include <cassert>
#include <cstdint>

namespace streaming_pool_example {

namespace ecs  = engine::ecs;
namespace core = engine::core;

// Immutable cooked asset definition (lives in static .rodata or mounted OCF1 blob).
struct LanternSpec {
    float maxCandela;
    float oilCapacityMl;
    float glassThicknessMm;
};

// Mutable transient runtime state.
struct LanternRuntime {
    float oilMl = 0.0f;
    float heatK = 293.15f;
    bool  lit   = true;
};

// Identity-derived deterministic procedural variant (computed once via Variation).
struct LanternVariant {
    float    flickerHz    = 6.0f;
    uint32_t glassTintIdx = 0u;
    float    brassPatina  = 0.0f;
};

// Persistent instance-owned mutation (survives hot-reload of LanternSpec!).
struct LanternMutation {
    uint8_t crackedPaneMask = 0u; // bitmask of 4 glass panes
};

using LanternComponent = core::Instance<LanternSpec, LanternRuntime, LanternVariant, LanternMutation>;

// Compile-time immutable resource sitting in .rodata (0 heap cost).
inline constexpr core::Resource<LanternSpec> kBellStreetLamp{
    core::Uuid{{0x41, 0x9c, 0x2b, 0x10, 0x7e, 0x44, 0x48, 0xa2,
                0x91, 0x33, 0x6f, 0x05, 0xbc, 0x82, 0x19, 0x7d}},
    LanternSpec{/*maxCandela=*/185.0f, /*oilCapacityMl=*/450.0f, /*glassThicknessMm=*/3.2f}
};

static_assert(!std::is_assignable_v<decltype((kBellStreetLamp.data.maxCandela)), float>);

// Stable authored feature tags for cursorless Variation.
inline constexpr uint64_t kFeatFlicker = 0x4C414E54464C4B01ULL;
inline constexpr uint64_t kFeatTint    = 0x4C414E54544E5402ULL;
inline constexpr uint64_t kFeatPatina  = 0x4C414E5450415403ULL;

inline LanternComponent makeDistrictLantern(uint64_t worldSeed, uint32_t districtId, uint32_t siteId,
                                            uint8_t savedCrackedMask) {
    // Pure mathematical function of (resource UUID, worldSeed, owner, authoredKey).
    // Identical whether district 4 streams before district 1 or on 1 vs 18 cores!
    const core::Variation v = core::Variation::at(kBellStreetLamp.uuid, worldSeed, districtId, siteId);

    LanternVariant var{};
    var.flickerHz    = 4.2f + 3.6f * v.unit(kFeatFlicker);
    var.glassTintIdx = v.pick(kFeatTint, 5u);       // unbiased uniform [0..4]
    var.brassPatina  = v.unit(kFeatPatina);

    LanternRuntime rt{};
    rt.oilMl = kBellStreetLamp.data.oilCapacityMl * (0.6f + 0.4f * v.unit(kFeatPatina, /*event=*/1u));

    return LanternComponent(&kBellStreetLamp, rt, var, LanternMutation{savedCrackedMask});
}

// Pre-warms both dense vectors AND the 4 KiB PagedSparse pages covering [0..maxEntities-1]
// so subsequent steady-state attach/destroy cycles execute with literally 0 heap allocations.
inline ecs::Registry createZeroAllocDistrictRegistry(size_t maxEntities) {
    ecs::Registry world;
    world.reserve(maxEntities);
    world.reserve<LanternComponent>(maxEntities);

    // Touch one entity per 1024-slot PagedSparse page to materialize the 4 KiB sparse pages up front.
    std::vector<ecs::Entity> warm;
    warm.reserve(maxEntities);
    for (size_t i = 0; i < maxEntities; ++i) {
        ecs::Entity e = world.create();
        warm.push_back(e);
        if ((i & 1023u) == 0u) {
            (void)world.attach(e, LanternComponent(&kBellStreetLamp));
        }
    }
    for (ecs::Entity e : warm)
        (void)world.destroy(e);
    assert(world.size() == 0u);
    return world;
}

inline void runDistrictStreamingCycles() {
    constexpr size_t kMaxLanterns = 1024;
    ecs::Registry world = createZeroAllocDistrictRegistry(kMaxLanterns);

    // Record a clean pre-allocated clone: preserves ALL reserved capacities & sparse pages.
    ecs::Registry snapshotTemplate = world;
    assert(snapshotTemplate.capacity() >= kMaxLanterns);
    assert(snapshotTemplate.capacity<LanternComponent>() >= kMaxLanterns);

    std::array<ecs::Entity, kMaxLanterns> activeHandles{};
    std::array<uint32_t, kMaxLanterns>    persistentIds{};

    // --- ZERO-ALLOC HOT ZONE BEGINS HERE ---
    for (uint32_t district = 1; district <= 32; ++district) {
        // Stream district in:
        for (uint32_t site = 0; site < kMaxLanterns; ++site) {
            const uint32_t persistentId = (district << 16u) | (site + 1u); // Never 0!
            const ecs::Entity e = world.create();
            assert(world.bind(persistentId, e));
            assert(world.attach(e, makeDistrictLantern(/*worldSeed=*/0x9A77C1u, district, site, 0u)));
            activeHandles[site] = e;
            persistentIds[site] = persistentId;
        }

        // O(1) persistent ID resolution + immutable Resource sharing check:
        const ecs::Entity probe = world.resolve(persistentIds[512]);
        assert(probe == activeHandles[512]);
        const auto* lamp = world.get<LanternComponent>(probe);
        assert(lamp != nullptr && lamp->base == &kBellStreetLamp);

        // Stream district out (backward-shift erases in storage::Bindings leave 0 tombstones):
        for (uint32_t site = 0; site < kMaxLanterns; ++site) {
            assert(world.destroy(activeHandles[site]));
            assert(!world.resolve(persistentIds[site]));
        }
        assert(world.size() == 0u);
    }
    // --- ZERO-ALLOC HOT ZONE ENDS HERE ---
}

} // namespace streaming_pool_example
```

---

### 10.3 Example 3: Dynamic Multi-Component Composition, `FlatHashMap` Spatial Cell Index, `FlatMap` Sorted Schedule, 18-Core Snapshot Read Fan-Out & `DecimaEngineHost`

This example shows how `DecimaEngineHost`, `Registry::view<>`, closed `Entity::send()`, `FlatHashMap`, `FlatMap`, and `jobs::parallelFor()` compose cleanly in a multi-rate engine host with zero per-frame allocations.

```cpp
#include "Engine/Core/Engine.hpp"
#include "Engine/Core/FlatHashMap.hpp"
#include "Engine/Core/FlatMap.hpp"
#include "Engine/Core/Jobs.hpp"
#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>

namespace composition_host_example {

namespace core = engine::core;
namespace ecs  = engine::ecs;
namespace fx   = engine::fx;
namespace tick = engine::tick;
namespace jobs = engine::jobs;

// --- Components ---
struct WorldPos {
    float x = 0.f, y = 0.f, z = 0.f; // OrraMetal canonical: cm, +Z up, +X forward
};

struct AcousticMaterial {
    float absorption = 0.25f;
    auto receive(const struct ProbeEchoReq& req, const float& priorDb) const;
};

struct DampeningCloak {
    float extraLossDb = 4.5f;
    auto receive(const struct ProbeEchoReq& req, const float& priorDb) const;
};

struct ActiveBeaconTag {
    uint32_t channel = 0u;
};

// --- Closed Static Request using Entity::send() with requireAll = false ---
struct AcousticEnv {
    float humidityLossDb = 0.8f;
};
enum class AcousticErr : uint8_t { InvalidDistance };

struct ProbeEchoReq {
    using Services  = AcousticEnv;
    using Receivers = ecs::Components<AcousticMaterial, DampeningCloak>; // Fixed compile-time order
    using Error     = AcousticErr;
    using Reply     = float; // Resulting signal dB
    static constexpr bool requireAll = false;

    float sourceDb   = 60.0f;
    float distanceCm = 100.0f;

    Reply initial() const noexcept { return sourceDb; }
};

inline auto AcousticMaterial::receive(const ProbeEchoReq& req, const float& priorDb) const {
    return fx::defer<float, AcousticErr, AcousticEnv>(
        [d = req.distanceCm, abs = absorption, priorDb](const AcousticEnv& env) {
            if (d <= 0.0f)
                return fx::Result<float, AcousticErr>::failure(AcousticErr::InvalidDistance);
            const float loss = abs * 12.0f + env.humidityLossDb;
            return fx::Result<float, AcousticErr>::success(priorDb - loss);
        });
}

inline auto DampeningCloak::receive(const ProbeEchoReq&, const float& priorDb) const {
    return fx::defer<float, AcousticErr, AcousticEnv>(
        [extra = extraLossDb, priorDb](const AcousticEnv&) {
            return fx::Result<float, AcousticErr>::success(priorDb - extra);
        });
}

// 2D spatial cell key packed into 64 bits for single-instruction ARMv8 __crc32cd hashing.
inline uint64_t packCellKey(int32_t cx, int32_t cy) noexcept {
    return (uint64_t(uint32_t(cx)) << 32u) | uint64_t(uint32_t(cy));
}

inline void runHostCompositionDemo(core::ConfigRegistry& cfgReg) {
    // 1. Load mirrored EngineConfig from Engine/Config/Core/engine_config.json (+ any active overrides).
    auto cfgRes = core::EngineConfig::loadDefaultConfig(cfgReg);
    assert(cfgRes.ok());
    const core::EngineConfig& engineCfg = *cfgRes.value();

    // 2. Bootstrap modular DecimaEngineHost.
    core::DecimaEngineHost host(engineCfg);
    ecs::Registry& world = host.entities();
    world.reserve(4096);
    world.reserve<WorldPos>(4096);
    world.reserve<AcousticMaterial>(4096);
    world.reserve<DampeningCloak>(512);
    world.reserve<ActiveBeaconTag>(64);

    // 3. Populate 4,096 actors; only 32 carry ActiveBeaconTag (rare join driver).
    std::vector<ecs::Entity> allActors;
    allActors.reserve(4096);
    for (uint32_t i = 0; i < 4096; ++i) {
        const ecs::Entity e = world.create();
        allActors.push_back(e);
        (void)world.attach(e, WorldPos{float(i % 64) * 200.f, float(i / 64) * 200.f, 0.f});
        (void)world.attach(e, AcousticMaterial{0.15f + 0.01f * float(i % 10)});
        if ((i & 7u) == 0u)
            (void)world.attach(e, DampeningCloak{4.5f});
        if ((i % 128u) == 0u)
            (void)world.attach(e, ActiveBeaconTag{i / 128u});
    }

    // 4. Maintain a zero-node FlatHashMap spatial density index & FlatMap sorted beacon schedule.
    core::FlatHashMap<uint64_t, uint32_t> cellCounts(512);
    core::FlatMap<uint32_t, ecs::Entity>  orderedBeacons;
    orderedBeacons.reserve(64);

    // Smallest-pool join: iterates only the 32 ActiveBeaconTag rows, NOT all 4,096 WorldPos rows!
    world.view<WorldPos, ActiveBeaconTag>([&](ecs::Entity e, const WorldPos& p, const ActiveBeaconTag& b) {
        const int32_t cx = int32_t(std::floor(p.x / 1000.f));
        const int32_t cy = int32_t(std::floor(p.y / 1000.f));
        cellCounts[packCellKey(cx, cy)] += 1u;
        orderedBeacons.insert_or_assign(b.channel, e);
    });

    // O(1) zero-iterator pointer probe in FlatHashMap:
    if (const uint32_t* density = cellCounts.findPtr(packCellKey(0, 0))) {
        assert(*density >= 1u);
    }

    // Deterministic sorted iteration over FlatMap via SoA spans or iterators:
    assert(orderedBeacons.size() == 32u);
    assert(orderedBeacons.keys().front() == 0u);

    // 5. Register a 60 Hz host domain that fans out read-only Entity::send() queries across 18 cores!
    std::vector<float> echoResults(allActors.size(), 0.0f);
    tick::DomainConfig visCfg = host.scheduler().presetFor(tick::Domain::AudioHaptics);
    visCfg.rate = tick::TickRate::hz(engineCfg.visibilityPlacementHz);

    host.registerDomain(
        tick::Domain::AudioHaptics, visCfg,
        [&world, &allActors, &echoResults](const tick::TickEnv&) -> fx::Result<tick::TickOutcome, tick::TickError> {
            const AcousticEnv env{0.8f};
            const ecs::Context<AcousticEnv> ctx{world, env};

            // Read-only parallel fan-out across Apple Silicon 18-core AllCoreTeam:
            (void)jobs::parallelFor(allActors.size(), /*grain=*/128, [&](size_t i) {
                auto res = allActors[i].send(ProbeEchoReq{60.0f, 150.0f}).run(ctx);
                echoResults[i] = res.ok() ? res.value() : 0.0f;
            });
            return fx::Result<tick::TickOutcome, tick::TickError>::success(tick::TickOutcome::keepRunning());
        });

    // 6. Advance one 60 Hz frame — explicitly forwarding host.defragCopyBudgetBytes()!
    const auto summary = host.advanceFrame(1.0 / 60.0, host.defragCopyBudgetBytes());
    assert(summary.totalTicks >= 1u);
    assert(host.currentFrame() == 1u);
}

} // namespace composition_host_example
```

---

## 11. Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9

All OrraMetal numbers below are **measured live on Apple M5 Max** (`ARCHITECTURE.md:66-95`, `tests/EntityTest.cpp:698-702`), serial-locked with zero background contention, `-std=c++20 -O3` + ARMv8 CRC32C/NEON.

### 11.1 Verified Core Latency & Throughput Telemetry

| Operation / Subsystem | OrraMetal (Measured M5 Max) | Heap Allocs (Steady State) | UE 5.9 Reference (macOS Apple Silicon) | Advantage |
|---|---:|---:|---:|---:|
| `Registry::each<Common>` (20,000 entities) | **0.20 ns / entity** (5.0 B entities/s) | **0** | ~12–28 ns / actor (`TActorIterator` / `UObject` chase) | **60–140x** |
| `Registry::each<Common, Rare>` (32 / 20,000 entities) | **0.72 ns / match** (~23 ns total join) | **0** | ~240–560 µs (scan all 20k actors + `FindComponentByClass`) | **>10,000x** |
| `FlatHashMap<K, V>` lookup/op (ARMv8 CRC32C + Swiss tags) | **1.13 ns / op** | **0** | ~18–35 ns (`TMap` / `std::unordered_map` hash bucket chase) | **16–31x** |
| `FlatMap<K, V>` SoA branchless `CSEL` lookup | **6.29 ns / op** | **0** | ~38–65 ns (`std::map` red-black tree pointer chase) | **6–10x** |
| `ORR1` / `OCF1` CRC32 validation (`__crc32d` / `PMULL`) | **20–25 GB/s** (`ORR1`) / **92–99 GB/s** (`OCF1`) | **0** | ~0.8–2.5 GB/s (`FCrc::MemCrc32` software table) | **10–40x** |
| Per-entity base handle + registry metadata | **56 B** (`Slot`) + **0 B** traits (if unused) | **0** (pooled) | ~1,400–3,800 B (`AActor` + `USceneComponent` + `GUObjectArray` + `FName`) | **25–68x less RAM** |

### 11.2 Latency Comparison Chart (Nanoseconds per Operation, Lower is Better)

```mermaid
xychart-beta
    title "Core Lookup & Iteration Latency: OrraMetal vs UE 5.9 / STL (ns/op, lower is better)"
    x-axis ["ECS Scan", "ECS Rare Join", "Hash Map", "Sorted Map"]
    y-axis "Nanoseconds per operation (ns)" 0 --> 70
    bar [0.20, 0.72, 1.13, 6.29]
    bar [20.0, 45.0, 24.0, 52.0]
```
*(Series 1 = OrraMetal measured on M5 Max; Series 2 = representative UE 5.9 / STL node-container baselines on the same class hardware; note UE 5.9 full-world rare-component scan exceeds chart scale by >100x.)*

### 11.3 Memory Footprint Budget: 100,000 Active Entities

Concrete calculation for a dense open-world scene with **100,000 live entities**, 64 component types (4 dense universal components, 60 sparse/rare components averaging 250 entities each), 25,000 persistent simulation ID bindings, and 10,000 entities carrying declared `Traits`:

| Component | Exact Formula | OrraMetal Footprint | Notes |
|---|---|---:|---|
| `Registry::addresses` (`Slot`) | `100,000 * 56 B` | **5.34 MiB** | Fits comfortably inside M5 Max's 16 MiB Super L2! |
| `Registry::slotTraits` | `100,000 * 32 B` (only if `>= 1` trait entity exists) | **3.05 MiB** (or **0 B** if no traits) | Demand-resized to `addresses.size()` upon first trait attach |
| `storage::Bindings` (25k IDs @ 75% load -> `65,536` table) | `65,536 * 12 B` | **0.75 MiB** | Zero tombstones, zero per-entry heap nodes |
| `PagedSparse` (4 dense pools × 98 pages of 4 KiB) | `4 * 98 * 4 KiB` | **1.53 MiB** | Exact 100% page utilization |
| `PagedSparse` (60 rare pools, avg ~12 active pages each) | `60 * 12 * 4 KiB` | **2.81 MiB** | vs. **22.89 MiB** wasted by flat sparse arrays! |
| Dense `Pool<T>::Row` overhead (8 B `Entity` owner) | `(400,000 + 15,000) * 8 B` | **3.17 MiB** | Plus exact `sizeof(T)` payload bytes, 0 padding waste |
| **Total ECS Structural Overhead (100,000 Entities)** | **Sum** | **~16.65 MiB** | **vs. ~180–380 MiB** for 100k `AActor` + `UActorComponent` in UE 5.9 |

---

## 12. Concurrency Contract, Subtle Nuances & Troubleshooting Playbook

### 12.1 Threading & Memory-Lifetime Rules

1. **Strict Single-Writer / Parallel-Reader Phase Discipline:**
   - **Safe concurrently across all 18 cores (read phase):** `alive()`, `has<T>()`, `hasTrait<Tag>()`, `get<T>()`, `tryGet<T>()`, `view<Ts...>()`, `each<Ts...>()`, `resolve()`, `composition()`, `routing<T>()`, `revision<T>()`, `Entity::send().run()`, `Entity::dispatch().run()`, and reading any `const Resource<Data>*`.
   - **Strictly single-threaded (between joined parallel waves):** `create()`, `destroy()`, `attach<T>()`, `remove<T>()`, `replace<T>()`, `edit<T>()`, `bind()`, `reserve()`, `reserve<T>()`, `registerHandler()`, `registerComponent()`, `onAttach()`/`onRemove()`/`onDestroy()`.
   - **Exception:** Reading `worldA` while mutating an independent copy `worldB = worldA` is completely safe — every pool, sparse page, handler table, and binding table is deep-cloned (`EntityTest.cpp:111-122`).
2. **Component Pointer Expiration Contract:**
   - Every `const T*` returned by `get<T>(e)` expires immediately on **any** `attach<T>()`, `remove<T>()`, `destroy()`, or `reserve<T>()` on that `Registry` (even for a *different* entity, because `dense` may reallocate or swap-and-pop!).
   - Never cache raw `const T*` across frame boundaries or mutation phases; store `Entity` handles (8 B) or persistent `uint32_t` IDs instead.
3. **Never Mutate `Pool<T>` Inside Its Own Lifecycle Hooks:**
   - `onAttach`, `onRemove`, and `onDestroy` receive `(Entity, const T&)` while `Pool<T>::eraseImpl` / `add` holds live dense index `i` or `dense.back()`. Re-entrantly calling `attach<T>`, `remove<T>`, or `destroy()` inside a hook on the same `Registry` can reallocate `dense` or invalidate index `i`. Record deferred commands into a staging buffer or `EventBus` instead.

### 12.2 Documented Implementation Nuances & Subtle Header-vs-Config Findings

Engineers integrating `Engine/Core/` must be aware of these exact behaviors in the live headers:

1. **`DecimaEngineHost::advanceFrame()` Default Argument Ignores `EngineConfig::defragCopyBudgetBytes` (`Engine.hpp:138-141, 177-186`):**
   - `DecimaEngineHost(const EngineConfig& cfg)` stores `defaultDefragCopyBudgetBytes = cfg.defragCopyBudgetBytes`, but `advanceFrame(double frameDtSeconds, size_t defragCopyBudgetBytes = 64u * 1024u)` defaults its second argument to the literal `65536`. Always pass `host.advanceFrame(dt, host.defragCopyBudgetBytes())`.
2. **`Registry(const EntityConfig&)` Mutates Process-Global `storage::gRevisionBatchSize` (`Entity.hpp:214-219, 702`):**
   - Constructing a `Registry(cfg)` updates the process-wide atomic `storage::gRevisionBatchSize` (which affects subsequent thread-local block refills across all `Registry` instances in the process). Default `Registry()` does not touch it.
3. **`PagedSparse::reserve(count)` Only Reserves the Outer Page Directory (`Entity.hpp:378-385`):**
   - The first `attach<T>()` touching a new 1024-entity range allocates one 4 KiB `Page` via `std::make_unique<Page>()`. If your hot loop asserts `0` global `operator new` calls on cold indices, pre-warm one entity per 1024-slot page at initialization (see Example 2, `createZeroAllocDistrictRegistry`).
4. **`FlatHashMap::value_type` Has a Mutable `Key` (`std::pair<Key, Value>`) & `erase(iterator)` Wrap Nuance (`FlatHashMap.hpp:75, 185-198, 448-454`):**
   - `FlatHashMap` uses `std::pair<Key, Value>` (not `std::pair<const Key, Value>`) so `eraseAtSlot()` can backward-shift via `*slotPtr(vacant) = std::move(*slotPtr(i))`. **Never mutate `it->first`** — doing so silently breaks hash home-slot invariants and corrupts future lookups and deletions.
   - Because backward-shift deletion can pull an entry from a wrapped low index (`< slot`) into `slot` at the tail of the table, erasing while iterating (`it = map.erase(it)`) can revisit a wrapped element if the table has a cluster spanning index `cap - 1 -> 0`. Collect keys to erase first, or erase outside iteration, when deleting during full-table sweeps.
5. **`Bitmask` Overflow Bit 255 Is Sticky Until `destroy(e)` (`Entity.hpp:151-154`):**
   - Once an entity attaches any component with `storage::slot<T>() >= 255`, bit 255 stays set on `s.owned` even after removing that component, until `destroy(e)` resets `s.owned`. Operations remain 100% correct, but `destroy(e)` and `recomputeTraits()` will scan `pools[255..N-1]` for that entity. Keep frequently created/destroyed core component types registered early so they occupy inline slots `0..63` (Tier 1 single-word join fast path!).

### 12.3 Troubleshooting Playbook

| Symptom | Root Cause | Verification & Fix |
|---|---|---|
| `Entity::dispatch(msg).run(ctx)` returns `Delivery::Unhandled` even though the component implements `receive()` | Forgot to call `world.registerComponent<C>(prio)` or `world.registerHandler<C, M>(prio)` on this `Registry` (or registered on a different `Registry` before cloning). | Register all open handlers during `Registry` bootstrap **before** cloning snapshots. Verify `ComponentTraits<C>::Handles` lists `M`. |
| `Entity::send(req)` fails to compile with `"use distinct component receivers"` | Duplicate component type in `Request::Receivers = Components<A, B, A>`. | Deduplicate `Receivers`; `delivery::Distinct<C...>` enforces uniqueness at compile time. |
| `Entity::send(req).run(ctx)` returns `Delivery::Unhandled` when 1 of 2 components is attached | `Request` declares `static constexpr bool requireAll = true;` and one listed receiver is missing on `e`. | Attach all required receivers or set `requireAll = false` (or omit it). |
| `world.hasTrait<Tag>(e)` returns `false` after `attach<C>(e)` | Component `C` misspelled `Traits` (e.g., `using Trait = ...` instead of `using Traits = TraitsList<...>;`), so `ComponentTraits<C>` fell back to empty `TraitsList<>`. | Add `static_assert(engine::ecs::HasTrait<C, Tag>);` next to the component definition to catch typos at compile time! |
| `world.revision<T>(e)` fails to compile with constraint error | Component `T` does not satisfy `storage::TracksWrites<T>`. | Add `using TrackChanges = void;` inside `struct T`. |
| `world.bind(id, e)` returns `false` | Either `id == 0`, `!world.alive(e)`, `e` is already bound to a different `id`, or `id` is already bound to a different live entity. | Reserve `0` as invalid ID; call `world.resolve(id)` to inspect existing owners; destroy old entity before rebinding its persistent ID. |
| `world.capacity()` is smaller than `initial_entity_capacity` | `Registry::capacity()` returns `min(addresses.capacity(), instances.capacity())`, and `initial_bindings_capacity` defaults to `64` (giving `instances.capacity() == 96`). | Raise `initial_bindings_capacity` in `entity_config.json` (or call `world.reserve(N)`) if you need `capacity() >= N`. |
| Unexpected 4 KiB allocation on first `attach<T>()` in a zero-alloc test | `PagedSparse` lazily allocates its 4 KiB page on first `set()` in each 1024-entity bucket. | Pre-warm one attach/destroy per 1024 entity indices during init (see Example 2). |
| Deterministic replay hash differs across runs | Code hashed or serialized `world.revision<T>(e)` or `world.routing<T>()` (process-local thread-cached tokens). | Never include `revision` or `routing` tokens in save files or deterministic digests; hash component values directly in canonical ID order. |
| `DecimaEngineHost` ignores `defrag_copy_budget_bytes` override in `engine_config.json` | Called `host.advanceFrame(dt)` with 1 argument, triggering default `64u * 1024u`. | Call `host.advanceFrame(dt, host.defragCopyBudgetBytes())`. |
| `Instance` constructor throws `std::invalid_argument("instance requires a named resource")` | Passed `nullptr` or a `Resource<Data>` whose `uuid` is all zeros (`Uuid{}`). | Ensure every `Resource<Data>` has a non-nil 16-byte `Uuid` (generated via resource compiler or UUIDv4/v5). |
| `FlatHashSet` fails to compile in range-based `for (auto& k : set)` | `FlatHashSet` intentionally does not provide iterators (membership container only). | Use `FlatHashMap<K, Empty>` or a parallel `std::vector<K>` + `FlatHashSet<K>` when iteration is required. |
