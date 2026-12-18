# OrraMetal Rigging, Procedural Geometry & Character Workbench Reference Manual

> **Scope:** Authoritative AAA studio engineering reference for OrraMetal's core rigging, arbitrary-influence procedural geometry, automatic collider fitting, and in-engine animation-blocking workbench stack:
> - `OrraMetal/Engine/Rigging/FullBodyIK.hpp` (`namespace engine::rigging`)
> - `OrraMetal/Engine/Rigging/ControlRig.hpp` (`namespace engine::rigging`)
> - `OrraMetal/Engine/Rigging/RbfCorrectives.hpp` (`namespace engine::rigging`)
> - `OrraMetal/Engine/Rigging/Retargeter.hpp` (`namespace engine::rigging`)
> - `OrraMetal/Engine/Geometry/MeshProcessor.hpp` (`namespace engine::geometry`)
> - `OrraMetal/Engine/Geometry/ColliderFitter.hpp` (`namespace engine::geometry`)
> - `OrraMetal/Engine/Tools/CharacterWorkbench.hpp` (`namespace engine::tools`)
> - All 7 mirrored strict JSON configurations under `Engine/Config/{Rigging,Geometry,Tools}/*_config.json`
> - Automated verification, zero-allocation audit, and M5 Max benchmark harness: `OrraMetal/tests/RiggingGeometryPipelineTest.cpp`
>
> **Mirror Path:** `OrraMetal/Engine/Docs/Rigging/RiggingGeometryAndWorkbench.md` mirrors `OrraMetal/Engine/{Rigging,Geometry,Tools}/`.
> **Companion Manuals:** [FrontierBiomechanicalRigging.md](FrontierBiomechanicalRigging.md) (GPU single-pass 100K-vert skinning, FACS facial rig, INT8 Neural Tissue Deformer, anatomical scapula/spine/windlass/carpal rig, Featherstone-coupled active ragdoll, Rig-DNA AutoRigBuilder) · [AnimationGraphMotionMatchingAndWarping.md](../Animation/AnimationGraphMotionMatchingAndWarping.md) (`AnimationRuntime`, compiled `AnimGraph`, Learned Motion Matching, Foot-Contact Locking, Synced Vault/Parry Warping, Crowd VAT Batcher) · [CookerBridgesAndValidation.md](../Cooker/CookerBridgesAndValidation.md) (`AssetCooker`, `AssetValidator`, ORCK binary bundles, DCC bridges).
>
> **Build & Include Contract:** C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`) with `-IOrraMetal`, `-IOrraMetal/Engine/Core`, `-IOrraMetal/Engine/Compat`, and `-IAliceSlop/Source/AliceSlop`. Strictly zero `Game/` dependencies, Decima immutable-resource / mutable-instance separation, **Limit-Eliminator Lane C arbitrary `4/8/12/16+` skin weights & `uint16_t` `65,535`-bone addressing**, and **`0` steady-state heap allocations** across every hot runtime path (`FullBodyIKSolver::solve`, `solveBatchParallel`, `ControlRigInstance::evaluate`, `RbfCorrectiveSolver::evaluate` / `evaluateRots`, `SparseDeltaMesh::applyDeltasNeon`, `AnimationRetargeter::retargetFrame`, and `CharacterWorkbench::emitOverlays`).
>
> **Apple M5 Max Verified Baseline (18 CPU Cores, ARMv8.x NEON, 128 B Cache Lines):**
> - **Arbitrary Skin-Weight & Bone Pipeline:** `44 B` `QuantizedSkinnedVertex` (`uint16_t[4]` inline bones + `uint16_t[4]` weights + `extraInfluenceOffset`/`Count`) + `4 B` `QuantizedSkinInfluence` overflow (`~2.4×` smaller than UE 5.9 `96–112 B` split streams, zero 255-bone truncation, exact `65,535` integer sum across 4/8/12/16+ weights).
> - **`FullBodyIK`:** Lifted 400-bone, 17-effector, 51-task-row, 24-bone-chain, 16-vertex support-polygon solve with `0` heap allocs; **`8.92×` 18-core deterministic batch speedup** (`1T == 18T` bitwise identical).
> - **`ControlRig`:** `64 B` POD `RigInstruction` (exact half cache line, `>15×` smaller than UE 5.9 RigVM nodes), `uint16_t` indices supporting up to `65,535` bones / `65,535` scalars / `65,535` springs, **`0.35 µs/eval`** on M5 Max.
> - **`RbfCorrectives`:** 4 analytical kernels (`Gaussian`, `Multiquadric`, `ThinPlateSpline`, `CompactWendlandC2`), arbitrary driver counts (verified 24 drivers on 400 bones, `0` allocs), **`~50×` smaller** `SparseDeltaMesh` vs UE 5.9 dense `24 B/vert/target` morph targets, **`0.26 µs/eval`** NEON accumulation.
> - **`Retargeter`:** Canonical model-space bind-delta transfer invariant to DCC bone-roll conventions, arbitrary uneven chain resampling, floor-pinned feet + world/proportional hand grips, verified 16 chains on 400 bones with `0` allocs.

---

## Table of Contents

1. [Architecture Overview, Module Ownership & End-to-End Pipeline](#1-architecture-overview-module-ownership--end-to-end-pipeline)
2. [Arbitrary `4/8/12/16+` Skin Weights & `65,535`-Bone Vertex Architecture](#2-arbitrary-481216-skin-weights--65535-bone-vertex-architecture)
3. [`MeshProcessor`: Spatial Meshlets, Seam/Skin-Aware QEM Auto-LOD & Voronoi Pre-Fracture](#3-meshprocessor-seamskin-aware-qem-auto-lod-meshlets--voronoi-pre-fracture)
4. [`ColliderFitter`: Overflow-Aware PCA Capsules, OBBs & Exact 3D Quickhull](#4-colliderfitter-overflow-aware-pca-capsules-obbs--exact-3d-quickhull)
5. [`FullBodyIK`: Lifted 400-Bone Hybrid FABRIK + DLS Anatomical Multi-Limb Solver](#5-fullbodyik-lifted-400-bone-hybrid-fabrik--dls-anatomical-multi-limb-solver)
6. [`ControlRig`: Flat `64 B` Topological Instruction Tape, Springs & Graph Compiler Bridge](#6-controlrig-flat-64-b-topological-instruction-tape-springs--graph-compiler-bridge)
7. [`RbfCorrectives`: Multi-Kernel Pose-Space RBF & Vertex-Exact NEON `SparseDeltaMesh`](#7-rbfcorrectives-multi-kernel-pose-space-rbf--vertex-exact-neon-sparsedeltamesh)
8. [`Retargeter`: Canonical Bind-Delta Cross-Skeleton Transfer & Contact Pinning](#8-retargeter-canonical-bind-delta-cross-skeleton-transfer--contact-pinning)
9. [`CharacterWorkbench`: Orthographic Blocking Studio, Overflow Heatmaps & Isolated `PoseBook`](#9-characterworkbench-orthographic-blocking-studio-overflow-heatmaps--isolated-posebook)
10. [Exact Byte-Offset Struct & Memory Layout Atlas (ARM64 LP64 Verified)](#10-exact-byte-offset-struct--memory-layout-atlas-arm64-lp64-verified)
11. [Complete C++20 API Reference Catalog](#11-complete-c20-api-reference-catalog)
12. [Mirrored Strict JSON Configuration Reference & High-Capacity Overrides](#12-mirrored-strict-json-configuration-reference--high-capacity-overrides)
13. [Production C++20 Engineering Recipes](#13-production-c20-engineering-recipes)
14. [Apple M5 Max Roofline, Benchmarks & UE 5.9 Comparison Scorecard](#14-apple-m5-max-roofline-benchmarks--ue-59-comparison-scorecard)
15. [Subtle Header-vs-Config Nuances, Edge Cases & Troubleshooting Playbook](#15-subtle-header-vs-config-nuances-edge-cases--troubleshooting-playbook)
16. [Automated Verification & Regression Matrix (`tests/RiggingGeometryPipelineTest.cpp`)](#16-automated-verification--regression-matrix-testsrigginggeometrypipelinetestcpp)
17. [Mathematical Formulations, Workspace Memory Scaling & Wire-Format Schemas](#17-mathematical-formulations-workspace-memory-scaling--wire-format-schemas)
18. [System Class Architecture (`classDiagram`) & Multi-Core Concurrency Contract](#18-system-class-architecture-classdiagram--multi-core-concurrency-contract)

---

## 1. Architecture Overview, Module Ownership & End-to-End Pipeline

Traditional AAA rigging and geometry pipelines split across incompatible DCC exporters, hardcoded 4-bone/255-bone vertex limits, virtual-dispatched graph nodes (`URigVM`), dense uncompressed morph targets (`24 B × totalVerts × targets`), and offline-only inspection viewers disconnected from live simulation. OrraMetal replaces that fragmented stack with **seven header-only, strict-config C++20 modules** engineered around a single `uint16_t` (`65,535`-bone) and arbitrary-influence (`4/8/12/16+`) contract from mesh authoring all the way through QEM Auto-LOD, collider fitting, IK solving, procedural secondary motion, RBF correctives, retargeting, and orthographic blocking review.

### 1.1 Subsystem Ownership Inventory

| Module Header | Namespace | Mirrored Config JSON & Registry Key | Core Data Types (Exact ARM64 `sizeof`) | Hot-Path Heap Allocs | Primary Capability |
|---|---|---|---|---|---|
| `Engine/Geometry/MeshProcessor.hpp` | `engine::geometry` | `Engine/Config/Geometry/mesh_processor_config.json` (`"Geometry/MeshProcessor"`) | `SkinnedVertex` (`112 B`), `SkinInfluence` (`8 B`), `QuantizedSkinnedVertex` (`44 B`), `QuantizedSkinInfluence` (`4 B`), `CookMeshletDesc` (`64 B`) | Offline / cook-time; `<= 4w` vertex pack = `0` allocs | Spatial single-material meshlets + conservative normal cones, seam/skin-preserving QEM Auto-LOD (`4/8/12/16+` weights), stress-aligned watertight Voronoi pre-fracture + exact inertia + `DestructionSystem` bridge |
| `Engine/Geometry/ColliderFitter.hpp` | `engine::geometry` | `Engine/Config/Geometry/collider_fitter_config.json` (`"Geometry/ColliderFitter"`) | `FittedCapsule` (`48 B`), `FittedObb` (`96 B`), `HullPlane` (`32 B`), `FittedConvexHull`, `BoneColliderDescriptor` | Offline / cook-time | Overflow-aware dominant-bone vertex clustering, double-precision 3×3 Jacobi PCA tight Capsules & OBBs, exact vertex-budgeted 3D Quickhull with coplanar plane merging & conservative containment, RFC 8259 JSON export |
| `Engine/Rigging/FullBodyIK.hpp` | `engine::rigging` | `Engine/Config/Rigging/full_body_ik_config.json` (`"Rigging/FullBodyIK"`) | `JointConstraint` (`112 B`), `IkEffector` (`96 B`), `SupportPolygon`, `FullBodyIKWorkspace`, `FullBodyIKRequest`, `FullBodyIKResult` | **`0`** in `solve()` & `solveBatchParallel()` | Hybrid FABRIK warm-start + double-precision Cholesky Levenberg-Marquardt DLS solver; 6 anatomical `JointKind`s; 2D convex hull CoM balance projection; shoulder coupling & forearm twist distribution; 18-core deterministic batching (`1T == 18T`) |
| `Engine/Rigging/ControlRig.hpp` | `engine::rigging` | `Engine/Config/Rigging/control_rig_config.json` (`"Rigging/ControlRig"`) | `RigInstruction` (`64 B` exact), `ScalarInputSpec`, `CompiledControlRig`, `ControlRigBuilder`, `ControlRigInstance` | **`0`** in `evaluate()` | Flat topological 10-opcode tape (`65,535` bones/scalars/springs), Kahn cycle rejection, hydraulic pistons, matrix-exponential 2nd-order spring bones (`Graph/Spring.hpp`), aim/orient/parent/twist/breathing/torsion/clamp/remap, JSON loader & `Engine/Graph/compile.py` exporter |
| `Engine/Rigging/RbfCorrectives.hpp` | `engine::rigging` | `Engine/Config/Rigging/rbf_correctives_config.json` (`"Rigging/RbfCorrectives"`) | `RbfDriverBone` (`32 B`), `RbfPoseSample`, `RbfCorrectiveSolver`, `SparseDeltaTarget`, `SoADeformMesh`, `SparseDeltaMesh` | **`0`** in `evaluate()`, `evaluateRots()`, `applyDeltasNeon()` | 4 analytical kernels (`Gaussian`, `Multiquadric`, `ThinPlateSpline`, `CompactWendlandC2`), `QuaternionGeodesic` & `SwingTwistEuclidean` metrics, build-time Cholesky/pivoted-LU, 4-wide NEON evaluation, contiguous & indexed NEON `SparseDeltaMesh` (`~50×` smaller than dense morphs) |
| `Engine/Rigging/Retargeter.hpp` | `engine::rigging` | `Engine/Config/Rigging/retargeter_config.json` (`"Rigging/Retargeter"`) | `BoneChainMapping`, `HandContactPin` (`64 B`), `RetargetFrameHints`, `RetargetFrameStats`, `RetargetWorkspace`, `AnimationRetargeter` | **`0`** in `retargetFrame()` | Roll-invariant canonical bind-delta rotation transfer, uneven bone-count chain arc-length SLERP resampling, proportional leg/arm scaling, post-retarget `FullBodyIK` floor foot locking & hand grip pinning, whole-clip compressed `retargetClip()` |
| `Engine/Tools/CharacterWorkbench.hpp` | `engine::tools` | `Engine/Config/Tools/character_workbench_config.json` (`"Tools/CharacterWorkbench"`) | `WorkbenchCamera` (`224 B`), `MultiAngleQuadView`, `SocketGizmo`, `WorkbenchOverlayOptions`, `PoseSnapshotRecord`, `PoseBook`, `CharacterWorkbench` | **`0`** in `emitOverlays()` | 7 blocking camera presets (True Side orthographic sagittal + synchronized 2×2 Quad View), anatomical cm & 8-head rulers, joint-violation & overflow-aware skin-weight heatmaps, hitbox/socket/CoM overlays, strict immutable `ApprovedPose` vs `ProposedTransition` `PoseBook`, JSON/CSV comparison strips |

### 1.2 End-to-End Authoring, Cook, Runtime Rigging & Workbench Pipeline

```mermaid
flowchart LR
    DCC["DCC Export (Blender / FBX / glTF)\nSkinnedMesh (4/8/12/16+ weights,\nuint16_t 65,535 bones)"] --> EM["EditableMesh\n(112 B SkinnedVertex +\n8 B extraInfluences)"]

    EM --> QEM["MeshProcessor::simplifyQem()\n(Seam/Boundary Quadrics +\nN-Bone Weight Preservation)"]
    QEM --> ML["MeshProcessor::buildMeshlets()\n(64v/124t or Lifted 128v/200t +\nConservative Normal Cones)"]
    QEM --> PACK["EditableMesh::packQuantizedMesh()\n(44 B QuantizedSkinnedVertex +\n4 B QuantizedSkinInfluence)"]
    EM --> VOR["MeshProcessor::preFractureVoronoi()\n(Stress-Anisotropic Watertight Chunks +\nExact 3x3 Inertia -> DestructionSystem)"]
    EM --> FIT["ColliderFitter::fitSkinnedHitboxes()\n(Overflow Dominant Bone +\nPCA Capsule / OBB / 3D Quickhull)"]

    SRC["Source Animation Clip /\nMotion Matching Pose"] --> RET["AnimationRetargeter::retargetFrame()\n(Canonical Bind-Delta + Uneven Chain SLERP +\nPost-IK Floor/Hand Pinning)"]
    RET --> FBIK["FullBodyIKSolver::solve()\n(CoM Balance + FABRIK Warm-Start +\nCoupled Cholesky DLS + Joint Limits)"]
    FBIK --> CRIG["ControlRigInstance::evaluate()\n(64 B Flat Tape: Pistons, Matrix-Exp Springs,\nTwist, Breathing, Torsion, Clamps)"]
    CRIG --> RBF["RbfCorrectiveSolver::evaluate()\n(4-Kernel NEON -> SparseDeltaMesh NEON\nor GPU Single-Pass Deformer)"]

    PACK --> GPU["Frontier GPU Skinning &\nMicro-Deform (0.1145 ms)"]
    RBF --> GPU

    FBIK --> WB["CharacterWorkbench::emitOverlays()\n(True Side + 2x2 Quad View, Joint &\nOverflow Skin Heatmaps, CoM, PoseBook)"]
    FIT --> WB
    EM --> WB
```

### 1.3 Decision Tree: Choosing Skin-Weight Budget & Core Rigging Architecture

```mermaid
flowchart TD
    START["Authoring / Configuring Character Asset or Rig"] --> QINF{"Max bone influences per vertex\nin Blender/Maya source?"}

    QINF -- "<= 4 influences" --> FAST4["Use Inline Fast-Path\n(SkinnedVertex.extraInfluences empty:\n0 heap allocs; packQuantizedVertices\nor packQuantizedMesh both 44 B/vert)"]
    QINF -- "5 to 8 influences\n(Default Studio Hero)" --> OVF8["Use 8-Weight Overflow Pipeline\n(MeshProcessorConfig.maxBoneInfluences = 8;\nMUST call packQuantizedMesh(8) ->\n44 B vert + 4x4 B QuantizedSkinInfluence)"]
    QINF -- "9 to 16+ influences\n(Face / Cloth / Hero Shoulders)" --> OVF12["Use High-Capacity Override\n(MeshProcessorConfig & AssetValidatorConfig\nmax_bone_influences = 12 or 16;\npackQuantizedMesh(12) -> sum == 65535)"]

    FAST4 --> QSOLV
    OVF8 --> QSOLV
    OVF12 --> QSOLV

    QSOLV{"Primary Pose / Rigging Requirement?"}
    QSOLV -- "Transfer clip between\ndifferent skeleton proportions" --> USE_RET["AnimationRetargeter\n(Retargeter.hpp: canonical bind-delta +\nleg/arm scaling + post-IK foot/hand pins)"]
    QSOLV -- "Multi-limb world targets,\n2-hand grips, gaze, CoM balance" --> USE_IK["FullBodyIKSolver\n(FullBodyIK.hpp: hybrid FABRIK + DLS,\n6 JointKinds, 18C batch solveBatchParallel)"]
    QSOLV -- "Pistons, hair/jewelry springs,\ntwist bones, breathing, torsion" --> USE_CR["CompiledControlRig + ControlRigInstance\n(ControlRig.hpp: 64 B POD tape, 0.35 us,\nKahn cycle check, Graph compile.py export)"]
    QSOLV -- "Artist-sculpted joint creases,\ndeltoid/hip/glove/face shapes" --> USE_RBF["RbfCorrectiveSolver + SparseDeltaMesh\n(RbfCorrectives.hpp: 4 kernels, NEON 0.26 us,\n~50x smaller than UE 5.9 dense morphs)"]
    QSOLV -- "Anatomical scapula glide, windlass foot,\nactive ragdoll or neural tissue" --> USE_FR["Frontier Biomechanical Rigging\n(See FrontierBiomechanicalRigging.md:\nAnatomicalSkeletonRig / PoweredAnimationRig /\nNeuralTissueDeformer)"]
```

### 1.4 Apple M5 Max Performance & UE 5.9 Memory Efficiency Charts

```mermaid
xychart-beta
    title "Core Rigging & Geometry Memory Efficiency vs UE 5.9 (Reduction Factor X)"
    x-axis ["Quantized Vert (44 B)", "ControlRig Node (64 B)", "Sparse RBF F32", "Sparse RBF Q16"]
    y-axis "Smaller Than UE 5.9 (X)" 0 --> 120
    bar [2.4, 15.0, 50.0, 105.0]
```

```mermaid
xychart-beta
    title "Core Rigging Single-Character M5 Max Hot-Path Latency (Microseconds)"
    x-axis ["SparseDelta NEON", "ControlRig Tape", "Retargeter + IK", "FullBodyIK (18C/char)"]
    y-axis "Latency (us)" 0 --> 12
    bar [0.26, 0.35, 6.5, 1.8]
