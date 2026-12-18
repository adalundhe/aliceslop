# OrraMetal `OCF1` CoreFiles, `StaticTileBlob` Spatial Streaming & `Scene` Reference Manual

> **Scope:** Authoritative studio reference for `Engine/Core/CoreFile.hpp`, `Engine/Core/StaticTileBlob.hpp`, `Engine/Core/Scene.hpp`, the shared Unreal-compatibility math shim `Engine/Compat/CoreMinimal.h`, and their mirrored JSON schemas `Engine/Config/Core/static_tile_blob_config.json` and `Engine/Config/Core/scene_config.json`.
>
> **Build & Include Contract:** C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`), `-IOrraMetal`, `-IOrraMetal/Engine/Compat` (for `CoreMinimal.h`), and `-IAliceSlop/Source/AliceSlop` (for `OrraResources/OrraResource.h`). Exploits Apple Silicon ARM64 `PMULL` + `SHA3 EOR3` (`veor3q_u64`) + hardware `__crc32d`/`__crc32cd` + 4-wide NEON SIMD (`vaddvq_u32`, `vbslq_f32`, `vfmaq_f32`) + POSIX `mmap`/`munmap`.
>
> **Hardware Baseline:** Verified on Apple M5 Max (`92–99 GB/s` Hybrid192 CRC32 validation, `82 ns` zero-copy read-only POD `OCF1` mount, `3.51 µs` per 16 KiB `OCF1` CRC32+mmap mount vs. `~250 µs` UE 5.9 `UObject::PostLoad` = `71.2x` faster; `0.21 µs` p50 per-frame spatial ring tick across 32 tiles vs. `~600 µs` UE 5.9 = `2,871x` faster).

---

## Table of Contents

1. [Decima Asset Streaming Architecture Overview](#1-decima-asset-streaming-architecture-overview)
2. [`OCF1` In-Place Binary Serialization & Wire Format (`CoreFile.hpp`)](#2-ocf1-in-place-binary-serialization--wire-format-corefilehpp)
3. [ARM64 `Hybrid192` PMULL+EOR3 + `__crc32d` Single-Pass Dual-CRC32 Engine](#3-arm64-hybrid192-pmulleor3--__crc32d-single-pass-dual-crc32-engine)
4. [`CoreStreamer`: Bottom-Up DAG, Single-Slab Parallel Mount & Zero-Copy `mmap` Mount](#4-corestreamer-bottom-up-dag-single-slab-parallel-mount--zero-copy-mmap-mount)
5. [`StaticTileBlob` (`1OST`), 128 B NEON `QBVH4Node` & `SpatialRingStreamer` (`StaticTileBlob.hpp`)](#5-statictileblob-1ost-128-b-neon-qbvh4node--spatialringstreamer-statictileblobhpp)
6. [Canonical World Coordinate System, 64 B `Vertex` & Unbounded `Mesh` (`Scene.hpp`)](#6-canonical-world-coordinate-system-64-b-vertex--unbounded-mesh-scenehpp)
7. [Complete API Reference Catalog](#7-complete-api-reference-catalog)
8. [Mirrored JSON Configuration Reference & Override Recipes](#8-mirrored-json-configuration-reference--override-recipes)
9. [Production C++20 Engineering Examples](#9-production-c20-engineering-examples)
10. [Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9](#10-apple-m5-max-performance-memory-budgets--comparison-vs-ue-59)
11. [Concurrency Contract, Subtle ABI/Header Nuances & Troubleshooting Playbook](#11-concurrency-contract-subtle-abiheader-nuances--troubleshooting-playbook)
12. [Shared Unreal-Compatibility Math Shim (`Engine/Compat/CoreMinimal.h`)](#12-shared-unreal-compatibility-math-shim-enginecompatcoreminimalh)

---

## 1. Decima Asset Streaming Architecture Overview

In Unreal Engine 5.9, deserializing a cooked asset package constructs dozens to thousands of individual `UObject` heap instances via `FArchive` reflection, runs recursive `PostLoad()` fixups, registers each object in `GUObjectArray`, and relies on mark-and-sweep garbage collection to reclaim evicted levels. That design generates hundreds of microseconds of main-thread stalls per asset and permanently fragments virtual memory.

OrraMetal implements a pure **Decima-class in-place binary streaming pipeline** split across three complementary headers:

| Header | Magic / Format | Purpose | Heap Allocs per Asset | Eviction Cost |
|---|---|---|---:|---|
| `Engine/Core/CoreFile.hpp` | `OCF1` (`0x3146434F`) | General immutable/polymorphic asset graphs (`Resource<Data>`, rigs, materials, AI trees) mounted into `RelocatableHeap` or directly over `mmap` pages | **0 per object** (1 block, 1 shared slab, or 0 for `mmap`) | `O(exports)` UUID erase + 1 slab/handle free (or `munmap`) |
| `Engine/Core/StaticTileBlob.hpp` | `1OST` (`0x54534F31`) | Static open-world environment parcels bypassing ECS completely: 24 B quantized vertices, pre-sorted draw clusters, 128 B NEON `QBVH4` BVH, coarse occluders | **0 per mesh/cluster** (1 `RelocatableHeap` block per tile) | **1 single `heap.free(handle)`** drops entire tile |
| `Engine/Core/Scene.hpp` | Runtime `Vertex` (64 B) / `Mesh` | Canonical coordinate system (`cm`, `+Z` up, `+X` forward, linear RGB), full-precision dynamic/cook-input `Vertex` and policy-configurable `Mesh` | Pre-reserved via `SceneConfig` | Standard contiguous vector |

### Asset Mount Mode Decision Tree

```mermaid
flowchart TD
    Start{"What kind of world data\nare you streaming?"}
    Start -- "Static city/terrain parcels\n(bypassing dynamic ECS)" --> StaticT["Use StaticTileBlob (1OST)\n+ StaticTileCooker + SpatialRingStreamer\n24 B vertices + 128 B NEON QBVH4"]
    Start -- "Authored asset graph\n(Resources, materials, rigs, polymorphic C++)" --> Q2{"Does the batch come directly\nfrom mmap'd .orrapak pages?"}
    Q2 -- "Yes (Zero-copy mmap)" --> Q3{"0 vtable patches AND\n0 cross-file imports (RO POD)?"}
    Q3 -- "Yes (Fastest: ~82 ns/file)" --> MmapRO["CoreStreamer::mountMappedBatchZeroCopy(..., readOnlyDirect=true)\n0 memcpy, 0 RelocatableHeap bytes, 0 CoW page faults"]
    Q3 -- "No (Has vtables or UuidLinks)" --> MmapRW["CoreStreamer::mountMappedBatchZeroCopy(..., readOnlyDirect=false)\nMAP_PRIVATE CoW touches only vtable/link pages; rest stays clean"]
    Q2 -- "No (Decompressed or RAM buffer)" --> Q4{"Mounting >= 4 files together\nin a streaming batch?"}
    Q4 -- "Yes" --> Batch["CoreStreamer::mountBatchParallel()\n1 single TLSF slab + fused Super/AllCore CRC+memcpy+vtable"]
    Q4 -- "No (1..3 files)" --> Single["CoreStreamer::mountInPlace / mountInPlaceVerified()\nSingle contiguous RelocatableHeap block"]
```

---

## 2. `OCF1` In-Place Binary Serialization & Wire Format (`CoreFile.hpp`)

An `OCF1` CoreFile packs an entire directed graph of C++ objects, internal pointers, polymorphic vtable tags, exported 128-bit UUIDs, and cross-file dependency links into a single 16-byte-aligned binary blob verified by an IEEE 802.3 CRC32 checksum.

### 2.1 Exact Binary Wire Layout (LP64 ARM64 Compiler-Verified)

```text
OCF1 Binary Blob Wire Format (All offsets 16-byte aligned; strictly little-endian ARM64 ABI)
+=============================================================================================+
| [0 .. 71]   CoreFileHeader (sizeof = 72 B, static_assert == 72)                             |
|   0..3   : uint32_t magic            = 0x3146434F ("OCF1")                                  |
|   4..7   : uint32_t version          = 1                                                    |
|   8..11  : uint32_t totalBytes       = exact file length (alignUp(payloadEnd, 16))          |
|   12..15 : uint32_t payloadOffset    = byte offset to payload section                       |
|   16..19 : uint32_t payloadBytes     = raw payload size in bytes                            |
|   20..23 : uint32_t exportCount      = number of CoreExport entries                         |
|   24..27 : uint32_t importCount      = number of CoreImport entries                         |
|   28..31 : uint32_t vtablePatchCount = number of CoreVTablePatch entries                    |
|   32..35 : uint32_t exportsOffset    = 80 (alignUp(72, 16))                                 |
|   36..39 : uint32_t importsOffset    = alignUp(exportsOffset + exportCount * 32, 16)        |
|   40..43 : uint32_t vtablesOffset    = alignUp(importsOffset + importCount * 24, 16)        |
|   44..47 : uint32_t abiFlags         = 1 (bit 0: little-endian 64-bit arm64)                |
|   48..63 : Uuid     fileUuid         = 16-byte non-nil CoreFile UUID                        |
|   64..67 : uint32_t crc32            = IEEE 802.3 CRC32 over entire file w/ bytes 64..67=0  |
|   68..71 : uint32_t reserved         = 0                                                    |
+---------------------------------------------------------------------------------------------+
| [72 .. 79]  8-byte zero alignment padding to 16 B                                           |
+---------------------------------------------------------------------------------------------+
| [exportsOffset ..]  CoreExport[exportCount]  (32 B each, static_assert == 32)               |
|   0..15  : Uuid     uuid             (exported asset UUID)                                  |
|   16..23 : uint64_t typeId           (FNV-1a typeIdOf("...") or 0 for non-polymorphic)      |
|   24..27 : uint32_t payloadOffset    (offset relative to payload start)                     |
|   28..31 : uint32_t byteSize         (sizeof(T))                                            |
+---------------------------------------------------------------------------------------------+
| [importsOffset ..]  CoreImport[importCount]  (24 B each, static_assert == 24)               |
|   0..15  : Uuid     dependencyUuid   (must ALREADY be resident in GlobalUuidTable!)         |
|   16..19 : uint32_t linkFieldOffset  (byte offset of UuidLink inside payload)               |
|   20..23 : uint32_t flags            = 0                                                    |
+---------------------------------------------------------------------------------------------+
| [vtablesOffset ..]  CoreVTablePatch[vtablePatchCount]  (16 B each, static_assert == 16)     |
|   0..7   : uint64_t typeId           (registered in VTableRegistry)                         |
|   8..11  : uint32_t objectOffset     (byte offset from payload start; patches first 8 B)    |
|   12..15 : uint32_t reserved         = 0                                                    |
+---------------------------------------------------------------------------------------------+
| [payloadOffset .. payloadOffset + payloadBytes - 1]  Contiguous Aligned C++ Object Graph    |
|   - Contains raw C++ POD/polymorphic structs, arrays, 4 B OffsetPtr<T>s, 32 B UuidLinks     |
+---------------------------------------------------------------------------------------------+
| [payloadEnd .. totalBytes - 1]  Zero tail padding to 16 B boundary                          |
+=============================================================================================+
```

### 2.2 Relocation-Immune `OffsetPtr<T>`, Cross-Asset `UuidLink` & `VTableRegistry`

1. **`OffsetPtr<T>` (4 Bytes, `static_assert(sizeof == 4)`):**
   - Stores a signed `int32_t delta` representing `(uint8_t*)target - (uint8_t*)this` (`delta == 0` means `nullptr`).
   - Covers `±2 GiB` (`[INT32_MIN, INT32_MAX]`, throwing `std::overflow_error` if exceeded).
   - **Zero fixup on mount OR defragmentation:** Because `get()` computes `reinterpret_cast<const uint8_t*>(this) + delta` relative to the pointer field's own live address, an `OCF1` blob can be DMA'd, `mmap`ed at any virtual base address, or slid down inside `RelocatableHeap::defragmentStep()` with **zero pointer re-patching**!
2. **`UuidLink` (32 Bytes, `static_assert(sizeof == 32)`):**
   - `struct UuidLink { Uuid uuid{}; RelocatableHandle resolved{}; uint32_t targetOffset = 0; uint32_t reserved = 0; };`
   - Populated at cook time via `builder.addImport(linkFieldOffset, dependencyUuid)`.
   - Patched in place at mount time after verifying `dependencyUuid` is already resident in `GlobalUuidTable` (enforcing strict bottom-up load order!).
3. **`VTableRegistry` & Deterministic 64-Bit `typeIdOf`:**
   - `constexpr uint64_t typeIdOf(std::string_view name)` computes 64-bit FNV-1a (`offset = 14695981039346656037ULL`, `prime = 1099511628211ULL`). Stable across recompiles, ASLR slides, and process launches (unlike `std::type_info` or raw vptr addresses).
   - `vtables.registerType<ConcretePoly>(typeId)` instantiates a stack prototype, copies its live process vptr (`sizeof(void*)` bytes at offset `0` of the object) into a `FlatHashMap<uint64_t, const void*>`, and `patchInPlace(dst + p.objectOffset, p.typeId)` writes that live vptr directly into the mounted payload!
   - *ABI Requirement:* Polymorphic classes serialized into `OCF1` must use **single non-virtual inheritance** so the vtable pointer resides at byte offset `0`, and must be default-constructible for `registerType<T>()` prototype extraction.
4. **`GlobalUuidTable` (O(1) Open-Addressing Residency Registry):**
   - Flat `std::vector<Record>` (`sizeof(Record) == 56 B`, power-of-two capacity, 75% max load factor, tombstone-free Knuth backward-shift `erase()`).
   - `UuidHash` hashes the 128-bit UUID in **two ARMv8 hardware instructions**:
     `uint32_t h = __crc32cd(0x9e3779b9u, lo); h = __crc32cd(h, hi);`
   - `resolveAddress(uuid, heap)` checks `if (rec->staticAddress) return rec->staticAddress;` (used by `.rodata` resources AND zero-copy `mmap`ped CoreFiles!), else resolves `heap.resolve(rec->blobHandle) + rec->payloadOffset`.

### 2.3 Ownership Graph & `CoreFileBuilder` In-Place Packing Trace

```mermaid
classDiagram
    class CoreFileBuilder {
        -Uuid fileId
        -vector~uint8_t~ payload
        -vector~CoreExport~ exports
        -vector~CoreImport~ imports
        -vector~CoreVTablePatch~ vtables
        +reserveBytes(bytes, align) uint32_t
        +writeObject(val, exportUuid, polyTypeId) uint32_t
        +linkOffset(ptrFieldOff, targetOff)
        +addImport(linkFieldOff, depUuid)
        +build() vector~uint8_t~
    }
    class CoreStreamer {
        -RelocatableHeap& heap
        -GlobalUuidTable& registry
        -const VTableRegistry& vtables
        -vector~MountedFile~ mounted
        -FlatHashMap mountedIndex
        -vector~Uuid~ extraExportPool
        -vector~SlabGroup~ slabGroups
        -vector~MappedRegion~ mappedRegions
        +mountInPlaceVerified(...)
        +mountBatchParallel(...)
        +mountMappedBatchZeroCopy(...)
        +unmount(fileUuid)
        +resolve(uuid)
    }
    class GlobalUuidTable {
        -vector~Record~ slots
        -size_t used
        +reserve(targetEntries)
        +insert(Record) bool
        +find(Uuid) const Record*
        +erase(Uuid) bool
        +resolveAddress(Uuid, heap) const void*
    }
    class VTableRegistry {
        -FlatHashMap typeToVptr
        +registerType(typeId)
        +patchInPlace(objAddr, typeId) bool
    }
    class SpatialRingStreamer {
        -RelocatableHeap& heap
        -Scheduler& scheduler
        -RingConfig config
        -vector~ResidentTile~ resident
        -FlatHashMap residentIndex
        -FlatHashSet inFlightSet
        +update(cx, cy, fetchBlob)
        +drain(cx, cy, fetchBlob)
        +resolve(ResidentTile) const StaticTileHeader*
    }
    CoreStreamer --> RelocatableHeap : owns individual/slab blocks
    CoreStreamer --> GlobalUuidTable : publishes exports & resolves imports
    CoreStreamer --> VTableRegistry : patches polymorphic vptrs
    SpatialRingStreamer --> RelocatableHeap : owns 128B-aligned 1OST tiles
    SpatialRingStreamer --> Scheduler : submits async fetchBlob IO
