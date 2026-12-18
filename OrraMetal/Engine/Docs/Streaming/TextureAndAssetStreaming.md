# OrraMetal Texture & Asset Streaming Reference Manual

> **Primary Headers:**
> - [`Engine/Streaming/AssetBundlePack.hpp`](../../Streaming/AssetBundlePack.hpp) (`1,269` lines — `.orrapak` archive writer/reader, DAG baker, zero-copy `mmap`/`MTLBuffer` mounts)
> - [`Engine/Streaming/TextureStreamPool.hpp`](../../Streaming/TextureStreamPool.hpp) (`4,162` lines — `TextureMipPackWriter`, `StreamHardwareProfile`, `.orst`, `.orgt`, `HeapRangeAllocator`, `TextureStreamPool`)
> - [`Engine/Streaming/ResourceStreamEngine.hpp`](../../Streaming/ResourceStreamEngine.hpp) (`1,322` lines — O(1) `safeTravelMarginCm` + 16-wide Quad-NEON orchestrator, `EventBus` channels, `fx::Effect` facade)
>
> **Metal Shaders:**
> - [`Engine/Streaming/StreamingDecompress.metal`](../../Streaming/StreamingDecompress.metal) (`591` lines — 40-core GPU-direct `.orgt` RGBA8 & ASTC 4×4 compute decoders + bit-exact GPU verifiers)
> - [`Engine/Streaming/StreamingFeedback.metal`](../../Streaming/StreamingFeedback.metal) (`123` lines — double-buffered SIMD-coalesced GPU mip feedback & private-texture readback)
>
> **Mirrored Configs:**
> - [`Engine/Config/Streaming/texture_stream_pool_config.json`](../../Config/Streaming/texture_stream_pool_config.json) (`Streaming/TextureStreamPool`, `schema_version = 1`)
> - [`Engine/Config/Streaming/resource_stream_engine_config.json`](../../Config/Streaming/resource_stream_engine_config.json) (`Streaming/ResourceStreamEngine`, `schema_version = 1`)
>
> **Verification & Hardware Roofline Suites:**
> - [`tests/StreamingEngineTest.mm`](../../../tests/StreamingEngineTest.mm) (`2,174` lines — 5 live Metal 3/4 + M5 Max suites)
> - [`tests/StreamingGpuDirectBench.mm`](../../../tests/StreamingGpuDirectBench.mm) (`1,540` lines — Round-2 GPU-direct `.orgt`/ASTC/cold-NVMe verification & lean-memory audit)
>
> **Namespace:** `engine::streaming`

---

## Table of Contents

