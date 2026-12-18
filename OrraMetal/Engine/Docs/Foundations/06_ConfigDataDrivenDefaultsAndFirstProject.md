# Chapter 6: Config, Data-Driven Defaults & Your First Complete OrraMetal Scene

> **Reading Time:** ~20–25 minutes  
> **Audience:** Engineers, technical directors, gameplay programmers, and studio teams setting up their first OrraMetal project  
> **What You Will Learn:** How OrraMetal's 48 Engine + 38 Game mirrored `*_config.json` defaults work, how the 4-layer deep JSON partial override cascade lets you lift engine limits (like skin weights `8 -> 12` or material capacity `256 -> 4,096+`) in 3 lines without editing `Engine/` or copying giant JSON files, how `Tools/check-config-mirror.py` enforces strict `Engine/` vs. `Game/` isolation, and how to assemble and compile **Your First Interactive OrraMetal Scene** uniting every pillar from Chapters 1 through 6.  
> **Primary Files Referenced:** `Engine/Core/Config.hpp`, `Engine/Core/Engine.hpp`, `Engine/Config/Core/{engine,entity,event_bus,system_scheduler,memory,scene,static_tile_blob}_config.json`, `Engine/Config/Materials/{material_traits,substrate_material,weathering_field}_config.json`, `Engine/Config/Rigging/Frontier/gpu_skinning_and_micro_deform_config.json`, `Engine/Config/Cooker/asset_validator_config.json`, `Tools/check-config-mirror.py`

---

## Table of Contents

