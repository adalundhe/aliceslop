# OrraMetal Anatomical Wireframe Studio, Animation Modeling Graph & Character Workbench Reference Manual

> **Scope:** Authoritative AAA studio engineering reference for all 5 source files in `OrraMetal/Engine/Tools/` (`namespace engine::tools::modeling` and `namespace engine::tools`), all 3 mirrored strict JSON schemas in `OrraMetal/Engine/Config/Tools/*_config.json`, all curated subsystem/pack/catalog presets touching Tools & Animation Modeling, and the Apple Silicon Metal GPU + CPU verification suite `OrraMetal/tests/FrontierAnimationModelingTest.mm`:
> - **`AnatomicalWireframeStudio.h` / `.hpp` / `.metal`** (`162` / `1,579` / `282` lines) — 40-core Apple Silicon TBDR analytical SDF wireframe, silhouette & motion-arc rasterizer (`32 B` `WireframePrimitiveGpu`, `208 B` `WireframeViewUniforms`, `MTLStorageModePrivate` lossless compressed color target + `MTLStorageModeMemoryless` `Depth16Unorm` = `0 B` depth VRAM), 6 independent anatomical layers, 7 synchronized camera views (`OrthoSide`, `OrthoFront`, `ThreeQuarter`, `OrthoOppositeSide`, `OrthoRear`, `OrthoTop`, `SilhouetteOnly`), `Tracking` vs. `FixedWorld` follow modes, 1-/4-/6-pane synchronized contact sheets, Andrew's monotone-chain 2D convex support hull, and zero steady-state heap allocations.
> - **`AnimationModelingGraph.hpp`** (`2,304` lines) — Immutable IEEE 802.3 CRC32-signed `ApprovedPoseVault`, non-destructive `ModelingTrack` & `ModelingClip` (Kochanek-Bartels TCB cubic Hermite positions + Shoemake Squad cubic quaternions + reversible timing-snap / arc-exaggeration / volume-preserving smear-stretch / muscle-pop modifiers preserving exact approved endpoints), automated **7-detector biomechanical defect auditor** (`FootSlide`, `RootHeightPop`, `HingedLumbarWaist`, `LimbOverstretch`, `JointRangeViolation`, `LoopSeamJump`, `MirroredRoboticTiming`) with `0` hot-path allocations, and native **cold-offline portable review bundle exporter** (self-contained HTML5 interactive `<canvas>` studio with `0` external `http://`/`https://` URLs + numbered dual-row Ortho Side / 3/4 SVG pose contact sheet).
> - **`CharacterWorkbench.hpp`** (`684` lines) — Lightweight in-engine `DebugDraw` diagnostic overlay studio (`0` allocs on hot `emitOverlays`), 7 blocking camera presets + synchronized `2×2` `MultiAngleQuadView`, anatomical cm & head-unit proportion rulers, joint-limit violation heatmap, arbitrary-influence overflow-aware skin-weight heatmap, fitted hitbox collider & RGB socket gizmos, CoM plumb-line + `SupportPolygon`, and isolated `PoseBook` with portable JSON/CSV frame comparison strip exporters.
>
> **Mirror Path:** `OrraMetal/Engine/Docs/Tools/AnatomicalWireframeAndAnimationModeling.md` mirrors `OrraMetal/Engine/Tools/`.
> **Companion Manuals:** [MusculotendonPhysiologyAndGpuTissue.md](../Biomechanics/MusculotendonPhysiologyAndGpuTissue.md) (`MusculotendonRig`, `PhysiologyExertionSystem`, `GpuMuscleFasciaSkin`) · [RiggingGeometryAndWorkbench.md](../Rigging/RiggingGeometryAndWorkbench.md) (`FullBodyIK`, `ControlRig`, `RbfCorrectives`, `Retargeter`, `MeshProcessor`, `ColliderFitter`) · [AnimationGraphMotionMatchingAndWarping.md](../Animation/AnimationGraphMotionMatchingAndWarping.md) (`AnimationRuntime`, `AnimGraphCompiler`, `LearnedMotionMatching`, `LocomotionWarping`) · [ConfigAndOverrideManual.md](../Core/ConfigAndOverrideManual.md) (`ConfigRegistry`, `ORRA_CONFIG_OVERRIDES`, `PresetLibrary`).
>
> **Build & Composition Contract:** C++20 (`-std=c++20 -O3 -Wall -Wextra -Werror`) and Metal 3.1 (`MTLMathModeSafe`, `-Werror`). Strictly opt-in composable (**`0` runtime cost when unattached**), **zero arbitrary engine hard caps** (`max_primitive_capacity = 0`, `max_approved_poses = 0`, `max_tracks = 0`, `max_keys_per_track = 0`, `max_bones = 0`, `max_evaluated_frames = 0`, `max_defects_reported = 0`, `max_pose_book_entries = 0` all unlock unbounded dynamic scaling), and **`0` steady-state heap allocations** across `AnatomicalWireframeStudio::beginFrame()/emit*/finalizePrimitives()`, `ModelingTrack::evaluateAtTime()`, `auditMotionClipInto()`, and `CharacterWorkbench::emitOverlays()`.
>
> **Apple M5 Max Architectural Footprint, On-Disk Artifacts & Verification Gate Targets (40-Core Metal GPU, 18-Core CPU):**
> - **GPU Wireframe Primitive & Target Footprint:** **`32 B/prim`** exact (`512.0 KiB` for `16,384` primitives), **`0 B` VRAM** for `MTLStorageModeMemoryless` `Depth16Unorm`, **`~7.91 MiB`** raw (`~8.5 MiB` total incl. `primBuffer_`) @ `1920×1080` (**`~25×–26×` less VRAM** than UE 5.9 ControlRig viewport's conservative `220 MiB` baseline; test hard gate `>= 10.0×`, preset budget `< 14 MiB`).
> - **Metal GPU Latency Gates (`FrontierAnimationModelingTest.mm`):** `1080p` `OrthoSide` full multi-layer wireframe **`< 0.15 ms` p50**; `1080p` pure line-free `SilhouetteOnly` **`< 0.15 ms` p50** (`0` chromatic bleed pixels); `1080p` synchronized `SixPane3x2` contact sheet rendered in a single Metal render pass with zero extra command-buffer overhead.
> - **CPU Modeling Graph & Defect Audit Gates:** TCB + Shoemake Squad `evaluateAtTime()` **`< 5.0 µs` p50** with **`0` steady-state allocs**; `auditMotionClipInto()` **`0` hot allocs**, `0` false positives on clean cycles, and **`7/7` exact kind + frame-index detection** on injected defects.
> - **Verified On-Disk Cold-Offline Artifacts (`Saved/OrraMetal/`):** `FrontierOfflineWireframeReview.html` (**`43,232 B`**, `0` external URLs, `0` `NaN`/`Infinity`), `FrontierPoseContactSheet.svg` (**`63,714 B`**, dual-row `Ortho Side` + `3/4` numbered `#1..#6`), and compiled `AnatomicalWireframeStudio.metallib` (**`23,645 B`**).

---

## Table of Contents

1. [Tooling Architecture, Philosophy & Selection Trees](#1-tooling-architecture-philosophy--selection-trees)
2. [`AnatomicalWireframeStudio`: 40-Core Metal Analytical SDF Rasterizer & Synchronized Multi-Angle Studio](#2-anatomicalwireframestudio-40-core-metal-analytical-sdf-rasterizer--synchronized-multi-angle-studio)
3. [`AnimationModelingGraph`: CRC32 `ApprovedPoseVault`, TCB/Squad Splines, Reversible Stylization & 7 Defect Detectors](#3-animationmodelinggraph-crc32-approvedposevault-tcbsquad-splines-reversible-stylization--7-defect-detectors)
4. [`CharacterWorkbench`: In-Engine `DebugDraw` Diagnostic Overlay Studio & Isolated `PoseBook`](#4-characterworkbench-in-engine-debugdraw-diagnostic-overlay-studio--isolated-posebook)
5. [Exact Byte-Offset Struct & GPU Buffer Layout Atlas (ARM64 LP64 ↔ Metal 3.1)](#5-exact-byte-offset-struct--gpu-buffer-layout-atlas-arm64-lp64--metal-31)
6. [System Ownership, Class & Configuration Relationships (`classDiagram` & `erDiagram`)](#6-system-ownership-class--configuration-relationships-classdiagram--erdiagram)
7. [Complete Annotated Configuration Reference (All 87 Keys Across 3 Mirrored Schemas & Presets)](#7-complete-annotated-configuration-reference-all-87-keys-across-3-mirrored-schemas--presets)
8. [Complete C++20 & Metal Shader API Reference Catalog](#8-complete-c20--metal-shader-api-reference-catalog)
9. [Compilable End-to-End C++20 & Objective-C++/Metal Production Recipes](#9-compilable-end-to-end-c20--objective-cmetal-production-recipes)
10. [Automated Verification Matrix (`tests/FrontierAnimationModelingTest.mm`), Invariants & Troubleshooting Runbook](#10-automated-verification-matrix-testsfrontieranimationmodelingtestmm-invariants--troubleshooting-runbook)
11. [Complete 28-Preset Catalog Reference & Detailed Offline Artifact Schemas](#11-complete-28-preset-catalog-reference--detailed-offline-artifact-schemas)
12. [Deep Shader & Mathematical Reference: Instanced SDF Expansion, Convex Support Hull & Biomechanics Integration](#12-deep-shader--mathematical-reference-instanced-sdf-expansion-convex-support-hull--biomechanics-integration)
13. [Extended Host Descriptor Layouts, Complete Enum Reference & Cross-Subsystem Composition Recipe](#13-extended-host-descriptor-layouts-complete-enum-reference--cross-subsystem-composition-recipe)
14. [End-to-End CI Blocking Gate Recipe, Wireframe Keyboard/Pointer Reference & Production Checklist](#14-end-to-end-ci-blocking-gate-recipe-wireframe-keyboardpointer-reference--production-checklist)

---

## 1. Tooling Architecture, Philosophy & Selection Trees

Reviewing character movement *only* on a fully dressed, lit, motion-blurred mesh hides catastrophic mechanical flaws—knee-led travel, planted foot skating, hinged lumbar bending, limb overstretch, robotic mirrored arm/leg timing, and collapsing silhouettes—until weeks of cloth, hair, and shader polish are already sunk. Conversely, heavyweight DCC or Unreal ControlRig viewports consume `220+ MiB` of VRAM, bind animators to a live workstation, and allow experimental transition tweaks to silently overwrite approved key poses.

OrraMetal solves every stage of animation blocking, biomechanical auditing, and remote asynchronous review with **three tightly focused, zero-overhead opt-in modules**:
1. **`AnatomicalWireframeStudio` (`engine::tools::modeling`):** Dedicated 40-core Metal analytical SDF rasterizer rendering crisp `32 B` primitives across 6 toggleable anatomical layers, 7 orthographic/3/4/silhouette cameras, and synchronized 4-/6-pane contact sheets inside `~8.5 MiB` total VRAM (`0 B` depth VRAM via Apple Silicon `MTLStorageModeMemoryless`).
2. **`AnimationModelingGraph` (`engine::tools::modeling`):** Non-destructive animation blocking graph anchored by an **immutable CRC32-signed `ApprovedPoseVault`**, $C^1$-smooth TCB + Shoemake Squad spline evaluation (`< 5 µs`, `0` allocs), **100% reversible stylization modifiers** whose influence vanishes identically at approved endpoints, **7 automated biomechanical defect detectors**, and a **cold-offline exporter** emitting portable HTML5 interactive studios and numbered SVG contact sheets that open on any phone, tablet, or laptop with zero network access.
3. **`CharacterWorkbench` (`engine::tools`):** Zero-alloc `DebugDraw` overlay emitter for in-viewport live rigging audits (head-unit proportion rulers, joint-limit heatmaps, overflow-aware `4/8/12/16+`-weight skin heatmaps, fitted hitboxes, RGB sockets, CoM balance) paired with an isolated `PoseBook` JSON/CSV strip exporter.

### 1.1 Tools Subsystem Inventory

| Module | Live Files (`Engine/Tools/`) | Namespace | Mirrored Config & Registry Key | Steady-State Heap Allocs | Exact Memory & M5 Max Gate |
|---|---|---|---|---|---|
| **Anatomical Wireframe Studio** | `AnatomicalWireframeStudio.h` (`162` L), `.hpp` (`1,579` L), `.metal` (`282` L) | `engine::tools::modeling` | `Tools/anatomical_wireframe_studio_config.json` (`"Tools/AnatomicalWireframeStudio"`) | **`0`** in `beginFrame()`, `emit*()`, `finalizePrimitives()` | `32 B/prim` (`0.50 MiB` @ `16K`), `0 B` Memoryless depth, `~8.5 MiB` @ 1080p (**`~25× < UE 5.9`**); **`< 0.15 ms` p50** gate |
| **Animation Modeling Graph & Auditor** | `AnimationModelingGraph.hpp` (`2,304` L) | `engine::tools::modeling` | `Tools/animation_modeling_graph_config.json` (`"Tools/AnimationModelingGraph"`) | **`0`** in `evaluateAtTime()`, `auditMotionClipInto()` | `184 B` `MotionDefect`; **`< 5.0 µs` p50** TCB/Squad eval; `7/7` defects caught; `43 KiB` HTML5 + `64 KiB` SVG offline bundles |
| **Character Workbench** | `CharacterWorkbench.hpp` (`684` L) | `engine::tools` | `Tools/character_workbench_config.json` (`"Tools/CharacterWorkbench"`) | **`0`** in `emitOverlays()`, `makeCameraPreset()`, `makeMultiAngleQuadView()` | `224 B` `WorkbenchCamera`; overflow-aware skin heatmap (`65,535` bones); isolated `PoseBook` JSON/CSV |

### 1.2 End-to-End Blocking, Auditing, 40-Core Metal Rendering & Cold-Offline Export Pipeline

```mermaid
flowchart LR
    REF["Approved Reference Poses\n(PoseBuffer / Rig Snapshots)"] --> VAULT["ApprovedPoseVault\n(Immutable IEEE 802.3 CRC32;\nNo Mutable Accessor!)"]
    VAULT -->|"addApprovedAnchor()\n(Deep Copy + CRC Check)"| TRACK["ModelingTrack / ModelingClip\n(TCB Hermite Pos + Shoemake Squad Quat +\nEditable Breakdowns + Reversible Stylization)"]
    EDIT["Artist Breakdown Edits &\nStylizationModifier Sliders\n(Snap / Arc / Smear / Pop)"] -->|"editBreakdownBone()\nRejects Approved Anchors!"| TRACK

    TRACK -->|"evaluateAtTime() (< 5 us, 0 alloc)"| LIVE["Live PoseBuffer +\nMuscle Activations[]"]
    TRACK -->|"bakeSampledClip() (60/120 Hz)"| CLIP["SampledMotionClip"]

    CLIP --> AUDIT["7-Detector Biomechanical Auditor\nauditMotionClipInto() (0 hot allocs)\n(FootSlide, RootPop, HingedWaist,\nOverstretch, JointROM, LoopSeam, Mirror)"]

    LIVE --> STUDIO["AnatomicalWireframeStudio\n(6 Layers -> 32 B WireframePrimitiveGpu[])"]
    LIVE --> WB["CharacterWorkbench\n(DebugDraw Overlays, Skin/Joint Heatmaps,\nHitboxes, Sockets, PoseBook CSV/JSON)"]
    STUDIO --> METAL["MetalWireframeStudioRenderer\n(40C TBDR: 6-Vert Instanced SDF Quads,\nPrivate RGBA8 + Memoryless Depth16)"]

    CLIP --> EXPORT["Cold-Offline Portable Exporter\n(Zero External URLs / Zero CDN!)"]
    VAULT --> EXPORT
    AUDIT --> EXPORT
    EXPORT --> HTML["Interactive HTML5 Studio\n(43 KiB: Multi-Pane Canvas, Orbit,\n0.1x-2x Scrub, Layer Toggles, Defects)"]
    EXPORT --> SVG["Numbered Pose Contact Sheet SVG\n(64 KiB: Dual-Row Ortho Side + 3/4,\nAnticipation->Recovery + Defect Badges)"]
```

### 1.3 Decision Tree: Choosing Inspection Tool, Camera View, Preset & Defect Triage Flow

```mermaid
flowchart TD
    START["Character Rigging / Animation Blocking Task"] --> QGOAL{"Primary Engineering or Artist Goal?"}

    QGOAL -- "Inspect skin weights (4/8/12/16+),\njoint limits, hitboxes, sockets\ninside live engine viewport" --> USE_WB["Use CharacterWorkbench::emitOverlays()\n+ DebugDraw\n(Zero allocs; overflow skin heatmap,\n8-head ruler, isolated PoseBook)"]

    QGOAL -- "Review movement mechanics,\nsilhouette clarity, muscle activation,\nGRF balance & spacing arcs" --> USE_STU["Use AnatomicalWireframeStudio +\nMetalWireframeStudioRenderer\n(6 toggleable layers, 32 B SDF prims,\n< 0.15 ms @ 1080p)"]

    USE_STU --> QVIEW{"Which Blocking Defect Are You Hunting?"}
    QVIEW -- "Stride length, pelvic dip,\nknee-led travel, foot slide" --> V_SIDE["StudioViewKind::OrthoSide\n+ CameraFollowMode::FixedWorld\n+ Layer 4 (Contacts) + Layer 5 (Arcs)"]
    QVIEW -- "Readability & gesture clarity\nwithout line clutter" --> V_SIL["StudioViewKind::SilhouetteOnly\n(Pure monochrome line-free pass,\n0 chromatic bleed pixels)"]
    QVIEW -- "Full 3D spatial audit across\nall angles on identical frame" --> V_SIX["ContactSheetLayout::SixPane3x2\n(Side, Front, 3/4, Rear, Top, Silhouette\nin 1 single Metal render pass!)"]

    QGOAL -- "Author transitions without risking\napproved baselines + CI defect gate" --> USE_G["Use ApprovedPoseVault + ModelingClip\n+ auditMotionClipInto()"]
    USE_G --> QSTYLE{"Realism or Stylized Pass?"}
    QSTYLE -- "Classical / Grounded Realism" --> P_REAL["Preset: BalletBlocking_StrictRealism\n(0.25 cm foot slide, 0.55 waist share,\n0.5 deg ROM tol, 0 stylization)"]
    QSTYLE -- "Stylized Action / Smear Frames" --> P_STY["Preset: StylizedAction_SmearAndArcs\n(Snap=0.45, Arc=0.35, Smear=0.28,\nPop=0.55; revert to 0 = bit-exact realism)"]

    P_REAL --> QSHARE{"Review Away From Dev Machine?"}
    P_STY --> QSHARE
    QSHARE -- "Yes (Offline Phone / Tablet / Laptop)" --> EXP["exportOfflineReviewHtml() +\nexportContactSheetSvg()\n(0 http/https URLs, clickable defect jump)"]
```

### 1.4 Animation Blocking, Review, Approval & Vault Lifecycle (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> ProportionCheck: "Start from SkeletonData + VolumetricCapsuleSpec[]"

    ProportionCheck --> KeyPoseBlocking: "Verify True Side Ortho + 8-Head Ruler\n(AnatomicalWireframeStudio / CharacterWorkbench)"
    KeyPoseBlocking --> ApprovedInVault: "ApprovedPoseVault::approvePose()\n(Finite check + Unit Quat + IEEE 802.3 CRC32)"

    ApprovedInVault --> TransitionDraft: "ModelingTrack::addApprovedAnchor()\n(Deep copy; ApprovedPoseImmutable guards anchors)"
    TransitionDraft --> BreakdownEdit: "addKeyframe() / editBreakdownBone()\n(TCB Hermite + Squad + Optional Stylization)"

    BreakdownEdit --> AutomatedAudit: "bakeSampledClip() -> auditMotionClipInto()\n(All 7 Biomechanical Defect Detectors)"

    AutomatedAudit --> DefectTriage: "report.defects.size() > 0\n(Exact kind, frameIndex, boneIndex, measured vs limit)"
    DefectTriage --> BreakdownEdit: "Fix slide / pop / waist hinge / ROM / seam / mirror\n(Approved anchors remain CRC32-bit-identical!)"

    AutomatedAudit --> OfflineReviewBundle: "report.isClean() == true (0 defects)"
    OfflineReviewBundle --> VisualApproval: "exportOfflineReviewHtml() +\nexportContactSheetSvg() (Ortho Side + 3/4 + Silhouette)"

    VisualApproval --> BreakdownEdit: "Director requests timing/arc/silhouette revision"
    VisualApproval --> VaultPromoted: "Transition approved -> promote new keys\nto ApprovedPoseVault & proceed to dressed verify"
    VaultPromoted --> [*]
```

### 1.5 Verified Analytical VRAM Efficiency & M5 Max Latency Budget Scorecard

> **Measurement Provenance Note:** VRAM footprints below are computed directly from the `static_assert`-verified `32 B` `WireframePrimitiveGpu` buffer (`16,384 × 32 B = 0.50 MiB`), `1920×1080` `RGBA8Unorm` (`7.91 MiB` raw private target), and `0 B` `MTLStorageModeMemoryless` `Depth16Unorm` target (`~8.41–8.50 MiB` total vs. `220 MiB` conservative UE 5.9 ControlRig viewport baseline in `FrontierAnimationModelingTest.mm`). Latency bars reflect the **hard verification gates enforced in `OrraMetal/tests/FrontierAnimationModelingTest.mm`**.

```mermaid
xychart-beta
    title "Animation Blocking Studio GPU VRAM: OrraMetal vs UE 5.9 ControlRig Viewport (MiB, Lower is Better)"
    x-axis ["UE 5.9 ControlRig Viewport (Baseline)", "OrraMetal Preset Ceiling", "OrraMetal 1080p Full Studio (Private+Memless)", "OrraMetal 16K Primitive Buffer Only"]
    y-axis "GPU VRAM (MiB)" 0 --> 230
    bar [220.0, 14.0, 8.41, 0.50]
```

```mermaid
xychart-beta
    title "Apple M5 Max Verification Latency Gates for Wireframe Studio & Modeling Graph (Milliseconds, Lower is Better)"
    x-axis ["TCB/Squad Graph Eval (0.005 ms)", "1080p Pure Silhouette Gate", "1080p Full Multi-Layer Wireframe Gate"]
    y-axis "Latency Gate (ms)" 0 --> 0.18
    bar [0.005, 0.150, 0.150]
```

---

## 2. `AnatomicalWireframeStudio`: 40-Core Metal Analytical SDF Rasterizer & Synchronized Multi-Angle Studio

**Files:**
- `OrraMetal/Engine/Tools/AnatomicalWireframeStudio.h` (`162` lines — shared C++20 ↔ Metal 3.1 ABI)
- `OrraMetal/Engine/Tools/AnatomicalWireframeStudio.hpp` (`1,579` lines — CPU primitive compiler, camera/panel planner & Objective-C++ `MetalWireframeStudioRenderer`)
- `OrraMetal/Engine/Tools/AnatomicalWireframeStudio.metal` (`282` lines — TBDR instanced analytical SDF vertex & split fragment shaders)
- `OrraMetal/Engine/Config/Tools/anatomical_wireframe_studio_config.json` (Registry key: `"Tools/AnatomicalWireframeStudio"`)

### 2.1 Six Independent Anatomical Inspection Layers & Color-Blind-Ready Palette

Every emitted `WireframePrimitiveGpu` tags its layer (`0..5`) in bits `[0..2]` of `layerAndFlags` and its anatomical side (`Center`, `Left`, `Right`, `Neutral`) in bits `[3..4]`. Toggling any layer at runtime (`setLayerMask` / `setLayerEnabled`) requires **zero primitive re-emission**—the Metal vertex shader culls masked instances to a degenerate off-screen triangle in 1 clock cycle!

| Layer Index | Layer Bit Constant | Default Mask (`31` = `0x1F`) | Emitter Method | Visual Contents |
|---:|---|---|---|---|
| `0` | `kLayerBitSkeletalLandmarks` (`1 << 0`) | Enabled | `emitGroundGrid()`, `emitSkeletalLandmarks()` | Ground scale grid & sagittal baseline, bone segments, joint spheres, local RGB orthonormal axes (`X` red / `Y` green / `Z` blue), vertebral spinous cross-ticks, pelvic ring ellipse, 3-band thoracic ribcage ellipses, triangular dorsal scapulae |
| `1` | `kLayerBitMuscleAndTendonFibers` (`1 << 1`) | Enabled | `emitMuscleAndTendonFibers()` | Direct or wrapped (via-bone) muscle lines of pull split into bright origin/insertion tendon segments (`palette_tendon_rgba`) and activation+strain heatmap belly (`slate-indigo -> crimson -> hot gold`, radius inflated up to `1.45×` by activation) |
| `2` | `kLayerBitVolumetricAnatomicalCage` (`1 << 2`) | Enabled | `emitVolumetricCage()` | Proportionate depth-buffered volumetric body capsules (`kPrimVolumetricCapsule` + `kPrimFlagSilhouette`) plus wireframe anatomical cross-section hoops (`capsule_stations` × `capsule_ring_segments`) exposing limb twist & volume |
| `3` | `kLayerBitContactsAndSupport` (`1 << 3`) | Enabled | `emitContactsAndSupport()` | Foreshortened elliptical ground contact discs (`kPrimContactDisc`), gold GRF force arrows (`grf_arrow_scale_cm_per_n`), Andrew's monotone-chain 2D convex support polygon projected onto `floor_z_cm`, and green/red CoM sphere + vertical plumb-line |
| `4` | `kLayerBitMotionArcsAndSpacing` (`1 << 4`) | Enabled | `emitMotionArcsAndSpacing()` | 3D trajectory ribbons (`kPrimMotionArcRibbon`) for key landmarks (pelvis, head, hands, feet) with perpendicular white per-frame spacing tick marks (`kPrimFlagSpacingTick`) exposing ease-in/ease-out and velocity pops |
| `5` | `kLayerBitSilhouetteMask` (`1 << 5`) | Off (`0x1F`; exclusive on `SilhouetteOnly`) | Automatic on `kPrimFlagSilhouette` primitives | Pure line-free monochrome high-contrast solid silhouette pass (`palette_silhouette_fg_rgba` on `palette_silhouette_bg_rgba`), strictly suppressing bones, grids, arcs, and axes (`0` chromatic bleed pixels!) |

**Default High-Contrast Anatomical Side Palette (Fully Overridable for Colorblind Accessibility):**
- **Center / Spine (`kSideTagCenter`):** Warm Gold `(255, 198, 88, 255)`
- **Left Limbs (`kSideTagLeft`):** Bright Cyan-Teal `(52, 238, 210, 255)`
- **Right Limbs (`kSideTagRight`):** Vivid Coral-Orange `(252, 112, 58, 255)`
- **Tendons:** Crisp Ice-White `(238, 246, 255, 255)`
- **Okabe-Ito Deuteranopia-Safe Override** (`Accessibility_Deuteranopia_UI` / `Wireframe_ColorblindSafe_Palette`): Replaces any ambiguous red/green cues with sky-blue `(0, 158, 235)` / vivid-gold `(240, 180, 20)`!

### 2.2 Six Compact Primitive Kinds & `1/128 cm` Fixed-Point Radius Encoding

All geometry—bones, volumetric limbs, joints, ground contact discs, motion arcs, and scale grids—shares one uniform **`32 B` `WireframePrimitiveGpu`** layout:

| `kind` Value | Constant | `(ax, ay, az)` / `(bx, by, bz)` Meaning | Minimum Pixel Radius Clamp | Fragment SDF Shading Behavior |
|---:|---|---|---|---|
| `0` | `kPrimLineSegment` | Segment endpoints `A -> B` (`cm`) | `>= 1.25 px` | Smooth anti-aliased capsule SDF (`smoothstep(r - aa, r + aa, distPx)`) |
| `1` | `kPrimVolumetricCapsule` | Segment endpoints `A -> B` (`cm`) | `>= 1.80 px` | Depth-writing volumetric limb with subtle `24%` tinted interior fill (`kViewFlagDrawCapsuleFill`), radial core shade, and bright `1.6–3.0 px` edge rim (`kViewFlagHighlightSideRim`); solid foreground in `SilhouetteOnly` |
| `2` | `kPrimJointSphere` | Joint center `A == B` (`cm`) | `>= 1.80 px` | Circular SDF with bright specular pin highlight (`0.32..0.55 r`) and dark studio-tinted crisp rim border |
| `3` | `kPrimContactDisc` | `A` = world center (`cm`), `B` = unit surface normal | `>= 1.80 px` | View-space foreshortened ellipse (`discRatio = clamp(|viewN.z|, 0.24, 1.0)`) with `28%` interior fill and `96%` bright contact perimeter ring |
| `4` | `kPrimMotionArcRibbon` | Trajectory sample `A -> B` (`cm`) | `>= 1.25 px` | Bright core-boosted ribbon (`+35%` white core; `+55%` bright white when `kPrimFlagSpacingTick` is set) |
| `5` | `kPrimGroundGridLine` | Grid line `A -> B` (`cm`) | `>= 0.75 px` | Fine background scale grid with brighter sagittal major baseline |

**Fixed-Point Radius Packing (`packWireRadiusCm`):** Scales `radiusCm` by `kWireRadiusScale = 128.0f` into `uint16_t` (`0.0078125 cm` = `0.078 mm` precision across `[0, 511.992] cm`), keeping the entire primitive inside **32 bytes** (exact 4 primitives per 128 B Apple Silicon cache line!).

### 2.3 Synchronized Camera Views, Tracking Modes & Contact-Sheet Layouts

- **`StudioViewKind` (7 Views):**
  - `OrthoSide` (`0`): Default unobstructed true orthographic sagittal profile (`eye = anchor + (0, -d, 0)`, `+X` forward to right, `+Z` up).
  - `OrthoFront` (`1`): Orthographic front (`+d, 0, 0`).
  - `ThreeQuarter` (`2`): Synchronized orthographic 3/4 view (`azimuth = -three_quarter_azimuth_deg = -38°`, `elevation = +12°`).
  - `OrthoOppositeSide` (`3`): Opposite sagittal profile (`0, +d, 0`).
  - `OrthoRear` (`4`): Orthographic rear (`-d, 0, 0`).
  - `OrthoTop` (`5`): Orthographic top-down (`0, 0, +d`, `up = +X`).
  - `SilhouetteOnly` (`6`): Same true sagittal framing as `OrthoSide`, with `cam.silhouetteOnly = true`.
- **`CameraFollowMode`:**
  - `Tracking` (`0`): Locks camera target to `subjectCenterCm` so gait mechanics remain centered during locomotion.
  - `FixedWorld` (`1`): Locks target X/Y to `fixedOriginCm` (preserving subject Z) so real travel speed and planted foot slip are immediately unmistakable!
- **`ContactSheetLayout` (`makeContactSheetPanels`):**
  - `Single`: 1 full-viewport panel of any `StudioViewKind`.
  - `Quad2x2`: 4 synchronized panels (`Ortho Side`, `Ortho Front`, `Three-Quarter`, `Ortho Top`).
  - `SixPane3x2`: 6 synchronized panels (`Ortho Side`, `Ortho Front`, `Three-Quarter`, `Ortho Rear`, `Ortho Top`, `Silhouette`) sharing the exact same single primitive upload buffer and rendered inside **one single `MTLRenderCommandEncoder`** using per-panel `MTLViewport` + `MTLScissorRect`!

### 2.4 Apple Silicon TBDR Metal 3.1 Shader Architecture (`AnatomicalWireframeStudio.metal`)

1. **Zero Per-Pixel Primitive Loop:** `wireframePrimitiveVertex` expands each primitive instance (`instance_id`) into a tight 6-vertex (`2`-triangle) screen-space oriented bounding quad padded by `radiusPx + aa + 1.0 px` along segment direction `dir` and perpendicular `perp`. Perspective segments are clipped cleanly against `kNearClipZ = -1.0 cm` before projection.
2. **FP16 Fragment Shading:** Interpolators (`half4 colorRgba`, `half discRatio`) and `shadePrimitiveSdf()` run at native Apple Silicon 2× FP16 ALU throughput while halving TBDR parameter-buffer bandwidth.
3. **Split Depth-Writing vs. Early-Z Fast-Path Entry Points:**
   - **`wireframeVolumetricFragment`:** Used strictly for the `volCount` front slice (`primBuffer_[0..volCount-1]`) with `depthWriteEnabled = YES`; calls `discard_fragment()` outside the capsule SDF so depth silhouettes remain razor-sharp.
   - **`wireframeOverlayFragment`:** Used for both the `ovCount` overlay slice (`primBuffer_[volCount..total-1]`, `depthWriteEnabled = NO`, `depthCompare = LessEqual`, with `kPrimFlagDepthBiasFront` applying `-0.0024` NDC bias while volumetric capsules apply `+0.0018` bias!) AND the `SilhouetteOnly` pass (`depthCompare = Always`, `depthWriteEnabled = NO`). **Zero `discard_fragment()` calls** unlock full Apple Silicon TBDR early-Z + Hidden Surface Removal (HSR) fast-path!
4. **Memoryless Depth & Lossless Private Color Targets:**
   - `colorTex_`: `MTLPixelFormatRGBA8Unorm`, `MTLStorageModePrivate` (enables Apple Silicon lossless TBDR framebuffer compression!).
   - `depthTex_`: `MTLPixelFormatDepth16Unorm`, `MTLStorageModeMemoryless`, `MTLStoreActionDontCare` (**`0 B` VRAM** and **`0 B` DRAM depth bandwidth**—lives 100% inside on-chip tile SRAM!).
   - `readbackRgba8()`: Allocates a transient shared staging buffer **only when readback is explicitly requested** (`0 B` persistent staging VRAM overhead during live interactive rendering!).

### 2.5 Single-Frame Multi-Panel Metal Render & Offline Export Sequence

```mermaid
sequenceDiagram
    participant App as "Blocking Studio / CI Harness"
    participant Graph as "ModelingClip + ApprovedPoseVault"
    participant Studio as "AnatomicalWireframeStudio (CPU)"
    participant Metal as "MetalWireframeStudioRenderer (40C GPU)"
    participant Exp as "Offline Review Exporter"

    App->>Graph: "evaluateAtTime(skel, t, pose, muscleActs)"
    Note over Graph: "TCB Hermite + Shoemake Squad + Stylization (< 5 us, 0 allocs)"
    Graph-->>App: "Updated PoseBuffer + muscleActivations[]"

    App->>Studio: "beginFrame() -> emitGroundGrid/VolumetricCage/Landmarks/Muscles/Contacts/Arcs"
    Note over Studio: "Packs [volumetric | overlay] 32 B WireframePrimitiveGpu[] (0 allocs)"
    App->>Metal: "encodeRenderPass(cmd, studio, sixPanels, 1920, 1080)"
    Note over Metal: "1 memcpy -> MTLStorageModeShared primBuffer_ (0.50 MiB)"
    loop "For each panel in SixPane3x2 (Side, Front, 3/4, Rear, Top, Silhouette)"
        Metal->>Metal: "setViewport + setScissorRect + setVertexBytes(208 B uniforms)"
        alt "SilhouetteOnly panel"
            Metal->>Metal: "Draw volCount via overlayPipe_ (discard-free, depth=Always)"
        else "Multi-layer wireframe panel"
            Metal->>Metal: "Draw volCount via volumetricPipe_ (depth write YES)"
            Metal->>Metal: "Draw ovCount via overlayPipe_ (offset=volCount*32 B, depth write NO)"
        end
    end
    Metal-->>App: "Single MTLRenderCommandEncoder (< 0.15 ms @ 1080p)"

    opt "Director / Async Offline Review Package"
        App->>Graph: "bakeSampledClip() -> auditMotionClip()"
        App->>Exp: "exportOfflineReviewHtml() + exportContactSheetSvg()"
        Exp-->>App: "43 KiB HTML5 (0 external URLs) + 64 KiB Dual-Row SVG"
    end
```

---

## 3. `AnimationModelingGraph`: CRC32 `ApprovedPoseVault`, TCB/Squad Splines, Reversible Stylization & 7 Defect Detectors

**Header:** `OrraMetal/Engine/Tools/AnimationModelingGraph.hpp` (`2,304` lines)  
**Mirrored Config:** `OrraMetal/Engine/Config/Tools/animation_modeling_graph_config.json` (Registry key: `"Tools/AnimationModelingGraph"`)

### 3.1 Immutable IEEE 802.3 CRC32-Signed `ApprovedPoseVault`

During iterative animation blocking, approved key poses (e.g., `idle_listening`, `jump_launch`, `jump_apex`, `jump_landing`) must NEVER drift or be silently corrupted by experimental breakdown edits or stylization passes. `ApprovedPoseVault` enforces strict immutability by construction:
- **Zero Mutable Accessors:** `get(approvalId)`, `findByName(name)`, and `entries()` return strictly `const` references/pointers/spans.
- **Canonical IEEE 802.3 CRC32 Digest (`computeApprovedPoseCrc32`):** Uses reflected polynomial `0xEDB88320u` over `approvalId`, `name`, `actionTag`, `phase`, `boneCount`, `centerOfMassCm`, and every bone's `localPos`, `localRot`, `localScale`, and `modelPos`, canonicalizing `-0.0f -> +0.0f` before bit-casting so digests remain identical across compiler flags and architectures.
- **Validation on Approval (`approvePose`):** Rejects empty names, mismatched vector lengths (`InvalidParameter`), `NaN`/`Inf` transforms (`NonFiniteTransform`), duplicate names (`DuplicateName`), and optional soft capacity limits (`CapacityExceeded`), normalizing every quaternion before sealing the digest.
- **Track-Level Guard (`addApprovedAnchor` / `editBreakdownBone`):** Adding an anchor deep-copies the vault entry after calling `vault.verifyIntegrity(approvalId)` (`IntegrityCheckFailed` if tampered) and stamps `key.approvedPoseId = approvalId`. Any subsequent call to `track.editBreakdownBone()` targeting a key with `approvedPoseId != 0` immediately fails loudly with `ModelingError::ApprovedPoseImmutable`!

### 3.2 Non-Destructive Spline Mathematics & Reversible Stylization Modifiers

#### 1. Kochanek-Bartels (TCB) Cubic Hermite Positions (`detail::evalTcbHermiteV3`)
For four neighboring keyframes $(p_0, p_1, p_2, p_3)$ with non-uniform time spans $(\Delta t_{\text{prev}}, \Delta t_{\text{curr}}, \Delta t_{\text{next}})$, non-uniform tangent continuity scale factors $s_{\text{out}} = \frac{2\Delta t_{\text{curr}}}{\Delta t_{\text{prev}} + \Delta t_{\text{curr}}}$ and $s_{\text{in}} = \frac{2\Delta t_{\text{curr}}}{\Delta t_{\text{curr}} + \Delta t_{\text{next}}}$ prevent overshoot across unequal frame spacings:

$$\mathbf{m}_1^{\text{out}} = s_{\text{out}}\!\left[\frac{(1-t_1)(1+c_1)(1+b_1)}{2}(p_1 - p_0) + \frac{(1-t_1)(1-c_1)(1-b_1)}{2}(p_2 - p_1)\right]$$
$$\mathbf{m}_2^{\text{in}} = s_{\text{in}}\!\left[\frac{(1-t_2)(1-c_2)(1+b_2)}{2}(p_2 - p_1) + \frac{(1-t_2)(1+c_2)(1-b_2)}{2}(p_3 - p_2)\right]$$

Evaluates both exact Hermite position $\mathbf{p}(u)$ and analytic velocity $\dot{\mathbf{p}}(u) = \frac{d\mathbf{p}/du}{\Delta t_{\text{curr}}}$ in one pass!

#### 2. Shoemake Squad Cubic Quaternion Splines (`detail::evalSquadQuat`)
Guarantees $C^1$-smooth unit-length skeletal rotations without gimbal lock or shortest-path flip pops:
1. Aligns consecutive hemispheres (`alignHemisphere`: negates $q$ when $\text{dot}(q_{\text{ref}}, q) < 0$).
2. Computes inner quadrangle control points $s_1, s_2$ via pure-quaternion $\log/\exp$ coupled with TCB tension $t_i$:
   $$s_i = q_i \exp\!\left(-\frac{1 - t_i}{4}\Big(\log(q_i^{-1} q_{i+1}) + \log(q_i^{-1} q_{i-1})\Big)\right)$$
3. Evaluates $\text{Slerp}\Big(\text{Slerp}(q_1, q_2, u), \; \text{Slerp}(s_1, s_2, u), \; 2u(1-u)\Big)$.

#### 3. 100% Reversible `StylizationModifier` Stack (Exact Anchor Preservation!)
Layered dynamically inside `ModelingTrack::evaluateAtTime()` without mutating a single keyframe. Setting all 4 gains back to `0.0f` (`isRealismIdentity()`) restores **exact bit-for-bit physical realism** (`< 1e-5 cm` diff verified in `FrontierAnimationModelingTest.mm`!):
- **`timingSnapStrength` $\in [0, 1]$:** Warps segment parameter $u_{\text{raw}}$ via double smoothstep $s_1 = 3u^2 - 2u^3$, $s_2 = 3s_1^2 - 2s_1^3$, $u = u_{\text{raw}} + \text{snap}(s_2 - u_{\text{raw}})$. Holds poses cleanly near keys and snaps through breakdowns while guaranteeing $u(0) = 0$ and $u(1) = 1$ exactly!
- **`arcExaggeration` $\in [0, 2]$:** Amplifies spline curvature deviation from the linear chord: $\mathbf{p}' = \mathbf{p}_{\text{lin}} + (\mathbf{p} - \mathbf{p}_{\text{lin}})(1 + g_{\text{arc}})$ (identically `0` offset at $u = 0, 1$).
- **`smearStretchFactor` $\in [0, 1]$:** Modulates bone scale along local X using analytic velocity $\|\dot{\mathbf{p}}\|$ gated by endpoint envelope $E(u) = 4u(1-u)$ (zero at approved anchor endpoints!), preserving volume via transverse squash $(s, \; 1/\sqrt{s}, \; 1/\sqrt{s})$ clamped to `max_smear_stretch_scale` (`1.45` default).
- **`musclePopGain` $\in [0, 3]$:** Scales exported muscle activations by `1 + popGain` (clamped `[0, 1]`) to accentuate muscular readability in action cuts.

### 3.3 The 7 Automated Biomechanical Defect Detectors (`auditMotionClipInto`)

`auditMotionClipInto()` scans a `SampledMotionClip` using preallocated `DefectAuditScratch` and fixed-size `184 B` `MotionDefect` slots with **strictly `0` heap allocations** and deterministic exact `(kind, frameIndex, boneIndex, measuredValue, threshold)` reporting:

| # | `MotionDefectKind` | Mathematical Detection Rule | Config Threshold Keys (Defaults) | Verified Negative-Control Proof |
|---:|---|---|---|---|
| **1** | `FootSlide` (`0`) | For every foot bone (`leftFootBone`, `rightFootBone`, `extraFootBones`) planted across frames `f-1` and `f` (using explicit `leftFootContact`/`rightFootContact` when `hasExplicitContacts`, else `modelPos.z <= floorZ + footContactHeightThresholdCm`), computes horizontal slip $\Delta_{xy} = \sqrt{\Delta x^2 + \Delta y^2}$ and speed $v_{xy} = \Delta_{xy}\cdot\text{fps}$. Flags Error if $\Delta_{xy} > \text{maxStep}$ or $v_{xy} > \text{maxSpeed}$. | `foot_contact_height_threshold_cm` (`4.0`), `foot_slide_max_step_cm` (`0.45`), `foot_slide_max_speed_cm_per_sec` (`18.0`) | `+3.5 cm` planted slip injected at exact frame `12` -> caught as `FootSlide@F12` |
| **2** | `RootHeightPop` (`1`) | Tracks pelvis/CoM `rootZ[f]`. Computes centered spike $\delta_c[f] = |z_f - \frac{1}{2}(z_{f-1} + z_{f+1})|$ (accel $2\delta_c/\Delta t^2$) and step-onset delta-v $\delta_v[f] = |(z_f - z_{f-1}) - (z_{f-1} - z_{f-2})|$ (accel $\delta_v/\Delta t^2$). Emits strict centered peaks and non-duplicate step onsets exceeding either cm or $\text{cm/s}^2$ thresholds. | `root_height_pop_max_delta_cm` (`2.2`), `root_height_pop_max_accel_cm_s2` (`7500.0`) | `+7.5 cm` pelvis spike injected at frame `24` -> caught as `RootHeightPop@F24` |
| **3** | `HingedLumbarWaist` (`2`) | Across `spec.spineBones` (`>= 2` bones), sums per-vertebra angular deviation from `skel.bindRot`. When $\sum\theta_i \ge \text{minTotalBend}$, computes dominant vertebra share $\max(\theta_i)/\sum\theta_i$. Flags Error if share exceeds `maxShareRatio`, or Warning if any single vertebra exceeds `maxSingleJointDeg`. | `hinged_waist_min_total_bend_deg` (`12.0`), `hinged_waist_max_share_ratio` (`0.62`), `hinged_waist_max_single_joint_deg` (`24.0`) | All `30°` bend concentrated in `lumbar1` at frame `18` -> caught as `HingedLumbarWaist@F18` |
| **4** | `LimbOverstretch` (`3`) | For every non-root bone with bind rest length $L_{\text{rest}} > 1.0\text{ cm}$, computes live Euclidean segment length $L_{\text{live}} = \|\mathbf{p}_b - \mathbf{p}_{\text{parent}}\|$ and strain $(L_{\text{live}} - L_{\text{rest}})/L_{\text{rest}}$. Flags Error if $> \text{maxRatio}$. | `limb_overstretch_max_ratio` (`0.03` = `3%`) | Left shin stretched `+18%` at frame `31` -> caught as `LimbOverstretch@F31` |
| **5** | `JointRangeViolation` (`4`) | For each `AnatomicalJointLimit`, decomposes relative rotation $q_{\text{rel}} = q_{\text{bind}}^{-1} q_{\text{cur}}$ into axial twist $q_{\text{twist}}$ along `twistAxisLocal` and swing $q_{\text{swing}} = q_{\text{rel}} q_{\text{twist}}^{-1}$. Flags Error if total angle $> \text{maxTotal} + \text{tol}$, swing $> \text{maxSwing} + \text{tol}$, or twist outside $[\text{minTwist}-\text{tol}, \text{maxTwist}+\text{tol}]$. | `joint_range_tolerance_deg` (`1.5`) + per-bone `AnatomicalJointLimit` | Neck twisted `145°` past `75°` bound at frame `39` -> caught as `JointRangeViolation@F39` |
| **6** | `LoopSeamJump` (`5`) | For `clip.looping == true` (`>= 3` frames), evaluates root Z continuity and root-relative bone position/rotation continuity from `last` wrapping to frame `0`, checking minimum error against both direct difference (`f0 - fLast`) and 1-step linear/quaternion velocity extrapolation (`2*fLast - fPrev`, `qLast * (qPrev^-1 * qLast)`). | `loop_seam_max_pos_jump_cm` (`2.5`), `loop_seam_max_rot_jump_deg` (`12.0`) | `+9.5 cm` Z jump + `42°` hip jump at frame `59` -> caught as `LoopSeamJump@F59` |
| **7** | `MirroredRoboticTiming` (`6`) | For each `BilateralLimbPair` with `expectAlternating == true`, extracts root-relative mean-centered sagittal+vertical `(x, z)` signals over all frames. When both limbs exceed `minMotionCm` std-dev, computes circular cross-correlation across all lags `0..N-1` to find optimal wrapped phase offset $\Delta\phi \in [0, 0.5]$ cycles and zero-lag correlation $r_0$. Flags Error at the exact peak lockstep frame if $\Delta\phi < \text{minPhaseOffset}$ and $r_0 > \text{maxZeroLagCorr}$. | `mirrored_timing_min_phase_offset_cycles` (`0.08`), `mirrored_timing_max_zero_lag_corr` (`0.85`), `mirrored_timing_min_motion_cm` (`2.0`) | Left/right foot locked in-phase peaking at frame `15` -> caught as `MirroredRoboticTiming@F15` |

### 3.4 Native Cold-Offline Portable Review Bundle Exporter (HTML5 + Numbered SVG)

To let directors, animators, and reviewers inspect movement mechanics on any phone, tablet, or laptop **completely disconnected from the development machine and internet**, `AnimationModelingGraph.hpp` generates two standalone zero-dependency artifacts:
- **`exportOfflineReviewHtml(bundle, cfg)` (`Saved/OrraMetal/FrontierOfflineWireframeReview.html`, `43,232 B` verified on disk):**
  - Strictly **zero** `http://` or `https://` URLs, zero CDN fonts, zero external scripts, zero `NaN`/`Infinity` tokens, and XSS-safe JSON/XML escaping (`escapeJsonString` escapes `<`/`>` to `\u003c`/`\u003e`).
  - Embeds the full sampled motion payload inside `<script type="application/json" id="orra-motion-payload">` driving a multi-pane HTML5 `<canvas>` renderer (`Ortho Side` main + `Ortho Front` + `Three-Quarter`, plus `Solo View` toggle). The payload stamps `"hasAudit": true` when `input.auditReport != nullptr` and `"hasAudit": false` when exported without running the biomechanical auditor; unaudited HTML exports render an explicit neutral **`"Audit not run"`** pill instead of falsely claiming zero biomechanical defects.
  - Full interactive playback: Play/Pause (`Space`), `-1`/`+1` frame step (`ArrowLeft`/`ArrowRight`, `Shift` = `±5`), timeline scrubber, `0.1x / 0.25x / 0.5x / 1.0x / 1.5x / 2.0x` slow-mo selector, 7 camera buttons (`Side`, `Front`, `3/4`, `Rear`, `Top`, `Opp Side`, `Silhouette`), pointer drag 3D orbit + wheel zoom, `Fixed World` toggle, 5 layer checkboxes (`Skeleton`, `Muscles`, `Volumetric Cage`, `Contacts & CoM`, `Motion Arcs`), CRC32 `Approved` vault badges, numbered pose-mark jump buttons, and clickable `[!] Defect` jump pills!
- **`exportContactSheetSvg(bundle, cfg)` (`Saved/OrraMetal/FrontierPoseContactSheet.svg`, `63,714 B` verified on disk):**
  - Crisp standalone vector SVG displaying numbered pose columns (`#1 F000 · Anticipation` → `#6 F059 · Recovery`) across **two synchronized rows** (Top Row: true `Ortho Side`, Bottom Row: synchronized `3/4`), complete with common floor baseline, side-colored capsules + skeleton, dashed CoM plumb-lines, palette legend, inline crimson `[!] DefectKind (measured)` warning banners on any affected frame, and an explicit **`"Audit not run"`** header badge whenever `input.auditReport == nullptr`!

---

## 4. `CharacterWorkbench`: In-Engine `DebugDraw` Diagnostic Overlay Studio & Isolated `PoseBook`

**Header:** `OrraMetal/Engine/Tools/CharacterWorkbench.hpp` (`684` lines, `namespace engine::tools`)  
**Mirrored Config:** `OrraMetal/Engine/Config/Tools/character_workbench_config.json` (Registry key: `"Tools/CharacterWorkbench"`)

While `AnatomicalWireframeStudio` provides a dedicated high-contrast Metal SDF viewport and offline exporter, `CharacterWorkbench` plugs straight into OrraMetal's shared `engine::telemetry::DebugDraw` line/sphere/capsule/OBB/arrow/text batcher with **`0` heap allocations** during live gameplay or rigging sessions:

| Capability | API / Struct | Behavior & Verification Details |
|---|---|---|
| **7 Camera Presets + 2×2 Quad** | `makeCameraPreset()`, `makeMultiAngleQuadView()`, `WorkbenchViewPreset` | True orthographic sagittal `TrueSideView` (`-Y -> +Y`), `OppositeSideView`, `FrontView`, `RearView`, `TopDownView`, perspective `ThreeQuarterFront` (`45°` az / `12°` el, `fovDeg = 42°`), and synchronized `2×2` `MultiAngleQuadView` (`Side`, `Front`, `3/4`, `TopDown`) tagged with exact `sampleFrameIndex`. |
| **Anatomical Grid & Head-Unit Ruler** | `WorkbenchOverlayOptions::drawAnatomicalGrid` | Emits ground grid (`±grid_extent_cm` by `grid_major_step_cm`), white sagittal ground baseline, and yellow vertical proportion ruler divided into `proportion_ruler_head_units` (`8`) ticks spaced by `head_unit_height_cm` (`22.5 cm`, `180 cm` full scale). |
| **Joint-Limit Violation Heatmap** | `jointViolationHeatmapColor(ratio)` | Maps normalized joint utilization smoothly `Green -> Amber` (`<= joint_warn_threshold = 0.70`) -> `Red` (`>= joint_error_threshold = 0.95`), automatically inflating violating joint spheres from `1.4 cm` to `3.0 cm` radius! |
| **Overflow-Aware Skin-Weight Heatmap** | `skinWeightHeatmapColor(weight)`, `EditableMesh` | Queries `v.boneWeight(uint16_t(skinHeatmapBoneIndex))` across **all inline + overflow (`4/8/12/16+`) weights** up to bone `65,535`, coloring mesh triangles `Dark Blue -> Cyan -> Green -> Yellow -> Red`. |
| **Hitboxes, Sockets & CoM Balance** | `FittedColliderSet`, `SocketGizmo`, `SupportPolygon` | Renders magenta live-posed `Capsule`/`OBB`/`ConvexHull` hitboxes, RGB orthonormal socket arrows + text labels (`socket_axis_length_cm`), cyan `SupportPolygon` perimeter, and green (balanced) / red (out-of-support + projection arrow) CoM plumb-line. |
| **Isolated `PoseBook` & Strip Export** | `PoseBook::approvePose()`, `addProposedTransition()`, `exportComparisonStripJson()` / `Csv()` | Enforces strict separation between immutable `ApprovedPoseRecord` baselines and numbered `ProposedTransitionRecord` sequences (`BlockingPhase`: `ApprovedKey`, `Anticipation`, `Transfer`, `Passing`, `Contact`, `FollowThrough`, `Recovery`), exporting frame-by-frame CoM, foot heights, and joint violations as portable JSON or CSV. |

---

## 5. Exact Byte-Offset Struct & GPU Buffer Layout Atlas (ARM64 LP64 ↔ Metal 3.1)

Every GPU structure below is enforced at compile time via `static_assert(sizeof(...))` in `AnatomicalWireframeStudio.h`, guaranteeing identical layouts between C++20 (`simd/simd.h`) and Metal 3.1 (`metal_stdlib`).

### 5.1 `AnatomicalWireframeStudio.h` GPU ABI Layouts (`buffer(0)` & `buffer(1)`)

```text
WireframePrimitiveGpu — 32 Bytes Exact (alignof = 4; 4 primitives per 128 B Apple Silicon cache line; vertex buffer(1))
Offset  Size  Type       Field          Bit / Encoding Semantics
+0x00    4 B  float      ax             World start X (cm) [or Disc/Sphere center X]
+0x04    4 B  float      ay             World start Y (cm) [or Disc/Sphere center Y]
+0x08    4 B  float      az             World start Z (cm) [or Disc/Sphere center Z]
+0x0C    4 B  float      bx             World end X (cm)   [or Disc unit normal X / ==ax for Sphere]
+0x10    4 B  float      by             World end Y (cm)   [or Disc unit normal Y / ==ay for Sphere]
+0x14    4 B  float      bz             World end Z (cm)   [or Disc unit normal Z / ==az for Sphere]
+0x18    4 B  uint32_t   rgba8          Packed R | (G << 8) | (B << 16) | (A << 24)
+0x1C    2 B  uint16_t   radiusScaled   Fixed-point cm * 128.0 (0.0078125 cm step, range [0, 511.992] cm)
+0x1E    1 B  uint8_t    kind           0=Line, 1=VolCapsule, 2=JointSphere, 3=ContactDisc, 4=ArcRibbon, 5=GridLine
+0x1F    1 B  uint8_t    layerAndFlags  bits[0..2]=layerIdx(0..5), bits[3..4]=sideTag(0..3),
                                        bit5=kPrimFlagSilhouette, bit6=kPrimFlagSpacingTick, bit7=kPrimFlagDepthBiasFront
Total = 0x20 (32 B)   static_assert(sizeof(WireframePrimitiveGpu) == 32u)

WireframeViewUniforms — 208 Bytes Exact (alignof = 16; vertex buffer(0) & fragment buffer(0))
Offset  Size  Type       Field             Lanes / Semantics
+0x00   64 B  WireMat4   viewMatrix        4x4 right-handed studio LookAt matrix (column-major)
+0x40   64 B  WireMat4   projMatrix        4x4 Metal RH [0..1] depth Orthographic or Perspective projection
+0x80   16 B  WireVec4   viewportSizeAa    [x=widthPx, y=heightPx, z=aaFeatherPx, w=(isOrtho ? 1.0 : 0.0)]
+0x90   16 B  WireVec4   silhouetteFgRgba  Monochrome foreground RGBA [0..1] for SilhouetteOnly pass
+0xA0   16 B  WireVec4   studioBgRgba      Studio background RGBA [0..1] for capsule fill tint & joint borders
+0xB0   16 B  WireVec4   cameraPosOrtho    [x=eyeX, y=eyeY, z=eyeZ, w=orthoHalfHeightCm]
+0xC0    4 B  uint32_t   activeLayerMask   6-bit mask of kLayerBit* (default 0x1F = layers 0..4)
+0xC4    4 B  uint32_t   silhouetteOnly    1 = pure line-free silhouette pass; 0 = multi-layer wireframe
+0xC8    4 B  uint32_t   primitiveCount    Active instance count for current draw slice (volCount or ovCount)
+0xCC    4 B  uint32_t   flags             kViewFlagDrawCapsuleFill (1<<0) | kViewFlagHighlightSideRim (1<<1)
Total = 0xD0 (208 B)   static_assert(sizeof(WireframeViewUniforms) == 208u)
```

### 5.2 Packed `primBuffer_` Two-Slice Layout & Metal Attachment Breakdown

```text
MTLBuffer primBuffer_ (MTLResourceStorageModeShared, dynamic 2x growth, 0 arbitrary ceiling when max_primitive_capacity == 0)
┌─────────────────────────────────────────────────┬─────────────────────────────────────────────────────────────┐
│ Slice 0: [0 .. volCount - 1]                    │ Slice 1: [volCount .. volCount + ovCount - 1]               │
│ Volumetric Capsules (kPrimVolumetricCapsule)    │ Overlays (Grid, Bones, Joints, Axes, Muscles, Discs, Arcs)  │
│ Offset: 0 B                                     │ Offset: volCount * 32 B                                     │
│ • Multi-layer pass: volumetricPipe_ (DepthWrite)│ • Multi-layer pass: overlayPipe_ (DepthTest, NoWrite, HSR!) │
│ • Silhouette pass : overlayPipe_ (DepthAlways)  │ • Silhouette pass : SKIPPED (0 chromatic bleed guaranteed!) │
└─────────────────────────────────────────────────┴─────────────────────────────────────────────────────────────┘
```

| Metal Resource | Pixel Format / Element Size | Storage Mode | `1920×1080` (`16K` Prims) | `3840×2160` (`64K` Prims) | Notes |
|---|---|---|---|---|---|
| `primBuffer_` | `32 B` `WireframePrimitiveGpu` | `MTLResourceStorageModeShared` | `512.0 KiB` (`0.50 MiB`) | `2.00 MiB` | Zero-copy Unified Memory host write |
| `colorTex_` | `RGBA8Unorm` (`4 B/px`) | `MTLStorageModePrivate` | `7.91 MiB` raw (TBDR compressed) | `31.64 MiB` raw | Lossless Apple Silicon framebuffer compression |
| `depthTex_` | `Depth16Unorm` (`2 B/px`) | **`MTLStorageModeMemoryless`** | **`0 B` VRAM** (`0 B` DRAM!) | **`0 B` VRAM** | Lives 100% in on-chip TBDR tile SRAM |
| **Total Persistent Studio VRAM** | — | — | **`~8.41–8.50 MiB`** (**`~25.9× < 220 MiB UE 5.9`**) | **`~33.64 MiB`** (**`~6.5× < UE 5.9`** at 4K!) | Staging readback allocated on-demand only |

### 5.3 Host Struct Layouts (`AnimationModelingGraph.hpp` & `CharacterWorkbench.hpp`)

```text
MotionDefect — 184 Bytes Exact (alignof = 4; 0 heap allocations in auditMotionClipInto!)
+0x00 (1 B): MotionDefectKind kind           +0x01..03: 3 B pad
+0x04 (4 B): uint32_t frameIndex             +0x08 (4 B): int32_t boneIndex
+0x0C (4 B): float measuredValue             +0x10 (4 B): float threshold
+0x14 (1 B): DefectSeverity severity         +0x15..B4 (160 B): std::array<char, 160> messageBuf (null-terminated)
+0xB5..B7  : 3 B tail alignment padding -> Total = 0xB8 (184 B)

AnatomicalJointLimit — 48 Bytes (alignof = 16)           StylizationModifier — 16 Bytes (alignof = 4)
+0x00 (4 B): uint32_t boneIndex (+12 B pad)              +0x00 (4 B): float timingSnapStrength [0..1]
+0x10 (16B): V3 twistAxisLocal                           +0x04 (4 B): float arcExaggeration    [0..2]
+0x20 (16B): maxSwingDeg, minTwistDeg,                   +0x08 (4 B): float smearStretchFactor [0..1]
             maxTwistDeg, maxTotalAngleDeg               +0x0C (4 B): float musclePopGain      [0..3]

StudioCamera / WorkbenchCamera — 224 Bytes Exact (alignof = 16)
+0x00 (2 B): kind/preset (1 B) + followMode (1 B) [or 1 B preset] (+14/15 B pad for V3)
+0x10 (16B): V3 eyeCm          +0x20 (16B): V3 targetCm        +0x30 (16B): V3 upDir
+0x40 (4 B): bool isOrthographic (+ bool silhouetteOnly in StudioCamera) + pad
+0x44..53 (16B): orthoHalfHeightCm, fovDeg, nearCm, farCm (+12 B pad to 0x60)
+0x60 (64B): simd_float4x4 viewMatrix         +0xA0 (64B): simd_float4x4 projMatrix
Total = 0xE0 (224 B)
```

---

## 6. System Ownership, Class & Configuration Relationships (`classDiagram` & `erDiagram`)

### 6.1 Tools Class Architecture (`classDiagram`)

```mermaid
classDiagram
    class AnatomicalWireframeStudioConfig {
        +uint32_t defaultPrimitiveCapacity
        +uint32_t maxPrimitiveCapacity
        +uint32_t defaultRenderWidth
        +uint32_t defaultRenderHeight
        +uint32_t maxPanels
        +uint32_t defaultLayerMask
        +fromConfig(obj, path) ConfigResult
        +loadDefaultConfig(registry) ConfigResult
    }

    class AnatomicalWireframeStudio {
        -AnatomicalWireframeStudioConfig cfg_
        -vector~WireframePrimitiveGpu~ volumetricPrims_
        -vector~WireframePrimitiveGpu~ overlayPrims_
        -vector~WireframePrimitiveGpu~ packedPrims_
        +beginFrame() void
        +makeCamera(kind, center, aspect, follow, origin, zoom) StudioCamera
        +makeContactSheetPanels(layout, w, h, center, follow) vector~StudioViewportPanel~
        +emitGroundGrid(anchorXYCm) void
        +emitVolumetricCage(pose, capsules) void
        +emitSkeletalLandmarks(skel, pose, spec) void
        +emitMuscleAndTendonFibers(pose, muscles) void
        +emitContactsAndSupport(contacts, comCm, outInside) void
        +emitMotionArcsAndSpacing(tracks) void
        +finalizePrimitives() span~const WireframePrimitiveGpu~
    }

    class MetalWireframeStudioRenderer {
        -id~MTLRenderPipelineState~ volumetricPipe_
        -id~MTLRenderPipelineState~ overlayPipe_
        -id~MTLBuffer~ primBuffer_
        -id~MTLTexture~ colorTex_
        -id~MTLTexture~ depthTex_
        +initialize(gpu, lib, cfg, outErr) bool
        +encodeRenderPass(cmd, studio, panels, w, h, upload, err) bool
        +renderPanels(queue, studio, panels, w, h, wait, err) bool
        +readbackRgba8(queue, outPixels) void
        +totalAllocatedVramBytes() size_t
    }

    class AnimationModelingGraphConfig {
        +uint32_t maxApprovedPoses
        +uint32_t maxEvaluatedFrames
        +float defaultSampleRateHz
        +float footSlideMaxStepCm
        +float hingedWaistMaxShareRatio
        +fromConfig(obj, path) ConfigResult
        +loadDefaultConfig(registry) ConfigResult
    }

    class ApprovedPoseVault {
        -vector~ApprovedPoseEntry~ entries_
        +approvePose(name, tag, snapshot, phase) Result~uint32_t~
        +get(approvalId) const ApprovedPoseEntry*
        +findByName(name) const ApprovedPoseEntry*
        +verifyIntegrity(approvalId) bool
        +verifyAllIntegrity() bool
    }

    class ModelingTrack {
        -StylizationModifier stylization_
        -vector~ModelingKeyframe~ keys_
        +addApprovedAnchor(vault, id, t, frame, phase, tcb) Result~size_t~
        +addKeyframe(key) Result~size_t~
        +editBreakdownBone(keyIdx, boneIdx, pos, rot, tcb) Result~Unit~
        +setStylization(mod) void
        +evaluateAtTime(skel, t, outPose, outMuscles) bool
    }

    class ModelingClip {
        -AnimationModelingGraphConfig cfg_
        -vector~ModelingTrack~ tracks_
        +addTrack(track) Result~size_t~
        +evaluateAtTime(skel, t, outPose, outMuscles) bool
        +bakeSampledClip(skel, fps, rootBone, muscles) Result~SampledMotionClip~
    }

    class CharacterWorkbench {
        -CharacterWorkbenchConfig cfg_
        +makeCameraPreset(preset, center, aspect) WorkbenchCamera
        +makeMultiAngleQuadView(center, frameIdx, aspect) MultiAngleQuadView
        +jointViolationHeatmapColor(ratio) uint32_t
        +skinWeightHeatmapColor(weight) uint32_t
        +emitOverlays(dd, skel, pose, opts, ...) void
    }

    class PoseBook {
        -vector~ApprovedPoseRecord~ approved_
        -vector~ProposedTransitionRecord~ proposals_
        +approvePose(actionName, snapshot) Result~uint32_t~
        +addProposedTransition(name, fromId, toId, frames) Result~uint32_t~
        +exportComparisonStripJson(transitionId) string
        +exportComparisonStripCsv(transitionId) string
    }

    AnatomicalWireframeStudio *-- AnatomicalWireframeStudioConfig
    MetalWireframeStudioRenderer ..> AnatomicalWireframeStudio : "uploads & renders panels"
    ModelingClip *-- AnimationModelingGraphConfig
    ModelingClip *-- ModelingTrack : "owns 1..N tracks"
    ModelingTrack ..> ApprovedPoseVault : "reads immutable CRC32 anchors"
    CharacterWorkbench ..> PoseBook : "complements blocking workflow"
```

### 6.2 Config, Vault, Audit & Offline Artifact Cardinality (`erDiagram`)

```mermaid
erDiagram
    CONFIG_REGISTRY ||--|| WIREFRAME_STUDIO_CONFIG : "loads Tools/AnatomicalWireframeStudio"
    CONFIG_REGISTRY ||--|| MODELING_GRAPH_CONFIG : "loads Tools/AnimationModelingGraph"
    CONFIG_REGISTRY ||--|| WORKBENCH_CONFIG : "loads Tools/CharacterWorkbench"

    APPROVED_POSE_VAULT ||--o{ APPROVED_POSE_ENTRY : "signs immutable IEEE 802.3 CRC32"
    MODELING_CLIP ||--|{ MODELING_TRACK : "contains spline tracks"
    MODELING_TRACK ||--|{ MODELING_KEYFRAME : "anchors vault poses + editable breakdowns"
    APPROVED_POSE_ENTRY ||--o{ MODELING_KEYFRAME : "referenced read-only via approvedPoseId"

    MODELING_CLIP ||--|| SAMPLED_MOTION_CLIP : "bakes dense frames at sampleRateHz"
    SAMPLED_MOTION_CLIP ||--|| MOTION_AUDIT_REPORT : "scanned by 7 zero-alloc detectors"
    MOTION_AUDIT_REPORT ||--o{ MOTION_DEFECT : "reports exact kind/frame/bone/measured"

    OFFLINE_REVIEW_BUNDLE }o--|| SAMPLED_MOTION_CLIP : "embeds full frame trajectory JSON"
    OFFLINE_REVIEW_BUNDLE }o--o| APPROVED_POSE_VAULT : "embeds CRC32 approval badges"
    OFFLINE_REVIEW_BUNDLE }o--o| MOTION_AUDIT_REPORT : "embeds clickable defect jumps & SVG badges"
```

---

## 7. Complete Annotated Configuration Reference (All 87 Keys Across 3 Mirrored Schemas & Presets)

All three schemas under `OrraMetal/Engine/Config/Tools/` enforce strict schema versioning (`schema_version == 1`), `finishStrict()` unknown-key rejection, and cross-field range invariants.

### 7.1 `Tools/anatomical_wireframe_studio_config.json` (38 Keys)

**Registry Key:** `"Tools/AnatomicalWireframeStudio"`  
**Loader:** `AnatomicalWireframeStudioConfig::loadDefaultConfig(registry)`

| JSON Key | C++ Field | Type | Default | Valid Range | Units / Meaning |
|---|---|---|---|---|---|
| `schema_version` | *(checked)* | `uint32` | `1` | `== 1` | Strict schema revision |
| `default_primitive_capacity` | `defaultPrimitiveCapacity` | `uint32` | `16384` | `>= 64` | Initial CPU/GPU primitive buffer capacity (`× 32 B`) |
| `max_primitive_capacity` | `maxPrimitiveCapacity` | `uint32` | `0` | `>= 0` | Soft primitive cap (`0` = **unbounded** dynamic growth) |
| `default_render_width` | `defaultRenderWidth` | `uint32` | `1920` | `[64, 16384]` | Default Metal target width (`px`) |
| `default_render_height` | `defaultRenderHeight` | `uint32` | `1080` | `[64, 16384]` | Default Metal target height (`px`) |
| `max_panels` | `maxPanels` | `uint32` | `6` | `>= 1` | Maximum simultaneous synchronized contact-sheet viewports |
| `default_ortho_half_height_cm` | `defaultOrthoHalfHeightCm` | `float` | `115.0` | `[1.0, 100000.0]` | Orthographic camera half-height (`cm`; `230 cm` vertical span) |
| `default_camera_distance_cm` | `defaultCameraDistanceCm` | `float` | `320.0` | `[5.0, 1000000.0]` | Default eye-to-target camera stand-off distance (`cm`) |
| `default_fov_deg` | `defaultFovDeg` | `float` | `40.0` | `[5.0, 165.0]` | Vertical perspective field of view (`deg`) |
| `camera_near_cm` | `cameraNearCm` | `float` | `1.0` | `[0.01, 10000.0]` | Near clipping plane distance (`cm`, must be `< camera_far_cm`) |
| `camera_far_cm` | `cameraFarCm` | `float` | `5000.0` | `[10.0, 10000000.0]` | Far clipping plane distance (`cm`) |
| `three_quarter_azimuth_deg` | `threeQuarterAzimuthDeg` | `float` | `38.0` | `[-180.0, 180.0]` | Synchronized 3/4 view horizontal azimuth (`deg`) |
| `three_quarter_elevation_deg` | `threeQuarterElevationDeg` | `float` | `12.0` | `[-85.0, 85.0]` | Synchronized 3/4 view pitch elevation (`deg`) |
| `floor_z_cm` | `floorZCm` | `float` | `0.0` | `[-100000, 100000]` | Common ground reference plane height (`cm`) |
| `grid_extent_cm` | `gridExtentCm` | `float` | `180.0` | `[10.0, 100000.0]` | Ground scale grid half-extent (`cm`) |
| `grid_step_cm` | `gridStepCm` | `float` | `20.0` | `[1.0, 10000.0]` | Ground scale grid spacing (`cm`) |
| `bone_line_radius_cm` | `boneLineRadiusCm` | `float` | `0.55` | `[0.05, 50.0]` | Skeletal bone segment radius (`cm`) |
| `joint_sphere_radius_cm` | `jointSphereRadiusCm` | `float` | `1.45` | `[0.1, 50.0]` | Joint center sphere radius (`cm`) |
| `axis_gizmo_length_cm` | `axisGizmoLengthCm` | `float` | `8.5` | `[0.5, 200.0]` | Synovial local RGB axis length (`cm`, drawn at `0.65×`) |
| `muscle_fiber_radius_cm` | `muscleFiberRadiusCm` | `float` | `0.65` | `[0.05, 50.0]` | Base muscle belly line radius (`cm`, scales up to `1.45×` w/ act) |
| `tendon_segment_radius_cm` | `tendonSegmentRadiusCm` | `float` | `0.48` | `[0.05, 50.0]` | Origin/insertion tendon segment radius (`cm`) |
| `motion_arc_radius_cm` | `motionArcRadiusCm` | `float` | `0.45` | `[0.05, 50.0]` | 3D motion-arc trajectory ribbon radius (`cm`) |
| `spacing_tick_length_cm` | `spacingTickLengthCm` | `float` | `2.2` | `[0.1, 100.0]` | Perpendicular per-frame spacing tick total length (`cm`) |
| `grf_arrow_scale_cm_per_n` | `grfArrowScaleCmPerN` | `float` | `0.035` | `[0.0001, 10.0]` | Ground reaction force arrow vector scale (`cm/N`) |
| `contact_disc_radius_cm` | `contactDiscRadiusCm` | `float` | `5.5` | `[0.2, 200.0]` | Default contact disc & CoM support tolerance radius (`cm`) |
| `capsule_ring_segments` | `capsuleRingSegments` | `uint32` | `12` | `[6, 128]` | Line segments per anatomical cage hoop / pelvis / rib ellipse |
| `capsule_stations` | `capsuleStations` | `uint32` | `3` | `[1, 32]` | Cross-section hoop intervals along each volumetric capsule |
| `aa_feather_px` | `aaFeatherPx` | `float` | `1.25` | `[0.25, 8.0]` | Analytical SDF edge anti-aliasing feather half-width (`px`) |
| `default_silhouette_only` | `defaultSilhouetteOnly` | `bool` | `false` | `bool` | Default exclusive silhouette mode on startup |
| `default_layer_mask` | `defaultLayerMask` | `uint32` | `31` | `[0, 63]` | Startup 6-bit layer mask (`31` = `0x1F` = layers `0..4`) |
| `max_motion_arc_samples` | `maxMotionArcSamples` | `uint32` | `256` | `>= 0` | Rolling motion-arc sample window (`0` = **unbounded**) |
| `palette_center_rgba` | `paletteCenterRgba` | `int[4]` | `[255,198,88,255]` | `[0..255]×4` | Center/spine RGBA8 color |
| `palette_left_rgba` | `paletteLeftRgba` | `int[4]` | `[52,238,210,255]` | `[0..255]×4` | Left anatomical side RGBA8 color |
| `palette_right_rgba` | `paletteRightRgba` | `int[4]` | `[252,112,58,255]` | `[0..255]×4` | Right anatomical side RGBA8 color |
| `palette_tendon_rgba` | `paletteTendonRgba` | `int[4]` | `[238,246,255,255]` | `[0..255]×4` | Taut tendon segment RGBA8 color |
| `palette_silhouette_fg_rgba` | `paletteSilhouetteFgRgba` | `int[4]` | `[242,246,250,255]` | `[0..255]×4` | Pure silhouette foreground RGBA8 color |
| `palette_silhouette_bg_rgba` | `paletteSilhouetteBgRgba` | `int[4]` | `[10,16,24,255]` | `[0..255]×4` | Pure silhouette background RGBA8 color |
| `palette_studio_bg_rgba` | `paletteStudioBgRgba` | `int[4]` | `[12,20,28,255]` | `[0..255]×4` | Multi-layer studio background RGBA8 color |

> **Cross-Field Invariants:** `camera_near_cm < camera_far_cm`; if `max_primitive_capacity > 0`, then `default_primitive_capacity <= max_primitive_capacity`.

### 7.2 `Tools/animation_modeling_graph_config.json` (35 Keys)

**Registry Key:** `"Tools/AnimationModelingGraph"`  
**Loader:** `AnimationModelingGraphConfig::loadDefaultConfig(registry)`

| JSON Key | C++ Field | Type | Default | Valid Range | Units / Meaning |
|---|---|---|---|---|---|
| `schema_version` | *(checked)* | `uint32` | `1` | `== 1` | Strict schema revision |
| `max_approved_poses` | `maxApprovedPoses` | `uint32` | `0` | `>= 0` | `ApprovedPoseVault` entry cap (`0` = **unbounded**) |
| `max_tracks` | `maxTracks` | `uint32` | `0` | `>= 0` | `ModelingClip` track cap (`0` = **unbounded**) |
| `max_keys_per_track` | `maxKeysPerTrack` | `uint32` | `0` | `>= 0` | `ModelingTrack` keyframe cap (`0` = **unbounded**) |
| `max_bones` | `maxBones` | `uint32` | `0` | `>= 0` | Vault bone count ceiling (`0` = **unbounded**) |
| `max_evaluated_frames` | `maxEvaluatedFrames` | `uint32` | `0` | `>= 0` | `bakeSampledClip()` frame count ceiling (`0` = **unbounded**) |
| `max_defects_reported` | `maxDefectsReported` | `uint32` | `0` | `>= 0` | Max reported `MotionDefect`s (`0` = **unbounded**, `4096` wrapper buf) |
| `default_sample_rate_hz` | `defaultSampleRateHz` | `float` | `60.0` | `[1.0, 1000.0]` | Default sampling rate for `bakeSampledClip()` (`Hz`) |
| `default_tcb_tension` | `defaultTcbTension` | `float` | `0.0` | `[-1.0, 1.0]` | Default Kochanek-Bartels spline tension propagated into `ModelingTrack::defaultTcb_` (`addKeyframe(..., std::nullopt)` inherits it) |
| `default_tcb_continuity` | `defaultTcbContinuity` | `float` | `0.0` | `[-1.0, 1.0]` | Default Kochanek-Bartels spline continuity propagated into `ModelingTrack::defaultTcb_` |
| `default_tcb_bias` | `defaultTcbBias` | `float` | `0.0` | `[-1.0, 1.0]` | Default Kochanek-Bartels spline bias propagated into `ModelingTrack::defaultTcb_` |
| `default_timing_snap_strength` | `defaultTimingSnapStrength` | `float` | `0.0` | `[0.0, 1.0]` | Default reversible timing-snap S-curve strength (`0` = realism) |
| `default_arc_exaggeration` | `defaultArcExaggeration` | `float` | `0.0` | `[0.0, 2.0]` | Default reversible curvature amplification (`0` = realism) |
| `default_smear_stretch_factor` | `defaultSmearStretchFactor` | `float` | `0.0` | `[0.0, 1.0]` | Default reversible velocity smear-stretch gain (`0` = realism) |
| `default_muscle_pop_gain` | `defaultMusclePopGain` | `float` | `0.0` | `[0.0, 3.0]` | Default reversible muscle activation boost (`0` = realism) |
| `max_smear_stretch_scale` | `maxSmearStretchScale` | `float` | `1.45` | `[1.0, 4.0]` | Hard clamp on directional volume-preserving smear scale |
| `foot_contact_height_threshold_cm` | `footContactHeightThresholdCm` | `float` | `4.0` | `[0.01, 200.0]` | Fallback height above `floorZCm` classifying planted foot (`cm`) |
| `foot_slide_max_step_cm` | `footSlideMaxStepCm` | `float` | `0.45` | `[0.001, 200.0]` | Max planted foot XY slip per frame (`cm`) |
| `foot_slide_max_speed_cm_per_sec` | `footSlideMaxSpeedCmPerSec` | `float` | `18.0` | `[0.01, 5000.0]` | Max planted foot horizontal slip velocity (`cm/s`) |
| `root_height_pop_max_delta_cm` | `rootHeightPopMaxDeltaCm` | `float` | `2.2` | `[0.01, 500.0]` | Max discontinuous root vertical spike/step (`cm`) |
| `root_height_pop_max_accel_cm_s2` | `rootHeightPopMaxAccelCmS2` | `float` | `7500.0` | `[10.0, 1000000.0]` | Max discontinuous root vertical acceleration ($\text{cm/s}^2$) |
| `hinged_waist_min_total_bend_deg` | `hingedWaistMinTotalBendDeg` | `float` | `12.0` | `[0.5, 180.0]` | Minimum total spine bend (`deg`) activating waist-hinge check |
| `hinged_waist_max_share_ratio` | `hingedWaistMaxShareRatio` | `float` | `0.62` | `[0.1, 1.0]` | Max bend share allowed on any single vertebra (`Error` above) |
| `hinged_waist_max_single_joint_deg` | `hingedWaistMaxSingleJointDeg` | `float` | `24.0` | `[1.0, 180.0]` | Max bend angle on any single spine joint (`Warning` above) |
| `limb_overstretch_max_ratio` | `limbOverstretchMaxRatio` | `float` | `0.03` | `[0.0001, 2.0]` | Max bone stretch ratio $(L_{\text{live}}-L_{\text{rest}})/L_{\text{rest}}$ |
| `joint_range_tolerance_deg` | `jointRangeToleranceDeg` | `float` | `1.5` | `[0.0, 90.0]` | Soft degree tolerance added to `AnatomicalJointLimit` bounds |
| `loop_seam_max_pos_jump_cm` | `loopSeamMaxPosJumpCm` | `float` | `2.5` | `[0.001, 500.0]` | Max bone position wrap discontinuity on looping clips (`cm`) |
| `loop_seam_max_rot_jump_deg` | `loopSeamMaxRotJumpDeg` | `float` | `12.0` | `[0.01, 180.0]` | Max bone rotation wrap discontinuity on looping clips (`deg`) |
| `mirrored_timing_min_phase_offset_cycles` | `mirroredTimingMinPhaseOffsetCycles` | `float` | `0.08` | `[0.001, 0.49]` | Min bilateral phase offset (`cycles`) expected on alternating limbs |
| `mirrored_timing_max_zero_lag_corr` | `mirroredTimingMaxZeroLagCorr` | `float` | `0.85` | `[0.0, 0.9999]` | Max zero-lag correlation before flagging robotic lockstep |
| `mirrored_timing_min_motion_cm` | `mirroredTimingMinMotionCm` | `float` | `2.0` | `[0.01, 500.0]` | Minimum RMS limb motion (`cm`) required before mirror check runs |
| `offline_html_default_width` | `offlineHtmlDefaultWidth` | `uint32` | `1280` | `[320, 7680]` | Default main `<canvas>` width in exported offline HTML5 (`px`) |
| `offline_html_default_height` | `offlineHtmlDefaultHeight` | `uint32` | `720` | `[240, 4320]` | Default main `<canvas>` height in exported offline HTML5 (`px`) |
| `contact_sheet_panel_width` | `contactSheetPanelWidth` | `uint32` | `320` | `[120, 2048]` | Individual pose tile width in exported SVG contact sheet (`px`) |
| `contact_sheet_panel_height` | `contactSheetPanelHeight` | `uint32` | `300` | `[120, 2048]` | Individual pose tile height in exported SVG contact sheet (`px`) |

### 7.3 `Tools/character_workbench_config.json` (14 Keys)

**Registry Key:** `"Tools/CharacterWorkbench"`  
**Loader:** `CharacterWorkbenchConfig::loadDefaultConfig(registry)`

| JSON Key | C++ Field | Type | Default | Valid Range | Units / Meaning |
|---|---|---|---|---|---|
| `schema_version` | *(checked)* | `uint32` | `1` | `== 1` | Strict schema revision |
| `default_ortho_half_height_cm` | `defaultOrthoHalfHeightCm` | `float` | `115.0` | `[0.1, 100000.0]` | Orthographic blocking view half-height (`cm`) |
| `default_camera_distance_cm` | `defaultCameraDistanceCm` | `float` | `320.0` | `[0.1, 1000000.0]` | Default workbench camera stand-off (`cm`) |
| `default_fov_deg` | `defaultFovDeg` | `float` | `42.0` | `[1.0, 175.0]` | Perspective 3/4 view vertical FOV (`deg`) |
| `camera_near_cm` | `cameraNearCm` | `float` | `1.0` | `[0.01, 10000.0]` | Camera near clip (`cm`, strictly `< camera_far_cm`) |
| `camera_far_cm` | `cameraFarCm` | `float` | `5000.0` | `[10.0, 10000000.0]` | Camera far clip (`cm`) |
| `grid_extent_cm` | `gridExtentCm` | `float` | `160.0` | `[1.0, 100000.0]` | Ground proportion grid half-extent (`cm`) |
| `grid_major_step_cm` | `gridMajorStepCm` | `float` | `20.0` | `[0.1, 10000.0]` | Ground proportion grid line spacing (`cm`) |
| `head_unit_height_cm` | `headUnitHeightCm` | `float` | `22.5` | `[0.5, 1000.0]` | Vertical anatomical proportion ruler unit (`1 head = 22.5 cm`) |
| `proportion_ruler_head_units` | `proportionRulerHeadUnits` | `uint32` | `8` | `[1, 64]` | Number of head-unit ruler ticks (`8 × 22.5 = 180 cm`) |
| `joint_warn_threshold` | `jointWarnThreshold` | `float` | `0.70` | `[0.01, 10.0]` | Joint utilization ratio transitioning green → amber (`< error`) |
| `joint_error_threshold` | `jointErrorThreshold` | `float` | `0.95` | `[0.02, 100.0]` | Joint utilization ratio triggering red & `3.0 cm` alert sphere |
| `socket_axis_length_cm` | `socketAxisLengthCm` | `float` | `12.0` | `[0.1, 10000.0]` | RGB socket basis gizmo arrow length (`cm`) |
| `max_pose_book_entries` | `maxPoseBookEntries` | `uint32` | `128` | `[0, 1000000]` | Soft `PoseBook` capacity (`0` = **unbounded**) |

### 7.4 Curated Subsystem, Pack, Authoring & Catalog Presets Touching `Tools/`

| Preset ID & Path | Layer | Modules Overridden | Key Verified Overrides & Use Case |
|---|---|---|---|
| `Subsystems/AnimationModeling/BalletBlocking_StrictRealism` | L5 | Wireframe + ModelingGraph | `ortho_half_height=110`, `capsule_ring_segments=16`, `capsule_stations=4`, `aa=1.15`, `foot_slide_max_step=0.25 cm` (`12 cm/s`), `root_pop=1.6 cm`, `waist_share=0.55`, `overstretch=0.015`, `rom_tol=0.5°`, `loop_jump=1.5 cm / 8°`, `mirror_phase=0.10`, all stylization pinned `0.0` |
| `Subsystems/AnimationModeling/StylizedAction_SmearAndArcs` | L5 | Wireframe + ModelingGraph | Bold lines (`motion_arc=0.85`, `tick=3.4`), `tcb_tension=0.25`, `timing_snap=0.45`, `arc_exaggeration=0.35`, `smear_stretch=0.28` (`max_scale=1.65`), `muscle_pop=0.55`, relaxed `overstretch=0.12` for intentional smear frames |
| `Subsystems/Interactive/BlockingStudio_WireframeAndGraph` | L4 | All 3 Tools configs | `32768` prims, `6` panels, `384` arc samples, `foot_slide=0.35 cm`, `contact_sheet=360×320`, `max_pose_book=256`, `joint_warn/err=0.68/0.92` |
| `Packs/GameplayAudioAndTech/NavAnimAndRigging/FastPrototyping_CharacterWorkbench` | L4 | All 3 Tools + AutoRig | `32768` prims, `512` arc samples, `aa=1.0`, `foot_slide=0.30 cm`, `loop=1.5 cm / 8°`, `socket_axis=14.0 cm`, `max_pose_book=512` |
| `Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Accessibility_Deuteranopia_UI` | L5 | Wireframe + UI | Okabe-Ito colorblind-safe wireframe palette: center `[245,245,250]`, left sky-blue `[0,158,235]`, right vivid-gold `[240,180,20]` |
| `Subsystems/Interactive/DevTools_PerfettoAndDebugDraw` / `Authoring/HeroCharacter_12Weights_HighBone` | L4/L5 | `CharacterWorkbench` | `max_pose_book_entries=512`, strict `joint_warn=0.65`, `joint_error=0.90–0.92` |
| **28 Catalog Presets (`Catalog/AnimationRiggingAndBio/...`)** | L5 | `Wireframe_*` (`12`), `AnimGraphModel_*` (`10`), `Workbench_*` (`6`) | Ready-to-apply specialized profiles: `Wireframe_6PanelMultiAngle_4K`, `Wireframe_SilhouetteRead_HighContrast`, `Wireframe_PrintLightBg_Sheet`, `Wireframe_HandsAndFeet_Zoomed`, `Wireframe_ColossusScale_Wide`, `AnimGraphModel_StrictZeroSlide` (`0.12 cm`), `AnimGraphModel_HingedWaistAudit` (`0.42` share), `AnimGraphModel_4KOfflineHtml` (`2560×1440`), `Workbench_Giant10Head_Colossus` (`38 cm` × `10` heads) |

**CLI One-Liner Preset Stacking (Zero C++ Changes):**
```bash
export ORRA_CONFIG_OVERRIDES="OrraMetal/Engine/Presets/Subsystems/AnimationModeling/BalletBlocking_StrictRealism:OrraMetal/Engine/Presets/Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Accessibility_Deuteranopia_UI"
```

---

## 8. Complete C++20 & Metal Shader API Reference Catalog

### 8.1 `AnatomicalWireframeStudio.{h,hpp,metal}` (`namespace engine::tools::modeling`)

| Symbol | Kind | Hot Allocs | Signature / Role |
|---|---|---|---|
| `packWireRgba8` / `packWireLayerFlags` / `packWireRadiusCm` / `unpackWireRgba8Float` | Inline ABI | `0` | Exact bit-packing between C++20 host and Metal 3.1 shader |
| `computeConvexSupportHull2D` / `isPointInConvexPolygon2D` | Free `inline` | **`0`** (reserved) | Andrew's monotone-chain 2D convex support polygon & signed-margin containment test |
| `muscleActivationHeatmapRgba` | Free `inline` | `0` | Maps live `(activation, strain)` → slate-indigo → crimson → hot gold |
| `AnatomicalWireframeStudio::beginFrame` / `finalizePrimitives` | Methods | **`0`** | Zero-alloc frame reset and contiguous `[volumetric | overlay]` packing |
| `AnatomicalWireframeStudio::makeCamera` / `makeContactSheetPanels` | Methods | `0` / init | Builds any of 7 `StudioViewKind`s (`Tracking`/`FixedWorld`) or `Single`/`Quad2x2`/`SixPane3x2` panels |
| `emitGroundGrid` / `emitVolumetricCage` / `emitSkeletalLandmarks` / `emitMuscleAndTendonFibers` / `emitContactsAndSupport` / `emitMotionArcsAndSpacing` | Emitters | **`0`** | Populates all 6 anatomical layers as `32 B` `WireframePrimitiveGpu` instances |
| `MetalWireframeStudioRenderer::initialize` / `encodeRenderPass` / `renderPanels` / `renderPanelsAsync` / `readbackRgba8` | Obj-C++ GPU | `0` (`encode`) | Compiles split pipelines, manages Private `RGBA8` + Memoryless `Depth16`, embeds in active `MTLCommandBuffer` |
| `wireframePrimitiveVertex` / `wireframeVolumetricFragment` / `wireframeOverlayFragment` | Metal shaders | GPU | 6-vertex instanced analytical SDF quad expansion (`buffer(0..1)`), depth-writing capsule vs. discard-free HSR overlay/silhouette |

### 8.2 `AnimationModelingGraph.hpp` (`namespace engine::tools::modeling`)

| Symbol | Kind | Hot Allocs | Signature / Role |
|---|---|---|---|
| `computeApprovedPoseCrc32` | Free `inline` | `0` | Deterministic IEEE 802.3 CRC32 over canonicalized `-0.0f -> +0.0f` pose transforms |
| `ApprovedPoseVault::approvePose` / `get` / `findByName` / `verifyIntegrity` / `verifyAllIntegrity` | Methods | Init / `0` | Immutable CRC32-signed baseline vault (no mutable accessors exposed) |
| `ModelingTrack::addApprovedAnchor` / `addKeyframe` / `editBreakdownBone` / `setStylization` | Methods | Init / `0` | Anchors immutable vault poses (`ApprovedPoseImmutable` guard on edits) & configures reversible stylization |
| `ModelingTrack::evaluateAtTime` / `ModelingClip::evaluateAtTime` | Methods | **`0`** | `< 5 µs` TCB cubic Hermite + Shoemake Squad + reversible stylization + FK pose evaluation |
| `ModelingClip::bakeSampledClip` | Method | Bake | Densifies track at `sampleRateHz` into `SampledMotionClip` with phase labels & explicit contacts |
| `auditMotionClipInto` / `auditMotionClip` | Free `inline` | **`0`** (`Into`) | Deterministic 7-defect biomechanical scanner (`FootSlide`, `RootHeightPop`, `HingedLumbarWaist`, `LimbOverstretch`, `JointRangeViolation`, `LoopSeamJump`, `MirroredRoboticTiming`) |
| `exportOfflineReviewHtml` / `exportContactSheetSvg` / `writeTextArtifactFile` | Exporters | Export | Emits zero-URL interactive HTML5 `<canvas>` studio + dual-row numbered SVG contact sheet |

### 8.3 `CharacterWorkbench.hpp` (`namespace engine::tools`)

| Symbol | Kind | Hot Allocs | Signature / Role |
|---|---|---|---|
| `CharacterWorkbench::makeCameraPreset` / `makeMultiAngleQuadView` | Methods | `0` | Builds 7 camera presets (`TrueSideView`..`MultiAngleWireframe`) or synchronized `2×2` quad view |
| `CharacterWorkbench::jointViolationHeatmapColor` / `skinWeightHeatmapColor` | Methods | `0` | Green→Amber→Red joint utilization & Blue→Cyan→Green→Yellow→Red skin weight colormaps |
| `CharacterWorkbench::emitOverlays` | Method | **`0`** | Emits grid, head-unit ruler, skeleton/joint heatmap, overflow-aware skin heatmap, hitboxes, sockets & CoM into `DebugDraw` |
| `PoseBook::captureSnapshot` / `approvePose` / `addProposedTransition` / `exportComparisonStripJson` / `Csv` | Methods | Authoring | Strictly isolates immutable `ApprovedPoseRecord`s from numbered `ProposedTransitionRecord` strips |

---

## 9. Compilable End-to-End C++20 & Objective-C++/Metal Production Recipes

All recipes below compile against `OrraMetal/Engine/Tools/`, `Engine/Core/`, `Engine/Animation/`, `Engine/Geometry/`, and `Engine/Rigging/` with `-std=c++20 -O3 -Wall -Wextra -Werror`.

### 9.1 Recipe 1 — Quick-Start: `ApprovedPoseVault`, Non-Destructive `ModelingClip`, Reversible Stylization & 7-Detector Audit

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Tools/AnimationModelingGraph.hpp"

#include <cstdio>
#include <vector>

bool authorAndAuditTransition(
	const engine::animation::SkeletonData& skel,
	const engine::animation::PoseBuffer& idlePose,
	const engine::animation::PoseBuffer& apexPose,
	const engine::animation::PoseBuffer& landPose,
	const engine::tools::modeling::AuditRigSpec& auditSpec,
	uint32_t rootBone ) {

	using namespace engine::core;
	using namespace engine::tools::modeling;

	// 1. Load strict mirrored config (unbounded defaults: max_approved_poses = 0, etc.).
	ConfigRegistry reg{};
	auto gRes = AnimationModelingGraphConfig::loadDefaultConfig( reg );
	if ( !gRes ) {
		std::fprintf( stderr, "Config error: %s\n", gRes.error().format().c_str() );
		return false;
	}
	const AnimationModelingGraphConfig& cfg = *gRes.value();

	// 2. Register immutable CRC32-signed reference poses in ApprovedPoseVault.
	ApprovedPoseVault vault( cfg );
	auto idIdle = vault.approvePose( "idle_key", "locomotion",
									 PoseSnapshot::fromPoseBuffer( idlePose, idlePose.modelPos( rootBone ) ),
									 PosePhaseLabel::ApprovedKey );
	auto idApex = vault.approvePose( "leap_apex", "jump",
									 PoseSnapshot::fromPoseBuffer( apexPose, apexPose.modelPos( rootBone ) ),
									 PosePhaseLabel::Passing );
	auto idLand = vault.approvePose( "leap_land", "jump",
									 PoseSnapshot::fromPoseBuffer( landPose, landPose.modelPos( rootBone ) ),
									 PosePhaseLabel::Contact );
	if ( !idIdle || !idApex || !idLand ) {
		return false;
	}

	// 3. Build non-destructive ModelingTrack anchoring vault keys + editable breakdown.
	ModelingTrack track( "BodyPrimary", skel.boneCount(), cfg, /*looping=*/false );
	(void)track.addApprovedAnchor( vault, idIdle.value(), 0.00f, 0u, PosePhaseLabel::Anticipation, {}, true, true );
	(void)track.addApprovedAnchor( vault, idApex.value(), 0.45f, 27u, PosePhaseLabel::Passing, {}, false, false );
	(void)track.addApprovedAnchor( vault, idLand.value(), 0.90f, 54u, PosePhaseLabel::Contact, {}, true, true );

	// Attempting to mutate an approved anchor fails cleanly with ApprovedPoseImmutable:
	auto guarded = track.editBreakdownBone( 0u, rootBone, engine::core::V3{ 0.f, 0.f, 120.f },
											engine::animation::Quat::identity(), {} );
	if ( guarded || guarded.error() != ModelingError::ApprovedPoseImmutable ) {
		return false;
	}

	// 4. Explore reversible stylization without altering any stored keyframe or vault digest!
	track.setStylization( StylizationModifier{ /*snap=*/0.45f, /*arc=*/0.35f, /*smear=*/0.28f, /*pop=*/0.55f } );
	// ...preview in studio, then revert to pure physical realism (bit-exact parity!):
	track.setStylization( StylizationModifier{ 0.0f, 0.0f, 0.0f, 0.0f } );

	ModelingClip clip( "Leap Blocking Study", "TCB/Squad Non-Destructive Pass", cfg );
	(void)clip.addTrack( std::move( track ) );

	// 5. Bake at 60 Hz & execute all 7 biomechanical defect detectors (0 hot allocs via scratch).
	auto baked = clip.bakeSampledClip( skel, 60.0f, rootBone, /*muscleCount=*/6u );
	if ( !baked ) {
		return false;
	}
	const MotionAuditReport report = auditMotionClip( skel, baked.value(), auditSpec, cfg );
	std::printf( "Audit scanned %u frames x %u bones -> %zu defect(s); vault CRC32 intact=%s\n",
				 report.framesScanned, report.bonesScanned, report.defects.size(),
				 vault.verifyAllIntegrity() ? "YES" : "NO" );
	return report.isClean() && vault.verifyAllIntegrity();
}
```

### 9.2 Recipe 2 — Live 40-Core Metal 6-Pane Contact Sheet + Pure Silhouette Pass (`Objective-C++`)

```objc
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#include "Engine/Tools/AnatomicalWireframeStudio.hpp"
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"

void renderLiveSynchronizedSixPaneBlockingSheet(
	id<MTLCommandBuffer> frameCmdBuf,
	engine::tools::modeling::MetalWireframeStudioRenderer& renderer,
	engine::tools::modeling::AnatomicalWireframeStudio& studio,
	const engine::animation::SkeletonData& skel,
	const engine::animation::PoseBuffer& livePose,
	const engine::tools::modeling::AnatomicalLandmarkSpec& landmarks,
	std::span<const engine::tools::modeling::VolumetricCapsuleSpec> capsules,
	std::span<const engine::tools::modeling::MuscleFiberSample> muscles,
	std::span<const engine::tools::modeling::ContactSample> contacts,
	std::span<const engine::tools::modeling::MotionArcTrack> arcs,
	uint32_t pelvisBone,
	bool fixedWorldCamera ) {

	using namespace engine::tools::modeling;

	// 1. Emit all 6 anatomical layers with 0 steady-state heap allocations.
	bool comInsideSupport = false;
	const engine::core::V3 pelvisPos = livePose.modelPos( pelvisBone );
	studio.beginFrame();
	studio.emitGroundGrid( pelvisPos );
	studio.emitVolumetricCage( livePose, capsules );
	studio.emitSkeletalLandmarks( skel, livePose, landmarks );
	studio.emitMuscleAndTendonFibers( livePose, muscles );
	studio.emitContactsAndSupport( contacts, pelvisPos, &comInsideSupport );
	studio.emitMotionArcsAndSpacing( arcs );

	// 2. Plan synchronized 6-pane sheet (Side, Front, 3/4, Rear, Top, Silhouette) @ 1920x1080.
	const engine::core::V3 subjectCenter{ pelvisPos.x, pelvisPos.y, 90.0f };
	const CameraFollowMode follow = fixedWorldCamera ? CameraFollowMode::FixedWorld : CameraFollowMode::Tracking;
	const auto sixPanels = studio.makeContactSheetPanels(
		ContactSheetLayout::SixPane3x2, 1920u, 1080u, subjectCenter, follow, { 0.f, 0.f, 90.f } );

	// 3. Embed directly into the active frame MTLCommandBuffer (1 pass, Private RGBA8 + Memoryless Depth16!).
	std::string err;
	(void)renderer.encodeRenderPass( frameCmdBuf, studio, sixPanels, 1920u, 1080u,
									 /*uploadPrimitives=*/true, &err );
}
```

### 9.3 Recipe 3 — Live Preset Stacking, Hot-Reload & Unbounded Capacity Override

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Tools/AnatomicalWireframeStudio.hpp"
#include "Engine/Tools/AnimationModelingGraph.hpp"
#include "Engine/Tools/CharacterWorkbench.hpp"

bool stackBlockingPresetsAndLiftCaps( engine::core::ConfigRegistry& reg ) {
	using namespace engine::core;
	using namespace engine::tools;
	using namespace engine::tools::modeling;

	// 1. Load all 3 base Tools configs so reloadAllModified() tracks them.
	if ( !AnatomicalWireframeStudioConfig::loadDefaultConfig( reg ) ||
		 !AnimationModelingGraphConfig::loadDefaultConfig( reg ) ||
		 !CharacterWorkbenchConfig::loadDefaultConfig( reg ) ) {
		return false;
	}

	// 2. Stack Ballet strict realism + Deuteranopia colorblind-safe wireframe palette!
	(void)PresetLibrary::discover( "OrraMetal/Engine/Presets" );
	auto stackRes = PresetLibrary::applyStack( reg, {
		"Subsystems/AnimationModeling/BalletBlocking_StrictRealism",
		"Packs/GameplayAudioAndTech/CoreStreamingNetAndAccessibility/Accessibility_Deuteranopia_UI",
	} );
	if ( !stackRes ) {
		return false;
	}

	// 3. Programmatically lift to 262,144 wireframe primitives & 16 panels for ultra-wide 4K reviews.
	reg.setEngineOverrideJson(
		"Tools/AnatomicalWireframeStudio",
		R"({"default_primitive_capacity": 262144, "max_primitive_capacity": 0, "max_panels": 16})" );
	const ReloadAllSummary summary = reg.reloadAllModified();
	return summary.errors.empty();
}
```

### 9.4 Recipe 4 — Exporting Cold-Offline Portable HTML5 + Numbered SVG Review Bundle (Zero Network Dependencies)

```cpp
#include "Engine/Tools/AnimationModelingGraph.hpp"

#include <cstdio>

bool exportPortableDirectorReviewPackage(
	const engine::tools::modeling::SampledMotionClip& clip,
	const engine::tools::modeling::ApprovedPoseVault& vault,
	const engine::tools::modeling::MotionAuditReport& auditReport,
	const engine::tools::modeling::AnatomicalWireframeStudioConfig& studioCfg,
	const engine::tools::modeling::AnimationModelingGraphConfig& graphCfg,
	std::vector<engine::tools::modeling::ReviewBoneMetadata> boneMeta,
	std::vector<engine::tools::modeling::ReviewMuscleLink> muscles,
	std::vector<uint32_t> motionArcBones,
	uint32_t rootBone ) {

	using namespace engine::tools::modeling;

	OfflineReviewBundleInput bundle{};
	bundle.clip = &clip;
	bundle.vault = &vault;
	bundle.auditReport = &auditReport;
	bundle.studioCfg = &studioCfg;
	bundle.bones = std::move( boneMeta );
	bundle.muscles = std::move( muscles );
	bundle.motionArcBones = std::move( motionArcBones );
	bundle.floorZCm = 0.0f;
	bundle.rootBone = rootBone;
	// Leave bundle.poseMarks empty to auto-distribute #1..#6 across clip frames, or author explicit marks:
	const uint32_t lastF = uint32_t( clip.frames.size() - 1u );
	bundle.poseMarks = {
		ReviewPoseMark{ 1u, 0u, PosePhaseLabel::Anticipation, "Anticipation" },
		ReviewPoseMark{ 2u, lastF / 5u, PosePhaseLabel::Transfer, "Transfer" },
		ReviewPoseMark{ 3u, ( 2u * lastF ) / 5u, PosePhaseLabel::Passing, "Passing" },
		ReviewPoseMark{ 4u, ( 3u * lastF ) / 5u, PosePhaseLabel::Contact, "Contact" },
		ReviewPoseMark{ 5u, ( 4u * lastF ) / 5u, PosePhaseLabel::FollowThrough, "Follow-Through" },
		ReviewPoseMark{ 6u, lastF, PosePhaseLabel::Recovery, "Recovery" },
	};

	const std::string html = exportOfflineReviewHtml( bundle, graphCfg );
	const std::string svg = exportContactSheetSvg( bundle, graphCfg );
	auto wHtml = writeTextArtifactFile( "Saved/OrraMetal/BlockingReview_Offline.html", html );
	auto wSvg = writeTextArtifactFile( "Saved/OrraMetal/BlockingReview_ContactSheet.svg", svg );
	if ( !wHtml || !wSvg ) {
		return false;
	}
	std::printf( "Exported cold-offline bundle: HTML=%zu B (0 external URLs), SVG=%zu B\n",
				 wHtml.value(), wSvg.value() );
	return true;
}
```

### 9.5 Recipe 5 — `CharacterWorkbench` Live `DebugDraw` Rigging Audit + Isolated `PoseBook` Strip Export

```cpp
#include "Engine/Tools/CharacterWorkbench.hpp"

void inspectRigInLiveViewportAndRecordStrip(
	engine::telemetry::DebugDraw& dd,
	const engine::tools::CharacterWorkbench& wb,
	engine::tools::PoseBook& poseBook,
	const engine::animation::SkeletonData& skel,
	const engine::animation::PoseBuffer& pose,
	std::span<const engine::tools::BoneSideTag> boneSides,
	std::span<const float> jointViolationRatios,
	const engine::geometry::EditableMesh* mesh,
	const engine::geometry::FittedColliderSet* hitboxes,
	std::span<const engine::tools::SocketGizmo> sockets,
	const engine::core::V3& comCm,
	const engine::rigging::SupportPolygon& supportPoly,
	int32_t leftFootBone, int32_t rightFootBone ) {

	using namespace engine::tools;

	// 1. Emit live overlays with 0 heap allocs (including overflow-aware 12-weight skin heatmap on bone 7).
	WorkbenchOverlayOptions opts{};
	opts.drawAnatomicalGrid = true;
	opts.drawSkeleton = true;
	opts.drawJointLimitHeatmap = true;
	opts.drawSkinWeightHeatmap = ( mesh != nullptr );
	opts.skinHeatmapBoneIndex = 7; // Inspects inline + extraInfluences up to bone 65,535!
	opts.drawHitboxes = true;
	opts.drawSockets = true;
	opts.drawComAndSupport = true;
	opts.floorZCm = 0.0f;

	wb.emitOverlays( dd, skel, pose, opts, boneSides, jointViolationRatios,
					 mesh, hitboxes, sockets, &comCm, &supportPoly );

	// 2. Capture immutable approved pose baseline + proposed transition strip in PoseBook.
	auto snap = PoseBook::captureSnapshot( 0u, "idle_baseline", BlockingPhase::ApprovedKey,
										   pose, comCm, 0.12f, leftFootBone, rightFootBone );
	if ( auto id = poseBook.approvePose( "idle_baseline", std::move( snap ) ); id ) {
		std::vector<PoseSnapshotRecord> frames;
		frames.push_back( PoseBook::captureSnapshot( 12u, "step_transfer", BlockingPhase::Transfer,
													 pose, comCm, 0.24f, leftFootBone, rightFootBone ) );
		if ( auto trId = poseBook.addProposedTransition( "idle_to_walk", id.value(), 0u, std::move( frames ) ); trId ) {
			const std::string csv = poseBook.exportComparisonStripCsv( trId.value() );
			const std::string json = poseBook.exportComparisonStripJson( trId.value() );
			(void)csv;
			(void)json;
		}
	}
}
```

---

## 10. Automated Verification Matrix (`tests/FrontierAnimationModelingTest.mm`), Invariants & Troubleshooting Runbook

### 10.1 Complete 5-Suite Automated Verification & Negative-Control Matrix (`FrontierAnimationModelingTest.mm`)

| Suite | Subsystem Under Test | Enforced Gates & Verified Artifacts | Adversarial Negative Controls |
|---|---|---|---|
| **Suite 0** | Mirrored Configs, Upward Overrides & Curated Presets | Loads `anatomical_wireframe_studio_config.json` & `animation_modeling_graph_config.json`; upward override lifts to `262,144` prims, `16` panels, `50,000` poses, `200,000` frames; strict manifest + schema audit on `BalletBlocking_StrictRealism` & `StylizedAction_SmearAndArcs`; `PresetLibrary::applyStack` + `resetToDefaults` | Rejects `UnknownKey`, `SchemaVersionMismatch` (`99`), inverted `camera_near_cm (6000) >= camera_far_cm (5000)`, and `default_tcb_tension = 2.5` outside `[-1, 1]` |
| **Suite 1** | `ApprovedPoseVault`, `ModelingTrack`/`Clip`, Reversible Stylization | `4/4` CRC32 digests invariant after aggressive breakdown edits & stylization; stylization visibly reshapes mid-transition (`> 0.25 cm`) while keeping exact approved apex anchor (`< 1e-3 cm`); reverting stylization to `0` restores exact realism (`< 1e-5 cm`); `2,000` evals: **`0` steady-state allocs**, **`< 5.0 µs` p50**, unit-norm Squad quaternions (`< 1e-4`) | Duplicate approval name fails with `DuplicateName`; calling `editBreakdownBone()` on an approved anchor key fails loudly with `ApprovedPoseImmutable` |
| **Suite 2** | Automated 7-Detector Biomechanical Defect Auditor | Clean 60-frame alternating walk baseline triggers **`0` defects** with **`0` heap allocations** in `auditMotionClipInto()` | **7/7 injected negative controls caught at exact kind & frameIndex:** `FootSlide@F12` (`+3.5 cm`), `RootHeightPop@F24` (`+7.5 cm`), `HingedLumbarWaist@F18` (`30°` in `lumbar1`), `LimbOverstretch@F31` (`+18%` shin), `JointRangeViolation@F39` (`145°` neck twist), `LoopSeamJump@F59` (`+9.5 cm` / `42°`), `MirroredRoboticTiming@F15` (lockstep feet) |
| **Suite 3** | Live Apple M5 Max 40-Core Metal Wireframe Studio (`AnatomicalWireframeStudio.metal`) | Strict `-Werror` Metal compile (`AnatomicalWireframeStudio.metallib`, `23,645 B`); `> 400` primitives, `0` drops, **`0` steady-state emit allocs**; CoM inside dual-foot support; GPU RGBA8 pixel proof of cyan Left (`> 250 px`), coral Right (`> 250 px`), gold Spine (`> 200 px`), hot Muscle (`> 40 px`), MotionArcs-only toggle (`> 500 px`), `SixPane3x2` all 6 tiles lit (`> 1,500 px` each); `1080p` OrthoSide **`< 0.15 ms` p50**, `1080p` Silhouette **`< 0.15 ms` p50**; **`>= 10×` less VRAM** vs `220 MiB` UE 5.9 | Pure `SilhouetteOnly` pass audited across all `2,073,600` pixels: **`0` chromatic contamination pixels** (`max(r,g,b) - min(r,g,b) > 28` == `0`!) |
| **Suite 4** | Cold-Offline HTML5 + Numbered SVG Export | Verified on disk: `FrontierOfflineWireframeReview.html` (`43,232 B`) with `<!DOCTYPE html>`, `<canvas>`, `orra-motion-payload`, camera/silhouette buttons, `0.1x..2.0x` scrubber; `FrontierPoseContactSheet.svg` (`63,714 B`) with `#1 F000`..`#6 F059`, `Anticipation`..`Recovery`, `Ortho Side` + `3/4` rows | Rejects any `http://` or `https://` URL, rejects any `NaN` or `Infinity` token; auditing defective `FootSlide` clip verified to inject inline `[!] FootSlide` banner into SVG |

### 10.2 Defect Diagnostics, Failure Modes & Studio Troubleshooting Runbook

| Symptom / Failure Mode | Root Cause | Exact Diagnostic & Remediation |
|---|---|---|
| **`FootSlide` false positives on airborne foot passing low over ground** | `SampledMotionFrame::hasExplicitContacts` is `false`, so detector falls back to height check `z <= floorZ + foot_contact_height_threshold_cm` (`4.0 cm`). | Set `hasExplicitContacts = true` and populate `leftFootContact` / `rightFootContact` from stance keys or physics ground sensors, or tighten `foot_contact_height_threshold_cm` to `2.5–3.0 cm` (as in `BalletBlocking_StrictRealism`). |
| **`RootHeightPop` misses a genuine 1-frame step or fires during fast jumps** | In `StylizedAction_SmearAndArcs`, deliberate snappy jumps can exceed `7500 cm/s^2`; conversely, a very high `root_height_pop_max_delta_cm` hides real IK floor-snap pops. | Inspect `measuredValue` in `MotionDefect::message()`. Use `BalletBlocking_StrictRealism` (`1.6 cm`, `6200 cm/s^2`) for grounded realism, or `StylizedAction_SmearAndArcs` (`3.2 cm`, `9800 cm/s^2`) / `AnimGraphModel_120fpsSlowMoEval` (`12000 cm/s^2`) for exaggerated/high-fps arcs. |
| **`HingedLumbarWaist` fails even when spine looks arched** | All torso bend was authored on one bone (`lumbar1`) instead of distributed across `spec.spineBones` (`lumbar1`, `lumbar2`, `thorax`, `neck`), causing `maxJointDeg / totalBendDeg > 0.62`. | Redistribute flexion/extension smoothly across all segments in `spec.spineBones` (e.g., `25%` per segment across 4 vertebral joints, or couple `AnatomicalSkeletonRig::solveSpineAndBreathing()`). |
| **`LimbOverstretch` fires during intentional stylized smear frames** | `StylizationModifier::smearStretchFactor > 0` elongates fast-moving segments beyond the strict `0.03` (`3%`) realism tolerance. | Either revert `smearStretchFactor` to `0.0f` during the realism audit pass, or apply `StylizedAction_SmearAndArcs` which lifts `limb_overstretch_max_ratio` to `0.12` (`12%`). |
| **`MirroredRoboticTiming` flags symmetrical two-legged jumps** | `BilateralLimbPair::expectAlternating` was left `true` for a symmetric action (vertical leap / squat / double-arm brace) instead of an alternating gait (walk / run / climb). | Set `BilateralLimbPair::expectAlternating = false` for intentionally symmetric bilateral actions; keep `true` for walks, runs, sprints, and alternating climbs. |
| **Wireframe primitives silently clipped (`droppedPrimitives() > 0`)** | `max_primitive_capacity` was set to a tight non-zero cap below total emitted primitives across 6 layers. | Set `max_primitive_capacity: 0` (unbounded dynamic growth) and raise `default_primitive_capacity` (e.g., `32768` or `65536`) to eliminate even one-time buffer growth. |
| **Chromatic lines appear inside `SilhouetteOnly` panel** | Custom primitive accidentally set `kPrimFlagSilhouette` on a bone/grid/arc line, or caller rendered with `silhouetteOnly = false` and only cleared non-cage layers. | Set `kPrimFlagSilhouette` **only** on `kPrimVolumetricCapsule` geometry and use `StudioViewKind::SilhouetteOnly` (or `studio.setSilhouetteOnly(true)`) so `MetalWireframeStudioRenderer` routes exclusively through the monochrome `overlayPipe_` (`depthSilhouette_`). |
| **`editBreakdownBone()` returns `ModelingError::ApprovedPoseImmutable`** | Index points to a keyframe registered via `addApprovedAnchor()` (`approvedPoseId != 0`). | Never overwrite approved baselines—insert a separate editable breakdown keyframe via `addKeyframe()` (with `approvedPoseId = 0`, `isBreakdown = true`) and refine the transition around the immutable anchors! |
| **Offline HTML review fails cold-offline QA check** | Manual post-processing injected an external font, analytics tag, or CDN script URL into the exported HTML. | Always serve raw output of `exportOfflineReviewHtml()` untouched; assert `html.find("http://") == npos && html.find("https://") == npos` in CI. |

---

## 11. Complete 28-Preset Catalog Reference & Detailed Offline Artifact Schemas

### 11.1 Complete Tools Catalog Matrix (`Catalog/AnimationRiggingAndBio/{Wireframe,AnimGraphModel,Workbench}_*`)

All 28 specialized catalog entries in `OrraMetal/Engine/Presets/Catalogs/AnimationRiggingAndBio.preset_catalog.json` can be applied singly via `PresetLibrary::apply(registry, id)` or stacked cleanly with Layer-4/Layer-5 subsystem presets:

| Domain Group | Catalog Preset ID (`Catalog/AnimationRiggingAndBio/...`) | Exact Key Overrides Applied |
|---|---|---|
| **Wireframe (`12`)** | `Wireframe_TrueSideOrtho_1080p` | `1920×1080`, `max_panels=1`, `ortho_half_height=110`, `grid_step=10`, `layer_mask=31` |
| | `Wireframe_6PanelMultiAngle_4K` | `default_primitive_capacity=65536`, `3840×2160`, `max_panels=6`, `capsule_ring_segments=20` |
| | `Wireframe_SilhouetteRead_HighContrast` | `default_silhouette_only=true`, `sil_fg=[255,255,255,255]`, `sil_bg=[6,8,12,255]`, `aa_feather_px=1.0` |
| | `Wireframe_MuscleTendon_Anatomy` | `muscle_fiber_radius=1.1`, `tendon_segment_radius=0.85`, `bone_line_radius=0.4`, `layer_mask=63` |
| | `Wireframe_MotionArcs_24fps` | `motion_arc_radius=0.85`, `spacing_tick_length=4.2`, `max_motion_arc_samples=512` |
| | `Wireframe_GRF_ContactAudit` | `grf_arrow_scale_cm_per_n=0.07`, `contact_disc_radius_cm=9.5`, `grid_step_cm=15.0` |
| | `Wireframe_ColorblindSafe_Palette` | Okabe-Ito: `center=[240,228,66]`, `left=[0,158,230]`, `right=[213,94,0]`, `tendon=[248,250,255]` |
| | `Wireframe_PrintLightBg_Sheet` | Print-friendly light paper background `[244,244,240]`, dark silhouette `[18,22,28]`, charcoal center |
| | `Wireframe_HandsAndFeet_Zoomed` | Close-up framing: `ortho_half_height=38`, `cam_dist=110`, `bone=0.25`, `joint=0.65`, `axis=4.0` |
| | `Wireframe_MacroFace_Gizmos` | Facial macro rig view: `ortho_half_height=22`, `cam_dist=75`, `bone=0.15`, `joint=0.35`, `axis=2.8` |
| | `Wireframe_ColossusScale_Wide` | Giant boss framing: `ortho_half_height=420`, `cam_dist=950`, `far=25000`, `grid=800/50`, `bone=1.6` |
| | `Wireframe_Lean720p_FastPreview` | Ultra-light `8192` prims, `1280×720`, `max_panels=2`, `capsule_ring_segments=8` |
| **Modeling Graph (`10`)** | `AnimGraphModel_StrictZeroSlide` | `foot_contact_height=3.0`, `foot_slide_max_step=0.12 cm`, `speed=5.0 cm/s`, `root_pop=1.0 cm` |
| | `AnimGraphModel_BalletSmoothTCB` | `tcb_tension=-0.25`, `continuity=0.2`, `bias=0.0`, `timing_snap=0.0`, `arc_exaggeration=0.15` |
| | `AnimGraphModel_CombatSnapSmear` | `tcb_tension=0.35`, `timing_snap=0.45`, `smear=0.35` (`max=1.65`), `muscle_pop=0.65` |
| | `AnimGraphModel_StylizedAnimeArcs` | `timing_snap=0.72`, `arc=1.25`, `smear=0.65` (`max=2.1`), `muscle_pop=1.2` |
| | `AnimGraphModel_LoopCycleStrict` | `loop_seam_max_pos_jump=0.5 cm`, `rot_jump=2.5°`, `limb_overstretch=0.01` |
| | `AnimGraphModel_AntiMirrorCheck` | `min_phase_offset=0.14`, `max_zero_lag_corr=0.68`, `min_motion=1.2 cm` |
| | `AnimGraphModel_HingedWaistAudit` | `min_total_bend=8.0°`, `max_share_ratio=0.42`, `max_single_joint=16.0°`, `rom_tol=0.5°` |
| | `AnimGraphModel_4KOfflineHtml` | `offline_html=2560×1440`, `contact_sheet_panel=640×600` |
| | `AnimGraphModel_24fpsTraditional` | `default_sample_rate_hz=24.0`, `default_timing_snap_strength=0.25` |
| | `AnimGraphModel_120fpsSlowMoEval` | `default_sample_rate_hz=120.0`, `root_height_pop_max_accel_cm_s2=12000.0` |
| **Workbench (`6`)** | `Workbench_Hero8Head_Ruler` | `head_unit=22.0 cm`, `ruler_heads=8`, `grid_step=20.0`, `max_pose_book=256` |
| | `Workbench_Compact7Head_Ruler` | `head_unit=23.5 cm`, `ruler_heads=7`, `ortho_half_height=100.0` |
| | `Workbench_StrictJointLimits` | `joint_warn_threshold=0.55`, `joint_error_threshold=0.85` |
| | `Workbench_LargePoseBook_512` | `max_pose_book_entries=512`, `grid_extent_cm=240.0` |
| | `Workbench_Giant10Head_Colossus` | `head_unit=38.0 cm`, `ruler_heads=10`, `ortho=240`, `cam_dist=680`, `grid=420` |
| | `Workbench_SocketAudit_LongAxes` | `socket_axis_length_cm=28.0`, `default_fov_deg=35.0`, `cam_dist=240.0` |

### 11.2 Embedded JSON Schema Inside `exportOfflineReviewHtml()` (`#orra-motion-payload`)

Review tools, QA dashboards, and automated regression scripts can parse the exact embedded JSON payload directly from `<script type="application/json" id="orra-motion-payload">` without launching a browser:

| Top-Level Key | Structure | Precision & Contract |
|---|---|---|
| `title`, `source` | `string` | JSON-escaped clip title and research/source provenance note |
| `fps`, `loop`, `floorZ`, `rootBone` | `number` / `bool` | Sampling cadence, loop flag, ground height (`cm`), root bone index |
| `palette` | `{center, left, right, tendon, silFg, silBg, bg}` | CSS `#rrggbb` hex strings derived directly from `AnatomicalWireframeStudioConfig` |
| `bones[]` | `[{n, p, s, r}]` | Bone name (`n`), parent index (`p`), `AnatomicalSide` (`s`), volumetric capsule radius (`r` in `cm`) |
| `muscles[]` | `[{a, b, s}]` | Origin bone (`a`), insertion bone (`b`), side tag (`s`) |
| `arcBones[]` | `[uint32]` | Bone indices whose full frame trajectories render as motion arcs with spacing dots |
| `marks[]` | `[{num, f, phase, label}]` | Numbered blocking pose marks (`#1..#N`) synced with SVG contact sheet columns |
| `approved[]` | `[{id, name, crc}]` | Immutable `ApprovedPoseVault` entries with uppercase 8-hex-digit IEEE 802.3 CRC32 digest |
| `defects[]` | `[{k, f, b, sev, msg}]` | All `MotionAuditReport::defects` entries (`kind`, `frameIndex`, `boneIndex`, `severity`, formatted message) |
| `frames[]` | `[{f, ph, com:[x,y,z], c:[l,r], p:[[x,y,z]...], a:[...]}]` | Fixed 2-decimal-place (`0.01 cm`) sampled bone positions, CoM, explicit foot contacts, and muscle activations |

### 11.3 `CharacterWorkbench` `PoseBook` Strip Export Schemas (JSON & CSV)

- **`PoseBook::exportComparisonStripJson(transitionId)`:** Emits `schema_version: 1`, `approved_pose_count`, `transition_name`, `from_approval_id`, `to_approval_id`, and `frames[]` (`frame`, `label`, `phase`, `com_cm:[x,y,z]`, `left_foot_z_cm`, `right_foot_z_cm`, `max_joint_violation`, `joint_count`) at 4-decimal fixed precision.
- **`PoseBook::exportComparisonStripCsv(transitionId)`:** Emits header `frame,label,phase,com_x_cm,com_y_cm,com_z_cm,left_foot_z_cm,right_foot_z_cm,max_joint_violation` followed by one row per proposed frame for spreadsheet or plotting ingestion.

### 11.4 Metal 3.1 Compilation & TBDR Best-Practices Checklist (`AnatomicalWireframeStudio.metal`)

1. **Strict Shader Compilation (`MTLMathModeSafe` + `-Werror`):** Always verify zero warnings when compiling `AnatomicalWireframeStudio.metal` (`require(lib != nil && err == nil)`), preserving exact near-plane clip and SDF anti-aliasing math across M1–M5 Max GPUs.
2. **Preserve Single-Render-Pass Contact Sheets:** Call `MetalWireframeStudioRenderer::encodeRenderPass()` once per frame with `SixPane3x2` or `Quad2x2` panels—never create 6 separate `MTLCommandBuffer`s or 6 separate render targets! All 6 panels reuse one `MTLStorageModeShared` primitive upload and one on-chip `MTLStorageModeMemoryless` depth buffer (`0 B` VRAM).
3. **Zero Persistent Readback Overhead:** Keep `readbackRgba8()` restricted to automated pixel proofs, PNG contact-sheet dumps, and CI regression capture so steady-state live studio sessions retain the `~8.41 MiB` Private+Memoryless VRAM footprint.
4. **Separate Blocking Approval From Dressed Polish:** Verify `report.isClean() == true`, review the numbered `Ortho Side` + `3/4` SVG strip and pure `SilhouetteOnly` pass, and lock approved keys in `ApprovedPoseVault` *before* binding cloth, hair, and final lighting.

---

## 12. Deep Shader & Mathematical Reference: Instanced SDF Expansion, Convex Support Hull & Biomechanics Integration

### 12.1 Exact Screen-Space Analytical SDF Expansion Math (`wireframePrimitiveVertex` & `shadePrimitiveSdf`)

Unlike fixed-width GPU `MTLPrimitiveTypeLine` hardware paths—which cap line widths at `1 px` on Apple Silicon, lack smooth caps/joins, and cannot render tapered anatomical capsules or foreshortened ellipses—`AnatomicalWireframeStudio.metal` renders every primitive as an analytical 2D screen-space signed distance field inside an exact minimal bounding quad:

1. **Right-Handed Metal Projection & Perspective Near-Plane Clipping:**
   - Orthographic views (`detail::studioOrthoMetalRH`) map view-space depth $z \in [-z_f, -z_n]$ linearly onto Metal NDC $z_{\text{ndc}} \in [0, 1]$ with pixel scale:
     $$\text{pxPerCm}_{\text{ortho}} = \frac{H_{\text{vp}} / 2}{\max(h_{\text{ortho}}, \; 10^{-3})}$$
   - Perspective views (`detail::studioPerspMetalRH`) clip any segment straddling `kNearClipZ = -1.0 cm` directly in view space prior to homogeneous divide, preventing inverted projection explosion when an orbit camera passes close to a bone or motion arc:
     $$\text{pxPerCm}_{\text{persp}} = \frac{(H_{\text{vp}} / 2) \, |P_{11}|}{\max\big(\tfrac{1}{2}(w_A + w_B), \; 10^{-3}\big)}$$
2. **Exact Minimal Oriented Quad Construction (6 Vertices = 2 Triangles):**
   For screen-space endpoints $\mathbf{s}_A, \mathbf{s}_B \in [0, W]\times[0, H]$ with segment length $L = \|\mathbf{s}_B - \mathbf{s}_A\|$, unit tangent $\hat{\mathbf{d}}$, and orthogonal normal $\hat{\mathbf{p}} = (-d_y, d_x)$:
   - Padding margin $\text{pad} = r_{\text{px}} + \text{aa}_{\text{px}} + 1.0$.
   - The 6 quad corners span local pixel coordinates $u \in [-\text{pad}, \; L + \text{pad}]$ and $v \in [-\text{pad}, \; +\text{pad}]$, mapping straight to $\mathbf{s}_{\text{pos}} = \mathbf{s}_A + u\,\hat{\mathbf{d}} + v\,\hat{\mathbf{p}}$.
   - **Contact Disc Foreshortening (`kPrimContactDisc`):** Transforms unit world normal $\hat{\mathbf{n}}$ into view space $\mathbf{n}_v$, sets minor-to-major aspect `discRatio = clamp(|n_v.z|, 0.24, 1.0)`, aligns $\hat{\mathbf{d}}$ with the ellipse major axis perpendicular to $(n_{v,x}, n_{v,y})$, and forces $L = 0$.
3. **Depth-Bias Layering Contract (Zero Z-Fighting Without Shadow-Map Acne):**
   In multi-layer mode (`view.silhouetteOnly == 0`), vertex depth `ndcZ` is linearly interpolated along the segment (`segT = clamp(u / max(L, 1e-3), 0, 1)`) and deterministically offset:
   - `kPrimVolumetricCapsule`: `ndcZ = min(0.9998, ndcZ + 0.0018)` (pushes depth-writing volume slightly back so bone lines, joint pins, and muscle fibers never Z-fight inside limbs!).
   - `kPrimFlagDepthBiasFront` (bones, joints, scapulae, muscles, contact discs, motion arcs): `ndcZ = max(0.0001, ndcZ - 0.0024)` (lifts crisp anatomical cues cleanly in front of cross-section hoops and ground grids!).
4. **Fragment Analytical SDF & Anti-Aliased Coverage (`shadePrimitiveSdf`):**
   - Segment/Capsule/Sphere/Ribbon/Grid distance: $d_{\text{px}} = \big\|(u - \operatorname{clamp}(u, 0, L), \; v)\big\|_2$.
   - Contact Disc elliptical distance: $d_{\text{px}} = \big\|(u, \; v / \max(\text{discRatio}, 0.2))\big\|_2$.
   - Smooth edge coverage: $\text{cov} = 1 - \operatorname{smoothstep}(r_{\text{px}} - \text{aa}, \; r_{\text{px}} + \text{aa}, \; d_{\text{px}})$ (`half` FP16!). Pixels with $\text{cov} \le 0.004$ set `outVisible = false` (discarded *only* in `wireframeVolumetricFragment`, returning transparent `half4(0)` discard-free in `wireframeOverlayFragment`!).

### 12.2 Andrew's Monotone-Chain 2D Convex Support Polygon & Dynamic Balance Criterion

`emitContactsAndSupport()` feeds all active `ContactSample` XY footprints into `computeConvexSupportHull2D()` using three class-owned scratch buffers (`hullInputScratch_`, `hullSortedScratch_`, `hullOutScratch_`) pre-reserved in `reserveFromConfig()` so steady-state emission allocates **zero bytes**:
1. Lexicographically sorts points by `(x, y)` and deduplicates points within `1e-3 cm`.
2. Sweeps lower and upper monotone chains popping clockwise/collinear turns (`cross2D(a, b, c) <= 0.0f`), producing a clean CCW convex polygon in $O(K\log K)$ time.
3. Evaluates `isPointInConvexPolygon2D(comXY, hull, cfg_.contactDiscRadiusCm)`:
   - For `1` active contact (single-foot balance / *demi-pointe*): checks Euclidean distance to the stance anchor $\le$ `contactDiscRadiusCm` (`5.5 cm`).
   - For `2` active contacts (dual-foot stance): projects `comXY` onto the connecting segment and checks distance $\le$ `contactDiscRadiusCm`.
   - For `>= 3` active contacts (multi-point crawl / crouch / climb): checks signed perpendicular distance to every CCW hull edge $\ge -\text{contactDiscRadiusCm}$.
   - Colors the Center-of-Mass sphere and vertical plumb-line **vivid green `(68, 240, 132)`** when dynamically supported and **alert crimson `(255, 62, 62)`** the instant CoM leaves the support envelope!

### 12.3 Swing-Twist Decomposition & Circular Cross-Correlation Formulas in the 7 Defect Detectors

1. **Exact Axial Swing-Twist Decomposition (Detector 5: `JointRangeViolation`):**
   Given relative rotation $q_{\text{rel}} = \operatorname{normalize}(q_{\text{bind}}^{-1} q_{\text{cur}})$ canonicalized to $q_{\text{rel},w} \ge 0$ and unit bone twist axis $\hat{\mathbf{a}}$ (`AnatomicalJointLimit::twistAxisLocal`):
   $$q_{\text{twist}} = \operatorname{normalize}\!\Big((\mathbf{q}_{\text{rel},v}\cdot\hat{\mathbf{a}})\,\hat{\mathbf{a}}, \; q_{\text{rel},w}\Big), \qquad \theta_{\text{twist}} = 2\operatorname{atan2}\!\Big(\mathbf{q}_{\text{twist},v}\cdot\hat{\mathbf{a}}, \; q_{\text{twist},w}\Big)$$
   $$q_{\text{swing}} = \operatorname{normalize}\!\Big(q_{\text{rel}} \, q_{\text{twist}}^{-1}\Big), \qquad \theta_{\text{swing}} = \operatorname{quatAngleBetween}(\mathbf{I}, \; q_{\text{swing}})$$
   Separating $\theta_{\text{twist}}$ from $\theta_{\text{swing}}$ prevents false negatives on knees or necks that stay within total angular magnitude while violating axial torsion limits (e.g., `145°` neck twist past `±75°`).

2. **Circular Bilateral Cross-Correlation (Detector 7: `MirroredRoboticTiming`):**
   For each alternating `BilateralLimbPair` (`leftBone`, `rightBone`), forms root-relative mean-centered 2D sagittal/vertical trajectories $\tilde{\mathbf{L}}_f = (\tilde{x}_{L,f}, \tilde{z}_{L,f})$ and $\tilde{\mathbf{R}}_f = (\tilde{x}_{R,f}, \tilde{z}_{R,f})$ across $N$ frames, skipping stationary limbs with RMS motion `< mirrored_timing_min_motion_cm` (`2.0 cm`):
   $$C(\ell) = \frac{\sum_{f=0}^{N-1} \tilde{\mathbf{L}}_f \cdot \tilde{\mathbf{R}}_{(f+\ell)\bmod N}}{\sqrt{\left(\sum_f \|\tilde{\mathbf{L}}_f\|^2\right)\left(\sum_f \|\tilde{\mathbf{R}}_f\|^2\right)}}, \qquad \ell^* = \arg\max_{\ell \in [0, N)} C(\ell)$$
   $$\Delta\phi = \frac{\min(\ell^*, \; N - \ell^*)}{N} \in [0, 0.5]$$
   A healthy alternating human walk exhibits $\Delta\phi \approx 0.50$ cycles and $C(0) \approx -1.0$; a robotic mirrored copy exhibits $\Delta\phi < 0.08$ and $C(0) > 0.85$, pinning the reported `frameIndex` to $\arg\max_f (\tilde{\mathbf{L}}_f \cdot \tilde{\mathbf{R}}_f)$!

### 12.4 Live Coupling Between `Engine/Biomechanics` and `AnatomicalWireframeStudio`

`MuscleFiberSample` accepts live `activation`, `strain`, `tensionN`, and wrapped `viaBone`/`viaLocalCm` straight from Pillar 1 (`MusculotendonRig::muscleDefs()` + `muscleStates()`), while `ContactSample` accepts live foot/hand world positions and GRF vectors (`N`) straight from physics or IK contact solvers. This guarantees that the wireframe blocking studio inspects **exact live simulation physics and muscle recruitment** rather than mocked playback data.

---

## 13. Extended Host Descriptor Layouts, Complete Enum Reference & Cross-Subsystem Composition Recipe

### 13.1 Complete Enum & Bitflag Quick-Reference Tables

#### `AnatomicalWireframeStudio.h` Bitflags & Constants (`engine::tools::modeling`)

| Constant | Exact Value | Packing Target | Meaning |
|---|---|---|---|
| `kWireRadiusScale` / `kWireInvRadiusScale` | `128.0f` / `0.0078125f` | `WireframePrimitiveGpu::radiusScaled` | Fixed-point `uint16_t` radius encoding (`[0..511.992] cm`) |
| `kLayerBitSkeletalLandmarks` | `1u << 0` (`1`) | `WireframeViewUniforms::activeLayerMask` | Layer 0: grid, bones, joints, axes, spine ticks, pelvis/rib ellipses, scapulae |
| `kLayerBitMuscleAndTendonFibers` | `1u << 1` (`2`) | `activeLayerMask` | Layer 1: tendon-split muscle fibers with activation+strain heatmap |
| `kLayerBitVolumetricAnatomicalCage` | `1u << 2` (`4`) | `activeLayerMask` | Layer 2: depth-buffered capsules + cross-section anatomical hoops |
| `kLayerBitContactsAndSupport` | `1u << 3` (`8`) | `activeLayerMask` | Layer 3: contact discs, GRF arrows, 2D convex support hull & CoM plumb |
| `kLayerBitMotionArcsAndSpacing` | `1u << 4` (`16`) | `activeLayerMask` | Layer 4: 3D trajectory ribbons + perpendicular spacing tick marks |
| `kLayerBitSilhouetteMask` | `1u << 5` (`32`) | `activeLayerMask` | Layer 5: pure line-free silhouette flag (`0x1F` = all 5 wireframe layers) |
| `kPrimFlagSilhouette` | `1u << 5` (`32`) | `WireframePrimitiveGpu::layerAndFlags` | Marks primitive as solid silhouette contributor (`kPrimVolumetricCapsule`) |
| `kPrimFlagSpacingTick` | `1u << 6` (`64`) | `layerAndFlags` | Marks perpendicular spacing tick (boosted white core in fragment shader) |
| `kPrimFlagDepthBiasFront` | `1u << 7` (`128`) | `layerAndFlags` | Applies `-0.0024` NDC depth bias ahead of hoops & ground grid |
| `kViewFlagDrawCapsuleFill` | `1u << 0` (`1`) | `WireframeViewUniforms::flags` | Enables `24%` tinted interior capsule fill (off = rim-only outline) |
| `kViewFlagHighlightSideRim` | `1u << 1` (`2`) | `WireframeViewUniforms::flags` | Brightens volumetric capsule edge rim by `+14%` white |

#### Error & Phase Enumerations (`AnimationModelingGraph.hpp` & `CharacterWorkbench.hpp`)

| Enum | Values | Notes |
|---|---|---|
| `ModelingError` | `None(0)`, `CapacityExceeded(1)`, `DuplicateName(2)`, `NotFound(3)`, `InvalidParameter(4)`, `BoneCountMismatch(5)`, `NonFiniteTransform(6)`, `ApprovedPoseImmutable(7)`, `IntegrityCheckFailed(8)`, `IoError(9)` | Returned via `engine::fx::Result<T, ModelingError>` across vault, track, clip & file export |
| `PosePhaseLabel` / `BlockingPhase` | `ApprovedKey(0)`, `Anticipation(1)`, `Transfer(2)`, `Passing(3)`, `Contact(4)`, `FollowThrough(5)`, `Recovery(6)` | Standardized 7-phase blocking taxonomy shared across `ApprovedPoseVault`, `PoseBook`, HTML5 & SVG |
| `WorkbenchError` | `None(0)`, `CapacityExceeded(1)`, `DuplicateApprovalName(2)`, `ApprovalNotFound(3)`, `ApprovedPoseImmutable(4)` | Returned via `engine::fx::Result<uint32_t, WorkbenchError>` by `PoseBook` |
| `DefectSeverity` | `Info(0)`, `Warning(1)`, `Error(2)` | Single-joint spine angle overage emits `Warning`; all structural/contact/ROM/seam/mirror faults emit `Error` |

### 13.2 Extended Host Struct Byte-Offset Atlas (ARM64 LP64)

```text
MuscleFiberSample — 96 Bytes (alignof = 16)
+0x00 (4 B): uint32_t originBone (+12 B pad)             +0x10 (16B): V3 originLocalCm
+0x20 (4 B): int32_t viaBone (-1 = direct; +12 B pad)    +0x30 (16B): V3 viaLocalCm
+0x40 (4 B): uint32_t insertionBone (+12 B pad)          +0x50 (16B): V3 insertionLocalCm
+0x60 (20B): 5 floats (tendonFracOrigin, tendonFracInsertion, activation, strain, tensionN)
+0x74 (1 B): AnatomicalSide side (+11 B tail pad) -> Total = 0x80 (128 B, exact 1 Apple Silicon cache line!)

VolumetricCapsuleSpec — 64 Bytes (alignof = 16; exact half cache line)
+0x00 (4 B): uint32_t boneA          +0x04 (4 B): uint32_t boneB (+8 B pad)
+0x10 (16B): V3 localOffsetACm       +0x20 (16B): V3 localOffsetBCm
+0x30 (4 B): float radiusACm         +0x34 (4 B): float radiusBCm
+0x38 (1 B): AnatomicalSide side (+7 B tail pad) -> Total = 0x40 (64 B)

ContactSample — 64 Bytes (alignof = 16; exact half cache line)
+0x00 (16B): V3 worldPosCm           +0x10 (16B): V3 worldNormal
+0x20 (16B): V3 grfForceN            +0x30 (4 B): float radiusCm
+0x34 (1 B): bool contactActive      +0x35 (1 B): AnatomicalSide side (+10 B tail pad) -> Total = 0x40 (64 B)

BilateralLimbPair — 12 Bytes (alignof = 4)               ReviewMuscleLink — 12 Bytes (alignof = 4)
+0x00: uint32_t leftBone             +0x04: uint32_t rightBone         +0x00: uint32_t originBone
+0x08: bool expectAlternating (+3B)                                    +0x04: uint32_t insertionBone
                                                                       +0x08: AnatomicalSide side (+3B)
```

### 13.3 Recipe 6 — Live Biomechanics (`MusculotendonRig`) → `AnatomicalWireframeStudio` Muscle Fiber Bridge

```cpp
#include "Engine/Biomechanics/MusculotendonAnatomy.hpp"
#include "Engine/Tools/AnatomicalWireframeStudio.hpp"

#include <vector>

// Zero-allocation per-frame bridge copying live 240 Hz Hill-Thelen muscle activations,
// strains, and tendon tensions straight into AnatomicalWireframeStudio Layer 2!
void populateWireframeMusclesFromBiomechanics(
	const engine::biomechanics::MusculotendonRig& bioRig,
	std::span<const engine::biomechanics::SegmentPose> segPoses,
	std::vector<engine::tools::modeling::MuscleFiberSample>& scratchOut ) noexcept {

	using namespace engine::biomechanics;
	using namespace engine::tools::modeling;

	const auto defs = bioRig.muscleDefs();
	const auto states = bioRig.muscleStates();
	const size_t count = std::min( defs.size(), states.size() );
	if ( scratchOut.size() != count ) {
		return; // Caller pre-sizes scratchOut once at setup for 0 steady-state allocs!
	}

	for ( size_t i = 0u; i < count; ++i ) {
		const MusculotendonDef& d = defs[i];
		const MusculotendonState& s = states[i];

		MuscleFiberSample& dst = scratchOut[i];
		dst.originBone = d.originBone;
		dst.originLocalCm = d.originLocalCm;
		dst.insertionBone = d.insertionBone;
		dst.insertionLocalCm = d.insertionLocalCm;
		dst.tendonFractionOrigin = 0.16f;
		dst.tendonFractionInsertion = std::clamp( d.tendonDistalFraction * 0.5f, 0.08f, 0.42f );
		dst.activation = s.activation01;
		dst.strain = s.fiberStrain;
		dst.tensionN = s.tendonForceN;

		// Route wrapped midpoint into viaLocalCm when analytical obstacle wrapping is active!
		if ( s.wrapped && d.originBone < segPoses.size() ) {
			const engine::core::V3 wrapMidW = 0.5f * ( s.wrapTangentStartCm + s.wrapTangentEndCm );
			dst.viaBone = int32_t( d.originBone );
			dst.viaLocalCm = segPoses[d.originBone].inverseTransformPoint( wrapMidW );
		} else {
			dst.viaBone = -1;
			dst.viaLocalCm = {};
		}

		// Map lateral anatomical side cleanly from world origin Y sign (+Y = Left, -Y = Right).
		if ( s.effectiveOriginCm.y > 2.5f ) {
			dst.side = AnatomicalSide::Left;
		} else if ( s.effectiveOriginCm.y < -2.5f ) {
			dst.side = AnatomicalSide::Right;
		} else {
			dst.side = AnatomicalSide::Center;
		}
	}
}
```

---

## 14. End-to-End CI Blocking Gate Recipe, Wireframe Keyboard/Pointer Reference & Production Checklist

### 14.1 Recipe 7 — Automated Zero-Allocation CI Regression Gate (7-Defect Audit + Cold-Offline Artifact Emission)

This drop-in CI driver demonstrates how studio pipelines enforce strict biomechanical blocking quality before any animation clip advances to cloth/hair simulation or final lookdev:

```cpp
#include "Engine/Core/Config.hpp"
#include "Engine/Core/PresetLibrary.hpp"
#include "Engine/Tools/AnimationModelingGraph.hpp"

#include <cstdio>
#include <filesystem>
#include <vector>

struct BlockingGateSummary {
	bool passed = false;
	uint32_t totalDefects = 0u;
	uint32_t footSlideCount = 0u;
	uint32_t rootPopCount = 0u;
	uint32_t waistHingeCount = 0u;
	uint32_t overstretchCount = 0u;
	uint32_t romViolationCount = 0u;
	uint32_t loopSeamCount = 0u;
	uint32_t mirrorTimingCount = 0u;
	size_t htmlBytes = 0u;
	size_t svgBytes = 0u;
};

BlockingGateSummary runAutomatedAnimationBlockingGate(
	const engine::animation::SkeletonData& skel,
	const engine::tools::modeling::SampledMotionClip& sampledClip,
	const engine::tools::modeling::ApprovedPoseVault& vault,
	const engine::tools::modeling::AuditRigSpec& auditSpec,
	const std::vector<engine::tools::modeling::ReviewBoneMetadata>& boneMeta,
	const std::vector<engine::tools::modeling::ReviewMuscleLink>& muscles,
	const std::vector<uint32_t>& arcBones,
	const std::filesystem::path& outputDir,
	std::string_view presetId = "Subsystems/AnimationModeling/BalletBlocking_StrictRealism" ) {

	using namespace engine::core;
	using namespace engine::tools::modeling;

	BlockingGateSummary out{};
	ConfigRegistry reg{};
	auto sRes = AnatomicalWireframeStudioConfig::loadDefaultConfig( reg );
	auto gRes = AnimationModelingGraphConfig::loadDefaultConfig( reg );
	if ( !sRes || !gRes ) {
		return out;
	}
	(void)PresetLibrary::discover( "OrraMetal/Engine/Presets" );
	if ( !presetId.empty() ) {
		(void)PresetLibrary::apply( reg, presetId );
	}
	const auto& studioCfg = reg.get<AnatomicalWireframeStudioConfig>();
	const auto& graphCfg = reg.get<AnimationModelingGraphConfig>();

	// 1. Verify immutable ApprovedPoseVault CRC32 integrity before auditing clip.
	if ( !vault.verifyAllIntegrity() ) {
		std::fprintf( stderr, "[GATE FAIL] ApprovedPoseVault CRC32 integrity check failed!\n" );
		return out;
	}

	// 2. Run zero-alloc reusable-scratch 7-detector biomechanical audit.
	DefectAuditScratch scratch{};
	scratch.reserve( skel.boneCount(), uint32_t( sampledClip.frames.size() ) );
	std::vector<MotionDefect> defectBuf( 1024u );
	const uint32_t count = auditMotionClipInto( skel, sampledClip, auditSpec, graphCfg, scratch, defectBuf );

	MotionAuditReport report{};
	report.framesScanned = uint32_t( sampledClip.frames.size() );
	report.bonesScanned = std::min( skel.boneCount(), sampledClip.boneCount );
	report.defects.assign( defectBuf.begin(), defectBuf.begin() + count );
	for ( const auto& d : report.defects ) {
		++report.countsByKind[size_t( d.kind )];
	}

	out.totalDefects = count;
	out.footSlideCount = report.countOf( MotionDefectKind::FootSlide );
	out.rootPopCount = report.countOf( MotionDefectKind::RootHeightPop );
	out.waistHingeCount = report.countOf( MotionDefectKind::HingedLumbarWaist );
	out.overstretchCount = report.countOf( MotionDefectKind::LimbOverstretch );
	out.romViolationCount = report.countOf( MotionDefectKind::JointRangeViolation );
	out.loopSeamCount = report.countOf( MotionDefectKind::LoopSeamJump );
	out.mirrorTimingCount = report.countOf( MotionDefectKind::MirroredRoboticTiming );

	// 3. Always emit cold-offline HTML5 + SVG artifacts so directors see both clean takes & defect badges!
	OfflineReviewBundleInput bundle{};
	bundle.clip = &sampledClip;
	bundle.vault = &vault;
	bundle.auditReport = &report;
	bundle.studioCfg = &studioCfg;
	bundle.bones = boneMeta;
	bundle.muscles = muscles;
	bundle.motionArcBones = arcBones;
	bundle.floorZCm = auditSpec.floorZCm;
	bundle.rootBone = uint32_t( std::max( 0, auditSpec.rootBone ) );

	const std::string html = exportOfflineReviewHtml( bundle, graphCfg );
	const std::string svg = exportContactSheetSvg( bundle, graphCfg );
	if ( auto wH = writeTextArtifactFile( outputDir / "review_offline.html", html ); wH ) {
		out.htmlBytes = wH.value();
	}
	if ( auto wS = writeTextArtifactFile( outputDir / "contact_sheet.svg", svg ); wS ) {
		out.svgBytes = wS.value();
	}

	// Enforce cold-offline contract: zero external network URLs and zero non-finite numbers!
	const bool offlineClean = ( html.find( "http://" ) == std::string::npos ) &&
							  ( html.find( "https://" ) == std::string::npos ) &&
							  ( html.find( "NaN" ) == std::string::npos ) &&
							  ( svg.find( "NaN" ) == std::string::npos );
	out.passed = report.isClean() && offlineClean && out.htmlBytes > 0u && out.svgBytes > 0u;
	return out;
}
```

### 14.2 Interactive Cold-Offline HTML5 Viewer Controls Reference (`exportOfflineReviewHtml`)

Every exported HTML5 wireframe studio ships with identical zero-dependency desktop and touch controls:

| Control / Shortcut | DOM Element / Binding | Exact Behavior |
|---|---|---|
| `Space` / **Play · Pause** | `#playBtn`, `keydown` | Toggles continuous `requestAnimationFrame` playback at `D.fps * speedSel` |
| `ArrowLeft` / `ArrowRight` (`Shift`) | `#prevBtn`, `#nextBtn`, `keydown` | Steps `±1` frame (`±5` frames with `Shift`), pausing playback on exact frame |
| **Start** / Timeline Scrubber | `#resetBtn`, `#scrubber` | Seeks directly to frame `0` or any frame `0..N-1` (`F000/F059 (0.20s · Transfer)`) |
| **Speed Selector** | `#speedSel` | Slow-motion and speed-up review: `0.1x`, `0.25x`, `0.5x`, `1.0x`, `1.5x`, `2.0x` |
| **Camera Preset Buttons** | `#camBar button[data-cam]` | `side` (`0°/0°`), `front` (`90°/0°`), `iso` (`38°/12°`), `rear` (`-90°/0°`), `top` (`0°/89°`), `opp` (`180°/0°`), `sil` (pure monochrome silhouette) |
| **Pointer Drag & Scroll Wheel** | `#cvMain` pointer capture | Smooth 3D orbit (`±0.45°/px` yaw, `±0.35°/px` pitch clamped `[-89°, +89°]`) and `0.35×..4.0×` zoom |
| **Layer & Layout Checkboxes** | `#lSkel`, `#lMusc`, `#lCage`, `#lCont`, `#lArcs`, `#fixedCam`, `#soloView` | Independently toggles all 5 wireframe layers, `Fixed World` foot-slide camera lock, and full-width `Solo View` vs. 3-pane (`Main` + `Ortho Front` + `3/4`) |
| **Numbered Pose Marks & Defect Pills** | `#poseMarks`, `#defects`, `#vaultBadges` | Displays immutable CRC32 vault tags; clicking any `#N FXXX Phase` button or `[!] FXXX Defect` pill jumps straight to that exact frame |

### 14.3 Studio Pre-Dressing Sign-Off Checklist

Before dressing a character with full cloth, hair, and lighting assets, verify all 7 gates cleanly:
1. **Proportions & True Side Silhouette:** Confirmed in `StudioViewKind::OrthoSide` + `SilhouetteOnly` (`0` chromatic bleed) and `CharacterWorkbench` 8-head ruler.
2. **Vault Integrity:** Every approved baseline pose registered in `ApprovedPoseVault` (`verifyAllIntegrity() == true`) with immutable `approvedPoseId` anchors on every `ModelingTrack`.
3. **Zero Biomechanical Defects:** `auditMotionClipInto()` passes with `0` defects under `BalletBlocking_StrictRealism` (or explicit stylized overrides during smear-frame passes).
4. **Fixed-World Foot Contact Audit:** Reviewed in `CameraFollowMode::FixedWorld` with Layer 4 (`Contacts & CoM`) and Layer 5 (`Motion Arcs`) active—confirming zero planted-foot skate and grounded CoM transfer.
5. **Reversible Stylization Parity:** Toggling `StylizationModifier` back to `{0, 0, 0, 0}` restores bit-exact physical realism (`< 1e-5 cm`) and leaves all approved endpoints untouched (`< 1e-3 cm`).
6. **Multi-Angle Synchronized Sheet:** Inspected in `ContactSheetLayout::SixPane3x2` (`< 0.15 ms` GPU @ `1080p`, `~8.41 MiB` total VRAM).
7. **Cold-Offline Director Handoff:** Archived both `*.html` (`0` `http://`/`https://` URLs) and dual-row `*.svg` contact sheet for offline playback away from the workstation.
