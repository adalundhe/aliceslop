# OrraMetal Persistence, Long-Form Replays, Desync Bisection & Deterministic NetSync

> **Domain Ownership:** `OrraMetal/Engine/Persistence/` (chunked archives, zero-alloc live time-scrub, and `Frontier/` crash-safe journaling, open-world sparse delta persistence, and hour-long replays/desync bisection) + `OrraMetal/Engine/Gameplay/DeterministicNetSync.hpp` (GGPO rollback & spatial interest sync).
> **Grounded Sources (Verified Verbatim on Disk):**
> - Frontier Atomic Journal (`ORSJ` v1) & Shared Primitives: [AtomicSaveJournal.hpp](../../Persistence/Frontier/AtomicSaveJournal.hpp) (1,036 lines), [AtomicFile.hpp](../../Persistence/Frontier/AtomicFile.hpp) (198 lines), [Sha256.hpp](../../Persistence/Frontier/Sha256.hpp) (238 lines)
> - Frontier Open-World Delta Store (`OWDS` v1): [StreamingWorldDeltaStore.hpp](../../Persistence/Frontier/StreamingWorldDeltaStore.hpp) (1,580 lines)
> - Frontier Long Replay & Bisector (`ORLR` v1): [LongReplayDesyncBisector.hpp](../../Persistence/Frontier/LongReplayDesyncBisector.hpp) (1,202 lines)
> - Chunked Save Archives & Live `TimeScrubRing` (`ORSV`): [SaveReplaySystem.hpp](../../Persistence/SaveReplaySystem.hpp) (1,208 lines)
> - GGPO Rollback & Interest Sync: [DeterministicNetSync.hpp](../../Gameplay/DeterministicNetSync.hpp) (1,006 lines)
> - Mirrored Engine Configs:
>   - [atomic_save_journal_config.json](../../Config/Persistence/Frontier/atomic_save_journal_config.json)
>   - [streaming_world_delta_store_config.json](../../Config/Persistence/Frontier/streaming_world_delta_store_config.json)
>   - [long_replay_desync_bisector_config.json](../../Config/Persistence/Frontier/long_replay_desync_bisector_config.json)
>   - [save_replay_system_config.json](../../Config/Persistence/save_replay_system_config.json)
>   - [deterministic_net_sync_config.json](../../Config/Gameplay/deterministic_net_sync_config.json)
> - Frontier Verification & Roofline Benchmark Suite: [FrontierPersistenceTest.cpp](../../../tests/FrontierPersistenceTest.cpp) (1,394 lines)

---

## 1. Five-Module Persistence & NetSync Architecture Overview

OrraMetal replaces reflection-based whole-world object dumps (`USaveGame`) and multi-dozen-megabyte network replay streams (`UDemoNetDriver`) with **five composable, zero-dependency C++20 modules** engineered for Apple Silicon (18-core `allCoreTeam()`, ARMv8 Crypto SHA-256, Hybrid PMULL+EOR3+`__crc32d` CRC32, Apple `<compression.h>` LZ4/LZFSE, and true macOS APFS/NVMe `F_FULLFSYNC` write barriers).

```mermaid
flowchart LR
    subgraph SIM["Live Deterministic Simulation (60-120 Hz)"]
        WORLD["Open-World Cells & 7 Delta Domains"]
        INPUT["Quantized Inputs & Subsystem CRCs"]
        DEST["DestructibleStructure (128 cells / 384 bonds)"]
        NET["Multiplayer Peers & EntityNetState"]
    end

    subgraph PERSIST["OrraMetal Persistence & NetSync Stack"]
        OWDS["StreamingWorldDeltaStore (OWDS v1: CoW + 18C LZ4/LZFSE + BFS Schema DAG)"]
        ORSJ["AtomicSaveJournal (ORSJ v1: HW SHA-256 + HMAC + F_FULLFSYNC + .bak Ring)"]
        ORLR["LongReplayRecorder + DesyncBisector (ORLR v1: Planar RLE + LZFSE + O(log T) Bisect)"]
        ORSV["SaveReplaySystem (ORSV: Chunked WRLD/ENTD/DEST/RPLY + 0-Alloc TimeScrubRing)"]
        GGPO["DeterministicNetSync (Smallest-3 Quats + GGPO Rollback + InterestManager)"]
    end

    subgraph HW["Apple Silicon M5 Max Primitives"]
        CRYPTO["ARMv8 HW SHA-256 (3.26 GB/s) & Hybrid CRC32 (99.6 GB/s)"]
        CORES["18-Core allCoreTeam() + Apple <compression.h> LZ4/LZFSE"]
        NVME["APFS / NVMe Fresh-Inode Rename + F_FULLFSYNC + Dir Fsync"]
        UDP["MTU-Capped Bit-Packed UDP Transport"]
    end

    WORLD --> OWDS
    OWDS --> ORSJ
    INPUT --> ORLR
    INPUT --> ORSV
    DEST --> ORSV
    NET --> GGPO

    ORSJ --> CRYPTO
    ORSJ --> NVME
    OWDS --> CORES
    ORLR --> CORES
    ORSV --> CRYPTO
    GGPO --> UDP
```

### Module Selection Matrix

| Module | Wire Magic / Format | Primary Use Case | Main-Thread Cost | Verified M5 Max Roofline |
|---|---|---|---|---|
| **`AtomicSaveJournal`** | `"ORSJ"` v1 (`0x4A53524F`, 128 B manifest) | Power-loss-safe ACID disk writes, HMAC tamper proofing, rotating `.bak0..K-1` recovery | Offloaded (or background async thread) | Hybrid CRC32 **`99.6 GB/s`**, ARMv8 HW SHA-256 **`3.26 GB/s`** |
| **`StreamingWorldDeltaStore`** | `"OWDS"` v1 (`0x5344574F`, 64 B hdr + 64 B/cell dir) | Sparse open-world persistence over immutable `CoreFile` baselines + forward/backward schema evolution | **`0.17 µs`** CoW handoff (budget `< 50 µs`) | 18-core quick-load + 32,768-entity rehydrate **`0.540 ms`** (budget `< 50 ms`) |
| **`LongReplayDesyncBisector`** | `"ORLR"` v1 (`0x524C524F`, 64 B hdr + 40 B chunk + 32 B kf) | 1-hour+ (`216,000+` ticks @ 60 Hz) compressed replay archives, random-access scrub, CI desync bisection | $O(1)$ per-tick append (`16 B` input + `32 B` digest) | 1-hour lossless archive **`92.14 KiB`**, **`18 µs`** scrub, **`<= 18`** bisect probes |
| **`SaveReplaySystem`** | `"ORSV"` (`0x5653524F`, 64 B hdr + 16 B chunk hdr) | Self-contained chunked saves (`WRLD`/`ENTD`/`DEST`/`RPLY`), 76 B destruction bitmasks, in-memory zero-alloc live kill-cam/rewind (`TimeScrubRing`) | **0 heap allocs/tick** in `TimeScrubRing` | 256 KiB pre-allocated ring (4,096 ticks + 64 keyframes) |
| **`DeterministicNetSync`** | Bit-packed (`BitWriter` / `BitReader`) | Fighting/action P2P GGPO rollback + client-server MTU-capped spatial interest sync | **0 heap allocs/tick** in `RollbackSession` & `InterestManager` | **32-bit** smallest-3 quats (`< 0.0007 rad`), zero entity starvation |

---

## 2. `AtomicSaveJournal` — Crash-Safe Authenticated Save Journal (`ORSJ` v1)

Direct overwrites (`fopen(..., "wb")`) corrupt save slots on sudden power loss or crash, and standard POSIX `fsync()` on macOS/APFS only flushes OS buffers into the SSD controller's volatile DRAM write cache rather than non-volatile NAND flash. `engine::persistence::frontier::AtomicSaveJournal` ([AtomicSaveJournal.hpp](../../Persistence/Frontier/AtomicSaveJournal.hpp)) enforces a strict **5-stage ACID commit protocol** with cryptographic authentication and automatic backup-ring recovery.

### 2.1 `ORSJ` v1 Wire Format & Exact 128-Byte `JournalManifest` Layout

All multi-byte integers are serialized explicitly through `engine::persistence::frontier::endian::{storeLe16, storeLe32, storeLe64}` with zero host struct-padding dependence.

```text
ORSJ v1 Save File Image Layout (128-Byte Cache-Line-Aligned Header + Payload)
====================================================================================================
Byte Offset   0               4               8               12              16
            +---------------+-------+-------+---------------+---------------+
0x0000 (0)  | magic ("ORSJ")|fmtVer | flags | schemaVersion | headerBytes   |
            |  0x4A53524F   |  (1)  | (u16) |    (uint32)   |    (128)      |
            +---------------+-------+-------+---------------+---------------+
0x0010 (16) |       generation (uint64)     |       timestampNs (uint64)    |
            +-------------------------------+-------------------------------+
0x0020 (32) |      payloadBytes (uint64)    |   uncompressedBytes (uint64)  |
            +-------------------------------+-------------------------------+
0x0030 (48) |       worldSeed (uint64)      | payloadCrc32  | headerCrc32   | <-- [0..60) CRC32
            +-------------------------------+---------------+---------------+
0x0040 (64) |                    payloadSha256 [0..15]                      | <-- SHA-256 over
            +---------------------------------------------------------------+     hdr[0..64) ||
0x0050 (80) |                    payloadSha256 [16..31]                     |     payload
            +---------------------------------------------------------------+
0x0060 (96) |                       hmacTag [0..15]                         | <-- HMAC-SHA256 over
            +---------------------------------------------------------------+     hdr[0..96) ||
0x0070 (112)|                       hmacTag [16..31]                        |     payload (if key)
            +---------------------------------------------------------------+
0x0080 (128)|            payload[0 .. payloadBytes - 1]  (exact length)     |
            +---------------------------------------------------------------+
====================================================================================================
```

#### Header Flags & Checksum Nesting

| Constant | Value | Semantics |
|---|---|---|
| `kJournalMagic` | `0x4A53524Fu` (`"ORSJ"`) | Container magic verified before any header field is trusted |
| `kJournalFormatVersion` | `1u` | Wire ABI version |
| `kJournalHeaderBytes` | `128u` | Exact 2× Apple Silicon cache-line header size |
| `kJournalFlagHasHmac` | `1u << 0` (`0x0001`) | Set automatically by `sealEnvelope()` when `hasAuthKey_ == true` |
| `kJournalFlagCompressed` | `1u << 1` (`0x0002`) | Advisory flag set by callers (e.g., `StreamingWorldDeltaStore::beginAsyncAutoSave`) when payload is LZ4/LZFSE compressed |

Notice the **three-layer nested integrity chain** inside every `ORSJ` file:
1. **`headerCrc32` (offset 60):** Hybrid ARM64 CRC32 (`engine::core::fastCrc32Update(0, hdr, 60)`) covering bytes `[0..59]`. Enables $O(1)$ slot-menu scanning via `inspectManifest()` reading only 128 bytes without touching multi-megabyte payloads.
2. **`payloadCrc32` (offset 56) + `payloadSha256` (offset 64..95):** Fast CRC32 (`99.6 GB/s` M5 Max) catches accidental NVMe bit-rot immediately before cryptographic verification; FIPS 180-4 SHA-256 (`3.26 GB/s` ARMv8 Crypto hardware) hashes `hdr[0..64) || payload`, binding every header metadata field (generation, schema version, worldSeed, uncompressed size) to the payload bytes.
3. **`hmacTag` (offset 96..127):** RFC 2104 / RFC 4231 HMAC-SHA256 over `hdr[0..96) || payload`, verified with constant-time `constantTimeEqual32()`. Even an attacker who modifies the payload AND recomputes valid `payloadCrc32`, `headerCrc32`, AND `payloadSha256` is caught loudly with `JournalError::HmacMismatch` (`FrontierPersistenceTest.cpp:398-434`).

### 2.2 Hardware Cryptography & Key Derivation

- **`Sha256` (`OrraMetal/Engine/Persistence/Frontier/Sha256.hpp`, included by `AtomicSaveJournal.hpp`):** Zero-dependency FIPS 180-4 implementation. When compiled on Apple Silicon (`__ARM_NEON && __ARM_FEATURE_SHA2`, setting `ORRA_HAS_ARM64_SHA256 = 1`), `compressBlocksArm64()` executes 4-round fused hardware SHA-256 schedule/compression intrinsics (`vsha256hq_u32`, `vsha256h2q_u32`, `vsha256su0q_u32`, `vsha256su1q_u32`), achieving **`3.26 GB/s`** on Apple M5 Max. Verified bit-identical against official NIST vectors (`""`, `"abc"`, `"abcdbcdecdef..."`) and portable software fallback across 1 MiB random payloads.
- **`HmacSha256` (`AtomicSaveJournal.hpp:433-474`):** RFC 2104 / RFC 4231 HMAC-SHA256 verified against RFC 4231 Test Case 1 (`0x0b` × 20 / `"Hi There"`) and Test Case 2 (`"Jefe"` / `"what do ya want for nothing?"`).
- **Authentication Key Handling (`AtomicSaveJournal` constructor, lines `786-797`):**
  - If `authenticationKey.size() == 32`, copied verbatim into `authKey_`.
  - If `authenticationKey` is non-empty with any other length, hashed via `Sha256::hash(authenticationKey, cfg_.enableHardwareSha256)` to derive a uniform 32-byte key.
  - If `authenticationKey.empty()`, `hasAuthKey_ = false`; `sealEnvelope()` fails loudly with `JournalError::HmacMissing` whenever `require_hmac_verification == true && !allow_legacy_unauthenticated`.

### 2.3 Five-Step ACID Commit, Verify-Before-Rotate & Recovery Lifecycle

Slot names are validated by `isValidSlotName()` (`[A-Za-z0-9_-]`, length `1..240`), blocking directory traversal (`../`) or shell metacharacters. Files for slot `<S>` live inside `rootDir_`: `<S>.sav` (primary), `<S>.tmp` (staging fresh inode), `<S>.bak0 .. <S>.bak{K-1}` (rotating backup ring), and `<S>.bak.stage` (hard-link/copy staging).

```mermaid
stateDiagram-v2
    [*] --> SealEnvelope: commitSlot(slot, payload, meta)
    SealEnvelope --> Failed: PayloadTooLarge or HmacMissing
    SealEnvelope --> StageFreshInode: CRC32 + HW SHA-256 + HMAC-SHA256 sealed

    StageFreshInode --> WriteChunks: unlink stale .tmp + open(O_CREAT|O_EXCL|O_CLOEXEC)
    WriteChunks --> FlushTemp: Sequential write_chunk_bytes (256 KiB)
    FlushTemp --> CheckPrimary: fcntl(fd, F_FULLFSYNC) + close(fd)==0
    WriteChunks --> CleanupTmpFail: Write / Sync / Close error
    FlushTemp --> CleanupTmpFail: F_FULLFSYNC / fsync error

    CheckPrimary --> VerifyOldPrimary: .sav exists and backupRingCount > 0
    CheckPrimary --> AtomicRename: No existing .sav or backupRingCount == 0

    VerifyOldPrimary --> RotateRing: verifyEnvelope(.sav) OK (or verifyBackupOnRotate==false)
    VerifyOldPrimary --> AtomicRename: .sav is CORRUPT -> skip rotation to protect healthy .bak0!

    RotateRing --> SyncDirAfterRotate: Shift .bak{K-2}->.bak{K-1}, atomic link/copy .sav -> .bak0
    SyncDirAfterRotate --> AtomicRename: syncDirectoryPath(rootDir_, F_FULLFSYNC)

    AtomicRename --> FinalDirSync: POSIX ::rename(.tmp, .sav)
    FinalDirSync --> Committed: syncDirectoryPath(rootDir_, F_FULLFSYNC) -> CommitReceipt

    state "loadWithRecovery(slot)" as Recover {
        [*] --> ReadPrimary
        ReadPrimary --> ReturnPrimary: verifyEnvelope(.sav) == Ok
        ReadPrimary --> ScanBackupRing: Primary failed (record primaryError)
        ScanBackupRing --> PickMaxGeneration: Verify all .bak0 .. .bak{K-1}
        PickMaxGeneration --> ReturnBackup: Highest verified generation -> recoveredFromBackup=true
        PickMaxGeneration --> FailRecovery: None valid -> AllSlotsCorrupted (or FileNotFound)
    }

    CleanupTmpFail --> Failed: unlink(.tmp)
```

