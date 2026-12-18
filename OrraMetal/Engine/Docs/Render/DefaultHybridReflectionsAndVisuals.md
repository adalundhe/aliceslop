# OrraMetal Default-ON AAA Visuals & Hybrid Ray-Traced Reflections

> **Scope:** Complete studio-encyclopedic reference for OrraMetal's **default-enabled** next-generation visual quality stack (`namespace engine::render::visuals`):
> - `Engine/Render/Visuals/HybridReflections.{h,hpp,metal}` + `Engine/Config/Render/Visuals/hybrid_reflections_config.json`
> - `Engine/Render/Visuals/AaaShadingModels.{h,hpp,metal}` + `Engine/Config/Render/Visuals/aaa_shading_models_config.json`
> - `Engine/Render/Visuals/GtaoAndTemporalVisuals.{h,hpp,metal}` + `Engine/Config/Render/Visuals/gtao_and_temporal_visuals_config.json`
> - Shared Reflection & Liquid-Film Primitives: `Engine/Render/Reflections/HiZBuild.metal`, `Engine/Render/Reflections/HiZGrid.h`, `Engine/Render/Visuals/FilmSurface.h`, `Engine/Render/Visuals/LiquidTable.hpp`
> - Verified against live Metal GPU proofs in `OrraMetal/tests/DefaultVisualsReflectionsTest.mm`.
>
> **Target Hardware Baseline:** Apple M5 Max (40 GPU cores, Metal 3/4 Hardware Ray Tracing, 32-lane SIMD-groups, 128 GiB UMA).  
> **Measured Performance & Memory:** **`1.734 ms` / `41.14 MiB` aliased** @ 1080p (`15.6×` less VRAM than UE 5.9's `640 MiB`); **`2.832 ms` / `89.70 MiB` aliased** @ 4K 2× TSR (`13.2×` less VRAM than UE 5.9's `1,180 MiB`).  
> **Companion Manuals:** [Core RenderGraph, Visibility, TAA & Post](RenderGraphVisibilityAndTaa.md) · [Frontier Lighting & GI](FrontierLightingAndGi.md) · [Frontier Visuals 2030](FrontierVisuals2030.md) · [Cinema Camera & Optics](../Camera/CinemaCameraOpticsAndFilm.md)

---

## Table of Contents