```

`CoreFileBuilder` constructs a deterministic, zero-pointer-fixup `OCF1` image in four strict steps (`CoreFile.hpp:596-680`):

1. **Object Placement (`writeObject<T>`):** Advances `payload.size()` to `alignUp(payload.size(), max(alignof(T), 8))`, zero-fills padding bytes, copies `sizeof(T)` bytes via `std::memcpy`, and records a `CoreExport` (if `exportUuid` is non-nil) and a `CoreVTablePatch` (if `polyTypeId != 0`).
2. **Self-Relative Offset Patching (`linkOffset(ptrFieldOffset, targetOffset)`):** Computes `int32_t rel = int32_t(ptrdiff_t(targetOffset) - ptrdiff_t(ptrFieldOffset))` directly in payload-offset space. Because the payload is copied or `mmap`ped as one contiguous slice, at runtime:
   ```text
   runtime_ptr_addr    = payloadBase + ptrFieldOffset
   runtime_target_addr = payloadBase + targetOffset
   runtime_target_addr - runtime_ptr_addr == targetOffset - ptrFieldOffset == rel  (INVARIANT!)
   ```
   Even when `RelocatableHeap::defragmentStep()` shifts `payloadBase` by `-delta` bytes, both `runtime_ptr_addr` and `runtime_target_addr` shift by `-delta`, canceling out identically!
3. **Cross-File Import Registration (`addImport(linkFieldOffset, depUuid)`):** Zero-initializes a 32-byte `UuidLink{ .uuid = depUuid }` at `linkFieldOffset` and appends `CoreImport{ depUuid, linkFieldOffset, 0 }` to the imports directory.
4. **Directory Assembly & IEEE CRC32 Stamping (`build()`):** Aligns every section (`exports`, `imports`, `vtables`, `payload`, `totalBytes`) to 16 bytes with deterministic zero padding, copies all sections with `hdr.crc32 == 0`, computes `resources::checksum(blob)`, and stamps bytes `64..67`.

### 2.4 `GlobalUuidTable::Record` Byte-Offset Layout & Probe Discipline

```text
GlobalUuidTable::Record (LP64 ARM64 compiler-verified: sizeof = 56 B, alignof = 8 B)
+-----------------+-----------------+-----------------+-----------------+---------+---------+---------+-----+
| 0..15 (16 B)    | 16..23 (8 B)    | 24..31 (8 B)    | 32..39 (8 B)    | 40..43  | 44..47  | 48..51  |52..55
| Uuid uuid       | RelocatableHdl  | const void*     | uint64_t typeId | payload | byteSize| refCount| occ |
| (128-bit key)   | blobHandle      | staticAddress   | (FNV-1a 64-bit) | Offset  | (u32)   | (u32)   |+3B  |
+-----------------+-----------------+-----------------+-----------------+---------+---------+---------+-----+
  Load factor cap : used < cap - cap/4 (strictly <= 75% load; power-of-two cap >= 64)
  Erase algorithm : Knuth backward-shift linear probing (0 tombstones! lookup never degrades over churn!)
  Resolve order   : staticAddress != nullptr ? staticAddress : heap.resolve(blobHandle) + payloadOffset
```

Look closely at `GlobalUuidTable::erase()` (`CoreFile.hpp:764-781`): when removing a slot at index `vacant`, it scans forward through the contiguous probe cluster until an unoccupied slot, computing `home = hashUuid(slots[i].uuid) & mask` and moving `slots[i]` back into `vacant` whenever `((vacant - home) & mask) < ((i - home) & mask)`. Because zero tombstones ever accumulate, open-world streaming across 10+ hours of continuous tile/asset mount-unmount cycles retains `~1.2` average probes per `resolve<T>()` lookup without ever needing periodic rehash cleanup!

---

## 3. ARM64 `Hybrid192` PMULL+EOR3 + `__crc32d` Single-Pass Dual-CRC32 Engine

Software table-driven CRC32 runs at ~1–2 GB/s, bottlenecking NVMe streaming (`33.98 GB/s` on Apple Silicon). Even single-chain hardware `__crc32d` (`resources::checksumUpdate`) saturates at ~20–25 GB/s because of the 2-cycle loop-carried dependency chain on a single `uint32_t state`.

`CoreFile.hpp:60-447` breaks that dependency ceiling on Apple Silicon by **simultaneously saturating both the NEON crypto pipes and the scalar integer ALU CRC32 pipes** while remaining **100% bit-for-bit identical** to standard IEEE 802.3 CRC32 (`poly = 0xEDB88320`, verified over all lengths `0..257` across all 8 byte alignments and 64 KiB streams in `tests/CoreArchitectureTest.cpp:411-485`):

### 3.1 Adaptive Three-Tier Dispatch (`fastCrc32Update`)

| Input Size (`bytes`) | Active ARM64 Kernel | Architecture | Measured M5 Max Super-Core Rate |
|---|---|---|---:|
| `< 256 B` | `resources::checksumUpdate` | Scalar hardware `__crc32d/w/h/b` | ~20–25 GB/s (lowest call overhead) |
| `256 B .. 4,095 B` | `detail::crcPmull8` | 8-way parallel 128-bit NEON `vmull_p64` + `veor3q_u64` (`128 B/iter`), tree-folded `k128 -> k64 -> k32 -> k16 -> __crc32d` | **~71 GB/s** on 16 KiB |
| `>= 4,096 B` | `detail::crcHybrid192` | **8-way `PMULL+EOR3` (`128 B/iter` NEON crypto)** running in lockstep with **4-way x2 `__crc32d` (`64 B/iter` scalar ALU)** = **`192 B/iter`**, merged via 4x `crc32ShiftZeroBytes` | **92–99 GB/s** on 1 MiB! |

```text
Hybrid192 Partitioning of Input Buffer [0 .. bytes)
+--------------------------------------------------+-----------+-----------+-----------+-----------+------+
| pmullBytes = (iters + 1) * 128 B                 | c0 (16*I) | c1 (16*I) | c2 (16*I) | c3 (16*I) | tail |
| 8-way NEON vmull_p64 + veor3q_u64 (x0..x7)       | __crc32d  | __crc32d  | __crc32d  | __crc32d  | hw   |
| (NEON Crypto Pipes: 128 B / iteration)           |  s0       |  s1       |  s2       |  s3       | tail |
|                                                  | (Integer ALU Pipes: 64 B / iteration)         |      |
+--------------------------------------------------+-----------+-----------+-----------+-----------+------+
Final Merge (~32 ns total):
  state = crc32ShiftZeroBytes(pmullFinal, crcLaneBytes) ^ s0
  state = crc32ShiftZeroBytes(state,      crcLaneBytes) ^ s1
  state = crc32ShiftZeroBytes(state,      crcLaneBytes) ^ s2
  state = crc32ShiftZeroBytes(state,      crcLaneBytes) ^ s3
  return crcTailHw(state, tail)
```

### 3.2 `O(popcnt)` 128-Byte Cache-Line Combine & Single-Pass Dual-CRC32 Proof

- **`crc32ShiftZeroBytes(state, zeroBytes)` (`CoreFile.hpp:72-102`):** Exploits Fermat periodicity mod `P(x)` so the entire GF(2) zero-extension shift table shrinks from `6,144 B` (`48 x 32 x 4 B` matrices) down to **`kCrcShiftPow2Poly[32]` = 128 bytes (exact 1 Apple Silicon cache line!)**. Each set bit in `zeroBytes >> 4` executes just **2 instructions**: `vmull_p64` + `__crc32d`, combining arbitrary lengths in **~5–10 ns** (`fastCrc32Combine`).
- **Single-Pass Dual-CRC32 (`validateBlobWithRawCrc`, `CoreFile.hpp:995-1011`):**
  When loading an `OCF1` entry from an `.orrapak` archive, two checksums must be verified:
  1. `rawCrc = CRC32(blob[0..N-1])` (outer `.orrapak` uncompressed entry checksum, covering the non-zero `hdr.crc32` at bytes `64..67`).
  2. `coreCrc = CRC32(blob with bytes 64..67 zeroed)` (inner `CoreFileHeader::crc32`).
  Because CRC32 is **linear over GF(2)** (`CRC(A ^ B) = CRC_raw(A) ^ CRC_raw(B)`), flipping bytes `64..67` from `outHdr.crc32` back to `0` simply XORs `rawCrc` by the zero-shifted CRC of `outHdr.crc32` across the remaining `tailBytes = bytes.size() - 68` bytes:
  ```cpp
  const uint32_t rawCrc  = fastCrc32Update(0u, bytes.data(), bytes.size());
  const uint32_t delta   = detail::crc32ShiftZeroBytes(detail::rawCrc32U32(outHdr.crc32), tailBytes);
  const uint32_t coreCrc = rawCrc ^ delta;
  ```
  **Result:** Both inner `OCF1` integrity and outer `.orrapak` entry integrity are proven in **ONE single aligned `Hybrid192` pass** plus **~8 ns** of algebra — zero second memory scan and zero unaligned prefix/suffix splits!

### 3.3 `Hybrid192` Dual-Execution-Cluster Pipeline & Exact GF(2) Fold Constants

Apple Silicon M5 Max Super cores feature independent **NEON Crypto/PMULL pipelines** and **Integer ALU CRC32 pipelines** fed by wide load ports. `detail::crcHybrid192` (`CoreFile.hpp:208-282`) intentionally interleaves four 64-bit scalar `__crc32d` updates with four 128-bit `crcFold128` (`vmull_p64` + `vmull_high_p64` + `veor3q_u64`) updates per half-iteration so the out-of-order scheduler issues NEON and scalar CRC ops in parallel on every clock cycle:

```mermaid
flowchart LR
    In["Input Buffer (bytes >= 4096)\n192 B per iteration"] --> Split["Partition Pointer Split\niters = (bytes - 128) / 192"]
    Split --> PM["NEON Crypto Pipe (128 B/iter)\n8x 128-bit accumulators x0..x7\nvmull_p64 + vmull_high_p64 + veor3q_u64\nStride constant k128"]
    Split --> ALU["Scalar ALU Pipe (64 B/iter)\n4 lanes c0..c3 x 16 B/iter\n2x __crc32d per lane -> s0..s3"]
    PM --> Tree["Binary Tree Fold (x0..x7 -> x0)\nk64 (4->2) -> k32 (2->1) -> k16 (1->128b)\n2x __crc32d -> pmullState (32-bit)"]
    Tree --> Merge["4x O(popcnt) Zero-Shift Combine (~32 ns)\nstate = shiftZero(state, crcLaneBytes) ^ sK\n128 B kCrcShiftPow2Poly table (1 cache line)"]
    ALU --> Merge
    Merge --> Tail["crcTailHw(state, tail)\n__crc32d / w / h / b + final ~state"]
```

**Exact Reflected IEEE-802.3 (`P(x) = 0x104C11DB7`, bit-reflected `0xEDB88320`) Folding Constants Verified in `CoreFile.hpp:155-158`:**

| Constant Pair | `kLo` (`lane 0`) | `kHi` (`lane 1`) | Algebraic Shift Distance | Usage |
|---|---|---|---|---|
| `k128` | `0x33fff533ULL` | `0x910eeec1ULL` | `1024` bits (`128 B`) | Steady-state 8-way loop (`x[i] = fold(x[i], next[i], k128)`) |
| `k64` | `0x8f352d95ULL` | `0x1d9513d7ULL` | `512` bits (`64 B`) | Tree reduction stage 1: `(x0..x3)` folded with `(x4..x7)` |
| `k32` | `0xf1da05aaULL` | `0x81256527ULL` | `256` bits (`32 B`) | Tree reduction stage 2: `(x0, x1)` folded with `(x2, x3)` |
| `k16` | `0xae689191ULL` | `0xccaa009eULL` | `128` bits (`16 B`) | Tree reduction stage 3 (`x0` with `x1`) + 16 B remainder loop in `crcPmull8` |

**SHA3 `EOR3` (`__ARM_FEATURE_SHA3`):** Inside `crcFold128()`, combining `next ^ p0 ^ p1` compiles to a **single** `EOR3 Vd.16B, Vn.16B, Vm.16B, Va.16B` instruction (`veor3q_u64`) on Apple Silicon instead of two dependent `veorq_u64` instructions, cutting the critical path per 16-byte fold by 1 cycle across all 8 lanes!

### 3.4 Portability Fallbacks (`!ORRA_HAS_ARM64_PMULL_CRC32`)

`CoreFile.hpp:283-443` maintains two non-PMULL fallback paths that preserve **100% bit-exact IEEE-802.3 output** on non-Apple or older ARM64/x86_64 builds:

1. **ARM64 CRC32-Only Fallback (`__ARM_FEATURE_CRC32` without `__ARM_FEATURE_CRYPTO`):** Aligns the pointer to 8 bytes with `__crc32b`/`h`/`w`, then runs a 4-way unrolled `__crc32d` loop (`128 B/iter` across `p0..p3`, `laneBytes = (bytes / 4) & ~31`) for buffers `>= 1,024 B`, combining `s0..s3` via `crc32ShiftZeroBytes`.
2. **Software GF(2) Matrix-Squaring Combine (`Crc32CombineTable`, `CoreFile.hpp:300-332`):** Precomputes `48` 32×32 binary transition matrices (`pow2Bytes[0..47]`, `6,144 B` total, supporting zero-extension lengths up to `2^47 B = 128 TiB`) by repeated squaring from the 1-bit shift matrix seeded with `0xEDB88320u`, and falls back to `resources::checksumUpdate()` for hashing.

---

## 4. `CoreStreamer`: Bottom-Up DAG, Single-Slab Parallel Mount & Zero-Copy `mmap` Mount

### 4.1 Strict Bottom-Up Topological Ordering (`bottomUpOrder`)

`CoreStreamer::bottomUpOrder(rootUuid, lookupByExportOrFile)` runs an explicit 3-color DFS (`Mark::Unvisited`, `Mark::Visiting`, `Mark::Done`) backed by a zero-node `FlatHashMap<Uuid, Mark, UuidHash>`:
- Throws `std::logic_error("Cyclic CoreFile dependency graph")` immediately upon encountering a `Mark::Visiting` back-edge.
- Throws `std::runtime_error("Missing required CoreFile dependency")` if `lookupByExportOrFile` returns an empty span.
- Validates every visited blob's CRC32 via `inspectDependencies()` before returning leaves-first topological order.

### 4.2 Compact 56-Byte `MountedFile` & Group Refcounting

Traditional engines store a `std::vector<Uuid>` inside every mounted asset record (~24 B + heap node + allocator overhead). `CoreStreamer::MountedFile` (`static_assert(sizeof == 56)`) stores `firstExport` inline (covering the 99% single-export asset case with **zero heap allocations**) and appends additional exports `1..exportCount-1` into one shared flat `extraExportPool`:

```text
CoreStreamer::MountedFile  (sizeof = 56 B exact — >20x leaner than UE 5.9 FPackageIndex/UObject metadata!)
+------------------+------------------+------------------+--------+--------+----------+----------+
| 0..15 (16 B)     | 16..31 (16 B)    | 32..39 (8 B)     | 40..43 | 44..47 | 48..51   | 52..55   |
| Uuid fileUuid    | Uuid firstExport | RelocatableHandle| expCnt | extra  | groupTag | reserved |
|                  | (inline 99% case)| payloadHandle    | (u32)  | Offset | (slab/mm)| (u32)    |
+------------------+------------------+------------------+--------+--------+----------+----------+
  groupTag bit encoding:
    0x00000000              -> Individual RelocatableHeap block (freed directly on unmount)
    bit 31 == 0 (1..N)      -> slabGroups[(tag & 0x7FFFFFFF) - 1] (freed when liveFiles hits 0)
    bit 31 == 1 (0x80000001)-> mappedRegions[(tag & 0x7FFFFFFF) - 1] (munmap when liveFiles == 0 && ownsMapping)
