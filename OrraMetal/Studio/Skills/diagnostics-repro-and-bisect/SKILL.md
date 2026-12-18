---
name: diagnostics-repro-and-bisect
description: "Use when diagnosing crashes, memory/VRAM leaks, Perfetto traces, config provenance, dead signal wiring, deterministic bug replays (.orrarepro), hot-reload, or regression bisection. Covers CrashMemoryAndPerfettoDiagnostics, TimeTravelReproCapsule, ConfigProvenanceAndWiringAuditor, OrraDagDaemonHotReloadRemoteCasAndBisect, Tools/orra CLI, and the repro, wiring, config_explain, and dag MCP tools."
---

# Diagnostics, time-travel repro, wiring audit, and bisect

OrraMetal provides four tightly coupled diagnostic engines plus the `Tools/orra` CLI and dedicated MCP tools so crashes, leaks, config overrides, silent wiring disconnects, and regressions can be isolated without guesswork.

## 1. Crash, memory, and Perfetto (`CrashMemoryAndPerfettoDiagnostics`)

`OrraMetal/Engine/Telemetry/Frontier/CrashMemoryAndPerfettoDiagnostics.hpp` (config `Engine/Config/Telemetry/Frontier/crash_memory_and_perfetto_diagnostics_config.json`, namespace `engine::telemetry::frontier`):

- **`UnifiedPerfettoTimeline` + `ScopedPerfettoZone`**: lock-free multi-producer ring recording CPU scopes and Metal GPU passes with zero steady-state heap allocations; exports strict RFC 8259 Chrome-Trace / Perfetto JSON.
- **`MemoryAndVramLeakProfiler`**: zero-steady-state-alloc open-addressing tracker across CPU heap and Metal `MTLHeap`/VRAM domains, snapshot marks -> exact leak diffs, external fragmentation over free spans, and per-domain budget alarms.
- **`FlightRecorderAndCrashHandler`**: wait-free breadcrumb ring + ping-pong active GPU pass state readable from an async-signal-safe POSIX `sigaction` handler (`SIGSEGV`, `SIGABRT`, `SIGBUS`, `SIGFPE`, `SIGILL`) writing atomic crash bundles via raw `open`/`write`/`fsync`/`close`/`rename`, plus deterministic `simulateCrashBundleDump()` for tests.

## 2. Time-Travel Repro Capsules (`.orrarepro`)

`OrraMetal/Engine/Persistence/Diagnostics/AssetProvenanceAndTimeTravelRepro.hpp` (`TimeTravelReproCapsule` & `TimeTravelScrubber`, namespace `engine::persistence::diagnostics`):

- **Binary container**: magic `ORRP` (`0x5052524F`), v1 96-byte fixed header, **IEEE-802.3 CRC32** header checksum, and **FIPS 180-4 SHA-256** payload digest (`verify_crc32_and_sha256_on_load: true`, detects 1-bit tamper and truncation).
- **Flags**: embeds config snapshots (`kReproFlagHasConfigSnapshot`), active preset stack (`kReproFlagHasPresets`), in-shader GPU NaN/assert traps (`kReproFlagHasGpuTrap`), and Perfetto timeline summaries (`kReproFlagHasPerfettoSummary`).
- **Scrubbing & bisect bridge**: instant forward/backward frame scrubbing across `max_repro_ring_frames` (`3600` frames), deterministic replay divergence checks (`DiagnosticsStatus::ReplayDiverged`), and JSON descriptor export straight into `OrraDagBisectEngine`.

## 3. 6-Layer Config Provenance & Dead-Wire Auditor

`OrraMetal/Engine/Core/Diagnostics/ConfigProvenanceAndWiringAuditor.hpp` (config `Engine/Config/Core/Diagnostics/config_provenance_and_wiring_auditor_config.json`, namespace `engine::core::diagnostics`):

- **`ConfigProvenanceTracker`**: traces every leaf key across all 6 ascending precedence layers (`EngineBase` < `PresetStack` < `Environment` < `RegisteredSearchRoot` < `GameSparseOverride` < `ProgrammaticRuntimeOverride`), supports `explainKey()` in human/JSON formats, and flags unread keys (`UnreadConfigKey`).
- **`TransactionalConfigReloader<T>`**: stages edits against `ConfigRegistry`, runs invariant checks, emits exact `ConfigFieldDiff`, maintains monotonic generation history, and rolls back bit-for-bit on failure (`RollbackStatus::PreservedLiveSnapshot`).
- **`LiveWiringAuditor` & `WiringGraphExporter`**: ingests live `PhysicalFieldBus` ports (`pfb.velocity_pressure`, `pfb.surface_liquid`, `pfb.thermal_phase`, `pfb.porous_substrate`, `pfb.geometry_sdf`, `pfb.spectral_illuminants`), EventBus topics, RenderStages, and AutomationChannels to catch all **6 silent-disconnect defect classes**: `OrphanedProducer`, `StarvedConsumer`, `UnarbitratedWriteConflict`, `SiUnitMismatch`, `UndampedFeedbackCycle`, and `UnreadConfigKey`. Exports Mermaid (`flowchart LR`), Graphviz DOT, and strict JSON.

## 4. Incremental Daemon, Hot-Reload, CAS, and Bisect

`OrraMetal/Engine/Build/OrraDagDaemonHotReloadRemoteCasAndBisect.hpp` (namespace `engine::build`):

- **`ResidentKqueueMerkleDaemon`**: macOS `kqueue` `EVFILT_VNODE` watcher keeping the Merkle tree hot.
- **`ZeroRestartHotReloadManager`**: compiles and swaps `.dylib` graph/code modules without restarting the process.
- **`SharedRemoteCasClient`**: content-addressed build cache (`RCAS`) + APFS zero-copy `clonefile` artifact restore (`orra-dag checkout-artifact <tag> <dst>`).
- **`OrraDagBisectEngine`**: automated binary search over tagged CAS builds or commits driven by a test predicate or `.orrarepro` capsule; pairs with `orra-dag ab` interleaved `ABABAB` statistical regression testing.

## 5. `Tools/orra` CLI and MCP tools

| Interface | Command / Tool | What it does |
|---|---|---|
| Unified CLI | `Tools/orra doctor` | Environment, toolchain, lock, config, and boundary health check |
| Unified CLI | `Tools/orra lint` | Strict JSON/config/header/schema linting across the repo |
| Unified CLI | `Tools/orra explain <module> <key>` | 6-layer config provenance trace for a single key |
| Unified CLI | `Tools/orra index` | Generates `engine_index.json` catalog of all Studios, modules, configs, and tests |
| MCP tool | `repro` | Inspect, scrub, verify determinism, or export bisect descriptors from `.orrarepro` capsules |
| MCP tool | `wiring` | Run `LiveWiringAuditor` on signal-flow topology and export Mermaid/JSON defect reports |
| MCP tool | `config_explain` | Explain which of the 6 layers won for a config key and whether the game read it |
| MCP tool | `dag` | Run `orra-dag` plan, validate, tag, diff, or statistical A/B workflows under the shared lock |

Tests: `CrashMemoryAndPerfettoDiagnosticsTest`, `OrraDagDaemonHotReloadRemoteCasAndBisectTest`, `OrraDagPipelineBenchTest`, `EngineMemoryAuditTest`.