```

> **Benchmark Provenance Note:** `0.26 µs` (`SparseDeltaMesh::applyDeltasNeon` on `10,000`-vertex mesh with contiguous + indexed corrective targets) and `0.35 µs` (`ControlRigInstance::evaluate` 6-op mechanical + spring tape) are directly measured by `tests/RiggingGeometryPipelineTest.cpp` (`10,000`-iteration steady-clock loops on M5 Max). `FullBodyIKSolver::solveBatchParallel` achieves **`8.92×` speedup** across 18 Apple M5 Max cores on `256` humanoid characters (`1T == 18T` bitwise verified).

---

## 2. Arbitrary `4/8/12/16+` Skin Weights & `65,535`-Bone Vertex Architecture

**Header:** `OrraMetal/Engine/Geometry/MeshProcessor.hpp` (`lines 98–549`)  
**Mirrored Config:** `Engine/Config/Geometry/mesh_processor_config.json` (`max_bone_influences`, default `8`, strict range `[1, 65535]`)

Legacy game engines hard-code `uint8_t boneIndices[4]` and `uint8_t boneWeights[4]`. That creates two destructive failure modes on modern hero characters like Nell (whose skeletal rig includes spine, pelvis, clavicles, scapulae, full finger chains, toes, facial joints, twist helpers, and cloth/groom bones exceeding `255` bones, plus shoulder/hip/face blend zones authored in Blender with `8` to `12+` influences per vertex):

1. **Silent 255-Bone Truncation:** Casting bone index `399` to `uint8_t` wraps to bone `143`, tearing skin across the character mesh.
2. **4-Weight Pruning Artifacts:** Truncating an 8-weight or 12-weight shoulder/face blend to 4 influences destroys smooth tissue transitions and breaks Blender parity.

OrraMetal's **Limit-Eliminator Lane C** upgrade lifts both constraints cleanly across the entire geometry, collider, validation, workbench, and GPU skinning pipeline while preserving a **zero-allocation fast path** for standard `<= 4`-weight assets.

### 2.1 Dual-Tier `SkinnedVertex` (`112 B`) Design

`SkinnedVertex` stores the top 4 influences inline (`uint16_t boneIndices[4]`, `float boneWeights[4]`) and keeps a `std::vector<SkinInfluence> extraInfluences{}` tail (`sizeof(SkinInfluence) == 8 B`: `uint16_t boneIndex`, 2 B pad, `float weight`):

- **`<= 4` Influences:** `extraInfluences` stays empty (`size() == 0`, `capacity() == 0`), incurring **zero heap allocations** per vertex during editing, normalization (`normalizeWeights()`), and quantization (`QuantizedSkinnedVertex::pack()`).
- **`5..65,535` Influences (`8`, `12`, `16`, `32+`):** `setInfluences(rawInfs, maxInfluences)` merges duplicate bone indices (summing weights), filters non-finite or `<= 0.f` entries, sorts deterministically by descending weight with ascending `boneIndex` tie-breaker, trims to `maxInfluences` (`0` = unlimited), normalizes to exact float sum `1.0f`, places the top 4 in `boneIndices[0..3]`/`boneWeights[0..3]`, and stores indices `4..N-1` in `extraInfluences`.
- **Fallback Safety:** If all input weights are `<= 0.f`, NaN, or empty, `setInfluences` and `normalizeWeights` deterministically bind the vertex to bone `0` with weight `1.0f` (`boneIndices[0] = 0`, `boneWeights[0] = 1.f`, all others zeroed).
- **Uniform Traversal:** Every downstream consumer (`QEM`, `ColliderFitter`, `CharacterWorkbench`, `AssetValidator`, `GpuSkinningAndMicroDeform`) iterates via `v.forEachInfluence(fn)`, `v.boneWeight(boneIdx)`, `v.dominantInfluence()`, `v.activeInfluenceCount()`, and `v.totalWeight()`, making 4-weight and 12-weight meshes transparently indistinguishable.

### 2.2 Compact `44 B` `QuantizedSkinnedVertex` + `4 B` `QuantizedSkinInfluence`

For GPU upload and cooked storage, `EditableMesh::packQuantizedMesh(uint32_t maxBoneInfluences = 0u)` packs every vertex into a trivially copyable **`44 B` `QuantizedSkinnedVertex`** (`static_assert(sizeof == 44)`) paired with a flat, contiguous **`std::vector<QuantizedSkinInfluence>`** (`4 B` each, `static_assert(sizeof == 4)`):

```text
QuantizedSkinnedVertex (sizeof == 44 B, alignof == 4, trivially copyable)
vs. UE 5.9 split vertex streams (~96-112 B/vert) -> ~2.4x smaller!
+------+------+------------------------------------------------------------------+
| Off  | Size | Field & Encoding                                                 |
+------+------+------------------------------------------------------------------+
| 0x00 | 12 B | float    px, py, pz          (full FP32 model-space position cm) |
| 0x0C |  4 B | int16_t  octNormal[2]        (octahedral unit normal, <0.005 deg)|
| 0x10 |  4 B | uint16_t uv[2]               (clamped [0,1] -> [0..65535])       |
| 0x14 |  8 B | uint16_t boneIndices[4]      (inline bones 0..65535; NO 255 cap!)|
| 0x1C |  8 B | uint16_t boneWeights[4]      (inline Q16 weights; sum w/ ovf=65535)
| 0x24 |  4 B | uint32_t extraInfluenceOffset(base index in extraInfluences[])   |
| 0x28 |  2 B | uint16_t extraInfluenceCount (number of overflow influences)     |
| 0x2A |  2 B | uint16_t reserved            (0; keeps 4-byte struct alignment)  |
+------+------+------------------------------------------------------------------+

QuantizedSkinInfluence (sizeof == 4 B, alignof == 2, trivially copyable)
+------+------+------------------------------------------------------------------+
| Off  | Size | Field & Encoding                                                 |
+------+------+------------------------------------------------------------------+
| 0x00 |  2 B | uint16_t boneIndex           (bone 0..65535)                     |
| 0x02 |  2 B | uint16_t weight              (Q16 weight, denominator = 65535)   |
+------+------+------------------------------------------------------------------+
```

**Mathematical Guarantees in `QuantizedSkinnedVertex::pack()`:**
1. **Octahedral Normal Encoding:** Projects $\mathbf{n} = (n_x, n_y, n_z)$ onto the $L_1$ octahedron $(o_x, o_y) = (n_x / \|\mathbf{n}\|_1, n_y / \|\mathbf{n}\|_1)$; if $n_z < 0$, folds the lower hemisphere via $(o_x', o_y') = ((1 - |o_y|)\,\text{sgn}(o_x),\, (1 - |o_x|)\,\text{sgn}(o_y))$, then quantizes to `int16_t` via `lround(o * 32767.f)` clamped to `[-32767, 32767]`. Worst-case angular reconstruction error is `< 0.005°`.
2. **Double-Precision Overflow Normalization & Exact `65535` Sum:**
   - On the `<= 4`-weight fast path (`v.extraInfluences.empty() && (maxBoneInfluences == 0 || maxBoneInfluences >= 4)`), allocates `0` heap bytes, quantizes `fw[i] / fSum * 65535.f`, tracks the largest slot `maxSlot`, and applies `65535 - sumW` directly to `q.boneWeights[maxSlot]`.
   - On the general N-influence path, accumulates `fSum` in `double`, merges duplicates, sorts descending by weight (tie-break ascending `boneIndex`), truncates to `limit` (`4` if `overflowOut == nullptr`, else `maxBoneInfluences` if non-zero, else `merged.size()`), quantizes each entry to `uint16_t`, adjusts `qWeights[0]` by `65535 - sumQ`, writes indices `0..3` inline, and appends indices `4..limit-1` (capped at `65535` overflow influences per vertex) to `*overflowOut`.
   - `QuantizedSkinnedVertex::totalQuantizedWeight(overflowBuf)` verifies that inline + overflow weights sum to **exactly `65535u`** on every vertex (`tests/RiggingGeometryPipelineTest.cpp` asserts `== 65535u` for both 8-weight and 12-weight 400-bone meshes).

> **Critical API Distinction:** Calling `EditableMesh::packQuantizedVertices()` invokes `QuantizedSkinnedVertex::pack(v)` with `overflowOut = nullptr`, which **silently limits output to 4 influences**! For any 8-, 12-, or 16+-weight character asset, ALWAYS call `EditableMesh::packQuantizedMesh(maxBoneInfluences)` and bind both `out.vertices` and `out.extraInfluences`.

---

## 3. `MeshProcessor`: Seam/Skin-Aware QEM Auto-LOD, Meshlets & Voronoi Pre-Fracture

**Header:** `OrraMetal/Engine/Geometry/MeshProcessor.hpp` (`1,895` lines)  
**Mirrored Config:** `Engine/Config/Geometry/mesh_processor_config.json` (Registry key: `"Geometry/MeshProcessor"`)

`MeshProcessor.hpp` provides three production geometry pipelines sharing `EditableMesh`, double-precision `geom_detail::D3`, and strict `fx::Result<T, MeshProcError>` error handling.

### 3.1 Metal-Ready Spatial Meshlet Clustering & Normal-Cone Culling (`buildMeshlets`)

`buildMeshlets(const EditableMesh& mesh, const MeshProcessorConfig& cfg = {})` decomposes an arbitrary multi-material `EditableMesh` into GPU meshlets directly matching `CookMeshletDesc` (`64 B`, `Engine/Cooker/AssetCooker.hpp`) and Metal mesh-shader / `GpuVisibility.h` culling contracts:

1. **Validation & Configurable Budgets:** Rejects empty meshes (`MeshProcError::EmptyMesh`) and out-of-bounds indices (`MeshProcError::InvalidIndexBuffer`). Clamps `maxVerts = clamp(cfg.maxMeshletVertices, 3, 256)` (default `64`) and `maxTris = clamp(cfg.maxMeshletTriangles, 1, 512)` (default `124`). Lifted overrides such as `128v / 200t` are first-class and verified in `testArbitrarySkinWeightsAnd400Bones()`.
2. **Single-Material Partitioning & Spatial Seeding:** Groups triangles by `mesh.triMaterial(t)` into `std::map<uint32_t, std::vector<uint32_t>>` (deterministic ascending material order), then sorts triangles lexicographically by centroid `(x, y, z, triIdx)` for deterministic spatial seeding.
3. **Zero-Allocation Frontier Growth:** For each meshlet, seeds from the next unused triangle, pushes same-material vertex-adjacent triangles into `frontier`, and greedily selects the frontier triangle minimizing `(newVerticesAdded, distSqToMeshletCentroid)` subject to `localVerts.size() + added <= maxVerts`. When a disconnected island exhausts the frontier while `localVerts.size() + 3 <= maxVerts`, scans up to `cfg.meshletFallbackProbeCount` (`64`, range `[1..4096]`) unused same-material triangles to pack nearby islands tightly.
4. **Ritter + Strict-Containment Bounding Sphere (`geom_detail::computeBoundingSphere`):** Initializes from the widest AABB axis extreme pair, expands via Ritter's pass, and executes a final exact max-radius sweep (`maxR = max(maxR, length(p - c))`) guaranteeing **100% strict vertex containment**.
5. **Conservative Back-Projected Normal Cone:** Averages unit face normals $\hat{\mathbf{n}}_t$ into `coneAxis`. If `minDot = min_t(dot(n_t, coneAxis)) > 0.01f`, sets `coneCutoff = min(1.f, sin(acos(minDot)))` and projects the cone apex backward behind every triangle vertex:
   $$t_{\max} = \max_{t,\; v \in \{p_0, p_1, p_2\}} \frac{(\mathbf{c}_b - \mathbf{v}) \cdot \hat{\mathbf{n}}_t}{\hat{\mathbf{n}}_t \cdot \hat{\mathbf{a}}}, \qquad \mathbf{p}_{\text{apex}} = \mathbf{c}_b - t_{\max}\,\hat{\mathbf{a}}$$
   If faces span a hemisphere or more (`minDot <= 0.01f`), sets `coneCutoff = 1.f` (disables backface-cone culling conservatively so silhouettes never pop).

### 3.2 Seam- & Skin-Weight-Preserving Quadric Error Metric Auto-LOD (`simplifyQem`)

`simplifyQem(const EditableMesh& src, uint32_t targetTriangleCount, float maxGeometricError = +inf, const MeshProcessorConfig& cfg = {})` implements double-precision Garland-Heckbert edge contraction augmented with five character-art preservation constraints:

| Preservation Stage | Implementation Mechanism | Config Knob & Default |
|---|---|---|
| **Initial Normalization** | Normalizes every input `SkinnedVertex` to `maxSkinInf = max(1, cfg.maxBoneInfluences)` before edge evaluation | `max_bone_influences = 8` (`[1..65535]`) |
| **Area-Weighted Surface Quadrics** | Accumulates `SymMat4::fromPlane(n.x, n.y, n.z, d) * max(area, 1e-6)` into incident vertex quadrics (`10` upper-triangle `double`s) | — |
| **Coincident UV Seam Detection** | Quantizes vertex positions via FNV-1a `quantPosKey(p, 1000.0)` (`0.001 cm` grid); marks all coincident vertices whose `length_squared(uv - uv0) > 1e-6` as `isUvSeamVert = 1` | `qem_uv_seam_penalty_weight = 250.0` |
| **Perpendicular Boundary / Material / UV Wall Planes** | For every edge with `incident.size() == 1` (open boundary), differing triangle `matSlot`s (material seam), or both endpoints in `isUvSeamVert`, adds perpendicular wall plane quadric `wallN = normalize(cross(edgeDir, faceN))` weighted by `max(penW) * max(edgeLen, 1e-4)` | `qem_boundary_penalty_weight = 1000.0`, `qem_material_seam_penalty_weight = 500.0`, `qem_uv_seam_penalty_weight = 250.0` |
| **Seam-to-Interior Collapse Guard** | If `isBoundaryOrSeam[u] != isBoundaryOrSeam[v]`, snaps target onto the seam vertex (`t = 0` or `t = 1`) and adds `0.25 * qemUvSeamPenaltyWeight` so boundaries never drift inward | `qem_uv_seam_penalty_weight` |
| **Arbitrary-N Skin Discontinuity Penalty** | Forms the union of all bone indices across `u` and `v` (inline + `extraInfluences`) and adds `qemSkinDiscontinuityPenalty * sum_b (w_u(b) - w_v(b))^2` so joint crease loops stay dense | `qem_skin_discontinuity_penalty = 20.0` |
| **Optimal Point Extrapolation Guard** | Attempts exact 3×3 Cramer solve (`Q.solveOptimal(optP)` when `|det| > 1e-10`), accepting `optP` only if `length(optP - mid) <= 1.5 * segLen`; otherwise chooses lowest-cost among `{pu, pv, mid}` | — |
| **Normal-Flip & Degeneracy Rejection** | Before committing `v -> u`, evaluates every surviving incident triangle; rejects collapse if `newCr.lenSq() <= 1e-14` or `dot(newN, oldN) < cfg.qemMaxNormalFlipCos` | `qem_max_normal_flip_cos = 0.25` (`~75.5°`) |
| **N-Bone Weight Merge & Renormalization** | Linearly blends all inline + overflow influences of `u` and `v` by `(1 - t, t)`, merges duplicate bones, trims to `maxBoneInfluences`, and renormalizes to exact `1.000` | `max_bone_influences = 8` (12w verified!) |

### 3.3 Stress-Aligned Watertight Voronoi Pre-Fracture Cutter (`preFractureVoronoi`)

`preFractureVoronoi(closedMesh, seedPointsCm, interiorMaterialId, stressAxisScale, densityKgM3, cfg)` slices any closed outward-wound polyhedral mesh into watertight destruction chunks directly consumable by `DestructionSystem`:

1. **Anisotropic Stress-Weighted Bisectors:** Given `stressAxisScale = (s_x, s_y, s_z)` (each clamped `>= 0.05`; e.g., `(2.5, 1.0, 1.0)` elongates wood/masonry splinters along X), for seed pair $(s_i, s_j)$ with $\Delta = s_j - s_i$ and midpoint $\mathbf{m} = \frac{1}{2}(s_i + s_j)$, constructs the metric-weighted half-space normal:
   $$\hat{\mathbf{n}}_{ij} = \text{normalize}\!\left(\frac{\Delta_x}{s_x^2},\; \frac{\Delta_y}{s_y^2},\; \frac{\Delta_z}{s_z^2}\right), \qquad \mathbf{p} \cdot \hat{\mathbf{n}}_{ij} \le \mathbf{m} \cdot \hat{\mathbf{n}}_{ij}$$
   Neighbor seeds $j \ne i$ are sorted by ascending squared Euclidean distance to $s_i$ so closest planes clip away bulk geometry early.
2. **Sutherland-Hodgman Half-Space Clipping (`clipPolygonHalfSpace`):** Clips each `PolyFace` in `double` precision with `voronoiPlaneEpsilonCm` (`1e-4 cm`), interpolating exterior UVs and recording every intersection chord `(enterPt, exitPt)` lying on the cut plane.
3. **Watertight Planar Cap Reconstruction & Interior Planar UVs:** When `cutSegments.size() >= 3`, deduplicates endpoints within `2 * voronoiWeldEpsilonCm` (`2e-3 cm`), builds an orthonormal tangent basis `(uAxis, vAxis)` perpendicular to `weightedNormal`, sorts vertices strictly CCW by `atan2(dot(d, vAxis), dot(d, uAxis))` around `capCenter`, assigns `interiorMaterialId`, projects interior planar UVs `u = dot(rel, uAxis) * voronoiInteriorUvScale + 0.5f`, and records the unique shared-interface `FractureAdjacencyEdge` (`cellA < cellB`, `interfaceCentroidCm`, `interfaceNormal`, `sharedAreaM2`).
4. **Vertex Welding, Watertight Audit & Exact Tetrahedron Inertia Tensor:** Welds vertices within `voronoiWeldEpsilonCm`, fans polygons into triangles, verifies manifold closedness by counting edges appearing exactly once (`chunk.openBoundaryEdges == 0`), and runs `voronoi_detail::computeExactMassProperties()` (two-pass double-precision signed tetrahedron integration computing exact `volumeM3`, `centerOfMassCm`, `massKg = volumeM3 * densityKgM3`, and exact canonical 3×3 covariance inertia tensor $I = \rho\,(\text{tr}(C)\,I_3 - C)$ in $\text{kg}\cdot\text{m}^2$ about `centerOfMassCm`).
5. **`DestructionSystem` Topology Bridge (`VoronoiFractureResult::buildDestructionTopology`):** Populates `std::vector<StructuralCell>` and `std::vector<StructuralBond>` directly, mapping chunk AABB half-extents, mass, deterministic Weibull seed (`i * 2654435761u + 17u`), Griffith fracture work $W_f = G_c \cdot A$, tensile/compressive/shear strengths from `materialProps(matKind)`, and 6-axis dominant interface normal code (`0..5` packed into `bond.flags >> 4`).

---

## 4. `ColliderFitter`: Overflow-Aware PCA Capsules, OBBs & Exact 3D Quickhull

**Header:** `OrraMetal/Engine/Geometry/ColliderFitter.hpp` (`732` lines)  
**Mirrored Config:** `Engine/Config/Geometry/collider_fitter_config.json` (Registry key: `"Geometry/ColliderFitter"`)

`ColliderFitter.hpp` generates mathematically tight, strictly conservative bone-local hitboxes (`Capsule`, `Obb`, or `ConvexHull`) for `ParallelPhysicsWorld`, `ArticulatedRagdoll`, `PartBreakSystem`, and `CharacterWorkbench`.

### 4.1 Double-Precision 3×3 Symmetric Jacobi PCA (`fitter_detail::pcaAxes`)

Given point cloud $\{p_i\}_{i=1}^N$, `pcaAxes` computes exact `double`-precision mean $\boldsymbol{\mu}$ and $3\times 3$ covariance matrix $A = \frac{1}{N}\sum (p_i - \boldsymbol{\mu})(p_i - \boldsymbol{\mu})^T$, then applies up to `jacobiMaxIterations` (`32`, range `[4..512]`) cyclic Givens rotations annihilating the largest off-diagonal entry until `maxOff < 1e-12`. Eigenvectors are sorted by descending eigenvalue (`axes[0]` = principal elongation axis) and flipped if needed so `(axes[0] × axes[1]) · axes[2] > 0` (guaranteed right-handed orthonormal basis).

### 4.2 Strict-Containment PCA Capsule & OBB Fitters

- **`fitCapsulePca(pts, paddingCm = 0.15f, maxJacobiIterations = 32u, minExtentCm = 0.05f)`:**
  1. Projects all points onto `dir = axes[0]` to obtain `[tMin, tMax]` and maximum perpendicular radius $r = \max \|d - (d\cdot\text{dir})\,\text{dir}\|$.
  2. Tightens spherical endcap centers inward to `sMin = tMin + r`, `sMax = tMax - r` (collapsing to midpoint sphere if `sMin > sMax`).
  3. Performs a hemisphere protrusion pass: for any vertex beyond `sMin` or `sMax`, expands endpoints minimally via `capReach = sqrt(max(0, r^2 - perp^2))` so corner points do not poke out of the endcaps.
  4. Executes a final exact containment sweep over all points against segment `[pA, pB]`, setting `finalR = max(maxDist + paddingCm, minExtentCm)`, guaranteeing **`signedDistance(p) <= 0` for 100% of input points**.
  5. Computes analytical capsule volume $V = \pi R^2 (h + \frac{4}{3}R)$ in $\text{cm}^3$.
- **`fitObbPca(pts, paddingCm = 0.1f, maxJacobiIterations = 32u, minExtentCm = 0.05f)`:**
  Projects all points onto all 3 PCA axes to find exact `[lo[a], hi[a]]`, centers the box at $\boldsymbol{\mu} + \sum_a \frac{1}{2}(\text{lo}_a + \text{hi}_a)\,\mathbf{e}_a$, sets `halfExtents[a] = max(0.5 * (hi[a] - lo[a]) + paddingCm, minExtentCm)`, and computes $V = 8 h_x h_y h_z$.

### 4.3 Exact Vertex-Budgeted 3D Quickhull (`computeQuickhull3D`)

```mermaid
flowchart TD
    PTS["Input Point Cloud (N >= 4)"] --> EXT["Find 6 Axis Extremes\n(min/max X, Y, Z) -> Max-Dist Pair (i0, i1)"]
    EXT --> TET["Find Farthest Point i2 from Line (i0,i1)\nFind Farthest Point i3 from Plane (i0,i1,i2)\nOrient 4 Outward Tetrahedron Faces"]
    TET --> LOOP{"hullVertCount < maxHullVertices (32)\nAND exists point outside > eps?"}
    LOOP -- "Yes" --> APEX["Select Globally Farthest\nOutside Vertex (apex)"]
    APEX --> VIS["Mark All Visible Faces\n(dot(n, apex) - d > 0.25 * eps)\nas Dead & Collect Directed Edges"]
    VIS --> HOR["Extract Horizon Edges:\n(a->b) where (b->a) NOT visible\nCreate New Faces (a, b, apex)"]
    HOR --> LOOP
    LOOP -- "No (Converged or Budget Hit)" --> COMP["Compact Live Vertices & Outward Tris\nCompute Signed Tetrahedron Volume"]
    COMP --> PUSH["Conservative Containment Push:\nFor every face plane n, set\nd = max_{p in ALL pts} dot(n, p)"]
    PUSH --> MERGE["Coplanar Plane Merge:\nIf dot(pl.n, fn) >= cos(coplanarAngleTol)\nkeep max(pl.distance, maxProj)"]
    MERGE --> OUT["Return FittedConvexHull\n(maxPointExcess(pts) <= 0 Guaranteed!)"]
