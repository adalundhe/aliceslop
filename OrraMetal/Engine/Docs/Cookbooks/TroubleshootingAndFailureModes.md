# Cookbook 6: Studio Diagnostic & Troubleshooting Encyclopedia (Failure Modes, Error Codes & Triage Trees)

> **Scope:** Exhaustive symptom-indexed and error-code-indexed engineering encyclopedia for diagnosing, isolating, and resolving every failure mode across OrraMetal: **Config & Overlay Precedence (`ConfigErrorCode`)**, **Asset Cooking, DCC Bridges & 18-Canary CI (`CookError`, `ValidationErrorCode`)**, **Streaming, NVMe Alignment, ObjC++ ARC Lifetime & Metal PSO Stalls (`StreamError`, `PsoState`)**, **Rendering, Lighting, Color Artifacts & Metal Binding Slot Collisions (`RenderGraphError`, `[[buffer(0..30)]]`, `[[texture(0..47)]]`)**, **Physics, Collision & Ragdoll Instability**, **Save Corruption & 18-Probe Replay Desync Bisection (`JournalError`, `ReplayArchiveError`, `DeltaStoreError`, `SaveError`)**, and **macOS Serialization & Repo CI Gates (`serial-unreal.py`, `check-config-mirror.py`, `check-nell-shaders-mac.sh`)**.
>
> **Companion Reference Manuals:** [ConfigAndOverrideManual.md](../Core/ConfigAndOverrideManual.md) · [CookerBridgesAndValidation.md](../Cooker/CookerBridgesAndValidation.md) · [TextureAndAssetStreaming.md](../Streaming/TextureAndAssetStreaming.md) · [ViewDependentStreaming.md](../Streaming/ViewDependentStreaming.md) · [RenderGraphVisibilityAndTaa.md](../Render/RenderGraphVisibilityAndTaa.md) · [RigidSolverJointsAndArticulations.md](../Physics/Rigid/RigidSolverJointsAndArticulations.md) · [PersistenceReplayAndNetSync.md](../Persistence/PersistenceReplayAndNetSync.md)

---

## Table of Contents

