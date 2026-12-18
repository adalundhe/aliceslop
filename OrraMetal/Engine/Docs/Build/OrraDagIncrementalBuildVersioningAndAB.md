# OrraMetal Incremental Build, Shader, Cook, Bake, Versioning & A/B DAG Engine (`OrraDag`)

> **Domain:** `OrraMetal/Engine/Build/` · **Namespace:** `engine::build`  
> **Source Files:** [`Engine/Build/OrraDag.h`](../../Build/OrraDag.h) · [`Engine/Build/OrraDag.hpp`](../../Build/OrraDag.hpp) · [`Engine/Build/OrraDagCli.mm`](../../Build/OrraDagCli.mm)  
> **CLI Binary:** `Saved/OrraMetal/orra-dag` (built by `OrraMetal/Makefile` target `Saved/OrraMetal/orra-dag`)  
> **Mirrored Config:** [`Engine/Config/Build/orra_dag_config.json`](../../Config/Build/orra_dag_config.json) (Registry Key: `"Build/OrraDag"`, `schema_version = 1`, `31` keys)  
> **Verification Suite:** [`OrraMetal/tests/OrraDagPipelineBenchTest.mm`](../../../tests/OrraDagPipelineBenchTest.mm) (8 live Apple Silicon suites: config/oracles, APFS scan, C++ early cutoff, incremental Metal shaders & binary archive, crash-safe versioning/GC, statistical A/B, live M5 Max vs UE 5.9 UBT benchmark, and blind-review soundness/security regressions)  
> **Companion Manuals:** [Config & Partial Overrides](../Core/ConfigAndOverrideManual.md) · [Shader Pipeline & PSO Streaming](../Streaming/ShaderPipelineAndPsoStreaming.md) · [Cooker, Bridges & Validation](../Cooker/CookerBridgesAndValidation.md) · [CoreFile, StaticTiles & Scene](../Core/CoreFileStaticTilesAndScene.md) · [FrameSyncRing, FramePacer & EngineFrameRenderer](../Render/FrameSyncRingPacerAndEngineFrameRenderer.md)

`OrraDag` is OrraMetal's pure C++20 (`-std=c++20`) incremental build, shader compilation, asset cooking, tile baking, cryptographic versioning, and statistical A/B verification engine. It replaces ad-hoc shell scripts and Python build orchestration with a single content-addressed Merkle DAG runtime engineered natively for macOS APFS and Apple Silicon (hardware ARMv8 SHA-256, `getattrlistbulk(2)`, zero-copy `clonefile(2)`/`fclonefileat(2)`, `renamex_np(RENAME_EXCL)`, two-phase `flock(2)`, and 18-core `AllCoreTeam` execution).

---

## Table of Contents