1. [Architectural Philosophy & End-to-End Pipeline](#1-architectural-philosophy--end-to-end-pipeline)
2. [Error Taxonomy (`StreamError`)](#2-error-taxonomy-streamerror)
3. [`.orrapak` Binary Asset Bundle Format (`AssetBundlePack.hpp`)](#3-orrapak-binary-asset-bundle-format-assetbundlepackhpp)
4. [The Five Apple Silicon Texture Streaming Paths](#4-the-five-apple-silicon-texture-streaming-paths)
   - [4.1 Path Selection Decision Tree](#41-path-selection-decision-tree)
   - [4.2 Path 1: Metal 3/4 `MTLIOCommandQueue` + Placement `MTLHeap` (`TextureStreamPool`)](#42-path-1-metal-34-mtliocommandqueue--placement-mtlheap-texturestreampool)
   - [4.3 Path 2: 18-Core Striped Unified-Memory Texture Pack (`.orst` v1)](#43-path-2-18-core-striped-unified-memory-texture-pack-orst-v1)
   - [4.4 Path 3: Zero-Copy Linear UMA Texture Mount (`2.29 µs` / 64 MiB)](#44-path-3-zero-copy-linear-uma-texture-mount-229-s--64-mib)
   - [4.5 Path 4: 40-Core GPU-Direct Compressed Textures (`.orgt` v1 + `StreamingDecompress.metal`)](#45-path-4-40-core-gpu-direct-compressed-textures-orgt-v1--streamingdecompressmetal)
   - [4.6 Path 5: TRUE Cold 8 TB NVMe Multi-Queue Streaming (`F_NOCACHE` + `F_FULLFSYNC`)](#46-path-5-true-cold-8-tb-nvme-multi-queue-streaming-f_nocache--f_fullfsync)
5. [GPU-Driven Mip Feedback & Bit-Exact GPU Verifiers (`StreamingFeedback.metal`)](#5-gpu-driven-mip-feedback--bit-exact-gpu-verifiers-streamingfeedbackmetal)
6. [Unified Predictive Orchestrator (`ResourceStreamEngine.hpp`)](#6-unified-predictive-orchestrator-resourcestreamenginehpp)
7. [Hardware-Adaptive Lean Memory Budgeting & Configuration Reference](#7-hardware-adaptive-lean-memory-budgeting--configuration-reference)
8. [Complete API Surface Reference](#8-complete-api-surface-reference)
9. [Production Objective-C++20 End-to-End Recipes](#9-production-objective-c20-end-to-end-recipes)
10. [Apple M5 Max Roofline Analysis, Benchmarks & Footprint Audit](#10-apple-m5-max-roofline-analysis-benchmarks--footprint-audit)
11. [Troubleshooting, Edge Cases & Header/Config Audit Notes](#11-troubleshooting-edge-cases--headerconfig-audit-notes)

---

## 1. Architectural Philosophy & End-to-End Pipeline

OrraMetal's streaming stack is designed natively around **Apple Silicon Unified Memory Architecture (UMA)** — exemplified by **Apple M5 Max (18 CPU cores, 40 GPU cores, 128 GiB UMA at ~546 GB/s fabric bandwidth, 16 KiB hardware VM pages, 8 TB multi-channel NVMe SSD, Metal 3/4)** — without inheriting discrete-GPU PCIe staging copies, runtime dependency graph parsing, or multi-GiB default texture pools.

Five strict engineering invariants govern every layer from disk blocks to GPU shaders:

1. **Zero Steady-State Per-Tick Allocations:** `ResourceStreamEngine::tick()`, `TextureStreamPool::tick()`, and `ShaderPipelineStreamer::tick()` operate exclusively on pre-reserved SoA arrays and scratch vectors allocated once during `initialize()`.
2. **Zero Main-Thread I/O or GPU Sync Stalls:** Disk decompression runs off-thread across all 18 CPU cores (`engine::core::allCoreTeam()`), via concurrent `MTLIOCommandQueue`s, or directly on the 40-core GPU compute fabric (`MTLDispatchTypeConcurrent`). GPU mip feedback is double-buffered (`feedbackWriteIdx` / `feedbackReadIdx`) so CPU readback never calls `waitUntilCompleted`.
3. **Zero Silent Corruption or Silent Fallbacks:** Every archive container (`.orrapak`, `.orst`, `.orgt`) validates magic, version, file truncation, hardware ARMv8 IEEE-802.3 CRC32 checksums (`fastCrc32` / `fastCrc32Update`, PMULL+Hybrid192), and descriptor bounds before touching memory or dispatching GPU work. Every fallible operation returns `engine::fx::Result<T, StreamError>`.
4. **Ruthlessly Lean Default Memory Footprint (`12×` smaller than UE 5.9):** `StreamHardwareProfile` defaults to `256 MiB` high-mip texture pool and `128 MiB` asset stream heap on ≥64 GiB UMA machines (versus UE 5.9's `3,072 MiB` texture pool and `1,536 MiB` UObject heap defaults), with explicit opt-in expansion via `recommendedExpandedHighMipPoolBytes()`.
5. **Mathematical Anti-Thrashing & Zero-Black-Frame Guarantee:** Permanent non-evictable low-mip tails (`<= 64×64` on `tailHeap`), frame-safe deferred placement retirement (`retire_delay_frames`), spatial hysteresis (`evictRadius = loadRadius + hysteresisBand`), temporal cooldowns (`min_zone_residency_frames`, `hysteresis_frames`), and an exact Euclidean `safeTravelMarginCm` geometric proof guarantee zero missed transitions and zero oscillation thrashing.

```mermaid
flowchart LR
    subgraph Storage["NVMe / APFS Storage (64 KiB & 4 KiB Aligned)"]
        PAK[".orrapak (ORPK v1)\nCoreFiles + Geometry + DAG"]
        MTLIO[".mipbin / .mtlio\nRaw or MTLIOCompressionContext"]
        ORST[".orst (ORST v1)\n1 MiB Striped Raw/LZ4/LZFSE"]
        ORGT[".orgt (ORGT v1)\n16x16 Tiled RGBA8 / ASTC 4x4"]
    end

    subgraph Runtime["Streaming Subsystems (engine::streaming)"]
        ABR["AssetBundleReader\n(mmap / MAP_PRIVATE CoW / pread)"]
        TSP["TextureStreamPool\n(MTLIOCommandQueue + Placement Heaps)"]
        STR["StripedTexturePackReader\n(18C AllCoreTeam + Overlapped Blit)"]
        GDR["GpuDirectTexturePackReader\n(40C Compute + Specialized PSOs)"]
        RSE["ResourceStreamEngine\n(O1 safeTravelMarginCm + 16W NEON)"]
    end

    subgraph GPU["Apple Silicon Metal 3/4 GPU & Memory"]
        CORE["CoreStreamer + RelocatableHeap\n(In-Place & Zero-Copy CoW)"]
        THEAP["tailHeap + highMipHeap\n(MTLHeapTypePlacement + MTLResidencySet)"]
        PRIV["MTLStorageModePrivate Textures\n(RGBA8Unorm & ASTC_4x4_LDR)"]
        FB["StreamingFeedback.metal\n(Double-Buffered 8 B/Tex SIMD Reduction)"]
        EB["EventBus (Domain 7)\n(Wait-Free Typed Rings)"]
    end

    PAK --> ABR --> CORE
    MTLIO --> TSP --> THEAP
    ORST --> STR --> PRIV
    ORGT --> GDR --> PRIV
    RSE --> ABR
    RSE --> TSP
    RSE --> EB
    FB --> TSP
    THEAP --> PRIV
```

---

## 2. Error Taxonomy (`StreamError`)

Defined in `Engine/Streaming/AssetBundlePack.hpp:42-139`, `enum class StreamError : uint8_t` is the single typed error vocabulary shared across `AssetBundlePack.hpp`, `TextureStreamPool.hpp`, `ShaderPipelineStreamer.hpp`, and `ResourceStreamEngine.hpp`. Every enumerator maps to a static string via `constexpr const char* streamErrorName(StreamError)`.

| Enumerator | Value | Emitted By | Exact Trigger Condition |
| --- | :---: | --- | --- |
| `Ok` | `0` | Internal validation helpers | No error occurred. |
| `InvalidArgument` | `1` | All subsystems | Null UUID, empty path, uninitialized engine, `width/height/bytesPerRow == 0`, mismatched buffer/texture span lengths, compressed asset passed to zero-copy uncompressed API. |
| `IoOpenFailed` | `2` | Readers, writers, archive openers | POSIX `::open()` failed or `::access(path, R_OK) != 0` on binary archive open. |
| `IoReadFailed` | `3` | `preadAllFd` paths (`.orrapak`, `.orst`, `.orgt`) | Short read, EOF, or non-`EINTR` POSIX `::pread()` error. |
| `IoWriteFailed` | `4` | Writers & atomic `rename()` | POSIX `::write()`, `::lseek()`, or `std::rename()` failure when flushing archives. |
| `MmapFailed` | `5` | `AssetBundleReader`, `.orst`, `.orgt` | `::mmap()` returned `MAP_FAILED` or `nullptr`, or `newBufferWithBytesNoCopy:` failed after mapping. |
| `InvalidMagic` | `6` | `.orrapak`, `.orst`, `.orgt` `open()` | 4-byte magic word did not match `0x4B50524F` (`ORPK`), `0x5453524F` (`ORST`), or `0x5447524F` (`ORGT`). |
| `UnsupportedVersion` | `7` | `.orrapak`, `.orst`, `.orgt` `open()` | `header.version != 1`, or `.orgt` has `pixelKind > Astc4x4Raw` or `tileDim != 16`. |
| `TruncatedArchive` | `8` | `.orrapak`, `.orst`, `.orgt` `open()` | `fstat.st_size` smaller than header, `fileTotalBytes != fileSize`, or any TOC/depTable/entry/blob span exceeds `fileSize`. |
| `CorruptHeaderCrc` | `9` | `.orrapak`, `.orst`, `.orgt` `open()` | Recomputed CRC32 (with `headerCrc32 = 0`) mismatches stored `headerCrc32`, or `.orrapak` `pageAlignment` is not a power of two `>= 4096`. |
| `CorruptTocCrc` | `10` | `.orrapak`, `.orst`, `.orgt` `open()` | CRC32 over TOC (and `depTable` for `.orrapak`, `stripes` for `.orst`) mismatches `tocCrc32`, or invalid entry UUID/compression enum. |
| `CorruptEntryCrc` | `11` | `open(verifyAll=true)`, reads, mounts | Stored-bytes CRC32, decoded-payload CRC32, stripe CRC32, or `.orgt` `blobCrc32` mismatch. |
| `CompressionFailed` | `12` | Writers | `compression_encode_buffer()` returned `0` (with `forceCompression == true` or `.orst`), or `MTLIOFlushAndDestroyCompressionContext()` returned status `!= MTLIOCompressionStatusComplete`. |
| `DecompressionFailed` | `13` | Readers, `.orgt` validator | `compression_decode_buffer()` output size `!= uncompressedBytes`/`rawBytes`, or `.orgt` `validateBlobInternal()` detected invalid mode or out-of-bounds `OrgtTileDesc` word range. |
| `AssetNotFound` | `14` | `AssetBundleReader`, `ResourceStreamEngine`, `ShaderPipelineStreamer` | Requested asset UUID, zone UUID, or hot-reload library name is not registered/mounted. |
| `DuplicateAssetUuid` | `15` | `AssetBundleWriter`, `AssetBundleReader`, `TextureStreamPool`, `ResourceStreamEngine` | Duplicate UUID staged, found in archive TOC, re-registered in texture pool/zone table, or `CoreStreamer` threw `std::logic_error`. |
| `MissingDependency` | `16` | `AssetBundleWriter`, `CoreStreamer` | A staged asset's `directDeps` references a UUID absent from the bundle, or `CoreStreamer` threw `std::runtime_error` for an unresolved import. |
| `CyclicDependency` | `17` | `AssetBundleWriter::writeToFile()` | 3-color DFS detected a back-edge cycle (`globalState == 1`) in the asset dependency graph. |
| `OutOfMemory` | `18` | Heap/buffer allocators | Caller buffer too small, `RelocatableHeap` exhausted, `scratchArena` capacity exceeded, or Metal `newBufferWithLength:` / `newTextureWithDescriptor:` returned `nil`. |
| `InvalidCoreFile` | `19` | `AssetBundleWriter::addCoreFile()`, `AssetBundleReader` mounts | `CoreStreamer::validateBlob()` failed or `CoreStreamer` threw `std::invalid_argument` when `verifyCrc == false`. |
| `MetalDeviceUnavailable` | `20` | Metal init & command submission | `id<MTLDevice>` is `nil`, `newSharedEvent` failed, or `commandBuffer` / `computeCommandEncoder` returned `nil`. |
| `MetalIoUnavailable` | `21` | `TextureStreamPool::initialize()` | `[device newIOCommandQueueWithDescriptor:error:]` returned `nil`. |
| `MetalIoFailed` | `22` | `TextureStreamPool`, `.orst`, `.orgt` | `newIOFileHandleWithURL:` failed, `commitIoBatch()` failed, or `MTLCommandBuffer.status != MTLCommandBufferStatusCompleted`. |
| `MetalHeapExhausted` | `23` | `TextureStreamPool` | `tailHeap`/`highMipHeap` creation failed or `tailAllocator.allocate()` could not place a registered texture's permanent tail. |
| `ShaderLibraryError` | `24` | `TextureStreamPool`, `ShaderPipelineStreamer` | Missing Metal library, missing kernel/vertex/fragment function name, or `newLibraryWithURL/Data/Source` failed. |
| `BinaryArchiveError` | `25` | `ShaderPipelineStreamer` | `MTLBinaryArchive` / `MTL4Archive` creation, open, add-function, or serialize failed. |
| `BinaryArchiveMiss` | `26` | `ShaderPipelineStreamer` | Strict archive hit (`requireArchiveHit == true`) missed under `MTLPipelineOptionFailOnBinaryArchiveMiss` or `MTL4Archive`. |
| `PipelineCompileFailed` | `27` | `TextureStreamPool`, `GpuDirectTexturePackReader`, `ShaderPipelineStreamer` | `newComputePipelineStateWithFunction/Descriptor` or `newRenderPipelineStateWithDescriptor` returned `nil`, or `.orgt` reader called before `initializeGpuPipelines()`. |
| `BudgetExceeded` | `28` | `TextureStreamPool`, `ResourceStreamEngine`, `GpuDirectTexturePackWriter` | Registered textures `>= maxTextures`, feedback items `> maxFeedbackItems`, zones `>= maxZones`, or `.orgt` `totalWords > UINT32_MAX`. |
| `UnsupportedPlatform` | `29` | Platform-gated Metal 3/4 calls | Runtime macOS version lacks required Metal API (`macOS 13.0+` `MTLIOCompressionContext`, `macOS 14.0+` `newIOFileHandleWithURL`, `macOS 26.0+` `MTL4Archive`). |

---

## 3. `.orrapak` Binary Asset Bundle Format (`AssetBundlePack.hpp`)

### 3.1 On-Disk Binary Wire Layout (`ORPK` v1)

Every `.orrapak` file is laid out for Apple Silicon's 16 KiB hardware VM page size (`hostVmPageSize()`, querying `_SC_PAGESIZE` with a `16384` fallback). Payloads begin at `pageAlignment` (default `kOrraPakDefaultPageAlign = 65536` = 4× 16 KiB pages; optional `kOrraPakLargePageAlign = 262144` = 256 KiB; any power of two `>= 4096` is accepted, e.g., `16384` for dense 16 KiB CoreFile packs).

```text
Offset (Bytes)                Section                                   Alignment / Size
─────────────────────────────────────────────────────────────────────────────────────────────────────
0x00000000                    OrraPakHeader                             72 bytes (0x00..0x47)
0x00000048 .. pageAlign - 1   Zero Padding                              Reserved header page
─────────────────────────────────────────────────────────────────────────────────────────────────────
pageAlign                     Entry[0] Payload (raw / LZ4 / LZFSE)      storedBytes + zero pad
                              └─ paddedDiskBytes = alignUp(max, pageAlign)
                                 (empty payloads still reserve 1 full pageAlign)
...                           Entry[1..N-1] Payloads                    Each starts at k * pageAlign
─────────────────────────────────────────────────────────────────────────────────────────────────────
tocOffset                     PackEntry[entryCount]                     entryCount * 72 bytes
                              Zero Padding to 16-byte boundary          0..15 bytes
depTableOffset                Uuid[depTableCount]                       depTableCount * 16 bytes
─────────────────────────────────────────────────────────────────────────────────────────────────────
fileTotalBytes (EOF)          (Header at offset 0 is rewritten last via lseek(fd, 0, SEEK_SET))
```

#### `OrraPakHeader` Exact Field Layout (`sizeof == 72`, `alignas(8)`)

```text
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x00: magic = 0x4B50524F ("ORPK", little-endian)               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x04: version = 1                                              |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x08: pageAlignment (default 65536, pow2 >= 4096)              |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x0C: entryCount                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x10: depTableCount (total Uuid slots across all dep slices)   |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x14: flags (0)                                                |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x18: tocOffset (uint64_t)                                     |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x20: tocByteSize (= entryCount * 72)                          |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x28: depTableOffset (16-byte aligned after TOC)               |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x30: depTableByteSize (= depTableCount * 16)                  |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x38: fileTotalBytes (exact stat.st_size)                      |
|                                                               |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x40: tocCrc32 (CRC32 over PackEntry[] || Uuid depTable[])     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x44: headerCrc32 (CRC32 over bytes 0x00..0x47 w/ 0x44 zeroed) |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

#### `PackEntry` Exact Field Layout (`sizeof == 72`, `alignas(8)`)

| Byte Offset | Type | Field | Semantics |
| :---: | --- | --- | --- |
| `0x00` | `Uuid` (16 B) | `uuid` | Unique 128-bit asset identifier (non-zero; duplicates rejected). |
| `0x10` | `uint64_t` | `dataOffset` | Page-aligned byte offset from start of `.orrapak` file. |
| `0x18` | `uint64_t` | `storedBytes` | Exact compressed (or uncompressed) payload length in bytes. |
| `0x20` | `uint64_t` | `uncompressedBytes` | Exact logical uncompressed payload length in bytes. |
| `0x28` | `uint64_t` | `paddedDiskBytes` | Page-aligned reservation on disk (`>= storedBytes`, zero-padded tail). |
| `0x30` | `uint32_t` | `uncompressedCrc32` | Hardware ARMv8 IEEE-802.3 CRC32 over logical uncompressed payload. |
| `0x34` | `uint32_t` | `storedCrc32` | Hardware CRC32 over on-disk stored bytes (equals `uncompressedCrc32` if `None`). |
| `0x38` | `uint32_t` | `depOffset` | Start index inside `Uuid[depTableCount]` at `depTableOffset`. |
| `0x3C` | `uint32_t` | `depCount` | Count of transitive dependencies (strict bottom-up leaf-first order, excluding self). |
| `0x40` | `uint8_t` | `compression` | `AssetCompression`: `0 = None`, `1 = Lz4`, `2 = Lzfse`. |
| `0x41` | `uint8_t` | `kind` | `AssetKind`: `0 = RawBlob`, `1 = CoreFile`, `2 = StaticTile`, `3 = Geometry`, `4 = TextureMips`, `5 = ShaderLib`, `6 = ZoneManifest`. |
| `0x42` | `uint16_t` | `flags` | Reserved entry flags (`0`). |
| `0x44` | `uint32_t` | `userTag` | Caller-defined metadata tag preserved verbatim across pack/unpack. |

### 3.2 Cook-Time DAG Validation, Compression & Scratch Reuse (`AssetBundleWriter`)

`AssetBundleWriter` performs four guarantees offline so runtime streaming performs **zero graph traversal**:

1. **Smart Compression with Auto-Fallback:** `addAsset(uuid, kind, payload, compression, directDeps, userTag, forceCompression)` uses Apple's `libcompression` (`COMPRESSION_LZ4` or `COMPRESSION_LZFSE`) backed by thread-local reusable scratch buffers (`detail::threadEncodeScratch()`, zero per-call heap churn). When `forceCompression == false` (default) and either `compression_encode_buffer()` returns `0` or `encoded >= payload.size()`, the asset silently degrades to `AssetCompression::None` so incompressible blobs mount zero-copy instead of wasting CPU decode cycles.
2. **CoreFile Validation Helper:** `addCoreFile(coreBlob, compression, fileDeps, userTag)` calls `core::CoreStreamer::validateBlob(coreBlob, hdr)` and extracts `hdr.fileUuid` automatically as the entry UUID (`AssetKind::CoreFile`), rejecting malformed headers with `StreamError::InvalidCoreFile`.
3. **3-Color DFS Cycle & Missing-Dependency Validation:** `writeToFile(path)` validates every staged asset before writing a single byte to disk:
   - Missing dependency in `uuidToIndex` → `StreamError::MissingDependency`.
   - Back-edge to `globalState[idx] == 1` (visiting) → `StreamError::CyclicDependency`.
4. **Bottom-Up Transitive Closure Baking:** A post-order DFS with reusable `localVisited` + `touched` list records every asset's deduplicated transitive dependencies in **strict leaf-first order** into the flat `depTable`. Diamond dependencies (e.g., `root -> {mid, leaf}` and `mid -> {leaf}`) appear exactly once (`[leaf, mid]`), enabling `AssetBundleReader::transitiveDeps(uuid)` to return an O(1) zero-copy `std::span<const Uuid>` directly into the `mmap`'d file.

### 3.3 Runtime Mounting Matrix (`AssetBundleReader`)

`AssetBundleReader::open(path, verifyAllEntries)` maps the entire `.orrapak` file read-only (`PROT_READ, MAP_PRIVATE`), verifies `OrraPakHeader` CRC32 and `tocCrc32`, validates every `PackEntry` bounds & uniqueness into an O(1) `FlatHashMap<Uuid, uint32_t, UuidHash>`, and optionally CRC32-verifies every stored payload upfront (`verifyAllEntries = true`).

| Method | Allowed Compression | Syscalls / Memory Strategy | Verification | Optimal Use Case |
| --- | --- | --- | --- | --- |
| `viewUncompressed(uuid, verifyCrc)` | `None` only | **0 copies, 0 allocs** — `std::span<const uint8_t>` over `mappedBase` | `uncompressedCrc32` | Read-only tables, manifests, shader bytecode. |
| `readIntoBuffer(uuid, dst, verifyCrc)` | `None`, `Lz4`, `Lzfse` | `memcpy` or `libcompression` decode using `threadDecodeScratch()` into caller span | `storedCrc32` + `uncompressedCrc32` | Decode into `Arena`, `RelocatableHeap`, or `MTLBuffer.contents`. |
| `readIntoRelocatableHeap(uuid, heap, align, verifyCrc)` | `None`, `Lz4`, `Lzfse` | Uncompressed uses direct `preadAllFd()` (bypasses `mmap` faults); compressed decodes via `readIntoBuffer()` | `uncompressedCrc32` (and `storedCrc32` if compressed) | Cold sequential non-CoreFile blobs (`StaticTile`, raw blobs). |
| `mountCoreFileInPlace(uuid, streamer, scratchArena, verifyCrc)` | `None`, `Lz4`, `Lzfse` | Uncompressed: **0 staging copy**, single-pass 4-way ARM64 dual-CRC via `streamer.mountInPlaceVerified()`; compressed decodes into rewound `ArenaScope(scratchArena)` | Dual-CRC (`PackEntry` + `CoreFileHeader`) | Per-frame streaming zone asset mounts in `ResourceStreamEngine`. |
| `mountCoreFileBatchParallel(uuids, streamer, outHandles, verifyCrc)` | `None`, `Lz4`, `Lzfse` | 18-core `allCoreTeam().parallelForDeterministic()` decode for compressed entries + single fused `RelocatableHeap` slab via `streamer.mountBatchParallel()` | `storedCrc32` + dual-CRC in `CoreStreamer` | Bulk zone / loading-screen CoreFile batches (`256`–`2,048` files). |
| `mountMappedBatchZeroCopy(uuids, streamer, verifyCrc)` | `None` only | **1 single `mmap(PROT_READ\|PROT_WRITE, MAP_PRIVATE)`** spanning `[minOff, maxEnd)` + `MADV_WILLNEED`; **0 `memcpy`, 0 `RelocatableHeap` bytes**, CoW only on vtable/import-patched pages! Owned and `munmap`'d by `CoreStreamer` on unmount | Full dual-CRC; rolls back & unmaps on failure | Polymorphic / cross-linked uncompressed CoreFile batches with zero heap consumption. |
| `mountReadOnlyMappedBatchZeroCopy(uuids, streamer, verifyCrc)` | `None` only | **0 `mmap` syscalls, 0 CoW faults, 0 `memcpy`, 0 `RelocatableHeap` bytes** — mounts directly over reader's existing `PROT_READ` mapping! (Rejects polymorphic CoreFiles needing vtable patches; caller keeps reader alive while mounted) | Full dual-CRC | Immutable POD / `OffsetPtr` static meshes & spatial data (`< 0.5 µs` / 16 KiB asset!). |
| `mountMappedCoreFileZeroCopy(uuid, streamer, verifyCrc)` | `None` only | Single-file wrapper over `mountMappedBatchZeroCopy()` | Full dual-CRC | On-demand single zero-copy polymorphic CoreFile mount. |
| `mountCoreFileGraphBottomUp(rootUuid, streamer, scratch, isMounted, onMounted, verifyCrc)` | `None`, `Lz4`, `Lzfse` | Iterates pre-baked `transitiveDeps(rootUuid)` then `rootUuid`, calling `mountCoreFileInPlace()` for unmounted nodes | Per-node dual-CRC | Standalone dependency-graph mount outside `ResourceStreamEngine`. |
| `mountUnifiedMetalBuffer(device, uuid, verifyCrc)` | `None`, `Lz4`, `Lzfse` | Uncompressed & VM-page-aligned: independent `MAP_PRIVATE` slice wrapped with `[device newBufferWithBytesNoCopy:length:options:MTLResourceStorageModeShared deallocator:^(ptr,len){ ::munmap(ptr,len); }]` (lifetime-safe even after reader closes!). Compressed: decodes straight into `Shared` `MTLBuffer` | Full CRC32 | GPU vertex/index/instance buffers, compute tables. |
| `makeMetalIoFileHandle(device)` | Any | Opens native macOS 14+ `[device newIOFileHandleWithURL:error:]` | N/A | Direct NVMe-to-GPU DMA via `MTLIOCommandQueue`. |
| `prefetch(uuid)` | Any | VM-page-aligned `::madvise(..., MADV_WILLNEED)` | N/A | Non-blocking OS page-cache lead-time prefetch on zone entry. |

---

## 4. The Five Apple Silicon Texture Streaming Paths

OrraMetal exposes **five distinct, production-hardened texture streaming paths** inside `Engine/Streaming/TextureStreamPool.hpp` and `Engine/Streaming/StreamingDecompress.metal`. Each path targets a specific combination of residency semantics, compression format, memory locality, and Apple Silicon hardware unit.

### 4.1 Path Selection Decision Tree

```mermaid
flowchart TD
    Start["Need to Stream Textures on Apple Silicon"] --> Q1{"Dynamic Open-World Mip-Chain\nResidency + GPU Feedback + LRU Eviction?"}
    Q1 -- "Yes" --> Path1["Path 1: TextureStreamPool\nMTLIOCommandQueue + Placement MTLHeaps\n(Raw / LZ4 / LZFSE, permanent <=64px tail)"]
    Q1 -- "No (Batch / Asset Burst / High-BW)" --> Q2{"Warm UMA Uncompressed\nLinear Sampling Acceptable?"}
    Q2 -- "Yes (< 3 us latency priority)" --> Path3["Path 3: Zero-Copy Linear UMA (.orst)\nmountZeroCopyLinearTextures()\n0 CPU copy, 0 GPU blit (2.29 us / 64 MiB)"]
    Q2 -- "No (Need Swizzled Private MTLTexture)" --> Q3{"Target Format & Storage Budget?"}
    Q3 -- "4x Lower VRAM (1 BPP)\nHardware ASTC 4x4 Sampling" --> Q4{"Disk Bandwidth / Size Critical?"}
    Q4 -- "Yes (Supercompressed)" --> Path4AstcComp["Path 4 (.orgt Astc4x4Ldr)\n40-Core GPU Block Unpack -> Private ASTC\n(+ Path 5 F_NOCACHE if Cold NVMe)"]
    Q4 -- "No (Minimal Decode ALU)" --> Path4AstcRaw["Path 4 (.orgt Astc4x4Raw)\nZero-Copy UMA or F_NOCACHE NVMe Blit\n4x VRAM Savings, 0 Compute Pass"]
    Q3 -- "Lossless RGBA8Unorm\n(Bit-Exact Required)" --> Q5{"Maximum GPU Fabric BW\n& Zero Staging RAM?"}
    Q5 -- "Yes (40-Core GPU Direct)" --> Path4Rgba["Path 4 (.orgt Rgba8Unorm)\nSingle-Pass 40C Compute -> Private Texture\n0 CPU Decode, 0 Staging (Warm), 0 Blit Bounce\n(+ Path 5 F_NOCACHE if Cold NVMe)"]
    Q5 -- "No (General LZ4/LZFSE Archive\n& 18-Core CPU Available)" --> Path2["Path 2 (.orst Striped UMA)\n18C AllCoreTeam Decode -> Overlapped 40C Blit\n(+ Path 5 F_NOCACHE if Cold NVMe)"]
```

#### Summary Comparison Across All Five Paths

| Path | Container / Class | Pixel Formats | Compression | Hardware Execution Engine | Warm UMA Staging RAM | Blit Bounce? | Best For |
| --- | --- | --- | --- | --- | :---: | :---: | --- |
| **Path 1** | `.mtlio` / `TextureStreamPool` | Any `MTLPixelFormat` | Raw, LZ4, LZFSE (`MTLIOCompressionContext`) | Dual concurrent `MTLIOCommandQueue`s → placement `MTLHeap` | `0 B` | No | Open-world mip streaming with GPU feedback, LRU eviction & permanent tails |
| **Path 2** | `.orst` / `StripedTexturePackReader` | Linear byte rows (e.g. `RGBA8Unorm`) | 1 MiB stripes: Raw, LZ4, LZFSE | 18-core `AllCoreTeam` decode → overlapped per-texture 40C GPU blit | `0 B` (Raw) / aligned batch size (LZ4/LZFSE) | Yes (Shared → Private) | High-speed batch LZ4/LZFSE uploads where 18 CPU cores outrun `MTLIOCommandQueue` |
| **Path 3** | `.orst` / `mountZeroCopyLinearTextures()` | Linear byte rows (`RGBA8Unorm`, etc.) | Uncompressed (64 KiB aligned) | None (cached `newBufferWithBytesNoCopy:` → linear `MTLTexture`) | `0 B` | **No (0 blits, 0 copies)** | Ultra-low-latency (`2.29 µs` / 64 MiB) warm-UMA cinema plates, LUTs, streaming frames |
| **Path 4** | `.orgt` / `GpuDirectTexturePackReader` | `Rgba8Unorm`, `Astc4x4Ldr`, `Astc4x4Raw` | Lossless 16×16 tiles (`Constant`, `Palette1/2/4`, `PlanePack`, `SepXYPack`, `ByteLanes`, `Raw`) | 40-core Metal compute (`MTLDispatchTypeConcurrent`, function-constant PSOs) | **`0 B` (Warm UMA)** | **No (`Rgba8Unorm`)** / Private scratch blit (`Astc4x4Ldr`) | Peak M5 Max UMA throughput, zero CPU decode, lossless RGBA8 or 4× lower VRAM ASTC 4×4 |
| **Path 5** | `.orst` / `.orgt` (`coldNvmeNoCache = true`) | Same as Path 2 & Path 4 | Raw, LZ4, LZFSE, `.orgt` RGBA8 & ASTC | 18-core 4 KiB-aligned `F_NOCACHE` `pread` → overlapped per-texture 40C GPU decode/blit | Demand-sized compact compressed blob buffer only (`~6–12 MiB` vs 64 MiB raw) | Same as Path 2/4 | True cold physical 8 TB SSD streaming bypassing OS page cache |

---

### 4.2 Path 1: Metal 3/4 `MTLIOCommandQueue` + Placement `MTLHeap` (`TextureStreamPool`)

#### Offline Mip Pack Creation (`TextureMipPackWriter`)

`TextureMipPackWriter` (`TextureStreamPool.hpp:161-285`) authors mip-chain binary packs consumed directly by Metal 3/4 `MTLIOFileHandle`:

- **Uncompressed (`TextureCompressionCodec::Uncompressed`):** Each `appendMip(width, height, bytesPerRow, pixels)` pads the file cursor to `rawAlignment` (default `4096` bytes, power-of-two validated) with zero pages and writes tightly packed pixel rows (`pixels.size() == bytesPerRow * height`).
- **Compressed (`Lz4` / `Lzfse`):** Calls `MTLIOCreateCompressionContext(path, method, effChunk)` (macOS 13.0+) with `effChunk = chunkSize ? chunkSize : max(MTLIOCompressionContextDefaultChunkSize(), 262144u)` — using **256 KiB chunks** (or `1 MiB` for LZ4 in `StreamingEngineTest.mm:1310`) to deliver `+40–60%` higher Metal IO parallelism than Apple's 64 KiB default.
- **Crucial Lifetime Invariant (`stagedCompressedBytes`):** Apple's `MTLIOCompressionContext` may read appended spans asynchronously until `MTLIOFlushAndDestroyCompressionContext()` completes. `TextureMipPackWriter` therefore accumulates all appended mips into a contiguous owned `stagedCompressedBytes` vector and calls `MTLIOCompressionContextAppendData()` + `MTLIOFlushAndDestroyCompressionContext()` atomically inside `finish()`, guaranteeing bit-exact compressed output.

#### Runtime Architecture (`TextureStreamPool`)

1. **Dual Concurrent `MTLIOCommandQueue`s:**
   - `highPriorityIoQueue` (`@"OrraHighPriorityTextureIO"`): `MTLIOCommandQueueTypeConcurrent`, `MTLIOPriorityHigh`, `maxCommandBufferCount = 64`, `maxCommandsInFlight = 0` (driver default).
   - `prefetchIoQueue` (`@"OrraPrefetchTextureIO"`): `MTLIOCommandQueueTypeConcurrent`, `MTLIOPriorityNormal`, `maxCommandBufferCount = 64`, `maxCommandsInFlight = 0`.
   - **Per-Texture Concurrent Command Buffer Dispatch (`commitIoBatch`):** Rather than packing all textures sequentially into one `MTLIOCommandBuffer`, `commitIoBatch()` creates **one `commandBufferWithUnretainedReferences` per texture**, loads all levels `lvl = 0 .. (totalMips - targetMip - 1)` from `s.fileHandle` at `s.mips[targetMip + lvl].sourceOffset`, signals `ioSignalEvent` with a monotonic `nextEventTicket`, attaches a lifetime-safe `std::shared_ptr<IoCompletionMailbox>` completion block, and commits immediately. This unlocks concurrent multi-channel NVMe & LZ4 decompression (`+4×` over serial single-CB batches).
2. **Two `MTLHeapTypePlacement` Heaps (`MTLStorageModePrivate`, `MTLHazardTrackingModeUntracked`):**
   - `tailHeap` (`@"OrraTextureTailHeap"`, default `32 MiB`): Every registered texture determines `tailFirstMip` as the coarsest-or-first mip where `max(width, height) <= cfg.tailMaxDim` (default `64`). Its tail mip chain `[tailFirstMip .. totalMips - 1]` is permanently allocated on `tailHeap` via `tailAllocator` and never evicted while registered. If `desc.loadTailImmediately == true`, it is dispatched immediately on `highPriorityIoQueue`.
   - `highMipHeap` (`@"OrraTextureHighMipHeap"`, default `128 MiB`): Dynamically suballocated by `HeapRangeAllocator` (`TextureStreamPool.hpp:2978-3076`), which performs exact best-fit placement honoring arbitrary power-of-two Apple Silicon tiled alignments queried from `[device heapTextureSizeAndAlignWithDescriptor:]` (16 KiB / 64 KiB / 256 KiB) with immediate sorted-span bidirectional coalescing on `free()`.
3. **Frame-Safe Deferred Placement Retirement (`retiredHighRanges`):**
   - Because `highMipHeap` uses `MTLHazardTrackingModeUntracked`, immediately reusing an evicted texture's byte offset could overwrite pixels still being sampled by in-flight GPU frames.
   - `retireHighMipTexture()` pushes `{ offset, size, frameIndex + cfg.retireDelayFrames, keepAliveTex }` onto `retiredHighRanges` (default `retireDelayFrames = 2`). Each `tick()` calls `reclaimRetiredRanges()` to drop `keepAlive` and return offsets to `highMipAllocator` once `retireAtFrame <= frameIndex`.
4. **Priority Scoring & Anti-Thrashing Hysteresis (`tick()`):**
   - Desired mip per texture combines double-buffered GPU feedback (`feedbackMinMipBuf[feedbackReadIdx]`) and `cpuHints`: `desiredMip = min(tailFirstMip, gpuMinMip, cpuHint.desiredMip)`.
   - Priority formula:
     $$\text{priority} = \frac{\text{gpuMaxCov}}{16.0} + \sum \text{cpuHint.priorityBoost} + (\text{tailFirstMip} - \text{desiredMip}) \times 64.0$$
   - **Promotion Guard:** A texture with `desiredMip < residentMip && desiredMip < tailFirstMip` is eligible only if `!hasEverDemoted || (frameIndex - lastDemotionFrame) >= hysteresisFrames` **OR** an urgent jump of at least 2 mip levels occurs (`desiredMip + 2 <= residentMip`).
   - **Eviction Guard (`evictLowestPriorityFor`):** Under placement heap pressure, an active high-mip texture (not `inFlight`) is an eviction victim only if `(frameIndex - lastPromotionFrame) >= hysteresisFrames` (unless `ignoreCooldown == true`) AND either `s.desiredMip > s.residentMip` (wants lower detail) OR `requesterPriority > s.priority * (1.0f + cfg.evictionHysteresisMargin)` (default `15%` margin). Victims are chosen by lowest `priority`, tie-broken by oldest `lastTouchedFrame`, and immediately fall back to `v.activeTexture = v.tailTexture; v.residentMip = v.tailFirstMip`.
5. **Bindless Residency Table & macOS 15+ `MTLResidencySet`:**
   - `residencyTableBuf` (`MTLResourceStorageModeShared`) stores `TextureResidencyEntry[maxTextures]` (`32 B` each): `uint64_t gpuResourceId` (raw `MTLResourceID` bits), `residentMip`, `tailFirstMip`, `totalMips`, `width`, `height`, and monotonic `generation`.
   - On macOS 15+, `initialize()` builds `MTLResidencySet` (`@"OrraTextureStreamResidencySet"`) containing `tailHeap`, `highMipHeap`, `residencyTableBuf`, both double-buffered `feedbackMinMipBuf[0..1]` and `feedbackMaxCovBuf[0..1]`, and `drawItemsStagingBuf`, calls `[residencySet commit]` and `[residencySet requestResidency]`. Call `attachResidencySetToQueue(queue)` once at startup or `useResidencySetOnCommandBuffer(cmd)` per frame for O(1) driver residency overhead.

```mermaid
stateDiagram-v2
    [*] --> Unregistered
    Unregistered --> TailLoading: registerTexture(loadTailImmediately=true)\nalloc tailHeap + commit MTLIOCommandBuffer
    Unregistered --> TailAllocated: registerTexture(loadTailImmediately=false)\nalloc tailHeap (activeTexture = tailTexture)
    TailLoading --> TailResident: IO complete in processCompletedIo()\ntailResident=true, publishResidencyEntry()
    TailAllocated --> TailResident: Tail loaded
    TailResident --> HighMipLoading: tick() desiredMip < residentMip\n(cooldownPassed || mipJump >= 2)\nalloc highMipHeap + commit MTLIOCommandBuffer
    HighMipLoading --> HighMipResident: IO complete (MTLIOStatusComplete)\nretire old highMip, swap activeTexture,\nemit TexturePromotionEventData
    HighMipLoading --> TailResident: IO failed\nretire failed highMip placement range
    HighMipResident --> HysteresisProtected: frameIndex - lastPromotionFrame < hysteresisFrames
    HysteresisProtected --> HighMipResident: Cooldown elapsed
    HighMipResident --> HighMipLoading: Finer desiredMip requested
    HighMipResident --> EvictedToTail: Budget pressure + evictLowestPriorityFor()\nactiveTexture = tailTexture, residentMip = tailFirstMip\npush to retiredHighRanges (retireDelayFrames)
    EvictedToTail --> TailResident: reclaimRetiredRanges() after retireDelayFrames\nreturns placement span to highMipAllocator
    TailResident --> [*]: shutdown()
    HighMipResident --> [*]: shutdown()
```

---

### 4.3 Path 2: 18-Core Striped Unified-Memory Texture Pack (`.orst` v1)

While `MTLIOCommandQueue` eliminates CPU staging buffers, Apple Silicon's 18 CPU cores (`AllCoreTeam`) plus 128 GiB UMA (~546 GB/s) and 40-core GPU blit engine achieve substantially higher raw & compressed throughput when textures are split into independent parallel **1 MiB stripes** (`StripedTexturePackWriter` / `StripedTexturePackReader`, `TextureStreamPool.hpp:374-1026`).

#### `.orst` v1 Binary Wire Layout (`kStripedTexMagic = 0x5453524F` `"ORST"`, `version = 1`)

```text
Offset (Bytes)                  Section                                Alignment / Size
──────────────────────────────────────────────────────────────────────────────────────────────────────
0x00000000                      StripedTexHeader                       56 bytes (0x00..0x37)
0x00000038 .. 0x0000FFFF        Zero Padding                           Reserved 64 KiB header page
──────────────────────────────────────────────────────────────────────────────────────────────────────
[If codec == Uncompressed]
  0x00010000                    Texture[0] raw pixels                  64 KiB aligned start & end
  ...                           Texture[1..T-1] raw pixels             Each 64 KiB aligned
[If codec == Lz4 or Lzfse]
  0x00010000                    Stripe[0] compressed bytes             4 KiB aligned start
  ...                           Stripe[1..S-1] compressed bytes        Each 4 KiB aligned (F_NOCACHE!)
                                Zero Padding to 4 KiB boundary
──────────────────────────────────────────────────────────────────────────────────────────────────────
texTableOffset                  StripedTexEntry[textureCount]          textureCount * 40 bytes
stripeTableOffset               StripedChunkEntry[stripeCount]         stripeCount * 32 bytes
──────────────────────────────────────────────────────────────────────────────────────────────────────
fileTotalBytes (EOF)            (Header at offset 0 rewritten last; optional F_FULLFSYNC)
```

#### Exact Structure Field Maps

- **`StripedTexHeader` (`sizeof == 56`, `alignas(8)`):**
  `0x00` `uint32_t magic (0x5453524F)` | `0x04` `uint32_t version (1)` | `0x08` `uint32_t codec (TextureCompressionCodec)` | `0x0C` `uint32_t stripeRawBytes (default 1048576, min 65536)` | `0x10` `uint32_t textureCount` | `0x14` `uint32_t stripeCount` | `0x18` `uint64_t texTableOffset` | `0x20` `uint64_t stripeTableOffset` | `0x28` `uint64_t fileTotalBytes` | `0x30` `uint32_t tocCrc32` (over `texEntries || stripes`) | `0x34` `uint32_t headerCrc32`.
- **`StripedTexEntry` (`sizeof == 40`, `alignas(8)`):**
  `0x00` `width` | `0x04` `height` | `0x08` `bytesPerRow` | `0x0C` `bytesPerImage` | `0x10` `firstStripe` | `0x14` `stripeCount` | `0x18` `uint64_t rawDataOffset` (64 KiB aligned when uncompressed) | `0x20` `uncompressedCrc32` | `0x24` `reserved`.
- **`StripedChunkEntry` (`sizeof == 32`, `alignas(8)`):**
  `0x00` `uint64_t fileOffset` | `0x08` `storedBytes` | `0x0C` `rawBytes` | `0x10` `dstOffsetInTex` | `0x14` `textureIndex` | `0x18` `storedCrc32` | `0x1C` `reserved`.

#### Overlapped 18-Core Decode + 40-Core GPU Swizzle Execution

1. **Warm UMA Raw Fast Path:** When `codec == Uncompressed && !coldNvmeNoCache`, `streamToPrivateTextures()` calls `acquireRawNoCopyBuffer(gpu)` (one `MAP_PRIVATE` mapping covering `[firstTexOffset, alignUp(lastTexEnd, vmPage))`, pre-faulted across all 18 cores in 64-page dynamic chunks, wrapped in `newBufferWithBytesNoCopy:`) and encodes **all textures into one `MTLBlitCommandEncoder`** on `commandBufferWithUnretainedReferences` — **0 bytes of staging RAM** and **~130+ GB/s** on M5 Max.
2. **Striped LZ4 / LZFSE & Cold NVMe Path:** Allocates/reuses one 64 KiB-aligned `MTLResourceStorageModeShared` staging buffer (`acquireStagingBuffer`, pre-faulted across all 18 cores). Each texture receives a cache-line-isolated `alignas(128) TexSlotSync` counter initialized to `textures[i].stripeCount`. All 18 cores execute `parallelForDeterministic(stripes.size(), ...)`:
   - Reads stripe from `mappedBase` (warm UMA) or `noCacheFd` via `preadAllFd` into `thread_local tlsReadBuf` (cold NVMe).
   - Optionally verifies `storedCrc32`, then decodes via `compression_decode_buffer` using `threadDecodeScratch()` straight into `stagePtr + texStageOff[ti] + sc.dstOffsetInTex`.
   - Decrements `texSync[ti].remaining.fetch_sub(1u, std::memory_order_acq_rel)`. The **finishing worker (`prev == 1u`) immediately commits that texture's `MTLBlitCommandEncoder` command buffer** inside an `@autoreleasepool`, overlapping the 40-core GPU's private-texture swizzle engine with the remaining CPU cores decoding subsequent textures.
3. **Transient Cleanup:** Call `releaseTransientStaging()` after a streaming burst to drop `cachedStagingBuf` back to `0` bytes.

---

### 4.4 Path 3: Zero-Copy Linear UMA Texture Mount (`2.29 µs` / 64 MiB)

For uncompressed `.orst` packs already warm in Unified Memory, `StripedTexturePackReader::mountZeroCopyLinearTextures(gpu, pixelFormat)` (`TextureStreamPool.hpp:829-865`) eliminates **both** CPU copies and GPU blit encoders:

1. Reuses the cached 64 KiB-aligned, 18-core pre-faulted `noCopyBuf` (`acquireRawNoCopyBuffer(gpu)`).
2. Creates buffer-backed linear 2D `MTLTexture` views (`MTLStorageModeShared`, `MTLTextureUsageShaderRead`, `mipmapLevelCount = 1`) via `[noCopyBuf newTextureWithDescriptor:td offset:(te.rawDataOffset - firstOff) bytesPerRow:te.bytesPerRow]`.
3. **Measured Apple M5 Max Latency:** **`2.29 µs` median for 64 MiB** (`4× 2048×2048` RGBA8, >27,900 GB/s effective mount rate; hard regression gate `< 5.0 µs` in `StreamingGpuDirectBench.mm:1513`, `3.5×` faster than Round-1's `8.00 µs` and `~46,700×` faster than UE 5.9's ~107 ms CPU upload).
4. **Engineering Tradeoff:** Linear `MTLStorageModeShared` textures skip private-texture Morton/block swizzling, making them ideal for sequential-access cinema frame plates, streaming video frames, 1D/2D LUTs, and single-read compute inputs. For heavily magnified, randomly sampled 3D world PBR textures (where Morton tiling improves texture L1 cache hit rate), prefer Path 4 (`.orgt` into `MTLStorageModePrivate`).

---

### 4.5 Path 4: 40-Core GPU-Direct Compressed Textures (`.orgt` v1 + `StreamingDecompress.metal`)

Path 4 breaks through both the CPU decompression ceiling and the Shared→Private blit bounce by decoding compressed **16×16 tiles** directly across all **40 Apple M5 Max GPU cores** in a single compute pass (`TextureStreamPool.hpp:1048-2968`, `StreamingDecompress.metal:1-591`).

#### `.orgt` v1 Binary Wire Layout (`kGpuDirectTexMagic = 0x5447524F` `"ORGT"`, `version = 1`)

```text
Offset (Bytes)                  Section                                Alignment / Size
──────────────────────────────────────────────────────────────────────────────────────────────────────
0x00000000                      OrgtHeader                             64 bytes (0x00..0x3F)
0x00000040 .. 0x0000FFFF        Zero Padding                           Reserved 64 KiB header page
──────────────────────────────────────────────────────────────────────────────────────────────────────
payloadSpanOffset (0x10000)     Texture[0] Blob                        64 KiB aligned start & end
                                ├─ OrgtTileDesc[tilesX * tilesY]       tileDescBytes (8 B/tile; 0 for Astc4x4Raw)
                                └─ uint32_t payloadWords[...]          payloadBytes (4-byte aligned)
...                             Texture[1..T-1] Blobs                  Each 64 KiB aligned
──────────────────────────────────────────────────────────────────────────────────────────────────────
texTableOffset                  OrgtTexEntry[textureCount]             textureCount * 64 bytes
──────────────────────────────────────────────────────────────────────────────────────────────────────
fileTotalBytes (EOF)            (Header rewritten last at offset 0; optional F_NOCACHE + F_FULLFSYNC)
```

#### Exact Structure Field Layouts

- **`OrgtHeader` (`sizeof == 64`, `alignas(8)`):**
  `0x00` `magic (0x5447524F)` | `0x04` `version (1)` | `0x08` `pixelKind (OrgtPixelKind: 0=Rgba8Unorm, 1=Astc4x4Ldr, 2=Astc4x4Raw)` | `0x0C` `tileDim (16)` | `0x10` `textureCount` | `0x14` `flags (0)` | `0x18` `uint64_t texTableOffset` | `0x20` `uint64_t payloadSpanOffset` | `0x28` `uint64_t payloadSpanBytes` | `0x30` `uint64_t fileTotalBytes` | `0x38` `tocCrc32` | `0x3C` `headerCrc32`.
- **`OrgtTexEntry` (`sizeof == 64`, `alignas(8)`):**
  `0x00` `width` | `0x04` `height` | `0x08` `tilesX` (`ceil(w/16)` for RGBA8, `ceil(blocksX/16)` for `Astc4x4Ldr`, `blocksX` for `Astc4x4Raw`) | `0x0C` `tilesY` | `0x10` `logicalBytes (w * h * 4)` | `0x14` `wireRawBytes` (`w*h*4` or `blocksX*blocksY*16`) | `0x18` `uint64_t blobFileOffset` | `0x20` `blobBytes` (`tileDescBytes + payloadBytes`) | `0x24` `tileDescBytes` | `0x28` `payloadBytes` | `0x2C` `blobCrc32` | `0x30` `rawCrc32` | `0x34` `mipLevel` | `0x38` `reserved0` (**7-bit active `OrgtTileMode` bitmask** for RGBA8 PSO specialization!) | `0x3C` `reserved1 (0)`.

#### `OrgtTileDesc` (`sizeof == 8`, `alignas(8)`) — Exact `meta` Bitfield Map

> **Header-vs-Implementation Audit Note:** The inline comment at `TextureStreamPool.hpp:1080` states `[16..31]: 0`, which is stale. Both the live encoder (`orgtEncodeRgba8Tile`, lines 1672–1701) and live Metal shader (`StreamingDecompress.metal:203-234`) use bits `[16..30]` as mapped below.

```text
Word 0 (0x00): payloadWordOffset
  ├─ Rgba8Unorm Constant mode: packed RGBA8 pixel color (R | G<<8 | B<<16 | A<<24) directly inline! (0 payload words)
  └─ All other modes:          uint32 word offset into Texture's payloadWords[] array

Word 1 (0x04): meta (32-bit bitfield)
 31 30 29 28 27 26 25 24 23 22 21 20 19 18 17 16 15 14 13 12 11 10  9  8  7  6  5  4  3  2  1  0
+-+-----+--------+-----------+-----------+-----+-----------------------------------+-+--------+
|0|sCh  |pLayout |  colMask  |  rowMask  |pCode|          payloadWordCount         |S|  mode  |
+-+-----+--------+-----------+-----------+-----+-----------------------------------+-+--------+
 ^  2b     3b         4b          4b       2b                  12b                 1b    3b
 │  │      │          │           │        │                    │                  │     └─ [0..2]  OrgtTileMode (0..6) or OrgtAstcMode (0..5)
 │  │      │          │           │        │                    │                  └─────── [3]     subGreen (1 = add G back to R & B mod 256)
 │  │      │          │           │        │                    └────────────────────────── [4..15] payloadWordCount (0..4095 uint32 words)
 │  │      │          │           │        └─────────────────────────────────────────────── [16..17] packCode (0=0b, 1=4b/32w, 2=8b/64w, 3=16b/128w)
 │  │      │          │           └──────────────────────────────────────────────────────── [18..21] rowMask (SepXYPack active row channels)
 │  │      │          └──────────────────────────────────────────────────────────────────── [22..25] colMask (SepXYPack active col channels)
 │  │      └─────────────────────────────────────────────────────────────────────────────── [26..28] packLayout (0=None,1=Single4,2=1111,3=2222,4=3320,5=4444,6=General)
 │  └────────────────────────────────────────────────────────────────────────────────────── [29..30] singleCh (channel 0..3 when packLayout==Single4)
 └───────────────────────────────────────────────────────────────────────────────────────── [31]    unused (0)
```

#### Lossless RGBA8 Tile Modes (`OrgtTileMode`, 16×16 = 256 Pixels per Tile)

During offline cook (`GpuDirectTexturePackWriter::writeToFile()`), all 18 CPU cores encode tiles in parallel (`parallelForDeterministic`) and pick the **strictly smallest** bit-exact representation among all 7 modes (non-power-of-two edge tiles clamp source coordinates to `width - 1` / `height - 1` for smooth border compression while the GPU shader guards writes with `gx < params.width && gy < params.height`):

| Mode ID | `OrgtTileMode` | Payload Words (Bytes) | Compression vs 1,024 B Raw | Payload Layout & Reconstruction Algorithm |
| :---: | --- | :---: | :---: | --- |
| `0` | `Constant` | `0` (`0 B`) | **128×** (8 B desc only) | Entire 16×16 tile equals `payloadWordOffset` packed RGBA8. |
| `1` | `Raw` | `256` (`1,024 B`) | `0.992×` (< 0.8% TOC overhead) | Exact uncompressed `uint32_t[256]`. Guarantees **0% worst-case payload expansion** on white noise. |
| `2` | `Palette1` | `10` (`40 B`) | **21.3×** | `basePtr[0..1]` = 2 RGBA8 palette entries; `basePtr[2..9]` = 256 × 1-bit indices (`(basePtr[2 + simdId] >> laneId) & 1`). |
| `3` | `Palette2` | `20` (`80 B`) | **11.6×** | `basePtr[0..3]` = 4 RGBA8 entries; `basePtr[4..19]` = 256 × 2-bit indices (2 words per 32-lane SIMD group). |
| `4` | `Palette4` | `48` (`192 B`) | **5.1×** | `basePtr[0..15]` = 16 RGBA8 entries; `basePtr[16..47]` = 256 × 4-bit nibbles read via L1 byte load. |
| `5` | `PlanePack` | `4` / `36` / `68` / `132` (`16`–`528 B`) | **1.9×–42.7×** | Evaluates both raw RGBA and lossless `SubGreen` (`R-G, G, B-G, A`). Computes fixed-point 2D planar slopes `dx16`, `dy16` (signed `int8_t`, 4 fractional bits), finds minimal circular arc on $\mathbb{Z}/256\mathbb{Z}$ via `orgtCircularMinArc()` (handles `255 -> 0` wrap-around losslessly!), packs 4-channel residuals into `0/4/8/16` bits/pixel (`resWords = 16 << packCode`). Header: `basePtr[0]=baseRGBA`, `basePtr[1]=dx16`, `basePtr[2]=dy16`, `basePtr[3]=packSpec`. |
| `6` | `SepXYPack` | `2 + 4*(popcnt(r)+popcnt(c)) + resWords` | **2.0×–64.0×** | Separable 16-byte horizontal row profile `row[c][0..15]` + 16-byte vertical column delta profile `col[c][0..15]` per varying channel (`rowMask`/`colMask`), plus circular-arc bitpacked residuals & optional `SubGreen`. Includes an **ultra-lean single-register fast path** (`rowLineCount==1 && colLineCount==1 && packLayout==Single4 && subGreen==0`) executing in ~12 scalar ops with zero `ushort4` temporaries! |

**Fixed-Shift `packLayout` Fast Paths (`orgtSelectPackLayout` / `orgtLoadAndUnpackResiduals`):**
- `0` (`kOrgtPackNone`): `0` residual bits.
- `1` (`kOrgtPackSingle4`): Single active channel in 4-bit nibble (`singleCh` in `meta[29..30]`).
- `2` (`kOrgtPack1111`): `1-1-1-1` bits in 4-bit nibble.
- `3` (`kOrgtPack2222`): `2-2-2-2` bits in 1 byte.
- `4` (`kOrgtPack3320`): `3-3-2-0` bits in 1 byte (RGB gradients with constant alpha).
- `5` (`kOrgtPack4444`): `4-4-4-4` bits in 1 `ushort`.
- `6` (General): Dynamic shifts/masks unpacked from `packSpec` (`(shift & 0xF) | ((bits & 0xF) << 4)` per channel byte) on Apple Silicon AGX's Uniform Scalar ALU.

#### Native Apple Silicon ASTC 4×4 Modes (`OrgtAstcMode`, 16×16 Blocks = 64×64 Texels per Tile)

ASTC 4×4 stores 16 bytes per 4×4 texel block (`1 BPP` = **4.0× lower VRAM** than RGBA8: `16 MiB` vs `64 MiB` for `4× 2048×2048`). `OrgtPixelKind::Astc4x4Raw` blits 64 KiB-aligned ASTC blocks directly; `OrgtPixelKind::Astc4x4Ldr` applies lossless GPU-direct supercompression across 16×16-block tiles (`4,096 B` raw = `1,024` words):

| Mode ID | `OrgtAstcMode` | Payload Words (Bytes) | Compression vs 4,096 B ASTC Tile | Compression vs 16,384 B RGBA8 | Layout |
| :---: | --- | :---: | :---: | :---: | --- |
| `0` | `Constant` | `4` (`16 B`) | **256×** | **1,024×** | Single 128-bit ASTC block replicated across all 256 blocks. |
| `1` | `Palette1` | `16` (`64 B`) | **64×** | **256×** | 2 blocks (8 words) + 256 × 1-bit indices (8 words). |
| `2` | `Palette2` | `32` (`128 B`) | **32×** | **128×** | 4 blocks (16 words) + 256 × 2-bit indices (16 words). |
| `3` | `Palette4` | `96` (`384 B`) | **10.7×** | **42.7×** | 16 blocks (64 words) + 256 × 4-bit nibbles (32 words). |
| `4` | `ByteLanes` | `6 + sum(laneWords)` (`< 1,024`) | **1.0×–170×** | **4×–680×** | Captures shared ASTC void-extent headers, CEM bits, and partition modes: 4 words base block (`laneBase[0..15]`) + 2 words (`laneBitsLo`, `laneBitsHi`, 4 bits/lane snapped via `orgtSnapPow2Bits` to `0/1/2/4/8`) + packed residual lanes (`8*bits` words for `1/2/4`-bit, `64` words raw for `8`-bit). |
| `5` | `Raw` | `1,024` (`4,096 B`) | `0.998×` | `4.0×` | Exact uncompressed `uint32_t[256][4]` fallback (0% expansion). |

Because Metal compute shaders cannot write compressed ASTC blocks directly into a `texture2d` of format `MTLPixelFormatASTC_4x4_LDR`, `Astc4x4Ldr` decodes concurrently via `orgtDecodeAstcBlocks` into a lean private GPU buffer (`cachedPrivateAstcScratch`, `MTLResourceStorageModePrivate`, 256-byte aligned per texture) and immediately follows with a single `MTLBlitCommandEncoder` buffer-to-texture copy in the **same command buffer** (zero CPU round-trip). Calling `releaseTransientStaging()` frees `cachedPrivateAstcScratch` right after streaming bursts.

#### Apple Silicon AGX Microarchitecture Mastery (`StreamingDecompress.metal`)

1. **Function-Constant Dead-Code Elimination (`kOrgtModeMask [[function_constant(0)]]`):**
   During `GpuDirectTexturePackReader::initializeGpuPipelines(gpu, decompressLib)`, OrraMetal compiles **7 specialized PSOs** from the single `orgtDecodeToPrivateTexture` entry point using `MTLFunctionConstantValues` at index `0`:
   - `psoDecodePrivate` (`kAllModes = 0x7F` — all 7 modes)
   - `psoDecodeRaw` (`0x02` — `Raw` only)
   - `psoDecodePalette` (`0x1D` — `Constant | Palette1 | Palette2 | Palette4`)
   - `psoDecodePlanePack` (`0x21` — `Constant | PlanePack`)
   - `psoDecodeSepXY` (`0x41` — `Constant | SepXYPack`)
   - `psoDecodePlaneSep` (`0x61` — `Constant | PlanePack | SepXYPack`)
   - `psoDecodePalPlaneSep` (`0x79` — `Constant | Palette2 | Palette4 | PlanePack | SepXYPack`)
   When encoding each texture, `selectDecodePrivatePso(te.reserved0)` selects the tightest PSO whose mask is a superset of the texture's actual tile modes, cutting register pressure so every variant hits maximum occupancy (`maxTotalThreadsPerThreadgroup = 1024`, `threadExecutionWidth = 32`).
2. **Zero Threadgroup Memory & Zero Barriers:**
   Each threadgroup of `(256, 1, 1)` threads (= 8 SIMD groups of 32 lanes) maps 1:1 to one 16×16 tile (`lx = laneId & 15`, `ly = simdId * 2 + (laneId >> 4)`, `linearId = simdId * 32 + laneId`). Every tile descriptor load (`tileDescs[tileIdx]`), mode decode, base pointer, and bitfield mask is **100% statically uniform** across all 256 threads — allowing Apple AGX to promote all metadata into its dedicated **Uniform Register File & Uniform Scalar ALU** with `staticThreadgroupMemoryLength = 0 B`, **zero `simd_shuffle`**, and **zero `threadgroup_barrier`**.
3. **Half-Width 16-Bit ALU:** `PlanePack` and general `SepXYPack` execute in `ushort4`/`short4` (2 half-width VGPRs instead of 4 full-width VGPRs, 2× 16-bit ALU issue throughput on AGX).
4. **Concurrent Dispatch & 4× Pipelining:** `enqueueDirectToPrivateTextures()` encodes all textures into one `[cb computeCommandEncoderWithDispatchType:MTLDispatchTypeConcurrent]` and returns the live `id<MTLCommandBuffer>` without blocking, allowing back-to-back command buffers to saturate all 40 GPU cores continuously.

#### Metal Kernel Binding Table (`StreamingDecompress.metal`)

| Kernel Entry Point | Dispatch Grid / Threadgroup | Buffer Bindings | Texture Bindings | Function Constants |
| --- | --- | --- | --- | --- |
| `orgtDecodeToPrivateTexture` | `TG=(tilesX, tilesY, 1)` / `(256, 1, 1)` | `[[buffer(0)]] uint2* tileDescs`, `[[buffer(1)]] uint* payloadWords`, `[[buffer(2)]] OrgtDecodeParams` | `[[texture(0)]] texture2d<float, access::write> dstTex` | `[[function_constant(0)]] uint kOrgtModeMask` |
| `orgtDecodeToLinearBuffer` | `TG=(tilesX, tilesY, 1)` / `(256, 1, 1)` | `[[buffer(0)]] tileDescs`, `[[buffer(1)]] payloadWords`, `[[buffer(2)]] OrgtDecodeParams`, `[[buffer(3)]] uint* dstPixels` | None | `[[function_constant(0)]] uint kOrgtModeMask` |
| `orgtCopyRawToPrivateTexture` | `Threads=((w+3)/4, h, 1)` / `(16, 16, 1)` | `[[buffer(0)]] uint* srcPixels`, `[[buffer(1)]] OrgtDecodeParams` | `[[texture(0)]] texture2d<float, access::write> dstTex` | None |
| `orgtDecodeAstcBlocks` | `TG=(tilesX, tilesY, 1)` / `(256, 1, 1)` | `[[buffer(0)]] tileDescs`, `[[buffer(1)]] payloadWords`, `[[buffer(2)]] OrgtAstcDecodeParams`, `[[buffer(3)]] uint4* dstBlocks` | None | None |
| `verifyPrivateTextureExact` | `Threads=(w, h, 1)` / `(16, 16, 1)` | `[[buffer(0)]] uint* expectedRgba8`, `[[buffer(1)]] OrgtVerifyParams`, `[[buffer(2)]] OrgtVerifyResult*` | `[[texture(0)]] texture2d<float, access::read> tex` | None |
| `verifyBufferExact` | `Threads=(elementCount, 1, 1)` / `(256, 1, 1)` | `[[buffer(0)]] uint* actualWords`, `[[buffer(1)]] uint* expectedWords`, `[[buffer(2)]] OrgtVerifyParams`, `[[buffer(3)]] OrgtVerifyResult*` | None | None |
| `verifyAstcSampleExact` | `Threads=(w, h, 1)` / `(16, 16, 1)` | `[[buffer(0)]] uint* expectedBlockRgba8`, `[[buffer(1)]] OrgtVerifyParams`, `[[buffer(2)]] OrgtVerifyResult*` | `[[texture(0)]] texture2d<float, access::read> astcTex` | None |

---

### 4.6 Path 5: TRUE Cold 8 TB NVMe Multi-Queue Streaming (`F_NOCACHE` + `F_FULLFSYNC`)

Many engines inadvertently benchmark macOS Unified Buffer Cache (UBC) RAM instead of physical SSD flash. Both `.orst` (`StripedTexturePackWriter/Reader`) and `.orgt` (`GpuDirectTexturePackWriter/Reader`) implement true physical NVMe cache-bypass paths:

1. **Cold Write Hygiene:** Passing `bypassOsWriteCache = true` to `writeToFile()` sets `::fcntl(fd, F_NOCACHE, 1)` before writing and flushes NAND flash via `::fcntl(fd, F_FULLFSYNC)` (falling back to `::fsync()` on non-Apple POSIX) before closing.
2. **Cold Read Alignment & Chunk Sizing:** `open()` opens a second dedicated `noCacheFd` with `F_NOCACHE = 1`. When `coldNvmeNoCache = true`:
   - `GpuDirectTexturePackReader` allocates `cachedColdReadBuf` (`MTLResourceStorageModeShared`) sized ONLY to the sum of `alignUp(te.blobBytes, 4096)` (typically `6–12 MiB` for 64 MiB logical RGBA8!) — never touching `mmap` or OS page cache.
   - Chunks are split at `targetChunk = alignUp(clamp(totalReadBytes / 16, 256 KiB, 1 MiB), 64 KiB)`, and each texture's read length is rounded up to `4 KiB` (matching the 64 KiB on-disk zero padding) so APFS performs direct unbuffered NVMe DMA with **zero kernel bounce buffers**.
3. **Zero-Bubble NVMe-to-40C-GPU Overlap:** All 18 CPU cores fan out `preadAllFd(noCacheFd, ...)` across `chunks` via `allCoreTeam().parallelForDeterministic()`. Each texture owns a cache-line-isolated `alignas(128) TexSlotSync`. The exact CPU core whose `pread` completes a texture's final chunk (`remaining.fetch_sub(1, acq_rel) == 1`) optionally validates `blobCrc32` + tile bounds (`validateBlobInternal`) and **immediately commits a Metal command buffer** launching the 40-core GPU compute decode or ASTC blit — overlapping physical NVMe reads of textures `i+1..N` with 40-core GPU decompression of texture `i`.

```mermaid
sequenceDiagram
    participant App as Caller Thread
    participant Team as 18-Core AllCoreTeam (F_NOCACHE)
    participant NVMe as Physical 8 TB NVMe SSD
    participant Sync as TexSlotSync (alignas 128)
    participant GPU as 40-Core M5 Max GPU Queue

    App->>App: acquireColdReadBuffer(sum of alignUp(blobBytes, 4 KiB))
    App->>Team: parallelForDeterministic(chunks) [256 KiB - 1 MiB aligned]
    par 18 Concurrent NVMe DMA Queues
        Team->>NVMe: preadAllFd(noCacheFd, readBuf + off, len, fileOff)
        NVMe-->>Team: Direct 4 KiB-aligned DMA into Shared UMA readBuf
        Team->>Sync: remaining[texIdx].fetch_sub(1, acq_rel)
    end
    Note over Team,Sync: Last chunk of Texture 0 completes (prev == 1)
    Team->>Team: Optional validateBlobInternal(CRC32 + OOB tile check)
    Team->>GPU: Commit CB[0]: orgtDecodeToPrivateTexture (or ASTC decode+blit)
    par Overlapped Execution (Zero Bubble)
        GPU->>GPU: 40 GPU Cores decode Texture 0 -> Private MTLTexture
        Team->>NVMe: Remaining cores keep reading Texture 1..3 chunks
    end
    Note over Team,Sync: Last chunk of Texture 1..3 completes -> Commit CB[1..3]
    App->>GPU: waitUntilCompleted on CB[0..3]
    App->>App: Optional releaseTransientStaging() -> 0 B staging RAM
```

---

## 5. GPU-Driven Mip Feedback & Bit-Exact GPU Verifiers (`StreamingFeedback.metal`)

### 5.1 GPU Feedback Structures & Bindings

Defined in binary parity between `TextureStreamPool.hpp:43-77` and `StreamingFeedback.metal:12-43`:

| Struct (`sizeof`) | Field Layout |
| --- | --- |
| `FeedbackDrawItem` (`32 B`) | `float worldPosX, worldPosY, worldPosZ, boundingRadiusCm` (`0x00..0x0F`); `uint32_t textureId` (`0x10`); `float texelDensityScale` (mip-0 texels/cm across diameter, `0x14`); `uint32_t totalMips` (`0x18`); `uint32_t flags` (`0x1C`: bit `0` = visible, bit `1` = `forceHighPriority` adding `+4096.0f` coverage boost). |
| `FeedbackCameraUniforms` (`48 B`) | `float cameraPosX/Y/Z` (`0x00..0x0B`); `float cameraVelX/Y/Z` (`0x0C..0x17`); `float viewportHeightPx` (default `1080.0f`, `0x18`); `float tanHalfFovY` (default `0.57735027f` = $\tan 30^\circ$, `0x1C`); `float predictionLeadSec` (default `0.25f`, `0x20`); `float lodBias` (`0x24`); `uint32_t itemCount` (`0x28`); `uint32_t maxTextures` (`0x2C`). |
| `MipVerifyParams` (`16 B`) | `uint32_t width, height, mipLevel, reserved`. |

| Kernel (`StreamingFeedback.metal`) | Bindings | Dispatch |
| --- | --- | --- |
| `resetStreamingFeedback` | `[[buffer(0)]] uint* minRequestedMip`, `[[buffer(1)]] uint* maxCoverageFixed`, `[[buffer(2)]] constant uint& maxTextures` | `Threads=(maxTextures, 1, 1)`, `TG=(min(maxTG, 256), 1, 1)` |
| `recordStreamingFeedback` | `[[buffer(0)]] FeedbackDrawItem* items`, `[[buffer(1)]] FeedbackCameraUniforms`, `[[buffer(2)]] atomic_uint* minRequestedMip`, `[[buffer(3)]] atomic_uint* maxCoverageFixed` | `Threads=(itemCount, 1, 1)`, `TG=(min(maxTG, 256), 1, 1)` |
| `readbackStreamedTextureMip` | `[[texture(0)]] texture2d<float, access::read> tex`, `[[buffer(0)]] MipVerifyParams`, `[[buffer(1)]] uchar4* outPixels` | `Threads=(w, h, 1)`, `TG=(8, 8, 1)` |

### 5.2 Predictive Mip Projection Math & SIMD-Group Coalesced Atomics

For each visible item (`(item.flags & 1u) != 0 && item.textureId < uniforms.maxTextures`), `recordStreamingFeedback` computes:

$$\mathbf{p}_{\text{pred}} = \mathbf{p}_{\text{cam}} + \mathbf{v}_{\text{cam}} \cdot t_{\text{lead}}$$
$$d_{\text{min}} = \max(1.0, \; 0.1 \cdot R), \quad d_{\text{eff}} = \min\!\Big(\max(\|\mathbf{p}_{\text{obj}} - \mathbf{p}_{\text{cam}}\| - R, d_{\text{min}}), \; \max(\|\mathbf{p}_{\text{obj}} - \mathbf{p}_{\text{pred}}\| - R, d_{\text{min}})\Big)$$
$$\text{projectedPx} = \frac{R \cdot H_{\text{viewport}}}{d_{\text{eff}} \cdot \max(\tan(\text{FOV}_y/2), 10^{-3})}, \quad \text{worldTexels} = \max(1.0, \; 2 R \cdot \text{texelDensityScale})$$
$$\text{reqMip} = \text{clamp}\!\left(\left\lfloor \log_2\!\left(\max\!\left(\frac{\text{worldTexels}}{\max(\text{projectedPx}, 10^{-3})}, 1.0\right)\right) + \text{lodBias} \right\rfloor, \; 0, \; \text{totalMips} - 1\right)$$
$$\text{coverageFixed} = \text{clamp}\!\left(\text{projectedPx} \cdot 16.0 + \text{priorityBoost}, \; 1.0, \; 16{,}777{,}215.0\right)$$

**SIMD-Group Coalesced Reduction:** Because draw lists are commonly sorted by material/texture, `recordStreamingFeedback` executes `firstTex = simd_broadcast_first(texId)`. Whenever `simd_all(valid && (texId == firstTex))` holds across all 32 lanes of an Apple Silicon SIMD group, it collapses all 32 updates via hardware `simd_min(reqMip)` and `simd_max(coverageFixed)` so **only lane 0** issues a single relaxed atomic (`atomic_fetch_min_explicit` / `atomic_fetch_max_explicit`). Mixed SIMD groups safely fall back to per-lane relaxed atomics. Total GPU footprint is **8 bytes per texture** (`8 KiB` for 1,024 textures; `32 KiB` for 4,096 textures — permanently L1/L2 resident).

### 5.3 Double-Buffered Zero-Stall Readback & 40-Core Bit-Exact GPU Verifiers

- **Zero-Stall Ping-Pong:** `encodeFeedbackPass()` writes into `feedbackMinMipBuf[feedbackWriteIdx]` and `feedbackMaxCovBuf[feedbackWriteIdx]`. Meanwhile `TextureStreamPool::tick()` reads `feedbackReadIdx` from the prior completed frame. At the frame boundary (once the previous frame's command buffer has retired), call `swapFeedbackBuffers()`, which flips indices and sets `feedbackPrimed = true`.
- **40-Core GPU Bit-Exact Verifiers (`StreamingDecompress.metal:487-591`):**
  - `verifyPrivateTextureExactGpu()` reads every texel of an `MTLStorageModePrivate` texture (`tex.read(gid, mipLevel)`), quantizes `clamp(round(c * 255.0f), 0.0f, 255.0f)` into packed RGBA8, and compares against `expectedRgba8Buf`.
  - `verifyBufferWordsExactGpu()` compares linear RGBA8 or readback ASTC block words 1:1.
  - `verifyPrivateAstcExactGpu()` exercises Apple Silicon's **hardware ASTC 4×4 decoder** directly in compute (`astcTex.read(gid, mipLevel)`) against expected per-block RGBA8 colors (e.g., Khronos spec-compliant void-extent blocks).
  - All three kernels reduce mismatches with `simd_sum(mismatch)` first so zero-mismatch SIMD groups issue **zero atomics**, and any mismatch atomically records `mismatchCount`, the lowest `firstMismatchIndex` (`atomic_fetch_min_explicit`), `firstExpected`, and `firstActual` in `OrgtVerifyResultHost` (`16 B`). Suite 1B of `StreamingGpuDirectBench.mm` explicitly flips 1 LSB in 1 pixel (`311 * 1007 + 517`) and asserts `mismatchCount == 1` and exact index detection.
- **CPU Pixel Readback (`TextureStreamPool::readbackPrivateMipRGBA8`):** Waits on `ioSignalEvent` (`nextEventTicket - 1`), binds `residencySet` and both heaps (`useHeap:tailHeap`, `useHeap:highMipHeap`), dispatches `readbackStreamedTextureMip`, and returns exact RGBA8 bytes.

---

## 6. Unified Predictive Orchestrator (`ResourceStreamEngine.hpp`)

`ResourceStreamEngine` (`ResourceStreamEngine.hpp:248-1280`) unifies `.orrapak` bundles (`AssetBundleReader`), in-place asset mounting (`CoreStreamer` + `RelocatableHeap` + `GlobalUuidTable` + `VTableRegistry`), `TextureStreamPool`, `ShaderPipelineStreamer`, typed `EventBus` channels, and the `fx::Effect` algebraic facade behind one per-frame `tick()`.

### 6.1 Exact Geometric O(1) `safeTravelMarginCm` Fast-Out (`4.7 ns`)

In steady-state world traversal, 99%+ of frames do not cross any zone's activation or eviction sphere. Whenever a full spatial scan finishes with `canCacheSafeZone == true`, zero active transitions (`zonesActivated == 0 && zonesEvicted == 0`), and `busyZoneCount == 0`, `ResourceStreamEngine` caches:
- `lastScanCamPosCm = cameraPosCm`
- `lastScanPredPosCm = predPosCm`
- `safeTravelMarginCm = minSafeMarginCm * 0.999f`
- `safeTravelMarginSq = safeTravelMarginCm * safeTravelMarginCm`

On subsequent frames (`!forceFullScan && safeZoneValid`), `tick()` evaluates two 3D squared distances:

$$\|\mathbf{p}_{\text{cam}} - \mathbf{p}_{\text{cam}}^{\text{last}}\|^2 < M_{\text{safe}}^2 \quad \land \quad \|\mathbf{p}_{\text{pred}} - \mathbf{p}_{\text{pred}}^{\text{last}}\|^2 < M_{\text{safe}}^2$$

By the triangle inequality, neither $\mathbf{p}_{\text{cam}}$ nor $\mathbf{p}_{\text{pred}}$ can have reached any zone's `radiusCm + loadRadiusCm` (inactive) or `radiusCm + evictRadiusCm` (active) boundary. If `texturePool.textureCount() == 0`, `shaderStreamer.isIdleFast()`, and no heap defragmentation is needed, `tick()` returns immediately in **`~4.7 ns`** (`usedSafeZoneFastOut = true`) — completely O(1) independent of whether the world has 32 or 65,536 zones! If textures or shaders are active, `skippedSpatialScan = true` still bypasses the entire spatial scan and proceeds directly to Step 3 (`texturePool.tick`) and Step 4 (`shaderStreamer.tick`).

### 6.2 16-Wide Branchless Quad-NEON SoA Spatial Scan (`208 ns` / 1,024 Tiles)

When the camera exits `safeTravelMarginCm` or `forceFullScan == true`, `ResourceStreamEngine` scans its **21 B/zone cache-dense SoA hot working set** (`zoneCenterX`, `zoneCenterY`, `zoneCenterZ`, `zoneScaledSign`, `zoneScaledBias`, `zoneFlags` — 20 B touched in the fast steady loop when `busyZoneCount == 0`, 21 B total).

To eliminate `sqrt`, `rsqrte`, flag loads, and mid-loop horizontal reductions, `syncZoneFlags()` precomputes exact **linear-in-$d^2$ lower-bound margin coefficients** for each zone's threshold radius $T = r + R_{\text{thresh}}$:

- **Active Zone** ($T = r + R_{\text{evict}}$, margin to eviction is $T - m \ge 0$):
  $$\text{zoneScaledSign}[i] = -\frac{1}{2T}, \qquad \text{zoneScaledBias}[i] = +\frac{T}{2}$$
  $$\text{margin}(m^2) = \text{fma}\!\left(m^2, -\frac{1}{2T}, \frac{T}{2}\right) = \frac{T^2 - m^2}{2T} = (T - m)\frac{T + m}{2T} \le T - m \quad \forall m \in [0, T]$$
- **Inactive Zone** ($T = r + R_{\text{load}}$, margin to activation is $m - T \ge 0$):
  $$\text{zoneScaledSign}[i] = +\frac{1}{2.5 T}, \qquad \text{zoneScaledBias}[i] = -\frac{T}{2.5}$$
  $$\text{margin}(m^2) = \text{fma}\!\left(m^2, \frac{1}{2.5 T}, -\frac{T}{2.5}\right) = \frac{m^2 - T^2}{2.5 T} = (m - T)\frac{m + T}{2.5 T}$$
  For all $m \le 1.5 T$, $\frac{m + T}{2.5 T} \le 1$, so $\text{margin}(m^2) \le m - T$. For $m > 1.5 T$, clamping the final reduction against $0.5 \cdot \min_k T_k$ guarantees $\min(\text{fastMin}, 0.5 T_{\min}) \le m - T$ for **all** $m > T$!

> **Header-vs-Implementation Audit Note:** The member comments at `ResourceStreamEngine.hpp:322-323` still mention `/3` (`+1/(3*(r+L))` and `-(r+L)/3`), whereas `syncZoneFlags()` at lines `393-394` uses **`2.5`** (20% tighter margin while preserving the exact lower-bound proof via the `0.5 * minZoneThresholdRadiusCm` clamp).

- **Algebraic Velocity Lead Optimization:** With $\boldsymbol{\Delta} = \mathbf{p}_{\text{pred}} - \mathbf{p}_{\text{cam}}$, the squared distance to $\mathbf{p}_{\text{pred}}$ is computed without loading `predPos` separately:
  $$\|\mathbf{c} - \mathbf{p}_{\text{pred}}\|^2 = \|\mathbf{c} - \mathbf{p}_{\text{cam}}\|^2 + \|\boldsymbol{\Delta}\|^2 - 2(\mathbf{c} - \mathbf{p}_{\text{cam}})\cdot\boldsymbol{\Delta}$$
  Thus $m^2 = d_0^2 + \min(0, \|\boldsymbol{\Delta}\|^2 - 2\mathbf{d}_0\cdot\boldsymbol{\Delta})$ executes purely via ARM NEON `vfmaq_f32` + `vminq_f32`, unrolled **16 zones per iteration** across 4 independent vector accumulators (`vMin0..vMin3`) to saturate Apple Silicon's wide NEON pipelines, followed by ONE final `vminvq_f32` reduction.
- **Exact FP32 ULP Fallback Guard:** Because FP32 rounding of `fma(m^2, sign, bias)` has worst-case error `~2.5e-7 * T` (`~0.003 cm` at `135 m`), any frame where `fastMin <= max(0.05f, 2e-6f * minZoneThresholdRadiusCm)` or `busyZoneCount > 0` automatically enters the 4-wide NEON + `vsqrtq_f32` exact evaluator (`evalSingleZone`), guaranteeing **zero missed or false boundary transitions**.

### 6.3 Zone Lifecycle, Priority Scoring, Shared Ref-Counting & Defragmentation

```mermaid
stateDiagram-v2
    [*] --> RegisteredInactive: registerZone()\nExpand transitiveDeps into flat zoneAssetPool\nRegister PSO manifest + compute SoA coeffs
    RegisteredInactive --> ActivePrefetching: effDist <= loadRadiusCm OR prefetchZone()\nactive=true, activatedFrame=frameIndex\nmadvise(MADV_WILLNEED) + shaderStreamer.prefetchZone()
    ActivePrefetching --> ActiveMounting: tick() priority-sorted mount loop\nBounded by maxAssetMountsPerFrame & maxAssetBytesPerFrame
    ActiveMounting --> ActiveResident: nextAssetCursor >= assetCount\nassetsComplete=true, clear kZoneFlagHasAssetWork
    ActiveMounting --> ActiveMounting: Partial mount (frame budget or heap pressure)\nEmit StreamBudgetPressureEvent if OOM
    ActiveResident --> ResidencyProtected: frameIndex - activatedFrame < minZoneResidencyFrames
    ResidencyProtected --> ActiveResident: Cooldown elapsed
    ActiveResident --> ManualHold: prefetchZone(priorityBoost, holdFrames)\nkZoneFlagManualHold set (exempt from eviction)
    ManualHold --> ActiveResident: frameIndex > manualPrefetchExpireFrame
    ActiveResident --> Evicted: !manualHold && effDist > evictRadiusCm\n&& (frameIndex - activatedFrame) >= minZoneResidencyFrames\nreleaseZoneAssets() in strict REVERSE order!
    Evicted --> RegisteredInactive: Decrement shared refCounts; unmount/free at refCount==0\ndeactivatedFrame=frameIndex, syncZoneFlags()
    ActiveResident --> [*]: shutdown()
    RegisteredInactive --> [*]: shutdown()
```

Key runtime mechanics inside `ResourceStreamEngine::tick()`:

1. **Flat Zero-Malloc Pools:** `registerZone()` expands each zone's `rootAssetUuids` via `AssetBundleReader::transitiveDeps()` (deduplicated via `FlatHashSet`) into three flat contiguous arrays (`zoneAssetPool`, `zoneTexPool`, `zonePsoPool`), eliminating 3 per-zone `std::vector` heap allocations and achieving **< 128 B/zone** total footprint (vs UE 5.9's `~2,560 B/cell`).
2. **Zone Priority Formula (`evalSingleZone`):**
   $$\text{priority} = (\text{inFrustum} \;?\; 400.0 : 0.0) + \text{manualPrefetchBoost} + \max(0, \hat{\mathbf{d}}_{\text{toZone}} \cdot \hat{\mathbf{v}}_{\text{cam}}) \cdot 300.0 + \frac{1000.0}{1.0 + 0.001 \cdot d_{\text{eff}}}$$
   Frustum culling tests all 6 planes (`simd_dot(planes[i].xyz, center) + planes[i].w < -radius`) when `frustumPlanes != nullptr`.
3. **Predictive Texture Mip Hints:** Active zones emit `TextureCpuHint{ texId, desiredMip, priority }` where:
   - `effDist <= loadRadiusCm * 0.45f` → `desiredMip = 0`
   - `effDist <= loadRadiusCm * 0.80f` → `desiredMip = 1`
   - otherwise → `desiredMip = 2`
4. **Reference-Counted Shared Assets & Reverse-Order Unmount:** Overlapping zones increment `ResidentAssetRecord::refCount`. When a zone evicts, `releaseZoneAssets()` iterates `z.nextAssetCursor` down to `1` (**strictly reverse order — parents before shared leaves**) and unmounts from `CoreStreamer` (for `AssetKind::CoreFile`) or frees from `RelocatableHeap` only when `refCount` drops to `0`.
5. **Idle Incremental Heap Defragmentation:** On frames where `report.assetsMounted == 0 && totalResidentAssetBytes > 0 && budget.defragBytesPerFrame > 0`, `tick()` executes `assetHeap->defragmentStep(budget.defragBytesPerFrame)` (default `256 KiB/frame`) with zero hitches.

### 6.4 Typed `EventBus` Channels & `fx::Effect` Facade

When an `engine::events::EventBus*` is passed to `initialize()`, four trivially copyable events are registered with `OverflowPolicy::DropOldestCounted` and stamped with `cfg.eventSourceDomain` (default `7`):

| Event Struct (`ResourceStreamEngine.hpp:44-79`) | `kRingCapacity` | Exact Fields |
| --- | :---: | --- |
| `AssetResidentEvent` | `512` | `Uuid assetUuid`, `uint64_t byteSize`, `uint32_t kind` (`AssetKind`), `uint32_t packIndex` |
| `TextureMipPromotedEvent` | `512` | `Uuid textureUuid`, `uint32_t textureId`, `uint32_t oldMip`, `uint32_t newMip`, `uint32_t residentBytes` |
| `ShaderBundleReadyEvent` | `256` | `Uuid zoneUuid`, `uint32_t psoCount`, `uint32_t archiveHits`, `uint32_t asyncCompiled` |
| `StreamBudgetPressureEvent` | `128` | `uint64_t residentBytes`, `uint64_t budgetBytes`, `uint32_t evictedAssets`, `uint32_t evictedTextures` |

**Pure Algebraic `fx::Effect` Facade (`ResourceStreamEngine.hpp:1285-1319`):**
- `struct StreamService { ResourceStreamEngine* engine = nullptr; };`
- `mountPackEffect(std::string path, bool verifyAllEntries = false)` → `fx::Effect<uint32_t, StreamError, StreamService>`
- `prefetchZoneEffect(Uuid zoneUuid, float priorityBoost = 500.0f, uint32_t holdFrames = 60)` → `fx::Effect<fx::Unit, StreamError, StreamService>`
- `tickStreamEffect(simd_float3 cameraPosCm, simd_float3 cameraVelCmPerSec, std::array<simd_float4, 6> frustumPlanes, FrameStreamBudget budget, events::SimTimeNs simTimeNs = 0, bool useFrustum = true)` → `fx::Effect<StreamTickReport, StreamError, StreamService>`

---

## 7. Hardware-Adaptive Lean Memory Budgeting & Configuration Reference

### 7.1 `StreamHardwareProfile` — Lean Apple Silicon Defaults (`12×` Less RAM Than UE 5.9)

`StreamHardwareProfile::detect(id<MTLDevice> gpu)` (`TextureStreamPool.hpp:290-354`) queries live `hw.memsize` via `::sysctlbyname`, `core::CpuTopology::detect()`, `detail::hostVmPageSize()`, `gpu.hasUnifiedMemory`, `gpu.recommendedMaxWorkingSetSize`, and `gpu.maxBufferLength`:

| Method | Non-UMA or `< 64 GiB` RAM | `>= 64 GiB` UMA (e.g., 128 GiB M5 Max) | Alignment & Comparison vs UE 5.9 |
| --- | --- | --- | --- |
| `recommendedHighMipPoolBytes()` | `128 MiB` (`134,217,728 B`) | **`256 MiB`** (`268,435,456 B`) | 64 KiB aligned; **`12.0×` smaller** than UE 5.9 macOS `3,072 MiB` default! |
| `recommendedExpandedHighMipPoolBytes()` | `256 MiB` (`268,435,456 B`) | `clamp(recommendedGpuWorkingSetBytes / 32, 256 MiB, 2 GiB)` | 64 KiB aligned; explicit opt-in for multi-GiB pinned workloads (capped at `2 GiB`). |
| `recommendedAssetHeapBytes()` | `64 MiB` (`67,108,864 B`) | **`128 MiB`** (`134,217,728 B`) | 64 KiB aligned; **`12.0×` smaller** than UE 5.9 `1,536 MiB` UObject pool! |
| `recommendedFrameIoBytes()` | `32 MiB/frame` | **`64 MiB/frame`** (when `hasUnifiedMemory && totalCpuCores >= 12`) | Per-frame `MTLIOCommandQueue` IO cap. |

`ResourceStreamEngineConfig::recommendedForHardware(id<MTLDevice> gpu)` (`ResourceStreamEngine.hpp:160-181`) derives a complete hardware-scaled configuration from `StreamHardwareProfile::detect(gpu)`:

| Field | Non-UMA / Small Machine | 18-Core / 128 GiB M5 Max Result | Formula |
| --- | --- | --- | --- |
| `assetHeapBytes` | `64 MiB` | `128 MiB` | `hw.recommendedAssetHeapBytes()` |
| `decodeScratchBytes` | `8 MiB` | `64 MiB` | `hw.hasUnifiedMemory ? 64 MiB : 8 MiB` |
| `textureConfig.highMipPoolBytes` | `128 MiB` | `256 MiB` | `hw.recommendedHighMipPoolBytes()` |
| `textureConfig.tailHeapBytes` | `32 MiB` | `128 MiB` | `hw.hasUnifiedMemory ? 128 MiB : 32 MiB` |
| `textureConfig.maxIoBytesPerFrame` | `32 MiB` | `64 MiB` | `hw.recommendedFrameIoBytes()` |
| `textureConfig.maxLoadsPerFrame` | `16` | `36` | `clamp(hw.totalCpuCores * 2, 16, 64)` |
| `shaderConfig.maxConcurrentCompiles` | `8` | `18` | `clamp(hw.totalCpuCores, 8, 32)` |
| `shaderConfig.maxSubmitsPerTick` | `8` | `18` | `clamp(hw.totalCpuCores, 8, 32)` |
| `defaultFrameBudget.maxAssetHeapBytes` | `64 MiB` | `128 MiB` | `cfg.assetHeapBytes` |
| `defaultFrameBudget.maxAssetBytesPerFrame` | `8 MiB` | `64 MiB` | `hw.hasUnifiedMemory ? 64 MiB : 8 MiB` |
| `defaultFrameBudget.maxAssetMountsPerFrame` | `16` | `72` | `clamp(hw.totalCpuCores * 4, 16, 128)` |
| `defaultFrameBudget.maxTextureIoBytesPerFrame` | `32 MiB` | `64 MiB` | `cfg.textureConfig.maxIoBytesPerFrame` |
| `defaultFrameBudget.maxTextureLoadsPerFrame` | `16` | `36` | `cfg.textureConfig.maxLoadsPerFrame` |
| `defaultFrameBudget.maxPsoSubmitsPerFrame` | `8` | `18` | `cfg.shaderConfig.maxSubmitsPerTick` |

> **Header Comment Discrepancy:** The comment above `recommendedForHardware()` at `ResourceStreamEngine.hpp:159` still says `128 GiB M5 Max -> multi-GiB resident pools`, which reflects an earlier draft prior to tightening `recommendedHighMipPoolBytes()` to `256 MiB` (verified by the hard assertion `hw.recommendedHighMipPoolBytes() <= 256 MiB` in `StreamingGpuDirectBench.mm:1509`).

### 7.2 Complete JSON Configuration Tables

All streaming configs enforce `"schema_version": 1` via `r.requireSchemaVersion(1u)` and `r.finishStrict()` (unknown keys or out-of-range values fail loudly).

#### `Engine/Config/Streaming/texture_stream_pool_config.json` (`Streaming/TextureStreamPool`)

| JSON Key | C++ Field (`TextureStreamPoolConfig`) | Type | JSON & Header Default | Valid `ConfigReader` Range | Operational Semantics |
| --- | --- | --- | :---: | :---: | --- |
| `schema_version` | *(validated)* | `uint32` | `1` | `1` | Strict schema contract version. |
| `max_textures` | `maxTextures` | `uint32` | `1024` | `[1, 65536]` | Slot capacity & `TextureResidencyEntry[]` / feedback array length. |
| `max_feedback_items` | `maxFeedbackItems` | `uint32` | `8192` | `[1, 1048576]` | Staging capacity of `drawItemsStagingBuf` (`32 B/item`). |
| `tail_max_dim` | `tailMaxDim` | `uint32` | `64` | `[4, 512]` | First mip with `max(w, h) <= tail_max_dim` anchors permanent `tailHeap` chain. |
| `tail_heap_bytes` | `tailHeapBytes` | `int64` | `33554432` (`32 MiB`) | `[65536, 4294967296]` | Placement `MTLHeap` capacity for non-evictable low-mip tails. |
| `high_mip_pool_bytes` | `highMipPoolBytes` | `int64` | `134217728` (`128 MiB`) | `[65536, 34359738368]` | Placement `MTLHeap` capacity for streamed high mips (up to `32 GiB`). |
| `max_io_bytes_per_frame` | `maxIoBytesPerFrame` | `int64` | `33554432` (`32 MiB`) | `[65536, 4294967296]` | Byte ceiling per `tick()` (first load always allowed if `scheduledLoads == 0`). |
| `max_loads_per_frame` | `maxLoadsPerFrame` | `uint32` | `16` | `[1, 256]` | Max high-mip textures scheduled per `tick()`. |
| `hysteresis_frames` | `hysteresisFrames` | `uint32` | `24` | `[0, 600]` | Anti-thrash cooldown protecting newly promoted/demoted textures. |
| `retire_delay_frames` | `retireDelayFrames` | `uint32` | `2` | `[1, 16]` | GPU frame delay before evicted placement offsets return to `highMipAllocator`. *(Note: C++ runtime code supports `0` programmatically, but JSON schema enforces `>= 1` for GPU safety.)* |
| `eviction_hysteresis_margin` | `evictionHysteresisMargin` | `float` | `0.15` | `[0.0, 1.0]` | Priority multiplier margin (`1 + margin`) required to evict an active texture. |

#### `Engine/Config/Streaming/resource_stream_engine_config.json` (`Streaming/ResourceStreamEngine`)

| JSON Key | C++ Field (`ResourceStreamEngineConfig`) | Type | JSON & Header Default | Valid `ConfigReader` Range | Operational Semantics |
| --- | --- | --- | :---: | :---: | --- |
| `schema_version` | *(validated)* | `uint32` | `1` | `1` | Strict schema contract version. |
| `asset_heap_bytes` | `assetHeapBytes` | `int64` | `67108864` (`64 MiB`) | `[65536, 34359738368]` | `RelocatableHeap` capacity for mounted CoreFiles & raw pack assets. |
| `decode_scratch_bytes` | `decodeScratchBytes` | `int64` | `8388608` (`8 MiB`) | `[65536, 4294967296]` | Reusable `Arena` scratch for compressed `.orrapak` CoreFile decode. |
| `max_resident_assets` | `maxResidentAssets` | `uint32` | `4096` | `[1, 1048576]` | Initial `GlobalUuidTable` and `residentAssets` reservation scale. |
| `max_zones` | `maxZones` | `uint32` | `512` | `[1, 65536]` | Hard cap on registered `ZoneStreamingDescriptor` zones (`BudgetExceeded` if hit). |
| `default_load_radius_cm` | `defaultLoadRadiusCm` | `float` | `12000.0` (`120 m`) | `[100.0, 1000000.0]` | Fallback zone activation distance when `desc.loadRadiusCm == 0`. |
| `hysteresis_band_cm` | `hysteresisBandCm` | `float` | `4000.0` (`40 m`) | `[0.0, 500000.0]` | Added to `loadRadiusCm` to form `evictRadiusCm` when unspecified. |
| `prediction_lead_sec` | `predictionLeadSec` | `float` | `0.75` | `[0.0, 10.0]` | Camera velocity lookahead window (`predPos = camPos + vel * lead`). |
| `min_zone_residency_frames` | `minZoneResidencyFrames` | `uint32` | `30` | `[0, 600]` | Temporal hysteresis floor before an active zone can be evicted. |
| `verify_crc_on_mount` | `verifyCrcOnMount` | `bool` | `true` | `bool` | Enables hardware ARMv8 CRC32 verification on every `.orrapak` mount. |
| `event_source_domain` | `eventSourceDomain` | `uint32` | `7` | `[0, 63]` | `events::DomainId` stamped onto emitted `EventBus` records. |
| `texture_pool.*` | `textureConfig` | `object` | *(matches `texture_stream_pool_config.json`)* | *(same)* | Nested `TextureStreamPoolConfig` fields. |
| `shader_streamer.*` | `shaderConfig` | `object` | `16, 8, true, true` | *(see Shader manual)* | Nested `ShaderStreamerConfig` fields. |
| `frame_budget.max_asset_heap_bytes` | `defaultFrameBudget.maxAssetHeapBytes` | `int64` | `67108864` (`64 MiB`) | `[65536, 34359738368]` | Hard ceiling checked before mounting each zone asset. |
| `frame_budget.max_asset_bytes_per_frame` | `defaultFrameBudget.maxAssetBytesPerFrame` | `int64` | `8388608` (`8 MiB`) | `[65536, 4294967296]` | Per-frame CoreFile/blob mount byte cap. |
| `frame_budget.max_asset_mounts_per_frame` | `defaultFrameBudget.maxAssetMountsPerFrame` | `uint32` | `8` | `[1, 1024]` | Per-frame asset mount count cap. |
| `frame_budget.max_texture_io_bytes_per_frame` | `defaultFrameBudget.maxTextureIoBytesPerFrame` | `int64` | `33554432` (`32 MiB`) | `[65536, 4294967296]` | Passed as `overrideMaxIoBytes` into `TextureStreamPool::tick()`. |
| `frame_budget.max_texture_loads_per_frame` | `defaultFrameBudget.maxTextureLoadsPerFrame` | `uint32` | `8` | `[1, 256]` | Passed as `overrideMaxLoads` into `TextureStreamPool::tick()` *(note: overrides `texture_pool.max_loads_per_frame = 16` whenever `> 0`)*. |
| `frame_budget.max_pso_submits_per_frame` | `defaultFrameBudget.maxPsoSubmitsPerFrame` | `uint32` | `8` | `[1, 256]` | Passed as `overrideMaxSubmits` into `ShaderPipelineStreamer::tick()`. |
| `frame_budget.defrag_bytes_per_frame` | `defaultFrameBudget.defragBytesPerFrame` | `int64` | `262144` (`256 KiB`) | `[0, 67108864]` | Background `RelocatableHeap::defragmentStep` bytes moved on idle mount frames. |

---

## 8. Complete API Surface Reference

### 8.1 `AssetBundlePack.hpp`

| Class | Method Signature | Returns / Notes |
| --- | --- | --- |
| `AssetBundleWriter` | `explicit AssetBundleWriter(uint32_t pageAlignment = kOrraPakDefaultPageAlign)` | Clamps invalid non-pow2 or `< 4096` alignment to `65536`. |
| `AssetBundleWriter` | `addAsset(const Uuid& uuid, AssetKind kind, std::span<const uint8_t> payload, AssetCompression compression = Lzfse, std::span<const Uuid> directDeps = {}, uint32_t userTag = 0, bool forceCompression = false)` | `fx::Result<fx::Unit, StreamError>` |
| `AssetBundleWriter` | `addCoreFile(std::span<const uint8_t> coreBlob, AssetCompression compression = None, std::span<const Uuid> fileDeps = {}, uint32_t userTag = 0)` | Validates `CoreFileHeader` and extracts `hdr.fileUuid` automatically. |
| `AssetBundleWriter` | `writeToFile(const std::string& path) const` | `fx::Result<WriteStats, StreamError>`; validates DAG, bakes transitive deps, writes aligned file + CRCs. |
| `AssetBundleReader` | `open(const std::string& path, bool verifyAllEntries = false)` | Maps archive read-only, validates header + TOC CRCs and bounds. |
| `AssetBundleReader` | `findEntry(const Uuid&) const noexcept`, `contains(const Uuid&) const noexcept`, `allEntries() const noexcept`, `archiveHeader() const noexcept` | O(1) TOC queries. |
| `AssetBundleReader` | `transitiveDeps(const Uuid&) const noexcept` | O(1) zero-copy `std::span<const Uuid>` in strict leaf-first order. |
| `AssetBundleReader` | `prefetch(const Uuid&) const noexcept` | Issues VM-page-aligned `madvise(MADV_WILLNEED)`. |
| `AssetBundleReader` | `viewUncompressed(const Uuid&, bool verifyCrc = true) const noexcept` | Zero-copy `std::span<const uint8_t>` (`None` compression only). |
| `AssetBundleReader` | `readIntoBuffer(const Uuid&, std::span<uint8_t> dst, bool verifyCrc = true) const` | Decodes/copies into caller buffer using TLS scratch. |
| `AssetBundleReader` | `readIntoRelocatableHeap(const Uuid&, core::RelocatableHeap& heap, uint32_t alignment = 64, bool verifyCrc = true) const` | Uses `preadAllFd` for uncompressed, `readIntoBuffer` for compressed. |
| `AssetBundleReader` | `mountCoreFileInPlace(const Uuid&, core::CoreStreamer&, core::Arena& scratchArena, bool verifyCrc = true) const` | Single-pass dual-CRC for uncompressed; arena-scoped decode for compressed. |
| `AssetBundleReader` | `mountCoreFileBatchParallel(std::span<const Uuid>, core::CoreStreamer&, std::vector<core::RelocatableHandle>& outHandles, bool verifyCrc = true) const` | 18-core decode + single `RelocatableHeap` slab mount. |
| `AssetBundleReader` | `mountMappedBatchZeroCopy(std::span<const Uuid>, core::CoreStreamer&, bool verifyCrc = true) const` | Single `MAP_PRIVATE` CoW `mmap` for uncompressed CoreFile batches (`0 B` heap). |
| `AssetBundleReader` | `mountReadOnlyMappedBatchZeroCopy(std::span<const Uuid>, core::CoreStreamer&, bool verifyCrc = true) const` | Direct `PROT_READ` POD/`OffsetPtr` mount (`0` syscalls, `0` CoW, `0 B` heap). |
| `AssetBundleReader` | `mountMappedCoreFileZeroCopy(const Uuid&, core::CoreStreamer&, bool verifyCrc = true) const` | Single-asset CoW wrapper. |
| `AssetBundleReader` | `mountCoreFileGraphBottomUp(const Uuid& rootUuid, core::CoreStreamer&, core::Arena& scratch, AlreadyMountedPred&&, OnMountedFn&&, bool verifyCrc = true) const` | Mounts full bottom-up DAG automatically. |
| `AssetBundleReader` | `mountUnifiedMetalBuffer(id<MTLDevice>, const Uuid&, bool verifyCrc = true) const` | Lifetime-safe `newBufferWithBytesNoCopy:` (`munmap` deallocator) or direct decoded `Shared` `MTLBuffer`. |
| `AssetBundleReader` | `makeMetalIoFileHandle(id<MTLDevice>) const` | Native macOS 14+ `id<MTLIOFileHandle>`. |

### 8.2 `TextureStreamPool.hpp`

| Class | Method Signature | Notes |
| --- | --- | --- |
| `TextureMipPackWriter` | `begin(path, TextureCompressionCodec, size_t chunkSize = 0, uint32_t rawMipAlign = 4096)` | Opens raw FD or `MTLIOCompressionContext` (default `>= 256 KiB` chunks). |
| `TextureMipPackWriter` | `appendMip(uint32_t w, uint32_t h, uint32_t bytesPerRow, std::span<const uint8_t> pixels)` | Returns `MipDiskLocation` (`sourceOffset`, `width`, `height`, `bytesPerRow`, `bytesPerImage`). |
| `TextureMipPackWriter` | `finish()` | Flushes `stagedCompressedBytes` via `MTLIOFlushAndDestroyCompressionContext()` or closes raw FD. |
| `StripedTexturePackWriter` | `StripedTexturePackWriter(codec = Lz4, stripeBytes = 1 MiB)`, `addTexture(w, h, bpr, pixels)`, `writeToFile(path, bypassOsWriteCache = false)` | 18-core parallel stripe cook + optional `F_NOCACHE` + `F_FULLFSYNC`. |
| `StripedTexturePackReader` | `open(path, mapMemory = true)`, `prepareStaging(gpu)`, `releaseTransientStaging()`, `mountZeroCopyLinearTextures(gpu, pixelFormat)`, `streamToPrivateTextures(gpu, gpuQueue, dstTextures, coldNvmeNoCache = false, verifyStripeCrc = false)` | Supports warm UMA zero-copy blit, linear UMA mount (`2.29 µs`), 18C striped decode, and cold NVMe `F_NOCACHE`. |
| `GpuDirectTexturePackWriter` | `GpuDirectTexturePackWriter(OrgtPixelKind = Rgba8Unorm)`, `addTexture(w, h, bpr, data, mipLevel = 0)`, `writeToFile(path, bypassOsWriteCache = false)` | 18-core parallel 16×16 tile encode (`RGBA8`, `Astc4x4Ldr`, `Astc4x4Raw`) + `modeMask` tagging. |
| `GpuDirectTexturePackReader` | `initializeGpuPipelines(gpu, decompressLib)`, `open(path)`, `prepareForStreaming(gpu, warmUmaNoCopy = true)`, `releaseTransientStaging()` | Compiles 13 pipelines (7 function-constant RGBA8 variants + linear + raw copy + ASTC + 3 verifiers). |
| `GpuDirectTexturePackReader` | `enqueueDirectToPrivateTextures(gpu, gpuQueue, dstTextures, verifyBlobCrc = false)` | Non-blocking concurrent 40C GPU decode (`MTLDispatchTypeConcurrent`), returns live `id<MTLCommandBuffer>`. |
| `GpuDirectTexturePackReader` | `streamDirectToPrivateTextures(gpu, gpuQueue, dstTextures, coldNvmeNoCache = false, verifyBlobCrc = false)` | Warm UMA single-CB sync (updates `lastGpuExecUs()`) or Cold NVMe overlapped 18C `F_NOCACHE` + 40C GPU. |
| `GpuDirectTexturePackReader` | `streamDirectToLinearBuffers(gpu, gpuQueue, dstBuffers, verifyBlobCrc = false)` | Single-pass 40C compute decode into linear RGBA8 `MTLBuffer`s. |
| `GpuDirectTexturePackReader` | `verifyPrivateTextureExactGpu(...)`, `verifyBufferWordsExactGpu(...)`, `verifyPrivateAstcExactGpu(...)` | 40-core GPU bit-exact verification returning `OrgtVerifyResultHost`. |
| `HeapRangeAllocator` | `reset(capacityBytes)`, `allocate(reqSize, reqAlign, outOffset)`, `free(offset, size)` | Best-fit aligned placement allocator with immediate coalescing (`capacityBytes/usedBytes/freeBytes/holeCount`). |
| `TextureStreamPool` | `initialize(gpu, feedbackLib, config)`, `shutdown()`, `registerTexture(StreamedTextureDesc)` | Creates dual `MTLIOCommandQueue`s, dual placement heaps, `MTLResidencySet`, and double-buffered feedback. |
| `TextureStreamPool` | `encodeFeedbackPass(cmd, items, uniforms)`, `swapFeedbackBuffers()`, `snapshotFeedback(outMinMip, outMaxCov)` | Double-buffered zero-stall GPU mip feedback pass. |
| `TextureStreamPool` | `tick(cpuHints = {}, overrideMaxIoBytes = 0, overrideMaxLoads = 0)`, `drainAllInFlight()`, `readbackPrivateMipRGBA8(gpuQueue, textureId, activeMipLevel = 0)` | Zero-alloc steady-state scheduler, sync drain, and private texture verification readback. |
| `TextureStreamPool` | `attachResidencySetToQueue(queue)`, `useResidencySetOnCommandBuffer(cmd)`, `residencyTableBuffer()`, `residencyTablePtr()`, `activeTexture(id)`, `residentMip(id)` | Bindless GPU residency table & macOS 15+ `MTLResidencySet` integration. |

### 8.3 `ResourceStreamEngine.hpp`

| Method Signature | Returns / Notes |
| --- | --- |
| `initialize(id<MTLDevice> gpu, id<MTLLibrary> feedbackLib, const ResourceStreamEngineConfig& config = {}, events::EventBus* bus = nullptr)` | Boots `RelocatableHeap`, `GlobalUuidTable`, `VTableRegistry`, `CoreStreamer`, `Arena`, `TextureStreamPool`, `ShaderPipelineStreamer`, and `EventBus` channels. |
| `mountPack(const std::string& path, bool verifyAllEntries = false)` | Mounts `.orrapak` and indexes all asset UUIDs in `assetToPack`. |
| `registerTexture(const StreamedTextureDesc&)`, `registerPsoTier0Compute/Render(...)`, `registerPsoAsyncCompute/Render(...)` | Delegates cleanly to `texturePool` and `shaderStreamer`. |
| `registerZone(const ZoneStreamingDescriptor& desc)` | Pre-bakes deduplicated leaf-first `zoneAssetPool`, registers shader manifest, updates 21 B/zone SoA arrays, invalidates safe-zone cache. |
| `prefetchZone(const Uuid& zoneUuid, float priorityBoost = 500.0f, uint32_t holdFrames = 60)` | Pins zone against eviction, kicks `madvise(MADV_WILLNEED)` + `shaderStreamer.prefetchZone()`. |
| `tick(simd_float3 cameraPosCm, simd_float3 cameraVelCmPerSec, const simd_float4* frustumPlanes, const FrameStreamBudget& budget, events::SimTimeNs simTimeNs = 0, bool forceFullScan = false)` | Executes O(1) safe-zone fast-out → 16-wide Quad-NEON scan → asset mounts → texture pool tick → shader tick → `EventBus` publish → idle defrag step. |
| `drainAll(events::SimTimeNs simTimeNs = 0)` | Drains in-flight texture IO & async PSO compiles, preserving all `EventBus` notifications. |
| `resolveCoreAsset<T>(exportUuid)`, `isZoneActive(zoneUuid)`, `isZoneAssetsResident(zoneUuid)`, `isZoneShadersResident(zoneUuid)`, `assetRefCount(assetUuid)`, `currentSafeTravelMarginCm()`, `memoryFootprint()` | Zero-allocation runtime inspection and telemetry. |

---

## 9. Production Objective-C++20 End-to-End Recipes

### Recipe 1: Offline `.orrapak` + `.mtlio` Cook Pipeline

```objc
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Core/CoreFile.hpp"
#include "Engine/Streaming/AssetBundlePack.hpp"
#include "Engine/Streaming/TextureStreamPool.hpp"

using namespace engine::core;
using namespace engine::streaming;

// 1. Cook a 64 KiB page-aligned .orrapak archive with pre-baked bottom-up DAG.
AssetBundleWriter pakWriter( kOrraPakDefaultPageAlign ); // 64 KiB
// addCoreFile() validates CoreFileHeader and extracts hdr.fileUuid automatically!
auto sLeaf = pakWriter.addCoreFile( leafCoreBlob, AssetCompression::None );
const Uuid midDeps[1] = { leafFileUuid };
auto sMid = pakWriter.addCoreFile( midCoreBlob, AssetCompression::Lzfse, midDeps );
const Uuid rootDeps[2] = { midFileUuid, leafFileUuid };
auto sRoot = pakWriter.addCoreFile( rootCoreBlob, AssetCompression::None, rootDeps );
auto sGeom = pakWriter.addAsset( geomUuid, AssetKind::Geometry, vertexBytes, AssetCompression::None );

auto stats = pakWriter.writeToFile( "Saved/Packs/yard_district0.orrapak" );
if ( !stats ) {
    std::fprintf( stderr, "Pack write failed: %s\n", streamErrorName( stats.error() ) );
}

// 2. Cook an LZFSE chunked (256 KiB) mip-chain file for Metal 3/4 MTLIOCommandQueue.
TextureMipPackWriter mipWriter;
auto begun = mipWriter.begin( "Saved/Textures/cobble_albedo.mipbin", TextureCompressionCodec::Lzfse );
std::vector<MipDiskLocation> mipLocs;
for ( uint32_t m = 0; m < mipLevels; ++m ) {
    auto loc = mipWriter.appendMip( mipW[m], mipH[m], mipRowBytes[m], mipPixels[m] );
    if ( loc ) mipLocs.push_back( loc.value() );
}
auto mipBytes = mipWriter.finish();
```

### Recipe 2: Production `ResourceStreamEngine` Loop with GPU Feedback & `EventBus`

```objc
#import <Metal/Metal.h>
#include "Engine/Core/Config.hpp"
#include "Engine/Core/EventBus.hpp"
#include "Engine/Streaming/ResourceStreamEngine.hpp"

using namespace engine;
using namespace engine::streaming;

core::ConfigRegistry registry;
auto cfgRes = ResourceStreamEngineConfig::loadDefaultConfig( registry );
ResourceStreamEngineConfig streamCfg =
    cfgRes ? *cfgRes.value() : ResourceStreamEngineConfig::recommendedForHardware( gpu );

events::EventBus bus;
ResourceStreamEngine streamer;
if ( auto st = streamer.initialize( gpu, feedbackLib, streamCfg, &bus ); !st ) {
    std::fprintf( stderr, "Init failed: %s\n", streamErrorName( st.error() ) );
}
// Attach macOS 15+ O(1) MTLResidencySet once to the render command queue.
streamer.textures().attachResidencySetToQueue( renderQueue );

auto curAsset  = bus.subscribe<AssetResidentEvent>();
auto curTex    = bus.subscribe<TextureMipPromotedEvent>();
auto curShader = bus.subscribe<ShaderBundleReadyEvent>();

// Mount pack via pure fx::Effect facade.
const StreamService svc{ &streamer };
auto packIdx = mountPackEffect( "Saved/Packs/yard_district0.orrapak", false ).run( svc );

// Register streamed texture (permanent <=64x64 tail loads immediately on highPriorityIoQueue).
StreamedTextureDesc td{};
td.uuid = cobbleTexUuid;
td.filePath = "Saved/Textures/cobble_albedo.mipbin";
td.codec = TextureCompressionCodec::Lzfse;
td.pixelFormat = MTLPixelFormatRGBA8Unorm;
td.width = 2048;
td.height = 2048;
td.mips = mipLocs;
td.loadTailImmediately = true;
const uint32_t cobbleTexId = streamer.registerTexture( td ).value();

// Register spatial zone (expands transitive CoreFile deps once into flat pool).
ZoneStreamingDescriptor zd{};
zd.zoneUuid = yardZoneUuid;
zd.centerCm = simd_make_float3( 0.0f, 0.0f, 0.0f );
zd.radiusCm = 3000.0f;
zd.rootAssetUuids = { rootFileUuid };
zd.textureIds = { cobbleTexId };
zd.psoHandles = { tier1ZonePso };
(void)streamer.registerZone( zd );

// Per-frame zero-allocation loop:
auto onFrame = [&]( id<MTLCommandBuffer> cmd, simd_float3 camPos, simd_float3 camVel,
                    const simd_float4 frustum[6], std::span<const FeedbackDrawItem> draws,
                    FeedbackCameraUniforms camU, events::SimTimeNs simNs ) {
    // 1. Encode GPU feedback into writeIdx while CPU reads readIdx from frame N-1 (0 stall).
    (void)streamer.textures().encodeFeedbackPass( cmd, draws, camU );

    // 2. Tick spatial zones (O(1) safe-zone fast-out ~4.7 ns or 16W Quad-NEON), mounts, IO & PSOs.
    auto tickRes = streamer.tick( camPos, camVel, frustum, streamCfg.defaultFrameBudget, simNs );
    if ( tickRes ) {
        // Bindless residency table pointer for GPU shader indexing:
        id<MTLBuffer> resTable = streamer.textures().residencyTableBuffer();
        (void)resTable;
    }

    // 3. Drain wait-free typed EventBus rings.
    (void)bus.flush();
    for ( const auto& ev : bus.drain<TextureMipPromotedEvent>( curTex ) ) {
        (void)ev.payload; // oldMip -> newMip promotion telemetry
    }

    // 4. Call swapFeedbackBuffers() after the previous frame's feedback command buffer retires.
    [cmd addCompletedHandler:^( id<MTLCommandBuffer> ) {
        // Signal main thread to call streamer.textures().swapFeedbackBuffers() at next frame boundary.
    }];
};
```

### Recipe 3: 40-Core GPU-Direct `.orgt` (RGBA8 & ASTC 4×4) + Cold NVMe + GPU Verification

```objc
#import <Metal/Metal.h>
#include "Engine/Streaming/TextureStreamPool.hpp"

using namespace engine::streaming;

// --- Offline Cook (18-Core Parallel, optional F_NOCACHE + F_FULLFSYNC for Cold NVMe) ---
{
    GpuDirectTexturePackWriter w( OrgtPixelKind::Rgba8Unorm ); // or Astc4x4Ldr / Astc4x4Raw
    for ( uint32_t i = 0; i < 4; ++i )
        (void)w.addTexture( 2048, 2048, 2048 * 4, rgbaPixels[i], /*mipLevel=*/0 );
    (void)w.writeToFile( "Saved/Textures/facade_4x2k.orgt", /*bypassOsWriteCache=*/true );
}

// --- Runtime: Warm UMA 40-Core GPU-Direct Pipelined Decode (0 B Staging, 0 Blit Bounce) ---
GpuDirectTexturePackReader reader;
(void)reader.initializeGpuPipelines( gpu, decompressLib );
(void)reader.open( "Saved/Textures/facade_4x2k.orgt" );
reader.prepareForStreaming( gpu, /*warmUmaNoCopy=*/true ); // 0 B Shared staging!

// Private destination textures need ShaderRead | ShaderWrite for RGBA8 compute direct-write.
// (ASTC textures use ShaderRead only; Astc4x4Ldr unpacks to private scratch + blits.)
auto cbRes = reader.enqueueDirectToPrivateTextures( gpu, gpuQueue, dstPrivateTextures, /*verifyBlobCrc=*/false );
if ( cbRes && cbRes.value() != nil ) {
    [cbRes.value() waitUntilCompleted];
}

// --- Optional: TRUE Cold 8 TB NVMe Streaming (F_NOCACHE 18C pread + Overlapped 40C GPU) ---
reader.prepareForStreaming( gpu, /*warmUmaNoCopy=*/false ); // allocates compact compressed blob buffer only
(void)reader.streamDirectToPrivateTextures( gpu, gpuQueue, dstPrivateTextures,
                                            /*coldNvmeNoCache=*/true, /*verifyBlobCrc=*/true );
reader.releaseTransientStaging(); // immediately drops cold-read & ASTC scratch to 0 B!

// --- Optional CI Gate: 40-Core Bit-Exact GPU Verification (< 0.2 ms per 2K/4K texture) ---
auto verify = reader.verifyPrivateTextureExactGpu( gpu, gpuQueue, dstPrivateTextures[0], expectedRgbaBuf );
assert( verify && verify.value().mismatchCount == 0u );
```

### Recipe 4: Zero-Copy Linear UMA (`.orst`, `2.29 µs`) & Zero-Copy `CoreFile` Batch Mounts

```objc
// 1. Zero-Copy Linear UMA Textures (.orst Uncompressed, 0 CPU copy, 0 GPU blit, 2.29 us / 64 MiB)
StripedTexturePackReader linearPack;
(void)linearPack.open( "Saved/Textures/cinema_plates.orst", /*mapMemory=*/true );
linearPack.prepareStaging( gpu ); // 0 B extra staging; pre-faults cached newBufferWithBytesNoCopy:
auto linTextures = linearPack.mountZeroCopyLinearTextures( gpu, MTLPixelFormatRGBA8Unorm );

// 2. Zero-Copy MAP_PRIVATE CoW CoreFile Batch (polymorphic vtables + imports, 0 B RelocatableHeap!)
AssetBundleReader pak;
(void)pak.open( "Saved/Packs/zone_actors.orrapak", /*verifyAllEntries=*/false );
(void)pak.mountMappedBatchZeroCopy( orderedActorUuids, coreStreamer, /*verifyCrc=*/true );

// 3. Zero-Copy Read-Only Direct POD/OffsetPtr Batch (0 mmap syscalls, 0 CoW faults, 0 B heap!)
//    (Caller must keep `pak` alive while POD CoreFiles remain mounted.)
(void)pak.mountReadOnlyMappedBatchZeroCopy( orderedStaticMeshUuids, coreStreamer, /*verifyCrc=*/true );
```

---

## 10. Apple M5 Max Roofline Analysis, Benchmarks & Footprint Audit

All performance figures and regression assertions below come directly from [`tests/StreamingEngineTest.mm`](../../../tests/StreamingEngineTest.mm) and [`tests/StreamingGpuDirectBench.mm`](../../../tests/StreamingGpuDirectBench.mm) running on **Apple M5 Max (18 CPU cores, 40 GPU cores, 128 GiB UMA at ~546 GB/s, 8 TB multi-channel NVMe SSD, Metal 4)**.

### 10.1 Texture Streaming & CoreFile / Spatial Tick Roofline Matrix

| Workload / Streaming Axis | Dataset | Round-1 Baseline (in Bench) | Round-2 M5 Max / Hard Gate | UE 5.9 Ref (macOS) | Key Mechanism |
| --- | --- | :---: | :---: | :---: | --- |
| **Zero-Copy Linear UMA Mount** (`.orst`) | 64 MiB (`4× 2K`) | `8.00 µs` | **`2.29 µs` p50** (`>27,900 GB/s` eff.; gate `< 5.0 µs`) | `~107,000 µs` | Cached 64 KiB `newBufferWithBytesNoCopy:` → linear `MTLTexture` (0 copies, 0 blits) |
| **Warm UMA Raw → Private** (`MTLBlit`, `.orst`) | 64 MiB (`4× 2K`) | `13.78 GB/s` | `~130+ GB/s` (cached zero-copy UMA + single blit CB) | `~0.60 GB/s` | 18C pre-faulted `noCopyBuf` → 40C blit engine |
| **18C Striped LZ4 → Private (Warm)** (`.orst`) | 64 MiB (`4× 2K`) | `49.04 GB/s` | `60–100 GB/s` (`allCoreTeam` + overlapped blit) | `~0.50 GB/s` | 1 MiB parallel stripes + `TexSlotSync` per-tex GPU launch |
| **18C Striped LZFSE → Private (Warm)** (`.orst`) | 64 MiB (`4× 2K`) | `38.28 GB/s` | `45–70 GB/s` (`allCoreTeam` + overlapped blit) | `~0.40 GB/s` | 1 MiB parallel stripes + `TexSlotSync` per-tex GPU launch |
| **40C GPU-Direct `.orgt` Lossless RGBA8 (Warm)** | 64 MiB (`4× 2K`) | `49.04 GB/s` (LZ4) | **`>2×` 18C LZ4** (hard gate `> 2.0×`, `0 B` staging, 0 TG mem, 0 barriers) | `~0.50 GB/s` | Single-pass `MTLDispatchTypeConcurrent`, 7 function-constant PSOs, AGX Uniform Reg File |
| **Native ASTC 4×4 Raw & `.orgt` (Warm & Cold)** | `4× 2K` (`16 MiB` ASTC = `64 MiB` eff.) | `4.0×` VRAM cut | `16 MiB` Private VRAM (`4.0×` vs `64 MiB` RGBA8), 100% HW-ASTC verified | `~224 MiB` staged RGBA8 | `Astc4x4Raw` direct blit; `Astc4x4Ldr` GPU `ByteLanes`/palette unpack |
| **COLD 8 TB NVMe Raw** (`.orst` `F_NOCACHE`) | 64 MiB physical SSD | `12.19 GB/s` | Direct physical NAND flash (`F_NOCACHE` + `F_FULLFSYNC` writer) | N/A | 18-core multi-queue 4 KiB-aligned `pread` |
| **COLD 8 TB NVMe Striped LZ4 / LZFSE** | 64 MiB physical SSD | `21.17 / 20.66 GB/s` | Effective GB/s amplified by compression ratio | N/A | `F_NOCACHE` `pread` fused with in-cache stripe decode |
| **COLD 8 TB NVMe `.orgt` RGBA8 & ASTC** | 64 MiB eff. (`6–12 MiB` wire) | `21.17 GB/s` (LZ4) | Reads only compact compressed blobs + overlapped 40C GPU decode | N/A | Zero OS page-cache pollution; `256 KiB–1 MiB` aligned chunks |
| **ARM64 PMULL+Hybrid192 CRC32 (1T)** | 16 KiB / 1 MiB | `~10 GB/s` (1-way) | Hard gate `> 50 GB/s` (up to `99.6 GB/s` hybrid) | `~10 GB/s` | Bit-exact with `checksumUpdate` & GF(2) `fastCrc32Combine` |
| **CoreFile Mount (16 KiB + Dual-CRC)** | 256 / 2,048 files | `~250 µs` (UE) | Gate `< 10 µs` 1T, `< 5 µs` 18T slab, **`< 1.0 µs` RO POD 0-copy** | `~250 µs` (`UObject`) | Single-slab parallel / `MAP_PRIVATE` CoW / direct `PROT_READ` POD |
| **`ResourceStreamEngine::tick()` O(1) Safe-Zone** | 32 & 1,024 tiles | — | **`4.7 ns`** (hard gate `< 500 ns`) | `600,000–19,200,000 ns` | Exact Euclidean `safeTravelMarginCm` short-circuit |
| **`ResourceStreamEngine::tick()` Forced Full Scan** | 1,024 tiles | — | **`208 ns` p50** (hard gate `< 2,000 ns`) | `19,200,000 ns` | 16-wide branchless Quad-NEON FMA + `vminq_f32` (20 B/zone hot) |

### 10.2 Lean Memory Footprint Audit vs Unreal Engine 5.9

```mermaid
xychart-beta
    title "Resident Streaming Memory Budgets: OrraMetal vs UE 5.9 (MiB, Lower Is Better)"
    x-axis ["High-Mip Pool", "Asset Stream Heap", "64M RGBA8 Upload", "4x2K ASTC Upload"]
    y-axis "Memory Footprint (MiB)" 0 --> 3200
    bar "UE 5.9 macOS Ref" [3072, 1536, 224, 224]
    bar "OrraMetal M5 Max" [256, 128, 72, 20]
```

```mermaid
xychart-beta
    title "Per-Object Streaming Metadata Overhead: OrraMetal vs UE 5.9 (Bytes, Lower Is Better)"
    x-axis ["Zone / World Cell", "Compute PSO Slot", "Mounted Asset Meta"]
    y-axis "Metadata Bytes per Item" 0 --> 3400
    bar "UE 5.9 Ref" [2560, 960, 3200]
    bar "OrraMetal Gate/Actual" [120, 68, 96]
```

- **Default High-Mip Texture Pool:** `256 MiB` (`StreamHardwareProfile::recommendedHighMipPoolBytes()` on ≥64 GiB UMA) vs UE 5.9's `3,072 MiB` → **`12.0×` less RAM**.
- **Default Asset Stream Heap:** `128 MiB` (`recommendedAssetHeapBytes()`) vs UE 5.9's `1,536 MiB` → **`12.0×` less RAM**.
- **ORGT Warm UMA 64 MiB Private RGBA8:** `0.00 MiB` staging buffer + `64 MiB` Private VRAM + compact zero-copy `mmap` (`~6–12 MiB` for textured surfaces) vs UE 5.9's `~224 MiB` (`3.5×` duplicate CPU+staging+GPU copies).
- **ASTC 4×4 Post-Release Steady State:** `16.00 MiB` Private VRAM (`4.0×` reduction vs `64 MiB` RGBA8) + `0.00 MiB` staging after `releaseTransientStaging()`.
- **Per-Zone Spatial Metadata:** `< 128 B/zone` (`21 B` hot SoA + `ZoneState` + flat pools; hard gate `< 128 B` in `StreamingEngineTest.mm:2143`) vs UE 5.9's `~2,560 B/cell` (`>20×` leaner).

### 10.3 Running the Live Hardware Verification & Benchmark Suites

- **Full Streaming Suite (`StreamingEngineTest.mm` — 5 suites):** Built and executed by `make check` via `$(OUT)/StreamingEngineTest` in `OrraMetal/Makefile` (lines `113, 140, 189, 194`).
- **Round-2 GPU-Direct `.orgt` / ASTC / Cold-NVMe Suite (`StreamingGpuDirectBench.mm`):** Compiles as a standalone Objective-C++20 binary linked against `-framework Metal -framework Foundation -lcompression` with `StreamingDecompress.metal` loaded at runtime; runs 7 format negative controls, single-bit GPU verifier fault injection, non-PoT `1007×773` mixed torture, white-noise RGBA8 & ASTC 0%-expansion checks, and full 64 MiB warm + cold NVMe roofline tables.

---

## 11. Troubleshooting, Edge Cases & Header/Config Audit Notes

### 11.1 Streaming Failure Triage Decision Tree

```mermaid
flowchart TD
    Err["Streaming Error or Perf Anomaly"] --> Kind{"Symptom Class?"}
    Kind -- "Archive Open / Read Fails" --> Arc{"StreamError Code?"}
    Arc -- "InvalidMagic / UnsupportedVersion" --> Fix1["Check magic ORPK / ORST / ORGT\nand version == 1; recook stale pack"]
    Arc -- "CorruptHeaderCrc / CorruptTocCrc / CorruptEntryCrc" --> Fix2["Bit rot or truncated transfer;\nre-run verifyAllEntries=true and inspect disk"]
    Arc -- "CyclicDependency / MissingDependency" --> Fix3["Fix asset DAG at cook time;\nensure all directDeps are staged before writeToFile()"]
    Arc -- "DecompressionFailed" --> Fix4["Check .orgt tileDesc bounds (validateBlobInternal)\nor libcompression buffer truncation"]
    Kind -- "Texture Pool Pressure / Black / Thrashing" --> Tex{"Symptom?"}
    Tex -- "MetalHeapExhausted on registerTexture" --> Fix5["Increase tail_heap_bytes or lower tail_max_dim\n(tails are permanent and never evicted!)"]
    Tex -- "budgetPressure=true, promotions stall" --> Fix6["high_mip_pool_bytes too tight for retire_delay_frames;\nallow 1-2 extra slots headroom for deferred retirement"]
    Tex -- "Oscillating promote/evict" --> Fix7["Increase hysteresis_frames (default 24)\nor eviction_hysteresis_margin (default 0.15)"]
    Kind -- "Benchmark / Throughput Anomaly" --> Perf{"Symptom?"}
    Perf -- "Warm .orgt compute < 50% expected GB/s" --> Fix8["M5 Max GPU stuck at 389 MHz idle P-state!\nMTLBlit does NOT ramp compute clocks;\nrun compute clock ramp before timing"]
    Perf -- "Cold NVMe F_NOCACHE slow / high CPU" --> Fix9["Ensure 4 KiB-aligned pread offsets & lengths;\nverify writer used F_NOCACHE + F_FULLFSYNC + sync()"]
    Perf -- "RO POD CoreFile mount fails" --> Fix10["CoreFile contains polymorphic vtable or external import;\nuse mountMappedBatchZeroCopy (MAP_PRIVATE CoW) instead"]
```

### 11.2 Critical Apple Silicon Gotchas & Subtle Invariants

1. **M5 Max 389 MHz Idle GPU Clock Trap (`StreamingGpuDirectBench.mm:720-723`):** On Apple Silicon, submitting `MTLBlitCommandEncoder` work alone does **not** ramp the 40-core compute shader array out of its `389 MHz` deep-idle P-state. Always run an active compute workload (`wakeGpuClocks()` on unrelated scratch buffers, never touching benchmark files or OS page cache) before taking microsecond GPU-direct `.orgt` timings.
2. **`MTLTextureUsageShaderWrite` vs Hardware Lossless Texture Compression:** `orgtDecodeToPrivateTexture` requires `MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite` on destination RGBA8 textures, whereas `MTLBlitCommandEncoder` paths (`.orst`, `MTLIOCommandQueue`, `Astc4x4Raw`, `Astc4x4Ldr`) use `MTLTextureUsageShaderRead` only, allowing Apple Silicon's hardware lossless frame-buffer/texture compression (DCC) to stay enabled.
3. **Reader Lifetime on `mountReadOnlyMappedBatchZeroCopy` vs `mountMappedBatchZeroCopy` / `mountUnifiedMetalBuffer`:**
   - `mountUnifiedMetalBuffer()` creates an independent `MAP_PRIVATE` mapping with a `::munmap` block deallocator — **safe** even if `AssetBundleReader` is destroyed!
   - `mountMappedBatchZeroCopy()` hands ownership of the `MAP_PRIVATE` mapping to `CoreStreamer` — **safe** across `AssetBundleReader` teardown!
   - `mountReadOnlyMappedBatchZeroCopy()` borrows `AssetBundleReader::mappedBase` directly (`mappedBytes = 0`, `ownsMapping = false`) — caller **MUST** keep `AssetBundleReader` alive until all mounted POD CoreFiles are unmounted!
4. **Deferred Retirement Deadlock on Ultra-Tight Heaps (`TextureStreamPool.hpp:3986-3994`):** When `retireDelayFrames > 0` (always true from JSON configs where range is `[1, 16]`), evicting a victim texture queues its placement range in `retiredHighRanges` and sets `report.budgetPressure = true` **without** freeing the bytes on the same frame — the freed space becomes allocatable `retireDelayFrames` frames later. Therefore `highMipPoolBytes` should never be sized strictly below `1× largest_texture + headroom` unless multi-frame promotion delay is expected.
5. **Non-Power-of-Two `.orgt` Textures:** Fully supported and verified on `1007×773` mixed torture textures (`StreamingGpuDirectBench.mm:449-483`). `tilesX = (w + 15) / 16`, edge pixels clamp during encode to preserve smooth gradients, and compute kernels guard writes with `if (gx < params.width && gy < params.height)`.

### 11.3 Live Header-vs-Config & Comment Discrepancies Audited

The following subtle discrepancies were observed directly in the live disk files (documented accurately above; engine headers/configs remain untouched):

1. **`OrgtTileDesc::meta` inline comment (`TextureStreamPool.hpp:1080`):** Comment reads `[16..31]: 0`, whereas both the C++ encoder (`TextureStreamPool.hpp:1672-1701`) and Metal shader (`StreamingDecompress.metal:203-234`) actively pack `packCode` (`[16..17]`), `rowMask` (`[18..21]`), `colMask` (`[22..25]`), `packLayout` (`[26..28]`), and `singleCh` (`[29..30]`).
2. **`TextureStreamPoolConfig::retireDelayFrames` JSON floor vs C++ branch (`TextureStreamPool.hpp:3118, 3348, 3986`):** `readFields()` enforces JSON range `[1, 16]` (`retire_delay_frames`), whereas `retireHighMipTexture()` and `tick()` contain explicit `if (cfg.retireDelayFrames == 0)` immediate-reclamation branches (reachable only via direct C++ struct construction).
3. **`TextureStreamPool::prefetchIoQueue` (`TextureStreamPool.hpp:3235, 3608, 4014`):** `initialize()` creates and labels `OrraPrefetchTextureIO` (`MTLIOPriorityNormal`) and exposes `prefetchQueue()`, while `tick()` and `registerTexture()` currently commit all IO batches to `highPriorityIoQueue`.
4. **`ResourceStreamEngine::zoneScaledSign/Bias` member comment (`ResourceStreamEngine.hpp:322-323` vs `393-394`):** Comments say inactive coefficients use `1/(3*(r+L))` and `-(r+L)/3`, whereas `syncZoneFlags()` computes `1.0 / (2.5 * max(thresh, 1.0))` and `-thresh / 2.5` (tighter valid bound with `0.5 * minZoneThresholdRadiusCm` clamp).
5. **`ResourceStreamEngineConfig::recommendedForHardware()` comment (`ResourceStreamEngine.hpp:159`):** Comment says `128 GiB M5 Max -> multi-GiB resident pools`, while the actual call uses `StreamHardwareProfile::recommendedHighMipPoolBytes()` (`256 MiB`) and `recommendedAssetHeapBytes()` (`128 MiB`).
6. **`resource_stream_engine_config.json` nested `texture_pool.max_loads_per_frame` (`16`) vs `frame_budget.max_texture_loads_per_frame` (`8`):** Both mirror their C++ defaults verbatim, but whenever `ResourceStreamEngine::tick()` executes with `defaultFrameBudget`, `budget.maxTextureLoadsPerFrame` (`8`) overrides `textureConfig.maxLoadsPerFrame` (`16`).

---

## Appendix A: Exact Mathematical Proofs, Allocator Mechanics & Negative-Control Contracts

### A.1 `orgtCircularMinArc` on $\mathbb{Z}/256\mathbb{Z}$ (Exact Wrap-Around Proof)

Traditional delta coders clamp signed residuals to `[-128, +127]` or widen bit-depths whenever a channel wraps across the `0 / 255` boundary (common in modulo byte deltas, normal-map wrap, and `SubGreen` transforms `(r - g) mod 256`). `detail::orgtCircularMinArc()` (`TextureStreamPool.hpp:1163-1205`) finds the **mathematically minimum bit-width on the cyclic group $\mathbb{Z}/256\mathbb{Z}$**:

1. **256-Bit Occupancy Bitmap:** Builds `uint64_t mask[4]` marking every distinct byte value $v \in [0, 255]$ present in the 256-sample tile (`mask[v >> 6] |= 1ULL << (v & 63)`).
2. **Maximum Circular Gap Search:** Scans set bits in ascending order using hardware `std::countr_zero(m)` + Kernighan clear `m &= (m - 1)`. Between consecutive present values $v_k < v_{k+1}$, the empty gap is $g_k = v_{k+1} - v_k - 1$. The wrap-around gap between the largest present value $v_{\max}$ and smallest present value $v_{\min}$ is $g_{\text{wrap}} = (v_{\min} + 256) - v_{\max} - 1$.
3. **Minimal Arc & Base Selection:** Let $g^* = \max(g_0, \dots, g_{m-2}, g_{\text{wrap}})$ be the largest empty gap, and let `bestBase` be the value immediately clockwise after that gap. Then every sample $v$ in the tile satisfies:
   $$\delta(v) = (v - \text{bestBase}) \bmod 256 \in [0, \; 255 - g^*]$$
   Therefore `span = 255 - bestGap` and `outBits = (span == 0) ? 0 : std::bit_width(span)`.
4. **Worked Wrap-Around Example (Torture Kind 5, `StreamingGpuDirectBench.mm:318-323`):**
   Suppose a tile's red channel contains `{254, 255, 0, 1}`.
   - Naive linear min/max yields `min = 0, max = 255, span = 255` → **`8 bits/pixel`**!
   - `orgtCircularMinArc` finds `bestGap = 254 - 1 - 1 = 252`, `bestBase = 254`, `span = 255 - 252 = 3`, `outBits = bit_width(3) = 2` → **`2 bits/pixel`** (`4×` smaller!) with lossless wrap-around reconstruction `(254 + delta) & 0xFF` in `ushort4` → `uchar4` cast on GPU!

### A.2 `HeapRangeAllocator` Best-Fit Placement & Coalescing Mechanics

`HeapRangeAllocator` (`TextureStreamPool.hpp:2978-3076`) manages `tailHeap` and `highMipHeap` byte offsets without touching Metal driver allocators during steady-state streaming:

- **Invariant:** `freeSpans` is maintained strictly sorted by `offset`, with zero overlapping or adjacent spans (`freeSpans[i].offset + freeSpans[i].size < freeSpans[i+1].offset`).
- **Allocation (`allocate(reqSize, reqAlign, outOffset)`):**
  1. Early-out if `reqSize == 0 || reqSize > totalBytes - liveBytes`.
  2. Power-of-two sanitizes `align = (reqAlign > 0 && std::has_single_bit(reqAlign)) ? reqAlign : 1`.
  3. Linear best-fit scan across `freeSpans` minimizing `slack = span.size - reqSize` (early-breaks on exact `slack == 0` fit), verifying `aligned = alignUp(start, align)` fits `reqSize <= end - aligned`.
  4. Splits the winning span into 0, 1 (`leadGap` or `trailGap`), or 2 (`leadGap` and `trailGap`) remaining spans and increments `liveBytes += reqSize`.
- **Deallocation (`free(offset, size)`):**
  1. Decrements `liveBytes`, binary-searches insertion point via `std::lower_bound` on `offset`, and inserts `{offset, size}`.
  2. **Right-Coalesce:** If `it + 1 != end && it->offset + it->size == (it + 1)->offset`, merges and erases `it + 1`.
  3. **Left-Coalesce:** If `it != begin && prev->offset + prev->size == it->offset`, merges into `prev` and erases `it`.
- **Fragmentation Visibility:** Inspect `holeCount()` (`freeSpans.size()`) and `freeBytes()` vs `capacityBytes()` to diagnose external fragmentation under heterogeneous texture formats/dimensions.

```text
HeapRangeAllocator Coalescing Trace (128 MiB High-Mip Placement Heap):

Initial:    [ 0x00000000 ......................... Free 128 MiB ......................... 0x08000000 ]
            freeSpans = [{0, 128 MiB}], holeCount = 1

Alloc A,B,C:[ Tex A (16M) ][ Tex B (16M) ][ Tex C (16M) ][ ............... Free 80 MiB ............... ]
            freeSpans = [{48M, 80M}], holeCount = 1

Retire B    [ Tex A (16M) ][  Free 16M  ][ Tex C (16M) ][ ............... Free 80 MiB ............... ]
(+2 frames):freeSpans = [{16M, 16M}, {48M, 80M}], holeCount = 2

Alloc D(16M)[ Tex A (16M) ][ Tex D (16M) ][ Tex C (16M) ][ ............... Free 80 MiB ............... ]
(best-fit): slack = 0 on span {16M, 16M} -> exact fit! freeSpans = [{48M, 80M}], holeCount = 1

Retire C    [ Tex A (16M) ][ Tex D (16M) ][ ....................... Free 96 MiB ...................... ]
(+2 frames):insert {32M, 16M} -> right-coalesces with {48M, 80M} -> freeSpans = [{32M, 96M}], holeCount = 1
```

### A.3 Complete Negative-Control Verification Matrix

Both test suites enforce mandatory negative controls that deliberately corrupt archives, DAGs, descriptors, and pixels to prove every safety check catches real faults:

| Suite & Control ID | Container / Path | Deliberate Fault Injected | Exact Expected Result |
| --- | --- | --- | --- |
| `StreamingEngineTest` 1A | `.orrapak` | Cyclic dependency `A -> B -> A` | `writeToFile()` returns `StreamError::CyclicDependency` |
| `StreamingEngineTest` 1B | `.orrapak` | Dangling dependency `A -> missingUuid` | `writeToFile()` returns `StreamError::MissingDependency` |
| `StreamingEngineTest` 1C | `.orrapak` | Flip bit `0x80` at header offset `20` | `open()` returns `StreamError::CorruptHeaderCrc` |
| `StreamingEngineTest` 1D | `.orrapak` | Flip bit `0x20` at `tocOffset + 4` | `open()` returns `StreamError::CorruptTocCrc` |
| `StreamingEngineTest` 1E | `.orrapak` | Truncate last 64 bytes of file | `open()` returns `StreamError::TruncatedArchive` |
| `StreamingEngineTest` 1F | `.orrapak` | Flip bit `0x04` inside uncompressed entry | `open(false)` succeeds; `viewUncompressed(verifyCrc=true)` returns `StreamError::CorruptEntryCrc` |
| `StreamingEngineTest` 1G | `.orrapak` | Flip bit `0x10` inside LZFSE compressed entry | `readIntoBuffer(verifyCrc=true)` returns `StreamError::CorruptEntryCrc` before decode |
| `StreamingEngineTest` 1H | `.orrapak` CoW | Flip bit `0x08` in uncompressed CoreFile | `mountMappedCoreFileZeroCopy()` returns `CorruptEntryCrc` AND rolls back (`activeMappedRegions == 0`, `mountedFileCount == 0`) |
| `StreamingEngineTest` 2E | `.orrapak` RO POD | Pass polymorphic CoreFile (requires vtable patch) to `mountReadOnlyMappedBatchZeroCopy` | Fails loudly and leaves `mountedFileCount == 0` |
| `StreamingGpuDirectBench` 1B | GPU Verifier | Flip 1 LSB (`^= 0x01`) in pixel `(517, 311)` | `verifyPrivateTextureExactGpu()` returns `mismatchCount == 1`, `firstMismatchIndex == 311 * 1007 + 517` |
| `StreamingGpuDirectBench` 1C | `.orgt` RGBA8 | Cryptographic SplitMix64 pure white noise (`1024×1024`) | Selects `Raw` fallback; total blob overhead `< 1.0%` (`0.78%` TOC only); `0` pixel mismatches |
| `StreamingGpuDirectBench` 1D | `.orgt` ASTC | Incompressible random ASTC 4×4 blocks (`512×512`) | Selects `OrgtAstcMode::Raw`; overhead `< 1.0%`; `0` block mismatches |
| `StreamingGpuDirectBench` 1E-1 | `.orgt` | Corrupt magic byte `b[0] = 'X'` | `open()` returns `StreamError::InvalidMagic` |
| `StreamingGpuDirectBench` 1E-2 | `.orgt` | Set `version = 99` at offset `4` | `open()` returns `StreamError::UnsupportedVersion` |
| `StreamingGpuDirectBench` 1E-3 | `.orgt` | Flip byte at `sizeof(OrgtHeader) - 1` | `open()` returns `StreamError::CorruptHeaderCrc` |
| `StreamingGpuDirectBench` 1E-4 | `.orgt` | Truncate last 32 bytes | `open()` returns `StreamError::TruncatedArchive` |
| `StreamingGpuDirectBench` 1E-5 | `.orgt` | Flip byte in TOC tail (`b[size - 4]`) | `open()` returns `StreamError::CorruptTocCrc` |
| `StreamingGpuDirectBench` 1E-6 | `.orgt` | Flip byte inside `payloadSpanOffset + 128` | `streamDirectToPrivateTextures(..., verifyBlobCrc=true)` returns `StreamError::CorruptEntryCrc` |
| `StreamingGpuDirectBench` 1E-7 | `.orgt` | Inject OOB `OrgtTileDesc{0x7FFFFFF0, Raw\|256<<4}` WITH recomputed valid Header/TOC/Blob CRCs | `validateBlobInternal()` rejects with `StreamError::DecompressionFailed` BEFORE launching GPU kernel! |

---

## Appendix B: `StreamingDecompress.metal` Thread-to-Texel Mapping & PSO Specialization

### B.1 256-Thread Threadgroup-to-16×16-Tile Mapping (8 SIMD Groups × 32 Lanes)

Every `orgtDecodeToPrivateTexture`, `orgtDecodeToLinearBuffer`, and `orgtDecodeAstcBlocks` dispatch launches `threadgroups = (tilesX, tilesY, 1)` with `threadsPerThreadgroup = (256, 1, 1)`. On Apple Silicon (`threadExecutionWidth = 32`), each threadgroup executes as **8 SIMD groups (`simdId = 0..7`)**, where **each SIMD group covers exactly 2 consecutive horizontal rows** of 16 pixels (or 16 ASTC 4×4 blocks):

```text
SIMD Group (simdId)   Lanes 0..15 (lx = laneId & 15)    Lanes 16..31 (lx = laneId & 15)   linearId Range
────────────────────────────────────────────────────────────────────────────────────────────────────────
simdId = 0            ly = 0  (row  0, cols 0..15)      ly = 1  (row  1, cols 0..15)      0 ..  31
simdId = 1            ly = 2  (row  2, cols 0..15)      ly = 3  (row  3, cols 0..15)     32 ..  63
simdId = 2            ly = 4  (row  4, cols 0..15)      ly = 5  (row  5, cols 0..15)     64 ..  95
simdId = 3            ly = 6  (row  6, cols 0..15)      ly = 7  (row  7, cols 0..15)     96 .. 127
simdId = 4            ly = 8  (row  8, cols 0..15)      ly = 9  (row  9, cols 0..15)    128 .. 159
simdId = 5            ly = 10 (row 10, cols 0..15)      ly = 11 (row 11, cols 0..15)    160 .. 191
simdId = 6            ly = 12 (row 12, cols 0..15)      ly = 13 (row 13, cols 0..15)    192 .. 223
simdId = 7            ly = 14 (row 14, cols 0..15)      ly = 15 (row 15, cols 0..15)    224 .. 255
```

Why this mapping achieves peak AGX memory coalescing and zero divergence:
1. **1-Bit Palette & 1-Bit ASTC Lanes:** `basePtr[2 + simdId]` is a single uniform 32-bit word per SIMD group, and `(word >> laneId) & 1` extracts all 32 lanes' 1-bit flags in one instruction with zero bank conflicts.
2. **2-Bit Palette & 2-Bit ASTC Lanes:** `w0 = basePtr[base + simdId * 2]` and `w1 = basePtr[base + simdId * 2 + 1]` load two uniform words per SIMD group; `laneId < 16 ? w0 : w1` selects cleanly across the two 16-pixel rows.
3. **4-Bit / 8-Bit / 16-Bit Coalesced Loads:** `linearId = simdId * 32 + laneId` is strictly sequential across lanes `0..31`, so `bytes[linearId >> 1]` (16 contiguous bytes/SIMD), `bytes[linearId]` (32 contiguous bytes/SIMD), and `shorts[linearId]` (64 contiguous bytes/SIMD) hit a **single Apple Silicon L1 cache line** per SIMD group.
4. **Coalesced Private Texture Writes:** Every SIMD group writes an aligned 16×2 block matching Apple Silicon's hardware Morton-swizzled texture tile hierarchy (`dstTex.write(unpack_unorm4x8_to_float(rgba), uint2(gx, gy))`).

### B.2 Function-Constant Specialized PSO Selection Table (`selectDecodePrivatePso`)

`GpuDirectTexturePackWriter` records `te.reserved0 = modeMask` (OR of `1u << uint32_t(mode)` across all tiles of texture `i`). At dispatch time, `GpuDirectTexturePackReader::selectDecodePrivatePso(modeMask)` (`TextureStreamPool.hpp:2109-2136`) tests specialized PSOs in strict precedence order:

| Precedence | Member PSO | `kOrgtModeMask` Hex | Enabled `OrgtTileMode` Set | Typical Texture Workload |
| :---: | --- | :---: | --- | --- |
| 1 | `psoDecodeRaw` | `0x02` | `Raw` | White noise, encrypted/high-entropy LUTs |
| 2 | `psoDecodePalette` | `0x1D` | `Constant \| Palette1 \| Palette2 \| Palette4` | Crisp UI atlases, stylized decals, masks, glyphs |
| 3 | `psoDecodePlanePack` | `0x21` | `Constant \| PlanePack` | Smooth sky gradients, roughness/AO maps, normal maps |
| 4 | `psoDecodeSepXY` | `0x41` | `Constant \| SepXYPack` | Architectural trim, brick/grid/stripe procedural patterns |
| 5 | `psoDecodePlaneSep` | `0x61` | `Constant \| PlanePack \| SepXYPack` | Mixed PBR albedo + normal + gradient maps |
| 6 | `psoDecodePalPlaneSep` | `0x79` | `Constant \| Palette2 \| Palette4 \| PlanePack \| SepXYPack` | Rich environment atlases without uncompressed tiles |
| 7 (fallback) | `psoDecodePrivate` | `0x7F` | All 7 modes (`Constant..SepXYPack`) | Adversarial mixed textures or textures with `reserved0 == 0` |

### B.3 Khronos ASTC 4×4 Void-Extent Block Wire Format (Used in Hardware Verification)

`makeAstc4x4VoidExtentTexture()` (`StreamingGpuDirectBench.mm:371-408`) generates spec-compliant 16-byte Khronos ASTC 4×4 LDR void-extent blocks so Apple Silicon's hardware texture sampler decodes exact RGBA8 colors without lossy quantization ambiguity:

```text
Byte Offset:  0    1    2    3    4    5    6    7    8..9        10..11      12..13      14..15
Content:    0xFC 0xFD 0xFF 0xFF 0xFF 0xFF 0xFF 0xFF  R*257 (u16) G*257 (u16) B*257 (u16) A*257 (u16)
            └────── 8-Byte Void-Extent Header ──────┘ └──── 4 x UNORM16 Constant Color Channels ────┘
```

Because bytes `0..7` are identical (`0xFC 0xFD 0xFF...`) across blocks and bytes `8..15` repeat low/high bytes (`c * 257`), `OrgtAstcMode::ByteLanes` collapses header lanes to `0 bits` (`laneBits[0..7] = 0`) and packs only the varying color bytes — exercising both the `ByteLanes` GPU unpacker AND Apple Silicon's hardware ASTC 4×4 decoder in `verifyPrivateAstcExactGpu()`.

---

## Appendix C: Studio Memory & Budget Sizing Calculator

Use these exact formulas (derived verbatim from `TextureStreamPool.hpp` and `ResourceStreamEngine.hpp`) when tuning `texture_stream_pool_config.json` and `resource_stream_engine_config.json` for a shipping title:

### C.1 Permanent `tailHeap` Sizing (`tail_heap_bytes`)

For each registered texture, the permanent tail chain starts at `tailFirstMip` (first mip with `max(w, h) <= tail_max_dim`, default `64`):
- **RGBA8Unorm (`4 BPP`) 64×64 full mip tail (`64..1`):** Raw bytes $= 64^2 \times 4 \times \frac{4}{3} \approx 21.8\text{ KiB}$; with Apple Silicon 16 KiB placement alignment, `[device heapTextureSizeAndAlignWithDescriptor:]` typically reports `32 KiB`.
  - `1,024` textures × `32 KiB` = **`32 MiB`** (matching the exact `tail_heap_bytes = 33554432` default!).
- **ASTC 4×4 (`1 BPP`) 64×64 full mip tail:** Raw bytes $\approx 5.5\text{ KiB}$; aligned `16 KiB` → `1,024` textures fit in **`16 MiB`** (or `4,096` textures in `64 MiB`).
- **Rule of Thumb:** Size `tail_heap_bytes >= max_textures * alignedTailBytes * 1.1` (10% alignment slack) because `tailHeap` allocations are **never evicted** and exhausting `tailAllocator` causes `registerTexture()` to return `StreamError::MetalHeapExhausted`.

### C.2 Dynamic `highMipHeap` Sizing (`high_mip_pool_bytes`) & `retire_delay_frames` Headroom

Because evicted placement spans remain in `retiredHighRanges` for `retire_delay_frames` (default `2`) GPU frames before returning to `highMipAllocator`:
- **Minimum safe capacity:**
  $$\text{high\_mip\_pool\_bytes} \ge \text{TargetSimultaneousHighResBytes} + \text{retire\_delay\_frames} \times \text{max\_io\_bytes\_per\_frame}$$
- **Example (4K PBR World using ASTC 4×4):**
  - One 4096×4096 ASTC 4×4 mip chain (`mip 0..12`): $\approx 21.3\text{ MiB}$.
  - With default lean `256 MiB` (`StreamHardwareProfile::recommendedHighMipPoolBytes()` on M5 Max): holds **10 simultaneous 4K ASTC 4×4 textures** plus **`~42 MiB`** deferred-retirement headroom — **12× smaller** than UE 5.9's `3,072 MiB` pool!
  - One 2048×2048 ASTC 4×4 mip chain: $\approx 5.33\text{ MiB}$ → **40+ simultaneous 2K ASTC textures** inside `256 MiB` with ample retirement slack.
  - For dense hero close-up scenes requiring `> 256 MiB`, opt in explicitly via `StreamHardwareProfile::recommendedExpandedHighMipPoolBytes()` (up to `2 GiB` on 128 GiB UMA) or override `high_mip_pool_bytes` in `Game/Config/Streaming/texture_stream_pool_config.json`.

### C.3 `ResourceStreamEngine` Spatial Zone & Metadata Sizing (`StreamMemoryFootprint`)

Per-zone CPU metadata overhead measured by `ResourceStreamEngine::memoryFootprint()` (`ResourceStreamEngine.hpp:1260-1272`):
- **Hot SoA Spatial Arrays (`zoneSoABytes`):** `5 * sizeof(float) + sizeof(uint8_t) = 21 bytes/zone` (`zoneCenterX/Y/Z`, `zoneScaledSign`, `zoneScaledBias`, `zoneFlags`). For `1,024` zones, the entire hot scan working set is **`21.5 KiB`** — fitting effortlessly inside a single Apple Silicon P-core L1 data cache (`128 KiB`), which is why the 16-wide Quad-NEON full scan completes in **`208 ns`**.
- **Cold Zone State (`zoneColdMetaBytes`):** `sizeof(ZoneState)` (`~72 B/zone`, touched ONLY when a zone activates, evicts, or mounts pending assets).
- **Flat Dependency Pools (`zonePoolBytes`):** `16 B` per expanded transitive asset UUID + `4 B` per texture ID + `12 B` per `PsoHandle` (zero per-zone heap headers or `std::vector` capacity waste).

### C.4 Cross-Manual Navigation

- For **Metal 3 `MTLBinaryArchive` & Metal 4 `MTL4Archive` PSO streaming**, lock-free `4.0 ns` hot lookup, Tier-0 → Tier-1 async promotion, and Apple `AGXMetalG17X` Mach-IPC batching, see [`ShaderPipelineAndPsoStreaming.md`](ShaderPipelineAndPsoStreaming.md).
- For **offline asset cooking (`ORCK` v1), DCC live bridges, and asset validation canaries**, see [`../Cooker/CookerBridgesAndValidation.md`](../Cooker/CookerBridgesAndValidation.md).
- For **crash-safe persistence (`ORSJ` / `OWDS` / `ORLR`) and GGPO deterministic rollback**, see [`../Persistence/PersistenceReplayAndNetSync.md`](../Persistence/PersistenceReplayAndNetSync.md).
- For **live remote inspection over JSON-RPC (`Server.hpp`, `Protocol.hpp`, `Json.hpp`)**, see [`../Remote/RemoteServerAndProtocol.md`](../Remote/RemoteServerAndProtocol.md).

---

## Appendix D: Complete C++/Metal Struct Byte-Map Catalog & Multi-Layer Sequence Flows

### D.1 Exact GPU/Host Shared Structure Byte Maps

Every struct shared between Objective-C++20 and Metal shaders enforces compile-time `static_assert(sizeof(...))` parity:

#### `TextureResidencyEntry` (`sizeof == 32`, `alignas(8)`, `TextureStreamPool.hpp:79-88`)

```text
 0                   1                   2                   3
 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1 2 3 4 5 6 7 8 9 0 1
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x00: gpuResourceId (uint64_t raw bits of MTLResourceID)       |
|      (0 if texture slot inactive or activeTexture == nil)     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x08: residentMip (currently bound finest mip, 0..totalMips-1) |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x0C: tailFirstMip (permanent non-evictable tail base mip)     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x10: totalMips (full mip chain depth)                         |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x14: width (base mip 0 width in texels)                       |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x18: height (base mip 0 height in texels)                     |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
|0x1C: generation (monotonic bump on every promote/evict swap)  |
+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+-+
```

#### `OrgtDecodeParams` & `OrgtAstcDecodeParams` (`sizeof == 32`, `alignas(8)`)

```text
OrgtDecodeParams (RGBA8 Compute Decode & Raw Copy):
  0x00: width (u32)           0x04: height (u32)            0x08: tilesX (u32)       0x0C: tilesY (u32)
  0x10: totalPayloadWords     0x14: dstStridePixels (u32)   0x18: reserved0 (u32)    0x1C: reserved1 (u32)

OrgtAstcDecodeParams (ASTC 4x4 Supercompressed Unpack):
  0x00: blocksX (u32)         0x04: blocksY (u32)           0x08: tilesX (u32)       0x0C: tilesY (u32)
  0x10: totalPayloadWords     0x14: reserved0 (u32)         0x18: reserved1 (u32)    0x1C: reserved2 (u32)
```

#### `OrgtVerifyParams` & `OrgtVerifyResultHost` (`sizeof == 16`, `alignas(4)`)

```text
OrgtVerifyParams:
  0x00: width (u32)           0x04: height (u32)            0x08: mipLevel (u32)     0x0C: elementCount (u32)

OrgtVerifyResultHost (Host) / OrgtVerifyResult (Metal atomic_uint[4]):
  0x00: mismatchCount (init 0)
  0x04: firstMismatchIndex (init 0xFFFFFFFF; updated via atomic_fetch_min_explicit)
  0x08: firstExpected (packed RGBA8 or uint32 word at firstMismatchIndex)
  0x0C: firstActual   (packed RGBA8 or uint32 word at firstMismatchIndex)
```

### D.2 Per-Frame Telemetry Reports (`TextureTickReport` & `StreamTickReport`)

| Struct | Field | Type | Meaning & Invariant |
| --- | --- | --- | --- |
| `TextureTickReport` | `completedLoads` / `failedLoads` | `uint32_t` | Async `MTLIOCommandBuffer` textures completed vs failed since last tick. |
| `TextureTickReport` | `scheduledLoads` / `scheduledIoBytes` | `uint32_t` / `uint64_t` | High-mip promotions enqueued this frame (bounded by `maxLoads` and `maxIoBytes`). |
| `TextureTickReport` | `evictedCount` / `evictedBytes` | `uint32_t` / `uint64_t` | High-mip textures demoted to permanent tail this frame. |
| `TextureTickReport` | `usedHighMipBytes` / `highMipPoolCapacityBytes` | `uint64_t` | Live `highMipAllocator` occupancy vs total capacity (`used <= capacity` invariant). |
| `TextureTickReport` | `inFlightBatches` | `uint32_t` | Live `mailbox->inFlightBatches` atomic counter. |
| `TextureTickReport` | `lastCompletedIoUs` | `double` | Hardware-counter duration (microseconds) of most recently completed IO batch. |
| `TextureTickReport` | `budgetPressure` | `bool` | Set when a candidate exceeds heap capacity, eviction fails, or deferred retirement delays allocation. |
| `TextureTickReport` | `promotions` | `std::vector<TexturePromotionEventData>` | Per-promotion `{uuid, textureId, oldMip, newMip, residentBytes}` forwarded to `EventBus`. |
| `StreamTickReport` | `frameIndex` / `tickCpuUs` | `uint64_t` / `double` | Monotonic engine tick counter & CPU duration via `core::readHardwareCounter()`. |
| `StreamTickReport` | `activeZones` / `zonesActivated` / `zonesEvicted` | `uint32_t` | Active zone snapshot and transitions on this frame. |
| `StreamTickReport` | `assetsMounted` / `assetsEvicted` / `assetBytesMounted` / `residentAssetBytes` | `uint32_t` / `uint64_t` | CoreFile & raw asset mount/evict counters and live resident byte total. |
| `StreamTickReport` | `texturesScheduled` / `texturesPromoted` / `texturesEvicted` / `residentTextureHighMipBytes` | `uint32_t` / `uint64_t` | Rolled-up metrics from `TextureStreamPool::tick()`. |
| `StreamTickReport` | `psosSubmitted` / `psosCompleted` / `psosStillCompiling` / `shaderBundlesReady` | `uint32_t` | Rolled-up metrics from `ShaderPipelineStreamer::tick()`. |
| `StreamTickReport` | `defragBytesMoved` | `size_t` | Bytes compacted by `assetHeap->defragmentStep()` on idle frames. |
| `StreamTickReport` | `budgetPressure` / `usedSafeZoneFastOut` | `bool` | Pressure indicator and O(1) `safeTravelMarginCm` short-circuit indicator. |

### D.3 End-to-End Frame Execution Sequence (`ResourceStreamEngine::tick`)

```mermaid
sequenceDiagram
    participant Game as Game Frame Loop
    participant GPU as Metal Render Queue
    participant RSE as ResourceStreamEngine
    participant Pack as AssetBundleReader (.orrapak)
    participant TSP as TextureStreamPool
    participant SPS as ShaderPipelineStreamer
    participant EB as EventBus (Domain 7)

    Game->>TSP: encodeFeedbackPass(cmd, visibleDraws, camUniforms)
    Note over TSP,GPU: GPU writes feedbackMinMipBuf[writeIdx] (0 CPU stall)
    Game->>RSE: tick(camPos, camVel, frustum, budget, simTimeNs)
    alt Inside safeTravelMarginCm AND idle textures/shaders/defrag
        RSE-->>Game: O(1) Fast-Out in ~4.7 ns (usedSafeZoneFastOut = true)
    else Spatial Scan Required
        RSE->>RSE: 16-Wide Quad-NEON SoA Scan (20 B/zone, 208 ns / 1,024 zones)
        opt Zone Entering loadRadiusCm or Manual Hold
            RSE->>Pack: prefetch(assetUuid) [madvise MADV_WILLNEED]
            RSE->>SPS: prefetchZone(zoneUuid, priority)
            RSE->>Pack: mountCoreFileInPlace() / readIntoRelocatableHeap()
            RSE->>EB: tryPublish(AssetResidentEvent)
        end
        opt Zone Exiting evictRadiusCm Past minZoneResidencyFrames
            RSE->>RSE: releaseZoneAssets() [reverse order, ref-counted]
        end
        RSE->>TSP: tick(texHintsScratch, maxTexIoBytes, maxTexLoads)
        TSP->>TSP: processCompletedIo() -> reclaimRetiredRanges() -> merge feedbackReadIdx
        TSP->>TSP: evictLowestPriorityFor() under budget pressure -> commitIoBatch()
        TSP-->>RSE: TextureTickReport (promotions[])
        RSE->>EB: tryPublish(TextureMipPromotedEvent)
        RSE->>SPS: tick(maxPsoSubmits) [~1 ns fast-out when idle]
        SPS-->>RSE: ShaderTickReport (newlyReadyZones[])
        RSE->>EB: tryPublish(ShaderBundleReadyEvent)
        opt Idle Mount Frame & Fragmented RelocatableHeap
            RSE->>RSE: assetHeap->defragmentStep(budget.defragBytesPerFrame)
        end
        RSE-->>Game: StreamTickReport
    end
    Note over Game,TSP: After prior feedback CB retires: swapFeedbackBuffers()
```

### D.4 Choosing Between the Four `.orrapak` CoreFile Mount Modes

```mermaid
flowchart TD
    Q0["Need to Mount CoreFile(s) from .orrapak"] --> Q1{"Compressed (LZ4 / LZFSE)?"}
    Q1 -- "Yes" --> Q2{"Single Zone Incremental\nor Bulk Loading Screen?"}
    Q2 -- "Single Asset / Zone Tick" --> M1["mountCoreFileInPlace()\nArenaScope(decodeScratch) -> CoreStreamer"]
    Q2 -- "Bulk Batch (256-2,048)" --> M2["mountCoreFileBatchParallel()\n18C AllCoreTeam Decode -> 1 Contiguous RelocatableHeap Slab"]
    Q1 -- "No (Uncompressed, Page-Aligned)" --> Q3{"Contains Polymorphic Vtables\nor External UuidLink Imports?"}
    Q3 -- "No (Pure POD / OffsetPtr Only)" --> M3["mountReadOnlyMappedBatchZeroCopy()\n0 mmap syscalls, 0 CoW, 0 memcpy, 0 B Heap\n(Keep AssetBundleReader alive!)"]
    Q3 -- "Yes (Needs In-Place Patching)" --> Q4{"Want 0 B RelocatableHeap\n(MAP_PRIVATE CoW)?"}
    Q4 -- "Yes" --> M4["mountMappedBatchZeroCopy() / mountMappedCoreFileZeroCopy()\n1 MAP_PRIVATE mmap, CoW only on patched pages,\nCoreStreamer owns munmap lifetime"]
    Q4 -- "No (Need RelocatableHeap Defrag)" --> M5["mountCoreFileBatchParallel() or mountCoreFileInPlace()\nSingle-Pass 4-Way ARM64 Dual-CRC Copy + Patch"]
```