```

Notice the critical engineering detail in Step 3 (`ColliderFitter.hpp:584–600`): when `maxHullVertices` (`32` default, configurable up to `65536`) caps Quickhull expansion early on a dense rounded armor mesh, every face plane's `distance` is explicitly pushed outward to $\max_{p \in \text{all input pts}} (\mathbf{n} \cdot \mathbf{p})$ before coplanar merging (`coplanarAngleToleranceRad = 0.03 rad ≈ 1.72°`). Thus the resulting convex-hull half-space set (`FittedConvexHull::planes`) is **guaranteed 100% conservative over every input vertex**, even under aggressive vertex budgets!

### 4.4 Overflow-Aware Skinned Hitbox Partitioning (`fitSkinnedHitboxes`)

`fitSkinnedHitboxes(skinnedMesh, skel, boneNames, requestedShape, cfg)` evaluates bind-pose FK, then partitions every vertex by calling `const auto [bestBone, bestW] = v.dominantInfluence()` — scanning **both inline slots `0..3` and all `extraInfluences`** (verified by `testArbitrarySkinWeightsAnd400Bones()`, which places dominant weight `0.55` on bone `395` in overflow slot `6` and confirms `fitSkinnedHitboxes` produces the hitbox attached to `boneIndex == 395`). Vertices with `bestW < cfg.minDominantWeight` (`0.35`) or bones with fewer than `cfg.minVerticesPerBone` (`4`) vertices are skipped. Each point is transformed into bone-local space via $\mathbf{p}_{\text{local}} = q_{\text{bone}}^{-1} \cdot (\mathbf{p}_{\text{world}} - \mathbf{t}_{\text{bone}})$.

Shape selection logic:
- If `requestedShape == FittedShapeKind::ConvexHull`: runs `computeQuickhull3D`, falling back cleanly to `FittedShapeKind::Obb` if the bone cloud is degenerate/coplanar.
- Else if `cfg.preferTightestVolume == true` (default): compares `capsule.volumeCm3 <= obb.volumeCm3` and picks whichever encloses the limb more tightly.
- Else: honors `requestedShape` (`Capsule` or `Obb`).
- Mass is estimated as `volumeCm3 * 1e-6f * cfg.defaultBoneDensityKgM3` (`1050.0 kg/m^3` soft-tissue default).
- `FittedColliderSet::exportToJson()` / `FittedColliderSet::importFromJson(obj)` (`ColliderFitter.hpp:653-830`) serialize and losslessly round-trip schema v1 RFC 8259 JSON in explicit bone-local centimeters (`"coordinate_space": "bone_local_cm"` at root and per convex hull). For `"shape": "convex_hull"`, the schema emits full `"vertex_count"`, `"plane_count"`, `"volume_cm3"`, `"vertices"` (`[[x, y, z], ...]`), `"indices"` (triangle index triples), and supporting `"planes"` (`[{"normal": [nx, ny, nz], "distance": d}, ...]`), allowing `importFromJson()` to reconstruct identical capsule, OBB, and convex-hull descriptors without re-running Quickhull.

---

## 5. `FullBodyIK`: Lifted 400-Bone Hybrid FABRIK + DLS Anatomical Multi-Limb Solver

**Header:** `OrraMetal/Engine/Rigging/FullBodyIK.hpp` (`1,227` lines)  
**Mirrored Config:** `Engine/Config/Rigging/full_body_ik_config.json` (Registry key: `"Rigging/FullBodyIK"`)

`FullBodyIKSolver` solves arbitrary simultaneous multi-limb constraints — both feet on uneven terrain, two-handed weapon/rail/ladder grips, pelvis height adjustment, head/neck gaze targeting, and 2D convex support-polygon Center-of-Mass balance — with **strict anatomical joint kinematics**, **zero heap allocations inside `solve()` and `solveBatchParallel()`**, and **18-core deterministic batch scaling (`1T == 18T` bitwise exact)**.

### 5.1 Six Anatomical `JointKind` Models & Exact Swing-Twist Projection

| `JointKind` | Enum Val | Active DOFs | Anatomical Role | Exact Projection Rule (`ik_math::enforceJointConstraint`) | Violation Ratio Returned |
|---|---|---|---|---|---|
| `Free` | `0` | 3 (unconstrained) | Root / Pelvis | Pass-through (`inOutLocalRot` unchanged) | `0.f` |
| `BallAndSocket` | `1` | 3 (cone + twist) | Hip, Glenohumeral Shoulder, Spine, Neck | Swing-twist decompose $q_\Delta = q_{\text{bind}}^{-1} q_{\text{local}} = q_S q_T$ around `primaryAxis`; clamp twist to `[twistMinRad, twistMaxRad]`; project swing rotvec $(s_y, s_z)$ onto ellipse $(s_y/L_y)^2 + (s_z/L_z)^2 \le 1$; recompose $q_{\text{bind}} q_S' q_T'$ | `max(ellipse, |twist - mid| / halfSpan)` |
| `Hinge` | `2` | 1 (pure axial) | Knee, Elbow, Interphalangeal Fingers/Toes | Swing-twist decompose around `primaryAxis`; **discard 100% of off-axis swing**; clamp axial angle to `[hingeMinRad, hingeMaxRad]`; set `qBind * quatFromAxisAngle(primaryAxis, clamped)`. Jacobian emits only column `a0` (`a1 = a2 = 0`)! | `max(|ang - mid| / halfSpan, swingLeak / 0.15f)` |
| `Pivot` | `3` | 1 (driven roll) | Forearm Pronation/Supination, Upper-Arm Roll | Excluded from DLS Jacobian columns (`kind != Pivot`); driven post-DLS by `applyTwistDistribution()` taking `clamp(twistAngle(twistSourceBone) * twistDistributionRatio, twistMinRad, twistMaxRad)` | Same 1-DOF ratio as `Hinge` using `[twistMinRad, twistMaxRad]` |
| `Coupled` | `4` | 3 (elliptical + driver) | Clavicle / Scapulohumeral Rhythm | Participates in DLS with higher `stiffness` AND updated every iteration by `applyShoulderCoupling()`: when `||rotVec(drvDelta)|| > couplingThresholdRad` (default `0.52 rad ≈ 30°`), drives `(mag - threshold) * couplingRatio` (`0.33`) along `drvVec`, clamped to its elliptical cone | Same as `BallAndSocket` |
| `Fixed` | `5` | 0 (locked) | Rigid Attachment / Fused Helper | Excluded from FABRIK & DLS; snapped strictly to `qBind` | `quatAngleBetween(qBind, qLocal) / 0.05f` |

### 5.2 Five-Stage `FullBodyIKSolver::solve()` Execution Flow

```mermaid
sequenceDiagram
    participant Caller as Gameplay / Retargeter
    participant Solver as FullBodyIKSolver::solve
    participant FK as computeModelSpaceFK
    participant CoM as SupportPolygon & CoM
    participant FAB as warmStartChainFabrik
    participant DLS as Cholesky DLS Loop
    participant Aud as Final Clamp & Twist Audit

    Caller->>Solver: solve(skel, req, pose, ws) [0 Heap Allocs]
    Solver->>Solver: Validate boneCap, effectorCap, finite targets
    Solver->>FK: Initial FK update
    opt enablePelvisHeightAdjust
        Solver->>Solver: pPos.z += (desiredZ - curZ) * pelvisHeightStiffness
        Solver->>FK: Update FK
    end
    opt enableComBalance && supportPolygon.count > 0
        Solver->>CoM: computeCenterOfMass() weighted by boneMassKg
        CoM->>CoM: containsOrProject(comXY) w/ marginCm inset
        alt CoM outside support polygon
            Solver->>Solver: Shift pelvis XY by clamp(delta * comBalanceGain, comMaxShiftCm)
            Solver->>FK: Update FK
        end
    end
    loop Each active effector with chainRootBone >= 0
        Solver->>FAB: Break straight-limb Hinge singularity (bulgeDir)
        FAB->>FAB: fabrikWarmstartIterations (4) backward/forward + pole nudge
        FAB->>FK: Convert positions -> anatomically clamped local rotations
    end
    Solver->>Solver: Build boneActiveMask, boneToDofCol, ancestorMatrix (0 allocs)
    loop iter = 0 .. maxIterations-1
        DLS->>DLS: Assemble J (row x 3*activeBones) & errVec (Pos / Pos+Rot*25 / LookAt*25*gazeStiff)
        alt maxPosErr <= posTol && maxRotErr <= rotTol
            DLS-->>Solver: Early convergence exit
        end
        DLS->>DLS: Form double A = J * W^-1 * J^T + (15*lambda)^2 * I
        DLS->>DLS: solveCholesky(A, errVec, dualY) -> dq = W^-1 * J^T * dualY
        DLS->>DLS: Clamp step <= maxStepAngleRad (0.45), enforceJointConstraint()
        opt enableShoulderCoupling
            DLS->>DLS: applyShoulderCoupling()
        end
        DLS->>FK: Update FK
    end
    opt enableTwistDistribution
        Solver->>Aud: applyTwistDistribution() for all Pivot joints
    end
    Solver->>Aud: Full-skeleton enforceJointConstraint() + FK + Post-clamp error & CoM audit
    Aud-->>Caller: fx::Result<FullBodyIKResult, IkError>