```

### 4.3 Multi-Core Fused Single-Slab & Zero-Copy Mount Sequence

```mermaid
sequenceDiagram
    participant Caller
    participant Streamer as "CoreStreamer"
    participant Heap as "RelocatableHeap (TLSF)"
    participant Team as "AllCoreTeam (Super / AllCores)"
    participant UuidTbl as "GlobalUuidTable (O(1))"

    alt mountBatchParallel (Single-Slab Fused Pass, N >= 4)
        Caller->>Streamer: "mountBatchParallel(blobs, expectedCrcs, checkRaw, outHandles)"
        Streamer->>Streamer: "Phase 1: O(N) 64 B offset layout (0 touches to blob DRAM!)"
        Streamer->>Heap: "Phase 2: ONE heap.allocate(totalSlabBytes, 64)"
        Streamer->>Team: "Phase 3: chooseParallelShape(N, bytes) -> Super (<=8 MiB) or AllCores"
        par Parallel Workers
            Team->>Team: "Hybrid192 dual-CRC32 -> L1D-hot memcpy -> L1D-hot vtable patch -> prefetch firstExport"
        end
        Team-->>Streamer: "Join (on any CRC/vtable fault -> heap.free(slabHandle) & throw)"
        Streamer->>UuidTbl: "Phase 4: Reserve once, patch UuidLinks bottom-up, insert exports (atomic rollback on fault)"
    else mountMappedBatchZeroCopy (mmap Pages — 82 ns RO POD!)
        Caller->>Streamer: "mountMappedBatchZeroCopy(mappedBlobs, ..., mappedBase, len, ownsMap, readOnlyDirect)"
        Streamer->>Team: "Single fused pass: Hybrid192 dual-CRC32 + CoW vtable patch (if !readOnlyDirect)"
        Note over Streamer,Heap: "0 bytes allocated in RelocatableHeap! 0 payload memcpy!"
        Streamer->>UuidTbl: "Publish staticAddress = payloadDst + exp.payloadOffset directly"
    end
```

### 4.4 CoreFile Residency & Group Lifetime State Machine

```mermaid
stateDiagram-v2
    [*] --> CookedBlob: CoreFileBuilder::build() computes CRC32
    CookedBlob --> Validating: mountInPlace / mountBatchParallel / mountMappedBatchZeroCopy
    Validating --> Rejected: Header/CRC/pack-CRC/readOnly/vtable fault (atomic cleanup)
    Validating --> ResidentIndividual: Individual RelocatableHeap block (groupTag == 0)
    Validating --> ResidentSlabGroup: Shared single-slab block (liveFiles = N)
    Validating --> ResidentMapped: Zero-copy mmap region (staticAddress, liveFiles = N)
    ResidentIndividual --> ResidentIndividual: heap.defragmentStep() slides block (OffsetPtr unaffected!)
    ResidentSlabGroup --> ResidentSlabGroup: heap.defragmentStep() slides entire slab cleanly
    ResidentIndividual --> Unmounted: unmount(fileUuid) -> erase exports + heap.free()
    ResidentSlabGroup --> Unmounted: unmount() decrements liveFiles; frees slab at 0
    ResidentMapped --> Unmounted: unmount() decrements liveFiles; munmap at 0 (if ownsMapping)
    Unmounted --> [*]
```

### 4.5 Adaptive Cache-Residency Parallel Shaping (`chooseParallelShape`) & 10,000-Asset Memory Budget

In `mountBatchParallel()` and `mountMappedBatchZeroCopy()`, `CoreStreamer::chooseParallelShape(itemCount, totalBytes)` (`CoreFile.hpp:954-966`) dynamically selects both worker count and CPU cluster tier from `cpuTopology()` so small batches never pay cross-L2 coherency overhead while large batches saturate full unified memory bandwidth:

```cpp
const size_t bytesPerWorker = std::max<size_t>( size_t( topo.superL1DBytes ), 131072u ); // 128 KiB min slice
const size_t wanted         = std::max<size_t>( 1u, totalBytes / bytesPerWorker );
if ( totalBytes <= size_t( topo.superL2Bytes ) / 2u ) {  // <= 8 MiB on M5 Max (16 MiB Super L2)
    return { min(wanted, itemCount, topo.superCores), ExecutionTier::SuperCluster };
}
return { min(wanted, itemCount, topo.totalCores), ExecutionTier::AllCores };
```

| Batch Working Set (`totalBytes` on M5 Max) | Selected Tier | Selected Workers | Why This Shape Wins |
|---|---|---|---|
| `< 256 KiB` (e.g., 8× 16 KiB assets = 128 KiB) | `SuperCluster` | `1`–`2` | Avoids waking 17 cores when 1–2 Super cores validate & copy in `< 2 µs` inside L1D/L2. |
| `256 KiB .. 8 MiB` (<= `superL2Bytes / 2`) | `SuperCluster` | `2`–`6` | Entire source + destination slab fits inside M5 Max's unified 16 MiB Super L2; zero cross-cluster fabric bounce! |
| `> 8 MiB` (e.g., district stream 32–128 MiB) | `AllCores` | up to `18` | Exceeds Super L2 anyway; engages all 6 Super + 12 Performance cores via `parallelForRangesDynamic` (`minChunk = max(2, n / (4*nw))`). |

**10,000 Mounted CoreFiles Metadata Footprint Comparison (`CoreStreamer::memoryStats()`):**

| Metadata Structure | OrraMetal (10,000 Single-Export Assets) | Unreal Engine 5.9 Equivalent | Ratio |
|---|---:|---:|---:|
| Per-file mount record (`MountedFile`, `56 B`) | `560 KiB` (1 contiguous vector, `0` per-file allocs) | `~24–60 MiB` (`UPackage` + `FObjectExport` + `GUObjectArray` + `FName`) | **43–107x smaller** |
| `GlobalUuidTable` (`Record = 56 B`, next Po2 = `16,384` slots) | `917.5 KiB` (61% load factor, 0 tombstones) | `~12–25 MiB` (`FAssetRegistryState` + `TMap` buckets) | **13–27x smaller** |
| `mountedIndex` (`FlatHashMap<Uuid, u32>`, `16,384` slots) | `~384 KiB` | Included in `GPackageMap` / `FLinkerLoad` tables | — |
| **Total Fixed Tracking Overhead (10,000 assets)** | **~1.86 MiB** (`195 B / asset`) | **~36–85 MiB** (`3.7–8.7 KiB / asset`) | **~20–45x leaner** |

### 4.6 Untrusted-Blob Security Validation (`parseHeaderFast`) & Atomic Rollback Contracts

Every entry point (`validateBlob`, `validateBlobWithRawCrc`, `inspectDependencies`, `mountInPlaceVerified`, `mountBatchParallel`, `mountMappedBatchZeroCopy`) rejects truncated, corrupted, or malicious `OCF1` images before any pointer arithmetic or heap allocation occurs (`CoreFile.hpp:853-872`):

| Check # | Exact Predicate in `parseHeaderFast` / Mount Path | Attack / Corruption Class Defeated |
|---:|---|---|
| 1 | `bytes.size() < sizeof(CoreFileHeader)` (`72 B`) | Truncated header buffer overread |
| 2 | `outHdr.magic != 0x3146434Fu` (`"OCF1"`) | Wrong file format / uninitialized pages |
| 3 | `outHdr.version != 1u` | Incompatible schema/wire version |
| 4 | `outHdr.totalBytes != bytes.size()` | Truncated tail or unstripped trailing garbage |
| 5 | `!outHdr.fileUuid` (all-zero 128-bit UUID) | Nil file identity preventing clean `unmount()` |
| 6 | `size_t(payloadOffset) + size_t(payloadBytes) > bytes.size()` | 64-bit widened bounds check prevents `uint32_t` wraparound OOB payload read |
| 7 | `size_t(exportsOffset) + size_t(exportCount) * 32 > bytes.size()` (and same for `imports * 24`, `vtables * 16`) | Malformed directory count integer overflow / OOB directory read |
| 8 | `coreCrc != outHdr.crc32` (plus optional `rawCrc != expectedRawCrc`) | Single-bit corruption anywhere in header, directory, padding, or payload |
| 9 | `readOnlyDirect && (vtablePatchCount != 0 || importCount != 0)` | Prevents `SIGBUS`/`SIGSEGV` write fault on `PROT_READ` mmap pages |
| 10 | `linkFieldOffset + 32 > payloadBytes` & `objectOffset + 8 > payloadBytes` | Prevents out-of-bounds write during `UuidLink` or vtable fixup |

**Atomic Rollback on Mid-Batch Failure (`CoreFile.hpp:1275-1287, 1464-1475`):**
If asset `k` out of `N` fails inside Phase 4 (`mountBatchParallel` or `mountMappedBatchZeroCopy`) — for example due to a duplicate export UUID or out-of-order dependency — `rollbackCommitted()` / `rollbackMapped()` deterministically unwinds every prior asset `0..k-1`:
1. Erases every published export UUID of `mounted[priorMountedSize..end]` from `GlobalUuidTable`.
2. Erases every `fileUuid` from `mountedIndex` and pops `mounted` back to `priorMountedSize`.
3. Shrinks `extraExportPool` back to `priorExtraSize`.
4. Forces `liveFiles = 1u` and invokes `releaseGroupRef(groupTag, {})`, freeing the single TLSF `SlabGroup` (or calling `::munmap()` if `ownsMapping == true`), leaving `CoreStreamer`, `GlobalUuidTable`, and `RelocatableHeap` in their exact pre-call state!

---

## 5. `StaticTileBlob` (`1OST`), 128 B NEON `QBVH4Node` & `SpatialRingStreamer` (`StaticTileBlob.hpp`)

Static city architecture, streets, walls, roofs, and curbs never need per-object dynamic ECS components. `StaticTileBlob.hpp` cooks each spatial parcel into one immutable, self-contained binary blob with `OffsetPtr` internal links and 128-byte-aligned 4-wide NEON BVH nodes.

### 5.1 Compiler-Verified Binary Layouts (`PackedStaticVertex`, `TileClusterBatch`, `QBVH4Node`, `StaticTileHeader`)

```text
PackedStaticVertex  (sizeof = 24 B exact — 2.67x smaller than 64 B Vertex; 5.33 verts / 128 B cache line!)
+------+------+------+--------+------+------+------+-------+------+------+------------+
| 0..1 | 2..3 | 4..5 | 6..7   | 8..9 |10..11|12..13|14..15 |16..17|18..19| 20..23     |
| px   | py   | pz   | matId  | nx   | ny   | nz   | flags |  u   |  v   | colorRgba8 |
| i16  | i16  | i16  | u16    | sn16 | sn16 | sn16 | u16   | un16 | un16 | u32 (sRGB+AO)
+------+------+------+--------+------+------+------+-------+------+------+------------+

TileClusterBatch  (sizeof = 64 B exact — 2 draw batches per 128 B Apple Silicon cache line!)
+----------------+----------------+--------+--------+--------+--------+--------+------+-------+
| 0..15 (16 B)   | 16..31 (16 B)  | 32..35 | 36..39 | 40..43 | 44..47 | 48..51 |52..53| 54..55| (+8B pad -> 64B)
| simd_float3    | simd_float3    | lodMin | lodMax | first  | index  | base   | surf | filter|
| boundsMin      | boundsMax      | DistCm | DistCm | Index  | Count  | Vertex | Dom  | Bits  |
+----------------+----------------+--------+--------+--------+--------+--------+------+-------+
  filterBits: bit0 = main, bit1 = shadow, bit2 = reflection, bit3 = parentProxy

QBVH4Node  (alignas(128), sizeof = 128 B exact — EXACTLY 1 Apple Silicon L1/L2 Cache Line!)
+-----------+-----------+-----------+-----------+-----------+-----------+-----------+-------------+
| 0..15     | 16..31    | 32..47    | 48..63    | 64..79    | 80..95    | 96..111   | 112..127    |
| minX[4]   | minY[4]   | minZ[4]   | maxX[4]   | maxY[4]   | maxZ[4]   | child[4]  | clusterCnt[4]
| (4x f32)  | (4x f32)  | (4x f32)  | (4x f32)  | (4x f32)  | (4x f32)  | (4x i32)  | (4x u32)    |
+-----------+-----------+-----------+-----------+-----------+-----------+-----------+-------------+
  child[k]: >= 0 -> internal QBVH4Node index | < 0 -> leaf -(firstCluster + 1) | INT32_MIN -> empty lane

StaticTileHeader  (ARM64 compiler-verified: sizeof = 160 B, alignof = 16 B)
+-------+-------+-------+-------+----------+-------+----------+-------+----------+-------+
| 0..3  | 4..7  | 8..11 |12..15 | 16..31   |32..47 | 48..63   |64..79 | 80..95   |96..99 |
| magic | tileX | tileY | lod   | anchorCm |pad0+12| boundsMin|pad1+12| boundsMax| pad2  |
| "1OST"| (i32) | (i32) | (u32) |(simd_f3) |(align)|(simd_f3) |(align)|(simd_f3) | (f32) |
+-------+-------+-------+-------+----------+-------+----------+-------+----------+-------+
|100..103|104..107|108..111|112..115|116..119|120..123|124..143 (5x 4B OffsetPtr)|144..147|148..159|
| vCnt   | iCnt   | cCnt   | bvhCnt | occCnt | totB   | vert/idx/clus/bvh/occ    | crc32  | pad(12B)|
+--------+--------+--------+--------+--------+--------+--------------------------+--------+--------+

Complete Cooked 1OST Blob Section Alignment (StaticTileCooker::cook):
  [0..159]   StaticTileHeader (160 B)
  [vertOff]  PackedStaticVertex[vertexCount]  (16 B aligned)
  [idxOff]   uint32_t[indexCount]             (16 B aligned)
  [clusOff]  TileClusterBatch[clusterCount]   (16 B aligned)
  [bvhOff]   QBVH4Node[bvhNodeCount]          (128 B cache-line aligned! alignUp(..., kCacheLine))
  [occOff]   TileOccluderQuad[occluderCount]  (16 B aligned; each quad = 80 B)