> **Critical Durability Guarantee — Verify-Before-Rotate:** If `.sav` suffered silent storage corruption between saves, `commitSlot()` with `verify_backup_on_rotate = true` refuses to rotate that corrupted `.sav` into `.bak0`, preserving the last healthy backup intact while atomically installing the fresh `.tmp` as the new `.sav`.
> **Critical Recovery Guarantee — Highest-Generation Selection:** When `.sav` fails verification, `loadWithRecovery()` scans the entire backup ring `.bak0 .. .bak{K-1}` and selects the verified backup with the **maximum `manifest.generation`**, returning a detailed `RecoveryReport` (`loadedFrom`, `backupIndex`, `recoveredFromBackup`, `primaryError`, `verifyUs`, and per-slot `SlotDiagnostic`s).

### 2.4 `JournalError` Complete Catalog (20 Codes)

| Enumerator | Typical Trigger |
|---|---|
| `Ok` | Verification or commit succeeded |
| `InvalidArgument` | Slot name empty, `> 240` chars, or contains chars outside `[A-Za-z0-9_-]` |
| `IoOpenFailed` | `create_directories` or `::open` failed (permissions, path, EEXIST race) |
| `IoWriteFailed` | `::write` or `::close` returned error during `.tmp` write |
| `IoReadFailed` | `::fstat` or `::read` failed |
| `IoSyncFailed` | `F_FULLFSYNC` / `fsync` on file or parent directory failed |
| `IoRenameFailed` | Atomic `::rename(.tmp, .sav)` failed |
| `FileNotFound` | Slot file (or all candidate files in `loadWithRecovery`) returned `ENOENT`/`ENOTDIR` |
| `Truncated` | File `< 128 B` or `< 128 + payloadBytes` (e.g. mid-write crash) |
| `TrailingBytes` | File `> 128 + payloadBytes` (unexpected appended garbage) |
| `InvalidMagic` | Bytes `[0..3]` != `0x4A53524F` (`"ORSJ"`) |
| `UnsupportedFormatVersion` | Bytes `[4..5]` != `1` |
| `InvalidHeader` | Bytes `[12..15]` (`headerBytes`) != `128` |
| `HeaderCrcMismatch` | `fastCrc32Update(0, hdr, 60) != headerCrc32` |
| `PayloadCrcMismatch` | `fastCrc32(payload) != payloadCrc32` (catches 1-bit NVMe rot in microseconds) |
| `Sha256Mismatch` | `SHA256(hdr[0..64) || payload) != payloadSha256` |
| `HmacMissing` | `requireHmacVerification` is true, `!allowLegacyUnauthenticated`, and key or `kJournalFlagHasHmac` is missing |
| `HmacMismatch` | Constant-time `HMAC-SHA256(key, hdr[0..96) || payload) != hmacTag` (tamper or wrong key) |
| `PayloadTooLarge` | Payload or disk file exceeds `cfg_.maxPayloadBytes` (`+ 128` on read) |
| `AllSlotsCorrupted` | At least one slot file existed on disk, yet `.sav` and every `.bak0..K-1` failed verification |

### 2.5 `AtomicSaveJournalConfig` Reference (`atomic_save_journal_config.json`)

Logical config path: `"Persistence/Frontier/AtomicSaveJournal"`.

| JSON Key | C++ Field | Type | Default | Valid Range | Semantics |
|---|---|---|---:|---|---|
| `schema_version` | *(checked)* | `uint32_t` | `1` | `1` | Strict schema check |
| `backup_ring_count` | `backupRingCount` | `uint32_t` | `2` | `[0, UINT32_MAX]` | Rotating `.bak0 .. .bak{K-1}` slots (`0` disables backup rotation) |
| `max_payload_bytes` | `maxPayloadBytes` | `uint64_t` | `67108864` (64 MiB) | `[1, INT64_MAX]` | Max save payload accepted on seal and read (upward-extensible to multi-GiB) |
| `write_chunk_bytes` | `writeChunkBytes` | `uint32_t` | `262144` (256 KiB) | `[4096, UINT32_MAX]` | Sequential `::write()` chunk size |
| `require_full_fsync` | `requireFullFsync` | `bool` | `true` | `true \| false` | Issue macOS `fcntl(fd, F_FULLFSYNC)` NAND flush barrier (falls back to `fsync` on `ENOTSUP`/`EINVAL` or non-Apple OS) |
| `require_hmac_verification` | `requireHmacVerification` | `bool` | `true` | `true \| false` | Require valid HMAC-SHA256 on seal and load |
| `verify_backup_on_rotate` | `verifyBackupOnRotate` | `bool` | `true` | `true \| false` | Fully verify existing `.sav` before promoting it into `.bak0` |
| `enable_hardware_sha256` | `enableHardwareSha256` | `bool` | `true` | `true \| false` | Use ARMv8 Crypto hardware SHA-256 (`vsha256hq_u32`) when available |
| `allow_legacy_unauthenticated` | `allowLegacyUnauthenticated` | `bool` | `false` | `true \| false` | Allow unsigned saves even when `require_hmac_verification == true` |

### 2.6 Factored Shared Primitives: `AtomicFile.hpp` & `Sha256.hpp`

To avoid coupling non-journal wire formats (such as capture outputs, deterministic tape logs, cast tables, and standalone asset fingerprinting) to the `ORSJ` manifest and rotating backup ring, OrraMetal factors the durability layer and FIPS 180-4 hash engine into two standalone headers under `namespace engine::persistence::frontier` that `AtomicSaveJournal.hpp` includes directly:

#### 1. `OrraMetal/Engine/Persistence/Frontier/AtomicFile.hpp` — Shared Durability, Config & Wire-Preserving Atomic Publication
- **Why It Exists:** Lets callers with their own binary/text wire formats (`Game/Runtime/Shot.hpp`, `Game/Enemies/Cast.hpp`, `Game/City/Tape.hpp`, and `AtomicSaveJournal.hpp`) reuse the exact same validated write budget (`maxPayloadBytes`), chunk size (`writeChunkBytes`), macOS `F_FULLFSYNC` barrier policy (`requireFullFsync`), and directory sync logic without wrapping files in an `ORSJ` header or creating `.bak` slots.
- **Owns `AtomicSaveJournalConfig`:** Defines `AtomicSaveJournalConfig` (`fromConfig` + `loadDefaultConfig("Persistence/Frontier/AtomicSaveJournal")`) so callers can load `"Persistence/Frontier/AtomicSaveJournal"` directly without including `AtomicSaveJournal.hpp`.
- **Shared POSIX/Darwin `detail::` Primitives:**
  - `writeAllFd(fd, data, bytes, chunkBytes)`: Writes in `<= writeChunkBytes` slices, retrying automatically on `EINTR` and failing cleanly on `n <= 0`.
  - `syncFileFd(fd, requireFullFsync, usedFullFsyncOut)`: On macOS (`__APPLE__ && F_FULLFSYNC`), issues `fcntl(fd, F_FULLFSYNC)` to flush the SSD controller's volatile DRAM cache to NAND; falls back to `::fsync(fd)` only when `requireFullFsync == false` or `F_FULLFSYNC` returns `ENOTSUP`/`EINVAL`.
  - `syncDirectoryPath(dirPath, requireFullFsync, usedFullFsyncOut)`: Opens the parent directory with `O_RDONLY | O_DIRECTORY | O_CLOEXEC`, flushes its dentry metadata via `syncFileFd`, and verifies `::close(dirFd) == 0`.
  - `matchPublishedFile(path, bytes)`: TOCTOU-safe collision verifier invoked when exclusive publication loses a race (`EEXIST`). Opens the existing path via `O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK` (never following symlinks or blocking on FIFOs), checks `fstat` (`S_ISREG`, `st_nlink == 1`, exact byte length), streams a 4 KiB byte-for-byte comparison, and finishes with `lstat` verifying identical `(st_dev, st_ino, st_size, st_nlink == 1, st_ctimespec)` so the path still names the exact verified file.
- **Public API — `publishAtomicFile(path, data, FileDisposition mode, const AtomicSaveJournalConfig& config)`:**
  - `enum class FileDisposition { Create, Replace, CreateOrMatch }`:
    - `Replace`: Atomically overwrites `path` via `::rename(tmp, path)`.
    - `Create`: Exclusive publish via macOS `::renamex_np(tmp, path, RENAME_EXCL)` (or POSIX `::link` + `::unlink` on non-Apple OS); fails with `std::system_error(EEXIST, ...)` if `path` already exists.
    - `CreateOrMatch`: Rejects symlinked parent directories (`ELOOP`), attempts exclusive publication, and on `EEXIST` unlinks the temp file and validates byte-identical content via `detail::matchPublishedFile(path, data)` for safe idempotent content-addressed outputs.
  - Enforces non-empty filename and `writeChunkBytes > 0` (`std::invalid_argument`), checks `data.size() <= config.maxPayloadBytes` (`std::length_error`), creates parent directories, stages via `::mkstemp(path + ".tmp.XXXXXX")`, flushes file data before rename, cleans up `.tmp` on any failure, and syncs the parent directory via `syncDirectoryPath` after rename. Verified in `OrraMetal/tests/AtomicOutputTest.cpp`.

#### 2. `OrraMetal/Engine/Persistence/Frontier/Sha256.hpp` — Standalone FIPS 180-4 Hardware/Portable SHA-256
- **Why It Exists:** Provides zero-dependency FIPS 180-4 SHA-256 hashing (`using Sha256Digest = std::array<uint8_t, 32>`) for `AtomicSaveJournal.hpp` (envelope digests and `HmacSha256`), capture/asset fingerprinting (`Game/Runtime/Shot.hpp`), and verification tests (`tests/AtomicOutputTest.cpp`) without dragging in filesystem I/O or `Config.hpp`.
- **Compile-Time & Runtime Dispatch:** Sets `ORRA_HAS_ARM64_SHA256 = 1` when `__ARM_NEON && __ARM_FEATURE_SHA2` (`0` otherwise), exposed via `static constexpr bool Sha256::hardwareAvailable() noexcept`. Constructing `Sha256(bool enableHardware = true)` allows tests and negative controls to compare `compressBlocksArm64()` (4-round fused ARMv8 Crypto intrinsics `vsha256hq_u32` / `vsha256h2q_u32` / `vsha256su0q_u32` / `vsha256su1q_u32` with `vrev32q_u8` big-endian loads) directly against `compressBlockPortable()` for bit-exact parity.
- **Zero-Allocation Streaming & One-Shot API:** Maintains an 8-word state (`state_`), 64-byte partial block buffer (`block_`, `blockFill_`), and 64-bit `totalBytes_` counter. Exposes `reset()`, `update(const void*, size_t)` / `update(std::span<const uint8_t>)` (streaming full 64-byte blocks directly without copying), `finalize() -> Sha256Digest` (FIPS 180-4 `0x80` padding + 64-bit big-endian bit length + big-endian digest output), and static one-shot `Sha256::hash(std::span<const uint8_t>, bool enableHardware = true)`.

---

## 3. `StreamingWorldDeltaStore` — Zero-Hitch Per-Cell Open-World Deltas & Schema Evolution (`OWDS` v1)

In large open worlds (e.g., 64 cells × 512 entities = 32,768 entities), 95–99% of actors never deviate from their immutable cooked `CoreFile` baseline. `StreamingWorldDeltaStore` ([StreamingWorldDeltaStore.hpp](../../Persistence/Frontier/StreamingWorldDeltaStore.hpp)) stores **only entities and individual fields that diverged from baseline**, keyed by `(WorldCellCoord{x, y, z}, engine::core::Uuid)` across **7 structured open-world delta domains** (+ `Custom`).

### 3.1 `OWDS` v1 Binary Wire Format

```text
OWDS v1 Open-World Sparse Delta Archive Layout (Strictly Little-Endian)
====================================================================================================
1. Archive Header — 64 Bytes (offset 0x0000 .. 0x003F)
Byte Offset   0               4               8               12              16
            +---------------+-------+---+---+---------------+---------------+
0x0000 (0)  | magic ("OWDS")|fmtVer |cod| 0 | schemaVersion |   cellCount   |
            |  0x5344574F   |  (1)  |ec |   |    (uint32)   |    (uint32)   |
            +---------------+-------+---+---+---------------+---------------+
0x0010 (16) |     schemaFingerprint (u64)   |        worldSeed (u64)        |
            +-------------------------------+-------------------------------+
0x0020 (32) |      storeRevision (u64)      |      totalEntities (u64)      |
            +-------------------------------+-------------------------------+
0x0030 (48) |    totalUncompressed (u64)    | dirOffset(64) | headerCrc32   | <-- [0..60) CRC32
            +-------------------------------+---------------+---------------+

2. Per-Cell Directory Entry — 64 Bytes x cellCount (sorted deterministically by WorldCellCoord x,y,z)
Byte Offset   0               4               8               12              16
            +---------------+---------------+---------------+---------------+
0x0000 (0)  |  coord.x(i32) |  coord.y(i32) |  coord.z(i32) |  entityCount  |
            +---------------+---------------+---------------+---------------+
0x0010 (16) |                  baselineCoreUuid (16 Bytes)                  |
            +-------------------------------+-------------------------------+
0x0020 (32) |     baselineDigest (u64)      |     payloadOffset (u64)       |
            +---------------+---------------+---------------+---------------+
0x0030 (48) | codec[31:30]  |uncompressedB  |  storedCrc32  |uncompressedCrc|
            | | compB[29:0] |    (uint32)   |    (uint32)   |    (uint32)   |
            +---------------+---------------+---------------+---------------+

3. Per-Cell Decompressed Body (deterministically sorted by 128-bit Entity UUID):
   [ varint64 entityCount ]
   Repeat entityCount times:
     [ 16 B entityUuid ][ 1 B DeltaDomain ][ 1 B entityFlags ][ varint64 bagByteLen ]
     [ TaggedFieldBag (bagByteLen bytes):
         [ varint64 fieldCount ]
         Repeat fieldCount times (sorted ascending by fieldId):
           [ u16 fieldId ][ u8 wireType ][ varint64 payloadLen ][ uint8_t payload[payloadLen] ]
     ]
====================================================================================================
```

> **Per-Cell Adaptive Codec Bit-Packing (`dir[48..51]`):** Bits `[31:30]` store the per-cell `actualCodec` (`0 = None`, `1 = Lz4`, `2 = Lzfse`), and bits `[29:0]` store `compressedBytes` (hard ceiling `0x3FFFFFFF` = 1 GiB − 1 per cell). If Apple `<compression.h>` returns `written == 0` or `written >= src.size()`, `compressBuffer()` transparently falls back to `DeltaCompressionCodec::None` for that cell so incompressible cells never bloat!

### 3.2 Seven Open-World Delta Domains, Flags & Baseline Pruning

| `DeltaDomain` (`uint8_t`) | Value | Example Persisted World State |
|---|---:|---|
| `Destruction` | `0` | Structural breach masks, fractured cells/bonds |
| `ContainerLoot` | `1` | Opened chests, picked-up items (often via `kEntityFlagRemovedFromBaseline` tombstones) |
| `MechanismDoor` | `2` | Unlocked gates, bridge levers, puzzle states |
| `TerrainCarve` | `3` | Persistent crater / excavation offsets |
| `SocialMemory` | `4` | NPC trust / witness / faction reputation scores |
| `Weathering` | `5` | Persistent wetness, frost, scorch, rust accumulation |
| `ALifePopulation` | `6` | Off-screen NPC health, migration, squad attrition |
| `Custom` | `7` | Game-specific custom entity delta records |

- **Entity Flags:** `kEntityFlagRemovedFromBaseline = 1 << 0` (tombstone clearing all fields on `markEntityRemovedFromBaseline`), `kEntityFlagSpawnedDynamic = 1 << 1` (runtime-spawned entity absent from cooked baseline).
- **Automatic Baseline-Reversion Pruning (`recordFieldDelta`, lines `1064-1083`):** When `baselineBytes` is provided and equals `newBytes` byte-for-byte, `recordFieldDelta()` **erases** `fieldId` from the entity's `TaggedFieldBag` (and erases the entire entity record if `rec->empty()`), preventing save bloat when doors close or wetness dries back to baseline!