```

**Mathematical & Numerical Engineering Highlights:**
- **Straight-Limb Hinge Singularity Breaking (`FullBodyIK.hpp:732–753`):** When a 3+-bone chain has a `JointKind::Hinge` mid-joint (knee/elbow), is nearly straight (`dot(d0, d1) > 0.985`), and the target lies inside total chain length (`goalDist < 0.999 * totalLen`), FABRIK pre-bulges `chainPos[midIdx]` along `normalize(cross(d1, hingeWorld) * flexSign)` by `max(0.12 * totalLen, 0.5 * sqrt(totalLen^2 - goalDist^2))`. This prevents locked-knee singular stalls without requiring ad-hoc pole offsets.
- **Dual-Space Normal Equations (`A = J W^{-1} J^T + \lambda^2 I`):** Instead of inverting an $N_{\text{dof}} \times N_{\text{dof}}$ matrix (which would be $1200 \times 1200$ on a 400-bone rig!), OrraMetal forms the dual task-space matrix of size `row × row` (e.g., `51 × 51` for 17 position effectors!). Damping is scaled into cm-lever units ($\lambda_{\text{cm}} = 15.0 \cdot \text{dlsDampingLambda}$) and rotational rows are scaled by $25.0\,\text{cm}$ lever-equivalence so position errors (cm) and orientation errors (rad) condition uniformly in double-precision Cholesky (`ik_math::solveCholesky`).
- **Lifted Dynamic Capacities (Lane C):** Previously hardcoded compile-time caps (`12` effectors, `48` task rows, `96` active DOFs, `16`-bone chains, `8`-vert support polygon) are completely replaced by `FullBodyIKConfig`-sized `std::vector` buffers pre-allocated once in `FullBodyIKWorkspace::prepare(skel, cfg)` and `FullBodyIKRequest::configure(cfg)`. Default caps are `32` effectors, `128` task rows, `512` active DOFs, `64`-bone chains, and `32` support vertices, configurable up to `1,024 / 4,096 / 16,384 / 4,096 / 1,024`.
- **18-Core Deterministic Batch Solving:** `solveBatchParallel(skel, requests, poses, workspaces, outResults, maxThreads)` dispatches through `engine::core::allCoreTeam().parallelForDeterministic`. Each character writes exclusively to its own `PoseBuffer` and `FullBodyIKWorkspace`, guaranteeing `0` heap allocations, zero cross-thread contention, and **bitwise `1T == 18T` identical `maxPositionErrorCm` and joint rotations** (`8.92×` speedup on 256 characters on M5 Max).

---

## 6. `ControlRig`: Flat `64 B` Topological Instruction Tape, Springs & Graph Compiler Bridge

**Header:** `OrraMetal/Engine/Rigging/ControlRig.hpp` (`1,045` lines)  
**Mirrored Config:** `Engine/Config/Rigging/control_rig_config.json` (Registry key: `"Rigging/ControlRig"`)

Unreal Engine 5.9's `URigVM` allocates polymorphic node objects, heap pin arrays, and bytecode indirection tables per rig instance. OrraMetal compiles procedural secondary motion and mechanical constraints into a flat, topologically sorted array of **`64 B` trivially copyable POD `RigInstruction`s** (exact half of an Apple Silicon 128-byte cache line — `> 15×` smaller than UE 5.9 RigVM nodes).

### 6.1 Exact `64 B` `RigInstruction` Layout & 10-Opcode Packing Table

```text
RigInstruction (sizeof == 64 B, alignof == 4, trivially copyable; 2 ops / 128 B cache line)
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 |  1 B | RigOpCode op          (0..9: Aim..RemapScalar)                   |
| 0x01 |  1 B | uint8_t   flags       (op-specific bit flags)                    |
| 0x02 |  2 B | uint16_t  targetBone  (0..65535; cylinderBone for Piston)        |
| 0x04 |  2 B | uint16_t  driverBoneA (0..65535; rodBone for Piston)             |
| 0x06 |  2 B | uint16_t  driverBoneB (0..65535; anchorBoneB for Piston)         |
| 0x08 |  2 B | uint16_t  scalarRegA  (0..65535 input register)                  |
| 0x0A |  2 B | uint16_t  scalarRegB  (0..65535 2nd input or RemapScalar output) |
| 0x0C |  2 B | uint16_t  springSlot  (0..65534 index into springs_[])           |
| 0x0E |  2 B | uint16_t  reserved_   (0; 16-byte header alignment)              |
| 0x10 | 12 B | float     vecA[3]     (aimAxis / twistAxis / offsetPos / ribDir) |
| 0x1C | 12 B | float     vecB[3]     (upAxis / gravityCmS2)                     |
| 0x28 |  8 B | int16_t   quatQ[4]    (SNORM16 unit quat offset, ~0.002 deg err) |
| 0x30 |  4 B | float     param0      (weight / omega / minExt / maxPitch / in0) |
| 0x34 |  4 B | float     param1      (zeta / maxExt / hingeMax / inMax)         |
| 0x38 |  4 B | float     param2      (gravityScale / maxAngleRad / outMin)      |
| 0x3C |  4 B | float     param3      (maxDeflectionRad / amplitudeCm / outMax)  |
+------+------+------------------------------------------------------------------+
```

| `RigOpCode` | Val | Target / Drivers | `flags` | `vecA` / `vecB` / `quatQ` | `param0..3` | Runtime Semantics (`ControlRigInstance::evaluate`) |
|---|---|---|---|---|---|---|
| `AimConstraint` | `0` | `targetBone` aims at `driverBoneA` | `0` | `vecA` = `aimAxisLocal`, `vecB` = `upAxisLocal` | `p0` = `weight` `[0,1]` | Shortest-arc `quatFromTo(curAim, toTarget)`, parent-local convert, NLERP by `weight`, partial FK from `targetBone` |
| `OrientConstraint` | `1` | `targetBone` ← `driverBoneA` (+ opt `driverBoneB`) | `bit 0`: dual driver | `quatQ` = `restOffset` | `p0` = `weight` `[0,1]` | If `flags & 1`, NLERPs `driverA`/`driverB` `0.5`, post-multiplies `restOffset`, blends by `weight` |
| `ParentConstraint` | `2` | `targetBone` ← `driverBoneA` | `0` | `vecA` = `localPosOffset`, `quatQ` = `localRotOffset` | `p0` = `weight` `[0,1]` | Computes world pos/rot from `driverA` + offset, converts into `targetBone`'s skeleton parent space, linear pos + NLERP rot blend |
| `HydraulicPiston` | `3` | `targetBone` = cylinder, `driverA` = rod, `driverB` = anchorB | `0` | `vecA` = `axisLocal` | `p0` = `minExtCm`, `p1` = `maxExtCm` | Aims cylinder `axisLocal` at `anchorB`, updates FK, slides rod along cylinder axis to `clamp(dist, minExt, maxExt)` (fast path if `parent[rod] == cyl`, else full world-to-parent convert), updates FK from `min(cyl, rod)` |
| `TwistDistribution` | `4` | `targetBone` ← `driverBoneA` | `0` | `vecA` = `twistAxisLocal` | `p0` = `ratio` | Decomposes `driverA` bind-delta swing-twist, writes `bindRot[target] * quatFromAxisAngle(axis, twistAng * ratio)` |
| `SpringBone` | `5` | `targetBone`, `springSlot` | `0` | `vecA` = `boneTipLocal`, `vecB` = `{0,0,gravityCmS2}` | `p0` = `omega`, `p1` = `zeta`, `p2` = `gravityScale`, `p3` = `maxDeflectionRad` | Exact closed-form `engine::graph::springMatrixExp(dt, omega, zeta)` on world tip position (`restTipWorld = rootPos + rot(tipLocal) + grav * (gravScale * 0.005f)`), clamps angular cone `<= maxDeflectionRad`, re-projects tip onto rigid `tipLen` |
| `BreathingRibs` | `6` | `targetBone`, `scalarRegA` (phase), `scalarRegB` (exertion) | `0` | `vecA` = `expansionAxisLocal` | `p0` = `maxPitchRad`, `p3` = `baseAmplitudeCm` | `wave = 0.5 + 0.5*sin(phase)`, `mult = 1 + 1.4*clamp(exert,0,1)`; translates local pos by `norm(vecA) * amp * wave * mult` and pitches `-maxPitch * wave * mult` around `+Y` |
| `TorsionBone` | `7` | `targetBone`, `scalarRegA` (angle) | `0` | `vecA` = `torsionAxisLocal` | `p0` = `shareWeight`, `p2` = `maxAngleRad` | Additive local rotation `clamp(rawAng * shareWeight, -maxAngleRad, +maxAngleRad)` about `vecA` |
| `LimitClamp` | `8` | `targetBone` | `bit 0`: `1`=Hinge, `0`=BallAndSocket | `vecA` = `primaryAxis` | `p0` = `minAngleRad`, `p1` = `maxAngleRad` | Runs `ik_math::enforceJointConstraint` (`swingLimitY = swingLimitZ = max(0.05, p1)` for BallAndSocket) |
| `RemapScalar` | `9` | `scalarRegA` → `scalarRegB` (`writesBone = false`) | `bit 1` (`2u`): smoothstep | — | `p0`=`inMin`, `p1`=`inMax`, `p2`=`outMin`, `p3`=`outMax` | Clamps `t = (x - inMin)/(inMax - inMin)` to `[0,1]`; if `flags & 2`, applies $t^2(3 - 2t)$; writes `outMin + (outMax - outMin) * t` |

### 6.2 Deterministic Kahn Topological Compilation & Cycle Rejection

`ControlRigBuilder::compile(skel)` validates every referenced bone (`ControlRigError::InvalidBoneIndex`), builds a directed dependency DAG, and runs deterministic Kahn sorting (breaking ties by ascending `insertionOrder`):
- **Bone Read-After-Write Edges:** If op $A$ writes `wb0 = targetBone` or `wb1 = secondaryWriteBone` (for `HydraulicPiston`'s rod bone) and op $B$ reads `driverBoneA` or `driverBoneB` matching `wb0`/`wb1`, adds edge $A \to B$.
- **Same-Bone Author-Order Edges:** If both $A$ and $B$ write the same `targetBone` and $A.\text{insertionOrder} < B.\text{insertionOrder}$, adds edge $A \to B$ (guaranteeing e.g. `SpringBone` always executes before a subsequent `LimitClamp` on the same bone).
- **Scalar Register Edges:** If $A$ is `RemapScalar` writing `outReg = scalarRegB` and $B$ reads `outReg` (`BreathingRibs`, `TorsionBone`, or chained `RemapScalar`), adds edge $A \to B$.
- **Cycle Rejection:** If `out.tape.size() != pending_.size()`, compilation fails cleanly with `ControlRigError::CyclicDependency` (never hangs or produces undefined evaluation order).

### 6.3 `Engine/Graph/compile.py` Export & Strict JSON Loading

- **`CompiledControlRig::exportToGraphJson(graphName)`:** Emits valid RFC 8259 Graph JSON (`version: 1`, `domain: "animation"`), exporting all `scalarInputs`, mapping every `SpringBone` instruction to an exact `springs[]` entry (`spring{slot}`, `omega`, `zeta`, `initial: 0.0`) with a clamped output node, `RemapScalar` to `smoothstep`, and `BreathingRibs` to `sin` + `mul`, directly consumable by `Engine/Graph/compile.py` (tested end-to-end via `--export-control-rig-graph` CLI parity).
- **`ControlRigBuilder::fromJson(obj, skel, cfg)`:** Parses `scalar_inputs[]` and `ops[]` from a strict `ConfigObject`. **Supported JSON op types:** `"aim"`, `"hydraulic_piston"`, `"twist"`, `"spring"`, `"breathing"`, `"torsion"`. (See [Section 15](#15-subtle-header-vs-config-nuances-edge-cases--troubleshooting-playbook) regarding the 4 C++-only fluent builder ops.)

---

## 7. `RbfCorrectives`: Multi-Kernel Pose-Space RBF & Vertex-Exact NEON `SparseDeltaMesh`

**Header:** `OrraMetal/Engine/Rigging/RbfCorrectives.hpp` (`777` lines)  
**Mirrored Config:** `Engine/Config/Rigging/rbf_correctives_config.json` (Registry key: `"Rigging/RbfCorrectives"`)

Pose-space radial basis function (RBF) correctives match Blender/Maya artist-sculpted shoulder, hip, knee, glove, and facial shapes vertex-for-vertex without paying UE 5.9's dense morph-target memory penalty (`24 B × totalVerts × numTargets`).

### 7.1 Analytical RBF Kernels, Distance Metrics & Build-Time Linear Solver

Given $N$ authored pose samples $\{\mathbf{q}_i, \mathbf{y}_i\}_{i=1}^N$ across $D$ weighted driver bones and $M$ output corrective channels, `RbfCorrectiveSolver::build()` assembles the symmetric $N \times N$ kernel matrix $\Phi_{ij} = \phi(d(\mathbf{q}_i, \mathbf{q}_j); \sigma) + \lambda \delta_{ij}$ in `double` precision (`tikhonovRegularization = 1e-6`) and solves $\Phi W = Y$ for the $N \times M$ weight matrix $W$:

| `RbfKernel` | Config String | Formula $\phi(r; \sigma)$ | Compact Support | Matrix Definiteness | Build-Time Solver Path (`solveLinearSystemMultiRhs`) |
|---|---|---|---|---|---|
| `CompactWendlandC2` (default) | `"wendland_c2"` | $(1 - r/\sigma)_+^4\,(4r/\sigma + 1)$ | **Yes** (`0` for $r \ge \sigma$) | Strictly SPD | Double-precision Cholesky fast-path |
| `Gaussian` | `"gaussian"` | $\exp\!\big(-(r/\sigma)^2\big)$ | No (rapid decay) | Strictly SPD | Double-precision Cholesky fast-path |
| `Multiquadric` | `"multiquadric"` | $\sqrt{r^2 + \sigma^2}$ | No | Conditionally PD | Auto-falls back to partial-pivoting LU |
| `ThinPlateSpline` | `"thin_plate_spline"` | $r^2 \ln(r + 10^{-9})$ (`0` if $r \le 10^{-12}$) | No | Conditionally PD | Auto-falls back to partial-pivoting LU |

**Distance Metrics (`RbfDistanceMetric`):**
- `QuaternionGeodesic` (`"quaternion_geodesic"`, default): $d(\mathbf{q}, \mathbf{c}_i) = \sqrt{\sum_{d=0}^{D-1} w_d \cdot \theta_{\text{KM}}(q_d, c_{i,d})^2}$ where $\theta_{\text{KM}}$ is the Kahan/Markley numerically stable geodesic angle (`quatAngleBetween`) avoiding float32 $\arccos(1-\epsilon)$ catastrophic cancellation near $0$.
- `SwingTwistEuclidean` (`"swing_twist_euclidean"`): Decomposes each driver quaternion into local orthonormal `(swingY, swingZ, twistAngle)` via `rbf_math::swingTwistCoords(q, twistAxisLocal)` and computes weighted Euclidean distance $\sqrt{\sum_d w_d \|\mathbf{s}_d - \mathbf{c}_{i,d}\|^2}$.

**Zero-Alloc Arbitrary-Driver NEON Evaluation (`evaluate` / `evaluateRots`):**
- `weightMatrix_` rows are padded to a multiple of 4 (`paddedTargetCount_ = (nTargets + 3) & ~3`).
- `evaluate(const PoseBuffer& pose, std::span<float> outWeights, bool clampOutputs = true)` reads driver rotations directly from `pose` inside `poseDistanceFromPose()` — lifting the historical 16-driver stack cap cleanly to **arbitrary driver counts** (`maxDrivers = 128` default, up to `4,096` via config; verified with `24` drivers on a 400-bone skeleton at `0` allocs!).
- When `phi == 0.f` (frequent with `CompactWendlandC2`), the entire row is skipped. Otherwise, ARM64 NEON executes `vfmaq_f32(acc, wv, vdupq_n_f32(phi))` 4 targets per instruction, then clamps outputs to `[minOutputWeight, maxOutputWeight]` (`[0, 1]`).

### 7.2 `SparseDeltaMesh` & `SoADeformMesh`: Contiguous vs. Indexed NEON Paths

`SparseDeltaTarget::buildFromDense(name, posDeltas, normDeltas, eps = 1e-5f)` strips every untouched vertex whose `|dp|^2 <= eps^2 && |dn|^2 <= eps^2` and checks whether the surviving `vertexIndices` form a contiguous index range (`vertexIndices[k] == firstContiguousVertex + k`). Delta arrays (`dx, dy, dz`, optional `dnx, dny, dnz`) are zero-padded to a multiple of 4 for branchless NEON loads.

During `SparseDeltaMesh::applyDeltasNeon(weights, meshInOut, activationEps = 1e-4f, renormalizeNormals = true)`:
1. **Activation Skip:** Targets with `|w| <= activationEps` or non-finite `w` cost `0` vertex memory traffic.
2. **Contiguous Fast Path (Direct 4-Wide NEON `vfmaq_f32`):** When `trg.contiguousSpan` holds and `firstContiguousVertex + padded <= meshInOut.paddedCount`, streams `posX/Y/Z` (and `normX/Y/Z`) 4 vertices per cycle directly in-place with zero gather/scatter overhead!
3. **Indexed Sparse Path (NEON Pre-Scale + Scatter):** Scales 4 deltas in NEON registers via `vmulq_f32`, then scatter-accumulates into `meshInOut.posX/Y/Z[i0..i3]`.
4. **Vectorized Normal Renormalization:** If any target modified normals and `renormalizeNormals == true`, runs a single 4-wide NEON pass using `engine::animation::neon_ops::rsqrtAccurate(n2)` across `paddedCount`.
5. **Memory Reduction Accounting:**
   - UE 5.9 dense baseline (`denseBaselineBytes()`): `24 B × totalVerts × targets` (`12 B` pos delta + `12 B` norm delta).
   - OrraMetal FP32 sparse (`memoryBytes()`): `12 B` (contiguous) or `16 B` (indexed) per *active* vertex only (no `vertexIndices` stored for contiguous targets; `~50×` smaller on typical `~2–4%` joint corrective patches).
   - OrraMetal Q16 sparse (`quantizedSparseBytes()`): `6 B/active vert` (contiguous) or `10 B/active vert` (indexed) + `28 B` target header (`> 100×` smaller than UE 5.9 dense morphs).

---

## 8. `Retargeter`: Canonical Bind-Delta Cross-Skeleton Transfer & Contact Pinning

**Header:** `OrraMetal/Engine/Rigging/Retargeter.hpp` (`478` lines)  
**Mirrored Config:** `Engine/Config/Rigging/retargeter_config.json` (Registry key: `"Rigging/Retargeter"`)

Sharing authored locomotion, climbing, vaulting, and fencing animations across skeletons of different statures (e.g., 172 cm Nell vs. 232 cm tall armored enemy), different spine bone counts (e.g., 3-bone spine → 5-bone spine), and differing DCC joint roll conventions fails under naive local-rotation copying. `AnimationRetargeter` solves all three problems in a single zero-allocation runtime pass (`retargetFrame`) and an offline compressed clip baker (`retargetClip`).

### 8.1 Roll-Invariant Canonical Bind-Delta Math & Uneven Chain Resampling

1. **Initialization & Proportional Scaling (`initialize`):**
   - Evaluates bind-pose model-space transforms for both `srcSkel` and `dstSkel` once and caches `srcBindModelRot_`, `dstBindModelRot_`, `srcBindModelPos_`, `dstBindModelPos_`, `srcBindPelvisPos_`, and `dstBindPelvisPos_`.
   - Measures summed Euclidean bind chain lengths across all `LeftLeg` + `RightLeg` chains (`srcLegSum`, `dstLegSum`) and `LeftArm` + `RightArm` chains (`srcArmSum`, `dstArmSum`).
   - Computes `heightScale_ = clamp(dstLegSum / srcLegSum, strideScaleMin, strideScaleMax)` (`[0.35, 3.0]`), falling back to `dstBindPelvisPos_.z / srcBindPelvisPos_.z` if no leg chains are mapped, and `armReachScale_ = clamp(dstArmSum / srcArmSum, strideScaleMin, strideScaleMax)` (falling back to `heightScale_`).
   - Prepares `ws.ikWorkspace` and `ws.ikRequest` from `ikSolver_.config()` and applies optional `dstConstraints`.
2. **Pelvis Transfer (`retargetFrame` Step 1):**
   - Scales source pelvis displacement relative to bind pose:
     $$\Delta \mathbf{p}_{\text{dst}} = \big(\Delta p_x \cdot s_h,\; \Delta p_y \cdot s_h,\; \Delta p_z \cdot s_h \cdot r_{\text{vert}}\big)$$
     where $r_{\text{vert}} = \text{pelvisVerticalFollowRatio}$ (`1.0`).
   - Transfers model-space orientation via the roll-invariant canonical bind-delta formula:
     $$R_{\text{dst,model}} = \big(R_{\text{src,model}} \cdot R_{\text{src,bind}}^{-1}\big) \cdot R_{\text{dst,bind}}$$
     Handles both root pelvis (`parentIndex < 0`) and non-root pelvis bones cleanly.
3. **Uneven-Count Semantic Chain Transfer (`retargetFrame` Step 2):**
   - Supports 8 `SemanticChainKind` roles: `Pelvis (0)`, `Spine (1)`, `LeftLeg (2)`, `RightLeg (3)`, `LeftArm (4)`, `RightArm (5)`, `NeckHead (6)`, `Custom (7)`.
   - For each non-pelvis target bone index $d_i \in [0, d_{\text{len}} - 1]$, computes normalized parameter $u = d_i / (d_{\text{len}} - 1)$ (or $0$ if $d_{\text{len}} = 1$), maps to fractional source index $s_f = u \cdot (s_{\text{len}} - 1)$, extracts neighboring source bind-deltas $\Delta_0, \Delta_1$, interpolates via `quatSlerp(d0, d1, frac)`, multiplies by `dstBindModelRot_[dstB]`, converts into current target parent space, preserves target `bindPos`/`bindScale`, and updates target FK.
   - Because `dstPoseOut` begins at `setBindPose(*dstSkel_)`, unmapped accessory/cloth/helper bones remain strictly stable in bind pose rather than inheriting garbage rotations.
4. **Contact-Preserving Post-Retarget `FullBodyIK` Pinning (`retargetFrame` Step 3):**
   - **Floor-Locked Feet (`enableFootIkPinning`):** Projects source tip offset from pelvis by `heightScale_`: `targetFootPos = dstPelvis + (srcTipPos - srcPelvis) * heightScale_`. If `ch.pinToFloorWhenContact` is set and `srcTipPos.z - floorZ <= footGroundContactThresholdCm` (`3.5 cm`), clamps `targetFootPos.z = floorZ` with high priority `footContactIkWeight` (`1.5`), setting `stats.leftFootPinned`/`rightFootPinned = true`. Swing feet use `footSwingIkWeight` (`0.85`) and still clamp `z >= floorZ` to prevent subterranean penetration.
   - **Two-Handed / World Grip Pinning (`enableHandIkPinning`):** Evaluates `hints.leftHandPin` / `hints.rightHandPin` (`HandContactPin`, `64 B`). When `useWorldTarget == true`, pins directly to `worldTargetPos` (with optional `matchRotation` using `handRotationIkWeight = 0.6`); when `useWorldTarget == false`, scales source hand offset from chain root by `armReachScale_`.
   - Solves all pinned effectors jointly in one zero-allocation `FullBodyIKSolver::solve()` call and reports `stats.maxIkResidualCm`.

### 8.2 Offline Compressed Clip Baking (`retargetClip`)

`retargetClip(srcClip, ws, hints)` (`Retargeter.hpp:469-523`) decodes each stored frame `f ∈ [0, srcClip.frameCount)` directly from `srcClip.rotKeys` (`PackedQuat48::decode()`) and `srcClip.posKeys` / `srcClip.constPos` (never sampling through `evaluateClip()`, so the final frame of a looping clip is never wrapped back to frame `0`!), executes `retargetFrame` per frame, and feeds the output `Transform` stream directly into `engine::animation::compressClip()` (emitting 48-bit smallest-three quaternion + 16-bit translation compressed `AnimationClipData`).

---

## 9. `CharacterWorkbench`: Orthographic Blocking Studio, Overflow Heatmaps & Isolated `PoseBook`

**Header:** `OrraMetal/Engine/Tools/CharacterWorkbench.hpp` (`684` lines)  
**Mirrored Config:** `Engine/Config/Tools/character_workbench_config.json` (Registry key: `"Tools/CharacterWorkbench"`)

`CharacterWorkbench` brings Nell's animation-blocking methodology directly into OrraMetal's live runtime: unobstructed true orthographic sagittal side views, synchronized 2×2 multi-angle wireframes, overflow-aware skin-weight heatmaps, joint-limit heatmaps, live hitbox/socket/CoM overlays, and a strictly isolated `PoseBook` preventing proposed transition drafts from ever mutating approved keyframes.

### 9.1 Camera Presets & Synchronized 2×2 Multi-Angle Quad View

`CharacterWorkbench::makeCameraPreset(preset, subjectCenterCm, aspect)` builds right-handed (`lookAtRH`, `orthoRH`, `perspRH`) view and projection matrices into `WorkbenchCamera` (`224 B`):

| `WorkbenchViewPreset` | Val | Projection | Camera Eye Offset (`d = 320 cm`) | Up Vector | Studio Blocking Purpose |
|---|---|---|---|---|---|
| `TrueSideView` | `0` | Orthographic (`halfH = 115 cm`) | `(0, -d, 0)` looking `+Y` | `(0, 0, +1)` | Primary unobstructed sagittal X-Z profile (+X forward goes right, +Z up) |
| `FrontView` | `1` | Orthographic | `(+d, 0, 0)` looking `-X` | `(0, 0, +1)` | Hip shift, knee tracking, shoulder tilt, turnout/alignment inspection |
| `ThreeQuarterFront` | `2` | Perspective (`fov = 42°`) | `az = 45°, el = 12°` (`d·cos(12°)·cos(45°), d·cos(12°)·sin(45°), d·sin(12°)`) | `(0, 0, +1)` | Silhouette readability and depth foreshortening check |
| `OppositeSideView` | `3` | Orthographic | `(0, +d, 0)` looking `-Y` | `(0, 0, +1)` | Reverse sagittal profile (+X forward goes left, +Z up) for asymmetric weapon/limb checks |
| `RearView` | `4` | Orthographic | `(-d, 0, 0)` looking `+X` | `(0, 0, +1)` | Scapula glide, spine curve, heel alignment, scabbard clearance |
| `TopDownView` | `5` | Orthographic | `(0, 0, +d)` looking `-Z` | `(+1, 0, 0)` | Footfall footprint, stride width, CoM inside 2D support polygon |
| `MultiAngleWireframe` | `6` | Perspective (`makeCameraPreset`) / 2×2 Quad (`makeMultiAngleQuadView`) | `panels[0..3]` = `[TrueSide, Front, ThreeQuarterFront, TopDown]` | — | Synchronized 4-angle frame capture bound to exact `sampleFrameIndex` |

### 9.2 Six-Layer Zero-Allocation `DebugDraw` Overlay Emitter (`emitOverlays`)

`emitOverlays(...)` runs with **strictly `0` heap allocations** (verified by `tests/RiggingGeometryPipelineTest.cpp` across both 21-bone humanoid and 12-weight 400-bone meshes):

1. **Anatomical Ground Grid & 8-Head Proportion Ruler (`drawAnatomicalGrid`):** Emits XY ground grid over `[-gridExtentCm, +gridExtentCm]` (`±160 cm`) at `gridMajorStepCm` (`20 cm`), white sagittal ground baseline at `y = 0`, and yellow vertical proportion ruler at `x = -0.6 * gridExtentCm` (`-96 cm`) with `proportionRulerHeadUnits` (`8`) horizontal ticks spaced by `headUnitHeightCm` (`22.5 cm`, spanning `180 cm`).
2. **Skeleton Wireframe & Joint-Limit Violation Heatmap (`drawSkeleton` + `drawJointLimitHeatmap`):** Draws parent→child bone lines and joint spheres (`radius = 1.4 cm`, inflated to **`3.0 cm`** when violating `ratio >= jointErrorThreshold`). Color precedence:
   - If `drawJointLimitHeatmap` and `b < jointViolationRatios.size()`: `jointViolationHeatmapColor(ratio)` ramps Green (`<= 0`) → Amber (`jointWarnThreshold = 0.70`) → Red (`>= jointErrorThreshold = 0.95`, `kColorRed`).
   - Else if `b < boneSides.size()`: `BoneSideTag::Left` = Cyan, `Right` = Orange, `Center` = Green.
3. **Overflow-Aware Skin-Weight Heatmap (`drawSkinWeightHeatmap`):** Supports `skinHeatmapBoneIndex` across **`[0, 65535]`**! Queries `v.boneWeight(uint16_t(targetB))` (summing across **inline slots `0..3` AND all `extraInfluences`**, verified reading bone `399` in overflow slot `11` with `0` heap allocs!). Averages triangle vertex weights and maps `[0..1]` through `skinWeightHeatmapColor`: Dark Blue (`< 0.01`) → Cyan → Green (`0.50`) → Yellow → Red (`1.0`).
4. **Live Bone-Transformed Hitboxes (`drawHitboxes`):** Transforms every `BoneColliderDescriptor` in `FittedColliderSet` into live bone pose (`bPos + quatRotate(bRot, local)`) and emits magenta `DebugCategory::Physics` capsules, OBBs, or convex hull triangle wireframes.
5. **Socket Orthonormal Basis Gizmos (`drawSockets`):** Emits RGB XYZ arrows of length `socketAxisLengthCm` (`12 cm`) + 3D text anchor label (`s.name`) at `worldPos + (0, 0, 0.5*len)`.
6. **Center-of-Mass Plumb Line & Support Polygon (`drawComAndSupport`):** Draws the 2D `SupportPolygon` outline in Cyan at `z = floorZ + 0.5 cm`, a `3.5 cm` CoM sphere, vertical plumb line to floor, and `2.0 cm` floor contact dot — colored **Green** when `inside == true`, or **Red** plus a horizontal recovery arrow pointing from `plumbFoot` to `closestXY` when outside!

### 9.3 `PoseBook` Immutability Lifecycle & Strip Export

```mermaid
stateDiagram-v2
    [*] --> EmptyBook: PoseBook(maxEntries = 128)
    EmptyBook --> ApprovedAnchored: approvePose(actionName, snap)\n[forces phase = ApprovedKey,\nrejects duplicate actionName]

    state ApprovedAnchored {
        [*] --> ImmutableKeys
        ImmutableKeys: approved_[] is append-only\nNever overwritten by proposals
        ImmutableKeys --> ImmutableKeys: approvePose(newUniqueName, snap)\n[assigns monotonic approvalId]
    }

    ApprovedAnchored --> ReviewingProposals: addProposedTransition(name, fromId, toId, frames)\n[validates fromId exists; toId == 0 or exists]
    state ReviewingProposals {
        [*] --> DraftTransitions
        DraftTransitions: Numbered frames with BlockingPhase\n(Anticipation / Transfer / Passing /\nContact / FollowThrough / Recovery)
        DraftTransitions --> ExportedStrip: exportComparisonStripJson(id)\nexportComparisonStripCsv(id)
        ExportedStrip --> DraftTransitions: Iterate & refine transition
    }

    ReviewingProposals --> ApprovedAnchored: clearProposals()\n[wipes proposals_ ONLY;\napproved_[] remains 100% intact]
```

**Portability Guarantee:** Both `exportComparisonStripJson(transitionId)` (strict RFC 8259 JSON with `schema_version: 1`, `approved_pose_count`, `from_approval_id`, `to_approval_id`, and per-frame `frame`, `label`, `phase`, `com_cm`, `left_foot_z_cm`, `right_foot_z_cm`, `max_joint_violation`, `joint_count`) and `exportComparisonStripCsv(transitionId)` generate standalone offline review artifacts that work completely away from the development machine.

---

## 10. Exact Byte-Offset Struct & Memory Layout Atlas (ARM64 LP64 Verified)

Every `sizeof`, `alignof`, and field offset below was measured directly against Apple Clang C++20 on Apple Silicon ARM64 (`LP64`, `simd_float3` = `16 B` `alignas(16)`, `simd_float4` = `16 B` `alignas(16)`, `simd_float2` = `8 B` `alignas(8)`, `Quat` = `16 B` `alignas(16)`).

### 10.1 Geometry & Mesh Packing Structs

```text
SkinnedVertex (sizeof == 112 B, alignof == 16; offline/editable mesh vertex)
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 | 16 B | V3 pos                   (simd_float3: x, y, z + 4 B SIMD lane)  |
| 0x10 | 16 B | V3 normal                (simd_float3)                           |
| 0x20 | 16 B | V4 tangent               (simd_float4: xyz + bitangent sign w)   |
| 0x30 |  8 B | V2 uv                    (simd_float2)                           |
| 0x38 |  8 B | uint16_t boneIndices[4]  (inline 65,535-bone indices)            |
| 0x40 | 16 B | float boneWeights[4]     (inline FP32 weights)                   |
| 0x50 | 24 B | std::vector<SkinInfluence> extraInfluences (0 allocs if <= 4w!)  |
| 0x68 |  4 B | uint32_t materialSlot                                            |
| 0x6C |  4 B | [4 B tail padding to 16-byte struct alignment]                   |
+------+------+------------------------------------------------------------------+

SkinInfluence (sizeof == 8 B, alignof == 4)
+------+------+------------------------------------------------------------------+
| 0x00 |  2 B | uint16_t boneIndex       (0..65535)                              |
| 0x02 |  2 B | [2 B padding]                                                    |
| 0x04 |  4 B | float    weight                                                  |
+------+------+------------------------------------------------------------------+

CookMeshletDesc (sizeof == 64 B, alignof == 4, trivially copyable; AssetCooker.hpp)
+------+------+------------------------------------------------------------------+
| 0x00 |  4 B | uint32_t vertexOffset    (start in vertexIndices[])              |
| 0x04 |  4 B | uint32_t vertexCount     (<= maxMeshletVertices, default 64)     |
| 0x08 |  4 B | uint32_t primitiveOffset (start in primitiveIndices[])           |
| 0x0C |  4 B | uint32_t triangleCount   (<= maxMeshletTriangles, default 124)   |
| 0x10 | 12 B | float    boundCenter[3]  (Ritter+refined sphere center cm)       |
| 0x1C |  4 B | float    boundRadius     (strict containment radius cm)          |
| 0x20 | 12 B | float    coneApex[3]     (conservative back-projected cone apex) |
| 0x2C |  4 B | float    coneCutoff      (sin(halfAngle), 1.0 = cull disabled)   |
| 0x30 | 12 B | float    coneAxis[3]     (unit mean normal axis)                 |
| 0x3C |  4 B | uint32_t materialIndex   (single material per meshlet)           |
+------+------+------------------------------------------------------------------+
```

### 10.2 Core Rigging & Collider Structs

```text
JointConstraint (sizeof == 112 B, alignof == 16; FullBodyIK.hpp)
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 |  4 B | uint32_t  boneIndex                                              |
| 0x04 |  1 B | JointKind kind                  (0..5: Free..Fixed)              |
| 0x05 | 11 B | [11 B padding to 16-byte align for V3 primaryAxis]               |
| 0x10 | 16 B | V3        primaryAxis           (twist / hinge axis)             |
| 0x20 | 16 B | V3        secondaryAxis         (swing Y reference)              |
| 0x30 |  4 B | float     swingLimitYRad        (default 1.2)                    |
| 0x34 |  4 B | float     swingLimitZRad        (default 1.2)                    |
| 0x38 |  4 B | float     twistMinRad           (default -0.8)                   |
| 0x3C |  4 B | float     twistMaxRad           (default +0.8)                   |
| 0x40 |  4 B | float     hingeMinRad           (default 0.0)                    |
| 0x44 |  4 B | float     hingeMaxRad           (default 2.45)                   |
| 0x48 |  4 B | float     stiffness             (default 1.0; W^-1 compliance)   |
| 0x4C |  4 B | float     boneMassKg            (default 1.5; CoM weight)        |
| 0x50 |  4 B | int32_t   coupledDriverBone     (-1 = none)                      |
| 0x54 |  4 B | float     couplingRatio         (default 0.33)                   |
| 0x58 |  4 B | float     couplingThresholdRad  (default 0.52 ~ 30 deg)          |
| 0x5C |  4 B | int32_t   twistSourceBone       (-1 = none)                      |
| 0x60 |  4 B | float     twistDistributionRatio(default 0.5)                    |
| 0x64 | 12 B | [12 B tail padding to 16-byte struct alignment]                  |
+------+------+------------------------------------------------------------------+