TileOccluderQuad  (ARM64 compiler-verified: sizeof = 80 B, alignof = 16 B)
+-----------------+-----------------+-----------------+-----------------+-----------------+
| 0..15 (16 B)    | 16..31 (16 B)   | 32..47 (16 B)   | 48..63 (16 B)   | 64..79 (16 B)   |
| simd_float3 v0  | simd_float3 v1  | simd_float3 v2  | simd_float3 v3  | simd_float3 nrm |
| (12B + 4B pad)  | (12B + 4B pad)  | (12B + 4B pad)  | (12B + 4B pad)  | (outward normal)|
+-----------------+-----------------+-----------------+-----------------+-----------------+
```

### 5.2 `StaticTileCooker::buildQBVH4()` Recursive Partitioning & NEON Culling Pipeline

`StaticTileCooker::cook()` (`StaticTileBlob.hpp:178-336`) transforms an arbitrary unsorted `std::vector<TileClusterBatch>` into a flat, cache-aligned 4-ary BVH:

1. **Small-Tile Fast Path (`clusters.size() <= 4`):** Emits a single root `QBVH4Node` where lanes `0..clusters.size()-1` are leaves `child[k] = -(int32_t(k) + 1)` with `clusterCount[k] = 1`, and remaining lanes carry sentinel `child[k] = INT32_MIN` with inverted AABB (`+1e30f .. -1e30f`).
2. **Recursive 4-Way Longest-Axis Median Split (`clusters.size() > 4`):**
   - Base case (`n = last - first <= 4`): emits a leaf reference `outRef = -int32_t(first) - 1`, `outCount = n` directly into the parent lane (notice clusters are partitioned **in place** via `std::nth_element`, so every leaf references a contiguous slice `[first .. first + n)` in `clusters` with zero indirection array!).
   - Internal split: calls `splitHalf(first, last)` along the AABB's longest axis (`x`, `y`, or `z`) sorting by centroid `(boundsMin[axis] + boundsMax[axis])` to find midpoint `ranges[2]`, then recursively splits `[first, ranges[2])` into `ranges[1]` and `[ranges[2], last)` into `ranges[3]`, yielding up to 4 spatially balanced child subranges `[ranges[k], ranges[k+1])`.
   - Allocates `nodeIdx = outNodes.size()` **pre-order** before recursing into its 4 children so root is always index `0` and parent/child locality stays high during depth-first traversal.
3. **128-Byte Cache-Line Alignment Guarantee:** Notice `StaticTileCooker::cook()` aligns `bvhOff = alignUp(clusterOff + clusters.size() * 64, kCacheLine)` (`128 B`), AND `SpatialRingStreamer::update()` allocates the tile block with `heap.allocate(item.blob.size(), kCacheLine)` (`128 B`). Because `base % 128 == 0` AND `bvhOff % 128 == 0` AND `sizeof(QBVH4Node) == 128`, **every single `QBVH4Node` sits on an exact 128-byte Apple Silicon cache line** — even after `RelocatableHeap::defragmentStep()` compacts the heap (which preserves each span's `alignment = 128`)!

```mermaid
flowchart LR
    Node["Load 128 B QBVH4Node\n(1 Apple Silicon cache line)\nminX/Y/Z[4], maxX/Y/Z[4], child[4]"] --> Shift["Translate 6x float32x4_t\nby tile anchorCm (vaddq_f32)"]
    Shift --> Mode{"Query Type"}
    Mode -- "Frustum (6 planes)" --> Frust["Per plane p = 0..5:\nvbslq_f32 selects 4 p-vertices\n3x vfmaq_f32 computes dot + d\nvandq_u32(alive, vcgeq_f32(dist, 0))"]
    Mode -- "AABB Overlap\n(testQBVH4BoxNEON)" --> Box["6x vcleq_f32 / vcgeq_f32\n(min <= qMax) AND (max >= qMin)\nZero branches across all 4 children"]
    Frust --> Empty["Mask Empty Lanes\nvbicq_u32(alive, vceqq_s32(child, INT32_MIN))"]
    Box --> Empty
    Empty --> Collapse["Horizontal 4-Bit Mask\nvaddvq_u32(vandq_u32(valid, {1,2,4,8}))\nSingle ARM64 instruction -> uint32_t mask"]
    Collapse --> Loop["while (mask): lane = countr_zero(mask)\nref >= 0 -> push stack[128] / overflowStack\nref < 0  -> filterBits + exact leaf callback"]
```

### 5.3 4-Wide ARM64 NEON Frustum & Box Culling (`testQBVH4FrustumNEON`, `cullTileFrustumNEON`)

- **Simultaneous 4-child evaluation (`StaticTileBlob.hpp:121-173`):**
  1. Loads `minX..maxZ` into 6 NEON `float32x4_t` registers and shifts by tile `translation` (`vaddq_f32`).
  2. For each of the 6 frustum planes `(nx, ny, nz, d)`, selects the positive p-vertex corner branchlessly via `vbslq_f32(vcgtq_f32(nx, zero), maxX, minX)`, computes `d + nx*px + ny*py + nz*pz` with 3 fused multiply-adds (`vfmaq_f32`), and intersects `alive = vandq_u32(alive, vcgeq_f32(dist, zero))`.
  3. Masks out empty lanes (`child[k] == INT32_MIN`) with `vbicq_u32(alive, isEmpty)` and collapses all 4 lane booleans into a 4-bit integer mask in **one ARM64 instruction**: `vaddvq_u32(vandq_u32(validHit, {1, 2, 4, 8}))`!
- **Bounded Stack + Cold Overflow (`cullTileFrustumNEON`, `StaticTileBlob.hpp:340-395`):**
  - Traverses using a zero-allocation `int32_t stack[128]` (sufficient for balanced QBVH4 trees holding millions of clusters!).
  - If an unbalanced/pathological tree ever pushes depth past 128 entries, seamlessly spills to `std::vector<int32_t> overflowStack` so visible clusters are **never silently dropped**!
  - At every leaf lane (`ref < 0`), checks `(cl.filterBits & requiredFilterBits) == requiredFilterBits` and runs an exact scalar 6-plane p-vertex test per cluster before invoking `onCluster(cl)`.

### 5.4 Async Distance-Driven `SpatialRingStreamer` State Machine

`SpatialRingStreamer` maintains 3 concentric Chebyshev distance rings around `(centerTileX, centerTileY)`:
- `d = max(|dx|, |dy|) <= lod0Radius` -> **LOD 0** (default `radius = 1` -> `3x3 = 9` high-detail parcels)
- `lod0Radius < d <= lod1Radius` -> **LOD 1** (default `radius = 3` -> `7x7 - 3x3 = 40` medium-detail parcels)
- `lod1Radius < d <= lod2Radius` -> **LOD 2** (default `radius = 5` -> `11x11 - 7x7 = 72` distant parcels; total `121` resident tiles)

```mermaid
stateDiagram-v2
    [*] --> Missing: Outside ring or new LOD band
    Missing --> InFlightIO: update() sorts missing by dist2 ASC -> scheduler.submitIO(fetchBlob)
    InFlightIO --> ReadyQueue: Background ioThread pushes PendingResult under readyMutex
    ReadyQueue --> StaleDropped: Camera moved out of lod2Radius or wantedLod changed -> discarded
    ReadyQueue --> Resident: Bounded commit (<= max_commits_per_frame) -> heap.allocate(size, 128) + memcpy
    Resident --> Resident: Camera stays in same LOD band (lastTouchedFrame updated)
    Resident --> Evicted: Camera moves outside lod2Radius or LOD band changes -> 1x heap.free(handle) + swap-pop
    Evicted --> Missing
    StaleDropped --> Missing
```

- **Idle-Frame Compaction:** Whenever `committed == 0 && config.defragBudgetPerFrame > 0`, `update()` automatically executes `heap.defragmentStep(config.defragBudgetPerFrame)` (default `256 KiB/frame`) so tile churn never fragments `RelocatableHeap`!
- **Per-Frame Tick Cost:** Because `residentIndex` (`FlatHashMap` with ARMv8 `__crc32cd`/`__crc32cw` `TileKeyHash`), `inFlightSet` (`FlatHashSet`), `commitBatchScratch`, and `missingScratch` are all pre-reserved in the constructor, steady-state `update()` costs **`0.21 µs` p50 / `0.33 µs` p99** across 32 tiles (`ARCHITECTURE.md:83`)!

### 5.5 Per-Frame `SpatialRingStreamer::update()` 4-Phase Execution Sequence & Chebyshev Ring Sizing

```mermaid
sequenceDiagram
    participant Frame as Main Thread (Frame Tick)
    participant Ring as SpatialRingStreamer
    participant Ready as readyMutex + readyQueue
    participant Heap as RelocatableHeap
    participant IO as Jobs::Scheduler (ioThread)

    Frame->>Ring: update(centerTileX, centerTileY, fetchBlob)
    Ring->>Ready: Phase 1: Lock briefly, move <= maxCommitsPerFrame items into commitBatchScratch
    Ready-->>Ring: Unlock immediately (sub-microsecond critical section)
    loop Each item in commitBatchScratch
        Ring->>Ring: inFlightSet.erase(key), drop if size < 160 B or stale Chebyshev/LOD
        Ring->>Heap: heap.allocate(blob.size(), 128) + memcpy -> push resident + residentIndex
    end
    loop Phase 2: Scan resident[0..N-1]
        opt d > lod2Radius OR key.lod != wantedLod
            Ring->>Heap: heap.free(handle) + O(1) swap-pop resident[i] & update residentIndex
        end
    end
    Ring->>Ring: Phase 3: Scan [-lod2..+lod2]^2, append missing (!resident && !inFlight) to missingScratch
    Ring->>Ring: std::sort(missingScratch) by Euclidean dist2 ASC (closest tiles load first!)
    loop Each missing request
        Ring->>IO: inFlightSet.insert(key) + scheduler.submitIO(fetchBlob)
    end
    IO-->>Ready: Background ioThread finishes fetchBlob -> lock readyMutex -> push PendingResult
    opt Phase 4: committed == 0 AND defragBudgetPerFrame > 0
        Ring->>Heap: heap.defragmentStep(defragBudgetPerFrame) (256 KiB default)
    end
    Ring-->>Frame: return committed count