### 3.3 Copy-on-Write (`0.17 µs`) Main-Thread Auto-Save Lifecycle & 18-Core Quick-Load

Each dirty cell is stored in `FlatHashMap<WorldCellCoord, std::shared_ptr<CellDeltaPage>, WorldCellCoordHash>` (using ARM64 `__crc32cd` coordinate hashing when `__ARM_FEATURE_CRC32` is available).

```mermaid
stateDiagram-v2
    [*] --> LiveIdle: Store populated (every CellDeltaPage use_count == 1)

    LiveIdle --> InPlaceMutate: recordFieldDelta() / upsertEntityDelta()
    InPlaceMutate --> LiveIdle: use_count() == 1 -> ZERO page copy!

    LiveIdle --> CowHandoff: beginAsyncAutoSave(journal, slot)
    CowHandoff --> AsyncInFlight: captureCowSnapshot() copies shared_ptr handles only (0.17 us M5 Max, use_count == 2)

    state AsyncInFlight {
        [*] --> ParallelCompress
        ParallelCompress --> JournalCommit: 18C allCoreTeam() LZ4/LZFSE + double CRC32
        JournalCommit --> ReleaseSnapshot: AtomicSaveJournal::commitSlot (F_FULLFSYNC)
        ReleaseSnapshot --> [*]: Snapshot destroyed (unmodified pages drop back to use_count == 1)
    }

    AsyncInFlight --> CowSplitCell: Main thread mutates Cell C while auto-save runs!
    CowSplitCell --> AsyncInFlight: ensureMutableCell(C) sees use_count > 1 -> clones ONLY Cell C! (Background snapshot stays 100% isolated)

    AsyncInFlight --> LiveIdle: future.get() returns AsyncAutoSaveResult
```

#### 18-Core Parallel Quick-Load & Baseline Rehydration Pipeline (`0.540 ms` M5 Max)

```mermaid
sequenceDiagram
    participant Game as Main Thread (Quick-Load / Fast Travel)
    participant Journal as AtomicSaveJournal
    participant Store as StreamingWorldDeltaStore
    participant Team as 18-Core allCoreTeam()
    participant World as Immutable CoreFile Cell Baselines

    Game->>Journal: loadWithRecovery("autosave0")
    Journal-->>Game: Verified OWDS bytes (CRC32 + HW SHA-256 + HMAC OK)
    Game->>Store: quickLoadArchive(bytes, &targetSchema, &migrationDag)
    Store->>Store: Parse 64 B OWDS Header + Header CRC32 + 64 B/cell Directory
    Store->>Team: parallelForDeterministic(cellCount = 64, parallelLoadThreads = 0 -> 18C)
    par Core 0 .. Core 17 (64 cells partitioned deterministically)
        Team->>Team: Verify storedCrc32 (Hybrid ARM64 CRC32)
        Team->>Team: Apple <compression.h> LZ4/LZFSE decompress (+1 sentinel byte)
        Team->>Team: Verify uncompressedCrc32
        Team->>Team: Decode TaggedFieldBag (skip unknown future fields / BFS migrate v1->vN / fill defaults)
    end
    Team-->>Store: DecodedCellSlot[0..63] (all errors checked)
    Store->>Store: Atomic swap cells_ = std::move(nextCells)
    Store-->>Game: QuickLoadReport (parallelDecodeMs, migratedEntities, unknownFieldsSkipped)
    Game->>Team: parallelForDeterministic(64 cells) applyCellDeltasToBaseline()
    Team->>World: Overlay 655 mutated entities onto 32,768 baseline entities (0.540 ms total!)
    World-->>Game: 100% Bit-Exact Open-World Restored (1T == 18T deterministic)
```

### 3.4 Self-Delimiting Field-Tagged Codec, Schema Fingerprinting & Shortest-Path BFS Migration DAG

| `FieldWireType` (`uint8_t`) | Value | Payload Encoding | Strict Decoder Helper (`field_value::`) |
|---|---:|---|---|
| `VarUint` | `0` | Unsigned LEB128 varint (1–10 bytes; 10th byte upper 7 bits must be 0) | `decodeU64()` (rejects `TrailingBytes`) |
| `VarSint` | `1` | ZigZag `(v << 1) ^ (v >> 63)` + LEB128 | `decodeI64()` |
| `Fixed32` | `2` | 4-byte little-endian (`uint32_t` or IEEE-754 `float`) | `decodeU32()`, `decodeFiniteF32()` (rejects `NaN`/`Inf` $\to$ `NonFiniteFloat`) |
| `Fixed64` | `3` | 8-byte little-endian (`uint64_t` or `double`) | `endian::loadLe64` |
| `Vec3F32` | `4` | 12-byte little-endian `3 × float` | `decodeFiniteVec3()` (rejects `NaN`/`Inf` $\to$ `NonFiniteFloat`) |
| `Bytes` | `5` | Arbitrary UTF-8 string or raw byte span | `decodeString()` / raw span |
| `Bool` | `6` | 1 byte (`0` or `1`; `> 1` fails with `WireTypeMismatch`) | `decodeBool()` |
| `Uuid128` | `7` | 16 raw UUID bytes | direct 16-byte copy |

- **64-bit Schema Fingerprint (`FieldSchema::fingerprint()`):** FNV-1a (`14695981039346656037ull`, prime `1099511628211ull`) over `version` and every sorted `(fieldId, wireType)` pair.
- **Forward Compatibility (`sourceVersion > targetSchema.version()`):** `SchemaMigrationDag::decodeCompatible()` passes predicate `targetSchema.hasField(fid)` into `TaggedFieldBag::decodeFrom()`. Because every field carries an explicit `varint byteLength`, an older engine skips unknown future `fieldId`s **even if the future engine introduced a brand-new `wireType` (e.g., `wireType = 42`)** without losing stream alignment (`FrontierPersistenceTest.cpp:580-608`).
- **Backward Compatibility (`sourceVersion < targetSchema.version()`):** When migrating upward, `decodeCompatible()` preserves legacy fields on decode so migrators can inspect them, executes **BFS shortest-path** over `SchemaMigrationDag` (e.g., selecting 2-hop `v1 -> v2 -> v4` over 3-hop `v1 -> v2 -> v3 -> v4`, deterministic tie-break via sorted edges), and runs `targetSchema.applyMissingDefaults()` to populate any omitted fields.

### 3.5 `DeltaStoreError` (21 Codes) & `StreamingWorldDeltaStoreConfig` Reference

**`DeltaStoreError` Enum:** `Ok`, `InvalidArgument`, `Truncated`, `TrailingBytes`, `InvalidMagic`, `UnsupportedFormatVersion`, `HeaderCrcMismatch`, `CellCrcMismatch`, `DecompressedCrcMismatch`, `CompressionFailed`, `DecompressionFailed`, `InvalidVarint`, `NonFiniteFloat`, `WireTypeMismatch`, `FieldCountExceeded`, `RecordTooLarge`, `CellLimitExceeded`, `MissingMigrationPath`, `MigrationFailed`, `JournalCommitFailed`.

**Config (`streaming_world_delta_store_config.json`, logical path `"Persistence/Frontier/StreamingWorldDeltaStore"`):**

| JSON Key | C++ Field | Type | Default | Valid Range | Semantics |
|---|---|---|---:|---|---|
| `schema_version` | *(checked)* | `uint32_t` | `1` | `1` | Strict schema check |
| `max_cells` | `maxCells` | `uint32_t` | `4096` | `[0, UINT32_MAX]` | Max dirty cells (`0` = unlimited) |
| `initial_cell_capacity` | `initialCellCapacity` | `uint32_t` | `64` | `[0, UINT32_MAX]` | Initial `FlatHashMap` reservation |
| `compression_codec` | `compressionCodec` | `string` | `"lz4"` | `"none" \| "lz4" \| "lzfse"` | Apple `<compression.h>` codec (auto-falls back to `none` if incompressible) |
| `parallel_load_threads` | `parallelLoadThreads` | `uint32_t` | `0` | `[0, UINT32_MAX]` | `0` = all cores via `allCoreTeam()` |
| `parallel_compress_threads` | `parallelCompressThreads` | `uint32_t` | `0` | `[0, UINT32_MAX]` | `0` = all cores via `allCoreTeam()` |
| `max_migration_hops` | `maxMigrationHops` | `uint32_t` | `32` | `[1, UINT32_MAX]` | Max BFS depth in `SchemaMigrationDag` |
| `max_fields_per_entity` | `maxFieldsPerEntity` | `uint32_t` | `128` | `[1, UINT32_MAX]` | Max tagged fields per entity (`FieldCountExceeded`) |
| `max_entity_record_bytes` | `maxEntityRecordBytes` | `uint32_t` | `65536` | `[16, UINT32_MAX]` | Max encoded `TaggedFieldBag` bytes (`RecordTooLarge`) |
| `cow_snapshot_budget_us` | `cowSnapshotBudgetUs` | `uint32_t` | `50` | `[1, UINT32_MAX]` | Main-thread CoW handoff budget (µs) |
| `quick_load_budget_ms` | `quickLoadBudgetMs` | `uint32_t` | `50` | `[1, UINT32_MAX]` | 18-core parallel quick-load budget (ms) |

---

## 4. `LongReplayDesyncBisector` — 1-Hour `< 500 KiB` Replay Archive (`ORLR` v1) & `O(log T)` `DesyncBisector`

Recording 1 full hour of 60 Hz gameplay (`216,000` ticks × 16-byte `ReplayInputFrame`) produces **3,456,000 bytes (`3,375 KiB`)** of raw inputs alone before keyframes. `LongReplayRecorder` / `LongReplayArchiveReader` ([LongReplayDesyncBisector.hpp](../../Persistence/Frontier/LongReplayDesyncBisector.hpp)) shrinks the entire lossless 1-hour archive + 60 periodic keyframes down to **`92.14 KiB` (`0.437 B/tick`)** on Apple M5 Max while supporting **`18 µs` random-access scrubbing** and **`<= 18`-probe automated per-subsystem desync bisection**.

### 4.1 `ORLR` v1 Wire Format & 6-Plane Planar RLE + Delta-Bitmask Input Codec

```text
ORLR v1 Long-Form Compressed Replay Archive Layout (Strictly Little-Endian)
====================================================================================================
1. Archive Header — 64 Bytes (offset 0x0000 .. 0x003F)
Byte Offset   0               4               8               12              16
            +---------------+-------+-------+---------------+---------------+
0x0000 (0)  | magic ("ORLR")|fmtVer |tickHz |  totalTicks   |  chunkTicks   |
            |  0x524C524F   |  (1)  | (60)  |  (e.g.216000) |  (e.g. 3600)  |
            +---------------+-------+-------+---------------+---------------+
0x0010 (16) |  chunkCount   | keyframeCount |        worldSeed (u64)        |
            +---------------+---------------+-------------------------------+
0x0020 (32) |        buildHash (u64)        |     chunkDirOffset (u64=64)   |
            +-------------------------------+-------------------------------+
0x0030 (48) |        kfDirOffset (u64)      |  codec (u32)  | headerCrc32   | <-- [0..60) CRC32
            +-------------------------------+---------------+---------------+

2. Input Chunk Directory — 40 Bytes x chunkCount (at chunkDirOffset)
Byte Offset   0               4               8               12              16
            +---------------+---------------+-------------------------------+
0x0000 (0)  |  startTick    |   tickCount   |      payloadOffset (u64)      |
            +---------------+---------------+---------------+---------------+
0x0010 (16) |codec[31:30] | |  planarBytes  |  storedCrc32  |uncompressedCrc|
            |compBytes[29:0]|    (uint32)   |    (uint32)   |    (uint32)   |
            +---------------+---------------+---------------+---------------+
0x0020 (32) |         reserved (u64 = 0)    |  (total = 40 Bytes)
            +-------------------------------+

3. Keyframe Directory — 32 Bytes x keyframeCount (at kfDirOffset, sorted by tick)
Byte Offset   0               4               8               12              16
            +---------------+---------------+-------------------------------+
0x0000 (0)  |     tick      |codec[31:30] | |      payloadOffset (u64)      |
            |    (uint32)   |compBytes[29:0]|                               |
            +---------------+---------------+---------------+---------------+
0x0010 (16) |       stateDigest (u64)       |uncompressedB  |  storedCrc32  |
            +-------------------------------+---------------+---------------+

4. Quantized ReplayInputFrame — 16 Bytes (trivially copyable)
   [ u32 actionMask ][ i16 moveX ][ i16 moveY ][ i16 lookX ][ i16 lookY ][ u8 trigL ][ u8 trigR ][ u16 flags ]

5. Planarized Input Chunk Body (prior to LZFSE/LZ4 compression):
   [ 16 B anchorPrev (inputs[startTick - 1], or zeroed for tick 0) ]
   [ varint tickCount ][ varint ctrlLen ][ varint rleExtLen ][ varint actLen ]
   [ varint movLen    ][ varint lokLen  ][ varint auxLen    ]
   [ Plane 0: ctrlPlane   -> 0x80|run (1..127), 0x80+ext (>127), or 7-bit change mask ]
   [ Plane 1: rleExtPlane -> varint64 run lengths > 127 ]
   [ Plane 2: actionPlane -> varint64 (cur.actionMask ^ prev.actionMask) ]
   [ Plane 3: movePlane   -> zigzag varint64 deltas for moveX, moveY ]
   [ Plane 4: lookPlane   -> zigzag varint64 deltas for lookX, lookY ]
   [ Plane 5: auxPlane    -> wrap uint8 (triggerL/R diffs) + varint64 (flags XOR) ]
====================================================================================================
```

#### Why Planarization Beats Interleaved Struct Compression
Grouping identical semantic signals into 6 homogeneous byte planes lets Apple LZFSE exploit long-range bit-level entropy separately per signal:
- Steady holds (listening, stealth crouch, linear sprint) collapse into 1 byte per up to 127 ticks in `ctrlPlane`.
- Smooth analog stick curves turn into tiny ZigZag varint deltas (`±1..2` bytes) clustered tightly inside `movePlane` and `lookPlane`.
- Every chunk embeds its own `16 B` `anchorPrev`, making every 1-minute chunk **100% independently seekable** — `LongReplayArchiveReader::scrubToTick(targetTick, ...)` binary-searches `keyframes_` via `std::upper_bound`, decodes **only that nearest prior keyframe** and **at most 1–2 input chunks**, and replays only `[kf.tick + 1 .. targetTick]` (`18 µs` on M5 Max!).
- `finalizeArchive()` compresses all `chunkCount + kfCount` jobs concurrently in one deterministic wave across all 18 cores (`allCoreTeam()`).

### 4.2 `O(log T)` Per-Subsystem CRC Desync Bisector (`DesyncBisector`)

Each simulation tick records a trivially copyable 32-byte `TickSubsystemDigest` into `SubsystemDigestTrace::recordTick(...)`:

```text
TickSubsystemDigest — 32 Bytes (static_assert sizeof == 32)
[ u32 tick ][ u32 physicsCrc ][ u32 aiCrc ][ u32 combatCrc ][ u32 weatherCrc ][ u32 economyCrc ][ u64 cumulativeDigest ]
```

Because `cumulativeDigest` mixes every tick's `(tick, physicsCrc, aiCrc, combatCrc, weatherCrc, economyCrc)` into a running 64-bit FNV-1a avalanche hash (`mixTickHash`), any 1-bit divergence at tick $k$ permanently alters `cumulativeDigest[t]` for **all** $t \ge k$ — **even if a transient glitch (e.g., a 1-tick Weather anomaly at tick `88,888`) re-converges on tick `88,889`!**

This monotonicity guarantees that exact half-open binary search on `[0, N]` (`DesyncBisector::bisectTraces`) resolves all $N + 1$ outcomes (first divergent tick `0 .. N-1`, or `N` = identical) in at most $\lceil \log_2(N + 1) \rceil$ probes:
- For a full 1-hour 60 Hz session ($N = 216{,}000$): $\lceil \log_2(216{,}001) \rceil = \mathbf{18\text{ probes}}$!
- Once `lo` converges on the exact first divergent tick, `reference[lo].diffMask(candidate[lo])` returns the exact 5-bit mask of all divergent subsystems and selects the primary `offendingSubsystem` in deterministic simulation pipeline order (`Physics -> Ai -> Combat -> Weather -> Economy`).