IkEffector (sizeof == 96 B, alignof == 16; FullBodyIK.hpp)
+------+------+------------------------------------------------------------------+
| 0x00 |  1 B | EffectorKind kind          (0=Pos, 1=PosRot, 2=LookAt, 3=Pelvis) |
| 0x01 |  3 B | [3 B padding]                                                    |
| 0x04 |  4 B | uint32_t     boneIndex                                           |
| 0x08 |  4 B | int32_t      chainRootBone (-1 = full body; >=0 = sub-chain)     |
| 0x0C |  4 B | [4 B padding]                                                    |
| 0x10 | 16 B | V3           targetPos                                           |
| 0x20 | 16 B | Quat         targetRot                                           |
| 0x30 | 16 B | V3           lookAxisLocal (default {1, 0, 0})                   |
| 0x40 | 16 B | V3           poleTargetPos                                       |
| 0x50 |  1 B | bool         usePoleTarget                                       |
| 0x51 |  3 B | [3 B padding]                                                    |
| 0x54 |  4 B | float        posWeight     (default 1.0)                         |
| 0x58 |  4 B | float        rotWeight     (default 0.5)                         |
| 0x5C |  1 B | bool         active        (default true)                        |
| 0x5D |  3 B | [3 B tail padding]                                               |
+------+------+------------------------------------------------------------------+
```

### 10.3 Summary Table of Verified Struct Footprints

| Struct | Header | `sizeof` | `alignof` | Cache-Line Density (128 B M5 Max) |
|---|---|---:|---:|---|
| `QuantizedSkinInfluence` | `MeshProcessor.hpp` | `4 B` | `2` | `32` influences / cache line |
| `SkinInfluence` | `MeshProcessor.hpp` | `8 B` | `4` | `16` influences / cache line |
| `HullPlane` | `ColliderFitter.hpp` | `32 B` | `16` | `4` planes / cache line |
| `RbfDriverBone` | `RbfCorrectives.hpp` | `32 B` | `16` | `4` drivers / cache line |
| `QuantizedSkinnedVertex` | `MeshProcessor.hpp` | `44 B` | `4` | `2.91` vertices / cache line |
| `CookVertex` | `AssetCooker.hpp` | `48 B` | `4` | `2.67` vertices / cache line |
| `FittedCapsule` | `ColliderFitter.hpp` | `48 B` | `16` | `2.67` capsules / cache line |
| `RigInstruction` | `ControlRig.hpp` | `64 B` | `4` | **Exact `2` ops / cache line** |
| `CookMeshletDesc` | `AssetCooker.hpp` | `64 B` | `4` | **Exact `2` meshlets / cache line** |
| `HandContactPin` | `Retargeter.hpp` | `64 B` | `16` | **Exact `2` pins / cache line** |
| `IkEffector` | `FullBodyIK.hpp` | `96 B` | `16` | `1.33` effectors / cache line |
| `FittedObb` | `ColliderFitter.hpp` | `96 B` | `16` | `1.33` OBBs / cache line |
| `JointConstraint` | `FullBodyIK.hpp` | `112 B` | `16` | `1.14` constraints / cache line |
| `SkinnedVertex` | `MeshProcessor.hpp` | `112 B` | `16` | `1.14` vertices / cache line |
| `WorkbenchCamera` | `CharacterWorkbench.hpp` | `224 B` | `16` | `1.75` cache lines / camera |

---

## 11. Complete C++20 API Reference Catalog

### 11.1 `Engine/Geometry/MeshProcessor.hpp` (`namespace engine::geometry`)

- **Enums:** `MeshProcError { None, EmptyMesh, InvalidIndexBuffer, InvalidParameters, EmptySeeds }`
- **Config:** `MeshProcessorConfig::fromConfig(obj, filePath)`, `MeshProcessorConfig::loadDefaultConfig(registry)` (`"Geometry/MeshProcessor"`)
- **Vertex & Packing Types:**
  - `SkinInfluence { uint16_t boneIndex; float weight; }`
  - `SkinnedVertex`: `toCookVertex()`, `forEachInfluence(fn)`, `slotCount()`, `activeInfluenceCount(eps=0)`, `boneWeight(boneIdx)`, `totalWeight()`, `dominantInfluence()`, `influences()`, `clearInfluences()`, `addRawInfluence(boneIdx, weight)`, `setInfluences(rawInfs, maxInfluences=0)`, `normalizeWeights(maxInfluences=0)`
  - `QuantizedSkinInfluence { uint16_t boneIndex; uint16_t weight; }`
  - `QuantizedSkinnedVertex`: `static pack(v, overflowOut=nullptr, maxBoneInfluences=0)`, `totalQuantizedWeight(overflowBuf={})`
  - `QuantizedSkinnedMesh { vertices, extraInfluences, maxInfluencesPerVertex }`
  - `EditableMesh`: `triangleCount()`, `triMaterial(triIdx)`, `toCookVertices()`, `packQuantizedMesh(maxBoneInfluences=0)`, `packQuantizedVertices()` *(4-weight inline only!)*
- **Processing Entrypoints:**
  - `fx::Result<MeshletBuildResult, MeshProcError> buildMeshlets(mesh, cfg={})`
  - `fx::Result<QemSimplifyResult, MeshProcError> simplifyQem(src, targetTriangleCount, maxGeometricError=+inf, cfg={})`
  - `fx::Result<VoronoiFractureResult, MeshProcError> preFractureVoronoi(closedMesh, seedPointsCm, interiorMaterialId=1, stressAxisScale={1,1,1}, densityKgM3=-1, cfg={})`
  - `VoronoiFractureResult::buildDestructionTopology(outCells, outBonds, matKind=MasonryStone)`

### 11.2 `Engine/Geometry/ColliderFitter.hpp` (`namespace engine::geometry`)

- **Enums:** `ColliderFitError { None, InsufficientPoints, DegenerateGeometry, InvalidSkeleton }`, `FittedShapeKind { Capsule, Obb, ConvexHull }`
- **Config:** `ColliderFitterConfig::fromConfig(obj, filePath)`, `ColliderFitterConfig::loadDefaultConfig(registry)` (`"Geometry/ColliderFitter"`)
- **Shapes & Export:**
  - `FittedCapsule::signedDistance(V3 p)`
  - `FittedObb::contains(V3 p, float eps=1e-3f)`
  - `HullPlane { V3 normal; float distance; }`
  - `FittedConvexHull::maxPointExcess(std::span<const V3> pts)`
  - `BoneColliderDescriptor { boneIndex, name, shape, capsule, obb, hull, estimatedMassKg, sourceVertexCount }`
  - `FittedColliderSet::exportToJson()` / `FittedColliderSet::importFromJson(const ConfigObject&)` (`"coordinate_space": "bone_local_cm"`, lossless capsule/OBB/convex-hull round-trip)
- **Fitting Entrypoints:**
  - `fx::Result<FittedCapsule, ColliderFitError> fitCapsulePca(pts, paddingCm=0.15f, maxJacobiIterations=32, minExtentCm=0.05f)`
  - `fx::Result<FittedObb, ColliderFitError> fitObbPca(pts, paddingCm=0.1f, maxJacobiIterations=32, minExtentCm=0.05f)`
  - `fx::Result<FittedConvexHull, ColliderFitError> computeQuickhull3D(pts, cfg={})`
  - `fx::Result<FittedColliderSet, ColliderFitError> fitSkinnedHitboxes(skinnedMesh, skel, boneNames={}, requestedShape=Capsule, cfg={})`

### 11.3 `Engine/Rigging/FullBodyIK.hpp` (`namespace engine::rigging`)

- **Enums:** `IkError { None, InvalidSkeleton, WorkspaceTooSmall, InvalidBoneIndex, NonFiniteTarget }`, `JointKind { Free, BallAndSocket, Hinge, Pivot, Coupled, Fixed }`, `EffectorKind { Position, PositionAndRotation, LookAt, PelvisHeight }`
- **Config:** `FullBodyIKConfig::fromConfig(obj, filePath)`, `FullBodyIKConfig::loadDefaultConfig(registry)` (`"Rigging/FullBodyIK"`)
- **Math Utilities (`namespace ik_math`):** `safeNormalize`, `isFinite3`, `isFiniteQuat`, `makeJointFrame`, `decomposeSwingTwist`, `enforceJointConstraint`, `quatFromTo`, `solveCholesky`
- **State & Request Structs:**
  - `SupportPolygon`: `reserve(cap)`, `configure(cfg)`, `clear()`, `addVertex(V2)`, `buildConvexHull()`, `containsOrProject(V2 p, V2& outClosest)`
  - `FullBodyIKRequest`: `reserve(cap)`, `configure(cfg)`, `clearEffectors()`, `addEffector(eff)`
  - `FullBodyIKWorkspace`: `memoryBytes()`, `prepare(skel, cfg={})`, `setConstraint(c)`, `jointViolations()`
  - `FullBodyIKResult { iterationsUsed, maxPositionErrorCm, maxRotationErrorRad, centerOfMassCm, projectedComXY, comInsideSupport, maxJointViolationRatio, converged }`
- **Solver (`FullBodyIKSolver`):**
  - `config()`, `setConfig(cfg)`
  - `fx::Result<FullBodyIKResult, IkError> solve(skel, req, pose, ws) const noexcept` *(0 heap allocs)*
  - `void solveBatchParallel(skel, requests, poses, workspaces, outResults, maxThreads=0) const` *(0 heap allocs, 1T == 18T bitwise exact)*

### 11.4 `Engine/Rigging/ControlRig.hpp` (`namespace engine::rigging`)

- **Enums:** `ControlRigError { None, InvalidBoneIndex, CyclicDependency, RegisterOverflow, InstructionOverflow, InvalidJsonSchema, UnknownScalarInput }`, `RigOpCode { AimConstraint, OrientConstraint, ParentConstraint, HydraulicPiston, TwistDistribution, SpringBone, BreathingRibs, TorsionBone, LimitClamp, RemapScalar }`
- **Config:** `ControlRigConfig::fromConfig(obj, filePath)`, `ControlRigConfig::loadDefaultConfig(registry)` (`"Rigging/ControlRig"`)
- **Compiled Artifact (`CompiledControlRig`):** `memoryBytes()`, `findScalarRegister(name)`, `exportToGraphJson(graphName)`
- **Builder (`ControlRigBuilder`):** `addScalarInput`, `addAim`, `addOrient`, `addParent`, `addHydraulicPiston`, `addTwistDistribution`, `addSpringBone`, `addBreathingRibs`, `addTorsionBone`, `addLimitClamp`, `addRemapScalar`, `compile(skel)`, `static fromJson(obj, skel, cfg={})`
- **Runtime Instance (`ControlRigInstance`):** `bind(compiled)`, `resetSprings()`, `setScalar(regIdx, val)`, `setScalar(name, val)`, `getScalar(regIdx)`, `evaluate(skel, pose, dtSec) noexcept` *(0 heap allocs, 0 virtual calls)*

### 11.5 `Engine/Rigging/RbfCorrectives.hpp` (`namespace engine::rigging`)

- **Enums:** `RbfKernel { Gaussian, Multiquadric, ThinPlateSpline, CompactWendlandC2 }`, `RbfDistanceMetric { QuaternionGeodesic, SwingTwistEuclidean }`, `RbfError { None, EmptyPoseLibrary, DimensionMismatch, SingularSystem, InvalidParameter, VertexCountMismatch }`
- **Config:** `RbfCorrectivesConfig::fromConfig(obj, filePath)`, `RbfCorrectivesConfig::loadDefaultConfig(registry)` (`"Rigging/RbfCorrectives"`)
- **Math Utilities (`namespace rbf_math`):** `evalKernel`, `swingTwistCoords`, `solveLinearSystemMultiRhs`
- **Solver (`RbfCorrectiveSolver`):** `static build(drivers, targetNames, poses, cfg={}, overrideRadius=-1, overrideKernel=CompactWendlandC2, useOverrideKernel=false)`, `poseCount()`, `targetCount()`, `driverCount()`, `targetNames()`, `drivers()`, `kernel()`, `memoryBytes()`, `evaluateRots(queryRots, outWeights, clampOutputs=true) noexcept`, `evaluate(pose, outWeights, clampOutputs=true) noexcept`
- **Sparse Deformation Types:**
  - `SparseDeltaTarget::buildFromDense(name, posDeltas, normDeltas={}, eps=1e-5f)`
  - `SoADeformMesh`: `resize(count)`, `position(i)`, `normal(i)`
  - `SparseDeltaMesh`: `addTarget(target)`, `vertexCount()`, `targetCount()`, `targets()`, `memoryBytes()`, `quantizedSparseBytes()`, `denseBaselineBytes()`, `compressionRatioVsDense()`, `applyDeltasNeon(weights, meshInOut, activationEps=1e-4f, renormalizeNormals=true) noexcept`

### 11.6 `Engine/Rigging/Retargeter.hpp` (`namespace engine::rigging`)

- **Enums:** `SemanticChainKind { Pelvis, Spine, LeftLeg, RightLeg, LeftArm, RightArm, NeckHead, Custom }`, `RetargetError { None, InvalidSkeleton, InvalidChainMapping, WorkspaceNotPrepared, EmptyClip }`
- **Config:** `RetargeterConfig::fromConfig(obj, filePath)`, `RetargeterConfig::loadDefaultConfig(registry)` (`"Rigging/Retargeter"`)
- **Types:** `BoneChainMapping`, `HandContactPin`, `RetargetFrameHints`, `RetargetFrameStats`, `RetargetWorkspace`
- **Retargeter (`AnimationRetargeter`):**
  - `AnimationRetargeter(RetargeterConfig cfg, FullBodyIKConfig ikCfg={})`
  - `fx::Result<fx::Unit, RetargetError> initialize(srcSkel, dstSkel, srcPelvisBone, dstPelvisBone, chains, ws, dstConstraints={})`
  - `heightScale()`, `armReachScale()`
  - `fx::Result<RetargetFrameStats, RetargetError> retargetFrame(srcPose, dstPoseOut, ws, hints={}) const noexcept` *(0 heap allocs)*
  - `fx::Result<AnimationClipData, RetargetError> retargetClip(srcClip, ws, hints={}) const`

### 11.7 `Engine/Tools/CharacterWorkbench.hpp` (`namespace engine::tools`)

- **Enums:** `WorkbenchViewPreset { TrueSideView, FrontView, ThreeQuarterFront, OppositeSideView, RearView, TopDownView, MultiAngleWireframe }`, `BoneSideTag { Center, Left, Right }`, `BlockingPhase { ApprovedKey, Anticipation, Transfer, Passing, Contact, FollowThrough, Recovery }`, `WorkbenchError { None, CapacityExceeded, DuplicateApprovalName, ApprovalNotFound, ApprovedPoseImmutable }`
- **Config:** `CharacterWorkbenchConfig::fromConfig(obj, filePath)`, `CharacterWorkbenchConfig::loadDefaultConfig(registry)` (`"Tools/CharacterWorkbench"`)
- **PoseBook (`PoseBook`):** `static captureSnapshot(...)`, `approvePose(actionName, snapshot)`, `addProposedTransition(transitionName, fromApprovalId, toApprovalId, frames)`, `findApproved(approvalId)`, `approvedPoses()`, `proposedTransitions()`, `clearProposals()`, `exportComparisonStripJson(transitionId)`, `exportComparisonStripCsv(transitionId)`
- **Workbench (`CharacterWorkbench`):** `config()`, `jointViolationHeatmapColor(ratio)`, `static skinWeightHeatmapColor(weight)`, `makeCameraPreset(preset, subjectCenterCm={0,0,90}, aspect=16/9)`, `makeMultiAngleQuadView(subjectCenterCm, sampleFrameIndex, panelAspect=1.0)`, `emitOverlays(dd, skel, pose, opts, boneSides={}, jointViolationRatios={}, skinnedMesh=nullptr, colliders=nullptr, sockets={}, comCm=nullptr, supportPoly=nullptr) const noexcept` *(0 heap allocs)*

---

## 12. Mirrored Strict JSON Configuration Reference & High-Capacity Overrides

All seven JSON configs enforce `schema_version: 1` and reject unknown keys (`finishStrict()`) or out-of-range values at load time via `engine::core::ConfigRegistry`. Every default below has been audited 1:1 against both the live `.json` file on disk and the C++ `struct` member initializers.

### 12.1 `Engine/Config/Rigging/full_body_ik_config.json` (`"Rigging/FullBodyIK"`)

| JSON Key | C++ Field | Default | Strict Valid Range | Effect / Override Guidance |
|---|---|---:|---|---|
| `max_iterations` | `maxIterations` | `16` | `[1, 4096]` | DLS outer iterations (`24` for tight two-handed weapon stances) |
| `max_effectors` | `maxEffectors` | `32` | `[1, 1024]` | Pre-allocated effector slots (lifted from old `12`) |
| `max_task_rows` | `maxTaskRows` | `128` | `[3, 4096]` | Max stacked Jacobian rows (`3` per Pos/LookAt, `6` per PosRot) |
| `max_active_dofs` | `maxActiveDofs` | `512` | `[1, 16384]` | Max active bones in DLS (`3` cols/bone; covers 400+ bone bosses) |
| `max_chain_length` | `maxChainLength` | `64` | `[2, 4096]` | Max FABRIK limb chain depth (lifted from old `16`) |
| `max_support_vertices` | `maxSupportVertices` | `32` | `[3, 1024]` | Max 2D convex support polygon vertices (lifted from old `8`) |
| `position_tolerance_cm` | `positionToleranceCm` | `0.05` | `[1e-6, 1000]` | Early-exit position residual threshold |
| `rotation_tolerance_rad` | `rotationToleranceRad` | `0.005` | `[1e-6, π]` | Early-exit orientation/gaze residual threshold |
| `dls_damping_lambda` | `dlsDampingLambda` | `0.12` | `[1e-6, 1000]` | Scaled by `15.0 cm` inside `solve()` before squaring |
| `max_step_angle_rad` | `maxStepAngleRad` | `0.45` | `[0.001, π]` | Per-iteration per-bone angular step clamp |
| `fabrik_warmstart_iterations` | `fabrikWarmstartIterations` | `4` | `[0, 512]` | `0` disables FABRIK warm-start (pure DLS) |
| `com_balance_gain` | `comBalanceGain` | `0.65` | `[0, 1]` | Pelvis XY shift fraction toward support polygon |
| `com_max_shift_cm` | `comMaxShiftCm` | `18.0` | `[0, 10000]` | Maximum single-solve pelvis XY balance shift |
| `pelvis_height_stiffness` | `pelvisHeightStiffness` | `0.85` | `[0, 1]` | Pelvis Z height blend stiffness |
| `gaze_stiffness` | `gazeStiffness` | `0.75` | `[0, 1]` | LookAt row weight multiplier |
| `enable_shoulder_coupling` | `enableShoulderCoupling` | `true` | `bool` | Enables per-iteration `JointKind::Coupled` clavicle drive |
| `enable_twist_distribution` | `enableTwistDistribution` | `true` | `bool` | Enables post-DLS `JointKind::Pivot` forearm/roll distribution |

### 12.2 `Engine/Config/Rigging/control_rig_config.json` (`"Rigging/ControlRig"`)

| JSON Key | C++ Field | Default | Strict Valid Range | Effect / Override Guidance |
|---|---|---:|---|---|
| `max_instructions` | `maxInstructions` | `256` | `[1, 65536]` | Maximum compiled `64 B` `RigInstruction` ops |
| `max_scalar_registers` | `maxScalarRegisters` | `64` | `[1, 65535]` | Pre-allocated scalar register file (`128+` for rich facial/cloth rigs) |
| `max_spring_slots` | `maxSpringSlots` | `64` | `[1, 65535]` | Pre-allocated `SpringBoneState` slots (max `65,535` via `uint16_t`) |
| `default_spring_omega` | `defaultSpringOmega` | `14.0` | `[0.01, 2000]` | Natural angular frequency (rad/s) when `omega <= 0` |
| `default_spring_zeta` | `defaultSpringZeta` | `0.72` | `[0, 100]` | Damping ratio (`< 1` underdamped, `1` critical) when `zeta < 0` |
| `default_gravity_cm_s2` | `defaultGravityCmS2` | `-980.665` | `[-1e5, 1e5]` | Stored into `SpringBone::vecB.z` |
| `max_spring_dt_sec` | `maxSpringDtSec` | `0.1` | `[1e-5, 10]` | Upper `dt` clamp when `allow_substep_clamping == true` |
| `breathing_base_hz` | `breathingBaseHz` | `0.25` | `[0.01, 20]` | Caller-side rest breathing frequency constant (`15` breaths/min) |
| `breathing_exertion_hz_gain` | `breathingExertionHzGain` | `0.65` | `[0, 20]` | Caller-side additional breathing Hz at `exertion == 1.0` |
| `allow_substep_clamping` | `allowSubstepClamping` | `true` | `bool` | Clamps `dtSec` to `[0, maxSpringDtSec]` |

### 12.3 `Engine/Config/Rigging/rbf_correctives_config.json` (`"Rigging/RbfCorrectives"`)

| JSON Key | C++ Field | Default | Strict Valid Range | Effect / Override Guidance |
|---|---|---:|---|---|
| `default_kernel` | `defaultKernel` | `"wendland_c2"` | `"gaussian"`, `"multiquadric"`, `"thin_plate_spline"`, `"wendland_c2"` | Default interpolation kernel |
| `default_distance_metric` | `defaultDistanceMetric` | `"quaternion_geodesic"` | `"quaternion_geodesic"`, `"swing_twist_euclidean"` | Pose distance space |
| `max_poses` | `maxPoses` | `512` | `[1, 16384]` | Max authored pose samples $N$ |
| `max_drivers` | `maxDrivers` | `128` | `[1, 4096]` | Max driver bones $D$ |
| `max_targets` | `maxTargets` | `512` | `[1, 65535]` | Max corrective channels $M$ |
| `default_radius` | `defaultRadius` | `1.25` | `[1e-4, 10000]` | Kernel support/width $\sigma$ (radians) |
| `tikhonov_regularization` | `tikhonovRegularization` | `1e-6` | `[0, 100]` | Diagonal $\lambda I$ stabilizer for $\Phi W = Y$ |
| `min_output_weight` | `minOutputWeight` | `0.0` | `[-100, 0]` | Lower clamp when `clampOutputs == true` |
| `max_output_weight` | `maxOutputWeight` | `1.0` | `[0.01, 100]` | Upper clamp when `clampOutputs == true` |
| `activation_epsilon` | `activationEpsilon` | `1e-4` | `[0, 1]` | Threshold below which targets skip vertex work |
| `sparse_delta_epsilon` | `sparseDeltaEpsilon` | `1e-5` | `[0, 10]` | Threshold for pruning near-zero deltas during `buildFromDense` |
| `renormalize_normals` | `renormalizeNormals` | `true` | `bool` | Default NEON normal renormalization toggle |

### 12.4 `Engine/Config/Rigging/retargeter_config.json` (`"Rigging/Retargeter"`)

| JSON Key | C++ Field | Default | Strict Valid Range | Effect / Override Guidance |
|---|---|---:|---|---|
| `max_chains` | `maxChains` | `64` | `[1, 4096]` | Max `BoneChainMapping` entries per retargeter |
| `stride_scale_min` | `strideScaleMin` | `0.35` | `[0.01, 1]` | Minimum clamped leg/arm height ratio |
| `stride_scale_max` | `strideScaleMax` | `3.0` | `[1, 100]` | Maximum clamped leg/arm height ratio |
| `foot_ground_contact_threshold_cm` | `footGroundContactThresholdCm` | `3.5` | `[0, 500]` | Source foot height above `floorZ` qualifying as planted |
| `foot_floor_z_cm` | `footFloorZCm` | `0.0` | `[-1e6, 1e6]` | Default ground plane Z when `hints.overrideFloorZ == false` |
| `enable_foot_ik_pinning` | `enableFootIkPinning` | `true` | `bool` | Master toggle for post-retarget leg IK effectors |
| `enable_hand_ik_pinning` | `enableHandIkPinning` | `true` | `bool` | Master toggle for post-retarget arm IK grip pins |
| `hand_contact_blend_weight` | `handContactBlendWeight` | `1.0` | `[0, 100]` | Position IK weight for active hand pins |
| `foot_contact_ik_weight` | `footContactIkWeight` | `1.5` | `[0, 100]` | Position IK weight for floor-planted feet |
| `foot_swing_ik_weight` | `footSwingIkWeight` | `0.85` | `[0, 100]` | Position IK weight for airborne swing feet |
| `hand_rotation_ik_weight` | `handRotationIkWeight` | `0.6` | `[0, 100]` | Rotation IK weight when `HandContactPin::matchRotation == true` |
| `pelvis_vertical_follow_ratio` | `pelvisVerticalFollowRatio` | `1.0` | `[0, 10]` | Scales vertical pelvis displacement relative to `heightScale_` |

### 12.5 `Engine/Config/Geometry/mesh_processor_config.json` (`"Geometry/MeshProcessor"`)

| JSON Key | C++ Field | Default | Strict Valid Range | Effect / Override Guidance |
|---|---|---:|---|---|
| `max_meshlet_vertices` | `maxMeshletVertices` | `64` | `[3, 256]` | Per-meshlet vertex limit (`128` supported for lifted Apple GPU tuning) |
| `max_meshlet_triangles` | `maxMeshletTriangles` | `124` | `[1, 512]` | Per-meshlet triangle limit (`200`+ supported via override) |
| `meshlet_fallback_probe_count` | `meshletFallbackProbeCount` | `64` | `[1, 4096]` | Disconnected-island lookahead probe window |
| `max_bone_influences` | `maxBoneInfluences` | `8` | `[1, 65535]` | QEM Auto-LOD retained weights per vertex (`12` / `16` for hero cloth/face) |
| `qem_boundary_penalty_weight` | `qemBoundaryPenaltyWeight` | `1000.0` | `[0, 1e9]` | Open-edge wall quadric weight |
| `qem_uv_seam_penalty_weight` | `qemUvSeamPenaltyWeight` | `250.0` | `[0, 1e9]` | UV-seam wall quadric weight + 25% interior-snap penalty |
| `qem_material_seam_penalty_weight` | `qemMaterialSeamPenaltyWeight` | `500.0` | `[0, 1e9]` | Material-boundary wall quadric weight |
| `qem_skin_discontinuity_penalty` | `qemSkinDiscontinuityPenalty` | `20.0` | `[0, 1e9]` | Weight multiplier for $\sum_b (w_u(b) - w_v(b))^2$ |
| `qem_max_normal_flip_cos` | `qemMaxNormalFlipCos` | `0.25` | `[-1, 1]` | Minimum `dot(newN, oldN)` to accept a collapse |
| `voronoi_plane_epsilon_cm` | `voronoiPlaneEpsilonCm` | `1e-4` | `[1e-8, 10]` | Half-space clipping classification tolerance |
| `voronoi_weld_epsilon_cm` | `voronoiWeldEpsilonCm` | `1e-3` | `[1e-7, 10]` | Chunk vertex welding & cap deduplication radius |
| `voronoi_default_density_kg_m3` | `voronoiDefaultDensityKgM3` | `2400.0` | `[1, 1e5]` | Concrete/masonry default when `densityKgM3 <= 0` |
| `voronoi_interior_uv_scale` | `voronoiInteriorUvScale` | `0.02` | `[1e-6, 1000]` | Planar UV tiling scale on fractured interior caps |

### 12.6 `Engine/Config/Geometry/collider_fitter_config.json` (`"Geometry/ColliderFitter"`)

| JSON Key | C++ Field | Default | Strict Valid Range | Effect / Override Guidance |
|---|---|---:|---|---|
| `min_dominant_weight` | `minDominantWeight` | `0.35` | `[0, 1]` | Minimum dominant influence weight to assign vertex to bone cloud |
| `min_vertices_per_bone` | `minVerticesPerBone` | `4` | `[1, 1e6]` | Minimum point count required before fitting a bone collider |
| `capsule_radius_padding_cm` | `capsuleRadiusPaddingCm` | `0.15` | `[0, 10000]` | Safety radius inflation added after exact containment sweep |
| `obb_padding_cm` | `obbPaddingCm` | `0.1` | `[0, 10000]` | Half-extent inflation along all 3 PCA axes |
| `max_hull_vertices` | `maxHullVertices` | `32` | `[4, 65536]` | Quickhull vertex budget (planes stay 100% conservative if capped!) |
| `quickhull_epsilon_cm` | `quickhullEpsilonCm` | `1e-3` | `[1e-8, 100]` | Coplanarity / outside-distance cutoff |
| `coplanar_angle_tolerance_rad` | `coplanarAngleToleranceRad` | `0.03` | `[0, π]` | Plane normal merge angle (`~1.72°`) |
| `default_bone_density_kg_m3` | `defaultBoneDensityKgM3` | `1050.0` | `[0.1, 1e5]` | Human soft-tissue density for mass estimation |
| `jacobi_max_iterations` | `jacobiMaxIterations` | `32` | `[4, 512]` | 3×3 symmetric Jacobi eigendecomposition sweep limit |
| `min_collider_extent_cm` | `minColliderExtentCm` | `0.05` | `[1e-5, 100]` | Lower floor preventing zero-thickness degenerate shapes |
| `prefer_tightest_volume` | `preferTightestVolume` | `true` | `bool` | Auto-picks `min(capsule.volume, obb.volume)` when not `ConvexHull` |

### 12.7 `Engine/Config/Tools/character_workbench_config.json` (`"Tools/CharacterWorkbench"`)

| JSON Key | C++ Field | Default | Strict Valid Range | Effect / Override Guidance |
|---|---|---:|---|---|
| `default_ortho_half_height_cm` | `defaultOrthoHalfHeightCm` | `115.0` | `[0.1, 1e5]` | Orthographic vertical framing (`230 cm` total height for 175–185 cm hero) |
| `default_camera_distance_cm` | `defaultCameraDistanceCm` | `320.0` | `[0.1, 1e6]` | Camera standoff from `subjectCenterCm` |
| `default_fov_deg` | `defaultFovDeg` | `42.0` | `[1, 175]` | Perspective FOV for `ThreeQuarterFront` |
| `camera_near_cm` / `camera_far_cm` | `cameraNearCm` / `cameraFarCm` | `1.0` / `5000.0` | `[0.01, 1e4]` / `[10, 1e7]` | Strictly enforces `camera_near_cm < camera_far_cm` |
| `grid_extent_cm` / `grid_major_step_cm` | `gridExtentCm` / `gridMajorStepCm` | `160.0` / `20.0` | `[1, 1e5]` / `[0.1, 1e4]` | Ground reference grid half-size & spacing |
| `head_unit_height_cm` | `headUnitHeightCm` | `22.5` | `[0.5, 1000]` | One anatomical head unit (`8 × 22.5 = 180 cm`) |
| `proportion_ruler_head_units` | `proportionRulerHeadUnits` | `8` | `[1, 64]` | Number of head-unit tick divisions on vertical ruler |
| `joint_warn_threshold` / `joint_error_threshold` | `jointWarnThreshold` / `jointErrorThreshold` | `0.7` / `0.95` | `[0.01, 10]` / `[0.02, 100]` | Strictly enforces `joint_warn_threshold < joint_error_threshold` |
| `socket_axis_length_cm` | `socketAxisLengthCm` | `12.0` | `[0.1, 1e4]` | Length of RGB orthonormal socket arrows |
| `max_pose_book_entries` | `maxPoseBookEntries` | `128` | `[0, 1e6]` | `0` = unlimited; caps approved & proposed lists independently |

---

## 13. Production C++20 Engineering Recipes

### 13.1 Recipe A: 12-Weight, 400-Bone Hero Auto-LOD → Quantized Packing → Overflow Hitbox Fitting

```cpp
#include "Engine/Geometry/MeshProcessor.hpp"
#include "Engine/Geometry/ColliderFitter.hpp"
#include "Engine/Core/Config.hpp"