```

**Chebyshev Ring Tile Count Formula & `RelocatableHeap` Sizing Guide:**

For configured integer radii `0 <= R0 <= R1 <= R2`:
- **LOD 0 (Inner High Detail):** `(2 * R0 + 1)^2` tiles.
- **LOD 1 (Mid Detail):** `(2 * R1 + 1)^2 - (2 * R0 + 1)^2` tiles.
- **LOD 2 (Outer Horizon):** `(2 * R2 + 1)^2 - (2 * R1 + 1)^2` tiles.
- **Total Concurrent Resident Tiles:** `(2 * R2 + 1)^2` (used by `SpatialRingStreamer`'s constructor to pre-reserve `resident`, `residentIndex` at `2x`, `inFlightSet` at `2x`, `missingScratch`, and `ioHandles` — guaranteeing **zero steady-state allocator traffic**).

| Profile (`R0 / R1 / R2`) | LOD0 Tiles | LOD1 Tiles | LOD2 Tiles | Total Resident Tiles | Est. Heap @ 128 KiB avg tile |
|---|---:|---:|---:|---:|---:|
| Compact / Mobile (`1 / 2 / 3`) | `9` | `16` | `24` | `49` | `~6.3 MiB` |
| **Default (`1 / 3 / 5`)** | **`9`** | **`40`** | **`72`** | **`121`** | **`~15.5 MiB`** |
| Open-World Panoramic (`2 / 5 / 10`) | `25` | `96` | `320` | `441` | `~56.5 MiB` |
| Long-Horizon Flight (`3 / 8 / 16`) | `49` | `240` | `800` | `1,089` | `~139.4 MiB` |

**Blocking Startup / Teleports (`drain()`):** Calling `streamer.drain(cx, cy, fetchBlob)` (`StaticTileBlob.hpp:621-630`) repeatedly waits on all active `ioHandles` via `scheduler.wait(h)` and calls `update(cx, cy, fetchBlob)` until `inFlightSet.empty() && ioHandles.empty()`, guaranteeing 100% ring residency before fading in a new scene or teleporting the camera across the city.

---

## 6. Canonical World Coordinate System, 64 B `Vertex` & Unbounded `Mesh` (`Scene.hpp`)

`Engine/Core/Scene.hpp` defines the engine-wide spatial coordinate contract shared across Physics, Animation, Navigation, Lighting, Terrain, and Render:

- **Units:** Centimeters (`cm`). (`1 m = 100.0f cm`; gravity `= -981 cm/s^2` where converted).
- **Axes:** Right-handed **`+Z` up**, **`+X` forward** (and `+Y` left/right per right-handed cross product).
- **Color Space:** **Linear RGB** (never pre-gamma-encoded sRGB in `Vertex::c`).
- **SIMD Aliases:** `V2 = simd_float2`, `V3 = simd_float3`, `V4 = simd_float4`, `M4 = simd_float4x4`.

```text
engine::core::Vertex  (static_assert(sizeof(Vertex) == 64) — 2 Vertices per 128 B Apple Silicon Cache Line!)
+--------------------------+--------------------------+--------------------------+--------------------------+
| Bytes 0..15 (16 B)       | Bytes 16..31 (16 B)      | Bytes 32..47 (16 B)      | Bytes 48..63 (16 B)      |
| V4 p                     | V4 n                     | V4 c                     | V4 uv                    |
| xyz = position (cm)      | xyz = unit normal        | rgb = linear albedo/tint | xy  = primary texcoord   |
| w   = material index     | w   = roughness [0..1]   | w   = emission intensity | zw  = auxiliary surface  |
+--------------------------+--------------------------+--------------------------+--------------------------+
```

- **`Mesh` & Unbounded `SceneConfig`:**
  - `Mesh::createReserved(cfg)` / `mesh.reserveFromConfig(cfg)` pre-reserves `vertices` (`initial_mesh_vertex_capacity = 256`) and `indices` (`initial_mesh_index_capacity = 768`).
  - `max_vertices_per_mesh` and `max_indices_per_mesh` default to **`0` (unbounded — zero artificial mesh ceiling!)** and validate `>= 0` with no upper limit in `SceneConfig::fromConfig()`.

### 6.2 `Vertex` (`64 B`) vs. `PackedStaticVertex` (`24 B`) Channel Mapping & Quantization Precision

When baking static city architecture from full-precision `Scene::Mesh` into `StaticTileBlob` (`1OST`), each vertex shrinks by **2.67×** (`64 B -> 24 B`), lifting Apple M5 Max cache-line density from `2.0` vertices to `5.33` vertices per 128 B L1/L2 line:

| Attribute | `engine::core::Vertex` (`64 B`, Dynamic / Cook Input) | `engine::core::PackedStaticVertex` (`24 B`, Baked `1OST`) | Dynamic Range & Quantization Error |
|---|---|---|---|
| Position | `V4 p.xyz` (`3x float32`, world `cm`) | `int16_t px, py, pz` (tile-local relative to `anchorCm`) | At 1 mm scale (`* 10`): `±32.767 m` per tile, `±0.5 mm` max error (covers 50 m parcels!) |
| Material ID | `float p.w` (exact integer up to `2^24`) | `uint16_t materialId` (`0..65535`) | Exact integer index into Substrate/MaterialTraits bindless table |
| Normal | `V4 n.xyz` (`3x float32`, unit vector) | `int16_t nx, ny, nz` (`snorm16`, `[-32767..32767]`) | Angular error `< 0.002°` (eliminates normal banding on wet slate/cobbles) |
| Roughness / Flags | `float n.w` (`[0..1]` roughness) | `uint16_t flags` (bit0 shadow, bit1 wettable, etc.; roughness pulled via material/texture) | 16 orthogonal static surface flags |
| Albedo / AO | `V4 c.rgb` (linear RGB) + `c.w` (emission) | `uint32_t colorRgba8` (packed 8-bit sRGB + 8-bit static AO) | 4× smaller; gamma-encoded RGB preserves dark shadow precision |
| Texcoords | `V4 uv.xy` + `uv.zw` aux surface channels | `uint16_t u, v` (`unorm16`, `[0..65535]`) | `1 / 65535` texel resolution (`0.06` texels on a 4K texture!) |

**World Coordinate Interoperability Rules (`Scene.hpp:9-14`):**
- **Blender (`m`, `+Z` up, `-Y` forward) → OrraMetal (`cm`, `+Z` up, `+X` forward):** Scale positions by `100.0f` and rotate yaw `+90°` around `+Z` (`(x, y, z)_orra = (-y, x, z)_blender * 100.f` or exporter basis matrix).
- **Unreal Engine 5.9 (`cm`, `+Z` up, `+X` forward, left-handed) → OrraMetal (`cm`, `+Z` up, `+X` forward, right-handed):** Flip the `Y` sign (`y_orra = -y_ue`) and reverse triangle winding order `(i0, i2, i1)` so outward normals and right-handed cross products match `Scene.hpp` identically!
- **Color Space:** Never store sRGB values directly in `Vertex::c.rgb` — lighting and PBR shaders expect strictly **linear RGB** (`pow(srgb, 2.2)` / exact IEC 61966-2-1 transfer applied on import).

---

## 7. Complete API Reference Catalog

Every signature below is verified verbatim against `CoreFile.hpp`, `StaticTileBlob.hpp`, and `Scene.hpp`.

### 7.1 `Engine/Core/CoreFile.hpp` (`engine::core`)

| Symbol | Verbatim Signature | Complexity / Notes |
|---|---|---|
| CRC32 Functions | `fastCrc32Combine(uint32_t crc1, uint32_t crc2, size_t len2) noexcept`, `fastCrc32Update(uint32_t crc, const void* data, size_t bytes) noexcept`, `fastCrc32(std::span<const uint8_t>) noexcept` | `O(popcnt(len2))` (~8 ns); `92–99 GB/s` Hybrid192 on M5 Max; bit-exact with IEEE 802.3 |
| `OffsetPtr<T>` | `set(const T*)`, `setRawOffset(int32_t)`, `rawOffset()`, `get()`, `operator bool()`, `operator->()`, `operator*()` | `4 B` (`±2 GiB`); survives DMA, `mmap`, and `RelocatableHeap::defragmentStep()` |
| `UuidLink` | `struct UuidLink { Uuid uuid{}; RelocatableHandle resolved{}; uint32_t targetOffset = 0; uint32_t reserved = 0; };` | `32 B` cross-file import handle |
| `typeIdOf` / `UuidHash` | `constexpr uint64_t typeIdOf(std::string_view name) noexcept`, `struct UuidHash` | 64-bit FNV-1a; 2x `__crc32cd` UUID hash |
| `VTableRegistry` | `template <class T> void registerType(uint64_t typeId)`, `find(uint64_t) const noexcept`, `patchInPlace(void*, uint64_t) const noexcept` | Requires `std::is_polymorphic_v<T>` and default-constructible `T` |
| `CoreFileBuilder` | `CoreFileBuilder(Uuid id)`, `reserveBytes(size_t, size_t align = 16)`, `writeObject<T>(const T&, Uuid exportUuid = {}, uint64_t polyTypeId = 0)`, `linkOffset(uint32_t ptrOff, uint32_t targetOff)`, `addImport(uint32_t linkOff, Uuid depUuid)`, `build() const` | Offline/cook-time serializer; rejects nil `fileId` or out-of-bounds links |
| `GlobalUuidTable` | `GlobalUuidTable(size_t initialReserve = 256)`, `size()`, `capacity()`, `memoryBytes()`, `reserve(size_t)`, `insert(Record)`, `find(Uuid)`, `findMutable(Uuid)`, `erase(Uuid)`, `resolveAddress(Uuid, const RelocatableHeap&)` | `O(1)` avg open-addressing (75% load, backward-shift erase, `56 B` `Record`) |
| `CoreStreamer` static helpers | `validateBlobWithRawCrc(span<const uint8_t>, CoreFileHeader&, uint32_t* outRawCrc = nullptr) noexcept`, `validateBlob(...) noexcept`, `inspectDependencies(span<const uint8_t>)`, `bottomUpOrder(Uuid root, LookupBlob&&)` | Single-pass dual-CRC32; cycle & missing-dep detection via 3-color DFS |
| `CoreStreamer` mount/unmount | `mountInPlace(span<const uint8_t>)`, `mountInPlaceVerified(span, uint32_t expectedRawCrc, bool check)`, `mountBatchParallel(span<const span<const uint8_t>>, span<const uint32_t> expectedRawCrcs, bool check, vector<RelocatableHandle>& out)`, `mountMappedBatchZeroCopy(span<const span<uint8_t>>, span<const uint32_t>, bool check, void* mappedBase, size_t mappedLen, bool ownsMapping, bool readOnlyDirect = false)`, `unmount(Uuid)`, `unmountBatch(span<const Uuid>)`, `resolve<T>(const Uuid&)`, `memoryStats()` | Atomic rollback on batch failure; `56 B` `MountedFile`; refcounted slabs & `mmap`s |

### 7.2 `Engine/Core/StaticTileBlob.hpp` (`engine::core`)

| Symbol | Verbatim Signature | Complexity / Notes |
|---|---|---|
| Value structs | `TileCoord` (`StaticTile`), `PackedStaticVertex` (`24 B`), `TileClusterBatch` (`64 B`), `QBVH4Node` (`alignas(128)`, `128 B`), `TileOccluderQuad` (`80 B`), `StaticTileHeader` (`160 B`, `alignof = 16`) | Immutable self-contained `1OST` binary blob |
| NEON Culling | `testQBVH4FrustumNEON(const QBVH4Node&, const simd_float4 planes[6], simd_float3 translation) noexcept`, `testQBVH4BoxNEON(const QBVH4Node&, simd_float3 qMin, simd_float3 qMax) noexcept`, `cullTileFrustumNEON(const StaticTileHeader&, const simd_float4 planes[6], simd_float3 translation, uint16_t requiredFilterBits, Visit&& onCluster)` | 4-wide NEON SIMD + `vaddvq_u32`; `stack[128]` + cold `overflowStack` |
| `StaticTileCooker` | `static std::vector<uint8_t> cook(int32_t tileX, int32_t tileY, uint32_t lod, simd_float3 anchorCm, span<const PackedStaticVertex>, span<const uint32_t> indices, vector<TileClusterBatch> clusters, span<const TileOccluderQuad> occluders = {})` | Recursive longest-axis median QBVH4 build; aligns `bvhNodes` to `128 B`; stamps IEEE CRC32 |
| `SpatialRingConfig` | `fromConfig(const ConfigObject&, std::string_view)`, `loadDefaultConfig(ConfigRegistry&)` (`"Core/StaticTileBlob"`) | Enforces `0 <= lod0 <= lod1 <= lod2 <= 16384` |
| `SpatialRingStreamer` | `SpatialRingStreamer(RelocatableHeap&, jobs::Scheduler&, RingConfig = {})`, `update(int32_t cx, int32_t cy, FetchBlob&&)`, `drain(int32_t cx, int32_t cy, auto&& fetchBlob)`, `resolve(const ResidentTile&)`, `tiles()`, `pendingCount()`, `ringConfig()` | Async `submitIO` distance-prioritized ring paging + idle-frame `defragmentStep` |

### 7.3 `Engine/Core/Scene.hpp` (`engine::core`)

| Symbol | Verbatim Signature | Notes |
|---|---|---|
| Math aliases & `Vertex` | `V2`, `V3`, `V4`, `M4`; `struct Vertex { V4 p, n, c, uv; };` (`static_assert(sizeof == 64)`) | `cm`, `+Z` up, `+X` forward, linear RGB |
| `SceneConfig` | `fromConfig(const ConfigObject&, std::string_view)`, `loadDefaultConfig(ConfigRegistry&)` (`"Core/Scene"`), `exceedsVertexLimit(uint64_t)`, `exceedsIndexLimit(uint64_t)`, `validateMeshCounts(uint64_t, uint64_t)` | `max_vertices_per_mesh == 0` / `max_indices_per_mesh == 0` = unbounded |
| `Mesh` | `std::vector<Vertex> vertices; std::vector<uint32_t> indices;`, `reserveFromConfig(const SceneConfig&)`, `validateLimits(const SceneConfig&)`, `tryAddVertex(...)`, `tryAddIndex(...)`, `tryAddTriangle(...)`, `static Mesh createReserved(const SceneConfig&)` | Pre-reserves vectors and enforces configured mesh limits cleanly |

---

## 8. Mirrored JSON Configuration Reference & Override Recipes

### 8.1 `Engine/Config/Core/static_tile_blob_config.json` (`engine::core::SpatialRingConfig`)

**Lookup key:** `registry.loadEngine<engine::core::SpatialRingConfig>("Core/StaticTileBlob")`.

| JSON Key | C++ Field | Default | Validation (`StaticTileBlob.hpp:415-423`) | Valid Range | Engineering Impact |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `requireSchemaVersion(1u)` | `1` | Schema guard |
| `lod0_radius` | `lod0Radius` | `1` | `requireIntAtLeast(..., 0, 16384)` | `[0, 16384]`, `<= lod1_radius` | High-detail Chebyshev parcel radius (`(2R+1)^2` -> default `3x3 = 9` tiles) |
| `lod1_radius` | `lod1Radius` | `3` | `requireIntAtLeast(..., 0, 16384)` | `[0, 16384]`, `<= lod2_radius` | Medium-detail radius (`7x7 - 3x3 = 40` tiles) |
| `lod2_radius` | `lod2Radius` | `5` | `requireIntAtLeast(..., 0, 16384)` | `[0, 16384]`, `>= lod1_radius` | Outer resident horizon (`11x11 = 121` total tiles) |
| `max_commits_per_frame` | `maxCommitsPerFrame` | `4` | `requireUintAtLeast(..., 1u)` | `>= 1` | Caps main-thread `heap.allocate` + `memcpy` commits per `update()` call to prevent frame spikes |
| `defrag_budget_per_frame_bytes` | `defragBudgetPerFrame` | `262144` (256 KiB) | `requireSizeAtLeast(..., 0u)` | `>= 0` | Idle-frame (`committed == 0`) `RelocatableHeap::defragmentStep()` copy budget |

### 8.2 `Engine/Config/Core/scene_config.json` (`engine::core::SceneConfig`)

**Lookup key:** `registry.loadEngine<engine::core::SceneConfig>("Core/Scene")`.

| JSON Key | C++ Field | Default | Validation (`Scene.hpp:27-30`) | Valid Range | Engineering Impact |
|---|---|---:|---|---|---|
| `schema_version` | *(checked)* | `1` | `requireSchemaVersion(1u)` | `1` | Schema guard |
| `initial_mesh_vertex_capacity` | `initialMeshVertexCapacity` | `256` | `requireUintAtLeast(..., 0u)` | `>= 0` | `Mesh::vertices.reserve(...)` (`256 * 64 B = 16 KiB`) |
| `initial_mesh_index_capacity` | `initialMeshIndexCapacity` | `768` | `requireUintAtLeast(..., 0u)` | `>= 0` | `Mesh::indices.reserve(...)` (`768 * 4 B = 3 KiB`) |
| `max_vertices_per_mesh` | `maxVerticesPerMesh` | `0` | `requireUintAtLeast(..., 0u)` | `>= 0` (`0` = unbounded) | Policy ceiling consulted by mesh importers/cookers (`0` disables cap!) |
| `max_indices_per_mesh` | `maxIndicesPerMesh` | `0` | `requireUintAtLeast(..., 0u)` | `>= 0` (`0` = unbounded) | Policy ceiling consulted by mesh importers/cookers (`0` disables cap!) |

### 8.3 Production Override Recipes

#### Recipe A: Long-Horizon Flight / Open-World Panoramic Streaming (`Core/StaticTileBlob`)

```json
// Overrides/Core/static_tile_blob_config.json
{
  "lod0_radius": 2,
  "lod1_radius": 5,
  "lod2_radius": 10,
  "max_commits_per_frame": 8,
  "defrag_budget_per_frame_bytes": 524288
}
```
*Tile counts:* `5x5 = 25` LOD0 + `96` LOD1 + `320` LOD2 = `441` resident parcels; commits up to 8 tiles/frame during fast traversal and compacts 512 KiB/idle frame.

#### Recipe B: Photogrammetry / Cinematic Hero Mesh Import (`Core/Scene`)

```json
// Overrides/Core/scene_config.json
{
  "initial_mesh_vertex_capacity": 65536,
  "initial_mesh_index_capacity": 196608,
  "max_vertices_per_mesh": 0,
  "max_indices_per_mesh": 0
}
```
*Impact:* Pre-reserves 4 MiB vertex + 768 KiB index buffers for high-detail character/garment imports while keeping total mesh size strictly unbounded (`0`).

#### Recipe C: Strict Mobile / Low-Memory CI Budget Enforcement (`Core/Scene` + `Core/StaticTileBlob`)

```json
// Overrides/Core/scene_config.json
{
  "max_vertices_per_mesh": 65535,
  "max_indices_per_mesh": 196605
}
```
```json
// Overrides/Core/static_tile_blob_config.json
{
  "lod0_radius": 1,
  "lod1_radius": 2,
  "lod2_radius": 3,
  "max_commits_per_frame": 2
}
```

---

## 9. Production C++20 Engineering Examples

### 9.1 Example 1: Cooking & Mounting Polymorphic + `OffsetPtr` + `UuidLink` `OCF1` Graphs Across Individual, Single-Slab Parallel, and Zero-Copy RO POD `mmap` Modes

```cpp
#include "Engine/Core/CoreFile.hpp"
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace ocf1_streaming_example {

namespace core = engine::core;

// 1. Polymorphic Resource serialized in-place with zero runtime `new`:
struct SurfaceShaderModel {
    virtual ~SurfaceShaderModel() = default;
    virtual float evalRoughness(float wetness) const = 0;
};

struct WetSlateModel final : SurfaceShaderModel {
    float dryRoughness = 0.62f;
    float wetRoughness = 0.14f;
    float evalRoughness(float wetness) const override {
        return dryRoughness + (wetRoughness - dryRoughness) * wetness;
    }
};

// 2. Parent asset holding a 4 B self-relative OffsetPtr + 32 B cross-file UuidLink:
struct CobbleSegmentAsset {
    core::OffsetPtr<float> heightSamples; // 4 B self-relative -> survives RelocatableHeap defrag!
    core::UuidLink         shaderRef{};   // 32 B cross-file dependency resolved bottom-up
    uint32_t               sampleCount = 0u;
};

// 3. Pure POD asset suitable for 82 ns zero-copy PROT_READ mmap mounting (0 vtables, 0 imports):
struct DistrictLutPod {
    core::OffsetPtr<float> curveTable;
    uint32_t               entries = 0u;
};

inline core::Uuid makeTestUuid(uint8_t hi, uint8_t lo) noexcept {
    return core::Uuid{{ 0xD0, 0xEC, 0x1A, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, hi, lo }};
}

inline void runCoreFileAllThreeMountModes() {
    constexpr uint64_t kWetSlateType = core::typeIdOf("orra::material::WetSlateModel");

    core::VTableRegistry vtables;
    vtables.registerType<WetSlateModel>(kWetSlateType);

    // --- Cook Leaf Polymorphic CoreFile ---
    const core::Uuid leafFileId   = makeTestUuid(1, 1);
    const core::Uuid leafExportId = makeTestUuid(1, 2);
    core::CoreFileBuilder leafB(leafFileId);
    WetSlateModel slate{};
    leafB.writeObject(slate, leafExportId, kWetSlateType);
    const std::vector<uint8_t> leafBlob = leafB.build();

    // --- Cook Parent CoreFile referencing Leaf via UuidLink + internal OffsetPtr ---
    const core::Uuid parentFileId   = makeTestUuid(2, 1);
    const core::Uuid parentExportId = makeTestUuid(2, 2);
    core::CoreFileBuilder parentB(parentFileId);
    CobbleSegmentAsset seg{};
    seg.sampleCount = 4u;
    const uint32_t segOff = parentB.writeObject(seg, parentExportId);
    const float heights[4] = { 0.0f, 1.5f, 2.25f, 0.75f };
    const uint32_t hOff = parentB.writeObject(heights);
    parentB.linkOffset(segOff + uint32_t(offsetof(CobbleSegmentAsset, heightSamples)), hOff);
    parentB.addImport(segOff + uint32_t(offsetof(CobbleSegmentAsset, shaderRef)), leafExportId);
    const std::vector<uint8_t> parentBlob = parentB.build();

    // --- Mode 1: Topological Bottom-Up Single-File Mount + Hybrid192 Dual-CRC32 ---
    core::RelocatableHeap heap(4u * 1024u * 1024u);
    core::GlobalUuidTable uuids(256);
    core::CoreStreamer streamer(heap, uuids, vtables);

    // Compute strict bottom-up load order (leaves before parents):
    const auto loadOrder = core::CoreStreamer::bottomUpOrder(parentExportId, [&](const core::Uuid& id) -> std::span<const uint8_t> {
        if (id == parentExportId || id == parentFileId) return parentBlob;
        if (id == leafExportId   || id == leafFileId)   return leafBlob;
        return {};
    });
    assert(loadOrder.size() == 2u && loadOrder[0] == leafExportId && loadOrder[1] == parentExportId);

    // Verify outer .orrapak raw CRC + inner OCF1 CRC in ONE aligned Hybrid192 pass:
    const uint32_t leafRawCrc   = core::fastCrc32(leafBlob);
    const uint32_t parentRawCrc = core::fastCrc32(parentBlob);
    (void)streamer.mountInPlaceVerified(leafBlob, leafRawCrc, /*checkExpectedRawCrc=*/true);
    (void)streamer.mountInPlaceVerified(parentBlob, parentRawCrc, /*checkExpectedRawCrc=*/true);

    // Resolve polymorphic virtual call & OffsetPtr payload:
    const auto* mountedParent = streamer.resolve<CobbleSegmentAsset>(parentExportId);
    assert(mountedParent && mountedParent->heightSamples.get()[2] == 2.25f);
    const auto* mountedShader = streamer.resolve<SurfaceShaderModel>(mountedParent->shaderRef.uuid);
    assert(mountedShader && std::fabs(mountedShader->evalRoughness(0.5f) - 0.38f) < 1e-5f);

    // --- Mode 2: Single-Slab Parallel Batch Mount (N >= 4 files -> 1 TLSF alloc + fused parallel pass) ---
    std::vector<std::vector<uint8_t>> podBlobs(8);
    std::vector<std::span<const uint8_t>> podSpans(8);
    std::vector<uint32_t> podRawCrcs(8);
    for (uint8_t i = 0; i < 8; ++i) {
        core::CoreFileBuilder b(makeTestUuid(10, i + 1u));
        const float curve[4] = { 0.f, 0.25f * float(i), 0.5f * float(i), 1.0f };
        const uint32_t cOff = b.writeObject(curve);
        const uint32_t pOff = b.writeObject(DistrictLutPod{{}, 4u}, makeTestUuid(11, i + 1u));
        b.linkOffset(pOff + uint32_t(offsetof(DistrictLutPod, curveTable)), cOff);
        podBlobs[i]   = b.build();
        podSpans[i]   = podBlobs[i];
        podRawCrcs[i] = core::fastCrc32(podBlobs[i]);
    }
    std::vector<core::RelocatableHandle> slabHandles;
    streamer.mountBatchParallel(podSpans, podRawCrcs, /*checkExpectedRawCrc=*/true, slabHandles);
    assert(streamer.memoryStats().activeSlabGroups == 1u);
    assert(streamer.resolve<DistrictLutPod>(makeTestUuid(11, 5u))->curveTable.get()[1] == 1.0f);

    // --- Mode 3: Zero-Copy Read-Only Direct Mount (0 memcpy, 0 RelocatableHeap bytes, 0 CoW faults!) ---
    core::CoreFileBuilder roB(makeTestUuid(20, 1u));
    const float lutVals[2] = { 3.14f, 6.28f };
    const uint32_t vOff = roB.writeObject(lutVals);
    const uint32_t rOff = roB.writeObject(DistrictLutPod{{}, 2u}, makeTestUuid(21, 1u));
    roB.linkOffset(rOff + uint32_t(offsetof(DistrictLutPod, curveTable)), vOff);
    std::vector<uint8_t> roBacking = roB.build(); // Simulates PROT_READ mmap slice from .orrapak

    std::array<std::span<uint8_t>, 1> mappedSlices = { std::span<uint8_t>{ roBacking } };
    const uint32_t roRawCrc = core::fastCrc32(roBacking);
    const size_t heapUsedBefore = heap.usedBytes();
    streamer.mountMappedBatchZeroCopy(mappedSlices, std::span<const uint32_t>{ &roRawCrc, 1 },
                                      /*checkExpectedRawCrc=*/true, roBacking.data(), roBacking.size(),
                                      /*ownsMapping=*/false, /*readOnlyDirect=*/true);
    assert(heap.usedBytes() == heapUsedBefore); // Literally ZERO RelocatableHeap bytes consumed!
    assert(streamer.resolve<DistrictLutPod>(makeTestUuid(21, 1u))->curveTable.get()[0] == 3.14f);

    // Clean unmount of all modes:
    assert(streamer.unmount(makeTestUuid(20, 1u)));
    for (uint8_t i = 0; i < 8; ++i)
        assert(streamer.unmount(makeTestUuid(10, i + 1u)));
    assert(streamer.memoryStats().activeSlabGroups == 0u);
    assert(streamer.unmount(parentFileId) && streamer.unmount(leafFileId));
}

} // namespace ocf1_streaming_example
```

---

### 9.2 Example 2: Quantizing Full-Precision `Scene::Mesh` -> 24 B `StaticTileBlob`, Async `SpatialRingStreamer` Paging & 4-Wide NEON QBVH4 Frustum Culling

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Jobs.hpp"
#include "Engine/Core/Scene.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <vector>

namespace statictile_baking_and_culling_example {

namespace core = engine::core;
namespace jobs = engine::jobs;

// Convert canonical 64 B Scene::Vertex (cm, +Z up, +X forward, linear RGB) -> 24 B PackedStaticVertex.
inline core::PackedStaticVertex packTileVertex(const core::Vertex& v, simd_float3 tileAnchorCm) noexcept {
    const simd_float3 localCm = v.p.xyz - tileAnchorCm;
    auto clampI16 = [](float val) noexcept -> int16_t {
        return int16_t(std::clamp(std::lround(val), -32767l, 32767l));
    };
    auto clampU16 = [](float val) noexcept -> uint16_t {
        return uint16_t(std::clamp(std::lround(val), 0l, 65535l));
    };

    core::PackedStaticVertex p{};
    // 1 mm quantization (10 units per cm -> ±32.767 m per parcel)
    p.px = clampI16(localCm.x * 10.0f);
    p.py = clampI16(localCm.y * 10.0f);
    p.pz = clampI16(localCm.z * 10.0f);
    p.materialId = uint16_t(std::clamp(v.p.w, 0.f, 65535.f));
    p.nx = clampI16(v.n.x * 32767.0f);
    p.ny = clampI16(v.n.y * 32767.0f);
    p.nz = clampI16(v.n.z * 32767.0f);
    p.flags = 0x1u; // shadow-caster bit
    p.u = clampU16(v.uv.x * 65535.0f);
    p.v = clampU16(v.uv.y * 65535.0f);

    const uint32_t r = uint32_t(std::clamp(v.c.x * 255.f, 0.f, 255.f));
    const uint32_t g = uint32_t(std::clamp(v.c.y * 255.f, 0.f, 255.f));
    const uint32_t b = uint32_t(std::clamp(v.c.z * 255.f, 0.f, 255.f));
    const uint32_t a = 255u; // AO
    p.colorRgba8 = r | (g << 8u) | (b << 16u) | (a << 24u);
    return p;
}

inline void runStaticTileStreamingAndNeonCull(core::ConfigRegistry& cfgReg) {
    // 1. Load mirrored SceneConfig & SpatialRingConfig.
    const auto sceneCfgRes = core::SceneConfig::loadDefaultConfig(cfgReg);
    const auto ringCfgRes  = core::SpatialRingConfig::loadDefaultConfig(cfgReg);
    assert(sceneCfgRes.ok() && ringCfgRes.ok());

    // 2. Author a canonical Mesh using SceneConfig pre-reservation (0 = unbounded caps).
    core::Mesh srcMesh = core::Mesh::createReserved(*sceneCfgRes.value());
    for (uint32_t i = 0; i < 64u; ++i) {
        core::Vertex v{};
        v.p  = { float(i % 8u) * 100.f, float(i / 8u) * 100.f, 0.f, /*materialId=*/3.f };
        v.n  = { 0.f, 0.f, 1.f, /*roughness=*/0.45f }; // +Z up normal
        v.c  = { 0.6f, 0.58f, 0.55f, /*emission=*/0.f };
        v.uv = { float(i % 8u) / 7.f, float(i / 8u) / 7.f, 0.f, 0.f };
        srcMesh.vertices.push_back(v);
    }
    for (uint32_t i = 0; i < 96u; ++i)
        srcMesh.indices.push_back(i % 64u);

    // 3. Cook function packing 24 B vertices + 16 clusters + 128 B NEON QBVH4 per tile key.
    auto fetchCookedTile = [&srcMesh](core::SpatialRingStreamer::TileKey k) -> std::vector<uint8_t> {
        const simd_float3 anchor = { float(k.x) * 5000.f, float(k.y) * 5000.f, 0.f };
        std::vector<core::PackedStaticVertex> packed;
        packed.reserve(srcMesh.vertices.size());
        for (const auto& v : srcMesh.vertices)
            packed.push_back(packTileVertex(v, { 0.f, 0.f, 0.f }));

        std::vector<core::TileClusterBatch> clusters;
        clusters.reserve(16u);
        for (uint32_t c = 0; c < 16u; ++c) {
            core::TileClusterBatch batch{};
            batch.boundsMin    = { float(c) * 200.f, 0.f, 0.f };
            batch.boundsMax    = { float(c) * 200.f + 180.f, 200.f, 300.f };
            batch.lodMinDistCm = (k.lod == 0u) ? 0.f : float(k.lod) * 5000.f;
            batch.lodMaxDistCm = float(k.lod + 1u) * 10000.f;
            batch.firstIndex   = (c * 6u) % uint32_t(srcMesh.indices.size());
            batch.indexCount   = 6u;
            batch.baseVertex   = 0u;
            batch.surfaceDomain = 1u;
            batch.filterBits   = 0x3u; // bit0 main + bit1 shadow
            clusters.push_back(batch);
        }
        return core::StaticTileCooker::cook(k.x, k.y, k.lod, anchor, packed, srcMesh.indices, std::move(clusters));
    };

    // 4. Stream concentric Chebyshev rings asynchronously on Jobs::Scheduler::submitIO!
    core::RelocatableHeap tileHeap(32u * 1024u * 1024u);
    jobs::Scheduler sched(4);
    core::SpatialRingConfig ringCfg = *ringCfgRes.value();
    ringCfg.lod0Radius = 1;
    ringCfg.lod1Radius = 2;
    ringCfg.lod2Radius = 2; // 5x5 = 25 tiles
    core::SpatialRingStreamer streamer(tileHeap, sched, ringCfg);

    streamer.update(/*centerX=*/0, /*centerY=*/0, fetchCookedTile);
    streamer.drain(/*centerX=*/0, /*centerY=*/0, fetchCookedTile);
    assert(streamer.tiles().size() == 25u);

    // 5. Frustum-cull every resident tile's 128 B NEON QBVH4 (main pass filterBits = 0x1):
    const simd_float4 frustumPlanes[6] = {
        {  1.f,  0.f,  0.f,   -400.f }, // x >= 400
        { -1.f,  0.f,  0.f,   1400.f }, // x <= 1400
        {  0.f,  1.f,  0.f,    500.f }, // y >= -500
        {  0.f, -1.f,  0.f,    500.f }, // y <= 500
        {  0.f,  0.f,  1.f,    500.f }, // z >= -500
        {  0.f,  0.f, -1.f,    500.f }, // z <= 500
    };
    uint32_t visibleClusters = 0u;
    for (const auto& resident : streamer.tiles()) {
        const core::StaticTileHeader* hdr = streamer.resolve(resident);
        assert(hdr != nullptr && hdr->magic == core::kStaticTileMagic);
        core::cullTileFrustumNEON(*hdr, frustumPlanes, hdr->anchorCm, /*mainPass=*/0x1u,
                                  [&visibleClusters](const core::TileClusterBatch&) {
                                      ++visibleClusters;
                                  });
    }
    assert(visibleClusters > 0u);
}

} // namespace statictile_baking_and_culling_example
```

