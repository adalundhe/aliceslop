# Cookbook 2: Hero Character Art-to-Runtime Pipeline (Blender 4.x+ / Maya to 4K 60 FPS Metal)

> **Scope:** Complete studio engineering walkthrough taking a production hero character (400+ skeletal bones, 8–12 skin weights per vertex, anatomical scapula/foot/hand mechanics, FACS facial rig, neural cloth/tissue deformation, Marschner strand hair, Burley subsurface skin, multi-layer `SubstrateMaterial` textiles/armor, dynamic weathering, and wave-optics micro-glints) from **Blender 4.x+** or **Autodesk Maya** through atomic `AF_UNIX` live-sync hot-reload, deterministic `ORCK` asset cooking, 18-canary CI validation, 12-weight QEM Auto-LOD, GPU Hybrid DQS skinning, and 4K 60 FPS rendering on **Apple Silicon M5 Max**.
>
> **Companion Reference Manuals:** [CookerBridgesAndValidation.md](../Cooker/CookerBridgesAndValidation.md) · [RiggingGeometryAndWorkbench.md](../Rigging/RiggingGeometryAndWorkbench.md) · [FrontierBiomechanicalRigging.md](../Rigging/FrontierBiomechanicalRigging.md) · [AnimationGraphMotionMatchingAndWarping.md](../Animation/AnimationGraphMotionMatchingAndWarping.md) · [MaterialRegistryAndThermodynamics.md](../Materials/MaterialRegistryAndThermodynamics.md) · [WeatheringAndFrontierMaterials2030.md](../Materials/WeatheringAndFrontierMaterials2030.md) · [RenderGraphVisibilityAndTaa.md](../Render/RenderGraphVisibilityAndTaa.md) · [ConfigAndOverrideManual.md](../Core/ConfigAndOverrideManual.md)

---

## Table of Contents