1. [Why ALL THREE Visual Subsystems Are DEFAULT-ON & Frame Architecture](#1-why-all-three-visual-subsystems-are-default-on--frame-architecture)
2. [Hybrid Hi-Z SSR + Indirect Metal Hardware RT Reflections (`HybridReflectionsPipeline`)](#2-hybrid-hi-z-ssr--indirect-metal-hardware-rt-reflections-hybridreflectionspipeline)
3. [Unified Multi-Lobe AAA Shading Models & Separable Burley SSS (`AaaShadingModelsPipeline`)](#3-unified-multi-lobe-aaa-shading-models--separable-burley-sss-aaashadingmodelspipeline)
4. [XeGTAO, Contact Micro-Shadows, Reactive TSR & Cloud God-Rays (`GtaoAndTemporalVisualsPipeline`)](#4-xegtao-contact-micro-shadows-reactive-tsr--cloud-god-rays-gtaoandtemporalvisualspipeline)
5. [End-to-End Integration, Complete C++ API Matrix & `RenderGraph` Placement Aliasing](#5-end-to-end-integration-complete-c-api-matrix--rendergraph-placement-aliasing)
6. [Apple M5 Max Verified Latency & VRAM Scorecard vs. UE 5.9](#6-apple-m5-max-verified-latency--vram-scorecard-vs-ue-59)
7. [Live Header-vs-Config Audit, Automated GPU Proofs & Troubleshooting Playbook](#7-live-header-vs-config-audit-automated-gpu-proofs--troubleshooting-playbook)
8. [Deep Metal Shader Walkthrough & Apple Silicon Micro-Architecture](#8-deep-metal-shader-walkthrough--apple-silicon-micro-architecture)
9. [Production Look-Dev & Lighting Engineering Cookbooks](#9-production-look-dev--lighting-engineering-cookbooks)
10. [Cross-Pipeline Bandwidth Budget, Triple-Buffered Sync & Tuning Presets](#10-cross-pipeline-bandwidth-budget-triple-buffered-sync--tuning-presets)
11. [SVGF Wavelet Math, Separable Burley SSS Kernel Internals & GPU Probe Contract](#11-svgf-wavelet-math-separable-burley-sss-kernel-internals--gpu-probe-contract)

---

## 1. Why ALL THREE Visual Subsystems Are DEFAULT-ON & Frame Architecture

### 1.1 The "Zero Degraded Legacy Fallback" Design Contract

Traditional engines ship degraded default presets — SSR-only reflections that go black whenever an object moves off-screen or behind the camera, single-lobe GGX that loses up to 40% energy on rough metals, non-energy-conserving `wetBoost` hacks that violate white-furnace bounds, heavyweight Substrate material slab stacks, and unmasked TAA that turns rain streaks, hair strands, and specular glints into smeared ghosts — forcing art teams to toggle dozens of fragile CVars and absorb 640–1,180+ MiB of VRAM just to reach baseline film quality.

OrraMetal enforces the opposite invariant (verified on every CI run in `tests/DefaultVisualsReflectionsTest.mm:1609–1619`):

- **`HybridReflectionsConfig::defaultEnabled == true`:** Hi-Z SSR → 32-lane SIMD-compacted 8-byte missed-ray worklist → Indirect Metal Hardware RT behind-camera reflections → Virtual-hit-point parallax reprojection (`0.0000 px` error) → SVGF A-Trous wavelet denoising → exact dielectric Fresnel + Beer-Lambert water-film & rain-ripple optics are **ALL enabled by default** (`kHybridReflFlagAllDefault`).
- **`AaaShadingModelsConfig::defaultEnabled == true`:** All **seven** physical shading lobes — Kulla-Conty Multi-Scattering GGX, Anisotropic GGX, Separable Burley Normalized SSS + Dual-Lobe Skin Specular, Energy-Conserving Marschner Hair/Fur (`R+TT+TRT+glints`), Belcour–Barla Spectral Thin-Film Airy Interference, Dielectric Clearcoat, and Charlie Fabric Sheen — ship **enabled by default** (`kAaaLobeAllDefault`) inside one unified pass with **0 B persistent VRAM** and one 4 B/px `RG11B10Float` transient.
- **`GtaoAndTemporalVisualsConfig::defaultEnabled == true`:** Multi-Bounce XeGTAO + Octahedral Bent Normals + Specular Micro-Occlusion, 4-Step Fine Contact Micro-Shadows, Reactive-Masked TSR, and Single-Pass `128×72×64` Cloud-Shadow → Froxel Volumetric God-Rays are **ALL enabled by default** (`kGtaoFlagAllDefault`).
- **Unbounded Studio Scaling via Partial JSON Overrides:** Every cap (`max_ssr_steps`, `atrous_iterations`, `max_rt_materials`, `sss_tap_radius`, `gtao_slices`, `contact_shadow_steps`, `froxel_dim_x/y/z`) admits clean upward overrides via `ConfigRegistry` without engine recompilation, and `HybridReflectionsPipeline::uploadRtMaterials()` dynamically grows the GPU RT material buffer in powers of two beyond initial config capacity.

### 1.2 Unified Default-Visuals Per-Frame Execution Graph

```mermaid
flowchart LR
    GBUF["G-Buffer Inputs: Hi-Z Depth (R32F), Albedo+Metal, Normal+Rough, Tangent+Aniso, LobeParams, Wetness+Motion, ReactiveHints"]

    subgraph AAA["1. AaaShadingModelsPipeline (0 B Persist / 7.91 MiB Trans @1080p)"]
        U_SHADE["aaaUnifiedShadeKernel (8x8 TG, All 7 Lobes)"] --> DIFF["Split Diffuse + SSS Mask"]
        U_SHADE --> SPEC["Split Specular HDR (Razor-Sharp)"]
        DIFF --> SSS_H["aaaSssHorizontalKernel (16x16 TG Early-Out -> sssTempTex_ RG11B10F)"]
        SSS_H --> SSS_V["aaaSssVerticalCompositeKernel (16x16 TG + Depth Cutoff -> Final Shaded HDR)"]
        SPEC --> SSS_V
    end

    subgraph GTAO["2. GtaoAndTemporalVisualsPipeline (Half-Res + Bilateral Upsample + Contact + God-Rays)"]
        XE["gtaoBentNormalKernel (960x540 RGBA8Unorm: OctBentN + MultiBounceAO + SpecOcc)"] --> XEU["gtaoBilateralUpsampleKernel (Optional Depth/Normal 2x2 Bilateral Full-Res Upsample)"]
        CS["contactMicroShadowKernel (1080p R8Unorm: 4-Step Fine Occlusion)"]
        GR["cloudGodRayFroxelKernel (128x72x64 RGBA16F Single-Pass Mie HG)"] --> GRC["cloudGodRayCompositeKernel (Single 3D Trilinear)"]
    end

    subgraph REFL["3. HybridReflectionsPipeline (Single Compute Encoder, Zero-Drop Multi-Stripe + 2D Morton)"]
        R0["hybridReflResetStatsKernel"] --> R1["hybridReflSsrCompactKernel (Hi-Z VNDF SSR + 2D Morton Z-Order 8B Compact)"]
        R1 --> R15["hybridReflPrepIndirectKernel (Per-Stripe Indirect Dispatch Args)"]
        R15 --> R2["hybridReflHardwareRtKernel (Indirect Dispatch on Missed Rays -> MTLAccelerationStructure)"]
        R2 --> R4A["hybridReflTemporalResolveKernel (Prev-GBuffer Disocclusion + 2x2 Karis Resample + SVGF Moments)"]
        R4A --> R4B["hybridReflAtrousKernel (2-Iter Ping-Pong -> 0 Extra Scratch VRAM!)"]
        R4B --> R3["hybridReflCompositeWaterKernel (Depth/Normal 2x2 Bilateral Upsample + Fresnel + Beer-Lambert)"]
    end

    subgraph TSR["4. Reactive-Masked TSR (1080p -> 1080p or 4K 2x Upscale, RG11B10F / Opt-In RGBA16F)"]
        RM["tsrReactiveMaskKernel (3x3 Max Dilate + Auto Specular Jump -> R8Unorm)"] --> TR["tsrReactiveResolveKernel (Closest-Depth Vel + Reversible-Karis 5-Tap Catmull-Rom + Reactive YCoCg Clip)"]
    end

    GBUF --> AAA
    GBUF --> GTAO
    SSS_V --> GRC
    GRC --> REFL
    R3 --> TSR
    GBUF --> TSR
```

> **Collaborator Metal Binding Safety:** All 18 compute kernels across `HybridReflections.metal`, `AaaShadingModels.metal`, and `GtaoAndTemporalVisuals.metal` run in standalone compute encoders using local slot indices `buffer(0..5)` and `texture(0..7)`. They never touch shared scene-pass collaborator reservations (`fragment buffer(15)`, `fragment buffer(24)`, `vertex buffer(17)/(18)`, `texture(48..51)`).

---

## 2. Hybrid Hi-Z SSR + Indirect Metal Hardware RT Reflections (`HybridReflectionsPipeline`)

- **Files:** `Engine/Render/Visuals/HybridReflections.{h,hpp,metal}`
- **Mirrored Config:** `Engine/Config/Render/Visuals/hybrid_reflections_config.json`

### 2.1 Pixel Reflection State Machine & Routing Decision Tree

```mermaid
stateDiagram-v2
    [*] --> ReadGBuffer: "hybridReflSsrCompactKernel (16x16 TG)"
    ReadGBuffer --> SkyBackground: "depth <= 1e-6f (write 0, maxRayDist)"
    ReadGBuffer --> DryRoughEarlyOut: "baseRough > roughnessCutoff (0.55) AND wetness < wetnessFloor (0.04)"
    DryRoughEarlyOut --> IrradianceSky: "sampleIrradianceAndSky() directly (0 SSR steps, 0 RT rays)"

    ReadGBuffer --> ActiveReflective: "Reflective or Wet Surface"
    ActiveReflective --> WaterNormalPerturb: "kHybridReflFlagWaterFilmOptics: perturbWaterRippleNormal + effRough->0.028"
    WaterNormalPerturb --> VndfSample: "sampleGGXVNDF(V, N, effRough, R2+IGN blueNoise)"
    VndfSample --> HiZMarch: "Adaptive Hierarchical Hi-Z March (<= 32 steps, Uludag exact cell test)"

    HiZMarch --> SsrConfident: "hit == true AND confidence >= ssrConfidenceThreshold (0.85)"
    HiZMarch --> SsrMissOrLowConf: "miss OR confidence < 0.85 OR rayLeavesBehindCamera"

    SsrMissOrLowConf --> SimdCompact: "rtEnabled == true: simd_prefix_exclusive_sum -> 8 B MissedRayWorkItem"
    SsrMissOrLowConf --> IrradianceSky: "rtEnabled == false: mix(Irradiance+Sky, partialSSR, conf)"

    SimdCompact --> IndirectHwRt: "hybridReflPrepIndirectKernel -> dispatchThreadgroupsWithIndirectBuffer(64x1x1)"
    IndirectHwRt --> RtTriangleHit: "raytracing::intersector hit -> shade RtInstanceMaterial[instance_id]"
    IndirectHwRt --> RtSkyMiss: "RT miss -> sampleIrradianceAndSky()"

    SsrConfident --> TemporalParallax: "hybridReflTemporalResolveKernel"
    RtTriangleHit --> TemporalParallax: "blend with partial SSR if ssrConf > 0.01"
    RtSkyMiss --> TemporalParallax: "blend with partial SSR if ssrConf > 0.01"
    IrradianceSky --> TemporalParallax

    TemporalParallax --> SvfgAtrous: "P_virtual = P_surf + I * hitDist * parallaxWeight -> Karis-YCoCg + Moments"
    SvfgAtrous --> WaterComposite: "2-Iter Ping-Pong A-Trous (stride 1, 2) -> outputTexture()"
    WaterComposite --> [*]: "Optional Full-Res Fresnel + Beer-Lambert + Lekner-Dorf Composite"
```

```mermaid
flowchart TD
    PX["Pixel at traceCoord (fullCoord = traceCoord * traceScale)"] --> ZCHK{"depth <= 1e-6f?"}
    ZCHK -- Yes --> OUT0["Background: Write RGB=0, hitDist=maxRayDistCm"]
    ZCHK -- No --> DRY{"baseRough > 0.55 AND wetness < 0.04?"}
    DRY -- Yes --> FALLBACK_DRY["Skip SSR & HW-RT: Sample 3D Irradiance Vol + Z-Up Sky Gradient"]
    DRY -- No --> SSR["March Conservative MAX Hi-Z Pyramid (<= max_ssr_steps = 32)"]

    SSR --> HIT{"SSR Hit AND conf >= ssr_confidence_threshold (0.85)?"}
    HIT -- Yes --> FAST_SSR["Take Screen-Space Color (0 RT Cost, 0 WetBoost)"]
    HIT -- No --> RT_ON{"kHybridReflFlagHardwareRt Enabled AND MTLAccelerationStructure Bound?"}
    RT_ON -- No --> BLEND_SKY["Blend Partial SSR with 3D Irradiance + Sky Fallback"]
    RT_ON -- Yes --> COMPACT["Lock-Free 32-Lane SIMD Compact into 8 B MissedRayWorkItem"]
    COMPACT --> OVERFLOW{"dstIdx < maxMissedRays?"}
    OVERFLOW -- No --> INC_OVF["Increment worklistOverflowCount (keep fallback)"]
    OVERFLOW -- Yes --> HW_RT["Indirect Metal Hardware RT: raytracing::intersector (opaque triangles)"]
    HW_RT --> RT_HIT{"Triangle Intersected?"}
    RT_HIT -- Yes --> SHADE_MAT["Shade clamped RtInstanceMaterial (Emissive + Key Diffuse + Ambient)"]
    RT_HIT -- No --> RT_SKY["Sample 3D Irradiance Volume + Analytic Z-Up Sky Gradient"]
    SHADE_MAT & RT_SKY --> BLEND_PART["If partial SSR conf > 0.01: mix(rtColor, ssrColor, ssrConf), else 100% RT"]
```

### 2.2 Single-Encoder Indirect GPU Execution Sequence

```mermaid
sequenceDiagram
    participant Host as HybridReflectionsPipeline::encodeExecute
    participant Enc as Single MTLComputeCommandEncoder (HybridReflections.AllStages)
    participant WL as missedWorklistBuf_ (8 B/ray Private)
    participant IA as indirectArgsBuf_ (16 B Shared)
    participant Raw as rawOrScratchTex_ (RGBA16F)
    participant Hist as historyTex_[curr/prev] (RGBA16F)
    participant Mom as momentsTex_[curr/prev] (RG16F)

    Host->>Enc: Stage 0: hybridReflResetStatsKernel (1 thread)
    Enc->>Enc: MTLBarrierScopeBuffers
    Host->>Enc: Stage 1: hybridReflSsrCompactKernel (16x16 TG over traceW x traceH)
    Enc->>Raw: Write SSR hits + hitMetaTex_ (hitDistCm, effRough)
    Enc->>WL: 32-lane simd_prefix_exclusive_sum compact 8 B MissedRayWorkItem (1 atomic/SIMD!)
    Enc->>Enc: MTLBarrierScopeBuffers | MTLBarrierScopeTextures
    Host->>Enc: Stage 1.5: hybridReflPrepIndirectKernel (1 thread -> threadgroupsX = ceil(clamped/64))
    Enc->>IA: Write HybridRtIndirectArgs
    Enc->>Enc: MTLBarrierScopeBuffers
    Host->>Enc: Stage 2: dispatchThreadgroupsWithIndirectBuffer(IA, 64x1x1) -> hybridReflHardwareRtKernel
    WL-->>Enc: Read compacted pixelCoordPacked + unpackOct32(reflDirOct32)
    Enc->>Raw: Read-Modify-Write true behind-camera / off-screen RT hits + hitMetaTex_
    Enc->>Enc: MTLBarrierScopeTextures
    Host->>Enc: Stage 4a: hybridReflTemporalResolveKernel (8x8 TG)
    Raw-->>Enc: Read raw reflections + 3x3 Karis-YCoCg neighborhood
    Enc->>Hist: Write historyTex_[curr] (RGB + histLen<=32) via P_virtual parallax
    Enc->>Mom: Write momentsTex_[curr] (m1=luma, m2=luma^2)
    Enc->>Enc: MTLBarrierScopeTextures
    loop atrousIterations (default 2: stride 1, then stride 2)
        Host->>Enc: Stage 4b: hybridReflAtrousKernel (8x8 TG)
        Note over Raw,Hist: Ping-pong historyTex_[curr] <-> rawOrScratchTex_ (0 extra scratch VRAM!)
        Enc->>Enc: MTLBarrierScopeTextures
    end
    Note over Host: finalOutputTex_ = last written texture, historyIndex_ ^= 1
```

### 2.3 Exact Algorithms, Packing & Physical Optics Equations

#### 1. Zero-Drop Multi-Stripe Capacity, 2D Morton Z-Order Compaction & 8-Byte `MissedRayWorkItem`
Naive reflection worklists store 32–48 bytes per ray (world origin `float3` + direction `float3` + roughness + pixel coord) and silently drop excess rays whenever an indoor hall or wet plaza exceeds a capped worklist. `HybridReflections` solves both problems simultaneously (`HybridReflections.h:132–145`, `HybridReflections.hpp:563–670`, `HybridReflections.metal:576–668`):

```text
MissedRayWorkItem (8 bytes, 4-byte aligned — 1.98 MiB for 259,200 rays @ 960x540 half-res):
Offset 0..3 : uint32 pixelCoordPacked  [bits 31..16 = traceY (uint16) | bits 15..0 = traceX (uint16)]
Offset 4..7 : uint32 reflDirOct32      [bits 31..16 = snorm16 octY    | bits 15..0 = snorm16 octX]
```

- **Deterministic Zero-Drop Multi-Stripe Draining (`HybridStripeWindow` + `HybridStripeCursorAtomic`):** When `maxMissedRays_ >= traceW_ * traceH_` (default full capacity) or SSR-only, `encodeExecute()` runs one full-frame stripe. When `maxMissedRays_` is tightly capped below `traceW_ * traceH_`, `encodeExecute()` automatically partitions the trace grid into disjoint rectangular `HybridStripeWindow` stripes/tiles each covering `<= maxMissedRays_` pixels, resetting `stripeCursorBuf_->stripeMissedCount` between stripes while preserving cumulative `HybridReflectionStats` — guaranteeing **zero silently dropped RT rays** at any cap!
- **Threadgroup 2D Morton Z-Order Compaction (`morton4`, `tgMortonRank[256]`, `tgGroupMissMorton[32]`):** Within each `16×16` threadgroup, `hybridReflSsrCompactKernel` interleaves local `(tid.x, tid.y)` via `morton4(tid.x) | (morton4(tid.y) << 1)` into exact 2D Morton Z-order, runs a parallel intra-SIMD-group `simd_prefix_exclusive_sum` + `simd_sum`, executes **one** threadgroup-level `atomic_fetch_add_explicit(&stripeCursor->stripeMissedCount, tgMissTotal)` (and cumulative `stats->missedRayCount`), and scatters 8-byte `MissedRayWorkItem` records in Z-order so every 32-lane Metal RT wave traces a spatially coherent `8×4` micro-block!
- **Octahedral Encoding (`packOct32` / `unpackOct32`):** Projects unit reflection ray `R` onto the L1 octahedron and quantizes to `snorm16×2` (`~1e-5 rad` precision). `hybridReflHardwareRtKernel` reconstructs `worldPos` and `N` from the cached G-buffer at `fullCoord = traceCoord * traceScale`, saving 24+ bytes/ray.
- **Dynamic RT Material Buffer Growth (`HybridReflections.hpp`):** `uploadRtMaterials(mats)` starts at `max_rt_materials = 1024` (`64 KiB`), and automatically doubles capacity (`nextCap *= 2`) with zero arbitrary hard cap.

#### 2. Virtual-Hit-Point Optical Mirror Parallax (`0.0000 px` Reprojection Error!)
Standard screen-space surface motion reprojection (`prevViewProj * worldPos`) fails catastrophically on smooth/planar reflectors during lateral camera translation (`> 25 px` error at 1080p in Proof 2 of `DefaultVisualsReflectionsTest.mm:699–703`), causing smeared reflection lag and ghost trails.

For a planar mirror reflecting an object at distance `hitDistCm` along `R`, the optical virtual image behind the reflector plane is **fixed in world space** along the incoming view ray $\mathbf{I} = \operatorname{normalize}(\mathbf{P}_{\text{surf}} - \mathbf{C}_{\text{curr}})$:
$$\mathbf{P}_{\text{virtual}} = \mathbf{P}_{\text{surf}} + \mathbf{I} \cdot (\text{hitDist}_{\text{cm}} \cdot w_{\text{parallax}}), \qquad w_{\text{parallax}} = \mathbb{1}_{\text{VirtualHit}} \cdot \operatorname{saturate}(1 - 1.8 \cdot r_{\text{eff}})$$
$$\mathbf{uv}_{\text{prev}} = \operatorname{project}(\mathbf{VP}_{\text{prev}} \cdot [\mathbf{P}_{\text{virtual}}, 1]^T)$$
On smooth mirrors ($r_{\text{eff}} \to 0$), $w_{\text{parallax}} = 1.0$, locking the reflected lamp to **`0.0000 px`** parallax error across arbitrary lateral camera pans; on rougher lobes ($r_{\text{eff}} \ge 0.556$), $w_{\text{parallax}} \to 0$ smoothly blending back to surface reprojection where reflection lobes move with microsurface parallax!

#### 3. Prev-GBuffer Disocclusion, 2×2 Karis Resample, SVGF Moments & Zero-Extra-VRAM Ping-Pong A-Trous Denoiser
- **Temporal Accumulation (`hybridReflTemporalResolveKernel`, `HybridReflections.metal:830–1010`):**
  - **Prev-GBuffer Depth/Normal Disocclusion:** Accepts optional `prevHiZDepth` (`texture(8)`) and `prevGbufNormalRough` (`texture(9)`) passed to `encodeExecute(..., prevHiZDepth, prevGbufNormalRough)`. When bound, validates reprojected surface depth and normal continuity against the previous frame's G-buffer and immediately flags `disoccluded = true` on silhouette revelations so stale reflections never smear across newly uncovered surfaces.
  - **Manual 2×2 Validity-Masked & Karis-Weighted Resample:** Replaces unfiltered hardware bilinear history reads with a manual 2×2 tap gather that rejects invalid dry/sky neighbors and weights valid taps by `karisW = bw / (1.0f + lumaFloat(tapRgb))`, preventing sub-pixel HDR specular fireflies from bleeding into adjacent pixels.
  - **Reversible Karis-YCoCg Clipping & Moments:** Compresses the 3×3 neighborhood via `karisCompressHalf` / `karisDecompressHalf` into YCoCg moments `(μ_Y, σ_Y)` with adaptive clamp box `gamma = mix(1.35, 2.25, effRough)`. Tracks history length `histLen ∈ [1, 32]` in `historyTex_.a` and exponential moving luminance moments `(m_1, m_2) = (L, L²)` in `RG16Float` `momentsTex_`.
- **Contact-Hardening Edge-Stopping A-Trous (`hybridReflAtrousKernel`):**
  - Ping-pongs `historyTex_[currIdx] ↔ rawOrScratchTex_` across `atrous_iterations` (`stride = 1 << it`: `1, 2, ...`) — requiring **0 bytes** of extra denoiser scratch VRAM!
  - Variance-guided standard deviation: $\sigma_L = \sqrt{\max(m_2 - m_1^2, 0)}$.
  - Contact-hardening cone blur: `coneBlur = clamp((hitDist * rough) / max(centerLin * 0.15, 1.0), 0.0, 1.0)` shrinks off-center kernel weights to `0.25×` near tight contacts so puddle reflections remain razor-sharp right at boot soles and curb edges!
  - Full 5-term edge-stopping weight:
    $$w = K_{3\times 3} \cdot \operatorname{mix}(0.25, 1.0, \text{coneBlur}) \cdot \exp\!\left(-\frac{|z_c - z_q|}{z_c \sigma_z}\right) \cdot (\mathbf{N}_c \cdot \mathbf{N}_q)^{\sigma_n} \cdot \exp\!\left(-\frac{|L_c - L_q|}{\sigma_L \max(\sigma, 0.02) + 10^{-3}}\right) \cdot e^{-8|r_c - r_q|}$$
- **Depth/Normal-Aware 2×2 Bilateral Water Composite (`hybridReflCompositeWaterKernel`, `HybridReflections.metal:1231–1281`):** When `filteredReflect` is traced at half resolution (`reflW != fullW || reflH != fullH`), performs an explicit depth/normal-aware 2×2 bilateral upsample aligned to the half-res trace lattice (`powr(agree, svgfSigmaNormal) * wDepth` where `wDepth = 1 - smoothstep(0.2 * sigmaDepth * z, sigmaDepth * z, |z2 - z|)`) before applying Fresnel + Beer-Lambert water-film compositing so wet-puddle reflections never bleed across dry silhouettes or depth cliffs!

#### 4. Energy-Conserving Two-Layer Water-Film Optics & Analytic Rain Ripples
Bit-exact between `hybrid_refl_ref::*` (CPU) and `hybrid_refl_detail::*` (GPU), with **zero non-physical `wetBoost`**:
- **Exact Unpolarized Dielectric Air→Water Fresnel (`kWaterIor = 1.333`, `kWaterF0 = 0.020373188`):**
  $$\sin^2\theta_t = \frac{1 - \cos^2\theta_i}{n^2}, \qquad \cos\theta_t = \sqrt{\max(1 - \sin^2\theta_t, 10^{-6})}$$
  $$r_s = \frac{\cos\theta_i - n\cos\theta_t}{\cos\theta_i + n\cos\theta_t}, \qquad r_p = \frac{n\cos\theta_i - \cos\theta_t}{n\cos\theta_i + \cos\theta_t}, \qquad R = \frac{w}{2}(r_s^2 + r_p^2)$$
- **Two-Way Beer-Lambert Puddle Attenuation:**
  $$L_{\text{path, m}} = \frac{2 \cdot (0.01 \cdot d_{\text{puddle, cm}} \cdot w)}{\max(\cos\theta_t, 0.15)}, \qquad \mathbf{T}_{\text{total}} = (1 - R) \cdot e^{-\boldsymbol{\sigma}_a \cdot L_{\text{path, m}}}$$
  Strictly satisfies $R + T_{\text{total}, c} \le 1.00000$ across all angles $0^\circ..89^\circ$ and all RGB channels!
- **Lekner–Dorf Porous Substrate Darkening (`porosity = 0.75` in `hybridReflCompositeWaterKernel`):**
  $$\mathbf{a}_{\text{wet}} = \operatorname{mix}\!\left(\mathbf{a}_{\text{dry}},\; \frac{\mathbf{a}_{\text{dry}}}{1 + (n^2 - 1)(1 - \mathbf{a}_{\text{dry}})},\; w \cdot \text{porosity}\right)$$
- **Two-Octave Analytic Expanding Concentric Raindrop Ripples (`perturbWaterRippleNormal`):**
  Flattens horizontal wet puddles toward world `+Z` by `0.85 * puddleMask * saturate(baseN.z)` (where `puddleMask = saturate((w - 0.15) / 0.85)`), then sums analytic radial slope gradients $\frac{d}{dr}[e^{-1.85 t} e^{-(r - v t)^2 / b^2} \sin(k(r - v t))]$ over 3×3 Voronoi cells across two octaves:
  - Layer 0: `cellSize = 22.0 cm`, `waveSpeed = 18.0 cm/s`, `waveK = 1.35`, `amp = 0.055`
  - Layer 1: `cellSize = 14.0 cm` (offset `(+7.3, +11.9) cm`, time `1.23*t + 0.41`), `waveSpeed = 14.5 cm/s`, `waveK = 1.85`, `amp = 0.035`
- **Final Energy-Conserving Composite:** $\mathbf{L}_{\text{out}} = R \cdot \mathbf{L}_{\text{refl}} + \mathbf{T}_{\text{total}} \cdot \mathbf{L}_{\text{substrate, darkened}}$.

### 2.4 `HybridReflections` Struct Layouts, Metal Bindings & Config Reference

#### `HybridReflectionsUniforms` Byte-Offset Map (`480` bytes, `static_assert` verified)

```text
Offset   0..255 : float4x4 viewProj (0..63) | invViewProj (64..127) | prevViewProj (128..191) | invPrevViewProj (192..255)
Offset 256..271 : float4   cameraPosTime           (xyz = cam pos cm, w = world/rain time s)
Offset 272..287 : float4   viewportFullTrace       (xy = full W, H; zw = trace W, H)
Offset 288..303 : float4   skyZenithRain           (rgb = zenith radiance, w = rainRippleIntensity)
Offset 304..319 : float4   skyHorizonExp           (rgb = horizon radiance, w = irradiance exposure)
Offset 320..335 : float4   irradianceOriginInvSpan (xyz = 3D vol min cm, w = 1/span cm^-1)
Offset 336..351 : float4   keyLightDirIntensity    (xyz = unit key dir, w = key intensity)
Offset 352..367 : float4   keyLightColorAmbient    (rgb = key RGB, w = ambient fill)
Offset 368..383 : float4   waterAbsorptionDepth    (rgb = Beer-Lambert sigma_a m^-1, w = defaultPuddleDepthCm)
Offset 384..399 : float    nearPlaneCm | farPlaneCm | roughnessCutoff | wetnessFloor
Offset 400..415 : float    thicknessCm | maxRayDistCm | rtMinDistCm | ssrConfidenceThreshold
Offset 416..431 : float    temporalWeight | svgfSigmaDepth | svgfSigmaNormal | svgfSigmaLuminance
Offset 432..447 : uint32   hiZMipCount | maxSsrSteps | maxMissedRays | rtMaterialCount
Offset 448..463 : uint32   frameIndex | historyValid | flags (kHybridReflFlag*) | atrousStepPx (1, 2, 4...)
Offset 464..479 : uint32   speciesCount | float liquidFilmRoughness | float temperatureC | float relativeHumidity
```

*(Other `HybridReflections.h` structs: `MissedRayWorkItem` = **8 B**, `RtInstanceMaterial` = **64 B**, `HybridRtIndirectArgs` = **16 B**, `HybridReflectionStats` = **32 B**.)*

#### Metal Kernel Bindings (`HybridReflections.metal`)

| Kernel | Dispatch / TG | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `hybridReflBuildHiZKernel` | Per mip / `8×8×1` | None | `0`: `srcMip` (`read`); `1`: `dstMip` (`write`) |
| `hybridReflResetStatsKernel` | `1×1×1` / `1×1×1` | `0`: `stats`; `1`: `indirectArgs`; `2`: `stripeCursor` | None |
| `hybridReflSsrCompactKernel` | Per-stripe `HybridStripeWindow` / `16×16×1` | `0`: uniforms; `1`: `missedWorklist`; `2`: `stats`; `3`: `liquidSpecies`; `4`: `stripe`; `5`: `stripeCursor` | `0`: `hiZDepth`; `1`: `sceneColor`; `2`: `gbufNormalRough`; `3`: `gbufWetnessMotion`; `4`: `irradianceVol` (`3D`); `5`: `outReflectRaw`; `6`: `outReflectHitMeta`; `7`: `liquidOverlay` |
| `hybridReflPrepIndirectKernel` | `1×1×1` / `1×1×1` | `0`: uniforms; `1`: `stats`; `2`: `indirectArgs`; `3`: `stripeCursor` | None |
| `hybridReflHardwareRtKernel` | **Indirect** (`indirectArgs`) / `64×1×1` | `0`: uniforms; `1`: `missedWorklist`; `2`: `indirectArgs`; `3`: `rtMaterials`; `4`: `stats`; `5`: `rtScene` (`instance_acceleration_structure`) | `0`: `hiZDepth`; `1`: `gbufNormalRough`; `2`: `irradianceVol` (`3D`); `3`: `ioReflectRaw` (`read_write`); `4`: `ioReflectHitMeta` (`read_write`) |
| `hybridReflTemporalResolveKernel` | `(traceW+7)/8 × (traceH+7)/8` / `8×8×1` | `0`: uniforms | `0`: `reflectRaw`; `1`: `reflectHitMeta`; `2`: `prevHistory`; `3`: `prevMoments`; `4`: `hiZDepth`; `5`: `gbufNormalRough`; `6`: `outHistory`; `7`: `outMoments`; `8`: `prevHiZDepth` (opt); `9`: `prevGbufNormalRough` (opt) |
| `hybridReflAtrousKernel` | `(traceW+7)/8 × (traceH+7)/8` / `8×8×1` | `0`: uniforms (`atrousStepPx = 1<<it`) | `0`: `srcReflect`; `1`: `momentsTex`; `2`: `hitMetaTex`; `3`: `hiZDepth`; `4`: `gbufNormalRough`; `5`: `dstReflect` |
| `hybridReflCompositeWaterKernel` | `(fullW+7)/8 × (fullH+7)/8` / `8×8×1` | `0`: uniforms | `0`: `hiZDepth`; `1`: `gbufNormalRough`; `2`: `gbufWetnessMotion`; `3`: `substrateColor`; `4`: `filteredReflect`; `5`: `outComposite` |

#### Configuration Reference (`Engine/Config/Render/Visuals/hybrid_reflections_config.json`)

| JSON Key | C++ Field (`HybridReflectionsConfig`) | Default | Valid Range | Meaning |
| --- | --- | --- | --- | --- |
| `schema_version` | *(checked)* | `1` | `1` | Strict schema version |
| `default_enabled` | `defaultEnabled` | `true` | `bool` | Studio default-ON feature gate |
| `half_res_mode` | `halfResMode` | `true` | `bool` | `true` = trace at `ceil(W/2) × ceil(H/2)` (`960×540` @ 1080p); `false` sets `kHybridReflFlagFullRes` |
| `enable_hardware_rt` | `enableHardwareRt` | `true` | `bool` | Sets `kHybridReflFlagHardwareRt` (indirect Metal RT fallback) |
| `enable_water_film_optics` | `enableWaterFilmOptics` | `true` | `bool` | Sets `kHybridReflFlagWaterFilmOptics` (Fresnel + ripples + roughness collapse) |
| `enable_virtual_hit_reprojection` | `enableVirtualHitReprojection` | `true` | `bool` | Sets `kHybridReflFlagVirtualHitReproj` (`P_virtual = P_surf + I * hitDist`) |
| `enable_svgf_atrous` | `enableSvgfAtrous` | `true` | `bool` | Sets `kHybridReflFlagSvgfAtrous` (edge-stopping wavelet denoising) |
| `max_ssr_steps` | `maxSsrSteps` | `32` | `[1, 1024]` | Max adaptive Hi-Z SSR ray-march steps |
| `atrous_iterations` | `atrousIterations` | `2` | `[0, 32]` | Ping-pong A-Trous passes (`stride = 1, 2, 4...`) |
| `max_rt_materials` | `maxRtMaterials` | `1024` | `[1, 16777216]` | Initial RT material buffer capacity (auto-grows dynamically on upload!) |
| `max_missed_ray_fraction` | `maxMissedRayFraction` | `0.5` | `[0.01, 4.0]` | Worklist sizing: `max(64, ceil(traceW * traceH * fraction))` × `8 B` |
| `near_plane_cm` / `far_plane_cm` | `nearPlaneCm` / `farPlaneCm` | `2.0` / `100000.0` | `[0.01, 1e5]` / `[10, 1e9]` | Reversed-Z camera depth planes (cm) |
| `roughness_cutoff` / `wetness_floor` | `roughnessCutoff` / `wetnessFloor` | `0.55` / `0.04` | `[0, 1]` / `[0, 1]` | Dry/rough early-out cutoff & wetness override floor |
| `thickness_cm` / `max_ray_dist_cm` / `rt_min_dist_cm` | `thicknessCm` / `maxRayDistCm` / `rtMinDistCm` | `24.0` / `4500.0` / `1.0` | `[0.05, 1e6]` / `[1, 1e8]` / `[0.001, 1e4]` | SSR hit thickness, max trace distance, RT self-hit min bias (cm) |
| `ssr_confidence_threshold` | `ssrConfidenceThreshold` | `0.85` | `[0, 1]` | Rays below this SSR confidence compact into Hardware RT worklist |
| `temporal_weight` | `temporalWeight` | `0.9` | `[0, 0.99]` | SVGF temporal accumulation blend (clamped `<= 0.96` in shader) |
| `svgf_sigma_depth` / `normal` / `luminance` | `svgfSigmaDepth` / `Normal` / `Luminance` | `0.03` / `16.0` / `2.0` | `[5e-4, 100]` / `[0.5, 1024]` / `[0.05, 1000]` | A-Trous edge-stopping tolerances |
| `rain_ripple_intensity` / `default_puddle_depth_cm` | `rainRippleIntensity` / `defaultPuddleDepthCm` | `0.65` / `1.5` | `[0, 100]` / `[0, 1e5]` | Rain-ripple amplitude & default puddle depth floor (cm) |
| `water_absorption_sigma_m` | `waterAbsorptionSigmaM` | `[0.45, 0.12, 0.05]` | `[0, 1000]`³ | RGB Beer-Lambert water absorption coefficients (`m⁻¹`; red absorbs fastest) |

### 2.5 Shared Nearest-Surface Hi-Z Pyramid Builder (`HiZBuild.metal`) & Odd-Dimension Grid (`HiZGrid.h`)

Screen-space hierarchical ray marching in `HybridReflections.metal` and `HiZReflections.metal` requires a **conservative MAX** reversed-Z depth pyramid (storing the nearest occluding surface in each cell — distinct from `GpuVisibility`'s conservative MIN pyramid) and exact odd-dimension cell indexing. Both concerns are shared via two dedicated files under `OrraMetal/Engine/Render/Reflections/`:

#### 1. `OrraMetal/Engine/Render/Reflections/HiZBuild.metal` — Fused 4-Mip SPD & Odd-Dimension Max Reducers
Linked once by the runtime and orchestrated by `engine::render::reflections::HiZPyramid` (`HiZPyramid.hpp`, caching per-mip `MTLTexture` views for zero per-frame Objective-C allocations):

| Metal Kernel (`HiZBuild.metal`) | Threadgroup / SRAM | Bindings | Reduction Invariant & Dispatch Rule |
| --- | --- | --- | --- |
| **`hiZBuildSpd4Kernel`** | `16×16` (`1,344 B` SRAM: `tgMax16[16][16]`, `tgMax8[8][8]`, `tgMax4[4][4]`) | `buffer(0)`: `uint mipBatchCount`; `texture(0)`: `srcMip` (`read`); `texture(1..4)`: `dstMip1..4` (`write`) | Fuses `2..4` consecutive **strictly even-dimension** `2×2` max reductions into a single compute dispatch, early-returning after mip 2 (`mipBatchCount < 3`) or mip 3 (`< 4`). Dispatched by `HiZPyramid::encodeHiZBuild` whenever `batch >= 2` consecutive levels have even `(sw, sh)`. |
| **`hiZBuildMipKernel`** | `16×16` (`0 B` SRAM) | `texture(0)`: `srcMip` (`read`); `texture(1)`: `dstMip` (`write`) | Conservative single-mip max reduction for odd source dimensions (e.g., `240×135 → 120×67`). Evaluates the base `2×2` quad (`x0..x1`, `y0..y1`), and on the last column/row whenever `srcW` or `srcH` is odd (`oddX`, `oddY`), folds the trailing 3rd column `(base.x + 2, y0/y1)`, 3rd row `(x0/x1, base.y + 2)`, and corner `(base.x + 2, base.y + 2)` into `maxZ` so the nearest surface in any trailing odd strip is never dropped. |

#### 2. `OrraMetal/Engine/Render/Reflections/HiZGrid.h` — Exact Odd-Dimension Cell Boundary Mapping
- **Why It Exists:** Because `hiZBuildMipKernel` merges any trailing odd row/column into the last cell, computing `uv * mipSize` shifts every interior cell boundary across the screen and causes hierarchical DDA rays to misalign with conservative MAX bounds. `HiZGrid.h` (`namespace engine::render::reflections`, included by `HybridReflections.metal:8` and `HiZReflections.metal:8`) anchors every mip level strictly to power-of-two full-resolution texel spans (`span = float(1u << level)`).
- **Exact Primitives (preloaded for mips `0..15` into threadgroup SRAM by both reflection shaders):**
  - `struct HiZGrid { float2 cells, extent; uint2 last; };`
  - `hizGrid(uint2 fullSize, uint level) -> HiZGrid`: Computes `cells = float2(fullSize) / span`, `extent = span / float2(fullSize)`, and `last = max(uint2(1), fullSize >> uint2(level)) - 1u`.
  - `hizCell(HiZGrid grid, float2 uv) -> uint2`: Returns `min(uint2(max(0.f, uv * grid.cells)), grid.last)`, routing trailing odd-strip pixels cleanly into the final merged cell while leaving all interior cell edges exact.
  - `hizBoundary(HiZGrid grid, uint2 cell, float2 positive) -> float2`: Returns `(float2(cell) + positive) * grid.extent`, overriding the outer edge to exact `1.f` via `select` when `(cell == grid.last) & (positive > 0.f)` so DDA traversal exits the final merged cell cleanly at the UV border.

---

## 3. Unified Multi-Lobe AAA Shading Models & Separable Burley SSS (`AaaShadingModelsPipeline`)

- **Files:** `Engine/Render/Visuals/AaaShadingModels.{h,hpp,metal}`
- **Mirrored Config:** `Engine/Config/Render/Visuals/aaa_shading_models_config.json`

### 3.1 Architecture & Multi-Lobe Routing Decision Tree

Instead of UE 5.9's multi-pass Substrate slab memory hierarchy (hundreds of megabytes of slab G-buffers and tile classification lists), `AaaShadingModelsPipeline` evaluates **all seven physical shading models in one unified compute shader** (`aaaUnifiedShadeKernel`), outputting split `outDiffuseSss` (diffuse + SSS mask) and `outSpecularHdr` (specular/coat/hair/thin-film). Separating diffuse from specular allows `encodeSeparableBurleySss` to blur **only** subsurface diffuse radiance across shadow terminators in a single **`RG11B10Float` (4 B/px = `7.91 MiB` @ 1080p)** scratch texture while keeping skin specular, eyelashes, clearcoat, and thin-film highlights 100% razor-sharp!

```mermaid
flowchart TD
    IN["aaaUnifiedShadeKernel / aaaBrdfEvalBatchKernel"] --> MASK["activeLobes = matFlags & u.enabledLobeMask"]
    MASK --> HAIR{"activeLobes & kAaaLobeMarschnerHair?"}
    HAIR -- Yes --> H_EVAL["Evaluate Full 4*pi Cylindrical Marschner Hair (R + TT + TRT + Caustic Glints) -> specCos & totalCos"]
    HAIR -- No --> NDOTL{"NdotL <= 1e-5f?"}
    NDOTL -- Yes --> ZERO["Return 0"]
    NDOTL -- No --> F0["baseF0 = mix(useSubsurface ? skinF0(0.028) : 0.04, albedo, metallic)"]
    F0 --> TF{"(activeLobes & ThinFilm) AND thinFilmNm > 1 nm?"}
    TF -- Yes --> F_AIRY["F = Belcour-Barla 2017 Airy Interference (DC + m=1,2 XYZ->Rec709)"]
    TF -- No --> F_SCHL["F = Fresnel-Schlick(baseF0, VdotH)"]

    F_AIRY & F_SCHL --> SPEC_BR{"Specular Lobe Selector"}
    SPEC_BR -- "useSubsurface" --> SKIN2["Dual-Lobe Skin Specular: (1-wSebum)*GGX(a1) + wSebum*GGX(a2=2xRough) + Kulla-Conty MS"]
    SPEC_BR -- "Anisotropic AND |aniso|>1e-3" --> ANISO["Anisotropic GGX (ax, ay) + Kulla-Conty MS(sqrt(ax*ay))"]
    SPEC_BR -- "Default" --> ISO["Isotropic Height-Correlated Smith GGX + Kulla-Conty MS(alpha)"]

    SKIN2 & ANISO & ISO --> DIFF["Energy-Bounded Frostbite Burley Diffuse * (1-F)*(1-metal)"]
    DIFF --> SHEEN{"(activeLobes & FabricSheen) AND sheen > 1e-3?"}
    SHEEN -- Yes --> ADD_SH["Attenuate base by (1 - sheen * E_charlie); add Charlie NDF * Ashikhmin Vis"]
    SHEEN -- No --> COAT
    ADD_SH --> COAT{"(activeLobes & Clearcoat) AND clearcoat > 1e-3?"}
    COAT -- Yes --> ADD_CC["Attenuate base by (1 - Fcc); add Correlated GGX Clearcoat + MS"]
    COAT -- No --> SPLIT["Output Split diffCos (to Burley SSS) & specCos (direct to final composite)"]
    ADD_CC --> SPLIT
```

### 3.2 Complete Mathematical Formulation of All 7 Shading Lobes

#### 1. Kulla–Conty Energy-Conserving Multi-Scattering GGX (`AaaShadingModels.metal:66–107`)
Uses a slightly more conservative analytical single-scattering directional albedo exponent (`1.85` vs `1.60` in `ClusteredPBR`) so GPU White-Furnace integrals satisfy $E_{\text{ss}} + E_{\text{ms}} \le 1.005$ across **every** roughness $r \in [0.045, 1.0]$ and view angle $N\cdot V \in [0.05, 1.0]$:
$$E(\mu, \alpha) = 1 - \alpha^{1.85}\,\mu\ln\!\left(1 + \frac{1}{\mu}\right), \qquad E_{\text{avg}}(\alpha) = 1 - 0.5908629086\,\alpha^{1.85}$$
$$f_{\text{ms}}(V, L) = \frac{F_{\text{avg}}^2 E_{\text{avg}}}{1 - F_{\text{avg}}(1 - E_{\text{avg}})} \cdot \frac{(1 - E(N\cdot V, \alpha))(1 - E(N\cdot L, \alpha))}{\pi (1 - E_{\text{avg}})}$$

#### 2. Anisotropic GGX (`112–124, 396–408`)
With clamped `aniso ∈ [-0.95, +0.95]` and Burley aspect ratio $\text{aspect} = \sqrt{\max(1 - 0.9|a|, 0.05)}$:
$$\alpha_x = \begin{cases} \alpha / \text{aspect} & a \ge 0 \\ \alpha \cdot \text{aspect} & a < 0 \end{cases}, \qquad \alpha_y = \begin{cases} \alpha \cdot \text{aspect} & a \ge 0 \\ \alpha / \text{aspect} & a < 0 \end{cases}$$
$$D_{\text{aniso}} = \frac{1}{\pi \alpha_x \alpha_y \left((T\cdot H / \alpha_x)^2 + (B\cdot H / \alpha_y)^2 + (N\cdot H)^2\right)^2}$$
$$V_{\text{aniso}} = \frac{0.5}{N\cdot L\,\|(\alpha_x T\cdot V,\, \alpha_y B\cdot V,\, N\cdot V)\| + N\cdot V\,\|(\alpha_x T\cdot L,\, \alpha_y B\cdot L,\, N\cdot L)\|}$$
Paired with Kulla–Conty multi-scattering evaluated at the geometric-mean roughness $\sqrt{\alpha_x \alpha_y} = \alpha$.

#### 3. Dual-Lobe Skin Specular & Separable Burley Normalized SSS (`380–395, 460–465, 535–714`)
- **Dual-Lobe Skin Specular:** Uses dielectric epidermis `skinF0 = 0.028` (`IOR ≈ 1.4`) blended as `(1 - wSebum) * GGX(α₁) + wSebum * GGX(α₂)` where `wSebum = 0.15` and `r₂ = clamp(rough * 2.0, 0.35, 0.95)`, preserving crisp pore micro-glints plus broad sebum sheen while strictly conserving energy (`w1 + w2 == 1.0`).
- **2-Pass Separable Burley (2015) Normalized Diffusion Profile:**
  $$R_{1\text{D}}(r_{\text{mm}}, \mathbf{d}_{\text{mm}}) = \frac{e^{-r_{\text{mm}} / \mathbf{d}_{\text{mm}}} + e^{-r_{\text{mm}} / (3\mathbf{d}_{\text{mm}})}}{4\,\mathbf{d}_{\text{mm}}}$$
  with calibrated human skin mean free paths $\mathbf{d}_{\text{mm}} = (3.67,\; 1.37,\; 0.68)\text{ mm}$ (`R > G > B` produces realistic warm crimson light bleed across shadow terminators!).
- **World-Space Perspective Kernel Sizing & Cubic-Stretched Radial Taps (`sssRadialOffsetPx` / `sssRadialBinWidthPx`, `AaaShadingModels.metal:721–741`):** Computes `mmPerPx = max((centerLinCm * 10) / focalPx, 0.05)` and `maxSpanPx = clamp((3.5 * max(dMm)) / mmPerPx, 1.0, max(0.25 * dim, 32.0))`, taking `2 * sssTapRadius + 1` (`15` taps/axis by default) in `aaaSssHorizontalKernel` → `aaaSssVerticalCompositeKernel`. When `maxSpanPx > tapRad` (e.g., close-up portraits), radial tap positions stretch non-uniformly with a cubic schedule:
  $$r_{\text{px}}(k) = k + (\text{maxSpanPx} - R_{\text{tap}})\left(\frac{k}{R_{\text{tap}}}\right)^3, \qquad \Delta r_{\text{px}}(k) = \max\!\left(\tfrac{1}{2}\big(r_{\text{px}}(k+1) - r_{\text{px}}(k-1)\big),\; 0.5\right)$$
  guaranteeing `>= 1 px` dense inner sampling across the `[1..11 px]` Burley diffusion peak while still spanning the full `3.5 · d_max` tail with exact trapezoidal quadrature weights (`drMm`)!
- **16×16 Tile Early-Out & Strict Depth-Jump Isolation:** Uses `simd_any(sssMask > sssMinMask)` per 16×16 TG to skip non-skin tiles with **zero** bilateral taps. Across taps, any depth jump `dz > 4.0 * sssDepthEdgeCm` (`> 5.0 cm` default) sets `wDepth = 0.0` hard (otherwise `exp(-dz / sssDepthEdgeCm)`), guaranteeing `< 1e-3` bleed across foreground-to-background silhouettes (verified at `180 cm` edge in `DefaultVisualsReflectionsTest.mm:940`).

#### 4. Energy-Conserving Marschner / Chiang Hair & Fur BRDF (`209–291`)
Operates over the full $4\pi$ sphere around unit strand tangent $\mathbf{T}$ with **exact analytical CDF normalization** (`trimmedLogisticPdf`) so the White-Furnace spherical integral is strictly $\le 1.000$:
- **Cuticle Scale Shifts:** $\alpha_R = -2\,\delta_c$, $\alpha_{TT} = +\delta_c$, $\alpha_{TRT} = +3.5\,\delta_c$ (default $\delta_c = 0.035\text{ rad}$).
- **Longitudinal Lobes $M_p$:** Normalized exactly over $u = \sin\theta_i \in [-1, 1]$ via `trimmedLogisticPdf(sinThetaI - u0_p, s_p, -1 - u0_p, 1 - u0_p)` with widths $s_R = \max(0.25 r^2 + 0.04, 0.04)$, $s_{TT} = \max(0.5 s_R, 0.03)$, $s_{TRT} = \max(2.0 s_R, 0.08)$.
- **Azimuthal Lobes $N_p$:** Normalized exactly over $\phi \in [-\pi, \pi]$: $N_R = \frac{1}{4}\cos(\phi/2)$, $N_{TT} = \frac{1}{2}\text{trimmedLogistic}(\pi - \phi, s_{\text{azim}})$, and $N_{TRT}$ combining uniform scattering with a caustic double glint at $\phi_c = 0.65\text{ rad}$ weighted by `hair_glint_weight = 0.35`.
- **Fresnel & Melanin Shaft Absorption (`A_R + A_TT + A_TRT <= 1.0`):** Exact dielectric Fresnel $F(\cos\theta_d, \text{hairIor} = 1.55)$ and Chiang (2016) absorption $\boldsymbol{\sigma}_a = -0.5 \ln(\text{baseColor})$, $\mathbf{T}_{\text{shaft}} = e^{-2 \boldsymbol{\sigma}_a / \cos\theta_t}$:
  $$\mathbf{A}_R = F, \qquad \mathbf{A}_{TT} = (1 - F)^2 \mathbf{T}_{\text{shaft}}, \qquad \mathbf{A}_{TRT} = (1 - F)^2 F\,\mathbf{T}_{\text{shaft}}^2$$

#### 5. Belcour & Barla (2017) Analytical Thin-Film Airy Interference (`131–202`)
Computes exact spectral thin-film iridescence in closed form (0 lookup tables, 0 spectral loops!) via Gaussian-approximated CIE XYZ Fourier sensitivity `evalAirySensitivity(opdUm, shiftRad)` for optical path difference $\text{OPD}_{\mu\text{m}} = 2\,\eta_2\,(d_{\text{nm}} \cdot 10^{-3})\cos\theta_2$:
- Evaluates Air→Film dielectric Fresnel $R_{12}$ ($\phi_{12} = \pi$) and Film→Substrate complex conductor/dielectric Fresnel $R_{23}, \phi_{23}$ (deriving $\eta_3, \kappa_3$ directly from `baseF0` and `metallic`).
- Sums the Airy DC term $C_0 = R_{12} + R_s$ plus interference harmonics $m = 1, 2$ projected from CIE XYZ into linear Rec.709 RGB via `kXyzToRec709`, clamped strictly to $[0, 1]$. Verified on both oxidized steel (`η₂ = 1.95`) and oil/soap dielectric films (`η₂ = 2.05`) across `250 / 420 / 580 nm`!

#### 6 & 7. Dielectric Clearcoat & Charlie Fabric Sheen (`296–312, 428–451`)
- Charlie fabric sheen uses $(2 + r^{-1})(\sin^2\theta_h)^{1/(2r)}/(2\pi)$ for positive perceptual widths. At zero width the lobe has no finite contribution above the tangent plane. Ashikhmin visibility and directional albedo control the contribution and attenuation.
- Clearcoat uses correlated Smith GGX. Its dielectric reflectance at normal incidence is $((n-1)/(n+1))^2$, with $n$ from `clearcoat_ior`. The default of 1.5 gives 0.04.

### 3.3 `texLobeParams` G-Buffer Packing Contract & `AaaShadingModels` ABI

The unified shading kernel reads four normalized channels. Pack each channel once. When two active lobes share a channel, they receive the same value.

| Channel | Meaning in `aaaUnifiedShadeKernel` | Encoding |
| --- | --- | --- |
| `lp.r` | Clearcoat strength or normalized thin-film thickness | Zero disables the film. Positive values interpolate the configured `thin_film_min_nm` through `thin_film_max_nm`. |
| `lp.g` | Sheen weight or subsurface mask | `[0, 1]` |
| `lp.b` | Clearcoat and fabric sheen roughness | `[0, 1]` |
| `lp.a` | Material flags, bits 0–7 | `float(flags & 255u) / 255.0f`. The decoder always adds `kAaaLobeBasePbr`. The uniform mask controls higher bits for liquid and decay. |

#### `AaaShadingUniforms` Byte-Offset Map (`224` bytes, `static_assert` verified)

```text
Offset   0..63  : float4x4 invViewProj
Offset  64..79  : float4   cameraPosNearCm       (xyz = cam pos cm, w = nearPlaneCm)
Offset  80..95  : float4   keyLightDirIntensity  (xyz = unit L, w = key intensity)
Offset  96..111 : float4   keyLightColorAmbient  (rgb = key RGB, w = ambient irradiance)
Offset 112..127 : float4   sssMeanFreePathMm     (rgb = Burley d_mm, w = sssDepthEdgeCm)
Offset 128..143 : float4   skinSpecularParams    (x = skinF0, y = sebumWeight, z = sebumRoughScale, w = sssWorldScale)
Offset 144..159 : float4   hairDefaultParams     (x = hairIor, y = cuticleShiftRad, z = glintWeight, w = absorptionScale=1)
Offset 160..175 : float4   thinFilmDefaults      (x = defaultIor, y = minNm, z = maxNm, w = clearcoatIor)
Offset 176..191 : float4   viewportFocal         (xy = W, H; z = focalPx; w = farPlaneCm)
Offset 192..207 : uint32   enabledLobeMask | uint32 sssTapRadius | float sssMinMask | float exposure
Offset 208..223 : uint32   speciesCount | float liquidFilmRoughness | uint32 pad1 | uint32 pad2
```

*(Probe structs: `AaaBrdfEvalInput` = **112 B**, `AaaBrdfEvalOutput` = **32 B**.)*

#### Metal Kernel Bindings (`AaaShadingModels.metal`)

| Kernel | Dispatch / TG | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `aaaUnifiedShadeKernel` | `(W+7)/8 × (H+7)/8` / `8×8×1` | `0`: `AaaShadingUniforms` | `0`: `texDepth`; `1`: `texAlbedoMetal`; `2`: `texNormalRough`; `3`: `texTangentAniso`; `4`: `texLobeParams`; `5`: `outDiffuseSss`; `6`: `outSpecularHdr` |
| `aaaSssHorizontalKernel` | `(W+15)/16 × (H+15)/16` / `16×16×1` | `0`: `AaaShadingUniforms` | `0`: `texDiffuseSss`; `1`: `texDepth`; `2`: `outSssTemp` (`RG11B10Float`) |
| `aaaSssVerticalCompositeKernel` | `(W+15)/16 × (H+15)/16` / `16×16×1` | `0`: `AaaShadingUniforms` | `0`: `texSssTemp`; `1`: `texDiffuseMask`; `2`: `texSpecularHdr`; `3`: `texDepth`; `4`: `outFinalHdr` |
| `aaaBrdfEvalBatchKernel` | `count` / `64×1×1` | `0`: uniforms; `1`: `uint count`; `2`: `AaaBrdfEvalInput*`; `3`: `AaaBrdfEvalOutput*` | None |

#### Configuration Reference (`Engine/Config/Render/Visuals/aaa_shading_models_config.json`)

| JSON Key | C++ Field (`AaaShadingModelsConfig`) | Default | Valid Range | Live Audit Note |
| --- | --- | --- | --- | --- |
| `default_enabled` | `defaultEnabled` | `true` | `bool` | Studio default-ON flag |
| `enable_kulla_conty_ms` | `enableKullaContyMs` | `true` | `bool` | Bit 7 of the uniform mask controls multiple scattering. |
| `enable_anisotropic_ggx` / `burley_sss` / `marschner_hair` / `belcour_thin_film` / `clearcoat` / `fabric_sheen` | `enable*` | `true` (all 6) | `bool` | Mapped 1-to-1 to bits `1..6` of `enabledLobeMask` |
| `sss_mean_free_path_mm` | `sssMeanFreePathMm` | `[3.67, 1.37, 0.68]` | `[0.001, 1000]`³ | Calibrated human skin RGB mean free paths (mm) |
| `sss_depth_edge_cm` / `sss_tap_radius` / `sss_min_mask` / `sss_world_scale` | `sssDepthEdgeCm` / `TapRadius` / `MinMask` / `WorldScale` | `1.25` / `7` / `0.01` / `1.0` | `[1e-3, 1e5]` / `[1, 64]` / `[0, 1]` / `[0.01, 1000]` | Depth silhouette cutoff (`4×` hard kill), half-width taps (`15` taps/axis), tile skip mask, world scale |
| `skin_f0` / `skin_sebum_weight` / `skin_sebum_rough_scale` | `skinF0` / `SebumWeight` / `SebumRoughScale` | `0.028` / `0.15` / `2.0` | `[1e-3, 0.5]` / `[0, 1]` / `[0.25, 16]` | Dual-lobe human epidermis specular parameters |
| `hair_ior` / `hair_cuticle_shift_rad` / `hair_glint_weight` | `hairIor` / `CuticleShiftRad` / `GlintWeight` | `1.55` / `0.035` / `0.35` | `[1.05, 4]` / `[0, 1]` / `[0, 1]` | Keratin IOR, cuticle tilt shift, TRT caustic glint blend |
| `thin_film_default_ior` / `thin_film_min_nm` / `thin_film_max_nm` | `thinFilmDefaultIor` / `thinFilmMinNm` / `thinFilmMaxNm` | `1.5` / `100` / `1200` | `[1.01, 5]` / `[0.1, 1e5]` / `[1, 1e6]` | Thin-film index and endpoints in nanometres |
| `clearcoat_ior` | `clearcoatIor` | `1.5` | `[1.01, 5]` | Sets dielectric reflectance. |
| `liquid_film_roughness` | `liquidFilmRoughness` | `0.045` | `[0, 1]` | Use the same resolved value for direct light, `ReflectionFilm` and `hiZSkyFilm`. |
| `liquid_motion_roughness` / `liquid_motion_speed_mps` | `liquidMotionRoughness` / `liquidMotionSpeedMps` | `0.18` / `0.8` | `[0, 1]` / `[1e-6, 1e6]` | Additional RMS roughness and reference speed for moving films |
| `near_plane_cm` / `far_plane_cm` / `exposure` | `nearPlaneCm` / `farPlaneCm` / `exposure` | `2.0` / `100000.0` / `1.0` | `[0.01, 1e5]` / `[10, 1e9]` / `[1e-4, 1e6]` | Depth linearization planes & linear shading exposure |

### 3.4 Shared Surface Film Encoding (`FilmSurface.h`) & Liquid Species Table Validation (`LiquidTable.hpp`)

Direct lighting (`AaaShadingModelsPipeline`), hybrid reflections (`HybridReflectionsPipeline`), and Hi-Z SSR (`CheckerboardTAA.hpp`) all evaluate the same physical liquid surface coat (film thickness measured perpendicular to the surface in millimetres) and index the same `LiquidSpeciesGpu` (`192 B` ABI from `Engine/Physics/Thermo/LiquidSpecies.h`) GPU buffer. Two small headers under `OrraMetal/Engine/Render/Visuals/` enforce exact cross-pass parity and buffer safety:

#### 1. `OrraMetal/Engine/Render/Visuals/FilmSurface.h` — MSAA-Safe Wet Film Encoding & Roughness Closure
Dual C++20 / Metal header (`namespace engine::render::visuals`, included by `AaaShadingModels.{h,hpp,metal}`, `HybridReflections.{h,hpp,metal}`, and `CheckerboardTAA.hpp`):

| Symbol (`FilmSurface.h`) | Formula / Value | Physical & FP16/MSAA Invariant |
| --- | --- | --- |
| `kAaaLiquidFilmRoughness` *(host C++)* | `0.045f` | Canonical default liquid-film perceptual roughness shared across direct light, `ReflectionFilm`, and `hiZSkyFilm`. |
| `filmDirectionScale(fraction)` / `filmAreaFromDirection(magnitude)` | Wet: `128.f * fraction`, Dry: `1.f / 128.f`; area = `min(1.f, magnitude / 128.f)` | Packs both hit normal direction and wet coverage fraction into the `RGBA16Float` normal `xyz` channels across mixed wet/dry MSAA pixels: $128^2 = 16{,}384 < 65{,}504$ preserves FP16 squared-norm headroom while capping a dry sample's spurious area bleed at $2^{-14}$. |
| `traceFilmReturn(roughness, coverage, cutoff, floorAmount)` | `roughness <= cutoff \|\| coverage >= floorAmount` | Unified reflection trace eligibility gate evaluated identically on CPU and GPU. |
| `filmTransferCode(weight)` / `filmTransferWeight(code)` | `weight * 8192.f` / `code * (1.f / 8192.f)` | Packs dimensionless wet-transfer weight into `RGBA16Float.w` (`0` tags dry normals). Power-of-two scale `8192` keeps four full-weight MSAA samples at `32,768 < 65,504` without FP16 overflow while preserving sub-pixel low-weight precision. |
| `filmWidthCode(width, transferCode)` / `filmWidthFromCode(widthCode, transferCode)` | `(width + 1/128) * transferCode`; decode `clamp(widthCode / transferCode - 1/128, 0, 1)` (`0` if `transferCode <= 0`) | Premultiplies perceptual roughness width by `transferCode` (with `1/128` bias so zero-roughness mirrors remain distinguishable from dry zero codes through hardware MSAA resolve). |
| `filmContactCoverage(filmMm, iridescent)` | `clamp(filmMm / (iridescent ? 0.00008f : 0.12f), 0, 1)` | Maps film thickness in mm to `[0, 1]` contact coverage (`80 nm` full cover for thin-film iridescent oil vs `0.12 mm` for water/liquid coats). |
| `filmSurfaceRoughness(aged, liquid, filmMm, iridescent, meniscus)` | `fill = iridescent ? filmContactCoverage(filmMm, true) : filmMm * 1.5f`; exact `liquid` if `fill >= 1`, else `lerp(aged, liquid, max(0, fill))` pulled `0.70 * meniscus` toward `liquid` | Guarantees exact endpoint round-tripping to `liquid` roughness even on ultra-rough dry substrates once full coverage is reached. |

#### 2. `OrraMetal/Engine/Render/Visuals/LiquidTable.hpp` — `LiquidSpeciesGpu` Buffer Bounds Verification
Host C++20 validation helper (`namespace engine::render::visuals`, included by `AaaShadingModels.hpp:5` and `HybridReflections.hpp:5`):
- **Why It Exists:** Prevents out-of-bounds GPU table reads or mis-sized custom liquid species streams when callers bind a custom `MTLBuffer` instead of the built-in 14-species catalog (`kLiquidSpeciesBuiltinCount = 14u`, stride `sizeof(LiquidSpeciesGpu) = 192 B`).
- **`liquidTableCount(size_t bytes, uint32_t supplied = 0) -> uint32_t`:** Computes `available = bytes / sizeof(LiquidSpeciesGpu)`. Accepts an explicit subrange `supplied` (`1 <= supplied <= available`, allowing padded buffers); when `supplied == 0`, requires `available > 0`, exact stride divisibility (`bytes % stride == 0`), and `available <= UINT32_MAX`; otherwise throws `std::invalid_argument("Liquid table and selected record count disagree")`.
- **`boundLiquidTableCount(size_t bytes, uint32_t requested, bool custom) -> uint32_t`:** Called directly before Metal encoding in `AaaShadingModelsPipeline` (`AaaShadingModels.hpp:261, 340`) and `HybridReflectionsPipeline` (`HybridReflections.hpp:778-779`). When a custom buffer is bound (`custom == true`) while `requested` still holds the default `kLiquidSpeciesBuiltinCount` (`14u`), passes `0u` into `liquidTableCount` so the real entry count of the custom buffer is inferred and verified strictly rather than silently indexing `14` records.

---

## 4. XeGTAO, Contact Micro-Shadows, Reactive TSR & Cloud God-Rays (`GtaoAndTemporalVisualsPipeline`)

- **Headers:** `OrraMetal/Engine/Render/Visuals/GtaoAndTemporalVisuals.h` (ABI + feature masks), `OrraMetal/Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp` (config + octahedral decoder + uniform builder + pipeline)
- **Shaders:** `OrraMetal/Engine/Render/Visuals/GtaoAndTemporalVisuals.metal` (6 compute kernels, `-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror`)
- **Config:** `OrraMetal/Engine/Config/Render/Visuals/gtao_and_temporal_visuals_config.json`
- **Namespace:** `engine::render::visuals`

### 4.1 Four Scene-Grounding Systems in One Compact Stack

`GtaoAndTemporalVisualsPipeline` bundles the four environmental grounding and temporal stability passes that separate flat CGI from cinema lighting — in **~25.5 MiB unaliased at 1080p** (only **~10.5 MiB transient** once `tsrHistoryTex_[0..1]` are accounted for as persistent display history):

1. **Multi-Bounce XeGTAO + Octahedral Bent Normals + Specular Micro-Occlusion + Optional Bilateral Upsample (`gtaoBentNormalKernel` & `gtaoBilateralUpsampleKernel`):** Ground-Truth Ambient Occlusion (Jimenez et al. 2016 + Intel XeGTAO mip-mapped depth L1 optimization) evaluated at half resolution (`960 × 540` for 1080p internal) and packed into a single `RGBA8Unorm` texture (**4 B/px** = `1.978 MiB` raw / `2.07 MB` SI). Hits **< 0.15 ms** on Apple M5 Max (enforced as a hard CI gate in `DefaultVisualsReflectionsTest.mm:1553`). For crisp full-resolution silhouettes, `encodeGtaoBilateralUpsample(...)` runs `gtaoBilateralUpsampleKernel` into a caller-provided full-res `RGBA8Unorm`/`RGBA16Float` target (zero extra pipeline VRAM when unused), evaluating a 2×2 depth/normal bilateral filter (`w = max(wx*wy, 1e-4) * exp(-dz^2) * pow(saturate(dot(centerN, tapN)), 8)` with `invDepthSigma = 1 / max(centerLinCm * 0.04, 2.0)`) and re-normalizing the decoded octahedral bent normal before re-encoding.
2. **4-Step Fine Screen-Space Contact Micro-Shadows (`contactMicroShadowKernel`):** Marches 4 spatially jittered steps (`18 cm` ray length, `8 cm` thickness, `0.4 cm` normal bias) in screen space toward the key light, writing `R8Unorm` (`1 B/px` = `1.978 MiB` raw @ 1080p). Grounds boot soles, cobblestone seams, eyelashes, coat lapels, and narrow cracks where cascaded shadow map slope-scale bias inevitably detaches shadows.
3. **Reactive-Masked Temporal Super-Resolution (`tsrReactiveMaskKernel` → `tsrReactiveResolveKernel`):** Solves the #1 failure mode of standard TAA/TSR — ghosting and smearing on moving thin specular highlights, wet reflections, hair strands, rain streaks, and unflagged glints — by coupling a dilated `R8Unorm` reactive mask with an automatic temporal luminance-discontinuity detector, **reversible-Karis 5-tap Catmull-Rom bicubic reprojection (`sampleCatmullRom5Karis`)**, closest-depth velocity dilation, and Karis-YCoCg ray-AABB clipping into ping-pong display history buffers (`MTLPixelFormatRG11B10Float` default for 4K VRAM parity, or opt-in **`MTLPixelFormatRGBA16Float`** via `initialize(..., tsrHistoryFormat)` for zero 10-bit blue/chroma banding in HDR mastering!). Verified **> 2.5× (up to 5×) sharper moving specular peaks** with `< 0.25` trailing ghosting.
4. **Cloud-Shadow → Froxel Volumetric God-Rays (`cloudGodRayFroxelKernel` + `cloudGodRayCompositeKernel`):** Single-pass fused Z-sweep across a `128 × 72 × 64` `RGBA16Float` froxel volume (`4.50 MiB` / `4.72 MB` SI) projecting every froxel world center along the sun vector onto a 2D sky cloud-shadow transmittance deck (`cloud_altitude_cm = 12000`), evaluating dual-lobe Mie Henyey-Greenstein scattering and analytical Beer-Lambert slice integration, then compositing via a single 3D trilinear lookup.

### 4.2 Reactive TSR State Machine (`stateDiagram-v2`)

```mermaid
stateDiagram-v2
    [*] --> FirstFrameOrReset : "historyValid == false OR !kGtaoFlagReactiveTsr"
    FirstFrameOrReset --> SharpCurrentOnly : "3x3 sub-pixel Gaussian exp(-4*dPx^2)"
    SharpCurrentOnly --> StoreDisplayHistory : "Clamp [0..65000] -> RG11B10Float"

    [*] --> BuildReactiveMask : "historyValid == true AND kGtaoFlagReactiveTsr"
    BuildReactiveMask --> DilateExplicitHints : "3x3 max over hair(R), rain(G), wetSpec(B*0.85) with 0.85 neighbor falloff"
    DilateExplicitHints --> AutoGlintDetector : "Compare curL vs prevL at uv+mot; trigger if relDiff > 0.45 && speedPx > 0"
    AutoGlintDetector --> WriteR8Mask : "outReactiveMask = saturate(max(explicit, auto))"
    WriteR8Mask --> MemoryBarrierTex : "MTLBarrierScopeTextures (same compute encoder)"

    MemoryBarrierTex --> ClosestDepthDilation : "3x3 reversed-Z max(depth) -> closestCoord motionUv"
    ClosestDepthDilation --> BoundsCheck : "prevUv = uv + motionUv"
    BoundsCheck --> DisoccludedFallback : "prevUv outside [0, 1]^2"
    DisoccludedFallback --> StoreDisplayHistory : "resolvedRgb = currRgb (0% history)"

    BoundsCheck --> BicubicReproject : "prevUv inside [0, 1]^2"
    BicubicReproject --> ReactiveTightenAABB : "sampleCatmullRom5 -> Karis-YCoCg; gamma = mix(tsrVarianceGamma, 0.50, reactive)"
    ReactiveTightenAABB --> RayClipAABB : "clipToAabb(histYcc, mu - gamma*sigma, mu + gamma*sigma)"
    RayClipAABB --> ComputeBlendWeight : "histWeight = clamp(baseW * (1/(1+speedPx*motionReject)) * (1 - reactive*suppress), 0, 0.95)"
    ComputeBlendWeight --> TemporalBlend : "resolvedRgb = mix(currRgb, clippedHist, histWeight)"
    TemporalBlend --> StoreDisplayHistory : "Ping-pong tsrHistIdx_ ^= 1"
    StoreDisplayHistory --> [*]
```

### 4.3 Multi-Bounce XeGTAO + Analytical Bent Normals + Specular Occlusion Mathematics

#### Ultra-Fast 2-FMA View-Space Reconstruction (`GtaoAndTemporalVisuals.metal:85–89`)
Instead of multiplying every depth tap by a full `4×4` inverse projection matrix (`16 FMAs + reciprocal`), `gtaoBentNormalKernel` reconstructs view-space positions (`+X` right, `+Y` up, `+Z` forward) in **2 FMAs** from the orthonormal camera basis stored in `GtaoTemporalUniforms`:

$$\text{linZ} = \frac{z_{\text{near}} \cdot z_{\text{far}}}{\max\!\left(z_{\text{rev}} \cdot (z_{\text{far}} - z_{\text{near}}) + z_{\text{near}},\, 10^{-5}\right)}, \qquad \mathbf{P}_{\text{view}} = \begin{pmatrix} \text{ndc}_x \cdot \tan(\text{fov}_X/2) \cdot \text{linZ} \\ \text{ndc}_y \cdot \tan(\text{fov}_Y/2) \cdot \text{linZ} \\ \text{linZ} \end{pmatrix}$$

World normals are rotated into view space via three dot products against `cameraRightTanX.xyz`, `cameraUpTanY.xyz`, and `cameraForwardFarCm.xyz`.

#### Eberly / Intel Minimax `fastAcos` & Mip-Mapped Depth Sampling (`GtaoAndTemporalVisuals.metal:77–82, 254–296`)
- **Minimax `fastAcos(x)`:** Evaluates `(-0.156583 * |x| + pi/2) * sqrt(1 - |x|)` (reflected across $\pi$ for $x < 0$). Peak error is `< 7e-5 rad` at **4× higher throughput** than IEEE `acos`.
- **Slice Loop (`s = 0 .. gtaoSlices - 1`, default `2`):** Each slice picks a spatio-temporally jittered screen-space angle $\phi = ((s + n_0) / N_{\text{slices}})\,\pi$, projects $\mathbf{N}_{\text{view}}$ onto the slice plane orthogonal to $\mathbf{V}$ to obtain projected normal length $\|\mathbf{N}_{\perp}\|$ (`projNLen`) and signed tilt angle $\gamma \in [-\pi, \pi]$. Initial tangent-plane horizons `lowCosH1`, `lowCosH2` initialize `maxCosH1`, `maxCosH2` strictly on the unoccluded hemisphere.
- **Step Loop (`step = 0 .. gtaoStepsPerSide - 1`, default `3` per side = `12` taps total for 2 slices):** Quadratic sample distribution:

$$r_{\text{px}} = \max\!\left(\left(\frac{\text{step} + 0.35 + 0.55\,n_1}{N_{\text{steps}}}\right)^2 R_{\text{screen}},\, 1.5\right), \qquad \text{mipLevel} = \text{clamp}\!\left(\lfloor\log_2(r_{\text{px}})\rfloor - 2,\, 0,\, 4\right)$$

  Sampling higher depth mips at larger screen radii keeps texture fetches coherent inside Apple Silicon's L1 texture cache (and gracefully clamps to mip `0` when bound to a non-mipmapped depth texture). Samples beyond $2.5\,R_{\text{world}}$ (`distSq >= 6.25 * worldRadiusCm^2`) are rejected to prevent background halos, while closer samples blend toward `lowCosH` using linear distance falloff `saturate((R_world - dist) / (R_world * falloffRange))`.

#### Exact Jimenez (2016) Eq. 9 Visibility & Analytical Bent Normal (`GtaoAndTemporalVisuals.metal:299–333`)
After clamping horizon angles $h_1, h_2 \in [\gamma - \pi/2, \gamma + \pi/2]$, each slice integrates cosine-weighted hemisphere visibility and the exact cosine-weighted unoccluded bent normal vector in the $(\mathbf{V}, \mathbf{O})$ orthonormal slice basis:

$$\text{vis}_k = \frac{1}{4}\!\left(-\cos(2h_k - \gamma) + \cos\gamma + 2h_k\sin\gamma\right), \qquad \text{AO}_{\text{raw}} = \text{saturate}\!\left(\frac{1}{N_{\text{slices}}}\sum_{s=0}^{N_{\text{slices}}-1} \|\mathbf{N}_{\perp,s}\|\,(\text{vis}_{1,s} + \text{vis}_{2,s})\right)$$

$$I_V = \frac{1}{2}\!\left((h_1 - h_2)\cos\gamma + \frac{1}{2}(\sin(2h_1-\gamma) - \sin(2h_2-\gamma))\right), \quad I_O = \frac{1}{2}\!\left((h_1 - h_2)\sin\gamma - \frac{1}{2}(\cos(2h_1-\gamma) - \cos(2h_2-\gamma))\right)$$

$$\mathbf{B}_{\text{view}} = \text{normalize}\!\left(\sum_{s=0}^{N_{\text{slices}}-1} \|\mathbf{N}_{\perp,s}\|\,(I_{V,s}\,\mathbf{V} + I_{O,s}\,\mathbf{O}_s)\right)$$

> **Critical Implementation Note (`GtaoAndTemporalVisuals.metal:309–310`):** Notice that `visAccum` multiplies by `projNLen` and divides **only** by `slices` — it intentionally does **NOT** divide by `sum(projNLen)`. Dividing by `projNLen` is a notorious GTAO bug that over-darkens grazing walls and breaks flat-plane energy neutrality (`AO = 1.0`).

#### Jimenez Multi-Bounce Albedo Boost & Lagarde Specular Micro-Occlusion
- **Multi-Bounce Cubic Fit (`gtaoMultiBounceRgb`):** For albedo $\rho \in [0, 1]^3$, evaluates $\mathbf{a} = 2.0404\rho - 0.3324$, $\mathbf{b} = -4.7951\rho + 0.6417$, $\mathbf{c} = 2.7552\rho + 0.6903$, returning $\max(\text{AO}_{\text{raw}},\, ((\text{AO}_{\text{raw}}\mathbf{a} + \mathbf{b})\text{AO}_{\text{raw}} + \mathbf{c})\text{AO}_{\text{raw}})$. The kernel stores the Rec. 709 luminance (`lumaFloat`) of this boosted RGB into channel `B` of `gtaoBentNormalTex_` so all four signals fit in 4 bytes/pixel (`RGBA8Unorm`).
- **Lagarde / Jimenez Specular Micro-Occlusion (`gtaoSpecularOcclusion`):**
  $$O_{\text{spec}} = \text{saturate}\!\left(\max(\mathbf{N}\cdot\mathbf{V} + \text{AO}_{\text{raw}},\, 10^{-4})^{\exp_2(-16\alpha_{\text{rough}} - 1)} - 1 + \text{AO}_{\text{raw}}\right)$$
  Stored in channel `A` of `gtaoBentNormalTex_`. Suppresses light-leaking ambient specular reflections inside deep occluded pockets while preserving grazing Fresnel sheen on smooth open surfaces.
- **Octahedral Bent Normal Packing (`encodeOctUnorm` / `decodeGtaoBentNormalOct`):** World-space bent normal $\mathbf{B}_{\text{world}}$ is projected onto the unit $L_1$ octahedron, folded for $z < 0$, and remapped to `[0, 1]^2` into `RG` of `RGBA8Unorm` (8 bits/axis ≈ `< 0.4°` angular quantization error, bit-matched by the CPU helper `decodeGtaoBentNormalOct(u, v)` in `GtaoAndTemporalVisuals.hpp:131`).

### 4.4 4-Step Fine Contact Micro-Shadows (`contactMicroShadowKernel`)

Executes at full internal resolution (`8×8` TG, `R8Unorm` = `1 B/px`):
1. Early-outs sky (`depth <= 1e-6` → `1.0`), disabled flag (`!kGtaoFlagContactShadow` → `1.0`), and back-facing surfaces (`dot(N, L) <= 0.01` → `0.0`).
2. Reconstructs world position via `u.invViewProj`, offsets `rayStart = worldPos + N * biasCm` (`0.4 cm` default), computes `rayEnd = rayStart + L * rayLenCm` (`18.0 cm` default), and projects both endpoints into screen-space UVZ (`ss0`, `ss1`). Rejects rays whose clip $w \le 10^{-4}$.
3. Marches `contactSteps` (`4` default) jittered steps:
   $$t_s = \frac{s + 0.35 + 0.50\,n_0}{N_{\text{steps}}}, \qquad \Delta z = z_{\text{ray,lin}}(t_s) - z_{\text{surf,lin}}(\text{curr}_{xy})$$
   Whenever `biasCm < diff < thicknessCm` (`0.4 cm < diff < 8.0 cm`), records an occlusion hit attenuated near the ray end by `edgeFade = 1 - smoothstep(0.7, 1.0, t)` to eliminate hard truncation bands.
4. Outputs `vis = saturate(1 - maxOcclusion * contactStrength)` (default `strength = 0.85`). Downstream deferred/forward shaders multiply the direct sun/key shadow term by `min(csmShadow, contactVis)`.

### 4.5 Reactive-Masked Temporal Super-Resolution (`tsrReactiveMaskKernel` + `tsrReactiveResolveKernel`)

Both kernels execute inside a **single compute command encoder** separated by `[enc memoryBarrierWithScope:MTLBarrierScopeTextures]` (`GtaoAndTemporalVisuals.hpp:302–328`).

#### Pass 3a: Reactive Mask Builder (`tsrReactiveMaskKernel`, internal res, `R8Unorm`)
Combines two orthogonal reactivity sources so both artist-tagged VFX and unflagged procedural specular sparkles stay crisp:
1. **3×3 Max Dilation of Explicit Hints (`texReactiveHints`, `RGBA8Unorm`):**
   - `R`: thin hair strands & alpha cutouts (weight `1.0`)
   - `G`: rain streaks & high-speed particles (weight `1.0`)
   - `B`: wet-surface dynamic reflections (weight `0.85`)
   - Center texel carries `1.0×` radial weight; 8 immediate neighbors carry `0.85×` weight, ensuring sub-pixel moving edges suppress history across the full Catmull-Rom footprint.
2. **Automatic Specular / Luminance Temporal Discontinuity Detector:** When `historyValid` (bit 16 of `flagsHistory`) is set, reprojects `prevUv = uv + motionUv` into `texPrevDisplay` and computes:
   $$\text{relDiff} = \frac{|L_{\text{cur}} - L_{\text{prev}}|}{\max(\max(L_{\text{cur}}, L_{\text{prev}}),\, 0.25)}, \qquad r_{\text{auto}} = \text{saturate}\!\big((\text{relDiff} - 0.45)\cdot 1.6\big)\cdot\text{saturate}\!\big(0.5\,\|\mathbf{v}_{\text{disp,px}}\|\big)$$
   Catches sudden bright specular glints on moving surfaces even when the material author wrote `0` to `texReactiveHints`.

#### Pass 3b: Reactive Resolve & Upscale (`tsrReactiveResolveKernel`, display res, `RG11B10Float` or opt-in `RGBA16Float`)
1. **Unjittered Sub-Pixel Reconstruction:** Computes `unjitterUv = saturate(uv - tsrJitterParams.xy / intSize)` and gathers a `3×3` internal-resolution neighborhood around `baseIntCoord`:
   - Evaluates a sharp sub-pixel Gaussian kernel $w = \exp(-4\,\|\mathbf{d}_{\text{px}}\|^2)$ in linear RGB so thin 1-px highlights and hair strands are not pre-blurred before upscaling.
   - Simultaneously performs **reversed-Z closest-depth velocity dilation** (`max(depth)` wins `closestCoord`) so foreground silhouettes carry foreground motion vectors onto antialiased edges.
   - Accumulates 1st/2nd moments (`m1`, `m2`) and tight bounds (`minY`, `maxY`) in **Karis-compressed YCoCg** space ($\mathbf{c}' = \mathbf{c} / (1 + L(\mathbf{c}))$), preventing HDR fireflies from exploding neighborhood variance $\sigma$.
2. **Reversible-Karis 5-Tap Catmull-Rom Bicubic History Reprojection (`sampleCatmullRom5Karis`):** Applies reversible Karis compression before combining the 5 bilinear-grouped Catmull-Rom taps on `texPrevHistory` at `prevUv = uv + motionUv(closestCoord)` — eliminating dark negative-lobe ringing around high-contrast HDR specular edges while preserving crisp sub-pixel detail across camera motion.
3. **Reactive AABB Tightening, History Weight Suppression & Opt-In `RGBA16Float` History:**
   $$\gamma = \text{mix}(\text{tsrVarianceGamma},\, 0.50,\, r), \qquad \text{AABB} = [\max(\mathbf{Y}_{\min}, \boldsymbol{\mu} - \gamma\boldsymbol{\sigma}),\, \min(\mathbf{Y}_{\max}, \boldsymbol{\mu} + \gamma\boldsymbol{\sigma})]$$
   $$w_{\text{hist}} = \text{clamp}\!\left(w_{\text{base}} \cdot \frac{1}{1 + \|\mathbf{v}_{\text{disp,px}}\|\,\text{motionReject}} \cdot (1 - r\cdot\text{reactiveSuppress}),\, 0,\, 0.95\right)$$
   At `r = 1.0` with default `tsr_reactive_suppression = 0.92` and `tsr_base_history_weight = 0.90`, the variance AABB tightens from `1.25σ` to `0.50σ`, history clips along the exact ray toward the box center (`clipToAabb`), and history weight drops from `0.90` to **`0.072`** (92.8% fresh signal!). Output is clamped to `[0, 65000]` before writing `tsrHistoryTex_` (`RG11B10Float` default, or `RGBA16Float` when opted in via `initialize(..., MTLPixelFormatRGBA16Float)` and queried via `tsrHistoryFormat()`).

### 4.6 Cloud-Shadow → Froxel Volumetric God-Rays (`cloudGodRayFroxelKernel` + `cloudGodRayCompositeKernel`)

#### Single-Pass Fused Z-Sweep (`128 × 72 × 64` `RGBA16Float` = `4.50 MiB`)
Instead of allocating two separate 3D grids (scattering injection + integration = `9.00 MiB` + an extra full-volume read/write pass), `cloudGodRayFroxelKernel` dispatches one 2D grid (`(128+7)/8 × (72+7)/8` = `16 × 9` TGs of `8×8`) and sweeps all `64` exponential Z-slices inside registers:

1. **Exponential Slice Distribution:**
   $$z_0 = z_{\text{near}}\left(\frac{z_{\text{far}}}{z_{\text{near}}}\right)^{f_z / N_z}, \qquad z_1 = z_{\text{near}}\left(\frac{z_{\text{far}}}{z_{\text{near}}}\right)^{(f_z + 1) / N_z}, \qquad \Delta s_{\text{m}} = (z_1 - z_0)\,\|\mathbf{r}_{\text{perCmZ}}\|\cdot 0.01$$
   Default `[20 cm, 8000 cm]` (`0.2 m` to `80 m`) concentrates slice resolution in foreground streets and alleys while spanning an entire city block.
2. **Sun-Aligned Cloud Deck Projection:** Each slice midpoint $\mathbf{P}_w = \mathbf{P}_{\text{cam}} + z_{\text{mid}}\mathbf{r}_{\text{perCmZ}}$ projects upward along the unit sun vector $\mathbf{L}_{\text{sun}}$ onto the horizontal cloud-shadow deck at altitude `cloudAltitudeCm` (`12000 cm` = `120 m`):
   $$\mathbf{P}_{\text{cloud},xy} = \mathbf{P}_{w,xy} + \mathbf{L}_{\text{sun},xy}\cdot\frac{\max(z_{\text{cloud}} - P_{w,z},\, 0)}{\max(L_{\text{sun},z},\, 0.08)}, \qquad \text{uv}_{\text{cloud}} = (\mathbf{P}_{\text{cloud},xy} - \text{origin}_{xy})\cdot \text{invExtent}$$
   Samples `texCloudShadowMap` (`R8Unorm`, `address::repeat`, linear filter) to read sunlit gaps (`1.0`) vs overcast deck (`~0.04`).
3. **Dual-Lobe Mie Phase + Analytical Height Fog Integration:**
   $$p(\cos\theta) = 0.85\,\text{HG}(\cos\theta,\, g) + 0.15\,\text{HG}(\cos\theta,\, -0.25), \qquad \sigma_t(z) = \sigma_0\,\exp\!\left(-\max(P_{w,z} - z_{\text{base}}, 0)\cdot 0.01 \cdot h_{\text{falloff}}\right)$$
   $$\mathbf{S}_{\text{in}} = \sigma_t\!\left(\mathbf{E}_{\text{sun}}\cdot T_{\text{cloud}}\cdot p(\cos\theta) + \frac{\mathbf{E}_{\text{amb}}}{4\pi}\right), \qquad T_{\text{slice}} = e^{-\sigma_t \Delta s_{\text{m}}}, \qquad \Delta\mathbf{L} = \mathbf{S}_{\text{in}}\frac{1 - T_{\text{slice}}}{\sigma_t}$$
   Accumulates `accumLight += accumTrans * sliceInteg`, `accumTrans *= sliceTrans`, and writes `half4(min(accumLight, 65000), saturate(accumTrans))` directly to slice `fz`.
4. **Single 3D Trilinear Composite (`cloudGodRayCompositeKernel`):** Converts reversed-Z depth to `linCm` (sky falls back to `froxelFarCm`), maps into normalized slice coordinate `wSlice = saturate((log(clampedCm) * sliceScale + sliceBias) / dimZ)`, samples `texFroxelGrid` once with hardware 3D trilinear filtering, and writes `max(0, base.rgb * vol.a + vol.rgb)`.

### 4.7 Exact `GtaoTemporalUniforms` Byte-Offset Layout (`384 B`)

> **Header Comment Discrepancy:** `GtaoAndTemporalVisuals.h:52` comment reads `(432 bytes, 16-byte aligned)`, whereas the actual struct and `static_assert` on line 83 are **`384 bytes`** (`16-byte aligned`).

```text
GtaoTemporalUniforms (384 bytes, 16-byte aligned — Metal [[buffer(0)]])
====================================================================================================
Offset   0..63  : float4x4 viewProj               (Current camera view-projection, Z-up cm, rev-Z)
Offset  64..127 : float4x4 invViewProj            (Inverse viewProj for contact-shadow world pos)
Offset 128..143 : float4   cameraPosNearCm        (xyz = camera world pos cm, w = nearPlaneCm)
Offset 144..159 : float4   cameraRightTanX        (xyz = unit cam right, w = tan(fovX / 2))
Offset 160..175 : float4   cameraUpTanY           (xyz = unit cam up, w = tan(fovY / 2))
Offset 176..191 : float4   cameraForwardFarCm     (xyz = unit cam forward, w = farPlaneCm)
Offset 192..207 : float4   viewportInternalDisplay(xy = internal W, H; zw = display W, H)
Offset 208..223 : float4   gtaoSizeRadius         (xy = gtao W, H; z = worldRadiusCm; w = falloff)
Offset 224..239 : float4   keyLightDirIntensity   (xyz = unit sun dir; w = volumetric sun intensity)
Offset 240..255 : float4   keyLightColorAmbient   (rgb = sun linear color; w = ambient scatter 0.08)
Offset 256..271 : float4   contactShadowParams    (x = rayLenCm, y = thickCm, z = biasCm, w = str)
Offset 272..287 : float4   tsrParams              (x = baseW, y = reactSupp, z = varGamma, w = motRej)
Offset 288..303 : float4   tsrJitterParams        (xy = curr jitter px; zw = prev jitter px)
Offset 304..319 : float4   cloudPlaneParams       (xy = cloud origin XY cm; z = invExtent; w = altZ)
Offset 320..335 : float4   fogScatterParams       (x = baseDens m^-1; y = hFalloff; z = baseZ; w = g)
Offset 336..351 : float4   froxelDepthParams      (x = nearCm, y = farCm, z = sliceScale, w = bias)
Offset 352..367 : uint4    froxelDimsFrame        (xyz = dimX, dimY, dimZ; w = frameIndex)
Offset 368..383 : uint32   gtaoSlices | uint32 gtaoStepsPerSide | uint32 contactSteps | uint32 flagsHistory
                  └─ flagsHistory: bits 0..5 = kGtaoFlag*, bit 16 = historyValid (1u << 16)
```

#### Feature Bitmask (`GtaoAndTemporalVisuals.h:40–48`)

| Constant | Bit | Meaning |
| --- | --- | --- |
| `kGtaoFlagMultiBounce` | `1u << 0` | Jimenez multi-bounce albedo boost on GTAO luminance |
| `kGtaoFlagBentNormals` | `1u << 1` | Analytical cosine-weighted bent normal output (octahedral RG) |
| `kGtaoFlagContactShadow` | `1u << 2` | 4-step fine screen-space contact micro-shadows |
| `kGtaoFlagReactiveTsr` | `1u << 3` | Reactive-masked TSR resolve (if unset, outputs sharp current-only frame) |
| `kGtaoFlagCloudGodRays` | `1u << 4` | Cloud-shadow → froxel volumetric god-ray Z-sweep |
| `kGtaoFlagHalfResGtao` | `1u << 5` | Half-res XeGTAO coordinate stride (`scale = 2u` vs `1u`) |
| `kGtaoFlagAllDefault` | `0x3Fu` | Bitwise OR of all 6 flags (default-ON) |
| History valid bit | `1u << 16` | Set via `cfg.buildFlags(historyValid)` to enable temporal TSR & auto-glint detector |

#### Metal Kernel Bindings (`GtaoAndTemporalVisuals.metal`)

| Kernel | Dispatch / TG | Buffers (`[[buffer(N)]]`) | Textures (`[[texture(N)]]`) |
| --- | --- | --- | --- |
| `gtaoBentNormalKernel` | `(gtaoW+15)/16 × (gtaoH+15)/16` / `16×16×1` | `0`: `GtaoTemporalUniforms` | `0`: `texDepth` (sampled w/ mip); `1`: `texNormalRough` (read); `2`: `texAlbedo` (read); `3`: `outGtaoBentNormal` (`RGBA8Unorm`, write) |
| `contactMicroShadowKernel` | `(intW+7)/8 × (intH+7)/8` / `8×8×1` | `0`: `GtaoTemporalUniforms` | `0`: `texDepth`; `1`: `texNormalRough`; `2`: `outContactShadow` (`R8Unorm`) |
| `tsrReactiveMaskKernel` | `(intW+7)/8 × (intH+7)/8` / `8×8×1` | `0`: `GtaoTemporalUniforms` | `0`: `texCurrentColor`; `1`: `texReactiveHints`; `2`: `texMotionUv`; `3`: `texPrevDisplay` (sampled); `4`: `outReactiveMask` (`R8Unorm`) |
| `tsrReactiveResolveKernel` | `(dispW+7)/8 × (dispH+7)/8` / `8×8×1` | `0`: `GtaoTemporalUniforms` | `0`: `texCurrentColor`; `1`: `texDepth`; `2`: `texMotionUv`; `3`: `texReactiveMask` (sampled); `4`: `texPrevHistory` (sampled); `5`: `outDisplayHistory` (`RG11B10Float`) |
| `cloudGodRayFroxelKernel` | `(dimX+7)/8 × (dimY+7)/8` / `8×8×1` | `0`: `GtaoTemporalUniforms` | `0`: `texCloudShadowMap` (`R8Unorm`, sampled repeat); `1`: `outFroxelGrid` (`texture3d<half>`, `RGBA16Float`) |
| `cloudGodRayCompositeKernel` | `(intW+7)/8 × (intH+7)/8` / `8×8×1` | `0`: `GtaoTemporalUniforms` | `0`: `texDepth`; `1`: `texSceneIn`; `2`: `texFroxelGrid` (`texture3d<half>`, sampled); `3`: `outSceneHdr` |

#### Configuration Reference (`Engine/Config/Render/Visuals/gtao_and_temporal_visuals_config.json`)

| JSON Key | C++ Field (`GtaoAndTemporalVisualsConfig`) | Default | Valid Range | Meaning & Live Audit Note |
| --- | --- | --- | --- | --- |
| `default_enabled` | `defaultEnabled` | `true` | `bool` | Studio feature gate (caller-checked) |
| `half_res_gtao` | `halfResGtao` | `true` | `bool` | Runs XeGTAO at `(intW+1)/2 × (intH+1)/2` (`960×540` @ 1080p) |
| `enable_multi_bounce` | `enableMultiBounce` | `true` | `bool` | Jimenez multi-bounce AO luma boost |
| `enable_bent_normals` | `enableBentNormals` | `true` | `bool` | Analytical octahedral bent normal output |
| `enable_contact_micro_shadows` | `enableContactMicroShadows` | `true` | `bool` | 4-step screen-space contact micro-shadows |
| `enable_reactive_tsr` | `enableReactiveTsr` | `true` | `bool` | Reactive-masked TSR resolve |
| `enable_cloud_god_rays` | `enableCloudGodRays` | `true` | `bool` | Single-pass cloud-shadow → froxel god-rays |
| `gtao_slices` | `gtaoSlices` | `2` | `[1, 64]` | Horizon-search slice directions per pixel |
| `gtao_steps_per_side` | `gtaoStepsPerSide` | `3` | `[1, 64]` | Depth taps per half-slice (`2 × slices × steps` total taps) |
| `gtao_world_radius_cm` | `gtaoWorldRadiusCm` | `48.0` | `[0.5, 1e5]` | Hemisphere search radius in centimetres (clamped `>= 5.0` in shader) |
| `gtao_falloff_range` | `gtaoFalloffRange` | `0.4` | `[0.01, 10.0]` | Distance attenuation fraction (clamped `>= 0.25` in shader) |
| `contact_shadow_steps` | `contactShadowSteps` | `4` | `[1, 64]` | Ray-march steps toward key light |
| `contact_ray_length_cm` | `contactRayLengthCm` | `18.0` | `[0.5, 1e4]` | Max screen-space contact ray distance (cm; clamped `>= 2.0` in shader) |
| `contact_thickness_cm` | `contactThicknessCm` | `8.0` | `[0.05, 1e4]` | Surface slab thickness for valid occlusion (cm; clamped `>= 0.5`) |
| `contact_bias_cm` | `contactBiasCm` | `0.4` | `[0.005, 1000]` | Normal & linear-depth self-shadow bias (cm; clamped `>= 0.1`) |
| `contact_strength` | `contactStrength` | `0.85` | `[0.0, 1.0]` | Maximum darkness attenuation of contact micro-shadows |
| `tsr_base_history_weight` | `tsrBaseHistoryWeight` | `0.9` | `[0.0, 0.99]` | Stationary non-reactive temporal blend (capped `0.95` in shader) |
| `tsr_reactive_suppression` | `tsrReactiveSuppression` | `0.92` | `[0.0, 1.0]` | Fraction of history discarded at `reactive = 1.0` |
| `tsr_variance_gamma` | `tsrVarianceGamma` | `1.25` | `[0.1, 16.0]` | Karis-YCoCg variance box half-width (tightens to `0.50` at `reactive = 1`) |
| `tsr_motion_reject_scale` | `tsrMotionRejectScale` | `0.12` | `[0.0, 16.0]` | Display-pixel velocity history attenuation `1 / (1 + speedPx * scale)` |
| `froxel_dim_x` / `y` / `z` | `froxelDimX` / `Y` / `Z` | `128` / `72` / `64` | `[1, 2048]`³ | 3D god-ray froxel dimensions (`4.50 MiB` at default) |
| `froxel_near_cm` / `far_cm` | `froxelNearCm` / `FarCm` | `20.0` / `8000.0` | `[0.5, 1e5]` / `[10, 1e8]` | Exponential froxel Z bounds (`near >= 2.0` in builder, `>= 5.0` in shader) |
| `cloud_altitude_cm` | `cloudAltitudeCm` | `12000.0` | `[10.0, 1e8]` | World Z height of projected 2D cloud shadow deck (cm) |
| `cloud_extent_cm` | `cloudExtentCm` | `20000.0` | `[10.0, 1e8]` | World XY tile span of repeating cloud shadow map (cm) |
| `fog_base_density_m` | `fogBaseDensityM` | `0.018` | `[0.0, 100.0]` | Extinction coefficient $\sigma_0$ at `fogBaseZ` ($\text{m}^{-1}$) |
| `fog_height_falloff_m` | `fogHeightFalloffM` | `0.04` | `[0.0, 100.0]` | Exponential altitude decay ($\text{m}^{-1}$); `fogBaseZ` defaults to `0.0 cm` |
| `fog_anisotropy_g` | `fogAnisotropyG` | `0.72` | `[-0.99, 0.99]` | Forward Mie HG lobe (85% weight, clamped `[-0.95, 0.95]` in shader; +15% `-0.25` back lobe) |
| `near_plane_cm` / `far_cm` | `nearPlaneCm` / `farPlaneCm` | `2.0` / `100000.0` | `[0.01, 1e5]` / `[10, 1e9]` | Reversed-Z camera depth linearization planes |

---

## 5. End-to-End Integration, Complete C++ API Matrix & `RenderGraph` Placement Aliasing

### 5.1 Complete C++ Public API Reference (All Three Visuals Pipelines)

#### `HybridReflectionsPipeline` (`Engine/Render/Visuals/HybridReflections.hpp`)

| Method / Free Function | Signature Summary | Purpose & Thread/Sync Contract |
| --- | --- | --- |
| `HybridReflectionsConfig::loadDefaultConfig` | `(ConfigRegistry&) -> ConfigResult<const HybridReflectionsConfig*>` | Strict fail-loudly load of `Render/Visuals/HybridReflections` JSON |
| `HybridReflectionsConfig::buildFlags` | `() const noexcept -> uint32_t` | Packs `kHybridReflFlag*` bits `0..4` (`historyValid` is stored separately in `u.historyValid`) |
| `makeHybridReflectionsUniforms` | `(cfg, viewProj, prevViewProj, camPosCm, timeSec, fullW, fullH, hiZMipCount, maxMissedRays, rtMatCount, frameIndex, historyValid) -> HybridReflectionsUniforms` | Computes `invViewProj`, trace dims, and all 464 B uniform fields |
| `initialize` | `(dev, lib, fullW, fullH, cfg, errOut=nullptr) -> bool` | Compiles all 6 compute PSOs and allocates private textures + 8 B worklist + initial RT material buffer |
| `uploadRtMaterials` | `(std::span<const RtInstanceMaterial>) -> bool` | Copies 64 B RT material descriptors into `rtMaterialsBuf_`; **auto-grows** via next-power-of-2 reallocation if `span.size() > capacity` |
| `encodeBuildHiZ` | `(cmd, hiZDepthTex)` | Generates odd-dimension-safe conservative reversed-Z **MAX** mip pyramid (`mip 0 -> mip N-1`) via `hybridReflBuildHiZKernel` |
| `encodeExecute` | `(cmd, uniforms, hiZDepth, sceneColor, gbufNormalRough, gbufWetnessMotion, irradianceVol, tlas, referencedBlas)` | **Single compute encoder:** clear → SSR+SIMD compact → indirect HW RT → virtual-hit temporal resolve → `atrousIterations` SVGF ping-pong; calls `[enc useResource:blas usage:MTLResourceUsageRead]` for each BLAS |
| `encodeCompositeWater` | `(cmd, uniforms, hiZDepth, gbufNormalRough, gbufWetnessMotion, substrateColor, outComposite)` | Full-res two-layer Fresnel + Beer-Lambert + rain-ripple water composite |
| `readStats` | `() const noexcept -> HybridReflectionStats` | Reads **32 B** shared counters (`missedRayCount`, `ssrHitCount`, `rtHitCount`, `rtMissSkyCount`, `worklistOverflowCount`, `activeReflectivePixels`) after GPU completion |
| `outputTexture` / `hitMetaTexture` / `currentHistoryTexture` | `() const noexcept -> id<MTLTexture>` | Accessors for final denoised reflection, `RG16F` hit metadata, and active temporal history |
| `persistentBytes` / `transientBytes` / `totalAllocatedBytes` | `() const noexcept -> size_t` | Exact `MTLResource::allocatedSize` telemetry |
| `hybrid_refl_ref::evaluateWaterFilmOptics` | `(float cosThetaI, float baseRoughness, float wetness, float puddleDepthCm, simd_float3 absorptionSigmaM) noexcept -> WaterFilmOpticsCpu` | Bit-exact CPU reference for Fresnel + Beer-Lambert conservation proofs |
| `hybrid_refl_ref::perturbWaterRippleNormal` | `(simd_float3 baseN, simd_float3 worldPosCm, float wetness, float rainIntensity, float timeSec) noexcept -> simd_float3` | Bit-exact CPU reference for two-layer raindrop ripple normals |

#### `AaaShadingModelsPipeline` (`Engine/Render/Visuals/AaaShadingModels.hpp`)

| Method / Free Function | Signature Summary | Purpose & Thread/Sync Contract |
| --- | --- | --- |
| `AaaShadingModelsConfig::loadDefaultConfig` | `(ConfigRegistry&) -> ConfigResult<const AaaShadingModelsConfig*>` | Strict fail-loudly load of `Render/Visuals/AaaShadingModels` JSON |
| `AaaShadingModelsConfig::buildLobeMask` | `() const noexcept -> uint32_t` | Packs bits `0..6` (`kAaaLobeBasePbr` always set; `enableKullaContyMs` has no separate bit) |
| `makeAaaShadingUniforms` | `(cfg, invViewProj, camPosCm, width, height, focalPx, keyLightDir, keyIntensity, keyColor, ambientIrradiance) -> AaaShadingUniforms` | Populates exact 224 B `AaaShadingUniforms` struct |
| `initialize` | `(dev, lib, width, height, cfg, errOut=nullptr) -> bool` | Compiles 4 PSOs and allocates **1** transient `RG11B10Float` `sssTempTex_` (`0 B` persistent) |
| `encodeUnifiedShade` | `(cmd, uniforms, texDepth, texAlbedoMetal, texNormalRough, texTangentAniso, texLobeParams, outDiffuseSss, outSpecularHdr)` | Evaluates all 7 active lobes in one `8×8` compute pass; outputs split diffuse+SSS mask & specular HDR |
| `encodeSeparableBurleySss` | `(cmd, uniforms, texDiffuseSss, texSpecularHdr, texDepth, outFinalHdr)` | Single compute encoder: horizontal `16×16` blur → `MTLBarrierScopeTextures` → vertical `16×16` blur + specular composite |
| `encodeBrdfEvalBatch` | `(cmd, uniforms, inputBuf, outputBuf, count)` | Dispatches `aaaBrdfEvalBatchKernel` (`64×1×1`) for GPU White-Furnace & thin-film hue-shift CI validation |
| `persistentBytes` / `transientBytes` / `totalAllocatedBytes` | `() const noexcept -> size_t` | Always `0 B` persistent; `sssTempTex_.allocatedSize` transient (`~8.0 MiB` @ 1080p) |

#### `GtaoAndTemporalVisualsPipeline` (`Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp`)

| Method / Free Function | Signature Summary | Purpose & Thread/Sync Contract |
| --- | --- | --- |
| `GtaoAndTemporalVisualsConfig::loadDefaultConfig` | `(ConfigRegistry&) -> ConfigResult<const GtaoAndTemporalVisualsConfig*>` | Strict fail-loudly load of `Render/Visuals/GtaoAndTemporalVisuals` JSON |
| `GtaoAndTemporalVisualsConfig::buildFlags` | `(bool historyValid) const noexcept -> uint32_t` | Packs `kGtaoFlag*` bits `0..5` + `historyValid << 16` |
| `decodeGtaoBentNormalOct` | `(float u, float v) noexcept -> simd_float3` | CPU octahedral decoder matching `encodeOctUnorm()` in `GtaoAndTemporalVisuals.metal` |
| `makeGtaoTemporalUniforms` | `(cfg, viewProj, camPosCm, camRight, camUp, camForward, tanHalfFovX, tanHalfFovY, internalW, internalH, displayW, displayH, keyLightDir, sunIntensity, sunColor, frameIndex, historyValid) -> GtaoTemporalUniforms` | Populates 384 B uniforms; caller must fill `tsrJitterParams` if using Halton sub-pixel jitter and update `cloudPlaneParams.xy` / `fogScatterParams.z` for large-world scrolling |
| `initialize` | `(dev, lib, internalW, internalH, displayW, displayH, cfg, errOut=nullptr) -> bool` | Compiles 6 compute PSOs and allocates 6 private textures (`tsrHistoryTex_[0..1]` persistent; 4 transient) |
| `encodeGtaoAndBentNormals` | `(cmd, uniforms, texDepth, texNormalRough, texAlbedo)` | Half-res (`16×16` TG) multi-bounce XeGTAO + octahedral bent normal + specular occlusion |
| `encodeContactMicroShadows` | `(cmd, uniforms, texDepth, texNormalRough)` | Full internal-res (`8×8` TG) 4-step contact micro-shadows into `R8Unorm` |
| `encodeReactiveTsr` | `(cmd, uniforms, texCurrentColor, texDepth, texMotionUv, texReactiveHints)` | Single compute encoder: reactive mask → `MTLBarrierScopeTextures` → display-res TSR resolve; swaps `tsrHistIdx_` |
| `encodeCloudGodRayFroxels` | `(cmd, uniforms, texCloudShadowMap)` | Single-pass `128×72×64` volumetric god-ray Z-sweep (`8×8` TG over `dimX × dimY`) |
| `encodeCloudGodRayComposite` | `(cmd, uniforms, texDepth, texSceneIn, outSceneHdr)` | Full internal-res 3D trilinear froxel fog composite |
| `gtaoBentNormalTexture` / `contactShadowTexture` / `reactiveMaskTexture` / `tsrOutputTexture` / `froxelGridTexture` | `() const noexcept -> id<MTLTexture>` | Output texture accessors |

### 5.2 Complete `RenderGraph` Placement-Aliasing & Frame Integration Recipe

In standalone mode (`DefaultVisualsReflectionsTest.mm`), each pipeline owns its own `MTLTexture` instances (`57.44 MiB` total at 1080p). In production OrraMetal frames, wrapping the passes inside `engine::render::graph::RenderGraph` aliases all **disjoint-lifetime transient targets** onto one `MTLHeapTypePlacement` (`MTLStorageModePrivate`, `MTLHazardTrackingModeUntracked`) — dropping peak VRAM from **`57.44 MiB → 41.14 MiB` at 1080p** and keeping **4K 2× TSR at `89.70 MiB`**:

```objc++
#include "Engine/Core/Config.hpp"
#include "Engine/Render/Graph/RenderGraph.hpp"
#include "Engine/Render/Visuals/AaaShadingModels.hpp"
#include "Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp"
#include "Engine/Render/Visuals/HybridReflections.hpp"

using namespace engine::render::graph;
using namespace engine::render::visuals;

struct DefaultVisualsFrameContext {
    HybridReflectionsPipeline reflections;
    AaaShadingModelsPipeline  shading;
    GtaoAndTemporalVisualsPipeline visuals;
    HybridReflectionsConfig   reflCfg;
    AaaShadingModelsConfig    aaaCfg;
    GtaoAndTemporalVisualsConfig gtaoCfg;
    simd_float4x4             prevViewProj = matrix_identity_float4x4;
    uint32_t                  frameIndex = 0u;
    bool                      historyValid = false;
};

void encodeDefaultVisualsInRenderGraph(
    RenderGraph& graph, DefaultVisualsFrameContext& ctx, id<MTLCommandBuffer> cmd,
    // Imported G-buffer & scene bindings (all stay off reserved collaborator slots!)
    id<MTLTexture> hiZDepthTex, id<MTLTexture> gbufAlbedoMetal, id<MTLTexture> gbufNormalRough,
    id<MTLTexture> gbufTangentAniso, id<MTLTexture> gbufLobeParams, id<MTLTexture> gbufWetnessMotion,
    id<MTLTexture> motionUvTex, id<MTLTexture> reactiveHintsTex, id<MTLTexture> cloudShadowMap,
    id<MTLTexture> irradianceVolTex, id<MTLAccelerationStructure> tlas,
    NSArray<id<MTLAccelerationStructure>>* referencedBlas,
    // Camera & lighting inputs
    simd_float4x4 viewProj, simd_float3 camPosCm, simd_float3 camRight, simd_float3 camUp,
    simd_float3 camFwd, float tanHalfFovX, float tanHalfFovY, simd_float2 currJitterPx,
    simd_float2 prevJitterPx, simd_float3 sunDir, float sunIntensity, simd_float3 sunColor,
    float ambientFill, float timeSec, uint32_t internalW, uint32_t internalH,
    uint32_t displayW, uint32_t displayH, uint32_t rtMatCount ) {

    const float focalPx = ( 0.5f * float( internalH ) ) / std::max( tanHalfFovY, 1e-4f );
    const uint32_t hiZMips = uint32_t( hiZDepthTex.mipmapLevelCount );

    // 1. Build per-frame uniform blocks (zero heap allocations)
    auto aaaU = makeAaaShadingUniforms( ctx.aaaCfg, simd_inverse( viewProj ), camPosCm,
                                        internalW, internalH, focalPx, sunDir, sunIntensity,
                                        sunColor, ambientFill );
    auto gtaoU = makeGtaoTemporalUniforms( ctx.gtaoCfg, viewProj, camPosCm, camRight, camUp, camFwd,
                                           tanHalfFovX, tanHalfFovY, internalW, internalH,
                                           displayW, displayH, sunDir, sunIntensity, sunColor,
                                           ctx.frameIndex, ctx.historyValid );
    // IMPORTANT: Populate sub-pixel Halton jitter & follow-camera cloud origin!
    gtaoU.tsrJitterParams = simd_make_float4( currJitterPx.x, currJitterPx.y,
                                              prevJitterPx.x, prevJitterPx.y );
    gtaoU.cloudPlaneParams.x = camPosCm.x - 0.5f * ctx.gtaoCfg.cloudExtentCm;
    gtaoU.cloudPlaneParams.y = camPosCm.y - 0.5f * ctx.gtaoCfg.cloudExtentCm;

    auto reflU = makeHybridReflectionsUniforms( ctx.reflCfg, viewProj, ctx.prevViewProj, camPosCm,
                                                timeSec, internalW, internalH, hiZMips,
                                                ctx.reflections.maxMissedRays(), rtMatCount,
                                                ctx.frameIndex, ctx.historyValid );

    // 2. Declare transient RenderGraph intermediates (aliased on single MTLHeapTypePlacement!)
    const uint32_t rw = kTexUsageShaderRead | kTexUsageShaderWrite;
    auto hDepth      = graph.importTexture( "HiZDepth", hiZDepthTex, false );
    auto hDiffuseSss = graph.createTexture( "AaaDiffuseSss",
        TextureDesc::tex2D( internalW, internalH, TextureFormat::RGBA16Float, rw ) );
    auto hSpecHdr    = graph.createTexture( "AaaSpecularHdr",
        TextureDesc::tex2D( internalW, internalH, TextureFormat::RGBA16Float, rw ) );
    auto hShadedHdr  = graph.createTexture( "ShadedHdr",
        TextureDesc::tex2D( internalW, internalH, TextureFormat::RG11B10Float, rw ) );
    auto hFoggedHdr  = graph.createTexture( "FoggedHdr",
        TextureDesc::tex2D( internalW, internalH, TextureFormat::RG11B10Float, rw ) );
    auto hLitWater   = graph.createTexture( "LitWaterHdr",
        TextureDesc::tex2D( internalW, internalH, TextureFormat::RG11B10Float, rw ) );
    auto hTsrOut     = graph.importTexture( "TsrDisplayOut", ctx.visuals.tsrOutputTexture(), true );

    // Pass 1: Build conservative reversed-Z Hi-Z mip pyramid
    auto pHiZ = graph.addPass( "Visuals.BuildHiZ",
        [&]( PassBuilder& b ) { b.readWrite( hDepth ); },
        [&ctx, hiZDepthTex]( id<MTLCommandBuffer> cb, const PassResources& ) {
            ctx.reflections.encodeBuildHiZ( cb, hiZDepthTex );
        } );

    // Pass 2: Multi-Lobe Unified Shading + Separable Burley SSS (hDiffuseSss & hSpecHdr die after Pass 2!)
    auto pAaa = graph.addPass( "Visuals.AaaShadingAndSss",
        [&]( PassBuilder& b ) {
            b.read( hDepth ).write( hDiffuseSss ).write( hSpecHdr ).write( hShadedHdr ).dependsOn( pHiZ );
        },
        [&ctx, aaaU, hiZDepthTex, gbufAlbedoMetal, gbufNormalRough, gbufTangentAniso,
         gbufLobeParams, hDiffuseSss, hSpecHdr, hShadedHdr]( id<MTLCommandBuffer> cb, const PassResources& r ) {
            ctx.shading.encodeUnifiedShade( cb, aaaU, hiZDepthTex, gbufAlbedoMetal, gbufNormalRough,
                                            gbufTangentAniso, gbufLobeParams,
                                            r.texture( hDiffuseSss ), r.texture( hSpecHdr ) );
            ctx.shading.encodeSeparableBurleySss( cb, aaaU, r.texture( hDiffuseSss ),
                                                  r.texture( hSpecHdr ), hiZDepthTex,
                                                  r.texture( hShadedHdr ) );
        } );

    // Pass 3: XeGTAO + Contact Micro-Shadows + Cloud God-Rays
    auto pGtaoVol = graph.addPass( "Visuals.GtaoContactGodRays",
        [&]( PassBuilder& b ) { b.read( hDepth ).read( hShadedHdr ).write( hFoggedHdr ).dependsOn( pAaa ); },
        [&ctx, gtaoU, hiZDepthTex, gbufNormalRough, gbufAlbedoMetal, cloudShadowMap,
         hShadedHdr, hFoggedHdr]( id<MTLCommandBuffer> cb, const PassResources& r ) {
            ctx.visuals.encodeGtaoAndBentNormals( cb, gtaoU, hiZDepthTex, gbufNormalRough, gbufAlbedoMetal );
            ctx.visuals.encodeContactMicroShadows( cb, gtaoU, hiZDepthTex, gbufNormalRough );
            ctx.visuals.encodeCloudGodRayFroxels( cb, gtaoU, cloudShadowMap );
            ctx.visuals.encodeCloudGodRayComposite( cb, gtaoU, hiZDepthTex,
                                                    r.texture( hShadedHdr ), r.texture( hFoggedHdr ) );
        } );

    // Pass 4: Hybrid SSR -> Indirect HW RT -> Virtual-Hit SVGF -> Water-Film Composite
    auto pRefl = graph.addPass( "Visuals.HybridReflections",
        [&]( PassBuilder& b ) { b.read( hDepth ).read( hFoggedHdr ).write( hLitWater ).dependsOn( pGtaoVol ); },
        [&ctx, reflU, hiZDepthTex, gbufNormalRough, gbufWetnessMotion, irradianceVolTex,
         tlas, referencedBlas, hFoggedHdr, hLitWater]( id<MTLCommandBuffer> cb, const PassResources& r ) {
            ctx.reflections.encodeExecute( cb, reflU, hiZDepthTex, r.texture( hFoggedHdr ),
                                           gbufNormalRough, gbufWetnessMotion, irradianceVolTex,
                                           tlas, referencedBlas );
            ctx.reflections.encodeCompositeWater( cb, reflU, hiZDepthTex, gbufNormalRough,
                                                  gbufWetnessMotion, r.texture( hFoggedHdr ),
                                                  r.texture( hLitWater ) );
        } );

    // Pass 5: Reactive-Masked Temporal Super-Resolution (1080p -> 1080p or 4K 2x Display)
    (void)graph.addPass( "Visuals.ReactiveTsr",
        [&]( PassBuilder& b ) { b.read( hDepth ).read( hLitWater ).write( hTsrOut ).dependsOn( pRefl ); },
        [&ctx, gtaoU, hiZDepthTex, motionUvTex, reactiveHintsTex, hLitWater](
            id<MTLCommandBuffer> cb, const PassResources& r ) {
            ctx.visuals.encodeReactiveTsr( cb, gtaoU, r.texture( hLitWater ), hiZDepthTex,
                                           motionUvTex, reactiveHintsTex );
        } );

    if ( auto compiled = graph.compile(); compiled ) {
        (void)graph.execute( cmd );
    }

    // 3. Advance temporal history state (skip setting historyValid on camera cuts!)
    ctx.prevViewProj = viewProj;
    ctx.historyValid = true;
    ctx.frameIndex++;
}
```

### 5.3 `MTLHeap` Placement Aliasing Timeline (`57.44 → 41.14 MiB` @ 1080p, `89.70 MiB` @ 4K TSR)

The ASCII memory timeline below shows exactly how persistent cross-frame buffers (`historyTex_[0..1]`, `momentsTex_[0..1]`, `tsrHistoryTex_[0..1]`) remain resident while all three pipelines' transient working sets (`HybridReflections` transient ≈ `8.4 MiB`, `AaaShadingModels` SSS temp ≈ `8.0 MiB`, `GtaoAndTemporalVisuals` transient ≈ `10.9 MiB`) alias in the **same** placement-heap region across non-overlapping pass intervals:

```text
APPLE SILICON MTLHeapTypePlacement MEMORY LAYOUT — DEFAULT AAA VISUALS STACK
=====================================================================================================
Address Tier       | Pass 1: AAA+SSS | Pass 2: GTAO+Vol | Pass 3: HybridRefl | Pass 4: Reactive TSR
-------------------+-----------------+------------------+--------------------+-----------------------
[PERSISTENT REGION — Cross-Frame Temporal History (Never Aliased Across Frames)]
 0.00 ..  8.00 MiB | HybridRefl historyTex_[0..1] (2 x 960x540 RGBA16F, ping-pong)  [ALWAYS LIVE]
 8.00 .. 12.00 MiB | HybridRefl momentsTex_[0..1] (2 x 960x540 RG16F, var moments)  [ALWAYS LIVE]
12.00 .. 28.00 MiB | TSR tsrHistoryTex_[0..1] @1080p (2 x 1920x1080 RG11B10F = 16M) [ALWAYS LIVE]
(At 4K 2x TSR:     | TSR tsrHistoryTex_[0..1] @4K    (2 x 3840x2160 RG11B10F = 64M) [ALWAYS LIVE])
-------------------+-----------------+------------------+--------------------+-----------------------
[ALIASED TRANSIENT HEAP — Single MTLHeapTypePlacement (~11.5 MiB Peak vs ~28.0 MiB Unaliased!)]
 Offset +0.0..+2.0 | sssTempTex_     | gtaoBentNormal   | rawOrScratchTex_   | reactiveMaskTex_
 Offset +2.0..+4.0 | (1920x1080      | contactShadowTex | (960x540 RGBA16F)  | (1920x1080 R8 = 2M)
 Offset +4.0..+6.0 |  RG11B10F       | froxelGridTex_   | hitMetaTex_ (2M)   |  <-- FREE 9.5 MiB
 Offset +6.0..+8.0 |  = 8.0 MiB)     | (128x72x64 4.5M) | missedWorklist(2M) |      available for
 Offset +8.0..+8.5 |  [FREE]         |  (cont. to 8.5M) | rtMat+indirect+stat|      PostProcess
 Offset +8.5.+11.5 |  [FREE]         | reactiveMask(2M) |  [FREE]            |      Bloom/DoF!
-------------------+-----------------+------------------+--------------------+-----------------------
TOTAL PEAK VRAM (Exact MTLResource::allocatedSize with Apple GPU tile/page alignment):
  * 1080p Native  : 57.44 MiB unaliased  --->  41.14 MiB RenderGraph-aliased  (15.6x < UE 5.9 640 MiB)
  * 4K 2x TSR     : 106.0 MiB unaliased  --->  89.70 MiB RenderGraph-aliased  (13.2x < UE 5.9 1180 MiB)
=====================================================================================================
```

> **Note on `rtMaterialsBuf_`:** Because `rtMaterialsBuf_` (`64 KiB` at default `1,024` materials) is uploaded by the CPU once per scene change (or per frame on dynamic instance churn), `HybridReflectionsPipeline` tracks it inside `transientBytes()` for accounting parity, though in a `RenderGraph` host you keep `rtMaterialsBuf_` as an imported `MTLStorageModeShared` buffer outside the private texture placement heap. Its `64 KiB` footprint is `< 0.16%` of the aliased total.

---

## 6. Apple M5 Max Verified Latency & VRAM Scorecard vs. UE 5.9

All figures below come directly from live hardware execution of `tests/DefaultVisualsReflectionsTest.mm` (`Proof 5: runM5MaxScorecard`, 11-frame median after 3 warmup frames, realistic mixed 40% wet cobblestone street + 20% skin SSS patch + 40% dry facade + live `MTLAccelerationStructure` TLAS/BLAS box scene, compiled under `-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror`).

### 6.1 Verified M5 Max 40-Core Performance & Memory Tables

| Metric / Pipeline Stage | Internal / Output Res | Apple M5 Max Verified | UE 5.9 Equivalent Baseline | OrraMetal Advantage |
| --- | --- | --- | --- | --- |
| **Total Default Visuals Stack (1080p Native)** | `1920×1080` → `1920×1080` | **`1.734 ms`** | `~6.5–9.0 ms` (Lumen Refl + Substrate + SSS + GTAO + TSR + VolFog) | **~3.7–5.2× faster** |
| **Total Default Visuals Stack (4K 2× TSR)** | `1920×1080` → `3840×2160` | **`2.832 ms`** | `~10.5–14.0 ms` (50% scale 4K TSR + Lumen + Substrate) | **~3.7–4.9× faster** |
| **Half-Res XeGTAO + Bent Normals Gate** | `960×540` `RGBA8Unorm` | **`< 0.15 ms`** (hard CI gate) | `~0.55–0.90 ms` (full/half GTAO + bent normal) | **> 3.5× faster** |
| **VRAM — `HybridReflections` Alone** | `960×540` + `8 B` RT WL | **`~20.6 MiB`** | `300.0 MiB` (Lumen Refl Surface Cache + Global SDF + Probes) | **`~14.5×` less VRAM** |
| **VRAM — `AaaShadingModels` Alone** | `1920×1080` `RG11B10F` | **`~8.0 MiB`** (`0 B` persist) | `~85–140 MiB` (Substrate Material Slabs + SSS buffers) | **`~11–17×` less VRAM** |
| **VRAM — Full Stack 1080p (Unaliased)** | `1920×1080` | **`57.44 MiB`** | `640.0 MiB` | **`11.1×` less VRAM** |
| **VRAM — Full Stack 1080p (RenderGraph Aliased)** | `1920×1080` | **`41.14 MiB`** | `640.0 MiB` | **`15.6×` less VRAM** |
| **VRAM — Full Stack 4K 2× TSR (RenderGraph Aliased)** | `1920×1080` → `3840×2160` | **`89.70 MiB`** | `1,180.0 MiB` | **`13.2×` less VRAM** |

### 6.2 Exact Per-Resource Allocation Inventory (`1080p` Internal / `4K` 2× TSR Display)

| Pipeline | Resource Member | Format | Dimensions | Lifetime | Raw Bytes | Raw MiB |
| --- | --- | --- | --- | --- | --- | --- |
| `HybridReflections` | `historyTex_[0..1]` | `RGBA16Float` (`8 B`) | `960 × 540 × 2` | Persistent | `8,294,400 B` | `7.91 MiB` |
| `HybridReflections` | `momentsTex_[0..1]` | `RG16Float` (`4 B`) | `960 × 540 × 2` | Persistent | `4,147,200 B` | `3.96 MiB` |
| `HybridReflections` | `rawOrScratchTex_` | `RGBA16Float` (`8 B`) | `960 × 540` | Transient | `4,147,200 B` | `3.96 MiB` |
| `HybridReflections` | `hitMetaTex_` | `RG16Float` (`4 B`) | `960 × 540` | Transient | `2,073,600 B` | `1.98 MiB` |
| `HybridReflections` | `missedWorklistBuf_` | `MissedRayWorkItem` (`8 B`) | `259,200` items | Transient | `2,073,600 B` | `1.98 MiB` |
| `HybridReflections` | `rtMaterialsBuf_` | `RtInstanceMaterial` (`64 B`) | `1,024` (auto-grow) | Shared | `65,536 B` | `0.06 MiB` |
| `HybridReflections` | `indirectArgsBuf_` + `statsBuf_` | `16 B` + `32 B` | 2 buffers | Transient | `48 B` (`32 KiB` page) | `0.03 MiB` |
| `AaaShadingModels` | `sssTempTex_` | `RG11B10Float` (`4 B`) | `1920 × 1080` | Transient | `8,294,400 B` | `7.91 MiB` |
| `GtaoAndTemporal` | `tsrHistoryTex_[0..1]` (1080p) | `RG11B10Float` (`4 B`) | `1920 × 1080 × 2` | Persistent | `16,588,800 B` | `15.82 MiB` |
| `GtaoAndTemporal` | `tsrHistoryTex_[0..1]` (4K TSR) | `RG11B10Float` (`4 B`) | `3840 × 2160 × 2` | Persistent | `66,355,200 B` | `63.28 MiB` |
| `GtaoAndTemporal` | `gtaoBentNormalTex_` | `RGBA8Unorm` (`4 B`) | `960 × 540` | Transient | `2,073,600 B` | `1.98 MiB` |
| `GtaoAndTemporal` | `contactShadowTex_` | `R8Unorm` (`1 B`) | `1920 × 1080` | Transient | `2,073,600 B` | `1.98 MiB` |
| `GtaoAndTemporal` | `reactiveMaskTex_` | `R8Unorm` (`1 B`) | `1920 × 1080` | Transient | `2,073,600 B` | `1.98 MiB` |
| `GtaoAndTemporal` | `froxelGridTex_` | `RGBA16Float` (`8 B`) | `128 × 72 × 64` | Transient | `4,718,592 B` | `4.50 MiB` |

*(Actual `MTLResource::allocatedSize` sums to `57.44 MiB` unaliased / `41.14 MiB` aliased at 1080p and `89.70 MiB` aliased at 4K 2× TSR after Apple GPU 16 KiB page / tile-stride alignment.)*

### 6.3 M5 Max Frame-Time & VRAM Comparison Charts (`xychart-beta`)

```mermaid
xychart-beta
    title "Default Visuals Stack VRAM vs UE 5.9 Baseline (MiB — Lower is Better)"
    x-axis ["Refl Only (Orra)", "Refl Only (UE5.9)", "1080p Aliased (Orra)", "1080p Unaliased (Orra)", "1080p Stack (UE5.9)", "4K TSR Aliased (Orra)", "4K TSR Stack (UE5.9)"]
    y-axis "GPU VRAM (MiB)" 0 --> 1250
    bar [20.6, 300.0, 41.14, 57.44, 640.0, 89.70, 1180.0]
```

```mermaid
xychart-beta
    title "Apple M5 Max Default Visuals Total Frame Time vs 60/120 Hz Budgets (ms)"
    x-axis ["Orra 1080p Stack", "Orra 4K 2x TSR", "120 Hz Total Frame", "60 Hz Total Frame"]
    y-axis "GPU Time (ms)" 0 --> 17
    bar [1.734, 2.832, 8.33, 16.67]
```

At **`1.734 ms`** (1080p) and **`2.832 ms`** (4K 2× TSR), the entire default-ON AAA visuals stack consumes only **10.4% (1080p)** or **17.0% (4K TSR)** of a 60 fps (`16.67 ms`) frame budget — leaving more than `13.8 ms` for geometry, skeletal/groom/cloth simulation, Frontier GI, and `CameraOptics`!

---

## 7. Live Header-vs-Config Audit, Automated GPU Proofs & Troubleshooting Playbook

### 7.1 Uniform and material checks

The CPU and Metal definitions share the same buffer layouts. Check the `static_assert` for each uniform and use the resolved profile at submission.

| # | Owner | Check | Verification |
| --- | --- | --- | --- |
| 1 | Uniform offsets | Allocate the exact size of each struct. | Hybrid reflections use 480 B, AAA uses 224 B and GTAO uses 384 B. |
| 2 | `buildLobeMask()` | Check bit 7 for `enable_kulla_conty_ms`. | The enabled uniform mask controls GGX energy compensation. |
| 3 | `thinFilmDefaults` | `.x` holds the film index, `.yz` the thickness range in nm, `.w` the clearcoat index. | At normal incidence compare against the configured interface reflectance. |
| 4 | `texLobeParams` | The alpha channel stores eight bits normalized by 255. | `VisualsLiquidOpticsLightingTest` changes one width at a time with each lobe enabled and checks a base-only control. |
| **5** | `HybridReflections.hpp`, `AaaShadingModels.hpp`, `GtaoAndTemporalVisuals.hpp` | All three configs parse `default_enabled`, **but `encode*()` methods do not early-out if `cfg_.defaultEnabled == false`**. Also `makeGtaoTemporalUniforms()` initializes `tsrJitterParams = (0,0,0,0)` and `fogScatterParams.z = 0.0` (ground Z), and `gtaoBentNormalKernel` stores scalar luminance of `gtaoMultiBounceRgb` into `RGBA8Unorm.B`. | Treat `defaultEnabled` as the application-level gate in the frame scheduler, always write Halton jitter into `u.tsrJitterParams` before `encodeReactiveTsr`, and shift `u.cloudPlaneParams.xy` with the camera in open worlds. |


### 7.2 Automated GPU Verification Suite (`tests/DefaultVisualsReflectionsTest.mm`)

Every code change touching `Engine/Render/Visuals/*` must pass all 6 proofs in `DefaultVisualsReflectionsTest.mm`:

| Proof | Function in `DefaultVisualsReflectionsTest.mm` | Exact Hardware Assertion Verified |
| --- | --- | --- |
| **Proof 0** | `main()` (`L1591–1658`) | Strict JSON load of all 3 configs, ALL features `default_enabled == true`, clean upward overrides (`max_ssr_steps=96`, `max_rt_materials=8192`, `atrous_iterations=6`, `sss_tap_radius=24`, `gtao_slices=12`, `contact_shadow_steps=16`, `froxel_dim_x=512`), strict `-Werror` compile of all 3 `.metal` shaders |
| **Proof 1** | `runHardwareRtOffScreenReflectionProof()` (`L417–565`) | Wet street reflects an emissive object positioned **behind the camera** via indirect Metal HW RT (`raytracing::intersector`); verifies `uploadRtMaterials()` dynamic growth past `1,024 → 2,048` materials with zero truncation |
| **Proof 2** | `runWaterOpticsAndParallaxProof()` (`L570–712`) | Monotonic dielectric water Fresnel (`0°..89°`) & `max(R + T_beer) <= 1.000`; analytic raindrop ripple normal perturbation; lateral camera pan mirror reflection parallax error: surface motion `> 25 px` vs virtual-hit reprojection **`0.0000 px`** (`< 0.5 px` gate) |
| **Proof 3** | `runAaaShadingAndSssProof()` (`L717–953`) | 1,024-sample GPU QMC White-Furnace integral `E <= 1.005` across all 7 lobes (`Isotropic GGX`, `Rough=1.0 Kulla-Conty`, `Anisotropic`, `Marschner Hair`, `Clearcoat`, `Belcour Thin-Film`, `Charlie Sheen`); Belcour hue shift across `250 / 420 / 580 nm`; Burley SSS warm red shadow-terminator bleed + depth-edge stop |
| **Proof 4** | `runGtaoTsrGodRaysProof()` (`L958–1323`) | XeGTAO corner darkening (`aoCorner < aoFlat`) + bent normal tilting away from wall (`bentXCorner > 0`); 4-step contact shadow crevice vs open; Reactive TSR moving streak peak `> 6.5` (`> 2.5×` unmasked, ghost `< 0.25`); sunlit cloud gap god-ray shaft `> 3×` overcast edge with `0.05 < Trans < 0.99` |
| **Proof 5** | `runM5MaxScorecard()` (`L1328–1584`) | 11-frame median M5 Max GPU latency (`1.734 ms` @ 1080p, `2.832 ms` @ 4K TSR), XeGTAO `< 0.15 ms`, `>= 10×` less VRAM than UE 5.9 across Reflections (`~14.5×`), 1080p unaliased (`11.1×`), 1080p aliased (`15.6×`), and 4K TSR aliased (`13.2×`) |

### 7.3 Symptom-to-Root-Cause Troubleshooting Playbook

| Visual / Runtime Symptom | Likely Root Cause | Concrete Diagnostic & Fix |
| --- | --- | --- |
| **Behind-camera reflections appear black / sky-only on wet puddles** | `referencedBlas` array missing BLAS handles (`useResource` omitted), `tlas == nil`, `rtMaterialsCount == 0`, or `worklistOverflowCount > 0`. | Inspect `HybridReflectionsPipeline::readStats()`: verify `missedRayCount > 0`, `rtHitCount > 0`, and `worklistOverflowCount == 0`. Ensure every BLAS referenced by `tlas` is passed in `referencedBlas`, and increase `max_missed_ray_fraction` if mirror-heavy scenes exceed `0.5`. |
| **Reflections lag or "swim" during camera strafe / dolly** | `prevViewProj` not updated from previous frame, `kHybridReflFlagVirtualHitReproj` cleared, or `hitMetaTex_` writing `0` hit distance on RT hits. | Confirm `makeHybridReflectionsUniforms` receives `prevViewProj` (not current `viewProj`) and `historyValid == true` on steady frames (`false` only on camera cuts). Verify `enable_virtual_hit_reprojection: true`. |
| Unexpected material lobes | Check the packed flags and the uniform mask. | The alpha channel represents a byte. A hair flag together with base PBR encodes as `9.0f / 255.0f`. |
| **Skin SSS bleeds red light across foreground-to-background silhouette edges** | `sss_depth_edge_cm` set too large for scene scale, or `texDepth` bound as non-reversed-Z (`near=0, far=1`). | Verify `texDepth` uses reversed-Z (`near = 1.0`, `far = 0.0`) matching `near_plane_cm` / `far_plane_cm` (`2.0` / `100000.0`). Keep `sss_depth_edge_cm` near `1.0–1.5 cm` for human faces. |
| **Thin rain streaks, hair highlights, or water glints ghost in TSR** | `texReactiveHints` not populated (all zeros), `tsr_reactive_suppression` lowered, or `motionUv` has inverted sign convention. | Verify `prevUv = uv + motionUv` (`GtaoAndTemporalVisuals.metal:459, 545`). Write hair/alpha to `hints.r`, rain/particles to `hints.g`, wet reflections to `hints.b`, and ensure `tsr_reactive_suppression >= 0.85`. |
| **XeGTAO shows dark halos around foreground silhouettes or bright seams on flat walls** | `gtao_world_radius_cm` too large without matching `gtao_falloff_range`, or non-orthonormal `camRight/camUp/camForward` passed to `makeGtaoTemporalUniforms`. | Ensure `camRight`, `camUp`, `camForward` form a right-handed view basis (`+X` right, `+Y` up, `+Z` forward) matching `viewProj`, and `tanHalfFovX = tanHalfFovY * aspect`. |
| **Volumetric god-rays appear clipped or flat gray across the whole sky** | `sunDir.z <= 0` (sun below horizon clamps `invSunZ` at `1/0.08`), `cloud_altitude_cm` below camera Z, or `texCloudShadowMap` uniform gray. | Verify `sunDir` points **toward** the sun (`+Z` upward), `cloud_altitude_cm > camPos.z`, and `cloudPlaneParams.xy` wraps smoothly around the camera. |
| **Metal validation error: buffer/texture slot conflict when integrating into `Runtime.mm`** | Downstream graphics pass reused collaborator-reserved slots (`fragment buffer 15/24`, `vertex buffer 17/18`, `textures 48..51`). | Keep all `Visuals` passes in their own compute encoders (which never collide with graphics-pass slots) and bind `gtaoBentNormalTex_`, `contactShadowTex_`, and `reflections.outputTexture()` to free lighting texture indices outside `48..51`. |

---

## 8. Deep Metal Shader Walkthrough & Apple Silicon Micro-Architecture

All 16 compute kernels across `HybridReflections.metal`, `AaaShadingModels.metal`, and `GtaoAndTemporalVisuals.metal` are compiled under OrraMetal's strict Metal flags:

```text
-fmetal-math-mode=safe -fmetal-math-fp32-functions=fast -Werror
```

These flags guarantee IEEE-safe NaN/Inf/edge-case behavior where needed while unlocking Apple M5 Max's full-rate fast transcendental units (`fast::log2`, `rsqrt`, `sincos`, `powr`) and zero compiler warnings.

### 8.1 Lock-Free 32-Lane SIMD-Group Compaction (`hybridReflSsrCompactKernel`)

On Apple Silicon GPUs, every SIMD-group executes **32 lanes in lockstep**. Naive GPU worklist builders issue one global `atomic_fetch_add` per missed ray — causing up to 32× memory-controller serialization in reflective puddles where every pixel in an `8×8` tile misses screen space. `hybridReflSsrCompactKernel` (`HybridReflections.metal:546–578`) eliminates 96.9% of global atomics and requires **zero threadgroup barriers**:

```text
32-LANE APPLE SILICON SIMD-GROUP COMPACTION TRACE (Example: 5 Missed Rays in One 32-Lane Warp)
=====================================================================================================
Lane ID:             0  1  2  3  4  5  6  7  8 ... 14 15 ... 27 ... 31
needsHardwareRt:     0  1  0  0  1  1  0  0  0 ...  1  0 ...  1 ...  0   (laneMiss)
-----------------------------------------------------------------------------------------------------
simd_prefix_excl:    0  0  1  1  1  2  3  3  3 ...  3  4 ...  4 ...  5   (laneOffset)
simd_sum(laneMiss):  5  5  5  5  5  5  5  5  5 ...  5  5 ...  5 ...  5   (simdMissTotal)
-----------------------------------------------------------------------------------------------------
if (simd_is_first()):   // ONLY LANE 0 executes 1 relaxed atomic_fetch_add(&stats->missedRayCount, 5)
  globalMissBase = 1024 // Returned by hardware L2 atomic unit (1 transaction instead of 5..32!)
-----------------------------------------------------------------------------------------------------
simd_broadcast_first: 1024 broadcast across all 32 lanes via SIMD shuffle register (0 SRAM bytes!)
-----------------------------------------------------------------------------------------------------
dstIdx = base + off: - 1024 -  - 1025 1026 - - - ... 1027 - ... 1028 -
Write 8-byte item  :   [1024]   [1025][1026]        [1027]     [1028]  (coalesced 8 B writes!)
=====================================================================================================
```

Additional micro-architectural optimizations inside `hybridReflSsrCompactKernel`:
1. **Threadgroup Hi-Z Mip Dimension Preload (`tgMipDims[16]`, `tgMipMaxCoord[16]`, `tgInvMipDims[16]`):** Populated once per `8×8` threadgroup (`192 B` total SRAM) before the 32-step Hi-Z DDA loop so every cell intersection avoids calling `hiZDepth.get_width(m)` / `hiZDepth.get_height(m)` and avoids per-step floating-point division.
2. **Behind-Camera Clipping Guard (`HybridReflections.metal:430–435`):** When `clip1.w < minClipW` while `clip0.w > minClipW` (the reflection ray points toward and past the camera near plane!), `clip1` is linearly clipped to `w = minClipW` and `rayLeavesBehindCamera` is flagged `true`. Even if SSR fails to hit before leaving the near frustum, `needsHardwareRt` is forced `true` whenever `kHybridReflFlagHardwareRt` is set — guaranteeing behind-camera neon signs, rear walls, and street lamps are ALWAYS caught by Metal HW RT!
3. **Energy-Focused VNDF Tail Trim (`HybridReflections.metal:142`):** `r = sqrt(saturate(xi.x * 0.88f))` trims the extreme 12% grazing microfacet tail in Heitz's GGX VNDF sampler, slashing grazing self-intersection rays and cutting SVGF firefly variance before denoising even starts.
4. **Overflow Protection Without Corruption (`HybridReflections.metal:570–577`):** If a pathological mirror room generates more missed rays than `maxMissedRays` (`traceW * traceH * max_missed_ray_fraction`), excess rays increment `stats->worklistOverflowCount` instead of writing past `missedWorklistBuf_`, and `hybridReflPrepIndirectKernel` clamps `activeRayCount = min(rawMissed, u.maxMissedRays)` before computing `threadgroupsPerGridX = (clamped + 63u) / 64u`.

### 8.2 Indirect Metal Hardware RT Execution (`hybridReflHardwareRtKernel`)

```text
HybridReflections.metal:606–720 — Per-Ray Execution Path (64 Threads / TG, 2 SIMD-Groups)
──────────────────────────────────────────────────────────────────────────────────────────
  1. Bounds Guard:
     if (gid >= indirectArgs->activeRayCount) return;
  2. Unpack 8-Byte MissedRayWorkItem:
     traceCoord = uint2(item.pixelCoordPacked & 0xFFFF, item.pixelCoordPacked >> 16)
     rayDirR    = unpackOct32(item.reflDirOct32)   // ~1e-5 rad accuracy (snorm16x2)
  3. Reconstruct Origin from Hi-Z Mip 0 & G-Buffer Normal:
     worldPos   = invViewProj * ndc(fullCoord, z)
     ray.origin = worldPos + N * max(u.rtMinDistCm, 0.5f)
     ray.min_distance = u.rtMinDistCm (1.0 cm)
     ray.max_distance = u.maxRayDistCm (4500.0 cm)
  4. Hardware BVH Intersector (Apple M5 Max RT Cores):
     raytracing::intersector<raytracing::triangle_data, raytracing::instancing> isect;
     isect.assume_geometry_type(raytracing::geometry_type::triangle);
     isect.force_opacity(raytracing::forced_opacity::opaque);
     isect.accept_any_intersection(false); // Closest hit required for virtual-hit parallax!
     auto hit = isect.intersect(ray, rtScene);
  5. 3-Tier Hit/Miss Radiance Resolution:
     ├─ Hit (hit.type == triangle):
     │    matIdx = min(hit.instance_id, u.rtMaterialsCount - 1)
     │    Shade RtInstanceMaterial[matIdx]: emissive + albedo * irradianceVol + sun NdotL
     │    Write ioReflectRaw[traceCoord] = half4(hitRadiance, 1.0h)
     │    Write ioReflectHitMeta[traceCoord] = half4(hit.distance, effRough, 0, 0)
     │    SIMD-reduced atomic_fetch_add(&stats->rtHitCount, simdHits)
     └─ Miss (hit.type == none):
          Fallback = sampleIrradianceAndSky(worldPos, rayDirR, effRough, u, irradianceVol)
          Write ioReflectRaw[traceCoord] = half4(fallback, 0.35h)
          Write ioReflectHitMeta[traceCoord] = half4(u.maxRayDistCm, effRough, 0, 0)
          SIMD-reduced atomic_fetch_add(&stats->rtMissSkyCount, simdMisses)
```

> **Apple Silicon Metal RT Residency Rule:** Because `hybridReflHardwareRtKernel` traverses an `instance_acceleration_structure` (`tlas`) indirectly referencing bottom-level acceleration structures (`blas`), Metal does **NOT** automatically make BLAS memory resident! `HybridReflectionsPipeline::encodeExecute()` explicitly calls `[enc useResource:blas usage:MTLResourceUsageRead]` for every entry in `referencedBlas` (`HybridReflections.hpp:443–449`). Omitting a BLAS from `referencedBlas` results in silent ray misses or GPU page faults on Apple Silicon.

### 8.3 Exact `HybridReflectionStats` (`32 B`) & `RtInstanceMaterial` (`64 B`) Memory Maps

```text
HybridReflectionStats (32 bytes — MTLStorageModeShared, GPU atomic write / CPU readback)
====================================================================================================
Offset  0..3   : uint32_t missedRayCount          (Total rays compacted for indirect HW RT)
Offset  4..7   : uint32_t ssrHitCount             (Pixels resolved with confident Hi-Z SSR hit)
Offset  8..11  : uint32_t rtHitCount              (Indirect HW RT rays hitting TLAS geometry)
Offset 12..15  : uint32_t rtMissSkyCount          (Indirect HW RT rays falling back to GI + sky)
Offset 16..19  : uint32_t worklistOverflowCount   (Missed rays dropped when >= maxMissedRays)
Offset 20..23  : uint32_t activeReflectivePixels  (Trace pixels passing roughness/wetness gate)
Offset 24..31  : uint32_t pad0, pad1              (Zero padding to 32-byte alignment)

RtInstanceMaterial (64 bytes — MTLStorageModeShared, auto-growing power-of-2 buffer)
====================================================================================================
Offset  0..15  : float4 albedoRoughness           (rgb = linear base albedo, a = perceptual rough)
Offset 16..31  : float4 emissiveMetal             (rgb = linear HDR emissive radiance, a = metallic)
Offset 32..47  : float4 normalHintFlags           (xyz = optional world normal hint [0=geometric], w=flags)
Offset 48..63  : float4 reserved                  (Future specular F0 / texture atlas handle)
```

### 8.4 Mathematical Precision & NaN/Inf Safety Invariants Across All 3 Shaders

| Invariant | Implementation Pattern | Why Required on Apple Silicon Metal |
| --- | --- | --- |
| **Safe Vector Normalization** | `v * rsqrt(max(dot(v, v), 1e-12f))` (`safeNormalize`) | Prevents `0 * inf = NaN` on zero-length G-buffer normals, degenerate tangents (`Traw == 0`), or collinear `cross(N, V)`. |
| **`RG11B10Float` Non-Negative Ceiling** | `clamp(rgb, float3(0.0f), float3(65000.0f))` | `RG11B10Float` has **no sign bit** (negative inputs corrupt or clamp unevenly) and maximum finite representable value `65024.0`; clamping to `65000.0` eliminates `+Inf`/`NaN` bloom blowups. |
| **FP16 (`half`) Radiance Ceiling** | `min(accumLight, float3(65000.0f))` before `half3(...)` | `RGBA16Float` max finite value is `65504.0`; clamping before narrowing to `half` prevents HDR sun glints or god-ray shafts from becoming `half Inf` and poisoning A-Trous or TSR filters. |
| **Safe Reversed-Z Linearization** | `(nearCm * farCm) / max(z * (farCm - nearCm) + nearCm, 1e-5f)` | Prevents division by zero when `z == 0.0` (sky plane) or subnormal depth values. |
| **Logistic Overflow Guard (Marschner)** | `exp(clamp(-x / max(s, 1e-4f), -40.0f, 40.0f))` | Keeps `exp()` strictly finite (`[4.2e-18, 2.35e17]`) across extreme roughnesses `0.08..1.0` and grazing incidence. |
| **White-Furnace Energy Bounds** | `E <= 1.005` enforced via GPU 1,024-sample QMC batch test | Every BRDF lobe (Kulla–Conty GGX, Aniso GGX, Marschner Hair, Clearcoat, Belcour Thin-Film, Charlie Sheen) plus Water-Film Fresnel+Beer-Lambert (`R + T_beer <= 1.0`) is energy-conserving by construction. |
| **Karis Luminance Compression** | `c / (1.0 + max(luma(c), 0.0))` & inverse `c / max(1.0 - luma(c), 1e-4f)` | Bounds bright moving specular glints during 3×3 TSR variance calculation so single-pixel HDR spikes cannot inflate `sigma` and leak ghost trails. |

---

## 9. Production Look-Dev & Lighting Engineering Cookbooks

### 9.1 Cookbook 1 — Rain-Slicked Victorian Cobblestones & Puddles (Yard / City)

| Parameter / Channel | Recommended Value | Physical Rationale |
| --- | --- | --- |
| `gbufWetnessMotion.r` (`wetness`) | `0.0` (dry under eaves) → `0.55` (damp cobble) → `1.0` (standing puddle) | `wetness < 0.04` early-outs dry rough stone (`roughness > 0.55`); `wetness > 0.15` engages puddle normal flattening (`puddleMask`) and raindrop ripples. |
| `gbufWetnessMotion.a` (`wm.w`, puddleDepthCm) | `0.3` (thin film) → `1.5–3.0` (cobble trough puddle) | Read via `max(float(wm.w), u.waterAbsorptionDepth.w)` (`HybridReflections.metal:945`); drives Beer-Lambert two-way optical path `2 * depthM / max(cosT, 0.15)` with `water_absorption_sigma_m = [0.45, 0.12, 0.05] m⁻¹` (`wm.yz` hold screen-space surface motion). |
| `gbufNormalRough.a` (`baseRoughness`) | `0.62–0.78` (dry cobblestone) | Automatically transitions to `effRoughness = mix(baseRoughness, 0.028, wetness)` in wet zones so dry stone stays diffuse while puddles reflect crisp inverted lamps & neon behind the camera! |
| `rain_ripple_intensity` | `0.0` (dry/post-rain) · `0.45` (drizzle) · `0.65` (steady rain, default) · `1.0` (downpour) | Modulates two-octave analytic ripple normal gradients (`22 cm` + `14 cm` cells); keep `0.0` in dry scenes (`AGENTS.md`: rain/wetness must be conditional on environment or explicit test fixture). |
| `texReactiveHints.b` | `wetness * saturate(1.0 - effRoughness)` | Signals `tsrReactiveMaskKernel` (`0.85×` weight) so ripples & moving reflected highlights do not smear into temporal sludge. |
| `gbufAlbedoMetal.rgb` | Dry stone albedo (e.g. `[0.22, 0.20, 0.18]`) | **Do NOT pre-darken albedo in textures!** `darkenPorousSubstrate()` applies exact Lekner–Dorf internal-reflection darkening (`1 / (1 + 0.777 * (1 - rho))`) automatically based on `wetness` and `porosity`. |

### 9.2 Cookbook 2 — Hero Character Skin (Face, Neck, Hands)

1. **G-Buffer Encoding (`texLobeParams`):**
   - `texLobeParams.g` (`sssMask`): `1.0` on cheeks, ears, nose bridge, fingers, neck; `0.35–0.60` on calloused palms or makeup-covered regions; `0.0` on eyes, lips gloss overlay, and clothing borders.
   - Write `half(float(kAaaLobeBasePbr | kAaaLobeSubsurface) / 255.0f)` to `texLobeParams.a` (`5 / 255`).
   - `gbufAlbedoMetal.a`: `0.0` (dielectric skin).
   - `gbufNormalRough.a`: `0.32–0.42` (epidermis micro-roughness; shader automatically adds dual-lobe sebum coat at `skin_sebum_weight = 0.15` and `skin_sebum_rough_scale = 2.0×`).
2. **Burley SSS Calibration (`aaa_shading_models_config.json`):**
   - Keep `sss_mean_free_path_mm = [3.67, 1.37, 0.68]` (red scatters `5.4×` deeper than blue, producing authentic warm crimson shadow terminators on ears, nostrils, and finger webs).
   - Keep `sss_depth_edge_cm = 1.25` so foreground nose/chin silhouettes never bleed onto background walls (`4 × 1.25 = 5.0 cm` hard cutoff).
   - Pair with `contactMicroShadowKernel` (`contact_ray_length_cm = 18.0`, `contact_bias_cm = 0.4`) so eyelashes, lower eyelids, nostrils, and collar edges receive crisp micro-shadow grounding.

### 9.3 Cookbook 3 — Hero Strand Groom Hair (`kAaaLobeMarschnerHair` + Reactive TSR)

| Channel / Config Key | Setting | Why It Matters |
| --- | --- | --- |
| `texTangentAniso.xyz` | World-space unit strand tangent $\mathbf{T}$ (root → tip) | `evaluateMarschnerHair()` computes $\sin\theta_o = \mathbf{V}\cdot\mathbf{T}$ and $\sin\theta_i = \mathbf{L}\cdot\mathbf{T}$ over the full $4\pi$ sphere; flipping root/tip swaps cuticle tilt shifts (`shiftR = -2α`, `shiftTT = +α`, `shiftTRT = +3.5α`)! |
| `texLobeParams.a` | `half(float(kAaaLobeBasePbr \| kAaaLobeMarschnerHair) / 255.0f)` | Enables the R, TT and TRT lobes of `evaluateMarschnerHair()`. |
| `hair_ior` / `cuticle_shift_rad` / `glint_weight` | `1.55` / `0.035` (`~2°`) / `0.35` | Exact keratin IOR, realistic cuticle scale tilt, and crisp secondary colored TRT halo + caustic glints. |
| `texReactiveHints.r` | `0.85–1.0` on sub-pixel hair silhouette & highlight tips | Keeps fine moving strands razor-sharp in 4K 2× TSR (`tsr_reactive_suppression = 0.92`) with zero trailing smears. |

### 9.4 Cookbook 4 — Complete 7-Lobe Material Packing Matrix (`texLobeParams` + `texTangentAniso`)

| Material | `texLobeParams.a = flags / 255.0` | `texLobeParams.r` | `texLobeParams.g` | `texLobeParams.b` | `texTangentAniso` (`xyz` / `w`) |
| --- | --- | --- | --- | --- | --- |
| **Matte Plaster / Dry Brick** | `kAaaLobeBasePbr` (`1`) | `0.0` | `0.0` | `0.0` | Unused / `0.0` |
| **Brushed Steel Sword Blade** | `BasePbr \| Anisotropic` (`3`) | `0.0` | `0.0` | `0.0` | Grind tangent $\mathbf{T}$ / `0.65` |
| Tempered steel or oil slick | `BasePbr \| Anisotropic \| ThinFilm` (19) | `(420-100)/(1200-100)` for 420 nm at default bounds | `0.0` | `0.0` | Brush tangent / `0.40` |
| **Human Skin (Face / Hands)** | `BasePbr \| Subsurface` (`5`) | `0.0` | `sssMask` (`0.85–1.0`) | `0.0` | Unused / `0.0` |
| **Strand Hair / Fur** | `BasePbr \| MarschnerHair` (`9`) | `0.0` | `0.0` | `0.0` | Root→Tip $\mathbf{T}$ / `0.0` |
| **Lacquered Carriage / Boot Polish** | `BasePbr \| Clearcoat` (`33`) | `clearcoat` (`0.6–1.0`) | `0.0` | `clearcoatRough` (`0.05–0.15`) | Unused / `0.0` |
| Velvet or heavy wool | `BasePbr \| FabricSheen` (65) | `0.0` | `sheen` (`0.7–1.0`) | `sheenRough` (`0.35–0.65`) | Unused / `0.0` |
| Iridescent silk | `BasePbr \| Anisotropic \| ThinFilm \| FabricSheen` (83) | `0.2` for 320 nm at default bounds | `0.5` | `0.35` | Weave tangent / `0.50` |

If a material needs separate clearcoat and thin-film controls, use the explicit BRDF interface. The packed texture shares the red channel for those lobes. The shader reads the film index from the registered profile.

### 9.5 Cookbook 5 — Coexisting `CloudGodRays` (`128×72×64`) & `PostProcess` Froxel Fog (`160×90×64`)

Both `GtaoAndTemporalVisualsPipeline` (`cloudGodRayFroxelKernel`, `[20, 8000] cm`, `4.50 MiB`) and `PostProcessPipeline` (`froxelInjectAndIntegrateKernel`, `[50, 12000] cm`, `7.37 MiB`) evaluate volumetric froxel fog. **Never enable full density in both simultaneously** or extinction will double-attenuate distant geometry (`T_total = T_cloud * T_post`):
- **Outdoor / Courtyard Scenes with Sunlit Cloud Shafts:** Run `GtaoAndTemporalVisualsPipeline::encodeCloudGodRayFroxels` + `encodeCloudGodRayComposite` (which projects the 2D `texCloudShadowMap` deck cleanly through the atmosphere) and set `PostProcessConfig::fogBaseDensity = 0.0` (or keep `PostProcess` fog strictly for indoor local street-lamp point/spot light scattering with `fogSunIntensity = 0.0`).
- **Night Interior / Dense Alleyway Scenes with Local Lanterns:** Clear `kGtaoFlagCloudGodRays` (`enable_cloud_god_rays: false`) and run `PostProcessPipeline::encodeFroxelFog` with up to 64 local lantern/lamp `FogLocalLight` sources (note the 64-light TG stride audit finding documented in [RenderGraphVisibilityAndTaa.md](RenderGraphVisibilityAndTaa.md)).

---

## 10. Cross-Pipeline Bandwidth Budget, Triple-Buffered Sync & Tuning Presets

### 10.1 Apple M5 Max Unified Memory Bandwidth Audit (1080p Internal → 4K 2× TSR)

Apple M5 Max provides **`~546 GB/s`** sustained Unified Memory bandwidth. Calculating exact read + write traffic across all 7 Default Visuals passes proves why the stack runs in **`1.734 ms` (1080p)** / **`2.832 ms` (4K TSR)** with massive headroom to spare:

| Pass | Resolution | Primary Reads (B/px) | Primary Writes (B/px) | Raw Traffic / Frame | Bandwidth @ 60 fps | Bandwidth @ 120 fps |
| --- | --- | --- | --- | --- | --- | --- |
| `HybridReflections` (Hi-Z + SSR + RT + SVGF) | `960×540` | Hi-Z (`4`) + Scene (`8`) + NR (`8`) + WM (`8`) + PrevHist/Mom (`12`) + 2× A-Trous (`~28`) | Raw/Meta (`12`) + Hist/Mom (`12`) + 2× A-Trous (`16`) + WL (`~2`) | `~56.8 MB` | `3.41 GB/s` | `6.82 GB/s` |
| `AaaShadingModels` (`UnifiedShade`) | `1920×1080` | Depth (`4`) + Albedo (`8`) + NR (`8`) + Tan (`8`) + Lobe (`8`) | DiffSSS (`8`) + Spec (`8`) | `~107.8 MB` | `6.47 GB/s` | `12.94 GB/s` |
| `AaaShadingModels` (`SeparableSSS` H+V) | `1920×1080` | DiffSSS (`8`) + Depth (`4`) + Temp (`4`) + Spec (`8`) | Temp (`4`) + FinalHDR (`8`) | `~74.6 MB` | `4.48 GB/s` | `8.95 GB/s` |
| `XeGTAO + BentNormals` | `960×540` | Mip Depth (`~8` cached) + NR (`8`) + Albedo (`8`) | GTAO/BentN (`4`) | `~14.5 MB` | `0.87 GB/s` | `1.74 GB/s` |
| `ContactMicroShadows` | `1920×1080` | Depth (`4`, L1-cached 4 taps) + NR (`8`) | Contact (`1`) | `~27.0 MB` | `1.62 GB/s` | `3.24 GB/s` |
| `ReactiveTSR` (Mask + 4K Resolve) | `1080p` / `4K` | Curr (`4`) + Hints (`4`) + Mot (`4`) + Depth (`4`) + Prev4K (`4`) | Mask (`1`) + Out4K (`4`) | `~95.4 MB` | `5.72 GB/s` | `11.45 GB/s` |
| `CloudGodRayFroxels` + Composite | `128×72×64` + `1080p` | Cloud2D (`<0.1`) + Depth (`4`) + Scene (`4`) + Frox (`4.7`) | Frox (`4.7`) + OutHDR (`4`) | `~34.2 MB` | `2.05 GB/s` | `4.10 GB/s` |
| **TOTAL (4K 2× TSR Stack)** | **`1080p → 4K`** | — | — | **`~410.3 MB/frame`** | **`24.62 GB/s` (`4.5%` of M5 Max)** | **`49.24 GB/s` (`9.0%` of M5 Max)** |

Because Apple Silicon's large SLC (System Level Cache) captures inter-pass traffic (`sssTempTex_`, `reactiveMaskTex_`, `hitMetaTex_`, `missedWorklistBuf_`, `froxelGridTex_`), real DRAM bandwidth is even lower — typically **18–22 GB/s at 60 fps 4K TSR**.

### 10.2 Triple-Buffered Frame Synchronization & Dynamic RT Material Growth (`sequenceDiagram`)

```mermaid
sequenceDiagram
    participant CPU as "CPU Frame Thread (In-Flight 0..2)"
    participant Refl as "HybridReflectionsPipeline"
    participant GPU as "Apple M5 Max Command Queue"
    participant Hist as "Ping-Pong History (Refl + TSR)"

    CPU->>CPU: Wait dispatch_semaphore (max 3 frames in flight)
    alt Camera Cut OR Teleport Frame
        CPU->>CPU: Set historyValid = false (resets Refl SVGF & TSR history)
    else Steady Frame
        CPU->>CPU: Set historyValid = true, compute Halton jitter
    end

    alt Scene Added New RT Instances (count > rtMaterialsCapacity)
        Note over CPU,GPU: Synchronize in-flight RT reads before growing shared rtMaterialsBuf_!
        CPU->>GPU: Drain active RT command buffer OR use triple-buffered ring slot
        CPU->>Refl: uploadRtMaterials(span) -> reallocates next power-of-2 buffer
    end

    CPU->>GPU: Submit CommandBuffer N (Single-Encoder Refl + AAA + GTAO + TSR)
    GPU->>Hist: Read Hist[prev] -> Write Hist[curr] (Refl & TSR ping-pong)
    GPU-->>CPU: CommandBuffer N-2 Completed Handler -> signal semaphore
    CPU->>Refl: Optional readStats() on completed frame N-2 (zero stall!)
```

> **Thread-Safety Note on `uploadRtMaterials()`:** `HybridReflectionsPipeline` holds a single `MTLStorageModeShared` buffer `rtMaterialsBuf_` (`HybridReflections.hpp:356–371`). If scene streaming adds materials while an earlier command buffer is still executing `hybridReflHardwareRtKernel`, overwriting indices `0..N-1` in place can cause a 1-frame material flicker (or a pointer race if `uploadRtMaterials` reallocates a larger buffer — Metal retains the old `id<MTLBuffer>` on the already-encoded command buffer, so reallocation is actually memory-safe, whereas in-place mutation of existing indices requires either quiescing or only appending new instance IDs at the tail!).

### 10.3 Studio Quality / Performance Tuning Preset Matrix

| Target Profile | `half_res_mode` (Refl) | `max_ssr_steps` / `atrous_iterations` | `sss_tap_radius` | `half_res_gtao` / `slices×steps` | `froxel_dim` | Est. M5 Max GPU Time | Est. Aliased VRAM |
| --- | --- | --- | --- | --- | --- | --- | --- |
| **Default Production (1080p 60/120 Hz)** | `true` (`960×540`) | `32` / `2` | `7` (`15` taps/axis) | `true` / `2×3` | `128×72×64` | **`1.734 ms`** | **`41.14 MiB`** |
| **Default Cinema 4K 2× TSR (60 Hz)** | `true` (`960×540`) | `32` / `2` | `7` (`15` taps/axis) | `true` / `2×3` | `128×72×64` | **`2.832 ms`** | **`89.70 MiB`** |
| **Ultra-Fast Competitive 120 Hz (1080p)** | `true` (`960×540`) | `24` / `1` | `5` (`11` taps/axis) | `true` / `2×2` | `96×54×48` | `~1.25 ms` | `~38.5 MiB` |
| **Film / Look-Dev Reference (4K Native)** | `false` (`3840×2160`) | `64` / `4` | `15` (`31` taps/axis) | `false` / `4×4` | `192×108×96` | `~6.8–8.5 ms` | `~168 MiB` |

All four profiles work out-of-the-box via strict JSON overrides (`Proof 0` in `DefaultVisualsReflectionsTest.mm:1621–1656` explicitly proves clean upward overrides up to `max_ssr_steps = 96`, `max_rt_materials = 8192`, `atrous_iterations = 6`, `sss_tap_radius = 24`, `gtao_slices = 12`, `contact_shadow_steps = 16`, and `froxel_dim_x = 512` with zero hardcoded walls).

---

## 11. SVGF Wavelet Math, Separable Burley SSS Kernel Internals & GPU Probe Contract

This section documents the exact per-pixel equations executed in `HybridReflections.metal:720–961` and `AaaShadingModels.metal:520–740`, giving graphics engineers and technical artists exact analytical control when tuning denoising sharpness, contact-hardening reflections, skin diffusion, or writing custom GPU BRDF probes.

### 11.1 Virtual-Hit Parallax & Karis-YCoCg Temporal Resolve (`hybridReflTemporalResolveKernel`)

For every trace-resolution pixel `gid` (`960 × 540` in half-res mode), `hybridReflTemporalResolveKernel` (`HybridReflections.metal:720–818`) blends the raw single-sample SSR/HW-RT radiance `rawSample` with `prevHistory` (`RGBA16Float`, where `.a` stores accumulated history length in `[1, 32]`) and `prevMoments` (`RG16Float`, storing `[E[L], E[L^2]]`):

1. **Roughness-Weighted Virtual-Hit World Reprojection (`L760–770`):**
   $$\mathbf{I} = \text{normalize}(\mathbf{P}_{\text{world}} - \mathbf{P}_{\text{cam}}), \qquad w_{\text{parallax}} = \mathbb{1}_{\text{VirtualHit}}\cdot\text{saturate}(1 - 1.8\,\alpha_{\text{eff}})$$
   $$\mathbf{P}_{\text{reproj}} = \mathbf{P}_{\text{world}} + \mathbf{I}\cdot\left(d_{\text{hit,cm}}\cdot w_{\text{parallax}}\right), \qquad \mathbf{c}_{\text{prev}} = \mathbf{M}_{\text{prevViewProj}}\,\begin{pmatrix}\mathbf{P}_{\text{reproj}} \\ 1\end{pmatrix}$$
   - On mirror-smooth wet puddles (`effRough = 0.028`), `w_parallax ≈ 0.95`, so the reflected world image projects via the optical virtual image depth (`0.0000 px` lateral parallax error on planar mirrors vs `> 25 px` with surface-motion reprojection!).
   - On rough satin/stone reflections (`effRough >= 0.556`), `w_parallax` gracefully tapers to `0.0`, locking reprojection back to the surface point so diffuse-like blurred lobes do not over-shift across curved edges.

2. **3×3 Karis-YCoCg Firefly-Resistant Variance Clamping (`L773–794`):**
   Each tap in the `3×3` trace neighborhood is Karis-compressed (`rgb / (1 + luma)`) and transformed into `YCoCg` in `half3` precision:
   $$\gamma = \text{mix}(1.35,\, 2.25,\, \alpha_{\text{eff}}), \qquad \text{AABB} = \left[\max(\mathbf{Y}_{\min},\, \boldsymbol{\mu}_Y - \gamma\boldsymbol{\sigma}_Y),\;\; \min(\mathbf{Y}_{\max},\, \boldsymbol{\mu}_Y + \gamma\boldsymbol{\sigma}_Y)\right]$$
   Rougher reflections open a wider clamping box (`2.25σ`) to converge higher VNDF variance smoothly, while mirror reflections tighten to `1.35σ` to eliminate ghost trails immediately.

3. **Adaptive History-Length Blend & Moment Tracking (`L808–817`):**
   $$N_{\text{hist}} = \min\!\left(\text{clamp}(\text{prevHist}.a,\, 0,\, 32) + 1,\; 32\right), \qquad \alpha_{\text{new}} = \max\!\left(\frac{1}{N_{\text{hist}}},\; 1 - \text{clamp}(w_{\text{temporal}},\, 0,\, 0.96)\right)$$
   $$\mathbf{C}_{\text{out}} = \text{mix}(\mathbf{C}_{\text{prev,clamped}},\, \mathbf{C}_{\text{raw}},\, \alpha_{\text{new}}), \qquad \mathbf{M}_{\text{out}} = \text{mix}\!\left(\mathbf{M}_{\text{prev}},\, (L_{\text{cur}}, L_{\text{cur}}^2),\, \alpha_{\text{new}}\right)$$
   On first disoccluded frames (`N_hist = 1`), `alphaNew = 1.0` (instantaneous convergence without dark fade-in); by frame 10+ with default `temporal_weight = 0.90`, `alphaNew` settles smoothly to `0.10` (10-frame effective integration window).

### 11.2 Contact-Hardening SVGF A-Trous Wavelet Denoiser (`hybridReflAtrousKernel`)

Unlike fixed-radius blurs that wash out sharp puddle contact reflections, `hybridReflAtrousKernel` (`HybridReflections.metal:823–907`) runs `atrousIterations` (`2` default; stride `1 px`, then `2 px`) using a compact `3×3` B2-spline kernel (`kKernel1D = {0.25, 0.50, 0.25}`) modulated by **contact-hardening cone width** and **four bilateral edge-stopping weights**:

```text
hybridReflAtrousKernel Edge-Stopping Product (per 3x3 neighbor q at offset (dx*stride, dy*stride))
====================================================================================================
  variance  = max(M.y - M.x * M.x, 0.0)             // Spatial-temporal luminance variance
  stdDev    = sqrt(variance)                        // Adaptive luma filter scale
  coneBlur  = clamp((hitDist * rough) / max(centerLin * 0.15, 1.0), 0.0, 1.0)
                                                    // 0 near contact/mirror -> tight kernel!
  wKern     = k1D[dx+1] * k1D[dy+1] * mix(0.25, 1.0, coneBlur)
  wDepth    = exp(max(-24.0, -|centerLin - qLin| / max(centerLin * max(sigmaDepth, 0.005), 1e-3)))
  wNorm     = powr(saturate(dot(centerN, qN)), max(sigmaNormal, 1.0))
  wLuma     = exp(max(-24.0, -|centerLuma - qLuma| / max(sigmaLuma * max(stdDev, 0.02) + 1e-3, 1e-3)))
  wRough    = exp(-|centerRough - qRough| * 8.0)    // Stops glossy puddle bleeding onto dry brick!
  --------------------------------------------------------------------------------------------------
  w_total   = wKern * wDepth * wNorm * wLuma * wRough
```

Notice the dedicated **`wRough`** factor (`exp(-|Δrough| * 8.0)`): at a puddle shoreline where `effRough` jumps from `0.028` (standing water) to `0.70` (dry cobblestone), `wRough = exp(-5.376) = 0.0046` — completely isolating crisp puddle edges from adjacent rough stone even when both lie on the exact same geometric depth plane and share the exact same upward normal!

### 11.3 Two-Layer Water-Film Composite Contract (`hybridReflCompositeWaterKernel`)

`hybridReflCompositeWaterKernel` (`HybridReflections.metal:914–961`) runs at **full internal resolution** (`8×8` TG) and guarantees strict physical energy conservation at every grazing angle $\theta_i \in [0^\circ, 90^\circ]$:

1. Reads `wetness = saturate(wm.x)` and `puddleDepthCm = max(wm.w, u.waterAbsorptionDepth.w)`.
2. Evaluates `perturbWaterRippleNormal(baseN, worldPos, wetness, rainIntensity, timeSec)` (flattening up-facing puddles toward `+Z` and subtracting two-octave analytic ripple height gradients `g0 + g1`).
3. Computes exact unpolarized dielectric air→water Fresnel `R` (`IOR = 1.333`, `F0 = 0.020373`), interface transmission `1 - R*w`, and Beer-Lambert two-way puddle transmission `exp(-sigma_a * 2 * depthM / max(cosT, 0.15))`.
4. Applies Lekner–Dorf porous darkening to the substrate with hardcoded porosity `0.75f` (`darkenPorousSubstrate(baseCol.rgb, wetness, 0.75f)` — **audit note:** porosity is fixed at `0.75f` in `hybridReflCompositeWaterKernel:956`, not per-pixel from G-buffer).
5. Outputs the exact two-layer sum:
   $$\mathbf{L}_{\text{out}} = (R\cdot w)\,\mathbf{L}_{\text{refl}} + (1 - R\cdot w)\,\mathbf{T}_{\text{Beer}}\,\mathbf{L}_{\text{substrate,darkened}}$$
   Since $R \in [0, 1]$, $w \in [0, 1]$, and $\mathbf{T}_{\text{Beer}} \in (0, 1]^3$, it is mathematically impossible for `fresnelR + totalTransmitRgb` to exceed `1.0` in any channel.

### 11.4 Separable Burley Normalized SSS Kernel Mechanics (`aaaSssHorizontalKernel` + `aaaSssVerticalCompositeKernel`)

```mermaid
flowchart LR
    InDiff["texDiffuseSss (RGBA16F: rgb=diff, a=sssMask)"] --> TgGateH["16x16 TG SIMD Early-Out (simd_any -> tgHasSss)"]
    TgGateH -->|"No SSS pixel in tile"| PassThruH["Zero depth reads -> copy center to sssTempTex_"]
    TgGateH -->|"Tile has SSS pixel"| BurleyH["Horizontal Burley 1D (2*tapRad+1 taps, world mmPerPx, 4x depth hard kill)"]
    BurleyH --> TempTex["sssTempTex_ (RG11B10Float: 4 B/px, NO alpha!)"]
    TempTex --> TgGateV["16x16 TG SIMD Early-Out (re-reads sssMask from texDiffuseMask.a)"]
    InDiff --> TgGateV
    InSpec["texSpecularHdr (RGBA16F)"] --> CompositeV["Vertical Burley 1D + Add Specular -> outFinalHdr"]
    TgGateV -->|"No SSS pixel"| FastAdd["outFinalHdr = center.rgb + spec (0 bilateral taps)"]
    TgGateV -->|"Tile has SSS pixel"| CompositeV
```

Key mathematical and performance mechanics (`AaaShadingModels.metal:535–714`):
1. **Zero-Cost Tile Skip (`tgHasSss`):** In a typical courtyard or city frame where character faces/hands occupy `< 5%` of screen pixels, `> 95%` of `16×16` threadgroups hit `simd_any(mySss) == false`, bypass every bilateral depth read, and immediately forward `center.rgb + spec` to `outFinalHdr`.
2. **Perspective-Correct World-Space Millimetre Kernel (`mmPerPx`):**
   $$\text{mmPerPx} = \max\!\left(\frac{z_{\text{lin,cm}}\cdot 10.0}{\max(\text{focalPx}, 1.0)},\, 0.05\right), \qquad \mathbf{d}_{\text{mm}} = \mathbf{d}_{\text{cfg,mm}} \cdot \text{sssMask} \cdot \max(\text{sssWorldScale}, 0.1)$$
   $$\text{maxSpanPx} = \text{clamp}\!\left(\frac{3.5\,\max(d_R, d_G, d_B)}{\text{mmPerPx}},\, 1.0,\, \max(0.25\,W_{\text{axis}},\, 32.0)\right), \qquad \Delta\text{px} = \max\!\left(\frac{\text{maxSpanPx}}{\text{tapRad}},\, 1.0\right)$$
   As a hero character walks closer to the camera, `mmPerPx` shrinks and the screen-space scatter radius expands automatically in exact proportion to focal length (`focalPx = 0.5 * H / tan(fovY / 2)`); at mid/far distance it collapses cleanly down to `1.0 px` without over-blurring eyes or lips.
3. **Hard Silhouette Isolation (`L607–612`, `L699–704`):** Each neighbor tap checks three reject gates in order: (a) neighbor `sssMask <= sssMinMask` (never blurs non-skin armor/hair/background into skin!), (b) `qZ <= 1e-6` (sky), and (c) depth jump `dz = |centerLinCm - qLinCm|`:
   $$w_{\text{depth}} = \begin{cases} 0 & \text{if } \Delta z > 4 \cdot \text{sssDepthEdgeCm} \\ \exp\!\left(-\Delta z / \max(\text{sssDepthEdgeCm}, 0.05)\right) & \text{otherwise} \end{cases}$$
4. **Why `RG11B10Float` Needs `texDiffuseMask` Bound in Pass 2:** Because `sssTempTex_` is `RG11B10Float` (**4 B/px**, saving `8 MiB` at 1080p vs `RGBA16Float`), it drops the alpha channel written by `aaaSssHorizontalKernel` (`center.a`). `aaaSssVerticalCompositeKernel` binds the original `texDiffuseSss` at `[[texture(1)]]` (`texDiffuseMask`) to read `.a` for both the tile early-out and per-neighbor mask reject (`texDiffuseMask.read(q).a <= u.sssMinMask`).

### 11.5 GPU BRDF Probe Contract (`AaaBrdfEvalInput` `112 B` & `AaaBrdfEvalOutput` `32 B`)

To verify any future BRDF edits against White-Furnace energy conservation (`E <= 1.005`) or spectral interference shifts directly on Metal hardware without waiting for full scene rendering, populate `AaaBrdfEvalInput` and call `AaaShadingModelsPipeline::encodeBrdfEvalBatch()`:

```text
AaaBrdfEvalInput (112 bytes, 16-byte aligned — Metal [[buffer(2)]])
====================================================================================================
Offset   0..15  : float4 baseColorMetal   (rgb = linear base albedo, a = metallic [0..1])
Offset  16..31  : float4 normalRough      (xyz = unit surface normal N, w = perceptual roughness)
Offset  32..47  : float4 tangentAniso     (xyz = unit tangent T, w = anisotropy [-1..1])
Offset  48..63  : float4 viewThinFilm     (xyz = unit view vector V, w = thin-film thickness nm)
Offset  64..79  : float4 lightThinIor     (xyz = unit light vector L, w = thin-film IOR eta2)
Offset  80..95  : float4 coatSheen        (x = clearcoat, y = coatRough, z = sheen, w = sheenRough)
Offset  96..111 : uint4  flagsAux         (x = kAaaLobe* bitmask; yzw = reserved 0)

AaaBrdfEvalOutput (32 bytes, 16-byte aligned — Metal [[buffer(3)]])
====================================================================================================
Offset   0..15  : float4 diffuseSpecSum   (rgb = (diffCos + specCos), w = saturate(dot(N, L)))
Offset  16..31  : float4 specularOnly     (rgb = specCos, w = max(totalCos.r, totalCos.g, totalCos.b))
```

*(For Marschner Hair probes with `kAaaLobeMarschnerHair`, sample $\mathbf{L}$ uniformly over the full $4\pi$ sphere and multiply the batch mean of `diffuseSpecSum.rgb` by $4\pi$; for opaque surface lobes, sample $\mathbf{L}$ uniformly over the upper $2\pi$ hemisphere and multiply by $2\pi$. Both integrals are verified $\le 1.005$ on every run of `tests/DefaultVisualsReflectionsTest.mm`.)*

---

## Appendix A. Complete Shared G-Buffer Channel Contract & Collaborator Binding Isolation

Every upstream scene rasterizer (whether full deferred G-buffer or 45°-rotated 2× MSAA Checkerboard) feeding the three Default Visuals pipelines MUST satisfy this exact channel layout contract:

| Texture Role | Recommended `MTLPixelFormat` | Channel `.r` (`x`) | Channel `.g` (`y`) | Channel `.b` (`z`) | Channel `.a` (`w`) | Consuming Pipelines |
| --- | --- | --- | --- | --- | --- | --- |
| `hiZDepth` | `R32Float` (mipmapped!) | Reversed-Z depth (`near=1.0`, `far=0.0`, sky `<= 1e-6`) | — | — | — | `HybridReflections` (mips `0..N`), `AaaShadingModels` (mip 0), `GtaoAndTemporal` (mips `0..4`) |
| `gbufAlbedoMetal` | `RGBA16Float` / `RGBA8Unorm_sRGB` | Linear dry albedo R `[0..1]` | Linear dry albedo G `[0..1]` | Linear dry albedo B `[0..1]` | `metallic` `[0..1]` | `AaaShadingModels`, `GtaoAndTemporal` (multi-bounce AO) |
| `gbufNormalRough` | `RGBA16Float` | World unit normal `N.x` | World unit normal `N.y` | World unit normal `N.z` | Perceptual roughness `[0..1]` | All 3 pipelines |
| `gbufTangentAniso` | `RGBA16Float` | World tangent `T.x` (hair root→tip or brush dir) | World tangent `T.y` | World tangent `T.z` | Anisotropy `[-1..1]` | `AaaShadingModels` |
| `gbufLobeParams` | `RGBA16Float` | Normalized film thickness or clearcoat | Sheen weight or SSS mask | Coat or sheen roughness | `float(flags & 255u) / 255.0f` | `AaaShadingModels` |
| `gbufWetnessMotion` | `RGBA16Float` | `wetness` `[0..1]` | Surface motion `du` (optional) | Surface motion `dv` (optional) | `puddleDepthCm` (fallback `default_puddle_depth_cm`) | `HybridReflections` (SSR + Water Composite) |
| `texMotionUv` | `RG16Float` | Screen-space motion `du` (`prevUv.x = uv.x + du`) | Screen-space motion `dv` (`prevUv.y = uv.y + dv`) | — | — | `GtaoAndTemporal` (`tsrReactiveMaskKernel` + `tsrReactiveResolveKernel`) |
| `texReactiveHints` | `RGBA8Unorm` | Hair strands / alpha cutouts (`1.0×` weight) | Rain streaks / particles (`1.0×` weight) | Wet reflections (`0.85×` weight) | Unused | `GtaoAndTemporal` (`tsrReactiveMaskKernel`) |
| `texCloudShadowMap` | `R8Unorm` (repeat-wrapped) | Cloud deck transmittance `[0..1]` (`0` overcast, `1` gap) | — | — | — | `GtaoAndTemporal` (`cloudGodRayFroxelKernel`) |
| `irradianceVol` | `RGBA16Float` 3D | World irradiance probe R | World irradiance probe G | World irradiance probe B | Unused | `HybridReflections` (SSR/RT sky/GI fallback) |

### Post-Builder Dynamic Scene Overrides Required Per Frame

When integrating into a live dynamic time-of-day scene (as opposed to static test fixtures), remember that two uniform builders initialize convenient static scene defaults that **must be updated** from your live world/sky/camera state before encoding:

1. **After `makeHybridReflectionsUniforms(...)` (`HybridReflections.hpp:245–249`):**
   - `u.skyZenithRain.rgb`: update from live atmospheric zenith sky color (keep `.w = cfg.rainRippleIntensity` or scale by weather rain state!).
   - `u.skyHorizonExp`: update `.rgb` from live horizon color and `.w` from GI exposure scale (`1.0`).
   - `u.irradianceOriginInvSpan`: update `.xyz` to current `VoxelIrradiance` cascade origin (cm) and `.w = 1.0f / spanCm`.
   - `u.keyLightDirIntensity` & `u.keyLightColorAmbient`: update from live Sun/Moon key directional light (used when shading indirect Hardware RT triangle hits).
2. **After `makeGtaoTemporalUniforms(...)` (`GtaoAndTemporalVisuals.hpp:172–181`):**
   - `u.tsrJitterParams`: set `.xy = currHaltonJitterPx`, `.zw = prevHaltonJitterPx` (initialized to `(0,0,0,0)`).
   - `u.cloudPlaneParams.xy`: scroll cloud shadow origin with camera/wind `(camPos.x - 0.5*extent + windOffset.x, camPos.y - 0.5*extent + windOffset.y)`.
   - `u.fogScatterParams.z`: set `fogBaseZ` to local terrain/courtyard ground elevation in cm (initialized to `0.0f`).
   - `u.keyLightColorAmbient.w`: override volumetric ambient scatter if desired (initialized to `0.08f`).

### Collaborator Metal Binding Slot Safety Table (Host Scene Passes)

Because all three Default Visuals pipelines run exclusively in dedicated Metal compute encoders (`MTLComputeCommandEncoder`), their `[[buffer(0..5)]]` and `[[texture(0..9)]]` bindings exist in isolated compute argument namespaces and **cannot collide** with scene graphics-pass bindings. When binding their **outputs** back into downstream forward/lighting graphics shaders in a host scene renderer, enforce these slot boundaries strictly:

| Metal Binding Range | Owner / Reservation Status | Safe for Visuals Outputs? |
| --- | --- | --- |
| Fragment `buffer(15)` & `buffer(24)` | **RESERVED (Collaborator-Owned)** | **NO — NEVER BIND** |
| Vertex `buffer(17)` & `buffer(18)` (`V17/18`) | **RESERVED (Collaborator-Owned)** | **NO — NEVER BIND** |
| Textures `48..51` | **RESERVED (Collaborator-Owned)** | **NO — NEVER BIND** |
| Textures `1..28`, `37..38`, `47` | Host Scene Material & G-Buffer Textures | Read-only shared inputs |
| Textures `0`, `29..36`, `39..46` | Host Scene Lighting / Environment / Atmosphere Range | **YES** — bind `gtaoBentNormalTex_`, `contactShadowTex_`, `reflections.outputTexture()`, `froxelGridTex_` here |

---

## Appendix B. Bit-Exact CPU Reference Utilities (`hybrid_refl_ref` & `decodeGtaoBentNormalOct`)

OrraMetal ships bit-consistent C++20/SIMD reference functions inside the headers so unit tests, tooling previews, and shader regression suites can validate GPU readbacks against analytical ground truth without compiling Metal:

```cpp
#include "Engine/Render/Visuals/HybridReflections.hpp"
#include "Engine/Render/Visuals/GtaoAndTemporalVisuals.hpp"

using namespace engine::render::visuals;

// 1. Validate water-film dielectric Fresnel + Beer-Lambert energy conservation across 0..89 deg
void verifyWaterEnergyConservation( const HybridReflectionsConfig& cfg ) {
    float prevR = -1.0f;
    for ( int deg = 0; deg <= 89; ++deg ) {
        const float cosI = std::cos( float( deg ) * ( kVisualsPi / 180.0f ) );
        const auto w = hybrid_refl_ref::evaluateWaterFilmOptics(
            cosI, /*baseRoughness=*/0.65f, /*wetness=*/1.0f,
            cfg.defaultPuddleDepthCm, cfg.waterAbsorptionSigmaM );
        assert( w.fresnelR >= prevR - 1e-6f ); // Strictly monotonic grazing Fresnel
        prevR = w.fresnelR;
        const float maxTotal = std::max( { w.fresnelR + w.totalTransmitRgb.x,
                                           w.fresnelR + w.totalTransmitRgb.y,
                                           w.fresnelR + w.totalTransmitRgb.z } );
        assert( maxTotal <= 1.0001f );         // Strictly energy-conserving (R + T_beer <= 1.0)
    }
}

// 2. Verify virtual-hit-point reflection parallax error vs surface-motion error on lateral pan
float measureMirrorParallaxErrorPx( simd_float4x4 prevVp, simd_float3 currCamPos,
                                    simd_float3 surfPos, float hitDistCm,
                                    simd_float2 truePrevUv, float displayW, float displayH ) {
    const simd_float2 virtUv = hybrid_refl_ref::reprojectVirtualHitUv(
        prevVp, currCamPos, surfPos, hitDistCm );
    const simd_float2 diffPx = ( virtUv - truePrevUv ) * simd_make_float2( displayW, displayH );
    return simd_length( diffPx ); // Verified 0.0000 px on planar mirrors!
}

// 3. Decode RGBA8Unorm half-res XeGTAO + Bent Normal texture back to world normal on CPU
simd_float3 readWorldBentNormalFromRgba8( uint8_t r8, uint8_t g8 ) {
    return decodeGtaoBentNormalOct( float( r8 ) / 255.0f, float( g8 ) / 255.0f );
}
```

Together with `AaaShadingModelsPipeline::encodeBrdfEvalBatch()`, these CPU references let any graphics engineer prove energy conservation, thin-film spectral dispersion, rain-ripple gradients, octahedral normal fidelity, and zero-ghosting virtual-hit parallax before merging a single shader change.