---

### 9.3 Example 3: Verifying `StaticTileHeader` Integrity Inside `FetchBlob` & Combining Parallel CRC32 Segments via `fastCrc32Combine`

Because `SpatialRingStreamer::update()` commits blobs without re-running CRC32 on the main thread, production disk loaders should verify `StaticTileHeader::magic` and `crc32` asynchronously inside `fetchBlob` (running off the main thread on `ioThread`!). This example also demonstrates `fastCrc32Combine()` for chunked streaming checksums.

```cpp
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include <cassert>
#include <cstdint>
#include <cstring>
#include <span>
#include <vector>

namespace tile_verify_and_combine_example {

namespace core = engine::core;

// Verifies a cooked 1OST StaticTileBlob in ONE aligned Hybrid192 pass using GF(2) linearity!
inline bool verifyStaticTileBlobFast(std::span<const uint8_t> bytes) noexcept {
    if (bytes.size() < sizeof(core::StaticTileHeader))
        return false;
    core::StaticTileHeader hdr{};
    std::memcpy(&hdr, bytes.data(), sizeof(hdr));
    if (hdr.magic != core::kStaticTileMagic || hdr.totalBytes != bytes.size())
        return false;

    // StaticTileCooker computed checksum(blob with hdr.crc32 == 0).
    // Compute rawCrc once, then cancel hdr.crc32 at offsetof(StaticTileHeader, crc32) via fastCrc32Combine!
    constexpr size_t kCrcOff  = offsetof(core::StaticTileHeader, crc32);
    constexpr size_t kTailOff = kCrcOff + sizeof(uint32_t);
    const uint32_t prefixCrc = core::fastCrc32Update(0u, bytes.data(), kCrcOff);
    const uint32_t zeroWord  = 0u;
    const uint32_t withZero  = core::fastCrc32Update(prefixCrc, &zeroWord, sizeof(zeroWord));
    const uint32_t tailCrc   = core::fastCrc32Update(0u, bytes.data() + kTailOff, bytes.size() - kTailOff);
    const uint32_t computed  = core::fastCrc32Combine(withZero, tailCrc, bytes.size() - kTailOff);
    return computed == hdr.crc32;
}

inline void testTileVerifyAndCombine() {
    std::vector<core::PackedStaticVertex> verts(32);
    std::vector<uint32_t> idxs(48, 0u);
    std::vector<core::TileClusterBatch> clusters(2);
    clusters[0].boundsMax = { 100.f, 100.f, 100.f };
    clusters[1].boundsMax = { 200.f, 100.f, 100.f };

    auto blob = core::StaticTileCooker::cook(0, 0, 0, { 0, 0, 0 }, verts, idxs, clusters);
    assert(verifyStaticTileBlobFast(blob));

    // Single-bit corruption MUST be rejected!
    blob[blob.size() / 2u] ^= 0x01u;
    assert(!verifyStaticTileBlobFast(blob));
}

} // namespace tile_verify_and_combine_example
```

---

### 9.4 Example 4: `MAP_PRIVATE` CoW Polymorphic Zero-Copy Mount + `RelocatableHeap` Defragmentation Survival (`OffsetPtr` & Mixed `mmap` `UuidLink` Resolution)