using namespace engine::geometry;
using namespace engine::animation;

void cookHeroMeshLodAndHitboxes( const EditableMesh& heroLod0, const SkeletonData& skel400,
                                 std::span<const std::string> boneNames ) {
    engine::core::ConfigRegistry reg{};
    MeshProcessorConfig mpCfg = *MeshProcessorConfig::loadDefaultConfig( reg ).value();
    mpCfg.maxBoneInfluences = 12u; // Lift from default 8 -> 12 for hero shoulder/face blends

    // 1. Seam- & 12-weight-preserving QEM Auto-LOD (strict sum == 1.000 preserved!).
    auto lod1Res = simplifyQem( heroLod0, heroLod0.triangleCount() / 2u,
                                std::numeric_limits<float>::infinity(), mpCfg );
    if ( !lod1Res ) return;
    const EditableMesh& lod1 = lod1Res.value().mesh;

    // 2. Pack into 44 B QuantizedSkinnedVertex + 4 B QuantizedSkinInfluence overflow buffer.
    //    NEVER call packQuantizedVertices() for >4-weight meshes (it omits overflowOut!).
    const QuantizedSkinnedMesh qLod1 = lod1.packQuantizedMesh( mpCfg.maxBoneInfluences );
    // Invariant: qv.totalQuantizedWeight( qLod1.extraInfluences ) == 65535u for every vertex!

    // 3. Build single-material GPU meshlets with conservative back-projected normal cones.
    auto mlRes = buildMeshlets( lod1, mpCfg );
    if ( !mlRes ) return;

    // 4. Automatically fit bone-local hitboxes scanning BOTH inline AND overflow weights!
    ColliderFitterConfig cfCfg = *ColliderFitterConfig::loadDefaultConfig( reg ).value();
    cfCfg.minDominantWeight = 0.30f;
    auto hitboxes = fitSkinnedHitboxes( lod1, skel400, boneNames, FittedShapeKind::Capsule, cfCfg );
    if ( hitboxes ) {
        const std::string colliderJson = hitboxes.value().exportToJson();
        (void)colliderJson;
    }
}
```

### 13.2 Recipe B: Zero-Alloc Full-Body Two-Handed Combat Stance IK + 18-Core Batching

```cpp
#include "Engine/Rigging/FullBodyIK.hpp"

using namespace engine::rigging;
using namespace engine::animation;
using engine::core::V2;
using engine::core::V3;

void solveCombatCrowdBatch( const SkeletonData& skel,
                            std::span<FullBodyIKRequest> requests,
                            std::span<PoseBuffer*> poses,
                            std::span<FullBodyIKWorkspace> workspaces,
                            std::span<engine::fx::Result<FullBodyIKResult, IkError>> results ) {
    FullBodyIKConfig cfg{};
    cfg.maxIterations = 24u;
    cfg.maxEffectors = 32u;
    cfg.maxActiveDofs = std::max<uint32_t>( 512u, skel.boneCount() );

    // Startup once per character (allocates workspace & request buffers outside hot loop):
    for ( size_t i = 0u; i < workspaces.size(); ++i ) {
        workspaces[i].prepare( skel, cfg );
        requests[i].configure( cfg );
        // Author anatomical constraints (e.g., 1-DOF knees, coupled clavicle, forearm pivot):
        JointConstraint kneeL{};
        kneeL.boneIndex = 7u;
        kneeL.kind = JointKind::Hinge;
        kneeL.primaryAxis = V3{ 0.f, 1.f, 0.f };
        kneeL.hingeMinRad = 0.0f;
        kneeL.hingeMaxRad = 2.4f;
        kneeL.boneMassKg = 3.2f;
        workspaces[i].setConstraint( kneeL );
    }

    FullBodyIKSolver solver( cfg );

    // Hot frame update: 0 heap allocations, bitwise 1T == 18T deterministic across all M5 Max cores!
    solver.solveBatchParallel( skel, requests, poses, workspaces, results, /*maxThreads=*/0u );
}
```

### 13.3 Recipe C: Mechanical Piston + Matrix-Exponential Spring `ControlRig` & Graph Export

```cpp
#include "Engine/Rigging/ControlRig.hpp"

using namespace engine::rigging;

engine::fx::Result<CompiledControlRig, ControlRigError>
buildHeroSecondaryRig( const SkeletonData& skel, uint16_t chestBone,
                       uint16_t cylBone, uint16_t rodBone, uint16_t anchorBone,
                       uint16_t pendantBone, uint16_t wristBone, uint16_t forearmTwistBone ) {
    ControlRigConfig cfg{};
    cfg.maxInstructions = 512u;
    cfg.maxScalarRegisters = 128u;
    cfg.maxSpringSlots = 128u;

    ControlRigBuilder b( cfg );
    const uint16_t regBreathPhase = b.addScalarInput( "breathPhase", 0.f );
    const uint16_t regExertion    = b.addScalarInput( "exertion", 0.f );
    const uint16_t regRawYaw      = b.addScalarInput( "spineYaw", 0.f );
    const uint16_t regSmoothYaw   = b.addScalarInput( "smoothYaw", 0.f );

    b.addRemapScalar( regRawYaw, regSmoothYaw, -1.f, 1.f, -0.5f, 0.5f, /*smoothstep=*/true );
    b.addTorsionBone( chestBone, regSmoothYaw, V3{ 0.f, 0.f, 1.f }, 0.35f, 0.45f );
    b.addBreathingRibs( chestBone, regBreathPhase, regExertion, V3{ 1.f, 0.f, 0.35f }, 0.65f, 0.045f );
    b.addHydraulicPiston( cylBone, rodBone, anchorBone, V3{ 1.f, 0.f, 0.f }, 5.f, 45.f );
    b.addSpringBone( pendantBone, /*omega=*/14.f, /*zeta=*/0.72f, /*gravScale=*/0.18f,
                     /*maxDeflection=*/0.75f, V3{ 0.f, 0.f, -12.f } );
    b.addTwistDistribution( forearmTwistBone, wristBone, 0.5f, V3{ 0.f, 1.f, 0.f } );

    auto compiled = b.compile( skel ); // Kahn topological sort; rejects cycles automatically!
    if ( compiled ) {
        // Optional offline export to Engine/Graph/compile.py JSON (v1, domain="animation")
        const std::string graphJson = compiled.value().exportToGraphJson( "HeroSecondaryRig" );
        (void)graphJson;
    }
    return compiled;
}

// Per-frame hot update (0 heap allocations, ~0.35 us on M5 Max):
void tickHeroSecondaryRig( ControlRigInstance& inst, const ControlRigConfig& cfg,
                           const SkeletonData& skel, PoseBuffer& pose,
                           float& breathPhaseRad, float simExertion01, float dtSec ) noexcept {
    const float breathHz = cfg.breathingBaseHz + cfg.breathingExertionHzGain * std::clamp( simExertion01, 0.f, 1.f );
    breathPhaseRad += 2.f * kRigPi * breathHz * dtSec;
    inst.setScalar( "breathPhase", breathPhaseRad );
    inst.setScalar( "exertion", simExertion01 );
    inst.evaluate( skel, pose, dtSec );
}
```

### 13.4 Recipe D: Arbitrary-Driver Pose-Space RBF + Zero-Alloc NEON `SparseDeltaMesh`

```cpp
#include "Engine/Rigging/RbfCorrectives.hpp"

using namespace engine::rigging;

void evaluateShoulderCorrectives( const RbfCorrectiveSolver& rbf,
                                  const SparseDeltaMesh& sparseDeltas,
                                  const PoseBuffer& livePose,
                                  std::span<float> scratchWeights, // size >= (targetCount + 3) & ~3
                                  SoADeformMesh& deformMesh ) noexcept {
    // 1. Evaluate arbitrary multi-bone drivers directly from livePose (0 allocs, NEON FMA).
    rbf.evaluate( livePose, scratchWeights, /*clampOutputs=*/true );

    // 2. Apply sparse vertex-exact deltas (contiguous spans run direct 4-wide NEON vfmaq_f32!).
    sparseDeltas.applyDeltasNeon( scratchWeights, deformMesh,
                                  /*activationEps=*/1e-4f, /*renormalizeNormals=*/true );
}
```

### 13.5 Recipe E: Cross-Skeleton Retargeting + `CharacterWorkbench` Blocking Strip & `PoseBook`

```cpp
#include "Engine/Rigging/Retargeter.hpp"
#include "Engine/Tools/CharacterWorkbench.hpp"

using namespace engine::rigging;
using namespace engine::tools;

void reviewRetargetedBlockingTransition( const AnimationRetargeter& retargeter,
                                         const SkeletonData& dstSkel,
                                         const PoseBuffer& srcFrame,
                                         PoseBuffer& dstPose,
                                         RetargetWorkspace& retWs,
                                         const CharacterWorkbench& wb,
                                         PoseBook& book,
                                         uint32_t idleApprovalId,
                                         engine::telemetry::DebugDraw& dd,
                                         const EditableMesh& dstMesh,
                                         const FittedColliderSet& dstHitboxes ) {
    RetargetFrameHints hints{};
    hints.overrideFloorZ = true;
    hints.floorZCm = 0.f;
    hints.rightHandPin.active = true;
    hints.rightHandPin.useWorldTarget = true;
    hints.rightHandPin.worldTargetPos = V3{ 48.f, -20.f, 168.f };

    auto stats = retargeter.retargetFrame( srcFrame, dstPose, retWs, hints ); // 0 allocs!
    if ( !stats ) return;

    // Emit unobstructed True Side + 2x2 QuadView blocking overlays (0 allocs!).
    const MultiAngleQuadView quad = wb.makeMultiAngleQuadView( V3{ 0.f, 0.f, 90.f }, /*frame=*/12u );
    (void)quad;

    WorkbenchOverlayOptions opts{};
    opts.drawAnatomicalGrid = true;
    opts.drawSkeleton = true;
    opts.drawJointLimitHeatmap = true;
    opts.drawSkinWeightHeatmap = true;
    opts.skinHeatmapBoneIndex = 399; // Reads bone 399 from overflow influences cleanly!
    opts.drawHitboxes = true;
    opts.drawComAndSupport = true;

    const V3 com = dstPose.modelPos( 0u );
    wb.emitOverlays( dd, dstSkel, dstPose, opts, {}, retWs.ikWorkspace.jointViolations(),
                     &dstMesh, &dstHitboxes, {}, &com, &retWs.ikRequest.supportPolygon );

    // Record draft transition frame without ever mutating approved keyframes!
    std::vector<PoseSnapshotRecord> draftFrames = {
        PoseBook::captureSnapshot( 12u, "step_contact", BlockingPhase::Contact,
                                   dstPose, com, 0.25f, /*leftFoot=*/8, /*rightFoot=*/11 ),
    };
    if ( auto trId = book.addProposedTransition( "idle_to_guard", idleApprovalId, 0u, std::move( draftFrames ) ) ) {
        const std::string offlineJson = book.exportComparisonStripJson( trId.value() );
        const std::string offlineCsv  = book.exportComparisonStripCsv( trId.value() );
        (void)offlineJson;
        (void)offlineCsv;
    }
}
```

### 13.6 Recipe F: Stress-Aligned Voronoi Pre-Fracture Straight into `DestructionSystem`

```cpp
#include "Engine/Geometry/MeshProcessor.hpp"

using namespace engine::geometry;