1. [Master Symptom Quick-Index](#1-master-symptom-quick-index)
2. [Configuration Errors & 4-Layer Overlay Precedence (`Config.hpp`)](#2-configuration-errors--4-layer-overlay-precedence-confighpp)
3. [Asset Cooking, Blender/Maya Bridges & 18-Canary Validation Failures](#3-asset-cooking-blendermaya-bridges--18-canary-validation-failures)
4. [Streaming, NVMe Alignment, ObjC++ ARC Lifetime & Metal PSO Stalls](#4-streaming-nvme-alignment-objc-arc-lifetime--metal-pso-stalls)
5. [Rendering, Lighting, Color Artifacts & Metal Binding Slot Collision Map](#5-rendering-lighting-color-artifacts--metal-binding-slot-collision-map)
6. [Physics, Collision & Ragdoll Instability](#6-physics-collision--ragdoll-instability)
7. [Persistence Corruption & 18-Probe Replay Desync Bisection](#7-persistence-corruption--18-probe-replay-desync-bisection)
8. [macOS Serialization (`serial-unreal.py`), Mirror/Boundary (`check-config-mirror.py`) & Shader (`check-nell-shaders-mac.sh`) Gates](#8-macos-serialization-serial-unrealpy-mirrorboundary-check-config-mirrorpy--shader-check-nell-shaders-macsh-gates)
9. [Verified Cross-Document & Header-vs-Config Errata Reference](#9-verified-cross-document--header-vs-config-errata-reference)

---

## 1. Master Symptom Quick-Index

| Observed Symptom / Crash / Artifact | Likely Owning Subsystem | Jump To |
| --- | --- | --- |
| Startup throws `ConfigException`: `[UnknownKey]`, `[SchemaVersionMismatch]`, `[RangeViolation]`, or partial JSON overlay wiped all 73 materials | `engine::core::ConfigRegistry` | [§2 Config Errors & Overlays](#2-configuration-errors--4-layer-overlay-precedence-confighpp) |
| Export fails with `BridgeValidationError` (`ForbiddenOslShaderNode`), `SkinInfluenceOverflow`, `InvertedWinding`, or `--run-canaries` exits `1` | `AssetCooker`, `AssetValidator`, DCC Bridges | [§3 Cooking & DCC Validation](#3-asset-cooking-blendermaya-bridges--18-canary-validation-failures) |
| First-time shader hitch, `BinaryArchiveMiss`, GPU page fault on placement texture, ObjC++ UAF crash, or benchmark reads 3× slow on M5 Max | `TextureStreamPool`, `ShaderPipelineStreamer`, `ResourceStreamEngine` | [§4 Streaming & Metal PSOs](#4-streaming-nvme-alignment-objc-arc-lifetime--metal-pso-stalls) |
| GI leaks through thin walls, puddles glow >1.0, reflection parallax swims >25 px, hair ghosts in TSR, black NaN tiles, or scrambled textures | `RenderGraph`, `RadianceCascades`, `HybridReflections`, `AaaShadingModels`, `HdrDisplayAndGrading` | [§5 Rendering & Metal Slots](#5-rendering-lighting-color-artifacts--metal-binding-slot-collision-map) |
| Fast projectiles/swords tunnel, heavy chains stretch/explode, stacks bounce or jitter forever, `1T != 18T`, or ragdoll limbs pretzel | `ParallelPhysicsWorld`, `TgsSoftCcdSolver`, `ScrewCcd`, `FeatherstoneArticulation`, `AnatomicalRagdollConstraints` | [§6 Physics & Ragdolls](#6-physics-collision--ragdoll-instability) |
| Save returns `AllSlotsCorrupted` / `HmacMismatch`, quick-load fails `CellLimitExceeded` / `MissingMigrationPath`, or 1-hour replay diverges | `AtomicSaveJournal`, `StreamingWorldDeltaStore`, `LongReplayDesyncBisector`, `SaveReplaySystem` | [§7 Persistence & Desync](#7-persistence-corruption--18-probe-replay-desync-bisection) |
| Mac build aborted (`Already running: UnrealEditor` / `Need N GiB free`), CI fails `check-config-mirror.py` or `check-nell-shaders-mac.sh` | `Tools/serial-unreal.py`, `Tools/check-config-mirror.py`, `Tools/check-nell-shaders-mac.sh` | [§8 Mac & Repo CI Gates](#8-macos-serialization-serial-unrealpy-mirrorboundary-check-config-mirrorpy--shader-check-nell-shaders-macsh-gates) |

---

## 2. Configuration Errors & 4-Layer Overlay Precedence (`Config.hpp`)

All 195 mirrored JSON configs (`157` Engine + `38` Game) parse through `engine::core::ConfigRegistry` (`Engine/Core/Config.hpp`). Every failure formats deterministically via `ConfigError::format()` as:
`[<Code>] <filePath>:<line>:<col>: key '<keyPath>': <message>` (preserving the exact overlay file, line, and column even after multi-layer JSON merging!).

### 2.1 Config Error & Overlay Precedence Triage Decision Tree (`flowchart TD`)

```mermaid
flowchart TD
    ERR["Config Load / Reload Returns ConfigError or Throws ConfigException"] --> CODE{"Inspect ConfigErrorCode"}

    CODE -- "FileNotFound" --> FN{"Check Path & Root Discovery"}
    FN -- "Contains '..' or Leading '/'" --> FIX_REL["Use Relative Module Key (e.g. 'Core/Engine', NOT '../Engine/Config/...')"]
    FN -- "Wrong CWD > 5 Parents Above OrraMetal" --> FIX_ROOT["Set ORRA_CONFIG_ROOT=/abs/path/to/OrraMetal or Pass rootOverride to ConfigRegistry"]
    FN -- "Missing Mirrored JSON on Disk" --> FIX_MIRROR["Create <Domain>/Config/<Subdir>/<snake>_config.json & Run check-config-mirror.py"]

    CODE -- "ParseError" --> FIX_JSON["Enforce Strict RFC 8259: Remove // or /* Comments, Trailing Commas, Duplicate Keys, NaN/Inf, Leading Zeros, or Nesting > 128"]
    CODE -- "UnknownKey" --> FIX_KEY["Inspect Overlay file:line:col in Error! Remove Typos or '_comment' Keys (ConfigReader::finishStrict Rejects All Unconsumed Keys)"]
    CODE -- "SchemaVersionMismatch" --> FIX_VER["Match Base schema_version: 1 OR Omit schema_version Entirely in Partial Overlays (Inherited Automatically)"]
    CODE -- "TypeMismatch" --> FIX_TYPE["Fix JSON Type (e.g. Integer 1 Not Float 1.0 for schema_version; Bool true Not 1; Root Must Be Object {...})"]
    CODE -- "RangeViolation" --> FIX_RANGE["Check Module fromConfig() Bounds, Power-of-Two Requirements (requirePowerOfTwoUint), & Cross-Field Rules (e.g. RC Grid Divisibility)"]

    ERR -- "Override Silently Ignored or Wiped Defaults" --> SURP{"Which Overlay Surprise?"}
    SURP -- "Override Not Applied" --> FIX_PREC["Verify 4-Layer Precedence: Base < ORRA_CONFIG_OVERRIDES (Rightmost Wins) < addOverrideSearchRoot (Later Wins) < setEngineOverrideJson"]
    SURP -- "All 73 Default Materials Vanished!" --> FIX_ARR["CRITICAL: JSON Arrays REPLACE, Never Concatenate! Never Override Top-Level 'matter' Array Unless Providing Full Replacement"]
    SURP -- "Hot-Reload Failed Mid-Game" --> FIX_HOT["Inspect ConfigResult Error; Previous Valid Generation POD Stays Intact Automatically Until Fixed & Saved"]
```

### 2.2 Complete `engine::core::ConfigErrorCode` Reference Table (All 8 Codes)

| `ConfigErrorCode` | Exact Code Triggers (`Config.hpp`) | Exact Remediation |
| --- | --- | --- |
| `FileNotFound` | Missing file, unregistered registry key, or `normalizeMirroredRelativeConfigPath` rejecting empty path, leading `/` or `\`, or `..` traversal | Pass clean module path (e.g., `"Render/Lighting/LightStudio"`), or set `ORRA_CONFIG_ROOT` (`discoverConfigRoot` walks max **5 parent dirs**) |
| `ReadError` | Target is not a regular file (e.g., directory), `open()` fails, non-`ENOENT` `stat()` error, or read I/O failure | Verify permissions and symlink target points to a regular readable file |
| `ParseError` | Strict RFC 8259 violation: `//`/`/*` comments, trailing commas, duplicate keys, `NaN`/`Infinity`, leading zeros (`01`), `1e400` overflow, trailing chars (`123abc`, `0x10`), unescaped control `< 0x20`, invalid `\uXXXX` / unpaired UTF-16 surrogates, or depth `> kMaxConfigJsonDepth (128)` | Validate with `python3 -m json.tool` (note: also strip `NaN`/`Infinity` and duplicate keys which Python's default `json.loads` permits unless strict) |
| `MissingRequiredKey` | Required key absent after base + overlay merge | Add missing key to base mirrored JSON (partial overlays inherit all omitted keys from base) |
| `TypeMismatch` | Wrong JSON type (`2.0` float for int `schema_version`, `1` for `bool`), non-object root JSON, or same registry key loaded under a different C++ schema `typeId` | Match exact primitive type; never reuse one key for two distinct C++ config structs |
| `RangeViolation` | Numeric value out of `[min, max]`, non-finite float, empty string when `!allowEmpty`, array length mismatch, non-power-of-two in `requirePowerOfTwoUint`, or cross-field failure (`probe_grid_x % 2^(num_cascades-1) != 0`, `vrs_tile_size_px != 16`, `min > max`) | Check valid bounds in the module's `fromConfig()` and cross-field constraints in [Cookbook 5](PerformanceRooflineAndMemoryPlaybook.md) |
| `UnknownKey` | Any unconsumed key caught by `ConfigReader::finishStrict()` (also runs inside `requireObject` / `requireObjectArray`) | Fix snake_case spelling using the exact `file:line:col` printed by `ConfigError::format()` |
| `SchemaVersionMismatch` | `schema_version != expected`, or overlay specifies `schema_version != base.schema_version` | Match `schema_version: 1` or omit `schema_version` in partial overlay |

### 2.3 Exact 4-Layer Precedence & Candidate Directory Probe Order

1. **Layer 1 (Lowest):** Base mirrored defaults `<root>/{Engine,Game}/Config/<Subdir>/<snake>_config.json`.
2. **Layer 2:** `ORRA_CONFIG_OVERRIDES` env var (`:`-separated dirs, left-to-right; **rightmost wins**).
3. **Layer 3:** `ConfigRegistry::addOverrideSearchRoot(dir)` (registration order; **later wins**).
4. **Layer 4 (Highest):** Programmatic patches `setEngineOverrideJson` / `setGameOverrideJson` / `setOverrideJson` (virtual source `"<override:<key>>"`).

Inside each override directory `dir`, `ConfigRegistry` probes three layouts from lowest to highest specificity (skipping any file `std::filesystem::equivalent` to the base config):
1. `<dir>/<Subdir>/<snake>_config.json`
2. `<dir>/<Domain>/<Subdir>/<snake>_config.json`
3. `<dir>/<Domain>/Config/<Subdir>/<snake>_config.json`

> **Hot-Reload Safety:** `registry.reloadIfModified(key)` checks `stat()` (`mtimeSec`, `mtimeNsec`, `sizeBytes`, `inode`) across base + all active overlays + `overrideRevision_`. If an artist saves broken JSON mid-session, `reloadIfModified` returns `ConfigError` while keeping the **previous valid POD generation live and lock-free**!

### 2.4 Worked Failing vs. Fixed Partial JSON Overlays & Hot-Reload Diagnostic Harness

```jsonc
// BROKEN OVERLAY (Triggers 4 Distinct Strict ConfigErrorCodes!):
// 1. ParseError (C++ comment + trailing comma)
// 2. SchemaVersionMismatch (schema_version: 2 != base 1)
// 3. UnknownKey ("_note" rejected by finishStrict())
// 4. Array-Replacement Trap ("matter": [...] wipes all 73 calibrated default materials!)
/*
{
  "schema_version": 2,
  "_note": "raising capacity",
  "registry": { "initial_material_capacity": 4096, },
  "matter": [ { "name": "custom_obsidian" } ]
}
*/

// FIXED PARTIAL OVERLAY (Overrides/Materials/material_traits_config.json — 100% Valid RFC 8259):
// Omit schema_version (or set 1), remove comments/trailing commas, never touch default arrays!
{
  "schema_version": 1,
  "registry": {
    "initial_material_capacity": 4096,
    "max_materials": 0
  }
}
```

```cpp
#include "Engine/Core/Config.hpp"
#include <cstdio>

void pollConfigHotReloadSafely(engine::core::ConfigRegistry& configs) {
    // Reloads only files whose stat() (mtime/size/inode) or overrideRevision_ changed.
    // On any syntax/range/unknown-key mistake, the prior valid POD remains active!
    const auto summary = configs.reloadAllModified();
    for (const auto& err : summary.errors) {
        // Prints exact: "[UnknownKey] Overrides/Core/engine_config.json:4:5: key 'physic_hz': ..."
        std::fprintf(stderr, "Config hot-reload rejected (previous generation kept): %s\n",
                     err.format().c_str());
    }
}
```

---

## 3. Asset Cooking, Blender/Maya Bridges & 18-Canary Validation Failures

### 3.1 Cooker & DCC Validation Triage Decision Tree (`flowchart TD`)

```mermaid
flowchart TD
    FAIL["Bridge Export, cook_assets.py, or validate-cooked-assets.py Fails"] --> STAGE{"Which Gate Failed?"}

    STAGE -- "ForbiddenOslShaderNode (114) or ValueError in reject_osl" --> FIX_OSL["Locate Exact group_path Breadcrumb (Including Muted Scripts & Empty Groups); Replace ShaderNodeScript / aiOslShader With Native Nodes + Run check-nell-shaders-mac.sh"]
    STAGE -- "SkinInfluenceOverflow (206) / SkinWeightUnnormalized (205) / BoneOOB (207)" --> FIX_SKIN["Verify max_bone_influences Override (Default 8, Lift to 12 Across Validator+MeshProcessor+GpuSkin); Renormalize Weights to 1.0 +- 0.005; Verify 16-bit Bone Indices < boneCount"]
    STAGE -- "InvertedWinding (107) / OpenBoundaryEdge (109) / NonManifoldEdge (108)" --> FIX_GEO["Check Maya Export Used Rx(+90 deg, det=+1) Not Negative Scale Mirror; Recalculate Outside Normals; Cap Holes or Unset orra_closed_mesh on Open Garments"]
    STAGE -- "BundleCrcMismatch (301) / CookError::CorruptChecksum / UnalignedBuffer" --> FIX_ORCK["Re-cook With Tools/cook_assets.py; Ensure Runtime Span Base Pointer is 8-Byte Aligned and Sections 16-Byte Aligned; Check CRC32 at Byte Offset 136"]
    STAGE -- "BundleDependencyCycle (302) / BundleOrphanAsset (304)" --> FIX_DAG["Break Circular Material/Mesh Reference Edges; Remove Unreferenced Assets (Or Pass --allow-orphans Only During Scratch Prototypes)"]
    STAGE -- "--run-canaries Failed (A Mutated Canary Was NOT Caught!)" --> FIX_CAN["CRITICAL VALIDATOR REGRESSION: Check Which of the 18 Python / 11 C++ Canaries Passed Uncaught and Repair Validation Rule Before Merging"]
```

### 3.2 Exact `engine::cooker::CookError` (13 Codes) & `ValidationErrorCode` (33 Codes) Reference

#### `CookError` (`OrraMetal/Engine/Cooker/AssetCooker.hpp` — `"ORCK"` v1, Magic `0x4B43524Fu`, 144 B Header)
| Error Enumerator | Root Cause | Fix |
| --- | --- | --- |
| `TruncatedHeader` / `SizeMismatch` / `OutOfBoundsSection` | Buffer `< 144 B`, file truncated mid-write, or section offset+size exceeds file | Re-cook atomically (`Tools/cook_assets.py`); verify download/copy completeness |
| `UnalignedBuffer` | Input `std::span<const uint8_t>` base pointer not **8-byte aligned** (`(ptr & 7u) != 0`), or section violates `section_alignment_bytes` (`16`) | Allocate backing buffer with `alignas(16)` / `posix_memalign` / `mmap` |
| `BadMagic` / `UnsupportedVersion` | Magic != `0x4B43524Fu ("ORCK")` or version/schema != `1` | Confirm file is `.orracook` (not `"OCF1"` CoreFile or `"ORPK"` bundle) and recook |
| `CorruptChecksum` | IEEE-802.3 CRC32 mismatch against header field at byte offset **`136`** | Re-cook asset; inspect disk/transfer corruption |
| `InvalidMeshlet` / `InvalidMesh` / `InvalidTextureMip` / `NonFiniteBounds` | Meshlet `> 256` wire-cap vertices (`uint8_t` local index ceiling), degenerate mip chain, or `NaN`/`Inf` AABB/sphere | Inspect source mesh/textures with `validate-cooked-assets.py` |
| `AssetNotFound` / `LimitExceeded` | Requested UUID absent or exceeds configured non-zero cap in `asset_cooker_config.json` | Set cap key to `0` (`unbounded`) in `asset_cooker_config.json` override |

#### `ValidationErrorCode` (`OrraMetal/Engine/Cooker/AssetValidator.hpp` — 33 Codes)
- **Mesh & Material (`100..114`):** `EmptyMesh (100)`, `NonFinitePosition (101)`, `NonFiniteNormal (102)`, `ZeroLengthNormal (103)`, `NonFiniteUv (104)`, `IndexOutOfRange (105)`, `DegenerateTriangle (106, < 1e-6 cm²)`, `InvertedWinding (107)`, `NonManifoldEdge (108)`, `OpenBoundaryEdge (109)`, `UnboundMaterialSlot (110)`, `MeshletVertexCapExceeded (111, > 64)`, `MeshletTriangleCapExceeded (112, > 124)`, `MeshletBoundsContainmentFailed (113, tol 0.01 cm)`, **`ForbiddenOslShaderNode (114)`**.
- **Rig, Skin, Correctives & Groom (`200..211`):** `EmptySkeleton (200)`, `BoneHierarchyCycle (201)`, `InvalidBoneParent (202)`, `ZeroLengthBone (203, < 0.05 cm)`, `JointLimitInverted (204)`, **`SkinWeightUnnormalized (205, tol ±0.005)`**, **`SkinInfluenceOverflow (206, > max_bone_influences)`**, **`SkinBoneIndexOutOfRange (207)`**, `MissingCorrectiveTarget (208)`, `CorrectiveVertexCountMismatch (209)`, `DroppedGroomStrands (210)`, `EmptyGroomStrand (211)`.
- **ORCK Bundle (`300..304`):** `BundleHeaderCorrupt (300)`, `BundleCrcMismatch (301)`, `BundleDependencyCycle (302)`, `BundleMissingDependency (303)`, `BundleOrphanAsset (304)`.

#### Complete Per-Code `ValidationErrorCode` Diagnostic & Fix Playbook (`100..304`)

| Code | Enumerator | Exact Failure Condition / Threshold | Direct DCC / Pipeline Fix |
| ---: | --- | --- | --- |
| `100` | `EmptyMesh` | 0 vertices or 0 triangles exported | Verify object visibility / `--selected-only` selection before export |
| `101–104` | `NonFinitePosition` / `Normal` / `ZeroLengthNormal` / `NonFiniteUv` | `NaN`/`Inf` in attributes, or `abs(len(N) - 1.0) > 0.02` (`normal_length_tolerance`) | Run Blender `Mesh -> Normals -> Reset Vectors` / Maya `Set to Face -> Soften` |
| `105–106` | `IndexOutOfRange` / `DegenerateTriangle` | Triangle index `>= vertCount` or area `< 1e-6 cm²` (`min_triangle_area_cm2`) | Run `Merge by Distance` (`0.001 cm`) and dissolve zero-area slivers |
| `107` | `InvertedWinding` | Negative signed volume on closed mesh (`orra_closed_mesh = True`) | Recalculate outside normals; in Maya never use negative scale (`-1`) mirroring — bridge applies proper `R_x(+90°)` |
| `108–109` | `NonManifoldEdge` / `OpenBoundaryEdge` | Edge shared by `> 2` faces, or `1` face on a mesh tagged `orra_closed_mesh` | Fix T-junctions/internal faces (`Select Non-Manifold`); unset `orra_closed_mesh` on open cloaks/skirts |
| `110` | `UnboundMaterialSlot` | Face references empty or missing material slot | Assign native material to every face slot; purge empty slots |
| `111–113` | `MeshletVertexCapExceeded` / `TriangleCapExceeded` / `BoundsContainmentFailed` | `> 64` verts, `> 124` tris, or vertex outside Ritter sphere by `> 0.01 cm` | Re-cook via `Tools/cook_assets.py` or `MeshProcessor::buildMeshlets` |
| `114` | `ForbiddenOslShaderNode` | Any of 6 OSL node types anywhere in graph or nested `ShaderNodeGroup` | Replace with native Blender/Substrate shader nodes; verify via `check-nell-shaders-mac.sh` |
| `200–203` | `EmptySkeleton` / `BoneHierarchyCycle` / `InvalidBoneParent` / `ZeroLengthBone` | 0 bones, parent cycle, OOB parent ID, or bone length `< 0.05 cm` (`min_bone_length_cm`) | Break cyclic constraints; lengthen stub end-bones `>= 0.1 cm` |
| `204` | `JointLimitInverted` | `orra_hinge_min_rad > max_rad` or `twist_min > twist_max` | Swap inverted min/max radians on custom bone properties |
| `205` | `SkinWeightUnnormalized` | `abs(sum(weights) - 1.0) > 0.005` (`skin_weight_sum_tolerance`) | Run Blender `Normalize All` (lock active off) / Maya `Normalize Weights` |
| `206` | `SkinInfluenceOverflow` | Vertex exceeds `max_bone_influences` (default `8`) | Either limit weights in DCC OR lift `max_bone_influences: 12` via partial JSON override across Validator + MeshProcessor + GpuSkin |
| `207` | `SkinBoneIndexOutOfRange` | Vertex references bone ID `>= skeleton.boneCount` | Remove orphan vertex groups not matching exported deform bones |
| `208–209` | `MissingCorrectiveTarget` / `CorrectiveVertexCountMismatch` | `orra_rbf_solvers_json` names missing shape key or mismatched topology | Re-sync shape-key names after mesh edits; never apply modifiers destructively after RBF authoring |
| `210–211` | `DroppedGroomStrands` / `EmptyGroomStrand` | Groom asset exported 0 strands or `< 2` CVs per curve | Verify hair curves modifier/groom visibility prior to export |
| `300–304` | `BundleHeaderCorrupt` / `CrcMismatch` / `DependencyCycle` / `MissingDependency` / `OrphanAsset` | Corrupt `"ORCK"` header/CRC, circular deps, missing UUID, or unreferenced asset | Re-cook clean (`Tools/cook_assets.py --validate`), prune dead asset refs (or pass `--allow-orphans` strictly for scratch tests) |

### 3.2.1 Diagnostic CLI Triage Commands for Broken Exports

```sh
# 1. Inspect machine-readable JSON failure breakdown + exact canary verification:
Tools/orra validate \
  --interchange Saved/OrraExports/hero.orra_asset.json \
  --bundle Saved/OrraExports/hero.orracook \
  --config ProjectOverrides/Cooker/asset_validator_config.json \
  --run-canaries \
  --json-report Saved/Reports/hero_diag.json

# 2. Verify standalone ORCK CRC32 + section alignment + DAG acyclicity:
Tools/orra validate --input Saved/OrraExports/hero.orracook
```

### 3.3 Exact OSL Rejection Diagnostic Strings Across All 5 Pipeline Gates

| Gate | Exact Diagnostic / Exception String Emitted | Special Edge Case Caught |
| --- | --- | --- |
| **Blender Bridge** (`orra_blender_bridge.py`) | `BridgeValidationError: Material '<name>': forbidden OSL node '<node>' (type='<type>') at group path '<grp>'` | Walks recursively through arbitrarily nested `ShaderNodeGroup` trees (`ShaderNodeScript`, `OSL`, `OslScriptNode`) |
| **Maya Bridge** (`orra_maya_bridge.py`) | `BridgeValidationError: Maya material '<mname>': forbidden OSL shader node '<name>' (type='<type>') at '<group_path>'` | Also catches `aiOslShader`, `OSLShader`, `oslShader` upstream connections |
| **Python Validator** (`validate-cooked-assets.py`) | `ForbiddenOslShaderNode: Forbidden OSL node '<name>' inside group '<group_path>'` | Checks all 6 Blender + Maya OSL node identifiers |
| **C++ Validator** (`AssetValidator.hpp`) | `ForbiddenOslShaderNode (114): Forbidden OSL ShaderNodeScript '<nodeName>' inside group '<groupPath>'` | Runtime/CI C++ verification |
| **Night Metal Gate** (`Art/nell_shader_math.py::reject_osl`) | `ValueError: OSL ShaderNodeScript is unsupported in <trail> / <node.name>` OR `Cannot verify empty group in <trail> / <node.name>` | **Catches even muted nested `ShaderNodeScript` nodes and empty unverified `ShaderNodeGroup`s!** |

### 3.4 All 18 Python Canaries vs. 11 C++ Canaries Coverage Matrix

| # | Canary ID | Expected Code | Python (`validate-cooked-assets.py`) | C++ (`AssetValidator`) |
| ---: | --- | --- | :---: | :---: |
| 1 | `strip_skin_weights` | `SkinWeightUnnormalized (205)` | Yes (#1) | Yes (#1) |
| 1b | `overflow_skin_influences` | `SkinInfluenceOverflow (206)` | Yes (#2) | Yes (#2) |
| 2 | `drop_rbf_corrective_target` | `MissingCorrectiveTarget (208)` | Yes (#3) | Yes (#6) |
| 3 | `unbind_material_slot` | `UnboundMaterialSlot (110)` | Yes (#4) | Yes (#7) |
| 4 | `corrupt_vertex_normal_nan` | `NonFiniteNormal (102)` | Yes (#5) | Yes (#3) |
| 5 | `invert_joint_limit` | `JointLimitInverted (204)` | Yes (#6) | Yes (#9) |
| 6 | `drop_groom_strands` | `DroppedGroomStrands (210)` | Yes (#7) | Yes (#10) |
| 7 | `inject_nested_osl_shader_node` | `ForbiddenOslShaderNode (114)` | Yes (#8) | Yes (#8) |
| 8 | `invert_mesh_winding` | `InvertedWinding (107)` | Yes (#9) | Yes (#4) |
| 9 | `bone_hierarchy_cycle` | `BoneHierarchyCycle (201)` | **Yes (#10)** | Checked in `validateSkeleton` |
| 10 | `corrupt_orck_bundle_crc` | `BundleCrcMismatch (301)` | Yes (#11) | Yes (#11) |
| 11 | `inject_orck_dependency_cycle` | `BundleDependencyCycle (302)` | **Yes (#12)** | Checked in `validateCookedBundle` |
| 12 | `strip_all_skin_weights` | `SkinWeightUnnormalized (205)` | **Yes (#13)** | Checked in `validateMesh` |
| 13 | `strip_skeleton_from_skinned` | `EmptySkeleton (200)` | **Yes (#14)** | Checked in `validateMesh` |
| 14 | `strip_all_materials` | `UnboundMaterialSlot (110)` | **Yes (#15)** | Checked in `validateMesh` |
| 15 | `corrupt_orck_assets_offset_oob` | `BundleHeaderCorrupt (300)` | **Yes (#16)** | Checked in `validateCookedBundle` |
| 16 | `corrupt_orck_pidx_offset_oob` | `BundleHeaderCorrupt (300)` | **Yes (#17)** | Checked in `validateCookedBundle` |
| 17 | `corrupt_orck_vertex_position_nan` | `NonFinitePosition (101)` | **Yes (#18)** | Checked in `validateMesh` |
| C++ | `shrink_meshlet_bounding_sphere` | `MeshletBoundsContainmentFailed (113)` | Checked in `validate_orck_bundle` | **Yes (#5)** |

*(Combined coverage: **18/18 PASS** in Python CLI + **11/11 PASS** in C++ `AssetValidator::runOmissionCanarySuite` = **19 unique deliberate-omission checks**.)*

---

## 4. Streaming, NVMe Alignment, ObjC++ ARC Lifetime & Metal PSO Stalls

### 4.1 Streaming & Metal PSO Stall / Crash Triage Decision Tree (`flowchart TD`)

```mermaid
flowchart TD
    STALL["Streaming Stall, GPU Page Fault, UAF Crash, or Slow Bandwidth"] --> SYMP{"Primary Symptom?"}

    SYMP -- "Main-Thread Shader Hitch (5-45 ms) or BinaryArchiveMiss" --> PSO{"Tier-0 or Tier-1 Shader?"}
    PSO -- "Tier-0 Boot PSO" --> FIX_T0["Pre-Build MTLBinaryArchive / MTL4Archive Offline; Set requireArchiveHit=false + auto_populate_archive=true During Dev"]
    PSO -- "Tier-1 Runtime Variant" --> FIX_T1["Use requestAsyncCompute/Render -> Serves Tier-0 Fallback (0.00 us Stall) Until tick() Promotes PsoState::Resident"]
    PSO -- "First MTL4Compiler Call Slow" --> FIX_XPC["Warm 1 Unrelated Dummy PSO at Splash to Pay One-Time MTL4Compiler XPC Service Boot Before Gameplay/Timing"]
    PSO -- "Collision After Shader Hot-Reload" --> FIX_RELOAD["Ensure reloadLibrary() Replaces binaryArchive With Fresh Writable Archive (Avoids Apple gpuarchiver Collision)"]

    SYMP -- "GPU Page Fault / Black Textures on macOS 15+" --> FIX_RES["Caller MUST Call attachResidencySetToQueue(queue) or useResidencySetOnCommandBuffer(cmd) for TextureStreamPool Placement Heaps!"]
    SYMP -- "MetalHeapExhausted or report.budgetPressure=true" --> HEAP{"Which Heap Failed?"}
    HEAP -- "registerTexture() Failed" --> FIX_TAIL["Raise tail_heap_bytes (Tail Mips <= 64px Are Never Evicted!)"]
    HEAP -- "High-Mip Promotion Stalled" --> FIX_HM["Eviction Respects hysteresis_frames (24) + retire_delay_frames (2); Give high_mip_pool_bytes Headroom Above 1x Largest Texture"]

    SYMP -- "ObjC++ Use-After-Free / SIGSEGV / EXC_BAD_ACCESS" --> FIX_ARC["Audit 5 Lifetime Rules: (1) Keep MTLIOCompressionContext Buffers Live Until Flush; (2) Use shared_ptr Mailbox Never Raw this; (3) Retain Textures Under Unretained Command Buffers; (4) Keep AssetBundleReader Alive During RO POD Mounts; (5) Use __strong* + @autoreleasepool in Parallel Lambdas"]
    SYMP -- "Cold NVMe Slow or Unaligned Bounce Buffer" --> FIX_IO["Enforce 64 KiB Align for Zero-Copy mmap/UMA, 4 KiB Align for F_NOCACHE pread Chunks; Run Scratch Compute Ramp Before Timing GPU (389 MHz Deep-Idle Trap)"]
```

### 4.2 Complete `engine::streaming::StreamError` Catalog (All 30 Codes, `0..29`)

| Code | `StreamError` Enumerator | Exact Failure Condition | Verified Studio Fix |
| ---: | --- | --- | --- |
| `0` | `Ok` | No error | — |
| `1` | `InvalidArgument` | Null pointer, zero extent, or invalid alignment/parameter passed | Validate span/dimensions/alignment before invoking streamer |
| `2–4` | `IoOpenFailed` / `IoReadFailed` / `IoWriteFailed` | Missing file, permissions denied, truncated read, or full disk | Check path, sandbox entitlements, and free SSD space (`ORRA_FREE_GIB`) |
| `5` | `MmapFailed` | `mmap()` rejected length, offset alignment (`64 KiB`), or open FD | Ensure file size `> 0` and uncompressed payload offset is `64 KiB` aligned |
| `6–8` | `InvalidMagic` / `UnsupportedVersion` / `TruncatedArchive` | Bad `.orrapak`/`.orst`/`.orgt` magic, version mismatch, or short file | Re-pack bundle via `AssetBundleWriter` / `Tools/cook_assets.py` |
| `9–11` | `CorruptHeaderCrc` / `CorruptTocCrc` / `CorruptEntryCrc` | ARMv8 CRC32C mismatch in header, TOC, or asset payload | Re-cook corrupted bundle; check storage/CI artifact integrity |
| `12–13` | `CompressionFailed` / `DecompressionFailed` | Apple `<compression.h>` LZ4/LZFSE codec failure or wrong output size | Verify stored uncompressed length matches codec stream |
| `14–15` | `AssetNotFound` / `DuplicateAssetUuid` | UUID missing from TOC or registered twice in one bundle | Audit UUIDv5 generation namespace (`7f3b92e1-4c8d-5a12-9e6f-0b3c1d2e4f5a`) |
| `16–17` | `MissingDependency` / `CyclicDependency` | Asset references absent dependency UUID or cyclic DAG edge | Break circular references; include full transitive closure in `.orrapak` |
| `18` | `OutOfMemory` | `RelocatableHeap` or CPU scratch buffer exhausted | Increase `asset_heap_bytes` / `decode_scratch_bytes` or trigger `defragmentStep` |
| `19` | `InvalidCoreFile` | `"OCF1"` CoreFile validation failed during bundle mount | Re-serialize CoreFile via `CoreFileBuilder`; verify `VTableRegistry` registration |
| `20–22` | `MetalDeviceUnavailable` / `MetalIoUnavailable` / `MetalIoFailed` | No Metal GPU, OS `< macOS 13` lacking `MTLIOCommandQueue`, or I/O queue error | Verify Metal device handle and macOS SDK target; check `MTLIOCommandBuffer.error` |
| `23` | `MetalHeapExhausted` | `tailHeap` (never evicted!) or `highMipHeap` out of contiguous range | Raise `tail_heap_bytes` (`registerTexture`) or `high_mip_pool_bytes` (eviction lag) |
| `24–25` | `ShaderLibraryError` / `BinaryArchiveError` | `.metallib` load failed or `MTLBinaryArchive` unreadable/corrupt | Rebuild `.metallib` with `-Werror` and regenerate writable archive |
| `26` | `BinaryArchiveMiss` | `MTLPipelineOptionFailOnBinaryArchiveMiss` hit a cold variant with `requireArchiveHit=true` | Pre-bake variant into archive or set `requireArchiveHit=false` + `auto_populate_archive=true` |
| `27` | `PipelineCompileFailed` | Metal compiler rejected descriptor/function constants/vertex layout | Inspect `NSError.localizedDescription`; verify function constant types & slot indices |
| `28–29` | `BudgetExceeded` / `UnsupportedPlatform` | Per-frame I/O/mount cap hit (`frame_budget`) or non-Apple platform path | Tune `frame_budget` caps in `resource_stream_engine_config.json` |

- **PSO State Machine (`PsoState`):** `Unloaded (0)` → `Compiling (1)` / `Fallback (2)` → `Resident (3)` (or `Failed (4)`).

### 4.3 Apple Silicon Metal Driver Floors, `F_NOCACHE` Alignment & ObjC++ ARC Lifetime Traps

1. **Apple Silicon Metal Driver Floor Notes:**
   - *(Codebase transparency note: the external Apple driver identifier `AGXMetalG17X` does not appear verbatim in `OrraMetal/` source files; the verified Apple M5 Max Metal driver behaviors measured and guarded in engine tests are the four items below.)*
   - **Warm `MTLBinaryArchive` PSO IPC Floor:** **`13.8 µs` p50 / `73.0 µs` p99** vs. `~8,000 µs` on AIR miss (`ARCHITECTURE.md:82`, `StreamingEngineTest.mm:968`).
   - **`MTL4Compiler` One-Time XPC Boot (`StreamingEngineTest.mm:1838, 1951`):** First Metal 4 compile pays XPC daemon startup; pre-warm 1 unrelated dummy PSO at boot before timing steady-state 64-PSO async hydration.
   - **`AGXMetal` Driver Global `operator new` Interposition (`ClusterLodDagTest.mm:984`):** Apple's `AGXMetal` driver invokes global `operator new` inside `[cmd computeCommandEncoder]` and `[enc setBuffer:]`. Never bracket Metal encoder API calls inside C++ zero-allocation assertions!
   - **389 MHz Deep-Idle Compute Clock (`StreamingGpuDirectBench.mm:720-723`):** `MTLBlit` does **not** wake the 40-core M5 Max GPU from 389 MHz idle; run a small compute ramp dispatch before timing GPU streaming.
2. **Mandatory `F_NOCACHE` 4 KiB & 64 KiB Alignment Rules:**
   - **`64 KiB` (`kOrraPakDefaultPageAlign = 65536` = 4 × 16 KiB ARM64 VM pages):** Required for zero-copy `mmap` → `newBufferWithBytesNoCopy:` unified Metal buffers and uncompressed `.orrapak` / `.orst` / `.orgt` payloads.
   - **`4 KiB` (`alignUp(blobBytes, 4096)`):** Required for compressed stripes and `F_NOCACHE` `pread` chunks so APFS avoids kernel bounce buffers. Cold-NVMe writers must call `fcntl(fd, F_NOCACHE, 1)` + `F_FULLFSYNC` (and `::sync()`) before any `mmap()`.
3. **Six ObjC++ ARC / `__bridge` / Lifetime Traps:**
   - **`MTLIOCompressionContext` Async Buffer Reads (`TextureStreamPool.hpp:166-168`):** Keep appended byte vectors live and contiguous until `MTLIOFlushAndDestroyCompressionContext()` finishes.
   - **Async Completion Handler UAF:** Always capture `std::shared_ptr<AsyncMailbox>` / `IoCompletionMailbox` with `std::atomic<bool> alive` — never raw `this`.
   - **Parallel Lambdas Writing ARC Handles (`ShaderPipelineStreamer.hpp:1372`):** Write through `id<MTLComputePipelineState> __strong* outPtr = outPsos.data();` and wrap each parallel worker slice in `@autoreleasepool`.
   - **`commandBufferWithUnretainedReferences`:** Evicted high-mip textures MUST stay alive in `RetiredRange::keepAlive` for `retire_delay_frames` (`[1..16]`, default `2`) before returning byte ranges to `HeapRangeAllocator`.
   - **`mountReadOnlyMappedBatchZeroCopy` vs. `mountMappedBatchZeroCopy`:** Read-only POD mounts borrow `AssetBundleReader::mappedBase` (`ownsMapping = false`) — destroying the reader while mounted causes immediate UAF! Use `mountMappedBatchZeroCopy` if the reader will be closed.
   - **CoreFoundation / AppKit Bridging:** Always use explicit `(__bridge ...)` casts across `NSWindow`/`NSView`/`CFMutableDataRef`/`NSString` in ObjC++ runtime files.

### 4.4 Side-by-Side BROKEN vs. FIXED ObjC++ Metal Streaming Lifetime Patterns

```objc++
// =========================================================================
// TRAP 1: Missing macOS 15+ MTLResidencySet Attachment -> GPU Page Fault!
// =========================================================================
// BROKEN:
// texPool.initialize(device, cfg);
// encodeDrawUsingPlacementHeapTexture(cmdBuf); // BOOM: GPU fault on untracked heap!

// FIXED:
texPool.initialize(device, cfg);
texPool.attachResidencySetToQueue(commandQueue); // Or texPool.useResidencySetOnCommandBuffer(cmdBuf)

// =========================================================================
// TRAP 2: Async Metal Completion Block Capturing Raw 'this' -> UAF Crash!
// =========================================================================
// BROKEN:
// [device newComputePipelineStateWithDescriptor:desc options:opt completionHandler:^(id<MTLComputePipelineState> pso, NSError* err) {
//     this->slots_[idx].pso = pso; // BOOM if ShaderPipelineStreamer destroyed while compiling!
// }];

// FIXED (Exact Pattern Used in ShaderPipelineStreamer::AsyncMailbox):
auto mailbox = mailbox_; // std::shared_ptr<AsyncMailbox> with std::atomic<bool> alive
[device newComputePipelineStateWithDescriptor:desc options:opt
    completionHandler:^(id<MTLComputePipelineState> pso, NSError* err) {
        if (!mailbox->alive.load(std::memory_order_acquire)) return;
        mailbox->enqueueCompleted(idx, pso, err);
    }];

// =========================================================================
// TRAP 3: Parallel 18-Core Lambda Writing ObjC ARC Objects Without @autoreleasepool!
// =========================================================================
// FIXED (ShaderPipelineStreamer.hpp:1372 pattern):
id<MTLComputePipelineState> __strong* outPsosPtr = outPsos.data();
engine::core::allCoreTeam().parallelForDeterministic(count, [&](size_t i) {
    @autoreleasepool {
        outPsosPtr[i] = compileSingleVariant(descs[i]);
    }
});

// =========================================================================
// TRAP 4: Destroying AssetBundleReader While RO POD CoreFiles Are Mounted!
// =========================================================================
// BROKEN:
// { AssetBundleReader reader("world.orrapak"); streamer.mountReadOnlyMappedBatchZeroCopy(reader, ...); }
// // BOOM: reader unmapped mmap region; RO POD OffsetPtrs now dangle!

// FIXED: Either keep AssetBundleReader alive for the mount lifetime OR use owned MAP_PRIVATE mapping:
// streamer.mountMappedBatchZeroCopy(reader, ...); // Owns independent CoW mapping!

// =========================================================================
// TRAP 5: Shader Hot-Reload Reusing Old Binary Archive -> gpuarchiver Collision!
// =========================================================================
// FIXED: ShaderPipelineStreamer::reloadLibrary() replaces binaryArchive_ with a fresh writable
// MTLBinaryArchive so superseded machine code never collides with rebuilt shader functions!
```

---

## 5. Rendering, Lighting, Color Artifacts & Metal Binding Slot Collision Map

### 5.1 Visual Artifact Symptom → Root Cause → Exact Verified Fix Matrix

| Visual Artifact | Root Cause in Shader / Config | Exact Verified Fix & Regression Gate |
| --- | --- | --- |
| **Thin-wall GI light leak** | Bilinear spatial cascade merge sampling across thin occluders (`kRcUniformBilinearFix` off) OR `probe_grid_x/y` not divisible by `2^(num_cascades-1)` | Set `enable_bilinear_fix: true` (4-ray `A → B_k` parent-aligned bundle in `RadianceCascades.metal:303-321`) and enforce `probe_grid_x/y % (1 << (num_cascades - 1)) == 0`. Gate: `< 1e-3` behind 16 cm wall |
| **Glossy reflection parallax swimming (>25 px lag)** | Reprojecting glossy/mirror reflections with surface motion vectors instead of virtual mirror-image depth, OR HW RT missed-ray overflow | Set `enable_virtual_hit_reprojection: true` (`P_virtual = P_surf + I * hitDist * saturate(1 - 1.8 * effRough)` drops pan error `> 25 px → < 0.5 px`). Raise `max_missed_ray_fraction` if `stats.worklistOverflowCount > 0`; keep `rt_min_dist_cm >= 0.25` |
| **TSR hair / rain / wet specular ghosting** | Missing reactive mask hints (`r=hair, g=rain, b=wetSpec`), non-reversed-Z depth dilation, or `tsr_reactive_suppression == 0` | Run `tsrReactiveMaskKernel` (3×3 max dilation + luma-jump detector) before `tsrReactiveResolveKernel`; ensure Reversed-Z (`z > bestDepth` = closest) and `tsr_reactive_suppression: 0.92` (`ghostReactive < 0.25`) |
| **ReSTIR shadow leakage / temporal lag / bright spikes** | Visibility pass skipped, motion vectors exceeding `±128 px` (`motionPx16` clamp), coords beyond `±650 m` (`giPosXyHalf`), or unguarded shift Jacobian | Keep `enable_visibility_pass: true` (`0.0` shadow leak) & `enable_unbiased_mis: true`; `restirGiShiftJacobian` clamps `[0, 10]` and zeroes grazing/short paths; lower `temporal_m_clamp` (default `20`) if lag visible |
| **White-furnace energy gain (>1.0 albedo / glowing wet stone)** | Non-physical `wetBoost`, pre-divided LTC LUT Jensen overshoot, or unattenuated multi-scatter/clearcoat/sheen lobes | Never add `wetBoost` (`HybridReflections` enforces `R + T_beer <= 1.0`). Keep `AaaShadingModels` Kulla-Conty `alpha^1.85` + Burley `1/1.51` + Charlie attenuation (`E <= 1.005` on all 7 lobes) & `RadianceCascades` `multi_bounce_gain <= 0.98` |
| **Burley SSS bleeding across face/ear silhouettes** | `sss_depth_edge_cm` too large or reversed-Z `near_plane_cm`/`far_plane_cm` mismatch | Verify `near_plane_cm`/`far_plane_cm` match camera projection; `aaaSssHorizontalKernel` / `VerticalComposite` reject taps with `dz > 4.0 * sssMeanFreePathMm.w` (bleed `< 1e-3`) |
| **HDR/EDR clipping, neon hue inversion, or wrong tone mapper** | Missing ACES 1.3 RGC, EDR exceeding `NSScreen.maximumExtendedDynamicRangeColorComponentValue`, double P3 conversion, OR **inverted tone-mapper enum IDs** | Set `enable_aces_rgc_pre_grade: true`, `output_display_p3: false` when `HdrMasteringAndScopesEngine` owns ODT, check `kHdrFlagFalseColor` (magenta `{1,0,0.85}` = OOG). **Never mix raw IDs:** `PostProcess.h` has `AgX=0, ACES2=1`; `HdrDisplayAndGrading.h` has `ACES2=0, AgX=1, Khronos=2, None=3`! |
| **NaN / Inf black squares spreading across bloom/TAA** | Compiling Metal with `MTLMathModeFast`, FP16 overflow (`> 65504`), or unsanitized negative/NaN HDR values | Always compile Metal with `-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast` (`MTLMathModeSafe`); sanitize inputs with `select(0, c, isfinite(c))`, clamp FP16 writes `<= 65000.0f` (`60000.0f` in Sky), guard reservoir `!(w > 0) || !isfinite(w)` |
| **`RenderGraph::compile()` fails with `ReadBeforeWrite` / `CyclicDependency`** | Pass reads uninitialized transient handle, pass cycle exists, or pass exceeded inline `SmallList` cap (`reads <= 16, writes <= 8, readWrites <= 8, deps <= 8, waitFences <= 8`) or `SmallCallable` `256 B` capture cap | Write transient before reading; break DAG cycle; split oversized mega-pass or capture state by pointer (`<= 256 B`). Remember: `RenderGraphError` has 8 codes (`InvalidHandle, CyclicDependency, ReadBeforeWrite, DeviceUnavailable, HeapAllocationFailed, TexturePlacementFailed, NotCompiled, InvalidDescriptor`) |

### 5.2 Reserved Metal `[[buffer(N)]]` (0..30) & `[[texture(N)]]` (0..47) Binding Collision Map

Apple Silicon Metal enforces a hard ceiling of **31 buffer slots (`0..30`) per shader stage**, and **texture arrays consume contiguous indices** (e.g., `array<texture2d<float>, 28> [[texture(1)]]` occupies **every slot from `1` through `28`** — binding anything at `[[texture(5)]]` silently collides!).

#### A. Standalone Engine Compute Kernels (Uniforms ALWAYS at `[[buffer(0)]]`)
| Shader File | Highest Buffer Slot | Highest Texture Slot | Special Binding Notes |
| --- | --- | --- | --- |
| `GpuSkinningAndMicroDeform.metal` | `buf 0..8` | — | `buf(8)` = 12-weight CSR `extraInfluences` |
| `NeuralTissueDeformer.metal` | `buf 0..5` | — | `[[threadgroup(0)]]` = `asset.requiredGpuThreadgroupBytes()` |
| `HybridReflections.metal` | **`buf 0..5`** | **`tex 0..7`** | **`buf(5)` = `instance_acceleration_structure`** (HW RT kernel) |
| `GpuVisibility.metal` | **`buf 0..12`** | `tex 0..1` | `buf(11..12)` gated by `function_constant(kEncodeICB)` |
| `ClusterLodDag.metal` | **`buf 0..11`** | `tex 0` (`hiZTex`) | `buf(7,10,11)` atomic counters/args/stats |
| `VoxelIrradiance.metal` | `buf 0..6` | **`tex 0..16`** | `tex 0..15` = 4-key-time `{dawn,noon,dusk,night}Sh{0,X,Y,Z}`, `tex 16` = `skyViewLut` |
| `AaaShadingModels.metal` | `buf 0..3` | `tex 0..6` | `tex 4` = `texLobeParams` (`a = flags/255`), `tex 5..6` = split diffuse/spec |
| `HdrDisplayAndGrading.metal` | `buf 0..5` | `tex 0..1` | `gradeOdtAndScopesKernel` binds LUT + all 3 scope atomics + summary |

#### B. Live Scene Fragment Pipeline Reserved Slots (`Glass.metal` / `StreetRays.metal` / `FrontGlass.metal`)
| Binding Class | Occupied Reserved Slots | Free Slots (Safe for Extension) | Collision Warning |
| --- | --- | --- | --- |
| **Fragment `[[buffer(N)]]`** | `1` (`View`), `2` (`grid`), `3` (`fixtures`), `4` (`lids`), `5` (`LocalShadows`), `6` (`SurfaceMarks`), `7` (`water`), `8` (`fixtureIDs`), `9` (`SurfaceDraw`), `10` (`MediumBank`/`DistrictMedia`), **`12` (`OrraRayDistrict`, FC 8)**, **`13` (`instance_acceleration_structure`, FC 9)**, `14` (`transfer`), `16` (`film`), `17` (`FilmTracks`) | `0`, `11`, `15`, `18..30` | `Glass.metal` compute kernels use `11..18` separately — never reuse fragment encoder bindings on compute encoders! |
| **Fragment `[[texture(N)]]`** | `0` (`depth`), **`1..28`** (`array<texture2d<float>, 28> tex`), `29` (`moonDepth`), `30` (`crown`), `31` (`windowMap`), `32` (`other`), `33` (`nearMoon`), `34` (`nearWindow`), `35` (`indirect`), `36` (`gasMap`), `37` (`tissue`), `38` (`weave`), `39` (`districtCover`), `40` (`stroke`), `42` (`heavens`), `45` (`stockColour`), `46` (`stockRelief`), `47` (`dermalGrain`) | `41`, `43`, `44`, `48+` | **`Particles.metal`/`Field.metal` and the fibre pass bind `gasMap/stroke/districtCover` at `9..11` instead of `36/40/39`** — never mix those encoder tables! |

### 5.3 Concrete Metal & C++ Fixes for NaN Black Tiles, Tone-Mapper Enum Mismatches & RenderGraph Caps

```metal
// 1. Metal Shader NaN/Inf Sanitization Guard (Required Before Bloom / TAA / Histogram / FP16 Writes):
inline float3 sanitizeHdrLinear(float3 c) {
    // Requires compiling with -fmetal-math-mode=safe (MTLMathModeSafe)!
    float3 clean = select(float3(0.0f), c, isfinite(c));
    return clamp(clean, float3(0.0f), float3(65000.0f)); // Never overflow FP16 max (65504)!
}
```

```cpp
// 2. Explicit Tone-Mapper Conversion Between PostProcess.h and HdrDisplayAndGrading.h
//    (NEVER cast raw uint32_t — AgX and ACES 2.0 indices are INVERTED between the two headers!):
#include "Engine/Render/PostProcess/PostProcess.h"
#include "Engine/Color/HdrDisplayAndGrading.h"

inline engine::color::ToneMapperId postToMasteringToneMapper(uint32_t postToneMapperMode) noexcept {
    switch (postToneMapperMode) {
        case engine::render::post::kToneMapperAgX:   return engine::color::kToneMapperAgX;      // 0 -> 1!
        case engine::render::post::kToneMapperACES2: return engine::color::kToneMapperAces2_0;  // 1 -> 0!
        default:                                     return engine::color::kToneMapperAces2_0;
    }
}
```

#### `RenderGraph` Inline Resource Cap & Error Quick-Lookup (`Engine/Render/Graph/RenderGraph.hpp`)

| `RenderGraphError` / Inline Limit | Exact Threshold | Failure Symptom & Fix |
| --- | --- | --- |
| `InvalidHandle` / `InvalidDescriptor` | `0×0` texture or freed handle | Validate dimensions `> 0` and call `createTransientTexture` after `rg.reset()` |
| `CyclicDependency` | Pass A → B → A | Break circular texture read/write using ping-pong history handles (`prev` vs `curr`) |
| `ReadBeforeWrite` | Transient read with no prior writer | Import external persistent textures via `importExternalTexture`, not `createTransientTexture` |
| `HeapAllocationFailed` / `TexturePlacementFailed` | Private `MTLHeap` OOM or unsupported format | Check pixel format supports requested usage; lower transient target resolution |
| Inline `SmallCallable` Capture Cap | **`256 bytes`** | Capture heavy pipeline pointers (`&ctx`) instead of copying structs by value into pass lambdas |
| Inline `PassBuilder` `SmallList` Caps | `reads<=16`, `writes<=8`, `readWrites<=8`, `deps<=8`, `waitFences<=8` | Split oversized uber-pass into focused RenderGraph passes |

---

## 6. Physics, Collision & Ragdoll Instability

### 6.1 Physics & Ragdoll Instability Triage Decision Tree (`flowchart TD`)

```mermaid
flowchart TD
    PERR["Physics Tunneling, Explosion, Stack Jitter, Ragdoll Pretzel, or Desync"] --> KIND{"Primary Failure Mode?"}

    KIND -- "100x Offset or Upward Gravity Explosion!" --> FIX_UNIT["AUDIT UNITS & GRAVITY SIGN: ParallelPhysics/TgsSoftCcd Use cm Pos + m/s Vel; Featherstone & MeshSdfBuoyancy Use Pure SI Metres! Note: MeshSdfBuoyancy gravity_mps2 is POSITIVE (+9.80665), Others Are NEGATIVE (-9.80665)!"]
    KIND -- "High-Speed Projectile/Sword Tunneling" --> TUN{"Linear or Rotational Speed?"}
    TUN -- "Fast Linear (e.g. 200 m/s vs 2 cm Wall)" --> FIX_LIN["Use TgsSoftCcdSolver: enable_ccd=true, ccd_speed_threshold_ratio=0.5, max_toi_substeps=4; Inspect TgsStepStats::{ccdBodiesProcessed, ccdHits}"]
    TUN -- "Fast Spinning Blade (40+ rad/s, Low Linear)" --> FIX_ANG["Use ScrewCcdAndSceneQueries::sweepScrewCcd With ccd_enable_bilateral_angular_bound=true, ccd_max_iterations=128"]

    KIND -- "Heavy Chain / Flail Stretches or Explodes (>= 15:1 Mass Ratio)" --> FIX_FEATH["Move Chain From Maximal-Coord PGS to FeatherstoneArticulationWorld (FP64 ABA/RNEA, rk4, substeps>=4, 0.000000 m Sep @ 1,000:1); Raise default_armature / joint_damping If Ultra-Stiff"]
    KIND -- "Tall Stack Bounces, Drifts, or Never Sleeps" --> FIX_STACK["Use TgsSoftCcdSolver With substeps_per_frame>=4, velocity_iterations=6, relax_iterations>=2 (Cancels Baumgarte Push-Out); Mutate Velocities Only via wakeBody()/applyImpulseNs() So Flood-Wake Fires"]
    KIND -- "Spinning Asymmetric Body Gains Energy (Dzhanibekov)" --> FIX_GYRO["Set enable_gyroscopic=true (TgsSoftCcd gyro_implicit_theta=0.5 midpoint / 1.0 Euler, 4 Newton Iters)"]
    KIND -- "1T != 18T Non-Determinism or Rollback Diverges" --> FIX_DET["Enforce Canonical (min,max) Pairs, Min-Index Union-Find, parallelForDeterministic, -0.0f->+0.0f Hash Canonicalization, & Frozen Topology Across Rollback Windows"]
    KIND -- "Ragdoll Shoulders Jitter or Limbs Pretzel" --> FIX_RAG["Verify ArticulatedRig collisionGroup = rigId+1 (0 on Detach); Enable AnatomicalRagdollConstraints Progressive J-Ligaments (onset 0.78, exp 4.2, damping 14.0) + Non-Adjacent Exclusion Matrix (3 Self-Coll Iters)"]
```

### 6.2 Critical Physics Unit & Gravity-Sign Trap Reference

| Subsystem | Position / Extent Unit | Velocity / Force Unit | Contact Slop Unit | `gravity_mps2` Sign Convention |
| --- | --- | --- | --- | --- |
| `ParallelPhysicsWorld` & `Joints.hpp` | **Centimetres (`cm`)** | SI (`m/s`, `kg`, `N`) | **cm** (`0.05 cm`) | Negative Z (`{0, 0, -9.81f}`) |
| `TgsSoftCcdSolver` | **Centimetres (`cm`)** | SI (`m/s`, `kg`, `N`) | **Metres (`m`)** (`0.0005 m`) | Negative Z (`-9.80665`) |
| `FeatherstoneArticulationWorld` | **Pure SI Metres (`m`)** | SI (`m/s`, `kg`, `N`, `N·m`) | `0.000000 m` exact | Negative Z (`-9.80665`) |
| `MeshSdfBuoyancyCollider` | **Pure SI Metres (`m`)** | SI (`m/s`, `kg`, `N`) | Metres (`m`) | **POSITIVE MAGNITUDE (`+9.80665`)!** |

> **Additional `FeatherstoneArticulationWorld` Gotcha:** `addArticulation(links)` throws `std::invalid_argument` if `parentLocalIndex >= i` (tree must be topologically ordered parent-before-child), if `ArticulationJointType::FloatingBase` is placed on any non-root link (`i > 0`), or if `links.size() > max_links_per_articulation (64)`. CFL-adaptive halving automatically subdivides down to `dt / max(256, max_adaptive_substeps)` (`512`) on non-finite `qdd` or RK4 `stageDefect > 0.5 || maxDq > 0.25`.

### 6.3 Worked Diagnostic Fixes for Tunneling, Flood-Wake Sleeping & Ragdoll Stability

```cpp
#include "Engine/Physics/Rigid/Frontier/TgsSoftCcdSolver.hpp"
#include "Engine/Physics/Collision/Frontier/ScrewCcdAndSceneQueries.hpp"
#include "Engine/Physics/Rigid/Frontier/FeatherstoneArticulation.hpp"

// 1. Stop 200 m/s Projectile Tunneling & Tall-Stack Baumgarte Bounce (TgsSoftCcdSolver):
void configureStableHighSpeedSolver(engine::physics::rigid::frontier::TgsSoftCcdSolverConfig& cfg) {
    cfg.substepsPerFrame        = 4u;       // >= 4 substeps kills tall-stack bounce
    cfg.velocityIterations      = 6u;
    cfg.relaxIterations         = 2u;       // Unbiased Box2D v3 relax cancels Baumgarte push-out!
    cfg.enableCcd               = true;
    cfg.ccdSpeedThresholdRatio  = 0.5f;     // Triggers TOI CCD when v*dt > 0.5 * rMin
    cfg.maxToiSubsteps          = 4u;
    cfg.enableGyroscopic        = true;
    cfg.gyroImplicitTheta       = 0.5f;     // Energy-momentum conserving midpoint (or 1.0 backward Euler)
}

// 2. Always Wake Sleeping Towers Through Official API (Never Mutate Raw Velocity Arrays Directly!):
// BROKEN: bodyVel[idx] = { 0, 0, 5.0f }; // Sleeping tower above stays frozen in mid-air!
// FIXED:  solver.setVelocityMps(bodyId, { 0, 0, 5.0f }); // Flood-wakes touching island on tick 0!

// 3. Validate Featherstone Link Ordering & Convert cm -> SI Metres Before addArticulation():
void addSafeFeatherstoneChain(
    engine::physics::rigid::frontier::FeatherstoneArticulationWorld& world,
    std::span<engine::physics::rigid::frontier::ArticulationLinkDesc> links) {
    assert(links.size() <= 64u);
    for (size_t i = 0; i < links.size(); ++i) {
        if (i > 0) {
            assert(links[i].parentLocalIndex < int32_t(i)); // Strict parent-before-child ordering
            assert(links[i].jointType != engine::physics::rigid::frontier::ArticulationJointType::FloatingBase);
        }
    }
    world.addArticulation(links);
}
```

---

## 7. Persistence Corruption & 18-Probe Replay Desync Bisection

### 7.1 Save Recovery & 18-Probe Replay Desync Triage Decision Tree (`flowchart TD`)

```mermaid
flowchart TD
    PERS["Save Load Failed or Replay Diverged"] --> BRANCH{"Save Journal / Delta Store OR Replay Desync?"}

    BRANCH -- "AtomicSaveJournal Load Error" --> JERR{"Inspect JournalError"}
    JERR -- "FileNotFound" --> FIX_JNF["First Launch (No .sav or .bak Exists) -> Initialize Fresh Profile; Check Slot Regex [A-Za-z0-9_-]{1,240}"]
    JERR -- "HmacMissing / HmacMismatch" --> FIX_JHMAC["Verify 32-Byte Signing Key Matches Commit Key; Only Set allow_legacy_unauthenticated=true When Migrating Pre-HMAC Dev Saves"]
    JERR -- "AllSlotsCorrupted" --> FIX_JALL["Primary .sav AND All .bak0..bak(K-1) Failed CRC32/SHA-256/HMAC! Inspect RecoveryReport::diagnostics Per File; Prompt Cloud Restore or Safe Reset"]
    JERR -- "Recovered From .bak0 (recoveredFromBackup=true)" --> FIX_JBAK["Log RecoveryReport::primaryError (Power Loss / Disk Bit-Rot); Next Healthy commitSlot() Self-Heals Primary Without Overwriting Good Backups"]

    BRANCH -- "StreamingWorldDeltaStore Error" --> DERR{"Inspect DeltaStoreError"}
    DERR -- "CellLimitExceeded (or nullptr Cell)" --> FIX_DCELL["Raise max_cells (Default 4096, Set 0 for Unbounded) via Partial JSON Override"]
    DERR -- "FieldCountExceeded / RecordTooLarge" --> FIX_DREC["Raise max_fields_per_entity (128) or max_entity_record_bytes (65536) in Override"]
    DERR -- "MissingMigrationPath" --> FIX_DMIG["Register Edge(fromV, toV, fn) in SchemaMigrationDag Within max_migration_hops (32)"]
    DERR -- "NonFiniteFloat" --> FIX_DNAN["NaN/Inf Rejected by decodeFiniteF32/Vec3 -> Trace NaN Origin in Physics/Combat Before Recording Delta"]

    BRANCH -- "Deterministic Replay Diverged (1T vs 18T or Build A vs Build B)" --> BISECT["Capture 32 B/Tick SubsystemDigestTrace (Physics/Ai/Combat/Weather/Economy) on Both Runs"]
    BISECT --> RUN_B["Call DesyncBisector::bisectTraces(refTrace, candTrace, maxProbes=32)"]
    RUN_B --> PROBE["Half-Open Binary Search [0, N]: <= ceil(log2(216,001)) = 18 Probes for Full 1-Hour 60 Hz Session!"]
    PROBE --> CULPRIT["Inspect report.firstDivergentTick + report.offendingSubsystem (Lowest Pipeline Order Diff Bit)"]
    CULPRIT --> SCRUB["Call LongReplayArchiveReader::scrubToTick(firstDivergentTick - 1) -> Attach Debugger on Exact Offending Tick!"]
```

### 7.2 `AtomicSaveJournal` Recovery State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> VerifyPrimary : loadWithRecovery(slotName)
    VerifyPrimary --> LoadedPrimary : Magic + HeaderCRC + PayloadCRC + HW SHA-256 + Constant-Time HMAC Pass
    VerifyPrimary --> ScanBackupRing : Primary Missing, Truncated, TrailingBytes, CRC/SHA/HMAC Mismatch

    ScanBackupRing --> LoadedHighestBackup : Valid .bak0..bak(K-1) Found (Selects Highest Verified Generation)
    ScanBackupRing --> ErrorFileNotFound : Zero Files (.sav or .bak*) Existed on Disk
    ScanBackupRing --> ErrorAllSlotsCorrupted : >= 1 File Existed & Every Slot Failed Verification

    LoadedPrimary --> [*] : Return RecoveredSave (recoveredFromBackup = false)
    LoadedHighestBackup --> [*] : Return RecoveredSave (recoveredFromBackup = true + primaryError)
    ErrorFileNotFound --> [*] : Return JournalError::FileNotFound
    ErrorAllSlotsCorrupted --> [*] : Return JournalError::AllSlotsCorrupted + Full SlotDiagnostics
```

### 7.3 Complete Per-Code Persistence Error Reference Across All 4 Headers

#### A. `AtomicSaveJournal.hpp` — `JournalError` (`"ORSJ"` v1, `0x4A53524Fu`, 128 B Header, 20 Codes)
| `JournalError` | Root Cause | Exact Remediation |
| --- | --- | --- |
| `InvalidArgument` | Slot name fails regex `[A-Za-z0-9_-]{1,240}` (contains `/`, `.`, spaces, or empty) | Sanitize slot names strictly to alphanumeric + `_` + `-` |
| `IoOpenFailed` / `IoWriteFailed` / `IoReadFailed` | Save directory unwritable, disk full, or OS read error | Ensure parent directory writable (`create_directories` permissions) and check disk space |
| `IoSyncFailed` / `IoRenameFailed` | `F_FULLFSYNC` / `fsync()` or POSIX atomic `::rename` failed | Inspect APFS mount/volume health; verify `.tmp` and `.sav` reside on the **same filesystem** |
| `FileNotFound` | Neither `<slot>.sav` nor any `.bak*` exists | Expected on fresh install — initialize new player profile |
| `Truncated` / `TrailingBytes` | File shorter than `128 + payloadBytes` or has unexpected extra bytes | `loadWithRecovery()` auto-falls back to `.bak0..K-1` |
| `InvalidMagic` / `UnsupportedFormatVersion` / `InvalidHeader` | Non-`"ORSJ"` file, version != `1`, or `headerBytes != 128` | Reject corrupt/foreign file; recover from backup ring |
| `HeaderCrcMismatch` / `PayloadCrcMismatch` / `Sha256Mismatch` | Bit-rot or partial write corrupted header `[0..60)` or payload | `loadWithRecovery()` promotes newest verified `.bak` generation |
| `HmacMissing` / `HmacMismatch` | Missing HMAC flag/key when `require_hmac_verification: true`, or tampered file / wrong signing key | Verify 32-byte key consistency across builds; set `allow_legacy_unauthenticated: true` only for dev migration |
| `PayloadTooLarge` | Payload exceeds `max_payload_bytes` (default `64 MiB`) | Compress via `StreamingWorldDeltaStore` LZ4/LZFSE or raise `max_payload_bytes` override |
| `AllSlotsCorrupted` | At least one save/backup existed and **all** failed verification | Inspect `RecoveryReport::diagnostics` per file; trigger cloud backup restore or clean reset |

#### B. `LongReplayDesyncBisector.hpp` — `ReplayArchiveError` (`"ORLR"` v1, `0x524C524Fu`, 64 B Header, 20 Codes)
| `ReplayArchiveError` | Root Cause | Exact Remediation |
| --- | --- | --- |
| `InvalidArgument` / `Truncated` / `TrailingBytes` / `InvalidMagic` / `UnsupportedFormatVersion` | Malformed or version-mismatched `"ORLR"` archive | Re-record replay on matching engine build (`buildHash_` mismatch check) |
| `HeaderCrcMismatch` / `ChunkCrcMismatch` / `KeyframeCrcMismatch` | Corrupted header, planarized input chunk, or compressed keyframe | Archive corrupted on disk/transfer; re-fetch original artifact |
| `CompressionFailed` / `DecompressionFailed` / `InvalidVarint` | LZFSE/LZ4 failure or truncated varint delta stream | Verify `compression_codec` (`"lz4"` / `"lzfse"` / `"none"`) and buffer bounds |
| `TickOutOfBounds` / `NoKeyframeAvailable` | `targetTick >= totalTicks` or no keyframe exists at `kf.tick <= targetTick` | Always record an initial tick-0 keyframe (`keyframe_interval_ticks: 3600`) |
| `RestoreFailed` / `DigestMismatch` | `restoreFn` returned `false` or post-restore digest != `kf.stateDigest` | Fix serializer/deserializer mismatch before blaming gameplay logic |
| `KeyframeTooLarge` | Uncompressed keyframe `> max_keyframe_uncompressed_bytes` (`65,536 B`) | Shrink keyframe state or raise `max_keyframe_uncompressed_bytes` via override |
| `EmptyTrace` / `TraceLengthMismatch` / `ProbeBudgetExceeded` | Empty trace, unequal reference/candidate tick counts, or `maxProbes < ceil(log2(N + 1))` | Ensure identical tick spans and keep `bisector_max_probes >= 32` |

#### C. `StreamingWorldDeltaStore.hpp` — `DeltaStoreError` (`"OWDS"` v1, `0x5344574Fu`, 64 B Header, 20 Codes)
| `DeltaStoreError` | Root Cause | Exact Remediation |
| --- | --- | --- |
| `InvalidArgument` / `Truncated` / `TrailingBytes` / `InvalidMagic` / `UnsupportedFormatVersion` | Corrupt or non-`"OWDS"` archive | Verify `AtomicSaveJournal` outer envelope before passing payload to `quickLoadArchive` |
| `HeaderCrcMismatch` / `CellCrcMismatch` / `DecompressedCrcMismatch` / `CompressionFailed` / `DecompressionFailed` / `InvalidVarint` | Corrupted cell directory or compressed cell stream | Recover from `.bak0` via `AtomicSaveJournal::loadWithRecovery` |
| `NonFiniteFloat` | `decodeFiniteF32` / `decodeFiniteVec3` caught `NaN` or `Inf` in delta field | Sanitize simulation state (`std::isfinite`) before `recordFieldDelta()` |
| `WireTypeMismatch` | Existing `fieldId` decoded under incompatible `FieldWireType` | Never reuse retired `fieldId` numbers with a different wire type — allocate a new ID! |
| `FieldCountExceeded` / `RecordTooLarge` / `CellLimitExceeded` | Exceeded `max_fields_per_entity (128)`, `max_entity_record_bytes (65536)`, or `max_cells (4096)` | Lift limits (or set `max_cells: 0` unbounded) via `streaming_world_delta_store_config.json` override |
| `MissingMigrationPath` / `MigrationFailed` | No BFS path in `SchemaMigrationDag` within `max_migration_hops (32)` or edge returned error | Register missing `fromV -> toV` migration edge; test forward/backward round-trip |
| `JournalCommitFailed` | Underlying `AtomicSaveJournal::commitSlot` failed during `beginAsyncAutoSave` | Inspect disk space/permissions/HMAC key on the owning `AtomicSaveJournal` |

#### D. `SaveReplaySystem.hpp` — `SaveError` (`"ORSV"`, `0x5653524Fu`, 64 B Header, 16 Codes)
| `SaveError` | Root Cause | Exact Remediation |
| --- | --- | --- |
| `Truncated` / `InvalidMagic` / `InvalidHeader` / `ChecksumMismatch` / `ChunkChecksumMismatch` / `CorruptChunk` | Corrupt chunked archive (`WRLD`/`ENTD`/`DEST`/`RPLY`) | Verify outer container integrity and CRC32 |
| `UnsupportedVersion` / `MissingMigrator` / `MigrationFailed` | Missing version step in `SchemaMigrationRegistry` | Register migrator chain up to `archive_schema_version` |
| `NonFiniteFloat` / `BufferOverflow` | `NaN`/`Inf` float or keyframe `> max_keyframe_bytes (4096)` | Sanitize floats or raise `max_keyframe_bytes` override |
| `ReplayTickOutOfBounds` / `NoKeyframeAvailable` / `DigestMismatch` / `RestoreFailed` | Requested tick wrapped past `input_ring_capacity_pow2 (4096)` or scrub non-determinism | Increase ring power-of-two capacity or audit non-deterministic state mutation |

### 7.4 How the 18-Probe `DesyncBisector` Math Works (Even When Divergence Re-Converges!)

Each tick stores a 32-byte `TickSubsystemDigest` containing 5 per-subsystem CRC32s (`Physics=0`, `Ai=1`, `Combat=2`, `Weather=3`, `Economy=4`) PLUS a **monotonic 64-bit `cumulativeDigest`** hashing `[0..tick]`. Because `cumulativeDigest` accumulates history monotonically, even a single-bit physics divergence on tick `143,812` that happens to re-converge by tick `143,850` stays divergent for every tick `>= 143,812`. Binary searching half-open `[0, N]` resolves all `N + 1` outcomes (`0..N-1` or `N` = identical) in at most `ceil(log2(N + 1))` probes:
- For **1 hour @ 60 Hz (`N = 216,000` ticks):** `2^17 = 131,072 < 216,001 <= 262,144 = 2^18` → **guaranteed `<= 18` probes!**
- `ProbeBudgetExceeded` only triggers if a caller passes `maxProbes < ceil(log2(N + 1))` (default `bisector_max_probes: 32` handles up to 4 billion ticks!).

### 7.5 Worked 18-Probe `DesyncBisector` Walkthrough & `AtomicSaveJournal` Recovery Diagnostics

Below is a real binary-search convergence trace narrowing a single-bit floating-point desync inside a **1-hour (`216,000`-tick @ 60 Hz)** replay to **exact tick `143,812`** in **18 probes** (`lo = 0`, `hi = 216,000`):

| Probe # | `lo` | `hi` | `mid = lo + ((hi - lo) >> 1)` | `cumulativeDigest` Match? | Next Interval `[lo, hi)` |
| ---: | ---: | ---: | ---: | :---: | --- |
| 1 | 0 | 216,000 | 108,000 | **MATCH** | `[108001, 216000)` |
| 2 | 108,001 | 216,000 | 162,000 | **DIFF** | `[108001, 162000)` |
| 3 | 108,001 | 162,000 | 135,000 | **MATCH** | `[135001, 162000)` |
| 4 | 135,001 | 162,000 | 148,500 | **DIFF** | `[135001, 148500)` |
| 5 | 135,001 | 148,500 | 141,750 | **MATCH** | `[141751, 148500)` |
| 6 | 141,751 | 148,500 | 145,125 | **DIFF** | `[141751, 145125)` |
| ... | ... | ... | ... | ... | *(halves remaining 3,374 ticks across 12 more probes)* |
| 17 | 143,811 | 143,813 | 143,812 | **DIFF** | `[143811, 143812)` |
| 18 | 143,811 | 143,812 | 143,811 | **MATCH** | `lo == hi == 143,812` → **EXACT CULPRIT FOUND!** |

```cpp
#include "Engine/Persistence/Frontier/AtomicSaveJournal.hpp"
#include "Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp"
#include <cstdio>

using namespace engine::persistence::frontier;

void diagnoseSaveCorruptionAndReplayDesync(
    AtomicSaveJournal& journal,
    std::string_view slotName,
    const SubsystemDigestTrace& refTrace,
    const SubsystemDigestTrace& candTrace) {

    // 1. Diagnose AtomicSaveJournal recovery across .sav + .bak0..bak(K-1):
    auto loadRes = journal.loadWithRecovery(slotName);
    if (!loadRes) {
        if (loadRes.error() == JournalError::AllSlotsCorrupted) {
            std::fprintf(stderr, "CRITICAL: Primary and all backups corrupted for slot '%.*s'\n",
                         int(slotName.size()), slotName.data());
        } else if (loadRes.error() == JournalError::HmacMismatch ||
                   loadRes.error() == JournalError::HmacMissing) {
            std::fprintf(stderr, "AUTH ERROR: HMAC key mismatch or unsigned legacy save!\n");
        }
    } else if (loadRes.value().report.recoveredFromBackup) {
        const auto& rep = loadRes.value().report;
        std::fprintf(stderr, "WARN: Primary failed (%u); recovered generation %llu from .bak%u!\n",
                     unsigned(rep.primaryError),
                     static_cast<unsigned long long>(loadRes.value().manifest.generation),
                     rep.backupIndex);
    }

    // 2. Pinpoint exact first divergent tick & offending subsystem in <= 18 probes:
    auto bisectRes = DesyncBisector::bisectTraces(refTrace, candTrace, /*maxProbes=*/32u);
    if (bisectRes && bisectRes.value().diverged) {
        const auto& r = bisectRes.value();
        std::fprintf(stderr,
            "DESYNC at tick %u in %u probes (%.2f us): subsystem=%u expectedCrc=0x%08x actualCrc=0x%08x mask=0x%02x\n",
            r.firstDivergentTick, r.probeCount, r.bisectUs,
            unsigned(r.offendingSubsystem), r.expectedSubsystemCrc, r.actualSubsystemCrc,
            unsigned(r.divergentSubsystemMask));
    }
}
```

---

## 8. macOS Serialization (`serial-unreal.py`), Mirror/Boundary (`check-config-mirror.py`) & Shader (`check-nell-shaders-mac.sh`) Gates

### 8.1 `Tools/serial-unreal.py` — Shared Mac Build & GPU Lock

Never launch concurrent heavy Unreal or Metal benchmark jobs on macOS. Wrap every build, capture, and test run with `Tools/serial-unreal.py`:

```sh
# Standard serialized invocation (holds exclusive flock across os.execvp):
Tools/orra lock -- <command> [args...]

# Enforce minimum free RAM before starting heavy captures/builds (parses /usr/bin/vm_stat):
ORRA_FREE_GIB=12 Tools/orra lock -- bash Tools/check-nell-shaders-mac.sh
```

| Failure Message | Exact Mechanism | Resolution |
| --- | --- | --- |
| `Waiting for the current project job to finish.` *(stderr)* | A job that arrived earlier is still waiting, every shared place is taken, or a job of the other class holds `AliceSlop/Saved/UnrealJob.lock` (exclusive `LOCK_EX`, shared `LOCK_SH`) | Wait cleanly. `Tools/orra lock -- --status` lists who runs and who waits, in order. The kernel releases every lock even after a crash (never delete the lock file or `UnrealJob.queue`) |
| `Project job not started. A shared job cannot start an exclusive one.` | A job admitted with `--class shared` asked for `--class exclusive` inside itself, which would need the lock other shared jobs hold | Start the outer job as exclusive when any step draws, records, opens the game or measures |
| `Project job not started. --class takes shared or exclusive.` / `Unknown option` / `ORRA_SHARED_JOBS must be …` | The launcher's own arguments or the limit on shared jobs are not valid | Options come before the command. `ORRA_SHARED_JOBS` is a whole number of at least 1 (default 3) |
| `Project job not started. Already running: UnrealEditor` | `/bin/ps -Ac -o comm=` detected `UnrealEditor`, `UnrealEditor-Cmd`, or `UnrealBuildTool` | **Never kill the user's open editor unless explicitly authorized**; report the block or run after the user closes it |
| `Project job not started. Need <N> GiB free.` | `ORRA_FREE_GIB` check via `/usr/bin/vm_stat` (`Pages free`) below threshold | Free memory pressure / close idle apps, or wait for prior swap drain |
| `RuntimeError: Lost the shared project lock` | Nested child inherited `ORRA_JOB_FD`, but `os.path.samestat(fstat(fd), lock.stat())` mismatched | Do not unlink/recreate `AliceSlop/Saved/UnrealJob.lock` while a parent lock holder is active |

### 8.2 `Tools/check-config-mirror.py` — All 8 Violation Rule Codes & Exact Fixes

Run in CI and before every commit:
```sh
Tools/orra mirror --include-tests
# Optional flags: --root <path>, --audit-constants, --path <subpath>, --top <N>, --json, --audit-only
```
*(Exit codes: `0` = pass or `--audit-only`, `1` = violations found, `2` = `--root` missing. Current repo baseline: `checked=195 (Engine=157, Game=38), violations=0 | scanned=1161 (Engine=277), 0 violations`.)*

| Violation Code | Trigger | Exact Fix |
| --- | --- | --- |
| `mirror-naming` | Config filename not `<snake_name>_config.<ext>` or prefix not `snake_case` | Rename file to exact `snake_case` matching its module stem |
| `mirror-json` | Strict RFC 8259 failure, duplicate key, `NaN`/`Infinity`, or non-object root | Clean JSON syntax and remove duplicate keys / non-finite tokens |
| `mirror-orphan-dir` | `<Domain>/Config/<subpath>` has no matching `<Domain>/<subpath>` directory | Delete/move orphan config folder or add the owning module directory |
| `mirror-orphan-file` | `<name>_config.json` matches no C++/Metal/Python stem or directory name | Rename config to match module stem (e.g., `LightStudio.hpp` ↔ `light_studio_config.json`) |
| `hands-off-missing` | One of the 7 collaborator hands-off files missing (`Lighting/FrontGlass.{hpp,metal}`, `Lighting/Pupil.h`, `Resources/CoverGlass.json`, `Resources/Generated/CoverGlass.{hpp,orr}`, `Environment/Coursing.h`) | Restore the hands-off file unmodified at its exact path |
| `no-parent-include` | `#include` contains `../` | Rewrite root-relative to `-IOrraMetal` (e.g., `"Engine/Core/Config.hpp"`) |
| `engine-includes-game` | File under `Engine/` includes `Game/...` | Invert dependency via config/interface/EventBus; `Engine/` must stay 100% game-agnostic |
| `engine-game-symbol` | File under `Engine/` references one of the 19 `GAME_ONLY_SYMBOLS` (`Nell`, `SaintOrra`, `BellStreet`, `Ashmouth`, `BellWidow`, `Clatterking`, `Applause`, `Mourner`, `Mourners`, `Procession`, `KilnMaw`, `LostFerry`, `BrokenPillar`, `StormRook`, `NightAssize`, `BrownRat`, `RockDove`, `OrraEncounter`, `FOrraSim`) | Replace with generic engine terminology or move code into `OrraMetal/Game/` |

### 8.3 `Tools/check-nell-shaders-mac.sh` — 7 Native Metal Look-Dev Gates

Invoke with `bash Tools/check-nell-shaders-mac.sh` (override Blender path via `BLENDER=/path/to/Blender`; runs headless `-t 1 -b --python-exit-code 1`):
1. `Art/nell_dermis.py -- --verify-freckles` (numerical freckle check)
2. `Art/Nell-Eye-Optics.blend` + `Tools/check-nell-eye-optics.py`
3. `Art/Nell-Skin-Optics.blend` + `Tools/check-nell-skin-optics.py`
4. `Art/Nell-Loom-Optics.blend` + `Art/nell_loom.py -- --check`
5. `Art/Nell-Night-Listening.blend --disable-autoexec` + `Art/nell_fibre_optics.py` + `Art/nell_weave.py -- --check`
6. `Tools/check-nell-metal.py -- --cycles-device METAL`:
   - `RuntimeError('Rebuild the stale weave/fibre/optics before checking Metal')` → regenerate shader outputs from the Python graph generators.
   - Runs a negative control proving `reject_osl()` catches even a **muted nested `ShaderNodeScript`**, then verifies actual Metal Cycles FP32 pixel parity against analytical graph evaluation.
7. Loops over all `Art/Nell-Night*.blend` calling `nell_metal.metal(bpy.context.scene)`:
   - `ValueError('OSL ShaderNodeScript is unsupported...')` / `Cannot verify empty group` → replace OSL or empty group with native Blender shader nodes.
   - `RuntimeError('Nell Night requires a Metal device...')` / `requires native Cycles shading on Metal` → enable Metal GPU in Cycles preferences and keep `scene.cycles.shading_system = False`, `device = 'GPU'` (never CPU fallback).

---

## 9. Verified Cross-Document & Header-vs-Config Errata Reference

When auditing or writing tools against OrraMetal, watch for these **disk-verified discrepancies** between older top-level docs/comments and the live C++20/JSON implementation (always treat the live headers and mirrored `*_config.json` files as ground truth!):

| # | Source Location | Stale Doc / Comment Value | Actual Live Code / Disk Truth |
| ---: | --- | --- | --- |
| 1 | `OrraMetal/ARCHITECTURE.md` | Lists `107` Engine files, `48` Engine configs, `22/22` Engine suites, 5 Core configs | Live disk has **`277`** Engine code files (`281` w/ `.py`), **`157`** Engine configs (`38` Game configs), **`51`** Engine-only test files, and **`9`** configs in `Engine/Config/Core/` |
| 2 | `Engine/Docs/StreamingEngine.md` | Lists `StreamError::CoreMountFailed`, 4-arg `addCoreFile(uuid, ...)`, 2-arg `openBinaryArchive(path, true)`, callback on `prewarmBatchComputeAsync`, `bool loaded` on `AssetResidentEvent` | Live `AssetBundlePack.hpp` / `ShaderPipelineStreamer.hpp` / `ResourceStreamEngine.hpp`: **`InvalidCoreFile`** (+ `MissingDependency`), `addCoreFile(coreBlob, compression, fileDeps, userTag)`, 1-arg `openBinaryArchive(path)`, `prewarmBatchComputeAsync(descs, requireHit, preferMtl4)`, `AssetResidentEvent{uint32_t kind, uint32_t packIndex}` |
| 3 | `Engine/Docs/LightingAndLightStudio.md:265` & `ColorAndSpectralMastering.md:82` | Cite `sky_raymarch_steps: 32` and `gpu_polish_iters: 3` as JSON defaults | Disk JSON files set **`sky_raymarch_steps: 24`** (`physical_sky_atmosphere_config.json`) and **`gpu_polish_iters: 10`** (`spectral_engine_config.json`) |
| 4 | `Engine/Docs/CinematicSequencer.md:174` | Passes `/*customLayerSlot=*/0u` to `SequencePlayer::applyToCameraDirector` | Slot `0` is built-in `FollowSpringArm`! Must allocate a custom slot (`4..15`) via `camDirector.addCustomLayer(...)` |
| 5 | `PostProcess.h` vs. `HdrDisplayAndGrading.h` | Both define AgX / ACES 2.0 constants | **Inverted IDs:** `PostProcess.h` (`AgX=0, ACES2=1`) vs. `HdrDisplayAndGrading.h` (`ACES2=0, AgX=1, Khronos=2, None=3`) |
| 6 | `Tools/validate-cooked-assets.py` vs. `AssetValidator.hpp` canary suites *(Docstring Drift Resolved)* | Older docs/comments cited `"11-canary"` or `"12-canary"` | Docstring & code are synchronized: Python CLI runs **18** active canaries (`1, 1b, 2..17`, `18/18 PASS`); C++ `AssetValidator::runOmissionCanarySuite` runs **11** active canaries (`11/11 PASS`, adding `shrink_meshlet_bounding_sphere` for **19 unique checks** combined while verifying cycle/OOB/empty-skeleton/NaN rules directly inside `validatePackage`/`validateCookedBundle`) |
| 7 | `Engine/Config/Core/engine_config.json` vs. `system_scheduler_config.json` | `engine_config.json` has `animation_ik_hz: 60` | `system_scheduler_config.json` defaults `animation_ik_hz: 120` — align both in your project override! |
| 8 | Header struct size comments (`HybridReflections.h`, `AaaShadingModels.h`, `GtaoAndTemporalVisuals.h`, `NeuralRadianceCache.h`, `PhysicalLens.hpp`) | Comments cite `416 B`, `272 B`, `432 B`, `32 B`, `32 B` / `64 B` | Live `static_assert` sizes are **`464 B`**, **`208 B`**, **`384 B`**, **`48 B`**, **`28 B`** (`SensorGate`), **`60 B`** (`AutofocusPuller`) |
| 9 | `Engine/Docs/RenderingAndVisuals.md` §6.3 & §9 | Labels decimal MB (`10^6`) values as `MiB` (e.g., `8.3 MiB`, `4.72 MiB`) | Exact binary MiB (`2^20`) values are `7.91 MiB` (`1920×1080×4 B`) and `4.50 MiB` (`128×72×64×8 B`) |
| 10 | `Engine/Render/Graph/RenderGraph.hpp` | `RenderGraphConfig` table documented as live runtime toggles | `RenderGraph` parses `RenderGraphConfig::fromConfig` but does not currently read a `RenderGraphConfig` member inside `compile()` |
| 11 | `Engine/Docs/README.md` | Lists `"All 26 Guides"` | `Engine/Docs/` now includes 26 top-level guides + 5 deep-dive sub-guides (`Core/`, `Materials/`, `Physics/`, `Streaming/`) + these **6 `Cookbooks/`** |

---

## 10. Quick-Reference Studio Build, Static Analysis & Diagnostic Command Matrix

Keep this command sheet handy whenever diagnosing compiler, shader, config, memory, or determinism failures locally or in CI (always run heavy builds/GPU binaries serially via `Tools/orra lock` on macOS!):

```sh
# 1. Config mirroring & Engine/Game isolation boundary check:
Tools/orra mirror --include-tests

# 2. Run pre-flight C++/MSL/JSON/Markdown/config-drift linter across Engine/Combat:
Tools/orra lint --config-drift OrraMetal/Engine/Combat

# 3. Validate cooked bundle + all 18 omission canaries:
Tools/orra validate --input Saved/OrraExports/hero.orck --run-canaries --json

# 4. Verify native Metal shaders & zero-OSL compliance across all Night look-dev scenes:
Tools/orra lock -- bash Tools/check-nell-shaders-mac.sh

# 5. Run Clang Static Analyzer & strict -Wall -Wextra -Werror build serially:
Tools/orra lock -- make -C OrraMetal analyze

# 6. Verify Metal shader compilation with strict safe math & -Werror:
xcrun -sdk macosx metal -std=metal3.1 -fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror \
  -I OrraMetal -c OrraMetal/Engine/Render/Visuals/AaaShadingModels.metal -o /tmp/aaa_check.air

# 7. Run Engine-wide 19-subsystem >= 10x Memory Audit serially (requiring >= 8 GiB free RAM):
ORRA_FREE_GIB=8 Tools/orra lock -- ./Saved/OrraMetal/EngineMemoryAuditTest

# 8. Inspect active macOS processes or lock contention before launching heavy jobs:
/bin/ps -Ac -o pid,comm | grep -E "UnrealEditor|UnrealBuildTool|Blender|Orra" || true
```

### 10.1 Metal Compiler `-Werror` & C++20 Strictness Fast Fixes

| Compiler / Static Analyzer Diagnostic | Root Cause | Immediate Fix |
| --- | --- | --- |
| `metal: error: use of undeclared identifier 'simd_float3'` inside shared `.h` | Shared C++/Metal header missing `#ifdef __METAL_VERSION__` alias block | Guard MSL vs C++ vector aliases cleanly using `#ifdef __METAL_VERSION__` (`using vec3 = float3;` vs `simd_float3`) |
| `metal: error: buffer index 31 exceeds maximum (30)` | Stage exceeded Apple Silicon's 31-buffer limit (`0..30`) | Pack scalar/small uniform tables into one `constant Uniforms& [[buffer(0)]]` struct or Metal Argument Buffer |
| `metal: error: threadgroup memory exceeds 32768 bytes` | Compute kernel SRAM tile (`[[threadgroup(0)]]`) exceeds Apple Silicon 32 KiB limit | Keep tiled SRAM allocations `<= 24 KiB` (e.g., `6 KiB` VDB RB-SOR, `7 KiB` APIC RB-SOR, `21.5 KiB` Dual-Contouring) |
| `error: static_assert failed: sizeof(Foo) == N` | Added a field to a shared CPU/GPU ABI struct without updating padding or both sides | Maintain explicit `alignas(16)` / `float pad` alignment and keep C++ `static_assert` identical to MSL struct layout |
| `clang++: warning: unused parameter` promoted to error (`-Werror`) | Stub/platform-conditional argument unused | Mark `(void)param;` or `[[maybe_unused]]` |

### 10.2 Deterministic Cross-Thread (`1T == 18T`) Debug Checklist

If `DesyncBisector::bisectTraces` flags a tick where `1T` and `18T` diverge, inspect these six culprits in order:
1. **Unordered Float Reduction:** Search the offending subsystem for `std::atomic` or mutex-protected `sum += val;` inside `parallelForDeterministic` — replace with fixed-slot writes followed by a sequential index-order reduction.
2. **Hash-Map Iteration Order:** Never iterate an unordered map (`std::unordered_map` or `FlatHashMap`) to drive physics/AI/serialization order without first sorting keys canonically (as `StreamingWorldDeltaStore::encodeCellPageBody` sorts by 128-bit UUID and `WorldCellCoord`).
3. **Signed Zero (`-0.0f` vs `+0.0f`) in CRC/FNV Digests:** Canonicalize `(x == 0.0f) ? 0.0f : x` before hashing floats into `TickSubsystemDigest`.
4. **Wall-Clock Leakage:** Confirm no hot path reads `std::chrono::steady_clock::now()` or `mach_absolute_time()` for gameplay decisions — use `TickClockView::simTimeNs` / `dtSeconds` exclusively.
5. **Unseeded or Thread-Local RNG:** Derive per-entity/per-root seeds strictly from `(worldSeed ^ simTimeNs ^ entityIndex)` — never `std::random_device` or shared mutable RNG state across workers.
6. **Non-Deterministic Pair/Island Order:** Verify broadphase pairs sort canonically `(minId, maxId)` and Union-Find always attaches larger body index to smaller body index.

---

## 11. End-to-End Studio Incident Casebook (12 Real Failure Postmortems & Verified Fixes)

Each incident below maps a real multi-system symptom directly to its root cause in OrraMetal code, its exact verification command, and its copy-pasteable fix.

### Incident 1: Partial Material Override Silently Wiped All 73 Default Materials
- **Symptom:** After adding a custom material in `Overrides/Materials/material_traits_config.json`, wood, stone, steel, and textile lookups return missing-material errors across the entire game.
- **Root Cause:** `Config.hpp`'s JSON patch merger deep-merges **objects** key-by-key, but **JSON arrays ALWAYS replace, never concatenate**. Putting `"matter": [{...}]` in an overlay overwrote all 18 base matter entries (and similarly for `fabric_stocks`, `textiles`, `deposits`, `liquids`).
- **Fix:** Override only scalar/object settings (`"registry": {"initial_material_capacity": 4096, "max_materials": 0}`) in the JSON overlay, and register additive runtime custom materials via `MaterialLibrary::registerCustomMaterial(...)`.

### Incident 2: Night Metal Look-Dev CI Fails Even After Deleting Visible OSL Nodes
- **Symptom:** `bash Tools/check-nell-shaders-mac.sh` aborts with `ValueError: OSL ShaderNodeScript is unsupported in CoatMat / WeaveGroup / SubNoise / Script` or `Cannot verify empty group in ...` even though the artist muted the old OSL node inside a sub-group.
- **Root Cause:** `Art/nell_shader_math.py::reject_osl(tree)` intentionally walks every nested `ShaderNodeGroup` (and rejects empty unverified groups) **including muted `ShaderNodeScript` nodes**, so no hidden CPU-OSL path can accidentally reactivate.
- **Fix:** Delete the muted `ShaderNodeScript` node completely, replace with native Blender shader nodes (`ShaderNodeTexNoise`/`Wave`/`LayerWeight`), remove or populate any empty `ShaderNodeGroup`, and re-run `Tools/orra lock -- bash Tools/check-nell-shaders-mac.sh`.

### Incident 3: 400-Bone Hero Character Fails Export With `SkinInfluenceOverflow (206)` & Missing LOD Hitboxes
- **Symptom:** Blender export or `validate-cooked-assets.py` fails with `SkinInfluenceOverflow`, or `ColliderFitter` drops hitboxes on high-index facial/skirt bones (`boneId > 255`).
- **Root Cause:** Default `max_bone_influences` is `8` across `asset_validator_config.json`, `mesh_processor_config.json`, and `gpu_skinning_and_micro_deform_config.json`; lifting only one of the three causes downstream truncation or validation failure.
- **Fix:** Drop partial overrides setting `"max_bone_influences": 12` in **all three** config files under `ORRA_CONFIG_OVERRIDES`, pass `--max-influences 12` (or `--config`) to the DCC bridge & validator, and verify `QuantizedSkinnedVertex::totalQuantizedWeight(extraPool) == 65535u`.

### Incident 4: macOS 15+ Random GPU Page Faults on Streamed High-Mip Textures
- **Symptom:** Textures render cleanly on unit tests, then randomly turn black or trigger Metal command-buffer GPU page faults in full scene rendering on macOS 15+.
- **Root Cause:** `TextureStreamPool::initialize()` populates and commits an `MTLResidencySet` covering `tailHeap`, `highMipHeap`, and feedback buffers, but **Metal requires the residency set to be attached to the active `MTLCommandQueue` or `MTLCommandBuffer`**.
- **Fix:** Call `texPool.attachResidencySetToQueue(commandQueue)` once at engine init (or `texPool.useResidencySetOnCommandBuffer(cmdBuf)` per frame).

### Incident 5: Zero-Allocation Unit Test Fails Inside Metal Render Loop With Spurious `operator new`
- **Symptom:** Adding a global `operator new` counter around the full frame loop reports dozens of allocations even when all engine C++ subsystems allocate `0` bytes.
- **Root Cause:** Apple's `AGXMetal` driver internally calls global `operator new` inside `[queue commandBuffer]`, `[cmd computeCommandEncoder]`, and `[enc setBuffer:]` (`ClusterLodDagTest.mm:984`).
- **Fix:** Scope CPU zero-allocation counters strictly around C++ simulation/culling/audio/rigging calls, and verify GPU steady-state zero-allocations via `[device currentAllocatedSize]` staying constant across frames.

### Incident 6: M5 Max `.orgt` / Blit Streaming Benchmark Reports 3×–4× Below Expected GB/s
- **Symptom:** Standalone Metal streaming benchmark measures `~12–25 GB/s` on warm UMA buffers instead of `> 98 GB/s`.
- **Root Cause:** On Apple Silicon M5 Max, `MTLBlitCommandEncoder` alone does **not** ramp the 40-core GPU out of its `389 MHz` deep-idle sleep state (`StreamingGpuDirectBench.mm:720-723`).
- **Fix:** Dispatch a brief scratch compute shader warmup pass (`65,536` threads) immediately before starting the benchmark timer, and warm 1 dummy PSO when benchmarking Metal 4 `MTL4Compiler` to exclude one-time XPC daemon boot.

### Incident 7: `RadianceCascades` Fails Startup With `RangeViolation` After Resizing Probe Grid to `100×100`
- **Symptom:** Changing `probe_grid_x` / `probe_grid_y` from `128` to `100` with `num_cascades: 5` throws `ConfigErrorCode::RangeViolation`.
- **Root Cause:** Cascade reduction halves spatial resolution per level (`W_c = W_0 >> c`), so both `probe_grid_x` and `probe_grid_y` **must be divisible by `2^(num_cascades - 1)`** (`16` for 5 cascades; `100 % 16 != 0`).
- **Fix:** Pick grid dimensions divisible by `2^(num_cascades - 1)` — e.g., `64` (`4` or `5` cascades), `96` (`5` cascades), `128` (`5` cascades), or `256` (`5` or `6` cascades).

### Incident 8: Selecting `AgX` in `PostProcess` Silently Produces `ACES 2.0` Inside `HdrDisplayAndGrading`
- **Symptom:** Toggling tone mappers via shared UI dropdown integer `0` renders `AgX` on `PostProcessPipeline` but `ACES 2.0` on `HdrMasteringAndScopesEngine`, or produces double-saturated Display P3 colors.
- **Root Cause:** `PostProcess.h` defines `kToneMapperAgX = 0, kToneMapperACES2 = 1`, whereas `HdrDisplayAndGrading.h` defines **`kToneMapperAces2_0 = 0, kToneMapperAgX = 1, kToneMapperKhronosPbrNeutral = 2, kToneMapperNone = 3`**! Additionally, leaving `FilmStockState::outputDisplayP3 = 1` before `HdrMasteringAndScopesEngine` applies P3 conversion twice.
- **Fix:** Use explicit enum translation (`postToMasteringToneMapper`, §5.3) and always keep `output_display_p3: false` whenever `HdrMasteringAndScopesEngine` owns the final ODT.

### Incident 9: Playing a Cutscene Permanently Hijacks or Corrupts Gameplay `FollowSpringArm` Camera
- **Symptom:** After a cutscene ends, the player's follow camera stays frozen at the cutscene's last angle or snaps violently.
- **Root Cause:** Passing `customLayerSlot = 0u` to `SequencePlayer::applyToCameraDirector` overwrites built-in slot `0` (`FollowSpringArm`), because built-in slots are `0..3` (`FollowSpringArm`, `CombatLockOn`, `AimOverShoulder`, `CinematicRail`).
- **Fix:** Allocate a dedicated custom slot (`4..15`) via `const uint32_t slot = camDirector.addCustomLayer(110, BlendTransitionMode::CriticallyDampedSpring, 11.0f);` and pass `slot` into `applyToCameraDirector`.

### Incident 10: Buoyant Ship Rockets Into the Sky While Featherstone Crane Explodes 100× Oversized
- **Symptom:** A floating boat accelerates upward uncontrollably (`+9.81 m/s²`), and an attached crane chain stretches across the harbor.
- **Root Cause:** Two boundary traps hit simultaneously: (1) `MeshSdfBuoyancyCollider` takes **positive** `gravity_mps2: +9.80665` magnitude (passing `-9.80665` flips buoyancy!), whereas `FeatherstoneArticulation` and `TgsSoftCcdSolver` take **negative** `-9.80665`; (2) `FeatherstoneArticulationWorld` operates in **pure SI metres**, while `ParallelPhysicsWorld` uses **centimetres** for positions!
- **Fix:** Convert `cm * 0.01f` at the `FeatherstoneArticulationWorld` / `MeshSdfBuoyancyCollider` boundary and verify gravity sign against §6.2.

### Incident 11: `AtomicSaveJournal::loadWithRecovery` Returns `HmacMismatch` After Deploying a Build
- **Symptom:** Valid local saves fail to load with `JournalError::HmacMismatch` or `HmacMissing` after switching branches or test harnesses.
- **Root Cause:** `atomic_save_journal_config.json` enforces `require_hmac_verification: true` and `allow_legacy_unauthenticated: false`. Changing the signing key string (or omitting the key span in the `AtomicSaveJournal` constructor) fails constant-time HMAC verification even though CRC32 and SHA-256 pass.
- **Fix:** Keep the 32-byte (or SHA-256-derived) HMAC authentication key stable across builds for the same save slot family; only enable `allow_legacy_unauthenticated: true` temporarily when running an explicit one-way dev migration tool.

### Incident 12: 1-Hour Replay Diverges Between `1T` and `18T` — Pinpointed in 18 Probes
- **Symptom:** Full 1-hour (`216,000`-tick @ 60 Hz) soak test fails determinism gate (`finalDigest1T != finalDigest18T`), and manual linear debugging would take hours.
- **Root Cause:** A custom gameplay listener iterated an unsorted `FlatHashMap<Entity, BuffState>` while applying floating-point modifiers, producing order-dependent accumulation drift on tick `143,812`.
- **Fix:** Run `DesyncBisector::bisectTraces(trace1T, trace18T, 32)` → pinpoints exact `firstDivergentTick = 143,812` and `offendingSubsystem = ReplaySubsystem::Combat` in **18 probes (`< 10 µs`)** → scrub directly to tick `143,811` via `LongReplayArchiveReader::scrubToTick` → sort entity keys canonically before accumulating modifiers → re-run soak test to verify `report.diverged == false`!

---

## 12. Studio Pre-Submission Diagnostic Gate Summary

Before submitting any engine, asset, shader, or level change, pass all four automated gates in order:
1. **Config Mirror & Engine/Game Boundary Gate:** `Tools/orra mirror --include-tests` → `violations=0`.
2. **DCC & 18-Canary Asset Validation Gate:** `Tools/orra validate --interchange ... --bundle ... --run-canaries` → exit `0` (`18/18 PASS`; pair with `11/11 PASS` C++ `AssetValidator::runOmissionCanarySuite`).
3. **Native Metal & Zero-OSL Look-Dev Gate (Serialized):** `Tools/orra lock -- bash Tools/check-nell-shaders-mac.sh` → exit `0`.
4. **Memory, Streaming & Determinism Regression Gate (Serialized):** `ORRA_FREE_GIB=8 Tools/orra lock -- ./Saved/OrraMetal/EngineMemoryAuditTest` → all 19 subsystems `>= 10×` leaner than UE 5.9, `0` leaks, `1T == 18T` bit-exact.

---

## 13. Live-Bridge (`AF_UNIX`), `ClusterLodDag` & `SpatialRingStreamer` Runtime Troubleshooting

Beyond compile-time and offline CI gates, live studio iteration sessions frequently encounter four subtle runtime edge cases:

### 13.1 Blender / Maya `AF_UNIX` Live-Bridge Diagnostics (`LiveSyncPublisher`)

| Symptom | Root Cause | Immediate Fix |
| --- | --- | --- |
| Live-sync reports `"skipped_unchanged": true` after artist edited a bone or material | Target channel (`materials`, `meshes`, `skeleton`, `rbf_correctives`, `groom`, `sockets`, `colliders`) was excluded by `--selected-only` or Blender depsgraph did not trigger within the `0.25 s` throttle window | Uncheck `--selected-only` when editing non-selected armature/shader trees, or click `orra.export_canonical_asset` manually to force evaluation |
| `orra_live_sync.json` updates on disk, but live OrraMetal viewport ignores it | Runtime socket listener is bound to a different `--socket-path`, or stale `.sock` file remained from a crashed session (`LiveSyncPublisher` catches `OSError` cleanly after `0.5 s` timeout) | Unlink stale `Saved/LiveSync/orra_bridge.sock` on runtime boot before `bind()`; verify `--socket-path` matches runtime watcher path |
| Maya hot-reload produces flipped character facing or inverted normals | Artist exported via Maya native FBX/OBJ instead of `Tools/MayaBridge/orra_maya_bridge.py` (`R_x(+90°)`, `det = +1`) | Always export through `orra_maya_bridge.py` (interactive `show_ui()` or headless `mayapy --scene ... --maya-unit cm --target-unit cm`) |
| Hot-reload crashes engine mid-frame while reading `.orracook` | Reader opened `.orracook` directly during write instead of waiting for atomic `orra_live_sync.json` (`mkstemp` → `fsync` → `os.replace`) sequence increment | Subscribe to `AF_UNIX` NDJSON or watch `orra_live_sync.json` `sequence` counter — never watch the raw `.orracook` mtime! |

### 13.2 `ClusterLodDag` & `SpatialRingStreamer` Open-World Runtime Diagnostics

| Symptom | Root Cause | Immediate Fix |
| --- | --- | --- |
| Distant landmarks suddenly vanish or leave holes during 24 m/s flight | `ClusterLodDag` `pageResidencyBits` (`[[buffer(4)]]`) set a child leaf bit to `1` before the GPU vertex/meshlet page finished uploading, OR `max_visible_draws (65536)` overflowed | Only set `pageResidencyBits` after `MTLIOCommandBuffer` completes; check `DagTraversalStats::overflowCount` and raise `max_visible_draws` / `max_worklist_capacity` |
| Octahedral Vista impostor cards pop visibly too close to the camera | `impostor_min_distance_cm` set below `200,000 cm` (`2 km`) or `impostor_error_scale` too loose | Keep `impostor_min_distance_cm >= 200000.0`, `cross_fade_width_ratio: 0.25`, and verify `impostor_hemisphere_mode: true` for ground-level terrain landmarks |
| `SpatialRingStreamer` hitches while crossing cell boundaries | `max_commits_per_frame` set too high (flooding main-thread mounts) or `defrag_budget_per_frame_bytes` set to multi-MiB | Restore `static_tile_blob_config.json` defaults (`max_commits_per_frame: 4`, `defrag_budget_per_frame_bytes: 262144`) |
| `VolumetricTerrainSdf` cave floors don't match physics foot placement | Physics queries raw `TerrainClipmap` heightfield instead of lockstep `queryAuthoritativeSurface(...)`, or `portal_grid_width/height_bricks` (`128×128`) doesn't cover the cave's world brick coordinates | Route all terrain physics/IK/footstep queries through `VolumetricTerrainSdfSystem::querySurfaceCpu` and center `portal_grid_origin_brick_x/y` over the active carved region |

---

## 14. Master Cross-Engine Error-Code Quick-Lookup Index (All 170+ Verified Error Codes)

Use this rapid-lookup table to jump immediately from any logged C++20 enum name to the owning header, subsystem chapter, and first action:

| Error Enum Family | Owning Header | Count | Primary Diagnostic Section | First Triage Action |
| --- | --- | ---: | --- | --- |
| `engine::core::ConfigErrorCode` | `Engine/Core/Config.hpp` | 8 | [§2 Config Errors](#2-configuration-errors--4-layer-overlay-precedence-confighpp) | Print `err.format()` (`file:line:col` + key path) |
| `engine::events::EventError` | `Engine/Core/EventBus.hpp` | 8 | [Cookbook 1 §3](BossEncounterEndToEnd.md#3-independent-multi-rate-systemscheduler-domains--typed-fxeffect-contracts) | Check ring capacity (Po2), `OverflowPolicy`, & `registerEvent<P>()` |
| `engine::tick::TickErrorKind` | `Engine/Core/SystemScheduler.hpp` | 4 | [Cookbook 1 §3](BossEncounterEndToEnd.md#3-independent-multi-rate-systemscheduler-domains--typed-fxeffect-contracts) | Inspect `AdvanceSummary` / `DomainStats` & `max_causal_iterations (4096)` |
| `engine::cooker::CookError` | `Engine/Cooker/AssetCooker.hpp` | 13 | [§3.2 CookError](#32-exact-enginecookercookerror-13-codes--validationerrorcode-33-codes-reference) | Re-cook via `Tools/cook_assets.py --validate`; check 8B/16B alignment & CRC32 @ offset `136` |
| `engine::cooker::ValidationErrorCode` | `Engine/Cooker/AssetValidator.hpp` | 33 | [§3.2 ValidationErrorCode](#32-exact-enginecookercookerror-13-codes--validationerrorcode-33-codes-reference) | Run `validate-cooked-assets.py --run-canaries --json-report` |
| `engine::materials::MaterialCompileError` | `Engine/Materials/SubstrateMaterial.hpp` | — | [Cookbook 2 §3](HeroCharacterArtToRuntime.md#3-zero-osl-native-shader-graphs--night-mode-metal-verification) | Inspect `ForbiddenOslNode` `nodePath` breadcrumb (nested `SubgraphGroup` depth `<= 16`) |
| `engine::streaming::StreamError` | `Engine/Streaming/AssetBundlePack.hpp` | 30 | [§4.2 StreamError](#42-complete-enginestreamingstreamerror-catalog-all-30-codes-029) | Check `.orrapak` CRC, `MTLResidencySet`, `tail_heap_bytes`, & archive hit |
| `engine::render::graph::RenderGraphError` | `Engine/Render/Graph/RenderGraph.hpp` | 8 | [§5.3 RenderGraph](#53-concrete-metal--c-fixes-for-nan-black-tiles-tone-mapper-enum-mismatches--rendergraph-caps) | Check `ReadBeforeWrite`, `CyclicDependency`, `SmallCallable 256 B`, & `SmallList` caps |
| `engine::physics::ragdoll::ArticulatedError` | `Engine/Physics/Ragdoll/ArticulatedRagdoll.hpp` | 4 | [§6 Physics & Ragdolls](#6-physics-collision--ragdoll-instability) | Verify valid rig handle, part index, double-detach guard, & `RagdollState` |
| `engine::cinematics::SequencerError` | `Engine/Cinematics/Sequencer.hpp` | 8 | [Cookbook 4 §6](CinematographyLightingAndHdrMastering.md#6-playable-to-film-multi-track-timelines-enginecinematicssequencer) | Verify `"OSQ1"` v3 magic/CRC, `bind(asset)` called before `play*`, & custom camera slot `4..15` |
| `engine::persistence::frontier::JournalError` | `Engine/Persistence/Frontier/AtomicSaveJournal.hpp` | 20 | [§7.3A JournalError](#73-complete-per-code-persistence-error-reference-across-all-4-headers) | Inspect `RecoveryReport::diagnostics`, HMAC key match, & `.bak0..K-1` ring |
| `engine::persistence::frontier::ReplayArchiveError` | `Engine/Persistence/Frontier/LongReplayDesyncBisector.hpp` | 20 | [§7.3B ReplayArchiveError](#73-complete-per-code-persistence-error-reference-across-all-4-headers) | Verify `"ORLR"` v1 CRC, tick-0 keyframe present, & `bisector_max_probes >= 32` |
| `engine::persistence::frontier::DeltaStoreError` | `Engine/Persistence/Frontier/StreamingWorldDeltaStore.hpp` | 20 | [§7.3C DeltaStoreError](#73-complete-per-code-persistence-error-reference-across-all-4-headers) | Check `max_cells`, `SchemaMigrationDag` edges, & `NonFiniteFloat` |
| `engine::persistence::SaveError` | `Engine/Persistence/SaveReplaySystem.hpp` | 16 | [§7.3D SaveError](#73-complete-per-code-persistence-error-reference-across-all-4-headers) | Check `"ORSV"` CRC, `SchemaMigrationRegistry`, & `TimeScrubRing` capacity |
| `Tools/check-config-mirror.py` Violation Rules | `Tools/check-config-mirror.py` | 8 | [§8.2 Mirror & Boundary Gate](#82-toolscheck-config-mirrorpy--all-8-violation-rule-codes--exact-fixes) | Fix snake_case naming, RFC 8259 JSON, `../` includes, or Engine→Game leaks |

### 14.1 Emergency Triage Commands (Copy-Paste One-Liners)

```sh
# Diagnose why a config failed to load (strict RFC 8259 + duplicate-key check in Python):
python3 -c 'import json,sys; p=sys.argv[1]
def no_dups(pairs):
  d={}
  for k,v in pairs:
    if k in d: raise ValueError(f"Duplicate JSON key: {k}")
    d[k]=v
  return d
json.load(open(p), object_pairs_hook=no_dups, parse_constant=lambda c: (_ for _ in ()).throw(ValueError(f"Forbidden JSON constant: {c}")))
print("STRICT RFC 8259 OK:", p)' OrraMetal/Engine/Config/Core/engine_config.json

# Inspect every Metal buffer & texture binding index inside a shader to detect slot collisions:
rg -n "\[\[(buffer|texture|threadgroup)\([0-9]+\)\]\]" OrraMetal/Engine/Render/ OrraMetal/Game/Characters/Nell/Glass.metal

# Check live macOS free physical RAM before launching a serialized GPU benchmark:
vm_stat | awk '/page size of/{ps=$8} /Pages free:/{gsub(/\./,"",$3); printf "Free RAM: %.2f GiB\n", ($3*ps)/(1024^3)}'
```