Demonstrates two subtle real-world production paths:
1. Mounting a polymorphic `OCF1` asset backed by an OS `MAP_PRIVATE` mapping (`ownsMapping = true`, `readOnlyDirect = false`), where `CoreStreamer` patches only the vtable page via Copy-on-Write and automatically executes `::munmap()` when the last file in the `MappedRegion` is unmounted.
2. Mounting a dependent `OCF1` asset into `RelocatableHeap` whose `UuidLink` references that `mmap`ped polymorphic asset, running `heap.defragmentStep()` to physically relocate the heap blob, and proving that `OffsetPtr` survives relocation untouched AND `streamer.resolve<T>(link.uuid)` resolves across the heap-to-`mmap` boundary cleanly (even though `link.resolved` is `{}` for `mmap`ped targets!).

```cpp
#include "Engine/Core/CoreFile.hpp"
#include <cassert>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <sys/mman.h>
#include <vector>

namespace cow_mmap_and_defrag_example {

namespace core = engine::core;

struct AcousticsModel {
    virtual ~AcousticsModel() = default;
    virtual float reflectionGain(float freqHz) const = 0;
};

struct StoneArchAcoustics final : AcousticsModel {
    float baseGain = 0.78f;
    float hfRollOff = 0.00005f;
    float reflectionGain(float freqHz) const override {
        return baseGain / (1.0f + freqHz * hfRollOff);
    }
};

struct CourtyardAcousticZone {
    core::OffsetPtr<float> impulseCurve; // 4 B self-relative -> survives heap defrag!
    core::UuidLink         modelLink{};  // Points to mmap-resident StoneArchAcoustics!
    uint32_t               curveLen = 0u;
};

inline core::Uuid makeId(uint8_t a, uint8_t b) noexcept {
    return core::Uuid{{ 0xA1, 0xC0, 0x05, 0x71, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, a, b }};
}

inline void runCowMmapAndDefragVerification() {
    constexpr uint64_t kStoneTypeId = core::typeIdOf("orra::audio::StoneArchAcoustics");
    core::VTableRegistry vtables;
    vtables.registerType<StoneArchAcoustics>(kStoneTypeId);

    // 1. Cook polymorphic leaf CoreFile intended for MAP_PRIVATE CoW mmap mounting:
    const core::Uuid leafFileId   = makeId(1, 1);
    const core::Uuid leafExportId = makeId(1, 2);
    core::CoreFileBuilder leafBuilder(leafFileId);
    leafBuilder.writeObject(StoneArchAcoustics{}, leafExportId, kStoneTypeId);
    const std::vector<uint8_t> leafBytes = leafBuilder.build();

    // Allocate an OS anonymous MAP_PRIVATE mapping (4096/16384 page-aligned) simulating mmap'd .orrapak:
    const size_t mapLen = core::alignUp(leafBytes.size(), 16384u);
    void* mapped = ::mmap(nullptr, mapLen, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0);
    assert(mapped != MAP_FAILED);
    std::memcpy(mapped, leafBytes.data(), leafBytes.size());

    // 2. Cook dependent parent CoreFile (mounted in RelocatableHeap) referencing mmap leaf:
    const core::Uuid parentFileId   = makeId(2, 1);
    const core::Uuid parentExportId = makeId(2, 2);
    core::CoreFileBuilder parentBuilder(parentFileId);
    const float curve[4] = { 1.0f, 0.5f, 0.25f, 0.125f };
    const uint32_t curveOff = parentBuilder.writeObject(curve);
    const uint32_t zoneOff  = parentBuilder.writeObject(CourtyardAcousticZone{{}, {}, 4u}, parentExportId);
    parentBuilder.linkOffset(zoneOff + uint32_t(offsetof(CourtyardAcousticZone, impulseCurve)), curveOff);
    parentBuilder.addImport(zoneOff + uint32_t(offsetof(CourtyardAcousticZone, modelLink)), leafExportId);
    const std::vector<uint8_t> parentBytes = parentBuilder.build();

    core::RelocatableHeap heap(2u * 1024u * 1024u);
    core::GlobalUuidTable uuids(128);
    core::CoreStreamer streamer(heap, uuids, vtables);

    // 3. Mount leaf zero-copy with ownsMapping=true, readOnlyDirect=false (CoW patches vtable in place!):
    std::array<std::span<uint8_t>, 1> slices = {
        std::span<uint8_t>{ static_cast<uint8_t*>(mapped), leafBytes.size() }
    };
    const uint32_t leafRawCrc = core::fastCrc32(leafBytes);
    streamer.mountMappedBatchZeroCopy(slices, std::span<const uint32_t>{ &leafRawCrc, 1 },
                                      /*checkExpectedRawCrc=*/true, mapped, mapLen,
                                      /*ownsMapping=*/true, /*readOnlyDirect=*/false);
    assert(streamer.memoryStats().activeMappedRegions == 1u);
    assert(streamer.memoryStats().heapUsedBytes == 0u);

    // 4. Create intentional checkerboard hole ahead of parent in RelocatableHeap, then mount parent:
    const auto hole = heap.allocate(65536u, 64u);
    const auto parentHandle = streamer.mountInPlace(parentBytes);
    const void* parentAddrBefore = heap.resolve(parentHandle);
    assert(heap.free(hole));

    // 5. Slide parent down by ~64 KiB via RelocatableHeap::defragmentStep():
    const size_t moved = heap.defragmentStep(256u * 1024u);
    assert(moved > 0u && heap.resolve(parentHandle) != parentAddrBefore);

    // 6. Verify OffsetPtr survived physical relocation with ZERO fixups, and resolve mmap target via streamer:
    const auto* zone = streamer.resolve<CourtyardAcousticZone>(parentExportId);
    assert(zone != nullptr && zone->curveLen == 4u);
    assert(std::fabs(zone->impulseCurve.get()[3] - 0.125f) < 1e-6f);

    // Subtle contract: because leaf is mmap-mounted, zone->modelLink.resolved is empty {},
    // whereas streamer.resolve<AcousticsModel>(zone->modelLink.uuid) resolves staticAddress directly!
    assert(!zone->modelLink.resolved);
    const auto* model = streamer.resolve<AcousticsModel>(zone->modelLink.uuid);
    assert(model != nullptr && std::fabs(model->reflectionGain(2000.f) - (0.78f / 1.10f)) < 1e-5f);

    // 7. Unmount parent, then unmount leaf -> CoreStreamer automatically calls ::munmap(mapped, mapLen)!
    assert(streamer.unmount(parentFileId));
    assert(streamer.unmount(leafFileId));
    assert(streamer.memoryStats().activeMappedRegions == 0u);
    assert(streamer.memoryStats().mappedBytes == 0u);
}

} // namespace cow_mmap_and_defrag_example
```

---

### 9.5 Example 5: Zero-Allocation Broadphase Spatial Box Overlap Query Using `testQBVH4BoxNEON()`

While `cullTileFrustumNEON()` handles render frustum culling, physics broadphase, audio occlusion probes, and gameplay trigger volumes need **world-space AABB queries** against resident `StaticTileBlob`s. `StaticTileBlob.hpp:154-173` exposes `testQBVH4BoxNEON(node, qMin, qMax)` directly; this reusable helper mirrors `cullTileFrustumNEON`'s zero-allocation `stack[128]` + `overflowStack` discipline for O(log4 N) static geometry overlap queries:

```cpp
#include "Engine/Core/StaticTileBlob.hpp"
#include <bit>
#include <cassert>
#include <cstdint>
#include <vector>

namespace statictile_box_query_example {

namespace core = engine::core;

// Query all TileClusterBatches in a mounted StaticTileHeader overlapping world AABB [worldMin, worldMax].
// Zero heap allocations for all balanced trees (stack[128] covers > 10^15 leaves; spills safely if unbalanced).
template <class Visit>
inline void queryTileBoxNEON(const core::StaticTileHeader& tile,
                             simd_float3 worldMin,
                             simd_float3 worldMax,
                             uint16_t requiredFilterBits,
                             Visit&& onOverlap) {
    if (!tile.bvhNodeCount || !tile.clusterCount)
        return;

    // Transform query box once into tile-local space (matches StaticTileCooker cluster bounds):
    const simd_float3 qMin = worldMin - tile.anchorCm;
    const simd_float3 qMax = worldMax - tile.anchorCm;

    // Fast tile-level AABB reject before touching QBVH4 nodes:
    if (tile.boundsMax.x < qMin.x || tile.boundsMin.x > qMax.x ||
        tile.boundsMax.y < qMin.y || tile.boundsMin.y > qMax.y ||
        tile.boundsMax.z < qMin.z || tile.boundsMin.z > qMax.z) {
        return;
    }

    const core::QBVH4Node* nodes = tile.bvhNodes.get();
    const core::TileClusterBatch* clusters = tile.clusters.get();

    int32_t stack[128];
    uint32_t top = 0u;
    std::vector<int32_t> overflowStack;
    stack[top++] = 0;

    while (top > 0u || !overflowStack.empty()) {
        const int32_t nodeIdx = !overflowStack.empty()
            ? [&]() { int32_t v = overflowStack.back(); overflowStack.pop_back(); return v; }()
            : stack[--top];

        const core::QBVH4Node& node = nodes[nodeIdx];
        uint32_t mask = core::testQBVH4BoxNEON(node, qMin, qMax);
        while (mask != 0u) {
            const unsigned lane = unsigned(std::countr_zero(mask));
            mask &= mask - 1u;
            const int32_t ref = node.child[lane];
            if (ref >= 0) {
                if (top < 128u) [[likely]]
                    stack[top++] = ref;
                else
                    overflowStack.push_back(ref);
            } else {
                const uint32_t first = uint32_t(-ref - 1);
                const uint32_t cnt   = node.clusterCount[lane];
                for (uint32_t c = first; c < first + cnt; ++c) {
                    const core::TileClusterBatch& cl = clusters[c];
                    if ((cl.filterBits & requiredFilterBits) != requiredFilterBits)
                        continue;
                    const bool overlaps =
                        (cl.boundsMin.x <= qMax.x && cl.boundsMax.x >= qMin.x) &&
                        (cl.boundsMin.y <= qMax.y && cl.boundsMax.y >= qMin.y) &&
                        (cl.boundsMin.z <= qMax.z && cl.boundsMax.z >= qMin.z);
                    if (overlaps)
                        onOverlap(cl);
                }
            }
        }
    }
}

inline void runBoxOverlapSmokeTest() {
    std::vector<core::PackedStaticVertex> verts(16);
    std::vector<uint32_t> indices(24, 0u);
    std::vector<core::TileClusterBatch> clusters(32);
    for (uint32_t i = 0; i < 32u; ++i) {
        clusters[i].boundsMin  = { float(i) * 100.f, 0.f, 0.f };
        clusters[i].boundsMax  = { float(i) * 100.f + 80.f, 100.f, 200.f };
        clusters[i].filterBits = 0x1u;
    }
    const simd_float3 tileAnchor = { 5000.f, 0.f, 0.f };
    const auto blob = core::StaticTileCooker::cook(1, 0, 0, tileAnchor, verts, indices, clusters);
    const auto* hdr = reinterpret_cast<const core::StaticTileHeader*>(blob.data());

    // Query world X in [5350, 5620] -> tile-local [350, 620] -> hits clusters 3, 4, 5, 6 (4 exact hits):
    uint32_t hits = 0u;
    queryTileBoxNEON(*hdr, { 5350.f, 10.f, 10.f }, { 5620.f, 90.f, 150.f }, 0x1u,
                     [&hits](const core::TileClusterBatch&) { ++hits; });
    assert(hits == 4u);
}

} // namespace statictile_box_query_example
```

---

## 10. Apple M5 Max Performance, Memory Budgets & Comparison vs. UE 5.9

All measurements below are verified on **Apple M5 Max** (`ARCHITECTURE.md:75-85`, `CoreFile.hpp:56-58`, `CoreArchitectureTest.cpp:784-829`):

| Axis | OrraMetal (Measured M5 Max) | UE 5.9 Reference (macOS Metal) | Advantage |
|---|---:|---:|---:|
| `Hybrid192` CRC32 throughput (1 MiB aligned) | **92–99 GB/s** (`192 B/iter`, 8-way PMULL + 4-way `__crc32d`) | ~0.8–2.5 GB/s (`FCrc::MemCrc32`) | **40–100x** |
| Zero-copy RO POD `OCF1` mount (`mmap`, 0 vtables/imports) | **~82 ns / file** (`0` memcpy, `0` heap allocs, `0` CoW faults) | ~250 µs (`UObject` deserialize + `PostLoad`) | **~3,000x** |
| Full `OCF1` CRC32 + mmap mount (16 KiB asset) | **3.51 µs** (`10,917 MB/s` validate) | ~250 µs (`UObject::PostLoad`) | **71.2x** |
| `SpatialRingStreamer::update()` (32 active tiles) | **0.21 µs p50** / **0.33 µs p99** | ~600 µs (`UWorldPartition` / `StreamingManager`) | **2,871x** |
| Per-mounted-file runtime metadata (`MountedFile` + `Record`) | **56 B** + **56 B** = **112 B** (`0` per-file `std::vector`) | `~2.4–6.0 KiB` (`UPackage` + `FObjectExport` + `UObject`) | **21–53x leaner** |
| Static world vertex footprint (`PackedStaticVertex` vs `Vertex`) | **24 B / vertex** (`5.33` verts / 128 B cache line) | `48–64 B` (`FStaticMeshBuildVertex` / unpacked streams) | **2.0–2.67x** |
| QBVH4 node size & SIMD width | **128 B** (`alignas(128)`, 4-wide NEON = 1 cache line) | 2-wide scalar/SSE BVH (~2–4 cache lines/test) | **2–4x fewer misses** |

```mermaid
xychart-beta
    title "Asset Mount & Spatial Ring Streaming Latency: OrraMetal vs UE 5.9 (microseconds, lower is better)"
    x-axis ["OCF1 16K Mount", "32-Tile Ring Tick", "RO POD Mount (x100)"]
    y-axis "Microseconds (us)" 0 --> 620
    bar [3.51, 0.21, 8.2]
    bar [250.0, 600.0, 25000.0]
```
*(Series 1 = OrraMetal M5 Max measured; Series 2 = UE 5.9 macOS reference; note 100x RO POD mount in UE 5.9 exceeds 620 µs chart ceiling at 25,000 µs.)*

### 10.2 60 fps (`16.67 ms`) Streaming & Culling Frame Budget Worksheet on Apple M5 Max

Using the verified M5 Max rates above, a full open-world city frame at `121` resident `StaticTileBlob` parcels (`lod2_radius = 5`) + active district `OCF1` streaming consumes **< 0.35% of the 16.67 ms 60 fps budget**:

| Streaming / Culling Stage | Work per Frame | Measured / Derived M5 Max Cost | % of 16.67 ms Frame |
|---|---|---:|---:|
| `SpatialRingStreamer::update()` (ring diff + swap-pop evict + sort + IO submit) | `121` ring cells (`<= 4` commits) | **`~0.8–3.5 µs`** (`0.21 µs` p50 @ 32 tiles) | `0.02%` |
| `mountBatchParallel()` (16× 16 KiB `OCF1` assets = `256 KiB` single slab, SuperCluster) | Hybrid192 dual-CRC + L1D memcpy + vtable | **`~6–12 µs`** | `0.07%` |
| `mountMappedBatchZeroCopy(..., readOnlyDirect=true)` (64× RO POD assets over `mmap`) | Dual-CRC + `GlobalUuidTable` publish | **`~5.3 µs`** (`~82 ns/file` post-CRC) | `0.03%` |
| `cullTileFrustumNEON()` across `121` tiles (`~4,000` clusters, `128 B` QBVH4) | 4-wide NEON SIMD + `vaddvq_u32` | **`~15–30 µs`** (single core; `< 5 µs` parallel) | `0.18%` |
| `RelocatableHeap::defragmentStep(256 KiB)` (idle frames only) | `memmove` @ >400 GB/s unified memory | **`~4–8 µs`** | `0.05%` |
| **Total Combined Asset Streaming + Static Culling Budget** | **Full open-world traversal** | **`~30–58 µs` (`0.058 ms`)** | **`< 0.35%`** |