void preFractureDestructiblePillar( const EditableMesh& closedPillar,
                                    std::span<const V3> seedPointsCm,
                                    std::vector<engine::world::destruction::StructuralCell>& outCells,
                                    std::vector<engine::world::destruction::StructuralBond>& outBonds ) {
    MeshProcessorConfig cfg{};
    cfg.voronoiDefaultDensityKgM3 = 2400.f;
    // Elongate vertical stone splinters along Z (1.0, 1.0, 2.2)!
    auto res = preFractureVoronoi( closedPillar, seedPointsCm, /*interiorMatId=*/1u,
                                   V3{ 1.f, 1.f, 2.2f }, 2400.f, cfg );
    if ( !res ) return;
    // Every chunk is verified closed (openBoundaryEdges == 0) with exact 3x3 inertia tensor.
    res.value().buildDestructionTopology( outCells, outBonds,
                                          engine::world::destruction::StructuralMaterialKind::MasonryStone );
}
```

---

## 14. Apple M5 Max Roofline, Benchmarks & UE 5.9 Comparison Scorecard

All figures below reflect verified Apple M5 Max (`18` CPU cores, ARM64 NEON, `128 B` cache lines) measurements from `tests/RiggingGeometryPipelineTest.cpp` and exact ARM64 LP64 `sizeof()` audits.

| Metric / Subsystem | OrraMetal Measurement | UE 5.9 Equivalent Baseline | Improvement / Reduction |
|---|---:|---:|---:|
| **Quantized Skinned Vertex (`4/8/12/16+` + `65K` bones)** | **`44 B/vert`** (+ `4 B`/overflow inf) | `96–112 B/vert` split position/tangent/skin streams | **`~2.4×` smaller**, zero 255-bone cap |
| **`CookMeshletDesc` GPU Meshlet Descriptor** | **`64 B/meshlet`** (`2` per cache line) | `96–128 B` Nanite/cluster descriptor | **`1.5–2.0×` denser** |
| **`FullBodyIK` Joint Constraint Record** | **`112 B/bone`** | `~512–1,024 B` ControlRig/PBIK bone node | **`4.6–9.1×` smaller** |
| **`FullBodyIK` 18-Core Batch Speedup (256 Chars)** | **`8.92×` speedup** (`1T == 18T`, `0` allocs) | Single-threaded anim eval / non-deterministic task split | **Bitwise deterministic 18C scaling** |
| **`FullBodyIK` Lifted Rig Envelope** | **`400` bones, `17` effectors, `51` rows, `24`-bone chains, `16`-vert hull** (`0` allocs) | Heavy `UPBIK` UObject graph allocations | **Zero steady-state heap allocs** |
| **`ControlRig` Instruction Footprint** | **`64 B/op`** (`2` ops / cache line, `65,535` bones/scalars/springs) | `>= 960 B` `URigVM` node + pins + bytecode | **`> 15×` smaller** |
| **`ControlRig` Evaluation Latency (6-Op Mech+Spring)** | **`0.35 µs/eval`** (`0` allocs, `0` virtual calls) | `~6–18 µs` `URigVM` interpreter | **`~17–50×` faster** |
| **`RbfCorrectives` `SparseDeltaMesh` Footprint (10K verts)** | **FP32 `~50×` smaller**; **Q16 `> 100×` smaller** | Dense morph target `24 B × N_verts × N_targets` (`480 KiB` for 2 targets) | **`~50×` (FP32) / `> 100×` (Q16)** |
| **`RbfCorrectives` NEON Accumulation Latency** | **`0.26 µs/eval`** (`0` allocs, `4`-wide NEON FMA) | `~15–40 µs` CPU dense morph scan | **`~55–150×` faster** |
| **`Retargeter` Cross-Skeleton Frame Transfer** | **`0` allocs**, verified `16` chains on `400` bones, `< 1.5 cm` floor lock | `UIKRetargeter` UObject graph + heap intermediates | **Zero-alloc live runtime retargeting** |
| **`CharacterWorkbench` Full Overlay Emission** | **`0` allocs** (incl. 12-weight 400-bone overflow heatmap) | Slate/Viewport editor-only gizmo rebuilds | **Playable-runtime native diagnostics** |

---

## 15. Subtle Header-vs-Config Nuances, Edge Cases & Troubleshooting Playbook

The following subtle behaviors were verified directly from line-by-line inspection of all seven headers and seven mirrored JSON configs. Knowing them prevents integration surprises:

| # | Header / Config | Verified Code-Level Nuance | Correct Engineering Usage / Fix |
|---|---|---|---|
| **1** | `MeshProcessor.hpp:542` (`packQuantizedVertices`) | `EditableMesh::packQuantizedVertices()` calls `QuantizedSkinnedVertex::pack(v)` with `overflowOut = nullptr`, which **hard-truncates to 4 influences**! | ALWAYS call `EditableMesh::packQuantizedMesh(maxBoneInfluences)` for 8-, 12-, or 16+-weight assets. Only use `packQuantizedVertices()` for pure `<= 4`-weight background props. |
| **2** | `ControlRig.hpp:61–62, 989–1006` (`breathing_base_hz`, `breathing_exertion_hz_gain`) | `ControlRigConfig` loads and validates `breathing_base_hz` (`0.25`) and `breathing_exertion_hz_gain` (`0.65`), but `ControlRigInstance::evaluate()` reads `breathPhase` directly from `scalarRegA` without integrating phase internally. | Caller (e.g., `FOrraSim` animation driver) integrates `breathPhase += 2*pi*(cfg.breathingBaseHz + cfg.breathingExertionHzGain * exertion) * dt` and calls `inst.setScalar("breathPhase", phase)` (see Recipe C). |
| **3** | `ControlRig.hpp:670–696` (`ControlRigBuilder::fromJson`) | `fromJson()` parses 6 op types: `"aim"`, `"hydraulic_piston"`, `"twist"`, `"spring"`, `"breathing"`, `"torsion"`. The other 4 `RigOpCode`s (`OrientConstraint`, `ParentConstraint`, `LimitClamp`, `RemapScalar`) return `InvalidJsonSchema` if put in JSON today. | Author `orient`, `parent`, `limit_clamp`, and `remap_scalar` via the C++ fluent `ControlRigBuilder` API until JSON schema v2 adds them. |
| **4** | `FullBodyIK.hpp:160, 839–846, 925–1079` (`EffectorKind::PelvisHeight`) | `EffectorKind::PelvisHeight` exists in the enum and is checked in `warmStartChainFabrik` and `includeSelf`, but the DLS Jacobian loop handles `Position`, `PositionAndRotation`, and `LookAt` only. Pelvis height adjustment is performed in Stage 1 via `req.enablePelvisHeightAdjust` + `req.desiredPelvisHeightCm`. | Always drive pelvis height through `req.enablePelvisHeightAdjust = true` and `req.desiredPelvisHeightCm`, not by pushing an `EffectorKind::PelvisHeight` entry into `req.effectors`. |
| **5** | `FullBodyIK.hpp:880–910` (`FullBodyIKRequest` / `Workspace` sizing) | Default-constructed `FullBodyIKRequest` has `maxEffectors = 32` and `SupportPolygon::maxVertices = 32`. If you raise `FullBodyIKConfig::maxEffectors` (e.g., to `64`) and prepare `ws.prepare(skel, cfg)`, you MUST also call `req.configure(cfg)` or `req.addEffector()` will silently stop at `32`! | Always call `req.configure(cfg)` alongside `ws.prepare(skel, cfg)`. |
| **6** | `FullBodyIK.hpp:1050–1076` (`EffectorKind::LookAt` Jacobian) | Unlike `Position`/`PositionAndRotation`, the `LookAt` Jacobian block uses full 3-axis parent basis `(a0, a1, a2)` even if an ancestor is a `Hinge` (relying on post-step `enforceJointConstraint` to project back to 1-DOF). | Keep neck/head `LookAt` chains (`chainRootBone`) on `BallAndSocket` spine/neck bones so the Jacobian matches exact joint DOFs. |
| **7** | `RbfCorrectives.hpp:454, 489–506` (`outWeights` padding) | `evaluate()` and `evaluateRots()` accept any `outWeights.size() >= targetCount()`, using a scalar tail when `outWeights.size() < paddedTargetCount_`. Providing a 4-aligned buffer (`size >= (targetCount + 3) & ~3`) enables the full branchless NEON loop. | Always size caller output buffers to `(solver.targetCount() + 3u) & ~3u`. |
| **8** | `RbfCorrectives.hpp:78–80, 652` (`activationEpsilon`, `sparseDeltaEpsilon`, `renormalizeNormals`) | `RbfCorrectivesConfig` parses `activation_epsilon`, `sparse_delta_epsilon`, and `renormalize_normals` from JSON, while `SparseDeltaTarget::buildFromDense(..., eps)` and `SparseDeltaMesh::applyDeltasNeon(..., activationEps, renormalizeNormals)` take them as explicit function arguments rather than storing a config copy. | Pass `cfg.sparseDeltaEpsilon`, `cfg.activationEpsilon`, and `cfg.renormalizeNormals` explicitly into `buildFromDense` and `applyDeltasNeon` so JSON overrides reach the final consumer! |
| **9** | `MeshProcessor.hpp:1429, 1460–1461` (`buildDestructionTopology`) | `VoronoiFractureResult::buildDestructionTopology()` caps exported cells at `engine::world::destruction::kMaxStructuralCells` and packs `cellA`/`cellB` into `uint8_t`, silently skipping adjacency bonds if `cellA >= maxC || cellB >= maxC` or `outBonds.size() >= kMaxStructuralBonds`. | Keep per-destructible-actor Voronoi seed counts `<= kMaxStructuralCells` (or split giant structures into sub-assemblies before calling `buildDestructionTopology`). |
| **10** | `MeshProcessor.hpp:732–733, 1001` (`MeshProcessorConfig` clamping vs `AssetValidator`) | `buildMeshlets()` honors lifted budgets up to `256` verts / `512` tris, and `simplifyQem()` preserves up to `65,535` bone influences. If you lift `max_meshlet_vertices`, `max_meshlet_triangles`, or `max_bone_influences` in `mesh_processor_config.json`, you MUST apply the matching override in `asset_validator_config.json` or `AssetValidator` will reject the asset with `SkinInfluenceOverflow` / meshlet budget error! | Keep `MeshProcessorConfig` and `AssetValidatorConfig` caps synchronized in project overrides. |
| **11** | `CharacterWorkbench.hpp:265–292` (`PoseBook::maxEntries_`) | `max_pose_book_entries = 0` means **unlimited**; non-zero values cap `approved_.size()` and `proposals_.size()` independently (so `128` allows up to `128` approved poses AND `128` proposed transitions). `approvePose()` overwrites `snapshot.phase` to `BlockingPhase::ApprovedKey` unconditionally. | Use `max_pose_book_entries = 0` for studio-wide move-set blocking archives; inspect `WorkbenchError::DuplicateApprovalName` when versioning approved poses (e.g., `"idle_v2"`). |

### 15.1 Quick Symptom → Root Cause → Fix Diagnostic Table

| Observed Symptom | Likely Root Cause | Verified Diagnostic & Fix |
|---|---|---|
| `FullBodyIKSolver::solve` returns `IkError::WorkspaceTooSmall` | `ws.prepare(skel, cfg)` was called with default `cfg` (32 effectors / 128 rows) or stale bone count | Re-run `ws.prepare(skel, cfg)` and `req.configure(cfg)` after skeleton load or config override |
| Straight leg refuses to bend during squat IK | Mid-joint (`knee`) was left as `BallAndSocket` instead of `JointKind::Hinge` | Set `knee.kind = JointKind::Hinge` with exact `primaryAxis` and `[hingeMinRad, hingeMaxRad]` so FABRIK triggers the straight-limb Hinge singularity pre-bulge |
| `ControlRigBuilder::compile` fails with `CyclicDependency` | Mutual bone read/write (e.g., `Aim(3, 4)` + `Aim(4, 3)`) or circular `RemapScalar` chain | Break cycle by splitting driver bone or driving both bones from an upstream parent bone |
| `RbfCorrectiveSolver::build` fails with `SingularSystem` | Two pose samples share identical driver rotations with `tikhonovRegularization == 0` | Deduplicate identical poses or keep `tikhonov_regularization >= 1e-6` |
| Quantized 8-weight or 12-weight hero mesh loses influences 5..12 on GPU | Called `EditableMesh::packQuantizedVertices()` instead of `packQuantizedMesh(N)` | Switch to `packQuantizedMesh(N)` and upload `qMesh.extraInfluences` alongside `qMesh.vertices` |
| `fitSkinnedHitboxes` skips a valid limb bone | Limb vertices have dominant weight `< 0.35` (heavy 8–12 bone blend zone) or `< 4` vertices | Lower `min_dominant_weight` (e.g., `0.20–0.25`) in `collider_fitter_config.json` override |
| `CharacterWorkbench` skin heatmap shows uniform dark blue for bone `399` | `opts.drawSkinWeightHeatmap == false` or `skinHeatmapBoneIndex < 0` or `skinnedMesh == nullptr` | Enable `opts.drawSkinWeightHeatmap = true`, set `skinHeatmapBoneIndex = 399`, pass live `&editableMesh` |

---

## 16. Automated Verification & Regression Matrix (`tests/RiggingGeometryPipelineTest.cpp`)

`OrraMetal/tests/RiggingGeometryPipelineTest.cpp` (`1,496` lines) installs global `operator new` / aligned `operator new` counters (`gTrackAllocs` / `gAllocCount`) to mathematically prove **`0` steady-state heap allocations** across every hot runtime path, plus deterministic `1T == 18T` batch checks and Python/C++ DCC parity CLI hooks:

| Test Function | Coverage Scope | Hard Assertions Verified |
|---|---|---|
| `testAllMirroredConfigs()` | All 8 strict mirrored JSON configs via `ConfigRegistry` (`FullBodyIK`, `ControlRig`, `RbfCorrectives`, `Retargeter`, `MeshProcessor`, `ColliderFitter`, `AssetValidator`, `CharacterWorkbench`) | 8/8 strict schema v1 loads pass with zero unknown keys or range violations |
| `testFullBodyIK()` | 21-bone humanoid: pelvis height (`88 cm`), 4-vert CoM support polygon, 2-handed weapon grip + both feet + head gaze, 1-DOF knee hinges, forearm pivot twist, coupled clavicle, 256-char 18C batch | **`0` allocs** in `solve()` and `solveBatchParallel()`; `maxPositionErrorCm < 1.5 cm`; `comInsideSupport == true`; knee off-axis swing `< 1e-4 rad` & angle in `[0, 2.4]`; forearm twist `~0.6 rad` (`50%` of `1.2 rad`); **`1T == 18T` bitwise exact** (`8.92×` speedup) |
| `testControlRig()` | 8-bone mechanical + secondary rig: cycle rejection, `RemapScalar` → `TorsionBone`, `BreathingRibs`, `HydraulicPiston`, `SpringBone`, `TwistDistribution`, JSON round-trip, Graph `compile.py` export, 10,000-eval benchmark | `CyclicDependency` caught; `exportToGraphJson` valid RFC 8259; `fromJson` valid; **`0` allocs** in `evaluate()`; piston rod within `0.5 cm` of `25 cm`; `sizeof(RigInstruction) == 64`; `0.35 µs/eval` |
| `testRbfCorrectives()` | All 4 RBF kernels (`Gaussian`, `Multiquadric`, `ThinPlateSpline`, `CompactWendlandC2`), 10K-vert `SoADeformMesh` with contiguous (`200..599`) + indexed (`1000..1799` step 3) `SparseDeltaTarget`s, 10,000-eval benchmark | Exact authored-pose interpolation `< 1e-3` across 4/4 kernels; **`0` allocs** in `evaluateRots()` and `applyDeltasNeon()`; vertex-exact match `< 1e-5`; untouched vert `< 1e-6`; `>= 20×` compression (`~50×` FP32 / `> 100×` Q16); `0.26 µs/eval` |
| `testRetargeter()` | `1.0×` (`172 cm`) → `1.35×` (`232 cm`) humanoid retargeting with crouched feet + world right-hand grip pin | `heightScale == 1.35 ± 1e-3`; **`0` allocs** in `retargetFrame()`; foot pinned (`|z| < 1.5 cm`); hand grip within `< 2.0 cm` |
| `testMeshProcessorAndColliderFitter()` | 20×20 2-material skinned grid (`800` tris) meshlets & QEM LOD (`-> ~200` tris), 8-seed stress-anisotropic (`1.5, 1, 1`) Voronoi stone block (`1.0 m³`), `DestructionSystem` bridge, 64-pt PCA Capsule/OBB/Quickhull, skinned hitbox JSON | Meshlets `<= 64v / <= 124t`, `0` lost tris, strict sphere containment; QEM weight sum `== 1.0 ± 1e-4`; 8 Voronoi chunks `openBoundaryEdges == 0`, volume conserved `1.0 ± 0.02 m³`, positive inertia diagonals; `signedDistance <= 1e-3`, `obb.contains`, `hull.maxPointExcess <= 1e-2`, `<= 32` verts |
| `testAssetValidatorAndCanaries()` | Full `AssetPackage` with ORCK bundle, PBR materials, meshlets, skeleton, joint constraints, correctives, groom strands + omission canary suite + cycle/orphan ORCK checks | Baseline passes; `100%` omission canary catch rate (`>= 10` canaries); `BundleDependencyCycle` & `BundleOrphanAsset` caught |
| `testCharacterWorkbench()` | `TrueSideView` ortho sagittal, `MultiAngleQuadView` (frame `12`), joint heatmap ramp, full 6-layer `emitOverlays`, `PoseBook` isolation & JSON/CSV strips | **`0` allocs** in `emitOverlays()`; `> 100` debug line verts; `1` socket text anchor; duplicate approval rejected; `clearProposals()` leaves `approvedPoses()` untouched; valid RFC 8259 strip JSON + CSV |
| `testArbitrarySkinWeightsAnd400Bones()` | 400-bone skeleton (`bones 300..399 > 255`), 8-weight & 12-weight `SkinnedVertex`, `QuantizedSkinnedMesh`, 8w/12w QEM Auto-LOD, lifted `128v/200t` meshlets, overflow bone `395` in `ColliderFitter`, overflow bone `399` in `CharacterWorkbench`, `AssetValidator` 4w/8w/9w/12w/OOB-400 | `totalQuantizedWeight == 65535u` for 8w & 12w; QEM preserves all 8w & 12w normalized `1.000`; lifted meshlets pack `> 64` verts; `ColliderFitter` finds bone `395` in overflow slot 6; `CharacterWorkbench` heatmap reads bone `399` in slot 11 with **`0` allocs**; validator enforces 4/8/12 overrides + catches bone `400` OOB |
| `testLiftedRiggingCaps()` | 400-bone skeleton: 17-effector / 51-row / 24-bone-chain / 16-vert-hull `FullBodyIK`; 80-scalar / 80-spring `ControlRig`; 24-driver `RbfCorrectives`; 16-chain `Retargeter` | **`0` heap allocations** across all 4 lifted solvers; 17-eff 400-bone IK error `< 1.0 cm`; 80 scalars + 80 springs compiled & evaluated; 24-driver RBF exact `< 1e-3`; 16-chain 400-bone retargeting passes |
| CLI Parity Modes | `--validate-orck <path>` and `--export-control-rig-graph <path>` | True C++ ↔ Python DCC bridge & `Engine/Graph/compile.py` round-trip verification |

---

## 17. Mathematical Formulations, Workspace Memory Scaling & Wire-Format Schemas

This chapter captures the exact closed-form equations, per-rig memory formulas, matrix conventions, and strict JSON/CSV schemas implemented verbatim in the seven core headers so engineers can audit numerical precision, size memory arenas, and author external DCC/pipeline scripts without reverse-engineering source lines.

### 17.1 `FullBodyIK` Exact Jacobian, Swing-Twist & `FullBodyIKWorkspace` Memory Formula

#### Exact Swing-Twist Decomposition (`ik_math::decomposeSwingTwist`)

Given unit local delta quaternion $q_\Delta = q_{\text{bind}}^{-1} q_{\text{local}} = (\mathbf{v}, w)$ canonicalized to the positive hemisphere ($w \ge 0$) and unit anatomical twist axis $\hat{\mathbf{a}}$:

$$\mathbf{p} = (\mathbf{v} \cdot \hat{\mathbf{a}})\,\hat{\mathbf{a}}, \qquad \|q_T\| = \sqrt{\|\mathbf{p}\|^2 + w^2}, \qquad q_{\text{twist}} = \frac{(\mathbf{p},\; w)}{\|q_T\|}$$

$$\theta_{\text{twist}} = 2 \operatorname{atan2}\!\left(\frac{\mathbf{v} \cdot \hat{\mathbf{a}}}{\|q_T\|},\; q_{\text{twist},w}\right), \qquad q_{\text{swing}} = \operatorname{normalize}\!\left(q_\Delta \cdot q_{\text{twist}}^{-1}\right)$$

The orthonormal joint basis $(\hat{\mathbf{a}}_x, \hat{\mathbf{a}}_y, \hat{\mathbf{a}}_z)$ is constructed via Gram-Schmidt (`ik_math::makeJointFrame`) from `(primaryAxis, secondaryAxis)` with automatic orthogonal fallback if `||proj||^2 < 1e-6`. For `BallAndSocket` and `Coupled` joints, the swing rotation vector $\boldsymbol{\omega}_S = \operatorname{quatToRotVec}(q_{\text{swing}})$ projects onto $(s_y, s_z) = (\boldsymbol{\omega}_S \cdot \hat{\mathbf{a}}_y,\, \boldsymbol{\omega}_S \cdot \hat{\mathbf{a}}_z)$ and scales radially inward onto the unit ellipse whenever

$$E = \sqrt{\left(\frac{s_y}{L_y}\right)^2 + \left(\frac{s_z}{L_z}\right)^2} > 1 \implies (s_y', s_z') = \left(\frac{s_y}{E},\; \frac{s_z}{E}\right)$$

#### Dual-Space DLS Jacobian Columns & Lever Conditioning

For each active bone $b$ (column block $c \in [0, N_{\text{act}})$) that is an ancestor of effector $e$ (model position $\mathbf{p}_e$, bone position $\mathbf{p}_b$, lever $\mathbf{r} = \mathbf{p}_e - \mathbf{p}_b$, parent model rotation $q_{p(b)}$):

- **Basis Axes:**
  - If `kind == JointKind::Hinge`: $\mathbf{a}_0 = q_b \cdot \hat{\mathbf{a}}_{\text{primary}},\; \mathbf{a}_1 = \mathbf{0},\; \mathbf{a}_2 = \mathbf{0}$.
  - Otherwise (`Free`, `BallAndSocket`, `Coupled`): $\mathbf{a}_k = q_{p(b)} \cdot \hat{\mathbf{e}}_k$ for $k \in \{0, 1, 2\}$.
- **Position Rows ($3$ rows, weight $w_p = \text{posWeight}$):**
  $$J_{r:r+3,\, 3c:3c+3} = w_p \begin{bmatrix} \mathbf{a}_0 \times \mathbf{r} & \mathbf{a}_1 \times \mathbf{r} & \mathbf{a}_2 \times \mathbf{r} \end{bmatrix}, \qquad \mathbf{e}_{r:r+3} = w_p\,(\mathbf{p}_{\text{target}} - \mathbf{p}_e)$$
- **Rotation Rows ($3$ rows, lever-scaled weight $w_r = 25.0 \cdot \text{rotWeight}$):**
  $$J_{r:r+3,\, 3c:3c+3} = w_r \begin{bmatrix} \mathbf{a}_0 & \mathbf{a}_1 & \mathbf{a}_2 \end{bmatrix}, \qquad \mathbf{e}_{r:r+3} = w_r\,\operatorname{quatToRotVec}\!\left(q_{\text{target}} \cdot q_e^{-1}\right)$$
- **LookAt Rows ($3$ rows, weight $w_g = 25.0 \cdot \text{rotWeight} \cdot \text{gazeStiffness}$):**
  $$\mathbf{e}_{r:r+3} = w_g\,\operatorname{quatToRotVec}\!\left(\operatorname{quatFromTo}(\hat{\mathbf{d}}_{\text{cur}}, \hat{\mathbf{d}}_{\text{des}})\right)$$
- **Normal System & Compliance Update:** With diagonal inverse stiffness $W^{-1}_{3c+k} = 1 / \max(0.05, \text{stiffness}_b)$ and cm-scaled damping $\lambda_{\text{cm}} = 15.0 \cdot \text{dlsDampingLambda}$:
  $$\big(J W^{-1} J^T + \lambda_{\text{cm}}^2 I\big)\,\mathbf{y} = \mathbf{e} \quad\text{(double-precision Cholesky)}, \qquad \Delta\mathbf{q} = W^{-1} J^T \mathbf{y}$$

#### Exact `FullBodyIKWorkspace::memoryBytes()` Sizing Table

Given bone count $N$, `effectorCap` $E$, `taskRowCap` $R$, `activeDofCap` $D = \min(N, \text{maxActiveDofs})$, and `chainLenCap` $C = \min(N, \text{maxChainLength})$:

$$\text{Bytes} \approx 408 + 126 N + E \cdot N + 16 D + 12 R D + 16 R^2 + 16 R + 24 C$$

| Skeleton Archetype | $N$ Bones | $E$ Effs | $R$ Rows | $D$ DOFs | $C$ Chain | `FullBodyIKWorkspace` Footprint | Notes |
|---|---:|---:|---:|---:|---:|---:|---|
| Humanoid Default (`cfg = {}`) | `21` | `32` | `128` | `21` | `21` | **`295.0 KiB`** | Dominated by `A` + `cholL` (`128×128×8×2 = 256 KiB`) |
| Humanoid Compact Override (`12e/48r`) | `21` | `12` | `48` | `21` | `16` | **`52.3 KiB`** | Ideal for large crowds (`256` chars = `13.1 MiB` total) |
| Hero Character (Nell, default config) | `160` | `32` | `128` | `160` | `64` | **`528.8 KiB`** | `J` (`128×480×4 = 240 KiB`) + `A,L` (`256 KiB`) |
| 400-Bone Boss (`testLiftedRiggingCaps`: `24e/96r/400d/48c`) | `400` | `24` | `96` | `400` | `48` | **`657.6 KiB`** | `17` effectors, `51` rows, `24`-bone chains, `0` allocs |
| Maximum Default Envelope (`512` bones) | `512` | `32` | `128` | `512` | `64` | **`1,111.7 KiB`** | Full `512`-DOF coupled solve without realloc |

### 17.2 `MeshProcessor` Exact `SymMat4` Quadric & Tetrahedron Inertia Equations

#### Garland-Heckbert `SymMat4` Storage (`geom_detail::SymMat4`, `80 B`)

Each vertex stores the upper triangle of the symmetric $4 \times 4$ fundamental error quadric $Q = \sum_f w_f\,\mathbf{p}_f \mathbf{p}_f^T$ where $\mathbf{p}_f = (a, b, c, d)^T$ is the normalized plane equation $ax + by + cz + d = 0$:

```text
SymMat4.m[0..9] (10 doubles = 80 B):
    [ m[0]  m[1]  m[2]  m[3] ]      m[0]=a^2  m[1]=ab  m[2]=ac  m[3]=ad
