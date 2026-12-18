# OrraMetal Curated Preset & Option Profile Library Guide

> **Scope:** Authoritative end-user and studio engineering manual for `OrraMetal/Engine/Core/PresetLibrary.hpp`, its mirrored configuration `OrraMetal/Engine/Config/Core/preset_library_config.json`, and the 20 curated cross-cutting preset profiles under `OrraMetal/Engine/Presets/{Performance,LookDev,Genre,Authoring}/` (plus seamless unified discovery & stacking with per-subsystem presets under `OrraMetal/Engine/Presets/Subsystems/**`).
>
> **Core Principle:** *"Great results on Frame 1 without hand-editing 166 JSON files."* Every preset is a clean, minimal **partial deep-JSON overlay** directory — zero copy-paste bloat, 100% validated against live `Engine/Config/**` schemas, plug-and-play via both **CLI environment variables** (`ORRA_CONFIG_OVERRIDES`) and **1-line C++20** (`PresetLibrary::applyStack({...})`), with transactional all-or-nothing rollback on error.
>
> **Verification Contract:** Every single one of the 20 cross-cutting presets (163 partial overlay files across 86 distinct live engine subsystems) and 6 multi-layer stacks are verified continuously in `OrraMetal/tests/PresetLibraryTest.cpp` (`0 UnknownKey`, `0 RangeViolation`, `0 TypeMismatch`, `0 SchemaVersionMismatch`, exact base restoration on `resetToDefaults()`).

---

## Table of Contents