1. [Architecture & Design Philosophy ("Why C++20 Dagger + Buck2 + Zen?")](#1-architecture--design-philosophy-why-c20-dagger--buck2--zen)
2. [End-to-End Architecture & Execution Diagrams](#2-end-to-end-architecture--execution-diagrams)
   - [2.1 End-to-End Incremental Build DAG Flowchart](#21-end-to-end-incremental-build-dag-flowchart)
   - [2.2 Buck2 Early Cutoff & Depfile Soundness Sequence](#22-buck2-early-cutoff--depfile-soundness-sequence)
   - [2.3 Cryptographic Versioning, Immutable Tags & Interleaved `ABABAB` Comparator](#23-cryptographic-versioning-immutable-tags--interleaved-ababab-comparator)
3. [Soundness, Security & Concurrency Guarantees](#3-soundness-security--concurrency-guarantees)
4. [Complete CLI Reference (`Saved/OrraMetal/orra-dag`)](#4-complete-cli-reference-savedorrametalorra-dag)
5. [Complete C++20 Programmatic API Cookbook](#5-complete-c20-programmatic-api-cookbook)
6. [Complete Mirrored Config Reference (`orra_dag_config.json`)](#6-complete-mirrored-config-reference-orra_dag_configjson)
7. [Apple M5 Max vs. Unreal Engine 5.9 UBT Benchmark & Reproducible Protocol](#7-apple-m5-max-vs-unreal-engine-59-ubt-benchmark--reproducible-protocol)
8. [Decision Tree & Troubleshooting Playbook](#8-decision-tree--troubleshooting-playbook)

---

## 1. Architecture & Design Philosophy ("Why C++20 Dagger + Buck2 + Zen?")

Traditional game-engine toolchains fragment across four disconnected layers: a C++ build tool (UBT/CMake/Make), an external shader compiler script, an offline asset cooker/baker daemon, and separate shell/Python scripts for release tagging and A/B benchmarking. Every boundary duplicates dependency scanning, spawns redundant subprocesses, and suffers from timestamp drift or uncached intermediate rebuilds.

`OrraDag` fuses three proven build-system architectures into one zero-dependency C++20 header library (`OrraDag.h` + `OrraDag.hpp`) and native CLI (`OrraDagCli.mm`):

| Architectural Pillar | Origin Inspiration | Exact Native Implementation in `OrraDag` | What Redundant Work It Eliminates |
| --- | --- | --- | --- |
| **Content-Addressed Merkle DAG & Persistent Cache Volumes** | **Dagger** | `ContentAddressedStore` (SHA-256 blobs under `Saved/OrraDag/cas/blobs/aa/bb/<hex>` + APFS `clonefile(2)`) paired with 5 mutable `CacheVolumeKind` volumes (`engine_pch`, `clang_modules`, `thin_lto`, `metal_air`, `metal_binary_archive`) | Zero redundant `.pch`, Clang PCM module, ThinLTO, `.air`, or `MTLBinaryArchive` rebuilds across branches, targets, and A/B runs |
| **Dynamic Depfile Discovery & Output-Digest Early Cutoff** | **Buck2** | Two-level `ActionCacheIndex` v2 (`OCCA` envelope, `baseKey -> actionKey` with `-MMD -MF` discovered headers + negative shadow paths) and `outputContentDigest` gating (`ORRA_DAG_OUTPUT_V2`) | Editing comments, formatting, or non-ABI internals recompiles only the edited TU; identical `.o`/`.air` bytes skip downstream linking, `metallib`, archive prewarm, and test re-execution |
| **In-Process Engine Asset & Shader Pipelines** | **UE Zen / Decima** | Direct C++ calls to `ConfigRegistry`, `PresetLibrary`, `CookBundleBuilder`, `AssetValidator`, `StaticTileCooker`, `AssetBundleWriter`/`.orrapak`, and `ShaderPipelineStreamer` inside DAG nodes | Eliminates Python startup, JSON serialization round-trips, and shell-script glue across config/preset validation, `.orck` cooking, `.orst` QBVH4 baking, and `.orrapak` packing |
| **Darwin / Apple Silicon Native Primitives** | **macOS / APFS** | `getattrlistbulk(2)` 64 KiB bulk directory enumeration, Apple Silicon CommonCrypto hardware SHA-256 (`CC_SHA256_*`), ARM64 `__crc32cd` `Digest256Hash`, `fclonefileat(2)` zero-copy materialization, two-phase `flock(2)` (`ORRA_JOB_FD`), and `posix_spawn(2)` | Warm repository scans hit StatCache v2 without per-file `stat(2)` syscall storms; warm no-op builds acquire zero locks and perform zero disk writes |

### Core Subsystem Inventory (`namespace engine::build`)

- **`Sha256` & `Digest256`** (`OrraDag.h:119`, `OrraDag.hpp:780`): 32-byte SHA-256 digest with ARM64 CRC32C (`__crc32cd`) hash functor (`Digest256Hash`), CommonCrypto hardware acceleration, and pre/post-read `fstat` invariance (`hashFileWithStat`).
- **`DepfileParser`** (`OrraDag.hpp:944`): Native Clang/Metal `-MMD -MF` Makefile depfile parser handling backslash-newline (`\n` and `\r\n`) continuations, escaped spaces/`#`/`:`/`\`, `$$` escapes, and deduplicated normalized paths.
- **`StatCacheIndex`** (`OrraDag.hpp:1047`): Persistent CRC32-enveloped binary stat-cache (`magic = 0x5354434Fu` `"OCTS"`, `version = 2`) coupled to `scanTreeFast()` using Darwin `getattrlistbulk(2)` and 18-core `allCoreTeam().parallelForDeterministic()` hashing on misses.
- **`ContentAddressedStore`** (`OrraDag.hpp:1591`): Two-level sharded (`blobs/<hh>/<hh>/<64-hex>`) APFS copy-on-write blob store with stage-then-hash ingestion, `renamex_np(RENAME_EXCL)` publication, SHA-256 self-healing, symlink-safe `restoreToDirFd()`, and pinned-safe LRU garbage collection.
- **`ActionCacheIndex`** (`OrraDag.hpp:2025`): Persistent CRC32-enveloped binary action cache (`magic = 0x4143434Fu` `"OCCA"`, `version = 2`) mapping `baseKey -> ActionCacheRecord` plus `lastOutputByNode_` (for Buck2 early cutoff) and `lastDepsByNode_` (for `plan --changed` affected-node closure).
- **`CacheVolumeManager`** (`OrraDag.hpp:2294`): Manages the 5 named persistent mutable volumes under `volumes_root_relpath` (`engine_pch`, `clang_modules`, `thin_lto`, `metal_air`, `metal_binary_archive`) with `.volume_meta.json` stamps and `pruneVolume()`.
- **`TwoPhaseJobLock`** (`OrraDag.hpp:2348`): Native `flock(2)` coordinator compatible with `Tools/serial-unreal.py` (`AliceSlop/Saved/UnrealJob.lock` + `ORRA_JOB_FD` `st_dev`/`st_ino` inheritance).
- **`ProcessRunner`** (`OrraDag.hpp:2438`): Thread-safe `posix_spawn(2)` + `poll(2)` + `wait4(2)` launcher with process-group isolation, lock-fd inheritance, Darwin `ru_maxrss` capture, and timeout escalation.
- **`BuildVersionManager`** (`OrraDag.hpp:2738`): Zero-subprocess `.git` HEAD/worktree/packed-refs reader, immutable named build manifests (`magic = 0x4D46524Fu` `"ORFM"`, `.manifest.bin` + `.manifest.json`), `diffManifests()`, `materializeVersion()`, and early-cutoff `emitBuildInfoHeader()`.
- **`OrraAbComparator`** (`OrraDag.hpp:3371`): Isolated `mkdtemp` interleaved `ABABAB` (optional per-pair randomized order) benchmark & equivalence engine computing Welch's two-tailed t-test, 95% Student-t CI, continuity-corrected tie-adjusted Mann-Whitney U with directional verification, and exact SHA-256 output equivalence gating.
- **`OrraDagEngine`** (`OrraDag.hpp:3646`): Top-level orchestrator uniting graph registration, Kahn topological wave planning, wave-by-wave hashing, early-cutoff execution, PCH/ThinLTO/Metal shader pipelines, in-process config/preset validation, `.orck`/`.orst`/`.orrapak` tasks, and coordinated CAS GC.

---

## 2. End-to-End Architecture & Execution Diagrams

### 2.1 End-to-End Incremental Build DAG Flowchart

```mermaid
flowchart TD
    SCAN["1. Darwin getattrlistbulk(2) Tree Scan\n+ StatCacheIndex v2 ('OCTS') Lookup"] --> HASH_MISS{"StatCache Hit?\n(dev/ino/size/mtime/ctime/birthtime/mode\nAND not ambiguous)"}
    HASH_MISS -- "Yes (0 SHA-256)" --> MERKLE["2. Compute Deterministic Tree Merkle\n('ORRA_TREE_MERKLE_V2') & Kahn DAG Plan"]
    HASH_MISS -- "No" --> PAR_SHA["18C allCoreTeam HW SHA-256\n(pre/post fstat invariance)"] --> MERKLE

    MERKLE --> WAVE["3. Wave Loop (waveNum = 0..W-1)\nHash wave inputs (re-hash earlier wave outputs)"]
    WAVE --> KEY["4. Compute baseKey ('ORRA_DAG_ACTION_V2')\ninputs + upstream digest (cutoff/actionKey) + toolchainDigest"]
    KEY --> AC_LOOKUP{"5. ActionCacheIndex v2 ('OCCA')\nfindByBaseKey + fullKey(discoveredDeps, negativeDeps)\n+ all CAS blobs present?"}

    AC_LOOKUP -- "Hit & Workspace Matches" --> HIT_ZERO["Zero-Write Warm Hit\n(0 locks, 0 disk writes)\nMark earlyCutoffSkip if upstream unchanged"]
    AC_LOOKUP -- "Hit & Workspace Differs" --> LOCK_RESTORE["Acquire TwoPhaseJobLock (if enabled)\n+ APFS fclonefileat(2) Restore\n(outputs + depfile, SHA-256 verified)"] --> HIT_RECORD["Record casHit + earlyCutoffPropagated"]

    AC_LOOKUP -- "Miss" --> NEED_LOCK{"Any miss in wave\nrequiresGpuOrCompileLock?"}
    NEED_LOCK -- "Yes" --> ACQ_LOCK["Acquire TwoPhaseJobLock\n(flock LOCK_EX / ORRA_JOB_FD inherit)"]
    NEED_LOCK -- "No" --> VOLS["Ensure CacheVolumes\n(PCH / Modules / ThinLTO / Air / BinArchive)"]
    ACQ_LOCK --> VOLS

    VOLS --> EXEC["6. 18C Parallel Execute (<= maxParallelJobs)\ninProcessFn OR ProcessRunner (posix_spawn + pgid)"]
    EXEC --> DEP_VAL["7. Owner-Thread Commit:\nParse & Validate Declared Depfile\n+ Compute Negative Shadow Deps (-I/-isystem/-iquote)"]
    DEP_VAL --> MUT_GUARD{"8. Mid-Compile Mutation Guard:\nAny input/dep mtime or ctime >= startRealtime\nOR post-exec SHA-256 changed?"}

    MUT_GUARD -- "Mutated (Tainted)" --> SKIP_PUB["Refuse CAS/ActionCache Publish!\nAssign Ephemeral Key + Clear lastOutputByNode"]
    MUT_GUARD -- "Clean" --> CAS_PUT["9. Stage-Then-Hash CAS putFile\n(clonefile -> stage -> SHA-256 -> RENAME_EXCL + self-heal)"]
    CAS_PUT --> AC_COMMIT["10. Compute outputContentDigest ('ORRA_DAG_OUTPUT_V2')\nCompare vs previousNodeOutputDigest -> Commit ActionCache"]

    HIT_ZERO --> NEXT_WAVE["Advance to Next Wave / Persist Dirty Indexes"]
    HIT_RECORD --> NEXT_WAVE
    SKIP_PUB --> NEXT_WAVE
    AC_COMMIT --> NEXT_WAVE
```

### 2.2 Buck2 Early Cutoff & Depfile Soundness Sequence

```mermaid
sequenceDiagram
    participant Dev as "Developer Edit"
    participant Plan as "OrraDagEngine::execute"
    participant Cache as "ActionCacheIndex v2 + CAS"
    participant Clang as "Wave 0: clang++ (-MMD -MF)"
    participant Link as "Wave 1: Link & Wave 2: Test"

    Note over Dev,Link: Scenario A — Non-ABI Comment Edit (Early Cutoff Triggers)
    Dev->>Plan: Edit comment in math_impl.cpp (same compiled object bytes)
    Plan->>Cache: Lookup compile:math baseKey -> MISS (input SHA-256 changed)
    Plan->>Clang: Execute compile:math (acquires TwoPhaseJobLock)
    Clang-->>Plan: Emit math.o + math.d (validates depfile & mutation guard)
    Plan->>Cache: CAS putFile(math.o) -> outputContentDigest == previousNodeOutputDigest!
    Plan->>Plan: Set nodeOutputUnchanged[compile:math] = 1
    Plan->>Cache: Wave 1 link:app baseKey uses upstream outputContentDigest (unchanged!) -> HIT
    Note over Plan,Link: link:app & test:app skipped (earlyCutoffSkip = true, 0 relink, 0 test exec!)

    Note over Dev,Link: Scenario B — ABI / Logic Change (Downstream Rebuilds)
    Dev->>Plan: Change constant in math_api.hpp (discovered via math.d)
    Plan->>Cache: Lookup compile:math fullKey (includes math_api.hpp SHA-256) -> MISS
    Plan->>Clang: Recompile math.o -> NEW outputContentDigest
    Plan->>Cache: Wave 1 link:app baseKey changes -> MISS -> relink app & re-run test:app

    Note over Dev,Link: Scenario C — Negative Include-Path Shadowing Invalidation
    Dev->>Plan: Create inc_override/val.hpp earlier in -I search order than inc_base/val.hpp
    Plan->>Cache: computeFullActionKeyWithDeps checks lstat(negativeDeps)
    Cache-->>Plan: lstat("inc_override/val.hpp") == 0 (ValidationFailed -> Cache MISS!)
    Plan->>Clang: Recompile against newly shadowing header & update discoveredDeps/negativeDeps
```

### 2.3 Cryptographic Versioning, Immutable Tags & Interleaved `ABABAB` Comparator

```mermaid
flowchart LR
    subgraph Identity["1. Cryptographic Build Identity"]
        GIT["Direct .git Reader\n(HEAD / worktree / packed-refs)"] --> SPEC["BuildVersionSpec\nsemver + gitCommit + dirtyTreeMerkle\n+ casRootDigest + shaderAbiVersion\n+ configSchemaDigest + hostPlatformId"]
        TREE["StatCache Tree Merkle\n('ORRA_TREE_MERKLE_V2')"] --> SPEC
        CFG["Config + Preset Schema Digest\n('ORRA_CONFIG_SCHEMA_V2')"] --> SPEC
    end

    subgraph Tagging["2. Immutable CAS Snapshot (BuildVersionManager)"]
        SPEC --> VALID["Validate Tag + Relative Paths\n+ Reject ASCII Case Collisions\n+ Verify Every CAS Blob SHA-256"]
        VALID --> LOCK["TwoPhaseJobLock\n(Coordinates w/ CAS GC)"]
        LOCK --> EXCL["renamex_np(RENAME_EXCL) mode 0444\nTAG.manifest.bin ('ORFM' + CRC32)\n+ TAG.manifest.json + fsyncParentDir"]
    end

    subgraph Restore["3. Zero-Copy Checkout"]
        EXCL --> CHECKOUT["materializeVersion(tag, dstDir)\nopenat(O_DIRECTORY | O_NOFOLLOW)\n+ fclonefileat(2) + SHA-256 Verify"]
    end

    subgraph AB["4. Interleaved ABABAB Comparator (OrraAbComparator)"]
        EXCL --> SANDBOX["mkdtemp(orra_ab_run_XXXXXX)\nIsolated warmup_k_{A,B} & pair_p_{A,B} dirs"]
        SANDBOX --> RUN["Warmup Pairs + N Measured Pairs\n(mt19937_64 optional per-pair A/B coin flip)\nIn-Process OR ProcessRunner (ru_maxrss)"]
        RUN --> STATS["Welch Two-Tailed t-Test + 95% CI\n+ Signed Tie-Adjusted Mann-Whitney U\n+ Exact Output SHA-256 Equivalence Gate"]
        STATS --> GATE["Scorecard (Markdown / RFC 8259 JSON)\nExit 0=PASS | 2=REGRESSION | 3=OUTPUT MISMATCH"]
    end
```

---

## 3. Soundness, Security & Concurrency Guarantees

Every caching, versioning, and process-execution invariant in `OrraDag.hpp` is verified by live adversarial tests in `OrraMetal/tests/OrraDagPipelineBenchTest.mm` (Suite 8):

### 3.1 Stat-Cache v2 & Pre/Post `fstat` Read Invariance (`StatCacheIndex`, `Sha256`)
- **Binary Envelope:** Persisted at `<index_root_relpath>/stat_cache.bin` with 24-byte `EnvelopeHeader` (`magic = 0x5354434Fu` `"OCTS"`, `version = 2`, IEEE-802.3 `fastCrc32`, payload length) written via `atomicWriteBytes` (`O_CREAT | O_EXCL` temp file -> `F_FULLFSYNC` -> `chmod` -> `rename` -> `fsyncParentDir`). Corrupt/missing index files reset cleanly on cold boot.
- **10-Field Stat Fingerprint (`FileStatEntry`):** Matches `dev`, `inode`, `mtimeSec`, `mtimeNsec`, `ctimeSec`, `ctimeNsec`, `birthtimeSec`, `birthtimeNsec`, `sizeBytes`, and `modeBits` (`0777` mask) plus non-zero `contentDigest`. Including `ctime` catches in-place overwrites even when an external tool preserves `inode`, `sizeBytes`, and restores nanosecond `mtime` via `utimensat(2)`.
- **Ambiguous-Timestamp Guard (`isSnapshotAmbiguous`):** If a file's `mtime` or `ctime` is `>= scanStart` (or `>= postTs` after hashing), the entry is neither trusted as a cache hit nor persisted into `stat_cache.bin`, eliminating sub-tick same-timestamp race windows.
- **Pre/Post `fstat` Read Invariance (`Sha256::hashFileWithStat`):** Opens the file once with `O_RDONLY | O_CLOEXEC`, snapshots `fstat(fd)` before reading, hashes via `hashFd(fd)`, calls `fstat(fd)` again after reading, and verifies `snapBefore == snapAfter && bytesRead == snapAfter.sizeBytes` (retrying up to 3 times before returning `DagStatus::IoError`).
- **Default Directory Exclusions (`scanTreeFast`):** Automatically skips `.git`, `Saved`, `build`, `__pycache__`, `DerivedData`, `.Trash`, `.vscode`, `.idea`, and `.DS_Store`.

### 3.2 Mid-Compile Mutation Guard (`OrraDagEngine::execute`)
- Before launching a missed node, `OrraDagEngine` captures `startRealtime = CLOCK_REALTIME`.
- After execution completes on the owner commit thread, it re-stats and re-hashes every declared input (`inputFiles`), every discovered depfile prerequisite (`discoveredDeps`, hashed once via `hashFileWithStat` to close TOCTOU), and checks `lstat() == ENOENT` for every negative shadow dependency (`negativeDeps`).
- If **any** input or dependency has `mtime >= startRealtime`, `ctime >= startRealtime`, a changed SHA-256/mode, or a newly created shadowing header, `mutatedDuringExec = true`:
  - Blobs are **never** published into CAS.
  - No record is inserted into `ActionCacheIndex` (`nr.cachePublished = false`).
  - `actionCache_.clearNodeLastOutput(node.id)` invalidates prior early-cutoff state, and an ephemeral unique `actionKey` prevents downstream false cache hits.

### 3.3 Toolchain, SDK & Environment Fingerprinting (`resolveToolchainSnapshot`)
- Captures all 10 build-affecting environment variables: `PATH`, `DEVELOPER_DIR`, `SDKROOT`, `MACOSX_DEPLOYMENT_TARGET`, `TOOLCHAINS`, `CPATH`, `CPLUS_INCLUDE_PATH`, `OBJC_INCLUDE_PATH`, `LIBRARY_PATH`, and `METAL_DEVICE_WRAPPER_TYPE` (merging per-node `node.env` overrides).
- Runs 4 parallel `xcrun` probes (`--find clang++`, `--show-sdk-path`, `-sdk macosx --find metal`, `-sdk macosx --find metallib`) and 2 parallel `--version` probes (`clang++`, `metal`), hashes `SDKSettings.json` (fallback `SDKSettings.plist`), and records `dev/inode/size/mtime/ctime` metadata for every resolved tool binary into `ORRA_TOOLCHAIN_DIGEST_V2`.
- Cached in-process keyed by `(compilerPath, relevantEnv)` and revalidated via fast `stat(2)` checks so upgrading Xcode or toggling `MACOSX_DEPLOYMENT_TARGET` immediately invalidates affected toolchain nodes without spawning `xcrun` per node.
- Direct invocation helpers (`clangxxBaseArgv()`, `metalBaseArgv()`, `metallibBaseArgv()`, `metalEnvOverrides()`) invoke resolved tool binaries directly with `-isysroot` / `SDKROOT`, eliminating per-TU `xcrun` wrapper latency.

### 3.4 Depfile Soundness & Negative Include-Path Shadowing
- **Strict Declared Depfiles:** If `node.depfilePath` is set, stale pre-existing depfiles are deleted prior to execution; missing, malformed, zero-prerequisite, or missing-file depfiles fail loudly with `DagStatus::ValidationFailed` instead of silently committing empty dependencies.
- **Working-Directory Resolution:** Relative `depfilePath` and relative entries inside `.d` files resolve against `resolveNodeCwd(node)` (`node.workingDir` or `repoRoot`).
- **Warm Restoration of Depfiles:** The `.d` file itself is stored in CAS (`ActionCacheRecord::depfileArtifact`) and restored on warm hits alongside outputs so subsequent `plan --changed` invocations retain full header visibility.
- **Negative Shadow Dependency Tracking (`computeNegativeShadowDeps`):** Parses include search order from `node.inputFiles.front().parent_path()` plus `-I`, `-isystem`, and `-iquote` flags in `node.argv`. For every discovered header resolved from search dir `k >= 1`, any higher-priority search dir `j < k` where the same relative header path does not currently exist (`lstat == ENOENT`) is recorded in `ActionCacheRecord::negativeDeps`. On cache lookup, if `lstat` finds that a previously absent higher-priority path now exists, `computeFullActionKeyWithDeps` immediately invalidates the cache hit.

### 3.5 Atomic Stage-Then-Hash CAS, Self-Healing & Fail-Closed GC
- **Zero-TOCTOU Stage-Then-Hash (`ContentAddressedStore::putFile`):** Snapshots the source artifact into `cas/tmp/stage.<pid>.<seq>` via `clonefile(2)` (or `open` + `copyFdToFd` + `F_FULLFSYNC`), hashes the staged snapshot directly via `Sha256::hashFd`, marks it read-only (`0444`), and publishes atomically to `cas/blobs/aa/bb/<hex>` via `renamex_np(RENAME_EXCL)` (with POSIX `link(2)` + `unlink(2)` fallback if `ENOTSUP`) + `fsyncParentDir`.
- **SHA-256 Self-Healing:** On `EEXIST`, verifies the existing blob's size **and** full SHA-256 (`verifyBlob`). If an existing blob is corrupted (even with identical byte length), `putFile` atomically replaces it with the freshly verified staged blob via `rename(2)` + `fsyncParentDir`.
- **Fail-Closed GC (`OrraDagEngine::garbageCollect` & `BuildVersionManager::collectPinnedDigests`):** Acquires `TwoPhaseJobLock` (coordinating with concurrent `tagVersion`), enumerates every `*.manifest.bin` under `versions_root_relpath`, validates its CRC32 envelope and cryptographic `manifestDigest`, and **aborts immediately (`DagStatus::CasCorrupt` / `IoError`) with 0 blobs evicted** if *any* pinned manifest is corrupt or unreadable. Active staging files under `cas/tmp/` receive a `60 s` (`kActiveStageGraceSec`) mtime grace window so concurrent `putFile` operations are never unlinked mid-staging.

### 3.6 Immutable Tags, Symlink-Safe Checkout & Process Group Isolation
- **Immutable Tags (`BuildVersionManager::tagVersion`):** Rejects invalid tag characters (`[A-Za-z0-9._+-]`, length `1..128`, no `..`), rejects unsafe/absolute/`..` artifact paths (`isSafeRelativeArtifactPath`), rejects duplicate **and ASCII case-insensitive colliding** relative artifact paths (protecting macOS case-insensitive APFS), verifies every artifact blob in CAS, writes `<tag>.manifest.bin` atomically with `renamex_np(RENAME_EXCL)` at mode `0444` (unless `allowOverwrite = true`), and rolls back `.manifest.bin` if `.manifest.json` fails to write.
- **Symlink-Safe Checkout (`materializeVersion` + `restoreToDirFd`):** Anchors `dstDir` via `open(..., O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC)`, walks every directory component with `openat(..., O_DIRECTORY | O_NOFOLLOW)` / `mkdirat`, verifies blob SHA-256 from `srcFd`, rejects existing symlink/directory targets via `fstatat(..., AT_SYMLINK_NOFOLLOW)`, and restores via `fclonefileat(2)` + `fchmodat(..., writableMode)` + atomic `renameat(2)`.
- **ProcessRunner Containment & Timeout Escalation (`ProcessRunner::run`):** Spawns with `POSIX_SPAWN_CLOEXEC_DEFAULT | POSIX_SPAWN_SETPGROUP` (`pgroup = 0`), explicitly inherits only `STDIN=/dev/null`, stdout/stderr pipes, and optional `inheritedLockFd` (`posix_spawn_file_actions_addinherit_np`), drains non-blocking pipes via `poll(2)`, reaps with `wait4(2)` (capturing macOS `ru_maxrss` in bytes), applies a `50 ms` post-exit pipe grace (`kPostExitPipeGraceNs`) before killing orphaned descendants, and on `timeoutMs` expiry sends `kill(-pid, SIGTERM)` -> `50 ms` grace -> unconditional `kill(-pid, SIGKILL)` to the entire process group.
- **Two-Phase Project Lock (`TwoPhaseJobLock`):** Warm cache hits that do not touch the workspace never acquire `job_lock_relpath` (`AliceSlop/Saved/UnrealJob.lock`). If a wave mutates workspace files or has `requiresGpuOrCompileLock = true` misses, `TwoPhaseJobLock::acquire` checks `ORRA_JOB_FD` via `fstat` (`st_dev`/`st_ino`) to cleanly inherit a lock held by `Tools/serial-unreal.py` (or acquires `flock(LOCK_EX)` and clears `FD_CLOEXEC` so child tool invocations inherit `ORRA_JOB_FD`).

---

## 4. Complete CLI Reference (`Saved/OrraMetal/orra-dag`)

Build the standalone native CLI binary via `OrraMetal/Makefile`:

```sh
Tools/orra lock -- make -f OrraMetal/Makefile Saved/OrraMetal/orra-dag
```

**Global Syntax:**

```sh
Saved/OrraMetal/orra-dag [--root <repo_root>] <command> [options]
```

- `--root <repo_root>`: Overrides automatic repo-root discovery (otherwise walks up to 6 parent directories looking for `OrraMetal/Engine/Config`).
- Startup config loading: Loads `<repo_root>/OrraMetal/Engine/Config/Build/orra_dag_config.json` strictly via `ConfigRegistry` when present (failing loudly with exit code `1` on any schema/type/range error), or falls back to `OrraDagConfig{}` defaults in standalone directories without `OrraMetal/Engine/Config`.

### Subcommand Reference Table

| Command | Exact Flags & Defaults | Exit Codes | Behavior & Output |
| --- | --- | --- | --- |
| `plan` | `[--changed] [--files a,b]` | `0` ok, `1` error | Scans `OrraMetal/` via `getattrlistbulk(2)` + StatCache v2, populates default Engine DAG, optionally filters by `--files` or `git status --porcelain` (`--changed`), and prints file/dir counts, Tree/Graph Merkle digests, affected nodes, and parallel execution waves. |
| `build` | `[--target <id>]...` (default: `pack:engine_orrapak`) | `0` ok, `1` error | Executes the requested DAG targets (plus transitive dependencies) with wave hashing, CAS `clonefile`, early cutoff, and lazy two-phase `flock`. Prints `total`, `executed`, `casHits`, `earlyCutoff`, `clonefileRestores`, `totalMs`, `lockAcquired`. |
| `shaders` | `--files <a.metal,b.metal>` (required), `[--out <metallib>]` (default `Saved/OrraDag/artifacts/Engine.metallib`), `[--archive <path>]`, `[--no-prewarm]` | `0` ok, `1` error | Compiles each `.metal` incrementally to `.air` (with `-MMD -MF` + `MetalAir` & `ClangModules` CacheVolumes), links `<metallib>`, and unless `--no-prewarm` prewarms every non-function-constant compute kernel into a serialized `MTLBinaryArchive` and verifies `MTLPipelineOptionFailOnBinaryArchiveMiss`. |
| `cook` | `[--out <bundle.orck>]` (default `Saved/OrraDag/artifacts/cooked.orck`), `[--pak <out.orrapak>]`, `[--meshes N]` (`4`), `[--materials M]` (`2`) | `0` ok, `1` error | Runs in-process `CookBundleBuilder` + `AssetValidator`, commits `.orck` to CAS, and optionally packs & verifies LZFSE `.orrapak`. |
| `bake` | `[--out <tile.orst>]` (default `Saved/OrraDag/artifacts/tile_0_0.orst`), `[--tile X,Y]` (`0,0`), `[--lod L]` (`0`) | `0` ok, `1` error | Runs in-process `StaticTileCooker` QBVH4 bake, validates CRC32 & `OffsetPtr` bounds via `SpatialRingStreamer::validateStaticTileBlob`, and commits `.orst` to CAS. |
| `validate` | *(none)* | `0` ok, `1` error | Runs strict RFC 8259 validation across all `OrraMetal/Engine/Config/**/*.json` (plus typed `OrraDagConfig`) and deep schema audit of all `OrraMetal/Engine/Presets/` directory & catalog presets in parallel on 18 cores; prints `config_schema_digest`. |
| `test` | `[--changed \| --all]` (default `--all`), `[--filter S]`, `[--plan-only]` | `0` pass, `1` error/empty selection, or failing test exit code | Discovers standalone pure-Engine tests (`OrraDag*`, `Orra*`, `*Config*`, `*Preset*`, `*Streaming*`) in `OrraMetal/tests/`, registers `build_test:<stem>` + `test:<stem>` nodes, selects affected/filtered tests, and either prints the plan (`--plan-only`) or builds and executes memoized tests. |
| `version` | `[--major M]` (`1`), `[--minor m]` (`0`), `[--patch p]` (`0`), `[--pre TAG]`, `[--emit-header <OrraBuildInfo.h>]` | `0` ok, `1` error | Computes `BuildVersionSpec` (`semver`, `.git` short SHA, `treeMerkle`, `configSchemaDigest`, `shader_abi`, `host`) and optionally emits deterministic `OrraBuildInfo.h` with early-cutoff write suppression (`updated` vs `unchanged - early cutoff`). |
| `tag` | `<name> [--artifact <path>]...` \| `--list` \| `--diff <tagA> <tagB>` | `0` ok, `1` error | Ingests artifacts into CAS and creates an immutable `RENAME_EXCL` named build manifest, lists all pinned tags sorted lexicographically, or computes a byte/digest `ManifestDiff` between two tags. |
| `checkout-artifact` | `<tag> <dst_dir>` | `0` ok, `1` error | Materializes every artifact in `<tag>` beneath `<dst_dir>` using `openat(O_NOFOLLOW)` containment and zero-copy APFS `fclonefileat(2)` with SHA-256 verification. |
| `ab` | `--label-a A --cmd-a <cmd> --label-b B --cmd-b <cmd> [--tag-a T1 --tag-b T2] [--artifact-a P1 --artifact-b P2] [--no-verify-output] [--randomize-order \| --no-randomize-order] [--warmup N] [--trials N] [--max-regression PCT] [--json]` | **`0`** PASS, **`1`** error, **`2`** regression detected, **`3`** output equivalence violation | Runs isolated `mkdtemp` interleaved `ABABAB` trials (optionally materializing tagged CAS builds into each sandbox), evaluates Welch t-test + directional Mann-Whitney U + SHA-256 output equivalence, and emits Markdown scorecard or RFC 8259 JSON (`--json`). |
| `gc` | `[--max-gib G]` (default from `max_cas_gib`, valid `[0, 1048576]`) | `0` ok, `1` error | Acquires `TwoPhaseJobLock`, collects all pinned digests fail-closed, sweeps stale `>60 s` staging files, and LRU-evicts oldest unpinned blobs until `remainingBytes <= budget`. |
| `bench` | `[--iterations N]` (default `5`, must be `>= 1`) | `0` ok, `1` error | Runs 1 cold + `N` warm StatCache scans over `OrraMetal/` and prints `cold_scan_ms`, `warm_p50_ms`, `warm_min_ms`, `warm_max_ms`. |
| `graph` | `[--out <dag.dot>]` (default stdout) | `0` ok, `1` error | Exports the default Engine build DAG in Graphviz DOT (`digraph OrraDag`). |

### Copy-Paste CLI Workflow Examples

```sh
# 1. Inspect changed files and affected DAG waves after editing a header or config:
Saved/OrraMetal/orra-dag plan --changed

# 2. Build the default cooked/baked/packaged Engine bundle (lock-free on warm cache hit):
Saved/OrraMetal/orra-dag build

# 3. Incrementally compile standalone Metal shaders into Engine.metallib + verified MTLBinaryArchive:
Saved/OrraMetal/orra-dag shaders \
  --files OrraMetal/Engine/Render/EngineFrameRenderer.metal \
  --out Saved/OrraMetal/Engine.metallib \
  --archive Saved/OrraMetal/EnginePso.metalarchive

# 4. Validate all Engine configs + 3,643 presets in-process on 18 cores:
Saved/OrraMetal/orra-dag validate

# 5. Build & run only Engine tests affected by current git modifications:
Saved/OrraMetal/orra-dag test --changed

# 6. Emit cryptographic OrraBuildInfo.h (early-cutoff skips rewrite if unchanged) & pin an immutable tag:
Saved/OrraMetal/orra-dag version --major 1 --minor 2 --patch 0 --pre rc1 \
  --emit-header Saved/OrraDag/generated/OrraBuildInfo.h
Saved/OrraMetal/orra-dag tag release-1.2.0-rc1 \
  --artifact Saved/OrraMetal/Engine.metallib \
  --artifact Saved/OrraDag/artifacts/engine_bundle.orrapak

# 7. Compare two tagged releases & zero-copy checkout an older build into a scratch directory:
Saved/OrraMetal/orra-dag tag --diff release-1.1.0 release-1.2.0-rc1
Saved/OrraMetal/orra-dag checkout-artifact release-1.1.0 /tmp/orra_restore_1_1_0

# 8. Run a statistically gated interleaved A/B comparison with exact output verification:
Saved/OrraMetal/orra-dag ab \
  --label-a baseline --cmd-a "./Saved/OrraMetal/orra-dag cook --out out.orck" --artifact-a out.orck \
  --label-b candidate --cmd-b "./Saved/OrraMetal/orra-dag cook --out out.orck" --artifact-b out.orck \
  --warmup 2 --trials 10 --max-regression 5.0

# 9. Garbage-collect unpinned CAS blobs down to 8 GiB while protecting every tagged release:
Saved/OrraMetal/orra-dag gc --max-gib 8.0
```

---

## 5. Complete C++20 Programmatic API Cookbook

### 5.1 Initializing `OrraDagEngine` from Mirrored Config + Building a Multi-Wave C++ / Metal / In-Process DAG

```cpp
#include "Engine/Build/OrraDag.hpp"
#include "Engine/Core/Config.hpp"
#include <iostream>

using namespace engine::build;

int runIncrementalEngineBuild( const std::filesystem::path& repoRoot ) {
    // 1. Load mirrored OrraMetal/Engine/Config/Build/orra_dag_config.json with optional partial override:
    engine::core::ConfigRegistry registry( repoRoot / "OrraMetal" );
    registry.setEngineOverrideJson( "Build/OrraDag", R"({"max_parallel_jobs": 18, "enable_early_cutoff": true})" );

    OrraDagEngine dag;
    if ( auto st = dag.initializeFromConfig( repoRoot, registry ); !st ) {
        std::cerr << st.error().format() << "\n";
        return 1;
    }

    // 2. Build or reuse persistent Engine PCH inside CacheVolumeKind::EnginePch:
    auto pchPath = dag.buildOrReuseEnginePch(
        repoRoot / "OrraMetal/Engine/Core/Engine.hpp",
        { repoRoot / "OrraMetal", repoRoot / "OrraMetal/Engine/Core" } );
    if ( !pchPath ) {
        std::cerr << pchPath.error().format() << "\n";
        return 1;
    }

    // 3. Register a C++20 compile node (-MMD -MF depfile + ThinLTO/ClangModules cache volumes):
    dag.clearGraph();
    DagNodeSpec compileNode{};
    compileNode.id = "cxx:sim_core";
    compileNode.kind = NodeKind::CxxCompile;
    compileNode.inputFiles = { "src/sim_core.cpp" };
    compileNode.outputFiles = { "Saved/OrraDag/obj/sim_core.o" };
    compileNode.depfilePath = "Saved/OrraDag/obj/sim_core.d";
    compileNode.requiresGpuOrCompileLock = true;
    compileNode.allowEarlyCutoff = true;
    compileNode.cacheVolume = CacheVolumeKind::ClangModules;
    compileNode.toolFingerprint = "clang++20-O3";
    compileNode.argv = dag.clangxxBaseArgv();
    compileNode.argv.insert( compileNode.argv.end(), {
        "-std=" + dag.config().defaultCxxStd,
        dag.config().defaultOptFlag,
        "-include-pch", pchPath.value().string(),
        "-I" + ( repoRoot / "OrraMetal" ).string(),
        "-MMD", "-MF", ( repoRoot / "Saved/OrraDag/obj/sim_core.d" ).string(),
        "-c", ( repoRoot / "src/sim_core.cpp" ).string(),
        "-o", ( repoRoot / "Saved/OrraDag/obj/sim_core.o" ).string(),
    } );
    (void)dag.addNode( std::move( compileNode ) );

    // 4. Register a downstream Link node using persistent CacheVolumeKind::ThinLto flags:
    DagNodeSpec linkNode{};
    linkNode.id = "link:sim_app";
    linkNode.kind = NodeKind::Link;
    linkNode.deps = { "cxx:sim_core" };
    linkNode.outputFiles = { "Saved/OrraDag/bin/sim_app" };
    linkNode.requiresGpuOrCompileLock = true;
    linkNode.cacheVolume = CacheVolumeKind::ThinLto;
    linkNode.toolFingerprint = "clang++20-thinlto";
    linkNode.argv = dag.clangxxBaseArgv();
    for ( const auto& f : dag.thinLtoLinkFlags() )
        linkNode.argv.push_back( f );
    linkNode.argv.insert( linkNode.argv.end(), {
        ( repoRoot / "Saved/OrraDag/obj/sim_core.o" ).string(),
        "-o", ( repoRoot / "Saved/OrraDag/bin/sim_app" ).string(),
    } );
    (void)dag.addNode( std::move( linkNode ) );

    // 5. Execute waves: comment edits in sim_core.cpp compile 1 TU & skip link:sim_app via early cutoff!
    auto buildRes = dag.execute( { std::string( "link:sim_app" ) } );
    if ( !buildRes ) {
        std::cerr << buildRes.error().format() << "\n";
        return 1;
    }
    const BuildStats& st = buildRes.value();
    std::cout << "executed=" << st.executedNodes
              << " casHits=" << st.casHits
              << " earlyCutoff=" << st.earlyCutoffSkips
              << " clonefileRestores=" << st.clonefileRestores << "\n";
    return 0;
}
```

### 5.2 Cryptographic Versioning, `OrraBuildInfo.h` Emission, Immutable Tagging & Diffing

```cpp
// Scan source tree and validate Engine configs/presets to derive cryptographic digests:
auto scanRes = dag.scanRepository( "OrraMetal" );
auto cfgDigestRes = dag.validateConfigsAndPresetsInProcess( true );

BuildVersionSpec ver = dag.versions().makeVersionSpec(
    1u, 3u, 0u, "beta.1",
    scanRes.value().second.treeMerkleDigest,
    Digest256{}, // Automatically computed from sorted artifacts inside tagVersion()
    dag.config().shaderAbiVersion,
    cfgDigestRes.value() );

// Ingest built artifacts into CAS and publish an immutable RENAME_EXCL snapshot:
auto art = dag.cas().putFile( repoRoot / "Saved/OrraMetal/Engine.metallib", "shaders/Engine.metallib" );
auto manifestRes = dag.versions().tagVersion(
    "v1.3.0-beta.1", ver,
    { ManifestArtifactEntry{ art.value().relPath, art.value().blobDigest,
                             art.value().sizeBytes, art.value().modeBits, "metallib:Engine" } },
    /*allowOverwrite=*/false );

// Emit deterministic OrraBuildInfo.h (returns false and skips disk write if SHA-256 unchanged):
auto headerChanged = BuildVersionManager::emitBuildInfoHeader(
    manifestRes.value(), repoRoot / "Saved/OrraDag/generated/OrraBuildInfo.h" );

// Diff two tags & zero-copy clonefile checkout into an isolated directory:
auto diff = dag.versions().diffManifests( "v1.2.0", "v1.3.0-beta.1" );
uint32_t cloneCount = 0u;
auto restoredCount = dag.versions().materializeVersion( "v1.3.0-beta.1", "/tmp/orra_v130", &cloneCount );
```

### 5.3 Statistical Interleaved `ABABAB` Comparison (In-Process & External Variants)

```cpp
AbBenchConfig abCfg{};
abCfg.warmupTrials = dag.config().abWarmupTrials;         // default: 2
abCfg.measuredTrials = dag.config().abMeasuredTrials;     // default: 10 (must be >= 2)
abCfg.maxRegressionPct = dag.config().abMaxRegressionPct; // default: 5.0%
abCfg.significanceAlpha = dag.config().abSignificanceAlpha; // default: 0.05
abCfg.verifyOutputEquivalence = true;
abCfg.randomizeOrderPerPair = true;
abCfg.workRoot = repoRoot / dag.config().abWorkRootRelPath;

// In-process variant A vs variant B (each trial receives a fresh isolated sandboxDir):
AbVariantSpec varA{};
varA.label = "baseline_scalar";
varA.inProcessRunner = []( const std::filesystem::path& sandboxDir ) -> DagResult<AbInProcessTrialOutput> {
    (void)sandboxDir;
    const Digest256 digest = Sha256::hashString( "deterministic_payload" );
    return dagOk<AbInProcessTrialOutput>( AbInProcessTrialOutput{ digest, 21u, 0 } );
};

AbVariantSpec varB{};
varB.label = "candidate_neon";
varB.inProcessRunner = []( const std::filesystem::path& sandboxDir ) -> DagResult<AbInProcessTrialOutput> {
    (void)sandboxDir;
    const Digest256 digest = Sha256::hashString( "deterministic_payload" );
    return dagOk<AbInProcessTrialOutput>( AbInProcessTrialOutput{ digest, 21u, 0 } );
};

auto cmp = dag.abComparator().compare( varA, varB, abCfg );
if ( cmp ) {
    std::cout << cmp.value().toMarkdownScorecard();
    if ( !cmp.value().passed() ) {
        // Fails on EITHER statistically significant slowdown > maxRegressionPct OR output digest mismatch!
    }
}
```

#### Exact Statistical Regression Gate Logic (`OrraAbComparator::evaluateTimings`)
- **Welch's Two-Tailed t-Test:** Computes `welchT = (meanB - meanA) / sqrt(sA^2/nA + sB^2/nB)`, Welch–Satterthwaite degrees of freedom `welchDf`, exact two-tailed `welchPValue` via regularized incomplete beta (`betacf` / `regularizedIncompleteBeta`), and exact 95% confidence interval `[ci95LowMs, ci95HighMs]`.
- **Signed, Tie-Adjusted Mann-Whitney U Test:** Computes exact rank sum with tie correction (`tieSum = sum(c^3 - c)`), continuity-corrected normal approximation `z = max(0, |U_B - mu| - 0.5) / sqrt(var)`, and directional sign `mannWhitneySlowerDirection = (U_B > mu)`.
- **Directional Consistency Guard:** A faster-ranked `B` distribution (`U_B <= mu`) can **never** trigger a slowdown regression even when an outlier inflates `meanB` (verified by the Codex B20 counterexample in `OrraDagPipelineBenchTest.mm` Suite 8.7):
  - `welchSlowdown = (deltaPct > maxRegressionPct) && (welchT > 0) && (welchPValue < significanceAlpha)`
  - `mwSlowdown = (medianDeltaPct > maxRegressionPct) && mannWhitneySlowerDirection && (mannWhitneyPValue < significanceAlpha * 0.5)`
  - `regressionDetected = welchSlowdown || mwSlowdown || outputEquivalenceViolation`

---

## 6. Complete Mirrored Config Reference (`orra_dag_config.json`)

**File:** `OrraMetal/Engine/Config/Build/orra_dag_config.json`  
**Registry Path:** `"Build/OrraDag"` (`OrraDagConfig::loadDefaultConfig(registry)`)  
**Validation:** Strict RFC 8259 (`r.finishStrict()` rejects unknown keys, type mismatches, `NaN`/`Inf`, absolute paths, or `..` path traversal on all `*_relpath` keys).

| JSON Key | C++ Field (`OrraDagConfig`) | Type | Default | Valid Range / Values | Runtime Effect |
| --- | --- | --- | --- | --- | --- |
| `schema_version` | `schemaVersion` | `uint32_t` | `1` | `1` | Schema compatibility guard |
| `cas_root_relpath` | `casRootRelPath` | `string` | `"Saved/OrraDag/cas"` | Non-empty relpath, no `..` | Root for sharded `blobs/` and `tmp/` staging |
| `index_root_relpath` | `indexRootRelPath` | `string` | `"Saved/OrraDag/index"` | Non-empty relpath, no `..` | Root for `stat_cache.bin` (`OCTS`) and `action_cache.bin` (`OCCA`) |
| `volumes_root_relpath` | `volumesRootRelPath` | `string` | `"Saved/OrraDag/volumes"` | Non-empty relpath, no `..` | Root for the 5 persistent mutable `CacheVolumeKind` dirs |
| `versions_root_relpath` | `versionsRootRelPath` | `string` | `"Saved/OrraDag/versions"` | Non-empty relpath, no `..` | Root for immutable `<tag>.manifest.{bin,json}` files |
| `ab_work_root_relpath` | `abWorkRootRelPath` | `string` | `"Saved/OrraDag/ab"` | Non-empty relpath, no `..` | Parent directory for `mkdtemp` isolated `ABABAB` trial sandboxes |
| `job_lock_relpath` | `jobLockRelPath` | `string` | `"AliceSlop/Saved/UnrealJob.lock"` | Non-empty relpath, no `..` | Shared two-phase `flock(2)` file (compatible with `Tools/serial-unreal.py`) |
| `max_cas_gib` | `maxCasGib` | `double` | `32.0` | `[0.01, 4096.0]` | Default LRU CAS byte budget for `orra-dag gc` |
| `max_parallel_jobs` | `maxParallelJobs` | `uint32_t` | `18` | `[1, 256]` | Max concurrent node executions per DAG wave on `AllCoreTeam` |
| `max_hash_threads` | `maxHashThreads` | `uint32_t` | `18` | `[1, 256]` | Max concurrent SHA-256 hashing & preset audit workers |
| `enable_early_cutoff` | `enableEarlyCutoff` | `bool` | `true` | `bool` | Uses upstream `outputContentDigest` instead of `actionKey` when nodes allow early cutoff |
| `enable_apfs_clonefile` | `enableApfsClonefile` | `bool` | `true` | `bool` | Enables zero-copy APFS `clonefile(2)` / `fclonefileat(2)` on CAS ingest and restore |
| `enable_pch_volume` | `enablePchVolume` | `bool` | `true` | `bool` | Persists compiled Engine `.pch` files inside `volumes/engine_pch` |
| `enable_clang_modules_volume` | `enableClangModulesVolume` | `bool` | `true` | `bool` | Persists Clang/Metal PCM modules via `-fmodules-cache-path=...` |
| `enable_thin_lto_volume` | `enableThinLtoVolume` | `bool` | `true` | `bool` | Emits `-flto=thin -Wl,-cache_path_lto,<vol>` via `thinLtoLinkFlags()` |
| `enable_metal_air_volume` | `enableMetalAirVolume` | `bool` | `true` | `bool` | Persists per-shader `.air` and `.d` files inside `volumes/metal_air` |
| `enable_metal_binary_archive` | `enableMetalBinaryArchive` | `bool` | `true` | `bool` | Prewarms and verifies `MTLBinaryArchive` in `buildIncrementalShaderPipeline()` |
| `enable_two_phase_flock` | `enableTwoPhaseFlock` | `bool` | `true` | `bool` | Lazily acquires `job_lock_relpath` on compile/GPU misses, workspace writes, tags, and GC |
| `shader_abi_version` | `shaderAbiVersion` | `uint32_t` | `1` | `[1, 65535]` | Mixed into every node's `baseKey` and `BuildVersionSpec` to force shader rebuilds on ABI bumps |
| `stat_cache_max_entries` | `statCacheMaxEntries` | `uint32_t` | `262144` | `[1024, 16777216]` | Capacity cap for persisted `stat_cache.bin` |
| `action_cache_max_entries` | `actionCacheMaxEntries` | `uint32_t` | `131072` | `[256, 16777216]` | Capacity cap for persisted `action_cache.bin` |
| `ab_warmup_trials` | `abWarmupTrials` | `uint32_t` | `2` | `[0, 1000]` | Default interleaved warmup pairs before `orra-dag ab` timing starts |
| `ab_measured_trials` | `abMeasuredTrials` | `uint32_t` | `10` | `[2, 10000]` | Default measured pairs for Welch t-test and Mann-Whitney U |
| `ab_max_regression_pct` | `abMaxRegressionPct` | `double` | `5.0` | `[0.0, 500.0]` | Maximum allowed statistically significant slowdown percentage before gate fails |
| `ab_significance_alpha` | `abSignificanceAlpha` | `double` | `0.05` | `[1e-6, 0.5]` | Two-tailed Welch alpha (`alpha / 2` used for directional Mann-Whitney U) |
| `process_timeout_ms` | `processTimeoutMs` | `uint32_t` | `120000` | `[100, 3600000]` | Subprocess timeout before process-group `SIGTERM` -> `SIGKILL` escalation |
| `compiler_path` | `compilerPath` | `string` | `"/usr/bin/xcrun"` | Non-empty string | Tool discovery driver used by `resolveToolchainSnapshot()` |
| `default_cxx_std` | `defaultCxxStd` | `string` | `"c++20"` | `"c++20"` \| `"c++23"` | C++ language standard for PCH and test DAG compilation |
| `default_opt_flag` | `defaultOptFlag` | `string` | `"-O3"` | Non-empty string | Optimization flag for PCH and test DAG compilation |
| `default_metal_math_mode` | `defaultMetalMathMode` | `string` | `"safe"` | `"safe"` \| `"fast"` \| `"relaxed"` | Passed as `-fmetal-math-mode=<mode>` to `metal -c` |
| `default_metal_fp32_mode` | `defaultMetalFp32Mode` | `string` | `"fast"` | `"fast"` \| `"precise"` | Passed as `-fmetal-math-fp32-functions=<mode>` to `metal -c` |

### Partial JSON Override Recipe

Never edit `OrraMetal/Engine/Config/Build/orra_dag_config.json` for machine-local tuning. Drop a minimal partial JSON file at `<OverrideRoot>/Build/orra_dag_config.json` and point `ORRA_CONFIG_OVERRIDES=<OverrideRoot>` (or call `registry.setEngineOverrideJson("Build/OrraDag", ...)`):

```json
{
  "max_cas_gib": 64.0,
  "max_parallel_jobs": 12,
  "ab_measured_trials": 20,
  "default_metal_fp32_mode": "precise"
}
```

---

## 7. Apple M5 Max vs. Unreal Engine 5.9 UBT Benchmark & Reproducible Protocol

### Live Measured Apple M5 Max Scorecard (`arm64 | Apple M5 Max 18C CPU / 40C GPU / 128 GiB UMA`)

Measured live via `ORRA_UE59_BASELINE_JSON=... Tools/orra lock -- ./Saved/OrraMetal/OrraDagPipelineBenchTest` against an isolated live Apple M5 Max Unreal Engine 5.9 UBT+UBA (`BenchProjEditor Mac Development`) baseline captured on the same machine:

| Workload Axis | Measured UE 5.9 UBT (ms) | Measured `OrraDag` (ms) | Live Speedup | M5 Max Gate |
| --- | ---: | ---: | ---: | --- |
| **Warm No-Op** (median of 5, lock-free, `0` executed) | `2,880.34` | **`6.14`** | **`469.5×`** | `< 15.0 ms` (PASS) |
| **Simple Change — Non-ABI / Comment Edit** (Buck2 early cutoff: `1` TU compiled, `0` relink, `0` test re-run) | `8,459.60` | **`48.33`** | **`175.1×`** | `< 60.0 ms` (PASS) |
| **Simple Change — 1-TU Logic Edit + Link + Live Test** (`3` nodes executed) | `8,459.60` | **`258.93`** | **`32.7×`** | `< 380.0 ms` (PASS) |
| **Complex Multi-Domain Change** (`19` nodes: 4 C++ TUs, 2 links, 2 live tests, 2 Metal shaders -> `.metallib` -> live `MTLBinaryArchive`, 233 configs + 3,643 presets, `.orck` cook, 4 QBVH4 `.orst` tiles, LZFSE `.orrapak`) | `10,867.90` | **`512.94`** | **`21.2×`** | `< 550.0 ms` (PASS) |

> **Additional Live Apple M5 Max Micro-Benchmarks (from the same `OrraDagPipelineBenchTest` run):**
> - **Repository Tree Scan (`4,650` files in `OrraMetal/`):** `116.69 ms` cold (`18`-core hardware SHA-256) -> **`7.44 ms`** warm (`getattrlistbulk(2)` + `StatCacheIndex` v2).
> - **Lock-Free APFS `clonefile(2)` CAS Restore (`3` clones):** **`1.74 ms`**.
> - **Incremental 1-Shader Metal Edit (`4`-shader pipeline):** `1/4` `.air` recompiled, `.metallib` link **`13.40 ms`**, `MTLBinaryArchive` prewarm **`18.28 ms`**, `MTLPipelineOptionFailOnBinaryArchiveMiss` PSO cache hit **`65.50 µs`**.
> - **Atomic Cryptographic Version Rollback (`4` APFS clones + SHA-256 verification):** **`0.703 ms`**.
> - **Baseline Note:** The UE 5.9 UBT `complex_change_ms` (`10,867.90 ms`) measures C++ compilation + linking alone, while `OrraDag`'s `512.94 ms` executes the entire 19-node multi-domain graph including Metal shader compilation, live `MTLBinaryArchive` prewarm, strict validation of all 233 Engine configs and 3,643 presets, `.orck` cooking, 4 QBVH4 `.orst` tile bakes, and LZFSE `.orrapak` packaging.

### Reproducible `ORRA_UE59_BASELINE_JSON` Head-to-Head Protocol

`OrraMetal/tests/OrraDagPipelineBenchTest.mm` (Suite 7, `testLivePipelineBenchmarkAndOptionalUe59Baseline`) contains **zero hardcoded UE 5.9 timings**. It exercises a realistic multi-domain DAG (Engine PCH, 4 C++20 TUs, 2 linked executables + test nodes, 4 Metal `.air` shaders -> `.metallib` -> live `MTLBinaryArchive`, in-process strict RFC 8259 Engine/Config + 3,643 Preset audit, spec-driven `.orck` cooking, 4 parallel `.orst` QBVH4 tile bakes, and LZFSE `.orrapak` packaging) across four live workloads:

1. **Warm No-Op (median of 5 lock-free runs):** `executedNodes == 0`, `lockAcquired == false` (M5 Max budget gate: `< 15.0 ms`).
2. **Simple Change — Non-ABI / Comment Edit (Buck2 Early Cutoff):** Recompiles 1 TU, skips downstream link & test (`executedNodes == 1`, `earlyCutoffSkips >= 2`; M5 Max budget gate: `< 60.0 ms`).
3. **Simple Change — 1-TU Logic Edit + Link + Test:** Recompiles 1 TU with PCH, relinks `app_a`, executes `test:app_a` (`executedNodes == 3`; M5 Max budget gate: `< 380.0 ms`).
4. **Complex Multi-Domain Change:** Edits all 4 C++ units + 2 Metal shaders + `world_cook_spec.json` (`mesh_count`, `material_count`, `tile_lod`, `tile_offset_x`), executing `>= 17` nodes including live `MTLBinaryArchive` rebuild (M5 Max budget gate: `< 550.0 ms`).

To run a live head-to-head comparison against a freshly measured UE 5.9 UnrealBuildTool (UBT) baseline on the same Apple Silicon machine, supply a strict JSON file via `ORRA_UE59_BASELINE_JSON`:

```json
{
  "noop_ms": 0.0,
  "simple_change_ms": 0.0,
  "complex_change_ms": 0.0,
  "source": "live-m5-max-ubt-capture"
}
```

*(Replace the `0.0` placeholder entries with your machine's measured UBT durations in milliseconds; `OrraDagPipelineBenchTest` requires every timing key in `[0.01, 1e9]` and a non-empty `"source"` provenance string.)*

```sh
ORRA_UE59_BASELINE_JSON=/path/to/measured_ue59_baseline.json \
  Tools/orra lock -- ./Saved/OrraMetal/OrraDagPipelineBenchTest
```

---

## 8. Decision Tree & Troubleshooting Playbook

### Command Selection Decision Tree

```mermaid
flowchart TD
    Q["What developer or CI task do you need?"] --> A{"Inspect impacted targets\nwithout executing?"}
    A -- "Yes" --> CMD_PLAN["orra-dag plan --changed\n(or --files a,b)"]
    A -- "No" --> B{"Rebuild Engine shaders\n+ MTLBinaryArchive?"}
    B -- "Yes" --> CMD_SHADERS["orra-dag shaders --files ...\n--out Engine.metallib --archive ..."]
    B -- "No" --> C{"Validate configs/presets,\ncook .orck, or bake .orst?"}
    C -- "Yes" --> CMD_ASSET["orra-dag validate | cook | bake\n(or orra-dag build for full bundle)"]
    C -- "No" --> D{"Run fast incremental\nEngine unit tests?"}
    D -- "Yes" --> CMD_TEST["orra-dag test --changed\n(or --all / --filter SUBSTR)"]
    D -- "No" --> E{"Pin release, diff tags,\nor restore historical build?"}
    E -- "Yes" --> CMD_VER["orra-dag version / tag / checkout-artifact"]
    E -- "No" --> F{"Settle a perf or build\nvariant choice with stats?"}
    F -- "Yes" --> CMD_AB["orra-dag ab --label-a ... --label-b ...\n(Exit 0=PASS, 2=REGRESSION, 3=MISMATCH)"]
    F -- "No" --> CMD_GC["orra-dag gc --max-gib GIB\n(or orra-dag bench / graph)"]
```

### Troubleshooting & `DagStatus` Diagnostic Matrix

| Symptom / `DagStatus` | Root Cause | Verification & Exact Fix |
| --- | --- | --- |
| **`DagStatus::ConfigError`** on startup | Malformed RFC 8259 JSON, unknown key, out-of-range numeric value, or unsafe absolute/`..` `*_relpath` in `orra_dag_config.json` or an override file. | Inspect stderr for the exact file/key/line from `ConfigError::format()`. Ensure every `*_relpath` is strictly relative without `..` and `default_metal_fp32_mode` is `"fast"` or `"precise"`. |
| **`DagStatus::CycleDetected` / `NodeNotFound`** | Circular `deps` edge in registered DAG or misspelled upstream node ID. | Export Graphviz DOT via `orra-dag graph --out dag.dot` (or `dag.exportGraphDot()`) to inspect edges and verify every ID in `node.deps` was registered via `addNode()`. |
| **`DagStatus::ValidationFailed`** on C++/Metal compile node | Declared `depfilePath` was not written by the compiler, produced zero prerequisites, referenced a missing file, or a higher-priority `-I` directory created a shadowing header. | Verify `-MMD -MF <depfilePath>` matches `node.depfilePath` relative to `node.workingDir`. Check for accidental duplicate header names earlier in `-I`/`-isystem`/`-iquote`. |
| **Unexpected cache miss (`cachePublished == false`)** | Input or discovered header was modified during execution (`mtime/ctime >= startRealtime`) or toolchain env (`MACOSX_DEPLOYMENT_TARGET`, `SDKROOT`, Xcode update) changed. | Wait for editors/watchers to finish saving before re-running; verify `dag.toolchainDigest()` stability across shells (`env | grep -E 'SDKROOT|DEVELOPER_DIR|MACOSX_DEPLOYMENT_TARGET'`). |
| **`DagStatus::CasCorrupt`** during `orra-dag gc` | One or more `*.manifest.bin` files under `versions_root_relpath` failed CRC32 envelope or cryptographic `manifestDigest` verification. GC intentionally **aborted fail-closed** with `0` blobs evicted. | Identify the failing manifest path in `DagError::context`, verify whether disk corruption or an incomplete external copy occurred, restore or remove the corrupt manifest explicitly, then re-run `orra-dag gc`. |
| **`DagStatus::VersionAlreadyExists`** on `orra-dag tag` | Immutable tags use `renamex_np(RENAME_EXCL)` and refuse silent overwrite by design. | Pick a new monotonic tag name (e.g. `v1.2.1` or `v1.2.0-rc2`), or pass `allowOverwrite = true` explicitly via the C++ `BuildVersionManager::tagVersion()` API only in disposable test workspaces. |
| **`DagStatus::InvalidArgument`** on `checkout-artifact` | Destination directory or an intermediate component inside `<dst_dir>` is a symlink, or manifest contains a colliding/traversal path. | Point `checkout-artifact` at a clean real directory without symlinked subtrees (`openat(O_NOFOLLOW)` blocks all symlink escapes). |
| **`DagStatus::ProcessTimeout`** | A compile, shader, or test subprocess exceeded `process_timeout_ms` (`120000` ms default) and its process group was terminated via `SIGTERM` -> `SIGKILL`. | Diagnose hung tests or increase `process_timeout_ms` via a partial JSON override (valid up to `3600000` ms). |
| **`orra-dag ab` exits `2` or `3`** | Exit `2`: statistically significant slowdown exceeding `ab_max_regression_pct` (Welch or directional Mann-Whitney U). Exit `3`: `verifyOutputEquivalence` detected a SHA-256 mismatch across trials or between A and B. | Re-run with `--json` to inspect `welch_p_value`, `mann_whitney_p_value`, `ci95_low_ms`/`ci95_high_ms`, and `exact_output_match`. Pass `--no-verify-output` only when A and B intentionally emit non-identical formats. |
| **`TwoPhaseJobLock` waits on `AliceSlop/Saved/UnrealJob.lock`** | Another heavy Unreal/OrraMetal compile or GPU test holds the exclusive project lock. | Let the active job complete (serialized builds prevent Apple Silicon memory pressure and thermal throttling). When launched inside `Tools/serial-unreal.py`, `ORRA_JOB_FD` is inherited automatically without deadlocking. |
