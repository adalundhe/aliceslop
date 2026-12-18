# Chapter 2: Resources & Instances — Immutable Blueprints vs. Live Runtime State

> **Reading Time:** ~15–20 minutes  
> **Audience:** Gameplay programmers, engine engineers, asset pipeline authors, and technical artists  
> **What You Will Learn:** Why OrraMetal enforces a hard compiler boundary between immutable `Resource<Data>` blueprints and lightweight mutable `Instance` state, how cursorless `Variation` guarantees deterministic procedural detail across any streaming order, how `OCF1` binary `CoreFile`s mount in-place with zero `malloc` calls per object, why 4-byte `OffsetPtr<T>` survives live heap defragmentation untouched, and how to pick the right allocator (`Arena`, `SlabPool`, `RelocatableHeap`, or `StaticTileBlob`).  
> **Primary Headers Referenced:** `Engine/Core/Resource.hpp` (bridging `AliceSlop/Source/AliceSlop/OrraResources/OrraResource.h`), `Engine/Core/CoreFile.hpp`, `Engine/Core/Memory.hpp`, `Engine/Core/StaticTileBlob.hpp`, `Engine/Core/Engine.hpp`

---

## Table of Contents

1. [Why This Exists: The Asset Duplication & Fragmentation Trap](#1-why-this-exists-the-asset-duplication--fragmentation-trap)
2. [The Plain-English Mental Model: Fireproof Blueprint Vault vs. Job-Site Clipboards](#2-the-plain-english-mental-model-fireproof-blueprint-vault-vs-job-site-clipboards)
3. [Visual Architecture: How Resources, Instances, CoreFiles & Heaps Fit Together](#3-visual-architecture-how-resources-instances-corefiles--heaps-fit-together)
4. [Layer 1: `Uuid`, `Resource<Data>`, Cursorless `Variation` & Zero-Overhead `Instance`](#4-layer-1-uuid-resourcedata-cursorless-variation--zero-overhead-instance)
5. [Layer 2: `CoreFile` (`OCF1`), `OffsetPtr<T>`, `UuidLink` & Zero-Malloc Mounting](#5-layer-2-corefile-ocf1-offsetptrt-uuidlink--zero-malloc-mounting)
6. [The Complete Resource Lifecycle State Machine](#6-the-complete-resource-lifecycle-state-machine)
7. [Layer 3: The Allocator Trio & Static Scene Bypass (`StaticTileBlob`)](#7-layer-3-the-allocator-trio--static-scene-bypass-statictileblob)
8. [Decision Tree: Which Storage or Allocator Primitive Should I Use?](#8-decision-tree-which-storage-or-allocator-primitive-should-i-use)
9. [Real Subsystem Splits Across OrraMetal](#9-real-subsystem-splits-across-orrametal)
10. [Progressive Code Walkthrough: Level 1 -> Level 2 -> Production Pattern](#10-progressive-code-walkthrough-level-1---level-2---production-pattern)
11. [What NOT to Do: Six Resource & Memory Anti-Patterns](#11-what-not-to-do-six-resource--memory-anti-patterns)
12. [Where to Go Next](#12-where-to-go-next)

---

## 1. Why This Exists: The Asset Duplication & Fragmentation Trap

Imagine populating a rainy coastal district with **200 armored patrol machines**, **1,500 breakable wooden supply crates**, and **40,000 static masonry stones** while the camera sprints across streaming boundaries at 60 FPS.

In many game engines, loading a single asset looks like this:
1. Read a serialized file from disk (JSON, XML, or property-bag binary).
2. Run a generic deserializer that calls `new` / `malloc` **hundreds of times per asset** (one allocation for the mesh header, one per material slot, one per sub-array, one per string name, one per bone).
3. Copy default properties from the asset template into every spawned actor ("Just in case a designer tweaks this instance's armor thickness at runtime!").
4. Leave raw heap pointers scattered everywhere, so when assets stream in and out over a 4-hour play session, virtual memory slowly turns into Swiss cheese that cannot be compacted without stalling the main thread.

That design causes four cascading failures:
- **Load-time frame hitches:** Thousands of `malloc` calls and property fixups stall streaming threads and spike allocation locks.
- **Memory bloat (`10x+` overhead):** Fifty identical machines duplicate fifty copies of the same read-only armor curve table, break thresholds, and skeleton topology.
- **Silent cross-instance bugs:** One script accidentally edits a shared default table and every enemy in the district inherits broken health values.
- **Order-dependent randomness:** If procedural scratches, rust tint, or voice pitch are pulled from a shared `std::mt19937` cursor, changing the streaming order or LOD distance shifts every prop's appearance on reload.

OrraMetal eliminates all four failure modes at the type-system and binary-format level using **Decima's strict Resource vs. Instance separation**.

---

## 2. The Plain-English Mental Model: Fireproof Blueprint Vault vs. Job-Site Clipboards

Think of a shipyard constructing fifty sister vessels from one master naval design:

1. **The Blueprint Vault (`Resource<Data>` & `CoreFile` `OCF1`)**
   - The naval architect's drawings — hull plate dimensions, rivet positions, steel alloy specs, weight distribution — are sealed under glass inside a **fireproof, read-only vault**.
   - Every drawing has a permanent **128-bit catalog number (`Uuid`)**, never a room number or shelf address that could change if boxes are rearranged.
   - All fifty ships reference the **exact same drawing in the vault**. Nobody is physically able to write on the glass (`const Data data`).

2. **The Job-Site Clipboard (`Instance<Data, State, Variant, Mutation>`)**
   - Each individual ship carries only a **lightweight clipboard** containing:
     - A read-only pointer back to the blueprint (`const Resource<Data>* base`) — **8 bytes**.
     - Its live operational readings (`State`): current speed, hull temperature, remaining fuel.
     - Its deterministic birthmark (`Variant`): paint weathering shade and hull serial scratches computed directly from `(blueprintUuid, worldSeed, ownerId, authoredKey)` — never shifting if ships are launched in a different order.
     - Its permanent battle scars (`Mutation`): which specific bulkhead got dented in mission 3 — preserved even if the ship's blueprint is updated and hot-reloaded later!

3. **Zero-Unpacking Shipping Containers (`CoreFile` `OCF1` + `OffsetPtr<T>`)**
   - Instead of shipping blueprints as IKEA flat-packs that require 400 `malloc` assembly steps at runtime, the offline cooker pre-lays out the exact ARM64 structs into one contiguous **`OCF1` binary slab**.
   - Internal pointers inside the slab are stored as **4-byte signed byte offsets relative to themselves (`OffsetPtr<T>`)** — like saying *"look 64 steps to your right"* instead of *"go to GPS coordinates 52.3702 N, 4.8952 E."*
   - When the streaming heap slides that entire container 4,096 bytes closer to the front of memory during background defragmentation, *"64 steps to your right"* is **still 100% accurate** — zero pointer patching required!

```text
+==============================================================================+
|  THE BLUEPRINT VAULT (Read-Only, Shared, Zero Duplication)                   |
|                                                                              |
|   Resource<ArmorBlueprint>  @ 0x10400000  (Mounted inside OCF1 CoreFile)     |
|   +----------------------------------------------------------------------+   |
|   | const Uuid uuid = { 0x9a, 0x41, ... }   (16 B permanent identity)    |   |
|   | const ArmorBlueprint data:                                           |   |
|   |   plateThicknessMm[16], materialIds[16], breakThresholdsJ[16]        |   |
|   |   (100% const -- shared by 1, 50, or 5,000 live actors at 0 B copy!) |   |
|   +----------------------------------------------------------------------+   |
|                  ^                        ^                        ^         |
+==================|========================|========================|=========+
                   | const* (8 B)           | const* (8 B)           | const*
     +-------------+----------+   +---------+--------------+   +-----+--------+
     | Instance #1 (Guard A)  |   | Instance #2 (Guard B)  |   | Instance #50 |
     | state:    hp=100, wet=0|   | state:    hp=42, wet=1 |   | state: hp=88 |
     | variant:  rust=0.14    |   | variant:  rust=0.79    |   | variant: 0.31|
     | mutation: brokenMask=0 |   | mutation: brokenMask=4 |   | mutation: 0  |
     +------------------------+   +------------------------+   +--------------+
       ~32 B unique RAM each!       ~32 B unique RAM each!      ~32 B unique!
```

---

## 3. Visual Architecture: How Resources, Instances, CoreFiles & Heaps Fit Together

Every asset in OrraMetal participates in one clean ownership graph:

```mermaid
erDiagram
    CORE_FILE_OCF1 ||--o{ CORE_EXPORT : "exposes UUIDs (32 B each)"
    CORE_FILE_OCF1 ||--o{ CORE_IMPORT : "declares dependencies (24 B each)"
    CORE_FILE_OCF1 ||--o{ CORE_VTABLE_PATCH : "fixes polymorphic vptrs (16 B each)"
    CORE_FILE_OCF1 ||--|| RELOCATABLE_HEAP : "mounts in-place via 8 B RelocatableHandle"

    GLOBAL_UUID_TABLE ||--o{ CORE_EXPORT : "indexes O(1) via ARM64 CRC32 hash"
    CORE_IMPORT }o--|| GLOBAL_UUID_TABLE : "resolves UuidLink (32 B) bottom-up"

    RESOURCE_BLUEPRINT ||--o{ LIVE_INSTANCE : "shared via const Resource* (0 copies)"
    VARIATION_SEED ||--o{ LIVE_INSTANCE : "computes cursorless mix13 traits"
    CORE_EXPORT ||--|| RESOURCE_BLUEPRINT : "points into mounted payload"

    STATIC_TILE_BLOB ||--|| RELOCATABLE_HEAP : "streams whole parcel via 1 handle (bypasses ECS)"
```

Notice the key separation of responsibilities:
- **`Resource<Data>` + `Instance`** govern **type-safe memory ownership** in C++20.
- **`CoreFile` (`OCF1`) + `CoreStreamer` + `GlobalUuidTable`** govern **binary disk format, hardware CRC32 validation, bottom-up UUID dependency loading, and zero-malloc mounting**.
- **`RelocatableHeap` / `Arena` / `SlabPool`** govern **physical RAM lifetime and zero-stall compaction**.
- **`StaticTileBlob` + `SpatialRingStreamer`** govern **massive immovable world geometry** that should never create an `Entity` at all.

---

## 4. Layer 1: `Uuid`, `Resource<Data>`, Cursorless `Variation` & Zero-Overhead `Instance`

`OrraMetal/Engine/Core/Resource.hpp` aliases the canonical primitives from `AliceSlop/Source/AliceSlop/OrraResources/OrraResource.h` directly into `namespace engine::core`:

- `engine::core::Uuid`
- `engine::core::Resource<Data>`
- `engine::core::Variation`
- `engine::core::Instance<Data, State, Variant, Mutation>`
- `engine::core::CommonVariant`
- `engine::core::NoMutation`
- `namespace engine::core::resources` (including `Reader`, `checksum`, `valid`)

### 4.1 `Uuid` (16 Bytes) & `Resource<Data>` (Strictly Immutable)

```cpp
struct Uuid {
    std::array<uint8_t, 16> bytes;
    constexpr auto operator<=>( const Uuid& ) const = default;
    constexpr explicit operator bool() const { return bytes != std::array<uint8_t, 16>{}; }
};
static_assert( sizeof( Uuid ) == 16 );

template <class Data> struct Resource {
    const Uuid uuid;
    const Data data;
};
```

Look at those two `const` qualifiers:
- Because both `uuid` and `data` are `const`, **no code anywhere can silently mutate a `Resource<Data>`** without writing an explicit, immediately review-flagged `const_cast`.
- An all-zero `Uuid{}` evaluates to `false` (`explicit operator bool()`). Passing a nil UUID into `Variation::at(...)`, `Instance(...)`, or `CoreFileBuilder(...)` fails loudly immediately — OrraMetal never silently substitutes a default asset.

### 4.2 Cursorless `Variation` (Stafford `mix13`) — Why Shared PRNGs Break Open Worlds

Suppose you want every cobblestone or supply crate to have a slightly different weathering tint, wood grain orientation, and bolt rustiness. A novice reaches for `std::mt19937 rng(worldSeed)` and calls `rng()` three times per crate as crates spawn.

**What breaks with a cursor RNG?**
- If the player approaches the courtyard from the East instead of the West, crates stream in reverse order — **every crate changes color!**
- If an artist later adds a 4th trait (`mossAmount = rng()`) before `rustAmount`, **every existing crate's rust shifts across the entire game!**
- If worker threads stream tiles in parallel across 18 cores, the RNG sequence becomes non-deterministic!

`engine::core::Variation` solves this permanently by having **no mutable cursor at all**. Every output is a pure mathematical hash of identity + feature tag:

```cpp
// Construct from 4 permanent identity coordinates (nil resource UUID fails immediately!)
constexpr Variation v = Variation::at( resourceUuid, worldSeed, ownerId, authoredKey );

// Derive an independent sub-part (e.g., left pauldron vs. right pauldron)
constexpr Variation pauldron = v.part( /*subkey=*/ 0x5041554Cu );

// Query any feature in ANY order -- adding/reordering features NEVER perturbs other features!
const float weathering = pauldron.unit( /*feature=*/ 1u );       // [0.0f, 1.0f) (24-bit uniform)
const uint32_t decalIdx = pauldron.pick( /*feature=*/ 2u, 6u );  // Unbiased [0..5] via reject-mul-high
const uint32_t battleWear = pauldron.word( /*feature=*/ 3u, /*event=*/ 4u ); // Event-indexed!
```

Look at two subtle gems inside `OrraResource.h` lines 75–90:
1. **Exact 24-bit float uniformity (`unit()`):** Shifts the 32-bit Stafford `mix13` word right by 8 bits and multiplies by `0x1p-24f`, producing an exact uniform distribution in `[0.0f, 1.0f)` with zero bias toward `1.0f`.
2. **Unbiased bounded selection (`pick(feature, count, event)`):** Uses Lemire's multiply-high range reduction with incomplete-bucket rejection — and any rejection retry perturbs *only* the local `proposal` variable (`proposal += 0x9e3779b97f4a7c15ULL`), never any other feature!

### 4.3 `Instance<Data, State, Variant, Mutation>` with Zero-Cost Empty Slots

```cpp
template <class Data, class State,
          class Variant  = resources::CommonVariant,
          class Mutation = resources::NoMutation>
struct Instance {
    const Resource<Data>* base;
    State state;
    [[no_unique_address]] Variant variant;
    [[no_unique_address]] Mutation mutation;
    ...
};
```

Thanks to C++20 `[[no_unique_address]]`, empty tag types `CommonVariant` and `NoMutation` occupy **0 bytes** inside `Instance`!
- A simple dynamic prop that needs only `base` + a 4-byte `float wetness` state costs **`sizeof(Instance<PropData, float>) == 16 bytes`** (8 B pointer + 4 B float + 4 B alignment padding — **0 bytes** for `CommonVariant` and `NoMutation`!).
- Meanwhile, a hero weapon or destructible armor piece can opt into both a rich `Variant` (birthmark patina) and a persistent `Mutation` (notches, severed plates) that **survives resource hot-reloads**: when the artist updates `Resource<WeaponData>` in Blender and reloads it, `base` swaps to the new blueprint while `instance.mutation` keeps the player's earned battle scars intact!

### 4.4 Portable `ORR1` Binary Payloads (`resources::Reader` & `valid()`)

Whenever a small cross-platform payload needs to move between offline tools, Python cookers, or disk without relying on host struct alignment, `OrraResource.h` provides the portable **`ORR1`** format (`engine::core::resources::Reader` + `resources::valid()`):

```text
ORR1 Portable Payload Header (36 bytes, strictly little-endian, 0 host padding):
+--------+-------------+------------------+----------+----------+------------+
| "ORR1" | version (1) | schemaUuid (16B) | count(4) | stride(4)| crc32 (4B) |
+--------+-------------+------------------+----------+----------+------------+
| record[0] (stride B) | record[1] (stride B) | ... | record[count-1]        |
+----------------------------------------------------------------------------+
```

- **Strict validation (`resources::valid(bytes, schemaUuid, count, stride)`):** Checks magic `"ORR1"`, version `1`, exact 16-byte `schemaUuid` match, exact `count` and `stride`, total byte length, and ARMv8 hardware CRC32 (`resources::checksum()`).
- **Explicit typed reads (`resources::Reader`):** `next()` (`uint8_t`), `u32()`, `u64()`, `f32()`, `uuid()`, `bytes(n)` — every read bounds-checks against `bytes.size()` and throws/aborts `"truncated resource"` if short.
- **When to use `ORR1` vs. `OCF1`:** Use **`ORR1`** for small, portable, tool-authored tables (curves, calibration LUTs, Blender/Maya bridge metadata) where endian/alignment independence matters; use **`OCF1` (`CoreFile`)** for runtime-streamed C++ asset graphs mounted zero-malloc into `RelocatableHeap` or `mmap`.

```cpp
// Reading a validated ORR1 calibration payload safely (zero raw pointer casting!)
std::span<const uint8_t> rawBytes = /* loaded from disk */;
if ( !engine::core::resources::valid( rawBytes, kCalibrationSchemaUuid, /*count=*/ 4u, /*stride=*/ 8u ) )
    throw std::runtime_error( "Invalid or corrupt ORR1 calibration blob" );

engine::core::resources::Reader r( rawBytes.subspan( 36u ) ); // skip 36-byte ORR1 header
for ( uint32_t i = 0; i < 4u; ++i ) {
    const float tempK = r.f32();
    const float viscosity = r.f32();
    (void)tempK; (void)viscosity;
}
```

---

## 5. Layer 2: `CoreFile` (`OCF1`), `OffsetPtr<T>`, `UuidLink` & Zero-Malloc Mounting

Once you have dozens of interconnected `Resource<Data>` assets (a character referencing a skeleton, 12 material shaders, a rig corrective table, and 3 physics hulls), how do you stream them into RAM at **multi-GB/s with zero `malloc` calls per object**?

Answer: **`Engine/Core/CoreFile.hpp`** — OrraMetal's Decima-style **`OCF1`** binary asset format.

### 5.1 Byte-Exact On-Disk & In-Memory Layout of an `OCF1` `CoreFile`

Every cooked `CoreFile` is a self-contained, 16-byte-aligned binary blob verified by a single-pass hardware CRC32 checksum:

```text
Byte Offset
0x0000  +======================================================================+
        | CoreFileHeader  (72 bytes, static_assert(sizeof == 72))              |
        |   magic            = 0x3146434Fu ("OCF1")                            |
        |   version          = 1                                               |
        |   totalBytes       = exact blob length (16 B aligned)                |
        |   payloadOffset    / payloadBytes                                    |
        |   exportCount      / importCount      / vtablePatchCount             |
        |   exportsOffset    / importsOffset    / vtablesOffset                |
        |   abiFlags         = 1u (bit 0: arm64 little-endian native layout)   |
        |   fileUuid         = 16-byte Uuid (non-nil)                          |
        |   crc32            = CRC32 over full file with crc32 field zeroed    |
        +----------------------------------------------------------------------+
        | [0..8 B alignment padding to 16 B]                                   |
exports +----------------------------------------------------------------------+
Offset  | CoreExport[exportCount]  (32 bytes each, static_assert == 32)        |
        |   { Uuid uuid, uint64_t typeId, uint32_t payloadOffset, byteSize }   |
        +----------------------------------------------------------------------+
imports +----------------------------------------------------------------------+
Offset  | CoreImport[importCount]  (24 bytes each, static_assert == 24)        |
        |   { Uuid dependencyUuid, uint32_t linkFieldOffset, uint32_t flags }  |
        +----------------------------------------------------------------------+
vtables +----------------------------------------------------------------------+
Offset  | CoreVTablePatch[vtablePatchCount]  (16 bytes each, assert == 16)     |
        |   { uint64_t typeId, uint32_t objectOffset, uint32_t reserved }      |
        +======================================================================+
payload | RAW TARGET-ALIGNED PAYLOAD  (Mounted IN-PLACE into RelocatableHeap!) |
Offset  |   - Plain C++ structs, arrays, tables (0 malloc per object!)         |
        |   - Internal pointers stored as 4-byte self-relative OffsetPtr<T>    |
        |   - Cross-file refs stored as 32-byte UuidLink (patched on mount)    |
        |   - Polymorphic objects have vptr patched in-place via VTableRegistry|
        +======================================================================+
```

### 5.2 Why 4-Byte `OffsetPtr<T>` Survives Heap Defragmentation With Zero Fixups

Look at how `engine::core::OffsetPtr<T>` (`Engine/Core/CoreFile.hpp:459-485`) works:

```cpp
template <class T> struct OffsetPtr {
    int32_t delta = 0; // signed byte offset from &this->delta to target; 0 == null
    const T* get() const noexcept {
        if ( !delta ) return nullptr;
        return reinterpret_cast<const T*>( reinterpret_cast<const uint8_t*>( this ) + delta );
    }
    ...
};
static_assert( sizeof( OffsetPtr<int> ) == 4 );
```

Watch what happens when `RelocatableHeap::defragmentStep()` slides a mounted `CoreFile` payload left by **4,096 bytes** to close a free hole left by an evicted zone:

```text
BEFORE DEFRAG (Payload mounted at base address 0x2000_1000):
  Address        Field                         Value / Resolved Address
  0x2000_1000    MeshHeader::vertices          OffsetPtr delta = +64
                   -> &delta (0x2000_1000) + 64  =  0x2000_1040  (VALID!)
  0x2000_1040    PackedVertex[0]               { x, y, z, ... }

  ==== RelocatableHeap::defragmentStep() memmoves payload -4096 bytes ====
  ==== Updates ONLY the 8-byte RelocatableHandle slot table entry!    ====

AFTER DEFRAG (Payload slid to base address 0x2000_0000):
  Address        Field                         Value / Resolved Address
  0x2000_0000    MeshHeader::vertices          OffsetPtr delta = +64  (UNCHANGED!)
                   -> &delta (0x2000_0000) + 64  =  0x2000_0040  (STILL VALID!)
  0x2000_0040    PackedVertex[0]               { x, y, z, ... }
```

Two huge wins from one 4-byte trick:
1. **Half the pointer size** (`4 B` vs `8 B` raw 64-bit pointers) -> tighter cache lines!
2. **Zero relocation graph traversal on defrag:** Sliding a 2 MiB asset blob requires `std::memmove` + updating **one single base offset** in `RelocatableHeap`'s slot table. Not a single internal pointer inside the blob has to be touched!

### 5.3 Cross-File Dependencies (`UuidLink`), Polymorphic Types (`VTableRegistry`) & `GlobalUuidTable`

What if `CharacterCoreFile` references `SkeletonCoreFile` and `ArmorCoreFile` stored in separate files?

1. **Inside the payload**, the cross-file pointer is a 32-byte `UuidLink`:
   ```cpp
   struct UuidLink {
       Uuid uuid{};                 // 16 B target export UUID
       RelocatableHandle resolved{};// 8 B live heap handle (patched on mount!)
       uint32_t targetOffset = 0;   // 4 B byte offset inside target payload
       uint32_t reserved = 0;       // 4 B
   };
   static_assert( sizeof( UuidLink ) == 32 );
   ```
   Notice that `UuidLink` stores a **`RelocatableHandle`** (not a raw pointer!), so **even if the target file moves during heap defragmentation**, `heap.resolve(link.resolved) + link.targetOffset` always returns the exact current live address!
2. **Polymorphic classes** inside a `CoreFile` cannot store raw C++ vtable pointers on disk because macOS ASLR randomizes binary load addresses every run. Instead, `CoreFileBuilder::writeObject(val, exportUuid, typeIdOf("MyShape"))` records a `CoreVTablePatch`. At boot, the engine registers `vtables.registerType<MyShape>(typeIdOf("MyShape"))`, and `CoreStreamer` patches the exact live `vptr` in-place during mount!
3. **`GlobalUuidTable`** maps every exported `Uuid` -> `{ blobHandle, staticAddress, typeId, payloadOffset, byteSize, refCount }` in **O(1)** using hardware ARM64 CRC32 hashing (`__crc32cd`) and **tombstone-free backward-shift deletion** (so repeated stream-in / stream-out cycles over 10 hours never degrade lookup probe lengths!).

### 5.4 `CoreStreamer`: Hardware Dual-CRC32, Bottom-Up Order, Parallel & Zero-Copy Mounting

`engine::core::CoreStreamer` ties validation, dependency resolution, and mounting together with **56-byte per-file metadata** (`sizeof(MountedFile) == 56`, zero per-file `std::vector` — over `20x` leaner than Unreal's `UPackage` metadata):

- **Single-pass ARM64 PMULL+EOR3 Dual-CRC32 (`validateBlobWithRawCrc`):** Computes *both* the raw file CRC and the header-zeroed `CoreFileHeader::crc32` in **one single aligned pass** using GF(2) linearity and a ~8 ns PMULL shift!
- **Strict Bottom-Up Topological Ordering (`bottomUpOrder`):** Walks `inspectDependencies()` using O(1) `FlatHashMap` visitation marks. Leaves load first so every parent's `CoreImport` is guaranteed present in `GlobalUuidTable` when the parent mounts. Cycles (`"Cyclic CoreFile dependency graph"`) and missing dependencies (`"Missing required CoreFile dependency"`) fail loudly!
- **Three Mount Modes (Pick What Fits Your Workload):**

| Mount Method | Where Payload Lives | Per-File Allocation | Best Used For |
|---|---|---|---|
| `mountInPlace(bytes)` / `mountInPlaceVerified(bytes, crc, true)` | Dedicated block in `RelocatableHeap` | 1 TLSF block + 56 B `MountedFile` | Single dynamic assets, hot-reloaded dev files, test fixtures |
| `mountBatchParallel(blobs, outHandles, ...)` | **One shared `SlabGroup` block** in `RelocatableHeap` | **1 slab for the whole batch!** + 56 B/file | Streaming a district chunk of 50–500 CoreFiles in parallel across `AllCoreRuntime` |
| `mountMappedBatchZeroCopy(mappedBlobs, outHandles, ...)` | **Directly in OS `mmap` pages (zero copy!)** | **0 heap bytes** + 56 B/file | Massive read-only `.orrapak` packs on Apple Silicon 128 GiB UMA |

- **Clean `unmount(fileUuid)` / `unmountBatch(uuids)`:** Removes every export from `GlobalUuidTable` (tombstone-free backward shift) and releases the `RelocatableHeap` block (or frees the `SlabGroup` / `unmapMemory()` region automatically once its last resident file unmounts).

### 5.5 Polymorphic Assets & ASLR-Safe `VTableRegistry` Patching

Because macOS Address Space Layout Randomization (ASLR) places C++ vtables at different virtual addresses on every launch, storing raw polymorphic objects on disk would normally crash with `EXC_BAD_ACCESS` on the first virtual call. `CoreFile` solves this cleanly in 16 bytes per polymorphic object (`CoreVTablePatch`):

```cpp
struct ShapeResource {
    virtual ~ShapeResource() = default;
    virtual float boundingRadiusCm() const noexcept = 0;
};

struct SphereShape final : ShapeResource {
    float radiusCm = 50.f;
    float boundingRadiusCm() const noexcept override { return radiusCm; }
};

// 1. At engine boot (once per polymorphic type):
constexpr uint64_t kSphereTypeId = engine::core::typeIdOf( "engine::SphereShape" );
vtables.registerType<SphereShape>( kSphereTypeId );

// 2. Offline cook: writeObject records CoreVTablePatch{ kSphereTypeId, offset }
builder.writeObject( SphereShape{ /*radiusCm=*/ 75.f }, kSphereExportUuid, kSphereTypeId );

// 3. Runtime mount: CoreStreamer calls vtables.patchInPlace(payload + objectOffset, kSphereTypeId)
//    which copies the live process's exact vptr into the mounted object -- virtual dispatch works!
```

> **Important constraint:** Polymorphic objects inside `CoreFile` blobs must be **trivially relocatable** (no `std::string`, no `std::vector`, no internal raw pointers — use `OffsetPtr<T>` and `UuidLink` exclusively!) so `RelocatableHeap::defragmentStep()` can slide them safely.

---

## 6. The Complete Resource Lifecycle State Machine

Trace a resource from offline authoring all the way to clean eviction:

```mermaid
stateDiagram-v2
    [*] --> Authored: "DCC / JSON / AssetCooker source"
    Authored --> CookedOCF1: "CoreFileBuilder::build() (16 B aligned + CRC32)"
    CookedOCF1 --> Validated: "CoreStreamer::validateBlobWithRawCrc() (PMULL+EOR3)"
    CookedOCF1 --> Rejected: "Bad magic / version / CRC32 mismatch"

    Validated --> DepsOrdered: "CoreStreamer::bottomUpOrder() (DFS, cycle-checked)"
    DepsOrdered --> Rejected: "Missing dependency or cycle detected"

    DepsOrdered --> MountedHeap: "mountInPlace / mountBatchParallel (RelocatableHeap)"
    DepsOrdered --> MountedZeroCopy: "mountMappedBatchZeroCopy (mmap pages, 0 copy)"

    state MountedHeap {
        [*] --> Patching: "VTableRegistry::patchInPlace + UuidLink resolve"
        Patching --> Resident: "Exports inserted into GlobalUuidTable"
        Resident --> Sliding: "RelocatableHeap::defragmentStep() (OffsetPtr invariant!)"
        Sliding --> Resident: "Handle table updated atomically"
        Resident --> Pinned: "heap.pin(handle, true) during GPU/DMA read"
        Pinned --> Resident: "heap.pin(handle, false)"
    }

    MountedHeap --> Unmounted: "CoreStreamer::unmount() -> erase exports + heap.free()"
    MountedZeroCopy --> Unmounted: "CoreStreamer::unmount() -> erase exports + munmap()"
    Unmounted --> [*]
    Rejected --> [*]
```

---

## 7. Layer 3: The Allocator Trio & Static Scene Bypass (`StaticTileBlob`)

In `Engine/Core/Memory.hpp`, OrraMetal deliberately avoids calling global `malloc`/`new` inside hot simulation, streaming, or render loops. Instead, it provides **three purpose-built allocators** (configured via `Engine/Config/Core/memory_config.json`) plus **`StaticTileBlob`** for static scenery:

### 7.1 `Arena` + `ArenaScope` (Linear Per-Frame Scratch)
- **What it is:** A single 128-byte cache-line-aligned buffer (`default_arena_capacity_bytes = 4 MiB`).
- **Operations:** `allocate(bytes, align)`, `make<T>(args...)`, `allocArray<T>(count)` (pointer bump — ~1 ns!), `mark()`, `rewind(marker)`, `reset()`, `peak()`.
- **RAII safety:** `ArenaScope scope(arena);` saves the cursor on entry and rewinds automatically on scope exit — **zero leaks, zero fragmentation, zero `free()` calls**.
- **Use for:** Per-frame command lists, broadphase query scratch arrays, temporary culling visible lists, debug geometry.

### 7.2 `SlabPool<BlockBytes, Alignment>` (Fixed-Size Streaming & I/O Blocks)
- **What it is:** Pre-reserved array of identical 4 KiB-aligned blocks (default `BlockBytes = 64 KiB`, matching sequential NVMe I/O & LZ4 decompression boundaries).
- **Operations:** `acquire()` and `release(ptr)` in strict **O(1)** via an intrusive-index free list (`nextFree`), with `usedBlocks()`, `capacityBlocks()`, `usedBytes()`.
- **Use for:** Async decompression buffers, streaming read staging slots, fixed-size render upload pages. **Guaranteed 0% external fragmentation.**

### 7.3 `RelocatableHeap` (Long-Lived Assets With Zero-Stall Background Defragmentation)
- **What it is:** A **Two-Level Segregated Fit (TLSF)** O(1) allocator (`kMinShift = 4` -> 16 B granularity; 32 first-level bins x 16 linear second-level sub-bins covering 16 B..64 GiB) paired with an 8-byte generational **`RelocatableHandle { index, generation }`** indirection table.
- **Operations:**
  - `allocate(bytes, align)` -> `RelocatableHandle` (O(1) TLSF lookup + immediate neighbor coalescing on `free()`).
  - `resolve(handle)` / `resolveAs<T>(TypedHandle<T>)` -> live `void*` / `T*` (`nullptr` if handle is stale!).
  - `pin(handle, true)` / `pin(handle, false)` -> temporarily prevents defragmentation from moving a block while Metal DMA or a worker thread holds a raw address.
  - `defragmentStep(budgetBytes, onRelocate)` -> slides unpinned live blocks left into adjacent free holes, bounded strictly by `budgetBytes` (default `64 KiB/frame`) so compaction **never** causes a frame hitch!
  - `stats()` -> `{ totalBytes, liveBytes, largestFreeBlock, freeHoleCount, fragmentationRatio }`.

### 7.4 `StaticTileBlob` (`"1OST"`) — Bypassing ECS Completely for Static Scenery

From `Engine/Core/StaticTileBlob.hpp`: immovable world geometry (streets, buildings, cliffs, docks) is cooked offline via `StaticTileCooker::cook(...)` into one immutable binary parcel whose header *also* uses 4-byte `OffsetPtr<T>` fields (`vertices`, `indices`, `clusters`, `bvhNodes`, `occluders`) so static tiles slide cleanly during `RelocatableHeap::defragmentStep()`:

```text
StaticTileBlob ("1OST") Binary Parcel Layout (16 B / 128 B cache-line aligned):
+==============================================================================+
| StaticTileHeader (magic="1OST", tileX/Y, lodLevel, anchorCm, boundsMin/Max,  |
|   counts, OffsetPtr<PackedStaticVertex>, OffsetPtr<uint32_t>,                |
|   OffsetPtr<TileClusterBatch>, OffsetPtr<QBVH4Node>, OffsetPtr<Occluder>,    |
|   crc32)                                                                     |
+------------------------------------------------------------------------------+
| PackedStaticVertex[vertexCount]  (24 B each -- 2.67x smaller than 64 B!)     |
+------------------------------------------------------------------------------+
| uint32_t indices[indexCount]     (4 B each)                                  |
+------------------------------------------------------------------------------+
| [Pad to 128 B cache line]                                                    |
| TileClusterBatch[clusterCount]   (64 B each: bounds, LOD range, filterBits)  |
+------------------------------------------------------------------------------+
| QBVH4Node[bvhNodeCount]          (128 B = 1 M5 Max cache line! 4-wide NEON)  |
+------------------------------------------------------------------------------+
| TileOccluderQuad[occluderCount]  (64 B each: coarse software occluders)      |
+==============================================================================+
```

| Structure Inside `StaticTileBlob` | Exact Size | Why It Matters |
|---|---|---|
| `StaticTileHeader` | Header with 5 `OffsetPtr<T>` fields | Magic `0x54534F31u` (`"1OST"`), `tileX`/`tileY`/`lodLevel`, `anchorCm`, total AABB, `OffsetPtr` tables, CRC32 |
| `PackedStaticVertex` | **`24 B`** (`2.67x` smaller than 64 B `Vertex`) | `int16_t px, py, pz` (0.1 mm–1 mm local precision), `uint16_t materialId`, `int16_t nx, ny, nz` snorm16, `uint16_t flags`, `uint16_t u, v` unorm16, `uint32_t colorRgba8` |
| `TileClusterBatch` | **`64 B`** | Pre-sorted draw batches: `boundsMin/Max`, `lodMinDistCm/lodMaxDistCm`, `firstIndex/indexCount/baseVertex`, `surfaceDomain`, `filterBits` (`bit0`=main, `bit1`=shadow, `bit2`=reflection, `bit3`=parentProxy) |
| `alignas(128) QBVH4Node` | **`128 B`** (= 1 M5 Max cache line!) | SoA min/max XYZ for 4 children -> `testQBVH4FrustumNEON` / `cullTileFrustumNEON` evaluates 4 AABBs simultaneously via ARM64 NEON `float32x4_t`! |
| `TileOccluderQuad` | `80 B` | Coarse 4-corner occluder quads (`corners[4]`, `areaCm2`) for early software depth rejection |

`SpatialRingStreamer` maintains concentric LOD rings around the camera (`lod0_radius = 1`, `lod1_radius = 3`, `lod2_radius = 5`, `max_commits_per_frame = 4` in `Engine/Config/Core/static_tile_blob_config.json`), scheduling missing parcels closest-first on the async I/O lane and evicting distant parcels in **one single O(1) `heap.free()` call**:

```text
SpatialRingStreamer Concentric LOD Rings Around Camera Tile (C):

  2 2 2 2 2 2 2 2 2 2 2    Ring 0 (radius 1, 3x3):   LOD0 full masonry & micro-detail
  2 2 1 1 1 1 1 1 1 2 2    Ring 1 (radius 3, 7x7):   LOD1 simplified clusters
  2 2 1 1 0 0 0 1 1 2 2    Ring 2 (radius 5, 11x11): LOD2 distant skyline proxies
  2 2 1 1 0 C 0 1 1 2 2    Outside radius 5:         Evicted in 1 heap.free() call!
  2 2 1 1 0 0 0 1 1 2 2
  2 2 1 1 1 1 1 1 1 2 2    Commits capped at max_commits_per_frame (default 4)
  2 2 2 2 2 2 2 2 2 2 2    so sprinting across tile borders NEVER causes a hitch!
```

---

## 8. Decision Tree: Which Storage or Allocator Primitive Should I Use?

Whenever you introduce a new data type or asset into OrraMetal, walk this decision tree from top to bottom:

```mermaid
flowchart TD
    Start["You need to store data in OrraMetal"] --> Q1{"Does it live longer than\none function / one frame?"}
    Q1 -- "No: scratch / temp list" --> R_Arena["Use Arena + ArenaScope\n(Engine/Core/Memory.hpp)\n~1 ns bump alloc, 0 leaks"]

    Q1 -- "Yes: multi-frame lifetime" --> Q2{"Is it a fixed-size I/O\nor decompression buffer?"}
    Q2 -- "Yes: uniform 64 KiB pages" --> R_Slab["Use SlabPool (64 KiB, 4 KiB align)\n(Engine/Core/Memory.hpp)\nO(1), 0% fragmentation"]

    Q2 -- "No" --> Q3{"Is it immutable authored data\nor mutable per-actor runtime state?"}

    Q3 -- "Mutable runtime state" --> Q4{"Attached to a live actor\nor paired with a shared Resource?"}
    Q4 -- "Attached to actor" --> R_ECS["Put plain struct in Registry Pool\n(See Chapter 3: Entities & Traits)"]
    Q4 -- "Blueprint + State/Variant/Mutation" --> R_Inst["Use Instance(Data, State, Variant, Mutation)\n(Engine/Core/Resource.hpp)\nno_unique_address = 0 B when unused"]

    Q3 -- "Immutable authored data" --> Q5{"Massive immovable\nworld scenery geometry?"}
    Q5 -- "Yes: masonry, terrain, walls" --> R_Tile["Cook StaticTileBlob ('1OST') +\nSpatialRingStreamer (bypasses ECS!)"]

    Q5 -- "No: shared asset / table" --> Q6{"Small cross-platform stream\nor runtime-streamed C++ graph?"}
    Q6 -- "Small portable stream" --> R_ORR1["Use ORR1 + resources::Reader\n(No host struct padding ABI)"]
    Q6 -- "Runtime asset / binary pack" --> R_Core["Cook CoreFile ('OCF1') + OffsetPtr +\nCoreStreamer -> RelocatableHeap / mmap"]
```

---

## 9. Real Subsystem Splits Across OrraMetal

Every major OrraMetal engine subsystem already follows the exact Resource vs. Instance split you just learned. Inspect these three live headers to see the pattern in action:

| Subsystem & Header | Immutable `Resource` (Shared Blueprint — 0 Copy!) | Mutable `Instance` / Runtime State (Tiny Per-Actor RAM) | Memory Saved |
|---|---|---|---|
| **Breakable Armor & Weakpoints** (`Engine/Combat/PartBreakSystem.hpp`) | `PartBreakArchetypeResource`: `Uuid`, `PartDefinition` array (local OBBs, tear thresholds, armor thickness, material IDs, detachment impulse scales) | `PartBreakState`: per-part `uint16_t` integrity + bitmasks (`detachedMask`, `exposedMask`) — **`<= 2,048 B` for a 16-part boss** (~128 B/part!) | 50 armored machines share 1 archetype resource |
| **Structural Destruction** (`Engine/World/Destruction/DestructionSystem.hpp`) | `StructuralTopologyResource`: static cell graph, bond strengths, support anchor mask, precomputed fragment bounds | `DestructibleInstance`: `uint64_t intactMask[2]` (128 cells in **16 bytes**!) + damage accumulator — **~76 bytes per 128-cell building** | `100x+` leaner than per-chunk Chaos rigid objects |
| **Compiled NodeGraphs** (`Engine/Graph/Program.hpp`) | `Resource<Program>` (`const Uuid uuid`, `const Program { name, domain, schemaHash }`) | `Playback<State> = Instance<Program, State>` (holds `const Resource<Program>* base` + minimal spring/blend state) | Thousands of VFX/audio/anim voices share 1 compiled program |

---

## 10. Progressive Code Walkthrough: Level 1 -> Level 2 -> Production Pattern

Every line below uses exact live types from `Engine/Core/Resource.hpp`, `Engine/Core/CoreFile.hpp`, `Engine/Core/Memory.hpp`, and `Engine/Core/StaticTileBlob.hpp`.

### Level 1: `Resource<Data>`, Cursorless `Variation` & Zero-Cost `Instance`

Let's define one immutable `LanternBlueprint` shared across 1,000 street lanterns where every lantern gets deterministic, streaming-order-independent weathering without duplicating the blueprint:

```cpp
#include "Engine/Core/Resource.hpp"
#include <cstdio>
#include <vector>

using namespace engine::core;

struct LanternBlueprint {
    float maxOilLitres = 1.25f;
    float burnRateLitresPerSec = 0.0004f;
    uint32_t materialId = 14u; // Aged wrought iron
};

struct LanternState {
    float oilLitres = 1.25f;
    bool lit = true;
};

struct LanternVariant {
    float sootTint = 0.0f;      // [0, 1)
    uint32_t glassPaneStyle = 0; // [0..3]
};

static constexpr Uuid kLanternUuid{{
    0x4a, 0x71, 0x9c, 0x10, 0x22, 0xb8, 0x4e, 0x05,
    0x81, 0x3f, 0x62, 0xd4, 0x90, 0x01, 0xaa, 0x55
}};

int main() {
    // 1. ONE immutable blueprint in read-only memory
    const Resource<LanternBlueprint> blueprint{ kLanternUuid, LanternBlueprint{} };

    // 2. Verify [[no_unique_address]] zero-overhead guarantee for plain instances
    using MinimalLantern = Instance<LanternBlueprint, LanternState>; // CommonVariant + NoMutation = 0 B!
    static_assert( sizeof( MinimalLantern ) == sizeof( const Resource<LanternBlueprint>* ) + sizeof( LanternState ) );

    // 3. Spawn 1,000 lanterns with deterministic, cursorless Variation
    constexpr uint64_t kWorldSeed = 0x20260719ULL;
    constexpr uint64_t kDistrictOwner = 42ULL;
    std::vector<Instance<LanternBlueprint, LanternState, LanternVariant>> lanterns;
    lanterns.reserve( 1000 );

    for ( uint64_t authoredKey = 1; authoredKey <= 1000; ++authoredKey ) {
        const Variation v = Variation::at( blueprint.uuid, kWorldSeed, kDistrictOwner, authoredKey );
        LanternVariant traits{
            .sootTint       = v.unit( /*feature=*/ 101u ),
            .glassPaneStyle = v.pick( /*feature=*/ 102u, /*count=*/ 4u ),
        };
        lanterns.emplace_back( &blueprint, LanternState{ blueprint.data.maxOilLitres, true }, traits );
    }

    // Prove order independence: recomputing #777 directly gives bitwise identical traits!
    const Variation check777 = Variation::at( blueprint.uuid, kWorldSeed, kDistrictOwner, 777ULL );
    const auto& l777 = lanterns[776];
    std::printf( "Lantern #777 soot=%.6f (recomputed=%.6f) style=%u (recomputed=%u)\n",
                 l777.variant.sootTint, check777.unit( 101u ),
                 l777.variant.glassPaneStyle, check777.pick( 102u, 4u ) );
    return 0;
}
```

---

### Level 2: Linked `OCF1` `CoreFile`s, Bottom-Up Mounting & Defrag-Safe `OffsetPtr<T>`

Now cook two real binary `OCF1` files — a **Material Table** (`kMatFileUuid`) and a **Prop Mesh Blueprint** (`kPropFileUuid`) that links to it via `UuidLink` and holds an internal `OffsetPtr<float>` array — mount them bottom-up into `RelocatableHeap`, and prove `OffsetPtr<T>` survives heap compaction untouched:

```cpp
#include "Engine/Core/CoreFile.hpp"
#include <cstdio>
#include <unordered_map>

using namespace engine::core;

struct MaterialSpec {
    float roughness = 0.45f;
    float porosity  = 0.18f;
};

struct PropAssetHeader {
    uint32_t sampleCount = 0;
    OffsetPtr<float> lodDistancesCm{}; // 4-byte self-relative pointer (survives defrag!)
    UuidLink materialRef{};            // 32-byte cross-file handle (resolved on mount!)
};

static constexpr Uuid makeTestUuid( uint8_t tag ) {
    return Uuid{{ 0x10, 0x20, 0x30, 0x40, 0x50, 0x60, 0x70, 0x80,
                  0x90, 0xa0, 0xb0, 0xc0, 0xd0, 0xe0, 0xf0, tag }};
}

int main() {
    const Uuid kMatFileUuid   = makeTestUuid( 0x01 );
    const Uuid kMatExportUuid = makeTestUuid( 0x02 );
    const Uuid kPropFileUuid  = makeTestUuid( 0x03 );
    const Uuid kPropExportUuid= makeTestUuid( 0x04 );

    // --- OFFLINE COOK STEP ---
    // 1. Cook dependency CoreFile: MaterialSpec
    CoreFileBuilder matBuilder( kMatFileUuid );
    matBuilder.writeObject( MaterialSpec{ 0.32f, 0.24f }, kMatExportUuid );
    const std::vector<uint8_t> matBlob = matBuilder.build();

    // 2. Cook dependent CoreFile: PropAssetHeader + 3 float LOD distances linked via OffsetPtr
    CoreFileBuilder propBuilder( kPropFileUuid );
    PropAssetHeader hdr{};
    hdr.sampleCount = 3;
    const uint32_t hdrOff  = propBuilder.writeObject( hdr, kPropExportUuid );
    const uint32_t distOff = propBuilder.reserveBytes( sizeof( float ) * 3, alignof( float ) );
    // Link internal OffsetPtr<float> field -> distOff
    propBuilder.linkOffset( hdrOff + uint32_t( offsetof( PropAssetHeader, lodDistancesCm ) ), distOff );
    // Register cross-file UuidLink import -> kMatExportUuid
    propBuilder.addImport( hdrOff + uint32_t( offsetof( PropAssetHeader, materialRef ) ), kMatExportUuid );
    std::vector<uint8_t> propBlob = propBuilder.build();

    // Populate the 3 LOD distances inside payload (or write via writeObject before build!)
    // Better pattern: write the POD array directly with writeObject so CRC32 covers it automatically:
    CoreFileBuilder propBuilderClean( kPropFileUuid );
    struct LodTable { float cm[3]; };
    const uint32_t cleanHdrOff  = propBuilderClean.writeObject( hdr, kPropExportUuid );
    const uint32_t cleanLodOff  = propBuilderClean.writeObject( LodTable{{ 800.f, 2400.f, 6400.f }} );
    propBuilderClean.linkOffset(
        cleanHdrOff + uint32_t( offsetof( PropAssetHeader, lodDistancesCm ) ), cleanLodOff );
    propBuilderClean.addImport(
        cleanHdrOff + uint32_t( offsetof( PropAssetHeader, materialRef ) ), kMatExportUuid );
    propBlob = propBuilderClean.build();

    // --- RUNTIME STREAMING STEP ---
    RelocatableHeap heap( 2u * 1024u * 1024u ); // 2 MiB relocatable streaming heap
    GlobalUuidTable uuidTable;
    VTableRegistry vtables;
    CoreStreamer streamer( heap, uuidTable, vtables );

    // Map any file or export UUID -> cooked blob bytes for bottom-up topological planning
    auto lookupBlob = [&]( const Uuid& id ) -> std::span<const uint8_t> {
        if ( id == kMatFileUuid || id == kMatExportUuid ) return matBlob;
        if ( id == kPropFileUuid || id == kPropExportUuid ) return propBlob;
        return {};
    };

    // Strict bottom-up order guarantees kMatExportUuid mounts BEFORE kPropFileUuid!
    const std::vector<Uuid> loadOrder = CoreStreamer::bottomUpOrder( kPropFileUuid, lookupBlob );
    for ( const Uuid& id : loadOrder )
        (void)streamer.mountInPlace( lookupBlob( id ) );

    // Allocate & free a dummy block before the prop to create a hole, then run defragmentation!
    const RelocatableHandle hole = heap.allocate( 4096, 16 );
    heap.free( hole );
    heap.defragmentStep( 64u * 1024u ); // Slides blobs toward arena base!

    // Resolve the prop through GlobalUuidTable -> OffsetPtr & UuidLink BOTH still work!
    const auto* prop = static_cast<const PropAssetHeader*>(
        uuidTable.resolveAddress( kPropExportUuid, heap ) );
    const auto* matBase = static_cast<const uint8_t*>( heap.resolve( prop->materialRef.resolved ) );
    const auto* mat = reinterpret_cast<const MaterialSpec*>( matBase + prop->materialRef.targetOffset );

    std::printf( "Mounted %u files (%zu B meta). LOD[0]=%.0f cm, Material roughness=%.2f\n",
                 streamer.memoryStats().mountedFileCount,
                 streamer.memoryStats().mountedMetaBytes,
                 prop->lodDistancesCm.get()[0],
                 mat->roughness );

    // Clean teardown in reverse order
    streamer.unmount( kPropFileUuid );
    streamer.unmount( kMatFileUuid );
    return 0;
}
```

**Notice three production-grade guarantees in Level 2:**
1. **`CoreFileBuilder::build()`** computed the ARM64 hardware CRC32 automatically; `mountInPlace` verified it via PMULL+EOR3 dual-CRC32 before touching the heap.
2. **`bottomUpOrder`** guaranteed the material dependency mounted first — if you deleted `matBlob` or introduced a cycle, it throws immediately rather than mounting dangling links.
3. Even after `defragmentStep` moved memory, **`prop->lodDistancesCm.get()`** and **`heap.resolve(prop->materialRef.resolved)`** resolved cleanly with zero pointer patching!

---

### Level 3: Production Pattern — Config-Backed `RelocatableHeap`, `ArenaScope`, `StaticTileBlob` & NEON Frustum Culling

In a real scene, immovable architecture skips ECS completely via `StaticTileCooker` + `RelocatableHeap` + `cullTileFrustumNEON`, while per-frame visible draw lists live in a zero-leak `ArenaScope`:

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Memory.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include <cstdio>
#include <vector>

using namespace engine::core;

int main() {
    // 1. Load mirrored memory defaults from Engine/Config/Core/memory_config.json
    ConfigRegistry configs;
    const auto& memCfg = *requireConfigOrThrow( MemoryConfig::loadDefaultConfig( configs ) );
    RelocatableHeap tileHeap( memCfg );
    Arena frameScratch( memCfg );

    // 2. Cook one 2-triangle static courtyard tile (24 B quantized verts + 128 B QBVH4!)
    constexpr uint16_t kFilterMain   = 0x1u; // bit 0: main pass
    constexpr uint16_t kFilterShadow = 0x2u; // bit 1: shadow pass

    std::vector<PackedStaticVertex> verts = {
        {    0,    0, 0, /*materialId=*/ 12u, 0, 0, 32767, /*flags=*/ 0u,     0,     0, 0xFFFFFFFFu },
        { 1000,    0, 0, /*materialId=*/ 12u, 0, 0, 32767, /*flags=*/ 0u, 65535,     0, 0xFFFFFFFFu },
        { 1000, 1000, 0, /*materialId=*/ 12u, 0, 0, 32767, /*flags=*/ 0u, 65535, 65535, 0xFFFFFFFFu },
        {    0, 1000, 0, /*materialId=*/ 12u, 0, 0, 32767, /*flags=*/ 0u,     0, 65535, 0xFFFFFFFFu },
    };
    std::vector<uint32_t> indices = { 0, 1, 2, 0, 2, 3 };

    TileClusterBatch cluster{};
    cluster.boundsMin     = { 0.f, 0.f, -5.f };
    cluster.boundsMax     = { 1000.f, 1000.f, 5.f };
    cluster.lodMinDistCm  = 0.f;
    cluster.lodMaxDistCm  = 25000.f;
    cluster.firstIndex    = 0;
    cluster.indexCount    = 6;
    cluster.baseVertex    = 0;
    cluster.surfaceDomain = 1u;
    cluster.filterBits    = kFilterMain | kFilterShadow;

    const std::vector<uint8_t> cookedTile = StaticTileCooker::cook(
        /*tileX=*/ 0, /*tileY=*/ 0, /*lod=*/ 0, /*anchorCm=*/ { 0.f, 0.f, 0.f },
        verts, indices, { cluster } );

    // 3. Upload the entire tile into ONE TypedHandle<StaticTileHeader> (0 ECS entities!)
    const TypedHandle<StaticTileHeader> tileHandle{
        tileHeap.allocate( cookedTile.size(), kCacheLine )
    };
    std::memcpy( tileHeap.resolve( tileHandle.raw ), cookedTile.data(), cookedTile.size() );

    // 4. Per-frame culling using ArenaScope (0 heap allocs, automatic O(1) rewind!)
    {
        ArenaScope frameScope( frameScratch );
        const StaticTileHeader* tileHdr = tileHeap.resolveAs( tileHandle );

        // Build wide-open frustum planes (n.x, n.y, n.z, d) where dot(n, p) + d >= 0 is inside
        const simd_float4 widePlanes[6] = {
            {  1.f,  0.f,  0.f, 5000.f }, { -1.f,  0.f,  0.f, 5000.f },
            {  0.f,  1.f,  0.f, 5000.f }, {  0.f, -1.f,  0.f, 5000.f },
            {  0.f,  0.f,  1.f, 5000.f }, {  0.f,  0.f, -1.f, 5000.f },
        };

        // Scratch staging array in frame Arena (freed automatically at end of scope!)
        auto* drawClusters = frameScratch.allocArray<const TileClusterBatch*>( tileHdr->clusterCount );
        size_t visibleCount = 0;

        cullTileFrustumNEON( *tileHdr, widePlanes, tileHdr->anchorCm, kFilterMain,
            [&]( const TileClusterBatch& visible ) {
                drawClusters[visibleCount++] = &visible;
            } );

        std::printf( "Tile (0,0) cooked=%zu B, QBVH4 visible clusters=%zu, scratch peak=%zu B\n",
                     cookedTile.size(), visibleCount, frameScratch.peak() );
    }

    // 5. Evict the entire courtyard tile in ONE O(1) free!
    tileHeap.free( tileHandle.raw );
    return 0;
}
```

### Bonus Pattern: Live Blueprint Reload Without Losing `Mutation` + Parallel District Mounting

Two real-world workflows tie Resources and CoreFiles together in production:

1. **Hot-reloading a `Resource<Data>` while keeping per-instance scars (`Instance::mutation`):** Because `Instance` separates immutable `base`, transient `state`, birthmark `variant`, and persistent `mutation`, swapping a revised blueprint preserves earned gameplay history cleanly:

```cpp
struct ShieldBlueprint {
    float maxIntegrity = 100.f;
    float steelDensityKgM3 = 7850.f;
};
struct ShieldState    { float currentIntegrity = 100.f; float heatK = 293.15f; };
struct ShieldMutation { uint32_t dentBitmask = 0u; uint32_t ownerCrestId = 0u; };

// Original blueprint -> player earns 2 dents during combat
const Resource<ShieldBlueprint> v1{ kLanternUuid, ShieldBlueprint{ 100.f, 7850.f } };
Instance<ShieldBlueprint, ShieldState, CommonVariant, ShieldMutation> shield(
    &v1, ShieldState{ 62.f, 310.f }, {}, ShieldMutation{ 0b0101u, 7u } );

// Designer rebalances maxIntegrity 100 -> 140 in v2 and reloads the resource:
const Resource<ShieldBlueprint> v2{ kLanternUuid, ShieldBlueprint{ 140.f, 7850.f } };
shield.base = &v2; // Blueprint updated! shield.mutation.dentBitmask (0b0101) & crest stay intact!
```

2. **Streaming 16+ district CoreFiles in ONE fused L1D-hot parallel pass (`mountBatchParallel`):** When loading a streaming zone (`n >= 4` files), pass the entire ordered `std::span<const std::span<const uint8_t>>` batch into `CoreStreamer::mountBatchParallel(...)`:

```cpp
// Phase 1: Reserves 64 B-aligned offsets inside ONE single RelocatableHeap SlabGroup.
// Phase 2: Across adaptive SuperCluster / AllCores threads, runs ONE fused L1D-hot pass:
//          PMULL-CRC32 -> immediate L1D-hot memcpy -> immediate L1D-hot vtable patch!
// Phase 3: Commits exports & resolves UuidLinks strictly bottom-up with exact rollback on error.
std::vector<std::span<const uint8_t>> orderedBlobs = /* sorted via bottomUpOrder */;
std::vector<RelocatableHandle> handles;
streamer.mountBatchParallel( orderedBlobs, /*expectedRawCrcs=*/ {}, /*checkExpectedRawCrc=*/ false, handles );

const auto mem = streamer.memoryStats();
std::printf( "Mounted %u files inside %u slab group(s) (meta=%zu B, heap=%zu B)\n",
             mem.mountedFileCount, mem.activeSlabGroups, mem.mountedMetaBytes, mem.heapUsedBytes );
```

When the player leaves that district and calls `streamer.unmountBatch(zoneFileUuids)`, every file decrements its `SlabGroup::liveFiles` counter; when the last file in the group unmounts, the **entire slab releases back to `RelocatableHeap` in one O(1) free**!

**Compile & run any Chapter 2 example directly:**

```sh
xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror \
  -IOrraMetal/Engine/Compat \
  -IAliceSlop/Source/AliceSlop \
  -IOrraMetal \
  -IOrraMetal/Engine/Core \
  ch2_example.cpp -o /tmp/ch2_example && /tmp/ch2_example
```

---

## 11. What NOT to Do: Six Resource & Memory Anti-Patterns

| Anti-Pattern | Why It Breaks OrraMetal | Do This Instead |
|---|---|---|
| **1. Storing raw pointers (`const MyAsset*`) to `RelocatableHeap` blobs across frames** | The moment `defragmentStep()` slides that blob left to close a hole, your cached raw pointer silently points into another asset or freed memory! | Store the 8-byte `RelocatableHandle` (or `TypedHandle<T>` / `UuidLink`), call `heap.resolve(h)` when needed, and `pin(h, true)` / `pin(h, false)` only across active DMA reads. |
| **2. Using `std::mt19937` or `rand()` for procedural asset variation** | Streaming order, parallel worker scheduling, or adding one new artist trait shifts every downstream object's appearance. | Use cursorless `Variation::at(uuid, worldSeed, owner, authoredKey)` with stable feature IDs. |
| **3. Embedding raw `T*` pointers or `std::vector` inside cooked `OCF1` structs** | Raw pointers break across ASLR/defrag and `std::vector` heap pointers are meaningless on disk. | Store contiguous inline arrays reached via 4-byte `OffsetPtr<T>` and cross-file references via 32-byte `UuidLink`. |
| **4. Calling `new` / `std::vector` growth inside 120 Hz ticks or frustum culling** | Causes heap lock contention across 18 cores and breaks deterministic frame pacing. | Allocate per-frame scratch from `Arena` + `ArenaScope`, or reuse pre-reserved member scratch vectors (like `SpatialRingStreamer::commitBatchScratch`). |
| **5. Copying `Resource<Data>` fields into every spawned actor "just in case"** | Multiplies memory by instance count (`50x`–`1,000x`) and breaks live blueprint hot-reloading. | Keep a `const Resource<Data>*` inside `Instance<Data, State, Variant, Mutation>` and store only minimal deltas in `state` or `mutation`. |
| **6. Using nil `Uuid{}` as a placeholder for unauthored assets** | Masks missing asset bugs until late production and silently draws substitutes. | Let `Resource`, `Instance`, `Variation::at`, and `CoreFileBuilder` reject nil UUIDs loudly at construction time. |

---

### Quick-Reference Cheat Sheet: Exact Sizes & Complexity Guarantees

| Primitive | Header | Exact Size / Alignment | Time Complexity & Key Invariant |
|---|---|---|---|
| `Uuid` | `Resource.hpp` | `16 B` | `explicit operator bool()` rejects nil UUIDs everywhere |
| `Resource<Data>` | `Resource.hpp` | `16 B + sizeof(Data)` | `const uuid`, `const data` — compiler-enforced immutability |
| `Variation` | `Resource.hpp` | `8 B` (`uint64_t key`) | `O(1)` Stafford `mix13`, cursorless, order-independent |
| `Instance<D,S,V,M>` | `Resource.hpp` | `8 B + sizeof(S) + [V] + [M]` | `[[no_unique_address]]` -> `0 B` for `CommonVariant`/`NoMutation` |
| `OffsetPtr<T>` | `CoreFile.hpp` | `4 B` (`int32_t delta`) | Self-relative; invariant under `RelocatableHeap` defrag |
| `UuidLink` | `CoreFile.hpp` | `32 B` | Cross-file `Uuid` + live `RelocatableHandle` + offset |
| `CoreFileHeader` | `CoreFile.hpp` | `72 B` | Magic `"OCF1"`, 16 B aligned sections, PMULL+EOR3 CRC32 |
| `CoreExport` / `CoreImport` / `CoreVTablePatch` | `CoreFile.hpp` | `32 B` / `24 B` / `16 B` | Bottom-up DFS mount, ASLR-safe vtable patching |
| `CoreStreamer::MountedFile` | `CoreFile.hpp` | `56 B` (0 inner vectors) | `>20x` leaner than UE 5.9 `UPackage` metadata |
| `RelocatableHandle` / `TypedHandle<T>` | `Memory.hpp` | `8 B` (`index`, `generation`) | Generational safety + O(1) TLSF alloc/free + sliding defrag |
| `Arena` + `ArenaScope` | `Memory.hpp` | `128 B`-aligned slab | `~1 ns` bump alloc, `O(1)` RAII scope rewind, `0` leaks |
| `SlabPool<64 KiB, 4096>` | `Memory.hpp` | `4 KiB`-aligned blocks | `O(1)` acquire/release, `0%` external fragmentation |
| `PackedStaticVertex` / `TileClusterBatch` / `QBVH4Node` | `StaticTileBlob.hpp` | `24 B` / `64 B` / `128 B` | Bypasses ECS completely; 4-wide NEON frustum culling |

### Day-One Troubleshooting: Five Common Resource & Streaming Symptoms

| Symptom | Most Likely Cause | Immediate Fix |
|---|---|---|
| `std::invalid_argument("instance requires a named resource")` | Passed `nullptr` or nil `Uuid{}` into `Instance` / `Variation::at` / `CoreFileBuilder` | Assign a non-nil RFC 4122 16-byte `Uuid` (or UUIDv5 from asset name) |
| `validateBlobWithRawCrc()` returns `false` | Modified payload bytes after `CoreFileBuilder::build()`, or truncated read | Re-cook via `CoreFileBuilder::build()` so CRC32 covers the final byte stream |
| `bottomUpOrder()` throws `"Cyclic CoreFile dependency graph"` | Asset A's `CoreImport` points to B while B imports A | Break cycles by extracting the shared table into a third leaf `CoreFile` C |
| `heap.stats().fragmentationRatio` never drops after `defragmentStep()` | Forgot to release `heap.pin(handle, false)` after a GPU/DMA read | Pair every `pin(h, true)` with `pin(h, false)` in an RAII guard |
| Crash reading an asset pointer after streaming a new zone | Cached raw `const T*` across frames instead of `RelocatableHandle` / `UuidLink` | Resolve through `heap.resolve(handle)` or `uuidTable.resolveAddress(uuid, heap)` |

---

## 12. Where to Go Next

Now that you know how immutable blueprints, cursorless variation, `OCF1` binary blobs, relocatable heaps, and static scenery parcels work, you are ready to build dynamic worlds on top of them!

### Next in Foundations (Recommended Onboarding Path)
- **Next Chapter:** [Chapter 3: Entities, Components & Traits](03_EntitiesComponentsAndTraits.md) — learn how 8-byte `Entity` handles compose opt-in components, query capabilities via `ComponentTraits`, and route typed messages with `0 bytes` paid for unused systems.
- **Previous Chapter:** [Chapter 1: The OrraMetal Mental Model & Decima Philosophy](01_MentalModelAndDecimaPhilosophy.md)
- [Chapter 4: Typed Effects, Messages & Independent Ticks](04_TypedEffectsMessagesAndIndependentTicks.md)
- [Chapter 5: NodeGraph First Principles](05_NodeGraphFirstPrinciples.md)
- [Chapter 6: Config, Data-Driven Defaults & Your First Project](06_ConfigDataDrivenDefaultsAndFirstProject.md)

### Deep Reference Manuals
- **Core Resources & Memory:** [CoreFile, StaticTiles & Scene](../Core/CoreFileStaticTilesAndScene.md) · [Entity, Resource & Host Reference](../Core/EntityAndComponentModel.md) · [Jobs, AllCore & Memory](../Core/JobsAllCoreAndMemory.md)
- **Streaming & Binary Packs:** [View-Dependent Streaming Manual](../Streaming/ViewDependentStreaming.md) · [Texture & Asset Streaming Reference](../Streaming/TextureAndAssetStreaming.md) · [Shader Pipeline & PSO Streaming Reference](../Streaming/ShaderPipelineAndPsoStreaming.md)
- **Offline Cooking & Validation:** [Cooker, Bridges & Validation](../Cooker/CookerBridgesAndValidation.md)
- **Real Subsystem Splits:** [Combat Timeline, Posture & PartBreak](../Combat/CombatTimelinePostureAndPartBreak.md) · [Ability System Manual](../Gameplay/AbilitySystemManual.md) · [Multi-Scale Deformation Manual](../Physics/Deformation/MultiScaleDeformationManual.md)
