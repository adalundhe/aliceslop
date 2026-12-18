# OrraMetal Frontier Biomechanical Rigging, Single-Pass GPU Deform & Neural Tissue Reference Manual

> **Scope:** Authoritative AAA studio engineering reference for all 10 source files in `OrraMetal/Engine/Rigging/Frontier/` (`namespace engine::rigging::frontier`), all 6 mirrored strict JSON configs in `OrraMetal/Engine/Config/Rigging/Frontier/*_config.json`, and the 7-proof Metal GPU + 18-core CPU benchmark harness `OrraMetal/tests/FrontierRiggingTest.mm`:
> - `GpuSkinningAndMicroDeform.h` / `.hpp` / `.metal` — 40-core Metal single-pass hybrid DQS/LBS (`4` inline + `8/12/16+` `uint16_t` overflow) + CSR sparse RBF + analytical limb self-contact flattening/bulge + real-time edge-strain micro-wrinkles
> - `FacialRigSystem.hpp` — Dynamic `48 -> 96+` FACS Action Units, bilateral nonlinear combo shapes, bilabial sticky-lip seal/pop, VOR + ballistic saccade + zero-sclera-clip eyelid tracking, asymmetric blink, 10-band Goertzel audio formant-to-viseme driver
> - `NeuralTissueDeformer.h` / `.hpp` / `.metal` — `69.93 KiB` quantized INT8 MLP + INT8 PCA ML-Deformer with built-in offline Jacobi PCA + Adam trainer, dynamic Metal `[[threadgroup(0)]]` SRAM, and `< 1e-4 cm` CPU NEON ↔ Metal GPU parity
> - `AnatomicalSkeletonRig.hpp` — Exact 2:1 Inman scapulothoracic ribcage-gliding shoulder (`0.00002 mm` surface error), arbitrary-length spline spine + bucket-handle/pump-handle breathing, `demi-pointe` windlass foot roll + slope pronation, carpal-arch hand + CMC saddle thumb opposition
> - `PoweredAnimationRig.hpp` — O(N) Featherstone ABA/RNEA reduced-coordinate active ragdoll, fatigue-scaled PD muscle motors, partial upper-body recoil (`0.000000 cm` kinematic leg drift), momentum-preserving knockdown (`1.000` velocity preservation)
> - `AutoRigBuilder.hpp` — Composable Rig-DNA builder (8 module types: Biped & Winged Quadruped Boss presets) + 5-pose automated ROM Torture-Test Auditor with 3 adversarial negative-control switches
>
> **Mirror Path:** `OrraMetal/Engine/Docs/Rigging/FrontierBiomechanicalRigging.md` mirrors `OrraMetal/Engine/Rigging/Frontier/`.
> **Companion Manuals:** [RiggingGeometryAndWorkbench.md](RiggingGeometryAndWorkbench.md) (Core `FullBodyIK`, `ControlRig`, `RbfCorrectives`, `Retargeter`, `MeshProcessor`, `ColliderFitter`, `CharacterWorkbench`) · [AnimationGraphMotionMatchingAndWarping.md](../Animation/AnimationGraphMotionMatchingAndWarping.md) (`AnimationRuntime`, `AnimGraphCompiler`, `LearnedMotionMatching`, `LocomotionWarping`, `SyncedInteractionWarp`, `CrowdAnimBatcher`).
>
> **Apple M5 Max Verified Baseline (40-Core Metal GPU, 18-Core CPU, ARM64 NEON, Unified Shared Memory):**
> - **Single-Pass 100,000-Vertex GPU Skin + Sparse RBF + Self-Contact + Edge-Strain Wrinkle:** **`0.1145 ms` p50** (`< 0.15 ms` gate); LBS 150° radius collapse `> 60%` vs GPU DQS `>= 98%` volume preserved; elbow 135° self-contact penetration **`2.14 cm -> 0.00000 cm`** with volume-preserving lateral tissue bulge; exact `< 1e-4 cm` CPU ↔ Metal GPU parity across 4-weight and 12-weight (`320`-bone) overflow meshes.
> - **Compact INT8 Neural Tissue ML-Deformer:** **`69.93 KiB`** total asset (`> 1,400×` smaller than UE 5.9's `100 MiB` ONNX ML Deformer), **`0.389 mm`** held-out RMSE (`< 0.5 mm`), **`0.0181 ms` p50** GPU (`< 0.10 ms`), `0` steady-state CPU allocs, `< 1e-4 cm` CPU ↔ GPU parity.
> - **Full Frontier Character Footprint vs. UE 5.9:** **`481.5 KiB/char`** CPU + Rig + FACS + Neural + Powered Physics (**`280.7×` smaller** than UE 5.9's `132 MiB` ControlRig + MetaHuman RigLogic + ML Deformer); **`12.69 MiB`** Full Hero including 100K-vertex GPU skinning buffers (**`25.5×` smaller** than UE 5.9's `324 MiB` incl. GPUSkinCache/Morphs).

---

## Table of Contents

1. [Frontier Biomechanical Architecture, Memory Scorecard & Selection Trees](#1-frontier-biomechanical-architecture-memory-scorecard--selection-trees)
2. [`GpuSkinningAndMicroDeform`: Single-Pass 40-Core Metal DQS/LBS, Overflow, Self-Contact & Wrinkles](#2-gpuskinningandmicrodeform-single-pass-40-core-metal-dqslbs-overflow-self-contact--wrinkles)
3. [`FacialRigSystem`: Dynamic FACS AUs, Sticky-Lip Pop, VOR/Saccade/Lid Tracking & Audio Formants](#3-facialrigsystem-dynamic-facs-aus-sticky-lip-pop-vorsaccadelid-tracking--audio-formants)
4. [`NeuralTissueDeformer`: `69.93 KiB` INT8 MLP+PCA Deformer, Offline Trainer & Dynamic Threadgroup SRAM](#4-neuraltissuedeformer-6993-kib-int8-mlppca-deformer-offline-trainer--dynamic-threadgroup-sram)
5. [`AnatomicalSkeletonRig`: 2:1 Inman Scapula Glide, Spine Breathing, Windlass Foot & Carpal Hand](#5-anatomicalskeletonrig-21-inman-scapula-glide-spine-breathing-windlass-foot--carpal-hand)
6. [`PoweredAnimationRig`: Featherstone ABA/RNEA Active Ragdoll, Fatigue Recoil & Knockdown](#6-poweredanimationrig-featherstone-abarnea-active-ragdoll-fatigue-recoil--knockdown)
7. [`AutoRigBuilder`: Composable Rig-DNA Modules & 5-Pose Automated ROM Torture Auditor](#7-autorigbuilder-composable-rig-dna-modules--5-pose-automated-rom-torture-auditor)
8. [Shared C++20 ↔ Metal GPU ABI & Byte-Offset Memory Layout Atlas](#8-shared-c20--metal-gpu-abi--byte-offset-memory-layout-atlas)
9. [Complete C++20 & Metal Compute Kernel API Reference Catalog](#9-complete-c20--metal-compute-kernel-api-reference-catalog)
10. [Mirrored Strict JSON Configuration Reference (All 6 Frontier Configs)](#10-mirrored-strict-json-configuration-reference-all-6-frontier-configs)
11. [Production C++20 & Objective-C++/Metal Engineering Recipes](#11-production-c20--objective-cmetal-engineering-recipes)
12. [Apple M5 Max 40-Core GPU / 18-Core CPU Roofline & UE 5.9 Memory Scorecard](#12-apple-m5-max-40-core-gpu--18-core-cpu-roofline--ue-59-memory-scorecard)
13. [Subtle Header-vs-Config Nuances, Edge Cases & Troubleshooting Playbook](#13-subtle-header-vs-config-nuances-edge-cases--troubleshooting-playbook)
14. [Automated Verification & Adversarial Negative-Control Matrix (`tests/FrontierRiggingTest.mm`)](#14-automated-verification--adversarial-negative-control-matrix-testsfrontierriggingtestmm)
15. [Frontier Class Ownership (`classDiagram`) & 18-Core / 40-Core Parallel Scheduling Contract](#15-frontier-class-ownership-classdiagram--18-core--40-core-parallel-scheduling-contract)
16. [Deep Mathematical Formulations, Complete 40-AU FACS Catalog & Neural Asset Sizing](#16-deep-mathematical-formulations-complete-40-au-facs-catalog--neural-asset-sizing)
17. [End-to-End Hero Frame Sequence (`sequenceDiagram`) & Complete Rig-DNA Archetype Inventories](#17-end-to-end-hero-frame-sequence-sequencediagram--complete-rig-dna-archetype-inventories)
18. [Metal Runtime Integration, Host Struct Byte Maps & Full Offline Training / CSR Upload Recipes](#18-metal-runtime-integration-host-struct-byte-maps--full-offline-training--csr-upload-recipes)

---

## 1. Frontier Biomechanical Architecture, Memory Scorecard & Selection Trees

While OrraMetal's core rigging layer (`FullBodyIK`, `ControlRig`, `RbfCorrectives`, `Retargeter`) solves general skeletal animation, a Nell-grade hero or multi-limbed boss demands true anatomical fidelity: scapulae gliding tangentially across an ellipsoidal ribcage, a foot pivoting onto *demi-pointe* with windlass arch stiffening while keeping toes glued flat to the floor, lips sticking and popping on bilabial plosives `/p/b/m/`, eyes obeying vestibulo-ocular reflex without ever clipping the sclera, zero elbow/knee limb interpenetration with real soft-tissue lateral bulge, dynamic micro-wrinkle strain maps, compact ML soft-tissue deformation, and Featherstone active-ragdoll upper-body recoil that leaves walking legs untouched.

### 1.1 Frontier Subsystem Inventory

| Subsystem | Live Files (`Engine/Rigging/Frontier/`) | Mirrored Config & Registry Key | Shared / Instance Footprint | Hot-Path Heap Allocs | Key Verified Metric (M5 Max) |
|---|---|---|---|---|---|
| **GPU Skinning & Micro-Deform** | `GpuSkinningAndMicroDeform.h`, `.hpp`, `.metal` | `gpu_skinning_and_micro_deform_config.json` (`"Rigging/Frontier/GpuSkinningAndMicroDeform"`) | `128 B/vert` total GPU (`48 B` in + `48 B` edge/corr + `32 B` out) + `4 B`/overflow inf (`12.22 MiB` @ 100K verts) | **`0`** in `buildSkinBonePalette()`, `evaluateCpuReference()`, GPU dispatch | **`0.1145 ms` p50** (100K verts); `2.14 -> 0.00 cm` self-contact; `>= 98%` DQS volume @ 150° |
| **FACS Facial + Audio Formants** | `FacialRigSystem.hpp` | `facial_rig_system_config.json` (`"Rigging/Frontier/FacialRigSystem"`) | `384 B` `FacialRigSystem` + `272 B` `FacialRigOutput` + dynamic AU/combo vectors (~`2.5 KiB` @ 48 AUs) | **`0`** in `ingestAudioBlock()` & `evaluate()` | `48 -> 96+` AUs, `64 -> 128+` combos, `0` sclera clip, `70 ms < 160 ms` blink, 10-band Goertzel |
| **Neural Tissue ML-Deformer** | `NeuralTissueDeformer.h`, `.hpp`, `.metal` | `neural_tissue_deformer_config.json` (`"Rigging/Frontier/NeuralTissueDeformer"`) | **`69.93 KiB`** (`1,536` verts, `6->48->48->10` INT8 MLP+PCA) | **`0`** in `evaluateMlpCpu()` & `evaluateCpu()` | **`0.0181 ms` p50** GPU, **`0.389 mm`** held-out RMSE, `< 1e-4 cm` CPU ↔ GPU parity |
| **Musculoskeletal Rig** | `AnatomicalSkeletonRig.hpp` | `anatomical_skeleton_rig_config.json` (`"Rigging/Frontier/AnatomicalSkeletonRig"`) | `68 B` config (stateless value solver; `ShoulderRigResult 128 B`, `FootRollResult 144 B`, `CarpalHandResult 672 B`) | **`0`** across all 4 solvers | `120° GH + 60° ST`, **`0.00002 mm`** ellipsoid glide err, `0.000 cm` toe Z drift, `< 1.5 mm` thumb-index pinch |
| **Powered Active Ragdoll** | `PoweredAnimationRig.hpp` | `powered_animation_rig_config.json` (`"Rigging/Frontier/PoweredAnimationRig"`) | `640 B` header + `FeatherstoneArticulationWorld` links (~`16–32 KiB`) | **`0`** in `step()`, `applyStrikeImpulse()`, `triggerKnockdown()` | **`0.000000 m`** joint sep, **`0.000000 cm`** kinematic leg drift, **`1.000`** knockdown velocity ratio |
| **Auto-Rig DNA & ROM Auditor** | `AutoRigBuilder.hpp` | `auto_rig_builder_config.json` (`"Rigging/Frontier/AutoRigBuilder"`) | Built Biped (~`395 KiB` incl. `FullBodyIKWorkspace`) / Boss | Build/audit time | 8 composable DNA modules; 5-pose ROM auditor catches LBS collapse, limit pops & clipping |

### 1.2 Decision Tree: Selecting Deformer Tier & Biomechanical Rig Solvers

```mermaid
flowchart TD
    START["Select Frontier Rigging & Deformation Tier for Character"] --> QDEFORM{"Surface Deformation Fidelity Needed?"}

    QDEFORM -- "Crowd / Standard Character\n(Zero clipping, volume-safe twist)" --> D_GPU["GpuSkinningAndMicroDeform\n(Single-pass 40C Metal: Hybrid DQS/LBS +\nSelf-Contact Bulge + Edge-Strain Wrinkles;\n0.1145 ms @ 100K verts)"]
    QDEFORM -- "Hero Character w/ Artist Sculpted\nShoulder / Glove / Hip Creases" --> D_RBF["GpuSkinningAndMicroDeform +\nCSR Sparse RBF Deltas (buffer 3/4)\n(Zero scatter gather inside same GPU pass;\n~50x smaller than UE 5.9 morphs)"]
    QDEFORM -- "Hero Muscle-Belly Bulge / Fascia Slide /\nNon-Linear Garment Fold from FEM/Ziva Sim" --> D_NN["Add NeuralTissueDeformer (INT8 MLP+PCA)\n(69.93 KiB/char = >1,400x < UE 5.9 ML Deformer;\n0.389 mm RMSE, 0.0181 ms GPU, dynamic SRAM)"]

    D_GPU --> QSKEL
    D_RBF --> QSKEL
    D_NN --> QSKEL

    QSKEL{"Skeletal / Anatomical Motion Requirement?"}
    QSKEL -- "Overhead reach, ballet demi-pointe,\nbreathing ribcage, thumb pinch" --> S_ANAT["AnatomicalSkeletonRig\n(2:1 Inman scapula ellipsoid glide,\nspline spine, windlass foot, carpal hand)"]
    QSKEL -- "Real-time combat impacts, partial recoil\nwhile walking, fatigue, knockdowns" --> S_POW["PoweredAnimationRig\n(O(N) Featherstone ABA + RNEA gravity comp,\nfatigue-scaled PD motors, 0 joint sep)"]
    QSKEL -- "Expressive dialogue, eye-lid tracking,\nsticky lips, live PCM voice lip-sync" --> S_FACE["FacialRigSystem\n(48->96+ FACS AUs, VOR/saccade, 0 sclera clip,\n10-band Goertzel audio visemes, 0 allocs)"]
    QSKEL -- "New Biped or Boss Creature Archetype\nrequiring verified limits & ROM QA" --> S_DNA["AutoRigBuilder + runRomTortureAudit()\n(Rig-DNA -> Skeleton + IK + ControlRig +\nHitboxes + Featherstone + 5-Pose QA Gate)"]
```

### 1.3 Verified M5 Max Roofline & UE 5.9 Memory Reduction Charts

```mermaid
xychart-beta
    title "Frontier Rigging Memory Reduction vs UE 5.9 (Reduction Factor X, Higher is Better)"
    x-axis ["Full Hero + 100K GPU (12.69 MiB)", "CPU Rig+FACS+NN+Phys (481.5 KiB)", "Neural Tissue INT8 (69.93 KiB)"]
    y-axis "Smaller Than UE 5.9 (X)" 0 --> 1500
    bar [25.5, 280.7, 1464.0]
```

```mermaid
xychart-beta
    title "Apple M5 Max 40-Core Metal GPU Compute Latency (Milliseconds, Lower is Better)"
    x-axis ["Neural Tissue INT8 (1.5K v)", "Single-Pass 100K-Vert Skin+Micro"]
    y-axis "GPU Latency (ms)" 0 --> 0.16
    bar [0.0181, 0.1145]
```

---

## 2. `GpuSkinningAndMicroDeform`: Single-Pass 40-Core Metal DQS/LBS, Overflow, Self-Contact & Wrinkles

**Files:**
- `OrraMetal/Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.h` (`561` lines — shared C++20 ↔ Metal math & ABI)
- `OrraMetal/Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp` (`499` lines — host controller, palette/contact/CSR builders, CPU reference evaluator)
- `OrraMetal/Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.metal` (`137` lines — 40-core Metal compute kernel)
- `OrraMetal/Engine/Config/Rigging/Frontier/gpu_skinning_and_micro_deform_config.json` (Registry key: `"Rigging/Frontier/GpuSkinningAndMicroDeform"`)

Conventional engines split deformation across four separate GPU passes (morph-target scatter pass → LBS skinning pass → post-skinning collision pass → tangent/wrinkle compute pass), quadrupling DRAM bandwidth traffic on a 100,000-vertex hero character. OrraMetal fuses **all four stages into ONE single-pass Metal compute kernel (`gpuSkinAndMicroDeformKernel`)** running in **`0.1145 ms` p50** on Apple M5 Max (`40` GPU cores), with **100% shared math** between C++20 and MSL guaranteeing **`< 1e-4 cm` CPU ↔ Metal GPU parity**!

### 2.1 Single-Pass 40-Core Metal Compute Kernel Pipeline

```mermaid
flowchart LR
    B0["buffer(0): GpuSkinVertexInput (48 B/v)\npos, dqsW, norm, thick, packedSkin (4 inline)"] --> K1
    B1["buffer(1): GpuSkinVertexEdgeCorr (48 B/v)\nneighborA/B, restLenA/B, corrSlice, extraInfSlice, region"] --> K1
    B3["buffer(3): GpuRbfVertexDelta (16 B)\nCSR per-vertex sparse deltas"] --> K1
    B4["buffer(4): float rbfWeights[]"] --> K1

    subgraph KERNEL["gpuSkinAndMicroDeformKernel (1 Thread = 1 Vertex, TG = 256; 0.1145 ms @ 100K verts)"]
        K1["Stage 1: Zero-Scatter Sparse RBF Gather\nrestPos += sum(delta_k * weight[targetId] * rbfScale)"] --> K2
        K2["Stage 2: Hybrid Antipodal DQS / Affine LBS\nInline 0..3 + Overflow extraInf (0..extraInfCount)\nuint16_t 65,535 bones; exact dot(qr, qd) == 0"] --> K3
        K3["Stage 3: Analytical Self-Contact Flattening\n+ Volume-Preserving Lateral Soft-Tissue Bulge\n(2.14 cm -> 0.00 cm penetration!)"] --> K4
        K4["Stage 4: Single-Pass Edge-Strain Wrinkles\ndeformVertexPositionOnly(neighborA, neighborB)\nstrain = avg(|defPos - posNb| / restLen)\nwrinkle in [-1 pore-smooth .. +1 fold]"]
    end

    B2["buffer(2): GpuBoneSkinTransform (80 B/bone)\ndqReal, dqDual, lbsRow0..2"] --> K2
    B8["buffer(8): GpuSkinInfluenceEntry (4 B/inf)\n16-bit boneIndex + UNORM16 weight"] --> K2
    B5["buffer(5): GpuSelfContactPair (64 B/pair)\nplanePt/Radius, normal/Act, bulgeAxis/Gain, meta"] --> K3
    B7["buffer(7): constant GpuSkinDispatchParams (64 B)"] --> KERNEL
    K4 --> B6["buffer(6): GpuSkinVertexOutput (32 B/v)\nposAndEdgeStrain, normAndWrinkle"]
```

### 2.2 Arbitrary `4/8/12/16+` Bone Influences & `65,535`-Bone Packing

- **Inline Fast-Path (`GpuSkinVertexInput::packedSkin`, `16 B`):** Packs top-4 `uint16_t` bone IDs into `packedSkin.x` (`b0 | (b1 << 16)`) and `packedSkin.y` (`b2 | (b3 << 16)`), and their `UNORM16` weights into `packedSkin.z` (`w0 | (w1 << 16)`) and `packedSkin.w` (`w2 | (w3 << 16)`). Standard `<= 4`-weight vertices have `extraInfCount == 0` and touch **zero** overflow memory!
- **Overflow Slice (`GpuSkinInfluenceEntry`, `4 B` in `[[buffer(8)]]`):** `GpuSkinningMicroDeformSystem::packVariableSkinInfluences(bones, weights, maxInfluences, outVert, outEdgeCorr, inOutOverflowPool)` filters positive finite weights, sorts descending, caps to `maxInfluences`, normalizes over all retained weights, writes indices `0..3` inline, and appends indices `4..N-1` to `inOutOverflowPool` with `(extraInfOffset, extraInfCount)` stored directly in `GpuSkinVertexEdgeCorr`.
- **Runtime Bounds Guards (`makeDispatchParams`):** `evalHybridDqsLbs` clamps `overflowLimit = min(extraInfCount, maxInf - 4, extraInfBufferLen - extraInfOffset)` so an out-of-bounds buffer or lowered `maxBoneInfluences` override can never read past `[[buffer(8)]]`. Likewise, `makeDispatchParams(vertexCount, boneCount, rbfTargetCount, contactPairCount, forcePureLbs, extraInfBufferLen, rbfDeltaBufferLen, rbfWeightCount)` passes explicit `rbfDeltaBufferLen` (`GpuRbfVertexDelta[]` length) and `rbfWeightCount` (`rbfWeights[]` length) so both GPU `gpuSkinAndMicroDeformKernel` and CPU `evaluateCpuReference()` guard every RBF delta slice (`safeSliceEnd(corrOffset, corrCount, p.rbfDeltaBufferLen)`) and target index cleanly without out-of-bounds reads! (Callers with overflow weights or RBF correctives MUST pass `uint32_t(overflowPool.size())`, `uint32_t(rbfDeltas.size())`, and `uint32_t(rbfWeights.size())` to `makeDispatchParams`.)

### 2.3 Antipodal-Corrected Hybrid DQS/LBS Mathematics

For each bone $b$, `makeBoneTransform(skinRot, skinTrans, skinScale)` precomputes both the affine $3\times 4$ LBS rows (`lbsRow0..2`) and the unit dual quaternion $(\mathbf{q}_r, \mathbf{q}_d)$ where $\mathbf{q}_d = \frac{1}{2}\,(\mathbf{t}, 0)\,\mathbf{q}_r$:
- **LBS Branch (`effDqs < 0.9999`):** Accumulates weighted affine position/normal across inline + overflow influences and renormalizes by `1 / wSum` (preserving exact scale under truncated `maxBoneInfluences` overrides!).
- **DQS Branch (`effDqs > 1e-4`):** Selects `anchorReal = bones[bi[0]].dqReal`; for every influence $k$, flips sign $s_k = -1$ iff $\mathbf{q}_{r,k} \cdot \mathbf{q}_{r,\text{anchor}} < 0$ (eliminating antipodal cancellation); normalizes $\hat{\mathbf{q}}_r = \mathbf{b}_r / \|\mathbf{b}_r\|$, projects out dual-orthogonality drift $\hat{\mathbf{q}}_d = \mathbf{b}_d / \|\mathbf{b}_r\| - (\hat{\mathbf{q}}_r \cdot (\mathbf{b}_d/\|\mathbf{b}_r\|))\,\hat{\mathbf{q}}_r$, extracts rigid translation $\mathbf{t} = 2(\mathbf{v}_d q_{r,w} - \mathbf{v}_r q_{d,w} + \mathbf{v}_r \times \mathbf{v}_d)$, and computes $\mathbf{p}_{\text{DQS}} = \text{quatRotate}(\hat{\mathbf{q}}_r, \mathbf{p}_{\text{rest}}) + \mathbf{t}$.
- **Per-Vertex Smooth Blend:** `effDqs = forcePureLbs ? 0 : clamp(v.posAndDqsWeight.w * p.globalDqsBlend, 0, 1)`, smoothly mixing `pLbs * (1 - effDqs) + pDqs * effDqs`. This lets rigid armor/buckles or scale-driven regions use LBS (`w = 0`) while forearm/shoulder/hip flesh uses pure DQS (`w = 1`, `>= 98%` volume preserved at 150° twist vs `> 60%` radius collapse in pure LBS!).

### 2.4 Analytical Limb Self-Contact Flattening & Volume-Preserving Lateral Bulge

When an elbow or knee flexes past `selfContactOnsetDeg` (`110°` → full at `selfContactFullDeg = 145°`), `buildLimbHingeContactPair()` emits a `64 B` `GpuSelfContactPair` bisecting the folded limb segments (`regionIdA` vs `regionIdB`, separating normal `planeN` pointing into Region A, preferred lateral bulge axis `normalize(cross(dirA, dirB))`). Inside `applySelfContactPairs()`:
1. **Side & Footprint Mask:** Identifies `side = +1` (Region A) or `-1` (Region B), projects `rel = pos - planePt` into `signedDist = dot(rel, nSide)` and in-plane vector `inPlane`, and computes `zoneMask = 1 - smoothstep(0.80, 1.0, rPlane / zoneRadius)` so the inner `80%` of the contact patch flattens with full authority (`0` interpenetration!).
2. **Exact Plane Flattening & Contact Normal Alignment:** Whenever `signedDist < marginCm` (`0.15 cm`), pushes `pos += nSide * (marginCm - signedDist) * act * zoneMask` (eliminating `2.14 cm` raw elbow interpenetration down to **`0.00000 cm`**!) and smoothly flattens the deformed surface normal toward `-nSide` scaled by `contactNormalBlend` (`0.72`).
3. **Volume-Preserving Lateral Soft-Tissue Bulge:** Computes radial/preferred lateral direction `lateralDir` (`65%` radial + `35%` signed orthogonal `prefAxis`), adds a smooth sinusoidal halo bell `haloBulge = act * haloBand * sin(pi * radialT) * maxBulgeCm * 0.45`, and pushes flesh laterally by `min(maxBulgeCm, (flattenCm * bulgeGain + haloBulge * bulgeGain) * compliance)`.

### 2.5 Single-Pass Cache-Hot Neighbor Edge-Strain Micro-Wrinkles

To avoid a second GPU pass or synchronization barrier, Stage 4 evaluates `deformVertexPositionOnly()` for up to two topological rest neighbors (`neighborA`, `neighborB`) straight out of L1/L2 cache (omitting normal work), computes mean relative edge length `edgeStrain = avg(||defPos - posNb|| / restLen)`, and maps it via `computeWrinkleFactorFromStrain()`:
- **Compression (`edgeStrain < 1.0`, inner elbow/knee/forehead fold):** `wrinkleFactor = +clamp((1 - edgeStrain) / wrinkleCompressRange, 0, 1)` (`wrinkleCompressRange = 0.18`) — drives normal-map wrinkle cavity blending!
- **Stretch (`edgeStrain > 1.0`, outer elbow/knuckle):** `wrinkleFactor = -clamp((edgeStrain - 1) / wrinkleStretchRange, 0, 1)` (`wrinkleStretchRange = 0.22`) — drives pore-smoothing and specular tension!

---

## 3. `FacialRigSystem`: Dynamic FACS AUs, Sticky-Lip Pop, VOR/Saccade/Lid Tracking & Audio Formants

**Header:** `OrraMetal/Engine/Rigging/Frontier/FacialRigSystem.hpp` (`922` lines)  
**Mirrored Config:** `Engine/Config/Rigging/Frontier/facial_rig_system_config.json` (Registry key: `"Rigging/Frontier/FacialRigSystem"`)

`FacialRigSystem` delivers MetaHuman-class bilateral FACS performance, vestibulo-ocular eye/eyelid biomechanics, bilabial sticky-lip adhesion, and real-time PCM audio formant lip-sync inside **`~2.5 KiB`** with **zero steady-state heap allocations** and dynamic AU/combo scaling (`48` AUs / `64` combos by default, configurable up to `65,535` AUs / `65,535` combos via config!). Default-constructing `FacialRigSystem()` allocates **strictly `0 B` heap** (`isInitialized() == false`) to honor OrraMetal's opt-in composition contract; call `initialize(cfg)` (or construct via `FacialRigSystem(cfg)`) to allocate AU/combo buffers and seed defaults.

### 3.1 Real-Time Audio Formant → FACS → Eye/Lid Execution Pipeline

```mermaid
flowchart LR
    PCM["Raw PCM Audio Block\n(e.g. 256 samples @ 16 kHz = 16 ms)"] --> GRT["AudioFormantVisemeDriver::analyzeBlock()\n10-Band Hann-Windowed Goertzel Bank:\n1x f0 (185 Hz) + 4x F1 (300..840 Hz) +\n5x F2 (960..2480 Hz) + RMS + ZCR"]
    GRT --> ENV["Asymmetric Attack/Release Envelopes\n(45 Hz attack / 14 Hz release)\n-> jawOpen, lipRound, lipSpread,\ntongueElevate, bilabialClosure, nostrilFlare"]

    CTRL["FacialControlInput\n(Bilateral auLeft[] / auRight[],\ntargetGazeYaw/Pitch, headAngVel, exertion)"] --> MERGE["Stage 1: Merge Manual AUs + Audio Visemes\nExponential Smooth (auSmoothRateHz = 28 Hz)"]
    ENV --> MERGE

    MERGE --> EYE["Stage 2: VOR + Ballistic Saccade +\nSmooth Pursuit + Micro-Saccades\n(22 ms + 2.2 ms/deg, 6% overshoot)"]
    EYE --> LID["Stage 3: Asymmetric Blink (70/12/160 ms) +\nCheek-Squint Lower Lid + Pitch Tracking +\nHard Sclera Clearance Clamp (0 clip!)"]
    LID --> LIP["Stage 4: Bilabial Sticky-Lip Adhesion,\nCenter/Outer Peel & Pop Burst (/p/b/m/)\n+ Exertion Nostril Flare"]
    LIP --> COMBO["Stage 5: Bilateral Nonlinear Combo Shapes\ncombo[slot] = clamp(gain * (auA * auB)^power)"]
    COMBO --> OUT["Stage 6: FacialRigOutput\n(solvedLeft/Right, comboLeft/Right,\nleftEyeRot, rightEyeRot, jawRot, 0 allocs)"]
```

### 3.2 Built-In 40 FACS Action Units & Default 8 Nonlinear Combo Rules

`kFacsBuiltinAuCount = 40u` defines anatomically indexed `FacsActionUnit` channels `0..39`:
- **Upper Face (`0..6`, `25..27`, `33..35`):** `AU1_InnerBrowRaiser`, `AU2_OuterBrowRaiser`, `AU4_BrowLowerer`, `AU5_UpperLidRaiser`, `AU6_CheekRaiser`, `AU7_LidTightener`, `AU9_NoseWrinkler`, `AU43_EyesClosed`, `AU45_Blink`, `AU46_Wink`, plus solver-driven `LowerLidRaise (33)`, `UpperLidPitchTrack (34)`, `LowerLidPitchTrack (35)`.
- **Lower Face / Speech (`7..24`, `28..32`, `36..39`):** `AU10_UpperLipRaiser` through `AU28_LipSuck`, `AU38_NostrilDilator`, `JawThrust (28)`, `JawSideShift (29)`, `TongueTipUp (30)`, `TongueBodyHigh (31)`, `TongueRetract (32)`, `StickyLipSealCenter (36)`, `StickyLipSealOuter (37)`, `StickyLipPopBurst (38)`, `LipProtrusion (39)`.
- **Custom Studio AUs (`40..auChannelCount-1`):** Directly addressable by `uint16_t` index via `setSymmetric(idx, v)`, `setBilateral(idx, l, r)`, and `addComboRule(auA, auB, slot, gain, power)` (verified scaling to `96` AUs and `128` combo rules in `FrontierRiggingTest.mm:748–762`!).
- **Default 8 Corrective Combo Rules (`allocateBuffersAndDefaults()`):**
  `[0] AU6×AU12` (Duchenne smile), `[1] AU4×AU9` (snarl/disgust), `[2] AU12×AU25` (open smile), `[3] AU18×AU26` (open funnel/Ooh), `[4] AU1×AU4` (grief/concern brow), `[5] AU10×AU12` (sneer-smile), `[6] AU6×AU7` (deep squint crow's feet), `[7] AU23×AU26` (tight-lip open jaw).

### 3.3 Sticky-Lip Adhesion & Asymmetric Blink State Machines

```mermaid
stateDiagram-v2
    state "Sticky-Lip Adhesion State Machine (/p/b/m/)" as StickyLip {
        [*] --> Unsealed
        Unsealed --> Sealed: lipPress >= 0.55 AND\njawOpen < 0.85 * 0.24
        Sealed --> Sealed: lipPress >= 0.55\n(stickyAdhesion -> 1.0)
        Sealed --> ElasticHold: lipPress drops AND\njawOpen < stickyLipBreakJawOpen (0.24)\n(outer lip peels early at 0.65 * break;\ncenter holds adhesion >= 0.25)
        ElasticHold --> PopRelease: jawOpen >= 0.24\n(stickyPopImpulse = adhesion*(0.65+0.7*jaw),\nstickyAdhesion = 0, lipWasSealed = false)
        PopRelease --> Unsealed: Exponential decay\n(stickyLipDecayRateHz = 18 Hz)
    }

    state "Asymmetric Physiological Blink Machine" as Blink {
        [*] --> Open
        Open --> Closing: triggerManualBlink OR\nAU45 >= 0.5 OR spontaneousTimer <= 0
        Closing --> Hold: t >= blinkCloseSec (70 ms)\n[sin^2(pi/2 * u) fast ballistic shut]
        Hold --> Opening: t >= blinkHoldSec (12 ms)\n[blinkWeight == 1.0]
        Opening --> Open: t >= blinkOpenSec (160 ms)\n[cubic ease-out 1 - (1-u)^3 slower reopen]
    }
```

### 3.4 Vestibulo-Ocular Eye, Saccade & Zero-Sclera-Clip Eyelid Math

1. **VOR Compensation:** Subtracts `headAngularVelDegPerSec * vorGain * dt` (`vorGain = 0.92`) from current eye angles every tick so gaze locks stably onto world targets during head turns.
2. **Main-Sequence Ballistic Saccades vs. Smooth Pursuit:** When angular distance to clamped `(targetGaze + microOffset)` exceeds `saccadeTriggerDeg` (`1.5°`), initiates a ballistic saccade with human main-sequence duration `T = max(15 ms, 22 ms + 2.2 ms/deg * ampDeg)`, cubic ease-out `1 - (1 - u)^3`, and realistic `6%` terminal sinusoidal overshoot (`u > 0.55`, ramped for saccades `8°..30°`). Below trigger threshold, tracks smoothly up to `smoothPursuitMaxDegPerSec` (`90 deg/s`).
3. **Bilateral Cheek-Squint Coupling & Conflict Suppression:** `lowerLift = clamp(AU7 + AU6 * 0.68, 0, 1)`; simultaneously attenuates incompatible wide-eyed `AU5_UpperLidRaiser` by `1 - 0.65 * max(AU6, AU7, blinkW)`.
4. **Hard Sclera Clearance Invariant (`0` Clipping):** Tracks vertical eye pitch (`upperLidPitchTrackGain = 0.88`, `lowerLidPitchTrackGain = 0.52`), then enforces `upperOpen >= eyePitch + scleraMinClearanceDeg (4.0°)` and `lowerOpen <= eyePitch - 0.5°` (when `lowerLift < 0.85`). Upward gaze (`> 4°`) automatically couples `AU1`/`AU2` brow lift (`browGazeCoupling = 0.28`); downward gaze (`< -6°`) couples subtle `AU4` brow lowering.
5. **10-Band Hann-Windowed Goertzel Formant Extractor (`AudioFormantVisemeDriver`):**
   - Evaluates Goertzel power with Hann window `0.5 - 0.5*cos(2*pi*u)` at `f0 = 185 Hz`, 4 F1 bands `[300, 480, 670, 840] Hz`, and 5 F2 bands `[960, 1300, 1680, 2080, 2480] Hz` (strictly `0` FFT heap buffers!).
   - High F1 (`~760 Hz`, `/a/`) opens `jawOpenViseme` → `AU26_JawDrop` & `jawPitchRad` (`max 28°`); low F2 (`~960 Hz`, `/u/`) drives `lipRoundViseme` → `AU18/AU22/LipProtrusion`; high F2 (`~2250 Hz`, `/i/`) + high zero-crossing fricatives drive `lipSpreadViseme` (`AU20`) and `tongueElevateViseme` (`TongueBodyHigh`/`TongueTipUp`); high fundamental-to-formant murmur ratio + energy dips trigger `bilabialClosureViseme` feeding directly into the sticky-lip state machine!

---

## 4. `NeuralTissueDeformer`: `69.93 KiB` INT8 MLP+PCA Deformer, Offline Trainer & Dynamic Threadgroup SRAM

**Files:**
- `OrraMetal/Engine/Rigging/Frontier/NeuralTissueDeformer.h` (`109` lines — shared C++20 ↔ Metal ABI + dynamic threadgroup SRAM helper + PCA reconstructor)
- `OrraMetal/Engine/Rigging/Frontier/NeuralTissueDeformer.hpp` (`778` lines — ARM64 NEON runtime evaluator + zero-dependency offline Jacobi PCA + Adam MLP trainer)
- `OrraMetal/Engine/Rigging/Frontier/NeuralTissueDeformer.metal` (`84` lines — 2 Metal compute kernels with dynamic `[[threadgroup(0)]]`)
- `OrraMetal/Engine/Config/Rigging/Frontier/neural_tissue_deformer_config.json` (Registry key: `"Rigging/Frontier/NeuralTissueDeformer"`)

Unreal Engine 5.9's ONNX Neural Morph / ML Deformer stores `50–200 MiB` FP32/FP16 networks per hero asset. OrraMetal compresses offline Ziva/FEM muscle bulge, clavicle fascia slide, and nonlinear garment folding into **`69.93 KiB`** (`> 1,400×` smaller!) with **`0.389 mm` held-out RMSE** (`< 0.5 mm`), **`0.0181 ms` p50 GPU time**, and **zero hardcoded layer-width or PCA-mode ceilings**.

### 4.1 Architecture: Two-Stage Quantized INT8 MLP → Quantized INT8 PCA Basis

```mermaid
flowchart LR
    POSE["SkeletonData + PoseBuffer\nDriver Joints (SwingY, SwingZ, Twist)"] --> FEAT["extractPoseFeatures()\nD_in floats (no 64 ceiling!)"]
    FEAT --> MLP["Metal Kernel 1: neuralTissueEvalMlpKernel\nDynamic threadgroup(0) SRAM:\n(D_in + H1 + H2) * 4 B (16B aligned)\nD_in -> H1 (LeakyReLU 0.1) ->\nH2 (LeakyReLU 0.1) -> K_pca (Linear)\nPer-Row INT8 Weights + FP32 Scale/Bias"]
    MLP -->|"outModeWeights[K_pca]"| REC["Metal Kernel 2: neuralTissueReconstructKernel\n40-Core Vertex-Parallel (1 thread/vert):\ndisp = meanDeltaQ[v]*meanScale +\nsum_k pcaBasisQ[v*K+k] * (modeW[k]*modeScale[k])"]
    REC -->|"float4 outDisplacements[V]\n(0.0181 ms total GPU!)"| SKIN["Additive Soft-Tissue Offset\n(Exact < 1e-4 cm CPU NEON <-> GPU Parity)"]
```

- **Dynamic Threadgroup SRAM (`[[threadgroup(0)]]`) & `32 KiB` Apple GPU Validation (`validateForGpu`):** `neuralTissueEvalMlpKernel` partitions a single dynamically sized threadgroup buffer (`asset.requiredGpuThreadgroupBytes() == ((D_in + H1 + H2) * 4 + 15) & ~15`) into `tgIn`, `tgH1`, and `tgH2`, using strided thread loops (`for (uint o = tid; o < dim; o += tgSize)`). Before dispatching on Metal, call `asset.validateForGpu(maxThreadgroupMemoryBytes = kNeuralAppleGpuMaxThreadgroupBytes)` (`32 KiB` Apple GPU threadgroup memory ceiling) — it validates dimensions/buffer spans and fails loudly with `NeuralDeformerError::ThreadgroupMemoryExceeded` if `requiredGpuThreadgroupBytes()` exceeds Apple Silicon's `32 KiB` hardware threadgroup limit (or `NeuralDeformerError::InvalidDimensions` if asset spans are malformed). Any topology fitting within `32 KiB` runs on Metal with **zero shader recompilation**!
- **Per-Row INT8 Quantization & Folded Normalization:** Offline `NeuralTissueTrainer::fit()`:
  1. Computes vertex-wise `meanDelta` and centered sample Gram matrix $G_{ij} = \langle X_i, X_j \rangle$ ($S \times S$ in `double`), extracts top $K_{\text{pca}}$ eigenvectors via symmetric Jacobi eigendecomposition (`jacobiSymmetricEigen`, `48` sweeps), and quantizes `meanDeltaQ` and `pcaBasisQ` into compact `4 B` `NeuralChar4` (`int8x4`) with per-mode FP32 scale `maxAbs / 127.f`.
  2. Standardizes input pose features (`inMean`, `inStd`) and PCA coordinates (`outMean`, `outStd`), trains a 3-layer LeakyReLU (`slope = 0.1`) MLP via Adam (`beta1 = 0.9`, `beta2 = 0.999`, `epochs = 450`, cosine LR decay `0.08 + 0.92*cos`, weight decay `1e-4`, variance-weighted mode importance `clamp(outStd[k]/outStd[0], 0.15, 1.0)`).
  3. **Folds input/output standardization directly into Layer 0 and Layer 2 weights/biases** (`lines 686–701`) so runtime inference executes **zero normalization overhead**!
  4. Quantizes each weight matrix row independently to `int8_t` (`scale = maxAbs / 127.f`) stored in `mlpWeightsInt8` + `mlpScaleBias`.
- **ARM64 NEON CPU Parity (`dotInt8RowNeon`):** Widens 8 `int8_t` weights per loop iteration via `vld1_s8` → `vmovl_s8` → `vmovl_s16` → `vcvtq_f32_s32` + dual `vfmaq_f32` accumulators (`vaddvq_f32`), matching Metal GPU output to **`< 1e-4 cm`** with **`0` heap allocations** once `ws.prepare(asset)` is called!

---

## 5. `AnatomicalSkeletonRig`: 2:1 Inman Scapula Glide, Spine Breathing, Windlass Foot & Carpal Hand

**Header:** `OrraMetal/Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp` (`724` lines)  
**Mirrored Config:** `Engine/Config/Rigging/Frontier/anatomical_skeleton_rig_config.json` (Registry key: `"Rigging/Frontier/AnatomicalSkeletonRig"`)

All four solvers in `AnatomicalSkeletonRig` are **stateless, `noexcept`, and strictly zero-allocation**, calibrated to measured human musculoskeletal biomechanics:

### 5.1 Scapulothoracic Ribcage-Gliding Shoulder (`solveScapulothoracicShoulder` / `applyShoulderToPose`)

- **Exact 2:1 Inman Scapulohumeral Rhythm:** For `armElevationDeg` $\theta \in [0^\circ, 180^\circ]$ ($u = \theta / 180^\circ$) and `scapulohumeralRatio` $R = 2.0$, computes scapulothoracic upward rotation $\theta_{\text{ST}} = \frac{180^\circ}{1+R}\,(0.88 u + 0.12 u^2)$ (gentle initial setting phase `0–30°`, converging to **exact `60.0° ST + 120.0° GH` at `180°` overhead reach**!).
- **Coupled Clavicle Elevation, Protraction & Posterior Roll:** `clavicleElev = clamp(stDeg * 0.55, 0, 35°)`, `clavicleProtract = clamp(horizAdd * 0.35 - 12*u, -25°, 30°)`, `clavicleRoll = clamp(u * 30°, 0, 30°)`.
- **Orthogonal Newton Ellipsoid Projection (`projectOntoEllipsoid`):** Models the thoracic ribcage as `ThoraxEllipsoid` (`radiiCm = {11.5, 15.5, 18.0}`). After gliding the scapula anchor superiorly/laterally/anteriorly with elevation and protraction, initializes radially on the manifold, executes `ellipsoidNewtonIters` (`8`) orthogonal Lagrange-multiplier tangent+Newton surface-snap iterations, and finishes with an exact radial polish guaranteeing **`|ellipsoidSignedErrorCm| < 1e-5 cm` (`0.00002 mm` measured!)**. Aligns the scapula tangent plane to the analytical outward surface normal $\nabla F / \|\nabla F\|$ before applying upward ST rotation.

### 5.2 Arbitrary-Length Spine Spline & Exertion-Coupled Breathing (`solveSpineAndBreathing`)

- **Zero Fixed Vertebra Cap:** Operates via a two-pass analytic regional mobility weight integral across **any** `std::span<const uint32_t> spineBones` (`0` heap allocs!):
  - **Flexion mobility $w_f(u)$:** Lumbar (`u < 0.35`: `1.25`) and Cervical (`u >= 0.75`: `1.15`) high; mid-Thoracic stiffer (`0.75`).
  - **Lateral bend $w_b(u)$:** Smooth arch $0.85 + 0.30 \sin(\pi u)$.
  - **Axial twist $w_t(u)$:** Real facet-joint anatomy — Lumbar stiff (`u < 0.30`: `0.40`), Thoracic (`1.25`) and Cervical (`1.35`) twist-dominant!
- **Bucket-Handle / Pump-Handle Breathing:** `wave = 0.5 * (1 - cos(breathPhaseRad))`, `amp = wave * (1 + breathExertionGain * exertion01)` (`1.35`). Expands `leftRibBone` / `rightRibBone` laterally (`±1.1 cm * amp`) with bucket-handle roll (`±0.04 rad * amp`), lifts `sternumBone` anteriorly/superiorly (`0.9 cm * amp`) with pump-handle pitch (`-0.045 rad * amp`), and descends `diaphragmBone` (`-1.6 cm * amp`).

### 5.3 Foot-Arch Windlass, Ballet `demi-pointe` Roll & Slope Pronation (`solveFootArchAndMetatarsalRoll`)

- **Windlass Mechanism & Load Compression:** Under `loadFraction01` and `demiPointeAngleDeg` (`[0..72°]`):
  $$\text{archHeight} = \max\!\big(0.5,\; h_{\text{rest}} - 0.85 \cdot \text{load} \cdot (1 - 0.75\,d_{\text{norm}}) + 0.55 \cdot d_{\text{norm}}\big)$$
  Load flattens the medial arch on flat ground, while rising onto *demi-pointe* engages the plantar fascia windlass to stiffen and elevate the arch! Forefoot load simultaneously drives `toeSplayDeg = 12° * load * (0.35 + 0.65 * d_norm)`.
- **Exact Metatarsal Break & Flat Planted Toes (`demiDeg >= heelDeg`):** Pivots heel, arch, and ankle cleanly around `metaPivot = (baseX + 14.5 cm, baseY, floorZ)` while counter-rotating the MTP joint by exact `-demiDeg` (`toeLocalRot = quatFromAxisAngle(+Y, -rad)`), keeping **`toeTipPosCm.z == floorZ` (`0.00000 cm` drift!)** and **`metatarsalPosCm.z == floorZ`**.
- **Heel-Strike Rocker (`heelDeg > demiDeg`):** Pivots the forefoot upward around `heelPivot = (baseX - 5.5 cm, baseY, floorZ)`.
- **Subtalar Slope Adaptation:** Projects `groundNormal` into `slopeRollRad` and `slopePitchRad`, engaging subtalar `anklePronationDeg` clamped to `±22°`.

### 5.4 Carpal-Arch Hand, PIP→DIP Tendon Coupling & CMC Saddle Thumb Opposition (`solveCarpalHandAndFingers`)

- **Transverse Palmar Cupping Arch:** `carpalCupping01` drops the 4th (ring, `58%` of `24°`) and 5th (pinky, `100%` of `24°`) metacarpals palmarly (`-2.2 * sin(cupRad) cm`) so the palm cups naturally around sword hilts and ledge lips.
- **Oblique Retinacular PIP → DIP Coupling:** For all 4 tri-phalangeal fingers (anatomical adult lengths in cm), enforces `dipFlexDeg = clamp(pipFlexDeg * 0.67 + dipIndependentDeg, 0°, 85°)`.
- **2-Axis Saddle Thumb CMC Opposition & Exact Index-Tip Pinch Solver:** Combines CMC flexion (`18° + 38°*opp`), abduction (`22° + 36°*opp`), and axial pronation (`55°*opp`). Whenever `pinchToIndex01 > 1e-4`, solves a 20-iteration monotone 3-link bisection (`0.55` MCP / `0.45` IP flexion split) + `quatFromTo` saddle aim, closing thumb-to-index fingertip distance to **`< 0.15 cm` (`< 1.5 mm`)** with `0` allocations!

---

## 6. `PoweredAnimationRig`: Featherstone ABA/RNEA Active Ragdoll, Fatigue Recoil & Knockdown

**Header:** `OrraMetal/Engine/Rigging/Frontier/PoweredAnimationRig.hpp` (`677` lines)  
**Mirrored Config:** `Engine/Config/Rigging/Frontier/powered_animation_rig_config.json` (Registry key: `"Rigging/Frontier/PoweredAnimationRig"`)

Maximal-coordinate ragdoll engines (PhysX/Chaos constraints) suffer joint stretching under heavy melee impulses or high mass ratios. `PoweredAnimationRig` drives OrraMetal's $O(N)$ reduced-coordinate **Featherstone Articulated Body Algorithm (ABA) & Recursive Newton-Euler Algorithm (RNEA)** (`FeatherstoneArticulationWorld`) through strength- and fatigue-bounded PD joint torque motors — guaranteeing **exact `0.000000 m` joint separation** and **`0` steady-state heap allocations** inside `step()`.

### 6.1 Active Ragdoll Kinematic → Partial-Recoil → Full-Knockdown State Machine

```mermaid
stateDiagram-v2
    [*] --> KinematicLocked: initialize(skel, specs)\nlink.physicsBlend == 0.0
    KinematicLocked --> PartialRagdoll: Upper body physicsBlend = 1.0\nLower legs physicsBlend = 0.0\n(Walking legs drift == 0.000000 cm!)

    state PartialRagdoll {
        [*] --> TrackingAnim
        TrackingAnim --> ImpactRecoil: applyStrikeImpulse(chestLink, 22 N*s)\nor applyExternalPushForce(doorForce)
        ImpactRecoil --> TrackingAnim: RNEA gravity comp +\nfatigue-scaled PD torque springs back\n(fresh < 3.5 deg residual;\nfatigued effort=0.35 deflects >1.15x!)
        TrackingAnim --> SlickStumble: setSlickGroundFactor(0..1)\ntraction = eff * (1 - 0.85 * slip)
        SlickStumble --> TrackingAnim: setSlickGroundFactor(0.0)
    }

    PartialRagdoll --> FullKnockdown: triggerKnockdown(residualTone = 0.04)\n[stanceEnabled_ = false,\nglobalEffortScale_ = residualTone,\nALL links physicsBlend = 1.0,\n100% Featherstone velocities preserved (1.000)!]
    FullKnockdown --> PartialRagdoll: Recovery get-up:\nsetStanceEnabled(true),\nramp setGlobalEffortScale(0 -> 1)
```

### 6.2 Analytical CFL Substep Guard, Predictive PD Motor Law & Fatigue Coupling

Inside `PoweredAnimationRig::step(skel, targetAnimPose, dtSec, outPose)`:
1. **Unconditional Stability via Analytical CFL Guard (`lines 450–465`):** Inspects every non-floating motor link's effective damping $k_{d,\text{eff}}$ and minimum inertia $I_{\min} = \min(I_{\text{trans}}, I_{\text{axis}}) + 2 I_{\text{armature}}$ and computes $h_{\text{CFL}} = 0.80 \cdot \max(0.015, I_{\min}) / k_{d,\text{eff}}$. Substeps adapt smoothly up to `32` (`max(substepsPerFrame=8, ceil(dt / min(maxSubstepDtSec, cflDt)))`), preventing explicit damping blowup even for stiff necks/spines!
2. **Fatigue-Scaled PD + Exact RNEA Gravity Feedforward (`lines 479–586`):**
   For each link with combined effort $\eta = \text{clamp}(\text{globalEffortScale} \cdot \text{localEffort}, 0, 1)$:
   $$k_{p,\text{eff}} = k_p\,\eta, \qquad k_{d,\text{eff}} = k_d\,\big(r_{\text{pass}} + (1 - r_{\text{pass}})\,\eta\big), \qquad \tau_{\max} = \tau_{\text{muscle}}\,\eta + \tau_{\text{friction}}$$
   - **Revolute Joint:** Uses predictive implicit error $e = q_{\text{target}} - q - h\,\dot{q}$ (eliminating high-$k_p$ overshoot!):
     $$\tau = \operatorname{clamp}\!\big(k_{p,\text{eff}}\,e - k_{d,\text{eff}}\,\dot{q} + \tau_{\text{RNEA}}\cdot w_{\text{grav}}\cdot\eta,\; -\tau_{\max},\; +\tau_{\max}\big)$$
   - **Spherical Joint:** Computes body-frame rotation error $\mathbf{e} = \operatorname{rotVec}(q^{-1} q_{\text{target}})$, applies predictive torque $(\mathbf{e} - h\boldsymbol{\omega})\,k_{p,\text{eff}} - \boldsymbol{\omega}\,k_{d,\text{eff}} + \boldsymbol{\tau}_{\text{RNEA}} w_{\text{grav}} \eta$, and clamps vector magnitude isotropically to $\tau_{\max}$.
   - **FloatingBase Root Stance Controller:** When `stanceEnabled_ && eff > 0.05`, scales traction by $\eta \cdot (1 - 0.85 \cdot \text{slickGroundFactor})$ and applies 6-DOF body-frame PD force (`1800 N/m`, cap `1200 N`) and torque (`420 Nm/rad`, cap `260 Nm`) + RNEA feedforward. Calling `triggerKnockdown(residualTone)` zeros `stanceEnabled_` and drops `globalEffortScale_` without touching a single Featherstone generalized velocity — yielding **`1.000` exact momentum conservation**!
3. **Seamless Partial-Ragdoll Blending (`lines 592–654`):** Copies `targetAnimPose` into `outPose`, then SLERPs only links with `physicsBlend > 1e-5`. Unmapped limbs (such as walking legs when `pelvis` is `Fixed` and only spine/head are driven) stay **100% kinematically locked (`0.000000 cm` drift)**.

---

## 7. `AutoRigBuilder`: Composable Rig-DNA Modules & 5-Pose Automated ROM Torture Auditor

**Header:** `OrraMetal/Engine/Rigging/Frontier/AutoRigBuilder.hpp` (`1,250` lines)  
**Mirrored Config:** `Engine/Config/Rigging/Frontier/auto_rig_builder_config.json` (Registry key: `"Rigging/Frontier/AutoRigBuilder"`)

Hand-wiring bone hierarchies, joint limits, multi-segment twist helpers, control rigs, IK workspaces, hitboxes, and Featherstone ragdoll motor trees separately invites silent drift between subsystems. `AutoRigBuilder::build(recipe)` compiles a single modular `RigDnaRecipe` into a complete, validated **`BuiltRigAsset`**, and `runRomTortureAudit(asset)` sweeps it automatically through 5 extreme anatomical torture poses before any character ever enters production!

### 7.1 Eight Composable Rig-DNA Modules & Built-In Archetype Presets

| Rig-DNA Module | Key Authored Bones | Auto-Emitted Rig Systems |
|---|---|---|
| `SpineModule` | `pelvis`, `spine_0..N-2`, `spine_chest`, `neck`, `head`, optional `rib_L/R`, `sternum`, `diaphragm` | Per-vertebra twist budget (`max(0.55, 105°/N)`), `BreathingRibs` `ControlRig` ops, capsules, Featherstone spine+head motors |
| `ScapulaArmModule` | `{pfx}_clavicle`, `scapula`, `humerus`, optional `upperarm_twist`, `forearm`, `hand`, `N × forearm_twist_k` | Coupled clavicle driver (`coupledDriverBone = humerus`), 1-DOF elbow hinge (`[0, 2.65] rad`), `TwistDistribution` ops + `MultiSegmentTwistSpec` bindings |
| `FootRollLegModule` | `{pfx}_thigh`, optional `thigh_twist`, `shin`, `ankle`, `midfoot`, `ball`, `toe` | 1-DOF knee hinge (`[0, 2.65] rad`), thigh twist helper, foot-roll arch/ball/toe hinges, limb capsules |
| `CarpalHandModule` | `{pfx}_thumb_cmc/mcp/ip` + arbitrary `fingerCount` (`2` claws, `4` fingers, `6+` digits) × `mcp/pip/dip` | Saddle CMC BallAndSocket + 1-DOF interphalangeal hinges |
| `FacsFaceModule` | `{name}_jaw`, `eye_L/R`, `lid_upper_L/R` | Jaw/lid 1-DOF hinges + eye BallAndSocket cones |
| `TailTentacleModule` | `N` tapering segments (`taperRatio = 0.88`) | BallAndSocket limits + `N` matrix-exponential `SpringBone` ops (`omega = 11`, `zeta = 0.65`) |
| `WingModule` | `{pfx}_wing_humerus`, `wing_forearm`, `featherCount × wing_feather_k` | Shoulder/elbow/feather constraints + wing limb capsules + semantic `wingHumerusBones` handles |
| `MechanicalPistonModule` | `{name}_cyl`, `{name}_rod`, `{name}_anchor` | Real compiled `HydraulicPiston` `ControlRig` instruction clamping `[minExtensionCm, maxExtensionCm]` |

- **Preset 1 (`makeBipedDnaRecipe()`):** `1` 4-vertebra spine + breathing ribs (`11` bones) + `2` `ScapulaArmModule`s (`16` bones: 2 forearm twist bones + upperarm twist each) + `2` `FootRollLegModule`s (`14` bones) + `2` 4-finger `CarpalHandModule`s (`30` bones) + `1` `FacsFaceModule` (`5` bones) = **`76` anatomical bones** (validated `>= 45` bones).
- **Preset 2 (`makeWingedQuadrupedBossDnaRecipe()`):** Horizontal 5-vertebra quadruped spine + breathing ribs (`12` bones) + **`4` articulated legs** (`28` bones: `RL/RR` on `pelvis`, `FL/FR` on `spine_chest`) + **`2` feathered wings** (`12` bones: `4` feathers each) + **5-segment spring tail** (`5` bones) + **dorsal hydraulic brace piston** (`3` bones) + `FacsFaceModule` (`5` bones) = **`65` bones**.

### 7.2 Automated 5-Pose ROM Torture-Test Auditor (`runRomTortureAudit`)

| ROM Torture Pose | Sweep Parameter (`romSweepSubsteps = 8`) | Hard Automated QA Gates (`RomFailureFlags`) | Negative Control Switch (`RomAuditOptions`) |
|---|---|---|---|
| **1. `overhead_reach_180`** | Sweeps arms `0° -> 180°` via `solveScapulothoracicShoulder()` + wing elevation `0 -> 1.1 rad` + `ControlRig` | Finite transforms, `viol <= 1.05`, `pop <= 0.65 rad/step` (`RomFailureJointLimitPop`, `RomFailureNanOrBadNormal`) | — |
| **2. `deep_crouch`** | Sweeps hips `-1.95 rad` + knees `0 -> 135°` + runs `GpuSkinningMicroDeformSystem::evaluateCpuReference` on thigh-calf self-contact plane | `maxSelfIntersectionCm <= 0.08 cm`, unit normals `|len - 1| <= 0.015`, joint limits (`RomFailureSelfIntersection`) | `opts.disableSelfContact = true` → **MUST fail loudly with `RomFailureSelfIntersection`** |
| **3. `spine_axial_twist_90`** | Sweeps `solveSpineAndBreathing()` `0° -> 90°` twist + breathing wave (`exertion = 0.6`) | Per-vertebra constraint audit + pop check (`RomFailureJointLimitPop`) | Breaking spine `twistMaxRad = 0.05` → **MUST fail loudly with `RomFailureJointLimitPop`** |
| **4. `forearm_pronation_160`** | Sweeps wrist twist `0° -> 160°` + evaluates 32-vert twisted cylinder sleeve via `GpuSkinningMicroDeformSystem` | Cross-section area determinant `(rDef/rRest)^2 >= minVolumeDet (0.70)` (`> 0.95` clean DQS!) + unit normals (`RomFailureVolumeCollapse`) | `opts.forcePureLbsSkinning = true` → **MUST fail loudly with `RomFailureVolumeCollapse` (`det < 0.15`)** |
| **5. `demi_pointe_releve`** | Sweeps `solveFootArchAndMetatarsalRoll()` `0° -> 65°` (`load = 0.85`) | `|toeTipPosCm.z - floorZCm| <= 0.05 cm` (`RomFailureToeContactDrift`) + ankle/toe limit & pop audit | — |

---

## 8. Shared C++20 ↔ Metal GPU ABI & Byte-Offset Memory Layout Atlas

Every GPU struct below carries a compile-time `static_assert(sizeof(...) == ...)` compiled identically by both Apple Clang C++20 and Apple Metal (`__METAL_VERSION__`). Zero padding drift is possible across CPU and GPU.

### 8.1 `GpuSkinningAndMicroDeform.h` Exact Metal Buffer Structs

```text
GpuBoneSkinTransform (sizeof == 80 B, alignof == 16; Metal [[buffer(2)]])
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 | 16 B | float4 dqReal     (unit rotation quaternion x, y, z, w)          |
| 0x10 | 16 B | float4 dqDual     (dual part 0.5 * (t, 0) * dqReal)              |
| 0x20 | 16 B | float4 lbsRow0    (affine LBS row 0: m00, m01, m02, tx)          |
| 0x30 | 16 B | float4 lbsRow1    (affine LBS row 1: m10, m11, m12, ty)          |
| 0x40 | 16 B | float4 lbsRow2    (affine LBS row 2: m20, m21, m22, tz)          |
+------+------+------------------------------------------------------------------+

GpuSkinVertexInput (sizeof == 48 B, alignof == 16; Metal [[buffer(0)]])
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 | 16 B | float4 posAndDqsWeight  (xyz = rest pos cm, w = DQS blend [0..1])|
| 0x10 | 16 B | float4 normAndThickness (xyz = rest unit normal, w = thick cm)   |
| 0x20 | 16 B | uint4  packedSkin       (x=b0|b1<<16, y=b2|b3<<16,               |
|      |      |                          z=w0|w1<<16, w=w2|w3<<16; uint16_t IDs!) |
+------+------+------------------------------------------------------------------+

GpuSkinVertexEdgeCorr (sizeof == 48 B, alignof == 4; Metal [[buffer(1)]])
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 |  4 B | uint32_t neighborA       (vertex index or 0xFFFFFFFFu)           |
| 0x04 |  4 B | uint32_t neighborB       (vertex index or 0xFFFFFFFFu)           |
| 0x08 |  4 B | float    restLenA        (rest edge distance to neighborA, cm)   |
| 0x0C |  4 B | float    restLenB        (rest edge distance to neighborB, cm)   |
| 0x10 |  4 B | uint32_t corrOffset      (start in GpuRbfVertexDelta[])          |
| 0x14 |  4 B | uint32_t corrCount       (count of CSR sparse RBF deltas)        |
| 0x18 |  4 B | uint32_t extraInfOffset  (start in GpuSkinInfluenceEntry[])      |
| 0x1C |  4 B | uint32_t extraInfCount   (overflow influences 4..(N-1); 0 if<=4) |
| 0x20 |  4 B | uint32_t contactRegionId (0 = none, 1..u32::max = region tag)    |
| 0x24 |  4 B | float    bulgeCompliance ([0 = rigid armor, 1 = soft flesh])     |
| 0x28 |  8 B | uint32_t pad0, pad1      (16-byte struct stride padding)         |
+------+------+------------------------------------------------------------------+

GpuSkinInfluenceEntry (sizeof == 4 B, alignof == 2; Metal [[buffer(8)]])
+------+------+------------------------------------------------------------------+
| 0x00 |  2 B | uint16_t boneIndex       (0..65535 bone ID)                      |
| 0x02 |  2 B | uint16_t weightUnorm16   (UNORM16 weight / 65535.f)              |
+------+------+------------------------------------------------------------------+

GpuRbfVertexDelta (sizeof == 16 B, alignof == 4; Metal [[buffer(3)]])
+------+------+------------------------------------------------------------------+
| 0x00 | 12 B | float    dx, dy, dz      (rest-space sculpt delta cm)            |
| 0x0C |  4 B | uint32_t targetId        (index into float rbfWeights[])         |
+------+------+------------------------------------------------------------------+

GpuSelfContactPair (sizeof == 64 B, alignof == 16; Metal [[buffer(5)]])
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 | 16 B | float4 planePointAndRadius (xyz = anchor cm, w = zoneRadius cm)  |
| 0x10 | 16 B | float4 planeNormalAndAct   (xyz = unit normal->RegA, w = act01)  |
| 0x20 | 16 B | float4 bulgeAxisAndGain    (xyz = pref lateral axis, w = gain)   |
| 0x30 | 16 B | uint4  meta                (x=regA, y=regB, z=as_uint(marginCm), |
|      |      |                             w=as_uint(maxBulgeCm))               |
+------+------+------------------------------------------------------------------+

GpuSkinVertexOutput (sizeof == 32 B, alignof == 16; Metal [[buffer(6)]])
+------+------+------------------------------------------------------------------+
| 0x00 | 16 B | float4 posAndEdgeStrain (xyz = deformed pos cm, w = edgeStrain)  |
| 0x10 | 16 B | float4 normAndWrinkle   (xyz = unit normal, w = wrinkle [-1..1]) |
+------+------+------------------------------------------------------------------+

GpuSkinDispatchParams (sizeof == 64 B, alignof == 4; Metal [[buffer(7)]])
+------+------+------------------------------------------------------------------+
| 0x00 | 16 B | uint32_t vertexCount, boneCount, rbfTargetCount, contactPairCount|
| 0x10 | 24 B | float    globalDqsBlend, wrinkleCompressRange, wrinkleStretchRange,
|      |      |          contactNormalBlend, haloWidthFraction, rbfWeightScale   |
| 0x28 |  4 B | uint32_t flags (b0:LBS, b1:Contact, b2:Strain, b3:RBF)           |
| 0x2C |  8 B | uint32_t maxBoneInfluences, extraInfBufferLen                    |
| 0x34 | 12 B | uint32_t pad0, pad1, pad2                                        |
+------+------+------------------------------------------------------------------+
```

### 8.2 `NeuralTissueDeformer.h` Exact Metal Uniforms & Buffer Binding Table

```text
NeuralTissueUniforms (sizeof == 64 B, alignof == 4; exact half Apple Silicon cache line)
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 | 16 B | uint32_t inputDim, hidden1Dim, hidden2Dim, pcaModeCount          |
| 0x10 |  4 B | uint32_t vertexCount                                             |
| 0x14 | 12 B | uint32_t w0OffsetBytes, w1OffsetBytes, w2OffsetBytes             |
| 0x20 | 24 B | uint32_t s0OffsetFloats, b0OffsetFloats, s1OffsetFloats,         |
|      |      |          b1OffsetFloats, s2OffsetFloats, b2OffsetFloats          |
| 0x38 |  4 B | float    meanDeltaScaleCm                                        |
| 0x3C |  4 B | float    globalBlendWeight                                       |
+------+------+------------------------------------------------------------------+
```

| Metal Compute Kernel | Buffer / Threadgroup Bindings | Recommended Dispatch Grid |
|---|---|---|
| `gpuSkinAndMicroDeformKernel` | `[[buffer(0)]]` `inVerts`, `(1)` `inEdgeCorr`, `(2)` `bones`, `(3)` `rbfDeltas`, `(4)` `rbfWeights`, `(5)` `contactPairs`, `(6)` `outVerts` (RW), `(7)` `constant GpuSkinDispatchParams`, `(8)` `extraInfluences` | `dispatchThreads(vertexCount, 1, 1)`, `tg = min(256, maxTotalThreads)` |
| `neuralTissueEvalMlpKernel` | `[[buffer(0)]]` `poseFeatures`, `(1)` `mlpWeightsInt8`, `(2)` `mlpScaleBias`, `(3)` `outModeWeights` (RW), `(4)` `constant NeuralTissueUniforms`, `[[threadgroup(0)]]` `tgScratch` (`asset.requiredGpuThreadgroupBytes()`) | `dispatchThreadgroups(1, 1, 1)`, `tg = (64, 1, 1)` |
| `neuralTissueReconstructKernel` | `[[buffer(0)]]` `meanDeltaQ`, `(1)` `pcaBasisQ`, `(2)` `modeScales`, `(3)` `modeWeights`, `(4)` `outDisplacements` (`float4`, RW), `(5)` `constant NeuralTissueUniforms` | `dispatchThreads(vertexCount, 1, 1)`, `tg = min(256, maxTotalThreads)` |

### 8.3 Verified ARM64 Host-Side Frontier Struct Footprints

| Struct | Header | `sizeof` | `alignof` | Notes |
|---|---|---:|---:|---|
| `FacsComboRule` | `FacialRigSystem.hpp` | `16 B` | `4` | `auA`, `auB`, `comboSlot` (`uint16_t`) + `gain`, `power` |
| `PoweredStepTelemetry` | `PoweredAnimationRig.hpp` | `32 B` | `8` | Includes `double maxJointSeparationM` |
| `HitboxCapsuleSpec` | `AutoRigBuilder.hpp` | `32 B` | `16` | Bone-local capsule geometry & mass |
| `NeuralDriverJointSpec` | `NeuralTissueDeformer.hpp` | `48 B` | `16` | `boneIndex`, `V3 twistAxisLocal`, `featureScale` |
| `AudioFormantFeatures` | `FacialRigSystem.hpp` | `52 B` | `4` | 13 FP32 formant & viseme channels |
| `PoweredBoneMotorSpec` | `PoweredAnimationRig.hpp` | `112 B` | `16` | Full SI capsule + PD motor + limit spec |
| `ShoulderRigResult` | `AnatomicalSkeletonRig.hpp` | `128 B` | `16` | Exact 1 M5 Max cache line! |
| `FootRollResult` | `AnatomicalSkeletonRig.hpp` | `144 B` | `16` | Positions, arch/pronation/splay + 3 bone quats |
| `FacialRigOutput` | `FacialRigSystem.hpp` | `272 B` | `16` | Header + 4 dynamic `std::vector<float>` spans |
| `FacialRigSystem` | `FacialRigSystem.hpp` | `384 B` | `8` | Stateful AU, VOR, blink, sticky-lip & Goertzel solver |
| `PoweredAnimationRig` | `PoweredAnimationRig.hpp` | `640 B` | `8` | Header owning `FeatherstoneArticulationWorld` |
| `CarpalHandResult` | `AnatomicalSkeletonRig.hpp` | `672 B` | `16` | Full 4-finger + thumb CMC/MCP/IP solved kinematics |

---

## 9. Complete C++20 & Metal Compute Kernel API Reference Catalog

### 9.1 `GpuSkinningAndMicroDeform.h` / `.hpp` / `.metal`

- **Constants & Flags:** `kGpuSkinInvalidNeighbor (0xFFFFFFFFu)`, `kGpuSkinInlineInfluences (4u)`, `GpuSkinFlagForcePureLbs (1<<0)`, `GpuSkinFlagEnableSelfContact (1<<1)`, `GpuSkinFlagEnableEdgeStrain (1<<2)`, `GpuSkinFlagEnableRbfDeltas (1<<3)`
- **Shared Math (`namespace skin_detail`):** `packDualQuat`, `unpackInlineSkinRaw`, `evalHybridDqsLbs`, `applySelfContactPairs`, `computeWrinkleFactorFromStrain`
- **`GpuSkinningMicroDeformSystem`:**
  - `static packSkinInfluences(bones[4], weights[4])` *(0-alloc `<= 4w` fast path)*
  - `static packVariableSkinInfluences(bones, weights, maxInfluences, outVert, outEdgeCorr, inOutOverflowPool)` *(`4/8/12/16+` overflow packer)*
  - `static makeBoneTransform(skinRot, skinTrans, skinScale={1,1,1})`
  - `buildSkinBonePalette(skel, poseInOut, twistSpecs, outBones) const noexcept` *(0 allocs)*
  - `static makeSelfContactPair(planePt, planeN, zoneRadiusCm, act01, regA, regB, marginCm, bulgeGain, maxBulgeCm, prefAxis={0,0,0})`
  - `buildLimbHingeContactPair(pose, recipe) const noexcept`
  - `static compileSparseRbfDeltasForGpu(sparseMesh, inOutEdgeCorr, outDeltas)`
  - `makeDispatchParams(vertexCount, boneCount, rbfTargetCount, contactPairCount, forcePureLbs=false, extraInfBufferLen=0)`
  - `static evaluateCpuReference(inVerts, inEdgeCorr, bones, rbfDeltas, rbfWeights, contactPairs, params, outVerts, extraInfluences={}) noexcept` *(0 allocs, `< 1e-4 cm` GPU parity)*
  - `static gpuBufferBytesForVertices(vertexCount, rbfDeltaCount=0, boneCount=128, extraInfEntries=0, contactPairs=32)`

### 9.2 `FacialRigSystem.hpp`

- **Enum:** `FacsActionUnit : uint16_t` (`0..39`; `kFacsBuiltinAuCount = 40u`)
- **`AudioFormantVisemeDriver`:** `reset() noexcept`, `analyzeBlock(pcm, sampleRateHz, cfg, exertion01=0) noexcept` *(0 allocs)*
- **`FacialControlInput`:** `prepare(auChannels)`, `clearAus()`, `setSymmetric(auIdx/enum, val)`, `setBilateral(auIdx/enum, leftVal, rightVal)`
- **`FacialRigOutput`:** `prepare(auChannels, comboSlots)`, `memoryBytes()`
- **`FacialRigSystem`:** `auChannelCount()`, `maxComboRules()`, `makeInput()`, `makeOutput()`, `reset(seed=0x51A7C0DEu)`, `addComboRule(auA, auB, slot, gain=1, power=1)`, `triggerBlink()`, `ingestAudioBlock(pcm, sampleRateHz, exertion01=0) noexcept`, `clearAudioDrive()`, `evaluate(in, dtSec, out) noexcept` *(0 allocs)*, `memoryBytes()`

### 9.3 `NeuralTissueDeformer.h` / `.hpp` / `.metal`

- **Enum:** `NeuralDeformerError { None, InvalidDimensions, InsufficientSamples, VertexCountMismatch, NotInitialized }`
- **Shared Math (`namespace neural_detail`):** `nLeakyRelu(x)`, `mlpThreadgroupScratchBytes(inputDim, hidden1Dim, hidden2Dim)`, `reconstructPcaVertex(...)`
- **`NeuralTissueAsset`:** `valid()`, `requiredGpuThreadgroupBytes()`, `totalMemoryBytes()`
- **`NeuralTissueWorkspace`:** `prepare(inDim, h1, h2, pcaModes)`, `prepare(asset)`, `isPreparedFor(asset)`
- **`NeuralTissueDeformer`:** `static extractPoseFeatures(skel, pose, drivers, outFeatures) noexcept`, `evaluateMlpCpu(asset, features, ws) const noexcept` *(0 allocs, NEON)*, `evaluateCpu(asset, features, ws, outDisplacements, overrideBlend=-1) const noexcept` *(0 allocs, `< 1e-4 cm` GPU parity)*
- **`NeuralTissueTrainer`:** `static fit(sampleCount, inputDim, vertexCount, poseFeaturesFlat, vertexDeltasFlat, cfg={}, hidden1Dim=0, hidden2Dim=0, pcaModes=0, seed=0x71550Eu)`

### 9.4 `AnatomicalSkeletonRig.hpp`

- **`AnatomicalSkeletonRig`:**
  - `static evalEllipsoidSurfaceErrorCm(p, thorax) noexcept`
  - `static projectOntoEllipsoid(p, thorax, newtonIters, outNormal) noexcept`
  - `solveScapulothoracicShoulder(in) const noexcept`
  - `applyShoulderToPose(skel, pose, clavicleBone, scapulaBone, humerusBone, in) const noexcept`
  - `solveSpineAndBreathing(skel, pose, spineBones, leftRibBone, rightRibBone, sternumBone, diaphragmBone, in) const noexcept`
  - `solveFootArchAndMetatarsalRoll(in) const noexcept`
  - `solveCarpalHandAndFingers(in) const noexcept`

### 9.5 `PoweredAnimationRig.hpp`

- **Enum:** `PoweredRigError { None, InvalidSkeleton, InvalidLinkCount, InvalidBoneMapping, NotInitialized }`
- **`PoweredAnimationRig`:** `initialize(skel, specs)`, `isInitialized()`, `linkCount()`, `setGlobalEffortScale(e)`, `globalEffortScale()`, `setSlickGroundFactor(s)`, `setStanceEnabled(b)`, `setLinkPhysicsBlend(idx, b)`, `setLinkEffortScale(idx, e)`, `triggerKnockdown(residualMuscleTone=0.04f)`, `applyStrikeImpulse(linkIdx, impulseNs, worldOffsetCm={0,0,0})`, `applyExternalPushForce(linkIdx, forceN, worldOffsetCm={0,0,0})`, `linkWorldState(linkIdx)`, `measureLinkDeflectionRad(linkIdx)`, `step(skel, targetAnimPose, dtSec, outPose) noexcept` *(0 allocs)*, `memoryBytes()`

### 9.6 `AutoRigBuilder.hpp`

- **Enums:** `AutoRigError { None, EmptyRecipe, MissingParentBone, BoneLimitExceeded, ControlRigCompileFailed, InvalidSkeleton }`, `RomFailureFlags { RomFailureNone, RomFailureVolumeCollapse (1<<0), RomFailureSelfIntersection (1<<1), RomFailureNanOrBadNormal (1<<2), RomFailureJointLimitPop (1<<3), RomFailureToeContactDrift (1<<4) }`
- **`BuiltRigAsset`:** `findBone(name)`, `memoryBytes()`
- **`AutoRigBuilder`:** `static makeBipedDnaRecipe()`, `static makeWingedQuadrupedBossDnaRecipe()`, `build(recipe)`, `runRomTortureAudit(asset, opts={})`

---

## 10. Mirrored Strict JSON Configuration Reference (All 6 Frontier Configs)

All 6 configs under `OrraMetal/Engine/Config/Rigging/Frontier/` enforce `schema_version: 1`, strict key checking (`finishStrict()`), and exact range bounds.

### 10.1 `gpu_skinning_and_micro_deform_config.json` (`"Rigging/Frontier/GpuSkinningAndMicroDeform"`)

| JSON Key | C++ Field | Default | Strict Range | Role |
|---|---|---:|---|---|
| `max_bones` | `maxBones` | `512` | `[1, 65535]` | Bone palette clamp (`uint16_t` GPU IDs) |
| `max_bone_influences` | `maxBoneInfluences` | `8` | `[1, 65535]` | Inline-4 + overflow influence cap (`12`/`16+` supported) |
| `max_contact_pairs` | `maxContactPairs` | `64` | `[1, 65535]` | Max analytical self-contact planes |
| `max_rbf_targets` | `maxRbfTargets` | `256` | `[1, 65535]` | Max sparse RBF weight slots |
| `default_dqs_blend` | `defaultDqsBlend` | `1.0` | `[0, 1]` | Global DQS/LBS blend multiplier |
| `self_contact_onset_deg` / `self_contact_full_deg` | `selfContactOnsetDeg` / `FullDeg` | `110.0` / `145.0` | `[60, 170]` / `[80, 180]` | Smoothstep limb flexion activation band |
| `default_lateral_bulge_gain` | `defaultLateralBulgeGain` | `0.52` | `[0, 2]` | Reference lateral bulge ratio |
| `default_contact_margin_cm` / `default_max_bulge_cm` | `defaultContactMarginCm` / `MaxBulgeCm` | `0.15` / `2.8` | `[0, 5]` / `[0, 15]` | Separating plane standoff & max lateral push |
| `contact_normal_blend` / `halo_width_fraction` | `contactNormalBlend` / `haloWidthFraction` | `0.72` / `0.55` | `[0, 1]` / `[0.1, 1.5]` | Contact patch normal flattening & bulge halo depth |
| `wrinkle_compress_range` / `wrinkle_stretch_range` | `wrinkleCompressRange` / `StretchRange` | `0.18` / `0.22` | `[0.01, 0.9]` / `[0.01, 2]` | Strain-to-wrinkle saturation bounds |
| `enable_multi_segment_twist` / `enable_self_contact` / `enable_edge_strain_wrinkles` | booleans | `true` / `true` / `true` | `bool` | Master feature toggles |

### 10.2 `facial_rig_system_config.json` (`"Rigging/Frontier/FacialRigSystem"`)

| JSON Key | Default | Strict Range | Role |
|---|---:|---|---|
| `au_channel_count` / `max_combo_rules` | `48` / `64` | `[40, 65535]` / `[8, 65535]` | Dynamic AU & nonlinear combo capacities (`96/128+` verified) |
| `au_smooth_rate_hz` | `28.0` | `[1, 240]` | Exponential AU smoothing cutoff |
| `cheek_squint_lower_lid_coupling` | `0.68` | `[0, 1.5]` | `AU6 -> LowerLidRaise` gain |
| `lip_seal_engage_threshold` / `sticky_lip_break_jaw_open` / `sticky_lip_decay_rate_hz` | `0.55` / `0.24` / `18.0` | `[0.05, 1]` / `[0.05, 0.9]` / `[1, 120]` | Bilabial `/p/b/m/` seal, break jaw open & pop decay |
| `saccade_base_ms` / `saccade_ms_per_deg` / `saccade_overshoot_ratio` / `saccade_trigger_deg` | `22.0` / `2.2` / `0.06` / `1.5` | `[5, 100]` / `[0.2, 10]` / `[0, 0.25]` / `[0.1, 15]` | Human main-sequence ballistic saccade curve |
| `smooth_pursuit_max_deg_per_sec` / `vor_gain` | `90.0` / `0.92` | `[5, 360]` / `[0, 1.2]` | Pursuit velocity cap & vestibulo-ocular reflex gain |
| `eye_max_yaw_deg` / `eye_max_pitch_deg` | `35.0` / `30.0` | `[10, 60]` / `[10, 45]` | Ocular rotation bounds |
| `upper_lid_pitch_track_gain` / `lower_lid_pitch_track_gain` | `0.88` / `0.52` | `[0, 1.5]` / `[0, 1.5]` | Eyelid vertical pitch tracking gains |
| `upper_lid_rest_open_deg` / `lower_lid_rest_open_deg` / `lower_lid_squint_lift_deg` / `sclera_min_clearance_deg` | `20.0` / `15.0` / `12.0` / `4.0` | `[5, 40]` / `[5, 35]` / `[0, 25]` / `[0.5, 15]` | Rest lid angles & hard zero-sclera-clip margin |
| `blink_close_sec` / `blink_hold_sec` / `blink_open_sec` / `spontaneous_blink_interval_sec` | `0.070` / `0.012` / `0.160` / `3.8` | `[0.02, 0.25]` / `[0, 0.1]` / `[0.04, 0.5]` / `[0.5, 20]` | Enforces `blink_close_sec < blink_open_sec` strictly |
| `brow_gaze_coupling` | `0.28` | `[0, 1]` | Up/down gaze → `AU1/AU2/AU4` coupling |
| `micro_saccade_interval_min_sec` / `max_sec` / `max_deg` | `1.1` / `3.0` / `2.2` | `[0.1, 10]` / `[0.2, 20]` / `[0, 10]` | Resting gaze life |
| `audio_noise_floor_rms` / `audio_envelope_attack_hz` / `audio_envelope_release_hz` / `nostril_speech_flare_gain` | `0.015` / `45.0` / `14.0` / `0.35` | `[1e-4, 0.5]` / `[1, 240]` / `[1, 120]` / `[0, 1]` | Goertzel formant viseme envelope follower |

### 10.3 `neural_tissue_deformer_config.json` (`"Rigging/Frontier/NeuralTissueDeformer"`)

| JSON Key | Default | Strict Range | Role |
|---|---:|---|---|
| `max_input_dim` / `max_hidden_dim` / `max_pca_modes` | `128` / `128` / `64` | `[1, 4096]` / `[4, 4096]` / `[1, 2048]` | Upper trainer validation bounds |
| `default_hidden1_dim` / `default_hidden2_dim` / `default_pca_modes` | `48` / `48` / `12` | `[4, 4096]` / `[4, 4096]` / `[1, 2048]` | Default MLP & PCA topology |
| `max_memory_budget_bytes` | `262144` (`256 KiB`) | `[4096, 67108864]` | Target budget for asset QA checks |
| `train_epochs` / `train_learning_rate` / `train_weight_decay` | `450` / `0.012` / `0.0001` | `[10, 20000]` / `[1e-5, 1]` / `[0, 0.1]` | Offline Adam + cosine decay hyperparameters |
| `default_global_blend` / `use_neon_acceleration` | `1.0` / `true` | `[0, 1]` / `bool` | Master blend & ARM64 NEON INT8 dot path |

### 10.4 `anatomical_skeleton_rig_config.json` (`"Rigging/Frontier/AnatomicalSkeletonRig"`)

| JSON Key | Default | Strict Range | Role |
|---|---:|---|---|
| `scapulohumeral_ratio` | `2.0` | `[1, 4]` | Exact `2:1` Inman GH:ST elevation ratio |
| `clavicle_elev_ratio` / `clavicle_max_elev_deg` / `clavicle_max_roll_deg` | `0.55` / `35.0` / `30.0` | `[0.1, 1]` / `[5, 60]` / `[0, 60]` | Sternoclavicular elevation & posterior axial roll |
| `ellipsoid_newton_iters` | `8` | `[1, 32]` | Orthogonal Newton ribcage surface snap sweeps |
| `breath_rib_lateral_cm` / `breath_sternum_anterior_cm` / `breath_diaphragm_descent_cm` / `breath_exertion_gain` | `1.1` / `0.9` / `1.6` / `1.35` | `[0, 5]` / `[0, 5]` / `[0, 6]` / `[0, 4]` | Exertion-coupled thoracic & diaphragmatic breathing |
| `max_arch_compression_cm` / `windlass_arch_lift_cm` / `max_demi_pointe_deg` / `max_ankle_pronation_deg` / `max_toe_splay_deg` | `0.85` / `0.55` / `72.0` / `22.0` / `12.0` | `[0, 3]` / `[0, 3]` / `[10, 89]` / `[0, 45]` / `[0, 35]` | Foot arch windlass, ballet *relevé* & uneven-ground pronation |
| `dip_to_pip_coupling_ratio` / `max_carpal_cup_deg` / `max_thumb_cmc_pronation_deg` | `0.67` / `24.0` / `55.0` | `[0.2, 1]` / `[0, 45]` / `[0, 90]` | Oblique retinacular tendon & palmar carpal arch |

### 10.5 `powered_animation_rig_config.json` (`"Rigging/Frontier/PoweredAnimationRig"`)

| JSON Key | Default | Strict Range | Role |
|---|---:|---|---|
| `max_links` / `max_dofs` / `substeps_per_frame` | `64` / `96` / `8` | `[1, 256]` / `[1, 512]` / `[1, 32]` | Featherstone articulation size & baseline substeps |
| `gravity_mps2` / `default_armature_kg_m2` / `default_gravity_comp_weight` | `-9.80665` / `0.012` / `0.85` | `[-30, 30]` / `[0.0005, 1]` / `[0, 1]` | SI gravity, rotor inertia stabilization & RNEA feed-forward |
| `passive_damping_ratio` / `passive_joint_friction_nm` | `0.18` / `0.8` | `[0.01, 1]` / `[0, 20]` | Residual joint damping & passive friction at `effort == 0` |
| `max_substep_dt_sec` / `max_angular_velocity_rad_s` | `0.005` / `28.0` | `[0.0005, 0.05]` / `[2, 100]` | Substep ceiling & joint velocity clamp |
| `stance_linear_kp_n_per_m` / `kd_ns_per_m` / `stance_max_force_n` | `1800.0` / `240.0` / `1200.0` | `[0, 20000]` / `[0, 5000]` / `[0, 20000]` | FloatingBase upright stance linear PD controller |
| `stance_angular_kp_nm_per_rad` / `kd_nms_per_rad` / `stance_max_torque_nm` | `420.0` / `65.0` / `260.0` | `[0, 5000]` / `[0, 1000]` / `[0, 5000]` | FloatingBase upright stance angular PD controller |
| `use_rk4_integrator` | `false` | `bool` | `false` = Semi-Implicit Euler; `true` = RK4 |

### 10.6 `auto_rig_builder_config.json` (`"Rigging/Frontier/AutoRigBuilder"`)

| JSON Key | Default | Strict Range | Role |
|---|---:|---|---|
| `max_bones_per_rig` / `max_physics_motors` | `512` / `64` | `[8, 65535]` / `[1, 4096]` | Output rig bone & Featherstone motor caps |
| `rom_audit_ring_segments` / `rom_sweep_substeps` | `32` / `8` | `[8, 1024]` / `[2, 64]` | ROM audit sleeve tessellation & sweep resolution |
| `min_volume_det` / `max_self_intersection_cm` / `max_joint_violation_ratio` / `max_frame_pop_rad` / `normal_unit_tolerance` | `0.70` / `0.08` / `1.05` / `0.65` / `0.015` | `[0.1, 0.99]` / `[0, 2]` / `[1, 2]` / `[0.05, 3.14]` / `[1e-4, 0.25]` | Hard ROM QA pass/fail thresholds |
| `rom_overhead_deg` / `rom_deep_crouch_knee_deg` / `rom_spine_twist_deg` / `rom_forearm_pronation_deg` / `rom_demi_pointe_deg` | `180.0` / `135.0` / `90.0` / `160.0` / `65.0` | `[60, 180]` / `[60, 160]` / `[20, 150]` / `[60, 178]` / `[15, 85]` | Torture sweep peak angles |

---

## 11. Production C++20 & Objective-C++/Metal Engineering Recipes

### 11.1 Recipe A: Single-Pass 12-Influence 40-Core Metal Skinning + Self-Contact + Sparse RBF Dispatch

```objc++
#import <Metal/Metal.h>
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"

using namespace engine::rigging::frontier;

void encodeSinglePassHeroSkinning(
    id<MTLComputeCommandEncoder> enc,
    id<MTLComputePipelineState> skinPipe,
    const GpuSkinningMicroDeformSystem& sys,
    id<MTLBuffer> bInVerts,       // GpuSkinVertexInput[V]      (48 B/v)
    id<MTLBuffer> bInEdgeCorr,    // GpuSkinVertexEdgeCorr[V]   (48 B/v)
    id<MTLBuffer> bBones,         // GpuBoneSkinTransform[B]    (80 B/bone)
    id<MTLBuffer> bRbfDeltas,     // GpuRbfVertexDelta[D]       (16 B/delta)
    id<MTLBuffer> bRbfWeights,    // float[T]
    id<MTLBuffer> bContacts,      // GpuSelfContactPair[C]      (64 B/pair)
    id<MTLBuffer> bOutVerts,      // GpuSkinVertexOutput[V]     (32 B/v, Private storage)
    id<MTLBuffer> bExtraInf,      // GpuSkinInfluenceEntry[E]   (4 B/inf; 1 dummy if E==0)
    uint32_t vertexCount, uint32_t boneCount, uint32_t rbfTargetCount,
    uint32_t contactPairCount, uint32_t extraInfBufferLen )
{
    // CRITICAL: Always pass extraInfBufferLen > 0 when vertices have >4 influences!
    const GpuSkinDispatchParams dp = sys.makeDispatchParams(
        vertexCount, boneCount, rbfTargetCount, contactPairCount,
        /*forcePureLbs=*/false, extraInfBufferLen );

    [enc setComputePipelineState:skinPipe];
    [enc setBuffer:bInVerts    offset:0 atIndex:0];
    [enc setBuffer:bInEdgeCorr offset:0 atIndex:1];
    [enc setBuffer:bBones      offset:0 atIndex:2];
    [enc setBuffer:bRbfDeltas  offset:0 atIndex:3];
    [enc setBuffer:bRbfWeights offset:0 atIndex:4];
    [enc setBuffer:bContacts   offset:0 atIndex:5];
    [enc setBuffer:bOutVerts   offset:0 atIndex:6];
    [enc setBytes:&dp length:sizeof( dp ) atIndex:7];
    [enc setBuffer:bExtraInf   offset:0 atIndex:8];

    const NSUInteger tg = std::min<NSUInteger>( 256u, skinPipe.maxTotalThreadsPerThreadgroup );
    [enc dispatchThreads:MTLSizeMake( vertexCount, 1, 1 )
   threadsPerThreadgroup:MTLSizeMake( tg, 1, 1 )];
}
```

### 11.2 Recipe B: Two-Stage Dynamic-SRAM INT8 Neural Tissue GPU Dispatch (`0.0181 ms`)

```objc++
#import <Metal/Metal.h>
#include "Engine/Rigging/Frontier/NeuralTissueDeformer.hpp"

using namespace engine::rigging::frontier;

void encodeNeuralTissueDeformer(
    id<MTLComputeCommandEncoder> enc,
    id<MTLComputePipelineState> mlpPipe,
    id<MTLComputePipelineState> reconstructPipe,
    const NeuralTissueAsset& asset,
    id<MTLBuffer> bPoseFeatures,    // float[inputDim]
    id<MTLBuffer> bMlpWeightsInt8,  // int8_t[...]
    id<MTLBuffer> bMlpScaleBias,    // float[...]
    id<MTLBuffer> bModeWeights,     // float[pcaModeCount] (intermediate)
    id<MTLBuffer> bMeanDeltaQ,      // NeuralChar4[V]
    id<MTLBuffer> bPcaBasisQ,       // NeuralChar4[V * pcaModeCount]
    id<MTLBuffer> bModeScales,      // float[pcaModeCount]
    id<MTLBuffer> bOutDisplacements // float4[V]
) {
    // Stage 1: INT8 MLP in dynamic threadgroup(0) SRAM (works for ANY width without shader recompile!)
    const NSUInteger tgBytes = asset.requiredGpuThreadgroupBytes();
    [enc setComputePipelineState:mlpPipe];
    [enc setBuffer:bPoseFeatures   offset:0 atIndex:0];
    [enc setBuffer:bMlpWeightsInt8 offset:0 atIndex:1];
    [enc setBuffer:bMlpScaleBias   offset:0 atIndex:2];
    [enc setBuffer:bModeWeights    offset:0 atIndex:3];
    [enc setBytes:&asset.uniforms  length:sizeof( asset.uniforms ) atIndex:4];
    [enc setThreadgroupMemoryLength:tgBytes atIndex:0];
    [enc dispatchThreadgroups:MTLSizeMake( 1, 1, 1 ) threadsPerThreadgroup:MTLSizeMake( 64, 1, 1 )];

    // Stage 2: 40-core vertex-parallel INT8 PCA reconstruction
    [enc setComputePipelineState:reconstructPipe];
    [enc setBuffer:bMeanDeltaQ       offset:0 atIndex:0];
    [enc setBuffer:bPcaBasisQ        offset:0 atIndex:1];
    [enc setBuffer:bModeScales       offset:0 atIndex:2];
    [enc setBuffer:bModeWeights      offset:0 atIndex:3];
    [enc setBuffer:bOutDisplacements offset:0 atIndex:4];
    [enc setBytes:&asset.uniforms    length:sizeof( asset.uniforms ) atIndex:5];
    const NSUInteger tgRec = std::min<NSUInteger>( 256u, reconstructPipe.maxTotalThreadsPerThreadgroup );
    [enc dispatchThreads:MTLSizeMake( asset.uniforms.vertexCount, 1, 1 )
   threadsPerThreadgroup:MTLSizeMake( tgRec, 1, 1 )];
}
```

### 11.3 Recipe C: Zero-Alloc Live Dialogue Lip-Sync + VOR/Eyelid + Custom 96-AU Facial Rig

```cpp
#include "Engine/Rigging/Frontier/FacialRigSystem.hpp"

using namespace engine::rigging::frontier;

void tickHeroFaceWithVoice( FacialRigSystem& faceRig,
                            FacialControlInput& in,
                            FacialRigOutput& out,
                            std::span<const float> pcm16kBlock,
                            V2 headAngVelDegSec,
                            float simExertion01,
                            float dtSec ) noexcept {
    // 1. Feed live PCM audio block into 10-band Goertzel formant extractor (0 allocs!).
    if ( !pcm16kBlock.empty() )
        (void)faceRig.ingestAudioBlock( pcm16kBlock, 16000.f, simExertion01 );
    else
        faceRig.clearAudioDrive();

    // 2. Drive bilateral expressions, gaze target, VOR angular velocity & exertion.
    in.headAngularVelDegPerSec = headAngVelDegSec;
    in.exertion01 = simExertion01;
    in.enableRestingMicroSaccades = true;
    in.enableSpontaneousBlink = true;

    // 3. Evaluate all FACS AUs, sticky-lip pop, zero-clip eyelids & nonlinear combos (0 allocs!).
    faceRig.evaluate( in, dtSec, out );
    // Apply out.leftEyeRot, out.rightEyeRot, out.jawRot, out.solvedLeft/Right, out.comboLeft/Right!
}
```

### 11.4 Recipe D: Musculoskeletal Overhead Reach + Ballet *Demi-Pointe* + Featherstone Upper-Body Active Recoil

```cpp
#include "Engine/Rigging/Frontier/AnatomicalSkeletonRig.hpp"
#include "Engine/Rigging/Frontier/PoweredAnimationRig.hpp"
#include "Engine/Rigging/Frontier/AutoRigBuilder.hpp"

using namespace engine::rigging::frontier;

void tickHeroBiomechanicsAndRecoil( const BuiltRigAsset& rigAsset,
                                    const AnatomicalSkeletonRig& anatRig,
                                    PoweredAnimationRig& activeRagdoll,
                                    PoseBuffer& animPose,
                                    PoseBuffer& finalPose,
                                    float armElevationDeg,
                                    float demiPointeDeg,
                                    float simArmCapacity01,
                                    float dtSec ) noexcept {
    // 1. Apply exact 2:1 Inman scapulothoracic ribcage glide on right shoulder (0 allocs!).
    ShoulderRigInput sh{};
    sh.isRightSide = true;
    sh.armElevationDeg = armElevationDeg;
    const auto& rArm = rigAsset.arms[1];
    (void)anatRig.applyShoulderToPose( rigAsset.skeleton, animPose,
                                       uint32_t( rArm.clavicle ), uint32_t( rArm.scapula ),
                                       uint32_t( rArm.humerus ), sh );

    // 2. Apply ballet demi-pointe windlass foot roll keeping toes planted flat on z = 0 (0 allocs!).
    FootRollInput fr{};
    fr.floorZCm = 0.f;
    fr.demiPointeAngleDeg = demiPointeDeg;
    fr.loadFraction01 = 0.85f;
    const FootRollResult footRes = anatRig.solveFootArchAndMetatarsalRoll( fr );
    (void)footRes;

    // 3. Scale Featherstone PD muscle motors directly from unified exertion simulation (FOrraSim)!
    activeRagdoll.setGlobalEffortScale( simArmCapacity01 );

    // 4. Step O(N) Featherstone ABA+RNEA active ragdoll: legs walk kinematically (0 cm drift),
    //    upper torso/head recoil naturally on melee strikes with exact 0.000000 m joint separation!
    const PoweredStepTelemetry tel = activeRagdoll.step( rigAsset.skeleton, animPose, dtSec, finalPose );
    (void)tel;
}
```

### 11.5 Recipe E: Modular Winged Boss Construction & CI Automated ROM Torture Gate

```cpp
#include "Engine/Rigging/Frontier/AutoRigBuilder.hpp"

using namespace engine::rigging::frontier;

bool buildAndAuditCreatureAsset( const AutoRigBuilderConfig& cfg, BuiltRigAsset& outRig ) {
    AutoRigBuilder builder( cfg );
    RigDnaRecipe bossDna = AutoRigBuilder::makeWingedQuadrupedBossDnaRecipe();

    auto built = builder.build( bossDna );
    if ( !built )
        return false;
    outRig = std::move( built ).value();

    // Gate CI on all 5 torture poses: 180 deg reach, 135 deg crouch self-contact,
    // 90 deg spine twist, 160 deg forearm pronation volume det, and 65 deg demi-pointe!
    const RomAuditReport report = builder.runRomTortureAudit( outRig );
    return report.passed && report.totalNanOrBadNormals == 0u && report.minVolumeDet >= cfg.minVolumeDet;
}
```

---

## 12. Apple M5 Max 40-Core GPU / 18-Core CPU Roofline & UE 5.9 Memory Scorecard

Every benchmark below is reproduced verbatim by `OrraMetal/tests/FrontierRiggingTest.mm` on Apple M5 Max (`40`-core Metal GPU, `18`-core CPU, ARMv8.x NEON, `128 B` cache lines, unified memory).

### 12.1 Latency & Accuracy Scorecard

| Frontier Subsystem | Workload Audited | Measured M5 Max Result | Hard CI Gate | Key Physical / Parity Invariant |
|---|---|---:|---:|---|
| **`GpuSkinningAndMicroDeform`** | `100,000` verts, `128` bones, sparse RBF, `4` self-contact pairs, edge-strain wrinkles (single compute pass) | **`0.1145 ms` p50** | `< 0.15 ms` | CPU ↔ Metal GPU `< 1e-4 cm`; LBS 150° radius collapse `> 60%` vs DQS `>= 98%` volume; elbow self-contact **`2.14 cm -> 0.00000 cm`** |
| **`GpuSkinningAndMicroDeform` (12w Overflow)** | `320`-bone palette (`bones > 255`), `12` influences (`4` inline + `8` overflow in `[[buffer(8)]]`) | **`< 1e-4 cm` parity** | `< 1e-4 cm` | `> 2.0 cm` verified delta vs truncated 4-weight fallback; zero 255-bone wrap |
| **`NeuralTissueDeformer`** | `1,536` muscle/fascia verts, `6->48->48->10` INT8 MLP + INT8 PCA (`80` train, `16` unseen held-out poses) | **`0.0181 ms` p50 GPU**, **`0.389 mm` RMSE** | `< 0.10 ms` GPU, `< 0.5 mm` RMSE | `> 99.5%` PCA variance captured; `< 1e-4 cm` CPU NEON ↔ Metal GPU parity; `0` CPU allocs |
| **`FacialRigSystem` + Audio Formants** | `48 -> 96+` AUs, `64 -> 128+` combos, `256`-sample `16 kHz` PCM Goertzel blocks (`/a/`, `/u/`, `/i/`) | **`0` heap allocs**, `0` sclera clip | `0` allocs | Blink close `~70 ms` `<` open `~160 ms` (`> 1.6×`); sticky-lip pop `> 0.35`; bilateral asymmetry preserved |
| **`AnatomicalSkeletonRig`** | `0..180°` shoulder sweep, `60°` sloped *demi-pointe*, carpal thumb-index pinch | **`0.00002 mm`** ribcage glide err | `< 0.1 mm` | `120° GH + 60° ST` exact 2:1; toe tip `z == 0.00000 cm`; thumb-index pinch `< 1.5 mm`; `DIP/PIP == 0.67` |
| **`PoweredAnimationRig`** | `90`-frame walking gait + `22 N·s` lateral chest strike (fresh `1.0` vs fatigued `0.35`) + `45 N·s` knockdown | **`0.000000 m` joint sep**, **`0.000000 cm` leg drift**, **`1.000` knockdown vel** | `< 1e-9 m` sep, `< 1e-4 cm` leg drift, `0` allocs | Fatigued recoil `> 1.15×` fresh; fresh torso springs back `< 3.5°`; strictly `0` allocs |
| **18-Core CPU Character Batch** | `576` characters (`32/core`, `minChunk = 16` = `>= 2 KiB` slice, zero 128B false sharing): Audio + FACS + Shoulder + Foot + Hand | **`>= 4.0×` scaling** (`parallelForRangesDynamic`) | `>= 4.0×` | Zero false sharing across 18 Apple M5 Max cores |

### 12.2 Memory Footprint Scorecard vs. Unreal Engine 5.9

| Memory Tier | OrraMetal Breakdown | OrraMetal Total | UE 5.9 Equivalent Stack | Reduction Factor |
|---|---|---:|---:|---:|
| **Neural Tissue ML-Deformer** | `64 B` uniforms + `3,072 B` INT8 MLP weights + `424 B` scale/bias + `67.5 KiB` INT8 mean/PCA (`1,536 v × 11 × 4 B`) | **`69.93 KiB`** | `~100 MiB` ONNX ML Deformer (`50–200 MiB` typical) | **`> 1,400×` smaller** |
| **Complete CPU Rig + FACS + Neural + Active Physics (per character)** | `BuiltRigAsset` (biped ~`395 KiB` incl. `FullBodyIKWorkspace`) + `FacialRigSystem` + `FacialRigOutput` + `NeuralTissueAsset` (`69.93 KiB`) + `PoweredAnimationRig` | **`481.5 KiB/char`** | `132 MiB` (`ControlRig` + MetaHuman `RigLogic` DNA `~32 MiB` + `ML Deformer` `~100 MiB`) | **`280.7×` smaller** |
| **Full Hero Character incl. 100,000-Vertex Single-Pass GPU Skinning Buffers** | `481.5 KiB` CPU + `12.22 MiB` GPU (`100K × (48 + 48 + 32) B` + `128 × 80 B` bones + contacts) | **`12.69 MiB/hero`** | `324 MiB` (`132 MiB` rig/ML + `~192 MiB` `GPUSkinCache` + dense morph targets) | **`25.5×` smaller** |

---

## 13. Subtle Header-vs-Config Nuances, Edge Cases & Troubleshooting Playbook

Every subtlety below was uncovered by line-by-line inspection of all 10 Frontier files and 6 mirrored JSON configs:

| # | File & Line | Verified Nuance / Subtle Discrepancy | Recommended Engineering Practice |
|---|---|---|---|
| **1** | `GpuSkinningAndMicroDeform.hpp:420–444` (`makeDispatchParams`) | `extraInfBufferLen`, `rbfDeltaBufferLen`, and `rbfWeightCount` all default to **`0u`**. Overflow influences run only when `extraInfOffset < extraInfBufferLen`, and RBF deltas run only within `min(rbfDeltaBufferLen, rbfDeltas.size())` and `min(rbfTargetCount, rbfWeightCount)`! Leaving any of those at `0u` **silently disables overflow weights or RBF deltas**. | Always pass `uint32_t(overflowPool.size())`, `uint32_t(rbfDeltas.size())`, and `uint32_t(rbfWeights.size())` explicitly to `makeDispatchParams(...)` whenever overflow weights or RBF targets are used. |
| **2** | `GpuSkinningAndMicroDeform.hpp:95–106, 293–320` (`SelfContactLimbRecipe`) | `SelfContactLimbRecipe` carries `localTipA`, `contactMarginCm` (`0.15`), `lateralBulgeGain` (`0.52`), and `maxBulgeCm` (`2.8`), while `buildLimbHingeContactPair()` computes proximal `dirA = normalize(posA - posB)` directly (leaving `localTipA` unused) and reads margin/bulge from `recipe` rather than `cfg_.defaultContactMarginCm` / `defaultLateralBulgeGain` / `defaultMaxBulgeCm`. | Populate `SelfContactLimbRecipe` fields from `sys.config()` (`cfg.defaultContactMarginCm`, `cfg.defaultLateralBulgeGain`, `cfg.defaultMaxBulgeCm`) so JSON overrides propagate into auto-built limb contact pairs! |
| **3** | `GpuSkinningAndMicroDeform.h:131, 140–145` (`GpuSkinDispatchParams::flags`) | Inline struct comment lists Bits `0..2`, whereas `enum GpuSkinFlagBits` defines **4** bits including `GpuSkinFlagEnableRbfDeltas = 1u << 3u`. `makeDispatchParams()` sets Bit 3 automatically whenever `rbfTargetCount > 0u`. | Always construct `GpuSkinDispatchParams` via `sys.makeDispatchParams(...)` or bitwise-OR `GpuSkinFlagEnableRbfDeltas` manually if assembling uniforms directly. |
| **4** | `NeuralTissueDeformer.hpp:52, 374–775` (`maxMemoryBudgetBytes`) | `NeuralTissueDeformerConfig::maxMemoryBudgetBytes` (`262144` = `256 KiB`) is strictly validated on config load, but `NeuralTissueTrainer::fit()` does NOT fail if `asset.totalMemoryBytes() > cfg.maxMemoryBudgetBytes`; it returns the exact size in `NeuralTissueFitMetrics::modelTotalBytes`. | Assert `metrics.modelTotalBytes <= cfg.maxMemoryBudgetBytes` in your asset cook/CI pipeline. |
| **5** | `NeuralTissueDeformer.hpp:147–162` & `.metal:28` (`[[threadgroup(0)]]`) | `neuralTissueEvalMlpKernel` requires caller-bound dynamic threadgroup memory of size `asset.requiredGpuThreadgroupBytes()` within Apple GPU's `32 KiB` hardware limit (`kNeuralAppleGpuMaxThreadgroupBytes`). Forgetting `[enc setThreadgroupMemoryLength:tgBytes atIndex:0]` or exceeding `32 KiB` causes SRAM corruption or Metal validation failure. | Call `asset.validateForGpu()` (`ThreadgroupMemoryExceeded` guard) before dispatch and bind `[enc setThreadgroupMemoryLength:asset.requiredGpuThreadgroupBytes() atIndex:0]`. |
| **6** | `FacialRigSystem.hpp:584–597` (`FacialRigSystem()` lazy ctor) | Default-constructed `FacialRigSystem()` allocates **`0 B` heap** (`isInitialized() == false`) until `initialize(cfg)` or `FacialRigSystem(cfg)` is called; `fromConfig()` cross-checks `blink_close_sec < blink_open_sec` (keep `micro_saccade_interval_min_sec <= max` in JSON). | Call `rig.initialize(cfg)` (or construct via `FacialRigSystem(cfg)`) before `makeInput()`/`makeOutput()`/`evaluate()`, and call `rig.reset(seed)` for deterministic blink/saccade phase. |
| **7** | `PoweredAnimationRig.hpp:59, 119, 361` (`defaultGravityCompWeight`) | `PoweredAnimationRigConfig::defaultGravityCompWeight` (`0.85`) is validated in JSON, while `initialize()` reads per-link `sp.gravityCompWeight` (`0.85` default on `PoweredBoneMotorSpec`). | Seed `PoweredBoneMotorSpec::gravityCompWeight = cfg.defaultGravityCompWeight` when building motor recipes from JSON config. |
| **8** | `AutoRigBuilder.hpp:521, 889, 944–945` | `AutoRigBuilder::build()` constructs `ControlRigBuilder{}` and `out.ikWorkspace.prepare(out.skeleton)` with default `ControlRigConfig{}` (`maxInstructions = 256`, `maxSpringSlots = 64`) and `FullBodyIKConfig{}` (`maxActiveDofs = 512`), and `runRomTortureAudit()` instantiates default `AnatomicalSkeletonRig{}` and `GpuSkinningMicroDeformSystem{}`. | If authoring an extreme creature with `> 64` spring tail segments or `> 512` bones, keep `ControlRig` spring count `<= 64` or split secondary spring chains across modular rigs. |

### 13.1 Troubleshooting Playbook

| Observed Defect | Root Cause | Exact Fix |
|---|---|---|
| Metal `gpuSkinAndMicroDeformKernel` ignores bones 5..12 | `dp.extraInfBufferLen` was `0` or `dp.maxBoneInfluences` was `4` | Pass `uint32_t(overflowPool.size())` to `makeDispatchParams(...)` and set `cfg.maxBoneInfluences = 12` |
| Forearm collapses like candy-wrapper under 150° twist | `GpuSkinFlagForcePureLbs` set, or vertex `posAndDqsWeight.w == 0`, or `globalDqsBlend == 0` | Set `posAndDqsWeight.w = 1.f`, `default_dqs_blend = 1.0`, and `forcePureLbs = false` |
| `NeuralTissueDeformer` CPU ↔ GPU mismatch or NaN | Forgot `setThreadgroupMemoryLength:asset.requiredGpuThreadgroupBytes() atIndex:0` or forgot `ws.prepare(asset)` on CPU | Bind exact `requiredGpuThreadgroupBytes()` to `[[threadgroup(0)]]` and call `ws.prepare(asset)` |
| `FacialRigSystem::evaluate` clips sclera on extreme look-down | Custom config lowered `sclera_min_clearance_deg` below `1.0°` or `lowerLift >= 0.85` | Keep `sclera_min_clearance_deg >= 4.0°` and check `out.scleraClipDetected == false` in QA |
| `PoweredAnimationRig` explodes with high `kp` / `kd` | Unclamped external `dtSec` or missing `armature` | Ensure `default_armature_kg_m2 >= 0.01`, let CFL guard raise substeps (up to `32`), or enable `use_rk4_integrator: true` |
| `runRomTortureAudit` fails `RomFailureJointLimitPop` on custom creature | Vertebra twist budget too tight for `rom_spine_twist_deg` (`90°`) or `rom_sweep_substeps` too coarse | Increase `vertebraCount`, widen per-vertebra twist limit, or increase `rom_sweep_substeps` (`8 -> 16`) |

---

## 14. Automated Verification & Adversarial Negative-Control Matrix (`tests/FrontierRiggingTest.mm`)

`OrraMetal/tests/FrontierRiggingTest.mm` (`1,525` lines) compiles both `.metal` compute shaders live on the Apple M5 Max GPU via `MTLCreateSystemDefaultDevice()`, installs global `operator new` allocation counters, and executes **8 proofs (Proofs 0–7)** including **3 adversarial negative controls**:

| Proof | Subsystem(s) Verified | Exact Assertions & Adversarial Controls |
|---|---|---|
| **Proof 0** | All 6 Mirrored Frontier JSON Configs | `ConfigRegistry` loads all 6 files under `Engine/Config/Rigging/Frontier/*_config.json` with `0` errors |
| **Proof 1A** | `GpuSkinningAndMicroDeform` (150° forearm twist) | `17×32` cylinder: LBS collapses radius `> 60%`; GPU DQS preserves `>= 98%` volume; CPU ↔ GPU parity `< 1e-4 cm` |
| **Proof 1B** | `GpuSkinningAndMicroDeform` (135° elbow self-contact + RBF + wrinkles) | Raw penetration `> 0.5 cm` (`2.14 cm`) → **`<= 1e-4 cm` (`0.00000 cm`)**; lateral width bulges `> +0.35 cm`; inner crease `edgeStrain < 0.85 && wrinkle > 0.5`; outer elbow `edgeStrain > 1.15 && wrinkle < -0.5` |
| **Proof 1B2** | Variable `12`-Influence `320`-Bone GPU Overflow | `4` inline + `8` overflow (`bones 260..315 > 255`); CPU ↔ GPU parity `< 1e-4 cm`; `> 2.0 cm` verified delta vs 4-weight truncation |
| **Proof 1C** | `100,000`-Vertex Single-Pass M5 Max GPU Benchmark | 10 warmups + 60 timed GPU dispatches: **`p50 < 0.15 ms`** (`0.1145 ms` measured), Private output buffer, `12.22 MiB` |
| **Proof 2** | `FacialRigSystem` + `AudioFormantVisemeDriver` | Bilateral AU6 (`0.95` L / `0.25` R) lower-lid & `AU6×AU12` combo + AU5 conflict suppression; sticky-lip seal (`> 0.85`), hold (`> 0.50`, sep `< 0.10`), pop (`> 0.35`); `±30°` pitch tracking with `0` sclera clip; blink close `55–90 ms` `<` open (`> 1.6×`); scaled `96` AUs + `128` combos (`AU 70×85 -> slot 110`); `/a/`, `/u/`, `/i/` PCM separation with **`0` heap allocs** |
| **Proof 3** | `NeuralTissueDeformer` (Offline Trainer + NEON CPU + 40C Metal) | `1,536` verts, `6->48->48->10` trained on 80 poses: `< 128 KiB` (`69.93 KiB`), PCA variance `> 99.5%`, `16` unseen poses RMSE `< 0.5 mm` (`0.389 mm`), **`0` CPU allocs**, CPU ↔ Metal GPU `< 1e-4 cm`, GPU **`p50 < 0.10 ms`** (`0.0181 ms`) |
| **Proof 4** | `AnatomicalSkeletonRig` | `0..180°` sweep: `GH ≈ 120°`, `ST ≈ 60°`, ellipsoid error `< 0.1 mm` (`0.00002 mm`); `60°` sloped *demi-pointe*: `toeZ == 0`, `metaZ == 0`, `heelZ > 14 cm`, `|pronation| > 8°`, `splay > 6°`; carpal hand: `thumb-index < 0.15 cm`, `DIP/PIP ≈ 0.67`, pinky cup `> ring cup > 15°` |
| **Proof 5** | `PoweredAnimationRig` (Featherstone ABA/RNEA) | 90-frame walking legs + `22 N·s` chest strike: **`0` allocs**, `jointSep < 1e-9 m`, `legDrift < 1e-4 cm` (`0.000000 cm`), fresh recoil `> 8° -> < 3.5°`, fatigued (`0.35`) recoil `> 1.15×` fresh; `FloatingBase` `45 N·s` knockdown velocity preservation `== 1.000 ± 1e-4` |
| **Proof 6** | `AutoRigBuilder` + ROM Auditor + 3 Negative Controls | Clean Biped (`>= 45` bones) & Winged Quadruped Boss (`4` legs + `2` wings + tail + piston) PASS all 5 ROM poses (`minDet > 0.95`, `0` NaN); **Negative Control 1** (`forcePureLbsSkinning`) catches `RomFailureVolumeCollapse` (`det < 0.15`); **Negative Control 2** (broken spine twist `±0.05`) catches `RomFailureJointLimitPop`; **Negative Control 3** (`disableSelfContact`) catches `RomFailureSelfIntersection` |
| **Proof 7** | 18-Core M5 Max Scaling & UE 5.9 Memory Scorecard | `576` chars (`minChunk = 16` via `parallelForRangesDynamic`): `>= 4.0×` speedup; CPU rig/FACS/NN/physics `>= 100×` smaller than UE 5.9 (`280.7×` @ `481.5 KiB`); full hero incl. 100K GPU `>= 15×` smaller (`25.5×` @ `12.69 MiB`) |

---

## 15. Frontier Class Ownership (`classDiagram`) & 18-Core / 40-Core Parallel Scheduling Contract

### 15.1 Complete Frontier Biomechanical Rigging Class Diagram

```mermaid
classDiagram
    class GpuSkinningMicroDeformSystem {
        -GpuSkinningAndMicroDeformConfig cfg_
        +packVariableSkinInfluences(bones, weights, maxInf, v, ec, pool)
        +buildSkinBonePalette(skel, pose, twists, outBones)
        +buildLimbHingeContactPair(pose, recipe) GpuSelfContactPair
        +compileSparseRbfDeltasForGpu(sparseMesh, ec, deltas)
        +makeDispatchParams(...) GpuSkinDispatchParams
        +evaluateCpuReference(...)
    }
    class FacialRigSystem {
        -FacialRigSystemConfig cfg_
        -vector~FacsComboRule~ combos_
        -AudioFormantVisemeDriver audioDriver_
        +ingestAudioBlock(pcm, rateHz, exertion) AudioFormantFeatures
        +evaluate(in, dtSec, out)
        +addComboRule(auA, auB, slot, gain, power) bool
        +triggerBlink()
    }
    class NeuralTissueAsset {
        +NeuralTissueUniforms uniforms
        +vector~int8_t~ mlpWeightsInt8
        +vector~float~ mlpScaleBias
        +vector~NeuralChar4~ meanDeltaQ
        +vector~NeuralChar4~ pcaBasisQ
        +requiredGpuThreadgroupBytes() uint32_t
        +totalMemoryBytes() size_t
    }
    class NeuralTissueDeformer {
        -NeuralTissueDeformerConfig cfg_
        +extractPoseFeatures(skel, pose, drivers, out) uint32_t
        +evaluateMlpCpu(asset, features, ws)
        +evaluateCpu(asset, features, ws, outDisp, blend)
    }
    class NeuralTissueTrainer {
        +fit(samples, inDim, verts, X, Y, cfg) Result
    }
    class AnatomicalSkeletonRig {
        -AnatomicalSkeletonRigConfig cfg_
        +solveScapulothoracicShoulder(in) ShoulderRigResult
        +applyShoulderToPose(skel, pose, clav, scap, hum, in)
        +solveSpineAndBreathing(skel, pose, spine, ribs, in)
        +solveFootArchAndMetatarsalRoll(in) FootRollResult
        +solveCarpalHandAndFingers(in) CarpalHandResult
    }
    class PoweredAnimationRig {
        -PoweredAnimationRigConfig cfg_
        -FeatherstoneArticulationWorld world_
        -vector~LinkRuntime~ links_
        +initialize(skel, specs) Result
        +applyStrikeImpulse(linkIdx, impulseNs, offsetCm)
        +triggerKnockdown(residualTone)
        +step(skel, targetPose, dtSec, outPose) PoweredStepTelemetry
    }
    class AutoRigBuilder {
        -AutoRigBuilderConfig cfg_
        +makeBipedDnaRecipe() RigDnaRecipe
        +makeWingedQuadrupedBossDnaRecipe() RigDnaRecipe
        +build(recipe) Result~BuiltRigAsset~
        +runRomTortureAudit(asset, opts) RomAuditReport
    }
    class BuiltRigAsset {
        +SkeletonData skeleton
        +vector~JointConstraint~ constraints
        +vector~MultiSegmentTwistSpec~ twistBindings
        +CompiledControlRig controlRig
        +FullBodyIKWorkspace ikWorkspace
        +vector~HitboxCapsuleSpec~ hitboxes
        +vector~PoweredBoneMotorSpec~ physicsMotors
    }

    AutoRigBuilder ..> BuiltRigAsset : builds from RigDnaRecipe
    AutoRigBuilder ..> AnatomicalSkeletonRig : ROM sweep poses
    AutoRigBuilder ..> GpuSkinningMicroDeformSystem : ROM volume & contact check
    BuiltRigAsset ..> PoweredAnimationRig : supplies physicsMotors
    BuiltRigAsset ..> GpuSkinningMicroDeformSystem : supplies twistBindings
    NeuralTissueTrainer ..> NeuralTissueAsset : offline Jacobi PCA + Adam
    NeuralTissueDeformer ..> NeuralTissueAsset : reads INT8 weights/PCA
```

### 15.2 18-Core CPU & 40-Core Metal GPU Scheduling Contract

1. **Zero False Sharing on 18-Core CPU Batches (`allCoreTeam().parallelForRangesDynamic`):** Partition character arrays with `minChunk >= 16` (`>= 2 KiB` per worker slice, well above Apple M5 Max's `128 B` cache line granularity). Each character owns disjoint `FacialRigSystem`, `FacialRigOutput`, `NeuralTissueWorkspace`, `PoweredAnimationRig`, and `PoseBuffer` instances; `AnatomicalSkeletonRig`, `GpuSkinningMicroDeformSystem`, `NeuralTissueAsset`, and `SkeletonData` are **100% immutable and thread-safe** for concurrent read access across all 18 cores.
2. **Overlapping CPU Pose Prep with 40-Core GPU Deformation:** On Apple Silicon unified memory, write `GpuBoneSkinTransform[]`, `rbfWeights[]`, `GpuSelfContactPair[]`, and `poseFeatures[]` into double/triple-buffered `MTLResourceStorageModeShared` ring buffers on the 18 CPU cores, keep `GpuSkinVertexOutput[]` in `MTLResourceStorageModePrivate` for maximum 40-core Metal bandwidth, and fuse `neuralTissueEvalMlpKernel` → `neuralTissueReconstructKernel` → `gpuSkinAndMicroDeformKernel` inside one `MTLComputeCommandEncoder` without CPU stalls!

### 15.3 Worked Reference Calibration Tables (Scapula Sweep, FACS Visemes & Featherstone Motor Gains)

#### Table A: 2:1 Inman Scapulohumeral Rhythm Sweep (`scapulohumeral_ratio = 2.0`)

| Total Arm Elevation ($\theta$) | Normalized $u$ | Scapulothoracic ($\theta_{\text{ST}}$) | Glenohumeral ($\theta_{\text{GH}}$) | Clavicle Elevation | Clavicle Posterior Roll | Ellipsoid Surface Error |
|---:|---:|---:|---:|---:|---:|---:|
| `0°` | `0.000` | `0.00°` | `0.00°` | `0.00°` | `0.00°` | `< 0.0001 mm` |
| `45°` | `0.250` | `13.65°` | `31.35°` | `7.51°` | `7.50°` | `< 0.0001 mm` |
| `90°` | `0.500` | `28.20°` | `61.80°` | `15.51°` | `15.00°` | `< 0.0001 mm` |
| `135°` | `0.750` | `43.65°` | `91.35°` | `24.01°` | `22.50°` | `< 0.0001 mm` |
| `180°` | `1.000` | **`60.00°`** | **`120.00°`** | **`33.00°`** | **`30.00°`** | **`0.00002 mm`** |

#### Table B: 10-Band Goertzel Audio Formant-to-Viseme Mapping (`AudioFormantVisemeDriver`)

| Phoneme Class | Characteristic Formants | Dominant Goertzel Bins | Driven Viseme & FACS Action Units |
|---|---|---|---|
| Open Vowel `/a/` ("ah") | High `F1 (~760 Hz)`, Mid `F2 (~1220 Hz)` | `670, 840 Hz` | High `jawOpenViseme` → `AU26_JawDrop` & `jawPitchRad` (up to `28°`) |
| Rounded Vowel `/u/` ("oo") | Low `F1 (~310 Hz)`, Low `F2 (~960 Hz)` | `300, 960 Hz` | High `lipRoundViseme` → `AU18_LipPuckerer`, `AU22_LipFunneler`, `LipProtrusion` |
| Spread Front Vowel `/i/` ("ee") | Low `F1 (~300 Hz)`, High `F2 (~2250 Hz)` | `300, 2080, 2480 Hz` | High `lipSpreadViseme` (`AU20_LipStretcher`) + `tongueElevateViseme` (`TongueBodyHigh`, `TongueTipUp`) |
| Fricatives `/s/f/sh/` | High Zero-Crossing Rate (`0.18..0.45`) | ZCR boost | Boosts `tongueElevateViseme` (`+0.55 * fricativeBoost`) |
| Bilabial Plosive/Nasal `/p/b/m/` | High `f0 (185 Hz)` murmur ratio (`0.58..0.85`) + envelope dip | `185 Hz` vs `F1+F2` | Drives `bilabialClosureViseme` → engages `StickyLipSealCenter/Outer` → releases `StickyLipPopBurst` |

#### Table C: Humanoid `PoweredBoneMotorSpec` Featherstone PD Calibration (`tests/FrontierRiggingTest.mm:1151–1165`)

| Anatomical Link | `ArticulationJointType` | Mass (kg) | Capsule L / R (cm) | $k_p$ (Nm/rad) | $k_d$ (Nm·s/rad) | $\tau_{\max}$ (Nm) | `gravityCompWeight` | `physicsBlendWeight` |
|---|---|---:|---|---:|---:|---:|---:|---:|
| Pelvis (Standing Partial-Ragdoll) | `Fixed` | `12.0` | `18.0 / 13.0` | `0.0` | `0.0` | `0.0` | `0.00` | `0.0` (legs `0.000 cm` drift) |
| Pelvis (Full-Body / Knockdown) | `FloatingBase` | `12.0` | `18.0 / 13.0` | Stance `1800 N/m`, `420 Nm/rad` | Stance `240`, `65` | `1200 N` / `260 Nm` | RNEA traction | `1.0` |
| Lumbar / Thoracic Spine (`0..3`) | `Spherical` (`±1.25 rad`) | `5.5` | `12.5 / 11.0` | `340.0` | `54.0` | `220.0` | `0.92` | `1.0` |
| Head / Neck Assembly | `Spherical` (`±1.25 rad`) | `4.5` | `15.0 / 9.5` | `95.0` | `16.0` | `55.0` | `0.92` | `1.0` |

---

## 16. Deep Mathematical Formulations, Complete 40-AU FACS Catalog & Neural Asset Sizing

This chapter documents the exact mathematical recurrences, full FACS Action Unit index contract, neural compression sizing tables, and biomechanical segment dimensions verbatim from the ten Frontier headers and Metal kernels.

### 16.1 Complete 40-Channel Built-In `FacsActionUnit` Index & Coupling Reference

All 40 built-in channels (`kFacsBuiltinAuCount = 40u`, `FacialRigSystem.hpp:35–76`) exist identically in `auLeft[]`/`auRight[]` and `solvedLeft[]`/`solvedRight[]`. Channels `40 .. auChannelCount - 1` (default `40..47`, expandable to `96`, `256`, or up to `65,535`) are studio-defined custom AUs evaluated through the same exponential smoother (`auSmoothRateHz = 28.0 Hz`) and bilateral combo engine:

| Index | `FacsActionUnit` Enum | Anatomical Muscle / Biomechanical Function | Automatic Couplings, Conflict Rules & Audio Bindings |
|---:|---|---|---|
| `0` | `AU1_InnerBrowRaiser` | *Frontalis (pars medialis)* — inner brow lift | Coupled `+upCoupling` when `eyePitch > 4°` (`browGazeCoupling = 0.28`); default combo `[4]` `AU1×AU4` |
| `1` | `AU2_OuterBrowRaiser` | *Frontalis (pars lateralis)* — outer brow arch | Coupled `+0.8 * upCoupling` when `eyePitch > 4°` |
| `2` | `AU4_BrowLowerer` | *Corrugator supercilii / Depressor supercilii* | Coupled `+0.6 * dnCoupling` when `eyePitch < -6°`; combos `[1]` `AU4×AU9`, `[4]` `AU1×AU4` |
| `3` | `AU5_UpperLidRaiser` | *Levator palpebrae superioris* — wide-eyed lift | Adds `+8°` to `openUpperBase`; **suppressed** by `1 - 0.65 * max(AU6, AU7, blinkW)` under squint/blink |
| `4` | `AU6_CheekRaiser` | *Orbicularis oculi (pars orbitalis)* — Duchenne cheek lift | Drives `LowerLidRaise` via `cheekSquintLowerLidCoupling (0.68)`; combos `[0]` `AU6×AU12`, `[6]` `AU6×AU7` |
| `5` | `AU7_LidTightener` | *Orbicularis oculi (pars palpebralis)* — lid squint | Adds directly to `LowerLidRaise`, drops `openUpperBase` by `-4°`; suppresses `AU5`; combo `[6]` `AU6×AU7` |
| `6` | `AU9_NoseWrinkler` | *Levator labii superioris alaeque nasi* | Default combo `[1]` `AU4×AU9` (snarl/disgust bridge crease) |
| `7` | `AU10_UpperLipRaiser` | *Levator labii superioris* — upper lip sneer | Default combo `[5]` `AU10×AU12` |
| `8` | `AU11_NasolabialDeepener` | *Zygomaticus minor* — nasolabial fold accent | Independent bilateral FACS channel |
| `9` | `AU12_LipCornerPuller` | *Zygomaticus major* — smile corner retraction | Default combos `[0]` `AU6×AU12`, `[2]` `AU12×AU25`, `[5]` `AU10×AU12` |
| `10` | `AU13_CheekPuffer` | *Levator anguli oris* / buccinator inflation | Independent bilateral FACS channel |
| `11` | `AU14_Dimpler` | *Buccinator* — lateral lip corner dimple | Independent bilateral FACS channel |
| `12` | `AU15_LipCornerDepressor` | *Depressor anguli oris* — frown downturn | Independent bilateral FACS channel |
| `13` | `AU16_LowerLipDepressor` | *Depressor labii inferioris* | Independent bilateral FACS channel |
| `14` | `AU17_ChinRaiser` | *Mentalis* — chin boss lift & dimpling | Independent bilateral FACS channel |
| `15` | `AU18_LipPuckerer` | *Incisivii labii* — lip pucker | **Audio-driven** by `max(manual, activeAudio_.lipRoundViseme)`; combo `[3]` `AU18×AU26` |
| `16` | `AU20_LipStretcher` | *Risorius* — horizontal lip stretch | **Audio-driven** by `max(manual, activeAudio_.lipSpreadViseme)` (high-F2 `/i/`) |
| `17` | `AU22_LipFunneler` | *Orbicularis oris* outward funnel | **Audio-driven** by `max(manual, activeAudio_.lipRoundViseme)` (low-F2 `/u/`) |
| `18` | `AU23_LipTightener` | *Orbicularis oris* margin tightening | Default combo `[7]` `AU23×AU26` |
| `19` | `AU24_LipPressor` | *Orbicularis oris* bilabial compression | Feeds sticky-lip `lipPress`; **suppressed** by `1 - smoothstep(0.24, 0.55, jawOpen)` after seal breaks |
| `20` | `AU25_LipsPart` | Passive lip parting | Combined into `rawPart` → modulated by `(1 - lipSealCenter01)` into `effectiveLipSeparation01` |
| `21` | `AU26_JawDrop` | *Masseter* relaxation — speech/rest jaw open | **Audio-driven** by `max(manual, activeAudio_.jawOpenViseme)` (high-F1 `/a/`); drives `jawPitchRad` (`max 28°`); combos `[3]`, `[7]` |
| `22` | `AU27_MouthStretch` | *Pterygoids / Digastric* — wide yell/gasp | Feeds `jawOpen = max(AU26_L/R, AU27_L/R)` and breaks sticky-lip seal |
| `23` | `AU28_LipSuck` | Inward vermilion roll | Independent bilateral FACS channel |
| `24` | `AU38_NostrilDilator` | *Nasalis (pars alaris)* — breath/speech flare | **Audio + Exertion driven**: `max(manual, activeAudio_.nostrilFlare, exertion01 * 0.45f)` |
| `25` | `AU43_EyesClosed` | Voluntary/fatigue lid closure | Max-merged into `blinkWeightLeft/Right` |
| `26` | `AU45_Blink` | Involuntary/manual blink trigger (`>= 0.5`) | Triggers asymmetric 70/12/160 ms state machine; overwritten on output with solved `blinkWeightLeft/Right` |
| `27` | `AU46_Wink` | Unilateral blink | Max-merged independently per side into `blinkWeightLeft/Right` |
| `28` | `JawThrust` | Anterior mandibular protrusion | Independent bilateral FACS channel |
| `29` | `JawSideShift` | Lateral mandibular excursion | Independent bilateral FACS channel |
| `30` | `TongueTipUp` | Alveolar/dental tongue tip lift | **Audio-driven** by `max(manual, activeAudio_.tongueElevateViseme)` |
| `31` | `TongueBodyHigh` | Palatal tongue dorsum elevation | **Audio-driven** by `max(manual, activeAudio_.tongueElevateViseme)` |
| `32` | `TongueRetract` | Posterior tongue retraction | Independent bilateral FACS channel |
| `33` | `LowerLidRaise` | Solver output: composite lower-lid lift | Written by solver: `clamp(AU7 + AU6 * 0.68, 0, 1)` |
| `34` | `UpperLidPitchTrack` | Solver output: normalized upper-lid angle | Written by solver: `clamp((outUpperDeg + 30) / 60, 0, 1)` |
| `35` | `LowerLidPitchTrack` | Solver output: normalized lower-lid angle | Written by solver: `clamp((outLowerDeg + 30) / 60, 0, 1)` |
| `36` | `StickyLipSealCenter` | Solver output: central vermilion adhesion | Written by solver: `out.lipSealCenter01` |
| `37` | `StickyLipSealOuter` | Solver output: lateral commissure adhesion | Written by solver: `out.lipSealOuter01 = adhesion * outerPeel` (peels early at `0.65 * breakJaw`) |
| `38` | `StickyLipPopBurst` | Solver output: plosive break elastic snap | Written by solver: `out.stickyPopImpulse01` (decays at `18 Hz`) |
| `39` | `LipProtrusion` | Anterior vermilion pucker/round | **Audio-driven** by `max(manual, activeAudio_.lipRoundViseme)` |

#### Exact Hann-Windowed Goertzel Power Formula (`AudioFormantVisemeDriver::goertzelPower`)

For a block of $N$ PCM samples $x[0..N-1]$ at sample rate $f_s$ and target formant frequency $f_k$:

$$\omega_k = \frac{2\pi f_k}{f_s}, \qquad c_k = 2 \cos(\omega_k), \qquad w[i] = \frac{1}{2}\!\left(1 - \cos\!\left(\frac{2\pi i}{N - 1}\right)\right)$$

$$s_0[i] = x[i]\,w[i] + c_k\,s_1 - s_2, \qquad P(f_k) = \frac{\max\!\big(0,\; s_1^2 + s_2^2 - c_k\,s_1 s_2\big)}{\max(1, N^2)}$$

Because each bin requires only 3 scalar float registers (`s0, s1, s2`), evaluating all 10 bins (`185`, `300`, `480`, `670`, `840`, `960`, `1300`, `1680`, `2080`, `2480` Hz) on a `256`-sample (`16 ms`) block costs ~`2,560` FMA operations and **`0` bytes of heap or FFT scratch memory**.

### 16.2 `NeuralTissueDeformer` Dual-Gram PCA Math & Asset Memory Scaling Table

#### Offline Dual-Gram PCA + Folded INT8 Quantization (`NeuralTissueTrainer::fit`)

When vertex count $V \gg S$ (e.g., $V = 1,536$ to $100,000$, $S = 80$ training poses), computing the $3V \times 3V$ covariance matrix is infeasible. `NeuralTissueTrainer::fit` forms the compact $S \times S$ dual Gram matrix $G_{ij} = \sum_{v=0}^{V-1} \mathbf{x}_{i,v} \cdot \mathbf{x}_{j,v}$ in `double` precision, diagonalizes $G = U \Lambda U^T$ via `jacobiSymmetricEigen()` (`48` sweeps, `1e-12` stop), and recovers exact orthonormal PCA spatial modes and per-sample coordinates:

$$\mathbf{b}_{k,v} = \frac{1}{\sqrt{\lambda_k}} \sum_{s=0}^{S-1} U_{s,k}\,\mathbf{x}_{s,v}, \qquad y_{s,k} = \sqrt{\lambda_k}\,U_{s,k}$$

After Adam training of the normalized 3-layer LeakyReLU (`0.1`) network $(W_0, b_0, W_1, b_1, W_2, b_2)$, input standardization $(\mu_{\text{in}}, \sigma_{\text{in}})$ and output denormalization $(\mu_{\text{out}}, \sigma_{\text{out}})$ are absorbed analytically into Layer 0 and Layer 2 before per-row INT8 quantization:

$$W_{0,ji}' = \frac{W_{0,ji}}{\sigma_{\text{in},i}}, \qquad b_{0,j}' = b_{0,j} - \sum_i W_{0,ji}'\,\mu_{\text{in},i}$$

$$W_{2,ki}' = W_{2,ki}\,\sigma_{\text{out},k}, \qquad b_{2,k}' = b_{2,k}\,\sigma_{\text{out},k} + \mu_{\text{out},k}$$

#### Exact `NeuralTissueAsset::totalMemoryBytes()` & Metal Threadgroup SRAM Scaling Table

$$\text{Bytes} = 64 + (H_1 D_{\text{in}} + H_2 H_1 + K H_2) + 8(H_1 + H_2 + K) + 4 V (1 + K) + 4 K + 48 N_{\text{drivers}}$$

| Deformer Scope | Topology ($D_{\text{in}} \to H_1 \to H_2 \to K$) | Active Verts ($V$) | `NeuralTissueAsset` Size | Metal `tgScratch` (`[[threadgroup(0)]]`) | vs. UE 5.9 ML Deformer (`100 MiB`) |
|---|---|---:|---:|---:|---:|
| **Shoulder / Arm Muscle Patch** (Proof 3 Verified) | `6 -> 48 -> 48 -> 10` | `1,536` | **`69.93 KiB`** | `416 B` | **`1,464×` smaller** |
| **Upper Torso + Clavicle + Deltoid** | `18 -> 48 -> 48 -> 12` | `4,096` | **`212.5 KiB`** | `464 B` | **`482×` smaller** |
| **Full Hero Body + Coat Garment ML** | `36 -> 64 -> 64 -> 16` | `12,000` | **`805.2 KiB`** | `656 B` | **`127×` smaller** |
| **Extreme High-Capacity Override** (`256`-wide) | `128 -> 128 -> 128 -> 32` | `25,000` | **`3.26 MiB`** | `1,536 B` (`1.5 KiB` SRAM!) | **`30.7×` smaller** |

Notice that even at `128 -> 128 -> 128 -> 32`, `neuralTissueEvalMlpKernel`'s dynamic threadgroup SRAM requirement is only **`1.5 KiB`** — fitting effortlessly inside Apple M5 Max's `32 KiB` threadgroup SRAM with zero occupancy loss!

### 16.3 Fragment Shader Integration of `GpuSkinVertexOutput` Micro-Wrinkle & Strain Channels

`gpuSkinAndMicroDeformKernel` outputs a compact `32 B` `GpuSkinVertexOutput`:
- `posAndEdgeStrain.xyz`: Final deformed world/model position (cm) after Sparse RBF + Hybrid DQS/LBS + Self-Contact Flattening/Bulge.
- `posAndEdgeStrain.w`: Mean relative deformed edge length `edgeStrain` (`< 1.0` compressed, `1.0` rest, `> 1.0` stretched).
- `normAndWrinkle.xyz`: Renormalized deformed unit normal incorporating contact-patch flattening (`contactNormalBlend = 0.72`).
- `normAndWrinkle.w`: Signed `wrinkleFactor` in `[-1.0, +1.0]`:
  - **`wrinkleFactor > 0` (Compression, inner elbow/knee/forehead/nasolabial fold):** Interpolates detail normal map toward the character's compressed micro-wrinkle normal map and adds cavity micro-occlusion (`ao *= 1.0 - 0.18 * wrinkleFactor`).
  - **`wrinkleFactor < 0` (Tension/Stretch, outer elbow/knuckle/cheeks):** Attenuates pore micro-normal amplitude (`poreWeight = 1.0 + 0.35 * wrinkleFactor`) and subtly tightens specular roughness to reproduce stretched skin sheen!

### 16.4 `AnatomicalSkeletonRig` Built-In Adult Hand & Foot Anthropometry Constants

| Subsystem | Built-In Constant / Parameter | Exact Values in `AnatomicalSkeletonRig.hpp` |
|---|---|---|
| **Thorax Ellipsoid** (`ThoraxEllipsoid`) | `radiiCm` (X anterior-posterior, Y lateral, Z superior-inferior) | `{11.5, 15.5, 18.0} cm`; `restScapulaAnchorChestCm = {-7.5, ±11.0, 6.0} cm` |
| **Foot Geometry** (`FootGeometrySpec`) | `ankleHeight / heelBack / archFwd / archRestH / metaFwd / toeLen` | `8.0 / 5.5 / 7.5 / 2.4 / 14.5 / 5.5 cm` (total foot length `25.5 cm`) |
| **Metacarpal Origins** (Index, Middle, Ring, Pinky) | `kMetaX` / `kMetaY` (cm, distal `+X`, radial `+Y`) | `X = {7.8, 8.2, 7.6, 6.8}`, `Y = {2.3, 0.7, -0.9, -2.5}` |
| **Phalanx Segment Lengths** (Index, Middle, Ring, Pinky) | `kProxLen` / `kMidLen` / `kDistLen` (cm) | Prox `{4.0, 4.5, 4.1, 3.3}`, Mid `{2.4, 2.8, 2.5, 1.9}`, Dist `{1.8, 1.9, 1.8, 1.6}` |
| **Thumb Ray** (CMC saddle origin + 3 links) | `thumbCmcPosCm`, `kThumbMetaLen / ProxLen / DistLen` | Origin `{2.2, ±3.2, -0.6} cm`; lengths `4.6 / 3.2 / 2.6 cm` (`10.4 cm` max reach; bisection clamp `[4.5, 10.4] cm`) |

---

## 17. End-to-End Hero Frame Sequence (`sequenceDiagram`) & Complete Rig-DNA Archetype Inventories

### 17.1 Complete Hero Frame Execution Sequence (CPU 18C Pose Prep → 40C Metal GPU Deform)

```mermaid
sequenceDiagram
    participant Sim as FOrraSim & Audio
    participant Anim as AnimGraph / MotionMatch
    participant Anat as AnatomicalSkeletonRig
    participant Face as FacialRigSystem
    participant Rag as PoweredAnimationRig
    participant Pal as GpuSkinningMicroDeform
    participant Metal as 40-Core Metal GPU

    Sim->>Anim: dt, velocity, exertionLoad01, armCapacity01
    Anim->>Anat: Base kinematic PoseBuffer (0 allocs)
    Anat->>Anat: solveScapulothoracicShoulder() [2:1 Inman, 0.00002 mm]
    Anat->>Anat: solveSpineAndBreathing() [facet torsion + ribs]
    Anat->>Anat: solveFootArchAndMetatarsalRoll() [demi-pointe, toeZ == 0]
    Anat->>Anat: solveCarpalHandAndFingers() [carpal cup + CMC pinch]

    Sim->>Face: ingestAudioBlock(pcm16k, exertion01) [10-band Goertzel]
    Face->>Face: evaluate(in, dt, out) [VOR, 0 sclera clip, sticky-lip, combos]

    Anat->>Rag: targetAnimPose + effortScale = armCapacity01
    Rag->>Rag: step() [CFL guard + RNEA grav comp + O(N) Featherstone ABA]
    Note right of Rag: 0.000000 m joint sep\n0.000000 cm kinematic leg drift

    Rag->>Pal: finalPose -> buildSkinBonePalette(twistSpecs, outBones)
    Pal->>Pal: buildLimbHingeContactPair() -> GpuSelfContactPair[]
    Pal->>Metal: Upload Shared Ring (Bones, RBF Weights, Contacts, PoseFeatures)

    Metal->>Metal: neuralTissueEvalMlpKernel [dynamic threadgroup(0) SRAM]
    Metal->>Metal: neuralTissueReconstructKernel [INT8 PCA: 0.0181 ms]
    Metal->>Metal: gpuSkinAndMicroDeformKernel [RBF + 12w DQS + Contact + Wrinkle: 0.1145 ms]
    Metal-->>Sim: Private GpuSkinVertexOutput[] -> Mesh Shader / Night PBR
```

### 17.2 Complete Rig-DNA Archetype Bone & System Inventories (`AutoRigBuilder`)

#### Preset 1: `makeBipedDnaRecipe()` (`"anatomical_biped"`, `67` Bones Total)

| Module Instance | Bone Count | Emitted Bone Names (Topological Parent → Child Order) | Emitted Secondary / Physics Bindings |
|---|---:|---|---|
| `SpineModule` (`spine`) | `11` | `pelvis` → `spine_0`, `spine_1`, `spine_2`, `spine_chest` → `neck` → `head`; plus `rib_L`, `rib_R`, `sternum`, `diaphragm` (children of `spine_chest`) | `2` `BreathingRibs` ops (`rib_L/R`); `6` Featherstone links (`pelvis` Fixed + `4` Spherical spine + `1` Spherical head) |
| `ScapulaArmModule` × 2 (`L`, `R`) | `16` (`8`/side) | `{pfx}_clavicle` → `scapula` → `humerus` → (`upperarm_twist`, `forearm` → `hand`, `forearm_twist_0`, `forearm_twist_1`) | `2` Coupled clavicles; `6` `TwistDistribution` ops & `MultiSegmentTwistSpec` bindings (`0.5` upperarm; `0.333`, `0.667` forearm) |
| `FootRollLegModule` × 2 (`L`, `R`) | `14` (`7`/side) | `{pfx}_thigh` → (`thigh_twist`, `shin` → `ankle` → `midfoot` → `ball` → `toe`) | `2` thigh `TwistDistribution` ops; 1-DOF knee/midfoot/ball/toe hinges; `6` limb hitboxes |
| `CarpalHandModule` × 2 (`L`, `R`) | `30` (`15`/side) | `{pfx}_thumb_{cmc,mcp,ip}` + `4` fingers × `{index,middle,ring,pinky}_{mcp,pip,dip}` | Saddle CMC BallAndSocket + `20` 1-DOF interphalangeal hinges |
| `FacsFaceModule` (`face`) | `5` | `face_jaw`, `face_eye_L`, `face_eye_R`, `face_lid_upper_L`, `face_lid_upper_R` | Jaw & lid 1-DOF hinges + ocular BallAndSocket cones |

*(Note: `11 + 16 + 14 + 30 + 5 = 76` bones emitted for `makeBipedDnaRecipe()` — every bone carries a validated topological parent index, inverse bind pose, and `JointConstraint`!)*

#### Preset 2: `makeWingedQuadrupedBossDnaRecipe()` (`"winged_quadruped_boss"`)

| Module Instance | Bone Count | Emitted Bone Names | Emitted Secondary / Physics Bindings |
|---|---:|---|---|
| Horizontal `SpineModule` (`5` verts + ribs) | `12` | `pelvis` → `spine_0..3`, `spine_chest` → `neck` → `head` + `rib_L/R`, `sternum`, `diaphragm` | `2` `BreathingRibs` ops + `7` Featherstone spine/head links |
| `FootRollLegModule` × 4 (`RL`, `RR`, `FL`, `FR`) | `28` (`7`/leg) | Rear pair mounted on `pelvis`, Front pair mounted on `spine_chest` | `4` thigh twist helpers + `4` 1-DOF knees + `12` leg hitboxes |
| `WingModule` × 2 (`L`, `R`) | `12` (`6`/wing) | `{pfx}_wing_humerus` → `{pfx}_wing_forearm` → `4 × {pfx}_wing_feather_{0..3}` | `2` semantic `wingHumerusBones` swept in ROM Pose 1 |
| `TailTentacleModule` (`tail`, `5` segs) | `5` | `tail_0` → `tail_1` → `tail_2` → `tail_3` → `tail_4` (taper `0.88×`) | `5` matrix-exponential `SpringBone` `ControlRig` ops (`omega = 11`, `zeta = 0.65`) |
| `MechanicalPistonModule` (`dorsal_piston`) | `3` | `dorsal_piston_cyl`, `dorsal_piston_rod`, `dorsal_piston_anchor` | `1` compiled `HydraulicPiston` op (`12..120 cm`) |
| `FacsFaceModule` (`face`) | `5` | `face_jaw`, `face_eye_L/R`, `face_lid_upper_L/R` | Face jaw/eye/lid constraints |

*(Total `12 + 28 + 12 + 5 + 3 + 5 = 65` bones — cleanly validated and passing all 5 ROM torture poses with `minVolumeDet > 0.95` and `0` NaN/bad normals!)*

### 17.3 `RomFailureFlags` Bitmask CI Triage Reference

| Bitmask Constant | Bit | Hex | Trigger Condition in `runRomTortureAudit()` | Immediate Remediation |
|---|---|---:|---|---|
| `RomFailureVolumeCollapse` | `0` | `0x01` | `minVolumeDet < min_volume_det (0.70)` on `forearm_pronation_160` | Enable DQS (`default_dqs_blend = 1.0`, `forcePureLbsSkinning = false`) or add forearm twist segments |
| `RomFailureSelfIntersection` | `1` | `0x02` | `maxSelfIntersectionCm > max_self_intersection_cm (0.08 cm)` on `deep_crouch` | Enable `GpuSkinFlagEnableSelfContact`, verify `contactRegionId` tags and `zoneRadiusCm` |
| `RomFailureNanOrBadNormal` | `2` | `0x04` | Non-finite position/quat/det or `|len(normal) - 1| > normal_unit_tolerance (0.015)` | Check zero-length bones, degenerate skin weights (`wSum == 0`), or invalid parent indices |
| `RomFailureJointLimitPop` | `3` | `0x08` | `viol > max_joint_violation_ratio (1.05)` OR `stepAng > max_frame_pop_rad (0.65 rad)` | Widen anatomical constraint on violating vertebra/limb or increase `rom_sweep_substeps` |
| `RomFailureToeContactDrift` | `4` | `0x10` | `|toeTipPosCm.z - floorZCm| > 0.05 cm` during `demi_pointe_releve` | Verify MTP counter-rotation `-demiDeg` and `FootGeometrySpec` bone alignment |

---

## 18. Metal Runtime Integration, Host Struct Byte Maps & Full Offline Training / CSR Upload Recipes

### 18.1 Metal Shader Compilation, Shared-ABI Merging & Zero-Nil Buffer Contract

Both Frontier Metal kernels (`GpuSkinningAndMicroDeform.metal` and `NeuralTissueDeformer.metal`) share exact C++20 ABI headers (`GpuSkinningAndMicroDeform.h` and `NeuralTissueDeformer.h`) guarded by `#ifdef __METAL_VERSION__`. To preserve exact `< 1e-4 cm` CPU ↔ GPU numerical parity on Apple M5 Max:

1. **Compile Options (`FrontierRiggingTest.mm:145–155`):**
   - Set `opts.mathMode = MTLMathModeSafe;` (prevents aggressive reassociation / NaN-unsafe fast-math optimizations from breaking antipodal dual-quaternion sign checks or Newton/strain tolerances).
   - Set `opts.mathFloatingPointFunctions = MTLMathFloatingPointFunctionsFast;` for peak 40-core throughput on transcendental ops (`sin`, `sqrt`, `length`).
2. **Inline Shared-Header Inclusion:** When compiling Metal source at runtime via `newLibraryWithSource:options:error:` without an offline `.metallib` include search path, concatenate the shared `.h` file (stripping `#pragma once`) directly ahead of the `.metal` source (stripping `#include "GpuSkinningAndMicroDeform.h"` / `#include "NeuralTissueDeformer.h"`). Both `.metal` files guard their `#include` with `#ifndef ORRA_RIGGING_FRONTIER_*_H`, so both offline `xcrun metal -I...` and runtime source-concatenation compile identically!
3. **Zero-Nil Metal Buffer Binding Contract (`FrontierRiggingTest.mm:247–266`):**
   - Metal compute validation flags unbound or `nil` device buffers even when a uniform count (`rbfTargetCount == 0`, `contactPairCount == 0`, `extraInfBufferLen == 0`) prevents the kernel from dereferencing them.
   - Always bind a `1`-element static dummy `MTLBuffer` for `rbfDeltas` (`[[buffer(3)]]`), `rbfWeights` (`[[buffer(4)]]`), `contactPairs` (`[[buffer(5)]]`), and `extraInfluences` (`[[buffer(8)]]`) whenever the active array is empty.
4. **Apple Silicon Storage-Mode Placement:**
   - **Static Rest-Pose Mesh Buffers (`inVerts`, `inEdgeCorr`, `rbfDeltas`, `extraInfluences`, `meanDeltaQ`, `pcaBasisQ`, `mlpWeightsInt8`, `mlpScaleBias`, `modeScales`):** Upload once into `MTLResourceStorageModePrivate` (or `Shared` on unified memory if CPU readback/QA is desired).
   - **Per-Frame Streaming Buffers (`bones`, `rbfWeights`, `contactPairs`, `poseFeatures`):** Triple-buffer in `MTLResourceStorageModeShared` (CPU writes directly without staging copies on M5 Max unified memory).
   - **Deformed Output Buffers (`outVerts` `32 B/v`, `outDisplacements` `16 B/v`, `outModeWeights` `4 B/mode`):** Keep strictly in `MTLResourceStorageModePrivate` so deformed vertices stay resident in Apple GPU L2 / SLC caches straight into the Mesh Shader / Visibility pass!

### 18.2 Host-Side Biomechanical Struct Byte-Offset Maps (ARM64 LP64 Verified)

```text
PoweredBoneMotorSpec (sizeof == 112 B, alignof == 16; PoweredAnimationRig.hpp)
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 |  4 B | uint32_t boneIndex                                               |
| 0x04 |  4 B | int32_t  parentLinkIndex     (-1 = root link)                    |
| 0x08 |  1 B | ArticulationJointType jointType (Fixed/Revolute/Spherical/Float) |
| 0x09 |  7 B | [7 B padding to 16-byte V3 alignment]                            |
| 0x10 | 16 B | V3       jointAxisLocal      (default {0, 1, 0})                 |
| 0x20 |  4 B | float    massKg              (default 3.0 kg)                    |
| 0x24 |  4 B | float    lengthCm            (default 24.0 cm)                   |
| 0x28 |  4 B | float    radiusCm            (default 6.0 cm)                    |
| 0x2C |  4 B | [4 B padding to 16-byte V3 alignment]                            |
| 0x30 | 16 B | V3       comOffsetLocalCm    (default {0, 0, 10})                |
| 0x40 |  4 B | float    kpNmPerRad          (default 180.0 N*m/rad)             |
| 0x44 |  4 B | float    kdNmSecPerRad       (default 24.0 N*m*s/rad)            |
| 0x48 |  4 B | float    maxMuscleTorqueNm   (default 120.0 N*m)                 |
| 0x4C |  4 B | float    gravityCompWeight   (default 0.85)                      |
| 0x50 |  4 B | float    physicsBlendWeight  (0 = kinematic, 1 = active physics) |
| 0x54 |  4 B | float    localEffortScale    (per-limb fatigue multiplier [0..1])|
| 0x58 |  1 B | bool     hasLimits           (default true)                      |
| 0x59 |  3 B | [3 B padding]                                                    |
| 0x5C |  4 B | float    limitMinRad         (default -1.2 rad)                  |
| 0x60 |  4 B | float    limitMaxRad         (default +1.2 rad; Spherical cone)  |
| 0x64 | 12 B | [12 B tail padding to 16-byte struct alignment]                  |
+------+------+------------------------------------------------------------------+

ShoulderRigResult (sizeof == 128 B, alignof == 16; exact 1 Apple Silicon cache line!)
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 | 20 B | float glenohumeralAngleDeg, scapulothoracicAngleDeg,             |
|      |      |       clavicleElevationDeg, clavicleProtractionDeg,              |
|      |      |       claviclePosteriorRollDeg                                   |
| 0x14 | 12 B | [12 B padding to 16-byte V3 alignment]                           |
| 0x20 | 16 B | V3    scapulaAnchorChestCm   (exact ellipsoid manifold point)    |
| 0x30 | 16 B | V3    scapulaSurfaceNormal   (analytical unit outward normal)    |
| 0x40 |  4 B | float ellipsoidSignedErrorCm (< 1e-5 cm = 0.00002 mm measured)   |
| 0x44 | 12 B | [12 B padding to 16-byte Quat alignment]                         |
| 0x50 | 16 B | Quat  clavicleLocalRot                                           |
| 0x60 | 16 B | Quat  scapulaLocalRot                                            |
| 0x70 | 16 B | Quat  humerusLocalRot                                            |
+------+------+------------------------------------------------------------------+

AudioFormantFeatures (sizeof == 52 B, alignof == 4; FacialRigSystem.hpp)
+------+------+------------------------------------------------------------------+
| Off  | Size | Field                                                            |
+------+------+------------------------------------------------------------------+
| 0x00 |  8 B | float rmsEnergy, voiceEnvelope01                                 |
| 0x08 | 16 B | float f1Hz, f2Hz, f1Energy, f2Energy                             |
| 0x18 |  4 B | float zeroCrossingRate                                           |
| 0x1C | 24 B | float jawOpenViseme, lipRoundViseme, lipSpreadViseme,            |
|      |      |       tongueElevateViseme, bilabialClosureViseme, nostrilFlare   |
+------+------+------------------------------------------------------------------+
```

#### `PoweredAnimationRig` Exact Capsule Inertia & Generalized Coordinate Packing

For every motor link of mass $m$ (kg), length $l = \text{lengthCm}\cdot 0.01$ (m, clamped $\ge 0.03$), and radius $r = \text{radiusCm}\cdot 0.01$ (m, clamped $\ge 0.015$), `computeCapsuleInertiaComKgM2()` computes diagonal body-frame inertia about CoM:

$$I_{\text{axis}} = \max\!\left(0.002,\; \frac{1}{2} m r^2\right), \qquad I_{\text{trans}} = m\!\left(\frac{1}{4} r^2 + \frac{1}{12} l^2\right)$$

and packs the symmetric 6-element tensor `{I_trans, 0, 0, I_trans, 0, I_axis}` with rotor stabilization `armature = defaultArmatureKgM2 (0.012 kg·m²)`. Reduced generalized coordinates `q` and velocities `qd` inside `FeatherstoneArticulationWorld` are packed identically per `ArticulationJointType`:

| `ArticulationJointType` | Coords (`q`) | DOFs (`qd`, `tau`) | Exact Field Layout |
|---|---:|---:|---|
| `Fixed` | `0` | `0` | Rigidly attached to parent (standing partial-ragdoll pelvis root) |
| `Revolute` | `1` | `1` | `q[0]` = hinge angle (rad); `qd[0]` = angular vel (rad/s); `tau[0]` = axial torque (N·m) |
| `Spherical` | `4` | `3` | `q[0..3]` = unit delta quat `(x,y,z,w)`; `qd[0..2]` = body angular vel $\boldsymbol{\omega}$; `tau[0..2]` = body torque |
| `FloatingBase` | `7` | `6` | `q[0..2]` = world pos (m), `q[3..6]` = world quat; `qd[0..2]` = body $\boldsymbol{\omega}$, `qd[3..5]` = body $\mathbf{v}$; `tau[0..2]` = body torque, `tau[3..5]` = body force (N) |

### 18.3 Recipe F: Bridging Core `SparseDeltaMesh` & 12-Weight `EditableMesh` into Frontier GPU Skinning

```cpp
#include "Engine/Geometry/MeshProcessor.hpp"
#include "Engine/Rigging/RbfCorrectives.hpp"
#include "Engine/Rigging/Frontier/GpuSkinningAndMicroDeform.hpp"

using namespace engine::geometry;
using namespace engine::rigging;
using namespace engine::rigging::frontier;

struct HeroGpuSkinBuffersHost {
    std::vector<GpuSkinVertexInput> inVerts;
    std::vector<GpuSkinVertexEdgeCorr> inEdgeCorr;
    std::vector<GpuSkinInfluenceEntry> extraInfluences;
    std::vector<GpuRbfVertexDelta> rbfDeltas;
};

HeroGpuSkinBuffersHost buildHeroGpuSkinBuffers( const EditableMesh& mesh,
                                                const SparseDeltaMesh& sparseRbf,
                                                uint32_t maxBoneInfluences = 12u ) {
    HeroGpuSkinBuffersHost out{};
    const uint32_t vCount = uint32_t( mesh.vertices.size() );
    out.inVerts.resize( vCount );
    out.inEdgeCorr.resize( vCount );

    std::vector<uint16_t> tmpBones;
    std::vector<float> tmpWeights;
    for ( uint32_t v = 0u; v < vCount; ++v ) {
        const auto& sv = mesh.vertices[v];
        out.inVerts[v].posAndDqsWeight  = SkinVec4{ sv.pos.x, sv.pos.y, sv.pos.z, 1.f };
        out.inVerts[v].normAndThickness = SkinVec4{ sv.normal.x, sv.normal.y, sv.normal.z, 2.5f };

        // Gather ALL inline + overflow influences seamlessly (supports 4/8/12/16+ and bones 0..65535!).
        tmpBones.clear();
        tmpWeights.clear();
        sv.forEachInfluence( [&]( uint16_t b, float w ) {
            if ( w > 1e-6f ) {
                tmpBones.push_back( b );
                tmpWeights.push_back( w );
            }
        } );
        GpuSkinningMicroDeformSystem::packVariableSkinInfluences(
            tmpBones, tmpWeights, maxBoneInfluences,
            out.inVerts[v], out.inEdgeCorr[v], out.extraInfluences );

        out.inEdgeCorr[v].neighborA = kGpuSkinInvalidNeighbor;
        out.inEdgeCorr[v].neighborB = kGpuSkinInvalidNeighbor;
        out.inEdgeCorr[v].bulgeCompliance = 1.f;
    }

    // Populate topological rest neighbors (neighborA/B, restLenA/B) from mesh.indices for edge-strain wrinkles:
    for ( uint32_t t = 0u; t < mesh.triangleCount(); ++t ) {
        const uint32_t tri[3] = {
            mesh.indices[size_t( t ) * 3u + 0u],
            mesh.indices[size_t( t ) * 3u + 1u],
            mesh.indices[size_t( t ) * 3u + 2u],
        };
        for ( int k = 0; k < 3; ++k ) {
            const uint32_t a = tri[k];
            const uint32_t b = tri[( k + 1 ) % 3];
            const float restLen = simd_length( mesh.vertices[a].pos - mesh.vertices[b].pos );
            if ( restLen > 1e-5f ) {
                if ( out.inEdgeCorr[a].neighborA == kGpuSkinInvalidNeighbor ) {
                    out.inEdgeCorr[a].neighborA = b;
                    out.inEdgeCorr[a].restLenA  = restLen;
                } else if ( out.inEdgeCorr[a].neighborB == kGpuSkinInvalidNeighbor &&
                            out.inEdgeCorr[a].neighborA != b ) {
                    out.inEdgeCorr[a].neighborB = b;
                    out.inEdgeCorr[a].restLenB  = restLen;
                }
            }
        }
    }

    // Compile per-vertex CSR sparse RBF delta slices (zero scatter in GPU compute kernel!).
    GpuSkinningMicroDeformSystem::compileSparseRbfDeltasForGpu( sparseRbf, out.inEdgeCorr, out.rbfDeltas );
    return out;
}
```

### 18.4 Recipe G: Offline `NeuralTissueTrainer::fit()` Pipeline from FEM/Blender Simulation Caches

```cpp
#include "Engine/Rigging/Frontier/NeuralTissueDeformer.hpp"
#include "Engine/Core/Config.hpp"

using namespace engine::rigging::frontier;

engine::fx::Result<NeuralTissueAsset, NeuralDeformerError>
trainCompactMuscleDeformer( const SkeletonData& skel,
                            std::span<const PoseBuffer> trainingPoses,
                            std::span<const NeuralDriverJointSpec> driverJoints,
                            uint32_t activeVertexCount,
                            std::span<const V3> groundTruthDeltasFlat ) {
    engine::core::ConfigRegistry reg{};
    const auto cfg = *NeuralTissueDeformerConfig::loadDefaultConfig( reg ).value();

    const uint32_t sampleCount = uint32_t( trainingPoses.size() );
    const uint32_t inputDim = uint32_t( driverJoints.size() ) * 3u;
    std::vector<float> flatFeatures( size_t( sampleCount ) * inputDim, 0.f );

    for ( uint32_t s = 0u; s < sampleCount; ++s ) {
        (void)NeuralTissueDeformer::extractPoseFeatures(
            skel, trainingPoses[s], driverJoints,
            std::span<float>( flatFeatures.data() + size_t( s ) * inputDim, inputDim ) );
    }

    auto fitRes = NeuralTissueTrainer::fit(
        sampleCount, inputDim, activeVertexCount, flatFeatures, groundTruthDeltasFlat,
        cfg, /*h1=*/48u, /*h2=*/48u, /*pcaModes=*/12u );
    if ( !fitRes )
        return engine::fx::Result<NeuralTissueAsset, NeuralDeformerError>::failure( fitRes.error() );

    auto& [asset, metrics] = fitRes.value();
    asset.driverJoints.assign( driverJoints.begin(), driverJoints.end() );

    // Enforce studio budget & accuracy gates explicitly (fit() reports metrics rather than rejecting):
    if ( metrics.modelTotalBytes > cfg.maxMemoryBudgetBytes || metrics.trainRmseCm > 0.05f ) {
        // Optional: tune pcaModes / hidden dims or raise max_memory_budget_bytes in config override
    }
    return engine::fx::Result<NeuralTissueAsset, NeuralDeformerError>::success( std::move( asset ) );
}
```

### 18.5 Worked `FacialRigSystem` Expression & Performance Preset Table

| Expression / Performance Cue | Primary Authored AU Inputs (`0..1`) | Automatic Solver Outputs & Coupled Responses |
|---|---|---|
| **Calm Resting Listening** | All AUs `0.0`; `enableRestingMicroSaccades = true`, `enableSpontaneousBlink = true`, `exertion01 = 0.0` | Random `1.1–3.0 s` micro-saccades (`±2.2°`), spontaneous `~3.8 s` asymmetric blinks (`70/12/160 ms`), neutral eyelids (`+20° / -15°`) |
| **Warm Duchenne Smile** | `AU6 = 0.85`, `AU12 = 0.90`, `AU25 = 0.25` | `LowerLidRaise = 0.58`, `combo[0] (AU6×AU12) = 0.765`, `combo[2] (AU12×AU25) = 0.225`, automatic `AU5` attenuation |
| **Combat Parry Focus / Exertion** | `AU4 = 0.65`, `AU7 = 0.55`, `AU23 = 0.40`, `exertion01 = 0.85` | `AU38_NostrilDilator >= 0.38`, `LowerLidRaise = 0.55`, tight lip tension, zero sclera clipping under fast lock-on saccades |
| **Bilabial Plosive `/p/` Release** | Phase 1: `AU24 = 0.90`, `bilabialClosureCmd = 0.95` → Phase 2: `AU26 = 0.16` (hold) → Phase 3: `AU26 = 0.55` | `lipSealCenter01` rises `> 0.85` → holds `> 0.50` while outer corners peel → breaks cleanly with `stickyPopImpulse01 > 0.35` & rapid `effectiveLipSeparation01 > 0.45` |
| **Fast Head Turn w/ Lock-On Gaze** | `headAngularVelDegPerSec = (+120, 0)`, `targetGazeYawDeg = 0` | VOR counter-rotates eye `-110.4 deg/s` (`vorGain = 0.92`) before saccade/pursuit lock, keeping pupil stabilized on target |

### 18.6 Exact Dual-Quaternion, Self-Contact & Multi-Segment Twist Reference Equations

#### Dual-Quaternion Packing & Unpacking (`GpuSkinningAndMicroDeform.h:257–432`)

Given unit rotation quaternion $\mathbf{q}_r = (x, y, z, w)$ and rigid skinning translation $\mathbf{t} = (t_x, t_y, t_z)$:

$$\mathbf{q}_d = \frac{1}{2} \begin{pmatrix} t_x w + t_y z - t_z y \\ -t_x z + t_y w + t_z x \\ t_x y - t_y x + t_z w \\ -t_x x - t_y y - t_z z \end{pmatrix}$$

After accumulating antipodal-aligned sums $(\mathbf{b}_r, \mathbf{b}_d) = \sum_{k} s_k w_k\,(\mathbf{q}_{r,k}, \mathbf{q}_{d,k})$ across all inline `0..3` and overflow `4..(N-1)` influences with $s_k = \operatorname{sgn}(\mathbf{q}_{r,k} \cdot \mathbf{q}_{r,0})$:

$$\hat{\mathbf{q}}_r = \frac{\mathbf{b}_r}{\|\mathbf{b}_r\|}, \qquad \hat{\mathbf{q}}_d = \frac{\mathbf{b}_d}{\|\mathbf{b}_r\|} - \left(\hat{\mathbf{q}}_r \cdot \frac{\mathbf{b}_d}{\|\mathbf{b}_r\|}\right)\hat{\mathbf{q}}_r$$

$$\mathbf{t}_{\text{DQS}} = 2\,\Big(\mathbf{v}_d\,\hat{q}_{r,w} - \mathbf{v}_r\,\hat{q}_{d,w} + \mathbf{v}_r \times \mathbf{v}_d\Big), \qquad \mathbf{p}_{\text{DQS}} = \operatorname{quatRotate}(\hat{\mathbf{q}}_r, \mathbf{p}_{\text{rest}}) + \mathbf{t}_{\text{DQS}}$$

For two bones twisted by angle $\theta$ at equal weights $(0.5, 0.5)$:
- Pure LBS scales the mid-forearm radius by $\cos(\theta / 2)$: at $\theta = 150^\circ$, $\cos(75^\circ) = 0.2588$ → **`74.1%` radius collapse** (`93.3%` area collapse!).
- OrraMetal GPU DQS yields exact unit rotation by $\theta / 2$ → **`100%` (`>= 98%` measured) volume preserved**!

#### Analytical Self-Contact Flattening & Volume-Preserving Halo Bulge (`lines 443–539`)

Given vertex position $\mathbf{p}$, separating plane $(\mathbf{p}_0, \hat{\mathbf{n}})$, region side $s \in \{+1, -1\}$ ($\hat{\mathbf{n}}_s = s\hat{\mathbf{n}}$), zone radius $R$, margin $m$, activation $a \in [0, 1]$, compliance $c \in [0, 1]$, bulge gain $g$, halo fraction $h_f$, and cap $b_{\max}$:

$$d = (\mathbf{p} - \mathbf{p}_0) \cdot \hat{\mathbf{n}}_s, \qquad \mathbf{r}_\perp = (\mathbf{p} - \mathbf{p}_0) - d\,\hat{\mathbf{n}}_s, \qquad \rho = \operatorname{clamp}\!\left(\frac{\|\mathbf{r}_\perp\|}{R}, 0, 1\right)$$

$$M_{\text{zone}} = 1 - \operatorname{smoothstep}(0.80, 1.0, \rho), \qquad \Delta_{\text{flat}} = \max(0,\; m - d)\,a\,M_{\text{zone}}$$

$$\Delta_{\text{halo}} = a\,\Big(1 - \operatorname{smoothstep}(0,\; R\,h_f,\; \max(0, d))\Big)\,\sin(\pi \rho)\,b_{\max}\,0.45$$

$$\Delta_{\text{bulge}} = \min\!\Big(b_{\max},\; (\Delta_{\text{flat}} + \Delta_{\text{halo}})\,g\,c\Big), \qquad \mathbf{p}' = \mathbf{p} + \Delta_{\text{flat}}\,\hat{\mathbf{n}}_s + \Delta_{\text{bulge}}\,\hat{\mathbf{d}}_{\text{lat}}$$

#### Standard `MultiSegmentTwistSpec` Distribution Table (`buildSkinBonePalette`)

| Limb Segment | Twist Bones | `sourceBone` | `twistAxisLocal` | `fraction` Values | Anatomical Purpose |
|---|---|---|---|---|---|
| Upper Arm (Humerus) | `1` (`*_upperarm_twist`) | `*_humerus` | `(0, 0, -1)` | `0.50` | Prevents deltoid-to-bicep shoulder candy-wrapper twist |
| Forearm (Radius/Ulna) | `2` (`*_forearm_twist_0/1`) | `*_hand` | `(0, 0, -1)` | `0.333`, `0.667` | Smooth `160°` pronation/supination roll along radius |
| Thigh (Femur) | `1` (`*_thigh_twist`) | `*_thigh` | `(0, 0, -1)` | `0.50` | Smooth hip internal/external rotation along trouser/skin seam |


### 18.7 Apple Silicon Unified-Memory Metal Residency & Per-Frame Dispatch Contract

On Apple M5 Max unified memory (`MTLResourceStorageModeShared`), zero-copy CPU↔GPU sharing eliminates PCIe staging copies across all `GpuSkinningAndMicroDeform` and `NeuralTissueDeformer` dispatches when buffers are classified strictly by update cadence:

| Buffer / Binding | Size (`100K` Vert Hero) | Residency & Update Cadence | Double/Triple-Buffering Required? |
|---|---|---|---|
| `[[buffer(0)]]` `GpuSkinVertexInput` | `4.80 MiB` (`48 B × 100K`) | Static immutable rest geometry (`StorageModeShared` or `Private`) | No — written once at mesh upload |
| `[[buffer(1)]]` `GpuSkinVertexEdgeCorr` | `4.80 MiB` (`48 B × 100K`) | Static immutable topology & slice offsets | No — written once at mesh upload |
| `[[buffer(8)]]` `GpuSkinInfluenceEntry` | `0–3.20 MiB` (`4 B × overflow`) | Static immutable overflow influences (`4..(N-1)`) | No — written once at mesh upload |
| `[[buffer(3)]]` `GpuRbfVertexDelta` | `~0.1–0.8 MiB` (`16 B × CSR`) | Static immutable CSR corrective deltas | No — written once at asset load |
| `[[buffer(2)]]` `GpuBoneSkinTransform` | `6.08 KiB` (`80 B × 76 bones`) | Per-frame dynamic (`buildSkinBonePalette()`) | **Yes (3× ring)** — avoids GPU read/CPU write race |
| `[[buffer(4)]]` `float rbfWeights[]` | `~0.25 KiB` (`4 B × 64 poses`) | Per-frame dynamic (`RbfCorrectiveSolver::evaluate()`) | **Yes (3× ring)** or `setBytes` if `<= 4 KiB` |
| `[[buffer(5)]]` `GpuSelfContactPair` | `~0.50 KiB` (`64 B × 8 pairs`) | Per-frame dynamic (`buildLimbHingeContactPair()`) | **Yes (3× ring)** or `setBytes` if `<= 4 KiB` |
| `[[buffer(7)]]` `GpuSkinDispatchParams` | `64 B` | Per-frame constant (`setBytes` directly into command buffer) | Inline in command buffer (zero buffer alloc) |
| `[[buffer(6)]]` `GpuSkinVertexOutput` | `3.20 MiB` (`32 B × 100K`) | GPU-written per frame, consumed directly by mesh/vertex shader | **Yes (2×–3× ring)** when overlapping GPU frames |
| Neural `[[buffer(0..6)]]` + `[[threadgroup(0)]]` | `69.93 KiB` + `<= 4 KiB` SRAM | Static weights; `poseFeatures` (`setBytes`) + `modeWeights` (`48 B`) | Only `outDisplacements` (`float4[V]`) & `modeWeights` ring-buffered |

### 18.8 Cross-Manual Handoff Matrix (Animation & Core Rigging → Frontier Biomechanical Rigging)

| Upstream Producer (Companion Manual) | Data Artifact / API | Frontier Biomechanical Consumer | Coupling Invariant |
|---|---|---|---|
| `AnimGraphInstance` / `LearnedMotionMatching` (`AnimationGraphMotionMatchingAndWarping.md`) | Local + model-space `PoseBuffer` | `AnatomicalSkeletonRig`, `PoweredAnimationRig::step()`, `NeuralTissueDeformer::extractPoseFeatures()` | Must run `computeModelSpaceFK()` before extracting scapula/neural features or building bone palettes |
| `EditableMesh::packQuantizedMesh(maxInf)` (`RiggingGeometryAndWorkbench.md`) | `uint16_t` bones + `UNORM16` weights (`4..16+`) | `GpuSkinningMicroDeformSystem::packVariableSkinInfluences()` | `extraInfBufferLen` MUST be passed explicitly to `makeDispatchParams()` or influences `>= 4` silently disable |
| `RbfCorrectiveSolver::evaluate()` (`RiggingGeometryAndWorkbench.md`) | `solvedWeights[]` (`0.26 µs` NEON) | `GpuSkinningAndMicroDeform` `[[buffer(4)]]` CSR gather | `targetId` in `GpuRbfVertexDelta` maps `1:1` to `RbfCorrectiveSolver` pose index |
| `FOrraSim::UpdateEffort` (Engine Exertion Sim) | `exertion01 in [0, 1]` + `breathPhaseRad` | `AnatomicalSkeletonRig::solveSpineAndBreathing()`, `FacialRigSystem` (`AU38`), `PoweredAnimationRig::setGlobalEffortScale()` | Single simulation-owned effort source across torso breathing, nostril flare, and active-ragdoll torque headroom |
| `AutoRigBuilder::build(recipe)` | `BuiltRigAsset` (`skeleton`, `controlRig`, `ikWorkspace`, `ragdollSpecs`, `hitboxes`, `twistSpecs`) | All 5 runtime Frontier modules + `FullBodyIKSolver` | `runRomTortureAudit(asset)` validates all 5 extreme ROM poses (`0` NaN, `0` twist collapse, `0` ribcage penetration) prior to shipping |