### 10.3 Binary Format Magic, Alignment & Header Quick-Reference Sheet

| Format | Magic Constant (`uint32_t`) | Header `sizeof` / `alignof` | Checksum Offset & Algorithm | RelocatableHeap Alloc Align | Internal Pointer Type |
|---|---|---|---|---:|---|
| **`OCF1` CoreFile** | `kCoreFileMagic = 0x3146434Fu` (`"OCF1"`) | `72 B` / `8 B` (`static_assert == 72`) | `offset 64`, IEEE 802.3 (`Hybrid192` / `resources::checksum`) | `64 B` (individual & slab); `0 B` (`mmap`) | `OffsetPtr<T>` (`4 B`, `±2 GiB`) + `UuidLink` (`32 B`) |
| **`1OST` StaticTileBlob** | `kStaticTileMagic = 0x54534F31u` (`"1OST"`) | `160 B` / `16 B` (`simd_float3` align!) | `offset 144`, IEEE 802.3 (`resources::checksum`) | `128 B` (`kCacheLine` — preserves 128 B QBVH4 alignment!) | `OffsetPtr<T>` (`4 B`, 5 section roots in header) |
| **`Scene::Vertex`** | Runtime POD (no header) | `64 B` / `16 B` (`static_assert == 64`) | N/A | `16 B` / `128 B` (`std::vector` or `Arena`) | Contiguous index buffer (`uint32_t`) |

---

## 11. Concurrency Contract, Subtle ABI/Header Nuances & Troubleshooting Playbook

### 11.1 Threading Contract

1. **`CoreStreamer` Mount/Unmount on Owner Thread:** `mountInPlace`, `mountBatchParallel`, `mountMappedBatchZeroCopy`, and `unmount` mutate `GlobalUuidTable`, `RelocatableHeap`, and `mounted[]`, so invoke them on the streaming owner thread (`mountBatchParallel` and `mountMappedBatchZeroCopy` internally fan out validation/memcpy/vtable patching across `AllCoreTeam` and join before mutating `GlobalUuidTable`).
2. **Concurrent Reads on Mounted Blobs:** Between `unmount()` and `RelocatableHeap::defragmentStep()`, arbitrary numbers of worker threads may concurrently call `streamer.resolve<T>(uuid)`, traverse `OffsetPtr<T>` graphs, call virtual methods on patched `VTableRegistry` objects, and run `cullTileFrustumNEON()` on mounted `StaticTileHeader`s.
3. **`SpatialRingStreamer` `fetchBlob` Runs on Background `ioThread`:** `fetchBlob` executes on `jobs::Scheduler`'s `QOS_CLASS_UTILITY` `ioThread`, so it MUST be thread-safe and capture only immutable data or thread-safe file handles (`~SpatialRingStreamer()` waits on all pending `ioHandles` before destruction).

### 11.2 Subtle Header-vs-Config & ABI Findings

1. **`StaticTileHeader` Is 160 Bytes (NOT 128 Bytes) Due to `simd_float3` + `float pad0`/`pad1` Alignment (`StaticTileBlob.hpp:94-117`):**
   - Because Apple `<simd/simd.h>` defines `sizeof(simd_float3) == 16` and `alignof(simd_float3) == 16`, placing `float pad0` after `anchorCm` leaves 12 bytes of implicit compiler padding before `boundsMin` (offset `48`), and `float pad1` leaves 12 bytes before `boundsMax` (offset `80`), making `sizeof(StaticTileHeader) == 160` and `offsetof(StaticTileHeader, crc32) == 144`. Always use `sizeof(StaticTileHeader)` and `offsetof(...)`, never hardcoded byte offsets!
2. **`UuidLink::resolved` Stays Null When Targeting a Zero-Copy `mmap`ped CoreFile (`CoreFile.hpp:1494-1510`):**
   - `mountMappedBatchZeroCopy` stores `entry.blobHandle = {}` and `entry.staticAddress = payloadDst + exp.payloadOffset`. If a dependent CoreFile imports a UUID exported from an `mmap`ped CoreFile, its patched `UuidLink::resolved` will be `{}` (`false`), while `streamer.resolve<T>(link.uuid)` resolves directly via `staticAddress`! Always resolve cross-asset links through `streamer.resolve<T>(link.uuid)` (or check both `link.resolved` and `GlobalUuidTable`) when mixing heap-mounted and `mmap`-mounted files.
3. **`mountBatchParallel` Phase 1 Reserves `blobs[i].size()` Instead of `payloadBytes` (`CoreFile.hpp:1194-1199`):**
   - Deliberately trades ~1–2% extra slab space (header/directory bytes) to avoid touching cold blob DRAM on the main thread during Phase 1 before the parallel pass. Additionally, unmounting individual files inside a `SlabGroup` or `MappedRegion` releases the backing slab/`mmap` only once **all** `liveFiles` in that group have been unmounted (`liveFiles == 0`).
4. **`SpatialRingStreamer::update()` Does Not Validate `StaticTileHeader::crc32` or `magic` (`StaticTileBlob.hpp:531-553`):**
   - Only checks `item.blob.size() >= sizeof(StaticTileHeader)` before `memcpy` into `RelocatableHeap`. Perform CRC32 + magic verification inside your background `fetchBlob` callback (see Example 3) so corrupted tiles never reach `cullTileFrustumNEON()`.
5. **`SpatialRingStreamer` Empty-Tile Re-Request Loop (`StaticTileBlob.hpp:531-532, 585`):**
   - Returning an empty `std::vector<uint8_t>` from `fetchBlob` erases the tile from `inFlightSet` without inserting it into `residentIndex`, causing the next `update()` to schedule the same empty tile again! For empty ocean/air parcels, return a minimal valid cooked `StaticTileCooker::cook(x, y, lod, anchor, {}, {}, {})` blob (`160 B`, `0` clusters, `0` BVH nodes) so it sits cleanly in `residentIndex` and skips immediately in `cullTileFrustumNEON()`.
6. **`SceneConfig::max_vertices_per_mesh` & `max_indices_per_mesh` Enforcement (`Scene.hpp`, `AssetCooker.hpp`):**
   - `Mesh::reserveFromConfig()` pre-reserves `initial_*_capacity` (clamped by non-zero caps), `SceneConfig::validateMeshCounts()` / `Mesh::validateLimits()` / `Mesh::tryAddVertex()` / `Mesh::tryAddIndex()` / `Mesh::tryAddTriangle()` enforce per-mesh caps directly, and `CookBundleBuilder::tryAddMesh()` / `CookBundleView::open(bytes, cfg, sceneCfg)` enforce them at cook and zero-copy bundle load time (`0` = unbounded).

### 11.3 Troubleshooting Playbook

| Symptom | Root Cause | Verified Fix |
|---|---|---|
| `mountInPlace` throws `"CoreFile mounted out of bottom-up dependency order"` | Mounted a parent CoreFile before one of its `CoreImport::dependencyUuid` leaves was inserted into `GlobalUuidTable`. | Sort blobs via `CoreStreamer::bottomUpOrder()` (or use `.orrapak`'s pre-baked topological DAG) before mounting. |
| `mountMappedBatchZeroCopy(..., readOnlyDirect=true)` throws `"Read-only direct CoreFile mount requires 0 vtable patches and 0 imports"` | Passed a polymorphic CoreFile (`vtablePatchCount > 0`) or one with cross-file `UuidLink`s (`importCount > 0`) to a `PROT_READ` direct mount. | Pass `readOnlyDirect = false` over a `MAP_PRIVATE` writable CoW mapping, OR cook pure POD + `OffsetPtr` blobs for `readOnlyDirect = true`. |
| `mountInPlace` throws `"Unregistered polymorphic CoreFile TypeId"` | Forgot to call `vtables.registerType<Derived>(typeIdOf("..."))` before mounting, or misspelled the type name string. | Register all polymorphic `OCF1` classes at bootstrap using shared `constexpr uint64_t` `typeIdOf(...)` constants. |
| `OffsetPtr::set` throws `"OffsetPtr displacement out of 2 GiB range"` | Attempted to link an `OffsetPtr<T>` to a target outside the same `OCF1` blob (`> ±2 GiB` away). | Use `OffsetPtr<T>` strictly for intra-blob links; use `UuidLink` for cross-file references. |
| `SpatialRingConfig::fromConfig` fails with `RangeViolation` on `lod2_radius` | Configured `lod0_radius > lod1_radius` or `lod1_radius > lod2_radius`, or a radius `> 16384`. | Enforce `0 <= lod0_radius <= lod1_radius <= lod2_radius <= 16384`. |
| `cullTileFrustumNEON` returns `0` clusters even when camera looks directly at tile | Frustum plane normals point **outward** instead of **inward**, OR passed wrong `translation` (double-adding `hdr->anchorCm` when cluster bounds were already in world space). | `testQBVH4FrustumNEON` tests `dot(n, pVertex) + d >= 0` (inward-facing plane normals!). Pass `translation = {0,0,0}` if cluster bounds are already world-space, or `hdr->anchorCm` if tile-local. |
| `CoreStreamer::memoryStats().heapUsedBytes` stays non-zero after unmounting 7 of 8 batch files | Files mounted via `mountBatchParallel` share one `SlabGroup`; the slab frees only when `liveFiles` drops to `0`. | Unmount the entire district batch together (`unmountBatch(uuids)`), or use `mountInPlace` for individually evicted assets. |
| `SpatialRingStreamer::pendingCount()` never drops to `0` | `fetchBlob` returned an empty `< 160 B` vector for an empty tile, causing re-submission on every `update()`. | Return a minimal valid empty `StaticTileCooker::cook(...)` (`160 B`) for empty spatial cells. |

---

## 12. Shared Unreal-Compatibility Math Shim (`Engine/Compat/CoreMinimal.h`)

- **Header:** `OrraMetal/Engine/Compat/CoreMinimal.h` (206 lines, global namespace + `namespace FMath`, `#include <simd/simd.h>`)
- **Include Flag:** `-IOrraMetal/Engine/Compat`
- **Verified Callers:** Shared gameplay/biomechanics headers and standalone C++20 tests compiled outside Unreal (`Game/Characters/Garments/{ArmPass,ArmReach}.hpp`, `Game/Runtime/RemoteCharacter.hpp`, `tests/{ArmEffortTest,FootingSurfaceTest,SkeletonBindTest}.cpp`, and `AliceSlop/Source/AliceSlop` headers compiled in OrraMetal test harnesses).

### 12.1 Why `CoreMinimal.h` Exists & Sign-Convention Contract

Shared character-rigging, garment-reach, footing, and biomechanics headers live across both the Unreal project (`AliceSlop/Source/AliceSlop`) and standalone OrraMetal C++20/Metal builds. Rather than pulling in Unreal's `CoreMinimal.h` or maintaining forked math copies, `OrraMetal/Engine/Compat/CoreMinimal.h` provides a narrow, zero-dependency `<simd/simd.h>` adapter matching Unreal 5's double-precision LWC math types and exact Euler sign conventions:

- **Quaternion Layout:** `FQuat` stores double-precision **`(X, Y, Z, W)`** (`Identity = {0, 0, 0, 1}`), delegating multiplication, normalization, conjugation, vector rotation, SLERP, and vector-to-vector construction directly to Apple's `simd_quatd` primitives (`simd_mul`, `simd_normalize`, `simd_conjugate`, `simd_act`, `simd_slerp`, `simd_quaternion`).
- **Rotator Sign Convention (Critical Invariant):** `FRotator { Pitch, Yaw, Roll }` uses **degrees** with **reversed Pitch and Roll signs** matching Unreal's convention:
  - `FRotator::Quaternion()` composes intrinsic Z-Y-X as `FQuat({0, 0, 1}, Yaw * rad) * FQuat({0, 1, 0}, -Pitch * rad) * FQuat({1, 0, 0}, -Roll * rad)`.
  - `FQuat::Rotator()` inverts that exact mapping (`Pitch = deg(asin(clamp(2*(XZ - WY), -1, 1)))`, `Yaw = deg(atan2(2*(WZ + XY), 1 - 2*(Y^2 + Z^2)))`, `Roll = -deg(atan2(2*(WX + YZ), 1 - 2*(X^2 + Y^2)))`).

### 12.2 Complete Symbol & Behavior Reference (`OrraMetal/Engine/Compat/CoreMinimal.h`)

| Category | Symbols | Exact Implementation & Safety Invariants |
|---|---|---|
| **Scalar & String Aliases** | `int32`, `uint32`, `SIZE_T`, `FName` (`std::string_view`), `TEXT(a)`, `PI` (`3.14159265358979323846f`), `UE_ARRAY_COUNT(a)` | Zero-overhead aliases for portable header signatures (`UE_ARRAY_COUNT` delegates to `int(std::size(a))`). |
| **Container Shim** | `template <class T> struct TArray : std::vector<T>` | Adds `IsEmpty()`, `SetNum(int)` (`resize`), and bounds-checked `IsValidIndex(int)` (`i >= 0 && size_t(i) < size()`). |
| **`FVector`** | `double X, Y, Z`; `ZeroVector`, `ForwardVector`; `xyz() -> simd_double3`; `operator\|` (dot), `operator/` (safe); `Dist`/`Distance`, `Size`/`SizeSquared`/`Size2D`, `IsNearlyZero` (`maxAbs <= 0.0001`), `GetSafeNormal(tol=1e-8, fallback=ZeroVector)`, `GetSafeNormal2D`, `GetClampedToMaxSize(limit)` | Division by `0.0` or non-finite scalar returns `ZeroVector` cleanly rather than producing `NaN`/`Inf`. |
| **`FQuat`** | `double X, Y, Z, W`; `Identity`; `simd_quatd` / `(axis, angle)` ctors; `operator*`, `operator\|`, `SizeSquared`, `GetNormalized`/`Normalize`, `Inverse()` (`simd_conjugate`, unit-quaternion assumption), `RotateVector`, `Slerp`, `FastLerp` (shortest-hemisphere sign flip on `(a\|b) < 0`), `ToRotationVector`/`MakeFromRotationVector` (`1e-12` small-angle guard), `FindBetweenNormals`, `FindBetweenVectors` (near-zero -> `Identity`), `Rotator()` | Direct Apple Accelerate/SIMD backing with zero external dependencies. |
| **`FRotator` & `FTransform`** | `FRotator { Pitch, Yaw, Roll }` (`ZeroRotator`, `NormalizeAxis(x)` via `std::remainder(x, 360.)`, `Quaternion()`); `FTransform { FQuat rotation; FVector position; }` (`Identity`) | Matches Unreal's degree-space reversed Pitch/Roll Euler mapping; `FTransform` is a compact rigid `(rotation, position)` pair (no scale field). |
| **`namespace FMath`** | `Min`, `Max`, `Max3`, `Abs`, `Sin`, `Cos`, `Acos`, `Atan2`, `Exp`, `Square`, `Sign`, `Sqrt`, `Tanh`, `Fmod`, `Clamp`, `Lerp`, `SmoothStep`, `UnwindRadians` (`std::remainder(v, 2*PI)`), `FloorToInt`, `CeilToInt`, `FloorToFloat`, `CubicInterp(p, dp, q, dq, u)` | Header-only C++20 `std` wrappers plus cubic Hermite interpolation (`CubicInterp`) and exact `[-pi, +pi]` radian unwinding. |