1. [End-to-End Architecture & Authoring Decision Tree](#1-end-to-end-architecture--authoring-decision-tree)
2. [Canonical Coordinate Space, 400+ Bones & 8–12 Skin Weights](#2-canonical-coordinate-space-400-bones--812-skin-weights)
3. [Zero-OSL Native Shader Graphs & Night-Mode Metal Verification](#3-zero-osl-native-shader-graphs--night-mode-metal-verification)
4. [Blender 4.x+ & Maya Live-Bridge (`AF_UNIX` Atomic Hot-Reload)](#4-blender-4x--maya-live-bridge-af_unix-atomic-hot-reload)
5. [Deterministic `ORCK` Cooking & 18-Canary Deliberate-Omission CI Gate](#5-deterministic-orck-cooking--18-canary-deliberate-omission-ci-gate)
6. [Geometry Processing: 12-Weight QEM Auto-LOD & `ColliderFitter`](#6-geometry-processing-12-weight-qem-auto-lod--colliderfitter)
7. [Anatomical Rigging, `FullBodyIK`, `ControlRig`, `RbfCorrectives`, `Retargeter` & `CharacterWorkbench`](#7-anatomical-rigging-fullbodyik-controlrig-rbfcorrectives-retargeter--characterworkbench)
8. [GPU Hybrid DQS Skinning, Self-Contact Bulge, FACS Facial Rig & INT8 `NeuralTissueDeformer`](#8-gpu-hybrid-dqs-skinning-self-contact-bulge-facs-facial-rig--int8-neuraltissuedeformer)
9. [Runtime Animation: `AnimGraphCompiler`, `LearnedMotionMatching`, `LocomotionWarping` & Modifiers](#9-runtime-animation-animgraphcompiler-learnedmotionmatching-locomotionwarping--modifiers)
10. [4K 60 FPS Hero Shading: Marschner Hair, Burley SSS, `SubstrateMaterial`, `WeatheringField` & `GlintPolarizedVrs`](#10-4k-60-fps-hero-shading-marschner-hair-burley-sss-substratematerial-weatheringfield--glintpolarizedvrs)
11. [Ready-to-Drop Hero Character `ORRA_CONFIG_OVERRIDES` Profile](#11-ready-to-drop-hero-character-orra_config_overrides-profile)
12. [Apple M5 Max Frame-Time & Memory Budget Scorecard vs. UE 5.9](#12-apple-m5-max-frame-time--memory-budget-scorecard-vs-ue-59)
13. [Studio Ship-Readiness Verification Checklist](#13-studio-ship-readiness-verification-checklist)

---

## 1. End-to-End Architecture & Authoring Decision Tree

OrraMetal eliminates the traditional DCC-to-runtime impedance mismatch (4-weight skin caps, silent OSL fallbacks, destructive Auto-LOD weight truncation, 200 MiB ML deformer blobs, and multi-second reimport stalls). Every stage below shares exact binary ABIs (`ORCK`, 44 B `QuantizedSkinnedVertex`, 80 B `GpuBoneSkinTransform`, 64 B `GpuMaterialRecord`), zero-allocation hot paths, and deterministic CPU↔GPU parity verified against Apple M5 Max hardware.

### 1.1 Master Hero Character Pipeline (`Blender / Maya` → `4K 60 FPS Metal`)

```mermaid
flowchart LR
    subgraph DCC["1. DCC Authoring (Blender 4.x+ / Maya)"]
        B["Blender 4.x+ (Z-up, m -> cm x100)"]
        M["Autodesk Maya (Y-up -> Z-up Rx +90 deg)"]
        S["Native Shader Graph (Zero OSL / ShaderNodeScript)"]
        B --> S
        M --> S
    end

    subgraph BRIDGE["2. Live-Bridge & Deterministic Cook"]
        LS["LiveSyncPublisher (7 SHA-256 Channels + Atomic os.replace)"]
        SOCK["AF_UNIX Stream Socket (0.5s timeout, NDJSON)"]
        CK["Tools/cook_assets.py -> ORCK v1 Bundle (CRC32 + 16B Align)"]
        VAL["Tools/validate-cooked-assets.py (18-Canary CI Gate)"]
        S --> LS
        LS --> SOCK
        LS --> CK
        CK --> VAL
    end

    subgraph GEO["3. Geometry & Offline Prep (engine::geometry)"]
        LOD["MeshProcessor::simplifyQem (12-Weight + Bone > 255 Preserved)"]
        MLT["MeshProcessor::buildMeshlets (64 verts / 124 tris)"]
        QSV["QuantizedSkinnedVertex (44 B Inline + 4 B CSR Overflow)"]
        COL["ColliderFitter::fitSkinnedHitboxes (PCA Capsule/OBB/QuickHull)"]
        VAL --> LOD
        LOD --> MLT
        MLT --> QSV
        VAL --> COL
    end

    subgraph RIG["4. Runtime Animation & Rigging (CPU 60 Hz, 0 Allocs)"]
        ANIM["AnimGraphInstance + LearnedMotionNetwork (< 128 KiB)"]
        WARP["FootContactLocker (0.00 mm Skate) + Stride/Orient Warp"]
        ANA["AnatomicalSkeletonRig (Scapula/Spine/Foot/Carpal)"]
        IK["FullBodyIKSolver + ControlRigInstance + RbfCorrectiveSolver"]
        FACS["FacialRigSystem (40 AUs + Goertzel F1/F2 + VOR 0.92)"]
        ANIM --> WARP --> ANA --> IK
        ANIM --> FACS
    end

    subgraph GPU["5. Metal Compute Deform & 4K 60 FPS Shading (40C GPU)"]
        DQS["gpuSkinAndMicroDeformKernel (Hybrid DQS/LBS + Self-Contact + Wrinkles)"]
        NTD["neuralTissueEvalMlpKernel + Reconstruct (< 128 KiB INT8 MLP+PCA)"]
        SUB["substrateEvaluateBatchKernel + weatheringEvolveBatchKernel (64 B Record)"]
        AAA["aaaUnifiedShadeKernel (7 Lobes: Marschner Hair + Skin + Sheen + Coat)"]
        SSS["aaaSssHorizontalKernel + VerticalComposite (Burley SSS, 8.3 MiB Trans.)"]
        WO["glintEvalKernel + polarizedTransportKernel + vrsClassifyTilesKernel"]
        QSV --> DQS
        IK --> DQS
        IK --> NTD
        FACS --> DQS
        DQS --> AAA
        NTD --> AAA
        SUB --> AAA
        AAA --> SSS --> WO
    end

    SOCK -. "Sub-second Hot-Reload" .-> RIG
    SOCK -. "Material/Groom Delta" .-> SUB
```

### 1.2 Studio Authoring & Pipeline Configuration Decision Tree

Use this decision tree before exporting a new character class (Hero Protagonist, Boss/Companion, or Crowd NPC) so each tier hits its memory and GPU budget automatically via partial JSON overrides:

```mermaid
flowchart TD
    START["New Character Asset Entering Pipeline"] --> DCC{"Source DCC Tool?"}
    DCC -- "Blender 4.x+" --> BLEND["Use Tools/BlenderBridge/orra_blender_bridge.py (m -> cm x100)"]
    DCC -- "Autodesk Maya" --> MAYA["Use Tools/MayaBridge/orra_maya_bridge.py (Rx +90 deg, det=+1)"]

    BLEND --> OSL{"Contains ShaderNodeScript / aiOslShader / Nested OSL?"}
    MAYA --> OSL
    OSL -- "Yes (Blocked at 5 Gates)" --> MIGRATE["Rewrite to Native Blender/Substrate Nodes + Run check-nell-shaders-mac.sh"]
    MIGRATE --> OSL
    OSL -- "No (100% Native)" --> TIER{"Character Fidelity Tier?"}

    TIER -- "Hero Protagonist (400+ Bones)" --> HERO_W["Override max_bone_influences: 12 across Validator, MeshProcessor & GPU Skin"]
    TIER -- "Combat Companion / Boss (120-300 Bones)" --> COMP_W["Keep Default max_bone_influences: 8 (Inline 4 + 4 CSR Overflow)"]
    TIER -- "Background Crowd (<= 64 Bones)" --> CROWD_W["Override max_bone_influences: 4 (Zero Overflow Pool, 44 B/Vert Exact)"]

    HERO_W --> DEFORM{"Requires Sub-Millimeter Garment/Muscle Wrinkles?"}
    DEFORM -- "Yes (< 0.5 mm RMSE)" --> USE_NTD["Enable NeuralTissueDeformer (< 128 KiB INT8 MLP+PCA) + GPU Self-Contact"]
    DEFORM -- "No (Rigid Armor / Standard)" --> USE_RBF["Use GPU Hybrid DQS + Sparse RBF Correctives Only"]

    COMP_W --> USE_RBF
    CROWD_W --> CROWD_BATCH["Route to CrowdAnimBatcher Tier 1-3 (< 5 ns/char Tier 3)"]

    USE_NTD --> SHADE{"Surface Features Present?"}
    USE_RBF --> SHADE
    SHADE -- "Skin + Strand Hair + Brocade/Metal" --> FULL_AAA["Default-ON AaaShadingModels (7 Lobes) + Burley SSS + SubstrateStack + Glints"]
    SHADE -- "Stylized / Opaque Non-Skin" --> FAST_AAA["Mask Off Subsurface Flag in texLobeParams.a (16x16 TG Atomic Early-Out)"]

    FULL_AAA --> GATE["CI Gate: validate-cooked-assets.py --run-canaries (18/18 PASS)"]
    FAST_AAA --> GATE
    CROWD_BATCH --> GATE
```

---

## 2. Canonical Coordinate Space, 400+ Bones & 8–12 Skin Weights

### 2.1 Canonical Coordinate Frame & Maya Right-Handed Parity

OrraMetal enforces one canonical coordinate system across DCC bridges, `ORCK` cooked bundles, `EditableMesh`, `FullBodyIK`, `GpuSkinningAndMicroDeform`, and Metal shaders:

| Property | Canonical OrraMetal Specification | Blender 4.x+ Conversion | Maya Conversion (`orra_maya_bridge.py`) |
| --- | --- | --- | --- |
| **Up Axis** | `+Z` | Native `+Z` | `R_x(+90°)` maps Maya `+Y` → `+Z` |
| **Forward Axis** | `+X` | Native (align rig facing `+X`) | `R_x(+90°)` preserves `+X` |
| **Left / Right** | `+Y` left, `-Y` right | Native | `(x, y, z) → (x, -z, y)` |
| **Handedness** | Right-handed (`det = +1`) | Right-handed (`det = +1`) | Exact rotation (`det = +1`), **zero mirror flip**, triangle winding preserved |
| **Linear Units** | **Centimeters (`cm`)** | `unit_scale_to_cm = 100.0` (m → cm) | `mm: 0.1`, `cm: 1.0`, `m: 100.0`, `in: 2.54`, `ft: 30.48`, `yd: 91.44` |
| **Quaternion Map** | `(qx, qy, qz, qw)` | Identity | `(qx, y, z, w) → (qx, -qz, qy, qw)` |

Because Maya's conversion is a pure proper rotation `R_x(+90°)` with determinant `+1`, triangle winding, tangent-space handedness, and closed-mesh signed volume are mathematically invariant — eliminating the classic FBX mirror-flip bugs that invert normal maps and break PCA/QuickHull colliders.

### 2.2 Lifting Skin Weight & Bone Count Ceilings Without Forking Engine Code

Legacy engines hardcode 4 (or 8) skin weights per vertex and 8-bit (`uint8_t`, max 255) bone indices, forcing studios to split hero meshes into awkward sub-meshes around faces, hands, and pleated garments. OrraMetal uses **16-bit bone indices (`uint16_t`, up to 65,535 bones)** and a **two-tier inline-4 + CSR overflow skinning ABI**:

- Vertices with `≤ 4` influences pay **0 bytes** of overflow storage (`QuantizedSkinnedVertex` = **44 bytes** exact, `GpuSkinVertexInput` = **48 bytes**).
- Vertices with `5..12+` influences store their top 4 weights inline and spill weights `4..N-1` into a contiguous 4-byte-per-influence CSR pool (`QuantizedSkinInfluence` / `GpuSkinInfluenceEntry`: `uint16_t boneIndex`, `uint16_t weightUnorm16`).
- Total quantized weight across inline + overflow slots is strictly normalized to `65535u` (`1.000000`) via largest-remainder rounding (`SkinnedVertex::normalizeWeights` + `QuantizedSkinnedVertex::pack`).

The default `max_bone_influences` is **`8`** across `AssetValidatorConfig`, `MeshProcessorConfig`, and `GpuSkinningMicroDeformConfig` (valid range: `1..65535`). For a 400+ bone hero character with intricate facial/clavicle/skirt weighting requiring **12 influences per vertex**, drop three minimal partial JSON override files into your project override directory (e.g., `ProjectOverrides/`):

**1. `ProjectOverrides/Cooker/asset_validator_config.json`**
```json
{
  "schema_version": 1,
  "max_bone_influences": 12
}
```

**2. `ProjectOverrides/Geometry/mesh_processor_config.json`**
```json
{
  "schema_version": 1,
  "max_bone_influences": 12
}
```

**3. `ProjectOverrides/Rigging/Frontier/gpu_skinning_and_micro_deform_config.json`**
```json
{
  "schema_version": 1,
  "max_bones": 512,
  "max_bone_influences": 12
}
```

Activate them globally in CI, DCC bridges, and runtime via environment variable or C++ `ConfigRegistry`:

```sh
export ORRA_CONFIG_OVERRIDES="/abs/path/to/ProjectOverrides"
export ORRA_ASSET_VALIDATOR_CONFIG="/abs/path/to/ProjectOverrides/Cooker/asset_validator_config.json"
```

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Cooker/AssetValidator.hpp"
#include "Engine/Geometry/MeshProcessor.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"

engine::core::ConfigRegistry configs;
configs.addOverrideSearchRoot("ProjectOverrides");

const auto valCfg  = *engine::core::requireConfigOrThrow(
    engine::cooker::AssetValidatorConfig::loadDefaultConfig(configs));
const auto meshCfg = *engine::core::requireConfigOrThrow(
    engine::geometry::MeshProcessorConfig::loadDefaultConfig(configs));
const auto skinCfg = *engine::core::requireConfigOrThrow(
    engine::rigging::frontier::GpuSkinningMicroDeformConfig::loadDefaultConfig(configs));

// Verified: valCfg.maxBoneInfluences == 12, meshCfg.maxBoneInfluences == 12,
//           skinCfg.maxBoneInfluences == 12, skinCfg.maxBones == 512
```

### 2.3 Required DCC Rigging, Socket, Collider & RBF Conventions

Both bridges extract mechanical metadata directly from bone/object custom attributes so zero hand-edited XML sidecars are required:

| Feature | Blender 4.x+ Custom Property / Naming | Maya Custom Attribute / Naming | Consumed By |
| --- | --- | --- | --- |
| **Joint Mechanical Class** | Bone prop `orra_joint_kind` (`"free"`, `"ball_and_socket"`, `"hinge"`, `"pivot"`, `"coupled"`, `"fixed"`) | Joint attr `orraJointKind` | `FullBodyIK`, `AnatomicalRagdollConstraints`, `AssetValidator` |
| **Swing / Twist Limits (rad)** | Bone props `orra_swing_y_rad`, `orra_swing_z_rad`, `orra_twist_min_rad`, `orra_twist_max_rad` | Maya `minRotLimit`/`maxRotLimit` or attrs | `AssetValidator` (`JointLimitInverted` check), `FullBodyIK` |
| **Hinge Limits (rad)** | Bone props `orra_hinge_min_rad`, `orra_hinge_max_rad` | Maya joint hinge limit attrs | `FullBodyIK`, `PoweredAnimationRig` |
| **RBF Corrective Solvers** | Armature prop `orra_rbf_solvers_json` (JSON array of drivers, poses, targets) | Armature/rig root metadata | `RbfCorrectiveSolver`, `AssetValidator` (`MissingCorrectiveTarget`) |
| **Attachment Sockets** | Empty named `SOCKET_<name>` or prop `orra_socket = True` | Locator named `SOCKET_<name>` or attr `orraSocket` | Weapons, jewelry, camera tracks, `CharacterWorkbench` |
| **Authored Colliders** | Object named `COL_<bone>` or prop `orra_collider = True` | Transform named `COL_<bone>` or attr `orraCollider` | `ColliderFitter` override / physics hitboxes |
| **Watertight Manifold Check** | Mesh prop `orra_closed_mesh = True` | Mesh closed-surface flag | `AssetValidator` (`reject_open_edges_on_closed_meshes`) |

---

## 3. Zero-OSL Native Shader Graphs & Night-Mode Metal Verification

Apple Silicon Metal GPUs cannot execute Cycles CPU-only Open Shading Language (OSL) bytecode without forcing a catastrophic CPU fallback (`scene.cycles.shading_system = True`) and breaking runtime shader parity. OrraMetal therefore enforces **5-layer defense-in-depth OSL rejection**, inspecting **nested node groups arbitrarily deep**:

| Defense Gate | Component / Script | Rejected Node Type Identifiers | Error / Exit Behavior |
| --- | --- | --- | --- |
| **Gate 1: Blender Export** | `Tools/BlenderBridge/orra_blender_bridge.py` (`_collect_blender_shader_nodes_recursive`) | `ShaderNodeScript`, `OSL`, `OslScriptNode` (recursive through every `ShaderNodeGroup`) | Raises `BridgeValidationError` with exact `group_path` (e.g., `"SkinGroup/NestedSubGroup"`) |
| **Gate 2: Maya Export** | `Tools/MayaBridge/orra_maya_bridge.py` (`_collect_maya_upstream_shader_nodes`) | `ShaderNodeScript`, `OSL`, `OslScriptNode`, `aiOslShader`, `OSLShader`, `oslShader` | Raises `BridgeValidationError` traversing upstream connections |
| **Gate 3: Offline Validator** | `Tools/validate-cooked-assets.py` & `AssetValidator::validateMaterials` | All 6 OSL types in Python; `ShaderNodeScript`, `OSL`, `OslScriptNode` in C++ | Emits `ValidationErrorCode::ForbiddenOslShaderNode` (`114`), non-zero exit |
| **Gate 4: Runtime Compiler** | `engine::materials::MaterialGraphCompiler::compile` (`SubstrateMaterial.hpp`) | `MaterialNodeKind::ShaderNodeScript` (`14`) or `externalTypeTag` matching `"ShaderNodeScript"`, `".osl"`, `".OSL"` recursively inside `MaterialNodeKind::SubgraphGroup` (up to `max_subgraph_depth: 16`) | Returns `MaterialCompileError::ForbiddenOslNode` with full breadcrumb `nodePath` (e.g., `NestedL1/NestedL2/NestedL3/osl_procedural_rust`) |
| **Gate 5: Night Look-Dev CI** | `Tools/check-nell-shaders-mac.sh` + `Art/nell_metal.py` (`require_native_shaders`) | Walks every material, world, light, and `ShaderNodeTree` node group via `nell_shader_math.reject_osl(tree)` | Enforces `compute_device_type = 'METAL'`, `scene.cycles.shading_system = False`, `scene.cycles.device = 'GPU'` |

### 3.1 Migrating Legacy OSL Nodes to Native Blender + `SubstrateMaterial` Graphs

| Legacy OSL Pattern | Native Blender Shader Node Equivalent | OrraMetal Runtime `MaterialNodeKind` / Subsystem |
| --- | --- | --- |
| OSL micro-scratches / weave | `ShaderNodeTexCoord` + `ShaderNodeMapping` + `ShaderNodeTexNoise` / `ShaderNodeTexWave` + `ShaderNodeBump` | `MaterialNodeKind::NoiseFbm`, `SubstrateStack::base` + `ProceduralMicrostructure` |
| OSL thin-film iridescence | `ShaderNodeLayerWeight` + `ShaderNodeVectorMath` + `ShaderNodeMapRange` → Coat/Specular | `LiquidFilmSlab` / `AaaShadingModels` exact Airy interference (`kAaaLobeThinFilm`) |
| OSL wetness darkening / imbibition | Native group taking wetness scalar + `ShaderNodeMix` (Multiply) + `ShaderNodeMath` (Roughness clamp) | `WeatheringField` Washburn capillary imbibition (`evolveWeatheringStack`) |
| OSL skin pore/blush/freckle modulation | Native `ShaderNodeTexImage` + `ShaderNodeHueSaturation` + `ShaderNodeSubsurfaceScattering` (Random Walk) | `AaaShadingModels` Burley SSS (`sss_mean_free_path_mm: [3.67, 1.37, 0.68]`, `skin_sebum_weight: 0.15`) |

### 3.2 Running Native Metal Look Verification After Every Shader Edit

Never test hero look-dev shaders on Cycles CPU. Run the project's Metal verification gate after every shader graph change:

```sh
# Verifies dermis, eye optics, skin optics, loom/fibre weave, native Metal GPU execution,
# and zero OSL nodes across all Art/Nell-Night*.blend files:
bash Tools/check-nell-shaders-mac.sh
```

### 3.3 Compiling Native Material Graphs to GPU Bytecode & MSL (`MaterialGraphCompiler`)

```cpp
#include "Engine/Materials/SubstrateMaterial.hpp"

using namespace engine::materials;

MaterialGraphDesc buildHeroTextileGraph() {
    MaterialGraphDesc g{};
    g.name = "HeroBrocadeNative";

    // Node 0: Sample calibrated Silk Brocade substrate base (preset 6)
    MaterialGraphNode base{};
    base.id = 0;
    base.name = "silk_base";
    base.kind = MaterialNodeKind::PresetSubstrate;
    base.presetId = kSubstrateSilkBrocade;
    g.nodes.push_back(base);

    // Node 1: Procedural moisture modulation (100% native — NO ShaderNodeScript!)
    MaterialGraphNode wet{};
    wet.id = 1;
    wet.name = "rain_film";
    wet.kind = MaterialNodeKind::ApplyLiquidFilm;
    wet.inputA = 0;
    wet.scalarParams[0] = 0.25f; // film thickness (um)
    wet.scalarParams[1] = 1.333f; // rainwater IOR
    g.nodes.push_back(wet);

    g.outputNodeId = 1;
    return g;
}

// Compile into both 32-byte flat GPU bytecode ops AND native MSL source:
auto cfg = *engine::core::requireConfigOrThrow(
    SubstrateMaterialConfig::loadDefaultConfig(configs));
auto compiled = MaterialGraphCompiler::compile(buildHeroTextileGraph(), cfg);
// Any nested MaterialNodeKind::ShaderNodeScript up to depth 16 fails immediately
// with MaterialCompileError::ForbiddenOslNode and full nodePath breadcrumb!
```

---

## 4. Blender 4.x+ & Maya Live-Bridge (`AF_UNIX` Atomic Hot-Reload)

OrraMetal's DCC bridges (`Tools/BlenderBridge/orra_blender_bridge.py` and `Tools/MayaBridge/orra_maya_bridge.py`) let character artists sculpt blendshapes, tweak skin weights, adjust RBF correctives, re-comb hair grooms, or edit native shader graphs and see the cooked update live inside OrraMetal in **under one second** — with zero half-written files and zero redundant cooks.

### 4.1 Live-Sync Atomic Protocol Sequence

```mermaid
sequenceDiagram
    participant Artist as Artist (Blender / Maya)
    participant Hook as DCC Hook (depsgraph 0.25s / scriptJob)
    participant Pub as LiveSyncPublisher (Python)
    participant FS as Disk (Saved/LiveSync/)
    participant Sock as AF_UNIX Socket (SOCK_STREAM)
    participant RT as OrraMetal Runtime (Hot-Reload Watcher)

    Artist->>Hook: Edit skin weights or shader node
    Hook->>Pub: Extract canonical .orra_asset.json (7 channels)
    Pub->>Pub: Compute SHA-256 per channel (materials, meshes, skeleton, rbf_correctives, groom, sockets, colliders)
    alt changed_channels == [] and sequence > 0
        Pub-->>Hook: Return skipped_unchanged=true (0 disk I/O, 0 socket push)
    else At least 1 channel hash changed
        Pub->>Pub: Validate zero-OSL + max_bone_influences + cook ORCK v1
        Pub->>FS: mkstemp(".orra_sync_*.tmp") -> write -> flush -> fsync(fd)
        Pub->>FS: os.replace(tmp, "orra_live_sync.json") [Atomic POSIX Rename]
        Pub->>Sock: connect(socket_path, timeout=0.5s) + send(NDJSON + "\n")
        Sock->>RT: Wake hot-reload watcher on changed_channels only
        RT->>FS: CookBundleView::open(bundle) [0 heap allocs, CRC32 check]
        RT->>RT: Rebind only changed channels (e.g., meshes/materials) at frame boundary
    end
```

### 4.2 Tracked `SYNC_CHANNELS` & Atomic Manifest Schema

`LiveSyncPublisher` computes canonical SHA-256 digests (`sort_keys=True, separators=(",", ":"), allow_nan=False`) independently across **7 channels**:
`materials`, `meshes`, `skeleton`, `rbf_correctives`, `groom`, `sockets`, `colliders`.

Example atomic manifest written to `Saved/LiveSync/orra_live_sync.json` (and pushed as single-line NDJSON over the `AF_UNIX` socket):

```json
{
  "schema_version": 1,
  "sequence": 14,
  "timestamp_utc": "2026-12-16T21:05:12Z",
  "source_dcc": "blender",
  "asset_name": "hero_nell",
  "asset_uuid": "c4f19a38-8d2e-5b11-94c0-7a21e9f04b31",
  "content_sha256": "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
  "channel_hashes": {
    "colliders": "7b2a...",
    "groom": "9c41...",
    "materials": "41f8...",
    "meshes": "a03e...",
    "rbf_correctives": "d211...",
    "skeleton": "19e4...",
    "sockets": "6f80..."
  },
  "changed_channels": ["materials", "rbf_correctives"],
  "interchange_path": "/abs/Saved/OrraExports/hero_nell.orra_asset.json",
  "cooked_bundle_path": "/abs/Saved/OrraExports/hero_nell.orracook",
  "skipped_unchanged": false
}
```

> **Graceful Offline Degradation:** If OrraMetal is not currently running and no listener is bound to `--socket-path`, `LiveSyncPublisher` catches `OSError` cleanly after the `0.5 s` timeout while still completing the atomic `orra_live_sync.json` manifest update on disk.

### 4.3 Exact Headless & Interactive CLI Commands

#### Blender 4.x+ Headless Batch Export (CI & Automation)
```sh
blender --background Art/Characters/hero_nell.blend \
  --python Tools/BlenderBridge/orra_blender_bridge.py -- \
  --asset-name hero_nell \
  --output Saved/OrraExports/hero_nell \
  --config ProjectOverrides/Cooker/asset_validator_config.json \
  --max-influences 12 \
  --live-sync-dir Saved/LiveSync \
  --socket-path Saved/LiveSync/orra_bridge.sock
```
*(Interactive Blender workflow: install `Tools/BlenderBridge/orra_blender_bridge.py` as an add-on, open **View3D → Sidebar → Orra** (`ORRA_PT_bridge_panel`), click `orra.export_canonical_asset` or toggle `orra.toggle_live_sync` which attaches `_depsgraph_live_sync_handler` throttled at `0.25 s`.)*

#### Autodesk Maya (`mayapy` Headless Export — Automatic Y-up → Z-up Parity)
```sh
mayapy Tools/MayaBridge/orra_maya_bridge.py \
  --scene Art/Characters/hero_nell.mb \
  --asset-name hero_nell \
  --output Saved/OrraExports/hero_nell \
  --maya-unit cm \
  --target-unit cm \
  --config ProjectOverrides/Cooker/asset_validator_config.json \
  --max-influences 12 \
  --live-sync-dir Saved/LiveSync \
  --socket-path Saved/LiveSync/orra_bridge.sock
```
*(Interactive Maya workflow: load `orra_maya_bridge.py` via `initializePlugin`, invoke `show_ui()`, and call `start_maya_live_sync` which hooks Maya `scriptJob` events `DagObjectCreated`, `SelectionChanged`, and `NameChanged`.)*

---

## 5. Deterministic `ORCK` Cooking & 18-Canary Deliberate-Omission CI Gate

### 5.1 Byte-Exact `ORCK` v1 Binary Layout

Both `Tools/cook_assets.py` (Python) and `engine::cooker::CookBundleBuilder` (C++20) emit byte-identical `ORCK` bundles validated by IEEE-802.3 CRC32 (`kOrraCookMagic = 0x4B43524Fu`, UUIDv5 namespace `7f3b92e1-4c8d-5a12-9e6f-0b3c1d2e4f5a`, 16-byte section alignment):

| Record / Section | Exact Size (Bytes) | Alignment | Key Fields & Invariants |
| --- | ---: | ---: | --- |
| `CookBundleHeader` | **144 B** | 16 B | `magic = 0x4B43524Fu ("ORCK")`, `version = 1`, `schemaVersion = 1`, `flags = kOrraCookFlagLittleEndianArm64 (1<<0)`, section offsets/counts, `bundleCrc32` at byte offset **136** |
| `CookAssetRecord` | **48 B** | 16 B | 128-bit UUIDv5, `CookAssetKind` (`Mesh=1, Texture=2, Material=3, Scene=4, Config=5`), payload offset & size |
| `CookDependencyEdge` | **40 B** | 16 B | `fromUuid`, `toUuid`, `CookDependencyKind` (`Hard=0, Material=1, Texture=2, SceneMesh=3`) — validated acyclic |
| `CookVertex` | **48 B** | 16 B | Position (`float3`), normal (`float3`), tangent (`float4`), UV (`float2`) |
| `CookMeshletDesc` | **64 B** | 16 B | Max `64` vertices (`uint8_t` local index ceiling `256`), max `124` triangles, Ritter bounding sphere, normal cone |
| `CookMeshDesc` | **64 B** | 16 B | Vertex/index/meshlet spans, AABB, material slot mapping |
| `CookMipDesc` | **24 B** | 16 B | Width, height, row pitch, byte offset, byte size (`Box=0` or `Kaiser=1` mip filter) |
| `CookTextureDesc` | **48 B** | 16 B | `CookTextureFormat` (`Rgba8Unorm=1, Rgba8Srgb=2`), mip count, mip span |
| `CookMaterialDesc` | **80 B** | 16 B | `default_roughness`, `default_metallic`, `CookMaterialFlag` (`DoubleSided=1<<0`, `AlphaCutout=1<<1`, `Conductive=1<<2`), texture UUID bindings |

### 5.2 Incremental Batch Cooking & Zero-Allocation Runtime Open

```sh
# Incremental SHA-256 cached cook with Kaiser mip filtering (< 5 ms warm incremental):
Tools/orra cook \
  --input Saved/OrraExports/ \
  --output Saved/Cooked/hero_nell.orracook \
  --cache-dir Saved/CookCache \
  --manifest Saved/Cooked/hero_nell_manifest.json \
  --mip-filter kaiser

# Standalone CRC32 + section-bounds validation on an existing bundle:
Tools/orra validate --input Saved/Cooked/hero_nell.orracook
```

Opening a cooked `ORCK` bundle at runtime performs **zero heap allocations** (mmap or pre-allocated buffer span) and validates CRC32 in hardware:

```cpp
#include "Engine/Cooker/AssetCooker.hpp"
#include "Engine/Core/Config.hpp"

using namespace engine::cooker;

engine::fx::Result<CookBundleView, CookError> openHeroBundle(
    std::span<const uint8_t> mappedBytes,
    const engine::core::ConfigRegistry& configs) {
    const auto cookCfg = *engine::core::requireConfigOrThrow(
        AssetCookerConfig::loadDefaultConfig(configs));
    // Verifies magic, schemaVersion, 16-byte alignment, section bounds, and IEEE-802.3 CRC32.
    // Returns CookError::{BufferTooSmall, BadMagic, UnsupportedVersion, BadFileSize,
    // CrcMismatch, SectionOutOfBounds, UnalignedSection, InvalidAssetKind,
    // InvalidMeshlet, InvalidMipChain, LimitExceeded, DuplicateAssetUuid} on failure.
    return CookBundleView::open(mappedBytes, cookCfg);
}
```

### 5.3 The 18-Canary Deliberate-Omission CI Gate

Counts alone (e.g., "400 bones exported") never prove pipeline integrity — a silent exporter regression could drop skin weights, invert winding, leak an OSL node inside a nested group, corrupt ORCK section offsets, or break an RBF corrective link while keeping counts unchanged. Therefore, every CI build runs **`--run-canaries`**, which deliberately mutates a copy of the hero asset **18 different ways** in Python CLI (`18/18 PASS`) — paired with **11 C++ canaries** (`11/11 PASS`) in `AssetValidator::runOmissionCanarySuite` — and **fails the build if the validator fails to catch any single mutation**:

```sh
Tools/orra validate \
  --interchange Saved/OrraExports/hero_nell.orra_asset.json \
  --bundle Saved/OrraExports/hero_nell.orracook \
  --config ProjectOverrides/Cooker/asset_validator_config.json \
  --max-influences 12 \
  --run-canaries \
  --json-report Saved/Reports/hero_nell_validation.json
```

| # | Canary Name | Deliberate Sabotage Applied | Expected `ValidationErrorCode` | Python (`validate-cooked-assets.py`) | C++ (`AssetValidator::runOmissionCanarySuite`) |
| ---: | --- | --- | --- | :---: | :---: |
| 1 | `strip_skin_weights` | Zeros skin weights on vertex 0 | `SkinWeightUnnormalized` (`205`) | Active (#1) | Active (#1) |
| 2 | `overflow_skin_influences` | Injects `max_bone_influences + 1` equal normalized weights | `SkinInfluenceOverflow` (`206`) | Active (#2 / `1b`) | Active (#2) |
| 3 | `drop_rbf_corrective_target` | Removes a referenced RBF corrective shape | `MissingCorrectiveTarget` (`208`) | Active (#3) | Active (#6) |
| 4 | `unbind_material_slot` | Sets mesh material binding past `materials.size()` | `UnboundMaterialSlot` (`110`) | Active (#4) | Active (#7) |
| 5 | `corrupt_vertex_normal_nan` | Injects `NaN` into vertex 0 normal | `NonFiniteNormal` (`102`) | Active (#5) | Active (#3) |
| 6 | `invert_joint_limit` | Sets `min_rad > max_rad` on a joint | `JointLimitInverted` (`204`) | Active (#6) | Active (#9) |
| 7 | `drop_groom_strands` | Drops a strand below `expected_strand_count` | `DroppedGroomStrands` (`210`) | Active (#7) | Active (#10) |
| 8 | `inject_nested_osl_shader_node` | Plants `ShaderNodeScript` inside a nested group | `ForbiddenOslShaderNode` (`114`) | Active (#8) | Active (#8) |
| 9 | `invert_mesh_winding` | Flips triangle winding on closed mesh | `InvertedWinding` (`107`) | Active (#9) | Active (#4) |
| 10 | `bone_hierarchy_cycle` | Creates a parent-child cycle (`1 -> 2 -> 1`) in skeleton | `BoneHierarchyCycle` (`201`) | Active (#10) | Verified in `validateSkeleton` |
| 11 | `corrupt_orck_bundle_crc` | Flips last byte (`^= 0x5A`) inside cooked `ORCK` payload | `BundleCrcMismatch` (`301`) | Active (#11) | Active (#11) |
| 12 | `inject_orck_dependency_cycle` | Creates circular `mesh -> mat -> mesh` dependency edge (CRC-valid) | `BundleDependencyCycle` (`302`) | Active (#12) | Verified in `validateCookedBundle` |
| 13 | `strip_all_skin_weights` | Clears entire `skin_weights` array on rigged mesh | `SkinWeightUnnormalized` (`205`) | Active (#13) | Verified in `validateMesh` |
| 14 | `strip_skeleton_from_skinned` | Strips `skeleton` block while mesh carries `skin_weights` | `EmptySkeleton` (`200`) | Active (#14) | Verified in `validateMesh` |
| 15 | `strip_all_materials` | Clears `materials` array while mesh references `material_slot` | `UnboundMaterialSlot` (`110`) | Active (#15) | Verified in `validateMesh` |
| 16 | `corrupt_orck_assets_offset_oob` | Sets ORCK `assetsOffset` past EOF (with recomputed valid CRC) | `BundleHeaderCorrupt` (`300`) | Active (#16) | Verified in `validateCookedBundle` |
| 17 | `corrupt_orck_pidx_offset_oob` | Sets ORCK `primitiveIndicesOffset` past EOF (with recomputed valid CRC) | `BundleHeaderCorrupt` (`300`) | Active (#17) | Verified in `validateCookedBundle` |
| 18 | `corrupt_orck_vertex_position_nan` | Injects `NaN` vertex X inside CRC-valid ORCK bundle | `NonFinitePosition` (`101`) | Active (#18) | Verified in `validateMesh` |
| 19* | `shrink_meshlet_bounding_sphere` | Shrinks meshlet Ritter sphere below vertex radius (`0.0001f`) | `MeshletBoundsContainmentFailed` (`113`) | Verified in `validate_orck_bundle` | Active (C++ Canary #5) |

> **Engineering Note (Python vs. C++ Canary Parity):** `Tools/validate-cooked-assets.py` executes **18 active canaries (`18/18 PASS`)**, whereas C++ `AssetValidator::runOmissionCanarySuite` executes **11 active canaries (`11/11 PASS`)** including `shrink_meshlet_bounding_sphere`, while enforcing `BoneHierarchyCycle`, `BundleDependencyCycle`, `BundleOrphanAsset`, `EmptySkeleton`, `BundleHeaderCorrupt`, and `NonFinitePosition` directly in `validatePackage`/`validateCookedBundle`. Running both Python CI and `RiggingGeometryPipelineTest` locks down all **19/19** unique deliberate-omission checks.

---

## 6. Geometry Processing: 12-Weight QEM Auto-LOD & `ColliderFitter`

Once validated, the hero mesh runs through `engine::geometry::MeshProcessor` to generate LOD0–LOD3 with **all 12 skin weights and bone IDs `> 255` preserved**, pack 64-vertex / 124-triangle GPU visibility meshlets, quantize vertices into the **44-byte `QuantizedSkinnedVertex` ABI**, and auto-fit per-bone physical hitboxes via `engine::geometry::ColliderFitter`.

### 6.1 Complete C++20 12-Weight Auto-LOD, Meshlet Packing & Hitbox Fitting

```cpp
#include "Engine/Geometry/MeshProcessor.hpp"
#include "Engine/Geometry/ColliderFitter.hpp"
#include "Engine/Core/Config.hpp"
#include <array>
#include <vector>

using namespace engine::geometry;

struct CookedHeroGeometrySet {
    std::array<QuantizedSkinnedMesh, 4> lodMeshes;
    std::array<MeshletBuildResult, 4>   lodMeshlets;
    FittedColliderSet                   hitboxes;
};

engine::fx::Result<CookedHeroGeometrySet, MeshProcError> processHeroGeometry(
    const EditableMesh& heroLod0,
    const engine::animation::SkeletonData& skeleton,
    const std::vector<std::string>& boneNames,
    const engine::core::ConfigRegistry& configs) {

    // 1. Load configs (with ProjectOverrides lifting max_bone_influences -> 12):
    auto meshCfg = *engine::core::requireConfigOrThrow(
        MeshProcessorConfig::loadDefaultConfig(configs));
    auto fitCfg  = *engine::core::requireConfigOrThrow(
        ColliderFitterConfig::loadDefaultConfig(configs));
    // meshCfg.maxBoneInfluences == 12
    // meshCfg.qemBoundaryPenaltyWeight == 1000.0f
    // meshCfg.qemUvSeamPenaltyWeight == 250.0f
    // meshCfg.qemMaterialSeamPenaltyWeight == 500.0f
    // meshCfg.qemSkinDiscontinuityPenalty == 20.0f

    CookedHeroGeometrySet out{};
    const uint32_t baseTris = static_cast<uint32_t>(heroLod0.indices.size() / 3u);
    const std::array<float, 4> lodRatios = { 1.00f, 0.50f, 0.25f, 0.10f };
    const std::array<float, 4> maxErrCm  = { 0.00f, 0.08f, 0.25f, 0.75f };

    for (size_t lod = 0; lod < 4; ++lod) {
        const EditableMesh* activeMesh = &heroLod0;
        QemSimplifyResult simplified{};

        if (lod > 0) {
            const uint32_t targetTris = std::max(128u, static_cast<uint32_t>(baseTris * lodRatios[lod]));
            // Double-precision SymMat4 quadrics + open-border/UV/material wall planes +
            // N-influence skin-weight discontinuity penalty. mergeSkinWeights retains up to
            // meshCfg.maxBoneInfluences (12) influences normalized to sum == 1.000!
            auto simpRes = simplifyQem(heroLod0, targetTris, maxErrCm[lod], meshCfg);
            if (!simpRes) return engine::fx::Result<CookedHeroGeometrySet, MeshProcError>::failure(simpRes.error());
            simplified = std::move(*simpRes);
            activeMesh = &simplified.mesh;
        }

        // 2. Pack single-material GPU meshlets (max 64 verts / 124 tris + Ritter sphere + normal cone):
        auto mltRes = buildMeshlets(*activeMesh, meshCfg);
        if (!mltRes) return engine::fx::Result<CookedHeroGeometrySet, MeshProcError>::failure(mltRes.error());
        out.lodMeshlets[lod] = std::move(*mltRes);

        // 3. Quantize to 44 B inline + 4 B/overflow CSR pool (exact totalQuantizedWeight == 65535u):
        out.lodMeshes[lod] = activeMesh->packQuantizedMesh(meshCfg.maxBoneInfluences);
    }

    // 4. Auto-fit tightest per-bone physical hitboxes (scans inline AND extraInfluences overflow slots):
    //    Verified to bind bones with IDs > 255 even when dominant weight lives in overflow slot 11!
    auto fitRes = fitSkinnedHitboxes(
        heroLod0, skeleton, boneNames, FittedShapeKind::Capsule, fitCfg);
    if (fitRes) {
        out.hitboxes = std::move(*fitRes);
    }
    return engine::fx::Result<CookedHeroGeometrySet, MeshProcError>::success(std::move(out));
}
```

### 6.2 Vertex Storage Footprint vs. Unreal Engine 5.9

| Representation | Bytes / Vertex (≤ 4 Weights) | Bytes / Vertex (12 Weights) | 100K-Vert Hero (40% @ 12-Weight) | Notes |
| --- | ---: | ---: | ---: | --- |
| **OrraMetal `QuantizedSkinnedVertex` + CSR Pool** | **44 B** | **76 B** (44 B + 8×4 B) | **5.42 MiB** | Single packed stream, 16-bit bone IDs (65,535 max), `int16` octahedral normal, exact `65535` weight sum |
| **UE 5.9 Split `FSkeletalMeshLODRenderData`** | 96–112 B | 128–144 B | ~11.8–13.4 MiB | Separate position, tangent/normal, UV, and `FGPUBaseSkinVertexFactory` bone buffers (**~2.4× larger**) |

---

## 7. Anatomical Rigging, `FullBodyIK`, `ControlRig`, `RbfCorrectives`, `Retargeter` & `CharacterWorkbench`

OrraMetal layers six composable, **zero-allocation-per-frame** rigging systems on top of the evaluated animation pose so a hero character preserves real anatomical fidelity (scapular glide, costal breathing, ballet demi-pointe foot arch roll, finger PIP/DIP tendon coupling, non-collapsing shoulders/elbows, and contact-locked feet) without brittle per-shot hacks.

### 7.1 Procedural Rig-DNA & Automated ROM Torture Audit (`AutoRigBuilder`)

Instead of hand-wiring 400+ bone constraints from scratch per character, assemble composable Rig-DNA modules with `engine::rigging::frontier::AutoRigBuilder` (`SpineModule`, `ScapulaArmModule`, `FootRollLegModule`, `CarpalHandModule`, `FacsFaceModule`, `TailTentacleModule`, `WingModule`, `MechanicalPistonModule`) and immediately execute an automated Range-of-Motion torture audit before shipping to animators:

```cpp
#include "Engine/Rigging/Frontier/AutoRigBuilder.hpp"

using namespace engine::rigging::frontier;

auto autoRigCfg = *engine::core::requireConfigOrThrow(
    AutoRigBuilderConfig::loadDefaultConfig(configs));
AutoRigBuilder builder(autoRigCfg);

// Start from calibrated human biped DNA (spine + scapula arms + foot-roll legs + carpal hands + FACS face):
RigDnaRecipe dna = AutoRigBuilder::makeBipedDnaRecipe();
BuiltRigAsset heroRig = builder.build(dna);

// Run automated extreme-pose Range-of-Motion audit:
// Detects RomFailureFlags::{VolumeCollapse, SelfIntersection, NanOrBadNormal,
// JointLimitPop, ToeContactDrift} across all articulated chains.
RomAuditOptions auditOpts{};
RomAuditReport report = builder.runRomTortureAudit(heroRig, auditOpts);
assert(report.failureFlags == RomFailureFlags::None);
```

### 7.2 Complete Zero-Allocation Runtime Rig Evaluation Stack

Every frame at 60 Hz, the hero character runs a strict deterministic order:
1. **`AnimationRetargeter`** (when sharing clips across proportions, preserving foot & hand world contacts).
2. **`AnatomicalSkeletonRig`** (2:1 Inman GH:ST scapula glide over `ThoraxEllipsoid` with `< 0.1 mm` surface error; spine & costal breathing; demi-pointe up to `72°` + Windlass arch lift + slope pronation + toe splay; carpal hand cupping `24°` + `0.67` DIP:PIP flexion coupling + CMC saddle thumb pinch).
3. **`FullBodyIKSolver`** (FABRIK 4-iter warm-start + Damped Least Squares Jacobian with `dls_damping_lambda: 0.12`, CoM balance inside `SupportPolygon`, pelvis height stiffness `0.85`, gaze stiffness `0.75`).
4. **`ControlRigInstance`** (64 B POD bytecode instructions: `AimConstraint`, `OrientConstraint`, `ParentConstraint`, `HydraulicPiston`, `TwistDistribution`, `SpringBone` using analytical `engine::graph::springMatrixExp`, `BreathingRibs`, `TorsionBone`, `LimitClamp`, `RemapScalar`).
5. **`RbfCorrectiveSolver`** (`CompactWendlandC2` kernel over `QuaternionGeodesic` distance, NEON-evaluated weights feeding either CPU `SparseDeltaMesh::applyDeltasNeon` or GPU `GpuRbfVertexDelta` buffers).
6. **Optional `PoweredAnimationRig`** (reduced-coordinate Featherstone ABA+RNEA with `8` substeps/frame and `default_gravity_comp_weight: 0.85` for physical hit recoil with mathematically exact **`0.000000 m`** joint separation).

```cpp
#include "Engine/Rigging/FullBodyIK.hpp"
#include "Engine/Rigging/ControlRig.hpp"
#include "Engine/Rigging/RbfCorrectives.hpp"
#include "Engine/Rigging/Retargeter.hpp"
#include "Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp"
#include "Engine/Rigging/Frontier/PoweredAnimationRig.hpp"

struct HeroRigRuntime {
    engine::rigging::FullBodyIKConfig                    ikCfg;
    engine::rigging::FullBodyIKWorkspace                 ikWork;
    engine::rigging::ControlRigConfig                    crCfg;
    engine::rigging::CompiledControlRig                  compiledCr;
    engine::rigging::ControlRigInstance                  crInst;
    engine::rigging::RbfCorrectivesConfig                rbfCfg;
    engine::rigging::RbfCorrectiveSolver                 rbfSolver;
    engine::rigging::frontier::AnatomicalSkeletonRigConfig anaCfg;
    engine::rigging::frontier::PoweredAnimationRig       poweredRig;

    std::vector<float> rbfWeightsScratch; // Pre-allocated once at init (0 steady allocs)

    void init(const engine::animation::SkeletonData& skel,
              const engine::core::ConfigRegistry& configs) {
        ikCfg  = *engine::core::requireConfigOrThrow(engine::rigging::FullBodyIKConfig::loadDefaultConfig(configs));
        crCfg  = *engine::core::requireConfigOrThrow(engine::rigging::ControlRigConfig::loadDefaultConfig(configs));
        rbfCfg = *engine::core::requireConfigOrThrow(engine::rigging::RbfCorrectivesConfig::loadDefaultConfig(configs));
        anaCfg = *engine::core::requireConfigOrThrow(
            engine::rigging::frontier::AnatomicalSkeletonRigConfig::loadDefaultConfig(configs));

        ikWork.prepare(skel, ikCfg);

        // Build procedural ControlRig (twist forearm, rib breathing, hair/pendant spring):
        engine::rigging::ControlRigBuilder b(crCfg);
        const uint16_t exertionReg = b.addScalarInput("exertion", 0.0f);
        b.addTwistDistribution(/*parent=*/14, /*child=*/15, /*twistBone=*/16, 0.50f);
        b.addBreathingRibs(/*thoraxBone=*/6, /*sternumBone=*/7, exertionReg);
        b.addSpringBone(/*pendantBone=*/42, /*omega=*/14.0f, /*zeta=*/0.72f);
        compiledCr = *b.compile(skel);
        crInst.bind(compiledCr, skel);

        rbfWeightsScratch.resize(rbfCfg.maxTargets, 0.0f);
    }

    // 0 heap allocations during gameplay:
    void evaluateFrame(const engine::animation::SkeletonData& skel,
                       engine::animation::PoseBuffer& pose,
                       const engine::rigging::FullBodyIKRequest& ikReq,
                       float exertion01,
                       float dtSec) {
        using namespace engine::rigging;

        // 1. Anatomical scapula glide, spine breathing, foot arch roll, carpal hand coupling:
        //    (Call solveScapulothoracicShoulder + applyShoulderToPose, solveSpineAndBreathing,
        //     solveFootArchAndMetatarsalRoll, solveCarpalHandAndFingers with character parameters.)

        // 2. Full-Body IK (CoM balance + grounded foot/hand effectors + gaze):
        FullBodyIKResult ikOut{};
        FullBodyIKSolver::solve(skel, ikReq, ikCfg, ikWork, pose, ikOut);

        // 3. ControlRig bytecode (twist, ribs, spring bones via matrix-exponential integration):
        crInst.setScalar("exertion", exertion01);
        crInst.evaluate(skel, pose, dtSec);

        // 4. Evaluate RBF pose-space corrective weights for GPU skinning buffer(4):
        rbfSolver.evaluateRots(pose, rbfWeightsScratch);
    }
};
```

### 7.3 Review-Before-Dressing With `CharacterWorkbench`

Before dressing a hero character in cloth and shaders, run animation blocking reviews directly inside `engine::tools::CharacterWorkbench` (`OrraMetal/Engine/Config/Tools/character_workbench_config.json`):

- **Unobstructed True Side View & Multi-Angle Quad:** `makeCameraPreset(WorkbenchViewPreset::TrueSideView)` (default `115.0 cm` ortho half-height, `320.0 cm` distance, `42°` FOV) and `makeMultiAngleQuadView` (side, front, 3/4 front, rear) with the 8-head proportion ruler (`head_unit_height_cm: 22.5`, `proportion_ruler_head_units: 8`).
- **Strict Separation of Approved Poses vs. Proposed Transitions:** `PoseBook::approvePose(...)` locks approved key poses (`BlockingPhase::ApprovedKey`) separately from `PoseBook::addProposedTransition(...)` (`Anticipation`, `Transfer`, `Passing`, `Contact`, `FollowThrough`, `Recovery`), and exports side-by-side numbered strips via `exportComparisonStripJson` / `exportComparisonStripCsv`.
- **Zero-Alloc Diagnostic Overlays:** `CharacterWorkbench::emitOverlays` draws joint limit heatmaps (`joint_warn_threshold: 0.7`, `joint_error_threshold: 0.95`), socket axes (`12.0 cm`), and skin-weight heatmaps supporting bone indices `> 255` and overflow weights (`skinWeightHeatmapColor`).

```cpp
#include "Engine/Tools/CharacterWorkbench.hpp"
#include "Engine/Telemetry/DebugDraw.hpp"

using namespace engine::tools;

void runHeroBlockingReviewPass(
    const engine::animation::SkeletonData& skel,
    const engine::animation::PoseBuffer&   keyPose,
    const engine::animation::PoseBuffer&   proposedTransitionPose,
    const engine::geometry::EditableMesh&  skinnedMesh,
    engine::telemetry::DebugDraw&          debugDraw,
    const engine::core::ConfigRegistry&    configs) {

    const auto wbCfg = *engine::core::requireConfigOrThrow(
        CharacterWorkbenchConfig::loadDefaultConfig(configs));
    CharacterWorkbench wb(wbCfg);

    // 1. Lock approved poses strictly apart from proposed transitions:
    PoseBook book(wbCfg);
    book.approvePose("Idle_Listening_Key01",
                     book.captureSnapshot(skel, keyPose, BlockingPhase::ApprovedKey));
    book.addProposedTransition("WalkStart_Transfer_03",
                               book.captureSnapshot(skel, proposedTransitionPose, BlockingPhase::Transfer));

    // Export numbered comparison strip for offline director review:
    const std::string stripJson = book.exportComparisonStripJson();
    const std::string stripCsv  = book.exportComparisonStripCsv();
    (void)stripJson;
    (void)stripCsv;

    // 2. Build true unobstructed side view + 4-pane multi-angle wireframe quad:
    const auto sideCam  = wb.makeCameraPreset(WorkbenchViewPreset::TrueSideView);
    const auto quadView = wb.makeMultiAngleQuadView();
    (void)sideCam;
    (void)quadView;

    // 3. Emit zero-alloc proportion ruler, joint limit heatmap, socket axes, and 12-weight heatmap:
    wb.emitOverlays(skel, proposedTransitionPose, skinnedMesh, debugDraw);
}
```

### 7.4 Cross-Proportion Retargeting (`AnimationRetargeter`) & Physical Hit Recoil (`PoweredAnimationRig`)

When retargeting motion capture or shared studio clips across different character heights/limb ratios without sliding hands or floating feet, initialize `engine::rigging::AnimationRetargeter` once and run `retargetFrame` with zero steady-state heap allocations:

```cpp
#include "Engine/Rigging/Retargeter.hpp"
#include "Engine/Rigging/Frontier/PoweredAnimationRig.hpp"

using namespace engine::rigging;
using namespace engine::rigging::frontier;

void retargetAndApplyPhysicalHitRecoil(
    const engine::animation::SkeletonData& srcSkel,
    const engine::animation::SkeletonData& heroSkel,
    const engine::animation::PoseBuffer&   srcPose,
    engine::animation::PoseBuffer&         heroPose,
    const RetargetFrameHints&              contactHints,
    const engine::core::ConfigRegistry&    configs,
    float                                  dtSec) {

    // 1. Proportion-preserving retargeting with world-space foot & hand contact pinning:
    const auto rtCfg = *engine::core::requireConfigOrThrow(
        RetargeterConfig::loadDefaultConfig(configs));
    AnimationRetargeter retargeter(rtCfg);
    RetargetWorkspace rtWork{};

    std::vector<BoneChainMapping> chains = {
        { SemanticChainKind::Spine,     "pelvis",     "chest"      },
        { SemanticChainKind::LeftLeg,   "thigh_l",    "foot_l"     },
        { SemanticChainKind::RightLeg,  "thigh_r",    "foot_r"     },
        { SemanticChainKind::LeftArm,   "upperarm_l", "hand_l"     },
        { SemanticChainKind::RightArm,  "upperarm_r", "hand_r"     },
    };
    retargeter.initialize(srcSkel, heroSkel, chains, rtWork);
    // Preserves stride ratio [0.35..3.0], foot floor Z (0.0 cm), and hand contact pins (0 allocs):
    retargeter.retargetFrame(srcSkel, heroSkel, srcPose, contactHints, rtWork, heroPose);

    // 2. Reduced-coordinate Featherstone ABA+RNEA powered rig (0.000000 m joint separation):
    const auto powCfg = *engine::core::requireConfigOrThrow(
        PoweredAnimationRigConfig::loadDefaultConfig(configs));
    PoweredAnimationRig powered(powCfg);
    powered.initialize(heroSkel);
    powered.setGlobalEffortScale(1.0f);   // Scales PD motor gain smoothly under fatigue
    powered.setSlickGroundFactor(0.15f);  // Modulates stance grip on wet cobble / black ice
    powered.setStanceEnabled(true);

    // Blend upper-body physical recoil on strike without losing lower-body footing:
    powered.setLinkPhysicsBlend(/*chestLink=*/6, 0.85f);
    powered.applyStrikeImpulse(/*chestLink=*/6, /*impulseNs=*/{ -38.0f, 6.0f, -4.0f });
    powered.step(heroSkel, heroPose, dtSec); // 8 substeps/frame, default_gravity_comp_weight 0.85
}
```

### 7.5 Authoring Rig Metadata & RBF Drivers Programmatically in Blender 4.x+

To prevent human typos when setting up 400+ bone mechanical joint limits and RBF corrective definitions across dozens of characters, drive the custom properties consumed by `Tools/BlenderBridge/orra_blender_bridge.py` from a small Blender Python rig-tagging pass before exporting:

```python
# Run inside Blender 4.x+ before invoking Tools/BlenderBridge/orra_blender_bridge.py
import json
import math
import bpy

def tag_hero_rig_for_orra(armature_name: str) -> None:
    arm_obj = bpy.data.objects[armature_name]
    pose_bones = arm_obj.pose.bones

    # Tag mechanical joint kinds and anatomical limits (radians; validated by JointLimitInverted canary):
    hinge_specs = {
        "forearm_l": (0.0, math.radians(146.0)),
        "forearm_r": (0.0, math.radians(146.0)),
        "shin_l":    (0.0, math.radians(150.0)),
        "shin_r":    (0.0, math.radians(150.0)),
    }
    for bone_name, (lo_rad, hi_rad) in hinge_specs.items():
        if bone_name in pose_bones:
            pb = pose_bones[bone_name]
            pb["orra_joint_kind"] = "hinge"
            pb["orra_hinge_min_rad"] = lo_rad
            pb["orra_hinge_max_rad"] = hi_rad

    ball_specs = {
        "upperarm_l": (math.radians(95.0), math.radians(85.0), math.radians(-65.0), math.radians(85.0)),
        "upperarm_r": (math.radians(95.0), math.radians(85.0), math.radians(-85.0), math.radians(65.0)),
        "thigh_l":    (math.radians(120.0), math.radians(55.0), math.radians(-40.0), math.radians(45.0)),
        "thigh_r":    (math.radians(120.0), math.radians(55.0), math.radians(-45.0), math.radians(40.0)),
    }
    for bone_name, (sy, sz, tmin, tmax) in ball_specs.items():
        if bone_name in pose_bones:
            pb = pose_bones[bone_name]
            pb["orra_joint_kind"] = "ball_and_socket"
            pb["orra_swing_y_rad"] = sy
            pb["orra_swing_z_rad"] = sz
            pb["orra_twist_min_rad"] = tmin
            pb["orra_twist_max_rad"] = tmax

    # Attach RBF pose-space corrective solvers directly on the armature (checked by MissingCorrectiveTarget):
    arm_obj["orra_rbf_solvers_json"] = json.dumps([
        {
            "name": "shoulder_l_deltoid_corrective",
            "driver_bone": "upperarm_l",
            "kernel": "wendland_c2",
            "distance_metric": "quaternion_geodesic",
            "radius": 1.25,
            "targets": ["corr_shoulder_l_raise_90", "corr_shoulder_l_fwd_90", "corr_shoulder_l_back_45"],
        },
        {
            "name": "hip_l_pelvis_pleat_corrective",
            "driver_bone": "thigh_l",
            "kernel": "wendland_c2",
            "distance_metric": "quaternion_geodesic",
            "radius": 1.25,
            "targets": ["corr_hip_l_flex_110", "corr_hip_l_abduct_45"],
        },
    ])

    # Mark watertight body mesh for strict closed-manifold checking:
    if "HeroBody_LOD0" in bpy.data.objects:
        bpy.data.objects["HeroBody_LOD0"]["orra_closed_mesh"] = True
```

---

## 8. GPU Hybrid DQS Skinning, Self-Contact Bulge, FACS Facial Rig & INT8 `NeuralTissueDeformer`

### 8.1 GPU Hybrid DQS/LBS + Self-Contact + RBF + Wrinkle Strain (`GpuSkinningAndMicroDeform`)

Linear Blend Skinning (LBS) suffers from "candy-wrapper" volume collapse (`> 60%` cross-sectional loss) at 130° elbow/knee flexion and wrist pronation. OrraMetal's single-pass Metal compute kernel `gpuSkinAndMicroDeformKernel` evaluates:
- **Hybrid Dual-Quaternion + LBS Skinning** per vertex (`posAndDqsWeight.w`, default `1.0` DQS, `>= 98%` volume retention across full ROM) across **inline 4 + arbitrary overflow weights** (up to 12+ influences via `[[buffer(8)]]`).
- **Sparse RBF Corrective Deltas** (`[[buffer(3)]]` + `[[buffer(4)]]`).
- **Analytical Limb Self-Contact Bulge** (`[[buffer(5)]]`: forearm-on-biceps, calf-on-hamstring; onset `110°`, full `145°`, `default_lateral_bulge_gain: 0.52`, `max_bulge_cm: 2.8`, guaranteeing **`0.0000 cm` interpenetration**).
- **Edge-Strain Micro-Wrinkle Packing** (`wrinkle_compress_range: 0.18`, `wrinkle_stretch_range: 0.22`) written into `GpuSkinVertexOutput.posAndEdgeStrain.w` and `normAndWrinkle.w` to directly drive dynamic normal-map compression/stretch wrinkles in `AaaShadingModels`.

#### Exact Metal Kernel Buffer Table (`GpuSkinningAndMicroDeform.metal`)

| Metal Slot | C++ / MSL Type | Struct Size | Purpose |
| --- | --- | ---: | --- |
| `[[buffer(0)]]` | `const device GpuSkinVertexInput*` | **48 B** | `posAndDqsWeight`, `normAndThickness`, `packedSkin` (4 inline bone IDs + 4 UNORM16 weights) |
| `[[buffer(1)]]` | `const device GpuSkinVertexEdgeCorr*` | **48 B** | `neighborA/B`, `restLenA/B`, `corrOffset/Count`, `extraInfOffset/Count`, `contactRegionId`, `bulgeCompliance` |
| `[[buffer(2)]]` | `const device GpuBoneSkinTransform*` | **80 B** | `dqReal`, `dqDual`, `lbsRow0`, `lbsRow1`, `lbsRow2` (per bone, up to `max_bones: 512`) |
| `[[buffer(3)]]` | `const device GpuRbfVertexDelta*` | **16 B** | Sparse RBF vertex displacement deltas (`compiledSparseRbfDeltasForGpu`) |
| `[[buffer(4)]]` | `const device float*` | 4 B | Live RBF pose weights evaluated by `RbfCorrectiveSolver` |
| `[[buffer(5)]]` | `const device GpuSelfContactPair*` | **64 B** | Active hinge self-contact pairs (`buildLimbHingeContactPair`) |
| `[[buffer(6)]]` | `device GpuSkinVertexOutput*` | **32 B** | Deformed `posAndEdgeStrain` + `normAndWrinkle` |
| `[[buffer(7)]]` | `constant GpuSkinDispatchParams&` | **64 B** | Counts + `GpuSkinFlagBits` (`ForcePureLbs`, `EnableSelfContact`, `EnableEdgeStrain`, `EnableRbfDeltas`) |
| `[[buffer(8)]]` | `const device GpuSkinInfluenceEntry*` | **4 B** | CSR overflow skin weights (`uint16_t boneIndex`, `uint16_t weightUnorm16`) for 5..12+ weights |

#### Objective-C++ / Metal Dispatch Snippet
```objc++
#import <Metal/Metal.h>
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"

using namespace engine::rigging::frontier;

void encodeHeroGpuSkinning(
    id<MTLComputeCommandEncoder> enc,
    id<MTLComputePipelineState>  skinPso,
    const GpuSkinDispatchParams& params,
    id<MTLBuffer> inVertsBuf,       // buffer(0)
    id<MTLBuffer> inEdgeCorrBuf,    // buffer(1)
    id<MTLBuffer> bonePaletteBuf,   // buffer(2) — UMA zero-copy updated by buildSkinBonePalette
    id<MTLBuffer> rbfDeltasBuf,     // buffer(3)
    id<MTLBuffer> rbfWeightsBuf,    // buffer(4)
    id<MTLBuffer> contactPairsBuf,  // buffer(5)
    id<MTLBuffer> outVertsBuf,      // buffer(6)
    id<MTLBuffer> extraInfBuf) {    // buffer(8) — 12-weight CSR overflow pool
    [enc setComputePipelineState:skinPso];
    [enc setBuffer:inVertsBuf      offset:0 atIndex:0];
    [enc setBuffer:inEdgeCorrBuf   offset:0 atIndex:1];
    [enc setBuffer:bonePaletteBuf  offset:0 atIndex:2];
    [enc setBuffer:rbfDeltasBuf    offset:0 atIndex:3];
    [enc setBuffer:rbfWeightsBuf   offset:0 atIndex:4];
    [enc setBuffer:contactPairsBuf offset:0 atIndex:5];
    [enc setBuffer:outVertsBuf     offset:0 atIndex:6];
    [enc setBytes:&params length:sizeof(params) atIndex:7];
    [enc setBuffer:extraInfBuf     offset:0 atIndex:8];

    const NSUInteger tgWidth = std::min<NSUInteger>(256, skinPso.maxTotalThreadsPerThreadgroup);
    [enc dispatchThreads:MTLSizeMake(params.vertexCount, 1, 1)
       threadsPerThreadgroup:MTLSizeMake(tgWidth, 1, 1)];
}
```
*Performance verified on Apple M5 Max (`FrontierRiggingTest.mm`): **100,000 vertices in `< 0.15 ms` GPU p50**, CPU↔GPU parity `< 1e-4 cm`, `>= 98%` joint volume retention.*

### 8.2 FACS Facial Rig, Goertzel Audio Lip-Sync & VOR Eye Stabilization (`FacialRigSystem`)

`engine::rigging::frontier::FacialRigSystem` (`facial_rig_system_config.json`) runs 40 builtin `FacsActionUnit` channels (48 configurable slots), 8 anatomical combo rules (e.g., `AU6 × AU12` Duchenne smile), zero-allocation Goertzel F1/F2 formant extraction (`AudioFormantVisemeDriver`) for real-time speech lip-sync, vestibulo-ocular reflex (`VOR gain = 0.92`) keeping eyes locked during head turns, asymmetric blinks (`70 ms` close / `12 ms` hold / `160 ms` open), and sticky lip-seal release pop:

```cpp
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"

using namespace engine::rigging::frontier;

auto faceCfg = *engine::core::requireConfigOrThrow(
    FacialRigSystemConfig::loadDefaultConfig(configs));
FacialRigSystem faceRig(faceCfg);

FacialEvalInput  in  = faceRig.makeInput();
FacialEvalOutput out = faceRig.makeOutput();

// Feed 48 kHz live dialogue PCM directly into zero-alloc Goertzel F1/F2 viseme extractor:
faceRig.ingestAudioBlock(dialogueSamples48k, /*sampleCount=*/256, /*sampleRateHz=*/48000.0f);

// Independent facial timing — resting gaze, breath, and blink stay alive without overwriting body rig:
in.dtSec = 1.0f / 60.0f;
in.headAngularVelRadSec = headAngVel; // Drives VOR counter-rotation (gain 0.92)
in.gazeTargetWorldCm    = lookAtPosCm;
in.exertion01           = simExertion; // Modulates nostril flare (AU38) & parted-lip breathing
faceRig.evaluate(in, out);             // 0 heap allocations; writes final AU weights + eye/eyelid rotations
```

### 8.3 Sub-Millimeter Garment & Tissue Secondary Deform (`NeuralTissueDeformer`)

Where UE 5.9's ML Deformer consumes `50–200 MiB` per character, `engine::rigging::frontier::NeuralTissueDeformer` compresses an offline FEM/cloth/muscle simulation into a **`< 128 KiB` INT8-quantized 2-hidden-layer LeakyReLU MLP (`48 → 48 → 12` PCA modes, `kNeuralLeakyReluSlope = 0.1f`) + INT8 PCA basis** (`max_memory_budget_bytes: 262144` = 256 KiB cap), achieving **`< 0.5 mm` held-out RMSE** in **`< 0.10 ms` GPU p50** on M5 Max (**`> 600×` smaller than UE 5.9**):

#### Exact Metal Kernel Buffer Tables (`NeuralTissueDeformer.metal`)

| Pass | Kernel Entry Point | Metal Bindings |
| --- | --- | --- |
| **Pass 1: MLP Inference** | `neuralTissueEvalMlpKernel` | `buffer(0)` `poseFeatures`, `buffer(1)` `mlpWeightsInt8`, `buffer(2)` `mlpScaleBias`, `buffer(3)` `outModeWeights`, `buffer(4)` `NeuralTissueUniforms` (64 B), **`threadgroup(0)` `tgScratch`** (`asset.requiredGpuThreadgroupBytes()`) |
| **Pass 2: PCA Vertex Reconstruct** | `neuralTissueReconstructKernel` | `buffer(0)` `meanDeltaQ` (`NeuralChar4*`), `buffer(1)` `pcaBasisQ` (`NeuralChar4*`), `buffer(2)` `modeScales`, `buffer(3)` `modeWeights`, `buffer(4)` `outDisplacements` (`float4*`), `buffer(5)` `NeuralTissueUniforms` |

```objc++
#include "Engine/Rigging/Frontier/NeuralTissueDeformer.hpp"

using namespace engine::rigging::frontier;

void encodeNeuralTissueDeform(
    id<MTLComputeCommandEncoder> enc,
    id<MTLComputePipelineState>  mlpPso,
    id<MTLComputePipelineState>  reconPso,
    const NeuralTissueAsset&     asset,
    const NeuralTissueUniforms&  u,
    id<MTLBuffer> poseFeatBuf, id<MTLBuffer> mlpWBuf, id<MTLBuffer> mlpSbBuf,
    id<MTLBuffer> modeWeightsBuf, id<MTLBuffer> meanQBuf, id<MTLBuffer> pcaBasisQBuf,
    id<MTLBuffer> modeScalesBuf, id<MTLBuffer> outDisplBuf) {

    // Pass 1: Evaluate INT8 MLP in single threadgroup using on-chip SRAM scratch:
    [enc setComputePipelineState:mlpPso];
    [enc setBuffer:poseFeatBuf    offset:0 atIndex:0];
    [enc setBuffer:mlpWBuf        offset:0 atIndex:1];
    [enc setBuffer:mlpSbBuf       offset:0 atIndex:2];
    [enc setBuffer:modeWeightsBuf offset:0 atIndex:3];
    [enc setBytes:&u length:sizeof(u) atIndex:4];
    [enc setThreadgroupMemoryLength:asset.requiredGpuThreadgroupBytes() atIndex:0];
    [enc dispatchThreadgroups:MTLSizeMake(1, 1, 1)
        threadsPerThreadgroup:MTLSizeMake(64, 1, 1)];

    // Pass 2: Reconstruct per-vertex residual displacements (add onto DQS output):
    [enc setComputePipelineState:reconPso];
    [enc setBuffer:meanQBuf       offset:0 atIndex:0];
    [enc setBuffer:pcaBasisQBuf   offset:0 atIndex:1];
    [enc setBuffer:modeScalesBuf  offset:0 atIndex:2];
    [enc setBuffer:modeWeightsBuf offset:0 atIndex:3];
    [enc setBuffer:outDisplBuf    offset:0 atIndex:4];
    [enc setBytes:&u length:sizeof(u) atIndex:5];
    [enc dispatchThreads:MTLSizeMake(u.vertexCount, 1, 1)
       threadsPerThreadgroup:MTLSizeMake(128, 1, 1)];
}
```

---

## 9. Runtime Animation: `AnimGraphCompiler`, `LearnedMotionMatching`, `LocomotionWarping` & Modifiers

Hero locomotion combines responsive motion matching (or a `< 128 KiB` INT8/FP16 `LearnedMotionNetwork` running in `< 5.0 µs/char`), compiled state-machine blending (`AnimGraphCompiler`, 48 B `AnimOp` PODs), C1 pose inertialization (`PoseInertializer`, `default_inertialize_duration_sec: 0.18`), zero-skate foot locking (`FootContactLocker`, `0.00 mm` skate), stride/orientation warping, and simulation-driven exertion lean & notifies.

```cpp
#include "Engine/Animation/AnimationRuntime.hpp"
#include "Engine/Animation/Frontier/AnimGraphCompiler.hpp"
#include "Engine/Animation/Frontier/LearnedMotionMatching.hpp"
#include "Engine/Animation/Frontier/LocomotionWarping.hpp"
#include "Engine/Animation/Frontier/ProceduralAnimationModifiers.hpp"

using namespace engine::animation;
using namespace engine::animation::frontier;

struct HeroAnimationPipeline {
    AnimGraphInstance          graph;
    LearnedMotionNetwork       lmmNet;
    LearnedMotionState         lmmState;
    LearnedMotionWorkspace     lmmWork;
    PoseInertializer           inertializer;
    FootContactLocker          footLocker;
    TrajectoryPredictor        trajPredictor;
    ExertionPostureModifier    exertionMod;
    AnimNotifyEvaluator        notifyEval;
    PoseBuffer                 locoPose;
    PoseBuffer                 upperBodyPose;

    // Steady-state 60 Hz hero locomotion + upper-body masking (0 heap allocations):
    void step(const SkeletonData& skel,
              const LocomotionRigDef& rigDef,
              const engine::events::EventRuntime& eventRt,
              float moveSpeedCmS, float desiredYawRad, float headingRad,
              float simExertion01, float breathPhaseRad, float dtSec,
              PoseBuffer& outFinalPose) {

        // 1. Predict 0.2s / 0.4s / 0.6s trajectory horizons via critically-damped springs:
        trajPredictor.update(moveSpeedCmS, desiredYawRad, dtSec);

        // 2. Evaluate Learned Motion Matching (< 5.0 us/char, ARM64 vdotq_s32 NEON):
        lmmNet.stepCharacter(lmmState, trajPredictor.currentFeatures(), lmmWork, locoPose);

        // 3. Evaluate compiled AnimGraph (Delaunay 2D BlendSpace + upper-body masked combat/idle):
        graph.setParam("speed_cm_s", moveSpeedCmS);
        graph.setParam("exertion",   simExertion01);
        graph.evaluate(skel, dtSec, upperBodyPose);

        // 4. Inertialize discontinuous state switches smoothly (0.18s C1 Hermite/Spring):
        inertializer.apply(skel, dtSec, locoPose);

        // 5. Orientation warp (max 65 deg, backward flip 105 deg) + Stride warp (0.3x-1.6x):
        applyOrientationWarp(skel, rigDef, desiredYawRad - headingRad, locoPose);
        applyStrideWarp(skel, rigDef, moveSpeedCmS, locoPose);

        // 6. Two-bone foot-lock IK with automatic pelvis drop (0.00 mm skating):
        footLocker.updateAndSolve(skel, rigDef, dtSec, locoPose);

        // 7. Layer upper-body masked pose + simulation-driven banking/breathing/fatigue lean:
        blendPosesMasked(skel, locoPose, upperBodyPose, /*upperBodyMask=*/0, 1.0f, outFinalPose);
        exertionMod.updateAndApply(skel, moveSpeedCmS, desiredYawRad, simExertion01,
                                   breathPhaseRad, dtSec, outFinalPose);

        // 8. Emit disjoint half-open footstep/foley/audio notifies onto EventBus (0 allocs):
        notifyEval.evaluateAndEmit(eventRt, /*prevTime=*/0.0f, /*currTime=*/dtSec);
    }
};
```

> **Crowd Fallback:** Non-hero background characters in the same scene automatically step through `CrowdAnimBatcher` (4 LOD tiers, **1,024 characters in `< 0.5 ms` p50 on 18 cores**, Tier-3 `< 5 ns/char`, `>= 100×` less memory than UE 5.9's `200 MiB` crowd stack) with `1T == 18T` bitwise determinism.

---

## 10. 4K 60 FPS Hero Shading: Marschner Hair, Burley SSS, `SubstrateMaterial`, `WeatheringField` & `GlintPolarizedVrs`

Every visual feature required for film-caliber hero rendering is **default-on** in OrraMetal and driven by one unified **64-byte `GpuMaterialRecord`** (zero material duplication between renderer, reflections, physics friction, acoustic absorption, and AI perception).

### 10.1 Unified Hero Surface Stack: `SubstrateMaterial` + `WeatheringField`

Each hero surface (skin, wool coat, silk brocade, leather boot, tempered steel blade, gold filigree) is authored as a **128-byte (1-cache-line) `SubstrateStack`** of 5 physical slabs:
1. `BaseSubstrateSlab` (32 B — 16 calibrated presets: `kSubstrateHumanSkin=8`, `kSubstrateSilkBrocade=6`, `kSubstrateWetWool=7`, `kSubstrateTemperedSteel=4`, `kSubstrateGold=5`, `kSubstrateForgedIron=3`).
2. `OxideOrPatinaSlab` (32 B — `Rust`, `Verdigris`, `Patina`, `Tarnish`, `PaintCoat`).
3. `DepositSlab` (16 B — `Mud`, `Snow`, `Dust`, `MossLichen`, `SootChar`).
4. `LiquidFilmSlab` (24 B — `Rainwater`, `OilSlick`, `Brine` with Washburn imbibition + Airy thin-film).
5. `FrostCrustSlab` (24 B — UNESCO brine freezing + thermal char).

`weatheringEvolveBatchKernel` evolves all 5 slabs against live `LocationContext` (64 B) and `WeatheringEnvironment` (96 B) and emits the **64-byte `GpuMaterialRecord`**. Notice that rain/wetness stays strictly conditional on the active `WeatheringEnvironment` (dry scenes keep `LiquidFilmKind::None`, zero forced wetness).

### 10.2 Default-ON 7-Lobe `AaaShadingModels` (Marschner Hair + Separable Burley SSS)

All 7 lobes in `OrraMetal/Engine/Config/Render/Visuals/aaa_shading_models_config.json` ship enabled by default and pass GPU White-Furnace energy conservation (`E <= 1.005`):

| Lobe Bit (`texLobeParams.a`) | Material Feature | Calibrated Hero Defaults | Physical Implementation |
| --- | --- | --- | --- |
| `kAaaLobeBasePbr (1<<0)` | Base dielectric/conductor | Kulla-Conty `33×17` Smith GGX LUT | Multi-scattering energy compensation (`E <= 1.000`) |
| `kAaaLobeAnisotropic (1<<1)` | Brushed steel, satin, hair | `texTangentAniso` world tangent | Burley stretched GGX anisotropic NDF |
| `kAaaLobeSubsurface (1<<2)` | Human skin (face/hands/ears) | `sss_mean_free_path_mm: [3.67, 1.37, 0.68]`, `sss_depth_edge_cm: 1.25`, `sss_tap_radius: 7`, `skin_f0: 0.028`, `skin_sebum_weight: 0.15`, `skin_sebum_rough_scale: 2.0` | Dual-lobe specular (epidermis + sebum oil) + 2-pass separable Burley normalized diffusion in transient `RG11B10Float` (**0 MiB persistent**, `8.3 MiB` transient @ 1080p); 16×16 TG atomic early-out skips non-skin tiles; depth-edge bleed `< 1e-3` |
| `kAaaLobeMarschnerHair (1<<3)` | Hero strand groom & lashes | `hair_ior: 1.55`, `hair_cuticle_shift_rad: 0.035`, `hair_glint_weight: 0.35` | Full Marschner R / TT / TRT lobes with longitudinal cuticle shift & caustic glints; pairs with TBDR 64 B on-chip K-buffer Hair OIT (`0.213 ms` @ 4K) |
| `kAaaLobeThinFilm (1<<4)` | Eye tear-film, soap/oil, tempered metal | `thin_film_default_ior: 1.5`, `texLobeParams.r = thicknessNm` | Exact Airy spectral interference |
| `kAaaLobeClearcoat (1<<5)` | Lacquered leather, wet boots, wet lips | `clearcoat_ior: 1.5`, `texLobeParams.r = coatWeight` | Energy-conserving top dielectric coat |
| `kAaaLobeFabricSheen (1<<6)` | Velvet, wool coat, silk brocade | Charlie `17`-entry sheen LUT (`texLobeParams.g`) | Grazing-angle cloth retro-reflection & microfiber scattering |

### 10.3 Wave-Optics Micro-Glints, Polarized Reflections & DoF VRS (`GlintPolarizedVrs`)

For hero close-ups (jewelry filigree, sequined brocade, wet leather, rain-slicked flagstones, bokeh depth of field), `engine::render::wave_optics::GlintPolarizedVrsEngine` adds:
- **Discrete Stochastic Micro-Glints (`glintEvalKernel`):** **0 bytes** extra VRAM, analytical microfacet peak `> 2.5×` GGX while preserving `E <= 1.005`.
- **Brewster Polarized Transport (`polarizedTransportKernel`):** Compact `RG8Snorm` (`2 B/px`) Stokes `(q, u)` buffer capturing water/wet-skin polarization (`DoP > 0.98` at Brewster's angle, `> 95%` glare cancellation through a virtual polarizing filter).
- **Content-Adaptive Hardware VRS (`vrsClassifyTilesKernel` → `buildMetalRasterizationRateMap`):** 16×16 threadgroup conservative `simd_min` tile classifier keeping **100% of focal hero face/eye tiles at `1×1`** while dropping out-of-focus background bokeh tiles to `2×2` / `4×4` (`>= 1.8×` shading reduction via real Apple Metal `MTLRasterizationRateMap`).

### 10.4 Exact Metal Kernel Binding Map Across the Hero Frame

| Pass Order | Shader File & Kernel | Buffer Slots | Texture Slots |
| --- | --- | --- | --- |
| **1. Weathering & Substrate** | `WeatheringField.metal` :: `weatheringEvolveBatchKernel` | `b(0)` `WeatheringBatchUniforms` (192 B), `b(1)` `LocationContext*`, `b(2)` `SubstrateStack*`, `b(3)` `GpuMaterialRecord*`, `b(4)` `outEvolvedStacks` | — |
| **2. Unified 7-Lobe Shade** | `AaaShadingModels.metal` :: `aaaUnifiedShadeKernel` | `b(0)` `AaaShadingUniforms` (224 B) | `t(0)` `texDepth`, `t(1)` `texAlbedoMetal`, `t(2)` `texNormalRough`, `t(3)` `texTangentAniso`, `t(4)` `texLobeParams`, `t(5)` `outDiffuseSss`, `t(6)` `outSpecularHdr` |
| **3. Burley SSS Horiz.** | `AaaShadingModels.metal` :: `aaaSssHorizontalKernel` | `b(0)` `AaaShadingUniforms` | `t(0)` `texDiffuseSss`, `t(1)` `texDepth`, `t(2)` `outSssTemp` (`RG11B10F`) |
| **4. Burley SSS Vert.+Comp.** | `AaaShadingModels.metal` :: `aaaSssVerticalCompositeKernel` | `b(0)` `AaaShadingUniforms` | `t(0)` `texSssTemp`, `t(1)` `texDiffuseMask`, `t(2)` `texSpecularHdr`, `t(3)` `texDepth`, `t(4)` `outFinalHdr` |
| **5. Wave-Optics Glints** | `GlintPolarizedVrs.metal` :: `glintEvalKernel` | `b(0)` `GlintUniforms` (32 B), `b(1)` `GlintEvalInput*`, `b(2)` `GlintEvalOutput*` | — |
| **6. Stokes Polarization** | `GlintPolarizedVrs.metal` :: `polarizedTransportKernel` | `b(0)` `PolarizedUniforms` (80 B), `b(1)` `PolarizedSurfaceInput*`, `b(2)` `PolarizedPixelResult*` | `t(0)` `outStokesQuTex` (`RG8Snorm`), `t(1)` `outFilteredTex` (`RGBA16F`) |
| **7. VRS Tile Classify** | `GlintPolarizedVrs.metal` :: `vrsClassifyTilesKernel` | `b(0)` `VrsUniforms` (48 B), `b(1)` `depthMotion`, `b(2)` `outTileRates`, `b(3)` `statsAtomic` | — (feeds `MTLRasterizationRateMap`) |

### 10.5 Objective-C++ Hero Shading Pass Orchestration

```objc++
#include "Engine/Materials/SubstrateMaterial.hpp"
#include "Engine/Materials/WeatheringField.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.hpp"
#include "Engine/Render/WaveOptics/GlintPolarizedVrs.hpp"

void encodeHeroShadingPasses(
    id<MTLCommandBuffer> cmdBuf,
    engine::materials::WeatheringFieldEngine&              weatheringGpu,
    engine::render::visuals::AaaShadingModelsPipeline&     aaaPipe,
    engine::render::wave_optics::GlintPolarizedVrsEngine&  waveOptics,
    const engine::render::visuals::AaaShadingUniforms&     aaaUniforms,
    id<MTLTexture> texDepth, id<MTLTexture> texAlbedoMetal,
    id<MTLTexture> texNormalRough, id<MTLTexture> texTangentAniso,
    id<MTLTexture> texLobeParams, id<MTLTexture> texDiffuseSss,
    id<MTLTexture> texSpecularHdr, id<MTLTexture> texSssTemp,
    id<MTLTexture> texFinalHdr) {

    // 1. Evolve 5-layer SubstrateStack weathering into 64 B bindless GpuMaterialRecords:
    weatheringGpu.evaluateBatchGpu(cmdBuf);

    // 2. Unified 7-lobe shading (Base PBR + Aniso + Skin Diffuse/Sebum + Marschner Hair
    //    + ThinFilm + Clearcoat + Fabric Sheen):
    aaaPipe.encodeUnifiedShade(cmdBuf, aaaUniforms,
                               texDepth, texAlbedoMetal, texNormalRough,
                               texTangentAniso, texLobeParams,
                               texDiffuseSss, texSpecularHdr);

    // 3. Separable Burley Subsurface Scattering (transient RG11B10Float; 16x16 TG early-out
    //    skips non-skin pixels automatically, zero depth-edge bleeding across silhouettes):
    aaaPipe.encodeSeparableBurleySss(cmdBuf, aaaUniforms,
                                     texDiffuseSss, texSpecularHdr, texDepth,
                                     texSssTemp, texFinalHdr);

    // 4. Wave-optics micro-glints (0 extra VRAM) + Stokes polarization + DoF VRS classification:
    waveOptics.encodeGlintEval(cmdBuf);
    waveOptics.encodePolarizedPass(cmdBuf);
    waveOptics.encodeVrsClassify(cmdBuf);
}
```

---

## 11. Ready-to-Drop Hero Character `ORRA_CONFIG_OVERRIDES` Profile

Drop these minimal partial JSON overlays into `Overrides/HeroCharacter/` and launch with `ORRA_CONFIG_OVERRIDES=Overrides/HeroCharacter` to activate the complete 400-bone, 12-weight, neural-deformed, 4K 60 FPS hero pipeline with zero engine code edits:

```jsonc
// Overrides/HeroCharacter/Cooker/asset_validator_config.json
{
  "schema_version": 1,
  "max_bone_influences": 12,
  "reject_osl_shader_nodes": true,
  "reject_open_edges_on_closed_meshes": true,
  "reject_non_manifold_edges": true,
  "reject_orphan_bundle_assets": true
}

// Overrides/HeroCharacter/Geometry/mesh_processor_config.json
{
  "schema_version": 1,
  "max_bone_influences": 12,
  "qem_skin_discontinuity_penalty": 20.0
}

// Overrides/HeroCharacter/Rigging/Frontier/gpu_skinning_and_micro_deform_config.json
{
  "schema_version": 1,
  "max_bones": 512,
  "max_bone_influences": 12,
  "default_dqs_blend": 1.0,
  "enable_multi_segment_twist": true,
  "enable_self_contact": true,
  "enable_edge_strain_wrinkles": true
}

// Overrides/HeroCharacter/Rigging/Frontier/neural_tissue_deformer_config.json
{
  "schema_version": 1,
  "default_hidden1_dim": 48,
  "default_hidden2_dim": 48,
  "default_pca_modes": 12,
  "max_memory_budget_bytes": 262144,
  "default_global_blend": 1.0
}

// Overrides/HeroCharacter/Materials/substrate_material_config.json
{
  "schema_version": 1,
  "enabled_by_default": true,
  "initial_table_capacity": 512,
  "max_bindless_records": 65536,
  "compiler": {
    "reject_osl_nodes": true,
    "max_subgraph_depth": 16
  }
}

// Overrides/HeroCharacter/Render/Visuals/aaa_shading_models_config.json
{
  "schema_version": 1,
  "sss_mean_free_path_mm": [3.67, 1.37, 0.68],
  "sss_depth_edge_cm": 1.25,
  "sss_tap_radius": 7,
  "skin_f0": 0.028,
  "skin_sebum_weight": 0.15,
  "hair_ior": 1.55,
  "hair_cuticle_shift_rad": 0.035,
  "hair_glint_weight": 0.35
}
```

---

## 12. Apple M5 Max Frame-Time & Memory Budget Scorecard vs. UE 5.9

All figures below come directly from OrraMetal's enforced test suites (`RiggingGeometryPipelineTest.cpp`, `FrontierRiggingTest.mm`, `FrontierAnimationTest.cpp`, `DefaultVisualsReflectionsTest.mm`, `SubstrateMaterialsTest.mm`, `FrontierVisuals2030Test.mm`) on **Apple M5 Max (18C CPU / 40C GPU / 128 GiB UMA @ 546 GB/s)**:

| Pipeline Stage | OrraMetal M5 Max Budget | OrraMetal Memory Footprint | UE 5.9 Reference | Efficiency Advantage |
| --- | --- | --- | --- | --- |
| **Warm Incremental Asset Cook** | `< 5.0 ms` (`0.77 ms` cold-cached) | `0` heap allocs on `CookBundleView::open` | 150–900 ms UAsset cook/PostLoad | **> 30× faster** |
| **12-Weight Quantized Skinned Mesh (100K verts)** | Zero-copy UMA buffer bind | **44 B/vert** (+ 4 B/overflow weight) | 96–144 B/vert split buffers | **~2.4× smaller** |
| **Hero Locomotion (`LearnedMotionMatching` + `AnimGraph`)** | **`< 5.0 µs/char`** (0 heap allocs) | **`< 128 KiB`** INT8/FP16 network | ~96 MiB Motion Matching DB + 256 KiB AnimBP | **`>= 50×` smaller** |
| **Anatomical Rig + FullBodyIK + ControlRig + FACS + PoweredRig** | `>= 4.0×` 18-core batch scaling (0 allocs) | **>= 100× smaller** than UE Rig+ML+Physics | ~132 MiB (ControlRig + MetaHuman + Chaos) | **`>= 100×` smaller** |
| **GPU Hybrid DQS + RBF + Self-Contact + Wrinkles (100K verts)** | **`< 0.15 ms` GPU p50** (`< 1e-4 cm` parity) | Full Hero stack **>= 15× less memory** | ~324 MiB (Full UE 5.9 Hero stack) | **`>= 15×` smaller** |
| **INT8 `NeuralTissueDeformer` (MLP + PCA)** | **`< 0.10 ms` GPU p50** (`< 0.5 mm` RMSE) | **`< 128 KiB`** (256 KiB config cap) | 50–200 MiB UE ML Deformer | **`> 600×` smaller** |
| **Unified `SubstrateMaterial` + `WeatheringField` (65,536 surfaces)** | `> 6.0×` 18-core scaling; 546 GB/s UMA | **`64 B/mat`** (`4.00 MiB` @ 65,536) | 1,024–1,632 B/mat (`64–102 MiB`) | **`16×–25.5×` smaller** |
| **7-Lobe `AaaShadingModels` + Burley SSS + TBDR Hair OIT** | Burley SSS + Hair OIT (`0.213 ms` @ 4K) | **0 MiB persistent**, `8.3 MiB` transient @ 1080p | 640 MiB (1080p) / 1,180 MiB (4K) full stack | **`>= 10×` less VRAM** |
| **Wave-Optics Glints + Stokes Polarizer + DoF VRS** | `>= 1.8×` tile shading reduction | Glints **`0 B`**, Stokes `2 B/px` (`1.76 MiB` @ 720p) | No native wave-optics / ~512–768 MiB visuals | **`>= 10×` less VRAM** |

---

## 13. Studio Ship-Readiness Verification Checklist

Before declaring a hero character ready for playable gameplay and cinematics (single-character parity — no preview substitutes):

- [ ] **Coordinate & Winding Parity:** Maya assets exported with `R_x(+90°)` (`det = +1`); closed-mesh signed volume positive; zero inverted normals.
- [ ] **12-Weight & Bone ID > 255 Integrity:** `max_bone_influences: 12` override active across `AssetValidator`, `MeshProcessor`, and `GpuSkinningMicroDeform`; QEM LOD1–LOD3 keep `totalQuantizedWeight == 65535u` and `ColliderFitter` hits overflow bones.
- [ ] **Zero-OSL Compliance:** All 5 OSL gates pass (`orra_blender_bridge.py` / `orra_maya_bridge.py`, `validate-cooked-assets.py`, `MaterialGraphCompiler::compile`, and `bash Tools/check-nell-shaders-mac.sh` on Metal GPU — never Cycles CPU).
- [ ] **18-Canary Deliberate-Omission Gate:** `Tools/orra validate --interchange ... --bundle ... --run-canaries` exits `0` with all **18 Python canaries** catching their injected mutations (`18/18 PASS`), and `RiggingGeometryPipelineTest` passes all **11 C++ canaries** (`11/11 PASS`).
- [ ] **Live-Bridge Atomic Sync Verified:** Editing a shader node or RBF target triggers incremental `changed_channels` update over `AF_UNIX` without touching unchanged channels (`skipped_unchanged: true` on no-op saves).
- [ ] **Anatomical ROM & Blocking Review:** `AutoRigBuilder::runRomTortureAudit` returns `RomFailureFlags::None`; `CharacterWorkbench` side-view + multi-angle wireframe approved poses locked in `PoseBook` before final dressing.
- [ ] **Deformation & Contact Audits:** DQS volume retention `>= 98%`, limb self-contact penetration `0.0000 cm`, `NeuralTissueDeformer` RMSE `< 0.5 mm`, `FootContactLocker` skating `0.00 mm`, Featherstone powered-rig joint separation `0.000000 m`.
- [ ] **Energy Conservation & Visual Parity:** GPU White-Furnace `E <= 1.005` across all 7 `AaaShadingModels` lobes and `E <= 1.000` on `SubstrateMaterial`; Burley SSS depth-edge bleed `< 1e-3`; focal hero face/eye tiles remain `1×1` under DoF VRS; rain/wetness strictly conditional on `WeatheringEnvironment`.
- [ ] **Zero Steady-State Allocations & Config Mirror Clean:** `0` heap allocs across animation, IK, ControlRig, RBF, FACS, and `CookBundleView::open`; `Tools/orra mirror` reports `violations=0`.