Q = [ m[1]  m[4]  m[5]  m[6] ]                m[4]=b^2 m[5]=bc  m[6]=bd
    [ m[2]  m[5]  m[7]  m[8] ]                         m[7]=c^2 m[8]=cd
    [ m[3]  m[6]  m[8]  m[9] ]                                  m[9]=d^2
```

Evaluating quadratic error at homogeneous point $\tilde{\mathbf{v}} = (x, y, z, 1)^T$ gives:
$$\tilde{\mathbf{v}}^T Q \tilde{\mathbf{v}} = m_0 x^2 + 2 m_1 xy + 2 m_2 xz + 2 m_3 x + m_4 y^2 + 2 m_5 yz + 2 m_6 y + m_7 z^2 + 2 m_8 z + m_9$$
Optimal contraction point $\mathbf{v}^* = -Q_{3\times 3}^{-1}\,(m_3, m_6, m_8)^T$ is solved analytically via cofactors (`solveOptimal`) when $|\det(Q_{3\times 3})| > 10^{-10}$, rejected if $\|\mathbf{v}^* - \mathbf{m}\| > 1.5\,\|\mathbf{p}_v - \mathbf{p}_u\|$.

#### Canonical Tetrahedron Mass & 3×3 Covariance Inertia Tensor (`voronoi_detail::computeExactMassProperties`)

For every closed triangle $(\mathbf{a}_t, \mathbf{b}_t, \mathbf{c}_t)$ in a watertight Voronoi chunk (`openBoundaryEdges == 0`):
1. **Pass 1 (cm units):** Signed 6× volume $v_6 = \mathbf{a}_t \cdot (\mathbf{b}_t \times \mathbf{c}_t)$, total volume $V_{\text{cm}^3} = \sum_t v_6 / 6$, center of mass $\bar{\mathbf{c}} = \frac{1}{V_{\text{cm}^3}}\sum_t (\mathbf{a}_t + \mathbf{b}_t + \mathbf{c}_t)\,\frac{v_6}{24}$, SI volume $V_{\text{m}^3} = |V_{\text{cm}^3}|\cdot 10^{-6}$, mass $M = \rho\,V_{\text{m}^3}$.
2. **Pass 2 (meters relative to CoM $\bar{\mathbf{c}}$):** Shift vertices $\tilde{\mathbf{a}} = 0.01(\mathbf{a}_t - \bar{\mathbf{c}})$, etc., with determinant $J_t = \operatorname{sgn}(V_{\text{cm}^3})\,\tilde{\mathbf{a}} \cdot (\tilde{\mathbf{b}} \times \tilde{\mathbf{c}})$, accumulating the exact canonical covariance matrix:
   $$C_{ij} = \sum_t \frac{J_t}{120}\Big(2(\tilde{a}_i\tilde{a}_j + \tilde{b}_i\tilde{b}_j + \tilde{c}_i\tilde{c}_j) + \tilde{a}_i\tilde{b}_j + \tilde{b}_i\tilde{a}_j + \tilde{a}_i\tilde{c}_j + \tilde{c}_i\tilde{a}_j + \tilde{b}_i\tilde{c}_j + \tilde{c}_i\tilde{b}_j\Big)$$
   and assembling the exact symmetric positive-definite $3\times 3$ inertia tensor about the center of mass:
   $$I_{ij} = \rho\,\Big(\delta_{ij}\,\operatorname{tr}(C) - C_{ij}\Big)\quad [\text{kg}\cdot\text{m}^2]$$

### 17.3 `ControlRig` JSON Schema (`ControlRigBuilder::fromJson`) & Graph Export Wire Format

#### Supported Input Schema for `ControlRigBuilder::fromJson`

```json
{
  "scalar_inputs": [
    { "name": "breathPhase", "default": 0.0 },
    { "name": "exertion", "default": 0.3 },
    { "name": "spineYaw", "default": 0.0 }
  ],
  "ops": [
    { "type": "aim", "target_bone": 4, "driver_bone": 5, "aim_axis": [1, 0, 0], "up_axis": [0, 0, 1], "weight": 0.85 },
    { "type": "hydraulic_piston", "cylinder_bone": 3, "rod_bone": 4, "anchor_bone": 2, "axis": [1, 0, 0], "min_ext_cm": 5.0, "max_ext_cm": 40.0 },
    { "type": "twist", "target_bone": 7, "source_bone": 6, "ratio": 0.5, "axis": [0, 1, 0] },
    { "type": "spring", "target_bone": 5, "omega": 14.0, "zeta": 0.72, "gravity_scale": 0.15, "max_deflection_rad": 0.75, "tip_local": [0, 0, -10] },
    { "type": "breathing", "target_bone": 1, "phase_reg": 0, "exertion_reg": 1, "axis": [1, 0, 0.35], "amplitude_cm": 0.65, "max_pitch_rad": 0.045 },
    { "type": "torsion", "target_bone": 1, "angle_reg": 2, "axis": [0, 0, 1], "weight": 0.25, "max_angle_rad": 0.45 }
  ]
}
```

#### `RigInstruction::quatQ[4]` SNORM16 Packing Precision

- **Encode (`setQuatOffset`):** Normalizes quaternion $q$, packs each component $q_k \in [-1, 1]$ via `int16_t(clamp(lround(q_k * 32767.f), -32767, 32767))`.
- **Decode (`getQuatOffset`):** Multiplies by `1.f / 32767.f` and renormalizes. Maximum component error is $\le 1.53 \times 10^{-5}$, corresponding to worst-case angular error **`< 0.002°`** — saving `8 B` per instruction so `RigInstruction` fits cleanly inside `64 B` (exact half Apple Silicon cache line).

### 17.4 `CharacterWorkbench` Exact Camera Matrices, Heatmap Color Ramps & Offline Strip Schemas

#### Right-Handed Metal Clip-Space Matrices (`CharacterWorkbench.hpp:369–399`)

All 7 camera presets produce column-major `simd_float4x4` matrices with Metal NDC depth $z \in [0, 1]$:

- **View (`lookAtRH`):** Forward $\mathbf{f} = \operatorname{norm}(\mathbf{t} - \mathbf{e})$, right $\mathbf{s} = \operatorname{norm}(\mathbf{f} \times \mathbf{u}_{\text{hint}})$, true up $\mathbf{u} = \mathbf{s} \times \mathbf{f}$; translation column `(-dot(s, e), -dot(u, e), +dot(f, e), 1)`.
- **Orthographic (`orthoRH`):** $M_{00} = 1/\text{halfW}$, $M_{11} = 1/\text{halfH}$, $M_{22} = -1/(z_f - z_n)$, $M_{23} = -z_n/(z_f - z_n)$, $M_{33} = 1$ (maps view-space $z \in [-z_n, -z_f]$ cleanly into Metal $[0, 1]$).
- **Perspective (`perspRH`):** $f = \cot(\text{fov}/2)$, $M_{00} = f/\text{aspect}$, $M_{11} = f$, $M_{22} = z_f / (z_n - z_f)$, $M_{32} = -1$, $M_{23} = z_f z_n / (z_n - z_f)$.

#### Diagnostic Heatmap Color Tables

| Heatmap | Input Domain | Exact RGBA8 Output Ramp |
|---|---|---|
| **Joint Violation (`jointViolationHeatmapColor`)** | `ratio <= 0` or `!isfinite` | `kColorGreen` |
| | `0 < ratio <= jointWarnThreshold (0.70)` | Linear blend `(58, 224, 112)` → `(252, 180, 0)` (Green → Amber) |
| | `0.70 < ratio < jointErrorThreshold (0.95)` | Linear blend `(252, 180, 36)` → `(252, 52, 36)` (Amber → Red-Orange) |
| | `ratio >= jointErrorThreshold (0.95)` | `kColorRed` (plus joint sphere radius doubles `1.4 cm -> 3.0 cm`!) |
| **Skin Weight (`skinWeightHeatmapColor`)** | `w < 0.01` | `(36, 52, 92)` (Dark Navy Blue = uninfluenced) |
| | `0.01 <= w < 0.50` | Linear blend `(40, 120, 240)` → `(58, 224, 112)` (Cyan-Blue → Green) |
| | `0.50 <= w <= 1.00` | Linear blend `(58, 224, 112)` → `(245, 56, 44)` (Green → Red = dominant) |

#### `PoseBook` Offline Comparison Strip Wire Formats

- **JSON (`exportComparisonStripJson`):**
  ```json
  {
    "schema_version": 1,
    "approved_pose_count": 1,
    "transition_name": "idle_to_walk",
    "from_approval_id": 1,
    "to_approval_id": 1,
    "frames": [
      {"frame": 1, "label": "step_anticipation", "phase": "anticipation", "com_cm": [2.0000, 0.0000, 95.0000], "left_foot_z_cm": 0.0000, "right_foot_z_cm": 0.0000, "max_joint_violation": 0.2000, "joint_count": 21}
    ]
  }
  ```
- **CSV (`exportComparisonStripCsv`):** Exact 9-column header:
  `frame,label,phase,com_x_cm,com_y_cm,com_z_cm,left_foot_z_cm,right_foot_z_cm,max_joint_violation`

---

## 18. System Class Architecture (`classDiagram`) & Multi-Core Concurrency Contract

### 18.1 Complete Core Rigging, Geometry & Workbench Class Diagram

```mermaid
classDiagram
    class EditableMesh {
        +vector~SkinnedVertex~ vertices
        +vector~uint32_t~ indices
        +vector~uint32_t~ triangleMaterialSlots
        +packQuantizedMesh(maxBoneInfluences) QuantizedSkinnedMesh
        +toCookVertices() vector~CookVertex~
    }
    class SkinnedVertex {
        +V3 pos
        +V3 normal
        +V4 tangent
        +V2 uv
        +uint16_t boneIndices[4]
        +float boneWeights[4]
        +vector~SkinInfluence~ extraInfluences
        +setInfluences(rawInfs, maxInfluences)
        +normalizeWeights(maxInfluences)
        +dominantInfluence() pair
    }
    class QuantizedSkinnedMesh {
        +vector~QuantizedSkinnedVertex~ vertices
        +vector~QuantizedSkinInfluence~ extraInfluences
        +uint32_t maxInfluencesPerVertex
    }
    class FittedColliderSet {
        +vector~BoneColliderDescriptor~ colliders
        +exportToJson() string
    }
    class FullBodyIKSolver {
        -FullBodyIKConfig cfg_
        +solve(skel, req, pose, ws) Result~FullBodyIKResult~
        +solveBatchParallel(skel, reqs, poses, ws, out)
    }
    class FullBodyIKWorkspace {
        +vector~JointConstraint~ constraints
        +vector~float~ boneViolationRatio
        +prepare(skel, cfg)
        +setConstraint(c)
        +memoryBytes() size_t
    }
    class CompiledControlRig {
        +vector~RigInstruction~ tape
        +vector~ScalarInputSpec~ scalarInputs
        +uint32_t scalarRegisterCount
        +uint32_t springSlotCount
        +exportToGraphJson(name) string
    }
    class ControlRigInstance {
        -const CompiledControlRig* rig_
        -vector~float~ scalars_
        -vector~SpringBoneState~ springs_
        +bind(compiled)
        +setScalar(name, value)
        +evaluate(skel, pose, dtSec)
    }
    class RbfCorrectiveSolver {
        -vector~RbfDriverBone~ drivers_
        -vector~Quat~ centerRots_
        -vector~float~ weightMatrix_
        +build(drivers, targets, poses, cfg) Result
        +evaluate(pose, outWeights, clamp)
    }
    class SparseDeltaMesh {
        -uint32_t vertexCount_
        -vector~SparseDeltaTarget~ targets_
        +addTarget(target) Result
        +applyDeltasNeon(weights, meshInOut)
        +compressionRatioVsDense() float
    }
    class AnimationRetargeter {
        -FullBodyIKSolver ikSolver_
        -vector~BoneChainMapping~ chains_
        -float heightScale_
        +initialize(src, dst, pelvisS, pelvisD, chains, ws)
        +retargetFrame(srcPose, dstPose, ws, hints)
        +retargetClip(srcClip, ws, hints)
    }
    class CharacterWorkbench {
        -CharacterWorkbenchConfig cfg_
        +makeCameraPreset(preset, center, aspect) WorkbenchCamera
        +makeMultiAngleQuadView(center, frame) MultiAngleQuadView
        +emitOverlays(dd, skel, pose, opts, ...)
    }
    class PoseBook {
        -vector~ApprovedPoseRecord~ approved_
        -vector~ProposedTransitionRecord~ proposals_
        +approvePose(name, snap) Result
        +addProposedTransition(name, fromId, toId, frames) Result
        +clearProposals()
        +exportComparisonStripJson(id) string
    }

    EditableMesh *-- SkinnedVertex
    EditableMesh ..> QuantizedSkinnedMesh : packQuantizedMesh()
    EditableMesh ..> FittedColliderSet : fitSkinnedHitboxes()
    FullBodyIKSolver ..> FullBodyIKWorkspace : mutates scratch
    ControlRigInstance --> CompiledControlRig : reads immutable tape
    RbfCorrectiveSolver ..> SparseDeltaMesh : drives weights
    AnimationRetargeter *-- FullBodyIKSolver : post-retarget pins
    CharacterWorkbench ..> EditableMesh : overflow skin heatmap
    CharacterWorkbench ..> FittedColliderSet : live hitbox gizmos
    CharacterWorkbench ..> PoseBook : blocking review
```

### 18.2 Thread-Safety, Immutability & Parallel-Job Ownership Contract

| Object / Type | Lifecycle Ownership | Thread Safety on M5 Max 18-Core Workers |
|---|---|---|
| `SkeletonData` (`SkeletonResource`) | Immutable shared resource | **100% read-only thread-safe** across unlimited parallel workers |
| `FullBodyIKSolver` | Immutable value config wrapper | **100% `const` thread-safe**; call `solve()` concurrently from any worker using disjoint `(PoseBuffer, FullBodyIKWorkspace)` |
| `FullBodyIKWorkspace` / `FullBodyIKRequest` | Per-character mutable scratch | **Single-owner per job**; allocate 1 per character or 1 per worker lane |
| `CompiledControlRig` | Immutable compiled `64 B` tape | **100% read-only thread-safe** across all characters sharing the rig archetype |
| `ControlRigInstance` | Per-character mutable state (`scalars_`, `springs_`) | **Single-owner per character**; tick disjoint characters in parallel via `allCoreTeam()` |
| `RbfCorrectiveSolver` & `SparseDeltaMesh` | Immutable solved weight matrix & sparse deltas | **100% read-only thread-safe**; `evaluate()` and `applyDeltasNeon()` write strictly into caller-owned `outWeights` / `SoADeformMesh` |
| `AnimationRetargeter` | Immutable after `initialize()` | **100% `const` thread-safe** for `retargetFrame()` when each thread supplies its own `RetargetWorkspace` and `dstPoseOut` |
| `CharacterWorkbench` | Immutable camera/overlay config | **`const` emitter**; synchronize target `DebugDraw` buffer per thread or emit on main render-prep thread |
| `PoseBook` | Tooling/review session state | **Single-threaded editor/review owner** (`approvePose` / `addProposedTransition` mutate vectors) |

### 18.3 Worked Reference Calibration Tables (Humanoid Joint Limits, Retarget Chain Map & QEM Tuning)

#### Standard Humanoid Anatomical `JointConstraint` Calibration Table (`FullBodyIKWorkspace`)

Derived directly from `tests/RiggingGeometryPipelineTest.cpp:166–253` and classical athletic/dancer anatomical ranges (Z-up right-handed cm coordinate frame; `+X` forward, `+Y` character left, `+Z` up):

| Anatomical Joint | `JointKind` | `primaryAxis` | `secondaryAxis` | Swing / Hinge / Twist Limits (rad / deg) | `stiffness` | `boneMassKg` | Driver Coupling / Pivot Config |
|---|---|---|---|---|---:|---:|---|
| Pelvis / Root | `Free` | `(0, 0, 1)` | `(0, 1, 0)` | Unconstrained 3-DOF + pelvis translation | `1.0` | `12.0` | Driven by CoM balance & pelvis height |
| Spine `0 / 1 / Chest` | `BallAndSocket` | `(0, 0, 1)` | `(0, 1, 0)` | `swingY/Z = ±0.50 rad (±28.6°)`, `twist = ±0.45 rad (±25.8°)` | `3.0` | `9.0` each | Higher stiffness keeps spine composed during arm reach |
| Neck / Head | `BallAndSocket` | `(0, 0, 1)` | `(0, 1, 0)` | `swingY/Z = ±0.65 rad (±37.2°)`, `twist = ±0.95 rad (±54.4°)` | `1.2` | `1.8 / 4.2` | Driven by `EffectorKind::LookAt` (`gazeStiffness = 0.75`) |
| Clavicle L / R | `Coupled` | `(0, ±1, 0)` | `(1, 0, 0)` | `swingY/Z = ±0.45 rad (±25.8°)`, `twist = ±0.30 rad (±17.2°)` | `2.5` | `0.8` | `coupledDriverBone = shoulder`, `ratio = 0.35`, `threshold = 0.40 rad (~23°)` |
| Shoulder (Glenohumeral) L / R | `BallAndSocket` | `(0, ±1, 0)` | `(1, 0, 0)` | `swingY/Z = ±2.40 rad (±137.5°)`, `twist = ±1.40 rad (±80.2°)` | `1.0` | `2.1` | Full dancer/fencer overhead abduction & flexion envelope |
| Elbow L / R | `Hinge` | `(0, 0, 1)` | `(1, 0, 0)` | L: `[-2.45, 0.0] rad (-140.4°..0°)`; R: `[0.0, +2.45] rad` | `0.9` | `1.4` | Exact 1-DOF hinge; `0` off-axis wobble; triggers FABRIK straight-arm bulge |
| Forearm Roll L / R | `Pivot` | `(0, ±1, 0)` | `(1, 0, 0)` | `twist = [-1.30, +1.30] rad (±74.5°)` | `1.0` | `0.9` | `twistSourceBone = wrist/hand`, `twistDistributionRatio = 0.50` |
| Hip (Coxofemoral) L / R | `BallAndSocket` | `(0, 0, -1)` | `(0, 1, 0)` | `swingY = 1.60 rad`, `swingZ = 1.15 rad`, `twist = ±0.75 rad` | `1.2` | `6.5` | Elliptical cone allows deep lunge flexion while limiting lateral abduction |
| Knee L / R | `Hinge` | `(0, 1, 0)` | `(1, 0, 0)` | `hinge = [0.0, +2.40] rad (0°..137.5°)` | `1.0` | `3.2` | Zero hyperextension (`>= 0.0`); exact 1-DOF flexion plane |
| Ankle / Foot L / R | `BallAndSocket` | `(1, 0, 0)` | `(0, 1, 0)` | `swingY = 0.78 rad`, `swingZ = 0.45 rad`, `twist = ±0.35 rad` | `1.5` | `1.1` | Pairs with Frontier `AnatomicalSkeletonRig` windlass toe-roll |

#### Canonical Humanoid `BoneChainMapping` Template (`AnimationRetargeter`)

| `SemanticChainKind` | `enableEndEffectorIk` | `pinToFloorWhenContact` | Scaling Authority | Uneven-Count Behavior |
|---|---|---|---|---|
| `Pelvis` | `false` | `false` | `heightScale_` (XY) & `heightScale_ * pelvisVerticalFollowRatio` (Z) | Single root/pelvis bone pair (`srcPelvisBone -> dstPelvisBone`) |
| `Spine` | `false` | `false` | Rotational bind-delta only | Arc-length SLERP distributes e.g. 3 source spine bones smoothly across 4–6 target spine bones |
| `NeckHead` | `false` | `false` | Rotational bind-delta only | Preserves world gaze horizon regardless of bind-pose neck roll |
| `LeftLeg` / `RightLeg` | `true` | `true` | `heightScale_` (measured from leg chain bind lengths) | Clamps foot tip `z = floorZ` whenever `srcTipZ - floorZ <= 3.5 cm`; solves with `footContactIkWeight = 1.5` |
| `LeftArm` / `RightArm` | `true` | `false` | `armReachScale_` (or exact `worldTargetPos` when `useWorldTarget = true`) | Activates only when `HandContactPin::active == true`; preserves two-handed grips across stature changes |
| `Custom` | Optional | Optional | Rotational bind-delta only (tails, wings, capes, tentacles) | Supports arbitrary chain counts (verified 16 simultaneous 24-bone chains on 400-bone rig) |

#### QEM Auto-LOD Penalty & Quality Preset Matrix (`MeshProcessorConfig`)

| Asset Class | `max_bone_influences` | `qem_boundary_penalty_weight` | `qem_uv_seam_penalty_weight` | `qem_material_seam_penalty_weight` | `qem_skin_discontinuity_penalty` | `qem_max_normal_flip_cos` |
|---|---:|---:|---:|---:|---:|---:|
| **Hero Character LOD0 → LOD1 (Face/Glove/Shoulders)** | `12` | `1500.0` | `400.0` | `800.0` | `40.0` | `0.35` (`~69.5°`) |
| **Standard Skinned Character (Default Studio)** | `8` | `1000.0` | `250.0` | `500.0` | `20.0` | `0.25` (`~75.5°`) |
| **Crowd Character LOD2 / LOD3 (4-Weight Fast Path)** | `4` | `600.0` | `150.0` | `350.0` | `10.0` | `0.15` (`~81.4°`) |
| **Static Architectural / Fracturable Prop** | `1` | `2000.0` | `300.0` | `600.0` | `0.0` | `0.25` (`~75.5°`) |