```mermaid
sequenceDiagram
    participant CI as CI / Engineer
    participant Bisect as DesyncBisector::bisectTraces()
    participant Ref as Reference Trace (216,000 ticks)
    participant Cand as Candidate Trace (1-bit Physics bug @ tick 142,857)

    CI->>Bisect: bisectTraces(refTrace, candTrace, maxProbes = 32)
    Note over Bisect: Initialize half-open interval [lo=0, hi=216000]
    Bisect->>Ref: Probe #1: mid = 108,000 -> cumulativeDigest MATCH
    Bisect->>Cand: (lo advances to 108,001)
    Bisect->>Ref: Probe #2: mid = 162,000 -> cumulativeDigest MISMATCH
    Bisect->>Cand: (hi shrinks to 162,000)
    Bisect->>Ref: Probe #3: mid = 135,000 -> MATCH (lo = 135,001)
    Bisect->>Ref: Probe #4: mid = 148,500 -> MISMATCH (hi = 148,500)
    Note over Bisect: ... Probes #5 .. #17 halve interval to width 1 ...
    Bisect->>Ref: Probe #18: mid = 142,857 -> MISMATCH (lo == hi == 142,857)
    Bisect->>Bisect: diffMask = Physics (bit 0) | Combat (bit 2, downstream cascade)
    Bisect->>Bisect: Primary offendingSubsystem = Physics (expectedCrc ^ actualCrc == 1)
    Bisect-->>CI: DesyncBisectReport (tick=142857, Physics, 18 probes, microseconds!)
```

### 4.3 `ReplayArchiveError` (20 Codes) & `LongReplayDesyncBisectorConfig` Reference

**`ReplayArchiveError` Enum:** `Ok`, `InvalidArgument`, `Truncated`, `TrailingBytes`, `InvalidMagic`, `UnsupportedFormatVersion`, `HeaderCrcMismatch`, `ChunkCrcMismatch`, `KeyframeCrcMismatch`, `DecompressionFailed`, `CompressionFailed`, `InvalidVarint`, `TickOutOfBounds`, `NoKeyframeAvailable`, `RestoreFailed`, `DigestMismatch`, `KeyframeTooLarge`, `EmptyTrace`, `TraceLengthMismatch`, `ProbeBudgetExceeded`.

**Config (`long_replay_desync_bisector_config.json`, logical path `"Persistence/Frontier/LongReplayDesyncBisector"`):**

| JSON Key | C++ Field | Type | Default | Valid Range | Semantics |
|---|---|---|---:|---|---|
| `schema_version` | *(checked)* | `uint32_t` | `1` | `1` | Strict schema check |
| `tick_rate_hz` | `tickRateHz` | `uint32_t` | `60` | `[1, 65535]` | Fixed simulation tick rate stamped in `ORLR` header |
| `input_chunk_ticks` | `inputChunkTicks` | `uint32_t` | `3600` (1 min) | `[1, UINT32_MAX]` | Ticks per independently seekable planar chunk |
| `keyframe_interval_ticks` | `keyframeIntervalTicks` | `uint32_t` | `3600` (1 min) | `[1, UINT32_MAX]` | Recommended periodic keyframe spacing |
| `compression_codec` | `compressionCodec` | `string` | `"lzfse"` | `"none" \| "lz4" \| "lzfse"` | Apple `<compression.h>` codec for chunks and keyframes |
| `parallel_compress_threads` | `parallelCompressThreads` | `uint32_t` | `0` | `[0, UINT32_MAX]` | `0` = all 18 cores via `allCoreTeam()` |
| `max_archive_bytes_budget` | `maxArchiveBytesBudget` | `uint64_t` | `512000` (500 KiB) | `[1, INT64_MAX]` | Target archive size budget checked by CI/callers |
| `max_keyframe_uncompressed_bytes` | `maxKeyframeUncompressedBytes` | `uint32_t` | `65536` | `[1, UINT32_MAX]` | Hard ceiling enforced in `recordKeyframe()` (`KeyframeTooLarge`) |
| `enable_subsystem_digests` | `enableSubsystemDigests` | `bool` | `true` | `true \| false` | Enables per-tick 5-subsystem digest recording |
| `bisector_max_probes` | `bisectorMaxProbes` | `uint32_t` | `32` | `[1, UINT32_MAX]` | Probe safety limit passed to `DesyncBisector::bisectTraces()` |

---

## 5. Chunked Binary Save Archives (`ORSV`) & Zero-Alloc Live `TimeScrubRing` (`SaveReplaySystem.hpp`)

While the `Frontier/` modules serve multi-gigabyte open worlds and hour-long archival replays, `engine::persistence` ([SaveReplaySystem.hpp](../../Persistence/SaveReplaySystem.hpp)) provides self-contained **chunked binary save archives (`ORSV`)**, compact **76-byte `DestructionSystem` bitmasks**, **greedy chained schema upgrades (`SchemaMigrationRegistry`)**, and a **zero-allocation live in-memory `TimeScrubRing`** for instant combat/kill-cam scrubbing and determinism verification.

### 5.1 `ORSV` Chunked Archive Wire Format & 76-Byte Destruction Bitmask

```text
ORSV Chunked Binary Save Archive Layout (Strictly Little-Endian)
====================================================================================================
1. SaveArchiveHeader — 64 Bytes (static_assert sizeof == 64)
Byte Offset   0               4               8               12              16
            +---------------+---------------+---------------+---------------+
0x0000 (0)  | magic ("ORSV")| schemaVersion |headerBytes(64)|  chunkCount   |
            |  0x5653524F   |    (uint32)   |    (uint32)   |    (uint32)   |
            +---------------+---------------+---------------+---------------+
0x0010 (16) |        worldSeed (u64)        |        buildHash (u64)        |
            +-------------------------------+-------------------------------+
0x0020 (32) |         simTick (u64)         |       payloadBytes (u64)      |
            +-------------------------------+-------------------------------+
0x0030 (48) |       stateDigest (u64)       |  flags (u32)  |  crc32 (u32)  | <-- Offset 60..63
            +-------------------------------+---------------+---------------+     IEEE-802.3 CRC32

2. SaveChunkHeader — 16 Bytes x chunkCount (each immediately followed by payload[byteSize])
Byte Offset   0               4               8               12              16
            +---------------+---------------+---------------+---------------+
0x0000 (0)  |  tag (FourCC) | chunkVersion  |   byteSize    |  chunkCrc32   |
            +---------------+---------------+---------------+---------------+
            FourCC Tags: 'WRLD' (WorldState), 'ENTD' (EntityDelta), 'DEST' (DestructionMask), 'RPLY'

3. DestructionSystem Bitmask Block ('DEST' payload) — Exact 80 Bytes (16 B hdr + 16 B cells + 48 B bonds)
Byte Offset   0               4               8               12              16
            +---------------+---------------+---------------+---------------+
0x0000 (0)  | structure.id  |   cellCount   |   bondCount   | breachAreaM2  |
            +---------------+---------------+---------------+---------------+
0x0010 (16) |       cellWords[0] (u64)      |       cellWords[1] (u64)      | <-- 128-bit intact cells
            +-------------------------------+-------------------------------+
0x0020 (32) |       bondWords[0] (u64)      |       bondWords[1] (u64)      | <-- 384-bit intact bonds
0x0030 (48) |       bondWords[2] (u64)      |       bondWords[3] (u64)      |     (6 x uint64_t = 48 B)
0x0040 (64) |       bondWords[4] (u64)      |       bondWords[5] (u64)      |
            +-------------------------------+-------------------------------+
====================================================================================================
```

> **Note on Destruction Block Size:** The inline comment at `SaveReplaySystem.hpp:723` notes `~76 B per structure!`, while the actual encoded payload emitted by `encodeDestructionBitmask()` (`lines 727-749`) is exactly **80 bytes** (`4 × 4 B` header + `2 × 8 B` cell bitmask + `6 × 8 B` bond bitmask). On restore, `applyDestructionBitmask()` verifies `id`, `cellCount`, `bondCount`, finite `currentBreachAreaM2`, and exact `rd.done()`, then rebuilds `cells[i].flags`, `intactCellMask`, `bonds[i].flags`, `intactBondMask`, and symmetric `liveAdjMask[a]/[b]` in one linear pass!

#### Delta-Only Entity Block (`'ENTD'`, `encodeEntityDelta` / `applyEntityDelta`)
- Leading `uint32_t opCount`, followed by `opCount` operations:
  - `[u8 op (1=Modify, 2=Remove)][u8 fieldMask][u32 persistentId]`
  - For `kDeltaOpModify`, conditionally appends only changed fields from `fieldMask`: `kDeltaFieldFlags (1<<0, u32)`, `kDeltaFieldPos (1<<1, 3×f32)`, `kDeltaFieldVel (1<<2, 3×f32)`, `kDeltaFieldHealth (1<<3, f32)`, `kDeltaFieldState (1<<4, u32)`.
  - `applyEntityDelta()` decodes all floats via `BinaryReader::readFiniteF32()` (rejecting `NaN`/`Inf` with `SaveError::NonFiniteFloat`) and rejects trailing garbage (`!rd.done()` $\to$ `SaveError::CorruptChunk`).

### 5.2 Binary Helpers, Chained Migrations & Zero-Alloc `TimeScrubRing`

| Component | Key API | Guarantees & Behavior |
|---|---|---|
| `BinaryWriter` / `FixedBinaryWriter` / `BinaryReader` | `writeU8..writeU64`, `writeI16..writeI64`, `writeF32/F64`, `writeUuid`, `writeString`; `readFiniteF32`, `readSlice` | Explicit little-endian serialization; `FixedBinaryWriter` writes into a caller-supplied `std::span<uint8_t>` with **0 heap allocations** for live keyframe capture |
| `SaveArchiveWriter` / `SaveArchiveReader` | `addChunk(tag, ver, payload)`, `finalize()`, `SaveArchiveReader::parseAndVerify(bytes)` | Zero-copy 3-span hardware CRC32 (`[0..60)`, zero word, `[64..N)`) + per-chunk CRC32 verification |
| `SchemaMigrationRegistry` | `registerMigrator(fromVer, toVer, fn)`, `migrateToVersion(rawArchive, targetVersion)` | Validates source CRC32 BEFORE upgrading; greedily selects highest valid step `curVer -> nextVer <= targetVersion`; re-verifies CRC32 and `schemaVersion == best->toVer` after EVERY hop (max 64 hops) |
| `TimeScrubRing` | `recordTick(frame, digest)`, `recordKeyframe(tick, stateBytes, digest)`, `scrubToTick(targetTick, restoreFn, stepFn, digestFn)`, `exportReplayArchive`, `importReplayArchive` | Pre-allocates power-of-two `inputRing` (`QuantizedInputFrame`, 16 B) + flat `keyframeArena` (`maxKeyframes × maxKeyframeBytes`) once at construction $\Rightarrow$ **0 heap allocations** during live recording AND scrubbing; proves `digestFn() == recordedDigest[targetTick]` bitwise on every scrub! |

- **`TimeScrubRing` Zero-Allocation Live Scrub Sequence (`scrubToTick`):**

```mermaid
sequenceDiagram
    participant Game as Gameplay / Kill-Cam Thread
    participant Ring as TimeScrubRing (Pre-Allocated Ring + 256 KiB Arena)
    participant Sim as Deterministic Simulation

    Note over Ring: Pre-allocated once at init -> 0 heap allocs during capture OR scrub!
    loop Every 60 Hz Tick
        Game->>Ring: recordTick(QuantizedInputFrame, sim.digest())
        opt Every Keyframe Interval
            Game->>Ring: recordKeyframe(tick, FixedBinaryWriter span, digest) [computes HW CRC32]
        end
    end

    Game->>Ring: scrubToTick(targetTick, restoreFn, stepFn, digestFn)
    Ring->>Ring: Validate targetSlot exists & find greatest valid keyframe kf.tick <= targetTick
    Ring->>Ring: Verify ALL intermediate input ticks [kf.tick + 1 .. targetTick] live in ring
    Ring->>Ring: Verify hardware CRC32(keyframeArena[bestKfSlot]) == km.crc32
    Ring->>Sim: restoreFn(kfSpan) -> restore simulation snapshot
    loop t = kf.tick + 1 .. targetTick
        Ring->>Sim: stepFn(inputRing[t & mask].frame)
    end
    Ring->>Sim: actual = digestFn()
    Ring->>Ring: Assert actual == targetSlot.stateDigest (else SaveError::DigestMismatch!)
    Ring-->>Game: ScrubReport (keyframeTick, targetTick, ticksReplayed, expectedDigest, actualDigest)
```

- **`TimeScrubRing` Exported `'RPLY'` Chunk Wire Layout (`exportReplayArchive` / `importReplayArchive`):**

```text
ORSV 'RPLY' Chunk Payload (Inside 64 B ORSV Header + 16 B SaveChunkHeader)
====================================================================================================
[ u32 validInputs ]
Repeat validInputs times (24 Bytes/entry):
  [ u32 tick ][ u32 actionMask ][ i16 moveX ][ i16 moveY ][ i16 lookX ][ i16 lookY ][ u64 stateDigest ]
[ u32 validKeyframes ]
Repeat validKeyframes times (16 + byteSize Bytes/entry):
  [ u32 tick ][ u32 byteSize ][ u64 stateDigest ][ uint8_t rawKeyframeBytes[byteSize] ]
====================================================================================================
```

### 5.3 `SaveError` (16 Codes) & `SaveReplaySystemConfig` Reference

**`SaveError` Enum:** `None (0)`, `Truncated (1)`, `InvalidMagic (2)`, `InvalidHeader (3)`, `ChecksumMismatch (4)`, `ChunkChecksumMismatch (5)`, `UnsupportedVersion (6)`, `MissingMigrator (7)`, `MigrationFailed (8)`, `CorruptChunk (9)`, `NonFiniteFloat (10)`, `BufferOverflow (11)`, `ReplayTickOutOfBounds (12)`, `NoKeyframeAvailable (13)`, `DigestMismatch (14)`, `RestoreFailed (15)`.

**Config (`save_replay_system_config.json`, logical path `"Persistence/SaveReplaySystem"`):**