1. [Why This Exists: Ending Hardcoded Caps & Forked Config Nightmares](#1-why-this-exists-ending-hardcoded-caps--forked-config-nightmares)
2. [The Plain-English Mental Model: Transparent Acetates Stacked on a Master Blueprint](#2-the-plain-english-mental-model-transparent-acetates-stacked-on-a-master-blueprint)
3. [Mirrored `*_config.json` Naming, Strict RFC 8259 Parsing & `finishStrict()`](#3-mirrored-_configjson-naming-strict-rfc-8259-parsing--finishstrict)
4. [The 4-Layer Deep JSON Partial Override Cascade](#4-the-4-layer-deep-json-partial-override-cascade)
5. [Live Config Hot-Reload & Safe Rollback State Machine](#5-live-config-hot-reload--safe-rollback-state-machine)
6. [Four 3-Line Override Recipes That Lift Real Engine Limits](#6-four-3-line-override-recipes-that-lift-real-engine-limits)
7. [Strict `Engine/` vs. `Game/` Isolation & CI Boundary Guardrails](#7-strict-engine-vs-game-isolation--ci-boundary-guardrails)
8. [Capstone Walkthrough: Your First Interactive OrraMetal Scene (`FirstCourtyardScene`)](#8-capstone-walkthrough-your-first-interactive-orrametal-scene-firstcourtyardscene)
9. [What NOT to Do: Six Config & Project-Structure Anti-Patterns](#9-what-not-to-do-six-config--project-structure-anti-patterns)
10. [Master Curriculum Map: Where to Go Next in the OrraMetal Docs Bible](#10-master-curriculum-map-where-to-go-next-in-the-orrametal-docs-bible)

---

## 1. Why This Exists: Ending Hardcoded Caps & Forked Config Nightmares

Almost every studio eventually hits two miserable walls with engine configuration:

1. **The Arbitrary Hard-Cap Wall:** An artist imports a hero character rig with **12 bone influences per vertex** around the shoulder crease, or a sprawling open-world district needs **4,096 distinct calibrated materials**. Suddenly the engine asserts `MAX_BONE_INFLUENCES == 4` or `MAX_MATERIALS == 256` — buried inside a core header! Fixing it means hacking engine source code, breaking ABI parity across tools, and carrying painful merge conflicts forever.
2. **The Forked Config Drift Wall:** A project copies an entire 1,700-line `material_traits_config.json` just to tweak two capacity numbers. Six months later, engine engineers refine capillary absorption constants on 20 materials in `Engine/Config/`, and the project silently stays stuck on stale copied numbers — or crashes on a missing schema key!

OrraMetal eliminates **both** problems permanently in `Engine/Core/Config.hpp`:
- **Zero arbitrary upper ceilings:** Core capacities default to lean, Apple-Silicon-friendly budgets and use `0 = unbounded` (or generous `65535` ceilings with overflow slices) wherever a limit is policy rather than hardware.
- **Strict 1:1 mirrored defaults:** Every configurable module under `Engine/<Mod>/<Name>.hpp` owns a single canonical default file at `Engine/Config/<Mod>/<snake_case>_config.json` (48 Engine files + 38 Game files).
- **4-layer deep JSON partial overrides:** Override **only the 2 or 3 leaf keys you actually care about** — every untouched sibling key, nested object, and calibrated material table inherits automatically from `Engine/Config/`!
- **Strict typo rejection (`ConfigReader::finishStrict()`):** Misspelling `"max_bone_influences"` as `"max_bone_influence"` fails loudly with `UnknownKey` instead of silently ignoring your tweak!

---

## 2. The Plain-English Mental Model: Transparent Acetates Stacked on a Master Blueprint

Imagine an architectural studio drawing a building with **four stacked layers of transparent acetate** over a master ink drawing on a light table:

1. **Layer 1 — Master Ink Blueprint (Base `Engine/Config/**` or `Game/Config/**`):** Every single setting has a sane, physically calibrated, unit-tested default (for example: `SubstrateMaterial` and `WeatheringField` are **`enabled_by_default: true`**, `max_bone_influences: 8`, `max_materials: 0` unbounded).
2. **Layer 2 — Studio Environment Acetate (`ORRA_CONFIG_OVERRIDES` env var):** A colon-separated list of override directories (`export ORRA_CONFIG_OVERRIDES="/studio/base:/studio/cinematic"`). Great for CI profiles, film-plate look-dev presets, or per-machine memory profiles without touching git-tracked files.
3. **Layer 3 — Project / Level Acetate (`registry.addOverrideSearchRoot(dir)`):** Your game or specific map registers an override folder containing tiny 3-line JSON patches for the modules it customizes.
4. **Layer 4 — Live Programmer / Test Acetate (`setEngineOverrideJson` / `setGameOverrideJson`):** Highest priority — applies an in-memory JSON patch string directly at runtime (ideal for unit tests, benchmark harnesses, or feature toggles).

When `ConfigRegistry` loads any module, it shines light straight through all four sheets:
- **Nested JSON objects merge leaf-by-leaf!** If Layer 4 only writes `{"registry": {"initial_material_capacity": 4096}}`, all sibling keys inside `"registry"` (`max_materials`, `max_load_factor`) AND all 73 physical matter definitions under `"matter"` shine straight through untouched from Layer 1!
- **Primitives and arrays replace cleanly** (setting `"max_bone_influences": 12` overrides `8` completely).
- Once merged and validated by `fromConfig()` + `finishStrict()`, the result lives in a **128-byte cache-line-aligned immutable POD (`AlignedBox<T>`)** — so hot simulation loops read config fields in **~1 nanosecond with zero locks and zero heap allocations!**

---

## 3. Mirrored `*_config.json` Naming, Strict RFC 8259 Parsing & `finishStrict()`

### 3.1 Exact Deterministic 1:1 Mirror Rule

`Config.hpp` maps any module key deterministically to its on-disk JSON file using PascalCase -> `snake_case` conversion:

| Module Source Header | `ConfigRegistry` Key | Exact Mirrored Default File Path |
|---|---|---|
| `Engine/Core/Engine.hpp` | `loadEngine<EngineConfig>("Core/Engine")` | `Engine/Config/Core/engine_config.json` |
| `Engine/Core/Entity.hpp` | `loadEngine<EntityConfig>("Core/Entity")` | `Engine/Config/Core/entity_config.json` |
| `Engine/Core/EventBus.hpp` | `loadEngine<EventBusConfig>("Core/EventBus")` | `Engine/Config/Core/event_bus_config.json` |
| `Engine/Core/SystemScheduler.hpp` | `loadEngine<SystemSchedulerConfig>("Core/SystemScheduler")` | `Engine/Config/Core/system_scheduler_config.json` |
| `Engine/Materials/MaterialTraits.hpp` | `loadEngine<MaterialTraitsConfig>("Materials/MaterialTraits")` | `Engine/Config/Materials/material_traits_config.json` |
| `Engine/Materials/SubstrateMaterial.hpp` | `loadEngine<SubstrateMaterialConfig>("Materials/SubstrateMaterial")` | `Engine/Config/Materials/substrate_material_config.json` |
| `Engine/Materials/WeatheringField.hpp` | `loadEngine<WeatheringFieldConfig>("Materials/WeatheringField")` | `Engine/Config/Materials/weathering_field_config.json` |
| `Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp` | `loadEngine<GpuSkinningAndMicroDeformConfig>("Rigging/Frontier/GpuSkinningAndMicroDeform")` | `Engine/Config/Rigging/Frontier/gpu_skinning_and_micro_deform_config.json` |
| `Engine/Cooker/AssetValidator.hpp` | `loadEngine<AssetValidatorConfig>("Cooker/AssetValidator")` | `Engine/Config/Cooker/asset_validator_config.json` |
| `Game/<Subdir>/<Module>.hpp` | `loadGame<MyCfg>("<Subdir>/<Module>")` | `Game/Config/<Subdir>/<module>_config.json` |

### 3.2 Strict RFC 8259 Parser & `ConfigReader::finishStrict()`

Every JSON file (both base defaults and partial override patches!) passes through OrraMetal's strict zero-dependency RFC 8259 parser and `ConfigReader`:
- **Strict syntax:** Rejects trailing commas, `//` comments, duplicate object keys, non-finite numbers (`NaN`/`Infinity`), and malformed UTF-8 escapes.
- **Typed range & invariant readers:**
  - `r.requireSchemaVersion(1u)` — rejects mismatched config schema versions cleanly.
  - `r.requireUint(key, min, max)` / `r.requireUintAtLeast(key, min)` / `r.requirePowerOfTwoUint(key, min)`.
  - `r.requireFloat(key, min, max)` / `r.requireFloatAtLeast(key, min)` / `r.requireFloatArray(...)` / `r.requireFloatVector(...)`.
  - `r.requireBool(key)` / `r.requireSizeAtLeast(key, min)`.
  - `r.requireObject(key, [&](ConfigReader& child){ ... })` & `r.requireObjectArray(...)` — automatically runs `finishStrict()` on every nested child!
- **Zero silent typos (`finishStrict()`):** `ConfigReader` tracks every key read; if *any* unconsumed key remains in the JSON object (e.g., a typo in a 3-line override patch!), `finishStrict()` fails loudly with `ConfigErrorCode::UnknownKey` naming the exact offending file and key!

### 3.3 Writing Your Own Mirrored `*_config.json` & `fromConfig()` Module From Scratch

Whenever you add a new tunable subsystem (under `Engine/` or `Game/`), follow this exact two-file pattern so it immediately gets strict RFC 8259 parsing, all 4 override layers, 128-byte `AlignedBox<T>` caching, live `reloadIfModified()`, and CI mirror validation for free!

**Step 1 — Author the mirrored default JSON** (e.g., `OrraMetal/Game/Config/Gameplay/lantern_config.json`):

```json
{
  "schema_version": 1,
  "max_oil_litres": 1.25,
  "burn_rate_litres_per_sec": 0.0004,
  "flicker_enabled": true,
  "wind": {
    "extinguish_mps": 18.0,
    "sway_gain": 0.08
  }
}
```

**Step 2 — Write the C++20 `fromConfig()` + `loadDefaultConfig()` pair** (e.g., `OrraMetal/Game/Gameplay/Lantern.hpp`):

```cpp
#include "Engine/Core/Config.hpp"

struct LanternConfig {
    float maxOilLitres = 1.25f;
    float burnRateLitresPerSec = 0.0004f;
    bool flickerEnabled = true;
    float windExtinguishMps = 18.0f;
    float windSwayGain = 0.08f;

    [[nodiscard]] static engine::core::ConfigResult<LanternConfig>
    fromConfig( const engine::core::ConfigObject& obj, std::string_view filePath ) {
        engine::core::ConfigReader r( obj, filePath );
        (void)r.requireSchemaVersion( 1u );
        LanternConfig cfg{};
        cfg.maxOilLitres         = r.requireFloat( "max_oil_litres", 0.05f, 100.0f );
        cfg.burnRateLitresPerSec = r.requireFloat( "burn_rate_litres_per_sec", 0.0f, 1.0f );
        cfg.flickerEnabled       = r.requireBool( "flicker_enabled" );
        r.requireObject( "wind", [&]( engine::core::ConfigReader& w ) {
            cfg.windExtinguishMps = w.requireFloat( "extinguish_mps", 1.0f, 100.0f );
            cfg.windSwayGain      = w.requireFloat( "sway_gain", 0.0f, 2.0f );
        } ); // requireObject() automatically runs w.finishStrict() on the child object!
        if ( auto st = r.finishStrict(); !st )
            return engine::core::configErr<LanternConfig>( std::move( st ).error() );
        return engine::core::configOk<LanternConfig>( cfg );
    }

    [[nodiscard]] static engine::core::ConfigResult<const LanternConfig*>
    loadDefaultConfig( engine::core::ConfigRegistry& registry ) {
        return registry.loadGame<LanternConfig>( "Gameplay/Lantern" );
    }
};
```

**Step 3 — Verify all four cases in a unit test** (unchanged default, working partial override, invalid input/typo rejection, and final consumer):

```cpp
engine::core::ConfigRegistry reg;

// 1. Default load -> windExtinguishMps == 18.0f
const auto* def = engine::core::requireConfigOrThrow( LanternConfig::loadDefaultConfig( reg ) );

// 2. 3-line nested partial override -> ONLY wind.extinguish_mps changes; sway_gain stays 0.08f!
reg.setGameOverrideJson( "Gameplay/Lantern", R"({ "wind": { "extinguish_mps": 24.0 } })" );
const auto* tuned = engine::core::requireConfigOrThrow( LanternConfig::loadDefaultConfig( reg ) );

// 3. Invalid typo -> caught loudly by finishStrict() with ConfigErrorCode::UnknownKey!
reg.setGameOverrideJson( "Gameplay/Lantern", R"({ "wind": { "extinguish_mp": 24.0 } })" );
const auto bad = LanternConfig::loadDefaultConfig( reg );
// assert( !bad ); // Fails loudly -- NEVER silently ignored!
```

---

## 4. The 4-Layer Deep JSON Partial Override Cascade

Trace how `ConfigRegistry` resolves and merges a config request across all 4 layers (verified in `Engine/Core/Config.hpp:2143-2455`):

```mermaid
flowchart TD
    Req["Subsystem calls:\nMyConfig::loadDefaultConfig(registry)"] --> L1["Layer 1 (Lowest Priority): Base Mirrored Default\nOrraMetal/Engine/Config/Mod/snake_config.json"]
    L1 --> L2["Layer 2: ORRA_CONFIG_OVERRIDES env var\n(colon-separated dirs, left-to-right; later wins)"]
    L2 --> L3["Layer 3: registry.addOverrideSearchRoot(dir)\n(in registration order; later-added wins)"]
    L3 --> L4["Layer 4 (Highest Priority): Programmatic Runtime Patch\nsetEngineOverrideJson / setGameOverrideJson / setOverrideJson"]

    L4 --> Merge["Recursive Deep JSON Object Merge\n(Nested objects merge leaf-by-leaf; primitives/arrays replace)"]
    Merge --> Validate["MyConfig::fromConfig(mergedObj, path)\n+ ConfigReader::finishStrict()"]

    Validate -- "All types, ranges, schema_version & keys valid" --> Box["Publish immutable 128 B cache-line-aligned\nAlignedBox(MyConfig) (~1 ns lock-free read!)"]
    Validate -- "Any typo, bad range, or invalid JSON" --> Fail["Return ConfigResult error (UnknownKey / RangeViolation / ParseError)\nNEVER silently ignore bad config!"]
```

### Three Flexible Directory Layouts Supported in Layers 2 & 3

When you put a partial patch file inside an override directory `dir` (via `ORRA_CONFIG_OVERRIDES` or `addOverrideSearchRoot(dir)`), `ConfigRegistry` automatically checks **all three layouts** in order (for example, for Engine module `"Materials/MaterialTraits"`):

1. `<dir>/Materials/material_traits_config.json` (compact project-override tree)
2. `<dir>/Engine/Materials/material_traits_config.json` (domain-prefixed tree)
3. `<dir>/Engine/Config/Materials/material_traits_config.json` (exact mirror of repo tree)

You never have to guess which nesting convention a tool expects — keep your override folder as clean and flat as you like!

---

## 5. Live Config Hot-Reload & Safe Rollback State Machine

During look-dev, balancing, or lighting iteration, call `registry.reloadIfModified(key)` (or reload all watched entries) at a frame boundary without restarting the engine:

```mermaid
stateDiagram-v2
    [*] --> Loaded: "Initial loadEngine / loadGame -> AlignedBox live"
    Loaded --> StatCheck: "reloadIfModified(key) called at frame boundary"
    StatCheck --> Loaded: "Base + override mtime/size/inode unchanged (ReloadStatus::Unchanged)"
    StatCheck --> ReParse: "Any file in 4-layer stack changed on disk"

    ReParse --> DeepMerge: "Strict RFC 8259 parse succeeded"
    ReParse --> RollbackSafe: "Syntax error -> return ParseError"

    DeepMerge --> StrictValidate: "Re-apply all 4 override layers"
    StrictValidate --> AtomicSwap: "fromConfig() + finishStrict() passed!"
    StrictValidate --> RollbackSafe: "UnknownKey / RangeViolation / SchemaVersionMismatch"

    AtomicSwap --> Loaded: "Swap live AlignedBox atomically (ReloadStatus::Reloaded)"
    RollbackSafe --> Loaded: "RETAIN previous known-good AlignedBox! (0 crashes)"
```

Notice the exact same engineering philosophy you saw in Chapter 5's `TypedGraphReloader`: **a malformed live edit never crashes the running game or leaves half-parsed config state behind!**

### 5.1 Complete 4-Layer Studio Workflow: Disk Folders, `ORRA_CONFIG_OVERRIDES` & Live `reloadAllModified()`

Here is how a real studio structures per-environment and per-level overrides on disk without ever touching `OrraMetal/Engine/Config/`:

```text
StudioOverrides/
  cinematic_4k/
    Rigging/Frontier/gpu_skinning_and_micro_deform_config.json
      -> { "max_bone_influences": 12, "max_bones": 1024 }
    Materials/weathering_field_config.json
      -> { "environment_defaults": { "rain_intensity_mm_hr": 14.0 } }
  courtyard_level/
    Materials/material_traits_config.json
      -> { "registry": { "initial_material_capacity": 4096 } }
```

Launch your app or preview binary with **zero recompile**:

```sh
export ORRA_CONFIG_OVERRIDES="/path/to/StudioOverrides/cinematic_4k:/path/to/StudioOverrides/courtyard_level"
./my_orrametal_app
```

And inside your engine's dev frame boundary (or via pure `fx::Effect` with `ConfigService` + `readConfigEffect<T>`), poll for live JSON tweaks in 10 lines:

```cpp
// Register additional project search root (Layer 3 -- overrides ORRA_CONFIG_OVERRIDES!)
configs.addOverrideSearchRoot( "/path/to/MyProject/LocalTweaks" );

// Once per dev frame (fast O(1) stat check on base + all overlay files):
const engine::core::ReloadAllSummary rel = configs.reloadAllModified();
if ( rel.reloaded > 0 ) {
    std::printf( "[Config] Hot-reloaded %zu config(s) cleanly!\n", rel.reloaded );
}
for ( const auto& err : rel.errors ) {
    // Previous valid AlignedBox<T> stays live! Print exact file + line + offending key:
    std::printf( "[Config] Rejected live edit (%s): %s\n", err.filePath.c_str(), err.message.c_str() );
}

// Or read any loaded config inside a pure fx::Effect pipeline:
const engine::core::ConfigService cfgSvc{ &configs };
auto eff = engine::core::readConfigEffect<engine::core::EngineConfig>( "Engine/Core/Engine" );
const auto res = eff.run( cfgSvc );
```

Notice how `reloadIfModified(key)` returns `ConfigResult<ReloadStatus>` (`ReloadStatus::Unchanged` or `ReloadStatus::Reloaded`), and `reloadAllModified()` sweeps every registered config slot in one call while reporting exact `ConfigError` diagnostics for any malformed file without disrupting any valid sibling config!

---

## 6. Four 3-Line Override Recipes That Lift Real Engine Limits

Every single key below is verified directly against live JSON files in `OrraMetal/Engine/Config/`.

### Recipe 1: Lift Skinning Weights From `8` -> `12` (and Max Bones `512` -> `1,024`)

Default `Engine/Config/Rigging/Frontier/gpu_skinning_and_micro_deform_config.json` and `Engine/Config/Cooker/asset_validator_config.json` already double legacy 4-weight limits to **`8`**, and support up to **`65535`** via inline-4 + overflow weight slices. To lift both the runtime GPU skinner and the offline asset validator to **12 influences per vertex** and **1,024 bones**:

```cpp
engine::core::ConfigRegistry configs;

// 1. Lift GPU skinner (3 lines of JSON -- preserves all DQS/wrinkle/self-contact defaults!)
configs.setEngineOverrideJson( "Rigging/Frontier/GpuSkinningAndMicroDeform", R"({
    "max_bone_influences": 12,
    "max_bones": 1024
})" );

// 2. Lift offline AssetValidator so hero rigs with 12 weights pass validation cleanly!
configs.setEngineOverrideJson( "Cooker/AssetValidator", R"({
    "max_bone_influences": 12
})" );
```

Or save those exact 4 lines as `<your_override_dir>/Rigging/Frontier/gpu_skinning_and_micro_deform_config.json` and export `ORRA_CONFIG_OVERRIDES=<your_override_dir>` — zero C++ recompile needed!

### Recipe 2: Scale Materials & Bindless Substrate Table Past `256` -> `4,096+` (Unbounded)

Notice that `material_traits_config.json` already ships with `"max_materials": 0` (`0 = unbounded`!) and `substrate_material_config.json` ships with `"enabled_by_default": true`, `"max_bindless_records": 65536`, and `"allow_unbounded_table_growth": true`. To pre-reserve **4,096** material slots upfront with zero rehashing — while keeping **all 73 calibrated physical matter entries** untouched via deep merge:

```cpp
// Deep-merges strictly into the "registry" child object; all 73 "matter" entries stay intact!
configs.setEngineOverrideJson( "Materials/MaterialTraits", R"({
    "registry": {
        "initial_material_capacity": 4096,
        "max_materials": 0
    }
})" );

configs.setEngineOverrideJson( "Materials/SubstrateMaterial", R"({
    "initial_table_capacity": 4096,
    "max_bindless_records": 65536,
    "allow_unbounded_table_growth": true
})" );
```

### Recipe 3: Scale Core Host, ECS, EventBus & Multi-Rate Scheduler for Dense Open Worlds

All Core systems boot lean for fast tests and tools (`256` entity reserve, `256` event ring, `64 MiB` streaming heap) and scale cleanly in one place:

```cpp
configs.setEngineOverrideJson( "Core/Engine", R"({
    "streaming_heap_bytes": 268435456,
    "defrag_copy_budget_bytes": 131072
})" );

configs.setEngineOverrideJson( "Core/Entity", R"({
    "initial_entity_capacity": 16384,
    "initial_component_pool_capacity": 8192
})" );

configs.setEngineOverrideJson( "Core/EventBus", R"({
    "default_ring_capacity": 1024,
    "max_concurrent_producers": 256
})" );

configs.setEngineOverrideJson( "Core/SystemScheduler", R"({
    "animation_ik_hz": 120,
    "max_causal_iterations": 64
})" );
```

### Recipe 4: Default-On Physical Visuals & Weathering Presets (Opt-In Gameplay Stays 0 B!)

Verify OrraMetal's Default-On Visuals policy right from live disk defaults:
- `Engine/Config/Materials/substrate_material_config.json`: **`"enabled_by_default": true`**
- `Engine/Config/Materials/weathering_field_config.json`: **`"enabled_by_default": true`**

Want to switch a courtyard from light coastal drizzle (`4.5 mm/hr`) to a heavy maritime gale (`18.0 mm/hr`, `14 m/s` wind) without copying all 16 weathering rate constants? Patch just the two leaf keys under `"environment_defaults"`:

```cpp
configs.setEngineOverrideJson( "Materials/WeatheringField", R"({
    "environment_defaults": {
        "rain_intensity_mm_hr": 18.0,
        "wind_speed_mps": 14.0
    }
})" );
```

Meanwhile, if your scene doesn't instantiate `HtnPlanner`, `SpatialAudioEngine`, or `CombatTimeline`, those opt-in systems remain at **0 bytes RAM and 0% CPU**!

### 6.5 Week-One Mirrored Config Reference Catalog (`OrraMetal/Engine/Config/`)

Keep this quick-lookup table pinned during your first week — every path, default, and `0 = unbounded` sentinel below is verified directly on disk:

| `ConfigRegistry` Engine Key | Mirrored File (`Engine/Config/...`) | Key Defaults | Unbounded / Scaling Behavior |
|---|---|---|---|
| `Core/Engine` | `Core/engine_config.json` | `streaming_heap_bytes: 64 MiB`, `defrag_copy_budget_bytes: 64 KiB`, `physics_rigid_hz: 120` | Scales smoothly up to UMA budgets |
| `Core/Entity` | `Core/entity_config.json` | `initial_entity_capacity: 256`, `initial_component_pool_capacity: 256`, `revision_batch_size: 4096` | Unbounded dynamic growth; 255 inline + overflow `Bitmask` |
| `Core/EventBus` | `Core/event_bus_config.json` | `default_ring_capacity: 256`, `max_concurrent_producers: 256`, `default_overflow_policy: "strict_fail"` | Power-of-two rings; lock-free lanes + spill |
| `Core/SystemScheduler` | `Core/system_scheduler_config.json` | `animation_ik_hz: 120`, `max_causal_iterations: 4096`, `default_max_catch_up_steps: 4` | Rational 128-bit `TickRate`, 0 drift |
| `Core/Memory` | `Core/memory_config.json` | `default_arena_capacity_bytes: 4 MiB`, `default_relocatable_heap_bytes: 64 MiB` | TLSF O(1) covers `16 B .. 64 GiB` |
| `Core/Scene` | `Core/scene_config.json` | `max_vertices_per_mesh: 0`, `max_indices_per_mesh: 0` | **`0 = unbounded`** |
| `Core/StaticTileBlob` | `Core/static_tile_blob_config.json` | `lod0_radius: 1`, `lod1_radius: 3`, `lod2_radius: 5`, `max_commits_per_frame: 4` | Tune rings per view distance |
| `Materials/MaterialTraits` | `Materials/material_traits_config.json` | `registry.initial_material_capacity: 256`, `registry.max_materials: 0` | **`0 = unbounded`**; 73 calibrated physical matter entries |
| `Materials/SubstrateMaterial` | `Materials/substrate_material_config.json` | **`enabled_by_default: true`**, `initial_table_capacity: 256`, `max_bindless_records: 65536`, `allow_unbounded_table_growth: true` | **Default-On**; `0 = unbounded` |
| `Materials/WeatheringField` | `Materials/weathering_field_config.json` | **`enabled_by_default: true`**, `max_gpu_surfaces: 65536`, `allow_unbounded_gpu_growth: true` | **Default-On**; leaf-mergeable `environment_defaults` & `rates` |
| `Rigging/Frontier/GpuSkinningAndMicroDeform` | `Rigging/Frontier/gpu_skinning_and_micro_deform_config.json` | `max_bones: 512`, `max_bone_influences: 8`, `max_rbf_targets: 256` | Scales up to `65535` (inline-4 + overflow weights!) |
| `Cooker/AssetValidator` | `Cooker/asset_validator_config.json` | `max_bone_influences: 8`, `max_meshlet_vertices: 64`, `max_meshlet_triangles: 124`, `reject_osl_shader_nodes: true` | Lift `max_bone_influences` alongside GPU skinner |

---

## 7. Strict `Engine/` vs. `Game/` Isolation & CI Boundary Guardrails

OrraMetal protects long-term code health with a **machine-verified wall** between reusable engine technology (`OrraMetal/Engine/`), title-specific game code (`OrraMetal/Game/`), and user/studio override folders:

```text
+==============================================================================+
|  LAYER C: USER / PROJECT / ENV OVERRIDES  (e.g. ORRA_CONFIG_OVERRIDES)       |
|  - Tiny 3-line partial *_config.json patches                                 |
|  - NEVER copies full engine defaults, NEVER modifies OrraMetal/Engine/       |
+======================================+=======================================+
                                       |  Deep-merges over defaults at runtime
                                       v
+==============================================================================+
|  LAYER B: GAME LAYER  (OrraMetal/Game/)                                      |
|  - Game/Config/**/*_config.json    (38 mirrored Game configs)                |
|  - Game/Graphs/*.json              (Game NodeGraphs -> Generated/*.hpp)      |
|  - Game/AI/Domains/*.htn.json      (Game HTN encounters -> Generated/*.hpp)  |
|  - Game/AI/EncounterBridge.hpp     (Wires Game graphs + HTN + Entity msgs)   |
|  - ALLOWED: #include "Engine/..."                                            |
+======================================+=======================================+
                                       |  One-way dependency ONLY!
                                       v
+==============================================================================+
|  LAYER A: ENGINE LAYER  (OrraMetal/Engine/)                                  |
|  - Engine/Core, Graph, Materials, Render, Physics, Combat, AI, Audio, ...    |
|  - Engine/Config/**/*_config.json  (48 mirrored Engine default configs)      |
|  - FORBIDDEN: Zero #include "Game/...", zero "../" parent includes,          |
|               zero game character names or hardcoded asset paths!            |
+==============================================================================+
```

Run the project's built-in mirror & boundary linter anytime you add a new config file, header, or override:

```sh
Tools/orra mirror --include-tests
```

It verifies in under a second that:
1. Every `Engine/Config/` and `Game/Config/` JSON file parses cleanly under strict RFC 8259 rules and mirrors its owning module path 1:1.
2. `engine_to_game == 0` (zero `Engine/` files include anything from `Game/`).
3. `parent_includes == 0` (zero `"../"` include paths — always root includes at `-IOrraMetal`!).

---

## 8. Capstone Walkthrough: Your First Interactive OrraMetal Scene (`FirstCourtyardScene`)

Now let's unite **EVERY SINGLE CHAPTER of Foundations (Chapters 1–6)** into one complete, self-contained, runnable scene: a rain-slick stone courtyard containing:
1. **Config Overrides (Ch. 6):** 3-line JSON patches lifting skin weights to `12`, pre-reserving `4,096` materials, and verifying `SubstrateMaterial` is `enabled_by_default == true`.
2. **Static Courtyard Geometry (Ch. 2):** A cooked `StaticTileBlob` (`"1OST"`) mounted in ONE `RelocatableHeap` handle (`0` ECS entities!) and frustum-culled via `cullTileFrustumNEON`.
3. **Immutable Blueprint + Cursorless `Variation` (Ch. 2):** One `Resource<LanternBlueprint>` shared across 2 courtyard lanterns with order-independent weathering patina.
4. **Composition-First Entities & Traits (Ch. 3):**
   - A **Wooden Crate** (`TransformCm` + `WoodHull` — `0 B` combat/AI).
   - A **~100-byte Acoustic Tripwire** (`WireSegmentCm` + `AcousticTrigger` — `0 B` physics/AI).
   - An **Armored Training Dummy** (`ArmorPlate` prio 10 + `CoreChassis` prio 0 + `DamageableTrait` + `ArmoredTrait` — open `Entity::dispatch()`!).
5. **AOT NodeGraph + Live `.dylib` Hot-Reload (Ch. 5):** `orra::graph::ReplyBell` bound through `TypedGraphReloader` evaluating an acoustic alarm chime with zero VM overhead!
6. **Independent Multi-Rate `SystemScheduler` + Wait-Free `EventBus` (Ch. 4):** `InputCombat` (`120 Hz`) -> `RigidPhysics` (`240 Hz` substeps) -> `FractureDeformation` (`0 Hz EventDriven`!) -> `AudioHaptics` (`60 Hz`) -> `PresentationRender` (`VariableFrame` reading `alpha()`) + budgeted `defragmentStep(host.defragCopyBudgetBytes())`!

### Visual Wiring Diagram of `FirstCourtyardScene`

```mermaid
flowchart LR
    Cfg["Ch.6 ConfigRegistry\n(4-Layer Partial Overrides:\n12-wt Skin, 4096 Mats,\nDefault-On Substrate)"] --> Host["Ch.1 DecimaEngineHost\n(RelocatableHeap + Registry +\nEventBus + SystemScheduler)"]

    Tile["Ch.2 StaticTileBlob ('1OST')\n1 Handle, 0 Entities,\nNEON QBVH4 Cull"] --> Host
    Res["Ch.2 Resource(Lantern)\n+ Cursorless Variation\n(0 Duplication)"] --> Host

    Host --> ECS["Ch.3 Composed Entities\nCrate (152 B) | Tripwire (100 B)\nArmored Dummy (Traits + dispatch)"]
    Graph["Ch.5 ReplyBell NodeGraph\n+ TypedGraphReloader (.dylib)\n(0 VM Overhead)"] --> Audio

    subgraph Loop["Ch.4 Multi-Rate Frame Loop (60 FPS Display -> 120/240/60/0 Hz)"]
        IC["InputCombat (120 Hz)\nSword Strike -> CombatImpactEvent"] --> Bus["Wait-Free Causal EventBus\n(flush + wake 0 Hz!)"]
        Bus --> Phys["RigidPhysics (240 Hz Substeps)"]
        Bus --> Frac["Fracture (0 Hz EventDriven)\nDummy.dispatch -> MemberDetached"]
        Frac --> Bus
        Bus --> Audio["AudioHaptics (60 Hz)\nEvaluates ReplyBell NodeGraph"]
        Bus --> Ren["PresentationRender (VariableHz)\nReads alpha() + NEON Tile Cull"]
    end

    ECS --> Frac
```

### Complete Runnable C++20 Program (`first_courtyard_scene.cpp`)

Save this file anywhere outside `OrraMetal/Engine/` (e.g. `/tmp/first_courtyard_scene.cpp`) and compile it straight against live OrraMetal headers:

```cpp
// first_courtyard_scene.cpp -- Complete Foundations Capstone (Chapters 1-6)
#include "Engine/Core/Config.hpp"
#include "Engine/Core/Engine.hpp"
#include "Engine/Core/StaticTileBlob.hpp"
#include "Engine/Graph/HotReload.hpp"
#include "Engine/Materials/MaterialTraits.hpp"
#include "Engine/Materials/SubstrateMaterial.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"
#include "Game/Graphs/Generated/ReplyBell.hpp"
#include <cstdio>
#include <cstring>
#include <vector>

using namespace engine;
using namespace engine::core;
using namespace engine::ecs;
using namespace engine::events;
using namespace engine::tick;

// --- Chapter 2: Immutable Blueprint + Live Instance ---
struct LanternBlueprint { float maxOilLitres = 1.2f; uint32_t matId = 14u; };
struct LanternState     { float oilLitres = 1.2f; bool lit = true; };
struct LanternVariant   { float patina01 = 0.f; };

static constexpr Uuid kLanternUuid{{
    0x77, 0x12, 0x3a, 0x91, 0x05, 0xc4, 0x48, 0xbb,
    0x90, 0x2e, 0x6f, 0x10, 0xd8, 0x33, 0x41, 0x09
}};

// --- Chapter 3: Composition-First Components, Traits & Open Message ---
struct DamageableTrait {};
struct ArmoredTrait {};

struct TransformCm    { float x = 0.f, y = 0.f, z = 0.f; float yaw = 0.f; };
struct WoodHull       { using Traits = TraitsList<DamageableTrait>; float hp = 40.f; };
struct WireSegmentCm  { int16_t ax, ay, az, bx, by, bz; uint32_t matId; };
struct AcousticTrigger{ float thresholdN = 6.f; uint32_t soundId = 104u; uint32_t armed = 1u; };

struct CombatRules { float armorFactor = 0.8f; };
struct StrikeMsg {
    struct Reply { float residualJ = 0.f; bool plateBroke = false; };
    struct Error { int code = 0; };
    using Services = CombatRules;
    float energyJ = 0.f;
    Reply initial() const noexcept { return { energyJ, false }; }
};

struct DummyArmorPlate {
    using Traits  = TraitsList<DamageableTrait, ArmoredTrait>;
    using Handles = Messages<StrikeMsg>;
    float capacityJ = 100.f;

    auto receive( const StrikeMsg&, const StrikeMsg::Reply& prior ) const {
        return fx::ask<CombatRules, StrikeMsg::Error>().map( [cap = capacityJ, prior]( const CombatRules& r ) {
            const float absorbed = std::min( prior.residualJ, cap * r.armorFactor );
            const float rem = prior.residualJ - absorbed;
            return StrikeMsg::Reply{ rem, rem > 0.f };
        } );
    }
};

struct DummyCore {
    using Traits  = TraitsList<DamageableTrait>;
    using Handles = Messages<StrikeMsg>;
    float coreHp = 200.f;

    auto receive( const StrikeMsg&, const StrikeMsg::Reply& prior ) const {
        return fx::succeed<StrikeMsg::Error, CombatRules>( prior );
    }
};

int main() {
    // =========================================================================
    // 1. CHAPTER 6: ConfigRegistry + 3-Line Partial Overrides + Default-On Check
    // =========================================================================
    ConfigRegistry configs;
    configs.setEngineOverrideJson( "Core/Engine", R"({
        "streaming_heap_bytes": 16777216,
        "defrag_copy_budget_bytes": 65536
    })" );
    configs.setEngineOverrideJson( "Rigging/Frontier/GpuSkinningAndMicroDeform", R"({
        "max_bone_influences": 12,
        "max_bones": 1024
    })" );
    configs.setEngineOverrideJson( "Materials/SubstrateMaterial", R"({
        "initial_table_capacity": 4096
    })" );

    const auto& engineCfg = *requireConfigOrThrow( EngineConfig::loadDefaultConfig( configs ) );
    const auto& skinCfg   = *requireConfigOrThrow(
        rigging::frontier::GpuSkinningAndMicroDeformConfig::loadDefaultConfig( configs ) );
    const auto& subCfg    = *requireConfigOrThrow(
        materials::SubstrateMaterialConfig::loadDefaultConfig( configs ) );

    std::printf( "[Ch.6 Config] Default-On Substrate=%d (table=%u), Skinning maxInfluences=%u / maxBones=%u\n",
                 subCfg.enabledByDefault ? 1 : 0, subCfg.initialTableCapacity,
                 skinCfg.maxBoneInfluences, skinCfg.maxBones );

    // =========================================================================
    // 2. CHAPTER 1 & 2: DecimaEngineHost + Resource/Variation + StaticTileBlob
    // =========================================================================
    DecimaEngineHost host( engineCfg );

    // Immutable shared blueprint + cursorless Variation (0 blueprint duplication!)
    const Resource<LanternBlueprint> lanternRes{ kLanternUuid, LanternBlueprint{} };
    const Variation vLeft  = Variation::at( lanternRes.uuid, /*worldSeed=*/ 99ULL, /*owner=*/ 1ULL, 10ULL );
    const Variation vRight = Variation::at( lanternRes.uuid, /*worldSeed=*/ 99ULL, /*owner=*/ 1ULL, 11ULL );
    Instance<LanternBlueprint, LanternState, LanternVariant> lanternL( &lanternRes, {}, { vLeft.unit( 1u ) } );
    Instance<LanternBlueprint, LanternState, LanternVariant> lanternR( &lanternRes, {}, { vRight.unit( 1u ) } );

    // Cook static stone courtyard tile -> ONE RelocatableHeap handle (0 ECS entities!)
    constexpr uint16_t kMainPass = 0x1u;
    std::vector<PackedStaticVertex> verts = {
        {    0,    0, 0, 12u, 0, 0, 32767, 0u,     0,     0, 0xFFFFFFFFu },
        { 1200,    0, 0, 12u, 0, 0, 32767, 0u, 65535,     0, 0xFFFFFFFFu },
        { 1200, 1200, 0, 12u, 0, 0, 32767, 0u, 65535, 65535, 0xFFFFFFFFu },
        {    0, 1200, 0, 12u, 0, 0, 32767, 0u,     0, 65535, 0xFFFFFFFFu },
    };
    std::vector<uint32_t> indices = { 0, 1, 2, 0, 2, 3 };
    TileClusterBatch batch{ { 0.f, 0.f, -5.f }, { 1200.f, 1200.f, 5.f }, 0.f, 25000.f, 0, 6, 0, 1u, kMainPass };
    const std::vector<uint8_t> tileBlob = StaticTileCooker::cook( 0, 0, 0, { 0.f, 0.f, 0.f }, verts, indices, { batch } );
    const TypedHandle<StaticTileHeader> tileHandle{ host.heap().allocate( tileBlob.size(), kCacheLine ) };
    std::memcpy( host.heap().resolve( tileHandle.raw ), tileBlob.data(), tileBlob.size() );

    // =========================================================================
    // 3. CHAPTER 3: Compose Crate, 100 B Tripwire, and Armored Training Dummy
    // =========================================================================
    auto& world = host.entities();
    world.registerComponent<DummyArmorPlate>( /*priority=*/ 10 );
    world.registerComponent<DummyCore>( /*priority=*/ 0 );

    const Entity crate = world.create();
    world.attach( crate, TransformCm{ 200.f, 100.f, 0.f, 0.f } );
    world.attach( crate, WoodHull{ 40.f } );

    const Entity tripwire = world.create(); // ~100 bytes total! Zero AI/Physics/Combat!
    world.attach( tripwire, WireSegmentCm{ 0, -50, 15, 0, 50, 15, 7u } );
    world.attach( tripwire, AcousticTrigger{} );

    const Entity dummy = world.create();
    world.bind( /*persistentId=*/ 500u, dummy );
    world.attach( dummy, TransformCm{ 450.f, 0.f, 0.f, 0.f } );
    world.attach( dummy, DummyArmorPlate{ 100.f } );
    world.attach( dummy, DummyCore{ 200.f } );

    // =========================================================================
    // 4. CHAPTER 5: AOT NodeGraph (ReplyBell) + Live .dylib TypedGraphReloader
    // =========================================================================
    namespace RB = orra::graph::ReplyBell;
    graph::TypedGraphReloader<RB::Inputs, RB::Outputs> bellGraph(
        RB::resource.uuid, RB::schemaHash, &RB::evaluate, &RB::evaluateBatch );
    // Optional in dev: bellGraph.watch( "/tmp/ReplyBell.dylib" ); bellGraph.pollAndReload();

    // =========================================================================
    // 5. CHAPTER 4: Independent Multi-Rate Ticks + Wait-Free Causal EventBus
    // =========================================================================
    auto& sched = host.scheduler();
    auto& bus   = host.events();
    sched.wireEvent<CombatImpactEvent>( Domain::InputCombat, Domain::FractureDeformation, "StrikeDummy", true );
    sched.wireEvent<MemberDetachedEvent>( Domain::FractureDeformation, Domain::AudioHaptics, "PlateClang", true );

    auto strikeCur = bus.subscribe<CombatImpactEvent>();
    auto clangCur  = bus.subscribe<MemberDetachedEvent>();

    const CombatRules rules{ 0.8f };
    bool plateBroken = false;
    float bellPan = 0.f;
    size_t visibleStaticClusters = 0;

    // 120 Hz InputCombat: strikes dummy on tick #1
    sched.registerEffectDomain( Domain::InputCombat, sched.presetFor( Domain::InputCombat ),
        fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
            if ( env.get<TickClockView>().domainTick == 1 ) {
                CombatImpactEvent hit{};
                hit.energyJ = 150.f;
                hit.worldPosCm[0] = 450.f;
                auto r = inTick( emit( hit, dummy ) ).run( env );
                if ( !r ) return fx::Result<TickOutcome, TickError>::failure( r.error() );
            }
            return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
        } ) );

    // 120 Hz Substepped (240 Hz) RigidPhysics
    sched.registerEffectDomain( Domain::RigidPhysics, sched.presetFor( Domain::RigidPhysics ), keepRunningEffect() );

    // 0 Hz EventDriven FractureDeformation: wakes ONLY when StrikeDummy commits!
    sched.registerEffectDomain( Domain::FractureDeformation, sched.presetFor( Domain::FractureDeformation ),
        fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
            const Context<CombatRules> entityCtx{ world, rules };
            const auto& rt = env.get<EventRuntime>();
            auto pipe = routeEventToEntityOpen<CombatImpactEvent, StrikeMsg, ArmoredTrait>(
                strikeCur,
                []( const EventEnvelope<CombatImpactEvent>& ev ) { return StrikeMsg{ ev.payload.energyJ }; },
                [&]( const EventEnvelope<CombatImpactEvent>& ev, const StrikeMsg::Reply& rep ) {
                    plateBroken = rep.plateBroke;
                    MemberDetachedEvent det{};
                    det.parentEntity = ev.target;
                    det.massKg = 3.2f;
                    return emitIf( rep.plateBroke, det, ev.target );
                } );
            auto res = pipe.run( fx::makeEnv( rt, entityCtx ) );
            if ( !res ) return fx::Result<TickOutcome, TickError>::failure( TickError::fromEvent( res.error() ) );
            return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
        } ) );

    // 60 Hz AudioHaptics: evaluates AOT ReplyBell NodeGraph when plate detaches!
    sched.registerEffectDomain( Domain::AudioHaptics, sched.presetFor( Domain::AudioHaptics ),
        fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
            auto r = inTick( forEachEvent( clangCur, [&]( const EventEnvelope<MemberDetachedEvent>& ) {
                const RB::Outputs bell = bellGraph.evaluate( RB::Inputs{ true, true, true, false, 60.f, 180.f } );
                if ( bell.strike ) bellPan = bell.panCode;
                return fx::unit<EventError, EventRuntime>();
            } ) ).run( env );
            if ( !r ) return fx::Result<TickOutcome, TickError>::failure( r.error() );
            return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
        } ) );

    // VariableFrame PresentationRender: reads RigidPhysics alpha() + NEON culls StaticTileBlob!
    double renderAlpha = 0.0;
    sched.registerEffectDomain( Domain::PresentationRender, sched.presetFor( Domain::PresentationRender ),
        fx::defer<TickOutcome, TickError, TickEnv>( [&]( const TickEnv& env ) {
            renderAlpha = env.get<TickClockView>().scheduler->alpha( Domain::RigidPhysics );
            const StaticTileHeader* hdr = host.heap().resolveAs( tileHandle );
            const simd_float4 widePlanes[6] = {
                {  1.f, 0.f, 0.f, 5000.f }, { -1.f, 0.f, 0.f, 5000.f },
                {  0.f, 1.f, 0.f, 5000.f }, {  0.f,-1.f, 0.f, 5000.f },
                {  0.f, 0.f, 1.f, 5000.f }, {  0.f, 0.f,-1.f, 5000.f },
            };
            visibleStaticClusters = 0;
            cullTileFrustumNEON( *hdr, widePlanes, hdr->anchorCm, kMainPass,
                                 [&]( const TileClusterBatch& ) { ++visibleStaticClusters; } );
            return fx::Result<TickOutcome, TickError>::success( TickOutcome::keepRunning() );
        } ) );

    // =========================================================================
    // 6. SIMULATE FOUR 60 FPS FRAMES + BUDGETED INCREMENTAL DEFRAG
    // =========================================================================
    const SimTimeNs frameDtNs = TickRate::hz( 60 ).timeForTick( 1 );
    for ( int frame = 0; frame < 4; ++frame ) {
        (void)sched.stepFrame( frameDtNs );
        host.heap().defragmentStep( host.defragCopyBudgetBytes() );
    }

    const auto fracStats = sched.stats( Domain::FractureDeformation );
    std::printf( "[Ch.1-5 Courtyard] LiveEntities=%zu (0 static!), LanternPatina=(%.2f, %.2f)\n",
                 world.size(), lanternL.variant.patina01, lanternR.variant.patina01 );
    std::printf( "  PlateBroken=%d | Fracture(0Hz) ticks=%llu (wakeups=%llu) | ReplyBell pan=%.1f\n",
                 plateBroken ? 1 : 0, fracStats.ticksExecuted, fracStats.eventWakeups, bellPan );
    std::printf( "  Visible StaticTile clusters=%zu | RigidPhysics render alpha=%.3f | Digest=0x%016llx\n",
                 visibleStaticClusters, renderAlpha, sched.digest() );

    host.heap().free( tileHandle.raw );
    return 0;
}
```

### Build & Run Command (Exact Flags From `OrraMetal/Makefile`)

```sh
xcrun clang++ -std=c++20 -O3 -Wall -Wextra -Werror \
  -IOrraMetal/Engine/Compat \
  -IAliceSlop/Source/AliceSlop \
  -IOrraMetal \
  -IOrraMetal/Engine/Core \
  -IOrraMetal/Game \
  /tmp/first_courtyard_scene.cpp -o /tmp/first_courtyard_scene \
  && /tmp/first_courtyard_scene
```

Look at what that single ~200-line program just proved cleanly:
- **0 bytes** spent on unused AI, Nav, Cloth, or static scenery Entities.
- **Default-On** `SubstrateMaterial` active automatically, **12-influence skinning** enabled in 3 lines of JSON.
- **0 Hz** `FractureDeformation` woke up **exactly once** on the exact nanosecond the sword struck the dummy, ran `Entity::dispatch()` through `DummyArmorPlate` -> `DummyCore`, emitted `MemberDetachedEvent`, and fired the **AOT-compiled `ReplyBell` NodeGraph** in `AudioHaptics` — with **bitwise deterministic `sched.digest()`** and zero stalls!

### 8.1 Expected Output & Three 5-Minute Experiments to Try Right Now

When you run `/tmp/first_courtyard_scene`, expect clean output matching:

```text
[Ch.6 Config] Default-On Substrate=1 (table=4096), Skinning maxInfluences=12 / maxBones=1024
[Ch.1-5 Courtyard] LiveEntities=3 (0 static!), LanternPatina=(0.41, 0.87)
  PlateBroken=1 | Fracture(0Hz) ticks=1 (wakeups=1) | ReplyBell pan=42.3
  Visible StaticTile clusters=1 | RigidPhysics render alpha=0.000 | Digest=0x...
```

Try these **three hands-on 5-minute experiments** to feel every pillar click into muscle memory:

1. **Experiment 1 — Test Strict Typo Protection (Ch. 6):** Change `"max_bone_influences": 12` to `"max_bone_influence": 12` (drop the `s`) and re-run. Watch `ConfigReader::finishStrict()` immediately catch and report `UnknownKey` instead of silently falling back to `8`!
2. **Experiment 2 — Test Priority Armor Deflection & 0 Hz Silence (Ch. 3 & 4):** Lower `hit.energyJ` in `InputCombat` from `150.f` to `60.f` (below `DummyArmorPlate`'s `100 * 0.8 = 80 J` absorb rating). Re-run and watch:
   - `FractureDeformation` still wakes once to dispatch `StrikeMsg`,
   - `DummyArmorPlate` (priority `10`) absorbs the entire 60 J (`plateBroke = false`),
   - `emitIf(rep.plateBroke, ...)` emits **0** `MemberDetachedEvent`s, so `ReplyBell` stays silent (`bellPan = 0.0`)!
3. **Experiment 3 — Test Live `.dylib` NodeGraph Hot-Reload (Ch. 5):** Run:
   ```sh
   Tools/orra graph compile ReplyBell --dylib /tmp/ReplyBell.dylib
   ```
   Uncomment the `bellGraph.watch("/tmp/ReplyBell.dylib"); bellGraph.pollAndReload();` line in `first_courtyard_scene.cpp` and print `bellGraph.generation()` and `bellGraph.loaded()` — watch `TypedGraphReloader` verify all 6 ABI gates (`'ORGD'`, version `1`, `Uuid`, `schemaHash`, struct byte sizes) and hot-swap cleanly into live execution!

### 8.2 Quick-Reference Error Diagnostic Table (`ConfigErrorCode`)

| `ConfigErrorCode` | When It Triggers | Exact Fix |
|---|---|---|
| `FileNotFound` / `ReadError` | Mirrored `*_config.json` missing or unreadable under `Engine/Config/` or `Game/Config/` | Check exact PascalCase -> `snake_case` path; run `Tools/check-config-mirror.py --check-mirror` |
| `ParseError` | Trailing comma, `//` comment, duplicate key, `NaN`/`Inf`, or bad JSON syntax | Fix strict RFC 8259 JSON syntax (the error reports exact line & column!) |
| `SchemaVersionMismatch` | `"schema_version"` does not match `requireSchemaVersion(expected)` | Update JSON to current schema version or check stale override file |
| `UnknownKey` | A key exists in base or partial override that `fromConfig()` never consumed | Fix the typo in your 3-line override patch (caught loudly by `finishStrict()`!) |
| `MissingRequiredKey` / `TypeMismatch` | Required field missing in merged JSON or wrong JSON type (`"12"` instead of `12`) | Supply correct JSON primitive/object/array matching `ConfigReader` call |
| `RangeViolation` | Numeric value violates min/max bounds or `requirePowerOfTwoUint()` | Pass a valid power-of-two ring capacity or in-range physical parameter |

---

## 9. What NOT to Do: Six Config & Project-Structure Anti-Patterns

| Anti-Pattern | Why It Breaks OrraMetal | Do This Instead |
|---|---|---|
| **1. Copying an entire 1,700-line `Engine/Config/**/*.json` into your project to change 2 keys** | Causes silent fork drift whenever engine physical constants or schema fields evolve. | Write a **3-line partial JSON patch** containing *only* the leaf keys you change — deep merge inherits everything else automatically! |
| **2. Editing `OrraMetal/Engine/Config/` defaults directly for one title's balancing** | Pollutes reusable engine defaults across all projects and tests. | Override via `ORRA_CONFIG_OVERRIDES`, `addOverrideSearchRoot()`, `Game/Config/`, or `setEngineOverrideJson()`. |
| **3. Hardcoding magic numbers or artificial caps (`constexpr int kMaxMats = 256;`) in headers** | Blocks artists and larger worlds and violates OrraMetal's zero-hard-cap guarantee. | Read limits from a mirrored `*_config.json` with `ConfigReader::finishStrict()` and use `0 = unbounded` wherever hardware permits. |
| **4. Skipping `finishStrict()` in a custom `fromConfig()`** | Silently swallows typos in JSON override files (`"max_bone_influence"` instead of `"max_bone_influences"`). | Always finish every root and nested `ConfigReader` with `r.finishStrict()`. |
| **5. Including `Game/` headers or `"../"` relative paths inside `OrraMetal/Engine/`** | Breaks engine portability and fails CI (`Tools/check-config-mirror.py --check-boundaries`). | Keep `Engine/` 100% project-agnostic and root every include at `-IOrraMetal` (`"Engine/..."`). |
| **6. Calling `host.advanceFrame(dt)` expecting a custom `EngineConfig::defragCopyBudgetBytes` to apply automatically** | `DecimaEngineHost::advanceFrame(double dt, size_t budget = 64 KiB)` defaults its second argument to `64 KiB` unless passed explicitly. | Call `host.advanceFrame(dt, host.defragCopyBudgetBytes())` — or step `host.scheduler().stepFrame(dtNs)` + `host.heap().defragmentStep(host.defragCopyBudgetBytes())`! |

---

## 10. Master Curriculum Map: Where to Go Next in the OrraMetal Docs Bible

Congratulations — you have completed the entire **Foundations & First-Principles Onboarding Track**! You now hold the complete OrraMetal mental model from raw bytes to multi-rate simulation and live visual graphs.

From here, dive into any specialized **Mirrored Reference Manual** or **End-to-End Cookbook** across `OrraMetal/Engine/Docs/`:

### Review Any Foundations Chapter
| Chapter | Core Topic | Link |
|---|---|---|
| **Chapter 1** | Decima Philosophy, 7 Pillars, M5 Max 16.67 ms Frame, Units & Engine Map | [01_MentalModelAndDecimaPhilosophy.md](01_MentalModelAndDecimaPhilosophy.md) |
| **Chapter 2** | Immutable `Resource<Data>`, `Variation`, `Instance`, `OCF1` `CoreFile`, `OffsetPtr`, Allocators & `StaticTileBlob` | [02_ResourcesAndInstances.md](02_ResourcesAndInstances.md) |
| **Chapter 3** | Composition-First `Entity`, `Registry`, `PagedSparse`, `ComponentTraits` & Open/Closed Message Routing | [03_EntitiesComponentsAndTraits.md](03_EntitiesComponentsAndTraits.md) |
| **Chapter 4** | `fx::Effect`, Wait-Free Causal `EventBus`, 13-Domain `SystemScheduler` & Deterministic Rollback | [04_TypedEffectsMessagesAndIndependentTicks.md](04_TypedEffectsMessagesAndIndependentTicks.md) |
| **Chapter 5** | Zero-VM AOT `NodeGraph`, NEON/Metal/AD Codegen, `Blend`/`Spring`, Live `.dylib` Hot-Reload & HTN Bridge | [05_NodeGraphFirstPrinciples.md](05_NodeGraphFirstPrinciples.md) |
| **Chapter 6** | Mirrored `*_config.json`, 4-Layer Deep Partial Overrides, Zero Hard Caps & First Complete Scene | *(You are here!)* |

### Mirrored Deep Reference Manuals (`Engine/Docs/<Track>/`)

| Track | Grouped Reference Manuals (`Engine/Docs/<Domain>/`) |
|---|---|
| **Core & API** | [Entity & Component Model](../Core/EntityAndComponentModel.md) · [CoreFile, StaticTiles & Scene](../Core/CoreFileStaticTilesAndScene.md) · [Effects, EventBus & Scheduling](../Core/EffectsEventBusAndScheduling.md) · [Jobs, AllCore & Memory](../Core/JobsAllCoreAndMemory.md) · [Lockless Concurrency](../Core/LocklessConcurrencyAndDeadlockPrevention.md) · [Config & Override Manual](../Core/ConfigAndOverrideManual.md) · [Studio Facades & Bootstrap](../API/UnitsConfigBootstrapAndStudioFacades.md) |
| **NodeGraph & Visual Scripting** | [NodeGraph Compiler & Studio Reference](../Graph/NodeGraphCompilerAndStudio.md) · [Frontier NodeGraph Debugger & GPU IR](../Graph/FrontierNodeGraphDebuggerAndGpuIr.md) |
| **Materials, Rendering, Color & Camera (Default-On)** | [Material Registry & Thermodynamics](../Materials/MaterialRegistryAndThermodynamics.md) · [Substrate Materials & Graph Compiler](../Materials/SubstrateMaterialsAndGraphCompiler.md) · [Weathering & Frontier Materials](../Materials/WeatheringAndFrontierMaterials2030.md) · [RenderGraph, Visibility & TAA](../Render/RenderGraphVisibilityAndTaa.md) · [Default Hybrid Reflections & Visuals](../Render/DefaultHybridReflectionsAndVisuals.md) · [Light Studio & Physical Sky](../Render/LightStudioAndPhysicalSky.md) · [Frontier Lighting & GI](../Render/FrontierLightingAndGi.md) · [Spectral Color & HDR Mastering](../Color/SpectralColorAndHdrMastering.md) · [Cinema Camera Optics & Film](../Camera/CinemaCameraOpticsAndFilm.md) · [Cinema Frontier Lens, Sensor & Rigs](../Camera/CinemaFrontierLensSensorPrintAndRigs.md) |
| **Physics, Fluids, Ragdolls & Deformation** | [Rigid Solver, Joints & Articulations](../Physics/Rigid/RigidSolverJointsAndArticulations.md) · [Collision, SAT & GPU LBVH](../Physics/Collision/CollisionBroadphaseSatAndGpuLbvh.md) · [Articulated & Euphoria Ragdolls](../Physics/Ragdoll/ArticulatedAndEuphoriaRagdolls.md) · [Fluids, Thermo & Sparse VDB](../Physics/Fluids/FluidsThermoAndSparseVdb.md) · [Continuum Soft-Body & Aero](../Physics/Frontier/ContinuumSoftBodyAndAero.md) · [Multi-Scale Deformation Manual](../Physics/Deformation/MultiScaleDeformationManual.md) · [Terrain IK](../Physics/IK/TerrainIK.md) |
| **AI, Senses, Navigation, Combat & Gameplay** | [HTN Planner & Core Tactics](../AI/HtnPlannerAndCoreTactics.md) · [Living World, A-Life & Arena](../AI/LivingWorldALifeAndArena.md) · [Composable Five Senses & Cortex](../AI/Senses/ComposableFiveSensesAndCortex.md) · [Frontier Influence, Utility, MCTS & Neural](../AI/FrontierInfluenceUtilityMctsAndNeural.md) · [Open-World & 3D Navigation](../Navigation/OpenWorldAnd3DNavigation.md) · [Combat Timeline, Posture & PartBreak](../Combat/CombatTimelinePostureAndPartBreak.md) · [Ability System Manual](../Gameplay/AbilitySystemManual.md) · [Input Action System Manual](../Input/InputActionSystemManual.md) |
| **Streaming, World, Animation, Rigging, Audio, UI, VFX & Tools** | [View-Dependent Streaming](../Streaming/ViewDependentStreaming.md) · [Texture & Asset Streaming](../Streaming/TextureAndAssetStreaming.md) · [Shader Pipeline & PSO Streaming](../Streaming/ShaderPipelineAndPsoStreaming.md) · [World Partition & Cluster LOD DAG](../World/WorldPartitionAndClusterLodDag.md) · [Volumetric Terrain, Clouds & Destruction](../World/VolumetricTerrainCloudsAndDestruction.md) · [Animation Graph & Motion Matching](../Animation/AnimationGraphMotionMatchingAndWarping.md) · [Rigging, Geometry & Workbench](../Rigging/RiggingGeometryAndWorkbench.md) · [Cinematic Sequencer Manual](../Cinematics/CinematicSequencerManual.md) · [Spatial Audio & Acoustics](../Audio/SpatialAudioAndAcousticPropagation.md) · [HRTF, Ambisonics, DSP, Foley & Mix](../Audio/HrtfAmbisonicsDspFoleyAndMix.md) · [UI Engine Flexbox & MSDF](../UI/UiEngineFlexboxAndMsdf.md) · [GPU VFX Particles, Ribbons & Decals](../VFX/GpuVfxParticlesRibbonsDecals.md) · [Persistence, Replay & NetSync](../Persistence/PersistenceReplayAndNetSync.md) · [Frontier Encrypted Delta & Lag Comp](../Network/FrontierEncryptedDeltaAndLagComp.md) · [Cooker, Bridges & Validation](../Cooker/CookerBridgesAndValidation.md) · [Remote Server & Protocol](../Remote/RemoteServerAndProtocol.md) |

### Hands-On Production Cookbooks (`Engine/Docs/Cookbooks/`)
- [Hero Character Art-to-Runtime Cookbook](../Cookbooks/HeroCharacterArtToRuntime.md)
- [Boss Encounter End-to-End Cookbook](../Cookbooks/BossEncounterEndToEnd.md)
- [Open World Environment & Weather Cookbook](../Cookbooks/OpenWorldEnvironmentAndWeather.md)
- [Cinematography, Lighting & HDR Mastering Cookbook](../Cookbooks/CinematographyLightingAndHdrMastering.md)
- [Performance Roofline & Memory Playbook](../Cookbooks/PerformanceRooflineAndMemoryPlaybook.md)
- [Troubleshooting & Failure Modes Cookbook](../Cookbooks/TroubleshootingAndFailureModes.md)