1. [Quick Start: Zero-Fuss Presets in 30 Seconds](#1-quick-start-zero-fuss-presets-in-30-seconds)
2. [Preset Stack Selection Decision Tree](#2-preset-stack-selection-decision-tree)
3. [4-Layer Stackable Architecture & Precedence Mechanics](#3-4-layer-stackable-architecture--precedence-mechanics)
4. [Apply, Hot-Reload & Transactional Rollback Lifecycle](#4-apply-hot-reload--transactional-rollback-lifecycle)
5. [Master 20-Preset Catalog Summary Table](#5-master-20-preset-catalog-summary-table)
6. [Category 1: Performance Presets (Layer 1 — Hardware & Frame Budgets)](#6-category-1-performance-presets-layer-1--hardware--frame-budgets)
7. [Category 2: Genre Presets (Layer 2 — Gameplay, Combat, AI & World Physics)](#7-category-2-genre-presets-layer-2--gameplay-combat-ai--world-physics)
8. [Category 3: LookDev Presets (Layer 3 — Optics, Film Stock, Color & Lighting)](#8-category-3-lookdev-presets-layer-3--optics-film-stock-color--lighting)
9. [Category 4: Authoring Presets (Layer 4 — Character, Catalog, CI & LiveDev)](#9-category-4-authoring-presets-layer-4--character-catalog-ci--livedev)
10. [Production Stacking Recipes (C++20 & CLI `ORRA_CONFIG_OVERRIDES`)](#10-production-stacking-recipes-c20--cli-orra_config_overrides)
11. [Unified Stacking with Per-Subsystem Presets (`Subsystems/**`)](#11-unified-stacking-with-per-subsystem-presets-subsystems)
12. [Complete C++20 API & Mirrored Config Reference](#12-complete-c20-api--mirrored-config-reference)
13. [Authoring Your Own Studio or Game Preset (Step-by-Step Walkthrough)](#13-authoring-your-own-studio-or-game-preset-step-by-step-walkthrough)
14. [Cross-Field Invariants & Schema Safety Checklist](#14-cross-field-invariants--schema-safety-checklist)
15. [Troubleshooting & Diagnostic Playbook](#15-troubleshooting--diagnostic-playbook)
16. [Concrete Deep-Merge Trace: Layer-by-Layer Resolution](#16-concrete-deep-merge-trace-layer-by-layer-resolution)
17. [Live Hot-Reload, Rapid A/B LookDev & CI Matrix Workflows](#17-live-hot-reload-rapid-ab-lookdev--ci-matrix-workflows)
18. [Automated Verification & Build Integration (`PresetLibraryTest.cpp`)](#18-automated-verification--build-integration-presetlibrarytestcpp)

---

## 1. Quick Start: Zero-Fuss Presets in 30 Seconds

OrraMetal exposes **166 strict, mirrored JSON configuration schemas** under `OrraMetal/Engine/Config/`. While advanced engineers can tune every knob individually, most teams want production-calibrated baselines immediately — and want to mix-and-match hardware budgets, gameplay feel, cinematic lookdev, and studio workflow profiles without creating fragile monolithic copies.

### Option A: Zero C++ Code — CLI / Launch Environment Variable

Every preset directory under `OrraMetal/Engine/Presets/` is directly consumable by `Config.hpp`'s native `ORRA_CONFIG_OVERRIDES` colon-separated search path (left = lowest priority, right = highest priority):

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/M5Max_4K60_Ultra:\
OrraMetal/Engine/Presets/Genre/TacticalAction_Swordplay:\
OrraMetal/Engine/Presets/LookDev/NoirRain_Anamorphic_5222:\
OrraMetal/Engine/Presets/Authoring/HeroCharacter_12Weights_HighBone \
  ./Saved/OrraMetal/YourApp
```

No recompilation. No engine code edits. Any subsystem that calls `ConfigRegistry::loadEngine<T>()` automatically receives the deep-merged configuration with exact file/line/column error provenance.

### Option B: One-Line C++20 API

```cpp
#include "Engine/Core/PresetLibrary.hpp"

// Stack up to 4+ layers in ascending precedence (later overrides earlier):
auto applied = engine::core::PresetLibrary::applyStack({
    "Performance/M5Max_4K60_Ultra",
    "LookDev/NoirRain_Anamorphic_5222",
    "Authoring/HeroCharacter_12Weights_HighBone"
});
if (!applied) {
    // Fails loudly with exact file path, key path, line, and column.
    // Previous valid ConfigRegistry state is preserved atomically.
    std::fprintf(stderr, "Preset error: %s\n", applied.error().format().c_str());
}
```

### Option C: Explicit Isolated `ConfigRegistry` (Recommended for Multi-Scene Apps & Tests)

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PresetLibrary.hpp"

engine::core::ConfigRegistry registry{};
// Load mirrored preset library policy (optional — sane defaults built in):
(void)engine::core::PresetLibrary::loadConfigFromRegistry(registry);

// Apply a curated 4-layer studio stack:
auto res = engine::core::PresetLibrary::applyStack(registry, {
    "Performance/M5Max_4K60_Ultra",
    "Genre/TacticalAction_Swordplay",
    "LookDev/GoldenHour_Cinema_Vision3",
    "Authoring/LiveDev_HotReload_Studio"
});
engine::core::requireConfigOrThrow(std::move(res));

// Later, switch lookdev live with zero restart (hot-reloads every loaded subsystem atomically):
engine::core::requireConfigOrThrow(
    engine::core::PresetLibrary::apply(registry, "LookDev/MoonlitCathedral_Candlelight")
);

// Or return cleanly to unmodified Engine/Config/** defaults:
auto resetSummary = engine::core::PresetLibrary::resetToDefaults(registry);
```

---

## 2. Preset Stack Selection Decision Tree

Use this decision tree to assemble the right 3- or 4-layer stack for any workstation, gameplay loop, visual mood, or authoring workflow:

```mermaid
flowchart TD
    Start["Start: Choose Your OrraMetal Preset Stack"] --> Q_HW{"Layer 1: Target Hardware & Frame Goal?"}

    Q_HW -->|"M5 Max 4K @ 60 fps"| P1["Performance/M5Max_4K60_Ultra"]
    Q_HW -->|"120 Hz ProMotion / Low Latency"| P2["Performance/Competitive_120Hz_LowLatency"]
    Q_HW -->|"8-16 GiB Laptop / Battery"| P3["Performance/Laptop_8GiB_LeanMemory"]
    Q_HW -->|"Offline Capture / 24 fps Film"| P4["Performance/HeroCinematic_OfflineCapture"]
    Q_HW -->|"18-Core Throughput / Stress Bench"| P5["Performance/MassiveScale_StressBench"]

    P1 --> Q_Genre{"Layer 2: Primary Gameplay Genre?"}
    P2 --> Q_Genre
    P3 --> Q_Genre
    P4 --> Q_Genre
    P5 --> Q_Genre

    Q_Genre -->|"Melee / Parry / Posture Duels"| G1["Genre/TacticalAction_Swordplay"]
    Q_Genre -->|"Seamless Open World & Vistas"| G2["Genre/OpenWorld_Exploration"]
    Q_Genre -->|"Infiltration / High AI Senses"| G3["Genre/Stealth_HighPerception"]
    Q_Genre -->|"Sieges / Crowds / Destruction"| G4["Genre/LargeBattle_CrowdsAndDestruction"]
    Q_Genre -->|"Open Sea / Buoyancy / Storm"| G5["Genre/Maritime_OceanAndStorm"]
    Q_Genre -->|"Skip Genre Layer (Pure LookDev/Tool)"| Q_Look{"Layer 3: Visual Mood & Optics?"}

    G1 --> Q_Look
    G2 --> Q_Look
    G3 --> Q_Look
    G4 --> Q_Look
    G5 --> Q_Look

    Q_Look -->|"Warm Late Afternoon (Vision3 250D)"| L1["LookDev/GoldenHour_Cinema_Vision3"]
    Q_Look -->|"Rainy Night 2x Anamorphic (5222)"| L2["LookDev/NoirRain_Anamorphic_5222"]
    Q_Look -->|"Soft Diffuse Daylight (AgX)"| L3["LookDev/OvercastNordic_SoftNatural"]
    Q_Look -->|"Candlelight + Stained-Glass Caustics"| L4["LookDev/MoonlitCathedral_Candlelight"]
    Q_Look -->|"Polar Snow Glints & Aurora XDR"| L5["LookDev/ArcticAurora_SubZero"]
    Q_Look -->|"Calibrated 85mm Studio Portrait XDR"| L6["LookDev/StudioPortrait_Softbox_XDR"]

    L1 --> Q_Auth{"Layer 4: Authoring / CI / Studio Workflow?"}
    L2 --> Q_Auth
    L3 --> Q_Auth
    L4 --> Q_Auth
    L5 --> Q_Auth
    L6 --> Q_Auth

    Q_Auth -->|"Hero Character (12 Weights / 2048 Bones)"| A1["Authoring/HeroCharacter_12Weights_HighBone"]
    Q_Auth -->|"Mega World (4096+ Materials / Unbounded)"| A2["Authoring/MegaCatalog_4096Materials_Unbounded"]
    Q_Auth -->|"Bit-Exact CI / Replay Bisection"| A3["Authoring/Deterministic_CI_And_Replay"]
    Q_Auth -->|"Interactive Profiler / Remote / Hot-Reload"| A4["Authoring/LiveDev_HotReload_Studio"]
    Q_Auth -->|"Production Shipping (No Authoring Overlay)"| Done["Apply Stack via PresetLibrary::applyStack() or ORRA_CONFIG_OVERRIDES"]

    A1 --> OptionalSub{"Optional Layer 5: Fine-Grained Subsystem Tweak?"}
    A2 --> OptionalSub
    A3 --> OptionalSub
    A4 --> OptionalSub

    OptionalSub -->|"Append Subsystems/<Domain>/<Name>"| SubLayer["Append Subsystem Preset + Programmatic JSON Patch"]
    OptionalSub -->|"Ready as-is"| Done
    SubLayer --> Done
```

---

## 3. 4-Layer Stackable Architecture & Precedence Mechanics

### Why Deep Partial Overlays Beat Full-File Presets

In naive engines, a preset duplicates an entire 200-key config file. The moment you try to combine a *Performance* preset (`half_res_mode: false`, `max_ssr_steps: 48`) with a *LookDev* preset (`wetness_floor: 0.58`, `rain_ripple_intensity: 1.35`), whichever file comes second wipes out the first preset's settings.

OrraMetal eliminates that conflict permanently through **recursive key-level deep JSON merging** (`Config.hpp::mergeConfigObjectInPlace`):

- **Base defaults (`Engine/Config/<Subdir>/<module>_config.json`)** always supply 100% of required schema keys.
- **Preset overlays (`Engine/Presets/<Category>/<Name>/<Subdir>/<module>_config.json`)** contain **only `schema_version` plus the targeted leaf keys** that belong to that preset's responsibility.
- **Nested objects merge recursively** key-by-key: overriding `optics.anamorphic_squeeze` in `Camera/physical_lens_config.json` leaves `optics.focal_length_mm`, `autofocus.*`, and `auto_exposure.*` completely untouched from earlier layers or base defaults.
- **Scalars and arrays replace** the previous layer while retaining exact file/line/column provenance pointing straight to the winning overlay file!

### End-to-End Resolution & Deep-Merge Sequence

```mermaid
sequenceDiagram
    autonumber
    actor Caller as App / CLI / Studio Tool
    participant PL as PresetLibrary
    participant Audit as auditDirectorySchema()
    participant Reg as ConfigRegistry
    participant Merge as Deep JSON Merger (Config.hpp)
    participant Loader as Subsystem::fromConfig()

    Caller->>PL: applyStack({"Performance/M5Max_4K60_Ultra", "LookDev/NoirRain_Anamorphic_5222", "Authoring/HeroCharacter_12Weights_HighBone"})
    PL->>PL: Phase 1 — Resolve all preset IDs (fail loudly if any unknown)
    loop For each preset in stack
        PL->>Audit: auditDirectorySchema(presetDir, Engine/Config)
        Audit->>Audit: Strict RFC 8259 parse + schema_version match
        Audit->>Audit: Deep key-tree subset check + value kind match
        Audit-->>PL: SchemaAuditReport (0 unknown keys, 0 type mismatches)
    end
    PL->>Reg: Snapshot prior overrideSearchRoots()
    PL->>Reg: clearOverrideSearchRoots()
    PL->>Reg: addOverrideSearchRoot(Layer 1: M5Max_4K60_Ultra)
    PL->>Reg: addOverrideSearchRoot(Layer 3: NoirRain_Anamorphic_5222)
    PL->>Reg: addOverrideSearchRoot(Layer 4: HeroCharacter_12Weights_HighBone)
    PL->>Reg: reloadAllModified()

    loop For each loaded subsystem slot
        Reg->>Merge: Load base Engine/Config/<module>_config.json
        Merge->>Merge: Overlay ORRA_CONFIG_OVERRIDES env dirs (if set)
        Merge->>Merge: Overlay Layer 1 (half_res_mode=false, max_ssr_steps=48, roughness_cutoff=0.62)
        Merge->>Merge: Overlay Layer 3 (wetness_floor=0.58, roughness_cutoff=0.65, rain_ripple_intensity=1.35)
        Merge->>Merge: Overlay Layer 4 (no conflict -> untouched, overrides Skinning/Validator/Cloth)
        Merge->>Merge: Overlay Programmatic JSON patches (highest precedence)
        Merge-->>Loader: Merged ConfigObject with per-key sourceFile provenance
        Loader->>Loader: Strict require*() + range checks + finishStrict()
        alt All checks pass
            Loader-->>Reg: New immutable alignas(128) POD box
            Reg->>Reg: Atomic pointer swap + increment generation
        else Any RangeViolation / TypeMismatch / UnknownKey
            Loader-->>Reg: ConfigError (exact overlay file, line, column, keyPath)
        end
    end

    alt Any slot error occurred
        PL->>Reg: Rollback: restore prior overrideSearchRoots() + reloadAllModified()
        PL-->>Caller: ConfigResult::failure(firstError)
    else Zero errors across all loaded slots
        PL->>PL: Record activePresetStack()
        PL-->>Caller: ConfigResult::success(3)
    end
```

### Complete 6-Tier Override Precedence Ladder

From **lowest** to **highest** precedence (later/higher always wins on overlapping keys):

| Precedence | Source | Typical Owner | Example |
|---:|---|---|---|
| 1 (Lowest) | Base mirrored defaults (`OrraMetal/Engine/Config/**`) | Engine core | `Camera/physical_lens_config.json` (`focal_length_mm: 35.0`) |
| 2 | `ORRA_CONFIG_OVERRIDES` env dirs (left → right) | Launch scripts / CI matrix | `Performance/M5Max_4K60_Ultra:LookDev/NoirRain_Anamorphic_5222` |
| 3 | Layer 1–2 registered preset dirs (`Performance` → `Genre`) | Hardware & gameplay baseline | `Performance/M5Max_4K60_Ultra` → `Genre/TacticalAction_Swordplay` |
| 4 | Layer 3–4 registered preset dirs (`LookDev` → `Authoring`) | Art direction & workflow | `LookDev/NoirRain_Anamorphic_5222` → `Authoring/HeroCharacter_12Weights_HighBone` |
| 5 | Layer 5 registered subsystem / game override dirs | Targeted per-shot / per-level override | `Subsystems/Lighting/...` or `MyGame/Presets/BossArena` |
| 6 (Highest) | Programmatic runtime patch (`setEngineOverrideJson`) | Live console / editor sliders / A/B harness | `reg.setEngineOverrideJson("Camera/PhysicalLens", ...)` |

---

## 4. Apply, Hot-Reload & Transactional Rollback Lifecycle

`PresetLibrary` enforces strict **all-or-nothing atomicity** across every registered subsystem in `ConfigRegistry`:

```mermaid
stateDiagram-v2
    [*] --> Uninitialized: Process startup
    Uninitialized --> CatalogReady: discover() (explicit or lazy auto-discover)

    CatalogReady --> AuditingStack: apply(id) or applyStack(ids)
    AuditingStack --> CatalogReady: Unknown ID / Missing Base / UnknownKey / TypeMismatch (0 mutations)
    AuditingStack --> SnapshotPriorRoots: All manifests & overlay key-trees verified

    SnapshotPriorRoots --> ReloadingSlots: Replace overrideSearchRoots + reloadAllModified()
    ReloadingSlots --> ActivePresetStack: 0 reload errors (atomic pointer swaps committed)
    ReloadingSlots --> RollingBack: Any slot fails RangeViolation / cross-field invariant

    RollingBack --> RestoredPriorState: Restore prior search roots + reloadAllModified()
    RestoredPriorState --> ActivePresetStack: Return typed ConfigError to caller (prior state intact)
    RestoredPriorState --> CatalogReady: If prior stack was empty

    ActivePresetStack --> LiveFileHotReload: Developer edits overlay JSON on disk + reloadAllModified()
    LiveFileHotReload --> ActivePresetStack: Valid edit -> atomic swap / Invalid edit -> keep prior POD & report error

    ActivePresetStack --> AuditingStack: Switch stack or append preset via apply() / applyStack()
    ActivePresetStack --> ResettingDefaults: resetToDefaults()
    ResettingDefaults --> CatalogReady: clearOverrideSearchRoots() + reloadAllModified() (base defaults live)
```

### Zero-Allocation Hot-Path Guarantee

- Preset discovery, JSON parsing, deep merging, and schema auditing happen **only during startup, preset switching, or explicit hot-reload ticks** — never on the hot simulation or render thread.
- Once applied, every subsystem reads its merged `alignas(128)` immutable POD via `ConfigRegistry::get<T>()` with **0 heap allocations, 0 locks, and O(1) atomic acquire load** (matching `ConfigSystemTest.cpp`'s zero-allocation contract).

---

## 5. Master 20-Preset Catalog Summary Table

| # | Preset ID | Layer | Overridden Modules | Target Hardware | M5 Max Frame Impact | Memory Delta |
|---:|---|---:|---:|---|---|---|
| 1 | `Performance/M5Max_4K60_Ultra` | 1 | 9 | Apple M5 Max (64–128 GiB) | 15.2 ms DRS @ 4K60, full-res RT/GTAO | ~1.6 GiB streaming + VSM |
| 2 | `Performance/Competitive_120Hz_LowLatency` | 1 | 8 | ProMotion 120 Hz Macs | 7.4 ms DRS @ 120 Hz, 240 Hz input | Standard (~240 MiB) |
| 3 | `Performance/Laptop_8GiB_LeanMemory` | 1 | 9 | Base M-series Laptop (8–16 GiB) | 60 fps @ 1080p–1440p, 40 µs spin | Tight (~276 MiB total) |
| 4 | `Performance/HeroCinematic_OfflineCapture` | 1 | 9 | M4/M5 Max Workstation | Offline / 24 fps, DRS locked 1.0x | ~2.8 GiB GI/VSM/clouds |
| 5 | `Performance/MassiveScale_StressBench` | 1 | 9 | M5 Max (18-Core, 64+ GiB) | Full `all_cores` saturation (500 µs spin) | ~1.2 GiB pre-reserved pools |
| 6 | `LookDev/GoldenHour_Cinema_Vision3` | 3 | 7 | All Apple Silicon (XDR/P3) | < +0.4 ms (halation + warm fog) | Neutral (< 8 MiB) |
| 7 | `LookDev/NoirRain_Anamorphic_5222` | 3 | 8 | All Apple Silicon (M4/M5 ideal) | +0.8–1.4 ms (wet ripples + anamorphic glare) | +16 MiB glare & wetness |
| 8 | `LookDev/OvercastNordic_SoftNatural` | 3 | 7 | All Apple Silicon | < +0.5 ms (4x4 multi-bounce GTAO) | Neutral (< 4 MiB) |
| 9 | `LookDev/MoonlitCathedral_Candlelight` | 3 | 8 | M3/M4/M5 Max (32+ GiB) | +1.5–2.5 ms (64-step gobos + caustics + GI) | +96 MiB caustic/IES maps |
| 10 | `LookDev/ArcticAurora_SubZero` | 3 | 7 | Apple Silicon + XDR Display | +0.6–1.0 ms (11-tap ice SSS + snow glints) | +12 MiB glint LODs |
| 11 | `LookDev/StudioPortrait_Softbox_XDR` | 3 | 8 | Mac Studio / MBP XDR Reference | Light (fog/grain off; 13-tap SSS + hair) | +16 MiB 128x64 LTC LUTs |
| 12 | `Genre/TacticalAction_Swordplay` | 2 | 9 | All Apple Silicon | +0.8 ms CPU (16-substep sweeps, 5-ply MCTS) | +12 MiB MCTS lookahead |
| 13 | `Genre/OpenWorld_Exploration` | 2 | 8 | Apple Silicon (32+ GiB) | Async 512 MB/s I/O, 38 m/s traversal | 768 MiB partition + 256 MiB heap |
| 14 | `Genre/Stealth_HighPerception` | 2 | 8 | All Apple Silicon | +0.9 ms CPU (192 LOS + 96 acoustic rays) | +24 MiB senses & 48 voices |
| 15 | `Genre/LargeBattle_CrowdsAndDestruction` | 2 | 8 | M3/M4/M5 Max (32+ GiB) | 60 fps M5 Max (tiered 60/30/15 Hz crowd) | +384 MiB (150k crowd, 1M VFX) |
| 16 | `Genre/Maritime_OceanAndStorm` | 2 | 8 | M3/M4/M5 Max | +1.8–2.6 ms (512x3 FFT ocean + storm clouds) | +220 MiB FFT + 512k OIT VFX |
| 17 | `Authoring/HeroCharacter_12Weights_HighBone` | 4 | 9 | M3/M4/M5 Max | +0.9–1.5 ms/hero (12-substep cloth + neural) | +128 MiB (2048 bones, 65k cloth) |
| 18 | `Authoring/MegaCatalog_4096Materials_Unbounded` | 4 | 8 | Workstation (32–128 GiB) | 0 ms steady-state delta; fast bulk cook | ~1.2 GiB texture/material tables |
| 19 | `Authoring/Deterministic_CI_And_Replay` | 4 | 8 | Any Mac / CI Runner | Single-lane bit-exact (determinism first) | +64 MiB (65k replay + 4 backups) |
| 20 | `Authoring/LiveDev_HotReload_Studio` | 4 | 8 | Developer Mac (32+ GiB) | 4 ms remote pump + 32 parallel PSO compiles | +140 MiB telemetry/debug rings |

---

## 6. Category 1: Performance Presets (Layer 1 — Hardware & Frame Budgets)

Layer 1 presets own **hardware topology, thread spin windows, dynamic resolution scaling (DRS), GI/shadow/reflection resolution budgets, and unified-memory streaming pools**. Apply exactly one Layer 1 preset at the bottom of your stack.

### 6.1 `Performance/M5Max_4K60_Ultra`

- **Purpose:** Flagship Apple M5 Max baseline targeting locked 60 fps at 4K with full-resolution Metal 4 hardware ray-traced reflections, multi-bounce GTAO, 1280×720 ReSTIR GI, 64×64 Virtual Shadow Maps (16×16 physical page cache), and generous unified-memory streaming pools.
- **Overridden Modules (9):**
  - `Core/all_core_runtime_config.json` — `max_team_threads: 18`, `worker_spin_us: 250`, `join_spin_us: 50`, `barrier_spin_us: 25`, `default_execution_tier: "auto"`.
  - `Core/jobs_config.json` — `local_deque_capacity: 2048`, `injector_queue_capacity: 8192`, `worker_spin_us: 250`, `wait_spin_us: 60`.
  - `Core/system_scheduler_config.json` — `allow_parallel: true`, `input_combat_hz: 120`, `rigid_physics_hz: 120` (2 substeps), `animation_ik_hz: 120`, `fluid_pavement_hz: 60`.
  - `Render/TAA/checkerboard_taa_config.json` — `drs.target_frame_ms: 15.2`, `drs.min_scale: 0.85`, `drs.max_scale: 1.0`, `sharpness: 0.28`, `variance_gamma: 1.3`.
  - `Render/Visuals/hybrid_reflections_config.json` — `half_res_mode: false`, `enable_hardware_rt: true`, `max_ssr_steps: 48`, `atrous_iterations: 3`, `roughness_cutoff: 0.62`, `max_ray_dist_cm: 6500.0`.
  - `Render/Visuals/gtao_and_temporal_visuals_config.json` — `half_res_gtao: false`, `gtao_slices: 3`, `gtao_steps_per_side: 4`, `contact_shadow_steps: 6`, `froxel_dim: 160x90x96`.
  - `Render/Lighting/restir_gi_config.json` — `1280x720`, `initial_candidates: 48`, `temporal_m_clamp: 24`, `spatial_neighbors: 5`, `enable_unbiased_mis: true`.
  - `Render/Lighting/soft_cached_shadows_config.json` — `vsm_virtual_pages_dim: 64`, `vsm_physical_pages: 16x16`, `pcss_blocker_samples: 24`, `pcss_pcf_samples: 32`, `transmissive_map_dim: 512`, `fom_map_dim: 512`.
  - `Streaming/resource_stream_engine_config.json` — 512 MiB asset heap, 1 GiB high-mip texture pool, 64 MiB/frame texture I/O, 16 mounts/frame.
- **Recommended Pairings:** Pairs effortlessly with every Genre and LookDev preset.

### 6.2 `Performance/Competitive_120Hz_LowLatency`

- **Purpose:** Latency-obsessed 120 Hz ProMotion play. Eliminates visual distractions (zero film grain, zero motion blur, zero DoF, zero chromatic aberration), accelerates input/combat polling to 240 Hz, pins tight CPU tasks to the 6 M5 Max Super cores (`default_execution_tier: "super_cluster"`), and sets a fast 7.4 ms DRS ceiling with 1-frame downstep hysteresis.
- **Overridden Modules (8):**
  - `Core/system_scheduler_config.json` — `input_combat_hz: 240`, `audio_haptics_hz: 120`, `default_max_catch_up_steps: 2`.
  - `Core/all_core_runtime_config.json` — `worker_spin_us: 400`, `join_spin_us: 80`, `barrier_spin_us: 40`, `default_execution_tier: "super_cluster"`.
  - `Input/input_action_system_config.json` — Linear stick curve (`inner_dead_zone: 0.08`, `sensitivity: 1.15`), crisp 0.02 trigger deadzone, 0.25 analog threshold.
  - `Render/TAA/checkerboard_taa_config.json` — `drs.target_frame_ms: 7.4`, `drs.min_scale: 0.58`, `sharpness: 0.42`, `film_grain_strength: 0.0`, `history_blend_max: 0.92`, `velocity_rejection_scale: 0.25`.
  - `Render/Visuals/hybrid_reflections_config.json` — `half_res_mode: true`, `enable_hardware_rt: false`, `max_ssr_steps: 16`, `atrous_iterations: 1`, `roughness_cutoff: 0.35`.
  - `Render/Visuals/gtao_and_temporal_visuals_config.json` — `half_res_gtao: true`, `gtao_slices: 1`, `gtao_steps_per_side: 2`, `enable_multi_bounce: false`, `enable_contact_micro_shadows: false`, `enable_cloud_god_rays: false`, `froxel: 96x54x48`.
  - `Render/Lighting/soft_cached_shadows_config.json` — 32×32 VSM, 8×8 physical pages, 8/12 PCSS samples, colored transmissive & FOM hair shadows off.
  - `Render/PostProcess/post_process_config.json` — `bloom_intensity: 0.01`, `vignette_strength: 0.0`, `dof_max_coc_px: 0.0`, `motion_blur_scale: 0.0`, `chromatic_aberration: 0.0`.
- **Recommended Pairings:** Stack with `Genre/TacticalAction_Swordplay` for razor-sharp 120 Hz parrying.

### 6.3 `Performance/Laptop_8GiB_LeanMemory`

- **Purpose:** Keeps base M-series laptops (8–16 GiB RAM) completely out of macOS swap and prevents fan/thermal throttling. Cuts worker spin wait to 40 µs, bounds team threads to 8, trims heap/streaming/world-partition pools to ~276 MiB total, and tightens shadow/GI/reflection buffers.
- **Overridden Modules (9):**
  - `Core/all_core_runtime_config.json` — `worker_spin_us: 40`, `join_spin_us: 15`, `barrier_spin_us: 10`, `max_team_threads: 8`.
  - `Core/memory_config.json` — 2 MiB default arena, 32 MiB relocatable heap, compact initial reserves (`128` / `256`).
  - `Core/static_tile_blob_config.json` — Tight streaming rings (`lod0: 1`, `lod1: 2`, `lod2: 3`, `max_commits_per_frame: 2`, 128 KiB defrag/frame).
  - `Streaming/resource_stream_engine_config.json` & `Streaming/texture_stream_pool_config.json` — 32 MiB asset heap, 64 MiB high-mip texture pool, 512 max textures, `eviction_hysteresis_margin: 0.22`.
  - `Render/Lighting/restir_gi_config.json` — `480x270`, 16k lights, 16 initial candidates, 2 spatial neighbors.
  - `Render/Lighting/soft_cached_shadows_config.json` — 16×16 VSM, 6×6 physical pages, 128 px transmissive & FOM maps.
  - `Render/Visuals/hybrid_reflections_config.json` — Half-res SSR only (`enable_hardware_rt: false`, 20 steps, 256 max RT materials).
  - `World/world_partition_config.json` — 160 MiB total partition budget, 128 MB/s I/O, compact `near/mid/far/vista` radii (`1/2/2/3`).
- **Stack Tip:** If stacking with `Genre/OpenWorld_Exploration` on an 8 GiB MacBook Air, place `Performance/Laptop_8GiB_LeanMemory` **after** `Genre/OpenWorld_Exploration` so the lean memory budgets win over the 768 MiB open-world partition!

### 6.4 `Performance/HeroCinematic_OfflineCapture`

- **Purpose:** Reference-grade quality for offline captures, 24 fps film reels, marketing trailers, and A/B visual parity comparisons against offline path tracers. Disables all dynamic resolution and temporal cloud shortcuts.
- **Overridden Modules (9):**
  - `Render/TAA/checkerboard_taa_config.json` — `drs.min_scale: 1.0`, `drs.max_scale: 1.0`, `target_frame_ms: 41.6`, `film_grain_strength: 0.0`, `history_blend_max: 0.98`.
  - `Render/Visuals/hybrid_reflections_config.json` — Full-res RT + 96 SSR steps, 4 À-Trous iterations, `roughness_cutoff: 0.85`, `max_ray_dist_cm: 12000.0`, 4096 RT materials.
  - `Render/Visuals/aaa_shading_models_config.json` — All 7 AAA shading models enabled + `sss_tap_radius: 15`.
  - `Render/Visuals/gtao_and_temporal_visuals_config.json` — Full-res 6×6 GTAO, 12 contact shadow steps, `256x144x128` volumetric froxels.
  - `Render/Lighting/restir_gi_config.json` — Full 1080p ReSTIR buffer (`1920x1080`), 131,072 lights, 96 initial candidates, 64 temporal M clamp, 8 spatial neighbors.
  - `Render/Lighting/soft_cached_shadows_config.json` — 64×64 VSM with 256 px pages, 24×24 physical page cache, 48/64 PCSS samples, 1024 px transmissive & FOM hair maps.
  - `Render/Lighting/radiance_cascades_config.json` — `256x256x2` probe grid, 6 cascades, `cascade0_angular_dim: 8`, `multi_bounce_gain: 0.92`.
  - `World/Clouds/nubis_clouds_config.json` — `max_far_steps: 128`, `detail_scale: 1.35`, `enable_temporal: false`, `force_full_eval: true`.
  - `Cinematics/sequencer_config.json` — Native `24/1` cinema fps, 128 default FACS channels, 64 initial sequence actors, 1024-slot event ring.

### 6.5 `Performance/MassiveScale_StressBench`

- **Purpose:** Built for engineering roofline benchmarks, soak testing, and massive-entity stress harnesses on 18-core M5 Max. Pre-reserves massive lock-free capacities so benchmarks measure pure algorithmic throughput rather than heap growth.
- **Overridden Modules (9):**
  - `Core/all_core_runtime_config.json` — `default_execution_tier: "all_cores"`, `max_team_threads: 64`, `worker_spin_us: 500`, `dynamic_chunk_divisor_per_worker: 8`.
  - `Core/jobs_config.json` — `max_worker_threads: 512`, `local_deque_capacity: 4096`, `injector_queue_capacity: 16384`.
  - `Core/event_bus_config.json` — `default_ring_capacity: 4096`, `max_wake_domains: 128`, `max_concurrent_producers: 128`, `overflow_slab_chunks: 128`, `max_overflow_slabs: 64`.
  - `Core/system_scheduler_config.json` — `measure_cpu_telemetry: true`, `max_causal_iterations: 16384`, `max_domains: 128`, `default_max_catch_up_steps: 16`.
  - `Core/entity_config.json` — Pre-reserves 65,536 entities & component pools, 16,384 revision batch size.
  - `Core/memory_config.json` — 32 MiB default arena, 512 MiB relocatable heap, 64 KiB max alignment, 4096/8192 pre-reserved slots/spans, 16 TLSF exact probes.
  - `Physics/Rigid/parallel_solver_config.json` — 8 iterations, aggressive parallel island splitting (`32` bodies / `48` constraints), `profile_phases: true`.
  - `AI/Frontier/gpu_massive_crowd_sim_config.json` — 250,000 crowd agents, 131,072 spatial hash buckets, 512 hero promo/demotion slots.
  - `VFX/gpu_vfx_config.json` — 2,097,152 particles, 512 emitters, 2048 ribbons & decals.

---

## 7. Category 2: Genre Presets (Layer 2 — Gameplay, Combat, AI & World Physics)

Layer 2 presets configure **combat feel, perception fidelity, camera framing, world streaming radii, crowd scale, and physical simulation domains**.

### 7.1 `Genre/TacticalAction_Swordplay`

- **Purpose:** Precision melee dueling tuned for responsive parries, blade-on-blade clashes, posture pressure, and readable close-quarters framing.
- **Key Overrides (9 modules):**
  - `Combat/action_timeline_config.json` — `default_sweep_substeps: 16` (prevents fast-blade tunneling), tight `0.14 s` input buffer, `11.5 rad/s` warp yaw, `+3` frame hit-confirm cancel bonus.
  - `Combat/posture_and_clash_config.json` — `65 ms` perfect deflect, `140 ms` timed parry, `75 ms` blade clash window, `2.6x` riposte multiplier, `1.55x` deflect posture transfer, `30 ms` min hitstop scale.
  - `Combat/damage_model_config.json` — Synchronized `0.065 s` / `0.14 s` deflect/parry solver windows, `1.1x` global damage, crisp `1.15x` hitstop & `1.35x` parry spark yield.
  - `Combat/part_break_system_config.json` — `2.4x` weakpoint multiplier, `0.76` armor absorption, `0.45` fracture wear onset.
  - `Camera/camera_director_config.json` — Snappy `11.0` blend rate, tighter `310 cm` lock-on spring arm with 34 mm lens, controlled fast-decay trauma shake (`exp_decay_rate: 3.4`).
  - `Input/input_action_system_config.json` — Quadratic response curve (`exponent: 1.75`, `inner_dead_zone: 0.1`), `0.32` analog threshold, `1.5x` haptic mix gain.
  - `Core/system_scheduler_config.json` — 120 Hz combat/physics/animation, **3 rigid physics substeps**, 30 Hz AI HTN planning.
  - `AI/tactical_lookahead_config.json` — 5-ply search depth, 24 parallel root trees, 64 iterations/root, elevated `posture_eval_weight: 1.15` and `flank_eval_weight: 0.35`.
  - `Audio/dynamic_mix_and_music_config.json` — `36 dB` HDR window, fast `3.5 ms` transient attack for steel clashes, `280 ms` combat music stem crossfade.

### 7.2 `Genre/OpenWorld_Exploration`

- **Purpose:** Seamless multi-kilometer exploration with zero traversal hitches, deep HLOD vistas, and fast streaming delta saves.
- **Key Overrides (8 modules):**
  - `World/world_partition_config.json` — `16x16` grid of 1024 m cells (`16 km × 16 km`), 4 HLOD levels, `38 m/s` traversal speed budget, 768 MiB memory / 512 MB/s I/O across `near/mid/far/vista` radii (`1/3/5/7`).
  - `Core/static_tile_blob_config.json` — Expanded `lod0: 2`, `lod1: 5`, `lod2: 10`, `12` commits/frame, 1 MiB defrag/frame.
  - `World/Terrain/terrain_clipmap_config.json` — `1.25 px` target error, `24x` max tessellation, 4.5 km horizon terrain shadows (`160` steps).
  - `World/Clouds/nubis_clouds_config.json` — `64 km` weather tile span, `64` far steps, aerial perspective enabled.
  - `Navigation/Frontier/multi_radius_hpa_nav_config.json` — `256x256` tiles, 512 resident tiles, 2048 corridor capacity, 160 m near-field refinement.
  - `Streaming/resource_stream_engine_config.json` — 256 MiB heap, 12,288 assets, 2048 zones, 240 m load radius, `1.35 s` velocity prediction lead.
  - `Camera/camera_director_config.json` — Wide `28 mm` follow lens, `380 cm` arm length, `2.5 km` far plane, smooth `6.5` blend rate.
  - `Persistence/Frontier/streaming_world_delta_store_config.json` — `16,384` tracked cells, LZ4 compression, 35 ms quick-load target.

### 7.3 `Genre/Stealth_HighPerception`

- **Purpose:** Systemic stealth where shadows, silhouettes, footsteps, room acoustics, and NPC rumor propagation drive authentic emergent infiltration.
- **Key Overrides (8 modules):**
  - `AI/perception_config.json` — 3× LOS budget (`192/tick`), 8 beliefs/agent, sharper thresholds (`0.12 / 0.35 / 0.65 / 0.92`), longer 11 s search duration, `0.42` crouch visibility, 32 m squad alert sharing.
  - `AI/Senses/sight_sense_config.json` — Fast `0.35 s` LOS cache TTL, heightened `0.95` backlit silhouette boost & `2.85` motion contrast boost, `0.18` detection threshold.
  - `AI/Senses/hearing_sense_config.json` — 1024 acoustic events/tick, sensitive `1.2 dB` min SNR, tighter directional localization cones.
  - `AI/Senses/sensory_cortex_config.json` — Stronger cross-modal Bayesian synergy (`1.65`), elevated sight (`1.35`) & hearing (`1.25`) weights, slower belief decay (`0.16/s`), 8 fused beliefs & 16 obs/entity/tick.
  - `AI/social_memory_config.json` — Wider Tier 0/1/2 simulation radii (`45 / 110 / 260 m`), 6-hop rumor spread, 32 episodic events/NPC.
  - `AI/pacing_and_response_config.json` — Deliberate tension curve (`environment_tension` weight `0.28`, buildup patrol bias `0.45`, longer 7.5–22 s recovery breathers).
  - `Audio/acoustic_propagation_config.json` — 5 reflection bounces, 96 reflection rays, 144 RT60 probes, 24 early taps, 6 portal hops up to 90 m.
  - `Audio/spatial_audio_engine_config.json` — 48 physical / 192 total spatial voices, 512-slot command ring, 130 cm diffraction probe radius.

### 7.4 `Genre/LargeBattle_CrowdsAndDestruction`

- **Purpose:** Pitched battles and structural sieges scaling to 150,000 crowd agents, 256 coordinated squads, 8,192 animated combatants, 128 falling rigid masonry islands, and 1,048,576 battle particles.
- **Key Overrides (8 modules):**
  - `AI/Frontier/gpu_massive_crowd_sim_config.json` — 150k agents, 131k hash buckets, 384 hero promotions/demotions, 128 threat impulses, expanded 6.5 m panic contagion & 150 m LOD radius.
  - `AI/crowd_steering_config.json` — 4096 close-quarters steered agents, 24 neighbors, 6 separation iterations.
  - `AI/squad_director_config.json` — 256 squads × 32 members, doubled melee/ranged/heavy attack token capacities (`4 / 4 / 2`), 512 token cooldowns.
  - `Animation/Frontier/crowd_anim_batcher_config.json` — 8192 batched agents, 128 Tier-0 hero slots, 768 Tier-1 mid slots, 32-agent parallel chunks.
  - `World/Destruction/destruction_system_config.json` — 128 active rigid islands, 24 dust events/impact, dramatic `1.35x` cascade drama & `1.6x` dust plume scales, extended `25 / 65 / 150 m` debris LOD distances.
  - `Physics/Rigid/parallel_solver_config.json` — 8 iterations with aggressive parallel island splitting (`32 / 48`).
  - `VFX/gpu_vfx_config.json` — 1M particles, 256 emitters, 1024 ribbons & decals.
  - `Audio/dynamic_mix_and_music_config.json` — 32 physical / 128 total psychoacoustic voices, `38 dB` HDR dynamic range, `20 dB` sidechain explosion ducking.

### 7.5 `Genre/Maritime_OceanAndStorm`

- **Purpose:** Physically coupled open-ocean and coastal gale simulation combining JONSWAP swell spectra, seawater hull buoyancy, vortex gust fields, storm clouds, salt-spray OIT particles, and marine corrosion weathering.
- **Key Overrides (8 modules):**
  - `Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json` — `512x512` 3-cascade FFT ocean (`36 m` near / `320 m` swell patches), `24 m/s` gale wind, `350 km` fetch, `jonswap_gamma: 4.2`, `choppiness_lambda: 1.55`, aggressive crest foam & shoaling breaks.
  - `Physics/Rigid/Frontier/mesh_sdf_buoyancy_collider_config.json` — Seawater density `1025.0 kg/m^3`, 16 mesh & SDF hull contacts, higher wave drag & added-mass coupling (`0.62`).
  - `Physics/Frontier/aero_vortex_field_config.json` — 8192 vortex particles, strong `2.8 m/s` curl turbulence, `1.35x` vortex stretching.
  - `Physics/Fluids/fluid_gas_compute_config.json` — Heightened SWE & air vorticity (`0.28 / 0.42`), slower foam decay (`0.25/s`), lower `0.85` splash emission threshold.
  - `Physics/Thermo/condensation_config.json` — Cold maritime gale defaults (`8.5 C`, `92%` RH, `22 m/s` wind, `26 mm/hr` rain).
  - `World/Clouds/nubis_clouds_config.json` — `86%` storm cloud deck (`700–8500 m`), `superstorm_intensity: 0.72`, `28 m/s` cloud winds, 72 far steps.
  - `VFX/Frontier/coupled_oit_gpu_vfx_config.json` — 512k OIT sea-spray particles, 512 vortex slots, 2048 fluid feedback bricks, 512 px Deep Opacity Map (`extinction_scale: 3.1`).
  - `Materials/weathering_field_config.json` — `35 g/kg` open-ocean salinity, `4.5x` maritime salinity corrosion boost, `26 mm/hr` rain runoff.

---

## 8. Category 3: LookDev Presets (Layer 3 — Optics, Film Stock, Color & Lighting)

Layer 3 presets establish **camera sensor & lens character, emulsion/film stock, ACES/AgX/Khronos HDR color pipelines, atmospheric scattering, LightStudio rigs, and post-process mood**.

### 8.1 `LookDev/GoldenHour_Cinema_Vision3`

- **Visual Signature:** Warm late-afternoon magic-hour cinema.
- **Optics & Film:** VistaVision (`36.7 × 25.54 mm`) 50 mm f/2.0 prime, 9-blade iris, ISO 250, 180° shutter; **Kodak Vision3 250D** (`blend: 0.92`) with warm red halation (`1.15`), fine daylight grain (`0.72`), ND 0.6 & sky polarizer (`0.55`), Display P3 output.
- **Color & Atmosphere:** ACES 2.0 on Apple XDR EDR, warm golden CDL slope `[1.06, 1.0, 0.91]`, `1.65` Mie turbidity, `golden_hour` LightStudio (`EV100 13.0`), forward-scattering golden fog (`anisotropy_g: 0.78`), 42% cumulus with `1.65x` silver lining.

### 8.2 `LookDev/NoirRain_Anamorphic_5222`

- **Visual Signature:** Gritty rain-slicked nocturnal neo-noir with wide horizontal anamorphic flares and desaturated silver-halide contrast.
- **Optics & Film:** Super35 3-perf 40 mm f/2.0 **2.0x anamorphic** (`mumps: 0.18`, barrel `k1: -0.06`, lateral CA `0.45`, heavy optical & mechanical vignetting); **Eastman Double-X 5222** (`blend: 0.85`, high `1.28` print contrast, `0.32` saturation, strong `1.55` halation, `1.35` grain, `0.12` gate weave, half-res glare pyramid).
- **Lighting & Wetness:** `noir_streetlamp_fog` LightStudio (`EV100 4.5`), cool blue-slate CDL grade (`saturation: 0.42`), wet-film hybrid reflections (`wetness_floor: 0.58`, `rain_ripple_intensity: 1.35`, `2.8 cm` puddles), dense night fog (`base_density: 0.042`), and `18 mm/hr` rain weathering.

### 8.3 `LookDev/OvercastNordic_SoftNatural`

- **Visual Signature:** Quiet, overcast northern-European naturalism with soft shadows and true-to-life muted palettes.
- **Optics & Film:** Full-frame 35 mm f/2.8 clean spherical prime (minimal CA/vignette); **Fuji Eterna 500T** (`blend: 0.65`, halation off, subtle `0.45` grain, soft `0.92` print contrast).
- **Color & Atmosphere:** **AgX** tone mapper, cool-neutral CDL (`saturation: 0.86`), 88% low stratus cloud canopy (`950–3400 m`), boosted 4×4 multi-bounce GTAO (`world_radius: 62 cm`) so geometry retains rich contact grounding even without harsh sun shadows.

### 8.4 `LookDev/MoonlitCathedral_Candlelight`

- **Visual Signature:** Dramatic warm-vs-cool chiaroscuro sacred architecture with stained-glass chromatic light shafts.
- **Optics & Film:** Full-frame fast 28 mm f/1.4 (11-blade iris, ISO 1600, 16.5 stops DR); **Kodak Vision3 500T** tungsten stock (`halation: 1.45`, `grain: 0.95`, `print_contrast: 1.14`).
- **Lighting & Caustics:** `candlelit_interior` LightStudio (`EV100 3.5`, `sky_portal_gain: 1.8`), 512 area/IES lights with 64-step volumetric gobos, 64-candidate ReSTIR GI, and **1024×1024 flint-glass chromatic dispersion spectral caustics** in ACEScg.

### 8.5 `LookDev/ArcticAurora_SubZero`

- **Visual Signature:** Crystal-clear sub-zero polar twilight with emerald/violet aurora HDR highlights and micro-sparkling frost.
- **Optics & Color:** ARRI Alexa 65 (`54.12 × 25.58 mm`) 24 mm f/1.8 wide lens, ACES 2.0 on 1600-nit Apple XDR (`edr_headroom: 2.5`), crisp blue-green CDL (`slope: [0.92, 1.03, 1.09]`).
- **Atmosphere, Ice & Glints:** Ultra-clean polar air (`mie_turbidity: 0.45`, `ozone: 2.2x`, 80 km aerial distance), blue-transmitting ice Burley SSS (`[2.4, 3.8, 5.2] mm`, 11 taps, ice clearcoat IOR `1.31`), **1024/UV polarized wave-optics snow glints** (`14` LOD levels), and `-18 C` (`255.15 K`) snowfall weathering.

### 8.6 `LookDev/StudioPortrait_Softbox_XDR`

- **Visual Signature:** Neutral, distortion-free colorist/character-artist reference booth calibrated for Apple Pro Display XDR.
- **Optics & Film:** Full-frame **85 mm f/2.0** portrait prime focused at `1.85 m` (zero CA, zero distortion, 11 curved iris blades, ISO 100); `neutral_linear` film stock (`blend: 0.0`, halation & grain disabled, `edr_headroom: 4.0`, Display P3).
- **Color & Shading:** ACEScg working space + CAT16 adaptation + **Khronos PBR Neutral** tone mapper (zero hue shift on skin & textiles!), `studio_3point_lookdev` LightStudio (`bounce_card_reflectance: 0.92`), high-res 128×64 LTC softbox LUTs, 13-tap skin Burley SSS (`[3.67, 1.37, 0.68] mm`) + Marschner hair + fabric sheen, zero fog.

---

## 9. Category 4: Authoring Presets (Layer 4 — Character, Catalog, CI & LiveDev)

Layer 4 presets override **pipeline limits, authoring validator rules, determinism guarantees, and live developer diagnostics**. They sit cleanly on top of any Performance + Genre + LookDev stack.

### 9.1 `Authoring/HeroCharacter_12Weights_HighBone`

- **Purpose:** Unlocks film-grade hero character rigging, cloth, facial FACS, and strict asset validation without bumping into gameplay-NPC defaults (8 weights / 512 bones).
- **Overridden Modules (9):**
  - `Rigging/Frontier/gpu_skinning_and_micro_deform_config.json` — `max_bones: 2048`, `max_bone_influences: 12`, `max_contact_pairs: 256`, `max_rbf_targets: 1024`, full DQS + multi-segment twist + self-contact + edge-strain wrinkles.
  - `Rigging/Frontier/anatomical_skeleton_rig_config.json` — `ellipsoid_newton_iters: 14`, `breath_exertion_gain: 1.45`, `max_demi_pointe_deg: 76.0`.
  - `Rigging/Frontier/facial_rig_system_config.json` — `au_channel_count: 128`, `max_combo_rules: 256`, `au_smooth_rate_hz: 36.0`, `vor_gain: 0.95`.
  - `Rigging/Frontier/neural_tissue_deformer_config.json` — Expanded `256` input/hidden dims, `32` default / `128` max PCA modes, 1 MiB weight budget, NEON accelerated.
  - `Rigging/rbf_correctives_config.json` — `2048` poses/targets, `512` drivers, Wendland C2 + quaternion geodesic distance, normal renormalization enabled.
  - `Physics/Frontier/xpbd_soft_body_cloth_config.json` — `12` substeps/frame, `2` iterations, 65k particles, 196k stretch / 98k bend / 32k rod / 2048 Hill muscle constraints.
  - `Cooker/asset_validator_config.json` & `Geometry/mesh_processor_config.json` — Synchronized `max_bone_influences: 12`, tighter `0.002` skin weight tolerance, 2× QEM boundary/UV/skin seam preservation weights, OSL rejection strictly enforced.
  - `Tools/character_workbench_config.json` — 512 pose book entries, stricter `0.65 / 0.92` joint limit warning/error thresholds.

### 9.2 `Authoring/MegaCatalog_4096Materials_Unbounded`

- **Purpose:** Eliminates small-project authoring caps for expansive multi-biome worlds and studio-wide material/asset libraries.
- **Overridden Modules (8):**
  - `Materials/material_traits_config.json` — `initial_material_capacity: 4096`, `max_materials: 0` (unbounded), `256` matter slots, `512` fabric stock slots.
  - `Materials/substrate_material_config.json` — `initial_table_capacity: 4096`, `max_bindless_records: 262144`, `allow_unbounded_table_growth: true`, `white_furnace.max_gpu_records: 4096`, compiler `max_subgraph_depth: 32` / `512` ops / `32` registers (`reject_osl_nodes: true`).
  - `Cooker/asset_validator_config.json`, `Cooker/asset_cooker_config.json`, `Geometry/mesh_processor_config.json` — Expanded 128-vertex / 256-triangle meshlets, 12 bone influences, zero-cap (`0`) unbounded cooker limits with mandatory open checksum verification and OSL rejection.
  - `Streaming/texture_stream_pool_config.json` — 8192 textures, 32,768 feedback items, 128 MiB tail heap, 1 GiB high-mip pool, 32 loads/frame.
  - `Core/entity_config.json` & `Core/scene_config.json` — Pre-reserves 16k entities/pools and 16k/49k mesh vertex/index capacities with unbounded (`0`) per-mesh caps.

### 9.3 `Authoring/Deterministic_CI_And_Replay`

- **Purpose:** Guarantees bit-exact determinism for headless CI pipelines, regression gates, lockstep multiplayer testing, and binary-search desync bisection.
- **Overridden Modules (8):**
  - `Core/system_scheduler_config.json` — `allow_parallel: false`, `measure_cpu_telemetry: false`, `default_max_catch_up_steps: 1`, `max_causal_iterations: 8192`.
  - `Core/jobs_config.json` & `Core/all_core_runtime_config.json` — Pins execution to 1 deterministic thread (`max_worker_threads: 1`, `max_team_threads: 1`) with `0 us` spin waits (zero wasted CI runner CPU).
  - `Gameplay/deterministic_net_sync_config.json` — High-precision quantization (`pos_bits: 22`, `vel_bits: 16`, `quat_comp_bits: 14`), `0`-frame input delay, 60-frame rollback ring.
  - `Persistence/save_replay_system_config.json` — 65,536-tick input ring, 512 keyframes (64 KiB each), checksum verification mandatory.
  - `Persistence/Frontier/atomic_save_journal_config.json` — 4-slot backup ring, mandatory `F_FULLFSYNC`, mandatory HMAC-SHA256 verification, legacy unauthenticated saves rejected.
  - `Persistence/Frontier/long_replay_desync_bisector_config.json` — Dense 600-tick (10 s) chunks & keyframes, single-threaded LZ4 compression, per-subsystem digests enabled, 64 bisector probes.
  - `Physics/Rigid/parallel_solver_config.json` — `enable_parallel: false`, `max_worker_threads: 1`, `velocity_iterations: 12`.

### 9.4 `Authoring/LiveDev_HotReload_Studio`

- **Purpose:** Maximizes developer visibility and live iteration speed during active studio work without sacrificing engine correctness.
- **Overridden Modules (8):**
  - `Telemetry/profiler_config.json` — 64 threads, 65,536 samples/thread, 8192 GPU ring, 16,384 causal ring, 2048 roofline entries.
  - `Telemetry/debug_draw_config.json` — 131,072 lines, 32,768 triangles, 4096 text anchors.
  - `Telemetry/console_config.json` — 2048 history entries, 512 CVars, 256 commands, 255-byte string CVars.
  - `Remote/server_config.json` — 32 clients, 8 MiB max request, 1024 queued requests, 64 MiB outbox, `4000 us` pump budget.
  - `Combat/combat_inspector_config.json` — 1200-frame ring (20 s @ 60 fps), 16 hitboxes / 32 hurtboxes / 16 detached parts / 32 effects per frame.
  - `Graph/Frontier/node_graph_debugger_and_gpu_backend_config.json` — Emits readable Metal debug comments (`emit_debug_comments: true`), 8192-entry trace ring, 256 breakpoints, 16,384 step & diff budgets (`reject_osl_script_nodes: true` preserved!).
  - `Streaming/shader_pipeline_streamer_config.json` — 32 concurrent compiles, 16 submits/tick, maximized concurrent compilation + automatic binary archive population.
  - `Cooker/asset_cooker_config.json` — Checksum verification enabled, unbounded assets/materials for frictionless asset drops.

---

## 10. Production Stacking Recipes (C++20 & CLI `ORRA_CONFIG_OVERRIDES`)

### Recipe 1: Flagship Rainy Swordplay Action (M5 Max 4K60)

```cpp
// C++20:
engine::core::requireConfigOrThrow(engine::core::PresetLibrary::applyStack({
    "Performance/M5Max_4K60_Ultra",
    "Genre/TacticalAction_Swordplay",
    "LookDev/NoirRain_Anamorphic_5222",
    "Authoring/HeroCharacter_12Weights_HighBone"
}));
```

```bash
# Equivalent Zero-Code CLI:
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/M5Max_4K60_Ultra:\
OrraMetal/Engine/Presets/Genre/TacticalAction_Swordplay:\
OrraMetal/Engine/Presets/LookDev/NoirRain_Anamorphic_5222:\
OrraMetal/Engine/Presets/Authoring/HeroCharacter_12Weights_HighBone \
  ./Saved/OrraMetal/YourGame
```

**What deep-merges cleanly here:**
- `HybridReflectionsConfig`: inherits `half_res_mode: false` and `max_ssr_steps: 48` from `M5Max_4K60_Ultra`, while `NoirRain_Anamorphic_5222` layers `wetness_floor: 0.58`, `roughness_cutoff: 0.65`, and `rain_ripple_intensity: 1.35` on top.
- `SystemSchedulerConfig`: `TacticalAction_Swordplay` bumps `rigid_physics_substeps` from `2` to `3` while keeping `M5Max_4K60_Ultra`'s `120 Hz` physics and animation rates.
- `GpuSkinningAndMicroDeformConfig` / `AssetValidatorConfig` / `MeshProcessorConfig`: `HeroCharacter_12Weights_HighBone` raises all three consistently to `12` skin weights and `2048` bones.

### Recipe 2: Character LookDev Booth on Apple Pro Display XDR

```cpp
engine::core::requireConfigOrThrow(engine::core::PresetLibrary::applyStack({
    "Performance/HeroCinematic_OfflineCapture",
    "LookDev/StudioPortrait_Softbox_XDR",
    "Authoring/HeroCharacter_12Weights_HighBone",
    "Authoring/LiveDev_HotReload_Studio"
}));
```

### Recipe 3: Seamless Open-World Maritime Adventure (Golden Hour + Mega Catalog)

```cpp
engine::core::requireConfigOrThrow(engine::core::PresetLibrary::applyStack({
    "Performance/M5Max_4K60_Ultra",
    "Genre/OpenWorld_Exploration",
    "Genre/Maritime_OceanAndStorm",
    "LookDev/GoldenHour_Cinema_Vision3",
    "Authoring/MegaCatalog_4096Materials_Unbounded"
}));
```

### Recipe 4: 8 GiB MacBook Air Stealth Playtesting

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Genre/Stealth_HighPerception:\
OrraMetal/Engine/Presets/LookDev/OvercastNordic_SoftNatural:\
OrraMetal/Engine/Presets/Performance/Laptop_8GiB_LeanMemory \
  ./Saved/OrraMetal/YourGame
```

> **Tip:** Putting `Performance/Laptop_8GiB_LeanMemory` last guarantees lean memory & thermal budgets take top priority on memory-constrained laptops even if a Genre preset asks for larger pools.

### Recipe 5: Deterministic Headless CI & Replay Bisection Matrix

```bash
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Genre/LargeBattle_CrowdsAndDestruction:\
OrraMetal/Engine/Presets/Authoring/Deterministic_CI_And_Replay \
  ./Saved/OrraMetal/BattleSoakTest
```

Because `Authoring/Deterministic_CI_And_Replay` sits at the top of the stack, it enforces `allow_parallel: false` and `max_worker_threads: 1` across `SystemScheduler`, `Jobs`, `AllCoreRuntime`, and `ParallelSolver` while preserving `LargeBattle`'s 150k crowd, squad, and destruction domain parameters!

### Recipe 6: Interactive Console / Runtime Preset Discovery & Switching

```cpp
#include "Engine/Core/PresetLibrary.hpp"
#include <cstdio>

void printAvailableLookDevPresets() {
    for (const auto& preset : engine::core::PresetLibrary::listByCategory("LookDev")) {
        auto card = engine::core::PresetLibrary::describe(preset.id);
        if (card) {
            std::printf("%s\n\n", card.value().c_str());
        }
    }
}
```

---

## 11. Unified Stacking with Per-Subsystem Presets (`Subsystems/**`)

`PresetLibrary::discover()` recursively walks `OrraMetal/Engine/Presets/` up to `max_discovery_depth` (default `8`) and discovers every directory containing a `preset_manifest.json` — regardless of nesting depth:

- **Depth 2 (Cross-Cutting Studio Profiles):**
  `OrraMetal/Engine/Presets/<Category>/<PresetName>/preset_manifest.json`
  (e.g. `Performance/M5Max_4K60_Ultra`, `LookDev/NoirRain_Anamorphic_5222`)
- **Depth 3+ (Per-Subsystem Profiles):**
  `OrraMetal/Engine/Presets/Subsystems/<Domain>/<PresetName>/preset_manifest.json`
  (documented in `OrraMetal/Engine/Docs/Core/SubsystemPresetsCatalog.md`)

Because both live in the same unified catalog, you can append a surgical per-subsystem override directly onto a cross-cutting stack in a single call:

```cpp
engine::core::requireConfigOrThrow(engine::core::PresetLibrary::applyStack({
    "Performance/M5Max_4K60_Ultra",          // Layer 1: hardware budget
    "Genre/TacticalAction_Swordplay",        // Layer 2: combat & AI feel
    "LookDev/GoldenHour_Cinema_Vision3",     // Layer 3: warm cinema look
    "Authoring/LiveDev_HotReload_Studio",    // Layer 4: profiler & debug draw
    "Subsystems/Camera/Anamorphic_2x_Scope"  // Layer 5: single-subsystem swap (if present in Subsystems/)
}));
```

All layers participate in the same strict `auditDirectorySchema()` check, atomic `reloadAllModified()` swap, and transactional rollback.

---

## 12. Complete C++20 API & Mirrored Config Reference

### 12.1 `engine::core::PresetLibrary` (`Engine/Core/PresetLibrary.hpp`)

| Method | Signature | Behavior & Failure Mode |
|---|---|---|
| `discover` | `static ConfigResult<std::vector<PresetManifest>> discover(const std::filesystem::path& rootDir = {})` | Recursively walks `rootDir` (defaults to `<configRoot>/Engine/Presets`) up to `max_discovery_depth`. Rejects duplicate preset `id`s (`ParseError`), malformed JSON, or missing root (`FileNotFound`). Caches sorted catalog in memory. |
| `listPresets` | `static std::vector<PresetManifest> listPresets()` | Auto-discovers if needed; returns all discovered manifests sorted by `(recommended_stack_layer, id)`. |
| `listByCategory` | `static std::vector<PresetManifest> listByCategory(std::string_view category)` | Filters catalog by exact `category` string (e.g. `"Performance"`, `"LookDev"`, `"Genre"`, `"Authoring"`). |
| `find` | `static std::optional<PresetManifest> find(std::string_view presetId)` | Looks up a preset by exact `id` (e.g. `"LookDev/NoirRain_Anamorphic_5222"`). |
| `describe` | `static ConfigResult<std::string> describe(std::string_view presetId)` | Formats a human-readable summary card (title, layer, hardware, frame/memory notes, tags, modules, path). Fails with `FileNotFound` on unknown ID. |
| `apply` | `static ConfigResult<PresetManifest> apply([ConfigRegistry&,] std::string_view presetId)` | Audits overlay schema (when `audit_schema_on_apply` is true), appends preset directory as override search root, and hot-reloads loaded slots. Rolls back on any error. |
| `applyStack` | `static ConfigResult<size_t> applyStack([ConfigRegistry&,] std::span<const std::string_view> or std::initializer_list<std::string_view>)` | Atomically validates all IDs & overlay schemas before mutation, replaces search roots in exact ascending precedence order, and hot-reloads loaded slots. Rolls back ALL slots on any failure. |
| `resetToDefaults` | `static ReloadAllSummary resetToDefaults([ConfigRegistry&])` | Clears override search roots, clears `activePresetStack()`, and reloads all loaded configs back to unmodified `Engine/Config/**` base defaults. |
| `activePresetStack` | `static std::vector<std::string> activePresetStack()` | Returns the currently active ordered preset ID list. |
| `auditDirectorySchema` | `static ConfigResult<SchemaAuditReport> auditDirectorySchema(presetDir, baseEngineConfigDir, cfg = {})` | Recursively validates every `*_config.json` in `presetDir` against live `baseEngineConfigDir`: strict RFC 8259 JSON, matching `schema_version`, zero unknown keys at any nesting depth, matching value kinds (and array element kinds). |
| `parseManifestFile` | `static ConfigResult<PresetManifest> parseManifestFile(manifestPath, strictSchema = true, cfg = {})` | Parses a `preset_manifest.json` using `Config.hpp`'s strict parser. `strictSchema = true` enforces all 11 standard fields with `ConfigReader::finishStrict()`. |
| `bindRegistry` / `defaultRegistry` | `static void bindRegistry(ConfigRegistry*)` / `static ConfigRegistry& defaultRegistry()` | Binds an application-owned `ConfigRegistry` for the 1-argument convenience overloads (`apply(id)`, `applyStack({...})`, `resetToDefaults()`). |
| `loadConfigFromRegistry` | `static ConfigResult<const PresetLibraryConfig*> loadConfigFromRegistry(ConfigRegistry&)` | Loads `Engine/Config/Core/preset_library_config.json` via `ConfigRegistry` and activates its policy settings. |

### 12.2 Mirrored Configuration: `Engine/Config/Core/preset_library_config.json`

```json
{
  "schema_version": 1,
  "default_presets_relative_dir": "Engine/Presets",
  "manifest_filename": "preset_manifest.json",
  "expected_manifest_schema_version": 1,
  "max_discovery_depth": 8,
  "max_stack_depth": 32,
  "max_presets_discovered": 4096,
  "strict_manifest_fields": true,
  "allow_extended_manifest_keys": true,
  "audit_schema_on_apply": true,
  "rollback_on_reload_error": true,
  "allow_numeric_int_to_double_widening": true
}
```

| Key | Type | Valid Range | Meaning |
|---|---|---|---|
| `schema_version` | `uint32` | `1` | Strict schema contract version. |
| `default_presets_relative_dir` | `string` | Non-empty | Root directory relative to `discoverConfigRoot()` (`"Engine/Presets"`). |
| `manifest_filename` | `string` | Non-empty | Manifest filename sought in each preset directory (`"preset_manifest.json"`). |
| `expected_manifest_schema_version` | `uint32` | `[1, 1024]` | Required `schema_version` value in manifests that declare it. |
| `max_discovery_depth` | `uint32` | `[1, 64]` | Maximum directory nesting depth scanned by `discover()`. |
| `max_stack_depth` | `uint32` | `[1, 1024]` | Maximum simultaneous presets in one `applyStack()` call. |
| `max_presets_discovered` | `uint32` | `[1, 1048576]` | Safety cap against accidental symlink/recursive directory explosions. |
| `strict_manifest_fields` | `bool` | `true/false` | Enforce standard manifest schema fields. |
| `allow_extended_manifest_keys` | `bool` | `true/false` | Permit extra domain metadata keys during heterogeneous discovery (`Subsystems/**`); `parseManifestFile(..., true)` always enforces `finishStrict()`. |
| `audit_schema_on_apply` | `bool` | `true/false` | Run `auditDirectorySchema()` before mutating `ConfigRegistry` during `apply()` / `applyStack()`. |
| `rollback_on_reload_error` | `bool` | `true/false` | Atomically revert `ConfigRegistry` search roots & reload prior boxes if any slot fails reload. |
| `allow_numeric_int_to_double_widening` | `bool` | `true/false` | Allow integer JSON literals (e.g. `2`) to override floating-point base keys (e.g. `1.5`), while strictly rejecting floats (e.g. `2.5`) on integer base keys. |

---

## 13. Authoring Your Own Studio or Game Preset (Step-by-Step Walkthrough)

Creating a custom preset for your studio, milestone demo, or specific game biome takes under 5 minutes and requires **zero C++ recompilation**.

### Step 1: Choose Your Preset Directory Path

- **Project/Game-Specific Presets (Recommended for Studio Titles):**
  Place under `OrraMetal/Game/Presets/<Category>/<YourPresetName>/` or any external studio directory passed to `PresetLibrary::discover(myPresetsDir)` / `ORRA_CONFIG_OVERRIDES`.
- **Engine-Wide Reusable Presets:**
  Place under `OrraMetal/Engine/Presets/<Category>/<YourPresetName>/` (keep 100% free of game-specific names or assets!).

### Step 2: Inspect the Live Base Config & C++ `fromConfig()` Bounds

Before touching a single key, always open:
1. The live base file: `OrraMetal/Engine/Config/<Subdir>/<module>_config.json`
2. Its C++ reader: `OrraMetal/Engine/<Subdir>/<Module>.hpp` (`fromConfig()`)

Verify:
- Exact snake_case key names & nesting hierarchy
- Exact data type (`int` vs `float` vs `bool` vs `string` vs array)
- Exact enum strings (e.g., `"aces_2_0"`, `"agx"`, `"khronos_pbr_neutral"`)
- Exact `[min, max]` bounds and any cross-field invariants (Section 14)

### Step 3: Author Minimal Partial Deep-JSON Overlays

Create **only** the `*_config.json` files you intend to customize, overriding **only** the keys that belong to your preset:

```text
MyStudioPresets/LookDev/DesertDusk_70mm/
├── preset_manifest.json
├── Camera/
│   ├── physical_lens_config.json
│   └── optical_filters_and_film_config.json
├── Color/
│   └── hdr_display_and_grading_config.json
└── Render/
    └── Lighting/
        └── physical_sky_atmosphere_config.json
```

Example `Camera/physical_lens_config.json` (clean 13-line partial overlay — NOT a 70-line full copy!):

```json
{
  "schema_version": 1,
  "sensor": {
    "format": "imax_70mm_15perf",
    "width_mm": 70.41,
    "height_mm": 52.63
  },
  "optics": {
    "focal_length_mm": 65.0,
    "aperture_fstop": 2.8,
    "natural_vignette_strength": 0.45
  }
}
```

### Step 4: Write `preset_manifest.json`

```json
{
  "schema_version": 1,
  "id": "LookDev/DesertDusk_70mm",
  "category": "LookDev",
  "title": "Desert Dusk — 70mm IMAX & Warm Dust",
  "summary": "Large-format 70mm dusk profile with warm desert Mie dust haze and subtle Kodak Vision3 500T halation.",
  "recommended_stack_layer": 3,
  "tags": ["lookdev", "desert", "dusk", "70mm", "imax"],
  "target_hardware": "All Apple Silicon GPUs",
  "memory_budget_note": "Neutral memory delta (< 4 MiB).",
  "frame_budget_note": "< 0.4 ms GPU overhead for dusk scattering and halation.",
  "overridden_modules": [
    "Camera/optical_filters_and_film_config.json",
    "Camera/physical_lens_config.json",
    "Color/hdr_display_and_grading_config.json",
    "Render/Lighting/physical_sky_atmosphere_config.json"
  ]
}
```

### Step 5: Audit & Verify Automatically in CI

Run `PresetLibrary::auditDirectorySchema()` and strict `fromConfig()` loads in your test or CI harness:

```cpp
auto audit = engine::core::PresetLibrary::auditDirectorySchema(
    "MyStudioPresets/LookDev/DesertDusk_70mm",
    "OrraMetal/Engine/Config"
);
engine::core::requireConfigOrThrow(std::move(audit));
```

And run the repo-wide mirror & boundary linter:

```bash
Tools/orra mirror --include-tests
```

---

## 14. Cross-Field Invariants & Schema Safety Checklist

When combining presets in a multi-layer stack, keep coupled keys together inside the same overlay so stacking can never create a cross-field contradiction:

| Subsystem Config | Coupled Invariant Enforced by C++ `fromConfig()` | Safe Authoring Rule |
|---|---|---|
| `Core/static_tile_blob_config.json` | `lod0_radius <= lod1_radius <= lod2_radius` | Always override all 3 `lod*_radius` keys together. |
| `World/world_partition_config.json` | `cell_size_m` power of two; `rings.{near,mid,far,vista}.radius_cells` & `lod_level` monotonically non-decreasing | Always override all 4 ring `radius_cells` together. |
| `Render/Lighting/radiance_cascades_config.json` | `probe_grid_x` and `probe_grid_y` divisible by `2^(num_cascades - 1)` | Use power-of-two grids (`128`, `256`) with `num_cascades <= 6`. |
| `Render/Lighting/soft_cached_shadows_config.json` | `vsm_physical_pages_x * vsm_physical_pages_y < 65535` | Keep product under 65,535 (e.g., `6x6` to `24x24`). |
| `Render/TAA/checkerboard_taa_config.json` | `min_scale <= max_scale`, `history_blend_min <= history_blend_max` | Override paired min/max bounds together. |
| `Combat/posture_and_clash_config.json` & `Combat/damage_model_config.json` | `perfect_deflect_window_sec <= timed_parry_window_sec` | Always override both parry windows together. |
| `AI/perception_config.json` | `curious < investigating < alert < combat` thresholds | Override all 4 thresholds together when shifting alertness. |
| `AI/social_memory_config.json` | `tier0_radius_m < tier1_radius_m < tier2_radius_m`; `rout_morale < rally_morale` | Override all 3 tier radii together. |
| `AI/pacing_and_response_config.json` | `buildup_enter < peak_enter`; `min_sec <= max_sec` | Override min/max pairs together. |
| `AI/Frontier/gpu_massive_crowd_sim_config.json` | `hero_radius_cm <= lod_near_radius_cm <= lod_mid_radius_cm`; `hash_table_buckets` & `threadgroup_size` powers of two | Override all 3 LOD radii together; keep power-of-two buckets. |
| `Audio/acoustic_propagation_config.json` | `edge_probe_min_radius_cm <= edge_probe_max_radius_cm`; `min_rt60_sec < max_rt60_sec` | Override min/max pairs together. |
| `Audio/dynamic_mix_and_music_config.json` | `max_block_size` power of two; `hdr_window_floor_db < hdr_window_ceiling_db` | Keep block size power of two (`64..4096`). |
| `Physics/Fluids/Frontier/ocean_spectrum_coupler_config.json` | `fft_dim` power of two (`16..2048`) | Use `128`, `256`, `512`, or `1024`. |
| `VFX/Frontier/coupled_oit_gpu_vfx_config.json` | `dom_layer_depths_m` strictly increasing; `max_dt_s >= default_dt_s` | Keep all 4 DOM depths ascending. |
| `Materials/substrate_material_config.json` & `Graph/Frontier/node_graph_debugger_and_gpu_backend_config.json` | `reject_osl_nodes` / `reject_osl_script_nodes` MUST remain `true` | Never disable OSL rejection (native Metal shader graph invariant). |
| Power-of-Two Ring Capacities | `Core/EventBus`, `Core/Jobs`, `Core/Entity`, `Audio/SpatialAudioEngine`, `Cinematics/Sequencer`, `Persistence/SaveReplaySystem`, `Cooker/AssetCooker` | Always pick exact powers of two (`256`, `512`, `1024`, `4096`, `65536`). |

---

## 15. Troubleshooting & Diagnostic Playbook

Every `PresetLibrary` and `ConfigRegistry` failure returns a typed `engine::core::ConfigError` with exact `code`, `filePath`, `keyPath`, `line`, `column`, and human-readable `message`.

| Error Code | Root Cause | Exact Fix |
|---|---|---|
| `[FileNotFound]` on `apply()` / `applyStack()` | Unknown preset ID or wrong working directory before `discover()`. | Verify exact ID with `PresetLibrary::listPresets()` (case-sensitive, e.g. `"LookDev/NoirRain_Anamorphic_5222"`). If launching outside the repo root, set `ORRA_CONFIG_ROOT=/path/to/OrraMetal` or pass an explicit `rootDir` to `discover(rootDir)`. |
| `[FileNotFound]` on `auditDirectorySchema()` | An overlay `*_config.json` inside the preset doesn't match any real path under `OrraMetal/Engine/Config/`. | Compare the relative path inside your preset directory against `OrraMetal/Engine/Config/` (check exact folder capitalization, e.g. `Render/Visuals/hybrid_reflections_config.json`). |
| `[UnknownKey]` | Misspelled key name or key placed at the wrong nesting level in an overlay JSON. | Check `error.filePath`, `error.line`, and `error.keyPath` (e.g. `optics.focal_lenght_mm`) against the corresponding base `Engine/Config/**` file. |
| `[TypeMismatch]` | Wrong JSON type (e.g. floating-point `1024.5` on an integer field like `max_bones`, or `"true"` string instead of `true` bool). | Match the exact base JSON type; integer fields require exact JSON integers without decimals. |
| `[RangeViolation]` | Value passes JSON syntax and key-tree checks, but falls outside C++ `fromConfig()`'s `[min, max]` range, enum set, power-of-two check, or cross-field invariant. | Inspect the `fromConfig()` method in the subsystem's `.hpp` header. Notice that `applyStack()` automatically rolled back ALL previously reloaded slots so your runtime state remains clean! |
| `[SchemaVersionMismatch]` | Overlay specifies `"schema_version": 2` while the base `Engine/Config/**` file is `"schema_version": 1`. | Update the overlay to match the live base config's `schema_version` (or omit `schema_version` in quick programmatic patches, though curated preset files should declare `"schema_version": 1` explicitly). |
| `[ParseError]` | Non-RFC-8259 JSON (comments `//`, trailing commas, duplicate keys, `NaN`/`Infinity`, or duplicate preset `id` across two `preset_manifest.json` files). | Fix the exact `line:column` reported in `ConfigError::format()`. Never include JSON comments or trailing commas. |
| Override Appears Ignored | A higher-precedence layer (`Authoring`, a later preset in `applyStack()`, or `setEngineOverrideJson()`) overwrote the same key, OR the subsystem cached the config before `applyStack()` without calling `reloadAllModified()` / reading from `ConfigRegistry::get<T>()`. | Check `PresetLibrary::activePresetStack()` order and `ORRA_CONFIG_OVERRIDES`. Always read live runtime configs via `ConfigRegistry::get<T>()` (zero-allocation atomic pointer load) rather than copying structs once at boot. |

---

## 16. Concrete Deep-Merge Trace: Layer-by-Layer Resolution

To visualize why partial deep-JSON overlays make cross-layer stacking completely conflict-free, consider what happens to `Render/Visuals/hybrid_reflections_config.json` when stacking `Performance/M5Max_4K60_Ultra` (Layer 1) beneath `LookDev/NoirRain_Anamorphic_5222` (Layer 3):

### Step 1: Base Mirrored Default (`Engine/Config/Render/Visuals/hybrid_reflections_config.json`)

```json
{
  "schema_version": 1,
  "default_enabled": true,
  "half_res_mode": true,
  "enable_hardware_rt": true,
  "enable_water_film_optics": true,
  "enable_virtual_hit_reprojection": true,
  "enable_svgf_atrous": true,
  "max_ssr_steps": 32,
  "atrous_iterations": 2,
  "max_rt_materials": 1024,
  "roughness_cutoff": 0.55,
  "wetness_floor": 0.04,
  "max_ray_dist_cm": 4500.0,
  "rain_ripple_intensity": 0.65,
  "default_puddle_depth_cm": 1.5
}
```

### Step 2: Layer 1 Overlay (`Presets/Performance/M5Max_4K60_Ultra/Render/Visuals/hybrid_reflections_config.json`)

Overrides **only performance/quality knobs** (`half_res_mode`, `max_ssr_steps`, `atrous_iterations`, `roughness_cutoff`, `max_ray_dist_cm`):

```json
{
  "schema_version": 1,
  "half_res_mode": false,
  "enable_hardware_rt": true,
  "enable_water_film_optics": true,
  "enable_svgf_atrous": true,
  "max_ssr_steps": 48,
  "atrous_iterations": 3,
  "roughness_cutoff": 0.62,
  "max_ray_dist_cm": 6500.0
}
```

### Step 3: Layer 3 Overlay (`Presets/LookDev/NoirRain_Anamorphic_5222/Render/Visuals/hybrid_reflections_config.json`)

Overrides **only rain-art-direction knobs** (`wetness_floor`, `roughness_cutoff`, `rain_ripple_intensity`, `default_puddle_depth_cm`):

```json
{
  "schema_version": 1,
  "enable_water_film_optics": true,
  "wetness_floor": 0.58,
  "roughness_cutoff": 0.65,
  "rain_ripple_intensity": 1.35,
  "default_puddle_depth_cm": 2.8
}
```

### Step 4: Final Merged `HybridReflectionsConfig` C++ POD Provenance Table

| C++ Struct Field | Base Default | After Layer 1 (`M5Max`) | Final After Layer 3 (`NoirRain`) | Winning Provenance |
|---|---:|---:|---:|---|
| `halfResMode` | `true` | **`false`** | **`false`** | `Performance/M5Max_4K60_Ultra` |
| `maxSsrSteps` | `32` | **`48`** | **`48`** | `Performance/M5Max_4K60_Ultra` |
| `atrousIterations` | `2` | **`3`** | **`3`** | `Performance/M5Max_4K60_Ultra` |
| `maxRayDistCm` | `4500.0` | **`6500.0`** | **`6500.0`** | `Performance/M5Max_4K60_Ultra` |
| `roughnessCutoff` | `0.55` | `0.62` | **`0.65`** | `LookDev/NoirRain_Anamorphic_5222` (later wins) |
| `wetnessFloor` | `0.04` | `0.04` | **`0.58`** | `LookDev/NoirRain_Anamorphic_5222` |
| `rainRippleIntensity` | `0.65` | `0.65` | **`1.35`** | `LookDev/NoirRain_Anamorphic_5222` |
| `defaultPuddleDepthCm` | `1.5` | `1.5` | **`2.8`** | `LookDev/NoirRain_Anamorphic_5222` |
| `svgfSigmaDepth` | `0.03` | `0.03` | **`0.03`** | Base `Engine/Config` (untouched) |
| `waterAbsorptionSigmaM` | `[0.45, 0.12, 0.05]` | unchanged | **`[0.45, 0.12, 0.05]`** | Base `Engine/Config` (untouched) |

Notice the result: you get **M5 Max's full-resolution 48-step hardware-RT reflections** AND **NoirRain's 2.8 cm rippled puddles and 0.58 wet floor**, without either preset having to know the other exists!

---

## 17. Live Hot-Reload, Rapid A/B LookDev & CI Matrix Workflows

### 17.1 Interactive Artist Hot-Reload Loop

Because `ConfigRegistry` tracks file modification timestamps (`mtime`, `size`, `inode`) for **both** base configs and every active preset overlay file, artists can tune a preset live while the engine runs:

```cpp
// In your studio / tool tick (outside the tight simulation inner loop, e.g. at 4 Hz):
if (frameCounter % 15 == 0) {
    const engine::core::ReloadAllSummary summary = registry.reloadAllModified();
    if (!summary.errors.empty()) {
        for (const auto& err : summary.errors) {
            // Invalid edits never crash or corrupt the live scene — previous valid POD stays active!
            console.logError(err.format());
        }
    } else if (summary.reloaded > 0) {
        console.logInfo("Hot-reloaded " + std::to_string(summary.reloaded) + " config(s)");
    }
}
```

### 17.2 Instant 1-Frame LookDev A/B Cycling

Switch between all 6 LookDev presets at runtime while keeping your Performance, Genre, and Authoring layers intact:

```cpp
constexpr std::array<std::string_view, 6> kLookDevCycle = {
    "LookDev/GoldenHour_Cinema_Vision3",
    "LookDev/NoirRain_Anamorphic_5222",
    "LookDev/OvercastNordic_SoftNatural",
    "LookDev/MoonlitCathedral_Candlelight",
    "LookDev/ArcticAurora_SubZero",
    "LookDev/StudioPortrait_Softbox_XDR",
};

void selectLookDevIndex(engine::core::ConfigRegistry& reg, size_t idx) {
    auto res = engine::core::PresetLibrary::applyStack(reg, {
        "Performance/M5Max_4K60_Ultra",
        "Genre/TacticalAction_Swordplay",
        kLookDevCycle[idx % kLookDevCycle.size()],
        "Authoring/LiveDev_HotReload_Studio",
    });
    if (!res) {
        std::fprintf(stderr, "LookDev switch failed: %s\n", res.error().format().c_str());
    }
}
```

### 17.3 Automated CI Regression Matrix via `ORRA_CONFIG_OVERRIDES`

Run identical engine tests across hardware tiers and deterministic settings without branching your test binary:

```bash
# 1. Verify bit-exact deterministic replay under CI:
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Genre/TacticalAction_Swordplay:\
OrraMetal/Engine/Presets/Authoring/Deterministic_CI_And_Replay \
  Tools/orra lock -- ./Saved/OrraMetal/YourDeterministicTest

# 2. Verify lean 8 GiB memory footprint fits inside laptop budget:
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/Laptop_8GiB_LeanMemory:\
OrraMetal/Engine/Presets/Genre/Stealth_HighPerception \
  Tools/orra lock -- ./Saved/OrraMetal/YourMemoryBudgetTest

# 3. Verify 4096-material unbounded authoring stress test:
ORRA_CONFIG_OVERRIDES=\
OrraMetal/Engine/Presets/Performance/MassiveScale_StressBench:\
OrraMetal/Engine/Presets/Authoring/MegaCatalog_4096Materials_Unbounded \
  Tools/orra lock -- ./Saved/OrraMetal/YourCatalogStressTest
```

---

## 18. Automated Verification & Build Integration (`PresetLibraryTest.cpp`)

### What `OrraMetal/tests/PresetLibraryTest.cpp` Verifies

Every run of `PresetLibraryTest` proves six end-to-end invariants:

1. **Mirrored Config Self-Check:** Loads `Engine/Config/Core/preset_library_config.json` strictly into `PresetLibraryConfig`.
2. **Catalog & Manifest Completeness:** Discovers all 20 cross-cutting presets (`5 Performance`, `6 LookDev`, `5 Genre`, `4 Authoring`), validates every `preset_manifest.json` with strict `finishStrict()`, verifies `find()` / `describe()`, and confirms 1-to-1 parity between `manifest.overridden_modules` and on-disk overlay files.
3. **Deep Key-Tree Subset Audit (`auditDirectorySchema`):** Audits all 163 partial overlay JSON files (~1,327 leaf keys) against live `OrraMetal/Engine/Config/**` base files (`0 UnknownKey`, `0 TypeMismatch`, `0 SchemaVersionMismatch`, `0 FileNotFound`).
4. **Live C++ Engine Schema Validation (All 86 Overridden Subsystems × All 20 Presets):** Loads all **86 distinct real C++ engine config structs** across AI (10), Animation (1), Audio (3), Camera (3), Cinematics (1), Color (2), Combat (5), Cooker (2), Core (8), Gameplay (1), Geometry (1), Graph (1), Input (1), Materials (3), Navigation (1), Persistence (4), Physics (7), Remote (1), Render (13), Rigging (5), Streaming (3), Telemetry (3), Tools (1), VFX (2), and World (4) — applying each of the 20 presets and asserting concrete overridden fields actually reached the final C++ POD structs, then verifying `resetToDefaults()` restores exact base values.
5. **Multi-Layer Stacking & CLI Parity:** Validates 6 distinct 3- and 4-layer stacks covering all 20 presets, verifies the 1-line static `PresetLibrary::applyStack({...})` convenience API, and verifies identical deep-merge behavior via `ORRA_CONFIG_OVERRIDES`.
6. **Recursive Depth-4 Discovery & Strict Negative Controls:** Proves recursive discovery of `Subsystems/<Domain>/<Sub>/<Preset>` trees, proves unknown preset IDs / misspelled keys / float-on-int type mismatches / wrong `schema_version` / nonexistent modules / duplicate preset IDs / rogue manifest keys all fail loudly with exact typed `ConfigErrorCode`s, and proves out-of-range reload failures trigger **full transactional rollback across all loaded slots**.

### Building & Running (Serialized via `Tools/serial-unreal.py`)

```bash
# Format & compile with strict C++20 warnings-as-errors:
xcrun clang-format -i OrraMetal/Engine/Core/PresetLibrary.hpp OrraMetal/tests/PresetLibraryTest.cpp

Tools/orra lock -- xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror \
  -IOrraMetal/Engine/Compat -IAliceSlop/Source/AliceSlop -IOrraMetal -IOrraMetal/Engine/Core \
  OrraMetal/tests/PresetLibraryTest.cpp -o Saved/OrraMetal/PresetLibraryTest -lz -lcompression

Tools/orra lock -- ./Saved/OrraMetal/PresetLibraryTest

# Verify mirror & engine/game architectural boundaries:
Tools/orra mirror --include-tests
```

### `OrraMetal/Makefile` Integration Snippet (For Repo Maintainer)

To wire `PresetLibraryTest` into `OrraMetal/Makefile`'s `TEST_NAMES` target list:

```makefile
TEST_NAMES += PresetLibraryTest
$(OUT)/PresetLibraryTest: TEST_FRAMEWORKS := -lcompression
```