| JSON Key | C++ Field | Type | Default | Valid Range | Semantics |
|---|---|---|---:|---|---|
| `schema_version` | *(checked)* | `uint32_t` | `1` | `1` | Strict schema check |
| `archive_schema_version` | `archiveSchemaVersion` | `uint32_t` | `1` | `[1, 1024]` | Default schema version stamped on `ORSV` archives |
| `max_migration_hops` | `maxMigrationHops` | `uint32_t` | `64` | `[1, 1024]` | Configured migration hop budget *(see Discrepancy #1 in Section 10)* |
| `input_ring_capacity_pow2` | `inputRingCapacityPow2` | `uint32_t` | `4096` | Power of 2 in `[16, 1048576]` | Ring slots in `TimeScrubRing` (~68 s @ 60 Hz) |
| `keyframe_capacity` | `keyframeCapacity` | `uint32_t` | `64` | `[2, 4096]` | Number of pre-allocated keyframe slots |
| `max_keyframe_bytes` | `maxKeyframeBytes` | `uint32_t` | `4096` | `[64, 16777216]` | Fixed stride per keyframe slot (`64 × 4096 = 256 KiB` arena) |
| `verify_checksum_on_load` | `verifyChecksumOnLoad` | `bool` | `true` | `true \| false` | Checksum verification flag *(see Discrepancy #1 in Section 10)* |

---

## 6. GGPO Rollback & Spatial Interest Sync (`Engine/Gameplay/DeterministicNetSync.hpp`)

> **Important Path Note:** `DeterministicNetSync.hpp` resides under **`OrraMetal/Engine/Gameplay/DeterministicNetSync.hpp`** (namespace `engine::netsync`, config `OrraMetal/Engine/Config/Gameplay/deterministic_net_sync_config.json`), NOT `Engine/Network/`.

`engine::netsync` delivers **zero-allocation per-tick multiplayer synchronization** combining bit-level delta quantization, GGPO-class rollback/resimulation, and starvation-free MTU-capped spatial interest management.

### 6.1 `BitWriter`, `BitReader` & 32-Bit Smallest-Three Quaternion Packing

`BitWriter` / `BitReader` pack arbitrary bit widths (`1..64` bits) LSB-first directly into a caller-owned `std::span<uint8_t>` with zero heap allocations:
- **Transactional Rewind (`mark()` / `rewind(Mark)`):** Captures `{bitPos, partialByte, overflowed}` so `InterestManager` can speculatively serialize an entity into an MTU buffer and cleanly roll back if it overflows `maxPacketBytes` without re-encoding earlier entities.
- **VarUint / ZigZag VarInt:** LEB128 unsigned (`writeVarUint`, max 10 bytes) and ZigZag signed (`(uv << 1) ^ (v < 0 ? ~0ull : 0ull)`).
- **Bounded Quantized Floats (`writeQuantizedFloat`, `bits` in `[1, 24]`):** Maps `[minVal, maxVal]` linearly to `[0, (1 << bits) - 1]` with `std::round` (clamping non-finite values safely to `minVal`).
  - Default `pos_bits = 18` over `[-100,000 cm, +100,000 cm]` (2 km range) $\Rightarrow$ $200{,}000 / 262{,}143 \approx \mathbf{0.763\text{ cm}}$ resolution per axis!
  - Default `vel_bits = 12` over `[-64 m/s, +64 m/s]` $\Rightarrow$ $128 / 4{,}095 \approx \mathbf{0.031\text{ m/s}}$ resolution per axis!
- **32-Bit Smallest-Three Quaternion (`writeSmallestThreeQuat`, default `bitsPerComp = 10`):**
  1. Normalizes quaternion $q = (x, y, z, w)$ (fallback `(0, 0, 0, 1)` if $\|q\|^2 \le 10^{-12}$).
  2. Finds largest-magnitude component index `maxIdx` $\in \{0, 1, 2, 3\}$ and canonicalizes its sign to positive (`sign = c[maxIdx] < 0 ? -1 : +1`) so every remaining component is guaranteed to lie inside $[-1/\sqrt{2},\; +1/\sqrt{2}]$ (`kInvSqrt2 = 0.70710678118654752440f`).
  3. Writes `2 bits` (`maxIdx`) + `3 × 10 bits` (remaining components quantized over $[-1/\sqrt{2}, +1/\sqrt{2}]$) = **exact 32 bits** (4× smaller than uncompressed `simd_quatf` 128 bits) with **`< 0.0007 rad` (`< 0.04°`) max angular error**.
  4. `readSmallestThreeQuat()` reconstructs $c[\text{maxIdx}] = \sqrt{\max(0,\; 1 - \sum_{i \ne \text{maxIdx}} c_i^2)}$ and renormalizes.

### 6.2 `DeltaSnapshotCodec` Wire Bit Layout

| Dirty Bit (`DeltaFieldBit`) | Bit | Threshold (`QuantizationBounds`) | Encoded Bits (Default Config) |
|---|---:|---|---:|
| *(Header: `netId` + `dirtyMask`)* | always | — | `8..16` (varint `netId`) + `6` (`dirtyMask`) |
| `kDeltaFieldPos` | `1 << 0` | `length_sq(cur - base) > posDirtyEpsCm^2` (`0.5 cm`) | `3 × 18 = 54 bits` |
| `kDeltaFieldVel` | `1 << 1` | `length_sq(cur - base) > velDirtyEpsMps^2` (`0.02 m/s`) | `3 × 12 = 36 bits` |
| `kDeltaFieldRot` | `1 << 2` | `abs(dot(cur.rot, base.rot)) < rotDirtyDotThreshold` (`0.9999`) | `2 + 3 × 10 = 32 bits` |
| `kDeltaFieldAnim` | `1 << 3` | `cur.animState != base.animState` | `8..24 bits` (varint) |
| `kDeltaFieldHealth` | `1 << 4` | `cur.healthQ != base.healthQ` | `16 bits` |
| `kDeltaFieldTags` | `1 << 5` | `cur.tagBits != base.tagBits` | `32 bits` |
| **Full Dirty Entity (`kDeltaFieldAll`)** | `0x3F` | First send (`!hasBaseline`) or all changed | **~24–26 bytes** (vs. 52+ B raw struct) |
| **Position + Rotation Only** | `0x05` | Typical steady locomotion tick | **~13 bytes** |

### 6.3 GGPO-Class `RollbackSession<State, Input, MaxPeers=4, HistorySize=128>`

`RollbackSession` stores fixed power-of-two arrays (`stateHistory[HistorySize]`, `digestHistory[HistorySize]`, `peerInputs[MaxPeers][HistorySize]`) completely inline — **zero heap allocations** after construction!

- **Startup Delay Seeding (`seedStartupDelayInputs`):** Pre-confirms neutral `Input{}` for ticks `[0 .. inputDelayFrames]` across all peers so initial frames run cleanly with zero false mispredictions.
- **Repeat-Last Remote Input Prediction (`predictInputFor`):** Scans backward up to `HistorySize - 1` ticks for the newest confirmed input from `peerId` (fallback `Input{}`).
- **Redundant UDP Bundles (`RedundantInputPacket<Input, MaxBundle=8>`):** `buildLocalRedundantPacket<8>(latestTargetTick)` bundles up to 8 most recent confirmed local inputs into every outgoing datagram; `receiveRedundantPacket(pkt)` ignores duplicates (`slot.tick == tick && slot.isConfirmed`) and flags `earliestMispredictTick = min(earliestMispredictTick, tick)` whenever an already-simulated tick's `predicted` differs from `confirmedInput`.

```mermaid
stateDiagram-v2
    [*] --> Initialized: initialize(cfg, initialState, digestFn)
    Initialized --> ReadyForTick: Seed [0..inputDelayFrames] neutral confirmed inputs

    ReadyForTick --> IngestRemote: receiveRemoteInput() / receiveRedundantPacket()
    IngestRemote --> ReadyForTick: Already confirmed (dup) or tick > currentTick or predicted == confirmed
    IngestRemote --> MispredictPending: tick <= currentTick AND predicted != confirmed (update earliestMispredictTick)

    MispredictPending --> CheckRollbackWindow: advanceTick() or flushPendingRollback()
    CheckRollbackWindow --> ErrorExceeded: depth > maxRollbackFrames or depth >= HistorySize -> RollbackWindowExceeded
    CheckRollbackWindow --> Resimulating: Restore liveState = stateHistory[earliestMispredictTick - 1]
    Resimulating --> StepNextTick: Resimulate [earliestMispredictTick .. currentTick] updating stateHistory & digestHistory

    ReadyForTick --> StepNextTick: advanceTick(localRawInput, stepFn, digestFn) [no misprediction]
    StepNextTick --> ReadyForTick: Schedule local input at nextTick + inputDelayFrames -> step nextTick -> RollbackStepReceipt
```

### 6.4 Starvation-Free Bandwidth-Capped `InterestManager`

`InterestManager::buildBudgetedPacket(tick, observer, maxPacketBytes, outBuffer, bounds)` strictly bounds every outgoing UDP snapshot to `min(maxPacketBytes, outBuffer.size())` bytes with zero entity starvation:

1. **Distance Culling:** Skips entities with `dist(posCm, eyePosCm) > observer.maxRelevancyDistCm + boundRadiusCm` (`++report.entitiesCulled`).
2. **Frustum & Dirty Scoring:** Computes 6-plane `sphereInFrustum()` test (`dot(pl.xyz, center) + pl.w >= -radius`), `dirty = hasBaseline ? computeDirtyMask(...) : kDeltaFieldAll`, and accumulates priority monotonically across ticks:
   $$\text{accumulatedPriority} \mathrel{+}= \text{basePriority} \cdot \frac{1}{1 + 0.002 \cdot \text{dist}} \cdot \text{frustumMul} \cdot \text{dirtyMul}$$
   where `frustumMul = inFrustum ? observer.frustumBoost : 0.35f` and `dirtyMul = (dirty != 0) ? observer.dirtyBoost : 0.1f`.
3. **Deterministic Priority Sort:** Sorts dirty candidates descending by `priority`, tie-breaking deterministically by ascending `netId`.
4. **Transactional MTU Packing (16-Bit Fixed Header):** Reserves bytes `[0..1]` for little-endian `uint16_t entityCount`, iterates sorted candidates using `BitWriter::mark()` / `rewind()`, resets `accumulatedPriority = 0` ONLY for included entities (deferred entities keep accumulating priority every tick until they inevitably rise to the top — guaranteeing **zero starvation**!), and patches the actual `entitiesIncluded` count into bytes `[0..1]`.

- **Budgeted Packet Exact Bit/Byte Wire Layout (`buildBudgetedPacket` / `decodeBudgetedPacket`):**

```text
InterestManager Budgeted UDP Packet Layout (Strictly <= min(maxPacketBytes, outBuffer.size()))
====================================================================================================
Byte 0..1 (16 bits, LE):  uint16_t entityCount (patched in-place after greedy packing finishes)
Bit 16 .. N (LSB-first packed stream, repeat entityCount times):
  [ varuint netId (8..80 bits) ][ 6-bit dirtyMask ]
  if (dirtyMask & 0x01): [ posBits x 3  (default 54 bits: x, y, z in [posMinCm, posMaxCm])  ]
  if (dirtyMask & 0x02): [ velBits x 3  (default 36 bits: vx, vy, vz in [velMinMps, max])   ]
  if (dirtyMask & 0x04): [ 2-bit maxIdx + quatCompBits x 3 (default 32 bits smallest-3 quat)]
  if (dirtyMask & 0x08): [ varuint animState (8..24 bits)                                   ]
  if (dirtyMask & 0x10): [ 16-bit healthQ                                                   ]
  if (dirtyMask & 0x20): [ 32-bit tagBits                                                   ]
Trailing 0..7 padding bits zeroed in final byte -> bytesWritten = (bitPos + 7) >> 3
====================================================================================================
```

### 6.5 `NetSyncError` (8 Codes) & `DeterministicNetSyncConfig` Reference

**`NetSyncError` Enum:** `BufferOverflow`, `BufferUnderflow`, `InvalidBitCount`, `MalformedVarint`, `InvalidConfig`, `InvalidPeer`, `RollbackWindowExceeded`, `TickOutOfHistoryWindow`.

**Config (`deterministic_net_sync_config.json`, logical path `"Gameplay/DeterministicNetSync"`):**

| Section / JSON Key | C++ Field | Type | Default | Valid Range | Semantics |
|---|---|---|---:|---|---|
| `quantization.pos_min_cm` / `pos_max_cm` | `quantization.posMinCm` / `posMaxCm` | `float` | `-100000.0` / `100000.0` | `[-1e7, 0]` / `[0, 1e7]` (`max > min`) | Position quantization bounds (cm) |
| `quantization.pos_bits` | `quantization.posBits` | `uint32_t` | `18` | `[8, 24]` | Bits per position axis (`~0.76 cm` @ 2 km) |
| `quantization.vel_min_mps` / `vel_max_mps` | `quantization.velMinMps` / `velMaxMps` | `float` | `-64.0` / `64.0` | `[-10000, 0]` / `[0, 10000]` (`max > min`) | Velocity quantization bounds (m/s) |
| `quantization.vel_bits` | `quantization.velBits` | `uint32_t` | `12` | `[6, 24]` | Bits per velocity axis |
| `quantization.quat_comp_bits` | `quantization.quatCompBits` | `uint32_t` | `10` | `[4, 16]` | Bits per smallest-3 quat component (`32 bits` total) |
| `quantization.pos_dirty_eps_cm` | `quantization.posDirtyEpsCm` | `float` | `0.5` | `[0.0001, 1000.0]` | Position dirty threshold (cm) |
| `quantization.vel_dirty_eps_mps` | `quantization.velDirtyEpsMps` | `float` | `0.02` | `[0.0001, 100.0]` | Velocity dirty threshold (m/s) |
| `quantization.rot_dirty_dot_threshold` | `quantization.rotDirtyDotThreshold` | `float` | `0.9999` | `[0.9, 1.0]` | `|dot(qCur, qBase)|` dirty threshold |
| `rollback.peer_count` | `rollback.peerCount` | `uint32_t` | `2` | `[1, 16]` | Session peer count *(must be `<= MaxPeers` template arg)* |
| `rollback.local_peer_id` | `rollback.localPeerId` | `uint32_t` | `0` | `[0, peer_count - 1]` | Local peer index |
| `rollback.input_delay_frames` | `rollback.inputDelayFrames` | `uint32_t` | `2` | `[0, 32]` | Fixed local input delay frames |
| `rollback.max_rollback_frames` | `rollback.maxRollbackFrames` | `uint32_t` | `16` | `[1, 120]` | Max rollback depth (`delay + maxRollback + 4 < HistorySize`) |
| `interest.max_relevancy_dist_cm` | `maxRelevancyDistCm` | `float` | `15000.0` | `[100.0, 1000000.0]` | Relevancy cull radius (150 m default) |
| `interest.frustum_boost` | `frustumBoost` | `float` | `3.0` | `[1.0, 100.0]` | In-frustum priority multiplier (outside uses `0.35`) |
| `interest.dirty_boost` | `dirtyBoost` | `float` | `4.0` | `[1.0, 100.0]` | Dirty-entity priority multiplier (clean uses `0.1`) |
| `interest.use_frustum` | `useFrustum` | `bool` | `true` | `true \| false` | Enable 6-plane frustum priority weighting |
| `interest.initial_tracked_entities` | `initialTrackedEntities` | `size_t` | `256` | `[16, 65536]` | Initial `InterestManager` reservation |

---

## 7. Save Corruption & Replay Desync Recovery Decision Tree + Apple M5 Max Roofline Scorecard

### 7.1 Save Corruption & Replay Desync Recovery Decision Tree

```mermaid
flowchart TD
    INC["Failure Detected (Save Load / Replay Scrub / Multiplayer Desync)"] --> KIND{"Which Subsystem Reported Failure?"}

    KIND -- "AtomicSaveJournal (ORSJ)" --> J1{"loadWithRecovery() result?"}
    J1 -- "Ok + recoveredFromBackup == true" --> J_REC["Inspect RecoveryReport.primaryError (Truncated / PayloadCrcMismatch / HmacMismatch) -> log telemetry -> next commitSlot() replaces corrupt .sav safely"]
    J1 -- "HmacMissing / HmacMismatch across all slots" --> J_KEY["Verify 32-byte authKey derivation matches studio/profile key; check allow_legacy_unauthenticated for pre-HMAC dev saves"]
    J1 -- "AllSlotsCorrupted" --> J_ALL["Inspect RecoveryReport.diagnostics[] per slot (.sav, .bak0..K-1) -> surface explicit UI recovery prompt; NEVER load unverified bytes"]
    J1 -- "FileNotFound" --> J_NEW["Fresh profile / empty slot -> initialize clean world state"]

    KIND -- "StreamingWorldDeltaStore (OWDS)" --> D1{"DeltaStoreError code?"}
    D1 -- "MissingMigrationPath / MigrationFailed" --> D_MIG["Register missing version edge in SchemaMigrationDag or increase max_migration_hops; verify FieldSchema version matches target"]
    D1 -- "CellCrcMismatch / DecompressedCrcMismatch" --> D_CRC["Outer ORSJ verified? If yes, archive was corrupted prior to sealing -> roll back to .bak0"]
    D1 -- "NonFiniteFloat / WireTypeMismatch / RecordTooLarge" --> D_FLD["Audit fieldId producer for NaN/Inf or oversized blob; raise max_entity_record_bytes / max_fields_per_entity if valid"]

    KIND -- "Replay / Multiplayer Desync" --> R1{"Single-player / CI replay or Live GGPO?"}
    R1 -- "Replay Desync" --> R_BISECT["Collect 5-subsystem SubsystemDigestTrace on Ref & Cand -> run DesyncBisector::bisectTraces() (<= 18 probes for 216,000 ticks)"]
    R_BISECT --> R_PIN["Read firstDivergentTick + offendingSubsystem (Physics/Ai/Combat/Weather/Economy) -> scrubToTick(firstDivergentTick - 1) -> step 1 tick under debugger"]
    R1 -- "GGPO RollbackWindowExceeded" --> R_NET["Check RTT spikes / packet loss -> increase RedundantInputPacket MaxBundle or inputDelayFrames / maxRollbackFrames + HistorySize"]
```

### 7.2 Verified Apple M5 Max Roofline Scorecard (`FrontierPersistenceTest.cpp`)

All figures below reflect the verified Apple Silicon M5 Max (18 CPU cores, 128 GiB UMA, NVMe SSD) benchmark suite in [FrontierPersistenceTest.cpp](../../../tests/FrontierPersistenceTest.cpp) alongside the UE 5.9 (`USaveGame` / `UDemoNetDriver`) baselines documented in `FrontierPersistenceTest.cpp:1311-1315`:

| Metric / Workload | OrraMetal Verified M5 Max Result | Target Budget / UE 5.9 Baseline | Gain / Margin |
|---|---:|---:|---|
| **Hybrid ARM64 CRC32 Throughput** (`fastCrc32`, 1 MiB) | **`99.6 GB/s`** | — | Hardware PMULL+EOR3+4-way `__crc32d` |
| **ARMv8 HW SHA-256 Throughput** (`vsha256hq_u32`, 1 MiB) | **`3.26 GB/s`** | Portable SW SHA-256 | Hardware Crypto FIPS 180-4 & RFC 4231 HMAC |
| **Main-Thread CoW Auto-Save Handoff** (64 cells, 32,768 entities) | **`0.17 µs`** | `< 50 µs` budget | **`294×`** under budget (`0.00 ms` main-thread hitch) |
| **18-Core Parallel Quick-Load + 32,768-Entity Rehydration** | **`0.540 ms`** | `< 50 ms` budget | **`92.6×`** under budget (100% bit-exact `1T == 18T`) |
| **64-Cell Open-World Save Disk Footprint** (2% mutated, LZ4) | **`< 160 KiB`** (`> 100×` smaller) | `16.0 MiB` UE 5.9 `USaveGame` (`8.0 MiB` raw dump) | **`> 100×`** smaller disk; **`>= 20×`** smaller RAM vs `48 MiB` UE 5.9 |
| **1-Hour (216,000-Tick @ 60 Hz) Lossless Replay Archive** (LZFSE) | **`92.14 KiB`** (`0.437 B/tick`) | `< 500 KiB` budget / `64.0 MiB` UE 5.9 `UDemoNetDriver` (`3,375 KiB` raw) | **`711×`** smaller than UE 5.9; **`36.6×`** smaller than raw inputs |
| **1-Hour Replay Random-Access Scrubbing** (`scrubToTick`) | **`18 µs`** (`<= 1` chunk decoded) | Interactive `< 16.6 ms` frame | Sub-20-microsecond instant seek across full hour |
| **Per-Subsystem Desync Bisector** (216,000 ticks, 5 subsystems) | **`<= 18` probes** (exact $\lceil\log_2(216{,}001)\rceil$) | Linear scan `216,000` ticks | **`12,000×`** fewer probes; catches transient glitches too |

```mermaid
xychart-beta
    title "Apple M5 Max Integrity Throughput (GB/s)"
    x-axis ["Hybrid ARM64 CRC32", "ARMv8 HW SHA-256"]
    y-axis "Throughput (GB/s)" 0 --> 110
    bar [99.6, 3.26]
```

```mermaid
xychart-beta
    title "1-Hour 60 Hz Replay Archive Footprint (KiB, Lower Is Better)"
    x-axis ["UE 5.9 UDemoNetDriver (64 MiB)", "Raw 16B Inputs (3,375 KiB)", "OrraMetal Budget (500 KiB)", "OrraMetal ORLR LZFSE (92.14 KiB)"]
    y-axis "Archive Size (KiB)" 0 --> 66000
    bar [65536, 3375, 500, 92.14]
```

### 7.3 `FrontierPersistenceTest.cpp` Six-Phase Verification, Cryptographic Vectors & Fault-Injection Matrix

[OrraMetal/tests/FrontierPersistenceTest.cpp](../../../tests/FrontierPersistenceTest.cpp) proves every durability, migration, CoW isolation, and bisection claim against real APFS/NVMe storage and official cryptographic test vectors:

| Phase | Suite Function | Exact Proofs & Negative Controls Verified |
|---|---|---|
| **Phase 0** | `testStrictConfigs()` | Loads all 3 `Frontier/` mirrored JSON configs; asserts strict unknown-key rejection (`typo_key`), invalid codec rejection (`"brotli_invalid"` $\to$ `ConfigErrorCode::RangeViolation`), and **upward capacity extensibility** (`backup_ring_count=64`, `max_payload_bytes=2 GiB`, `max_cells=1,000,000`, `max_fields_per_entity=16,384`, `tick_rate_hz=1000`, `bisector_max_probes=128`). |
| **Phase 1A–1B** | `testAtomicSaveJournal()` | Verifies **both** ARMv8 HW `Sha256` and portable SW `Sha256` bit-identical against official **NIST FIPS 180-4** vectors (`""` $\to$ `e3b0c442...`, `"abc"` $\to$ `ba7816bf...`, `"abcdbcdecdef..."` $\to$ `248d6a61...`) and official **RFC 4231 HMAC-SHA256** Test Case 1 (`0x0b` × 20 / `"Hi There"` $\to$ `b0344c61...`) & Test Case 2 (`"Jefe"` / `"what do ya want for nothing?"` $\to$ `5bdcc146...`). |
| **Phase 1C–1E** | `testAtomicSaveJournal()` | Benchmarks 1 MiB Hybrid CRC32 (`99.6 GB/s`), HW vs SW SHA-256 (`3.26 GB/s`), and HMAC; executes real NVMe `F_FULLFSYNC` 3-generation commits (`Gen 1..3`) and injects **4 real fault negative controls**: (1) mid-write `::ftruncate(.sav, 1024)` $\to$ recovers Gen 2 from `.bak0` with `primaryError=Truncated` AND proves committing over corrupt `.sav` does **not** rotate over healthy `.bak0`; (2) single-bit flip `^= 0x01` $\to$ recovers Gen 2 with `PayloadCrcMismatch`; (3) full **HMAC forgery attack** (attacker edits byte + recomputes valid `payloadCrc32`, `headerCrc32`, AND `payloadSha256`!) $\to$ caught with `HmacMismatch` and recovers Gen 2; (4) truncates `.bak0` $\to$ falls back to `.bak1` (Gen 1), then truncates `.bak1` $\to$ fails loudly with `AllSlotsCorrupted`. |
| **Phase 2** | `testSchemaCompatibilityAndMigration()` | Builds `FieldSchema` v3 + `SchemaMigrationDag` (`v1->v2`, `v2->v3`, `v3->v4`, shortcut `v2->v4`). Proves: BFS selects shortest 2-hop `{1, 2, 4}`; backward `v1 -> v3` converts `legacyPosCm` (field 2) to `posMeters` (field 4), derives `doorOpen` (field 5) from bit 2 of flags, fills 2 defaults (`socialTrust=0.5`, `wetness=0.0`); forward `v4 -> v3` cleanly skips 3 unknown future fields including **unknown `wireType = 42`** with zero corruption; rejects `NaN` (`NonFiniteFloat`), truncation (`Truncated`), and missing path (`MissingMigrationPath`). |
| **Phase 3** | `testOpenWorldStreamingDeltaStore()` | Synthesizes **64 cells × 512 entities = 32,768 entities** (256 B/entity = `8.0 MiB` raw dump), mutating ~2% (~655 entities) across all **7 open-world `DeltaDomain`s**. Proves: baseline-reversion automatic pruning; CoW handoff `< 50 µs` (`0.17 µs` p50); **concurrent post-handoff live mutation CoW isolation** (live `store` retains post-handoff mutation while background `beginAsyncAutoSave` snapshot strictly excludes it); LZ4 archive `> 100×` smaller than full world; 18-core quick-load + 32,768-entity rehydration `< 50 ms` (`0.540 ms`) and **100% bit-exact** (`1T == 18T == liveWorld`). |
| **Phase 4** | `testLongReplayAndDesyncBisector()` | Generates realistic **1-hour (216,000-tick @ 60 Hz)** 6-activity-phase gameplay stream (exploration, listening pause, combat bursts, parkour vaults, stealth crouch, map inspection) + 60 periodic 512 B keyframes. Proves: LZFSE archive `< 500 KiB` (`92.14 KiB`); 100% lossless input decode across all 216,000 ticks; instant random-access scrub to ticks `{0, 18720, 85500, 142857, 215999}` decoding `<= 1` chunk (`18 µs`); **4 `DesyncBisector` proofs** all finishing in **`<= 18` probes**: (1) identical traces (`diverged=false`), (2) 1-bit `Physics` bug at tick `142,857` cascading into `Combat` (pinpoints primary `Physics`, `XOR == 1`), (3) **transient single-tick `Weather` glitch at tick `88,888`** that re-converges on tick `88,889` (pinpointed via monotonic `cumulativeDigest`!), (4) boundary ticks `0` (`Ai`) and `215,999` (`Economy`). |
| **Phase 5** | `printScorecard()` | Asserts hard engineering gates vs UE 5.9 (`USaveGame` 16 MiB disk / 48 MiB RAM; `UDemoNetDriver` 64 MiB disk / 24 MiB RAM): `saveDiskRatio >= 100×`, `saveRamRatio >= 20×`, `replayDiskRatio >= 100×`, `replayRamRatio >= 20×`. |

---

## 8. Production C++20 Integration Recipes

### Recipe 1: End-to-End Zero-Hitch Open-World Auto-Save + Crash-Safe Recovery + BFS v1 $\to$ v3 Migration

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"
#include "Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp"

#include <cstdio>
#include <string_view>

bool runOpenWorldSaveAndMigratedQuickLoad(
    engine::core::ConfigRegistry& configs,
    const std::filesystem::path& saveDir,
    std::string_view authSecret,
    uint64_t worldSeed )
{
    using namespace engine::persistence::frontier;

    const auto& journalCfg = *AtomicSaveJournalConfig::loadDefaultConfig( configs ).value();
    const auto& deltaCfg   = *StreamingWorldDeltaStoreConfig::loadDefaultConfig( configs ).value();

    // 1. Initialize authenticated NVMe F_FULLFSYNC save journal (arbitrary-length key -> SHA-256 derived 32 B).
    const std::span<const uint8_t> keySpan(
        reinterpret_cast<const uint8_t*>( authSecret.data() ), authSecret.size() );
    AtomicSaveJournal journal( saveDir, journalCfg, keySpan );

    // 2. Record sparse v1 open-world deltas over immutable cooked CoreFile baselines.
    StreamingWorldDeltaStore liveStore( deltaCfg, /*schemaVersion=*/1u, /*fingerprint=*/0u, worldSeed );
    const WorldCellCoord yardCell{ 0, 0, 0 };
    const engine::core::Uuid gateUuid = /* deterministic CoreFile entity UUID */ {};
    liveStore.recordFieldDelta(
        yardCell, gateUuid, DeltaDomain::MechanismDoor,
        /*fieldId=*/2u, FieldWireType::Vec3F32,
        field_value::encodeVec3( 1250.f, -400.f, 325.f ) );

    // 3. Zero-hitch async auto-save: main thread spends ~0.17 us capturing shared_ptr CoW handles!
    double mainThreadHandoffUs = 0.0;
    auto saveFuture = liveStore.beginAsyncAutoSave( journal, "autosave_yard", &mainThreadHandoffUs );

    // Gameplay continues immediately at 60 fps; mutating yardCell triggers per-cell CoW isolation!
    auto autoSaveRes = saveFuture.get();
    if ( !autoSaveRes )
        return false;

    // 4. Define v3 schema & shortest-path BFS DAG (v1 -> v2 -> v3) for upgraded engine patch.
    FieldSchema schemaV3( 3u );
    schemaV3.defineField( 4u, FieldWireType::Vec3F32, field_value::encodeVec3( 0.f, 0.f, 0.f ) )
            .defineField( 6u, FieldWireType::Fixed32, field_value::encodeF32( 0.5f ) ); // default socialTrust

    SchemaMigrationDag dag;
    dag.registerEdge( 1u, 2u, []( const TaggedFieldBag& in ) -> engine::fx::Result<TaggedFieldBag, DeltaStoreError> {
        TaggedFieldBag out = in;
        if ( const auto* cmField = out.find( 2u ) ) {
            auto v = field_value::decodeFiniteVec3( cmField->payload );
            if ( !v ) return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::failure( v.error() );
            out.setVec3( 4u, v.value()[0] * 0.01f, v.value()[1] * 0.01f, v.value()[2] * 0.01f );
            (void)out.erase( 2u );
        }
        return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::success( std::move( out ) );
    } );
    dag.registerEdge( 2u, 3u, []( const TaggedFieldBag& in ) {
        return engine::fx::Result<TaggedFieldBag, DeltaStoreError>::success( in );
    } );

    // 5. Crash-safe load (auto-recovers from .bak0/.bak1 if .sav corrupted) + 18-core parallel quick-load!
    auto recovered = journal.loadWithRecovery( "autosave_yard" );
    if ( !recovered )
        return false;

    StreamingWorldDeltaStore restoredStore( deltaCfg );
    auto qlRes = restoredStore.quickLoadArchive(
        recovered.value().payload, &schemaV3, &dag, /*fillMissingDefaults=*/true );
    return bool( qlRes );
}
```

### Recipe 2: 1-Hour Deterministic Replay Recording + Random-Access Scrub + 18-Probe `DesyncBisector`

```cpp
#include "Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp"

#include <cstdio>

template <class Sim>
bool verifyHourLongDeterminismAndBisect(
    const engine::persistence::frontier::LongReplayDesyncBisectorConfig& cfg,
    uint64_t worldSeed,
    uint64_t buildHash,
    std::span<const engine::persistence::frontier::ReplayInputFrame> recordedInputs,
    Sim& refSim,
    Sim& candSim )
{
    using namespace engine::persistence::frontier;

    LongReplayRecorder recorder( cfg, worldSeed, buildHash );
    recorder.reserveTicks( uint32_t( recordedInputs.size() ) );

    SubsystemDigestTrace refTrace, candTrace;
    refTrace.reserve( recordedInputs.size() );
    candTrace.reserve( recordedInputs.size() );

    for ( uint32_t t = 0u; t < recordedInputs.size(); ++t ) {
        refSim.step( t, recordedInputs[t] );
        candSim.step( t, recordedInputs[t] );

        recorder.recordInput( recordedInputs[t] );
        if ( ( t % cfg.keyframeIntervalTicks ) == 0u ) {
            if ( !recorder.recordKeyframe( t, refSim.serialize(), refSim.digest() ) )
                return false;
        }
        refTrace.recordTick( t, refSim.physicsCrc(), refSim.aiCrc(), refSim.combatCrc(),
                             refSim.weatherCrc(), refSim.economyCrc() );
        candTrace.recordTick( t, candSim.physicsCrc(), candSim.aiCrc(), candSim.combatCrc(),
                              candSim.weatherCrc(), candSim.economyCrc() );
    }

    // Build parallel 18-core LZFSE ORLR archive (~92 KiB for 216,000 ticks)
    LongReplayBuildStats buildStats{};
    auto archRes = recorder.finalizeArchive( &buildStats );
    if ( !archRes )
        return false;

    // Pinpoint ANY 1-bit divergence (even transient re-converging!) in <= 18 probes
    auto bisectRes = DesyncBisector::bisectTraces( refTrace, candTrace, cfg.bisectorMaxProbes );
    if ( !bisectRes )
        return false;

    const DesyncBisectReport& rep = bisectRes.value();
    if ( rep.diverged ) {
        std::fprintf( stderr, "DESYNC at tick %u in subsystem %.*s (probes=%u, exp=0x%08x, act=0x%08x)\n",
                      rep.firstDivergentTick,
                      int( replaySubsystemName( rep.offendingSubsystem ).size() ),
                      replaySubsystemName( rep.offendingSubsystem ).data(),
                      rep.probeCount, rep.expectedSubsystemCrc, rep.actualSubsystemCrc );

        // Scrub straight to the tick BEFORE divergence in ~18 us to inspect state!
        auto reader = LongReplayArchiveReader::open( archRes.value() ).value();
        const uint32_t inspectTick = rep.firstDivergentTick > 0u ? ( rep.firstDivergentTick - 1u ) : 0u;
        (void)reader.scrubToTick(
            inspectTick,
            [&]( std::span<const uint8_t> kf ) { return refSim.deserialize( kf ); },
            [&]( uint32_t tk, const ReplayInputFrame& in ) { refSim.step( tk, in ); },
            [&]() { return refSim.digest(); } );
        return false;
    }
    return true;
}
```

### Recipe 3: Zero-Alloc GGPO Rollback + 1,200-Byte MTU `InterestManager` Encode/Decode

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Gameplay/DeterministicNetSync.hpp"

#include <array>
#include <span>

template <class MatchState, class MatchInput, class StepFn, class DigestFn, class SendUdpFn>
bool tickDeterministicMultiplayer(
    const engine::netsync::DeterministicNetSyncConfig& netCfg,
    engine::netsync::RollbackSession<MatchState, MatchInput, 4, 128>& session,
    engine::netsync::InterestManager& interest,
    const engine::netsync::ObserverView& observer,
    const MatchInput& localInput,
    const engine::netsync::RedundantInputPacket<MatchInput, 8>* incomingRemotePkt,
    StepFn&& stepFn,
    DigestFn&& digestFn,
    SendUdpFn&& sendUdp )
{
    using namespace engine::netsync;

    // 1. Ingest remote redundant input bundle (zero heap allocations; detects mispredictions).
    if ( incomingRemotePkt )
        (void)session.receiveRedundantPacket( *incomingRemotePkt );

    // 2. Step fixed tick (automatically rolls back & resimulates if mispredicted).
    auto stepRes = session.advanceTick( localInput, stepFn, digestFn );
    if ( !stepRes )
        return false;

    // 3. Emit 8-tick redundant local input bundle to mask UDP packet loss.
    const auto outInputs = session.buildLocalRedundantPacket<8>( stepRes.value().localInputTargetTick );
    sendUdp( std::span<const uint8_t>( reinterpret_cast<const uint8_t*>( &outInputs ), sizeof( outInputs ) ) );

    // 4. Pack starvation-free spatial delta snapshot strictly inside 1,200-byte UDP MTU.
    std::array<uint8_t, 1200> mtuBuf{};
    auto pktRes = interest.buildBudgetedPacket(
        stepRes.value().simulatedTick, observer, mtuBuf.size(), mtuBuf, netCfg.quantization );
    if ( !pktRes )
        return false;

    sendUdp( std::span<const uint8_t>( mtuBuf.data(), pktRes.value().bytesWritten ) );
    return true;
}
```

### Recipe 4: Receiver-Side `InterestManager::decodeBudgetedPacket()` Rehydration Loop

```cpp
#include "Engine/Gameplay/DeterministicNetSync.hpp"

#include <unordered_map>

bool applyIncomingInterestSnapshot(
    std::span<const uint8_t> udpPayload,
    const engine::netsync::QuantizationBounds& bounds,
    std::unordered_map<uint32_t, engine::netsync::EntityNetState>& clientEntities )
{
    using namespace engine::netsync;

    auto decodedCount = InterestManager::decodeBudgetedPacket(
        udpPayload,
        /*lookupBaseline=*/[&]( uint32_t netId ) -> EntityNetState {
            if ( auto it = clientEntities.find( netId ); it != clientEntities.end() )
                return it->second;
            EntityNetState fresh{};
            fresh.netId = netId;
            return fresh;
        },
        /*onDecoded=*/[&]( const EntityNetState& updated, uint8_t dirtyMask ) {
            (void)dirtyMask; // e.g., feed into visual interpolation or animation state machine
            clientEntities[updated.netId] = updated;
        },
        bounds );
    return bool( decodedCount );
}
```

### Recipe 5: Self-Contained `ORSV` Chunked Save + 80-Byte Destruction Bitmask + Zero-Alloc Live `TimeScrubRing`

```cpp
#include "Engine/Persistence/SaveReplaySystem.hpp"

#include <array>
#include <span>

bool saveDestructionAndRewindKillCam(
    const engine::persistence::SaveReplaySystemConfig& cfg,
    engine::world::destruction::DestructibleStructure& bridge,
    uint64_t worldSeed,
    uint64_t buildHash )
{
    using namespace engine::persistence;

    // 1. Pack 128-cell / 384-bond DestructibleStructure into exact 80-byte bitmask chunk inside ORSV archive.
    const std::vector<uint8_t> destMask = encodeDestructionBitmask( bridge );
    SaveArchiveWriter writer( cfg.archiveSchemaVersion, worldSeed, buildHash, /*simTick=*/1200u,
                              /*stateDigest=*/0u, kSaveFlagDestructionMask );
    writer.addChunk( kTagDestructionMask, /*chunkVersion=*/1u, destMask );
    const std::vector<uint8_t> archiveBytes = writer.finalize();

    // 2. Verify full-archive AND per-chunk hardware IEEE-802.3 CRC32 and restore intact/adjacency masks.
    auto parsed = SaveArchiveReader::parseAndVerify( archiveBytes );
    if ( !parsed )
        return false;
    const SaveChunkView* destChunk = parsed.value().findChunk( kTagDestructionMask );
    if ( !destChunk || !applyDestructionBitmask( bridge, destChunk->payload ) )
        return false;

    // 3. Zero-allocation live TimeScrubRing (256 KiB pre-allocated flat keyframe arena).
    TimeScrubRing ring( cfg );
    std::array<uint8_t, 256> kfScratch{};
    FixedBinaryWriter kfWriter( kfScratch );
    kfWriter.writeU32( bridge.id );
    kfWriter.writeF32( bridge.currentBreachAreaM2 );
    if ( !kfWriter.ok() )
        return false;

    const uint64_t d0 = digestMixFloat( digestMix64( 14695981039346656037ull, bridge.id ),
                                        bridge.currentBreachAreaM2 );
    ring.recordTick( QuantizedInputFrame::make( 0u, 0u, 0.f, 0.f ), d0 );
    if ( !ring.recordKeyframe( 0u, kfWriter.writtenSpan(), d0 ) )
        return false;

    // Export live ring window into CRC32-sealed ORSV 'RPLY' archive for crash dumps or QA bug reports.
    const std::vector<uint8_t> exported = ring.exportReplayArchive( worldSeed, buildHash );
    TimeScrubRing imported( cfg );
    return bool( imported.importReplayArchive( exported ) );
}
```

### Recipe 6: Scaling Up Capacity Ceilings via Partial JSON Config Overrides (`FrontierPersistenceTest.cpp`)

All three `Frontier/` configs accept upward overrides with zero engine recompilation (verified in `FrontierPersistenceTest.cpp:179-215`):

```json
// Example 1: MyProjectOverrides/Persistence/Frontier/atomic_save_journal_config.json
// Scales rotating backups to 64 slots and max save payload to 2 GiB!
{
  "backup_ring_count": 64,
  "max_payload_bytes": 2147483648,
  "write_chunk_bytes": 33554432
}

// Example 2: MyProjectOverrides/Persistence/Frontier/streaming_world_delta_store_config.json
// Scales open-world to 1,000,000 dirty cells, LZFSE compression, and 16,384 tagged fields/entity!
{
  "max_cells": 1000000,
  "initial_cell_capacity": 65536,
  "compression_codec": "lzfse",
  "max_fields_per_entity": 16384,
  "max_entity_record_bytes": 67108864
}

// Example 3: MyProjectOverrides/Persistence/Frontier/long_replay_desync_bisector_config.json
// Scales replay capture to 1,000 Hz physics test harness with 256 MiB archive budget & 128 bisect probes!
{
  "tick_rate_hz": 1000,
  "input_chunk_ticks": 216000,
  "keyframe_interval_ticks": 216000,
  "max_archive_bytes_budget": 268435456,
  "bisector_max_probes": 128
}
```

---

## 9. Complete C++20 Public API & Data Structure Reference

### 9.0 Architecture Class Diagram

```mermaid
classDiagram
    class AtomicSaveJournal {
        +sealEnvelope(payload, meta) Result
        +verifyEnvelope(image) Result
        +inspectManifest(filePath) Result
        +commitSlot(slot, payload, meta) Result
        +loadWithRecovery(slot) Result
    }
    class StreamingWorldDeltaStore {
        +bindCellBaseline(coord, uuid, digest) bool
        +recordFieldDelta(coord, uuid, domain, fid, wt, bytes) bool
        +captureCowSnapshot() WorldDeltaSnapshot
        +beginAsyncAutoSave(journal, slot) future
        +quickLoadArchive(bytes, schema, dag) Result
    }
    class SchemaMigrationDag {
        +registerEdge(fromV, toV, fn) bool
        +findShortestPath(fromV, toV, maxHops) Result
        +decodeCompatible(bytes, srcV, targetSchema) Result
    }
    class FieldSchema {
        +defineField(fid, wireType, defaultPayload) FieldSchema
        +fingerprint() uint64_t
        +applyMissingDefaults(bag) void
    }
    class TaggedFieldBag {
        +setU64(fid, v) void
        +setF32(fid, v) void
        +setVec3(fid, x, y, z) void
        +encodeTo(out) void
        +decodeFrom(src, cursor) Result
    }
    class LongReplayRecorder {
        +recordInput(frame) void
        +recordKeyframe(tick, state, digest) Result
        +finalizeArchive(stats) Result
    }
    class LongReplayArchiveReader {
        +open(archiveBytes) Result
        +decodeChunk(idx) Result
        +decodeKeyframe(idx) Result
        +scrubToTick(tick, restore, step, digest) Result
    }
    class DesyncBisector {
        +bisectTraces(ref, cand, maxProbes) Result
    }
    class TimeScrubRing {
        +recordTick(frame, digest) void
        +recordKeyframe(tick, state, digest) Result
        +scrubToTick(tick, restore, step, digest) Result
        +exportReplayArchive(seed, build) vector
    }
    class RollbackSession {
        +initialize(cfg, initState, digestFn) Result
        +receiveRemoteInput(peer, tick, input) Result
        +advanceTick(localInput, stepFn, digestFn) Result
        +flushPendingRollback(stepFn, digestFn) Result
    }
    class InterestManager {
        +upsertEntity(state, radius, priority) uint32_t
        +buildBudgetedPacket(tick, observer, maxBytes, buf) Result
        +decodeBudgetedPacket(pkt, lookup, onDecoded) Result
    }

    StreamingWorldDeltaStore --> AtomicSaveJournal : commits OWDS via ORSJ
    StreamingWorldDeltaStore --> SchemaMigrationDag : migrates entities
    StreamingWorldDeltaStore --> TaggedFieldBag : sparse entity deltas
    SchemaMigrationDag --> FieldSchema : defaults & forward filter
    LongReplayRecorder ..> LongReplayArchiveReader : ORLR v1 binary
    DesyncBisector ..> LongReplayArchiveReader : pinpoints scrub tick
```

### 9.1 `AtomicSaveJournal.hpp`, `AtomicFile.hpp` & `Sha256.hpp` (`namespace engine::persistence::frontier`)

| Type / Class | Public Members & Methods | Notes / Complexity |
|---|---|---|
| `AtomicSaveJournalConfig` & `publishAtomicFile` (`AtomicFile.hpp`) | `FileDisposition::{Create, Replace, CreateOrMatch}`, `publishAtomicFile(path, data, mode, config)`, `detail::{writeAllFd, syncFileFd, syncDirectoryPath, matchPublishedFile}` | Shared write budget/chunking + macOS `F_FULLFSYNC` + `renamex_np(RENAME_EXCL)` + TOCTOU-safe `CreateOrMatch` without creating `ORSJ` envelopes |
| `Sha256` (`Sha256.hpp`) | `ORRA_HAS_ARM64_SHA256`, `Sha256Digest` (`std::array<uint8_t, 32>`), `explicit Sha256(bool enableHardware = true)`, `static hardwareAvailable()`, `reset()`, `update(ptr, len)`, `update(span)`, `finalize() -> Sha256Digest`, `static hash(span, enableHardware = true)` | Zero-dependency FIPS 180-4; ARMv8 Crypto `vsha256hq_u32` (`3.26 GB/s` M5 Max) + bit-identical portable fallback |
| `HmacSha256` | `explicit HmacSha256(span key, bool enableHardware = true)`, `update(...)`, `finalize() -> Sha256Digest`, `static compute(key, msg, enableHardware = true)` | RFC 2104 / RFC 4231 HMAC-SHA256; pair with `constantTimeEqual32(a, b)` |
| `JournalManifest` | `magic`, `formatVersion`, `flags`, `schemaVersion`, `headerBytes`, `generation`, `timestampNs`, `payloadBytes`, `uncompressedBytes`, `worldSeed`, `payloadCrc32`, `headerCrc32`, `payloadSha256`, `hmacTag`; `encodeTo(span<uint8_t,128>)`, `static decodeFrom(span<const uint8_t,128>)` | Exact 128-byte endian-normalized wire ABI |
| `CommitMetadata` | `schemaVersion = 1`, `generation = 0` (`0` = auto-increment), `worldSeed = 0`, `uncompressedBytes = 0` (`0` = `payloadBytes`), `timestampNs = 0` (`0` = UTC `nowUtcNs()`), `flags = 0` | Caller-supplied metadata stamped into `JournalManifest` |
| `CommitReceipt` | `manifest`, `activePath`, `totalDiskBytes`, `fsyncCount`, `usedFullFsync`, `rotatedBackup`, `sealUs`, `ioCommitUs` | Returned on successful `commitSlot()` |
| `SlotDiagnostic` / `RecoveryReport` / `RecoveredSave` | `SlotDiagnostic{path, origin, backupIndex, error, fileBytes, observedGeneration}`; `RecoveryReport{loadedFrom, backupIndex, recoveredFromBackup, primaryError, verifyUs, diagnostics}`; `RecoveredSave{manifest, payload, report}` | Full diagnostic trace across primary `.sav` and `.bak0..K-1` |
| `AtomicSaveJournal` | `AtomicSaveJournal(rootDir, config, authKey = {})`, `config()`, `setConfig()`, `rootDirectory()`, `slotActivePath(slot)`, `slotBackupPath(slot, idx)`, `sealEnvelope(payload, meta, outManifest = nullptr)`, `verifyEnvelope(image)`, `inspectManifest(filePath)`, `commitSlot(slot, payload, meta = {})`, `loadWithRecovery(slot)` | `inspectManifest` is $O(1)$ (reads only 128 B); `commitSlot` enforces `F_FULLFSYNC` + verify-before-rotate + atomic `rename` |

### 9.2 `StreamingWorldDeltaStore.hpp` (`namespace engine::persistence::frontier`)

| Type / Class | Public Members & Methods | Notes / Complexity |
|---|---|---|
| `TaggedField` / `TaggedFieldBag` | `empty()`, `size()`, `fields()`, `clear()`, `setRaw(id, wireType, payload)`, `set(id, FieldWireType, payload)`, `setU64`, `setI64`, `setU32`, `setF32`, `setVec3`, `setBool`, `setString`, `setBytes`, `erase(id)`, `find(id)`, `encodeTo(out)`, `encode()`, `static decodeFrom(src, cursor, maxFields, maxRecordBytes, isKnownField = {}, unknownSkippedOut = nullptr)` | Sorted ascending by `uint16_t fieldId`; $O(\log F)$ lookup; self-delimiting wire format skips unknown future `fieldId` and `wireType` cleanly |
| `FieldSchema` | `explicit FieldSchema(schemaVersion = 1)`, `version()`, `fingerprint()`, `specs()`, `defineField(fieldId, wireType, defaultPayload)`, `hasField(fieldId)`, `applyMissingDefaults(bag)` | Computes deterministic 64-bit FNV-1a schema fingerprint on every `defineField()` |
| `SchemaMigrationDag` | `registerEdge(fromVersion, toVersion, StepFn)`, `findShortestPath(fromV, toV, maxHops = 32)`, `decodeCompatible(encodedBag, sourceVersion, targetSchema, maxFields = 128, maxRecordBytes = 65536, maxHops = 32, fillMissingDefaults = true) -> Result<SchemaDecodeOutcome, DeltaStoreError>` | BFS shortest-hop path with deterministic tie-breaking; preserves legacy fields during upward migration and skips unknown future fields on downward reads |
| `WorldCellCoord` / `EntityDeltaRecord` / `CellDeltaPage` / `WorldDeltaSnapshot` | `WorldCellCoord{x, y, z}` (`<=>` ordered); `EntityDeltaRecord{entityUuid, domain, flags, fields}`; `CellDeltaPage{coord, baselineCoreUuid, baselineDigest, revision, entities}`; `WorldDeltaSnapshot{schemaVersion, schemaFingerprint, worldSeed, storeRevision, handoffUs, cells}` | Immutable `shared_ptr<const CellDeltaPage>` snapshot pages; CoW copy triggers only when `use_count() > 1` |
| `StreamingWorldDeltaStore` | `bindCellBaseline(coord, coreUuid, digest)`, `recordFieldDelta(coord, entityUuid, domain, fieldId, wireType, newBytes, baselineBytes = {})`, `markEntityRemovedFromBaseline(coord, entityUuid, domain)`, `upsertEntityDelta(coord, record)`, `findCell(coord)`, `findEntityDelta(coord, entityUuid)`, `captureCowSnapshot()`, `static serializeSnapshotParallel(snap, cfg, statsOut = nullptr)`, `beginAsyncAutoSave(journal, slotName, mainThreadHandoffUsOut = nullptr, meta = {})`, `quickLoadArchive(archiveBytes, targetSchema = nullptr, migrationDag = nullptr, fillMissingDefaults = true)` | `captureCowSnapshot()` runs in `0.17 µs` on M5 Max; `serializeSnapshotParallel` & `quickLoadArchive` fan out deterministically across all 18 cores via `allCoreTeam()` |

### 9.3 `LongReplayDesyncBisector.hpp` (`namespace engine::persistence::frontier`)

| Type / Class | Public Members & Methods | Notes / Complexity |
|---|---|---|
| `ReplayInputFrame` | 16 B (`actionMask`, `moveX/Y`, `lookX/Y`, `triggerL/R`, `flags`); `quantizeAxis`, `dequantizeAxis`, `quantizeTrigger`, `make(...)` | Trivially copyable; ±1.0 analog axes quantized to `int16_t` (`±32767`) |
| `LongReplayRecorder` | `reserveTicks(n)`, `clear()`, `config()`, `setConfig()`, `recordedTicks()`, `recordedKeyframes()`, `recordInput(frame)`, `recordKeyframe(tick, stateBytes, stateDigest)`, `finalizeArchive(statsOut = nullptr)` | Parallel 18-core 6-plane RLE+delta + LZFSE/LZ4 `ORLR` builder |
| `LongReplayArchiveReader` | `static open(archiveBytes)`, `tickRateHz()`, `totalTicks()`, `chunkTicks()`, `worldSeed()`, `buildHash()`, `chunks()`, `keyframes()`, `decodeChunk(chunkIndex)`, `decodeKeyframe(keyframeIndex)`, `scrubToTick(targetTick, restoreFn, stepFn, digestFn)` | Binary-searches `keyframes_` + decodes only `<= 1..2` chunks (`18 µs` M5 Max) |
| `TickSubsystemDigest` / `SubsystemDigestTrace` | `TickSubsystemDigest` (32 B: `tick`, 5 subsystem CRCs, `cumulativeDigest`, `subsystemCrc(s)`, `subsystemsEqual(o)`, `diffMask(o)`); `SubsystemDigestTrace`: `reserve(n)`, `clear()`, `size()`, `empty()`, `operator[]`, `entries()`, `recordTick(tick, phys, ai, combat, weather, econ)` | Monotonic 64-bit FNV-1a running hash detects even transient re-converging 1-tick glitches |
| `DesyncBisector` | `static bisectTraces(reference, candidate, maxProbes = 32) -> Result<DesyncBisectReport, ReplayArchiveError>` | Exact half-open binary search on `[0, N]` in `<= ceil(log2(N + 1))` probes (`<= 18` for 216,000 ticks) |

### 9.4 `SaveReplaySystem.hpp` (`namespace engine::persistence`)

| Type / Class | Public Members & Methods | Notes / Complexity |
|---|---|---|
| `BinaryWriter` / `FixedBinaryWriter` / `BinaryReader` | Little-endian primitive read/write, `writeString`/`readString`, `writeUuid`/`readUuid`, `readFiniteF32()` (`SaveError::NonFiniteFloat`) | `FixedBinaryWriter` guarantees zero heap allocations |
| `SaveArchiveWriter` / `SaveArchiveReader` | `reset(...)`, `addChunk(tag, ver, payload)`, `finalize()`; `static parseAndVerify(bytes) -> Result<SaveArchiveView, SaveError>` | Zero-copy 3-span hardware IEEE-802.3 CRC32 + per-chunk CRC32 |
| Entity & Destruction Codecs | `encodeEntityDelta(baseline, current)`, `applyEntityDelta(stateInOut, deltaBytes)`, `encodeDestructionBitmask(structure)`, `applyDestructionBitmask(structure, bytes)` | Exact 80-byte bitmask for 128 cells + 384 bonds; rebuilds `liveAdjMask` |
| `SchemaMigrationRegistry` | `registerMigrator(fromVer, toVer, fn)`, `migrateToVersion(rawArchive, targetVersion)` | Validates CRC32 before AND after every greedy upgrade hop (max 64 hops) |
| `TimeScrubRing` | `TimeScrubRing(cfg)` / `TimeScrubRing(inPow2, kfCap, kfBytes)`, `clear()`, `latestTick()`, `oldestAvailableTick()`, `recordTick(frame, digest)`, `recordKeyframe(tick, stateBytes, digest)`, `findInputMutable(tick)`, `findSlot(tick)`, `scrubToTick(targetTick, restoreFn, stepFn, digestFn)`, `exportReplayArchive(seed, buildHash)`, `importReplayArchive(bytes)` | 0 heap allocations during live capture AND deterministic time-scrub; `'RPLY'` wire layout: `[u32 validInputs][24 B × N (16 B input + u64 digest)][u32 validKfs][for each kf: u32 tick, u32 byteSize, u64 digest, byteSize raw]` |

### 9.5 `DeterministicNetSync.hpp` (`namespace engine::netsync`)

| Type / Class | Public Members & Methods | Notes / Complexity |
|---|---|---|
| `BitWriter` / `BitReader` | `mark()`, `rewind(Mark)`, `bitsWritten()`, `bytesWritten()`, `writeBits`/`readBits` (`1..64`), `writeBool`/`readBool`, `writeVarUint`/`readVarUint`, `writeVarInt`/`readVarInt`, `writeQuantizedFloat`/`readQuantizedFloat` (`1..24`), `writeSmallestThreeQuat`/`readSmallestThreeQuat` (`4..16`, default `10` = 32 bits) | Zero heap allocations; LSB-first bit packing |
| `DeltaSnapshotCodec` | `static computeDirtyMask(cur, base, bounds)`, `static encodeEntityDelta(w, cur, dirtyMask, bounds)`, `static decodeEntityDelta(r, base, out, bounds)` | 6-bit dirty mask (`kDeltaFieldPos..Tags`); threshold-gated quantization |
| `RollbackSession<S, I, MaxPeers, HistorySize>` | `initialize(cfg, initialState, digestFn)`, `receiveRemoteInput(peerId, tick, input)`, `receiveRedundantPacket(pkt)`, `buildLocalRedundantPacket<MaxBundle>(latestTargetTick)`, `advanceTick(localInput, stepFn, digestFn)`, `flushPendingRollback(stepFn, digestFn)`, `tick()`, `state()`, `digest()`, `digestAt(t)`, `telemetry()`, `hasPendingRollback()` | Inline power-of-two arrays (`HistorySize >= 16`); 0 heap allocations per tick |
| `InterestManager` | `explicit InterestManager(reserveEntities = 256)`, `upsertEntity(state, boundRadiusCm = 50, basePriority = 1)`, `buildBudgetedPacket(tick, observer, maxPacketBytes, outBuffer, bounds)`, `static decodeBudgetedPacket(packet, lookupBaseline, onDecoded, bounds)`, `entityCount()` | Packet wire layout: `[u16 LE entityCount][DeltaSnapshotCodec entry_0 ... entry_{k-1}]`; zero entity starvation |

---

## 10. Audited Discrepancies & Troubleshooting Playbook

### 10.1 Live Code-vs-Config & Implementation Discrepancies Audited on Disk

| # | Location | Live Disk Behavior vs. Expectation | Practical Impact & Guidance |
|---|---|---|---|
| **1** | `SaveReplaySystem.hpp:845, 861` vs `save_replay_system_config.json` | `SaveReplaySystemConfig` defines `max_migration_hops` (`64`, range `[1, 1024]`) and `verify_checksum_on_load` (`true`), **yet** `SchemaMigrationRegistry::migrateToVersion()` hardcodes `if (++safetyHops > 64u)` and `SaveArchiveReader::parseAndVerify()` always enforces CRC32 without taking `SaveReplaySystemConfig`. Only `TimeScrubRing` accepts `const SaveReplaySystemConfig&`. | Changing `max_migration_hops` or `verify_checksum_on_load` in `save_replay_system_config.json` does not alter `SchemaMigrationRegistry` or `SaveArchiveReader` unless explicitly wired by callers. |
| **2** | `SaveReplaySystem.hpp:723` vs `727-749` | Comment states `~76 B per structure!`, whereas `encodeDestructionBitmask()` writes exactly **`80 bytes`** (`4×4 B` header + `2×8 B` cell mask + `6×8 B` bond mask). | Allocate at least `80 B` per structure when sizing fixed buffers for `'DEST'` chunks. |
| **3** | `StreamingWorldDeltaStore.hpp:1277-1280` & `LongReplayDesyncBisector.hpp:717, 733` | Top 2 bits of the 32-bit compressed length field encode per-entry `actualCodec` (`0=None, 1=Lz4, 2=Lzfse`), enforcing a hard **`1 GiB − 1` (`0x3FFFFFFF`)** wire limit per individual compressed cell/chunk/keyframe; `compressBuffer()` also silently falls back to `None` when compressed size `>= src.size()`. | Expect individual small/random cells or chunks to decode with `actualCodec == None` even when archive header `compressionCodec` is `Lz4`/`Lzfse`. |
| **4** | `LongReplayDesyncBisector.hpp:616, 656, 728-742` | `EncKeyframe` computes `uncompressedCrc32` during `finalizeArchive()`, **but never serializes it** into the 32-byte `KeyframeMeta` entry (only `storedCrc32` is stored at offset `28`, unlike `ChunkMeta` which stores both `storedCrc32` and `uncompressedCrc32`). | Keyframes rely on `storedCrc32` + Apple `<compression.h>` exact `+1` sentinel size verification + optional `stateDigest` check when scrubbing to `kf.tick`. |
| **5** | `LongReplayDesyncBisector.hpp:970` vs `SaveReplaySystem.hpp:1100` | `LongReplayArchiveReader::scrubToTick()` checks `finalDigest != kf.stateDigest` **only when `targetTick == kf.tick`** (`ORLR` omits per-tick digests to stay `< 500 KiB`), whereas `TimeScrubRing::scrubToTick()` verifies `actual != targetSlot->stateDigest` on **every** tick. | For full-hour per-tick digest verification, pair `LongReplayArchiveReader` with `SubsystemDigestTrace` + `DesyncBisector`. |
| **6** | `StreamingWorldDeltaStore.hpp:161-162` & `LongReplayDesyncBisector.hpp:130, 132` | `cow_snapshot_budget_us`, `quick_load_budget_ms`, `max_archive_bytes_budget`, and `enable_subsystem_digests` are config-backed telemetry/policy targets enforced by callers & CI tests (`FrontierPersistenceTest.cpp`), not hard internal errors inside `captureCowSnapshot()` / `finalizeArchive()`. | Assert these budgets explicitly in your telemetry monitor and CI tests using `cfg.cowSnapshotBudgetUs` / `cfg.maxArchiveBytesBudget`. |
| **7** | `DeterministicNetSync.hpp:460-463` vs `493, 548-550` | `deterministic_net_sync_config.json` allows `peer_count` up to `16` and `input_delay_frames (<=32) + max_rollback_frames (<=120)`, **whereas** the default template `RollbackSession<State, Input, MaxPeers=4, HistorySize=128>` rejects `peerCount > MaxPeers` or `delay + maxRollback + 4 >= HistorySize` with `NetSyncError::InvalidConfig`. | When scaling JSON config above 4 peers or `delay + maxRollback >= 124`, instantiate `RollbackSession<S, I, 16, 256>`. |
| **8** | `DeterministicNetSync.hpp:867-868` vs `913, 932-934` | Comment line `867` begins `[varint entityCount]`, immediately clarified on line `868` — actual packet header is a fixed **little-endian 16-bit** `entityCount` at bytes `[0..1]`. | Receivers must decode the 16-bit prefix via `InterestManager::decodeBudgetedPacket()` (max 65,535 entities per packet). |
| **9** | `DeterministicNetSync.hpp:920-924` | `InterestManager::buildBudgetedPacket()` updates `e.lastAckedBaseline = e.current` optimistically upon packet creation without waiting for a receiver ACK. | Safe over reliable-ordered channels; over lossy UDP, layer explicit snapshot-ACK baseline reconciliation on top. |
| **10** | Repository Directory Location | `DeterministicNetSync.hpp` and `deterministic_net_sync_config.json` reside under `Engine/Gameplay/` and `Engine/Config/Gameplay/`, not `Engine/Network/`. | Include `"Engine/Gameplay/DeterministicNetSync.hpp"` and load `"Gameplay/DeterministicNetSync"`. |

---

### 10.2 Troubleshooting Playbook

| Symptom / Error | Root Cause | Diagnostic Check | Resolution |
|---|---|---|---|
| `JournalError::HmacMissing` on `commitSlot()` or `loadWithRecovery()` | `require_hmac_verification: true` in config, `allow_legacy_unauthenticated: false`, and empty `authenticationKey` was passed to `AtomicSaveJournal` (or loading an older unsigned save). | Check `hasAuthKey` and `manifest.flags & kJournalFlagHasHmac`. | Provide a non-empty studio/profile HMAC key to `AtomicSaveJournal`, or temporarily set `allow_legacy_unauthenticated: true` in a migration override patch to re-seal legacy saves. |
| `JournalError::IoSyncFailed` on macOS or Linux CI container | Filesystem returned unexpected `errno` from `F_FULLFSYNC` / `fsync` (note `ENOTSUP`/`EINVAL` already falls back to `fsync`), or parent directory fd could not be opened. | Check `errno` and verify `rootDir_` is on a writable local POSIX filesystem. | Ensure save directory permissions allow `O_RDONLY | O_DIRECTORY` open for directory fsync; on special virtual filesystems, set `require_full_fsync: false` in test-only override config. |
| `DeltaStoreError::MissingMigrationPath` on `quickLoadArchive()` | Archive `schemaVersion` is older than `targetSchema.version()`, and `SchemaMigrationDag` has no directed path within `max_migration_hops`. | Inspect `QuickLoadReport` / `archSchemaVer` vs `targetSchema.version()` and test `dag.findShortestPath(fromV, toV)`. | Register the missing `(fromV -> toV)` upgrade edge(s) or raise `max_migration_hops` in `streaming_world_delta_store_config.json`. |
| `ReplayArchiveError::ProbeBudgetExceeded` in `DesyncBisector` | Trace length $N$ exceeds $2^{\text{bisectorMaxProbes}} - 1$ (e.g., `bisector_max_probes` set below `18` for a 1-hour 216,000-tick replay). | Compute `ceil(log2(trace.size() + 1))`. | Keep `bisector_max_probes >= 32` (sufficient for up to $4.29 \times 10^9$ ticks = 2.27 years @ 60 Hz!). |
| `NetSyncError::InvalidConfig` in `RollbackSession::initialize()` | JSON override raised `peer_count > MaxPeers` (default `4`) or `input_delay_frames + max_rollback_frames + 4 >= HistorySize` (default `128`). | Compare `cfg.rollback` against `RollbackSession` template parameters. | Increase compile-time `MaxPeers` and power-of-two `HistorySize` on the `RollbackSession` instantiation. |
| `NetSyncError::RollbackWindowExceeded` in `advanceTick()` | Remote peer stalled longer than `max_rollback_frames` (default `16` = 267 ms @ 60 Hz), and a delayed packet caused a misprediction beyond the rollback horizon. | Inspect `session.telemetry().maxRollbackDepthObserved` and network RTT/loss. | Pause/stall local simulation when remote confirmation lags by `maxRollbackFrames - 1`, or raise `input_delay_frames` / `max_rollback_frames`. |
| `SaveError::NonFiniteFloat` or `DeltaStoreError::NonFiniteFloat` | `NaN` or `±Inf` leaked from physics/gameplay into a persisted entity field. | Identify failing entity UUID / `persistentId` and `fieldId`. | Sanitize simulation outputs at the producer (never allow NaN into persistence); use `DesyncBisector` to locate the exact tick where non-finite state originated. |
